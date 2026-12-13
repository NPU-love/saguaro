#!/usr/bin/env python3
"""bench/card-138/run_batch.py - the 1.3.8 card batch: ONE engine build of the beta install, every port's
switch A/B'd across the loads that table, the plan's arms in each, one results table per host and a keep/drop
line per port out.

    ./bench/card-138/run_batch.py --host mangonel --config CFG.json --dry-run   # the plan, nothing run
    ./bench/card-138/run_batch.py --host mangonel --config CFG.json             # the batch (the manager's box)

WHAT IT IS.  The plan (PLAN-card-prep-138.md) is one engine build of the beta install with each 1.3.8 port's
env switch A/B'd on it: the ports come from bench/card-138/ports.py (the table; int-138c appends rows there),
the arms from bench/card-138/arms.py (the plan's list: the 8K and 32K reads, the solo 512-token decode, two
chats at once, a resumed turn's TTFT, and the exactness gate - a byte-equal compare for a port that claims
exact, a KL/agreement gate for one that does not), and the output from bench/card-138/table.py.

A LOAD is one server start = one engine load, and ONE LOAD CARRIES ONE ENVIRONMENT: no env switch in this
tree can be changed inside a running server or engine process (serve/server.py:11069 apply_server_env writes
os.environ once, before the start; the engine reads its switches at start or at first dispatch).  So the
batch's unit of work is the load, and "several toggles per load" is --pack: with pack N the ports the table
marks independent are switched together in one load (fewer loads, each port's on-arm confounded with its
chunk-mates, which the row says); pack 1 (the default) keeps every A/B clean.  Separate loads are only owed
where it must be: a run-config-key port (a config is read at start) and a port whose companion env must
stand on both arms - and that companion goes into every load of the host instead, so it costs no load.

The schedule, for the ports in scope on the host:

    baseline     every switch at its OFF value (written explicitly - the setup writes SAGUARO_DENSE_F32 on,
                 so an explicit off arm is owed) + the host's companions.  Carries every switch port's off
                 arm and the single measurement of every no-switch port.
    on/<port>    the baseline plus that port's switch on.
    config/<p>   the baseline with the port's run-config keys / engine flags.

RUNNING IT.  The manager's card box, inside the box's own card protocol, which this script prints in full
with --dry-run and follows in a real run: the CLAIM line in the host's /tmp/gpu-status, production off the
cards (mangonel: its model unloaded through llama-swap; mortar: the saguaro service, then :8080 unloaded;
Paul's P40: only its production Qwen4 process, re-checked before every run), the clock lock on mangonel
(llm-gpu-clocks lock, the plan's clause), and the batch's own port - never production's, and on mortar 8091
and up as the plan says.  The engine is the beta install's (SAGUARO_TEST_EXE or --exe, the way every other
card tool takes it: a full path or a build folder); the run config is only ever READ - the test copy's log,
session folder and learned-state files all move under --out (tools/card_tests/cardrun.py), and a copy that
would still write into the install is refused before it starts.

GUARDS, all of them before a card is touched: the config must exist; the port must be free and must not be
production's or the config's own; --out must not be inside an install (the 12-02 sweep filled one with 189 GB
of session folders); on Paul's box the config's gpu must name exactly the one card and it must be a P40
(tools/card_tests/p40_repeatability.py's guard, GPU 1 only - issues #14 and #15 are that box's two ports);
and a prompt that does not fit the config's context is refused before it is sent (cardrun.context_guard:
raise the context, never shrink it - a truncated prompt answers about something else).

EVERY RUN IS CHECKED AGAINST THE PLAN'S FIVE MINUTES: a load or an arm that goes past --max-min is marked
OVER BUDGET in its row rather than hidden - an over-budget figure is still a figure, but the manager must
know the clocks or the box's load moved.

--dry-run runs nothing: no card, no server, no engine, no /tmp, no clock command.  It prints the protocol,
the schedule, the estimate, the planned table and the KL commands.
"""
from __future__ import annotations

import argparse
import json
import os
import subprocess
import sys
import time
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
sys.path.insert(0, str(HERE))
sys.path.insert(0, str(ROOT / "tools" / "card_tests"))

import arms            # noqa: E402
import ports           # noqa: E402
import table           # noqa: E402
import cardrun         # noqa: E402

# the plan's five minutes, and what a load is expected to cost before it runs (the dry run's estimate).
# The arm figures come from docs/BENCHMARKS.md's own rows for these cards - the 4x Tesla T4 row reads 8K at
# 953 tok/s and decodes at 45.4 tok/s, the single Tesla P40 row reads 8K at 990 tok/s - with slack for the
# answer and the queueing.  EST_LOAD_S is an ASSUMPTION (the model load: minutes, and it is the dominant term);
# the dry run says so, and a real run replaces it with the measured load_s of the load before it.
MAX_MIN_DEFAULT = 5.0
EST_LOAD_S = 180.0
EST_ARM_S = {"read8k": 15.0, "read32k": 45.0, "decode512": 20.0, "chats2": 25.0, "resumed": 15.0}
PROD_PORTS = (8080,)                      # the production install's port on every box (mortar's :8080 is named)


# ------------------------------------------------------------------------------------------------ guards
def owed(args) -> list:
    """What a real run is owed before it can measure (the dry run prints them; a real run stops on them)."""
    owed = []
    if not args.config:
        owed.append("--config CFG.json (the beta install's run config; it is only read)")
    elif not Path(args.config).is_file():
        owed.append(f"--config {args.config} is not a file")
    if not args.exe and not os.environ.get("SAGUARO_TEST_EXE"):
        owed.append("--exe PATH|DIR or SAGUARO_TEST_EXE (the beta install's engine build - one build for the "
                    "whole batch)")
    return owed


def port_guard(args, cfg):
    """The production-port refusal and the config's own port (the card tools' rule, and the plan's mortar
    clause: 8091 and up)."""
    if args.port in PROD_PORTS:
        raise SystemExit(f"port {args.port} is production's port - the batch runs its own (mortar: 8091 and up)")
    cfg_port = int(cfg.get("port") or 0)
    if cfg_port and args.port == cfg_port:
        raise SystemExit(f"port {args.port} is the config's own port - pick another (--port)")
    if args.host == "mortar" and args.port < 8091:
        raise SystemExit(f"mortar's protocol is port 8091 and up (the plan's clause); --port {args.port} is not")


def gpu_guard(cfg, host, want):
    """Paul's box: the config's gpu must name exactly one card and it must be the one --gpu says (GPU 1 only,
    never GPU 0 - the plan's clause and p40_repeatability's)."""
    if host != "p40":
        return
    g = cfg.get("gpu")
    idx = [int(str(x).strip()) for x in (g if isinstance(g, (list, tuple)) else str(g or "").split(","))
           if str(x).strip() != ""]
    if idx != [want]:
        raise SystemExit(f"the P40 batch measures GPU {want} only (never GPU 0): the config's gpu is {g!r}")


def out_not_in_install(out):
    """--out must not be inside an install (the 12-02 sweep filled one with 189 GB of session folders)."""
    for d in [Path(out).resolve(), *Path(out).resolve().parents]:
        if (d / "saguaro.py").is_file() and list(d.glob("saguaro-*.json")):
            raise SystemExit(f"--out {out} is inside an install ({d}): the batch's session folders do not go "
                             f"into one (the 12-02 lesson)")


# ------------------------------------------------------------------------------------------------ the card protocol
def protocol_lines(host):
    """The box's protocol, in order, as the manager runs it (docs/RELEASE-CHECKS.md's host table, the plan's
    mortar clause, tools/card_tests/p40_repeatability.py's P40 steps)."""
    h = ports.HOSTS[host]
    lines = [f"card protocol for {host} ({h['cards']}):",
             f"  1. claim:  {h['claim']}",
             f"  2. production off the cards: {h['prod']}"]
    if h.get("issues"):
        lines.append(f"     the ports this box grades: {h['issues']}")
    if h["clocks"]:
        lines.append(f"  3. clock lock: {h['clock_cmd']} lock   (the plan's clause: clock-locked; unlocked at "
                     f"the end)")
    else:
        lines.append("  3. no clock lock on this box - the figures carry the clock caveat (two clock states on "
                     "one card moved an unchanged binary's decode +-47% on paul's night-1 sweep)")
    lines.append(f"  4. the batch on its own port: {h['ports']}")
    lines.append("  5. production back, then the CLAIM line removed")
    return lines


def claim(host, what, status_path="/tmp/gpu-status"):
    """The box's claim (bench/hy4/run.py's shape: wait for the others' lines, append ours, remove it after).
    Only ever called by a real run - --dry-run never touches /tmp."""
    me = f"CLAIM card-138: {host} {what}"
    import fcntl
    lock = open("/tmp/card-138.lock", "w")
    fcntl.flock(lock, fcntl.LOCK_EX)
    p = Path(status_path)
    while True:
        lines = p.read_text().splitlines() if p.exists() else []
        other = [ln for ln in lines if ln.startswith(("CLAIM", "BUSY")) and not ln.startswith("CLAIM card-138:")]
        if not other:
            break
        print("waiting for:", other[0], flush=True)
        time.sleep(4)
    with p.open("a") as f:
        f.write(f"{me} {time.strftime('%Y-%m-%d %H:%M %Z')}\n")
    return lock, str(p)


def unclaim(status_path):
    p = Path(status_path)
    if p.exists():
        keep = [ln for ln in p.read_text().splitlines() if not ln.startswith("CLAIM card-138:")]
        p.write_text("\n".join(keep) + ("\n" if keep else ""))


def clocks(cmd, what):
    """llm-gpu-clocks lock / unlock (the plan's clause, mangonel).  A real-run step only."""
    if not cmd:
        return
    r = subprocess.run(cmd.split() + [what], capture_output=True, text=True)
    print(f"clocks {what}: rc {r.returncode} {r.stdout.strip()[:120]}{r.stderr.strip()[:120]}", flush=True)


# ------------------------------------------------------------------------------------------------ the config copy
def load_config(args, load, out):
    """The load's test copy of the run config under out/<load>/: cardrun's surgery (its own log, session
    folder and learned-state files, no api key, the port on the command line) plus the load's env and its
    config keys / engine flags.  The live config is only read.  Returns the copy's path."""
    d = out / "loads" / load.name
    d.mkdir(parents=True, exist_ok=True)
    tc_path, tc, used = cardrun.write_test_config(Path(args.config), d, args.port)
    env = dict(tc.get("env") or {})
    for k, v in load.env.items():
        env[k] = v
    if env:
        tc["env"] = env
    args_list = list(tc.get("args") or [])
    for flag, val in load.config_args:
        if flag in args_list:
            args_list[args_list.index(flag) + 1] = val
        else:
            args_list += [flag, val]
    tc["args"] = args_list
    for k, v in load.config_keys.items():
        tc[k] = v
    tc_path.write_text(json.dumps(tc, indent=1), encoding="utf-8")
    return tc_path, tc, used


# ------------------------------------------------------------------------------------------------ one load
def run_load(args, load, out, python):
    """One load: the server up on its own port with the load's env, the arms through it, the server down.
    Returns the load's record (the arms' figures, the wall time, the budget verdict)."""
    tc_path, tc, used = load_config(args, load, out)
    srv = cardrun.CardServer(tc_path, args.port, out / "loads" / load.name, python=python)
    t0 = time.time()
    rec = {"load": load.name, "kind": load.kind, "env": load.env, "load_ports": load.ports,
           "config": str(tc_path), "exe": used, "arms": [], "notes": []}
    try:
        srv.start()
        srv.wait_ready(timeout_s=args.load_timeout)
        rec["load_s"] = round(time.time() - t0, 1)
        prompts = arms.build_prompts(srv, args.port)
        names = [a["name"] for a in selected_arms(args)]
        why = context_check(args.port, prompts, names)
        if why:
            rec["notes"].append(why)
            raise SystemExit(why)
        for rep in range(args.reps):
            for a in arms.run_arms(names, args.port, prompts, max_new_of=max_new_of,
                                   rotate=rep, timeout=args.arm_timeout):
                rec["arms"].append(a)
                note = arms.budget_check(a.get("wall_s") or 0, args.max_arm_s,
                                         f"arm {a['arm']} of load {load.name}")
                if note:
                    rec["notes"].append(note)
        rec["wall_s"] = round(time.time() - t0, 1)
        note = arms.budget_check(rec["wall_s"], args.max_min * 60, f"load {load.name}")
        if note:
            rec["notes"].append(note)
    finally:
        srv.stop()
    return rec


def run_kl(args, out, rows, python):
    """The KL gate for the ports that do not claim byte-equal answers: tools/qfn/kl.py's own build/run/compare,
    one pair of runs per port (the config as given, and a copy with that port's switch on).  The gate needs
    the lead's prompt set and a card, so it is printed with --dry-run and run only with --kl; a failure here
    is reported and never fatal - the batch's speed and agreement figures stand either way, and the KL is the
    quality gate, not this batch's."""
    non_exact = [p for p in rows if p.get("exact") is False]
    if not non_exact:
        return
    py = python or sys.executable
    set_path = out / "kl-set.json"
    for p in non_exact:
        d = out / "kl" / p["name"]
        d.mkdir(parents=True, exist_ok=True)
        cfg = json.loads(Path(args.config).read_text(encoding="utf-8"))
        if p.get("switch"):
            cfg.setdefault("env", {})[p["switch"]] = p["on"]
        elif p.get("config_keys"):
            cfg.update(p["config_keys"])
        on_cfg = d / "config-on.json"
        on_cfg.write_text(json.dumps(cfg, indent=1), encoding="utf-8")
        cmds = arms.kl_commands(args.config, str(on_cfg), str(set_path), str(d), py)
        if set_path.is_file():
            cmds = cmds[1:]
        for line in cmds:
            print("KL: " + line, flush=True)
            r = subprocess.run(line, shell=True, capture_output=True, text=True)
            text = (r.stdout or "") + (r.stderr or "")
            if text.strip():
                print(text.strip()[-2000:], flush=True)
            if r.returncode != 0:
                print(f"KL: rc {r.returncode} - the gate stopped here; the speed and agreement figures stand",
                      flush=True)
                return


def context_check(port, prompts, arm_names):
    """'' when every arm's prompt fits the context the server reports, the reason when one does not - said
    BEFORE the request is sent (cardrun.context_guard's rule: raise --ctx / --max-context, never shrink it; a
    prompt that is truncated answers about something else and the figure would be a lie).  The count and the
    limit are the server's own (/tokenize: the same template and tokenizer the request itself uses)."""
    for name in arm_names:
        msgs = {"chats2": [prompts["chat1"], prompts["chat2"]],
                "resumed": [prompts["resumed1"]]}.get(name, [prompts.get(name) or prompts["decode512"]])
        max_new = max_new_of(name)
        for m in msgs:
            try:
                n, max_model_len = cardrun.tokenize_count(port, m)
            except Exception as e:
                return f"the server's /tokenize did not answer for the {name} prompt ({e}): the batch will not " \
                       f"send a prompt whose size it could not count"
            if not max_model_len:
                continue
            why = cardrun.context_guard(max_model_len, n, max_new)
            if why:
                return f"arm {name}: {why}"
    return ""


def max_new_of(name):
    return next(a["max_new"] for a in arms.ARMS if a["name"] == name)


# ------------------------------------------------------------------------------------------------ the figures
def load_figures(rec):
    """One load's arms folded into {arm: record} (the chats2 pair keeps both requests, the resumed arm keeps
    its second turn - the TTFT's source)."""
    out = {}
    for a in rec.get("arms", []):
        if a["arm"] == "chats2":
            for i, r in enumerate(a.get("requests") or []):
                out[f"chats2-{i + 1}"] = r
            out["chats2-total"] = {"total_tps": a.get("total_tps"), "total_tokens": a.get("total_tokens"),
                                   "wall_s": a.get("wall_s")}
        elif a["arm"] == "resumed":
            out["resumed"] = a.get("turn2") or {}
            out["resumed-turn1"] = a.get("turn1") or {}
        else:
            out[a["arm"]] = a.get("request") or {}
    return out


def port_figure(base_fig, on_fig, port):
    """One port's figures over its two arms: the off arm from the baseline load, the on arm from the load that
    carries it switched on, the exactness over the arms both carry, and the decode's delta."""
    if base_fig is None or on_fig is None:
        return None
    off = {"decode_tps": (base_fig.get("decode512") or {}).get("decode_tps"),
           "read8k_tps": (base_fig.get("read8k") or {}).get("read_tps"),
           "read32k_tps": (base_fig.get("read32k") or {}).get("read_tps"),
           "ttft_ms": (base_fig.get("resumed") or {}).get("ttft_ms")}
    on = {"decode_tps": (on_fig.get("decode512") or {}).get("decode_tps"),
          "read8k_tps": (on_fig.get("read8k") or {}).get("read_tps"),
          "read32k_tps": (on_fig.get("read32k") or {}).get("read_tps"),
          "ttft_ms": (on_fig.get("resumed") or {}).get("ttft_ms"),
          "chats_total_tps": (on_fig.get("chats2-total") or {}).get("total_tps")}
    ex = arms.exactness({k: v for k, v in base_fig.items() if k != "chats2-total"},
                        {k: v for k, v in on_fig.items() if k != "chats2-total"})
    fig = {"off": off, "on": on, "identical": ex["identical"], "differs": ex["differs"],
           "decode_delta": table.delta_pct(off["decode_tps"], on["decode_tps"]),
           "first_diff": (ex["differs"][0].get("arm") + ": " + ex["differs"][0].get("off_at", "")[:20]
                          + " vs " + ex["differs"][0].get("on_at", "")[:20]) if ex["differs"] else None}
    return fig


# ------------------------------------------------------------------------------------------------ the run
def selected_arms(args):
    """The arms this run measures (--arms scopes them; the default is the plan's whole list)."""
    if not args.arms:
        return list(arms.ARMS)
    want = [a.strip() for a in args.arms.split(",") if a.strip()]
    unknown = [w for w in want if w not in arms.ARM_NAMES]
    if unknown:
        raise SystemExit(f"--arms names {', '.join(unknown)}, which are not arms (try: "
                         + ", ".join(arms.ARM_NAMES) + ")")
    return [a for a in arms.ARMS if a["name"] in want]


def estimate(schedule, reps, arm_list):
    """The dry run's time estimate: a load's seconds x the loads, against the plan's five minutes."""
    per_load = EST_LOAD_S + sum(EST_ARM_S.get(a["name"], 30.0) for a in arm_list) * reps
    total = per_load * len(schedule)
    over = [ld.name for ld in schedule if per_load > MAX_MIN_DEFAULT * 60]
    return per_load, total, over


def main(argv=None) -> int:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0],
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--host", required=True, choices=sorted(ports.HOSTS),
                    help="the box: mangonel (4x T4, CUDA sm_75), mortar (RX 9070 XT, HIP gfx1201), "
                         "p40 (Paul's Tesla P40, sm_61 - issues #14/#15)")
    ap.add_argument("--config", help="the beta install's run config JSON (read-only; the test copy moves "
                                     "under --out)")
    ap.add_argument("--exe", help="the engine build: a full path, or a build folder the config's exe is "
                                  "looked up in (SAGUARO_TEST_EXE, as every other card tool takes it)")
    ap.add_argument("--install", help="the install the batch measures: the folder that holds serve/ and the "
                                      "run config (the server is started from it, and cardrun's state guards "
                                      "read it).  Default: the tree this script lives in - so a copy of this "
                                      "folder inside the beta install measures the install, and a run from a "
                                      "dev tree with --exe pointing at the install's engine measures that")
    ap.add_argument("--out", help="the run's folder (default scratch/card-138-<host>)")
    ap.add_argument("--port", type=int, default=8091, help="the batch's own port (default 8091; never "
                                                           "production's, and on mortar 8091 and up)")
    ap.add_argument("--reps", type=int, default=1, help="the arms' repetitions per load (default 1)")
    ap.add_argument("--arms", help="comma-separated arm names to run (default all: "
                                   + ",".join(arms.ARM_NAMES) + ").  Scope it when one arm cannot fit the "
                                   "plan's five minutes on the box - on a P40 the 32K read alone can")
    ap.add_argument("--pack", type=int, default=1, help="switches set at once per load for the ports the "
                                                        "table marks independent (default 1: every A/B clean)")
    ap.add_argument("--max-min", type=float, default=MAX_MIN_DEFAULT,
                    help="the plan's per-run budget in minutes (default 5); a load or arm past it is marked")
    ap.add_argument("--max-arm-s", type=float, default=300.0,
                    help="one request's budget in seconds (default 300 = the plan's five minutes)")
    ap.add_argument("--band", type=float, default=2.0, help="the verdict's neutral band, percent (default 2)")
    ap.add_argument("--only", help="comma-separated port names to keep")
    ap.add_argument("--except", dest="except_", help="comma-separated port names to drop")
    ap.add_argument("--gpu", type=int, default=1, help="Paul's box: the one card (default 1 - never GPU 0)")
    ap.add_argument("--python", help="the python that runs serve.server (default: this one; the beta "
                                     "install's venv on the card boxes)")
    ap.add_argument("--load-timeout", type=int, default=1800, help="the model load's wait, seconds")
    ap.add_argument("--arm-timeout", type=int, default=1800, help="one request's wait, seconds")
    ap.add_argument("--no-claim", action="store_true", help="skip the /tmp/gpu-status claim (a queue that "
                                                            "holds the cards' claim itself)")
    ap.add_argument("--no-clocks", action="store_true", help="skip the clock lock (the figures then carry the "
                                                             "clock caveat)")
    ap.add_argument("--kl", action="store_true", help="run the KL gate's tools/qfn/kl.py lines for the ports "
                                                      "that do not claim exact (they need the lead's prompt "
                                                      "set; printed otherwise)")
    ap.add_argument("--results", help="a results file to update with this host's table")
    ap.add_argument("--dry-run", action="store_true", help="print the plan; run nothing")
    args = ap.parse_args(argv)

    host = args.host
    if args.install:
        # the server is started from the install (cardrun's cwd and its state guards read cardrun.ROOT), so
        # a batch run from a dev tree against the beta install points this at the install
        cardrun.ROOT = Path(args.install).resolve()
    out = Path(args.out) if args.out else Path("scratch") / f"card-138-{host}"
    only = {t.strip() for t in args.only.split(",")} if args.only else None
    drop = {t.strip() for t in args.except_.split(",")} if args.except_ else set()
    rows = ports.in_scope(host, only, drop)
    schedule = ports.loads(host, rows, args.pack, args.reps)

    print(f"card-138: host={host}  {ports.HOSTS[host]['cards']}")
    print(f"config={args.config or '(owed)'}  exe={args.exe or os.environ.get('SAGUARO_TEST_EXE') or '(owed)'}"
          f"  install={cardrun.ROOT}  out={out}  port={args.port}  reps={args.reps}  pack={args.pack}")
    print()
    for ln in protocol_lines(host):
        print(ln)
    print()

    cfg = {}
    if args.config and Path(args.config).is_file():
        cfg = json.loads(Path(args.config).read_text(encoding="utf-8"))
    if cfg:
        print(f"the config's engine: {Path(str(cfg.get('exe', ''))).name or '?'} "
              f"(family {cardrun.family_of(cfg)}), gpu={cfg.get('gpu')!r}, port={cfg.get('port')!r}")
        carried = {k: v for k, v in (cfg.get("env") or {}).items() if k.startswith("SAGUARO_")}
        if carried:
            print("the config's own SAGUARO_* env (the baseline's explicit off values OVERRIDE these):")
            for k, v in sorted(carried.items()):
                print(f"  {k}={v}")
    print()

    owed_list = owed(args)
    if owed_list:
        print("owed:")
        for o in owed_list:
            print(f"  {o}")
        print()

    print(f"schedule: {len(schedule)} loads")
    for ld in schedule:
        print(f"  {ld.name}")
        print(f"    env: {ld.env_text()}")
        if ld.config_keys or ld.config_args:
            print(f"    config: keys {ld.config_keys or {}} args {ld.config_args or []}")
        print(f"    carries: {', '.join(ld.ports) or '-'}")
    print()

    per_load, total, over = estimate(schedule, args.reps, selected_arms(args))
    print(f"estimate: ~{per_load / 60:.1f} min per load (the model load ~{EST_LOAD_S / 60:.1f} min ASSUMED + "
          f"the arms ~{sum(EST_ARM_S.get(a['name'], 30.0) for a in selected_arms(args)) * args.reps:.0f} s from "
          f"docs/BENCHMARKS.md's own card rows), ~{total / 60:.1f} min for the batch"
          + (f"; OVER the plan's {MAX_MIN_DEFAULT:.0f} min per run: {', '.join(over)} - scope it with --arms "
             f"(one request's own budget is --max-arm-s, {args.max_arm_s:.0f} s)" if over else ""))
    print(f"arms per load: {', '.join(a['name'] for a in selected_arms(args))} (rotated per rep)")
    print()

    non_exact = [p for p in rows if p.get("exact") is False]
    if non_exact:
        py = args.python or sys.executable
        set_path = out / "kl-set.json"
        print("the KL gate (the ports that do not claim byte-equal answers; --kl runs these):")
        for p in non_exact:
            d = out / "kl" / p["name"]
            on_cfg = d / "config-on.json"
            what = p.get("switch") or p.get("config_keys") or p.get("config_args")
            print(f"  {p['name']}: base = {args.config}; on = the same config with {what} set -> {on_cfg}")
            cmds = arms.kl_commands(args.config, str(on_cfg), str(set_path), str(d), py)
            if set_path.is_file():
                cmds = cmds[1:]
            for c in cmds:
                print(f"    {c}")
        print("  the gate needs the lead's prompt set and a card; its words decide, this batch's speed and "
              "agreement figures stand either way")
        print()

    planned = [(p, None, "") for p in rows]
    print(table.render(host, planned, args.band,
                       title="# card-138 on %s - PLANNED (dry run: nothing measured yet)" % host,
                       planned=True))

    if args.dry_run:
        print("dry-run: nothing built, nothing run, no card touched, no /tmp written, no clock command.")
        print("a real run would, in this order:")
        if not args.no_claim:
            print("  claim the cards (the /tmp/gpu-status line above), then production off them")
        if not args.no_clocks and ports.HOSTS[host]["clocks"]:
            print(f"  {ports.HOSTS[host]['clock_cmd']} lock")
        for ld in schedule:
            print(f"  load {ld.name}: the test copy of the config with {ld.env_text()}, serve.server up on "
                  f":{args.port}, the {len(selected_arms(args))} arms through it x{args.reps}, then down")
        if args.kl:
            print("  the KL gate's kl.py lines for the ports that do not claim exact (--kl)")
        if not args.no_clocks and ports.HOSTS[host]["clocks"]:
            print(f"  {ports.HOSTS[host]['clock_cmd']} unlock")
        print("  production back, the CLAIM line removed, the table and the keep/drop lines printed")
        return 0

    if owed_list:
        return 2
    if not Path(args.config).is_file():
        raise SystemExit(f"no such config: {args.config}")
    out_not_in_install(out)
    port_guard(args, cfg)
    gpu_guard(cfg, host, args.gpu)
    held = cardrun.port_pids(args.port)
    if held:
        raise SystemExit(f"port {args.port} is held by {held} - stop it or pick another (--port)")
    out.mkdir(parents=True, exist_ok=True)
    if args.exe:
        os.environ["SAGUARO_TEST_EXE"] = args.exe     # cardrun.test_exe's own knob: a path or a build folder

    lock = status = None
    if not args.no_claim:
        lock, status = claim(host, args.config or "batch")
    if not args.no_clocks and ports.HOSTS[host]["clocks"]:
        clocks(ports.HOSTS[host]["clock_cmd"], "lock")

    results = {"host": host, "config": args.config, "exe": args.exe or os.environ.get("SAGUARO_TEST_EXE"),
               "port": args.port, "reps": args.reps, "pack": args.pack, "loads": []}
    figures = {}
    try:
        for ld in schedule:
            print(f"load {ld.name}: {ld.env_text()} ...", flush=True)
            rec = run_load(args, ld, out, args.python)
            results["loads"].append(rec)
            for n in rec["notes"]:
                print("  " + n, flush=True)
            (out / "loads" / ld.name / "record.json").write_text(json.dumps(rec, indent=1), encoding="utf-8")
    finally:
        if not args.no_clocks and ports.HOSTS[host]["clocks"]:
            clocks(ports.HOSTS[host]["clock_cmd"], "unlock")
        if status:
            unclaim(status)
        if lock is not None:
            lock.close()

    by_load = {r["load"]: load_figures(r) for r in results["loads"]}
    base = by_load.get("baseline")
    for p in rows:
        if p.get("read_at") == "none":
            continue
        on_load = next((ld for ld in schedule if p["name"] in ld.ports and ld.kind in ("on", "config")), None)
        on_fig = by_load.get(on_load.name) if on_load else None
        figures[p["name"]] = port_figure(base, on_fig, p)
    if args.kl:
        run_kl(args, out, rows, args.python)

    (out / "results.json").write_text(json.dumps({"host": host, "loads": results["loads"],
                                                  "figures": figures}, indent=1), encoding="utf-8")
    text = table.render(host, [(p, figures.get(p["name"]), "") for p in rows], args.band)
    print()
    print(text)
    if args.results:
        print("updated", table.update_results(args.results, text))
    print(f"results: {out / 'results.json'}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
#!/usr/bin/env python3
"""tools/card_tests/dspark1214_arms.py - the 1214 DSpark drafter's card arms as a tool (PLAN-ds4-dspark-1214-cal's
item 4): on one DeepSeek-V4.1-Flash-1214 config, 1 / 2 / 4 concurrent chats with drafting OFF and ON, the acceptance
rate and the decode speed out of the engine's own log lines - the arm that answers whether the 1214 dflash drafter
pays on the box (1017's GSQ pack ran its own DSpark at SAGUARO_DS4_DRAFT_VRAM=32 / SAGUARO_DS4_DRAFT_COST=1, solo
+12..40 %; 1214 solo without its drafter is -28 % vs 1017's).

    ./tools/card_tests/dspark1214_arms.py CONFIG --port 8091 [--max-tokens 256] [--parallel-list 1,2,4]
                                                 [--drafting-list off,on] [--draft-env K=V ...]
                                                 [--out scratch/dspark1214-arms]

One arm = one server start (the engine's --parallel and --dspark are read at start): a test copy of the config
(cardrun: its own log and slot folder, no api_key, the TEST build's exe when SAGUARO_TEST_EXE names one) with
--parallel <N> and --dspark <off|none|on> set, asked N concurrent single-turn chats (greedy, the config's own
sampling aside), then stopped.  The engine's log gives the figures (src/ds4/ds4_main.cpp):

  * the DONE lines - generated tokens, prompt / decode ms, finish, drafts accepted / offered (with --parallel the
    rid leads the line; the DP line splits DSpark's own drafts from the prompt-lookup's);
  * the per-request "drafts X of Y kept (DSpark A of B)" line (the single path);
  * with SAGUARO_DS4_DRAFT_VRAM set: the load's "DSpark block N: M of its 128 experts' slots in VRAM, at most ..."
    line and each request's "drafter experts: X picks, Y of them on the CPU lane" line;
  * the "VRAM dev=... drafter=<bytes>" panel figures;
  * and the refusal to watch for: "--dspark on, but this pack has no DSpark drafter blocks (mtp.* tensors)".

PASS (one line): every arm answered its chats to a natural stop; every ON arm loaded and actually drafted (DSpark
drafts offered above 0, no no-drafter warning); every OFF arm offered no DSpark drafts (the prompt lookup's own
drafts, --suffix-draft, may ride along and are told apart).  The tok/s, the acceptance (DSpark accepted / offered),
the answers' agreement across the OFF/ON pair (a drafter only proposes - a near-tie can still take another word,
the DeepSeek drafter's own note) and the drafter's VRAM / CPU-lane figures ride along as the evidence; whether the
drafter WINS is the number the manager reads, not a gate here.

The drafter's keys (--draft-env) go to BOTH arms of the pair, so the pair differs by --dspark alone:
SAGUARO_DS4_DRAFT_VRAM (the most VRAM experts each block keeps - 1017's GSQ precedent: 32) and
SAGUARO_DS4_DRAFT_COST (1: the window by the measured cost of its rows).  The geometry (block 5, markov rank 256,
128 experts top 3, target layers 37-39) is the pack's own (ds4.txt), not an arm key - tools/ds4/drafter_vram.py
prints the drafter's VRAM budget from dspark.json before the arm runs.
"""
from __future__ import annotations

import json
import re
import sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import cardrun                     # noqa: E402

# the chats: short, distinct, greedy - the same asked of every arm (the acceptance is over all of them)
CHATS = ["In two sentences, what does a graphics card's VRAM do, and why does a large language model care?",
         "List three differences between RAM and VRAM, one sentence each.",
         "Write a haiku about a busy server rack, then name one thing an operator should check first."]

DONE_RE = re.compile(r"^DONE\b")
DP_RE = re.compile(r"^DP (-?\d+) kept=(\d+) offered=(\d+) ds_kept=(\d+) ds_offered=(\d+) "
                   r"lk_kept=(\d+) lk_offered=(\d+) rounds=(\d+)")
KEPT_RE = re.compile(r"drafts (\d+) of (\d+) kept \(DSpark (\d+) of (\d+)\)")
CAP_RE = re.compile(r"DSpark block (\d+): (\d+) of its (\d+) experts' slots in VRAM, at most (\d+)")
CPU_LANE_RE = re.compile(r"drafter experts: (\d+) picks, (\d+) of them on the CPU lane")
VRAM_RE = re.compile(r"VRAM dev=(\d+) pci=\S+ total=(\d+) free=(\d+) .*?drafter=(\d+)")
NO_DRAFTER = "no DSpark drafter blocks"


def set_arm_args(args: list, par: int, mode: str) -> list:
    """The arm's args from the config's: --parallel and --dspark replaced (appended when absent)."""
    out = list(args)
    for flag, value in (("--parallel", str(par)), ("--dspark", mode)):
        if flag in out[:-1]:
            out[out.index(flag) + 1] = value
        else:
            out += [flag, value]
    return out


def parse_facts(engine_log: str, answers: list) -> dict:
    """The engine's own numbers for one arm, out of its log: the DONE lines (with --parallel the rid leads, and the
    DP line splits DSpark's drafts from the lookup's), the per-request kept line, the DRAFT_VRAM figures, the
    per-device VRAM panel and the no-drafter refusal.  A recorded log and a list of (text, finish) is what the CPU
    test feeds this, so the verdict is pinned by the snippets, not a live engine."""
    gen = dec_ms = accepted = offered = done = 0
    finishes = []
    ds_kept = ds_offered = lk_offered = 0
    dp_seen = kept_seen = False
    caps, picks, cpu = [], 0, 0
    vram = {}
    for line in engine_log.splitlines():
        if DONE_RE.match(line):
            f = line.split()[1:]
            if len(f) == 11:                       # (--parallel: the rid leads; src/ds4/ds4_main.cpp:2915)
                f = f[1:]
            if len(f) < 10:
                continue
            done += 1
            gen += int(f[0])
            try:
                dec_ms += float(f[3])
            except ValueError:
                pass
            finishes.append(f[4])
            accepted += int(f[5])
            offered += int(f[6])
        m = DP_RE.match(line)
        if m:
            dp_seen = True
            ds_kept += int(m.group(4))
            ds_offered += int(m.group(5))
            lk_offered += int(m.group(7))
        m = KEPT_RE.search(line)
        if m:
            kept_seen = True
            ds_kept += int(m.group(3))
            ds_offered += int(m.group(4))
        m = CAP_RE.search(line)
        if m:
            caps.append((int(m.group(1)), int(m.group(2)), int(m.group(3)), int(m.group(4))))
        m = CPU_LANE_RE.search(line)
        if m:
            picks += int(m.group(1))
            cpu += int(m.group(2))
        m = VRAM_RE.search(line)
        if m:
            vram[int(m.group(1))] = {"total": int(m.group(2)), "free": int(m.group(3)), "drafter": int(m.group(4))}
    # DSpark's own drafts: the split where the engine gave one, the DONE totals where it did not
    if dp_seen or kept_seen:
        ds_acc, ds_off = ds_kept, ds_offered
    else:
        ds_acc, ds_off = accepted, offered
    return {"generated": gen, "decode_ms": dec_ms, "done_lines": done, "finishes": finishes,
            "accepted": accepted, "offered": offered, "ds_accepted": ds_acc, "ds_offered": ds_off,
            "lk_offered": lk_offered, "caps": caps, "draft_picks": picks, "cpu_lane": cpu, "vram": vram,
            "no_drafter": NO_DRAFTER in engine_log,
            "answers": [a for a, _ in answers],
            "answered": bool(answers) and all(a.strip() for a, _ in answers)
                         and all(f == "stop" for f in finishes) and done >= len(answers)}


def tok_s(facts: dict) -> float | None:
    """Decode tokens/s from the arm's DONE totals; None when the engine reported no decode time."""
    if facts.get("decode_ms", 0) and facts.get("generated", 0):
        return facts["generated"] / (facts["decode_ms"] / 1000.0)
    return None


def acceptance(facts: dict) -> str:
    o, a = facts["ds_offered"], facts["ds_accepted"]
    return "%d/%d (%.0f%%)" % (a, o, 100.0 * a / o) if o else "none offered"


def arm_facts_line(tag: str, facts: dict) -> str:
    ts = tok_s(facts)
    vram = sum(v["drafter"] for v in facts["vram"].values())
    return (f"{tag}: drafts {acceptance(facts)} "
            f"{(f'{ts:.1f} tok/s' if ts is not None else 'no tok/s')}"
            + (f", drafter VRAM {vram / 1e6:.0f} MB" if vram else "")
            + (f", {facts['cpu_lane']} of {facts['draft_picks']} drafter picks on the CPU lane" if facts["draft_picks"] else ""))


def run_arm(name: str, cfg: dict, out: Path, port: int, exe: str, max_tokens: int, par: int, mode: str,
            draft_env: list) -> dict:
    """One arm: a test copy of `cfg` with --parallel / --dspark (and the drafter's keys on both arms) set, on
    `port`, asked `par` concurrent chats greedily; returns its parse_facts (raises on a dead load)."""
    arm_out = out / name
    tc = cardrun.test_config(cfg, arm_out, port, exe=exe)
    tc["args"] = set_arm_args(tc.get("args") or [], par, mode)
    if draft_env:
        env = dict(tc.get("env") or {})
        for kv in draft_env:
            k, _, v = kv.partition("=")
            if k:
                env[k] = v
        tc["env"] = env
    arm_out.mkdir(parents=True, exist_ok=True)
    cfg_path = arm_out / "config.json"
    cfg_path.write_text(json.dumps(tc, indent=1), encoding="utf-8")
    mc = 32768
    for flag in ("--max-context", "--ctx"):
        if flag in (tc.get("args") or [])[:-1]:
            try:
                mc = int(tc["args"][tc["args"].index(flag) + 1])
            except (ValueError, IndexError):
                pass                      # (the config's own bad shape: the engine's words, as cardrun's)
    srv = cardrun.CardServer(cfg_path, port, arm_out)
    try:
        srv.start()
        srv.wait_ready()
        model = cardrun.model_id(port)
        bodies = []
        for i in range(par):
            text = CHATS[i % len(CHATS)]
            pc, _ = cardrun.tokenize_count(port, [{"role": "user", "content": text}])
            why = cardrun.context_guard(mc, pc, max_tokens)
            if why:
                raise RuntimeError(f"{name}: {why}")
            bodies.append({"model": model, "temperature": 0, "max_tokens": max_tokens,
                           "messages": [{"role": "user", "content": text}]})
        with ThreadPoolExecutor(max_workers=par) as pool:      # (the N concurrent chats the engine's --parallel serves)
            replies = list(pool.map(lambda b: cardrun.ask(port, b), bodies))
        answers = [cardrun.answer_of(r)[:2] for r in replies]
        return parse_facts(srv.read_engine_log(), answers)
    finally:
        srv.stop()


def grade(results: dict, pars: list, modes: list) -> tuple:
    """(ok, the table's lines) over the arms: every arm answered, every ON arm loaded and drafted, every OFF arm
    offered no DSpark drafts.  The speeds, the acceptance and the pairs' answer agreement ride along."""
    bad, lines = [], []
    for par in pars:
        off, on = results.get((par, "off")), results.get((par, "on"))
        for tag, f in ((f"p{par} off", off), (f"p{par} on", on)):
            if f is None:
                bad.append(f"{tag}: the arm did not run")
                continue
            if not f["answered"]:
                bad.append(f"{tag}: did not answer its chats to a natural stop")
        if on is not None:
            if on["no_drafter"]:
                bad.append(f"p{par} on: the engine refused the drafter (no mtp.* blocks in the pack) - check the "
                           f"pack was built with --drafter")
            if on["ds_offered"] <= 0:
                bad.append(f"p{par} on: no DSpark drafts offered - the drafter loaded but never proposed")
        if off is not None and off["ds_offered"] > 0:
            bad.append(f"p{par} off: DSpark drafts offered with --dspark off - the two arms are the same run")
        if off is not None and on is not None and off["answered"] and on["answered"]:
            same = off["answers"] == on["answers"]
            lines.append(f"p{par}: " + arm_facts_line("off", off) + "  |  " + arm_facts_line("on ", on) +
                         f"  |  answers {'match' if same else 'differ (a near-tie can: the model verifies)'}")
        else:
            for tag, f in ((f"p{par} off", off), (f"p{par} on", on)):
                if f is not None:
                    lines.append(f"{tag}: " + arm_facts_line(tag, f))
    return (not bad, ("; ".join(bad) + " || " + " ;; ".join(lines)) if bad else " ;; ".join(lines))


def main(argv: list) -> int:
    a = cardrun.parse_common("dspark1214-arms", argv, desc=__doc__, extra=[
        (["--max-tokens"], {"type": int, "default": 256, "help": "each chat's answer cap"}),
        (["--parallel-list"], {"default": "1,2,4", "help": "the concurrent-chat counts (comma-separated)"}),
        (["--drafting-list"], {"default": "off,on", "help": "the arms' --dspark values (comma-separated)"}),
        (["--draft-env"], {"nargs": "*", "default": [], "metavar": "K=V",
                           "help": "the drafter's env keys on BOTH arms of a pair (SAGUARO_DS4_DRAFT_VRAM=32 "
                                   "SAGUARO_DS4_DRAFT_COST=1 - 1017's GSQ precedent)"})
    ])
    out = Path(a.out)
    if str(out) in ("", ".", ".."):
        print("--out wants a dedicated folder, not '%s'" % a.out, file=sys.stderr)
        return 2
    try:
        cfg = json.loads(Path(a.config).read_text(encoding="utf-8"))
        if cardrun.family_of(cfg) != "deepseek":
            raise ValueError(f"this arm is for the DeepSeek (maya-ds4 / saguaro-ds4) engine; {a.config} is "
                             f"{cardrun.family_of(cfg)}")
        exe = cardrun.test_exe(cfg)
        pars = [int(x) for x in a.parallel_list.split(",") if x.strip()]
        modes = [x.strip() for x in a.drafting_list.split(",") if x.strip()]
        if not pars or not modes:
            raise ValueError("--parallel-list / --drafting-list name no arms")
        print(f"dspark1214-arms: config {a.config} on :{a.port}, exe {exe}, arms {pars} x {modes}, "
              f"draft-env {a.draft_env or 'none'}, out {out}", flush=True)
        results = {}
        for par in pars:
            for mode in modes:
                name = f"p{par}-{mode}"
                print(f"dspark1214-arms: starting the {name} arm ...", flush=True)
                results[(par, mode)] = run_arm(name, cfg, out, a.port, exe, a.max_tokens, par, mode, a.draft_env)
    except Exception as e:
        return cardrun.verdict(False, f"{type(e).__name__}: {e}")
    ok, line = grade(results, pars, modes)
    return cardrun.verdict(ok, line)


if __name__ == "__main__":
    sys.exit(main(sys.argv))
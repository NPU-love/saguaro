# REPORT-p3-exit-gate-kit.md

PLAN-p3-exit-gate-kit.md, carried out on base int-14d (dc22ce06f7). The plan: scripts that run P3's card exit
on every host, so the 1.4.0 exit is test time, not setup time. Done: `tools/p3_exit.py` + its CPU unit tests;
never run on cards (the plan forbids it - the GPU runs are listed below for the manager).

## 1. What changed

Two new files, nothing existing touched:

- **tools/p3_exit.py** (new, 598 lines) - the P3 exit as one entry per host. The plan's tiebreaker ("write
  tools/p3_exit.py or extend release_gate with a --p3-exit profile - pick the smaller change") settled on the
  separate tool: release_gate.py is 2,226 lines whose steps are pinned as text by tools/test_release_gate.py,
  and every check the plan names already has a builder there or in tools/gate/ - the smaller change is a tool
  that CALLS them (the house rule: called, never copied), not a ninth profile inside it.
  - The checks, per the plan's P3 Exit list (ref/PLAN-migration.md's P3 "Exit" + ref/CARD-TESTS.md's host
    rules), in run order, every host: **gs** (tools/gate/run.py --gate GS: clean build + tree stamp, no Turbo,
    the claim, the clock lock - first, so no number below can come from a build that is not clean or not of
    this tree), **gm** (release_gate's long-ctx step: every production engine the install carries, its own
    config per engine, 200K grown, max_context from the per-release saved file, a restore of each from disk,
    two long at once - the refusal/truncation parsing is release_gate's own), **g1** (gate G1, the fixed
    greedy prompt set), **g3** (gate G3 against --g3-baseline - the TIMING check), **g3-metrics** (the plan's
    hard rule off the RUNNING install's /metrics: `saguaro_grow_stall_total` MUST be 0; the step host seconds
    per class recorded; `saguaro_quiet_wait_seconds` / `saguaro_return_after_give_total` recorded when the
    build reports them), **g4** (gate G4's behaviour steps - mortar-pressure rides on mortar), **g4-saves**
    (release_gate's restart-saves: save -> restart -> restore with pictures), **g4-smoke** (release_gate's
    served-smoke: answer/stream/thinking/tool/parallel/drafting), **step-overhead** (ctest
    -R '^step_overhead$' - the PERF-9 budget's CI micro-benchmark, CPU only; a Release-only target, so a
    build without it fails the check naming --build-dir). On the Mac only: **mu1-reconcile** and
    **arena-regrow** (PLAN-migration P3 items 15/18; no tool in this tree runs them - --mac-scenario names
    the manager's script, run as `bash <script> <name>`, its exit code the verdict; without it both are
    NOT-RUN with the pointer and the Mac's verdict is INCOMPLETE, not PASS).
  - The card protocol is release_gate's, per the plan ("copy how release_gate does it"): around every check
    that loads a model the script claims the cards (a `CLAIM p3-exit-<host>: ...` line in the host's
    /tmp/gpu-status, under THIS run's tag so tools/gate/run.py's claim check reads this run's line, removed
    by the script's trap), holds the host's agents (mangonel: /tmp/mangonel.hold; Paul's box's agents run on
    mangonel and are held with /tmp/paul.hold there around each of its model checks - PAUL_HOLD's pattern),
    stops production once its own /metrics says nothing is in flight (release_gate's gate-inflight-check
    wait, never a stop that cuts an answer) and ALWAYS restores it (the trap): mangonel through llama-swap's
    unload (llama-swap itself never stopped), mortar the saguaro service only if it was active, Paul's box
    ONLY its production Qwen4 server process (never llama-swap's unload API), with GPU 1 re-checked right
    before the step and the VRAM check on GPU 1 only (GPU 0 is his own). The Mac is never wrapped with a
    production stop (ref/CARD-TESTS.md: its own gate runner, test copy beside ~/llm/saguaro); its scripts
    carry the claim line anyway so the gate's claim check reads.
  - The timing guard (the plan: "refuses to start a timing check unless the host's clock lock / hold / CLAIM
    rules are met"): before g3 the tool reads the host's facts over ssh (the card log, the clock state, - on
    Paul's box - GPU 1's used MiB) and a pure `timing_guard` refuses when a rule is not met, recording the
    check REFUSED with the reason instead of starting it: another run's CLAIM line (the cards are claimed);
    clocks unlocked OR unreadable on mangonel's 4x T4 (PERF-6; the clause does not apply on mortar's AMD -
    measured unlocked, noted per row - nor on Paul's single card nor the Mac); GPU 1 not idle or its use
    unreadable on Paul's box (idle only, GPU 1 only). The hold rule is not a refusal: the script establishes
    it (touch before, trap rm after), exactly as release_gate does, and the results file records it.
  - One results file per host (scratch/p3-exit/p3-exit-<host>.json): PASS / FAIL / REFUSED / NOT-RUN per
    check with the measured numbers (the gate's own result JSON after a marker for gs/g1/g3/g4; the /metrics
    body for g3-metrics; the step's tail for the rest). A FAIL stops the host's run (release_gate's rule);
    the rest are recorded NOT-RUN. The host verdict is PASS only when EVERY check passed - a check the tools
    cannot produce is not a pass (the g3 COVERAGE rule's shape); a REFUSED/NOT-RUN without any FAIL is
    INCOMPLETE. `--table` prints the recorded table; exit codes 0 PASS / 1 FAIL / 2 refused or INCOMPLETE.
  - The CLI refuses the production install as --beta and any host outside the four (the plan's hosts), and
    --dry-run prints every check's script (key-masked) and runs nothing.
- **tools/test_p3_exit.py** (new, 437 lines) - the plan's "unit tests on fakes for the pass/fail logic":
  36 tests, stdlib only, no ssh / no card / no server / nothing written outside a scratch temp dir. Pinned:
  the per-host check list and order; the missing inputs as NOT-RUN with their pointer; the card protocol per
  host (claim tag, trap removal, the Mac never wrapped, mangonel's hold + llama-swap unload, mortar's
  was-active guard, Paul's server-only stop + GPU-1 rules, step-overhead never wrapped); every generated
  script syntax-checked with `bash -n` (4 hosts x 3 knob sets); the timing guard's refusals one fake per
  rule; collect_facts reads only what the rules need; the /metrics verdict (stall != 0 fails, missing
  required key fails, the not-yet-emitted counters are notes, non-metrics bodies fail); the host verdict
  rules; parse_measured against trailing ssh noise; run_host on a fake ssh (clean run + results file with
  measured numbers, refused timing check never started while the run continues, Paul's hold around exactly
  its six model checks, the g3-metrics verdict applied to the body not the exit code); the table; the CLI
  refusals; --dry-run.

## 2. Tests run and their results (CPU only)

Run with /opt/llm/saguaro/.venv/bin/python (Python 3.13.5), one module, as the plan's unit tests:

| Module | Result |
|---|---|
| tools.test_p3_exit | 36 tests, **OK** (0 failures, 0 errors; the bash -n seat ran - bash is on this box) |

Plus, during development (not a suite run): `py_compile` on the tool, `--dry-run` / `--table` / the refusal
paths exercised by hand, and every generated script for all four hosts syntax-checked with `bash -n` (0 bad).
No GPU, no engine, no CUDA/HIP test binary, no nvidia-smi load: this job touched no card.

## 3. The exact command per host

Run from a checkout of this tree (the tool ssh's to the host and runs inside the beta install; the beta
install must be at the 1.4.0 candidate - the stock `--update --ref` first, as CB3 does). The G3 baseline is
the manager's pick (the plan: PERF-1 is always against the previous release; v1.3.10 shown):

```
# mangonel (4x T4 - the clock lock is enforced: `sudo -n llm-gpu-clocks lock` before, the guard refuses if
# the clocks are not locked or the state will not read)
/opt/llm/saguaro/.venv/bin/python tools/p3_exit.py mangonel --g3-baseline v1.3.10

# mortar (RX 9070 XT - measured unlocked, noted per row; the service is stopped only if it was active)
/opt/llm/saguaro/.venv/bin/python tools/p3_exit.py mortar --g3-baseline v1.3.10

# Paul (Tesla P40 - GPU 1 only, idle only: the guard refuses while GPU 1 shows another program holding it;
# his production Qwen4 server is stopped only if loaded, and only that process)
/opt/llm/saguaro/.venv/bin/python tools/p3_exit.py paul --g3-baseline v1.3.10

# the Mac (its own gate runner, low priority; the two MU scenarios need the manager's script - without it
# both are NOT-RUN and the Mac's verdict is INCOMPLETE)
/opt/llm/saguaro/.venv/bin/python tools/p3_exit.py mac --g3-baseline v1.3.10 \
    --mac-scenario <the scenario script on the Mac, run as `bash <script> <name>`>

# the plan, nothing run (any host): add --dry-run
# the recorded table:
/opt/llm/saguaro/.venv/bin/python tools/p3_exit.py --table
```

Knobs the plan's refs may want: `--config` (the host's run config; default the install's most recently
used), `--metrics-url`, `--key-file` (the production server's key for the in-flight wait), `--build-dir`
(step-overhead's build dir when it is not `build/`), `--port`, `--longctx-tokens/-timeout`, `--out`.

## 4. GPU / card tests owed to the manager (none run here)

- The full P3 exit on each of the four hosts with the commands above (every check loads a model or reads a
  counter off a running one): mangonel, mortar, Paul (idle window, GPU 1), the Mac.
- The Mac's MU-1 reconcile (Ledger vs phys_footprint within 256 MiB at load / after a 100K conversation /
  after a give-way / after a drop) and the MU-2 arena-regrow scenario (DESIGN-metal-unify 4; the reference
  is saguaro/q1-mac-arena-fill, not merged code) - the manager's scenario script, or the checks stay
  NOT-RUN and the Mac's verdict INCOMPLETE.
- The CB2 rows ref/CARD-TESTS.md names whose arms no tool measures yet (below, open question 2): the
  clock-locked G3 PERF-3 row by hand on mangonel (decode during a 65K read, lone chat after a neighbour,
  TTFT under load, resume, edits), the game-pressure run on mortar (mortar_pressure.sh is in gate G4 and
  rides along; the unloaded-model wait row is not), Paul's 1/2/4 decode + 8K read, the Mac's lone chat +
  2-total + turn-3 TTFT and GM at low memory.
- The step_overhead budget on a Release build of each host (the check fails naming --build-dir when the
  install's build dir has no such target - a Release-only seat).

## 5. Files

| File | What |
|---|---|
| tools/p3_exit.py | new - the P3 exit entry (checks, protocol, timing guard, /metrics verdict, results files, --table, --dry-run) |
| tools/test_p3_exit.py | new - the unit tests on fakes (36, OK) |
| REPORT-p3-exit-gate-kit.md | new - this report |

Commits: one per step (the tool; the tests; this report), named paths, no attribution lines, no push.

## 6. Open questions

1. **The two counters this tree does not emit.** CB2's G3 row names `saguaro_quiet_wait_seconds` and
   `saguaro_return_after_give_total` for reading; no engine in this tree emits either (grep: the tree
   mentions `saguaro_return_after_give_total` only in engines/qfn's evict_conversations comments as the
   counter's name). g3-metrics records them when present and treats their absence as a note, never a fail -
   if the exit requires the reads, the engine-side emit is an owed job, and the check then pins them.
2. **The G3 arms no tool measures.** g3.py's COVERAGE marks "32K read", "TTFT under load", "decode during
   a 65K read", "lone chat after a neighbour", "resume", "edits" as not-yet (the 32K read exists in
   needle_bench.py but beside a server the gate does not own). The kit runs the G3 compare gate, which
   reports its uncovered arms itself, and the plan's "G3 incl. decode during a 65K read and a lone chat at
   solo speed from every origin" therefore needs the CB2 hand rows (section 4) until a tool measures them -
   or a follow-up job extends the G3 module's coverage. The tool does not pass them silently.
3. **`saguaro_step_host_seconds` is the accumulated host seconds per class, not the per-step mean**
   (runtime/mem mem_worker.hpp's info_facts; the step count is not on /metrics). PERF-9's budget (<= 50 us
   at 16 rows) is therefore enforced by the step_overhead CI check (which scales its bar per host and fails
   at 2x), and the G3 read records the figures; a per-step mean on /metrics would need the engine to report
   the step count too.
4. **The G3 baseline** is the manager's pick (v1.3.10 shown; 1.3.11 or the last 1.3.x rc if that is the
   comparison the exit wants). The tool refuses to guess: without --g3-baseline, g3 is NOT-RUN.
5. **The Mac's scenario script** (--mac-scenario) does not exist in this tree - the MU-1/MU-2 scenarios'
   reference is the unmerged saguaro/q1-mac-arena-fill branch. The manager supplies it, or the Mac's
   verdict stays INCOMPLETE (which is the honest record: the exit is not proven without them).
6. **step_overhead on the installs**: the target is Release-only and lives in the top-level CMake seat;
   whether each host's beta build dir carries it is unverified (no card box was touched). If it does not,
   the check fails naming --build-dir and the budget rides with the CI job - the manager's call which the
   exit accepts.
7. **g4-saves / g4-smoke duplicate the CB3 release-gate round** on purpose (ARCH 15.1's G4 row names
   pictures and drafting; the kit keeps them so one command per host proves the whole exit). If the manager
   prefers the kit to skip them when the release gate just ran, the two checks are separable by name in
   the results - say so and they get a --skip flag.
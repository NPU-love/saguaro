# REPORT-p1-gate-fold - PLAN-p1-gate-fold: G0-G4 folded under tools/gate/run.py (ARCH 15.1)

Role: coder, unattended. Base: int-1310e review tip (03991d8aa7) on branch saguaro/q1-p1-gate-fold.
The run stayed inside the worktree (relative paths only; every fake file under scratch/, gitignored), ran no GPU
code (no CUDA/HIP test binaries, no engine, no nvidia-smi - not even the stub), started no server, started no
sub-agents, and asked no questions. The one absolute path typed is the sanctioned venv python.

## 1. What changed, and the files

- **tools/gate/run.py** (extended, 507 lines): p0's entry now dispatches G0-G4 to their modules instead of
  refusing them as pending (GM stays pending until P0 item 3 wires it). The GS checks run BEFORE any measurement
  for every gate (ARCH 15.1's all-gates row). New CLI surface: `--engine` (the engine's name everywhere - the
  build-dir marker/stamp files, the modules, the result JSON) and each module's own options (--g0-*, --g1-*,
  --g2-*, --g3-*, --g4-*) on the one parser. `--dry-run` prints the GS checks plus the gate's planned commands
  and writes nothing. A measured gate answers with exactly one human verdict line and a result JSON carrying
  gate, host, verdict, engine, rule, config sha256, build_dir, tree_stamp, the GS checks, notes and the
  measurement - written on PASS and on FAIL alike (a refusal before measuring writes nothing, as in p0).
  `engine_of`/`clean_build_refusal`/`gs_checks`/`tree_stamp_short` take the optional engine override; GS's own
  result shape is unchanged.
- **tools/gate/g0.py ... g4.py** (new, 136-176 lines each): one module per gate, each with GATE/RULE, `add_args`
  (its CLI options), `inputs` (its named inputs; ValueError carries the fix), `plan` (the commands a run would
  issue - the dry-run's print), `pass_rule` (the PURE decision, testable on recorded sample results) and `run`
  (through an injectable runner; the default runner is one subprocess). Each module also has a judge mode reading
  a recorded result, so a finished run can be re-judged without a card:
  - **g0.py** (G0 build-identical): the bench/maya-qfn eq-compare method as a script - `objcopy` section hashes
    of `.text/.rodata/.nv_fatbin` (ARCH 15.1's list, `--g0-sections` widens it) + the kernel list
    (`cuobjdump --list-elf`; `SAGUARO_G0_KERNEL_CMD` is the seam for a HIP box's lister). A section missing on
    one side fails - a build without it is not build-identical to one with it. `--g0-cmp-json` judges a recorded
    comparison.
  - **g1.py** (G1 greedy-identical): p40_repeatability.py's batch (CFG= the config, called never copied) judged
    through p40_repeatability_report.py's OWN `load_runs`/`cells`/`cell_verdict` - the identicalness decision is
    the report module's. Pass rule: every cell identical across its runs AND the fixed prompt set (short, 32k,
    120k, picture) covered; a differing cell, a missing prompt or an empty batch fails naming it.
    `--g1-runs-jsonl` judges a recorded batch.
  - **g2.py** (G2 KL): one runner over families - deepseek: ds4_w4a8_kl.sh with `ARMS="off floor on"` (the
    base-vs-base floor computed in the SAME session, ARCH 15.1's ask); qfn: p100_kl.py's `--ref/--test/--floor`
    dumps. The bar is p100_kl's own rule stated once (`pass_rule`): kl_mean <= max(1.5 x floor_mean, 1e-3 nats)
    (SPEC E1, docs/DIVERGENCE); the tool's verdict word is read from its lines and CHECK is not a pass (a KL
    without a floor is a number without a meaning). Any other family is refused with the fix - the gate does not
    invent a measurement. `--g2-kl-json` judges recorded numbers.
  - **g3.py** (G3 speed): maya_golden.bench_command's interleaved `--compare` (the nightly's own builder -
    called, never copied), `--g3-rounds 2` = PERF-1's two loads per arm (maya_bench alternates the opening
    build); the compare line is parsed to rows (decode, NK read) and PERF-1's rule applied: every arm's
    candidate >= base x (1 - tolerance), tolerance default 0.05 (PERF-1's ~3-5%), the worst arm named. The PERF-3
    row's arms today's tools do not measure (32K read, TTFT under load, decode during a 65K read, lone chat
    after a neighbour, resume, edits) are listed in the COVERAGE table and reported in the result and verdict
    note - never passed silently. `--g3-lines` judges recorded compare lines.
  - **g4.py** (G4 feature): one runner over ARCH 15.1's G4 row - pause.py, save_restore.py, end_marker.py,
    elastic_start.py (the cardrun shape: config + --port + --out) and layer_pause.sh, park_beside.sh,
    mortar_pressure.sh (the CFG=/--out shape) - each a step with its rule tag (SCHED/PERS/LIFE/CTX/MEM), a
    step's exit code its verdict (the cardrun convention). mortar_pressure is the mortar box's own: it runs only
    on mortar or when `--g4-only` names it. Steps take the gate's own ports (`--g4-port-base`, default 8190,
    base + index). `--g4-steps-json` judges a recorded steps file.
- **tools/gate/test_gate_fold.py** (new, 432 lines, 37 tests): PLAN item 3's CPU tests - see section 4.
- **tools/gate/test_gate_run.py** (extended from p0's, 502 lines): one test replaced - p0's
  `test_pending_gates_refuse_with_their_pointer` pinned G0-G4 as "not landed yet", which item 1-2 ended; the
  replacement (`test_g0_g4_folded_in_and_gm_still_pending`) pins that G0-G4 no longer refuse as pending (they
  refuse on their own missing inputs or the GS checks) and that GM still does. The other 45 tests are p0's,
  unchanged.
- **tools/gate/run.py, test_gate_run.py landed verbatim from saguaro/q1-p0-gate-run** in a prerequisite commit
  (d7b883fc7b): that branch is not an ancestor of this one, and the plan says "extend it, do not start over".
  Nothing else from that branch (its agent reports) was taken.

Nothing outside tools/gate/ was touched. serve/qfn_engine.py, serve/server.py and every engine file are
untouched; no CMake change; no existing tool's measurement changed (they are called, not copied - plan item 2).

## 2. The plan's items 1-3 mapped to commits

| Plan item | Commit | What landed |
|---|---|---|
| (prerequisite) the p0 entry | d7b883fc7b | tools/gate/run.py + test_gate_run.py checked out of saguaro/q1-p0-gate-run verbatim; baseline 46 tests OK before any change. |
| 1. One entry `--gate G0\|G1\|G2\|G3\|G4 [--engine ...]`; each gate a module with inputs, pass rule, JSON result + one-line verdict | a420f14aa3 | the dispatch in run.py (GS checks first for every gate, --engine, --dry-run with the gate's plan, the result JSON's shape, one verdict line); g0.py ... g4.py with inputs/pass_rule/plan/run and their judge modes. |
| 2. Existing gate scripts called, not copied; no change to what they measure | a420f14aa3 (+ 51fe7ac3ce) | g1 calls p40_repeatability.py and imports p40_repeatability_report's cell functions; g2 shells ds4_w4a8_kl.sh and calls p100_kl.py; g3 builds maya_golden.bench_command's command (maya_bench's --compare); g4 runs the seven card_tests scripts; g0's objcopy/cuobjdump are the eq-compare method's own tools (the method had no script in this tree - ARCH 15.1's "as a script" is what g0 adds). The 51fe7ac3ce fix: G2 stopped routing minimax to the DS4-specific .sh (it refuses other engines; the refusal now happens at inputs, before any claim or clock check). |
| 3. CPU-only tests: argument parsing, each gate's pass/fail rule on recorded sample results, the JSON shape | 52283d7a28 | tools/gate/test_gate_fold.py, 37 tests (section 4). |

## 3. Rules checked (the gates' pass rules, as landed)

- **GS (p0's, unchanged, now first for every gate)**: tree stamp == the build's; clean-build marker present and
  agreeing; no force_config, no Turbo; this run's CLAIM line in the card log; clocks locked on multi-card NVIDIA
  (PERF-6). A refusal stops the gate before any measurement (pinned: the runner is never called, no JSON).
- **G0 build-identical** (ARCH 15.1): `.text/.rodata/.nv_fatbin` byte-equal (objcopy + sha256) AND kernel lists
  equal; a missing section on one side fails. The pure-move premise (identical flags on both sides) is the
  caller's - PLAN-migration P1 item 3's commits are gated G1+G3, not G0, because their flags change.
- **G1 greedy-identical** (SPEC E0): the fixed set (short, 32k, 120k, picture) covered and every (arm, prompt)
  cell's runs identical by the report module's own sha comparison. From P2 on the ledger's per-card table equal
  joins the rule (PLAN's G1 row) - that lands with the ledger, not here.
- **G2 KL** (SPEC E1, DET-2): kl_mean <= max(1.5 x the same session's base-vs-base floor, 1e-3 nats); the
  floor arm is IN the run (ds4 ARMS "off floor on"); CHECK/FAIL are not passes; DET-2's clause holds because the
  reference arm is the engine's own shipping path.
- **G3 speed** (SPEC PERF-1/PERF-3, PERF-6): clock-locked (the GS check), interleaved (maya_bench's round
  alternation), 2 loads per arm, every measured arm within 5% of the baseline; the unmeasured PERF-3 arms are
  reported in every result, never passed silently.
- **G4 feature**: every step's exit code 0; each step carries its rule tag so a failure says which rule broke.
  The plan's G4 row's other behaviour steps (1M smoke, pictures, drafting, give-way, ranks, Turbo per chat) have
  no card_tests script behind them yet - the runner takes steps, so they join as scripts land (open question 4).
- **GM**: still refused with the pointer to tools/release_gate.py until P0 item 3.

## 4. Tests run and their results

Run one at a time, CPU-only, with the sanctioned venv python
(`/opt/llm/saguaro/.venv/bin/python tools/gate/<module>.py`):

| Module | Result |
|---|---|
| tools/gate/test_gate_run.py | 46 OK - the baseline before any change (0.10 s, d7b883fc7b), after items 1-2 (a420f14aa3, one test replaced; 1.06 s) and after the fix (51fe7ac3ce; 0.99 s). |
| tools/gate/test_gate_fold.py | 37 OK in 0.25 s - after the fix re-run (51fe7ac3ce); 0.27 s at 52283d7a28 before the one test-side fix (the main() smoke needed --build-dir, the marker lives in the scratch build dir). |
| `py_compile` over run.py, g0-g4.py, both test modules | OK (every step). |
| Smoke runs under scratch/ (not committed; in the commit messages) | `--help` with every gate's options; G0's missing-input refusal; G3/G4 `--dry-run` (the GS refusals firing as p0 built them, the plan lines printed, nothing written). |

What the 37 fold tests pin (by group): argument parsing (--engine through the marker/stamp files and the result
JSON; every module's options on the one parser; main() driving a G2 judge run end to end, rc 0); G0's rule on
recorded comparisons (equal passes; differing .text, missing .nv_fatbin, kernel-list difference each fail naming
it; a half-recorded file refused); G1's rule on a fake runs.jsonl (all-identical + covered passes; a differing
cell / missing prompt / empty batch fail naming it; the judge mode through run_gate with the runner exploding on
any call); G2's bar (within/beyond, the 1e-3-nat floor for a zero floor, the verdict word out of both tools'
line shapes, CHECK not a pass, glm/minimax/ik2 refused with their fixes, the ds4 path asking the floor arm);
G3's parse and rule (the compare line to arms; within 5% passes; -7% fails naming the worst arm; empty fails;
the uncovered PERF-3 arms in the note; --g3-baseline required); G4's rule (all-zero passes; a failure names step
+ rule tag + rc; empty fails; mortar_pressure's host rule; unknown step refused with the fix; the judge mode);
the entry's contracts (a GS refusal means no runner call and no JSON; --dry-run writes and runs nothing; the
result JSON's keys, the single verdict line, the checks' order; missing gate inputs refuse before measuring).

## 5. GPU tests left to the manager (none run here)

1. **GS + each gate on a real host** (mangonel first): a clean build dir whose marker/stamp carry the tree-stamp
   placeholder (build-stamp-1310 is not merged - the marker must hold the SAME git-tree hash tree_stamp()
   computes, or every build refuses, which is the point); the CLAIM line; `llm-gpu-clocks status` wording against
   clocks_state's contract (p0's open question 1 stands).
2. **G0 for real** on two builds of the same tree+flags: objcopy's section names on the engine binary (the
   sections' exact names in a stripped/installed binary may differ - `.nv_fatbin` in particular), and on a HIP
   box (mortar) the kernel lister: `SAGUARO_G0_KERNEL_CMD` pointed at whatever lists the fatbin's kernels there.
3. **G1's real batch** on p40 (CFG= the single-card config): whether p40_repeatability.py's probe names in
   runs.jsonl are actually "short"/"32k"/"120k"/"picture" (open question 1 - a mismatch fails loudly at the
   coverage check, never passes silently), and the batch's own exit code vs the judged result.
4. **G2 for real**: the ds4 .sh on mortar (AMD - the clock check skips with its note; ARMS "off floor on"; the
   script's CFG=/--out convention as g2 passes it) and the p100 path with real `--dump-logits` dumps (the floor
   dump is the second reference run).
5. **G3 for real** on mangonel (multi-card NVIDIA: clocks locked first): maya_golden.bench_command's command
   against a real baseline tag, the compare line's actual shape against `LINE_RE` (the parser was pinned on
   maya_bench.compare_line's own format, read from the source, not from a run), and the rounds/wait behaviour.
6. **G4 for real** on mangonel (and mortar_pressure on mortar): the seven steps' ports (8190-8195) free on the
   box, the cardrun tools' CFG/config argument as g4 passes it (config positional + --port + --out), and the
   .sh steps' CFG= convention.
7. **release_gate.py wiring** (P0 item 3, not this plan): the release flow calling `tools/gate/run.py` for its
   card steps with `--claim-tag release-gate` (the seam exists and is pinned by p0's tests).

## 6. Open questions

1. **G1's prompt names**: PROMPTS ("short", "32k", "120k", "picture") are ARCH 15.1's G1 row's set spelled as
   probe names; the batch's actual runs.jsonl "p" values were not verifiable without a card run. If they differ,
   g1.PROMPTS is the one line to change - until then a real batch fails the coverage check loudly.
2. **G3's exactness**: maya_bench's compare also prints an "exact:" verdict (the two builds' answers identical);
   g3 parses only the speed figures - exactness is G1/G0's rule. Whether a compare run whose "exact:" says NO
   should fail G3 too (it would double G1) is the manager's call; today it is reported in the raw stdout the
   result JSON keeps, not judged.
3. **G2's floor semantics across families**: the 1.5x bar and the 1e-3-nat floor are p100_kl.py's and
   docs/DIVERGENCE's; ds4_w4a8_kl.sh applies the same bar itself (BAR_RATIO). The gate reads the tool's verdict
   word rather than recomputing from raw numbers in run mode - if a future tool's verdict wording drifts,
   `verdict_word` is the seam.
4. **G4's step set vs the plan's G4 row**: the runner covers ARCH 15.1's "Built from" scripts; the row's other
   behaviours (1M smoke, pictures, drafting, give-way to apps, ranks, Turbo per chat) have no card_tests script
   behind them in this tree yet. They join as steps when their scripts land (STEPS is the table).
5. **The tree-stamp placeholder**: build-stamp-1310 is still not merged; until it is, every real gate run needs
   a clean build whose marker/stamp hold the git-tree hash (tree_stamp's TODO names the swap).
6. **GM** remains refused until P0 item 3 wires tools/release_gate.py's MODEL_STEPS here.
7. **G0's section list**: `.text/.rodata/.nv_fatbin` are ARCH's; a real binary's section names (and whether
   objcopy finds `.nv_fatbin` in a stripped install) are for the manager's first G0 run; `--g0-sections` widens
   or replaces the list without a code change.

Force-added past the shared info/exclude that names REPORT-*.md, the house way; PLAN-p1-gate-fold.md stays
untracked. No GPU, no engine, no nvidia-smi; no sub-agents; relative paths only (the sanctioned venv python the
one absolute path); named-path commits, no git add -A, no stash; no attribution lines.
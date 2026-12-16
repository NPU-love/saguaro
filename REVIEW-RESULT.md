# REVIEW-RESULT-p1-gate-fold

MERGE-WITH-NITS

Read-only review of `git diff 03991d8aa7260178d0bd328d8dad13b285ba5427..HEAD` (6 commits: the prerequisite
d7b883fc7b, items 1-2 at a420f14aa3, item 3 at 52283d7a28, the G2/minimax fix at 51fe7ac3ce, the report at
ef2ba1bfc7; 9 files, +2389, all under tools/gate/ plus REPORT-p1-gate-fold.md) against PLAN-p1-gate-fold.md and
REPORT-p1-gate-fold.md. All three plan items are done and mapped to commits; the fold is sound in structure - GS
checks first for every gate, one entry, one verdict line, one result JSON, the measuring tools called and never
copied. Two MEDIUM correctness findings in the measurement paths (both fail-loud in the common case, both in
code the CPU tests cannot reach by design), one HIGH integration gap that makes G1's run mode unable to pass
against today's batch (disclosed by the coder, fail-closed, and unresolvable without a card run), and four nits.
Neither MEDIUM nor the HIGH is a required plan item skipped, so the verdict is not FIX-FIRST; the manager should
resolve HIGH-1/MEDIUM-1/MEDIUM-2 before the first real G0/G1/G3 run (they join the GPU list below).

## Findings by severity

### HIGH-1 - G1's run mode can never pass against the only batch that exists (manager decision owed)

`tools/gate/g1.py:44` fixes the prompt set to `("short", "32k", "120k", "picture")` (ARCH 15.1's G1 row,
ref/ARCH-saguaro.md:1061), and `g1.py:93-97` fails the gate when any of them is uncovered. But the batch the
gate calls, `tools/card_tests/p40_repeatability.py`, writes probe names `p0..p4` (`p40_repeatability.py:109-129`:
three short prompts plus a ~4K and a ~8K filler) - none of the four fixed names. A real G1 run therefore always
ends in the coverage refusal, and G1 - the gate PLAN-migration P1 item 3's flag-changing commits are gated with -
cannot pass as wired. The coder disclosed this (REPORT section 6 open question 1, section 5 item 3: "a real batch
fails the coverage check loudly, never passes silently"), and the alternatives are all outside this plan: adding
the 32K/120K/picture probes to the batch would change what it measures (plan item 2 forbids it), and the batch's
actual names are only verifiable with a card. Not a missing plan item, hence not FIX-FIRST - but the manager must
settle the prompt set (extend the batch, or map g1.PROMPTS to the batch's probes) before the first real G1 run,
or the gate is dead on arrival.

### MEDIUM-1 - G0's missing-section detection does not fire in run mode; both-sides-absent compares equal

`g0.py:89-95` (`section_sha`) records None only when objcopy exits non-zero. Verified on this host: objcopy with
`--only-section` for a section the binary does not have exits **0** and writes a 0-byte file. So in run mode the
None path never fires: a section absent on ONE side still fails (empty sha vs the real sha - loud, fine), but a
section absent on BOTH sides compares empty-vs-empty and passes, and the verdict then claims "N section(s)
byte-equal" (`g0.py:147`) for a section neither build has. That is exactly the report's own open question 7
(".nv_fatbin in a stripped install may not be found"): with a wrong or renamed section name on both builds, G0
silently degrades to comparing the remaining sections and the kernel list, while reporting all sections equal.
The judge path (`pass_rule`, `g0.py:131-139`) is correct - the bug is only in the run-mode measurement. Fix is
small: treat a 0-byte extraction (or a `readelf --sections` presence check) as "missing" -> None. Worth fixing
before the first real G0 run so the gate cannot vouch for a section it never compared.

### MEDIUM-2 - G3's COVERAGE claims "decode 2"/"decode 4" measured, but G3 never judges them

`g3.py:50-51` marks the PERF-3 arms "decode 2" and "decode 4" as `measured` (maya_bench's --bench-parallel
section), so `uncovered_note()` (`g3.py:100-102`) omits them from the "reported, not passed" list in every result
and verdict. But maya_bench's compare line (`tools/maya_bench.py:1530-1537`, called at `saguaro.py:7984`) carries
only the decode median and the N K prompt reads; the several-at-once figures never appear in the compare line and
cannot match `LINE_RE` (`g3.py:61`), which needs the "<cand> vs <base> <pct>%" shape. G3's judgment therefore
never measures decode 2/4, yet the gate's own note implies they are covered - the "a number the tool cannot
produce is not a pass" promise (`g3.py:17-18`) is broken for these two arms. Fix: mark them not-yet for the
gate's judge, or parse the parallel figures if maya_bench prints them in a parseable shape. (The compare-line
direction itself is correct: `compare_line(res["other"], res["this"], ...)` puts the candidate first and pct is
candidate-vs-baseline, matching `pass_rule`'s `cand >= base*(1-tol)`.)

### NIT-1 - stale comment in g1.py

`g1.py:71` - `"config": None,  # filled by run_gate with the config path it loaded`: run_gate never fills it;
the key stays None and nothing reads it (the config reaches the batch via the `CFG=` env, `g1.py:130`). Delete
the key or the comment.

### NIT-2 - dry-run plan lines drop the sh steps' CFG= env

`run.py:408` prints `c.get("cmd", c)` for dict plans, so G4's sh steps print without the `{"CFG": ...}` env
their real run carries (`g4.py:111-112`). Verified by smoke (`--gate G4 --dry-run` on this host): the
layer_pause.sh / park_beside.sh plan lines show no CFG=. The dry-run should show what the run would do.

### NIT-3 - a gate-input refusal hides already-computed GS refusals

`run.py:393-397`: `mod.inputs` runs after `gs_checks` (`run.py:384`) but its ValueError return discards the
refusal lines gathered so far, so with both a broken input and a failing GS check the operator sees only the
input refusal. Cosmetic; the fix is to print the GS refusals first or append the input refusal to `lines`.

### NIT-4 - CWD-relative scratch fallback in g1/g2/g4

`g1.py:126`, `g2.py:139`, `g4.py:144` fall back to `Path("scratch")/...` (CWD-relative) when no `--out`, while
`g3.py:129` anchors to ROOT. Harmless through main() (which always passes `--out`, default `scratch/gate`),
inconsistent for library use.

### INFO (no action owed)

- The run-mode measurement branches (g0.measure, the batch/.sh/bench/steps invocation loops) are exercised by no
  CPU test - only the pure rules and judge modes are. Plan item 3 scopes the tests to "recorded sample results",
  so this conforms; the real runs are the manager's (below).
- The replaced test is not a weakening: p0's `test_pending_gates_refuse_with_their_pointer` pinned G0-G4 as
  "not landed yet", the state this plan explicitly ends; the replacement
  (`test_gate_run.py:403-413`) still asserts every gate refuses (G0-G4 on their own inputs, GM with the
  release_gate.py pointer) and the other 45 tests are byte-identical to p0's (diffed against
  saguaro/q1-p0-gate-run and against d7b883fc7b: one test + one docstring line changed, nothing else).
- No locks, no threads, no shared state introduced; every run is one sequential flow printing exactly one
  verdict line with flush (`run.py:502-504`) - no stdout interleaving concern.
- Feature-OFF: the diff touches nothing outside tools/gate/ and the report - no engine, serve, saguaro.py,
  CMake or generated-file change, so every existing path is byte-identical; the GS entry's behaviour is pinned
  unchanged by the 46 p0 tests. `serve/qfn_engine.py` untouched (the no-hand-edit rule owed nothing).
- Called-tool contracts spot-verified against the sources: g1 -> p40_repeatability.py's `CFG=`/`--runs`/`--maxt`/
  `--only`/`--out` and the report module's `load_runs`/`cells`/`cell_verdict` (p40_repeatability_report.py:30,
  72, 110); g2 -> ds4_w4a8_kl.sh's `CFG=`/`ARMS`/`--out` and its helper's "PASS:/CHECK:/FAIL:" lines
  (ds4_w4a8_kl.py:363's rc map: CHECK is 2, so `word == "PASS" and rc == 0` is right) and p100_kl.py's
  `--ref/--test/--floor/--bar-ratio` with its "verdict:" line; g3 -> maya_golden.bench_command's signature
  (maya_golden.py:201) and compare_line's shape; g4 -> cardrun.parse_common's config-positional + required
  `--port` + `--out` (cardrun.py:556-569) and the .sh steps' `CFG=`/`--out`. The g2/minimax fix (51fe7ac3ce) is
  correct: only deepseek takes the DS4 .sh; every other family refuses at inputs.
- No paths outside the repo written (the `/tmp/gpu-status` read is p0's existing read-only design); no secrets;
  the only absolute path in the diff is the sanctioned venv python in a docstring.

## GPU tests left to the manager

REPORT section 5's seven items stand verbatim (the real GS runs with the placeholder stamp; G0's objcopy/
cuobjdump on real binaries and the HIP lister; G1's real batch; G2's .sh on mortar and the p100 dumps; G3's
compare on mangonel; G4's seven steps; the release_gate wiring), plus the three this review adds:

1. Resolve HIGH-1's prompt set before the first real G1 run (extend the batch or map g1.PROMPTS) - today the run
   mode always fails the coverage check.
2. Fix MEDIUM-1 (objcopy 0-byte extraction -> None) before the first real G0 run, and check the section names on
   the real engine binary at the same time (ties to REPORT open question 7).
3. Decide MEDIUM-2's decode 2/4 coverage claim (mark not-yet, or parse the parallel figures) before the first
   real G3 result is trusted.

## Plan conformance

| # | Plan item | Status |
|---|---|---|
| 1 | One entry `tools/gate/run.py --gate G0\|G1\|G2\|G3\|G4 [--engine ...]`; each gate a module with its inputs, pass rule, machine-readable JSON result + one-line human verdict | done (prerequisite d7b883fc7b lands p0's entry verbatim - verified byte-identical to saguaro/q1-p0-gate-run; items at a420f14aa3: the dispatch, --engine, --dry-run, the JSON shape and one verdict line, g0.py...g4.py with inputs/pass_rule/plan/run + judge modes) |
| 2 | Existing gate scripts called, not copied; no change to what they measure | done (a420f14aa3 + 51fe7ac3ce: g1 shells p40_repeatability.py and imports the report module's cell functions; g2 shells ds4_w4a8_kl.sh with ARMS "off floor on" and calls p100_kl.py; g3 builds maya_golden.bench_command's command; g4 runs the seven card_tests scripts; g0's objcopy/cuobjdump are the eq-compare method's own tools; nothing under engines/, serve/ or CMake touched; the called tools' interfaces spot-verified against their sources) |
| 3 | CPU-only tests: argument parsing, each gate's pass/fail rule on recorded sample results, the JSON shape | done (52283d7a28: tools/gate/test_gate_fold.py, 37 tests; re-run by this review: 37 OK in 0.284 s; tools/gate/test_gate_run.py re-run by this review: 46 OK in 0.942 s - both CPU-only, one at a time, the sanctioned venv python) |
| - | REPORT-p1-gate-fold.md maps items 1-3 and carries "Rules checked" | done (ef2ba1bfc7: section 2 maps the items to the commits above; section 3 is the rules; the mapping matches what is in the tree) |

The plan names no PLAN-UPDATE or RCA as binding; ref/PLAN-migration.md P1 item 14 ("Fold G0-G4 under
tools/gate/run.py (ARCH 15.1)") and ref/ARCH-saguaro.md 15.1 are the references it names, and both are honoured:
every ARCH 15.1 gate G0-G4 is a module with its inputs and rule, GS runs first for all of them, GM stays refused
with its pointer until P0 item 3. (ARCH's GS-row `ignore_machine_profile` check was already ruled out of scope by
p0's review - the key is not in this tree - and this diff does not touch the GS checks' semantics.)

Rules checked: E0 (G1's identicalness, g1.py via the report module's own cell_verdict), E1 + DET-2 (G2's KL bar,
g2.py's pass_rule = p100_kl.py's own rule), PERF-1 / PERF-3 / PERF-6 (G3's speed rule and the clock-lock check,
g3.py + run.py's clocks_refusal), VER-4 / CTX-7 and BLD-2 / BLD-3 / D-028 (the GS checks - unchanged from p0,
pinned by the 46 re-run tests). No engine behaviour and no existing tool's measurement is changed by this diff,
so no rule's measured outcome moves.

---

Review run: read-only; the only file written is this one. Tests re-run one at a time CPU-only with the sanctioned
venv python (test_gate_run.py 46 OK, test_gate_fold.py 37 OK); one CPU smoke of `--gate G4 --dry-run` under
scratch/ (gitignored, cleaned) and one local objcopy probe (scratch/, cleaned) for MEDIUM-1. No GPU, no engine,
no nvidia-smi, no server; no sub-agents; no questions asked; relative paths only; no git stash, no git add -A;
no attribution lines.
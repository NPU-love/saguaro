# FIX-REPORT.md - p3-force review fixes: REVIEW-RESULT.md (VERDICT: FIX-FIRST) against PLAN-p3-force.md

Branch `saguaro/q1-p3-force`, from the review's HEAD (b8e9382f02) - six fix commits, one per finding, then
this report. CPU-only run: no GPU, no engine, no nvidia-smi; the GPU work is listed for the manager below.
Every finding of the review's Findings section is answered here - what changed, or why not. The review's
main FIX-FIRST subject (the UPDATE 1 conformance gap) is answered last, with the reason it is not a
mechanical fix: the review itself binds it to Ken/manager reconciliation (its own owed item 6).

## Findings and what was done

### M1 (Moderate) - the FORCED line printed twice - FIXED, 93c169c017
`engines/qfn/src/program/generate.cpp`, the guarantee point's forced branch: the standalone
`forced_line(r)` print is dropped. The plan table the load already prints carries the ONE FORCED line at
its foot (`planner.hpp`'s `to_string` appends it when `r.forced` - the planner test's "the table carries
the line too" pin and fix 82caa07b3b's own leading newline keep it), so the load now prints the table
with the one FORCED line, then the dedicated->shared note and the INFO facts, unchanged (the plan, both
versions: ONE loud load line; OBS-4). The branch's comment records the fix. No pin names the standalone
print (`forced_line` appears in no serve/ or tools/ test). Verified: generate.cpp syntax-checked rc 0
(`g++ -std=c++20 -fsyntax-only`, CPU-only compile).

### M2 (Moderate) - unguarded setenv/unsetenv in settings_file_test.cpp - FIXED, b3fea4bc9d
The repo's own guarded helper (file_expert_source_test.cpp's `set_env`: `_putenv_s` under `_WIN32`,
`setenv`/`unsetenv` elsewhere, a null value removing the name) joins the test's anonymous namespace, and
the env block calls `set_env(name, "1")` / `set_env(name, nullptr)` instead of the bare `::setenv` /
`::unsetenv` that would not compile on an MSVC build of the CMake target. The test's meaning is unchanged:
the three plausible SAGUARO_* env spellings set, the config file alone decides force_config. Verified:
compiled clean `-std=c++17 -Wall -Wextra` rc 0 (the header's standalone command). NOT run - the module is
not in the plan's Run-ONLY list (the run stays with the manager, owed 2 below); the MSVC path follows the
repo's pattern but cannot be compiled here (no MSVC) - noted for any Windows build.

### N3 (Minor) - to_json grew fields on EVERY plan - FIXED, ddc2f5b1ce
`runtime/mem/include/saguaro/mem/planner.hpp`'s `to_json`: the four p3-force fields (`forced`,
`configured`, `guaranteed`, `short_by`) now ride ONLY a forced plan - `"forced":true` inside the gate, and
a plan that is not forced closes with the base's `}}`, none of the four present. The struct's fields are
untouched (`configured` still records what the config asked, forced or not). The feature-off pin in
mem_planner_test changes WITH the behaviour: the branch's presence pins (`"forced":false`,
`"short_by":[]`) become ABSENCE pins for all four keys - the additive shape the brief's feature-off rule
(byte-identical) rules out; no assertion weakened (the forced-case pins, the struct defaults, the table
and `runs_shared` pins all stand). Verified: mem_planner_test recompiled and run, **229 checks OK rc 0**;
and scratch/n3_json_identity.cpp - the same program compiled against the base header (90e6c05592,
pre-p3-force) and the current one - prints **byte-identical feature-off JSON** (diff empty; the outputs
are under scratch/n3_base/).

### N4 (Minor) - duplicate "unified pool" label sets - FIXED, 5c1860d49f
The unified-memory branch now SUMS the failing device lines' deficits into the one `ShortBy{"unified
pool", ...}` entry (the reviewer's "sum them" arm - per-device labelling would split one pool's shortfall
into pieces the pool does not have): one pool, one number, so /metrics can never emit two identical
`saguaro_forced_shortfall_bytes{where="unified pool"}` series in one scrape (a duplicate-label-set error
under a strict parser). `core()` gives the unified branch exactly one device line today, so the Mac pin is
unchanged (one entry, 6306782827 B) and the fix closes the loop shape's latent duplicate. No new test: a
two-failing-lines unified case is not constructible through `plan()` today - the pin is the proof.
Verified: mem_planner_test recompiled and run, 229 checks OK rc 0.

### N5 (Minor) - runs_shared() defined and tested but never called - FIXED, 9fe40ea5c5
The engine now CALLS the rule (the review's other arm - removing `runs_shared` would drop the tested
D-020 statement that p3-memory-modes' pin path needs): the dedicated->shared downgrade note fires when the
config said dedicated AND `runs_shared(r.forced, o.settings.memory_mode)` puts this forced load on shared.
In the forced branch that is exactly today's condition (`runs_shared(true, ...)` is always true), so the
behaviour is unchanged and the note is tied to the rule's one home. Verified: generate.cpp syntax-checked
rc 0; scratch/force_block_check.cpp updated to the post-M1/N5 engine shape and recompiled + run rc 0
against the real planner header.

### N6 (Nit) - gate skip-list order - FIXED, c081e2dded
`tools/gate/run.py`'s `gs_checks`: the tree-stamp-uncomputable skip list is built in the checks' normal
order - `"forced engine"` between "config" and "gpu claim" when a health is named, not appended after the
four - with one shared skipped-detail wording. test_gate_run.py's uncomputable-stamp test gains the order
pin the review noted was missing: `gs_checks` with `tree=None` and a health named lists the six checks in
the normal order, all skipped (rows, not refusals - the refusal list stays `["tree stamp"]`). Verified:
tools/gate/test_gate_run.py **50 OK rc 0**, tools/gate/test_gate_fold.py **37 OK rc 0**.

### N7 (Nit) - the downgrade note precedes the machinery - NOT CHANGED (the review's own words)
The review: "Fine today; when the pin lands, make the note follow the actual downgrade (and see UPDATE 1
item 2's `PIN FAILED:` line, which subsumes it)." Nothing in this tree enforces memory_mode anywhere (the
pin/lock machinery is p3-memory-modes), so there is no actual downgrade for the note to follow yet - it is
true today. The real fix arrives with p3-memory-modes or the deferred UPDATE 1 rework (below); N5's fix
additionally ties the note's condition to `runs_shared`, the rule's one home. No code change.

## The FIX-FIRST verdict's own subject - the UPDATE 1 conformance gap - NOT reworked here, deferred to Ken/manager

The review's Why-FIX-FIRST section: the branch implements the SUPERSEDED force_config design; PLAN-p3-force
carries UPDATE 1 (Ken 12-17, overriding items 1, 2, 4, 5) making the job over-allocation reporting only
(`guaranteed`/`configured`/`short_by`/`pin_failed`, OVER-ALLOCATED / PIN FAILED lines,
`saguaro_overallocated` / `saguaro_overallocation_shortfall_bytes{where}` / `saguaro_pin_failed`,
/health `overallocated`/`pin_failed`, the gate refusing on those, force_config deleted wherever it
exists). This run did NOT rework the branch onto UPDATE 1. Reasons, all the review's own:

1. **The review blocks the rework on reconciliation it names**: "Two inconsistencies in UPDATE 1 itself
   also need Ken/manager reconciliation before any rework: (a) it points at 'DECISIONS.md, the newest D-
   row', but the newest row in ref/DECISIONS.md is D-040 (12-16, lints-by-design) and says nothing about
   force_config - the promised D- row does not exist; (b) SPEC CTX-7 (ref/SPEC-saguaro.md:42, 12-15) still
   names force_config and the `saguaro_forced` metric names the branch implemented, so UPDATE 1 and the
   SPEC contradict until one is amended." (Both confirmed by inspection of ref/DECISIONS.md and
   ref/SPEC-saguaro.md in this run.) Reworking onto a spec that contradicts the landed SPEC, citing a
   decision row that does not exist, would build on exactly the contradiction the review says to resolve
   first.
2. **The review assigns the decision to the manager**: its "GPU / owed to the manager" item 6 - "THE
   CONFORMANCE DECISION itself: whether the manager reworks the branch to UPDATE 1 (over-allocation
   reporting only) or keeps the implemented force_config design - with UPDATE 1's dangling DECISIONS.md
   reference and the SPEC CTX-7 contradiction resolved by Ken first."
3. **UPDATE 1 item 5 reaches beyond this branch**: "delete force_config wherever it exists (settings,
   docs, tests)" would delete the `Settings.force_config` field that pre-exists this branch at the base
   (90e6c05592's settings_file.hpp - p3-engine-settings' landed schema key) and the gate's force_config
   refusal that P0 landed at the base - undoing other plans' landed work, which is a cross-plan change
   only Ken/manager can sanction (all the more so while UPDATE 1's own D- row reference dangles).
4. **The implemented design is what the landed SPEC (CTX-7) describes**, passes every plan-named test
   (re-run green here), and the review's timeline note records that UPDATE 1 is dated 12-17 with the plan
   file untracked, so git cannot show when it landed.

The six fixes above are compatible with either outcome: an UPDATE 1 rework reuses this branch's
`short_by`/`runs_shared` machinery and the one-loud-line shape (M1/N4/N5) unchanged - the rework is the
renaming (FORCED -> OVER-ALLOCATED / PIN FAILED, `saguaro_forced*` -> `saguaro_overallocated` /
`saguaro_overallocation_shortfall_bytes` / `saguaro_pin_failed`), the `pin_failed` fact, the gate's health
read retargeted, and the force_config deletion after Ken's reconciliation.

## Tests run (the plan's modules only, one at a time, CPU-only)

- `tests/mem_planner_test.cpp`: recompiled (`-std=c++17 -Wall -Wextra -I runtime/mem/include`) and run
  after N3 and again after N4: **229 checks OK rc 0** (227 before; +2 net from N3's absence pins).
- `tools/gate/test_gate_run.py`: **50 tests OK rc 0** (after N6). `tools/gate/test_gate_fold.py`:
  **37 tests OK rc 0** (after N6; the fold's run_gate calls pass no health - unchanged).
- `serve/test_server.py`: **251 tests OK in 93.4 s rc 0** - final regression check (no serve/ file changed
  by any fix; run because the plan names the module).
- Compile checks only, NOT run (not in the plan's Run-ONLY list): settings_file_test (`-std=c++17
  -Wall -Wextra` rc 0, after M2); scratch/force_block_check (post-M1/N5 engine shape, rc 0);
  generate.cpp syntax-check (`g++ -std=c++20 -fsyntax-only -DSTRATA_VERSION='"1.3.10"'` with the engine's
  include dirs and the CUDA toolkit's headers, rc 0, after M1 and again after N5 - a parse check, not a
  build or a run); scratch/n3_json_identity (base vs current header, byte-identical feature-off JSON).
- The p3-plan-at-load pins in the block M1/N5 edited (serve/test_paul_kv_180k.py's strings): every pinned
  string verified present after the edits by grep - the kValid if, `saguaro::mem::to_string(r)`,
  `guaranteed_line(r)`, `INFO over_allocated=0`, `over_allocated_line(r)`,
  `INFO over_allocated=1 plan_shortfall_bytes=%llu`, and no `return 1;` in the block. The module itself is
  not in the plan's Run-ONLY list, so it was not run (owed 3 below).

## GPU / owed to the manager (none run here - no GPU, no engine, no nvidia-smi)

1. The engine's full builds (CUDA/HIP/Metal) carrying the generate.cpp changes (M1, N5): this run
   syntax-checked generate.cpp only (CPU-only `-fsyntax-only`); the builds and every GPU run stay with the
   manager.
2. `ctest -R settings_file_test` (CPU; the module with M2's guarded env block - compiled clean, not run
   per the plan's Run-ONLY line). Before any Windows build: M2's guard follows the repo's `_putenv_s`
   pattern but is unverified against MSVC here.
3. `serve/test_paul_kv_180k.py` re-run: it pins the guarantee-point block M1/N5 edited (the pinned strings
   verified present by inspection above, which the review likewise concurs with for the branch's own
   edits).
4. CB2's forced-config smoke on a GPU box (P3-BREAKDOWN item 9's acceptance): note M1 changed the load's
   output - the FORCED line now appears ONCE, at the plan table's foot (the review's fix), not twice; the
   smoke's expectation should say one line.
5. The gate's production wiring: no caller passes `health=` to run_gate/gs_checks yet (the branch report's
   owed 5) - the /health forced read is dead code in production until some flow reads live /health and
   passes it (N6's order fix does not change this).
6. THE CONFORMANCE DECISION itself (the review's owed 6, argued above): whether the manager reworks the
   branch to UPDATE 1 or keeps the implemented force_config design - with UPDATE 1's dangling DECISIONS.md
   reference and the SPEC CTX-7 contradiction resolved by Ken first.

## Run constraints kept

Relative paths only; nothing outside the worktree read, listed or written (every compile log, binary and
comparison output is under scratch/, gitignored); no cd / cd .., no git stash, no pkill -f / pgrep -f; no
sub-agents; no questions asked - every step decided and carried through; the plan's test modules only, one
at a time; no GPU anything (no CUDA/HIP test binary run, no engine run, no nvidia-smi); a named-path
commit after each numbered fix (never git add -A); no Co-Authored-By / Claude-Session / Assisted-by lines;
serve/qfn_engine.py never touched (0-line diff - no server driver change was needed); FIX-REPORT.md is on
the repo's info/exclude (REPORT-*.md family) and is committed with -f, named-path, per the house pattern.
The reviewer's own REVIEW-RESULT.md write stays uncommitted in the working tree (the reviewer committed
nothing; this run commits only its fixes and this report).
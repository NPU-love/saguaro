VERDICT: MERGE-WITH-NITS

# REVIEW-RESULT int-p3b - the P3 wave B integration onto int-p3a

Scope: `git diff bcd95ddcbc54..HEAD` - 49 files, +6783/-382: the seven `--no-ff` merges in the plan's order
(`c95cb61fd7`, `d51afe01be`, `47f4f0bdd7`, `d095696df0`, `b1065a54d9`, `70a4d2b17a`, `12d7c4893b`), the four
integration fixes (`ff6e30ab4d`, `3d3a7b04c1`, `3fede9aaf0`, `07e6a49b67`) and REPORT-int-p3b.md (`aa1d1aff25`),
reviewed against PLAN-int-p3b.md and REPORT-int-p3b.md. Each branch's own diff passed its own branch review; this
review covers the integration itself - merge fidelity, the conflict resolutions, the four fixes, and the tree-level
invariants the review brief names. No blocking findings, no major findings; the nits below are all disclosed by the
report itself and none needs action on this tree.

## Findings (by severity)

Blocking: none. Major: none.

- **N1 (plan wording vs the run brief, disclosed).** The plan says "REPORT-int-p3b.md untracked"; the run committed
  it with `-f` (`aa1d1aff25`) because the run brief named it - the report's own open question 1, with the int-p3a
  report tracked the same way. The manager decides; the knock-on is that `test_repo_tidy` lists one more file of
  its own kind.
- **N2 (the base's review record is out of the tree, disclosed).** REVIEW-RESULT.md (int-p3a's own review) was
  dropped by `d51afe01be` and kept as a deletion by the five later merges - consistent with the house clause
  (agent working files stay out of the tree); the record lives in git history. This file re-establishes the record
  for wave B. The report's open question 2.
- **N3 (the ratification copy is out of the tree, disclosed).** `PLAN-p3-conv-owned-kv.md` went out with the other
  agent files because `test_repo_tidy` names `PLAN-*`; the MANAGER RATIFICATION the plan's conv-owned-kv clause
  points at lives in the branch's history (`834ae6ce5c`) and its branch review. Whether the queue copy is tracked
  somewhere is the manager's call - the report's open question 3.
- **N4 (script artifacts, disclosed).** `MERGE-STATUS.md` and `.merge-rc` remain untracked working files, not
  product - the report's open question 6.
- **N5 (verification split, disclosed).** The suite runs (ctest 93/93, the 13 engine CPU tests, serve 2133, tools
  3186, each failure accounted item by item in the report) are the coder's record; PLAN-int-p3b names no test
  modules, so this review re-ran no test module. What this review re-ran itself is listed under Verification, all
  CPU-only.

## Verification (this review - CPU-only, worktree-contained; stubs and logs under scratch/review-intp3b/)

- **Ancestry and order:** all seven branch tips are ancestors of HEAD; the first-parent merge order matches the
  plan's order exactly (plan-at-load, evict-experts, evict-conversations, evict-ple-pagecache, host-arena,
  setup-validity, conv-owned-kv).
- **Merge-tree parity, all 7 merges (the report's central claim, independently reproduced):** for every merge, a
  fresh `git merge-tree --write-tree` of the two parents compared against the merge commit's tree - the only
  differences are the resolved conflict files and the dropped agent files, nothing else. The clean merges differ
  only by the dropped agent files.
- **Conflict resolutions read, both intents kept in each:** `engines/qfn/CMakeLists.txt` (strata = generate +
  `evict_experts.cpp` + `evict_conversations.cpp`; both include-crossing comment blocks kept);
  `engines/qfn/metal/CMakeLists.txt` (both include lines - plan-at-load's `src/engine` and the branch's
  `../../include`); top-level `CMakeLists.txt` (both test seats, evict_experts_test first then host_arena_test);
  `engines/qfn/src/program/generate.cpp` (both include sets kept; the `--plan` block first - its early
  `return r.valid ? 0 : 1` untouched - then the SAGUARO_OVERRIDE start block, still after the settings-file read
  and before the fd-1 swap, so a `--plan` run never reaches the start lines and a load keeps the branch's own
  ordering).
- **No conflict marker survives anywhere** (`git grep -E '^(<{7} |>{7} )'` rc 1).
- **`serve/qfn_engine.py`: 0-line diff from the base** - the generated engine file is untouched, as the brief
  requires (the generator route is absent from this tree by design).
- **The generated/registered files, by the tools' own scans:** `serve/env_switches.py` +2 names vs the base
  (`SAGUARO_METAL_KEEP_FREE_GB` from the branch's own regeneration `97be6ac70f`; `SAGUARO_KV_HOST_ARENA` from fix
  2 - exactly the one name its message claims, re-checked); `config/env_reads_allow.txt` +3/-0 (the three new
  reads, nothing removed); `tools/test_repeatable_switches.py` +3, all three inside the NEUTRAL set (lines 324,
  361, 418 within the set opening at :97), no REVIEW entry invented. Re-run here: `tools/check_env_ban.py` rc 0,
  `tools/gen_env_switch_table.py --check` rc 0, `tools/gen_tuning_table.py --check` rc 0, `tools/lint/raw_alloc.py`
  rc 0.
- **The three pin updates (`3fede9aaf0`) verified against the source, not the report:** the pinned strings exist
  verbatim - `const int j = strata::program::idle_vram_pick(cc, keep, admit_slot, admit_give);` at
  `engines/qfn/src/program/generate.cpp:24963` and `while (freeable() < need && *lo_ > floor)` at
  `engines/qfn/src/program/evict_experts.cpp:129`. Each pin now guards the mechanism where the branch moved it; no
  assertion was dropped or weakened (the diff is the call site, the comment and the one added source file).
- **conv-owned-kv's arm CLOSED by construction, re-verified:** `ConvChunks` is referenced only by its own
  `conv_chunks.cpp`/`.hpp` and its test; zero external `bind`/`unbind` callers; the `.bind(` hits in the tree are
  the mtp draft-head bindings (generate.cpp :8307/:13134/:30401/:30798) and mm3's, unrelated to the K/V binding.
  Item 2's mechanism-only delivery, per its PLAN's ratification, holds on the merged tree.
- **The merged generate.cpp syntax-checked rc 0** (`g++ -std=c++20 -fsyntax-only -DSTRATA_VERSION -DCUDART_VERSION`
  against a CPU stub `cuda_runtime.h` under `scratch/review-intp3b/stub`, `-Iengines/qfn/include -Isrc -Iinclude
  -Iruntime/mem/include`): the two branches' include sets do not collide and both start blocks co-parse. (The
  engine's real CUDA/HIP/Metal builds are the manager's - GPU.)
- **Secrets / outside-repo paths, full diff scanned:** the only hits are the report's own environment lines (the
  venv python - the documented exception); no keys, no outside paths in any code or test file.
- **Agent working files:** the only tracked REPORT files are int-14b, int-p3a and int-p3b; no branch
  REPORT/FIX-REPORT/PLAN file is in the tree (the merge-tree parity check shows each one dropped at its merge).
- **Behaviour with the feature OFF:** the merge-tree parity above is the integration's guarantee - the merged tree
  is the union of the branches' reviewed diffs plus the named resolutions and dropped files, and each branch's own
  review carried its OFF-path byte-identity. The four fixes touch no runtime behaviour: two regenerate config/
  tables by the tools' own `--write`/generator routes, one classifies three reads in a test's own list, and the
  pin commit changes three test files only.

## Tests

PLAN-int-p3b names no test modules, so none was re-run here (the run instruction permits only plan-named ones).
The coder's suite record stands as the run's verification: cmake configure rc 0, CPU build rc 0 (196 targets),
ctest 93/93, the 13 engine CPU tests at every branch report's counts, the serve/tools suites with every failure
accounted (the pre-existing set, the documented flakes green in isolation, the one fixed classification). The
serve shutdown-timeout errors and the tools load flakes are listed not fixed, per the plan's own clause - the
right call, the code under test carrying no wave B line.

## GPU work owed to the manager

Carried by REPORT-int-p3b.md's list (the engine's CUDA + HIP gfx906 + Metal builds with the merged wiring - the
stacked include crossings and the three-source strata target are only compiled there - then the per-branch card
work and the integration serve suite on a card box). This review ran no GPU, no engine, no `nvidia-smi`.

## Plan conformance

| PLAN-int-p3b item | status |
|---|---|
| Base: int-p3a (`bcd95ddcbc`) | done - every merge sits on the int-p3a line; the base diff is the wave's union |
| Merge the seven wave B branches, one `--no-ff` each, in the plan's order | done - `c95cb61fd7`, `d51afe01be`, `47f4f0bdd7`, `d095696df0`, `b1065a54d9`, `70a4d2b17a`, `12d7c4893b`; order and ancestry re-verified above |
| On a conflict keep both intents | done - the three conflicted files' resolutions read and verified; the merge-tree parity check reproduces the report's claim for all 7 merges |
| p3-conv-owned-kv delivers item 2's mechanism only (its PLAN's MANAGER RATIFICATION) | done - the start block registers and gates only; bind/unbind have zero callers outside the library and its test; the arm stays CLOSED (verified above) |
| A check failing also on int-p3a is listed, not fixed | done - the report lists the pre-existing set item by item (the tools' 5+2, the serve shutdown flakes, the ZFS-mtime flake, repo_tidy's tracked-file flags); none of the four fixes changes a check's behaviour - generated files by their own routes, the classification list, and the three pins following the branches' reviewed rewirings |
| REPORT-int-p3b.md untracked | done under the run brief's own override, disclosed (N1): the report exists, is committed with `-f` per the brief that named it, and the deviation is the report's open question 1 for the manager |

Rules checked: VER-6 (this review's own conformance - the table above and this line); the merged branches' runtime rule ids (CTX-3a, MEM-1, MEM-6, MEM-7, MEM-11, PERF-7, PERF-9, CFG-2, CFG-3, SCHED-3, LIFE-I1, LIFE-I2, ARCH 2.4/5.5/5.6) are carried by their own branch reviews, which this integration takes as reviewed - the merge adds no runtime behaviour beyond the named resolutions and the four fixes; ref/SPEC-saguaro.md and plans/arch-next are absent from this worktree, so VER-6 is read against the tool's own text and the branch reviews' records.

## Run compliance

REVIEW-RESULT.md the only file written and committed (named-path add, never `git add -A`); `MERGE-STATUS.md`,
`.merge-rc` and everything else left exactly as found. No code edited, no engine touched, no GPU, no
`nvidia-smi`; relative paths only, nothing outside the worktree; every stub and log under `scratch/`; no test
module run (none plan-named); no sub-agents; no questions asked; no `cd`, no `cd ..`, no `git stash`, no
`pkill -f`/`pgrep -f`; no Co-Authored-By / Claude-Session / Assisted-by lines.
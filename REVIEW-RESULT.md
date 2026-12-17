MERGE-WITH-NITS

# REVIEW-RESULT.md - p6-tuning-tomls review (read-only; this file is the only one written)

Review of `git diff 8136ddd99080d235aed6b12d7c31070089edbab7..HEAD` (branch `saguaro/q1-p6-tuning-tomls`,
HEAD `8898beff8f`, 5 commits on the int-14b tip: step 1 `c60d7dcd8a` the seven tuning/<family>.toml,
step 2 `99f20cff49` the loader, the step-1 fix `0991b2dc72`, step 3 `bd553314ce` the test, step 4
`8898beff8f` the report) against `PLAN-p6-tuning-tomls.md` and `REPORT-p6-tuning-tomls.md`. The diff is
10 new files, 5272 insertions, and touches no existing file (`c60d7dcd8a`'s parent is `8136ddd` - the
int-14b tip, the plan's base - verified). Working tree clean before this file.

All runs CPU-only, nothing GPU-bound built or run: `python3 -m unittest tools.test_tuning_tomls -v` -
**27/27 OK** (the plan's named test module, run one at a time; the per-class breakdown matches the
report exactly: SchemaTests 4, ClassTreeTests 13, PolicyTests 1, QfnRowTests 4, Ds4RowTests 2,
NoTableFamilyTests 2, NoBehaviourChangeTests 1); `python3 tools/tuning_schema.py` rc 0 (all seven
clean, 25 classes each - qfn 7 rows, ds4 3, the rest 0); eight negative probes against
`tuning_schema.check()` with in-memory mutations (missing class, missing capability, extra capability,
parent cycle, dangling parent, non-bool arch_specific, string value, family mismatch - all reported
except the dangling parent, N1); and the verification greps/scans below. No engine, no nvidia-smi, no
CUDA/HIP binary.

## Verdict

**MERGE-WITH-NITS.** No correctness bug in the shipped data: I re-read every cited C++ table and
compared it against the TOML rows myself, on top of the test's mechanical re-parse - the values, off
switches and cited line ranges all hold (qfn's 7 rows against `engines/qfn/src/core/nv_defaults.cpp:21-107`
and `engines/qfn/src/core/arch_defaults.cpp:14-124`, ds4's 3 empty rows against
`src/ds4/ds4_arch_defaults.cpp:35-78`, the policy against `tools/gen_tuning_table.py:36,46` and the
committed header `include/saguaro/config/tuning_table_generated.hpp:57-76`). The class tree is identical
in all seven files (I parsed all seven independently) and equals the generator's `ARCH_CLASSES` /
`ARCH_CUTS` / `ARCH_ADJUSTERS` (`tools/gen_tuning_table.py:89-128`). Feature-OFF behaviour is unchanged
by construction - the change is purely additive and nothing reads the new files. The generated-file rule
holds: `serve/qfn_engine.py`, `engines/qfn/serve/server.py`, `tools/gen_tuning_table.py` and
`include/saguaro/config/tuning_table_generated.hpp` are 0-line diffs (verified by `git diff --stat`
over them). No locks, no threads, no new stdout writes; no paths outside the repo; no secrets; no test
changed or weakened (all 10 files are new; `tools/test_gen_tuning_table.py` and `.github/workflows/`
are untouched, so the CI tools-discover pin at `.github/workflows/tests.yml:118` picks the new test up
without disturbing the existing pins - the new files carry 0 occurrences of the literal
`tuning_table_generated` that `tools/test_gen_tuning_table.py:212-233` scans for, grep-verified, and
no getenv/environ read shape that `tools/check_env_ban.py:44-56` fails on). The nits are loader
robustness edges and a commit-message count slip; the observations ride for the manager (the sibling
p6-arch-rows branch's data duplication, and the plan's p6-arch-rows PLAN.md copy, which is impossible
in this repo - the file is in no commit of no ref - with the item's binding constraint honored and
verified).

## Findings

### Blocking

None.

### Nits

- **N1 (loader completeness, future-edit risk only).** `tools/tuning_schema.py:206-219` walks each
  class's `tuning_parent` chain to catch cycles, but a parent name that is neither `""` nor a declared
  class ends the walk silently (`next(...)` at :217 returns None, :219 stops) - no problem is reported.
  Probe: `nv.c61` with `tuning_parent = "nv.c999"` passes `check()` clean. The module's stated contract
  is "reports every problem in it" (`tools/tuning_schema.py:20-24`), and a future hand-edit could plant
  exactly this typo; the shipped data is correct and pinned (`tools/test_tuning_tomls.py:148-163`), so
  nothing is wrong today. Suggest the dangling-reference check lands with P3's resolver, which is the
  first real consumer.
- **N2 (loader edges).** `tools/tuning_schema.py:237-241`: `load()` catches `OSError` and
  `TOMLDecodeError` but not `UnicodeDecodeError` - a non-UTF-8 family file would crash the CLI with a
  traceback instead of the contract's clean `TuningError` line. And :166's `data.get("schema") != 1`
  accepts `schema = true` (Python `True == 1`). Both are edges no shipped file hits; same fix-up
  window as N1.
- **N3 (commit-message count slip, historical).** `0991b2dc72`'s message says "the diff is the three
  adjuster/tuning_cut lines per file, 7 files x 3 lines"; `git show --stat` gives 28 insertions / 28
  deletions over the 7 files - 4 lines each: the nv.c60 `adjusters` content line (`[]` ->
  `["pattn_sm60"]`, the defect the test found) plus the 3 quoting-style lines (nv.c61's
  `tuning_cut`/`adjusters`, amd.rdna4's `adjusters`). The resulting tree is correct -
  `test_cuts_and_adjusters_match_the_generator` (`tools/test_tuning_tomls.py:158-163`) pins all three
  adjusters and the cut against the generator - so this is a miscount in a historical message, not a
  content issue. `REPORT-p6-tuning-tomls.md:162-165` describes the fix accurately.

### Observations (for the manager, not defects of this change)

- **O1 (integration: the same 10 tables will live in two TOML homes until reconciled).** The sibling
  branch `saguaro/q1-p6-arch-rows` (P6 item 6) shares this base (`git merge-base` = `8136ddd`) and
  moves the same compiled default tables - nv_defaults.cpp's four cc tables, arch_defaults.cpp's
  gfx12/gfx1151/integrated tables, ds4's three - into `runtime/tuning/qfn.toml` + `runtime/tuning/ds4.toml`
  -> `include/saguaro/config/arch_rows_generated.hpp`, rewiring the lookups (commits `66a7c1e4df`,
  `3cf2f925a5`, `4bbb0f7ac0`, `933e25235b`; report `bf388c1fde`; reviewed MERGE-WITH-NITS at its tip
  `7e010f6859`). The two branches have **zero file overlap** (this branch adds `tuning/*.toml`,
  `tools/tuning_schema.py`, `tools/test_tuning_tomls.py`, the report; the sibling never touches those
  paths and this branch never touches the sibling's), so merging is file-conflict-free - but the same
  values will then exist in two places (`tuning/<family>.toml`'s rows vs `runtime/tuning/*.toml`'s
  rows), each pinned to the same C++ sources. The sibling's report already anticipates this item's
  involvement ("item 2 re-keys the rows"; "the gfx12 two-row duplication collapses to one amd.rdna4
  row in item 2"), and neither branch reads the other's files (verified here: nothing under
  src/, engines/, serve/, include/ names a `tuning/<family>.toml` - my grep plus the test's scan at
  `tools/test_tuning_tomls.py:328-347`; `runtime/tuning/` does not exist on this branch), so neither
  branch changes behaviour on its own. The reconciliation order belongs to the manager, not to a fix
  on either branch.
- **O2 (the plan's p6-arch-rows PLAN.md copy is impossible in this repo - binding constraint honored).**
  `PLAN-p6-tuning-tomls.md:3-4` says to check what p6-arch-rows is doing via
  `plans/q1/p6-arch-rows/PLAN.md` - "copy it to ref/; do not edit the same files: it owns
  arch_defaults.cpp/nv_defaults.cpp rows". The copy could not be made: that path exists neither in
  this worktree nor in any commit of any ref of this repo (verified: `git log --all -- "plans/*"` is
  empty; the sibling branch's tree carries `REPORT-p6-arch-rows.md` and `REVIEW-RESULT.md` but no PLAN
  file). The coder disclosed it (`REPORT-p6-tuning-tomls.md:206-210`, open question 6) and honored the
  item's binding half: `engines/qfn/src/core/nv_defaults.cpp` and `engines/qfn/src/core/arch_defaults.cpp`
  are 0-line diffs on this branch (verified), and the qfn rows keep the exact-cc `arch` keys so item 6's
  matching removal has the mapping to convert (`tuning/qfn.toml:608-626`'s notes say so). This review
  judges the sub-item impossible rather than skipped - the file to copy does not exist anywhere the
  coder could reach - so it is not a conformance failure; the manager should coordinate the two items
  from the supervisor's `plans/q1/p6-arch-rows/PLAN.md`, which is outside this worktree.

## The brief's checks, item by item

- **Correctness.** The row values, off switches, `when` conditions, class assignments and source
  citations were verified two ways: the test's mechanical re-parse (`tools/test_tuning_tomls.py:251-280`
  compares every pair and checks every cited line range covers its pairs; :282-288 pins the igpu row's
  off switch to the enable rule `arch_defaults.cpp:84-91`; :298-310 pins ds4's tables empty) and my own
  reading of `engines/qfn/src/core/nv_defaults.cpp`, `arch_defaults.cpp`, `src/ds4/ds4_arch_defaults.cpp`
  against `tuning/qfn.toml:608-740` and `tuning/ds4.toml:608-631`. Spot-verified evidence cites too:
  `dp4a`'s 6.1 note (`engines/qfn/include/strata/kernels/dp4a.hpp:7`), the WMMA target lists
  (`engines/qfn/include/strata/kernels/gfx_arch.hpp:23-31`), sm_100/RDNA4 non-inheritance
  (`ref/ARCH-saguaro.md:417-418`), the igpu default-on ruling
  (`engines/qfn/include/strata/core/arch_defaults.hpp:28-33`), the int8-TC-needs-sm_75 note
  (`src/ds4/ds4_arch_defaults.cpp:38-40`), the policy decisions (`ref/DECISIONS.md:15,19,41` - D-001's
  "answer_reserve 32K, compiled per family", D-005's "tuned values must be real defaults", D-027's
  "DS4's 120 s folds in"), and the item's exact text (`ref/PLAN-migration.md:251-252`). The report's
  claims I could check all held, including the test counts, the CLI rc, the "stays compiled" reasoning
  (the opt-in spec-adapt pair really is gated on `SAGUARO_SPEC_ADAPT_SM86=1`,
  `nv_defaults.cpp:146`; the UMA-arena really is marked "NOT a default", `arch_defaults.cpp:93-103`),
  and the seven-open-questions honesty.
- **Feature OFF / behaviour unchanged.** Byte-identical paths: the diff adds 10 files and edits none,
  so every existing code path is untouched by construction; and nothing reads the new files - my grep
  over src/, engines/, serve/, include/, tools/, config/, configs/ finds no reader outside
  `tools/tuning_schema.py` + `tools/test_tuning_tomls.py`, matching the test's own scan
  (`tools/test_tuning_tomls.py:328-347`, passing).
- **Locks / threads / stdout.** The change adds no locks and no threads; the two new modules are
  single-threaded; the schema CLI prints one sequential line per family (`tools/tuning_schema.py:269-285`);
  no engine stdout or startup line is touched.
- **Generated file.** `serve/qfn_engine.py` 0-line diff (as are `engines/qfn/serve/server.py`,
  `tools/extract_qfn_engine.py`, `tools/gen_tuning_table.py`, `include/saguaro/config/tuning_table_generated.hpp`
  - verified by `git diff --stat` over all of them); the committed header still matches its generator's
  data (the policy test reads the header directly, `tools/test_tuning_tomls.py:231-241`).
- **Tests exercise the change.** Yes: the test imports the shipped loader and generator, loads all
  seven TOMLs, re-parses the cited C++ and the committed header, and compares - it does not restate the
  TOML's own claims. It earned its keep: the step-1 defect it found (nv.c60's missing `pattn_sm60`
  adjuster, fix `0991b2dc72`) is real against the generator's `ARCH_ADJUSTERS`
  (`tools/gen_tuning_table.py:123-127`). No pre-existing test was changed or weakened - all 10 files
  are new, and the adjacent pins (`tools/test_gen_tuning_table.py`, `.github/workflows/tests.yml`) are
  0-line diffs; the report's grep-verified adjacency claims (the header-scan literal, the env-ban read
  shapes) check out against `tools/test_gen_tuning_table.py:212-233` and `tools/check_env_ban.py:14-56`.
- **Paths / secrets.** No absolute paths, no secrets, no attribution lines in any new file or commit
  message (grepped); the new code is root-relative (`tools/tuning_schema.py:41-42`).

## Plan conformance

`PLAN-p6-tuning-tomls.md` carries no numbered items - it is one paragraph of requirements; each is
listed below with its status and commit.

| # | Plan requirement | Status | Evidence |
|---|---|---|---|
| 1 | Read ref/PLAN-migration.md P6 item 2 (exact text), the SPEC rules it names, ref/DECISIONS.md | done | The item's exact text at `ref/PLAN-migration.md:251-252`, CFG-5/6/7 at `ref/SPEC-saguaro.md:254-256`, D-001/D-005/D-027 at `ref/DECISIONS.md:15,19,41` - all verified present and quoted correctly by `REPORT-p6-tuning-tomls.md:8-26`; the work commits cite them |
| 2 | Check what p6-arch-rows is doing; copy plans/q1/p6-arch-rows/PLAN.md to ref/ | impossible - the file exists in no commit of no ref of this repo (verified: `git log --all -- "plans/*"` empty; the sibling branch carries no PLAN file either); disclosed, and the item's binding constraint (row 3) honored | `REPORT-p6-tuning-tomls.md:206-210` (open question 6); this review's O2; the manager coordinates from the supervisor's tree, outside this worktree |
| 3 | Do not edit the same files p6-arch-rows owns (arch_defaults.cpp / nv_defaults.cpp rows) | done | Both files 0-line diffs on this branch (verified); the whole diff is 10 new files; the qfn rows keep the exact-cc keys item 6 converts (`tuning/qfn.toml:608-626` notes) |
| 4 | Build tuning/<family>.toml for the seven families (qfn, ds4, glm, ik2, hy4, ling, mm3) | done (`c60d7dcd8a`) | `tuning/` holds exactly the seven (pinned by `tools/test_tuning_tomls.py:134-136`; verified by directory listing) |
| 5 | With the class tree | done (`c60d7dcd8a` + fix `0991b2dc72`) | The 25 CFG-5 classes identical in all seven files (I parsed all seven independently; pinned at `tools/test_tuning_tomls.py:148-156`) and equal to the generator's `ARCH_CLASSES` in the spec's order (`tools/gen_tuning_table.py:89-117`) |
| 6 | Capabilities declared per class, not inherited; tuning cuts (CFG-5) | done (`c60d7dcd8a` + fix `0991b2dc72`) | All twelve CFG-5 capabilities declared on every class (`tools/tuning_schema.py:115-125` enforces; `tools/test_tuning_tomls.py:225-227` pins), declarations evidence-cited (dp4a.hpp:7, gfx_arch.hpp:23-31, ARCH-saguaro.md:417-418, ds4_arch_defaults.cpp:38-40, the Metal/CPU kernels - test :177-223); the cut (nv.c61 fp16) and the three adjusters equal the generator's `ARCH_CUTS`/`ARCH_ADJUSTERS` (`tools/gen_tuning_table.py:119-128`, test :158-168); `arch_specific` only on the two `a` classes (test :170-172) |
| 7 | Values moved from today's compiled defaults with their source line cited | done (`c60d7dcd8a` + fix `0991b2dc72`) | qfn's 7 rows (`tuning/qfn.toml:608-740`) and ds4's 3 empty rows (`tuning/ds4.toml:608-631`) verified pair by pair against `nv_defaults.cpp:21-107`, `arch_defaults.cpp:14-124`, `ds4_arch_defaults.cpp:35-78` - by my reading and by the test's re-parse with cited-range coverage (`tools/test_tuning_tomls.py:251-310`); the five no-table families verified to have no arch-default source (test :313-324; my independent grep agrees) |
| 8 | A loader + schema check in tools/ | done (`99f20cff49`) | `tools/tuning_schema.py`; ran rc 0 on all seven here; eight negative probes reported except the dangling-parent edge (N1) |
| 9 | A test that the TOML values equal today's compiled defaults (no behaviour change) | done (`bd553314ce`) | `tools/test_tuning_tomls.py` 27/27 OK re-run here (CPU only); the policy pins equal the generator's constants AND the committed header's `kAnswerReserve`/`kRecentS` (test :231-241; header :57-76); the no-behaviour-change scan (test :328-347) passes and my independent grep agrees |
| 10 | REPORT-p6-tuning-tomls.md: per family what moved, what stays compiled and why, open questions | done (`8898beff8f`) | `REPORT-p6-tuning-tomls.md:69-132` (per family), :88-124 (what stays compiled and why, each with its reason verified above), :183-212 (seven open questions, all honest) |
| 11 | Constraints: base int-14b, CPU only, one commit per step | done | `c60d7dcd8a`'s parent is `8136ddd` (verified); every run CPU-only (mine and the report's - no binary built or run); 5 commits as the report lists (:38-44) |

No required item was skipped by the coder: the one sub-item not done (row 2's copy) is impossible in
this repo - the file to copy exists nowhere in it - and the constraint that sub-item exists to serve
(row 3) is honored and verified. No test was changed from answering to refusing, and no assertion was
weakened anywhere in the diff.

## GPU tests owed to the manager

None from this item - it is CPU-only Python and data, nothing was built or run (the report's
`REPORT-p6-tuning-tomls.md:173-181` says the same and I agree; the CFG-7 build matrix, the fake-device
resolves and the kernel-variant registry are P6 items 3/7, not this one). When P3's resolver or the
arch-row conversion wires these files on, the card hosts (mangonel/mortar/Paul/the Mac) owe the usual
gate rounds; nothing here changes a running engine, so no card time is owed for this diff itself.

Rules checked: CFG-5, CFG-6 (ref/SPEC-saguaro.md - the plans/arch-next/SPEC-saguaro.md this brief names
is absent from this worktree); D-001, D-005, D-027 (ref/DECISIONS.md); ARCH 4/4.1 (ref/ARCH-saguaro.md)
as cited by the change; plus the plan's own constraints (base, CPU only, the owned-files boundary).

---

REVIEW-RESULT.md the only file written and committed; no code edited; no GPU, no engine, no
nvidia-smi; no path outside the worktree (the sibling branch checked via in-repo git objects only);
relative paths only; no cd, no git stash, no git add -A; the plan's named test module run one at a
time; no sub-agents; no questions asked; no attribution lines.
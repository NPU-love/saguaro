# FIX-REPORT.md - the pass-9 review-fix run's report

Replaces the pass-8 round's report (35a6e858fb). Answers every REVIEW-RESULT.md (pass 9, b4a843215c, diff
edc1808e66..35a6e858fb) finding finding -> what changed or why not. **No code commit this round**: the review
found no new code defects ("Code review - no new defects found") and lists no nits, and its single FIX-FIRST
item (F1) is a manager act that no coder round inside this worktree can close - re-verified first-hand below,
including two new pieces of evidence this round (the sibling's divergence point and a full first-hand read of
the sibling bench's selftest()). The plan's test list was re-run CPU-only, one at a time, and is green on this
state. The review's own O1 recommendation stands: take the manager act rather than queue another round - this
round adds nothing to the tree beyond this report, exactly as passes 4-8 did on the same blocker.

## F1 (FIX-FIRST, the sole blocker) - PLAN 2(b): "a header both use" - the bench never adopts the shared core

**NO CHANGE - not fixable in this worktree; resolution is the manager's, as the review itself states ("no coder
round inside this worktree can close it").** Every blocking claim re-verified first-hand this round against the
tree and the git history, not from the prior rounds' memory:

- The bench is not here: `git ls-tree HEAD tools/bench` is empty (no `tools/bench` in HEAD's tree).
- The bench lives only on the unmerged sibling `saguaro/q1-p25-remap-bench`: its `tools/bench/` is README.md +
  vmm_remap_bench.cu (commits 1fb54f73e8..a1934675b9, none in this branch's history), and
  `git grep -l binding_selftest saguaro/q1-p25-remap-bench -- tools/` = no match - the adoption has not
  happened on that side either.
- `REPORT-vmm-remap.md` - the report the verdict table's rows would be filled from - exists nowhere in the
  repo's history: `git log --all -- '*REPORT-vmm-remap*'` = 0 commits.
- NEW this round - the two branches have genuinely diverged: `git merge-base HEAD saguaro/q1-p25-remap-bench`
  = d252157ace, which predates this branch's base, so "merge P2.5" is a real branch merge with P2.5's own
  history and review state, not a fast-forward or a file copy - an integration act, not a coder edit.
- The shared core side of 2(b) is done and is the best achievable state here:
  `runtime/mem/include/saguaro/mem/binding_selftest_core.hpp` exists, names the bench as the intended second
  consumer (`:1-17`), and is used by the engine's self-test (`runtime/mem/src/binding_selftest.cpp:13`) and its
  CPU test; it carries the device pin + fail-fast (`:110-137`) the bench inherits for free at adoption.

Why the remaining half cannot be done by a coder round here (re-confirmed with a full first-hand read of the
sibling's selftest() this round - excerpt at scratch/fix9_sibling_bench.cu:1144-1239):

- Adoption is an integration judgment, not a drop-in: the sibling bench's `selftest()` is the same
  reserve/map/checksum/unmap skeleton but a richer on-card variant - built on the bench's OWN driver-API
  wrappers (vmm_query/vmm_reserve/vmm_create/vmm_map/vmm_access/vmm_unmap/vmm_release/vmm_addr_free), with a
  captured graph replayed every cycle (fill_k + partial_k/reduce_k), a kernel-side expected_checksum, a
  vmm_access check and a configurable --selftest-n - while the shared core is built on the engine's
  strata::core::VmmRange with fixed kChunks and a host-side memcpy checksum. "Both use" means either the bench
  links the engine's VMM core and gives up its on-card steps, or the core is refactored into a superset of
  both - the manager's call at P2.5's merge (the review's resolution option (a)). The sibling's own N2 comment
  (scratch/fix9_sibling_bench.cu:1167-1168) already anticipates "P3's lift into the engine's binding probe",
  so the two sides were designed to converge - but which API layer wins is exactly the judgment that needs the
  merge plus on-card verification this CPU-only job may not do.
- Pulling the bench in from the sibling instead would (a) create a diverged add/add of
  tools/bench/vmm_remap_bench.cu that conflicts at precisely the merge the resolution depends on, (b) ship a
  GPU-only adaptation unverifiable in this CPU-only worktree (no card, cards off-limits - a .cu edit here could
  not even be compile-checked), and (c) preempt a judgment the manager reserved.
- Re-scoping 2(b) via a PLAN-UPDATE (the review's resolution option (b), as was done for 1(b) on 12-17) is a
  manager act - the manager's document, which a coder cannot write (the existing PLAN-UPDATE-manager-
  remap-verdicts.md re-scopes 1(b) only, by its own text).

F1's resolution, spelled out for the manager (unchanged from the review): (a) merge P2.5 and have the bench
adopt `binding_selftest_map_checksum_unmap()` (binding_selftest_core.hpp:110), deciding the fate of its richer
on-card steps - the bench then inherits the device pin and the pin fail-fast for free; or (b) re-scope 2(b)
with a PLAN-UPDATE. Until then, no coder round inside this worktree can close it.

## Nits

None - the pass-9 review lists no nits ("Code review - no new defects found"; the only findings-section entry
is F1). O1 and O2 are observations, not findings, and are answered below.

## O1 (process) - the loop has converged

Acknowledged; the review's recommendation stands and this round honors it: the tree is in its best achievable
state in this worktree, the sole blocker is closable only by a manager act (merge P2.5 + bench adoption, or
re-scope 2(b)), and queueing another coder/reviewer round would not change the tree. This round's only
artifact is this report.

## O2 - the fake test's pin when the table is filled after CB0

Confirmed. When the manager fills `kRemapVerdictTable`'s verdict + date rows from REPORT-vmm-remap.md after
CB0, `runtime/mem/tests/binding_selftest_fake_test.cpp`'s "verdict Unknown -> pointer_table" pin (the
unknown-verdict + pointer_table checks at :83-96) must be updated in the same commit: a cuda/linux ok row + the
fake's VMM + a passing self-test would make the fake's probe reach remap. `binding_test.cpp`'s structure checks
survive the fill by design (the Unknown-conditional checks skip a filled row), so no change is needed there.
No tree change is owed now - the table ships Unknown (d594673dd0) and the pin holds.

## Plan conformance

Every numbered item the PLAN (and the PLAN-UPDATE it names as binding for 1(b)) requires, done (commit) or
missing:

| item | requirement | status |
|---|---|---|
| 1(a) | `binding.hpp`: `enum class Binding` + `choose(device facts, verdict, selftest)` gated on VMM + verdict + self-test | done - 2eba1e8b7a, refined d594673dd0 |
| 1(b) | verdict table, re-scoped by the manager's PLAN-UPDATE to all-rows-Unknown + structure-not-verdict tests | done - d594673dd0, graded against the PLAN-UPDATE text per its own instruction |
| 1-fallback | pointer_table where the backend has the path, else copy (Q11) | done - 2eba1e8b7a, pinned binding_test.cpp |
| 2 | 10-iteration self-test sharing the bench's core - "a header both use" | half done - shared core + engine self-test + CPU test done (f8407d94f3); the bench adopting the header is missing - the bench is not in this worktree (F1; resolution is the manager's) |
| 3 | call once per device at QFN load, one stderr line; nothing consumes the result | done - dd423717c1 |
| 3-tests | `choose()` truth table on CPU; self-test runs on gpu::fake | done - both green, re-run this round |
| run list | Run ONLY the new tests + tools/check_hip_compat.py | done - re-run this round, one at a time, all CPU |

The single missing half of item 2 is what keeps the verdict FIX-FIRST per the brief's binding rule; it is
closable only by a manager act (F1).

## Tests re-run this round (the plan's list only, one at a time, all CPU)

No GPU, no engine, no nvidia-smi; no CUDA/HIP test binaries run; logs under scratch/:

- `ninja -C scratch/build mem_binding_test gpu_fake_binding_selftest_test` - rc 0, "no work to do" (the tree
  is unchanged since the pass-9 review; that round committed REVIEW-RESULT.md only) - scratch/fix9_build.log
- `mem_binding_test` - PASS: 79 checks OK - scratch/fix9_binding_test.log
- `gpu_fake_binding_selftest_test` - PASS: self-test 10/10 on gpu::fake; unpinnable device fails fast; probe ->
  pointer_table, verdict Unknown - scratch/fix9_selftest_test.log
- `tools/check_hip_compat.py` - PASS (rc 0; the `<string>:1 SyntaxWarning` is pre-existing - the tool is
  untouched by this diff) - scratch/fix9_hip_compat.log

## GPU work left to the manager (CB1 - none run here)

Per the review's list, unchanged:

1. The engine's CUDA + HIP builds: `binding_selftest.cpp` in `strata_engine` + the load line in
   `generate.cpp` are not compiled on this CPU-only box (the fake-compat compile is a proxy, not a substitute).
2. The Mac/Metal build+link: `strata_metal_host` carries `binding_selftest.cpp`
   (engines/qfn/metal/CMakeLists.txt:141-142).
3. The on-card load-line smoke: `binding CUDA<n>: ...` once per device with the expected binding (today
   `pointer_table` on CUDA/HIP Linux, `copy` on Metal/Windows, every reason naming the Unknown verdict) and
   the self-test NOT running while the table is Unknown; plus the multi-device pin/fail-fast once verdicts land.
4. P2.5's CB0 card runs -> `REPORT-vmm-remap.md` -> fill `kRemapVerdictTable`'s verdict + date rows (in the
   same commit, update `binding_selftest_fake_test.cpp:83-96`'s "verdict Unknown -> pointer_table" pin - see
   O2; `binding_test.cpp`'s structure checks survive the fill by design), and merge P2.5 + have the bench adopt
   `binding_selftest_map_checksum_unmap` - which closes F1. The D-025 pointer-table <= 0.5 % A/B
   (`p3-pointer-table`) rides with it.

## Rules checked

PERF-7 (ref/SPEC-saguaro.md:219 - unchanged; no code changed this round), D-025, ARCH 5.5/20, Q11. No new rule
surface: this round edits no code.

Process notes: relative paths only; no path outside the worktree touched (the sibling branch was inspected via
git object reads only); no cd, no git stash, no git add -A (named-path commit); no sub-agents; no questions
asked; no attribution lines.
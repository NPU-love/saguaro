# REVIEW-RESULT.md - p6-arch-rows review (local agent, read-only)

VERDICT: MERGE-WITH-NITS

Reviewed `git diff 8136ddd99080d235aed6b12d7c31070089edbab7..HEAD` (5 commits: 66a7c1e4df the rows,
3cf2f925a5 the generator, 4bbb0f7ac0 the lookups, 933e25235b the proof, bf388c1fde the report) against
PLAN-p6-arch-rows.md and REPORT-p6-arch-rows.md. No correctness bug found; the plan's hard constraints
(identical resolution, no value changed, no GPU) are proven and were re-verified here. Four nits/notes
below, none blocking.

## Plan conformance

PLAN-p6-arch-rows.md is one paragraph with no numbered items; its clauses are the items. ref/PLAN-migration.md,
ref/ARCH-saguaro.md and ref/DECISIONS.md are named as references, not as binding PLAN-UPDATEs/RCAs.

| # | Plan clause | Status |
|---|---|---|
| 1 | The compiled per-arch defaults (arch_defaults.cpp, nv_defaults.cpp and the HIP/RDNA equivalents - find them) become rows of tuning/<family>.toml | done (66a7c1e4df): runtime/tuning/qfn.toml (10 rows) + runtime/tuning/ds4.toml (4 empty rows); the HIP/RDNA equivalents found and moved: engines/qfn/src/core/arch_defaults.cpp (gfx1200/1201, gfx1151, the igpu prompt set) and src/ds4/ds4_arch_defaults.cpp (sm_61/75, gfx1200/1201) |
| 2 | In the p2-tuning-gen format (runtime/tuning, the generator in tools/) | done (3cf2f925a5): tools/gen_tuning_table.py (the p2-tuning-gen generator) extended with a validated load_rows() + render_arch_rows(); the row format documented at the top of each TOML (no TOML format pre-existed at base - runtime/tuning/ is new - so the generator's own contract defines it) |
| 3 | A generated C++ table that the existing lookup reads instead of its hand-written switch | done (3cf2f925a5 + 4bbb0f7ac0): include/saguaro/config/arch_rows_generated.hpp (5 arrays, 14 rows, GENERATED banner); nv_default_env, arch_default_env, igpu_default_env and both ds4_default_env shapes read the rows; signatures, apply* functions, startup lines, off-switch read shapes untouched; CMake paths added where the lookups compile (CMakeLists.txt:418, CMakeLists.txt:1014, engines/qfn/CMakeLists.txt:48, engines/qfn/metal/CMakeLists.txt:135) |
| 4 | The resolved value for EVERY (arch, key) pair identical before and after, proved by tools/tuning/arch_rows_equiv.py enumerating every cc / gfx target the old tables match (sm_60..sm_120, gfx906..gfx1201, Metal) and every key | done (933e25235b), re-verified here: `python3 tools/tuning/arch_rows_equiv.py` rc 0 - old = git 8136ddd990 compiled against the tree's headers (headers verified unchanged since base, or the proof stops), new = the tree, 25 passes x 344 sections, dumps byte-identical, every row old==new and new==TOML; the enumeration is a superset (sm_60..sm_129, gfx900..gfx1201 + suffixed forms + over-match traps + the Metal-ish inputs) |
| 5 | Do not change any value | done: the proof's new==TOML half plus my own value-for-value read of the old switches (in the diff) against the TOMLs and the generated header - all 14 rows match, order included |
| 6 | REPORT-p6-arch-rows.md, the equivalence table, "Rules checked" | done (bf388c1fde): all three present in the report |
| 7 | No GPU | honored: nothing here ran a GPU, an engine or nvidia-smi; the report lists the GPU work owed to the manager (CUDA 12.x/13.x + HIP gfx906 engine builds, the Mac Metal build, the SAGUARO_QFN=ON parent build, the card-side start-up lines) |

Scoping note checked (report's own disclosure): the plan's ref/DECISIONS.md parenthetical "rows by class,
exact-cc matching replaced by the class tree" is the CFG-4/CFG-5 direction, not a required item of THIS plan -
the plan's binding constraints ("no behaviour change", "Do not change any value", "every cc / gfx target the
old tables match") mandate today's exact matching, and the class tree is ref/PLAN-migration.md P6 item 2's
work ("tuning/*.toml for every family with the class tree"). Each row records its CFG-5 class for item 2's
resolver. Judged in-scope and disclosed; not a missing item.

## Findings

Correctness: none. Verified specifically:

- Values moved value for value: the old switches (diff) vs runtime/tuning/*.toml vs
  include/saguaro/config/arch_rows_generated.hpp - all 14 rows, order included (sm_86:9, sm_75:9, sm_60:8,
  sm_61:6; gfx1200/1201:6+6, gfx1151:19; igpu gfx1103/1150/1151:5x3; ds4 4 empty rows).
- Matching semantics preserved: nv via cc_major_of/cc_minor_of + exact "sm_%d%d" (nv_defaults.cpp:29,
  emulation folded as today); arch via gfx_arch_is - the same function gfx_arch_is_gfx12/gfx1151 wrap
  (gfx_arch.hpp:16,33,36); igpu gated by the unchanged igpu_prompt_defaults_arch (arch_defaults.cpp:43-46),
  whose three targets are exactly the three igpu rows, so the "cannot happen" null-row path holds;
  ds4 uses raw major/minor (no emulation, as today) and gcn_is (a copy of gfx_arch_is).
- Feature OFF unchanged: the 22 off-switch passes (=0 and =1 x 11 switches) are byte-identical old vs new
  (re-run rc 0); the apply* functions, user-wins rule and startup lines are 0-line diffs.
- Locks/threads/stdout: the lookups stay pure env-reading functions; no lock acquired anywhere in the
  change; no new stdout writes (the proof driver's stdout is its own harness); no nested acquire risk.
- Generated-file rule: serve/qfn_engine.py and engines/qfn/serve/server.py are 0-line diffs;
  arch_rows_generated.hpp is generated by tools/gen_tuning_table.py from the committed TOMLs, pinned by
  --check (re-run rc 0) and by tools/test_gen_tuning_table.py's header tests; tuning_table_generated.hpp
  is a 0-line diff with its pins untouched.
- Tests not weakened: the generator test is additive (+10 tests); the four C++ arch test files
  (nv_defaults_test.cpp, arch_defaults_test.cpp, arch_kernel_map_test.cpp, ds4_arch_defaults_test.cpp)
  are 0-line diffs; no test changed from answered to refused.
- No paths outside the repo (the proof writes under scratch/; the tests' tempdirs honour TMPDIR), no
  secrets, no attribution trailers (checked on all 5 commits), named-path commits only.
- CMake: no shadowing risk - the repo root's include/ holds maya/ + saguaro/config/ only, engines/qfn's
  holds strata/ only; the directory-scope edit mirrors the Ledger's precedent above it
  (engines/qfn/CMakeLists.txt:41,48).

Nits / notes (none blocking):

- N1 (maintainability): arch_default_env and ds4_default_env keep the off-switch literal getenv reads and
  pick the switch by hardcoded classification (gfx_arch_is_gfx12 at engines/qfn/src/core/arch_defaults.cpp:31;
  the major/minor branches at src/ds4/ds4_arch_defaults.cpp:55,60), so row->off_switch is recorded but unused
  at read time in those lookups. A future row whose off_switch drifted from its hardcoded branch would read
  the wrong switch silently; today it is pinned by the generator test's ROWS shape table and the proof.
  Suggested follow-up (not now): the generator could cross-check each row's off_switch against the literals
  in LOOKUP_SOURCE's file.
- N2 (review coverage): the plan names no test modules, so per my run constraints I ran only the plan-named
  proof and the generator/env tools - the four C++ arch test modules were NOT re-run here. Their files are
  0-line diffs and the proof compiles the same three sources -Wall -Wextra clean, so the report's "all OK"
  is credible but taken on trust; the manager's integration run covers them.
- N3 (verified by reading only): engines/qfn/metal/CMakeLists.txt:135 is macOS-only and cannot be built
  here - disclosed by the report; the header is pure C++ (<cstddef> only) and ${SAGUARO_ROOT}/../../include
  resolves to the repo root's include/ (SAGUARO_ROOT = engines/qfn, metal/CMakeLists.txt:42).
- N4 (pre-existing, preserved): the four QFN NV off-switch names (SAGUARO_SM86_PERF, SAGUARO_SM60_PERF,
  SAGUARO_SM75_STACK, SAGUARO_SM61_DEFAULTS) stay out of serve/env_switches.py because the off() helper
  shape predates the literal-getenv scan (nv_defaults.cpp:14-17,37-42) - unchanged by this plan, which
  mandates no behaviour change; the report's open question 2 sends them to P6 item 5's names.csv.
  check_env_ban.py rc 0 and gen_env_switch_table.py --check rc 0 re-verified here (serve/env_switches.py
  0-line diff, allowlist untouched).

## GPU work owed to the manager (nothing GPU ran here)

1. The CUDA engine builds (CUDA 12.x + 13.x): strata_engine compiles nv_defaults.cpp / arch_defaults.cpp
   under the GPU guard and links them.
2. The HIP gfx906 engine build: the same sources through the HIP backend.
3. The Mac Metal build (engines/qfn/metal): strata_metal_host with the new include path (N3).
4. The parent build with SAGUARO_QFN=ON: the engines/qfn/CMakeLists.txt edit beyond the standalone configure.
5. The card-side start-up lines ("N exact speed switches on by default") on the production hosts - the
   proof shows the lookups' output identical, so this only closes the loop.

## Rules checked

CFG-1, CFG-2, CFG-4, CFG-5, ARCH 4/4.1, BLD-1, D-005, D-024 (ref/SPEC-saguaro.md and ref/DECISIONS.md in
this worktree; the report's citations verified against them, incl. CFG-5's class set the generator validates
and CFG-4's exact-arch-row layer the rows are).

Review run: read-only; REVIEW-RESULT.md the only file written (force-added past the shared info/exclude
that names REVIEW-RESULT.md, the house way); no code edited; no GPU, no engine, no nvidia-smi; no path
outside the worktree; relative paths only; no cd, no git stash, no git add -A; the plan-named proof and the
generator/env tools run one at a time, CPU only, scratch/ for temp files; no sub-agents; no questions asked;
no attribution lines.
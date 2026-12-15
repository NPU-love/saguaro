# REVIEW-RESULT — ds4-arch-tables (diff 482bf006..HEAD vs PLAN-ds4-arch-tables.md / REPORT-ds4-arch-tables.md)

**Verdict: MERGE-WITH-NITS** — the mechanism is faithful to QFN's `nv_defaults.cpp` / `arch_defaults.cpp`, the plan's
call site and named test are in place and the test passes; the only findings are nits and disclosures (none block a merge,
none change behaviour with the tables empty).

## What was checked and how

- Read the full diff (`git diff 482bf006..HEAD`: 8 files, +510/-1) and the five commits (one per part, named-path
  `git add`, no attribution lines — verified per commit with `git show --stat`).
- Compared the new code against the QFN references it claims to mirror: `engines/qfn/src/core/nv_defaults.cpp:18-115`
  (tables + user-wins apply + log line), `engines/qfn/src/core/arch_defaults.cpp:12-77,126-149` (gcnArchName rows,
  literal-getenv off-switches, `set_default`), `engines/qfn/include/strata/kernels/gfx_arch.hpp:16-21` (`gfx_arch_is`),
  `engines/qfn/src/program/generate.cpp:3837-3896` (the two call blocks).
- Verified the call site's placement claim: `--version` returns at src/ds4/ds4_main.cpp:5386-5389, `--pack-info` at
  :5433-5439, the bad-args `usage()`/return 2 at :5424-5463 — all above the new block at :5523-5569, which sits before
  `maya::ds4::Model m;` / `m.load()` at :5571. The plan's "after device detection, before the load reads the engine's
  switches" is met; no CUDA API call exists in main above the block (searched :5290-5520), so the block is the first.
- Symbol availability for the un-compiled `ds4_main.cpp` (no nvcc/HIP here): CUDA branch — `<cuda_runtime_api.h>`
  (src/ds4/ds4_main.cpp:76) and `<cuda_runtime.h>` via include/maya/core/vram_mark.hpp:6 declare
  `cudaGetDeviceCount` / `cudaDeviceGetAttribute` / `cudaDeviceProp`; `cudaDevAttrComputeCapabilityMajor/Minor` are
  used elsewhere in this tree (src/core/glm_prefill.cu:263-264, src/ling/ling_kernels.cu:2013), so they are compatible
  with the tree's toolkit. HIP branch — the shim include/maya/hip_compat/cuda_runtime.h maps `cudaGetDeviceCount`
  (:84), `cudaGetDeviceProperties` (:85), `cudaDeviceProp` (:43) and both `cudaDevAttr*` (:29-30); `hipDeviceProp_t`
  carries `gcnArchName`. `MAYA_USE_HIP` is this tree's macro (src/ds4/ds4_gguf.cu:11 etc.), and the maya-ds4 target
  exists only under `MAYA_ENABLE_CUDA OR MAYA_ENABLE_HIP` (CMakeLists.txt:1065). The compile is owed to the manager
  (REPORT §4.1) — consistent with the run rule.
- Feature-OFF byte-identity: the tables ship empty (src/ds4/ds4_arch_defaults.cpp:33-78 — every branch returns an
  empty vector; the off-switch reads only guard the empty result), so `apply_ds4_defaults` sets nothing, prints
  nothing, and returns nothing on every card — verified by reading both apply bodies (:80-112) and by the test's
  apply checks (tests/ds4_arch_defaults_test.cpp:83-90). Output with the feature off is unchanged; the only new
  off-path behaviour is the read-only driver queries in the call block (see N3).
- Locks / threads / stdout interleaving: no locks anywhere in the change; the block runs single-threaded in main
  before any thread is spawned; the log line goes to stderr in one `fprintf` sequence (ds4_arch_defaults.cpp:90-93,
  106-109), the same shape as QFN's (nv_defaults.cpp:109-112). No issue.
- Generated files: `serve/qfn_engine.py` is not in the diff (untouched). `serve/env_switches.py` (+3, the three
  off-switch names, correctly alphabetised) — re-verified myself: `python3 tools/gen_env_switch_table.py --check`
  rc 0 (the scan, tools/gen_env_switch_table.py:27, sees the literal `std::getenv("SAGUARO_...")` shapes at
  ds4_arch_defaults.cpp:48,59,75, so the three names reach the set; the report's rationale for the literal-getenv
  shape checks out).
- The report's factual claims spot-checked against the tree: the candidate switches and their defaults
  (src/ds4/ds4_kernels.cu:4752-4763, 4813-4817, 5425-5431, 5472-5475), `ROUTE_FUSE`'s wave64 refusal
  (src/ds4/ds4_model.cu:4707-4711), the KL 0.0151 / `INDEX_TC` divergence (docs/DIVERGENCE.md:187-189),
  `ATTN_V7_T4` (docs/DIVERGENCE.md:203). All confirmed.
- The plan's named test module, run alone as instructed: built and run with
  `g++ -std=c++20 -Wall -Wextra -Werror tests/ds4_arch_defaults_test.cpp src/ds4/ds4_arch_defaults.cpp` →
  **`ds4_arch_defaults_test: OK`, rc 0** (reproduces the report's result; `maya_warnings` is only -Wall -Wextra,
  CMakeLists.txt:359-364, so the standalone flags are at least as strict). The test's CMake target is in the plain
  `if(MAYA_BUILD_TESTS)` block beside the host-only `ds4_ep_test` (CMakeLists.txt:479-486) — correct for a
  no-GPU test.
- Not run (per the run rule and the brief): any GPU test — none exists for this change; the card loads are listed
  for the manager in REPORT §4 (builds, per-arch regression sm_61/sm_75/gfx12 with the 4x T4 EP config
  1/2/4-chats-decode + 32K-read greedy byte-compare vs the off-switches, the mixed-arch no-apply check, the member
  A/Bs, the start-up line). `serve/test_legacy_env_warn.py` / `tools/test_settings_doc.py` not run (not named by the
  plan); I read `tools/test_settings_doc.py` to confirm the risk the report claims is nil: it only checks that names
  serve/ reads are documented (its ENGINE_CHECKED list is engine-side), so a docs-only addition cannot break it, and
  the generator's own `--check` (which `test_legacy_env_warn.py` mirrors) passes.
- No paths outside the repo in the diff, no secrets, no `serve/qfn_engine.py` edit.

## Findings

### Nits (no action required to merge)

- **N1** src/ds4/ds4_arch_defaults.cpp:19 — `std::size_t` is used without `#include <cstddef>` (the file includes
  only cstdio/cstdlib/cstring). It compiles via transitive includes today; QFN's counterpart includes `<cstddef>`
  explicitly (engines/qfn/include/strata/kernels/gfx_arch.hpp:8). Include hygiene.
- **N2** src/ds4/ds4_arch_defaults.cpp:92,108 — the log line prints `set[i].c_str() + 7`, assuming every table key
  starts with the 7-char `SAGUARO_` prefix; a future member without it would log a truncated/garbled name. This is
  QFN's exact shape (nv_defaults.cpp:111, arch_defaults.cpp:147) and is dead code while the tables are empty; a
  comment or a static_assert-style guard when the first member joins would future-proof it.
- **N3** src/ds4/ds4_main.cpp:5523-5569 — with the feature off the block still performs `cudaGetDeviceCount` /
  `cudaGetDeviceProperties` / `cudaDeviceGetAttribute` at start (and `(void) cudaGetLastError()` clears the error
  state). These are read-only and change no output or engine behaviour — the first CUDA API call in main, so driver
  init happens slightly earlier than before — and it is QFN's shape (generate.cpp:3879-3896). Recorded for the
  byte-identity check, not a defect: the manager's card loads (REPORT §4.2) are the right place to confirm.
- **N4** REPORT §1 cites QFN's `nv_defaults.hpp:14-16` ("That table is EMPTY for now") as the precedent for shipping
  empty rows. The quote is verbatim, but that header comment is stale in QFN's own tree: `nv_defaults.cpp:75-86`
  now carries two sm_61 members (`SAGUARO_PATTN_SM60`, `SAGUARO_DENSE_F32`, measured on P40s per its comments). The
  argument (a key exists so the sweep has somewhere to measure into) still holds, and the plan's own header rule
  ("off by default unless the brief shows byte-identical output") independently justifies the empty rows — every
  candidate the report audits is either already the default, documented answer-changing, or load-check-exact but
  speed-unmeasured (verified at the sources above). Report accuracy nit only.
- **N5** tests/ds4_arch_defaults_test.cpp — with the tables empty, the set path (`set_default` + the log line) is
  never exercised; the test pins dispatch, off-switches and the user-wins skip only. Disclosed in the test's own
  header (:6-12) with the plan to grow a value check per member as the card loads fill the rows — acceptable for a
  mechanism-only change, and the QFN tests' shape.

### Observations (disclosed in the report, judged sound)

- **O1** The HIP branch (src/ds4/ds4_main.cpp:5531-5552) tightens QFN's device-0-alone apply to an
  every-visible-card-same-arch rule (matching QFN's own CUDA rule) — a behaviour tightening QFN does not have,
  disclosed in the code comment and REPORT §1. Sensible: a per-arch table on a mixed box would set the wrong arch's
  defaults. The 7-char `strncmp` on `gcnArchName` (:5539) distinguishes gfx1200 from gfx1201 (they differ at index
  6) and mirrors QFN (generate.cpp:3850).
- **O2** The off-switch parse `off[0] == '0'` (ds4_arch_defaults.cpp:49,60,76) is QFN's `off()` semantics
  (nv_defaults.cpp:12-15) — "0x" counts as off; consistent, and the report's reason for the literal-getenv shape
  over QFN's `off()` helper (the generator's scan sees literals only, gen_env_switch_table.py:27) is correct and
  verified.
- **O3** The plan literally asks to "seed" the tables with candidates; the run ships empty rows instead. This is a
  deviation, but the plan's own header rule and Brief 2's exactness clause ("no kernel or numerics change") force
  it — the audited candidates are not byte-identical on the answers or unmeasured per arch, and QFN's admission rule
  (measured exact AND faster, quoted in the new header) is the right gate. Disclosed at length in REPORT §1; the
  manager's card loads (REPORT §4.4) are the fill path. Agreed with the call.

## Verdict rationale

Correctness: the mechanism matches the QFN reference line for line where it claims to; the call site, the test and
the registration do what the plan names; the plan's named test passes under the project's warning flags. Feature-off
behaviour is unchanged by construction (empty tables → apply is a no-op) with the single read-only driver-query
footnote (N3). No locks, no threads, no interleaving hazard, no generated-file drift, no out-of-repo paths, no
secrets. The five nits are hygiene/report-accuracy items; none affects the shipped behaviour. **MERGE-WITH-NITS.**
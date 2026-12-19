VERDICT: MERGE-WITH-NITS

# REVIEW-RESULT - planner-metal-lines (review of 18591cb07..HEAD)

Reviewed `git diff 18591cb07eb5b6fed350b97a92ca15b5991c6d66..HEAD` (f98083d04, 23f8860a2, b9935b769,
a07721725, 9732d7753) against PLAN-planner-metal-lines.md and REPORT-planner-metal-lines.md. CPU only:
no GPU, no engine build, no nvidia-smi; every named test module re-run from the current source by this
review (below).

## Findings

### Major

None.

### Minor / nits

1. **The report's base warning lines are off by 26** (REPORT-planner-metal-lines.md:75). The report says the
   two pre-existing warnings "sit in base code ... at the lines my additions shift by exactly their count
   (20180 / 13155)". Measured: base 18591cb07's generate.cpp carries the same two warnings at **20154**
   (-Waddress) and **13129** (-Wunused-but-set-variable, `p2p_ok`); HEAD carries them at 20196 / 13171 -
   the branch's net +42 lines (numstat 54/12) shifts both by exactly 42. The substance of the claim is
   true (both warnings are pre-existing, in code the branch does not touch, shifted by exactly the branch's
   addition); only the two cited base numbers are wrong. Both configs verified by this review:
   generate.cpp -fsyntax-only -std=c++20 rc 0 zero output under the tree's metal_compat stub gate
   (CUDART_VERSION=12060, STRATA_VERSION defined) and under the fake-CUDA compat (src/gpu/fake/compat);
   -Wall -Wextra yields only the two warnings above.

2. **Pre-existing, out of this diff's scope, but it blocks the manager's Mac verification**:
   engines/qfn/metal/src/engine/window.cpp:1581 and window.cpp:3492 multiply by `vm_page_size`, and
   `git grep vm_page_size` at HEAD finds those two uses and **no definition anywhere in the repository**
   (checked every include path window.cpp's target uses: metal src, metal include, engines/qfn/include,
   engines/qfn/src, third_party/ggml, runtime/*, the repo root's src/ and include/). The references date
   from b74405b7d and survived mu-5 (5c38584f5, whose message says the page size "comes from host_page_size
   as in the header's existing reader (the same value vm_page_size gave)"). Unless the external ggml
   checkout or a macOS SDK header provides it (not verifiable from this worktree), the Mac build's
   strata_metal_kernels target fails on window.cpp - i.e. the Mac card check the report hands to the
   manager (REPORT-planner-metal-lines.md:80-81) will not reach this branch's Metal lines until this is
   resolved. Not introduced here (present at base 18591cb07); flagged so the manager is not surprised.

3. **vram_free_note() still says VRAM on Metal** (engines/qfn/src/program/generate.cpp:294-304, used at
   generate.cpp:7481, 8004, 8108, 8468 - the last reachable on Metal). The report lists this as left
   deliberately, outside the plan's scope (REPORT-planner-metal-lines.md:85-86), and the plan's quoted
   lines are the --batch slot report, which is fixed. Noted so the leftover reads as a decision, not an
   oversight - it is one, and it is disclosed.

4. **Cosmetic**: the unified pool's table line always names "the engine's footprint cap"
   (runtime/mem/include/saguaro/mem/planner.hpp:717-719) even when footprint_cap_bytes is 0 and the term
   does not bind (the four-figure fixtures). Intentional per the report (the table text names the term);
   the fixture verdicts are unchanged (tests/fixtures/mem_planner/mac.txt carries four figures and the
   test passes on it).

### Checks that came back clean (the brief's list)

- **Correctness**: the probe's footprint_cap inputs (working_set = mem_get_info's total, which the Metal
  runtime sets to recommendedMaxWorkingSetSize - engines/qfn/metal/src/gpu/runtime.cpp:367-372; the
  file-cache floor via vm.vm_page_filecache_min; SAGUARO_METAL_LEAVE_SHARE; SAGUARO_METAL_KEEP_FREE_GB)
  match the set window.cpp's kv_mem() reads for the same function (window.cpp:3483-3495), and
  footprint_cap (runtime/mem/platform/mac_facts.hpp:91-96) consumes nothing the probe leaves unset. The
  arithmetic is called, never duplicated - the plan's rule. The conv-line regex matches the engine's actual
  format (generate.cpp:22521-22523: slot, mode, hint incl. negative, R of P, tier suffix optional to the
  regex); the tuple order (prompt, reused, read) is right for all three shapes; no old shape can
  false-match the new one or vice versa.
- **Feature OFF byte-identical**: on CUDA/HIP backend_device_name(dev) reproduces "CUDA%d" and
  backend_mem_word() "VRAM"; the five report lines' output is unchanged (only %d -> %s with the same
  figures); the plan table's discrete arm keeps ", VRAM window " and "  ->  VRAM " with the same spacing
  (planner.hpp:705-712); the guaranteed line is inside `#if !defined(SAGUARO_GPU_METAL)` (generate.cpp:
  8262-8265); probe_metal_facts is Metal-only. The elastic-mode-2 lines stay CUDA's and Metal cannot
  reach them: elastic_slots_mode() caps at 1 on Metal (generate.cpp:335-341), the `elastic` flag needs
  slot_cells >= 0, which needs slot_elastic, which needs VMM - vmm_available() is false on Metal
  (engines/qfn/src/core/vmm.cpp:457-461). The host guarantee block (generate.cpp:8201-8215) prints
  nothing on Metal: guarantee_ctx_at_load's checked gate needs reserved > 0 (kv_ctx_guarantee.hpp:56) and
  a Mac pins no host K/V copies.
- **Locks / threads / stdout interleaving**: no lock acquired anywhere in the diff, no new threads, no
  new stdout writes (all report lines stay fprintf(stderr); protocol_printf untouched).
- **Generated file**: serve/qfn_engine.py is untouched (not in the diff); tools/saguaro/extract_qfn_engine.py
  not needed.
- **Tests exercise the change**: the two C++ tests are real arithmetic/parse/table checks (re-run: 268 and
  34 OK); test_planner_metal_lines.py and test_paul_kv_180k.py pin source text (weaker, but they pin the
  guard, the footprint_cap call, the naming helpers and the five lines); test_vision_smoke_saves.py runs
  reads_after against logs carrying the engine's real line shapes. No assertion was weakened or flipped:
  the test files are additions only (mem_planner_test.cpp +49/-0, test_vision_smoke_saves.py +69/-0).
- **No paths outside the repo, no secrets**: the new test reads only files under the checkout root; the
  smoke test's tempfile usage is the module's existing pattern (run with TMPDIR under scratch/ here).
- **Commit hygiene**: five commits, no Co-Authored-By / Claude-Session / Assisted-by lines, named paths
  only, nothing pushed from this review.

## Tests run (CPU only, one at a time, from the current source)

- tests/mem_planner_test.cpp - rebuilt (g++ -std=c++20 -Wall -Wextra) and run: **268 checks OK**.
- engines/qfn/src/core/load_plan_test.cpp - rebuilt and run: **34 checks OK**.
- tools/test_planner_metal_lines.py - **8 OK** (`python -m unittest tools.test_planner_metal_lines`).
- tools/qwen4/test_vision_smoke_saves.py - **7 OK** (TMPDIR under scratch/).
- serve/test_paul_kv_180k.py - **18 OK** (regression; unchanged by the diff, re-run as the report names it).
- generate.cpp -fsyntax-only, both configs (metal_compat stub gate; fake-CUDA compat): **rc 0, zero output**;
  -Wall -Wextra: only the two pre-existing warnings (20196 / 13171); the base commit carries the same two
  at 20154 / 13129 (finding 1).

No GPU or engine test was run - none is runnable CPU-only here; the list below is the manager's.

## For the manager (GPU / Mac / card checks - not run here)

- The Mac Metal build (qfn-metal configure + build) and the Mac load's lines: item 1's guarded sentence
  (the plan's table prints, the "guaranteed at load" line comes only from metal_ctx_check), item 2's
  --batch slot report ("GPU", "unified memory"), the plan table's "unified memory window" / "unified memory"
  arms. **Expect finding 2 (window.cpp's vm_page_size) at this build first.**
- The gate's restart-saves step against a 1.4 engine (vision_smoke --saves): the reuse read now parses
  instead of printing "?" (item 3), both on a newer and an older engine's log.
- A CUDA/HIP card regression: no report line changed on the card builds (source-verified byte-identical
  here; the card run confirms).

## Plan conformance

Rules checked: CTX-3, CTX-7, CTX-8, ERR-12, PLAT-5 (the @rule tags on the touched test files -
tests/mem_planner_test.cpp:1-3, engines/qfn/src/core/load_plan_test.cpp:1-3; plans/arch-next/SPEC-saguaro.md
is not in this worktree, so the tree's own rule tags are the reference).

| # | Plan requirement (PLAN-planner-metal-lines.md) | Status | Commit |
|---|------------------------------------------------|--------|--------|
| 1 | The planner's "--max-context ... guaranteed at load" line yields to the engine's check on Metal; the planner uses the same inputs as the engine's check (unified memory, the arena footprint cap D-046) or prints nothing it cannot back; one source of truth, called not duplicated (host_grow_room.hpp pattern) | done | f98083d04 |
| 2 | The load report's device names and memory words come from the backend (Metal: "GPU", "unified memory"; CUDA/HIP byte for byte as before) | done | 23f8860a2, a07721725 |
| 3 | The release gate's turn-3 reuse helper parses 1.4's reuse line and both older shapes (no more "?") | done | b9935b769 |
| - | Tests for each item (CPU) | done | f98083d04..b9935b769; five modules, all re-run by this review: 268 / 34 / 8 / 7 / 18, all OK |
| - | REPORT-planner-metal-lines.md | done | 9732d7753 |
| - | Named paths, no attribution, no push | done | five commits checked: no attribution lines; no push from this branch |

Notes on item 1's two references (both disclosed by the report, both verified by this review, neither a
gap in the work):

- **host_grow_room.hpp** (saguaro/q1-paul-oom-140b6) is not in this tree (searched); the report follows its
  shape instead - one pure source of the arithmetic (mac_facts.hpp's footprint_cap), callers call it. The
  call site is generate.cpp:3405 (probe_metal_facts), the same function window.cpp's kv_room binds the K/V
  by; nothing is copied.
- **D-046**: the decision id appears nowhere in the tree or its history (searched); what the code carries
  is mac_facts.hpp's footprint_cap - the engine's arena footprint cap (mac_facts.hpp:78-96). The report
  says exactly this and asks the manager to point at another decision if D-046 means one. The plan's
  substance (the cap as a planner term, called not duplicated) is done.

The D-046 question and finding 2 are the manager's to decide; neither is an item the coder left undone,
so the verdict stays a merge verdict with the nits above.
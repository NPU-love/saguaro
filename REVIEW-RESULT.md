# REVIEW-RESULT.md - p1-gpu-fake (review of git diff 03991d8aa7..HEAD, HEAD a88478c291)

**Verdict: MERGE-WITH-NITS** - all four plan items are done and verified; every finding below is a nit or an
informational leniency of the test fake, nothing blocks merge.

Review: read-only, this file the only one written and committed. Diff: 13 files +2320/-1 (steps 1-3's commits
62c87b76c3, 68184f2ca4, feac2d4e64 + the report a88478c291), against PLAN-p1-gpu-fake.md and
REPORT-p1-gpu-fake.md.

## Plan conformance (binding)

| PLAN item | Status | Evidence |
|---|---|---|
| 1. gpu::fake - fake device backend behind the engines' memory interface: configurable VRAM, NUMA nodes, TTM-style pinned limit, timed no-op kernels; start with what serve/ and the QFN admission/give-way path need | **done** (62c87b76c3, fixes in feac2d4e64) | src/gpu/fake/gpu_fake.hpp:51-162 (Config with vram_bytes/node_caps/pinned_cap_bytes/kernel_seconds), gpu_fake.cpp (mem_get_info's free follows every allocation and VMM chunk :238-247, NUMA nodes :355-459, pinned cap :369-373/:411-415, launch_noop :510-526, VMM :559-682); the compat shim src/gpu/fake/compat/ (cuda.h, cuda_runtime.h, cuda_compat.cpp) forwards the CUDA runtime + driver names the metal_compat pattern proved; unit test tests/gpu_fake_test.cpp re-run here: 121 checks OK |
| 2. models/fake + a saguaro-fake engine binary or Python stand-in speaking the engine protocol with fake tokens, so server tests run with no GPU | **done** (68184f2ca4) | models/fake/__init__.py (FakeSpec + logits = sha256-hash mod vocab, :51-71), models/fake/saguaro_fake.py (the stand-in, batch protocol + admission + give-way), serve/test_saguaro_fake.py (the real StrataEngine against it, no protocol mocks - the Popen mock only swaps the executable, :70-73); re-run here: 5 tests OK |
| 3. Port two existing GPU-only tests (the admission/give-way ones) to run on the fake | **done** (feac2d4e64) | engines/qfn/tests/core/expert_cache_per_layer_test.cpp (#369, admission) and expert_cache_segmented_test.cpp (#533, the give-way's segments) - both files byte-identical to the base (absent from the diff), compiled unchanged against the shim as gpu_fake_expert_cache_per_layer_test / gpu_fake_expert_cache_segmented_test (CMakeLists.txt:2283-2301); both re-run here and pass. The report's claim that these are the only two GPU-only admission/give-way tests holds: vram_giveway_test.cpp and take_back_test.cpp have zero cuda/device references (pure policy), tests/give_back_policy_test.cpp is the top-level CPU target, serve/test_batch_admit_fallback.py and test_qwen4_yield.py exist and are fake-engine; the remaining GPU-only core tests (slot_guard, native_dense_ple_key, file_expert_source) are not admission/give-way subjects and are listed as follow-up in the report's open question 5 |
| 4. REPORT-p1-gpu-fake.md maps 1-3, "Rules checked" | **done** (a88478c291) | REPORT section 1 maps items 1-3 with commits, section 6 is "Rules checked" |

Nothing required was deferred. No test changed from "answered" to "refused/fails" and no assertion was weakened -
the diff modifies no existing test at all (the only pre-existing file touched is .gitignore, tracking-only).

## Verification run (CPU-only, one module at a time, no GPU, no engine)

Forced a rebuild of all three C++ targets from HEAD's sources (touch + ninja, clean compile) then ran each:

| Module | Result |
|---|---|
| scratch/build/gpu_fake_test | "gpu_fake_test: 121 checks OK" (rc 0) |
| scratch/build/gpu_fake_expert_cache_per_layer_test | "uniform and sized caches passed" (rc 0) |
| scratch/build/gpu_fake_expert_cache_segmented_test | "shrink gives VRAM back and keeps the slots, grow maps them again" (rc 0) |
| TMPDIR=scratch python3 -m unittest serve.test_saguaro_fake | 5 tests OK (2.2 s) |

Every count matches REPORT section 3. No GPU, no engine, no nvidia-smi, no CUDA/HIP binary.

## The brief's checks

- **Correctness**: no blocking bug found (details and the leniencies below). The step-3 fixes are right: cuMemMap's
  placement/offset split (gpu_fake.cpp:641-657 with Mapping at :37-42) matches the driver's shape and the engine's
  use (every segment mapped at its own address, chunk offset 0), and the piecewise memset/memcpy (resolve_piece at
  :132-157, used at :296-311/:313-349) is what makes a span crossing chunk boundaries land - the unit test exercises
  both through the compat shim end to end (tests/gpu_fake_test.cpp:271-335).
- **Feature OFF unchanged**: every CMake addition is a new target under MAYA_BUILD_TESTS (CMakeLists.txt:2269-2301);
  no existing target, source or build path changed. serve/qfn_engine.py, serve/server.py, saguaro.py and all of
  engines/qfn are byte-identical to the base (empty diff). The .gitignore change (/models/ -> /models/* with
  !/models/fake/ + !/models/__init__.py) is tracking-only and verified: a downloaded models/<family>/file is still
  ignored (git check-ignore), models/fake is tracked, models/__pycache__ ignored.
- **Locks / threads / stdout**: gpu_fake.cpp has one non-reentrant mutex (gpu_fake.cpp:68-71) and every helper that
  runs under it is a lock-free variant (cur_or/node_of/alloc_allowed/live_device_bytes/pinned_now/resolve_piece, all
  marked "(lock held)"); no public function acquires the lock twice (launch_noop_on -> launch_noop and
  vmm_resolve -> resolve_piece are the only cross-calls and neither caller holds the lock) - no nested acquire.
  The stand-in's say() serialises stdout under out_lock (saguaro_fake.py:98-101); note() is called only from the
  request thread; the reader thread touches only the queue and the yields dict (GIL-atomic set/pop).
- **Generated file**: serve/qfn_engine.py untouched (the extract-tool rule moot, as the report says - engines/qfn/serve
  and tools/saguaro/extract_qfn_engine.py are gone from this tree).
- **Tests exercise the change**: yes - the shim is exercised through the compiled engine sources (the two ported
  tests' cudaMalloc/cudaMemGetInfo/cuMem* all land on the fake; the segmented test's free-VRAM check reads the fake's
  figures), and serve/test_saguaro_fake.py runs the real driver with the real protocol lines.
- **No paths outside the repo, no secrets**: no absolute repo path, no key/token material in the diff (grepped);
  the stand-in derives its root from __file__ (saguaro_fake.py:34); the test's temp files go to TMPDIR (scratch when
  run as the report says).
- **Hygiene**: one commit per plan item + the report, named-path adds (git show --stat per commit), no
  Co-Authored-By/Claude-Session/Assisted-by trailers (checked), git diff --check clean.

## Findings (all nit / informational - none blocks merge)

1. **NIT** - models/__init__.py:6 ends without a newline ("\ No newline at end of file" in the diff); every other
   new file in this diff ends with one, and int-1310e's INFO-1 set the precedent. One byte, any future commit.
2. **INFO** - gpu_fake.cpp:641-657 vmm_map validates neither that offset + bytes fits in the chunk nor that the
   placement does not overlap an existing mapping. A caller mapping past a chunk's end would get a resolve_piece
   pointer past the chunk's host memory with avail taken from the mapping's bytes (gpu_fake.cpp:151-152) - a write
   past the mmap region where the driver would refuse. No current path hits it (the engine maps each segment at
   offset 0 with the chunk's whole size; the tests too), and the fake refuses nothing the engine's code does by
   design (:630-631); worth a guard when a future consumer appears.
3. **INFO** - gpu_fake.cpp:385-396 free_host does not distinguish host_alloc from host_register (HostAlloc carries
   no registered flag, :33-36): cudaFreeHost on a cudaHostRegister'd pointer would munmap a buffer the caller owns
   where the driver returns an error. The engines never mix the two; the fake's leniency is deliberate in shape
   ("refuses nothing the engine's code does") but this corner is a corruption, not a leniency - same caveat as
   finding 2: guard when a consumer appears.
4. **INFO** - gpu_fake.cpp:220-236 device_integrated and device_get_attribute accept a negative dev (the guard is
   `dev >= device_count`, :222/:229), answering the current device's attribute where the driver returns
   invalid-device; same leniency class, no current caller passes -1.
5. **INFO** - saguaro_fake.py:183-185 a solo GEN admission takes the card's bytes but held/held_bytes are tracked
   only for slot >= 0, so the bytes are never given back - repeated solo GEN against a small SAGUARO_FAKE_VRAM_MIB
   would exhaust the FakeCard and start refusing. The tests use the batch path only.
6. **INFO** - saguaro_fake.py:197 pops the BYIELD flag before the "more than a chunk left" test, so a yield that
   arrives as the read finishes is consumed and dropped and the read runs to completion (the driver sees a normal
   DONE). The tested path is unaffected (the real-driver give-way test passes with exactly one YIELDED); noted so a
   future queued-BYIELD user does not read the stand-in as yield-always.
7. **INFO** - gpu_fake.cpp:189-192 config() hands out a reference into the mutable global state after releasing the
   lock; a concurrent configure() would silently rebind it under the reader. Test-only single-threaded use today.

## GPU owed to the manager

None owed to merge - the job ran no card and owes none (the report's section 4 says the same; its three optional
card items - the two ported originals on a real device, the give-way's card A/B, the engines/qfn build with a real
CUDA toolkit - stand verbatim, nothing added by this review).

("none touched": plans/arch-next/SPEC-saguaro.md and tools/review_lint.py do not exist in this tree - the report's
open question 6 records the spec infrastructure as waiting on P0 - and the diff touches no SPEC rule.)

Rules checked: none touched
# REPORT-p9-comm-bench.md - P9 item 3 prep: the bench that decides where each engine switches to exec::Comm

PLAN-p9-comm-bench.md, base `531dda67a9` (the p9-exec-comm review tip; built on p9-exec-comm's interfaces
unchanged - the bench links `maya_exec_comm` and drives it as `exec::choose`'s pick would). CPU-only
throughout - no GPU, no engine, no `nvidia-smi`. The plan's ask lands as three step commits plus one fix
commit: the bench (step 1), the `--fake` CPU test + the build/spec wiring (step 2), the toolkit-path fixes
the worktree-side compile check found (the fix commit), this report (step 3). No engine is switched and no
engine is even touched: item 3's
"each engine switched only where its G3 is at least today's" (ref/PLAN-migration.md) is what this bench's
card runs decide - the runs are the manager's, with exact commands below.

## What changed

`tools/bench/comm_bench/` joins the tree: one C++ target, `comm_bench`, that for each card pair the box has
times all-reduce / all-gather / send-recv at the engines' real message sizes through each `exec::Comm`
implementation AND through the engine's current path where it can be called standalone, median of 200 with
warm-up 20, and prints a table + JSON.

| Step | Commit | Files |
|---|---|---|
| 1 - the bench | `84505ac67e` | `tools/bench/comm_bench/sizes.hpp` (69), `bench_core.hpp` (903), `comm_bench.cpp` (133); `CMakeLists.txt` +38 (`comm_bench`, the `MAYA_COMM_BENCH_CUDA` / `_HIP` / `_NCCL` flags) |
| 2 - the CPU test | `683cfd9160` | `tools/bench/comm_bench/fake_test.cpp` (291, `@rule PLAT-3`); `CMakeLists.txt` +12 (`comm_bench_fake_test` + the `comm_bench --fake` ctest entry); `spec.lock` (PLAT-3's pin gains `fake_test.cpp` - a strengthening, the pending list untouched) |
| - the fixes | `9f71f38d61` | `bench_core.hpp` +31/-14 (the NCCL group's failure channel, the `void**` casts, the atomic array init - all in the toolkit-guarded paths the CPU build never compiles; the two compile errors found by the stub compile check, the race by a close read of the same block - "Tests run" below) |
| 3 - this report | (this commit) | `REPORT-p9-comm-bench.md` |

**The sizes** (`sizes.hpp` - the plan's "read them from the engines' code and list them"; every figure
carries its file:line in the table and the JSON):

| size | bytes | read from |
|---|---|---|
| `qfn-handoff` | 2048 x 2048 x 4 x 4 = **67,108,864** (64 MiB), dim-independent | the layer split's hand-off chunk: `engines/qfn/src/prefill/prefill.cpp:1709` (`chunk * D * 4`), D = kN * kHC (`prefill.cpp:161`), kHC = 4 (`engines/qfn/include/strata/core/compiled_geo.hpp:35`), kN = 2048 (the Qwen4 shape, `select()`), chunk = 2048 tokens (`engines/qfn/src/program/generate.cpp:4161`, the 2048 default chunk at `generate.cpp:4175`; F4 corrected the file - prefill.cpp:4175 is issuer code). `SAGUARO_HANDOFF_PIPE` (`prefill.cpp:427`) moves one in P row pieces (P = 2..16, opt-in): a piece is bytes / P |
| `ds4-ep-x` | 16 x dim x 4 = **458,752** (dim 7168) | DS4_EP's window activations to the partner: `src/ds4/ds4_model.cu:18608` (`P.x = kWin * D`), kWin = 16 (`src/ds4/ds4_kernels.cuh:22`) |
| `ds4-ep-res` | 16 x dim x 4 = **458,752** | the partner's weighted sum back: `src/ds4/ds4_model.cu:18596` (host-mapped `ep_res` slot). The engine's own transport is host-mapped (not standalone-callable), so the send / recv rows at this size stand in for it |
| `ds4-tp-ar-window` | 16 x dim x 2 = **229,376** | the TP all-reduce of a decode window: `src/ds4/ds4_model.cu:28453` (`allreduce(d.moe_out, T * D)`, T <= kWin), FP16 partials (`src/ds4/ds4_host_ar.cpp`, `src/ds4/ds4_kernels.cuh:634`; `DS4_AR_F16=0` puts the wire at FP32, x2) |
| `ds4-tp-ar-token` | 1 x dim x 2 = **14,336** | the TP all-reduce of one token: `src/ds4/ds4_model.cu:28222` |

DS4's `g.dim` is read from its GGUF pack at load and the tree carries no figure for it, so the DS4 rows are
parameterised: `--ds4-dim N`, default 7168 a **labelled placeholder** the manager's run replaces with the
pack's dim. The pack-derived TP widths the other engines read from their model files at load (Hy4 / Ling /
MM3 / IK2) are not in the tree either; `--size ID=BYTES` (repeatable) adds them as rows beside the defaults.

**The run** (`bench_core.hpp`): per card pair -

- enumeration, allocation, streams, events and peer access behind a `Backend` vtable: the fake's
  wall-clock stamps, `CudaBackend` / `HipBackend` the toolkit siblings (the same global-scope include shape
  `device_api.hpp` uses, behind the bench's own `SAGUARO_EXEC_CUDA` / `SAGUARO_EXEC_HIP` flags -
  `MAYA_USE_HIP` too, so `comm_impl.hpp` casts streams to `hipStream_t` as in mortar's build). Peer access
  is enabled up front, the bench's stand-in for the probe's load-time enable (`peer_experts.cpp` does it at
  load today); `pick_comm`'s `LinkFacts` are filled from the measured P2P matrix (no NVLink figure - the
  `pick` column is then informational, and the implementations are measured whatever the pick says).
- the **NCCL/RCCL rows** (`MAYA_COMM_BENCH_NCCL`): a two-rank group over the pair with both ranks driven
  from this process - the bench doing the engine's load-time `ncclCommInitRank` job - each rank's worker
  thread owning its communicator / stream / events, a bounded (60 s) init wait so a rank that never arrives
  releases the run instead of hanging the other. all-reduce in place per rank; all-gather into per-rank
  2x buffers; send = rank 0 pushing into rank 1's buffer, the send row timing the sender's side and the recv
  row the same transfer from the receiver's. A pair NCCL will not form is measured without it (the row set
  simply lacks its nccl rows).
- the **Comm implementations' rows**: `PeerComm` and `HostBounceComm` send / recv, event-bracketed per
  iteration (the collectives answer false - not the point-to-point links' verbs - and draw no row; ARCH 6
  gives them to NCCL/RCCL). The bounce runs at `CommConfig`'s default 8 MiB slots x 2 - MM3's staging shape
  - so the 64 MiB hand-off chunk bounces in 8 chunks, the QFN path's own shape.
- the **engine's current path where it can be called standalone**: `engine/peer-copy` - the raw peer copy
  with each side its own allocation, `ik2_main.cu:3793`'s and `peer_experts.cpp`'s `p2p_copies_data`'s shape
  - and `engine/ds4-host-ar` - DS4's TP host all-reduce loop through the engine's **own** `ar_host_sum`
  (`src/ds4/ds4_host_ar.cpp`, linked into the bench; pinned partials out, the CPU sum between the copies so
  its time counts, the sums back). Both are verified to land once per size before their rows are timed (the
  pattern copy; 1.0 + 1.0 = 2.0 in FP16 through `ar_host_sum`) - the row's note says so, and `ok` carries
  the verification.
- median of 200, warm-up 20 dropped (`Options`' defaults - the plan's figures), min / max / iters per row,
  GB/s in the table; `--json PATH` writes the machine-readable form (mode, noop, devices, sizes with their
  sources, results with pair / pick / impl / op / note).

**The addressing finding** (worth the card run's attention): `PeerComm` / `HostBounceComm` take ONE buffer
pointer and copy between the same offset on the two cards - `comm_impl.hpp`'s "one unified address space"
note - while the engines' own P2P copies use one allocation per card (`ik2_main.cu:3793`
`cudaMemcpyPeerAsync(X1.xq16_sup, 1, xq16, 0, ...)`; `peer_experts.cpp`'s `p2p_copies_data`, issue #2666's
"returned success having moved nothing"). The bench measures both - the implementations as they are, and the
engines' shape as `engine/peer-copy` - so a card run shows whether the difference matters on real drivers.

**`--fake`** runs the whole flow on the CPU fake device (the plan's "CPU tests for --fake"): the fake box's
P2P rule is pairs of cards (2k, 2k+1) - mangonel's 2+2 shape generalised - so a `--fake-cards 4` run
exercises a peer pair, a host-bounce pair and (at 1) the one-card no-op (ARCH 6: "Metal: single device, no
Comm"; mortar's shape), with wall-clock events standing in for the toolkit's.

**CMake**: `comm_bench` links `maya_exec_comm` + `maya_warnings` + `Threads` and `src/ds4/ds4_host_ar.cpp`,
and is built unconditionally - it is a tool, and the CPU-only configure still builds the `--fake` flow. The
toolkit flags are the bench's own: `MAYA_COMM_BENCH_CUDA` (`find_package(CUDAToolkit REQUIRED)` +
`CUDA::cudart`), `MAYA_COMM_BENCH_HIP` (`find_package(hip CONFIG REQUIRED)` + `hip::host`),
`MAYA_COMM_BENCH_NCCL` (`find_path` / `find_library` for nccl, overridable with `-DNCCL_INCLUDE_DIR` /
`-DNCCL_LIBRARY`); CUDA + HIP together is a FATAL_ERROR, as `MAYA_ENABLE_CUDA` / `_HIP` are.

## Tests run and their results (CPU-only, the plan's module, one at a time)

Environment: cmake 3.31.6, g++ 14.2.0; `scratch/build` configured `-DMAYA_BUILD_TESTS=ON` (the default
generator).

| What | Result |
|---|---|
| cmake configure | rc 0 |
| `comm_bench` + `comm_bench_fake_test` build | rc 0, clean under maya_warnings (-Wall -Wextra) |
| `tools/bench/comm_bench/fake_test.cpp` (the plan's CPU test: the `--fake` flow) | **550 checks OK**, rc 0 |
| ctest -R comm_bench (the test + the `comm_bench --fake --iters 5 --warmup 2` entry) | 2/2 passed |
| standalone `g++ -std=c++20 -Wall -Wextra -Werror -c` on all three TUs | rc 0 |
| worktree-side stub compile check: `-fsyntax-only -Werror` of `comm_bench.cpp` under CUDA+NCCL, HIP+RCCL, CUDA-only, HIP-only (stub toolkit headers under `scratch/`, compile-only, never linked or run) | rc 0 all four - and it found two real compile errors the CPU fake build never compiles (an invalid `void**` -> `T**` `static_cast` in both backends, the `std::atomic` array brace-init); a close read of the same NCCL block found the third (the group's racy `std::string` failure channel). All three fixed in the fix commit |
| CLI smoke: `--list-sizes` at both dims, `--size bad` and `--bogus` refusals (rc 2), a `--fake` run's `--json` parsed with python's `json` (36 rows at 2 cards) | rc 0 |
| `tools/check_hip_compat.py` | rc 0 - note it scans src/, include/ and tests/ only, so `tools/bench/` is outside its scan (the same note the p9-exec-comm report makes for runtime/); the SyntaxWarning it prints is pre-existing |
| `tools/spec/trace.py --check` | rc 2 - "SPEC file missing: ref/SPEC-saguaro.md". Pre-existing and independent of the change: the file has never existed in any git ref of this repo (`git log --all -- ref/SPEC-saguaro.md` is empty), and trace.py exits 2 before reading spec.lock. The p9-exec-comm report's "rc 0, 129 DECIDED rules" could not be reproduced in this worktree. Verified instead, by inspection: `fake_test.cpp` carries `// @rule PLAT-3` at line 1 and spec.lock's PLAT-3 pin names it in the same form as the two entries beside it |

The test's pins, in brief: the size table's figures re-derived from the constants the sources cite (the QFN
hand-off dim-independent at 67,108,864; the DS4 rows at dim 7168 and 4096 - 16 x dim x 4, 16 x dim x 2,
1 x dim x 2; every entry cited); the fake box's pair rule; the plan's figures as the defaults (200 / 20 / 4
cards); the 4-card run's row set pair by pair (a peer pair 6 rows per size - send peer + bounce, recv peer +
bounce, engine/peer-copy, engine/ds4-host-ar; a bounce pair 3 - no peer copy without P2P; the collectives
draw no row from the point-to-point links; no nccl rows in a CPU build; min <= median <= max, every row ok);
the two verification rows landing; the one-card no-op and the two-card run's six rows; `--size`'s extra rows
beside the defaults and `replace_sizes` alone; the JSON's keys and the escape's round trip; the CPU build's
refusal without `--fake`.

Not run, by the task's constraint and disclosed: the full-tree build and the full ctest (only the plan's
named module ran); no GPU binary of any kind; the real toolkit's compile (below).

## GPU work owed to the manager

The plan's "compile check CUDA 13.1 sm_75 + check_hip_compat" and the card runs - exact commands:

1. **The CUDA 13.1 sm_75 compile check** (the plan's; not run here - deviation 1):
   ```
   printf '#include "bench_core.hpp"\nint main() { return 0; }\n' > scratch/cb_cuda_check.cpp
   /usr/local/cuda-13.1/bin/nvcc -arch=sm_75 -std=c++20 -DSAGUARO_EXEC_CUDA \
       -I runtime/exec/include -I tools/bench/comm_bench \
       -Xcompiler -Wall,-Wextra -c scratch/cb_cuda_check.cpp -o scratch/cb_cuda_check.o
   ```
   (with NCCL, add `-DSAGUARO_EXEC_NCCL -I <nccl's include dir>`.)
2. **mangonel (4 x T4) - the NCCL + peer + bounce numbers per pair**:
   ```
   cmake -S . -B scratch/build-mangonel -DCMAKE_BUILD_TYPE=Release -DMAYA_BUILD_TESTS=OFF \
         -DMAYA_COMM_BENCH_CUDA=ON -DMAYA_COMM_BENCH_NCCL=ON
   cmake --build scratch/build-mangonel --target comm_bench -j
   ./scratch/build-mangonel/comm_bench --ds4-dim <the DS4 pack's g.dim> \
       --json scratch/comm_bench_mangonel.json
   ```
   (`-DNCCL_INCLUDE_DIR` / `-DNCCL_LIBRARY` if nccl is not on the default search path. The T4 pairs have no
   NVLink; `pick` will read peer within the P2P pairs and host-bounce across them - the numbers are the
   decision input for item 3 either way.)
3. **mortar (single 9070 XT) - the one-card no-op** (ARCH 6: "Metal: single device, no Comm"):
   ```
   cmake -S . -B scratch/build-mortar -DCMAKE_BUILD_TYPE=Release -DMAYA_BUILD_TESTS=OFF -DMAYA_COMM_BENCH_HIP=ON
   cmake --build scratch/build-mortar --target comm_bench -j
   ./scratch/build-mortar/comm_bench --ds4-dim <dim>
   ```
   (prints "one card: no Comm (ARCH 6); nothing to measure" - the run's shape is the check that the HIP
   backend enumerates and refuses nothing. RCCL variant: add `-DMAYA_COMM_BENCH_NCCL=ON`; the single card
   draws no pair rows either way. `find_package(hip CONFIG REQUIRED)` needs mortar's ROCm on the default
   path.)
4. **Paul (P40 + GTX 1080) - the host bounce without P2P**:
   ```
   cmake -S . -B scratch/build-paul -DCMAKE_BUILD_TYPE=Release -DMAYA_BUILD_TESTS=OFF -DMAYA_COMM_BENCH_CUDA=ON
   cmake --build scratch/build-paul --target comm_bench -j
   ./scratch/build-paul/comm_bench --ds4-dim <dim> --json scratch/comm_bench_paul.json
   ```
   (no NCCL flag - the pair has no P2P and no NVLink; add `-DMAYA_COMM_BENCH_NCCL=ON` if NCCL-over-PCIe
   rows are wanted too. The bounce's measured bandwidth is also `LinkFacts::host_gbs`'s figure - until a box
   measures its ring, `kHostBounceDefaultGbs` = 15.75 stands in, as the p9-exec-comm report says.)
5. **The pack-derived sizes**: Hy4 / Ling / MM3 / IK2's TP widths are not in the tree; add them with
   `--size hy4-tp=<bytes>` and the like on every run above (the rows carry their id and source in the table
   and JSON).

## Deviations and notes

1. **The plan's "compile check CUDA 13.1 sm_75" was not run here.** nvcc is not on this box's PATH and no
   toolkit lives in the worktree; invoking `/usr/local/cuda-13.1/bin/nvcc` reads paths outside the
   worktree, which this run's instruction forbids ("such a command is refused AND ends the run"). The
   p9-exec-comm branch ran the real nvcc and disclosed the toolkit's paths; this run's instruction is
   stricter, so the check is listed above (command 1) with the stub compile check as the worktree-side
   stand-in - four `-fsyntax-only -Werror` configurations against stub toolkit headers under `scratch/`
   (compile-only, never linked or run), which found two of the fix commit's real compile errors, the third
   (the race) by a close read of the same code. The stubs are
   temporary (scratch/ is gitignored); the fixes' nature is in the fix commit's message and the code's
   comments, and the stub headers mirror the signatures device_api.hpp / comm_impl.hpp already call.
2. **The NCCL/RCCL path is not compiled against the real headers here** - no nccl.h on this box (the same
   note the p9-exec-comm report makes). The stub check covers the bench's own code against stubbed
   signatures; the mangonel / mortar builds above are the real check.
3. **The DS4 dim default is a placeholder.** The tree carries no figure for the pack's `g.dim`; 7168 is
   labelled as such in `sizes.hpp`, the table, the JSON and the test, and `--ds4-dim` replaces it.
4. **The report's tracking status**: the plan's last line says "REPORT-p9-comm-bench.md untracked"; the run
   instruction says write it and commit it. Committed, force-added past the shared info/exclude that names
   `REPORT-*.md` - the house way (the p9-exec-comm report's deviation 4 disclosed the same).
5. **`trace.py --check` exits 2 in this worktree** (ref/SPEC-saguaro.md missing - it has never existed in
   any git ref; trace.py exits before reading spec.lock). Pre-existing, not this change's; the pin/tag
   consistency is verified by inspection instead (Tests run, above).
6. **The bench enables peer access itself** - the probe's load-time job does not exist yet (the
   p9-exec-comm report's O3), so the bench does what `peer_experts.cpp` does at load. When the probe lands,
   the bench's enable becomes redundant (already-enabled peer access is not an error) and its `LinkFacts`
   fill should come from the probe's measured figures instead of the `can_access_peer` matrix alone.
7. **The `pick` column is informational**: `LinkFacts` carries no NVLink figure and `p2p_gbs` is filled with
   a placeholder 10.0 where `can_access_peer` says yes (pick_comm reads > 0 only). The implementations are
   measured whatever the pick says; the pick column shows what `exec::choose` would choose on these facts.

## Open questions

1. **The addressing difference may matter on real drivers.** `PeerComm` / `HostBounceComm`'s single-pointer
   unified addressing vs the engines' per-allocation shape (the finding above): if mangonel's card run shows
   the two shapes diverging (or the unified one failing where the engine's works), item 3's wiring may want
   per-side buffers in the Comm implementations - a `p9-exec-comm` follow-up, not this bench's.
2. **The collectives need NCCL.** With no `MAYA_COMM_BENCH_NCCL`, a box measures no all-reduce /
   all-gather rows at all (the point-to-point links do not carry them - ARCH 6). On a box without NCCL the
   decision for the TP / EP traffic is then "stay on the engine's own path", which the `engine/*` rows
   inform.
3. **`LinkFacts::host_gbs` is still a default** (15.75) until a card run measures the ring - the manager's
   runs above fill it (the p9-exec-comm report's O4).
4. **The bounce's pipelining** (the p9-exec-comm report's O1): the ring's two copies of a chunk run on the
   caller's one stream, so D2H and H2D do not overlap; the bench measures the current shape. If a card
   number wants the 2-stream variant, the ring's slot rotation is already shaped for it.
5. **`ds4-ep-res`'s host-mapped transport** is not standalone-callable, so its size stands in on send / recv
   rows (`sizes.hpp`'s note). If item 3's DS4_EP switch needs the mapped path's own numbers, that is an
   engine-side measurement, not a Comm one.

## Rules checked

PLAT-3 (multi-GPU designs are N-way and topology-aware - the new test carries the rule over the fake box's
pair rule and the five-size table, spec.lock's pin extended, the trace tool's SPEC file missing in this
worktree as disclosed); PLAT-5 (the bench reports an error and refuses - no device, allocation, a refused
verb - it never guesses a figure: the pick column's placeholders are labelled); VER-1/VER-3 (the pin
strengthened, the pending list untouched); ARCH 6 / PLAN-migration P9 item 3 (the bench is the decision
input for "each engine switched only where its G3 is at least today's"; no engine is switched or touched
here). No test weakened (the only test changes are the new module and the pin's added file).
serve/qfn_engine.py: untouched (0-line diff; no engine changed, so no extractor run needed).

No GPU, no engine, no `nvidia-smi`; no path outside the worktree read, listed or written, with one
exception disclosed here: git's own shared exclude file (`core.excludesFile`, resolved by `git config` and
grepped once to confirm the report's tracking status - the same file the p9-exec-comm report's deviation 4
names); relative paths only; scratch under `scratch/` (gitignored); named-path commits, no `git add -A`;
no `cd ..`, no `git stash`, no `pkill -f`/`pgrep -f`; only the plan's test module, run one at a time; no
sub-agents; no questions asked; no attribution lines.
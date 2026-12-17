# REPORT-p25-remap-bench.md - the P2.5 remap-binding micro-benchmark tool (the run's report)

The task: PLAN-p25-remap-bench.md - "Write the tool (tools/bench/vmm_remap_bench.cu, CUDA + HIP via the
compat header): map/unmap/remap of VMM chunks under a running kernel, the latency and throughput ARCH 20
asks for, and the pass/fail verdict per backend. Builds on mangonel for sm_75 + sm_61, syntax-checks for
HIP. A README with the exact command per host (mangonel T4 two sockets, Paul P40 GPU 1, mortar 9070 XT;
Windows CUDA later). REPORT-p25-remap-bench.md, 'Rules checked'. No GPU runs here."

Branch `saguaro/q1-p25-remap-bench` off `d252157ace` (Saguaro 1.3.10). Three files added, nothing else
touched: the product tree (serve/, engines/, src/, CMakeLists.txt, saguaro.py, docs/) is untouched, so
serve/qfn_engine.py was never edited and no extraction is due.

## What changed, per step

**Step 1 - `1fb54f73e8`: tools/bench/vmm_remap_bench.cu (1446 lines), the tool itself.** One source for
CUDA and HIP: a CUDA build includes `<cuda.h>` + `<cuda_runtime.h>`; a HIP build (`-DMAYA_USE_HIP=1`,
`-Iinclude/maya`) goes through `include/maya/hip_compat/cuda_runtime.h`, which maps every `cuda*` name the
file compiles. The virtual-memory layer is the engines' proven shape (`src/ling/ling_vmm.hpp`,
`src/ik2/ik2_vmm.hpp`): driver entry points resolved by name on CUDA (no libcuda link), ROCm's own
`hipMem*` API on HIP, reservation at alignment 0, one allocation per granule with the handle held until
the release, the access grant over the freshly mapped span, unmap granule by granule (ROCm refuses a span
across mappings). What it measures, per ref/ARCH-saguaro.md section 20:

| item | what it is | source |
| --- | --- | --- |
| 1 | map + set access of N granules into a reserved window (N in {16, 64, 280, 1024, 4096}), then unmap of the same N; median and p99 of 200 reps after 20 warm-ups; a physical guard at 3/4 of the free VRAM skips a too-big N with a note instead of refusing the card | `Bench::item1()` :517 |
| 2 | the same bind/unbind while a ~50 ms busy kernel (clock64 spin, cycles from the device's clock rate) runs back-to-back on another stream over a different allocation: bind/unbind latency while busy, and the busy kernel's slowdown | `Bench::item2()` :570 |
| 3 | graph correctness: the captured attention-like checksum (block partials + ordered reduce; integer sums are exact whatever the order, so the host's own weighted sum matches bitwise) replayed over 1000 alternations between two chunk sets with identical content - no graph update, the checksum must match every time | `Bench::item3()` :732 |
| 4 | first touch: replay 1 vs replay 10 after a 280-granule remap, 20 cycles (the ratio against the 2..10 median is printed too) | `Bench::item4()` :771 |
| 5 | the pointer-table cost: the same kernel reading its base from a device table updated by a captured memcpy node (5.5's fallback shape), rows {1, 4, 8, 32}, over the direct-window graph; 100 alternating replays check the checksum stays put | `Bench::item5()` :839 |
| 5a | items 1 (at 280) and 3 again while a decode-like loop runs continuously on two other streams (D-025): the loops' per-launch kernel time and inter-launch gaps come from pre-created event pairs; median over 1.02x solo or a gap over 1 ms fails the backend | `Bench::item5a()` :1063 |
| 6 | `--step-kernels K`: K x the pointer-table median at `--step-rows` rows - section 20's "per-kernel numbers from 5 times the attention kernels per step"; the real T4 decode-step A/B stays the engine's (P3 item 6) | main :1384 |
| `--selftest` | the engine's 10-iteration load-time self-test (ARCH 5.5: map, graph replay checksum, unmap, x10; exit 0/1) - the code P3 lifts into the binding probe | `selftest()` :1117 |

The pass bar is section 20's, as constants in the source (the test module pins them, so they cannot drift):
(a) bind/unbind 280 granules <= 5 ms p99; (b) no blocking in item 2 (the binds stay inside the 5 ms bar
while the busy kernel runs) and 5a passes; (c) 1000/1000 bitwise; (d) first replay <= 1.05x steady. The
fallback bar (pointer table <= 0.5 % of a T4 decode step at 1 and 4 rows, ~63 us; over it goes to Ken,
D-025) is checked and printed. Output: the item lines, the `== pass bar (ARCH 20) ==` grading,
`VERDICT: REMAP` or `VERDICT: POINTER-TABLE` with the reasons, and the raw CSV (`--csv PATH`,
`item,label,stat,value,note` plus a device/driver header comment) that REPORT-vmm-remap.md is built from.
A card without VMM gets POINTER-TABLE by rule: items 1-4 skipped, item 5 still measured.

**Step 2 - `f6520a1cd3`: tools/bench/README.md (86 lines), the exact command per host.** The build table
(mangonel: `-arch=sm_75` on its CUDA 13.x, and the sm_61 binary on its CUDA 12.x toolkit - CUDA 13 dropped
Pascal; mortar: `hipcc --offload-arch=gfx1201 -DMAYA_USE_HIP=1 -Iinclude/maya`; Windows later, pointer
tables by rule until a CUDA card is available - PERF-7/Q11), the host rules before each run (mangonel's
CLAIM line + `llm-gpu-clocks lock` + the local model unloaded, never llama-swap itself; Paul's GPU 1 only,
idle only, never his server; mortar's CLAIM + the :8080 unload only if loaded + not clock-locked, noted per
row), the run commands (mangonel `--device 0` and `--device 2` - both sockets, section 20's two-card ask;
Paul `--device 1`; mortar `--device 0`), the item 6 `--step-kernels` ask on the T4s, the `--selftest`
command, and how the verdict and CSV feed REPORT-vmm-remap.md and CB0's which-hosts-need-p3-pointer-table.
About 40 minutes of card time per host, as CB0 says.

**Step 3 - `ced57022ca`: tools/test_vmm_remap_bench.py (191 lines), 21 CPU-only checks** (see below).

**Step 4 - this report.**

## Files

| file | what it is |
| --- | --- |
| `tools/bench/vmm_remap_bench.cu` | the tool: items 1-5a + item 6's estimate + the 10-iteration self-test, CUDA and HIP from one source, the pass/fail verdict, the raw CSV |
| `tools/bench/README.md` | the exact build and run command per host, the host rules, how to read the output |
| `tools/test_vmm_remap_bench.py` | the source contract, CPU only: `python -m unittest tools.test_vmm_remap_bench` |
| `REPORT-p25-remap-bench.md` | this report (force-added past the shared info/exclude that names REPORT-*.md, the house way; PLAN-p25-remap-bench.md and ref/ stay untracked, scratch/ stays out) |

## Tests run and their results

- `python -m unittest tools.test_vmm_remap_bench -v` - **21 tests OK in 0.095s**. What they pin:
  check_hip_compat's own scans pointed at the file (the tools/ folder is outside the repo-wide scan's
  src/include/tests): every `cuda*` name the HIP build compiles is mapped in include/maya/hip_compat, no
  void* arithmetic (G12), no inline PTX, no CUDA-only header on a HIP line; section 20's bars verbatim
  (5.0 / 1.02 / 1.0 / 1.05 / 1000 / 63.0 / 10) and the plan's defaults (the five N, the four row counts,
  200 reps after 20 warm-ups, the 280-granule window and item-2 bind, the 50 ms busy kernel, the
  64-granule self-test); the shape (every launched kernel defined - 6 kernels, 14 launches, the items,
  the verdict with reasons, the CSV writer, the self-test's map/replay/unmap loop, the CUDA branch's
  by-name driver resolution, the HIP branch's hipMem* calls); and the README's per-host commands with the
  source header's build lines matching them.
- `python tools/check_hip_compat.py` (repo-wide) - **passes** (rc 0): the new file adds no unmapped name.
- Host-half syntax check (no toolkit on this box): a scratch copy with the 14 kernel launches rewritten to
  a stub call, over a scratch CUDA stub (scratch/p25/), `g++ -fsyntax-only -std=c++20 -Wall` - **rc 0**,
  one benign -Wcomment (the header's line-continued hipcc example). This catches typos in the host code;
  it is not a compile of the tool.
- Brace/paren/bracket balance and the kernel-def/launch match: clean (folded into the test module).

## What this box could not check (no GPU, no toolkit here - the manager's list)

The plan says "Builds on mangonel for sm_75 + sm_61, syntax-checks for HIP"; this worktree box has no
nvcc, no hipcc and no ROCm, so the builds and every run ride with the manager (ref/CARD-TESTS.md CB0,
about 40 min per host):

1. **mangonel**: build the sm_75 binary (CUDA 13.x) and the sm_61 binary (its CUDA 12.x toolkit); run
   both sockets - `--device 0` and `--device 2`, clocks locked (`llm-gpu-clocks lock`, PERF-6), CLAIM line
   in /tmp/gpu-status, the local model unloaded (never llama-swap itself); `--step-kernels K` on the T4s
   with K the attention-kernel count per decode step from the engine's step profile.
2. **Paul**: run the sm_61 binary on GPU 1, idle only (idle-check first, stop on his requests), never his
   API or server.
3. **mortar**: build with hipcc (gfx1201) - this also settles whether mortar's ROCm ships hipMemCreate /
   hipMemMap (the tool needs it; the engines' own configure check asks the same) - and run under mortar's
   test protocol (CLAIM, :8080 unload only if loaded, not clock-locked, noted per row).
4. **Windows**: one CUDA run when a card is available (the 12-09 tester's machine or the CI Windows runner
   with a GPU); until then Windows uses pointer tables by rule (PERF-7, Q11).
5. Optional per host: `--selftest` (the load-time self-test shape P3 will lift).

The runs produce the per-card figures for **REPORT-vmm-remap.md** (P2.5's exit: one table per card for
items 1-5a, the verdict per backend and OS, the raw CSVs) - that report is the card runs' product, not
this worktree run's.

## Rules checked

- **ARCH 20 (the plan's own spec)**: items 1-5 and 5a as listed above; median and p99 of 200 repetitions
  after 20 warm-ups; the N set {16, 64, 280, 1024, 4096}; the 50 ms busy kernel on another stream over a
  different allocation; 1,000 alternations bitwise with no graph update; first touch replay 1 vs replay 10
  after a 280-granule remap; the pointer table at rows {1, 4, 8, 32} updated by a captured memcpy node;
  5a's two fail conditions (1.02x solo median, 1 ms gap, D-025); the pass bar (a)-(d) and the fallback bar
  (<= 0.5 % of a T4 decode step at 1 and 4 rows, ~63 us, over it to Ken) as untuned constants; the output
  feeding REPORT-vmm-remap.md (one table per card, the verdict per backend and OS, raw CSVs); item 6 as
  section 20's per-kernel fallback (`--step-kernels`), the real decode-step A/B left to the engine.
- **ARCH 5.5**: the 10-iteration load-time self-test (map, graph replay checksum, unmap) exists as
  `--selftest` with exit 0/1 - the code P3's binding probe lifts; the VMM-support check and the recorded
  granularity (min / recommended / the one bound in, HIP floored at the engines' proven 2 MiB step) mirror
  5.5's probe order.
- **CB0 (ref/CARD-TESTS.md)**: the three hosts and their rules carried into the README (mangonel both
  sockets + clock lock + CLAIM + unload; Paul GPU 1 idle-only; mortar's protocol + not clock-locked);
  about 40 min per host; the Mac and Windows rows as "none / later by rule" (PERF-7, Q11).
- **R3 (the migration plan's risk)**: the tool is the measurement R3's mitigation (remap vs pointer table
  per backend) rests on; the pointer-table arm is measured in the same run so the fallback is priced, not
  assumed.
- **The house's CUDA/HIP one-source rule (ARCH 14)**: the HIP build compiles the same source through
  include/maya/hip_compat; check_hip_compat.py's scans pass over the file (names, void* arithmetic G12,
  PTX, headers), and the repo-wide scan still passes.
- **The process rules of this run**: no GPU, no engine, no nvidia-smi (nothing card-side was run or built
  here); stayed inside the worktree (the scratch stub under scratch/p25/, relative paths only); committed
  after each step with named-path adds (no git add -A, no stash); no sub-agents; no questions asked;
  no attribution lines; serve/qfn_engine.py untouched (no extract due); the test module run once, named.

## Open questions

1. **5a's "those kernels' time" reading**: the tool fails 5a on the contention-phase MEDIAN over 1.02x the
   solo median plus the MAX gap over 1 ms. Section 20's wording ("if those kernels' time exceeds 1.02x
   their solo median") could also mean any single kernel; the median is the robust reading, and the CSV
   carries every launch's figure, so a stricter cut is one filter away if the manager prefers it.
2. **Item 4's bar figure**: (d) is graded on the median of the 20 cycles' replay-1/replay-10 ratios (the
   max is printed and in the CSV). Section 20 says "first replay <= 1.05x steady" without naming the
   aggregation; if a single cycle's first replay over 1.05x should fail the card, the CSV has it.
3. **The N=4096 row on 16 GB cards**: 4096 x 2 MiB = 8 GiB of physical backing; the tool's guard (3/4 of
   the free VRAM) skips it with a note if the card is not idle. A skip in a card's report means the card
   was loaded, not a finding - the README says so; whether a skip should re-run after unloading more is
   the manager's call.
4. **Item 6's K**: the per-kernel estimate needs the attention-kernel count per decode step from the
   engine's step profile (the manager supplies `--step-kernels K`); the tool does not invent it.
5. **mortar's ROCm version**: the HIP branch needs a ROCm that ships hipMemCreate / hipMemMap (the
   engines' configure checks - SAGUARO_LING_HIP_VMM and siblings - ask the same). If mortar's ROCm lacks
   them, the hipcc build fails there and the HIP verdict is POINTER-TABLE by rule until it has one; the
   step-3 build is what settles it.
6. **The 63 us fallback figure**: the tool checks the absolute ~63 us (0.5 % of a ~12.6 ms T4 decode step)
   at 1 and 4 rows; the figure's own basis (the T4 decode-step time) is a P3 full-step A/B number. Where
   the pointer table is chosen, P3 runs its own A/B (> 0.5 % on any card goes to Ken, D-025, and the
   figure goes into the release notes).
7. **The Windows CUDA run** waits for a card (the 12-09 tester's machine or the CI Windows runner with a
   GPU); until then Windows uses pointer tables by rule (PERF-7, Q11), as the README and CB0's table say.
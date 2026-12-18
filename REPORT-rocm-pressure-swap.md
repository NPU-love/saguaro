# REPORT-rocm-pressure-swap (written by the manager from the Opus agent's hand-back, 12-18; the harness blocked its own write)

Commits on 16db01c3af: 6d9407229f (swap-out and the ROCm TTM line are host pressure; the give order reaches the parked RAM),
d861433251 (mortar_pressure.sh: a VRAM reader that answers, pswpout + GTT columns, the verdict shows the pressure lines).

## What happened (ref/cb2-pressure.tgz)
Swap 4678 -> 25509 MiB (+20.8 GB) in two jumps (11:16:35-11:17:05 MST +5.8 GB; 11:23:30-11:25:38 MST +13 GB, swap 12 -> 25.9 GB
while MemAvailable rose 38.7 -> 52.3 GB); 24 GB (desktop/Steam pages) stayed swapped after exit. No mem.pressure_host_enter, no
mem.host_give, conversation cache evictions=0 for the whole run: nothing in 1.4 gave way.

## Cause
1. ~25 GB of host memory the kernel cannot reclaim normally: the K/V conversation pool (21120 MiB budget, 4.7-5.4 GiB live,
   kv_host_alloc layer.cpp:645 - hipHostMalloc or registered anon), the expert RAM tier 8.59 GiB (cudaHostRegister PORTABLE,
   pinned.cu:566), parked conversations 3.6-6.9 GB (pageable), PLE 10.7 GiB (mlock failed, not locked); plus ~1100 mmap reads of
   1.6-3 GB session files. On ROCm hipHostMalloc (= cudaHostAlloc, hip_compat/cuda_runtime.h:129) makes TTM pages counted against
   TTM's pages_limit (half RAM, 45.87 GiB on mortar) - past it the kernel swaps other clients out; hipHostRegister is neither
   TTM-counted nor truly pinned (VmPin 0). samples.csv cannot tell TTM-over-limit from cold-page eviction under page-cache churn
   (same signature).
2. Why nothing gave way: (a) host pressure keyed only on MemAvailable + PSI (host_under_pressure pressure.hpp:174 base: PSI > 10
   or MemAvailable < 2 GiB; pressure_need park_policy.hpp:163 base: only under the 11743 MiB floor); swap_high (park_policy :140)
   only switched the credit off; pswpout read nowhere. (b) the Ledger records hipHostMalloc and hipHostRegister alike as
   host_pinned (mem_route.hpp routed_cudaHostAlloc :279, routed_cudaHostRegister :314, routed_hipHostMalloc :358 base); the
   planner's ROCm row (planner.hpp:336 base) checked once at load ("pinned 20.62 vs 45.87 GiB ok"), K/V pool only, no margin,
   no runtime gate; later K/V pieces never checked against TTM (layer.cpp:677 base). (c) the park credit counted registered
   bytes as resident + unswappable - not true on ROCm.

## Fix
1. Swap-out is host pressure (pressure.hpp:200-330): 10 s window over /proc/vmstat pswpout, bar 64 MiB; cause ranked
   floor > ttm > swap_out > psi; the ask = bytes pushed out since the last beat (capped), no repeat ask without new swap-out;
   log mem.pressure_host_enter{cause,available,pinned,swapped_out,ttm_used,ttm_limit,want}.
2. runtime/mem/include/saguaro/mem/host_signals.hpp: read_swap_out_bytes(), read_amdgpu_gtt() (mem_info_gtt_used summed);
   nothing when unreadable.
3. ROCm TTM line: margin max(2 GiB, limit/16) (~2.9 GiB on mortar); the route counts TTM bytes apart from registered
   (Record::ttm, ttm_host_bytes()); serve-loop TTM gate (ttm_gate_update/ttm_gate_admit) from GTT used minus our registered
   share; kv_host_alloc (layer.cpp:680) registers instead of hipHostMalloc once the gate refuses; planner pinned capacity =
   TTM limit - margin (planner.hpp:340), over-allocation still reported not refused; TTM within the margin = pressure cause ttm.
4. The give order reaches parked RAM (generate.cpp foreign_host_tick): (1) expert tier, (2a) the rest to park_tick via
   Memory::extra_need, (2) idle conversations park, (3) K/V copies unpin; while cause = swap_out, the own-pinned credit and the
   tier's take-back are off (ram_giveback_policy.hpp); after a storm the tier regrows only at the rate-limited take-back.
5. No new SAGUARO_* knobs (CFG-2; check_env_ban.py green).
6. mortar_pressure.sh: VRAM reader = first that answers (amdgpu sysfs mem_info_vram_{total,used} on the largest card,
   amd-smi --json, rocm-smi --json on PATH or /opt/rocm*/bin, nvidia-smi), named in sampler.log; "no VRAM samples" is a FAIL
   (ALLOW_NO_VRAM=1 accepts); samples.csv + pswpout_kib, gtt_used_mib; the verdict prints swap-out and the pressure lines.

## Tests (CPU only)
pressure_test 109 passed (incl. a CB2-shaped run: MemAvailable 38.7 -> 52.3 GB while swap grows - new monitor presses cause
swap_out, old host_under_pressure stays calm, ask = bytes pushed out, no double ask); host_signals_test (new) 17; mem_planner_test
241; park_policy_test 84; giveback_policy_test 38; take_back_test 30; host_ram_plan_test 31; root ctest 89/100 passed, 0 failed
(11 Not Run: executables not built in this build - ds4_*, hipblaslt_table_list, env_report, env_switch, idle_gate, glm_live_pf,
granule_arena); check_env_ban.py green. saguaro-qfn builds (nvcc 13.1, sm_75; the known tq.cuh duplicate hand-patched in
build.ninja - fixed separately by 228ea5398f). HIP: mem_route.hpp, pressure.hpp, host_signals.hpp pass gfx1201 -fsyntax-only
(rocm-7.1-syntax) with a shim for the pre-existing ::cudaMallocHost macro issue (fixed separately by 6a5fcca817). NOT compiled:
the SAGUARO_USE_HIP blocks in generate.cpp / layer.cpp.

## For the card re-check (mortar)
Whether mem_info_gtt_used includes registered (userptr) memory (if not, the TTM estimate reads ~8.6-14 GiB low and the TTM line
fires late; the swap-out signal works either way); which path made the storm (the cause= lines); whether the give order stops
pswpout within a few beats and keeps swap growth inside 256 MiB; whether the post-storm take-back starts a second storm; the HIP
compile; the sysfs VRAM reader on the 9070 XT.

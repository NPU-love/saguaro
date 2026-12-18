VERDICT: MERGE-WITH-NITS

# REVIEW-RESULT - rocm-pressure-swap (mortar CB2: the engine's pinned/TTM host memory swapped the desktop out)

Read-only review of `git diff 16db01c3afc789de9333b71beee67760b140a1d2..HEAD` (3 commits: 6d9407229f the fix,
d861433251 mortar_pressure.sh, 9f6225fbd6 the REPORT; 16 files, +954/-60) against PLAN-rocm-pressure-swap.md
and REPORT-rocm-pressure-swap.md. No code edited; REVIEW-RESULT.md is the only file written.

The fix is sound: the two signals MemAvailable cannot carry (the kernel's pswpout over a 10 s window, and the
ROCm TTM-backed total near its global limit) now press the host and run the same give order, the pinned cap
gains the margin, the give order reaches the parked RAM, and the mortar script samples VRAM through whichever
reader answers. Feature-off paths reduce to the old rules (verified below). No correctness bug found; the
findings are a bounded false-positive window, an untested duplicate of a tested rule, and display/dead-code nits.

## Findings (by severity)

N1 (LOW) - SwapOutWindow keeps a stale sample across an unreadable beat. runtime/mem/include/saguaro/mem/pressure.hpp:558:
when the sampler's `swap_out_total` is nullopt (a transient /proc/vmstat read failure) `push()` is skipped, so the
next readable beat's delta spans the whole gap - a large accumulated delta can press the `swap_out` cause and post a
round even though nothing swapped within the 10 s window. Bounded (the ask is capped by `host_step_bytes`,
generate.cpp:18751's 256 MiB default; the give order is the gentle end) and self-correcting. Suggested: clear the
window (pressure.hpp:214 SwapOutWindow::clear) on a nullopt beat so the gap re-seeds instead of accumulating.

N2 (NIT) - The TTM admit rule exists twice and the engine's copy is untested. `ttm_admit`
(runtime/mem/include/saguaro/mem/pressure.hpp:260) is pinned by pressure_test.cpp:520-528; `ttm_gate_admit`
(engines/qfn/include/strata/core/mem_route.hpp:105) reimplements it (mem_route.hpp cannot include pressure.hpp -
the dependency direction) and has no test: its only caller is the ROCm-gated layer.cpp:680, so the CPU suite never
reaches it. The comment at mem_route.hpp:89-90 claims the two are the same rule; a future edit to one and not the
other drifts silently. Suggested: a pinning test over ttm_gate_admit (the gate's figures are settable atomics, so
it is CPU-testable), or a shared inline.

N3 (NIT) - The W2 RAM-alert page's credit does not follow the swapping_out cut. engines/qfn/src/program/generate.cpp:25035
computes the `park_credit` the page/metrics show from `severe || swap_high` only, while `pressure_need`
(engines/qfn/include/strata/core/park_policy.hpp:174) now also cuts the own_pinned credit while `swapping_out`;
during a swap storm the page can credit pinned bytes the release decision no longer credits. Display-only - no
release behaviour rides on the figure.

N4 (NIT) - The enter line re-logs on a cause change mid-press. pressure.hpp:574 logs when `!host_pressed_ || cause
!= host_cause_`, so a floor<->psi flip during a standing press prints a second `mem.pressure_host_enter` (the old
code printed one per press). The new field set (cause/swapped_out/ttm_used/ttm_limit) is the plan's required line;
the re-log is new but harmless - more visibility, one line per cause change.

N5 (NIT) - `fp_park_need` accumulates with no consumer when the conversation cache is off. generate.cpp:24912 adds
the tier's remainder every beat, but the fold into `mem.extra_need` (generate.cpp:25005) sits after the
`if (!conversations.enabled()) return;` at generate.cpp:24973; the accumulation is reset at the pressure clear
(generate.cpp:24880) and nothing else reads it - inert, noted so the dead accumulation is not mistaken for a leak.

INFO 1 - Two build fixes the REPORT names are not on this branch: 6a5fcca817 (the `::cudaMallocHost` HIP macro
parse - the call is still at mem_route.hpp:356) and 228ea5398f (the ninja tq.cuh duplicate rerun entry); neither
is an ancestor of HEAD. Both are disclosed ("fixed separately"); the HIP compile rides with the manager's card
re-check. The worktree's build needed the disclosed hand-patch of the generated build.ninja - an untracked build
artifact, not a repo file, so the generated-file rule is untouched (serve/qfn_engine.py has no diff).

INFO 2 - The serve-loop wiring (fp_host_swapping, fp_park_need, ttm_gate_update/admit, foreign_host_tick's step
2a) and the SAGUARO_USE_HIP blocks in generate.cpp/layer.cpp are not compiled or exercised by the CPU suite (the
REPORT discloses "NOT compiled"); the policy functions they call are unit-tested. The card re-check covers the rest.

## Verified, no finding

- Feature-off paths reduce to the old rules: off ROCm `kRouteTtm` is false (mem_route.hpp:73-78) so the ttm flag
  and counter never move and ttm_gate_admit admits (mem_route.hpp:106); layer.cpp:680 reduces to the old
  `register_first` test; the planner margin defaults 0 -> the plain limit (planner.hpp:338-345, pinned by
  mem_planner_test.cpp:197-216); park::Memory's new fields default false/0 (park_policy.hpp:94-98) so
  pressure_need/tier_take_back_bytes reduce to the old rules; with the new signals nullopt and the bar 0,
  host_pressure_cause (pressure.hpp:287) reduces to floor-then-psi - the same predicate as host_under_pressure
  (pressure.hpp:186). The enter-line format change is the plan's required line.
- Locks/threads/stdout: the monitor thread and the serve thread share only fp_q (mutex, generate.cpp:18818-18821
  and :24852-24862), the TTM gate and counter (relaxed atomics, mem_route.hpp:80-113) and the Ledger (its own
  lock); fp_host_swapping/fp_park_need are serve-thread only (written :24877-24912, read :25004-25006; the
  sampler never touches them); tracked_mu is never held across a ledger() or counter call (mem_route.hpp:237-243,
  :268-274, :283-290); no nested acquire of a non-reentrant lock anywhere in the diff. Monitor lines go through
  one fprintf per line to unbuffered stderr (pressure.hpp:609-616) - no partial interleave with the serve thread's
  stderr writes.
- Tests really exercise the change and nothing was weakened: every test diff is additive (pressure_test +142 incl.
  the CB2-shaped end-to-end run - MemAvailable rising while swap grows, pressure_test.cpp:583-624; park_policy_test
  +30; giveback_policy_test +6; mem_planner_test +22; host_signals_test new, fake-tree readers); no assertion
  changed from answered to refused.
- No secrets; no repo-external paths in the diff (the /proc/vmstat, /sys/class/drm and /proc/pressure reads are
  the feature's runtime inputs; mortar_pressure.sh's /opt/rocm*/bin glob is the card test's reader search).
- CFG-2: tools/check_env_ban.py green - 3116 reads, all allowlisted; no new SAGUARO_* knobs.

## Plan conformance

| # | PLAN item | Status |
|---|-----------|--------|
| 1 | Root cause from the logs + code: what pinned/locked what, when; which 1.4 path allocated it; why the ledger / pressure thread (MEM-9/MEM-10) gave no way | done - REPORT Cause 1-2 (9f6225fbd6); the base file:line refs spot-verified at 16db01c3 (pressure.hpp:174, mem_route.hpp:279/314/358, park_policy.hpp:140/163, planner.hpp:336, layer.cpp:645/677, pinned.cu:564, hip_compat/cuda_runtime.h:129) |
| 2a | The fix: cap locked/pinned host memory under TTM's limit minus a margin | done - 6d9407229f: planner.hpp:338-345 (capacity = TTM limit - margin; margin max(2 GiB, limit/16), pressure.hpp:246) + the runtime TTM gate mem_route.hpp:105 / layer.cpp:680 (a refused K/V copy registers instead of hipHostMalloc) |
| 2b | The fix: watch swap-in/out (/proc/vmstat pswpout) as a pressure signal; shared mode never makes the box swap | done - 6d9407229f: host_signals.hpp read_swap_out_bytes, pressure.hpp:214 SwapOutWindow, :287 host_pressure_cause (order floor > ttm > swap_out > psi), :301 host_pressure_want (a swap-out round asks the new bytes only - no repeat ask), the enter line with cause/ttm/swapped_out fields |
| 2c | The fix: give way in the table's order, reaching the parked RAM | done - 6d9407229f: generate.cpp:24912 step 2a (fp_park_need -> park_policy.hpp:98 extra_need -> pressure_need park_policy.hpp:173 -> plan()'s own release order), ram_giveback_policy.hpp:74 + park_policy.hpp:94 (while swapping out: the own_pinned credit off, the tier takes nothing back, the post-storm regrow is the rate-limited take-back) |
| 3 | mortar_pressure.sh: find the VRAM reader on the box so VRAM samples | done - d861433251: amdgpu sysfs mem_info_vram -> amd-smi -> rocm-smi (PATH or /opt/rocm*/bin) -> nvidia-smi, the first that ANSWERS, named in sampler.log; "no VRAM samples" is a FAIL (ALLOW_NO_VRAM=1 accepts); pswpout_kib + gtt_used_mib columns; the verdict prints the swap-out and the pressure lines |
| 4 | REPORT-rocm-pressure-swap.md: cause (file:line), the fix, tests | done - 9f6225fbd6 (the manager wrote it from the agent's hand-back; the blocked self-write is disclosed in the report's header line) |

The plan's card re-run on mortar is assigned to the manager ("The card re-run is mine") - the REPORT's
"For the card re-check (mortar)" section carries the six open items (below), so nothing of the coder's is left.

Rules checked: none touched (plans/arch-next/SPEC-saguaro.md is absent from this worktree; the diff's MEM-9 /
MEM-10 / MEM-11 / CFG-2 / CTX-3a / ARCH 2.1, 5.6, 5.7 references re-verified against the code; CFG-2 checked with
tools/check_env_ban.py - green, 3116 reads all allowlisted).

## Tests re-run here (one at a time, CPU only, TMPDIR=scratch; binaries current - ninja "no work to do")

- pressure_test: 109 checks passed (REPORT: 109)
- host_signals_test: 17 checks passed (REPORT: 17)
- mem_planner_test: 241 checks OK (REPORT: 241)
- park_policy_test: 84 checks passed (REPORT: 84)
- giveback_policy_test: 38 checks passed (REPORT: 38)
- take_back_test: PASS (30 checks) (REPORT: 30)
- host_ram_plan_test: 31 checks passed (REPORT: 31)
- tools/check_env_ban.py: green (3116 reads, all in the allowlist)

All seven module counts match the REPORT to the digit. The root ctest (REPORT: 89/100, 11 Not Run) was not re-run
here - not a plan-named module; the seven above are the change's own tests.

## GPU work owed to the manager (nothing GPU was run in this review)

The REPORT's "For the card re-check (mortar)" list stands, plus the mortar_pressure.sh re-run itself (the plan's
"card re-run is mine"): whether mem_info_gtt_used includes registered (userptr) memory (the TTM estimate reads low
if not; the swap-out signal works either way); which path made the storm (the cause= lines); whether the give order
stops pswpout within a few beats and keeps swap growth inside 256 MiB; whether the post-storm take-back starts a
second storm; the HIP compile (the SAGUARO_USE_HIP blocks in generate.cpp/layer.cpp, and the 6a5fcca817
mem_route fix that is not on this branch); the sysfs VRAM reader on the 9070 XT.

## Review process

Read-only except REVIEW-RESULT.md; no code edited, nothing else committed (named-path add); no GPU, no engine, no
nvidia-smi; relative paths only; worktree-contained (the tests' temp trees under scratch/, cleaned by the test);
no cd / cd .., no git stash, no pkill -f / pgrep -f; no sub-agents; no questions asked; no Co-Authored-By /
Claude-Session / Assisted-by lines.
# SPEC-saguaro - the system specification (round 4, 2026-12-15)

Status: round 4. All decisions to date are applied: D-001..D-039 in DECISIONS.md (D-039: Ken signed S-1..S-22 on 12-15; no PROPOSED rule remains). Sources: Ken's answers in
DECISIONS-ken-round1.md, -round2.md and -round3.md, and the answers to the review questions in
DECISIONS-ken-review-r3.md. Earlier rounds: SPEC-saguaro-r1.md .. -r3.md.
- A DECIDED rule cites its source ("Ken 12-15, Qn", "r2-Qn", "r3-Qn", "rv-Qn", or a memory or AGENTS rule).
- Every rule still PROPOSED is on the sign-off list in QUESTIONS-for-ken-r4.md, one line each with the designer's default.

Rules are marked:
- **DECIDED**: Ken's rule, source cited. The spec lock (VER-3) pins the test outcomes of DECIDED rules only (D-017).
- **PROPOSED**: the designer's default, awaiting Ken's signature on the r4 sign-off list (item number `S-n` given).

Verification tags: **[T]** automated test on the CPU fakes, **[P]** property test, **[G]** release-gate step on cards,
**[L]** lint/build check. Code base read: `saguaro/q1-int-1310d` aaf9e5805a (1.3.10-beta.2);
"G" = engines/qfn/src/program/generate.cpp.

Vocabulary:
- **conversation**: one chat's token history and the model state derived from it.
- **cell**: the state of one token position of one conversation (K/V rows of every layer). Recurrent GDN/SSM/KDA
  state is a fixed per-conversation part.
- **Active**: a request is working on the conversation.
- **Row**: one of the step's `parallel` batch places.
- **Claim**: memory promised to an active conversation (MEM-6).
- **Evictable**: memory whose loss costs only speed.
- **Rank**: request priority 0-9 (SCHED-4).
- **Guarantee**: `G` conversations x guaranteed context, where `G = full_context_conversations` (default `parallel`).
- **Turbo**: the one lossy mode (DET-6; formerly "fast mode", D-034).

---

## 1. Context guarantee (CTX)

| # | Rule | Status | Verify |
|---|---|---|---|
| CTX-1 | A request whose prompt + answer fits in `max_context` is answered; never refused or truncated for memory. | DECIDED (Ken 12-15 binding; context-wins-over-caches 12-07; Ken 12-15, Q1) | [P][G] |
| CTX-2 | The only size refusal is **ContextTooLong** (prompt + 1 > `max_context`); an answer reaching `max_context` ends `length`. | DECIDED (Ken 12-15, RCA C) | [T] |
| CTX-3 | **Config validity.** At setup and at load, the planner checks that the guarantee physically exists in the machine's VRAM + RAM (MEM-4). The guarantee is G x guaranteed context, plus the weights that must stay, plus fixed overheads, plus the vision tower's peak loan (D-031). It need not be pinned or allocated, but it must exist. Disk does not count. An invalid config is rejected with the numbers (need vs have per device and host, largest term) and a suggested valid config (lower G, lower context, or both). Setup offers the suggestion (`--yes` accepts it); a load of an invalid config stops. Example: 8 x 1M needing ~100 GB on an 8 GB GPU + 16 GB RAM box is invalid. Host RAM that counts = `min(MemTotal, cgroup limit) - max(4 GiB, 10 %) - ram_cap_mib`. Unified memory is one pool counted once, minus the OS working set. Swap never counts. `ram_cap_mib` comes from setup's shared-machine question. No larger reserve on mortar. | DECIDED (Ken 12-15, Q1, r2-Q2, rv-Q2; support-everyone-viable for the suggestion) | [T][G] |
| CTX-3a | **Capacity per place and kind.** Host capacity is checked per NUMA node for memory tied to a node (each card's pinned K/V share and staging on its own node; TOPOLOGY 2+2) and in total. Pageable and DMA-pinned memory are separate capacities. On ROCm, DMA-pinned host memory is at most TTM `pages_limit` (half the RAM by default; 49 GB on mortar; hipHostRegister does not pin, memory amd-host-memory-rocm). On Apple, device capacity = min(pool - OS allowance, `recommendedMaxWorkingSetSize`, the raised `iogpu.wired_limit_mb`), read at load and printed. | DECIDED (Ken 12-15, S-1, D-039) | [T][P] |
| CTX-4 | Every engine reaches 1M tokens by the model's own method (native long RoPE, no RoPE, QFN's per-conversation elastic YaRN). | DECIDED (engines-1m-context-required 11-07) | [G] |
| CTX-5 | Context not in use costs nothing: n cells hold O(n) memory; load memory does not depend on `max_context`. In dedicated mode (MEM-11) the unused guarantee is backed but lent to evictables, so it costs no speed either. | DECIDED (Ken 11-26; Ken 12-15, Q8) | [T][G] |
| CTX-6 | K/V stays INT8 (or the model's native finer format); no K/V compression. | DECIDED (no-kv-compression 10-23) | [L][T] |
| CTX-7 | **Over-allocation is reported, never refused.** (Amended Ken 12-17, PLAN-p3-force UPDATE 1, D-041: the force design is withdrawn - there is NO `force_config` setting, and none ever comes back; a config still naming it gets one warning and is otherwise ignored.) An over-allocated config or a failed dedicated pin (MEM-11) LOADS: the planner reports `guaranteed` (the largest G x context it CAN guarantee), `configured` and `short_by` per device/node/kind, plus `pin_failed`. The load line says `OVER-ALLOCATED: guaranteed ..., configured ..., short ...` / `PIN FAILED: ... running shared` - a failed dedicated pin always continues on shared, never dedicated. `/metrics` (`saguaro_overallocated`, `saguaro_overallocation_shortfall_bytes{where}`, `saguaro_pin_failed`) and `/health` (`overallocated`, `pin_failed`) carry the facts. Request time is unchanged: no refusal within `max_context`; a shortfall uses the pause/wait path and may stall. The release gate never tests an unguaranteed setup: it refuses on `/health` `overallocated` / `pin_failed`. | DECIDED (Ken 12-15, r2-Q2, r2-Q3; amended Ken 12-17, UPDATE 1, D-041) | [T][G] |
| CTX-8 | **An update that makes a config invalid.** `--update` checks each config against the NEW release's planner BEFORE switching. Valid: normal update. Invalid with a terminal: show the shortfall and offer (1) write the suggested valid context to the config, (2) keep it as it is - it loads, the over-allocated part flagged (CTX-7, as amended Ken 12-17: reported, never refused), or (3) cancel and stay on the current release. Invalid and unattended (supervised, `--yes`): stop before switching. The old release keeps running untouched, and the log and `/health` name the choice needed. Never silently shrink, never silently force, never leave the service down. Before P3 ships, the planner reports on all four production configs (mangonel, mortar, Paul, the Mac) with numbers (P2 exit). | DECIDED (Ken 12-15, rv-Q4; choice (2) amended Ken 12-17, UPDATE 1, D-041) | [T][G] |

## 2. Memory (MEM)

| # | Rule | Status | Verify |
|---|---|---|---|
| MEM-1 | One component, the memory ledger, makes every device, pinned-host, VMM and engine-owned host (>= 64 KiB) allocation, each with an owner tag and a conversation id where one applies. Raw allocation calls outside its backend files fail the build. The lint is scoped per directory, with an expiring allowlist (`tools/lint/raw_alloc_allow.txt`: path, phase that removes it). The allowlist only shrinks: engines/qfn leaves it in P2, each other engine at its P7 port. | DECIDED (Ken 12-15, mem-ledger PLAN); allowlist mechanism DECIDED (Ken 12-15, S-2, D-039) | [L][T] |
| MEM-2 | The ledger knows per device and host: capacity, named fixed overheads, reserved, backed per owner and per conversation, current and peak. | DECIDED (Ken 12-15, Q7) | [T] |
| MEM-3 | **Reconciliation.** Fixed overhead is measured at load as named owners: driver delta around context creation, cuBLAS/hipBLASLt workspace, graph pools, NCCL/RCCL, vision runtime. The ledger total plus named overheads is compared against **this process's own use**, never against the card's free memory; foreign processes are tracked separately (MEM-9). Bound for the unexplained rest: 64 MiB per card and 256 MiB host to start, 16 MiB per card once the named overheads are in. Production warns (top owners + gap); tests and the release gate fail. A steadily rising gap is reported as a leak naming the owners that grew. **Source per platform:** NVML per-process on Linux (exact); DRM fdinfo `drm-memory-vram` on Linux AMD (exact); `task_vm_info.phys_footprint` once on the Mac (unified, never RSS + Metal). WDDM (Windows NVIDIA) and HIP on Windows have no per-process figure: there the source is the `cudaMemGetInfo`/`hipMemGetInfo` delta around our own allocations, labelled approximate, and the gate warns instead of failing. Leak window 30 min. | DECIDED (Ken 12-15, Q7); per-platform sources and leak window DECIDED (Ken 12-15, S-3, D-039) | [T][G] |
| MEM-4 | **Load-time plan.** From the model's declared demand and the host's measured capacity (CTX-3, CTX-3a), the planner computes `must + guarantee <= capacity - headroom` per device, per host NUMA node and per memory kind. It prints the guaranteed context x G and the ledger table. | DECIDED (Ken 12-15) | [T][G] |
| MEM-5 | **Context wins.** Active conversations' K/V outranks every evictable; a request never waits or fails while an evictable still holds releasable bytes. **One named exception:** during an encode the vision loan is not reclaimable. A K/V growth that needs it waits for the encode to finish (seconds; heartbeats; logged and counted `saguaro_wait_vision_total`). This can only happen on an over-allocated box or under foreign pressure, because CTX-3 counts the loan. | DECIDED (context-wins-over-caches 12-07; exception Ken 12-15, rv-Q2) | [P][G] |
| MEM-6 | **Claims.** Admission gives an active conversation a claim of `min(max_context, prompt + min(max_new, answer_reserve))` cells; it grows by `answer_reserve` as the answer runs on. Growth inside a claim always succeeds. `answer_reserve` = 32K cells, compiled per family, not a user setting. A conversation's K/V is charged once: to the conversation. | DECIDED (Ken 12-15, Q1; RCA A) | [P] |
| MEM-7 | **Give-way table**, compiled in. The order is pinned by a test; changing it needs Ken. First to last:<br>(1) RAM copies of conversations already saved to disk;<br>(2) page cache of weight files;<br>(3) VRAM of conversations idle longer than `recent_s`, moved to RAM;<br>(4) PLE rows;<br>(5) expert RAM tier, coldest first;<br>(6) VRAM of conversations that finished a turn within `recent_s` (an agent between tool calls), moved to RAM;<br>(7) expert VRAM cache, coldest first, down to the staging ring;<br>(8) running conversations of lower BASE rank are paused (SCHED-9);<br>(9) the equal-rank deadlock break (SCHED-9a).<br>Write rules: RAM copies not yet on disk are written first, then count as (1). Between encodes the vision loan's memory is back with its lender and counts in (7); during an encode it is the MEM-5 exception. Each evictable reports releasable bytes and a cost; the cost only breaks ties inside a rank. One log line per give: who gave, bytes, for whom.<br>`recent_s` is ONE compiled value for all families: the rounded ~p90 of measured real agent gaps (reply end to the same conversation's next request) in mangonel + mortar production logs (P0). DS4's 120 s hold (ds4_main.cpp:2799-2809) folds into it; a per-family value only if measured. `saguaro_return_after_give_total` counts conversations that return within 2 x `recent_s` after their VRAM gave way. | DECIDED (Ken 12-15, Q2, Q1, Q4, r2-Q10, rv-Q1, rv-Q2) | [T][P] |
| MEM-8 | No fixed floors against the guarantee: the expert VRAM floor is the staging ring the expert stream needs (today `give_floor = 128`, G:16864); budgets come from the plan (today `SAGUARO_ELASTIC_SLOTS_MIB` default 1024, G:7099, G:16958). | DECIDED (RCA B) | [T] |
| MEM-9 | **Foreign pressure (shared mode, the default).** Give-back to another process uses the MEM-7 table (one mechanism). On a gaming-PC host (mortar) the game wins: give back everything evictable, pause running conversations to RAM, pause decoding entirely if needed; the 600 s idle unload stays. Paused requests get heartbeats (SCHED-11). Pause cause, bytes and length go to logs and `/metrics`. When memory returns, regrowth is automatic: K/V first, then experts. A claim whose allocation fails because a foreign process took the memory is paused, never refused. A request arriving while the model is unloaded and a foreign process holds the card waits with heartbeats (reason "card in use by another program") and starts by itself when memory frees. No load happens while the foreign process holds the memory. | DECIDED (Ken 12-15, Q8, rv-Q9) | [T] |
| MEM-10 | mortar-class hosts: nothing loads at boot; idle unload after `idle_unload_s` (600 s); user caps (`vram_cap_mib`, `ram_cap_mib`) lower capacity for the planner. | DECIDED (AGENTS.md mortar section) | [T] |
| MEM-11 | **Dedicated-server mode** (`memory_mode: dedicated`, for hosts that run only the LLM).<br>At load: the engine backs and locks the guarantee. The guarantee's host share plus the expert RAM tier is pinned. The guarantee's device share is physically allocated into the ledger's pool.<br>While running: foreign give-back (MEM-9) is off. Give-way between our own owners works by retagging locked chunks, never by unpinning.<br>Load check: locked bytes (Linux `VmLck` AND `VmPin`, Windows locked working set, Apple wired) and VRAM backed must match the plan. On ROCm a lock is counted only when `VmPin` shows it, because hipHostRegister does not pin.<br>A failed pin is reported (`PIN FAILED: ... running shared`, `pin_failed`) and the load continues on shared, never dedicated (D-020, as amended by D-041).<br>Setup prepares the OS: Linux `LimitMEMLOCK=infinity` in the unit; Windows checks the lock-pages privilege and prints the grant; Apple offers raising `iogpu.wired_limit_mb`, and the load check confirms it took effect.<br>Paul, mortar and mangonel are shared machines and run shared mode. | DECIDED (Ken 12-15, Q8, r2-Q3); VmPin clause DECIDED (Ken 12-15, S-1, D-039) | [T][G] |
| MEM-12 | **Loans.** Memory one owner lends to another while idle is a ledger loan: lender, borrower, bytes, reclaim phase. Three uses today: the vision lend, a prompt path's room lent to experts, and DS4's borrow. Reclaim happens at the lender's next quiet point (ARCH 2.3) and is never refused, except the MEM-5 vision exception. | DECIDED for the vision loan (Ken 12-15, Q12, rv-Q2); general mechanism DECIDED (Ken 12-15, S-4, D-039) | [T] |
| MEM-13 | **Vision sizing and overrun.** Pictures are scaled to the tower's maximum input before encoding. The planned loan is the measured peak at that maximum input (configs/vision-memory.json), so the worst case is known at load and counted by CTX-3. An overrun therefore means that measurement was wrong (a driver or tower change):<br>- it is logged and counted (`saguaro_vision_overrun_total`) and absorbed through the give-way table in order;<br>- the vision process is never stopped mid-encode;<br>- the stored peak is raised to the measured one, and the next load plans it.<br>An encode wanting more than ~2x the stored peak is flagged as a probable vision bug, with the picture's dimensions, and does not raise the stored peak. | DECIDED (Ken 12-15, r2-Q9, rv-Q2; one sizing rule per review minor 11) | [T] |

## 3. Conversation lifecycle (LIFE)

One state machine serves every engine. Each conversation record has one owner, the conversation store. Every tier's
bytes are ledger owners tagged with the conversation's id.

States: `QUEUED`, `RESTORING`, `READING`, `YIELDED`, `DECODING`, `PAUSED`, `IDLE`, `PARKED` (host RAM only), `SAVED`
(disk only), `DROPPED`. Active = RESTORING, READING, YIELDED, DECODING.

PAUSED means the request was preempted for memory. It holds no VRAM claim: its VRAM state went to RAM (to disk if
needed) through the park path. The request keeps waiting, and the stream keeps its heartbeats. "State intact" covers:
- K/V and recurrent state;
- drafter state (DRAFT-3);
- the sampler's RNG counter (DET-4);
- the stream position, so no token is sent twice.

Attributes:
- `clean`: an up-to-date disk copy exists;
- `pinned`: a shared prefix others borrow;
- `poisoned`: non-finite logits seen;
- `mode`: exact or Turbo (D-034).

| # | Transition | Trigger | Guard / effect | Status |
|---|---|---|---|---|
| LIFE-1 | (none) -> QUEUED | submit | the engine matches the longest saved prefix in any tier of the SAME mode (continuation identity, LIFE-I5); ContextTooLong checked here only | DECIDED (Ken 12-15, Q3, rv-Q5) |
| LIFE-2 | QUEUED -> RESTORING | admitted; best prefix PARKED/SAVED | row + claim first; restore off the scheduler thread (QFN preload pool, session_dir.hpp:325 `preload_loop`) | DECIDED (QFN; A2 R5/R6) |
| LIFE-3 | QUEUED -> READING | admitted; prefix resident or none | row + claim granted | DECIDED |
| LIFE-4 | RESTORING -> READING | restore landed | | DECIDED |
| LIFE-5 | READING <-> YIELDED | fairness / higher-rank arrival | at a chunk or layer boundary (QFN layer pause); keeps what it read | DECIDED (QFN BYIELD, layer pause) |
| LIFE-6 | READING -> DECODING | prompt done | joins the shared step at the next step | DECIDED |
| LIFE-7 | DECODING -> IDLE | stop / length / cancel | claim and row released; state kept; idle clock starts (`recent_s`) | DECIDED |
| LIFE-8 | active -> PAUSED | MEM-7 step (8) or (9) for a growing claim, a higher-rank need (SCHED-9), foreign pressure (MEM-9) | only after every IDLE conversation is out of VRAM; row and VRAM claim released; same park path as saved conversations; one log line: who, whom, bytes, cause, and the pause length when it ends | DECIDED (Ken 12-15, Q1, Q4, Q8, rv-Q1) |
| LIFE-9 | PAUSED -> RESTORING | row + room back | resumes at the front of its rank with state intact; a 30 s decode grace period follows (SCHED-9) | DECIDED (Ken 12-15, Q4, rv-Q3) |
| LIFE-10 | IDLE -> PARKED | MEM-7 (3)/(6) or park policy | VRAM part to host tier | DECIDED (QFN park_policy.hpp) |
| LIFE-11 | PARKED -> SAVED | MEM-7 (1) or park policy | only once `clean`; unsaved ones written first (`Limits::keep_unsaved`, park_policy.hpp:65, comment 18-19) | DECIDED (PLAN-p125y) |
| LIFE-12 | SAVED -> DROPPED | folder cap (PERS-3) | cross-model LRU; each model's latest survives | DECIDED (Ken 12-05) |
| LIFE-13 | IDLE/PARKED/SAVED -> QUEUED | next turn | via LIFE-1 | DECIDED |
| LIFE-14 | any -> DROPPED (poisoned) | non-finite logits | back to the last clean checkpoint, else dropped; retried once if nothing was produced (#879) | DECIDED |
| LIFE-15 | all -> SAVED | QUIT | dirty, non-poisoned conversations written within the announced exit budget | DECIDED (QFN; A2 R8) |
| LIFE-16 | device fault | sticky device error | The engine exits FATAL and the server restarts it with backoff (2 s, 10 s, 30 s). After 3 faults in 10 minutes the server stops restarting: the model shows failed, `/health` names `device_reset_needed` with docs/OPERATIONS.md's PCI reset, and requests get ERR-7 with that cause. Conversations return from their last clean disk copy; a turn that was not yet `clean` is lost and re-read on retry (ERR-9). | DECIDED (fatal + restart); restart policy DECIDED (Ken 12-15, S-5, D-039) |

Invariants:
- LIFE-I1: one state per conversation; authoritative state in exactly one tier; others hold only clean copies. [P]
- LIFE-I2: no copy outside the record. Today G:24408-24427 rewrites `BGEN` to `GEN 1`, reads in the solo session,
  then copies into the slot via `copy_to_slot` (G:18271). [P][T]
- LIFE-I3: every transition logs `conv.transition{conv, from, to, why, bytes}`. [T]
- LIFE-I4: a pinned shared prefix is not released while an active conversation borrows it. [P]
- LIFE-I5: **Identity by continuation.** DECIDED (Ken 12-15, Q3, rv-Q5) [T]
  - A request continues conversation C iff its prompt, minus the open reply tail, starts with exactly C's history
    at the end of C's last turn (hist_len + hash of the int32 bytes), AND it runs in the same mode (exact or Turbo).
  - The longest match wins; no match = a new conversation.
  - The server's conversation id (the client's own, else a stable hash of the opening) is a lookup hint and display
    key only.
- LIFE-I6: the engine reports per request: row, reused tokens, the tier the prefix came from, restore time. They go to
  logs, `/metrics` and the UI context panel. DECIDED (Ken 12-15, Q3) [T]

## 4. Scheduling, admission, ranks (SCHED)

| # | Rule | Status | Verify |
|---|---|---|---|
| SCHED-1 | One shared decode step for any number of conversations; features chosen per step from conditions; no solo-mode path. | DECIDED (one-shared-decode-step 12-10) | [L][T][G] |
| SCHED-2 | A lone conversation of any rank >= 1 runs at full solo speed from any origin; rank weights apply only under contention. | DECIDED (12-10; Ken 12-15, Q4) | [G] |
| SCHED-3 | The engine owns admission, placement and prefix reuse. QUEUED -> active when a row is free and the claim fits the pool; never refused, it waits. Active conversations never exceed the rows (`parallel`), so a conversation keeps its row from admission to IDLE or PAUSED; rows are never rotated per step. The server sends tokens + rank + a conversation hint; it never picks rows. | DECIDED (Ken 12-15, Q1, Q3); "no rotation" DECIDED (Ken 12-15, S-6, D-039) | [P][T] |
| SCHED-4 | **Ranks 0-9** replace high/normal/low; higher = more important. The principal (AUTH-2) sets the ceiling; with no principal rank (no auth, behind llama-swap, local) the ceiling is 5. A client may ask for a LOWER rank (header `X-Saguaro-Rank` or the request field `rank`), never a higher one; a higher ask is clamped and logged. Our opencode agents send 2, Hermes 4, browser chats keep 5. Raising a rank only by principal, via Saguaro's own tokens (auth design). llama-swap's peer priority is its own routing choice, not a Saguaro rank. Old classes map low -> 2, normal -> 5, high -> 8. | DECIDED (Ken 12-15, Q4, r2-Q1, rv-Q6) | [T] |
| SCHED-5 | **Precedence and aging (admission only).** Admission takes the highest effective rank first, FIFO within a rank. A waiting request's effective rank rises by 1 per `age_step_s` (60 s), capped at its rank + 3 and at 9; rank 0 never ages. Once admitted a request is at its BASE rank for displacement, shares and expert-cache weighting. Step and cap live in the compiled tuning table. | DECIDED (Ken 12-15, Q4, r2-Q1, rv-Q3) | [P] |
| SCHED-6 | **Shares under contention.** When the step cannot serve every row at full width, draft tokens per step are split by weight `w(r) = 2^((r-5)/2)` (rank 5 = 1, rank 9 = 4, rank 1 = 0.25), base rank; prompt-read slices go to the higher rank first. Weights in the compiled tuning table. | DECIDED (Ken 12-15, Q4, r2-Q1); dropping the row-rotation clause DECIDED (Ken 12-15, S-6, D-039) | [P][T] |
| SCHED-7 | **Rank-aware expert residency.** P5 ships per-rank counters in `/metrics`: VRAM expert hits and misses per rank, and expert copies. The weighted heat (each routing counted by `w(base rank)`) is built only if the counters show a per-rank gap on the real mix: the high rank's VRAM hit rate at least 5 points below the low ranks', on mangonel or mortar. The A/B and Ken's per-family decision then follow D-022: OFF by default; it acts only when ranks compete. | DECIDED (Ken 12-15, r2-Q5) as to counters + A/B + default off; "build the weighting only on a measured gap" DECIDED (Ken 12-15, S-7, D-039; amends D-022) | [T][G] |
| SCHED-8 | **Rank 0 = idle time only.** Admitted only when no rank >= 1 request is active or queued and `idle_grace_s` has passed since the last one ended (today `SAGUARO_PRIORITY_IDLE_S`). Paused at the next step when any rank >= 1 request arrives. | DECIDED (Ken 12-15, Q4) | [T] |
| SCHED-9 | **Displacement.** For memory, idle conversations go first (MEM-7 (1)-(7)). Then running conversations of strictly LOWER **base** rank: lowest first, then the most recently admitted. Never an equal or higher base rank (except SCHED-9a). A displaced conversation resumes at the front of its rank with its state intact. After it resumes it has ~30 s of decoding before it can be displaced again (anti-thrash). One log line per displacement: who, whom, bytes, pause. | DECIDED (Ken 12-15, Q4, rv-Q3) | [P][T] |
| SCHED-9a | **Equal-rank deadlock break.** When every growing conversation is blocked, they share one rank, and the whole give-way table is exhausted, the most recently admitted one of that rank pauses to RAM. It keeps its state and heartbeats and resumes at the front of its rank. Logged as `sched.deadlock_break` with both conversations' sizes. Full-context reservation at admission is rejected. | DECIDED (Ken 12-15, rv-Q1) | [P][T] (pinned: two equal-rank conversations growing into an over-allocated config both finish) |
| SCHED-10 | No starvation: within a rank FIFO; aging bounds the admission wait of a lower rank under a steady higher-rank load. | DECIDED (Ken 12-15, Q4) | [P] |
| SCHED-11 | **Waiting is visible.** Stream heartbeats carry queue position and the wait reason: queued, paused for memory, paused for a game, card in use by another program, rank 0 waiting for idle. There is no server default deadline. A client may set one per request (header `X-Saguaro-Max-Wait` or body `max_wait_s`) -> `wait_expired`. Later: a per-user/token max wait set by the operator (auth). | DECIDED (Ken 12-15, Q9, rv-Q9) | [T] |
| SCHED-11a | **Non-streaming requests.** A non-streaming request that has waited 10 s gets `200` headers. It then receives one space byte every 10 s while waiting (JSON allows leading whitespace). An error after that point is delivered in the body with the ERR envelope (status already sent). docs/API.md documents it. | DECIDED (Ken 12-15, S-8, D-039) | [T] |
| SCHED-12 | Prompt reads run beside decoding on their own streams when the model's caps allow; a long read yields between chunks or layers. | DECIDED (QFN reference) | [T][G] |
| SCHED-13 | Model switching is a server action; a request naming another model switches only if its principal may; the switch log line names the caller. | DECIDED (12-04; 1.2.14) | [T] |

## 5. Drafting (DRAFT)

| # | Rule | Status | Verify |
|---|---|---|---|
| DRAFT-1 | **Exact distribution.** With drafting, every output token follows the target's own sampling chain exactly. Two methods: exact match, or rejection (residual) sampling. The engine picks the method by temperature from the per-arch tuning tables; there is no user switch. Single-token drafts are point masses (q = 1), never q = 0. Greedy output with drafting is near-identical to non-drafted greedy, not bit-identical. | DECIDED (Ken 12-15, Q10; Ken 12-05 ruling a) | [T] (statistical test, both methods, several temperatures) |
| DRAFT-2 | Draft width per conversation per step comes from one controller (QFN spec/controller.hpp:25-65), including the load gate and the rank share (SCHED-6). | DECIDED (QFN; Ken 12-15, Q4) | [T][G] |
| DRAFT-3 | A drafter's state (MTP K/V, DSpark/DFlash hidden state, lookup tables) is a declared state part of the conversation: claimed, parked, saved and restored with it. | DECIDED (Ken 12-15, S-9, D-039) | [T] |

## 6. Exactness, determinism, Turbo (DET)

| Class | Meaning | Reference for a change | Who |
|---|---|---|---|
| E0 bit-stable | same binary + config + placement + batch shape -> identical tokens | greedy-identical prompt set (G1) | QFN/Qwen4 on CUDA (P40 base-vs-base KL 0.000000, CARD-BATCHES 12-15 06:00) |
| E1 placement-variant | GPU/CPU placement changes rounding run to run | KL vs base-vs-base floor | GLM, DS4, MM3, Hy4, IK2, Ling; HIP QFN (CARD-BATCHES 12-15 07:55) |
| E2 drafting | drafting on | DRAFT-1 | all with drafters |
| L lossy | distribution-bending or dropped compute | only inside Turbo (DET-6) | per chat, opt-in |

| # | Rule | Status | Verify |
|---|---|---|---|
| DET-1 | Q8_0 as we ship it: exact speedups only; minimal-KL changes only with known cause and size and Ken's call; never dropped compute in our defaults. A user may still turn Turbo on for a chat on any quant, Q8_0 included (DET-6). | DECIDED (q8-exact-only 11-15; Ken 12-15, r2-Q6, rv-Q5) | [T][G] |
| DET-2 | A summation-order-only kernel that rounds less is judged against the BF16/FP16 model and may be the card's default. | DECIDED (Ken 12-14, 12-15; sm61 GRP default) | [G] |
| DET-3 | No speed paid for repeatability; a repeatable testing mode is future work. | DECIDED (11-23) | - |
| DET-4 | Seeded sampling uses a counter RNG keyed (seed, request, position), so a paused/resumed or retried request draws the same numbers at the same position. | DECIDED (Ken 12-15, S-10, D-039) | [T] |
| DET-5 | Class L never turns on by default for agent/coding work. | DECIDED (turbo-off-for-work 11-24; Ken 12-15, Q10) | [T] |
| DET-6 | **Turbo** is the one lossy mode (fast mode and Turbo are one concept, named Turbo). Rules:<br>- **Availability.** The model config (`turbo: {available: true, level: {drop: 3}}`) makes Turbo available for the model and sets its level (mortar's GLM Maya-L: drop 3). Allowed on any quant, Q8_0 included.<br>- **Opt-in.** Each chat opts in with the web page's per-chat Turbo button; chats start with it off. An API request opts in with `turbo: true` (the level is the config's). With Turbo unavailable, the button is not shown and a request asking for it gets ERR-2.<br>- **Labels.** The UI flag is the button's own on state; there is no model-name suffix. API labels per request: `X-Saguaro-Lossy: <features>`, the response's `system_fingerprint`, and one load line naming what is available.<br>- **Registry.** A compiled Turbo registry lists every lossy feature: name, what it bends, measured quality cost, families. Every lossy path is guarded by `turbo::enabled(feature, request)`, which the lint enforces. Today's keys (`turbo_drop`, `turbo_skip`, G:1516-1528; serve/turbo_live.py; serve/web/turbo-core.js) move under it.<br>- **Caches.** Saved context is tagged with its mode; Turbo and exact caches never cross (LIFE-I5).<br>- **Our runs.** Our defaults, the release gate and the KL harness always run exact. | DECIDED (Ken 12-15, Q10, r2-Q6, rv-Q5; supersedes D-023's per-request and suffix clauses) | [L][T] |

## 7. Client-visible errors (ERR) - the complete set

All errors are in one table, and a lint walks every raise/return site. One envelope:
`{"error": {"type", "code", "message"}}`. Today the shapes are mixed, e.g. `{"error": "<str>"}` at server.py:9654,
9861, 9931, 11670. Status: DECIDED (Ken 12-15, Q1, Q9, rv-Q9; existing codes as today).

| # | code | HTTP | When | Retry |
|---|---|---|---|---|
| ERR-1 | `context_length_exceeded` | 400 | CTX-2 | no |
| ERR-2 | `invalid_request` | 400 | bad body/schema/sampling, undecodable image (Pillow), Turbo asked on a model whose config does not make it available, a `rank` above the ceiling is NOT an error (clamped) | no |
| ERR-3 | `authentication_error` | 401 | missing/bad key | no |
| ERR-4 | `permission_error` | 403 | principal lacks the model/route/admin right, cross-origin page | no |
| ERR-5 | `not_found` | 404 | route, stored response, model | no |
| ERR-6 | `conflict` | 409 | admin action against a busy state | yes |
| ERR-7 | `model_loading` | 503 + Retry-After | engine starting, switching, restarting; cause `device_reset_needed` after the LIFE-16 limit | yes (not for `device_reset_needed`) |
| ERR-8 | (removed) | - | `gpu_busy` is gone: such a request waits (MEM-9, D-038) | - |
| ERR-9 | `engine_fault` | 500 / stream error event | engine died after output started; before output the server retries once | once by server |
| ERR-10 | `wait_expired` | 503 | only when the client set a deadline (SCHED-11) | yes |
| ERR-11 | `storage_full` / `storage_error` | 507 / 500 | explicit save/restore API only | - |
| ERR-12 | `config_invalid` | (load, not a request) | CTX-3, MEM-11 pin failure (unless forced), unknown/invalid setting (CFG-1), protocol/schema mismatch: the load stops; the Models page and log show the numbers | - |
| ERR-13 | (cancel) | - | client disconnect | - |

Removed: `EngineOutOfVram`, `EngineOutOfRam` and "the GPU had no free memory ... try it again" (qfn_engine.py:350-391);
`GpuBusy` (qfn_engine.py:413). A test pins that no memory refusal exists.

## 8. Persistence (PERS)

| # | Rule | Status | Verify |
|---|---|---|---|
| PERS-1 | Every engine saves conversations by default to `var/<model>/sessions`. Saves run off the scheduler thread (QFN SessionDir `writer_loop`, session_dir.hpp:324); restores run on a reader pool (`preload_loop`, :325; fetchers :404). | DECIDED (A2; QFN) | [T][G] |
| PERS-2 | A save carries a versioned header: format version, model identity, state-layout hash, history hash, image keys, RoPE level, mode (exact/Turbo). Any mismatch drops the file, never misreads it. | DECIDED (AGENTS identity rule; Ken 12-15, Q13, rv-Q5) | [T] |
| PERS-3 | Folder cap `auto` = min(cap, folder use + free - 16 GB); room made by LRU before each write; in-use never evicted; across models older saves go first and each model's latest survives; `0` = no disk saves. | DECIDED (Ken 12-05) | [T] |
| PERS-4 | Exit: the engine announces an exit-save estimate; the server waits for it. | DECIDED | [T][G] |
| PERS-5 | **Saved context is a cache.** It may be dropped once the engine has moved on; it can always be rebuilt by reading again. The migration release removes the old store and logs how many were dropped; the release note says the first turn re-reads once. A later incompatible format change may drop saves the same way. No converters, no keep-aside copies. | DECIDED (Ken 12-15, Q13) | [T] |

## 9. Observability (OBS)

| # | Rule | Status | Verify |
|---|---|---|---|
| OBS-1 | Web UI stays clean; diagnostics in logs and `/metrics`; the context panel shows the per-request placement facts (LIFE-I6). | DECIDED (monitor-ui-clean; Ken 12-15, Q3) | review |
| OBS-2 | Logs are structured events (name + typed fields) on stderr only, one human line each. Event names and fields live in one schema file (`obs/events.toml`) that the lint checks. | DECIDED (stderr: Ken 12-15, Q6); schema file DECIDED (Ken 12-15, S-11, D-039) | [L] |
| OBS-3 | `/metrics` covers: ledger bytes per owner per device/host/node; per-conversation K/V; claims; pool; give-way bytes (from -> to); pauses (cause, bytes, seconds); admission wait per rank; step time and the step's host overhead (PERF-9); read rate; draft acceptance; reconcile gap; foreign-process use; per-rank expert hits (SCHED-7); over-allocation (`saguaro_overallocated`, `saguaro_overallocation_shortfall_bytes{where}`, `saguaro_pin_failed`); vision overruns. | DECIDED (Ken 12-15, Q7, Q8, r2-Q5) | [T] |
| OBS-4 | Load prints: the plan table, the resolved tuning sources (CFG-4), memory mode, Turbo availability, the OVER-ALLOCATED / PIN FAILED line (CTX-7, as amended), the build stamp. | DECIDED (Ken 12-15, Q5, Q8, Q10, r3-Q1) | [T] |
| OBS-5 | A request id flows server -> engine -> every event. | DECIDED (Ken 12-15, S-12, D-039) | [T] |

## 10. Performance (PERF)

| # | Rule | Status | Verify |
|---|---|---|---|
| PERF-1 | No case is slower than the previous release beyond the measured same-build noise (~3-5 %), checked clock-locked, interleaved, two loads per arm (docs/BENCHMARKING.md). | DECIDED (Ken 12-15, Q11; 12-10) | [G] |
| PERF-2 | Per-architecture tuned kernels are defaults on their hardware. | DECIDED | [T][G] |
| PERF-3 | **Floors per host class and the model it actually serves** (table below): decode 1/2/4 conversations, 8K and 32K reads, TTFT under load, the long-context gate step (VER-4). Each release gate re-measures and refreshes the row. | DECIDED (Ken 12-15, Q11) | [G] |
| PERF-4 | TTFT under load: a short request (<= 2K new tokens) arriving during a long read starts within 2 s + its own read time on 4xT4; each host class gets its matching value from its first measured gate. | DECIDED (Ken 12-15, Q11) | [G] |
| PERF-5 | Improvement targets are GOALS in the perf ledger (reference number, gap, next idea), feeding the work queue, never release gates. | DECIDED (Ken 12-15, Q11) | - |
| PERF-6 | Multi-card measurements are clock-locked; unpinned ones are void (mortar's 9070 XT is measured unlocked, noted per row). | DECIDED (gpu-clock-lock 12-03) | [G] |
| PERF-7 | **Binding cost.** A runtime probe at load picks the binding per device: remap where VMM is supported and the load-time self-test passes (ARCH 18), device pointer tables otherwise. Windows (WDDM, HIP-Windows) uses pointer tables until a measured run passes. The pointer-table path may cost at most 0.5 % of a decode step, per backend, measured by its own A/B in P3 and reported in the release notes; more than 0.5 % on any card goes back to Ken. | DECIDED (Ken 12-15, r2-Q8); probe + Windows default DECIDED (Ken 12-15, S-13, D-039) | [G] |
| PERF-8 | **Numbers only from known builds.** Every gate, A/B and release card number comes from a clean build directory. The binary's stamp (BLD-2) must match the tree it was built from, and the result records it. A run on a mismatching or incremental build is void. Why: an incremental build across a branch switch linked stale objects from the previous branch (test/card-ep: 39.7 tok/s solo incremental vs 79.1 clean, bench/clean-ep, 12-15); clean builds measured full speed (bench/clean-1215c; root cause still being pinned down). | DECIDED (Ken 12-15, r3-Q1 / D-028, rv-Q8) | [L][G] |
| PERF-9 | **Hot-path budget.** The runtime's own host work per decode step (commands, boundary checks, admission, StepPolicy, growth checks, event enqueue) is at most 50 us on mangonel's AVX1 Xeon at 16 rows with nothing queued, and at most 0.5 % of the step on every host class. It takes no ledger lock and no device sync in steady state. Growth is backed ahead of need, off the step. The budget table is ARCH 2.4. A CI micro-benchmark on `saguaro-fake` fails at 2x the budget; `/metrics` reports `saguaro_step_host_seconds` and `saguaro_grow_stall_total`. | DECIDED (Ken 12-15, S-14, D-039) | [T][G] |

PERF-3 floors. Units: tok/s per conversation unless marked "total"; reads in tok/s. "?" = not sourced yet, measured by
the first gate of 1.4. **Build status:** the T4 Qwen4 row is from CLEAN builds (bench/clean-1215c). Every other row was
taken on a build whose type (clean or incremental) was not recorded, so it is marked "re-measure on a clean stamped
build" until the first clean gate confirms it (PERF-8).

| Host class | Model served | 1 / 2 / 4 conversations | 8K read | 32K read | TTFT under load | Source |
|---|---|---|---|---|---|---|
| 4x T4 (mangonel) | Qwen4-35B-A3B UD-Q4_K_XL, drafting on | 78.9-79.3 / 131-134 total / 177-180 total | 3,204-3,252 | ? | ? | bench/clean-1215c (clean build of the 1.3.10 tree, 12-15) |
| 4x T4 (mangonel) | DeepSeek-V4.1-Flash-1214 UD-IQ2_XXS + xs2 drafter (DRAFT_VRAM 32) | 20.8 / 13.0 / 8.2 per chat | 299 (drafting off) | 470 at 35.2K (drafting off) | ? | CARD-BATCHES 12-15 18:03; reads 12-15 05:27 arm 2; re-measure on a clean stamped build (a clean EP-branch build is being measured now) |
| RX 9070 XT (mortar), not clock-locked | Qwen4-35B-A3B UD-Q4_K_XL | 103-105 / 127-130 total / ? | 5,032-5,072 | ? | ? | CARD-BATCHES 12-15 11:46, 12:50, 15:58; re-measure clean |
| RX 9070 XT (mortar) | DeepSeek-V4.1-Flash-1214 UD-IQ2_XXS, drafting off | 17.3 / one at a time / - | 444 | 746 at 35.2K | ? | CARD-BATCHES 12-15 04:45 MST; re-measure clean |
| P40 (Paul) | Qwen4-35B-A3B UD-Q4_K_XL, sm_61 table (GRP on) | 65.3-68.2 / 62.9-63.4 total / 62.2-63.4 total | 1,048-1,049 | ? | ? | CARD-BATCHES 12-15 11:38; re-measure clean |
| M2 Max 32 GB (the Mac) | Qwen4-35B-A3B UD-Q4_K_XL (experts streamed from the SSD) | lone chat 30-40 / ? / 18.2 total | 317 (docs/SPEEDS.md, v1.3.4-rc2) | ? | turn-3 TTFT 3.6 s | CARD-BATCHES 12-15 Mac gate + q1-mac-slot-speed 30122d694c; re-measure clean |
| 4x T4 (profiles still served by llama-swap) | Flash-Next UD-Q4 / Q8_0, GLM Maya-L, MM3 Maya-S | 45.4 / 26.4 / 17.3 / 7.7 solo; Flash-Next UD-Q4 37.3 / 61.1 / 95.0 total | 953 / 632 / 364 / 191 | ? | ? | docs/SPEEDS.md (older releases); re-measure clean |

## 11. Platforms and configuration (PLAT, CFG)

| # | Rule | Status | Verify |
|---|---|---|---|
| PLAT-1 | First class: CUDA sm_61 (P40), sm_70 (future V100), sm_75 (T4), sm_120; HIP RDNA4; Metal. A break is a regression. | DECIDED | [L][G] |
| PLAT-2 | **Support beyond tested cards:** every NVIDIA card sm_60..current and other AMD/Apple parts run, untested ones included, through capability-class tables (CFG-5). A kernel is chosen by the capabilities it needs, never by a list of tested cards. | DECIDED (Ken 12-15, Q5) | [L][T] |
| PLAT-3 | Multi-GPU designs are N-way and topology-aware. | DECIDED | [T] |
| PLAT-4 | Nothing machine-specific at build time; the arch is detected at run time. | DECIDED (Ken 12-06) | [L] |
| PLAT-5 | Refuse only what physically cannot run; otherwise warn, suggest, confirm (CTX-3). | DECIDED | [T] |
| PLAT-6 | **Two CUDA toolchains.** The oldest card decides: any sm_70 or older means CUDA 12.x for the whole build, else 13.x (a mixed P40 + T4 box = one 12.x build). Setup checks the toolkit against the detected cards before building and says which to install. Prebuilt 1.4 ships two CUDA packages (12.x sm_60-sm_120, 13.x sm_75-current), and the installer picks. The build matrix compiles both on every change. Card tests run 12.x on Paul's P40 and 13.x on mangonel's T4s. Kernels are written once, with newer paths behind capability checks. | DECIDED (Ken 12-15, Q14) | [L][G] |
| PLAT-7 | **Windows** is a first-class target from the first 1.4 phase.<br>- Compilers: clang-cl for ALL engine C++; MSVC only as nvcc's host compiler; hipcc (clang) for HIP.<br>- CI builds exactly what ships for the runtime + every family on every change.<br>- Setup checks Visual Studio's clang component.<br>- Linux-only calls sit behind the platform layer.<br>- Memory reconcile on Windows is approximate (MEM-3); binding uses pointer tables until measured (PERF-7).<br>- Support levels (docs): QFN/Qwen4 supported + tested (the 12-09 tester's setup is the reference); Inkling-2 next; DeepSeek/GLM/MiniMax/Hy4/Ling build and load where the hardware fits, marked untested until run.<br>- 1.4 ships a prebuilt Windows binary from the same CI build, both CUDA toolchains. | DECIDED (Ken 12-15, Q15, r2-Q4) | [L] |
| PLAT-8 | **Intel (SYCL)** is a designed-for backend, not built: the backend interface lets a SYCL backend plug in without touching families. Setup keeps refusing `--backend intel` with a pointer to docs/INTEL_ARC.md until it is built. The SYCL `maya-ik2` target and its CPU-lane copy are deleted. | DECIDED (Ken 12-15, Q16) | [L] |
| CFG-1 | User settings live in the model config, typed and validated at load; an unknown or invalid key stops the load (ERR-12). Each key traces to a spec rule. | DECIDED (Ken 12-15, Q5) | [L][T] |
| CFG-2 | Tuning is data: per (backend, arch/class, family, quant, topology) tables in code; no `getenv` outside the config module except `SAGUARO_LOG` and `SAGUARO_OVERRIDE`; no aliases or legacy names. | DECIDED (Ken 12-15, Q5; 11-19/20) | [L] |
| CFG-3 | Overrides: registered names only, each with an expiry, printed at start, none in production configs (the release gate checks). Near-miss switches are experiment rows with an expiry until 1.5, then deleted unless retried; PERF-LEDGER keeps their numbers. The ~2,424 names are classified once in a reviewed CSV; Ken sees the deletions that change behaviour. | DECIDED (Ken 12-15, Q5) | [L][G] |
| CFG-4 | **Resolution order**, most specific wins: override > machine profile (CFG-6) > exact arch row > capability class > parent class(es) > backend generic > global generic. Inheritance applies to TUNING VALUES only (CFG-5). The start line prints each non-default value with its source. | DECIDED (Ken 12-15, Q5, r2-Q7) | [T] |
| CFG-5 | **Capability classes.**<br>- NVIDIA: `nv.c60` (sm_60), `nv.c61` (sm_61/62), `nv.c70` (sm_70/72), `nv.c75` (sm_75), `nv.c80` (sm_80/86/87), `nv.c89` (sm_89), `nv.c90a` (sm_90a), `nv.c100a` (sm_100a/103a), `nv.c120` (sm_120/121).<br>- AMD: `amd.gcn5` (gfx900/906), `amd.cdna` (gfx908/90a/94x), `amd.rdna2` (gfx103x), `amd.rdna3` (gfx110x), `amd.rdna35` (gfx115x), `amd.rdna4` (gfx120x).<br>- Apple: `apple7` (M1), `apple8` (M2), `apple9` (M3/M4).<br>- CPU: `x86.avx1`, `avx2`, `avx512`, `avx512vnni`; `arm.neon`, `dotprod`, `i8mm`.<br>**Capabilities are declared per class and never inherited:** `dp4a`, `mma_f16`, `mma_i8`, `bf16`, `cp_async`, `fp8`, `wgmma_sm90a`, `tcgen05_sm100a`, `wmma_gfx11`, `wmma_gfx12`, `mfma`, `simdgroup_mm`. The parent link carries TUNING values only, and a class may cut that link for a field. Example: sm_61 does not take sm_60's FP16 tuning, because FP16 runs at 1/64 rate on sm_61.<br>Arch-specific (`a`) kernels run only on their exact class. An unknown newer card uses the generic PTX/LLVM-IR path of its nearest older class, never an `a` kernel, and says so once.<br>**Adjusters** are registered per class and are inert elsewhere (e.g. sm_61 `expert_grp`, sm_60 `pattn_sm60`, rdna4 `q8_packed`). | DECIDED (Ken 12-15, Q5) as to classes; per-class capabilities, no capability inheritance, PTX fallback DECIDED (Ken 12-15, S-15, D-039) | [L][T] |
| CFG-6 | **Machine tuning profile**: a file, not env, at `var/tuning/<device-key>.toml`, with a versioned schema. It is validated at load (an invalid file stops the load; an unknown device key is ignored with one line) and printed at start.<br>- Written by setup's calibration: short measured sweeps on the user's own card.<br>- Guardrails: exact choices only, never lossy; evidence per entry (numbers, date, build stamp, driver); the load line names each override (value, compiled value, date, gain); `ignore_machine_profile: true` ignores profiles.<br>- **Validity is keyed on the tuning ABI**: a hash of the kernel-variant ids and the meaning of the exact-choice fields, bumped only when those change, plus the driver major version. A profile whose ABI or driver major differs is ignored with one log line until re-calibrated. The build stamp is recorded for information only.<br>- Promotion into the compiled tables is a manual, reviewed table edit; a profile that wins on several machines of a class is a candidate. | DECIDED (Ken 12-15, Q5, r2-Q7); ABI-hash validity (amends D-024's "another build" clause) DECIDED (Ken 12-15, S-16, D-039) | [T] |
| CFG-7 | **Completeness.** The build matrix compiles every class: CUDA 12.x sm_60..sm_120, CUDA 13.x sm_75..current, HIP gfx9/10/11/12, Metal. A CPU test resolves every class's representative arch to a complete, valid row: every field set and in range; every kernel variant the class can pick present in that class's fat-binary targets; its needed capabilities a subset of the class's own. | DECIDED (Ken 12-15, Q5) | [L][T] |

## 11a. Build correctness (BLD)

Why: on 12-15 the stock incremental build linked STALE per-model kernel objects. There are 11 `*_qwen4.cu` wrappers,
each `#define SAGUARO_KGEO_QWEN4 1` + `#include "<name>.cu"` (e.g. engines/qfn/src/prefill/kernels_qwen4.cu:1-3).
They are listed at engines/qfn/CMakeLists.txt:690-731, 878, 1103, 1113, 2429, 2706-2729 and 3085, and the depfile
missed the include. 7aeacdff52 added OBJECT_DEPENDS narrowly; incremental builds after it measured half speed and clean
builds full speed (bench/clean-1215c; root cause still being pinned down). A stamp of the tree says which tree built a
binary; it cannot prove every object is fresh (review B1). Clean builds are therefore the guard until per-object
freshness exists.

| # | Rule | Status | Verify |
|---|---|---|---|
| BLD-1 | Every source dependency of every object is tracked: headers, included sources, generated files (wire codecs, settings, tuning tables), the kernel geometry definitions. Generated files come from build-time commands with full DEPENDS. | DECIDED (Ken 12-15, S-17, D-039) | [L][T] (touch-each-input test) |
| BLD-2 | **Tree stamp (1.3.10).** Every engine binary carries a hash of every engine source input: all git-tracked files under the engine's source trees (engines/, src/, include/, cmake/, the CMake files), the compile options/defines, the toolkit version. It is printed on the first load line, in `/health` and `--handshake`, and written to `build/<engine>.stamp`. It says WHICH TREE built the binary; it does not claim every object is fresh. | DECIDED (Ken 12-15, r3-Q1 / D-028, rv-Q8 / D-037; plans/q1/build-stamp-1310) | [T] (touching any input changes the stamp; an unchanged tree keeps it) |
| BLD-3 | **Clean rebuild on any tree change (1.3.10).** `--update` recomputes the tree stamp. If it differs from the installed engine's stamp, or that stamp is missing, the engine is rebuilt from a CLEAN build dir: the old dir is moved aside and deleted after a successful build. It is never rebuilt incrementally. Same stamp: no build (seconds). The card harness (release gate, card runners, `--bench`) refuses a binary whose stamp differs from its tree's, and takes numbers only from clean build dirs (PERF-8). | DECIDED (Ken 12-15, r3-Q1, r3-Q2 / D-028, D-029, rv-Q8 / D-037) | [T][G] (a changed tree after an incremental build -> --update chooses the clean rebuild; the harness refuses a mismatch) |
| BLD-4 | Per-model kernel instantiation never `#include`s a `.cu`/`.cpp` file. One source is compiled per variant with compile definitions or template parameters (ARCH 13.1). A lint fails an `#include` of a source file. It starts with an expiring allowlist of today's other cases: src/kernels/cpu/iq2v_rows_z.cpp:5, iq3v_rows_z.cpp:5 (P1 fixes them like the wrappers); engines/qfn/src/prefill/mmq_nvfp4_w4a4.cu:18 (P1); and tests, which expire in P1: tests/ds4_attn_mma_test.cu:6, tests/metal/prefix_test.cpp:2, engines/qfn/metal/tests/expert_parity.cpp:23, engines/qfn/src/kernels/cuda/qsa_scores_gfx1100_test.cu:3. | DECIDED (Ken 12-15, S-18, D-039) | [L] |
| BLD-5 | **Per-object freshness (P1 follow-up).** Each object embeds the hash of its preprocessed translation unit + flags, via a compiler launcher. The link gathers them into the binary's manifest, and `stamp.py verify` recomputes them object by object. It proves no object is stale, and then allows incremental builds for card numbers again. The test introduces a stale object and checks that the verify refuses it. | DECIDED (Ken 12-15, S-19, D-039) | [T] |

## 12. Auth seam (AUTH)

| # | Rule | Status | Verify |
|---|---|---|---|
| AUTH-1 | Every request resolves to a `Principal` (user, token, allowed models/routes, rank ceiling 0-9, max wait, limits) before routing, in one module; the auth design itself is separate (plans/q1/auth-design). | DECIDED (auth-first-class 12-14; Ken 12-15, Q4, Q9) | [T] |
| AUTH-2 | The engine receives only the principal's opaque id and the request's effective base rank (min of the client's ask and the ceiling); never keys. | DECIDED (Ken 12-15, Q4, rv-Q6) | [T] |
| AUTH-3 | Whether llama-swap forwards Saguaro tokens or Saguaro becomes the front door is the auth design's decision. If llama-swap peers ever fail over on 503, revisit the removal of `gpu_busy`. | DECIDED (Ken 12-15, rv-Q6, rv-Q9 note) | - |

## 13. Verification and process (VER)

| # | Rule | Status | Verify |
|---|---|---|---|
| VER-1 | Each DECIDED rule has at least one test or gate step naming it (`@rule("MEM-5")`); CI fails when one has none. A rule whose implementing phase has not landed carries a `pending: Pn` line in spec.lock instead. CI reports pending rules but does not fail on them until the phase's exit. The pending list only shrinks. | DECIDED (OUTLINE 4; RCA F); pending mechanism DECIDED (Ken 12-15, S-20, D-039) | [L] |
| VER-2 | A new rule from Ken becomes a test or gate step the same day (or a `pending: Pn` line with its phase). | DECIDED (RCA F) | process |
| VER-3 | **Spec lock** on DECIDED rules only: their tests' expected outcomes are pinned; weakening any (e.g. "answered" -> "refused") fails the build unless DECISIONS.md has a Ken entry for it. PROPOSED rules change freely during design rounds. | DECIDED (Ken 12-15, Q17b) | [L] |
| VER-4 | **Release gate memory step (GM), per engine:**<br>- On each host's production config, for EVERY production engine on that host (named in the result): one conversation to 200K and one to the configured `max_context`; a restore of each from disk; two long at once; plus an impossible config rejected at load.<br>- Any refusal, truncation or acceptance of the impossible config fails.<br>- The 1M conversation is restored from a saved file prepared once per release per host, so each phase pays the 1M read once.<br>- The gate never tests an unguaranteed setup (it refuses on `/health` `overallocated` / `pin_failed`, CTX-7 as amended) and never runs a Turbo config, and only on a clean-built binary whose stamp matches (BLD-3).<br>- DS4 and GLM are included from P0: their refusal-while-cache-holds paths are fixed in 1.3.10 (paul-kv-giveway-164k-2 item E). | DECIDED (RCA D; Ken 12-15, Q1, r2-Q2, r2-Q6, rv-Q7, rv-Q8) | [G] |
| VER-5 | **DECISIONS.md is the single decision log.** The manager records, Ken alone signs; agents and the designer may propose. An entry = rule, decision, reason, date. Nothing else (chat, code comments) counts. | DECIDED (Ken 12-15, Q17a) | process |
| VER-6 | Every migration review does two things:<br>(a) It checks the change against the spec rules it touches and names the rules checked.<br>(b) It checks **plan conformance**: it lists every numbered item the PLAN requires, and every PLAN-UPDATE / RCA the plan names as binding, each marked done (commit) or missing.<br>Verdicts: a required item missing or "deferred" makes the verdict FIX-FIRST, never MERGE or MERGE-WITH-NITS. A test changed from "answered" to "refused/fails", or any weakened assertion, is FIX-FIRST and goes to the manager (plans/REVIEW-TEMPLATE.md, "Plan conformance").<br>Why: a reviewer passed the Paul fix while it skipped the plan's binding items A, C and E. | DECIDED (Ken 12-15, Q17; REVIEW-TEMPLATE plan conformance) | process + [L] (the review file must contain the conformance table) |

Required tests named by Ken, each tagged with its rules:
- Round 1:
  - Paul 164K case; two conversations growing to pool exhaustion; parked resume; no memory-refusal path; impossible
    config rejected at load (Q1).
  - Give-way order pinned (Q2).
  - Best prefix wins; id survives restart; shared system-prompt prefix (Q3).
  - Displacement and aging on the fakes (Q4).
  - Wire replay both sides; decoder fuzz; schema-version check (Q6).
  - Deadline expiry; no-deadline wait through a pause; continuous heartbeats (Q9).
  - Drafting distribution, both methods, several temperatures (Q10).
- Round 2:
  - A forced config answers within max_context through the pause path, and the gate refuses it (r2-Q2).
  - A failed pin stops the load; forced continues shared (r2-Q3).
  - Per-rank hit counters present (r2-Q5).
  - A profile with a lossy field is rejected (r2-Q7).
  - Vision overrun absorbed and the stored peak raised; a >2x encode flagged (r2-Q9).
  - The return-after-give counter (r2-Q10).
- Round 3:
  - Touching any input changes the stamp; a changed tree after an incremental build makes `--update` choose the clean
    rebuild; the harness refuses a mismatch (r3-Q1/Q2, plans/q1/build-stamp-1310 item 4).
- Review answers:
  - Two equal-rank conversations growing into an over-allocated config both finish (rv-Q1).
  - A K/V growth during an encode waits and is counted (rv-Q2).
  - A rank-8 chat arriving while lifted rank-2/3 agents hold the memory gets it, and each agent finishes (rv-Q3).
  - `--update` with an invalid config: terminal offer, unattended stop with the old release running (rv-Q4).
  - Turbo per chat: off by default, button-only opt-in, unavailable means no button and ERR-2 on a request, mode-tagged
    caches never cross (rv-Q5).
  - Rank header lowering-only, clamped above the ceiling (rv-Q6).
  - DS4/GLM in GM from P0 (rv-Q7).
  - A request with the model unloaded and a fake foreign process holding the card waits with the heartbeat reason and
    starts when memory frees (rv-Q9).

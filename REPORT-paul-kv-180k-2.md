# REPORT-paul-kv-180k-2.md

The job: `./PLAN-paul-kv-180k-2.md` - v1.3.10-rc2 (base `saguaro/q1-rel-1310-rc1` = 38208bb660) STILL refuses
~180K on Paul's P40. `./ref/paul-rc2-refusal-context.txt` (the engine log around both refusals) + `./ref/paul.out`
(the gate's long-ctx FAIL): the pattern is the same both times - slot 0's answer ends, "slot 0 keeps its ~172.5K
tokens ... on CUDA0" (a parked batch slot holding its K/V/backing); a SECOND conversation is restored ("pre-read
164,699 tokens ... from disk") and grows to ~180K on the SOLO path; 0.2 s later "ERR no VRAM is left for this
request's context (180268 tokens)". Under Ken's binding rule (SPEC MEM-7's give-way order, D-002's recency split,
CTX-1): **an IDLE conversation's VRAM gives way (it parks to RAM / its host tier) before any request is refused;
a conversation within --max-context is never refused.** Worktree `saguaro/q1-paul-kv-180k-2`.

No GPU work was done here: no CUDA/HIP test binaries, no engine run, no nvidia-smi. Everything below was verified
on the CPU (the house pattern: `g++ -fsyntax-only` over the real CUDA headers for the engine source, fakes for the
driver, the give-way order mirrored as pure arithmetic). The card check for the manager is in section 4.

Commits (named-path, no attribution lines):

| commit | what |
|---|---|
| `7962803d6a` | items 1+2: the analysis (in the commit message, mapped here) + the fix - `vram_reclaim` parks the idle batch slot's VRAM in `solo_vram_fit`'s give-way, then retries (generate.cpp) |
| `e542c2d0a3` | item 3: `serve/test_paul_kv_180k_2.py` (14 tests OK) |
| (this commit) | this report (force-added past the shared exclude's line naming it - line 1467, the house way) |

One stale instruction, noted (as the previous report's was): the task's surroundings name `engines/qfn/serve/server.py`
and `tools/saguaro/extract_qfn_engine.py`. Neither exists in this branch; commit `3b064de7d9` deleted the generator
and made `serve/qfn_engine.py` the source ("This file is the source: edit it directly" - its header). The driver
needed no change at all (section 2: the park line `BIDLE <slot>` is already the driver's - `serve/qfn_engine.py:1441-1447`
empties the slot's held conversation on it), so the rule never engaged.

## 1. Item 1 - which bytes on CUDA0 the solo request needed, and who held them at 04:18:57

**The refusal is the solo request's VRAM-window fit.** The log's line (1135/2222) is
"ERR no VRAM is left for this request's context (180268 tokens)" - WITHOUT the "the card's expert cache gave all
it can" suffix, so it is NOT the `solo_host_fit_r` site (`generate.cpp:25538-25543`, whose VRAM half carries the
suffix and whose RAM half says "no RAM is left to pin") - it is the `solo_vram_fit` check's line
(`generate.cpp:25550-25552`): `solo_vram_fit(min(max_context, n + max_new + 64), solo_pin)` with
`solo_pin = min(max_context, n + min(max_new, kSoloPinAhead) + 64)` (`generate.cpp:25529`) = 180268 cells. The
host half passed (no "no RAM is left to pin" line): the pinned host copies and the context backing's follow pools
were already given their room (the relief hook's deep give, `generate.cpp:24590` -> `free_to_driver`'s deep branch
at `generate.cpp:17883-17888` - paul-kv-180k's fix, floor 0). What failed is the window's own price:

- **The bytes needed** - the solo session's VRAM window on CUDA0 (`session_vram_fit` / `session_vram_need`,
  `engines/qfn/src/core/session.cpp:385-407`): the K/V ring's pages for 180268 cells (`qsa_slots_grow`, from the
  card's slot budget) + the RoPE rows for `solo_pin` cells (`qsa_rope_grow` - already backed to 262144 at load
  here, `kRopeBase`, so no new RoPE bytes at 180268). The model's int8 K/V is 1056 B/token/layer over the 10 QSA
  layers = **10560 B/token** (the engine's own `INFO kv_bytes_token=` figure): 180268 cells ~= **1.77 GiB** of
  ring pages. (The read that follows would also index the follow pools - page tables 1 B + pooled keys 128 B x 10
  layers + scores 4 B = 1285 B/cell ~= 221 MiB at 180268 - those went through the relief and passed.)
- **The holders at 04:18:57**, in the order rc2's give-way asked them:
  1. *The budget's spare + fresh room* (`generate.cpp:17797-17800`, rc2's shape): the budget was full - slot 0's
     ring had taken it - and the card's free VRAM was the reserve's remainder. Nothing.
  2. *The expert cache's deep give* (rc2's `give(k, ..., 0)`, floor 0 - paul-kv-180k's fix): it ran or could not
     cover. Its give-way room (~20.3 GiB, the previous report's budget) had already gone to slot 0's ring while
     conversation A grew: the ring's 172524 cells ~= 1.7 GiB exceed the default 1024 MiB slot budget, so the
     budget itself had been fed by the cache's give (`fresh_room` / `give`). At 04:18:57 the cache was at or near
     its working minimum - the 1.77 GiB shortfall had nothing left to ask.
  3. *IDLE SLOT 0's kept conversation* - **the bytes still held, and the holder rc2's give-way never reached**:
     "slot 0 keeps its 172520 tokens, trimmed to 172524 cells on CUDA0: its K/V residency starts over" (log
     1129/2216; the line is `generate.cpp:18323`, from `elastic_idle`'s keep path at `generate.cpp:18333-18354`:
     `keeps = sl.cached || sl.partial` -> `keep = ids.size() + 4` -> `session_slot_fit(u, keep, true)` +
     `slot_residency_restart` at `generate.cpp:18315-18332` - `conversation_kv_wake` restarts the residency so
     the kept conversation keeps its cells). On CUDA0 that is the 172524-cell ring's pages (~1.7 GiB), its follow
     pools (~211 MiB at 1285 B/cell), its block-score scratch and its window - all in the card's slot budget,
     held because the slot keeps its conversation. rc2's `solo_vram_fit` returned false right after the cache
     give failed (rc2's tail: `if (!give_on || gv[k].lo <= 0) return false; give(...); if (!fit) return false;`)
     - no customer ever asked slot 0's ring.

The timing fits: the refusal came 0.2 s after "pre-read 164,699 tokens ... in 0.7 s" (log 1133-1135) - the
request-start fit (`generate.cpp:25550`), before any read; slot 0 had been idle since 04:18:55.985 (log 1127).

## 2. Item 2 - the fix: the idle conversation's VRAM gives way before any request is refused

`engines/qfn/src/program/generate.cpp`, commit `7962803d6a` (the give-way order is MEM-7's: the cache gives
first, the IDLE conversation is the LAST customer before a refusal; D-002's recency split orders the parks):

- **`solo_vram_fit`'s give-way now ends with the idle conversation** (`generate.cpp:17791-17821`). After the
  budget's spare + `fresh_room`, the cache's deep give is a step (not the last word - rc2's early return
  `if (!give_on || gv[k].lo <= 0) return false;` is gone): `if (give_on && gv[k].lo > 0) { give(k, ..., 0); ... }`.
  Then the park loop: `while (vram_reclaim && !fit && vram_reclaim(k, -1) == 0) { ...; fit = session_vram_fit(...); }`
  - the fit RETRIES after every park (with a `fresh_room` top-up between), and only where the loop ends with
  nothing fitted does `return false` stand - the refusal, as today, is the last resort.
- **`vram_reclaim`** (`generate.cpp:7727-7733`'s declaration beside `ram_reclaim`, the assignment at
  `generate.cpp:24521-24572`): the VRAM give-way's last customer - an idle conversation.
  - *Saved first, then parked - no loss*: `persist_slot(j, false, {}, false, "it gives its VRAM to another
    conversation", true)` (disk / the RAM conversation cache, `ram=true`) BEFORE the trim; then, on every card
    where the slot has a ring, `session_slot_fit(u, 1, true)` + `session_zero` (the K/V map named the page slots
    given back: the residency starts over, as a trimmed slot's does); the server is told - `BIDLE <slot>` (the
    driver empties the slot's held conversation, `serve/qfn_engine.py:1441-1447`; the Monitor's row stops
    claiming its K/V) - and the caches refill (`elastic_idle`). The parked conversation resumes from the host
    tier / disk later: its next turn re-reads from disk ("reading a ...-token conversation back from disk" - the
    gate's restore evidence), pinned by the fake scenario (section 3).
  - *D-002's recency split*: the idle conversation used longest ago (`sl.t0` smallest) parks first; the slot
    asking keeps its place (`keep`); only idle slots are candidates (not active / reading / partial / queued /
    paused / admitting / stopped); only a slot holding a ring ON THE SHORT CARD (`bslot_ss[k][b]->slot_cells > 1`
    - a resting slot's ring is already at 1, a host-copy-only slot has no VRAM to give - that conversation is
    `ram_reclaim`'s, unchanged).
  - *Only a device fault ends the request*: the refusal site keeps `device_fatal_if_sticky` BEFORE the ERR
    (`generate.cpp:25551-25552` - a poisoned context names the fault and ends the process; only a living context
    is told it ran out of memory), and the park's own sync failure answers as `ram_reclaim`'s does (1) into that
    same check. The busy guards (`conc_serving || in_prompt_read || adm_active || share_live || cy_held_n > 0 ||
    pipe_inflight()`) answer 2 - not now - and the request is refused as today until the card is quiet (open
    question 1).
  - `RamReclaimScope` now ends `vram_reclaim`'s captures with the scope too
    (`generate.cpp:24574-24578`).
- The message the engine says when it parks (not a refusal line - the gate's parser matches "no VRAM is left",
  the park line reads "no VRAM left"): "saguaro batch: no VRAM left for %s's context: idle slot %d parks its %zu
  tokens - its K/V window, follow pools and backing give way to the host tier (... GiB pinned for K/V); it
  resumes from there, nothing lost".

## 3. Item 3 - the CPU tests

`serve/test_paul_kv_180k_2.py` (commit `e542c2d0a3`), **14 tests OK** - `python3 -m unittest
serve.test_paul_kv_180k_2 -v` (the module the plan names; run once, after the commit; `py_compile` clean):

- *PaulsSequenceAtDriverLevel* (3) - the fake engine speaks the compiled engine's lines (the giveway module's
  protocol) and reproduces "slot kept + second conversation restored + grows": A is answered and slot 0 keeps it
  ("slot 0 keeps its 172520 tokens ..."); B is restored ("pre-read 164,699 tokens ... from disk") and grows while
  the card is short. **The fixed engine ANSWERS B** - the park line + "saving slot 0's conversation" + BIDLE in
  the log, no "no VRAM is left" line anywhere - and **A resumes with no loss** (its turn after the park reads
  back from disk and is answered). **The rc2 give-way (`--rc2`) refuses the same sequence**: B dies as
  `EngineOutOfVram` carrying "180268", never `EngineOutOfRam` - the tests reproduce the failure they fix.
- *BidleEmptiesTheHeldConversation* (2) - the driver's half of the park line: BIDLE empties the slot's held
  conversation; a busy slot's booked conversation stands (the driver's own rule).
- *GiveWayOrderArithmetic* (5) - the mirror of the give-way order (the engine's `solo_vram_fit` + `vram_reclaim`
  as pure arithmetic): the budget's spare, then fresh room, then the expert cache's deep give, then - the LAST
  customer - the idle conversations' parks, D-002 oldest first. Paul's shape (180268 tokens' ring against 96 MiB
  of spare + fresh + a cache given to 0 + slot 0's 172524-cell ring) **fits with the park and is refused without
  it** (rc2's give-way); the cache gives before any conversation parks; one park not covering means both park,
  oldest first; a refusal stands only where every customer is exhausted; the cheapest customer first (the spare
  alone covers it: nothing else is asked).
- *EngineSourcePins* (4) - the engine half pinned at its source: the retry loop after the deep give (the rc2
  early return gone); the park's order inside `vram_reclaim`'s body (persist_slot < session_slot_fit <
  session_zero < BIDLE < elastic_idle - saved before it is parked); the selection and guards (keep excluded,
  `sl.t0` oldest first, the ring-only candidacy on the short card, the busy guards' 2); only a device fault ends
  the request (the sticky check before the ERR, the park's sync failure answering into it, the scope ending the
  captures).

Also run (CPU, not a test module): `g++ -fsyntax-only -std=c++20 -Wall -Wextra -DSAGUARO_HAVE_DFLASH2=1` over
the real CUDA headers on `generate.cpp` - clean before (baseline) and after the change
(`scratch/paul-kv-180k-2/syntax-baseline.txt`, `syntax-after.txt`, both empty, exit 0). The adjacent modules
(`serve.test_paul_kv_180k`, `serve.test_paul_kv_giveway`) were NOT run - the plan does not name them; their pins
over the changed file were verified statically (grep): `free_to_driver`'s deep/routine give lines and the
`give_floor` pins stand untouched, and the `assertNotIn` pin's string is still absent.

## 4. Item 4 - the manager's card check (GPU - owed, none run here)

**Paul GPU 1** (the gate pins Paul to GPU 1 itself - `tools/release_gate.py:533`, "Paul: GPU 1 only - GPU 0 is
his own" - and holds the agents over mangonel around the model steps):

1. **Build + stamp** this branch on Paul (the gate's `update` + `build-log` steps, or the install's own build).
2. **The gate's long-ctx step** - the plan's item: `tools/qwen4/long_ctx_check.py` on Paul's long-ctx config
   (the failing run's `qwen4-longctx.json`), the gate's own line (`tools/release_gate.py:1169`):
   `<venv>/bin/python tools/qwen4/long_ctx_check.py --config "$CFG" --root "$BETA" --port 8091 --long-tokens
   200000 --timeout 3600` - or the full gate (`python tools/release_gate.py paul <ref>`), whose long-ctx step is
   that command. **Expect the refusals verdict PASS**: zero refusal lines over the engine log and the server's
   output (`release_gate.longctx_refusal_lines`), in particular the rc2 shape gone - after "slot 0 keeps its ...
   tokens" + "pre-read ... from disk" there is NO "ERR no VRAM is left for this request's context". The pair
   step (two ~131072-token conversations at once) and the restore item keep passing (they did at rc2).
3. **Evidence the fix ran** (a PASS with the fix is stronger than a PASS without): the engine log may carry
   "saguaro batch: no VRAM left for ...'s context: idle slot 0 parks its ... tokens - its K/V window, follow
   pools and backing give way to the host tier (...); it resumes from there, nothing lost" + `BIDLE 0`, and the
   parked conversation's later turn "reading a ...-token conversation back from disk". These are NOT refusal
   lines (the gate's parser matches "no VRAM is left"; the park line reads "no VRAM left") - record their GiB
   figures: they say which holder the card really had (section 1's open figure).
4. **If a refusal line still appears**: record the whole engine log around it. A refusal now stands only where
   every customer is exhausted (no spare, no cache room, no idle slot holding a ring on that card) - that state
   (what held what) is the next RCA's input, not a silent retry.

GPU tests owed to the manager, listed (none run here - no GPU, no engine, no nvidia-smi): the build + stamp on
Paul; the gate's long-ctx step on Paul GPU 1 (grow-200k, grow-ctx, restore, pair, refusals); the rc2 sequence
reproduced on Paul's production config (a long conversation kept in a slot + a second one restored and grown to
~180K -> answered, the park line in the log, no ERR); one nvidia-smi look during the ~180K read (the park's
effect on the card's free VRAM).

## 5. Rules checked

- **SPEC MEM-7's give-way order**: an IDLE conversation's VRAM gives way before any request is refused - the
  cache gives first (its deep give, floor 0), the idle conversation parks LAST, the fit retries after every park;
  the refusal stands only where every customer is exhausted. Implemented and pinned (the mirror's order, the
  source pins).
- **D-002's recency split**: the idle conversation used longest ago (`sl.t0`) parks first; the slot asking keeps
  its place. Implemented and pinned.
- **CTX-1**: a conversation within --max-context is never refused - while any customer can give, the request is
  answered (the fake: B answered where rc2 refused); where every customer is exhausted the refusal stands, as
  today (the plan's "only a device fault ends the request" governs the park loop: a fault ends the request through
  the sticky check, a quiet "nothing left to give" does not).
- **The 12-07 rule / RULE-context-wins-over-caches**: unchanged - the cache gives to its working minimum before
  the conversation's VRAM gives; the routine gives keep their quiet gate and `give_floor`.
- **No GPU**: no CUDA/HIP test binaries, no engine run, no nvidia-smi; the build check is `g++ -fsyntax-only`
  over the real CUDA headers (CPU-only); the GPU tests are listed in section 4 for the manager.
- **The process**: worktree only (relative paths; the sanctioned venv python was not needed); scratch under
  `scratch/paul-kv-180k-2/` (the syntax outputs; scratch stays out of the commits); no sub-agents; no questions
  asked; only the test module the plan names, run once; named-path commits after each numbered step (items 1+2
  together in `7962803d6a` - the analysis lives in that commit's message and in section 1 here; item 3 in
  `e542c2d0a3`; item 4 is the manager's, in this report); no `git add -A`, no stash, no attribution lines; the
  report force-added past the shared exclude's line naming it (line 1467, the house way); the PLAN and ref/ stay
  untracked.
- **serve/qfn_engine.py**: untouched - and the regenerate instruction's files (`engines/qfn/serve/server.py`,
  `tools/saguaro/extract_qfn_engine.py`) do not exist in this branch (`3b064de7d9` made the driver the source);
  the fix needed no driver change (BIDLE is already the driver's).

## Open questions

1. **The busy guards' 2 - not now**: while a read or a window is in flight (`conc_serving` / `in_prompt_read` /
   `adm_active` / `share_live` / `cy_held_n` / `pipe_inflight`), `vram_reclaim` does not park and the request is
   refused as today. Paul's shape had nothing in flight at 04:18:57 (slot 0 idle since 04:18:55.985). If the gate
   ever shows a refusal beside a decoding conversation, this guard is the first place to look - parking beside a
   live window is the trade this keeps out.
2. **The slot-admission path** (`slot_admit_fit`'s refusal, `generate.cpp:18501-18513`: "no VRAM is left for N
   cells of context in slot B (the card's expert cache gave all it can)") still ends a slot's admission after the
   cache give - its reclamation loop is RAM-only (`ram_reclaim`, `generate.cpp:18487-18491`). Paul's failure was
   the solo pre-read fit, which is what this fix reaches; if the gate shows the same shape at an admission,
   `vram_reclaim` is the same park to ask there.
3. **The mirror's figures** (96 MiB of spare + fresh, the cache at 0) are shaped from the log's shape, not
   measured on the card; section 4's park line carries the real GiB figures - they settle which of section 1's
   two explanations (the cache at its floor vs the give not covering) held on Paul's card.
4. **The SPEC ids** (MEM-7, D-002, CTX-1) are Ken's binding rules as the plan names them; the SPEC document
   itself (`plans/arch-next/SPEC-saguaro.md`) is not in this branch (the previous review verified the same). The
   rules are implemented as the plan states them and pinned as such; a merge with a branch carrying the SPEC file
   should reconcile the wording.
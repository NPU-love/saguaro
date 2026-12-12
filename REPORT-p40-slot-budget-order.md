# REPORT-p40-slot-budget-order - the one-slot P40 start leaves 2 MiB for the window (1.3.7-rc1 gate FAIL on Paul)

Task: PLAN-p40-slot-budget-order.md.  Base: saguaro/q1-rel-137 (v1.3.7-rc1, da6bf91c61), branch
saguaro/q1-p40-slot-budget-order.  Four commits, one per plan step, plus this report:

- c5523e46dd  step 1 - decide SLOTS_GIVE before ELASTIC_IDLE shrinks the slot budget at load
- 7981ebb182  step 2 - the cache's growth branches keep the same reserve the auto sizing keeps
- 2fa7c33d7f  step 3 - a start-time check: the room the verify windows need comes back at load
- fa163fa0f4  step 4 - the ordering's off-card test in the existing elastic test (slot_idle_test)

3 files, +260/-11: the new pure header engines/qfn/include/strata/program/slot_budget_order.hpp,
engines/qfn/src/program/generate.cpp, engines/qfn/src/program/slot_idle_test.cpp.  No GPU touched,
no engine run, no nvidia-smi; off-card build and the one named test module only (below).

## The failure (the plan's log, in order)

    SAGUARO_ELASTIC_IDLE: CUDA0's slot budget is 124 MiB at load instead of 1024 MiB; the expert cache holds the rest
    expert cache auto: 19.72 GiB free, 1024 MiB reserved ... -> 8681 slots
    expert cache 9581 slots, 18.61 GiB
    718 MiB of VRAM free with everything loaded
    SAGUARO_ELASTIC_SLOTS_GIVE is off: an expert cache is not in VMM
    WARNING: SAGUARO_ELASTIC_IDLE needs SAGUARO_ELASTIC_SLOTS_GIVE: CUDA0's slot budget made up to 840 of 1024 MiB

and then every request 400s with "slot 0 ends at position 0: no VRAM for its window on stage 1
(verify: batch instantiate: out of memory (CUDA0, 2 MiB free))".

## Root cause (traced in generate.cpp, all line numbers at da6bf91c61)

The chain, in execution order (everything past line 3276 is one `int main`, so line order is run
order):

1. The slot carve (~6950-7050) makes CUDA0's elastic slot budget.  With SAGUARO_ELASTIC_IDLE on
   (7009-7017) the budget made at load is only each slot's first cell plus SAGUARO_ELASTIC_IDLE_SPARE_MIB
   (default 64): 124 MiB instead of the 1024 MiB `full`.  The comment's promise - "the expert cache holds
   the rest until the slots need it" - is kept only by the give path (SAGUARO_ELASTIC_SLOTS_GIVE), which
   hands the cache's chunks to the budget as the slots grow.
2. The expert cache is sized after the carve (auto sizing's reserve at 8444; the growth branches at 8581
   and 8610), around the budget that exists: 19.72 GiB free, 1024 MiB reserved -> 8681 slots, grown by
   the profile-ordered sized-slots branch (keep_free at 8610, the profile loop below it) to 9581 slots /
   18.61 GiB - the per-layer blobs of a native pack are smaller than max_blob, so the same byte budget
   holds more slots than the uniform auto size counted.
3. The give decision (16660-16712) then refuses: "an expert cache is not in VMM" (16680 - the reason
   printed for BOTH `vmm_range() == nullptr` and `segmented()`).  With the give off, every runtime
    give-back mechanism is inert: the relief hook (23710-23724) walks the `gv` vector, which is only
    populated when the give is on, so `vram_relief` returns 0; `vram_floor` (17325) returns immediately;
    the give-way needs `gv`.  Only `qsa_slot_budget_release` and `ExpertCache::shrink` work without
    give - and neither is called by the load path.  `Verifier::instantiate_evicting` (verify.hpp:546;
    the batch-instantiate call whose error Paul's log shows is verify.cpp:4396) fails on the 2 MiB left.
4. The top-up (16744-16755) then makes the budget up out of whatever VRAM is left: asked 900 MiB,
   `qsa_slot_budget_add` created ~716 (cuMemCreate failed when the card ran out) -> "840 of 1024 MiB".
   The 718 MiB "free with everything loaded" went to 2 MiB, and the first request's window graph
   instantiate OOM'd.

The ordering hole: the shrink (1) happens at load, the give decision that would justify it (3) is made
later and can refuse, and the top-up (4) pays for the refusal out of the windows' room.  1.3.6 ran this
one-slot config on the old solo session; solo-loop-removal (merged in int-137a) made serve pass
`--batch 1` through slot 0, so the path is new on non-VMM hosts.

Why the give refused on Paul's card is not fully decidable off-card (his beta config is out of bounds),
and the fix is written to be correct either way: the reason string covers both a segmented
--vram-elastic cache (the likely one - saguaro.py's write_config_qfn writes `"vram_elastic": true` for
single-NVIDIA-GPU vision configs, on a rationale made stale by solo-loop-removal) and a cache that could
not open in VMM.  Step 1's mirror refuses the shrink for both shapes; step 3 covers any other shape that
still ends short.

## Step 1 (c5523e46dd): the load decides the give before it shrinks

New pure header `engines/qfn/include/strata/program/slot_budget_order.hpp` (namespace
strata::program::slot_budget_order): `GiveOrder` - the give decision's conditions the load knows before
the budget is carved - and `give_runs(o, why)`, which answers with the give decision's own words.  The
two conditions decided after the carve are not mirrored: the expert source is always in place by the
give decision's time in a run that reaches it (the load exits without one), and the residency table's
device copy is mirrored by the table's own conditions - hit_fn's (no --no-pool, a cache to populate:
`cache_empty`) and `graph_hits`'s (10015-10016: a non-empty profile, no --no-capture, --no-token-graph,
or oracle dumps: `profile_empty`, `dump_layers`, `dump_halves`, `no_capture`, `no_token_graph`,
`no_pool`).  `cache_segmented` mirrors the --vram-elastic downgrade the cache's open applies (8747-8763:
serve, one GPU, no helper caches, a segment of at least 64 MiB, NVIDIA), `vmm_every_card` the VMM of
every card a cache opens on (the primary's - xcache opens on the engine's own thread, 4613 - and the
stages', each under its own OnDevice).

generate.cpp, before the carve loop (now 6953-6987): the order is filled from the load's own state when
SAGUARO_ELASTIC_IDLE is on, and `give_runs` answered once.  The shrink (now 7044-7067) stands exactly as
it was when the give will run; when it will not, the budget stays whole and one line says why, in the
give decision's words:

    saguaro generate: SAGUARO_ELASTIC_IDLE is not taken at load on CUDA0: an expert cache is not in VMM;
    the slot budget stays at 1024 MiB and the expert cache is sized around it (without a give path to
    fill it back, making the budget up later would eat the VRAM the verify windows need)

The top-up (now 16798-16813) skips its WARNING when the budget is already whole (`if (bt >= full)
continue;`, 16808) - with the load keeping the budget whole there is nothing to make up, and no WARNING
claiming the top-up ate the windows' room.  A top-up that is still real (the load's budget came up short
- VRAM exhausted at the carve, or the mirror said give-runs and the runtime gave a different answer) runs
exactly as before, and step 3 watches it.

The no-op argument for the bar (mangonel/mortar, VMM hosts, SLOTS_GIVE on): the mirrored conditions are
a subset of the give decision's, all predictable at load, and each holds there today - the give is on
(which itself proves the caches opened in VMM on every card, a residency table exists, and no refusing
flag is set).  So `give_runs` answers true and the shrink stands byte for byte as it was.  Where the
mirror is uncertain it predicts "give off" (the conservative side): a full budget is the safe shape, the
top-up remains the backstop, and step 3 covers what is still short.

## Step 2 (7981ebb182): the growth branches keep the auto sizing's reserve

What grew the cache 8681 -> 9581: the profile-ordered sized-slots branch (native pack, auto size, a
profile - its keep_free now at 8665).  It kept only `vram_reserve + pipe_first` as free room (old 8610,
base numbering):

    const size_t keep_free = ((size_t) o.vram_reserve_mib << 20) + (size_t) pipe_first;

while the auto sizing it grows from keeps (8490, quoted):

    const int64_t reserve = (((int64_t) o.vram_reserve_mib + prefill_mib) << 20) + mtp_bind + pipe_first;

The difference - the prompt path's own buffers (`prefill_mib`, 0 when the path borrows cache slots), the
MTP drafter's heads and logits (`mtp_bind`, allocated at bind time, after the cache), and the pipeline's
first window - is room allocated after the cache that the growth took.  Both growth branches (the
profile-ordered one, 8660-8665, and its `--expert-cache-per-layer` sibling, 8627-8630) now keep the same
reserve, in the auto sizing's own terms.

No-op scope, stated plainly: bit-identical where the extra components are zero (no MTP drafter, no
pipeline windows, the prompt path borrowing slots - the common config, and Paul's unless his beta carries
a draft head); where they are not, the grown cache respects the reserve the auto size was computed with,
which is the step's whole point.  The multi-GPU explicit-size branch (8603, `--expert-cache N` on a
layer split) is a shrink path, not a growth path, and is left as it was.

## Step 3 (2fa7c33d7f): the start-time check

After the top-up (now 16814-16886), per card, gated `eslots_on && !give_on` - a strict no-op where the
give runs (the relief hook and the free-to-driver trim cover a running server there) and where every card
has its room: if free VRAM is under the bar the "VRAM free with everything loaded" lines already use
(256 MiB on CUDA0 at 15474; 512 on a later card at 15512, whose window graphs are captured on first use
and need room too), the room comes back while nothing runs - the serve loop is ~7000 lines below, and
nothing reads the server's stdin before it, so no request can have been served:

1. CUDA0's cache, when it is --vram-elastic's segmented one: `shrink` to keep give_floor's 128 slots
   mapped (16710, the floor the give path keeps; the VRAM command's own floor is that 128 plus the prompt
   path's smallest loan, 16162-16164), then the residency table follows down entry by entry
   (`host_res[i] >= live` -> kNotResident) and re-uploads - exactly the VRAM command's walk
   (16174-16184); an evicted expert answers from the source as any miss would (the state
   --resident-budget-gib's file tier is in from the start).  A shrink that fails says so in one line.
2. The slot budget's free chunks, up to what the card is short: `qsa_slot_budget_release` - the budget's
   free chunks are unmapped by definition (a slot's mapped chunks left the free list at map time,
   layer.cpp:1734/1891), so releasing them never unmaps a slot's state; the free-to-driver's own
   post-release `device_sync` (17443, P124e round 9) follows, so the driver's free pool sees the
   reclaimed memory.

One line per card names what came back and the free figure now; a WARNING says the first request's
window may still not instantiate when the card stays under its bar and nothing here could give room (a
cache that is not segmented, a budget that holds none free) - said, never changed, as the house rule for
a card this full is.

What the check trades, stated plainly: releasing the budget's free chunks caps how far the slots can grow
later (with the give off there is no fill-back); that is the intended trade - the window instantiates now
or the first request fails on it - and the WARNING names the cure (close other programs, lower
--max-context, raise --vram-reserve-mib).  The bars are the engine's own stated window-room figures; the
exact instantiate size of a window graph is not measurable off-card, and with step 1 in place Paul's card
(~718 MiB free, above any bar) never reaches the check.

## Step 4 (fa163fa0f4): the ordering's off-card test

`slot_idle_test` (the existing elastic test, the plan's named module) extended with the ordering's cases,
the arch/VMM decision mocked as the conditions the load knows: the VMM hosts' order (give runs, empty
reason) keeps the shrink exactly as it was - the bar's no-op; Paul's P40 order (a segmented cache, a card
without VMM) refuses with "an expert cache is not in VMM" - the budget stays whole; every residency-table
condition refuses with "there is no residency table"; --adapt-async and --prefill-head-alias name
themselves; the first refusal wins in the give decision's order; the success path clears a stale reason.

## Verification (off-card only)

- CPU-only configure of engines/qfn (cmake -G Ninja -DCMAKE_BUILD_TYPE=Release
  -DSAGUARO_BUILD_TESTS=ON -DSAGUARO_NATIVE_EXPERTS=OFF, build under scratch/build-qfn): clean.
- `CUDA_VISIBLE_DEVICES= ctest --test-dir scratch/build-qfn -R '^slot_idle_test$' --output-on-failure`:
  1/1 passed (the plan's named module, run once, one at a time).  The test also compiles and passes
  standalone under -std=c++20 -Wall -Wextra -Werror.
- generate.cpp cannot be compiled here: no nvcc, and it pulls ggml through its includes (the int-137b
  review recorded the same).  The CUDA/HIP build must compile it - the manager's list below.  The edits
  were made against the code as read (every symbol, signature and scope checked in place:
  qsa_slot_budget_chunks/release, vmm_granularity, device_sync, OnDevice's negative-device no-op,
  ExpertCache's segmented/shrink/bytes_of/mapped_bytes/full_slots/slots, kNotResident, res_upload,
  host_res, give_floor, eslot_dev, eslots_on), and the new header is pure (no CUDA, no engine state).

## The manager's list (GPU, left untouched here)

1. The engine build (CUDA, sm_61 for the P40; HIP for mortar) must compile generate.cpp after steps
   1-3 and the new header.
2. The bar's gate: Paul's P40 with the beta config - tools/release_gate.py's served smoke against this
   build on port 8091+ (or tools/qwen4/served_smoke.py directly), 5/5, reporting the "VRAM free with
   everything loaded" and slot budget lines.  Expected on the fixed build: "SAGUARO_ELASTIC_IDLE is not
   taken at load on CUDA0: an expert cache is not in VMM; the slot budget stays at 1024 MiB ..." (if the
   segmented-cache reading holds), no top-up WARNING, "VRAM free with everything loaded" back at ~700+
   MiB, and the first request's window instantiating.
3. mangonel/mortar: the no-op argument above; a serve smoke on either confirms it (the shrink line and
   the give line unchanged, KMEM/HMEM unchanged).
4. Optional, for step 3's paths (none reachable on Paul's fixed shape): a card started with the give off
   and the cache segmented, driven under its bar, to see the give-back line and the WARNING; a run with
   an MTP drafter and/or --pipeline-windows to see step 2's reserve bite.

## Findings and follow-ups (not fixed here, named for the manager)

1. saguaro.py's write_config_qfn (11050; the flag's logic at 11155-11180, the config write at 11209)
   writes `"vram_elastic": true` for
   single-NVIDIA-GPU vision configs with the rationale "A one-card config has no batch slots at parallel
   1, so it rides the VRAM-command path" - stale since solo-loop-removal made serve pass `--batch 1`
   through slot 0 (the plan's own note).  It is the likely reason Paul's cache is segmented (the give
   refusing it), and it costs the config the give path's runtime relief.  With steps 1-3 the config works
   without it; whether the flag should still be written for one-card serve configs is a setup question
   for the manager (serve/qfn_engine.py and saguaro.py's config writer are out of this task's bounds).
2. The give decision's reason "an expert cache is not in VMM" (generate.cpp:16735) is printed for both
   `vmm_range() == nullptr` and `segmented()` - two different shapes, one string.  Splitting the message
   would have made Paul's log decidable; left as it was (the string is the protocol's, and step 1's mirror
   refuses both shapes the same way).
3. The multi-GPU explicit-size branch (8603) keeps `((vram_reserve + prefill_mib) << 20) + pipe_first`
   - no `mtp_bind`, unlike the auto sizing.  A shrink path, not a growth path, and outside the plan's
   step 2 ("whatever grows the cache"); named here so the next reader does not mistake it for an oversight.
4. Step 3's bars (256/512 MiB) are the "everything loaded" lines' bars, not a measured window-graph
   instantiate size - the latter is not measurable off-card.  If the gate smoke on a tighter card shows
   the check firing with room to spare (or not firing when a window still fails), the bars are the knob.
5. Step 3's CUDA0 free reading is the engine's own card's (the primary's), as the "everything loaded"
   line's is; the budget operations are on the budget's device (eslot_dev(0) = 0).  With
   SAGUARO_PRIMARY_DEVICE != 0 the two differ - exotic, untested here, and the check stays a safety net.

## Constraints kept

No GPU use at all (no CUDA/HIP binary run, no engine run, no nvidia-smi); the worktree only, relative
paths, temp files under scratch/ (scratch/build-qfn, the two standalone check binaries); no cd, no git
stash, no pkill/pgrep -f, no `git add -A` (every commit names its files); a commit per plan step, no
attribution trailers; the plan's named test module run once, one at a time; serve/qfn_engine.py untouched;
no questions asked, no sub-agents.  This report is force-added past the shared info/exclude's REPORT-*.md
(line 28, and this task's own name on line 1131), the house way; the plan file itself stays untracked as
placed.
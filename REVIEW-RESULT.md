# REVIEW-RESULT-p40-slot-budget-order

MERGE-WITH-NITS

Reviewed `git diff da6bf91c61f223b2dbed0a294cc7be15df6c6fbf..HEAD` (5 commits: c5523e46dd step 1,
7981ebb182 step 2, 2fa7c33d7f step 3, fa163fa0f4 step 4, ca95c3034b the report; 4 files, +491/-11)
read-only against PLAN-p40-slot-budget-order.md and REPORT-p40-slot-budget-order.md. No correctness
bug found; the fix does what the plan asks and the report's claims check out at the lines quoted.

## What was checked, and how

**Step 1 - the ordering (the fix proper).** The mirror (generate.cpp:6961-6987, header
slot_budget_order.hpp) was checked condition by condition against the real give decision
(generate.cpp:16716-16740):

- `elastic_idle_env()` itself requires `elastic_give_env() && elastic_slots_mode() == 2`
  (generate.cpp:318-325), so whenever the mirror's block runs, give_env is on and mode is 2 - the
  cache then opens in VMM on a VMM card (`set_vmm(true)` at 7131, `g_cache_vmm && vmm_available()`
  at expert_cache.cpp:530), which is exactly the mirror's `vmm_every_card` (6972-6973) prediction.
  A VMM-open failure exits at open (expert_cache.cpp:533-539), never falls back silently.
- The residency-table conditions mirror the table's own build predicate exactly: `hit_fn == nullptr`
  is `no_pool || expert_cache <= 0` (9516-9517), the table builds only under `graph_hits &&
  !no_capture && !no_token_graph && !layer_dump && !half_dump` (10015-10016), `graph_hits` adds
  `hit_fn && !profile.empty() && !no_pool` (10015), the dumps are non-null iff `o.dump_layers` /
  `o.dump_halves` are non-empty and a failed fopen exits (5198-5206, 9701-9710), and `profile` is
  final by 6968 (its last writes are the swaps at 5714/6479). The real decision's own check
  (`d_res == nullptr || host_res.empty()`, 16731) is that predicate re-read.
- The two conditions the mirror drops are safe to drop: `srcp` is set on both branches of the expert
  source load (7984, 8140; every failure in that region exits - 7824/7860/7883/8100), and
  `eslots_on` is implied by the shrink's own precondition (the budget is carved only when
  `slot_cells >= 0`, 7043-7044, which is `eslots_on`'s predicate, 16641-16644).
- `--adapt-async`: `ajob` is created only with `o.adapt_async` on (14977-14982) and
  `adapt_async_off` only moves the flag 1 -> 0 (10789-10791, 11086) - the mirror refuses where the
  real decision may not, the safe direction (budget whole).
- The `segmented` mirror (6968-6971) matches the cache-open downgrade (8749-8763) on every term:
  serve, not multi_gpu, no helper caches (`remote_caches` covers the whole 3-array at 4087-4088,
  the downgrade's any_of at 8752-8753), segment >= 64, NVIDIA (the mirror's `SAGUARO_USE_HIP`
  guard, 6969-6971, matches the downgrade's). Metal and the gfx906 compat build cannot reach the
  block at all (mode 1 there -> `elastic_idle_env()` false) or land on the conservative side.
- The shrink itself (7046-7067) is byte-identical to the base inside the `give_order_ok` arm, and
  the new refusal line prints the give decision's own words. The top-up skip (`if (bt >= full)
  continue;`, 16808) fires only when the budget is already whole; a genuinely short budget still
  takes the old top-up and WARNING path unchanged (16809-16813).

**Step 2 - the growth branches.** Both `keep_free` rewrites (8628-8630 per-layer, 8664-8665
profile-ordered) use the auto sizing's reserve expression verbatim (`((vram_reserve + prefill_mib)
<< 20) + mtp_bind + pipe_first`, auto at 8502 now / 8444 at base); `prefill_mib`, `mtp_bind`,
`pipe_first` are all in scope (hoisted at 8369-8380, before every branch). Bit-identical where the
three added components are zero - the common config and Paul's (borrowing prefill, no MTP, no
pipeline windows). The multi-GPU explicit-size branch (8596-8613, no `mtp_bind`) is untouched, as
the report's follow-up 3 discloses.

**Step 3 - the start-time check (16814-16890).** Every symbol and semantic checked in place:
`ExpertCache::segmented/slots/full_slots/mapped_bytes/shrink/bytes_of` (expert_cache.hpp:123-167),
the eviction walk is the VRAM command's own (`host_res[i] >= live` -> `kNotResident` + `res_upload`,
16845-16848 vs 16178-16186; `give_floor` 128 at 16710 vs the command's floor at 16166-16168 - at
load no loan is out, so the two agree), `kNotResident = -1` (expert_cache.hpp:39),
`qsa_slot_budget_chunks/release` (layer.cpp:1786/1740 - free chunks are unmapped by definition:
`qsa_slot_budget_take` pops them off the free list at map time, 1727-1737; `release` frees the
physical handles outside the lock), the post-release `device_sync` (16862, the free-to-driver's own
wait), `OnDevice(-1)` a no-op (on_device.hpp:12-16), the 256/512 MiB bars the "VRAM free with
everything loaded" lines use (15474/15512), `res_upload` in scope (14543; no block closes between
it and 16823 - verified by brace scan), and nothing can be running: the serve loop is far below and
`ajob` cannot exist yet (its creation needs non-empty usage, 14977). Output is stderr-only.

**Feature OFF / the bar's no-op.** With SLOTS_GIVE on and the give decision running, the mirror
answers true on every condition the real decision checks that is predictable at load (above), the
shrink stands byte for byte, the top-up skip cannot fire (the budget came up short, not whole), and
step 3's gate `!give_on` (16823) excludes it - the VMM hosts' no-op. With step 2's components zero
the sizing is bit-identical. Above the bars step 3 is inert. See LOW-2 for the one shape where the
change is not env-gated.

**Locks, threads, stdout.** No nested acquire of a non-reentrant lock: `g_slot_mu` is taken only
inside the layer.cpp helpers (chunks/release), never held across `shrink`/`res_upload`/`device_sync`;
`xcache.shrink` takes no lock the caller holds. All of it is the load thread, before the serve loop,
before any request. No new stdout line anywhere in the diff - the stdout protocol (INFO/KMEM/HMEM)
is untouched, so no interleaving risk.

**Generated file.** serve/qfn_engine.py is not in the diff; the change lives entirely in
engines/qfn (C++ source). The rule is moot.

**Tests really exercise the change.** The plan's named module (the existing elastic test,
slot_idle_test) was re-run here: `ninja -C scratch/build-qfn slot_idle_test` (no work to do - build
current with HEAD), `CUDA_VISIBLE_DEVICES= ctest --test-dir scratch/build-qfn -R '^slot_idle_test$'
--output-on-failure` -> 1/1 passed. Independently recompiled standalone
(`g++ -std=c++20 -Wall -Wextra -Werror -I engines/qfn/include`, scratch/review_slot_idle_test) ->
compiles clean, passes. The test covers the pure header's contract for real: the VMM hosts' order
(give runs, stale reason cleared), Paul's segmented-cache order, the no-VMM order, both flag
refusals, every residency-table condition, first-refusal-wins ordering, and the defaults. The
generate.cpp wiring (building GiveOrder from the load's state) is not exercisable off-card - it is
on the manager's list, as the report says.

**Commit hygiene.** One commit per plan step plus the report; each names its files (no `git add -A`
residue); no Co-Authored-By / Claude-Session / Assisted-by trailers; the report force-added past the
shared info/exclude's REPORT-*.md (line 28) the house way; PLAN/REVIEW-BRIEF/scratch ignored as
placed (`git status --porcelain --ignored` clean but for those).

**Report accuracy.** The root-cause quotes were spot-checked against the base: 8444 (auto reserve),
8581/8610 (the two growth branches), 16680 (the refusal string for both cache shapes), 16744
(top-up), 23710-23724 (the relief hook walks `gv` - empty without give), 17325 (`vram_floor`'s
loop), verify.hpp:546 (`instantiate_evicting`), verify.cpp:4396 (the batch-instantiate call) - all
correct. The "now" line numbers for the new code check out within a line or two.

**Paths and secrets.** No path outside the repo and no secret in the diff. The report's
`/tmp/qwen4-served-1zwk55w9/server.log` mention quotes the plan's own log line, not a path the code
touches.

## Findings

**LOW-1 (edge, pre-existing, not a regression) - the mirror misses an auto-sized cache that resolves
to zero.** `give_order.cache_empty = o.expert_cache == 0` (generate.cpp:6985) catches only an
explicit `--expert-cache 0`. At mirror time an auto cache is still -1; the auto sizing (8381+) can
resolve it to 0 on a card with no room for one slot, and that path speaks and continues
(8574-8594) rather than exiting. There the mirror can answer "give runs" (profile non-empty, no
flags, VMM card) while the real give decision refuses - the cache never opens, so
`vmm_range() == nullptr` (16738-16740) - and the shrink happens without give-back: the pre-fix
failure mode survives on that shape (give env + idle + profile on, card too full for one cache
slot). Paul's config is unaffected (auto -> 8681 slots). The conservative mirror would treat
`o.expert_cache <= 0` at mirror time as unknown (refuse); not worth a FIX-FIRST for a shape that
was already broken at base and is outside the plan's scope.

**LOW-2 (observation, per plan, disclosed) - step 3 is not gated on this fix's env.** The gate
(16823) is `eslots_on && !give_on` - no `elastic_idle_env()` and no other env of this fix. Every
host with carved elastic slots and give off (the default shape) runs the check, and on a card under
the 256/512 MiB bar it now acts at load (cache shrink when segmented, budget-chunk release, new
stderr lines) where base only printed the existing LOW line - including under `--repeatable`, where
`elastic_give_env()` is forced false (301-302) so give is always off. Plan step 3 asks for exactly
this general start-time check and the report states the gate plainly, so this is an awareness item
for the manager's card list, not a code defect: "behaviour with the feature OFF unchanged" holds
for every card above its bar and everywhere the give runs, and changes by design below a bar.

**NIT-1 (report) - one line citation is off.** REPORT-p40-slot-budget-order.md:111 quotes the auto
sizing's reserve as base 8490; the line is 8444 (the root-cause section's own citation at :38 is
correct). The quoted expression itself is right.

**NIT-2 - engines/qfn/include/strata/program/slot_budget_order.hpp has no trailing newline** (44
lines, the last unterminated).

**INFO (below finding level).** (a) Step 3's eviction does not record into `vram_evicted`
(16845-16848 vs the VRAM command's 16180-16186), so a later `VRAM` grow command will not refill
those entries - they answer from the source as any miss does, same bytes, slightly less cache.
(b) The give decision's one reason string for both cache shapes (16739) is the report's follow-up
2. (c) Step 3's CUDA0 free reading is the engine's own card's under `OnDevice(-1)`; with
`SAGUARO_PRIMARY_DEVICE != 0` the budget device and the reading differ - the report's follow-up 5
names exactly this.

## The manager's GPU list

The report's list (REPORT-p40-slot-budget-order.md:183-218) stands as written and complete: the
CUDA/HIP engine build must compile generate.cpp and the new header (no nvcc off-card - the review
could not either), Paul's P40 gate smoke with the expected log lines, mangonel/mortar's no-op
confirmation, and the optional step 2/3 exercises. This review adds nothing to it.

REVIEW-RESULT.md is the only file written and committed (force-added past the shared
info/exclude that names it at line 42, the house way); nothing else edited or committed; no GPU
touched (no CUDA/HIP binary, no engine run, no nvidia-smi); no sub-agents; no questions asked;
relative paths only, no cd, no git stash, no `git add -A`; scratch files under scratch/
(scratch/diff-*.txt, scratch/gen_base_check.cpp, scratch/review_slot_idle_test).
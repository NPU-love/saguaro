# REPORT-df2-ring-commit

The 1.3.8 audit of the DFlash2 batch commit's ring-write launch count, per `PLAN-df2-ring-commit.md` (the Basalt #2361 idea, `REPORT-up-basalt-1212.md` §2 row 2). REPORT ONLY - audit, no code, no builds, no GPU work of any kind.

## Verdict

**Already one launch per layer - the plan's report-and-stop branch fires; nothing was written.** The DFlash2 drafter's ring write is a single `df2_kv_ring` launch per layer per commit, and that one launch writes every committed row of the commit (up to `kRows` = 8) - each row's ring slot comes from the `pos[]` array, so rows scatter to arbitrary ring slots in one launch. That IS the segment-layout trick Basalt #2361's fix introduced; our shape is already the post-fix shape. There is no per-slot (per-row) ring-write launch anywhere in the tree, and no multi-slot DFlash2 batch mode in which one could live: DFlash2 is refused for `--batch`, `--serve`, layer splits and multi-GPU at the load gate, and the tree's batch slots run the MTP chain, which has no drafter KV ring. No `SAGUARO_DF2_RING_ONE` version was written (the name appears nowhere in the tree - grep-verified - and never did), and no new test: the plan's off-card ring-content comparison is conditional on writing the one-launch version, which this branch's own words rule out.

## Scope and method

- **The plan's source**: `REPORT-up-basalt-1212.md` is not in this worktree's tree - the branch that added it (`saguaro/q1-up-basalt-1212`, commit `45ae3c0bda`) is not an ancestor of HEAD - so its content was read from git history: `git show 45ae3c0bda:REPORT-up-basalt-1212.md`. Its §2 row 2 is the item the plan names: "#2361 ... their `commit_window` wrote every slot's kept rows with one `attn_qk_prepare` launch per slot per drafter layer (40 launches with 8 slots x 5 layers); the fix lays the window's rows out as segments in row order - one ring-write launch per layer", with our state "whether our batch commit does per-slot launches was not opened here. AUDIT ...: count the ring-write launches per commit window".
- **The audit**: count the ring-write launches per layer per batch commit in `engines/qfn`'s DFlash2 path (`src/core/dflash2.cpp` + `src/kernels/cuda/dflash2.cu`), then take the plan's branch: per slot -> write the `SAGUARO_DF2_RING_ONE=1` version + off-card test; already one -> report with file:line and stop. The second branch is the one that fired.
- **Base**: branch `saguaro/q1-df2-ring-commit` at `5e3df4a14f` "Saguaro 1.3.6". Every claim below is a file:line opened in this worktree at that base. Nothing was executed: no build, no test, no card - pure source reading, all in-worktree, all CPU-only by construction.

## The ring-write site: one launch per layer, rows batched by pos[]

The drafter's ONLY ring write is one call site:

- `Dflash2Drafter::record_context` (engines/qfn/src/core/dflash2.cpp:491-518) loops the pack's layers (`for (int l = 0; l < L_; ++l)` at :504) and, per layer, calls `df2_kv_ring` once (dflash2.cpp:509) - the per-layer gemm (k+v in one launch, :507) then the ring write, then the per-layer fork event (:511). **L_ launches per `record_context` call: exactly one per layer.** Nothing else in the drafter writes `kring_`/`vring_`: `alloc()` only memsets them at init (dflash2.cpp:353), `reset()` only rewinds `have_ctx_` (strata/core/dflash2.hpp:57), and `df2_attention` only reads them (dflash2.cpp:555).

And one launch covers every row of the commit:

- `df2_kv_ring` (engines/qfn/src/kernels/cuda/dflash2.cu:840-844) is ONE kernel launch: `kv_ring_kernel<<<dim3(rows, heads), HD, 0, stream>>>` (:842) - the grid carries the row count.
- `kv_ring_kernel` (dflash2.cu:546-565): one block per (row, head) - `r = blockIdx.x, h = blockIdx.y` (:548) - and the row's ring slot is `pos[r] % slots` (:561), written at :563-564. Any set of rows lands at any ring slots in that single launch: the pos[] scatter is exactly Basalt #2361's "lay the window's rows out as segments in row order" mechanism, already in place.

## The two commit paths and their counts

Both commit paths go through `record_context`, so both inherit the one-launch-per-layer shape:

1. **The per-round window commit** - the "batch commit" proper: each verify round commits its accepted window rows (`n_new` = 1..8) into the ring and drafts from them. `Dflash2Drafter::draft` (dflash2.cpp:660-707) runs the captured graph `exec_[n_new]` (:691); the graph is captured per row-count in `capture()` (dflash2.cpp:596-630), which records `record_context` ONCE for the whole `n_new`-row batch (:613) - captured ahead in `prepare()` (generate.cpp:29766) or on demand (dflash2.cpp:666-671). The driver calls `df2.draft(ver.tap_dev(), a_ + 1, p, ...)` once per round with the accepted rows' taps (generate.cpp:30158). **Per round: L_ ring-write launches total - one per layer - covering all `n_new` rows.** For a 5-layer pack that is 5 launches, not 8 x 5 = 40.
2. **The prompt context commit**: `Dflash2Drafter::context` (dflash2.cpp:645-658) chunks the prompt's tap rows into `kRows` = 8-row pieces (:648; `kRows` at strata/core/dflash2.hpp:39) and records one `record_context` per chunk (:653, with a per-chunk stream sync at :654). The driver wires it as `prefill.on_taps` (generate.cpp:29375), fired by the prefill gatherer per chunk (engines/qfn/src/prefill/prefill.cpp:6474-6476). **Per chunk of <= 8 rows: L_ launches - one per layer.**

| Commit | Rows covered per commit | Ring-write launches | Per layer |
|---|---|---|---|
| Per-round window commit (`draft()`, one verify round) | `n_new` = 1..8 (all of them) | L_ (5 on the Flash-Next pack) | 1 |
| Prompt context commit (`context()`) | <= 8 per chunk | 1 per chunk | 1 |

The ring itself holds only committed rows - "an accepted window row's taps arrive after the verify window ... a rejected draft leaves nothing to roll back" (strata/core/dflash2.hpp:17-18; DESIGN-qwen4-dflash2.md:126-134) - 2064 slots per layer (window 2048 + slack, dflash2.hpp:41). So the commit is exactly the accepted-window batch analyzed above, and Basalt's 8-slots x 5-layers = 40 shape has no counterpart: our commit is one conversation's window, row-batched in one launch per layer.

## Why the per-slot shape cannot exist in this tree

DFlash2 has no multi-slot mode to launch per slot:

- The load gate refuses it: `multi_gpu || o.batch > 0 || o.serve` -> "it is for one card and the CLI run (not --serve, --batch or a layer split) in this build" (generate.cpp:7181-7184), and the member is commented "CLI spec loop only" (generate.cpp:7144).
- DESIGN-qwen4-dflash2.md:172-184, §8 "Batch slots (not in this phase)": "DFlash2 stays a one-conversation CLI drafter: `--batch`, `--serve` and layer splits keep the existing refusal"; Strata's serve-side batch-slot machinery (`clone_alloc`/`clone_bind` per-slot drafters, the deferred-context ring log, `draft_launch`/`draft_finish`) "is recorded here as the later phase's shape, not ported: this tree's batch slots run the MTP chain (`slot_mtp`)" (the `slot_mtp` vector at generate.cpp:7154).
- The MTP chain has no drafter KV ring of its own - it drafts from the target's window rows. The `kv_ring_restore` hits in mtp.cpp:1686 and conversation_snapshot.cpp:412 are the VERIFIER's QSA attention-pool restore/snapshot - a different subsystem, not the drafter's ring.

## Adjacent shapes checked (out of scope, same or no shape)

- **DMTP** (the Qwen4 hyper-connection drafter, "the round's structure is QFN's Dflash2Drafter", engines/qfn/src/core/dmtp.cpp:2) carries the identical shape: `record_context` (dmtp.cpp:605-622) calls `dm_kv_ring` once per layer (:616); `dm_kv_ring` is one launch, `kv_ring_kernel<<<dim3(rows, kDmKv), HD, ...>>>` (engines/qfn/src/kernels/cuda/dmtp.cu:301-304); `context()` chunks by 8 (dmtp.cpp:736-741). It is refused for `--batch` too (generate.cpp:4287-4288, "for one conversation at a time"), and the serve path reuses the ONE drafter's ring across conversations rather than keeping per-slot rings (generate.cpp:26557-26562; dmtp.cpp:735 "a gap (or a new conversation): the ring starts over here"). No per-slot launch there either.
- **src/ling's `kda_commit_window`** (src/ling/ling_kernels.cuh:168, exercised by tests/ling_kernels_test.cu:120): the Ling model family's KDA linear-attention STATE update - not a KV ring, and the name coincidence with upstream's `commit_window` is the only link. Out of scope (the plan names engines/qfn's dflash2), checked so the report can say the tree's other "commit_window" was looked at and is not this.
- **`df2_copy_rows`** (dflash2.cu:808-812, declared strata/kernels/dflash2.hpp:39): a ring-style row copy with NO callers anywhere in the tree (grep-verified) - a dead API, not a ring-write path.
- **Metal**: the build compiles the engine without DFlash2 (`SAGUARO_HAVE_DFLASH2` is CUDA-or-HIP; DESIGN-qwen4-dflash2.md:194-196); the only Metal "ring" symbols are the QSA `kv_ring_*` stubs (engines/qfn/metal/src/engine/stubs.cpp:236-238).

## Tests

None run, none owed. The plan names no test module, and its off-card test ("compares the ring contents both ways") is conditional on writing the one-launch-per-layer version - which the already-one-launch branch rules out, the plan's words being "If already one launch: report that with file:line and stop". The audit is source reading only; every claim above is a file:line opened at base `5e3df4a14f`. (The tree's one CPU-only DFlash2 test, `df2_pack_gate_test`, pins the pack geometry, not the ring; it is untouched by this audit and was not run.)

## GPU left to the manager

None. Nothing was changed or built, so nothing needs a card: no CUDA/HIP binary was compiled or run, no engine was started, no nvidia-smi was touched. The verdict is source-level and final - there is no port whose on-card A/B this audit would queue.

## Open questions

1. **The deferred batch-slot phase** (DESIGN-qwen4-dflash2.md §8, also its open question 5): if Strata's clone-per-slot shape is ever ported, Basalt #2361's per-slot launch question re-appears THERE (per-slot drafters committing per-slot windows), and this count must be re-run against that code. The ready-made mechanism is already pinned above: `kv_ring_kernel`'s pos[] scatter (dflash2.cu:546-565) is the segment-layout trick - a future one-launch-per-layer commit window needs no new kernel shape, only a launch arrangement.
2. **Upstream #2361** (jesdga95/basalt, open, StefanoMarchesi) stays open against basalt; there is nothing to port here - our shape is already the post-fix one, so the item can be marked ALREADY-HAVE (post-fix) in the next survey's §2 table.
3. **Observation only, not actioned (the plan says stop)**: the prompt-context path synchronizes the stream per 8-row chunk (dflash2.cpp:654, with the mapped-meta staging at :650-652), so prompt-context throughput is chunk-serialized; the per-round path (the graphs) has no such per-chunk sync. If a future 1.3.8 speed item touches the DFlash2 prompt path, that sync is where its ceiling lives - a launch-count question, not a ring-write-shape one.
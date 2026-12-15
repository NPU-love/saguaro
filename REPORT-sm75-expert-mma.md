# REPORT-sm75-expert-mma.md - the INT8 tensor-core expert decode for T4 (sm_75) windows of >= 8 rows: the kernel, the tests, and the card load owed to the manager

Plan: PLAN-sm75-expert-mma.md (base 482bf006e0). Three commits carry the work: ad66bd0895 (the kernel and its wiring,
the plan's step 2), 168e756258 (the tests, step 3) and 53111b519b (the docs and the switch table, step 4); this report
is force-added past the shared info/exclude that names REPORT-*.md, the house way. 10 files, +1083 lines, no deletion
outside the two edited lines of iq_kernels.cu's note call. No GPU, no engine, no card time: every check here is off-card
(CPU tests, two standalone nvcc compiles, the switch-table checks). No sub-agents, no questions asked, relative paths
only, no cd, no git stash, no git add -A; scratch files and command output under scratch/sm75-mma/ (never committed).

## 1. What changed

### engines/qfn/include/strata/kernels/sm75_mma.hpp (new, 163 lines; ad66bd0895)

The arithmetic the kernel and the CPU test share verbatim - one header, no CUDA names escaping the device branches, so
the CPU test includes it directly:

- `code_at(ty, blk, v)` - the weight code of one value, in dequant.hpp's value-to-byte orders (the dequantizer that
  loads the model; the CPU test reproduces its floats EXACTLY, check 1 below).
- `frag_qk45` / `frag_q6` / `frag_q8` - the m8n8k16 fragment words the kernel feeds one lane (the four codes of values
  u0..u0+3 as one .b32), built from dp4a_mmq.hpp's byte-built `ld4`: the Q6_K 210 B and Q8_0 34 B strides are not
  4-byte aligned, so no word here assumes an alignment the blocks do not have.
- `sum4` - a lane's four codes summed (its share of the entry's activation sum; the quad's `__shfl_xor_sync` 1 then 2
  completes it).
- The float steps, explicit `fmaf` everywhere: `step_qk45` / `super_qk45` (Q4_K / Q5_K), `step_q6` / `super_q6`
  (Q6_K), `step_q8` (Q8_0), and `block_bytes` / `superblocked`.

The header comment's EXACTNESS section is the plan's step 3's "say exactly which roundings differ", per type, against
the canonical row dot (the lane-strided call loop over `Fmt<TY>::dot` plus `warp_sum` that every staged kernel
reproduces bit for bit): the integer side is exact and order-free everywhere (the 32-value / 16-value sums and their
products with the scales fit int32 with room, and every `(float)` conversion below is then exact - the bounds the CPU
test asserts), and the FLOAT side regroups:

- Q4_K / Q5_K - canonical: per 16-value call, per 8-value half, `sumf_d += d8 * (dot8 * sc)` and `sumf_m += d8 *
  (dot8' * mn)`, the call returns `dm.x * sumf_d - dm.y * sumf_m`, lanes sum their calls, then the butterfly. Here:
  per 32-value chunk `acc_d = fmaf(d8, (float)(i32 * sc), acc_d)` and `acc_m = fmaf(d8, (float)(sa * mn), acc_m)` -
  ONE rounding per chunk term instead of two per 8-value half - and the block's d / dmin fold once per 256-value
  super-block. The summation tree differs (per-lane chunk order + super-block folds vs lane-strided calls +
  butterfly); the scale folding granularity differs.
- Q6_K - canonical: per 8-value call `sumf += d8 * (dot4 * sc)` over the -32-shifted codes, the call returns
  `d * sumf`. Here: per 16-value group `t = (i16 - 32 * sa) * sc` (exact int - the -32 fold rides the integer
  exactly, as dp4a_mmq.hpp's sub_q6 does), `acc = fmaf(d8, (float) t, acc)`, the block's d folds per super-block.
- Q8_0 - canonical: per 8-value call `(d_w * d_a) * (float) sumi`. Here: per 32-value block `P = d_w * d_a` (the same
  rounded product), `row_sum = fmaf(P, (float) i32, row_sum)`.

So: same exact integers, regrouped float scale/accumulation - the class SAGUARO_MMQ_DP4A (docs/SETTINGS.md) and issue
#16's kernel set: OPT-IN, judged with tools/qfn/kl.py, never a bitwise claim. What IS pinned: the expressions and
their order, shared verbatim by the kernel and the CPU test.

### engines/qfn/src/kernels/cuda/iq_kernels.cu (+365 lines; ad66bd0895, the note fix in 168e756258)

- The host switches: `SAGUARO_SM75_EXPERT_MMA` (off by default; `native_expert_set_sm75_mma` overrides for the bench
  and the parity harness), `SAGUARO_SM75_EXPERT_MMA_MIN` (default 8, clamped >= 1), the type set {Q4_K 12, Q5_K 13,
  Q6_K 14, Q8_0 8}, and the device check (compute capability 7.5+; SAGUARO_EMULATE_CC counts, as the sm75 series'
  checks do; HIP never takes the branch).
- `sm75_mma_fits(L, s)` - the gate: the compiled geometry (n_embd kGeoN, n_ff kGeoFF), the four types, whole
  256-value super-blocks for the K-quant downs (Flash-Next's 640-wide FF cannot hold them - such a layout never
  exists there for the K-quants), no NVFP4 tail and no APR Hadamard (their hq / rotated inputs are not this path's
  q8_1 reads), the card, and the old-kernels switch off. The first fire prints ONE stderr line - the card, the rows
  threshold, the types, the geometry, the graph-capture state (the plan's step 4's "a startup/first-use log line
  saying when it is ACTIVE"; expdec_note's pattern). 168e756258 fixed one thing here: the line prints only for a real
  stream, so the harness's `takes()` query (s == nullptr) cannot eat the one-shot - the card test's proof is the
  launch's, not the query's.
- `mma8_s8` - the `mma.sync.aligned.m8n8k16.row.col.s32.s8.s8.s32` (moe_fused.cu's sm_75 decomposition of the same
  instruction), guarded to `__CUDA_ARCH__ >= 750`: a sub-750 build traps rather than runs silent.
- `sm75_mma_kernel<TY, GU>` - the kernel: a block of 256 threads owns 128 output rows of one expert group, a warp 16
  of them (two n8 tiles: B reads row n0+8*t8+g, the float step's D rows n0+8*t8+2*t+j); a wave stages 16 entries'
  q8_1 activations in shared memory (the row pad makes XW % 32 == 4, so the A reads' banks are 4g+t - conflict-free;
  rows past the wave's end clone the last, their stores masked by `e_abs < e1`); every 32-value chunk is two m8n8k16
  steps (k 0-15, 16-31) into exact int32, the per-entry activation sum is the lane's four codes plus its quad's
  (shfl_xor 1, 2), and the float step is the header's. Groups below the threshold in the same call run `row_dot<TY>`
  verbatim - the lane-strided calls + warp_sum every staged kernel reproduces bit for bit, so the fallback IS the
  dp4a path's arithmetic, not an approximation of it.
- The launchers (`sm75_mma_gu` / `sm75_mma_down`) and the dispatch branch in `native_expert_grouped`, sitting before
  the KQL one and mirroring its SwiGLU/q8_1 passes (v1: the separate two, else the fused one) and the bench's phases.
- `native_expert_set_sm75_mma` / `native_expert_sm75_mma` / `native_expert_sm75_mma_takes` join the KGX entry points.

### engines/qfn/include/strata/kernels/iq_kernels.hpp (+10 lines; ad66bd0895)

The three entry points above, documented: the switch's semantics, the not-bitwise float step (pointing at the header's
EXACTNESS), the opt-in class, "set before graph capture; captured graphs keep the kernels they captured".

### engines/qfn/src/kernels/sm75_mma_test.cpp (new, 420 lines; 168e756258; ctest sm75_mma_test)

The CPU-pinned half of step 3 (header-only, no CUDA, `-ffp-contract=off` so the fmaf chain is exactly what the
device's `__fmaf_rn` computes): four checks over 16000 random blocks and 1300 full rows x 4 types x the widths
{2048, 2560, 512} (+640 for Q8_0, the Flash-Next down width it alone can take):

1. STRUCTURE - `code_at` x the scale expressions reproduce dequant.hpp's floats EXACTLY (memcmp): that is the
   dequantizer that loads the model, so agreeing with it block for block IS agreeing with the GGUF.
2. FRAGMENTS - the m8n8k16 words the kernel feeds equal the four `code_at` values packed little-endian, every group,
   every k position: the mma's int32 is then the same integer the element-wise dots compute.
3. EXACTNESS - the integer bounds the header's `(float)` conversions need (worst |i32 * sc|: Q5_K 7.9M, Q6_K 8.3M,
   both < 2^24), asserted over random data.
4. TOLERANCE - the mma path's row sum (the kernel's partition with the header's steps verbatim) against the canonical
   walk (row_dot's lane-strided calls - `iqs = step * (k % ipb)`: the K-quants' iqs = 2m, Q6_K's m, Q8_0's 2m - each
   call's float expression in `_impl_vmmq`'s / `_impl_mmvq`'s / `vec_dot_q8_0_q8_1`'s own order, and warp_sum's
   butterfly) and both against a double reference of the same real sum: 1e-3 T between the walks, 3e-4 T to the
   reference, T the row's sum of |dequantized weight| x |dequantized activation|. A mis-scaled or mis-grouped term is
   O(T/8) - three orders above the bound; rounding is three orders below it.

The canonical walk's Q6_K pairing (v = 32*(bo+2i) + 4*(m%8)+t, its scale the group v/16 = 8*(m/16) + (m%16)/4 + 4i)
was derived from the ql/qh byte layout and cross-checked against `vec_dot_q6_K_q8_1`'s own extractions; the Q8_0 one
from `row_dot`'s step. The test earned its keep during development: it caught two transcription bugs in itself (a
row-/block-relative index crossing - ASAN caught it - and the Q6_K / Q8_0 pairings) before any commit; the kernel was
never affected (its fragments are block-relative by construction, pinned by check 2).

### engines/qfn/src/kernels/iq_multi_parity.cpp (+107 lines; 168e756258) - `--sm75-mma`

The card's half: Qwen4's geometry (`select_geometry(true)`, the shape UD-Q4_K_XL's experts ship at), UD-Q4_K_XL's five
shipped pairs (12/13, 12/14, 13/14, 14/14, 8/8), the switch toggled in-process through
`native_expert_set_sm75_mma` (no env; the threshold read from SAGUARO_SM75_EXPERT_MMA_MIN like the kernel's), groups
{1, 3, 4, 5, 0, 8, 2, 11, 1} so both paths run in every check. Per pair it requires: the gate takes the layout; the
sub-threshold rows (the fallback's row_dot) BITWISE equal the switch-off call's; the mma rows within 1e-3 relative L1
of it (the float step regroups - bound from the CPU test's class); every written row finite; the unused grid rows
keeping their NaN. Then the gate's refusals with the switch ON (so a refusal is the layout's): a Q5_1 down, the
640-wide FF, the other geometry's n_embd. It skips itself (rc 0, one line) below compute capability 7.5, counting
SAGUARO_EMULATE_CC like the kernel does. Q6_K joined `name_of`, its d (LAST in the 210-byte block) joined
`random_rows`, and `Grouped` keeps the host's start/dst for the row classification.

### engines/qfn/CMakeLists.txt (+14 lines; 168e756258)

`sm75_mma_test` (CPU ctest, beside dp4a_tile_parity, same `-ffp-contract=off` treatment) and
`iq_multi_parity_sm75_mma` (the GPU ctest; no ENVIRONMENT - the harness reads the threshold itself and toggles the
switch in-process).

### docs/SETTINGS.md, serve/env_switches.py, tools/test_settings_doc.py, tools/test_repeatable_switches.py (53111b519b)

- SETTINGS.md: the `SAGUARO_SM75_EXPERT_MMA` row in the Turing table, beside `SAGUARO_MMQ_DP4A` (the same opt-in,
  answer-changing class): what it runs, the not-bitwise float step, the MIN threshold, the one-shot stderr line as the
  card test's proof, the 640-wide-FF and HIP refusals, and the three pins (sm75_mma_test / iq_multi_parity --sm75-mma
  / tools/qfn/kl.py).
- test_settings_doc.py: both names join ENGINE_CHECKED (MIN inline in the row, as SAGUARO_SM75_Q8G_ROWS does).
- env_switches.py: regenerated - the scan picks SAGUARO_SM75_EXPERT_MMA_MIN up through the parity harness's literal
  getenv. The main switch is read through `env_on`, invisible to the scan and to test_repeatable_switches's reader
  regex alike - the established convention (SAGUARO_OLD_IQ_MMVQ, SAGUARO_NO_SUB16_GU and SAGUARO_EXPDEC are read the
  same way and sit in neither list) - so it joins neither, and SAGUARO_SM75_EXPERT_MMA_MIN joins NEUTRAL
  (--repeatable does not touch it).

## 2. The design, against the plan and the per-arch map

The plan's premise (manager, 12-14): MTP --spec 3 makes each chat verify 4 rows a step, and 2-4 chats make 8-16 rows
- there the staged dp4a kernels start to bind, and T4's INT8 tensor core (m8n8k16 s8.s8.s32, ~130 TOPS against dp4a's
~32) has the headroom and the joules (the 70 W cap) to spend it. ref/DESIGN-per-arch-kernels.md §2 keeps decode's
family shared (read each weight row once per window, activations in shared memory, many rows in flight per warp) with
the 4-way INT8 dot as the per-arch primitive - this branch changes only that primitive, for the wide windows, and
only opt-in:

- 1-7 row groups keep the dp4a kernels' bits exactly (the fallback runs `row_dot` verbatim) - the plan's own note that
  an m8n8k16 tile wastes 7 of its 8 rows at 1-2 rows holds, so the tile is spent only where it wins.
- 8+ row groups (same call, same launch) run the tensor core; the gate refuses everything else (the other geometry,
  the other types, the NVFP4 tail, the APR Hadamard, sub-7.5 cards, HIP).
- Decode is memory-bound at every row count; what the tensor core buys is compute headroom in the 8-16 row windows
  and joules at the 70 W cap - whether it is faster on the card is the manager's measurement (§4), not this tree's
  claim.
- The switch is opt-in and off by default; the answers change when it fires (the float step regroups - §1's exactness
  list), the SAGUARO_MMQ_DP4A class, judged with tools/qfn/kl.py. It is NOT in any per-arch table (SAGUARO_SM75_STACK
  and friends keep their membership); a card load decides that separately, if ever.
- Set before graph capture (the config's env is; the setter is not - captured graphs keep the kernels they captured).
  The first fire's stderr line reports the capture state, so a captured run says so.

## 3. Tests run off-card, and their results

- `sm75_mma_test` (g++ -std=c++20 -O2 -ffp-contract=off -Wall -Wextra -Iengines/qfn/include; the ctest's own build):
  **OK** - 16000 random blocks x 4 kinds (structure + fragments + the integer bounds), 1300 full rows x 4 kinds x the
  widths: worst |mma - canon| / T = **5.89e-08** (bound 1e-3); both walks within 3e-4 T of the double reference.
  The ASAN+UBSAN build (-O1 -g -fsanitize=address,undefined): same OK, no reports.
- nvcc (CUDA 13.1.115, /usr/local/cuda/bin/nvcc) `-std=c++20 --generate-code arch=compute_75,code=sm_75 -Xptxas -v`
  over both kernel TUs (iq_kernels.cu and iq_kernels_qwen4.cu, the includes engines/qfn/{include,third_party/ggml}):
  **rc 0, both**. `sm75_mma_kernel`: gu 86-106 registers / 37,120 B smem (Qwen4 copy), 47,360 B (Flash-Next copy,
  under the 48 KB static limit); down 58-78 registers / 10,496 B; **0 spill stores, 0 spill loads, 0 stack frames**
  at every instantiation. The Qwen4 copy's warnings are identical to the pre-change baseline's (17 lines,
  scratch/sm75-mma/baseline_warn.txt), none in the new code. The PTX carries
  `mma.sync.aligned.m8n8k16.row.col.s32.s8.s8.s32` at 64 sites.
- iq_multi_parity.cpp host compile (g++ -std=c++20 -c, the same includes + /usr/local/cuda/include): **rc 0**, its
  one pre-existing warning (the int8_t comparison at :493, present at HEAD too - verified by compiling HEAD's copy)
  and no new one.
- tools/check_pre75.py: **rc 0** (184 sources).
- tools/test_settings_doc.py: **5 OK**. tools/test_repeatable_switches.py: **5 OK**.
  serve/test_legacy_env_warn.py: **13 OK** (the venv's python - /opt/llm/saguaro/.venv/bin/python; the system one has
  no jinja2). tools/gen_env_switch_table.py --check: **rc 0** (1887 switches).
- NOT run here, by the no-GPU rule: every GPU binary (the full engine build, iq_multi_parity, native_expert_bench,
  the engine itself). They are §4's and §5's list.

## 4. The manager's card load on mangonel (the plan's: switch off/on; 1 chat, 2 and 4 chats with drafting; decode
tok/s + host watts; greedy agreement + KL)

The box: 4x T4 (ref/TOPOLOGY.md) - respect the card roles (CUDA0 stays vacated for the engine; the helper's card
keeps its role). Build engines/qfn with the production cmake line (nvcc 13.1, sm_75, MAYA_BUILD_TESTS=ON) first - §5
item 1 - then, in order:

1. `ctest -R sm75_mma_test` (CPU; runs anywhere, but on the box once).
2. `ctest -R iq_multi_parity_sm75_mma` on a T4 (or a 75-virtual build under SAGUARO_EMULATE_CC=75 on a newer card):
   expect the five pairs "sub-threshold rows bitwise, mma rows within the bound", the three "gate refuses ... ok"
   lines, "0 failures", and - the proof it ran - the one-shot stderr line `saguaro sm75-mma: CUDA%d expert decode:
   INT8 tensor cores (mma m8n8k16, SAGUARO_SM75_EXPERT_MMA) for groups of >= 8 entries ...`.
3. The engine A/B, the plan's grid. Two arms of the Qwen4-35B-A3B UD-Q4_K_XL config, identical but for
   `SAGUARO_SM75_EXPERT_MMA: "1"` in the on-arm's config env (applied at start, before graph capture): 1 chat; 2
   chats with drafting (MTP --spec 3); 4 chats with drafting. Per arm and chat count: decode tok/s, host watts (the
   70 W cap; joules/token decides long reads - ref/DESIGN-per-arch-kernels.md §1-2), and the on-arm's stderr line as
   the witness the branch fired. The 1-chat arm is expected to stay on the fallback most of the time (4-row windows;
   see open question 4) - it is the control, not the win.
4. Greedy agreement + KL, tools/qfn/kl.py over the frozen Qwen4 set (tools/qfn/kl-set-qwen4.json):

       python3 tools/qfn/kl.py run --config CFG.json --set tools/qfn/kl-set-qwen4.json \
           --out scratch/kl-sm75-off --greedy 64 --arg=--spec --arg=3
       python3 tools/qfn/kl.py run --config CFG.json --set tools/qfn/kl-set-qwen4.json \
           --out scratch/kl-sm75-on --greedy 64 --env SAGUARO_SM75_EXPERT_MMA=1 --arg=--spec --arg=3
       python3 tools/qfn/kl.py compare scratch/kl-sm75-off scratch/kl-sm75-on

   The PASS rule is kl.py's own (RULE: mean KL ~0.01 accepted for summation-order switches - BF16_TC and SELECT_SIMT
   set the precedent; top1 / conf / ppl gates beside it). Greedy agreement comes from the two --greedy runs' answers
   (informational, not required - ref/DESIGN-per-arch-kernels.md §3.7: rounding differences are acceptable).
   **The threshold caveat (open question 4):** a single-chat verify window is 4 rows - below the default MIN of 8 -
   so unless the load batches 2+ conversations into one window, the KL arms would measure the fallback and prove
   nothing about the mma path. Check the on-arm's stderr line first; if the windows never reach the threshold, gate
   the rounding instead at `--env SAGUARO_SM75_EXPERT_MMA=1 --env SAGUARO_SM75_EXPERT_MMA_MIN=4` (the kernel tiles
   any MIN >= 1; the scored windows then exercise the mma path at 4 rows, and the line's threshold says so).
5. Kernel-level timing A/B, real GGUF rows: `native_expert_bench <shard1.gguf> <layer> 8 8 <mode> <mode> [iters]`
   (the usage line; groups of 8 and 16, tokens/group 8 and 16) run twice - switch off, then
   `SAGUARO_SM75_EXPERT_MMA=1` - and compared; expdec_bench likewise. The bench's own bitwise check compares two
   EXP_MODEs within one switch state, so the A/B is the two invocations' timings, not its DIFFERS line.

The admission bar is ref/DESIGN-per-arch-kernels.md §3.7's: faster or equal on the card, output within the rounding
spread (KL). One clause of that bar needs the manager's reading: "Q8_0 stays exact" was written for the dp4a tile
family, and this path regroups Q8_0's float accumulation too (open question 3).

## 5. The GPU tests owed beyond the card load

1. The full nvcc build + link of engines/qfn for sm_75 (this tree compiled the two kernel TUs standalone only; the
   library, the engine and the test binaries have never been linked here).
2. ctest sm75_mma_test and iq_multi_parity_sm75_mma (§4 items 1-2).
3. The default iq_multi_parity suite with the switch off (its four ctest variants) - confirm zero impact: with the
   switch off the gate returns false at its first check and the dispatch is untouched; the branch lives in the
   Qwen4-geometry copy of native_expert_grouped only.
4. qwen4_quant_exact with the switch on: its CPU rows must not move at all (the switch is GPU-side), and its GPU rows
   within the same bounds as the parity's.
5. The existing expert gates (native_expert_parity and friends) with the switch on, at the compiled geometry - the
   gate's type set overlaps theirs (Q4_K / Q5_K / Q8_0), so they exercise the branch's callers.
6. Flash-Next's (8, 8) Q8_0 pack at 2560/640: the gate ACCEPTS it there (Q8_0's blocks are 32 values - no
   256-super-block constraint) and that copy compiles (gu 47,360 B smem), and the shared arithmetic is CPU-pinned at
   rw 2560 for all four types - but the --sm75-mma harness checks Qwen4's geometry only. A card-level A/B for that
   model is owed if the switch is ever enabled for it (open question 2).
7. sm_80+ ("also fine on 8.x if it builds" - the plan): the branch is gated cc >= 7.5 and takes 8.x cards when the
   switch is on; nothing here ran an 8.x card.

## 6. Open questions

1. The --sm75-mma harness's 1e-3 relative-L1 bound is CPU-derived. On the card the gate/up pass feeds a q8_1
   requantize whose int8 codes can flip between the arms (a ~1e-7-relative gu difference landing on a .5 boundary),
   and the down pass then amplifies that slightly - the first card run says whether the bound holds. If it fails,
   investigate before loosening: a pairing or scale bug is O(1) relative, not 1e-3.
2. Flash-Next's (8, 8) pack (§5 item 6): accepted by the gate at 2560/640, untested at the kernel level there beyond
   the compile and the shared arithmetic's CPU pin.
3. "Q8_0 stays exact" (ref/DESIGN-per-arch-kernels.md §3.7's admission bar): this path regroups Q8_0's float
   accumulation too - not bitwise, like the other three types (the sub-threshold Q8_0 groups keep the dp4a bits). If
   the bar is read as applying to any Q8_0 entry in a table, the switch would have to refuse Q8_0 (one line in
   sm75_mma_type); the plan lists Q8_0 among the four types, so this report reads the bar as applying to the default
   table entries, not to an opt-in switch - the manager's call.
4. Whether groups reach 8+ entries in practice under MTP --spec 3 (the plan's premise: 4 rows/chat/step x 2-4 chats,
   then grouped per expert by routing). The on-arm's stderr line and the bench's group sizes answer it; if the real
   windows stay below 8 the switch is inert until MIN is lowered - and below ~8 rows the m8n8k16 tile wastes rows (the
   plan's own note), so the threshold is the tuning knob, not a correctness one.
5. Graph capture: the config's env sets the switch before capture (fine); the setter does not survive capture
   (documented in the header). The note line reports the first fire's capture state, so a captured run says so.
6. CHANGELOG: integration's job with measured numbers (the house rule); this report carries none yet - the card load
   supplies them.
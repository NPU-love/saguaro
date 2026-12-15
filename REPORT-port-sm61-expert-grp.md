# REPORT-port-sm61-expert-grp (issue #16, 1.3.10)

Base: saguaro/q1-int-1310b at 482bf006e0. Role: coder, unattended. Plan: PLAN-port-sm61-expert-grp.md
(+ its UPDATE paragraph, PLAN-UPDATE-port-sm61-expert-grp.md, issue-16.md, issue-16-comment1.md).

**Outcome.** The plan's steps 1-4 and UPDATE 2's three items are carried out, in four commits plus this
report:

- `0298247c42` - the port: engines/qfn/src/kernels/cuda/sm61_expert_grp.cuh (new) + the two dispatch hunks
  in iq_kernels.cu + the Q4_K instance + the cc 6.1 and alignment gates + the NOTICE credit + the switch
  registration (env_switches.py regenerated, test_repeatable_switches NEUTRAL).
- `de066da65e` - the parity test: engines/qfn/src/kernels/sm61_expert_grp_parity.cpp + its two ctest arms
  in engines/qfn/CMakeLists.txt.
- `bd19550f7b` - the docs/SETTINGS.md row.
- `59cca1cf7b` - the p40_sweep.sh stale-note fix (UPDATE 2's item 3) + its test's count update.

The first pass of this run (commit `245682318e`, kept in history) recorded the run's other state: issue-16.md
was not in the worktree and nowhere in its git object store, so steps 1-3 had nothing to port, and step 4's
study was delivered instead, with the no-fabrication decision recorded for ratification. UPDATE 2 provided
the file; this report supersedes that one - its study (§2-§5 below carry its findings forward, anchors
re-verified) and its integration design (§6, now superseded by what was built).

## 1. The input, and the transcription check

The old report's §1 records the searches (filesystem, all 1261 branches / 25076 commits, all 91234 object-store
blobs including the 2927 dangling: zero hits for "SM61_EXPERT_GRP" / "932 checkable" / "issue-16") and the
decision not to fabricate a port. UPDATE 2's manager note placed issue-16.md in the worktree root; the port
proceeded from it.

The port's verification method, since this box has no nvcc: the proposal's 114 patch lines were extracted from
issue-16.md and machine-checked line by line against the committed .cuh - every non-empty patch line present
verbatim and in order. The check caught two transcription errors before the commit (the Q5_K a1 dp4a line -
the proposal's `((lv[j] >> 4) & 0x0F0F0F0F) | ((vh << 3) & 0x10101010)`, not a Q6_K-shaped form first written;
and the template's name, the proposal's `kSm61GrpBlk`). The only remaining deviations from the patch are the
two deliberate ones, both listed in §6.1. The two iq_kernels.cu hunks are the proposal's, with the Q4_K type
added to each `if constexpr` list; their line numbers matched this tree exactly (the proposal's
`@@ -4643` / `@@ -4738` against `#undef STRATA_KQL_D` at :4643 and `launch_down` at :4738 pre-port).

## 2. What runs on the P40 today (the baseline)

Qwen4-35B-A3B (n_embd 2048, n_ff 512, top-k 8 - engines/qfn/include/strata/core/kernel_geo.hpp:17,23,24)
with the UD quants' K-quant experts (UD-Q6_K: gate/up 24 Q6_K + 16 Q5_K + 1 Q8_0, down 40 Q6_K + 1 Q8_0;
UD-Q4_K_XL: gate/up 24 Q4_K + 17 Q5_K, down 24 Q6_K + 17 Q5_K - issue-16-comment1.md's table) runs its
decode experts through `native_expert_grouped` (engines/qfn/src/kernels/cuda/iq_kernels.cu:5981). The types
are supported there: `is_iq` carries Q4_K (12) / Q5_K (13) always and Q6_K (14) under SAGUARO_Q6K_EXPERTS,
which is ON by default (iq_kernels.cu:3455-3464; engines/qfn/CMakeLists.txt:105), and the Qwen4 geo's format
lists carry 12/13/14 on both halves (iq_kernels.cu:794-798).

On sm_61 those layers ran the PER-ENTRY kernels before this port:

- The sm_61 defaults table (engines/qfn/src/core/nv_defaults.cpp:69-87, SAGUARO_SM61_DEFAULTS) holds only
  SAGUARO_PATTN_SM60 and SAGUARO_DENSE_F32 - no KQ_SPLIT, no EXPERT_V2K, no GU_NT512. The setup's Pascal env
  writes only SAGUARO_Q8_SM60 + SAGUARO_MTP_Q8_SM60 (tools/qfn_fit.py:157, +DENSE_F32 for iq3_s at :158).
  `gu_nt512()` is on only for cc 12.0 / 8.9, "unset leaves them off" for T4 / P40.
- So a layer's gate/up and down took the default dispatch: `launch_gu` / `launch_down` -> `native_gu_kernel<TG>`
  / `native_down_kernel<TD>` with `split_off<TY>()` true (SAGUARO_KQ_SPLIT unset, :874-875): one warp per row,
  one entry at a time, `row_dot<TG>` calling `Fmt<TY>::dot` - `vec_dot_q4_K_q8_1` (:403), `vec_dot_q5_K_q8_1`
  (:427), `vec_dot_q6_K_q8_1` (:577), the llama.cpp dp4a chains - over the same weight row once PER ENTRY,
  with the entry's q8_1 activation blocks re-read from global memory per (row, entry).
- `__dp4a` is native on sm_61 (the vmad fallback is sm_60-only -
  engines/qfn/include/strata/kernels/dp4a.hpp:1-19,25-40), so those kernels were already dp4a; what they did
  not do is stage or group. That is the gap the ported kernel fills.

## 3. What the tree already has (the design space the ported kernel sits in)

All of the following are BITWISE-identical to the per-entry kernels by construction, and all are OFF by
default on sm_61:

1. **SplitK / SAGUARO_KQ_SPLIT** - the decode-once multi kernels: `S27<TY>::load` / `::apply` split each dot
   at its activation reads (iq_kernels.cu:1284-1431; S27<12> Q4_K :1285, S27<13> Q5_K :1315, S27<14> Q6_K
   :1403 - whose comment ties it to "Qwen4-35B-A3B UD-Q4_K_XL downs 16-39"), exposed as `Split` traits for
   12/13/8 always and 14 on the Qwen4 build (`kSplit<14> = KG::kQwen4`, :1449); with SAGUARO_KQ_SPLIT=1 the
   generic multi kernels decode each weight part once per call for all entries. The T4 defaults table turns
   it on (nv_defaults.cpp:49).
2. **s27 / SAGUARO_EXPERT_V2K** - the STAGED kernels (iq_kernels.cu:3998-4223): the chunk's entries'
   activations go to shared memory once, each warp takes RPW = 4 rows, and `S::load` runs once per (row,
   chunk) applied to all n entries - "every output is bitwise the old one's". Gate: `(gu 12 || 13) && ((dn 7
   || 8) at the geo shape || q36geo)`, q36geo = `n_embd == 2048 && n_ff == 512 && d_type == 13`. NOTE: Q6_K
   (14) is in NEITHER half of this gate - no staged kernel exists for a Q6_K gate/up or a Q6_K down, on any
   card. The T4 table turns it on (nv_defaults.cpp:50).
3. **SAGUARO_GU_NT512** - the same rows over 16 warps (512 threads), bit-identical, for the K-quant / Q8_0
   types at n_embd 2048; on by default only for cc 12.0/8.9.
4. **EXPDEC (SAGUARO_EXPDEC)** - activation staging + rows-per-lane for the IQ formats at the Flash-Next
   shape (n_embd 2560 / n_ff 640) - a different shape and type set; not a Qwen4 K-quant path.
5. **s2_expert_grouped** (src/kernels/cuda/s2_expert_grouped.cu) - "R4's grouped GPU expert", dp4a with the
   group's activations staged, but for the MTP drafter's Q2_0 blobs, not the main model's experts.

**The stale comment, now acted on:** tools/card_tests/p40_sweep.sh:120-124 kept SAGUARO_KQ_SPLIT /
SAGUARO_EXPERT_V2K / SAGUARO_SM75_Q8ROWS1 out of BOTH sweep lists as "Flash-Next-ONLY... for Flash-Next's
UD-Q4_K_XL / Q8_0 packs". That was not accurate for Qwen4: the q36geo gate is shape-based (2048/512/dn 13)
and Qwen4-35B-A3B's shape is exactly that, `kSplit<14> = KG::kQwen4`, and S27<14>'s own comment names
"Qwen4-35B-A3B UD-Q4_K_XL downs 16-39" - so both switches act on Qwen4's expert path on a P40, and neither
had ever been swept there for it. UPDATE 2's item 3 asked for the script to be fixed if the note was stale:
it was (commit 59cca1cf7b, §6.5). SAGUARO_SM75_Q8ROWS1 stays out - it is Turing-only (native_mmvq.cu's sm_75
row rule) and the P40's Pascal twin SAGUARO_SM61_Q8ROWS1 is in both lists.

**Why the ported kernel is not one of these:** every kernel above is bitwise by construction. The issue's
kernel is explicitly NOT token-identical ("different summing order") - it reorders the reduction, which is
exactly the class of change that buys speed over identity. It also covers Q6_K gate/up and Q6_K down - the
two halves no staged kernel covers today (§3.2). And the sm_61 defaults table's rule ("a switch joins only
when it is faster on a P40 AND its greedy tokens equal the default's", nv_defaults.cpp:70-73) can never admit
a non-bitwise switch - so the ported kernel is opt-in by construction, matching the plan's default-off switch
(§9.4).

## 4. The Q4_K verdict, and the instance now built

**Verdict (the old report's, unchanged): applicable.** The staging design is type-generic, and the tree
already carries the Q4_K half of it - `S27<12>` (Q4_K load/apply) exists (:1285-1314) and `s27_gu_kernel`
is instantiated for TG = 12 today (the V2K path). UPDATE 2's item 2 asked for the Q4_K instance behind the
same switch so UD-Q4_K_XL gets 41/41 gate/up; it is built (commit 0298247c42).

**How the instance was derived** (the proposal covered Q5_K / Q6_K only): the tree's
`vec_dot_q4_K_q8_1_impl_vmmq` (:352-368) and `vec_dot_q5_K_q8_1_impl_vmmq` (:369-390) differ ONLY in the
fifth-bit (vh) term - the same v/u indexing (`v[0] = q4[0]`, `v[1] = q4[4]`, the activations at the same
strides), the same `k_scale_min` over the same 12-byte scale format, the same `d*sum(sc*dot1) -
dmin*sum(m*dot2)` form - and `S27<12>` / `S27<13>` (:1285-1347) mirror exactly that relationship. So the
proposal's Q5_K branch without its qh reads and vh terms is the Q4_K instance: the .cuh's `T == 12` branch
(:92-112), with `kSm61GrkBlk<12> = 144` (:24; block_q4_K = dm@0 / scales@4 / qs@16, 144 bytes,
static_asserted against ggml-common.h:329-337), `a0 = lv[j] & 0x0F0F0F0F` / `a1 = (lv[j] >> 4) &
0x0F0F0F0F` - the low / high nibbles pairing s_q[h0] / s_q[h0+2] exactly as Q5_K's do - and the same
`k_scale_min(b->scales, 2 * p, aux)` + dm/s_d/s_b accumulation. The down side needed nothing: UD-Q4_K_XL's
downs are Q6_K + Q5_K (comment1), which the proposal already covered.

**Flagged:** the instance is written by substitution and is not compiled or run on a card here (no nvcc, no
GPU - §8). The parity test's tolerance cases are its gate: a nibble-mapping error would show as an O(1)
relative error there, not a subtle one (§9.2).

**Instruction counts** (derived from the code; estimates, labelled as such - the card test is the measure).
Per 256-value block, per row, one entry:

| format | dot calls/block | dp4a/block | int unpack/call | float/call | loads/call | source |
|---|---|---|---|---|---|---|
| Q4_K (12) | 16 (ipb = QI4_K/VDR = 32/2) | 128 (64 code + 64 min-ones) | ~20 | ~16 | ~12 (no qh) | :352-368, :403-426, :768-769 |
| Q5_K (13) | 16 | 128 (64 + 64) | ~27 (fifth-bit merge) | ~16 | ~14 | :369-390, :427-454, :770-771 |
| Q6_K (14) | 32 (ipb = QI6_K/VDR = 32/1) | 64 (no min term) | ~20 | ~10 | ~8 | :563-594, :772-773 |

Per 2048-value row the per-entry kernel paid these 8x over, times E entries per group: the weight row's loads
AND unpack redone per entry, the activation blocks re-read from global per (row, entry). What the staged
kernel amortises: the rows go to shared memory once per group pass and every entry of the group reads them
from there, the activations are staged once per token, and Q4_K's amortisable weight-side work is marginally
SMALLER than Q5_K's (no fifth-bit merge, no qh loads) - its staging gain should land in the same class but
not above Q5_K's, an estimate until the P40 measures it.

**Coverage - which layers each version covers** (the UPDATE requires this):

| quant | gate/up | down | the proposal's patch alone | + the Q4_K instance (built) |
|---|---|---|---|---|
| UD-Q4_K_XL | 24 Q4_K + 17 Q5_K | 24 Q6_K + 17 Q5_K | 41/41 down, 17/41 gate/up | 41/41 gate/up |
| UD-Q6_K | 24 Q6_K + 16 Q5_K + 1 Q8_0 | 40 Q6_K + 1 Q8_0 | 40/41 both | unchanged (no Q8_0 kernel) |
| Q8_0 | - | - | not covered (comment1: "Q8_0 should not gain anything... as it stands") | not covered |

The reporter "will try to add" Q4_K and Q8_0 kernels themselves (comment1), saying clearly which version
each number comes from: the family is template-per-type (T = 12/13/14), so their contribution drops in beside
this instance and compares run-by-run (§9.5).

## 5. The sm_75 (T4) verdict

**The design ports to sm_75 as-is** - dp4a is native there (the vmad fallback is sm_60-only, dp4a.hpp:25-40)
and nothing in the staging structure is Pascal-specific; the tuning (rows per warp, LDS budgets, register
ceilings) is what a P40/T4 sweep would grade.

**But T4 already runs the bitwise-identical staged / decode-once kernels by default.** The sm_75 table
(SAGUARO_SM75_STACK, nv_defaults.cpp:36-55) carries SAGUARO_KQ_SPLIT=1 (:49) and SAGUARO_EXPERT_V2K=1 (:50),
plus SAGUARO_SM75_Q8ROWS1 and SAGUARO_MMQ_DIRECT. On T4's Qwen4 UD-Q4_K_XL: the 17 Q5_K-down layers take s27
(q36geo matches the 2048/512 shape), the rest take the SplitK decode-once multi kernels; the Turing-specific
down layout and the sm_75 prompt-side paths are orthogonal - they are the prompt/verify paths, not the decode
expert path this kernel touches.

**So the marginal question on T4 is different from the P40's:** on the P40 the ported kernel replaces the
per-entry kernels with something staged (nothing staged runs there by default today, §2); on T4 it would
compete with kernels that are already staged and bitwise. Its extra - the reduction reorder - is unmeasured
on T4. **Verdict, as built: the switch is sm_61-gated** (the plan's scope - "a second sm_61 expert kernel";
UPDATE 2's "sm_61 gated"): `sm61_grp_cc_ok()` takes compute capability 6.1 only, per device, and returns
false on HIP builds. A T4 A/B is a follow-up the manager can run with the same arms: lifting the gate is one
constant in `sm61_grp_cc_ok()` (.cuh:157-173), and the parity test's cc skip follows it.

## 6. What was ported and built, file by file

### 6.1 The kernel - engines/qfn/src/kernels/cuda/sm61_expert_grp.cuh (new, 182 lines)

- The proposal's kernel verbatim (§1's check): `sm61_grp_kernel<T, GU, W, RB>` (:28) - RB rows (16 gate/up,
  32 down) staged to shared memory with 16-byte loads, W lanes per row (16 / 8, NT = 256 both), a lane taking
  16 weights of one scale group at a time (four dp4a into one int32, one float conversion, one scale), the
  activation sums (s_b) Q6_K's -32 offset and Q5_K's mins need computed once per token at staging, the Q6_K
  branch (:69-91) and Q5_K branch (:113-144) with the proposal's masks and funnelshift unpacking, the
  `__shfl_xor_sync` reduction, the GU (gate then up rows) / down write patterns.
- `kSm61GrpBlk` (:24): 210 (Q6_K) / **144 (Q4_K, added)** / 176 (Q5_K).
- The Q4_K branch (:92-112) - §4. Plus `static_assert(T == 13)` in the Q5_K else branch (:114, added): a
  future T cannot silently take Q5_K's path.
- The layout static_asserts are the proposal's (block_q8_1 36/qs@4; block_q6_K 210/ql@0/qh@128/scales@192/
  d@208; block_q5_K 176/qs%16/qh%16) - all three verified against engines/qfn/third_party/ggml/ggml-common.h
  by reading before the commit; block_q4_K's against :329-337 for the added branch.
- **The alignment check** - the proposal's flagged assumption ("the 16-byte copies assume that the expert's
  base pointer and down_off are 16-byte aligned. That held here, but the patch does not check it"), both
  halves:
  - Host: `sm61_grp_launch` (:175-182) declines `L.down_off % 16 != 0` - the plan's "fall through to the
    current kernel when not aligned", for the half the host can see.
  - Device: each group's base checked at :47; an unaligned base copies the rows byte at a time (:50-52)
    instead of the uint4 path - the same bytes into the same shared memory. Why not a launch-time fall-through
    for the base: the bases arrive in DEVICE-side plan arrays - verify.cpp's `plan_` carved from its
    `cudaMalloc` arena (:1117/:1136), remote_experts' `d_ptr_ = d_meta_->ptr` (d_meta_ cudaMalloc'd,
    :223/:243), peer_experts' `dm->ptr` (d_meta_ cudaMalloc'd, :186/:303) - and no caller keeps a host copy,
    so the host cannot read them at launch time. (The old report's §6 guessed verify.cpp's plan was
    host-readable; reading the allocation sites corrected that.) Every placement this tree has rounds expert
    slots to 256 bytes (native_grouped_parity's Setup does the same for its blobs), so the byte path is
    insurance, never the fast path.
- **The sm_61 gate**: `sm61_grp_cc_ok()` (:157-173) - compute capability 6.1, per device and cached
  (gu_swiglu_on's per-device shape, now at :4699), false on HIP builds (§5).
- **The switch**: `sm61_expert_grp_on()` (:148-155) - the proposal's read-once lambda, plus the engine log
  line when it is read on (sm61_q8rows1_env's pattern): the switch is non-bitwise, so the sweep's identity
  gate cannot cover it, and the card test's on-arm needs a witness that it took effect.
- The shape guard kept verbatim (:177): `n_embd == kGeoN`, `n_ff == kGeoFF`, no tail, `kGeoN == 2048` - the
  proposal's "Qwen4 shapes only; anything else falls through to the current kernels".
- Compiled only for the Qwen4 geo (the include site's `#if SAGUARO_KGEO_QWEN4`).

### 6.2 The dispatch - engines/qfn/src/kernels/cuda/iq_kernels.cu

- The include (:4646-4648) and the two launch-site branches - the proposal's hunks with the Q4_K type added:
  `launch_gu` :4653-4655 (`TG == 12 || TG == 13 || TG == 14`), `launch_down` :4747-4749 (`TD == 12 || TD ==
  13 || TD == 14`).
- Placement: ahead of every existing gate (NT512, kSplit, s27/V2K, EXPDEC) - with the switch off the first
  test returns false and the off path is byte-identical by construction; with it on, under the default P40
  config a covered Qwen4 call never reaches the older kernels (V2K/KQL/EXPDEC default off or decline
  Qwen4's shape on Pascal - v2k env-only on CUDA :6053-6066, kql Turing-default :4378). Not under
  non-default switch combinations: native_expert_grouped sits above launch_gu/launch_down, so with
  SAGUARO_KQL / SAGUARO_EXPERT_V2K / SAGUARO_EXPDEC set a half can route to those kernels ahead of the sm61
  heads (V2K's q36geo path runs s27 for gate/up and only launch_down<13> below, :6074-6089) - correct
  kernels either way, no correctness issue, but the new kernel is not guaranteed to take every half.
- The geo dispatch note (found while designing the test): `native_expert_grouped` is an entry point defined
  in the Flash-Next copy and dispatching on `::strata::geo::kQwen4` (kernel_geo.hpp:86-87's
  SAGUARO_KGEO_DISPATCH) - the kernel exists only in the Qwen4 copy (iq_kernels_qwen4.cu includes this file
  with the macro set), so a caller must have selected the Qwen4 geo (compiled_geo.hpp's `select()`, the
  engine's load-time call) for the switch to do anything. The parity test does `select(true)` for this reason.

### 6.3 The switch registration

- **serve/env_switches.py**: regenerated (tools/gen_env_switch_table.py; 1887 switches; `--check` rc 0;
  serve/test_legacy_env_warn 13 OK under the setup's .venv - the system python3 lacks jinja2, pre-existing).
- **tools/test_repeatable_switches.py**: NEUTRAL, not REVIEW. The old report's §6 said REVIEW ("it changes
  numerics"); reading the mode corrected that: NEUTRAL means "--repeatable (level 1) does not touch it", and
  level 1 pins the batch/timing/adaptive knobs, not kernel numerics switches - SAGUARO_GDN_CHUNK (another
  summation-order change) and SAGUARO_GU_SWIGLU are both NEUTRAL. The switch is deterministic (same binary +
  input, same output), so a repeatable run that sets it is repeatable; 5 tests OK.
- **docs/SETTINGS.md** :2508: the row (§6.5). test_settings_doc 5 + test_tuning_doc 3 OK. ENGINE_CHECKED
  carries the GLM/DS4 families only (the qfn kernel switches are not on it), so the row is the docs tests'
  whole requirement.
- **NOTICE.md** :453-469: the credit paragraph - what was ported, the switch, the default, the reporter's
  numbers labelled theirs until our re-measurement, the additions, and the two things UPDATE 2's premise
  assumed and issue-16.md does not carry: a reporter handle (the issue text names none - it and comment1
  carry only the "written by an LLM (Claude Opus 5.5)" note) and a license statement (none). The credit
  names "the issue #16 reporter"; both absences are flagged as open question 1.

### 6.4 The parity test - engines/qfn/src/kernels/sm61_expert_grp_parity.cpp (new, 412 lines) + engines/qfn/CMakeLists.txt

- **Two ctest arms of one binary** (sm61_expert_grp_parity_ref dumps with the switch off, sm61_expert_grp_parity
  compares with it on; FIXTURES_SETUP/REQUIRED per iq_parity's pattern, SKIP_RETURN_CODE 77, TIMEOUT 300,
  ENVIRONMENT properties setting the switch; registered beside native_grouped_parity / mmvf_rows_parity).
  Two arms because the switch is read once per process; the test also sets it itself before the first kernel
  call (q8_one_copy_parity's :61 pattern, Windows-safe via decode_cluster_parity's set_env), so the arms do
  not depend on the environment leaking in.
- **The cases**: Qwen4's 2048x512 (native_grouped_parity's Setup shape: random blobs in 256-aligned slots,
  scattered destinations, the active hq rows compared alongside the output); the Q4_K/Q5_K/Q6_K gate/up x
  down pairs (Q6_K under SAGUARO_Q6K_EXPERTS as there), plans A (base 0, 4 groups) and B (base 7, 2 groups,
  grid_groups 1 - the kernel's group striding); the declined shape (12/13 at 2560) and the uncovered type
  (Q2_0 BOTH halves - one half covered would run the new kernel and fail a bitwise comparison by design) held
  bitwise; and the unaligned-base fallback (check arm only): zero blobs, the first group's base +1, the
  kernel's byte-copy path against the same run aligned - the same bits, nothing but zeros written.
- **The bound**: relative L1 3e-2 of the off arm's values - the house activation-rounding bound
  (native_expert_parity.cpp:12-14), NOT a reorder-only one: the fused call requantizes the SwiGLU output to
  q8_1 between the two products, so a last-bit gate/up difference can flip a code and the final outputs can
  differ by more than the products' own reordering. The measured rel L1/L2 and the hq differences print per
  case; the bound is stated in the test's header and its first output line (the plan's "stated tolerance").
- **Two fixes** native_grouped_parity's pattern needed for a tolerance comparison: Q6_K's fp16 scale is the
  block's LAST two bytes (d @ 208), so random_rows writes it there (the start-of-block write would leave d
  random - inf/nan at ~1/32 of blocks - which a bitwise comparison tolerates and this one cannot); and
  per-case seeded RNGs (the fallback case runs in the check arm only, so a shared RNG would desynchronise
  the arms).
- **The down_off misalignment fall-through is not constructible in a test**: native_expert_layout derives
  down_off, and for these shapes it is always a 16-byte multiple (2 * n_ff * gu_row) - that half of the
  check is launch-time insurance the layout cannot violate. Recorded, not tested.
- **The CPU-side reference** the plan mentions ("where possible"): native_expert_parity's (a)/(b) paths are
  pinned to Flash-Next's shapes (its :64 constexpr H/FF), so no CPU reference exists for 2048x512 today;
  this test carries the GPU-vs-GPU bound and the fall-throughs, and the card matrix's KL + checkable-question
  set (§7) carries accuracy. A Qwen4-shape CPU arm is a follow-up (§9.6).
- **Verification here**: no nvcc, no GPU - the host side passed a stub cuda_runtime.h
  `g++ -std=c++20 -fsyntax-only -Wall` pass clean (the stub is the API surface the test names; the tree's
  standard is C++20, engines/qfn/CMakeLists.txt:72); the device compile and the run are owed (§8). The stub
  and the patch-extraction script were scratch/ artifacts, cleaned.

### 6.5 The docs and the sweep

- **docs/SETTINGS.md** :2508: the row - default off, sm_61 per device, what the kernel does, not
  token-identical (the KL / checkable-question gate, not greedy equality), the reporter's numbers labelled
  theirs, the Q4_K instance labelled this tree's, the coverage, the checked alignment, the parity bound,
  0/unset = the current kernels byte-identical, the engine's log line.
- **tools/card_tests/p40_sweep.sh** (UPDATE 2's item 3): the Qwen4 list now carries SAGUARO_KQ_SPLIT=1 and
  SAGUARO_EXPERT_V2K=1 (both bitwise - "bitwise the old kernels either way" iq_kernels.cu:871, "every output
  is bitwise the old one's" :4004 - so the sweep's identity gate applies), switch_off_value() documents their
  off value 0 (unset keeps the per-entry kernels on a P40; neither is in the sm_61 table), and the
  "Flash-Next-ONLY" note is rewritten: SAGUARO_SM75_Q8ROWS1 stays out as Turing-only (the P40's Pascal twin
  is in both lists), SAGUARO_HC_Q8's exclusion stands. No default changes (the plan's clause): the engine
  defaults and the sm_61 table are untouched. tools/test_p40_sweep_split.py's dry-run assertion follows the
  list (16 -> 18, the two switches named so the inclusion is pinned): the three sweep test modules 13 + 13 + 5
  OK, bash -n clean.
- **Flagged, not done**: neither switch names itself in the engine log when it takes effect (the three sm_61
  twins do - "saguaro argmax-rows-sm61:" etc.), so the sweep's no-op detection covers these two only through
  the identity gate's token comparison; an engine-side naming line is the follow-up if the manager wants the
  twins' guarantee (§9.3).

## 7. The card test owed

Per UPDATE's line 10, **UD-Q4_K_XL first** - Paul's existing
/opt/llm/Saguaro-data/models/Qwen4-35B-A3B/UD-Q4_K_XL; UD-Q6_K is also available on Paul's second SSD at
/mnt/storage/saguaro-models/Qwen4-35B-A3B/UD-Q6_K. P40 = Paul GPU 1. No card time was taken in this run.

1. On a P40, first the parity test: build, then `ctest -R sm61_expert_grp` (both arms; the ref arm dumps, the
   check arm compares - the tolerances print per case, and the startup line witnesses the switch).
2. UD-Q4_K_XL, switch off vs on: decode with 1 / 2 / 4 chats, 8K and 32K reads, greedy outputs, plus the KL
   check vs off (tools/qfn/kl.py). Coverage with the Q4_K instance: 41/41 gate/up, 41/41 down. The UPDATE's
   expectation: a smaller gain than UD-Q6_K's, "not measured yet".
3. UD-Q6_K (the reporter's own quant), the same matrix - their +14..+27 % / +2..+5 % / 932-question tie are
   the numbers to reproduce or correct, labelled theirs until then. Coverage: 40/41 both (its one Q8_0 layer
   stays on the current kernels).
4. Greedy equality is NOT expected (different summing order) - the KL check and the checkable-question set
   are the accuracy gate, per the plan's "accuracy a tie" framing.
5. The sweep's Qwen4 list now carries SAGUARO_KQ_SPLIT / SAGUARO_EXPERT_V2K (59cca1cf7b): a P40 sweep of a
   Qwen4 config measures them for the first time (bitwise - the identity gate applies). This run's flagged
   addition (A/B the existing bitwise-identical expert switches on the P40 alongside the new one) is thereby
   covered by the script itself.

## 8. GPU tests owed (this box has no nvcc and no GPU - `which nvcc` empty, no device)

1. The sm_61 build: nvcc 12.x (CUDA 13 dropped Pascal), the Qwen4 geo copy (iq_kernels_qwen4.cu pulls the
   .cuh), warning-clean - the kernel, its static_asserts and the Q4_K branch are uncompiled here; the block
   layouts were verified against ggml-common.h by reading, not by compiling.
2. sm61_expert_grp_parity on a card (§7.1): the tolerance bound, the two bitwise fall-throughs, the fallback
   case - and the Q4_K branch's gate (§9.2).
3. The full engine build + the existing expert tests still passing with the switch off (the off path is
   byte-identical by construction: the branch is ahead of every existing gate and returns false).
4. The card matrix of §7.

## 9. Open questions for the manager

1. **The reporter's handle and license.** UPDATE 2's "the reporter's handle from issue-16.md" - the file
   carries none (nor does comment1; both carry only the LLM note). The credit names "the issue #16 reporter",
   and the issue posts no license statement for the patch - the port proceeded on the plan's instruction; the
   maintainer may want the license question settled before the release.
2. **The Q4_K instance is written by substitution** (§4), uncompiled and unrun here: the parity test is its
   gate. If its tolerance cases fail on a card, the nibble pairing (a0 = low nibbles vs s_q[h0], a1 = high
   nibbles vs s_q[h0+2]) is the first suspect.
3. **The naming-line gap** for KQ_SPLIT / V2K in the sweep (§6.5).
4. **The sm_61 defaults rule** ("faster AND greedy tokens equal", nv_defaults.cpp:70-73) can never admit a
   non-bitwise switch - SAGUARO_SM61_EXPERT_GRP stays opt-in forever under the current rule. The plan says
   default off, so this is presumably intended; recorded so the decision is visible.
5. **The reporter's follow-up protocol** (comment1): they will post Q4_K and Q8_0 kernels and "say clearly
   which version each number comes from". The family is template-per-type, so their contribution drops in
   beside the Q4_K instance and compares run-by-run; §4's coverage table states which layers each version
   covers, as the UPDATE asks.
6. **A Qwen4-shape CPU-reference arm** for the expert kernels (native_expert_parity is Flash-Next-pinned,
   §6.4) - a follow-up this port could not fold in.

## 10. Constraints observed

No GPU touched (no CUDA/HIP test binaries, no engine, no nvidia-smi); no nvcc on this box, so no CUDA
compile was attempted - every GPU compile and run is listed owed (§8); the host-side syntax check used a stub
header under scratch/ (cleaned; the method is in §6.4). No sub-agents. No questions asked. Relative paths
only; no cd, no git stash, no pkill -f/pgrep -f, no git add -A (named-path adds; this REPORT is tracked -
committed by the first pass - so it needed no force-add). issue-16.md / issue-16-comment1.md stay untracked
as placed. The PLAN files stay uncommitted. serve/qfn_engine.py untouched (no server change; the engine
reads the switch in the kernel TU). The off path is byte-identical by construction (the dispatch branch is
ahead of every existing gate and returns false with the switch off).
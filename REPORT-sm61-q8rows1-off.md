# REPORT-sm61-q8rows1-off - SAGUARO_SM75_Q8ROWS1 out of the sm_61 (Pascal) defaults

Plan: PLAN-sm61-q8rows1-off.md. Base: int-1311b (v1.3.11-rc1, 2b17107757). Evidence: ref/issue-16-comment-1217.md
(2x P40, Qwen4 Q8_0, one switch off at a time, identical text): SM75_Q8ROWS1=0 is +1.8 % code / +3.3 % file edit /
+1.1 % prose / +1.4 % JSON writing, reads within ~±1 %; KQ_SPLIT and EXPERT_V2K neutral (kept).

## What changed

**Step 1 (commit 2bff4c713d) - the table and its comments.**
- `engines/qfn/src/core/nv_defaults.cpp`: the sm_61 (`mj == 6 && mn == 1`) table drops the
  `{"SAGUARO_SM75_Q8ROWS1", "1"}` row - the table is now 5 rows (PATTN_SM60, DENSE_F32, KQ_SPLIT, EXPERT_V2K,
  SM61_EXPERT_GRP). The expert-family comment now says two of the sm_75 table's expert rows and records the P40 A/B
  (KQ_SPLIT / EXPERT_V2K neutral on writing, so they stay); a new comment where the row was says the row left in
  1.3.11 with the reporter's numbers and that the rule is opt-in on sm_6x again. The sm_75 / sm_86 / sm_60 tables
  are untouched - a T4 keeps the row via `SAGUARO_SM75_STACK`.
- `engines/qfn/src/kernels/cuda/native_mmvq.cu`: comments only. The block that said "the sm_61 defaults table also
  sets SAGUARO_SM75_Q8ROWS1=1 ... the rule fires on a P40 by default" now says the table no longer sets it (1.3.11,
  the A/B numbers) and the rule is opt-in on a P40; the `dev_class()` inline comment's "(the sm_61 table's row)"
  becomes "(explicit; the sm_61 table dropped it in 1.3.11)". **No behaviour change**: `dev_class()` still reads an
  explicit `SAGUARO_SM75_Q8ROWS1=1` on `major == 6` (native_mmvq.cu:1326-1327, code untouched) and
  `sm61_q8rows1_env()` / its `saguaro q8rows1 sm61:` log line are unchanged, so `SAGUARO_SM61_Q8ROWS1=1` and an
  explicit `SAGUARO_SM75_Q8ROWS1=1` both still turn the rule on, as the plan requires.
- `engines/qfn/include/strata/core/nv_defaults.hpp`: the header's sm_61 comment lists the family as KQ_SPLIT +
  EXPERT_V2K and records SM75_Q8ROWS1's departure.
- `docs/SETTINGS.md` (beyond the plan's literal files, but exactly "the comments that say the sm_61 table sets
  it" - disclosed): the `SAGUARO_SM61_DEFAULTS` row and the `SAGUARO_SM61_Q8ROWS1` row no longer claim the table
  sets / the rule is on by default on a P40; both now record the 1.3.11 removal, the A/B numbers and the two
  opt-in routes.

**Step 2 (commit e875b84f86) - the tests that pin the table.** `git grep` of the name across tools/ and
engines/ found exactly two table pins (tools/test_repeatable_switches.py and serve/env_switches.py only carry the
switch name in their generated switch lists - the switch still exists, unchanged; p40_sweep.sh's comments describe
the switch, not the table, and stay true):
- `engines/qfn/src/core/nv_defaults_test.cpp`: the sm_61 size pins 6 -> 5 (both the main block and the
  SAGUARO_SM61_DEFAULTS=1 re-read); the expert-family check drops SM75_Q8ROWS1; a new check pins that the table
  does NOT carry `SAGUARO_SM75_Q8ROWS1`; the comment blocks updated.
- `engines/qfn/src/kernels/arch_kernel_map_test.cpp`: the `nv_default_env(6, 1).size() == 6` pin -> 5. The sm_75
  pin (9 rows, SM75_Q8ROWS1 still there) is untouched.

**Step 3 (commit 6bac3bf328) - CHANGELOG.md.** One bullet in the 1.3.11 section (after the issue #16 DENSE_F32
bullet): the table drops the row, the reporter's numbers (+1.8 / +3.3 / +1.1 / +1.4 % writing, reads ~±1 %), the
two opt-in routes, KQ_SPLIT / EXPERT_V2K neutral and kept, sm_75 unchanged, the two tests. No names.

## Tests run and results (all CPU-only; no GPU, no engine, no CUDA/HIP binary, no nvidia-smi)

Built with the workflow's flags (`c++ -std=c++20 -O2 -Wall -Wextra -Werror -Iengines/qfn/include`, the CMake
targets' own source sets), binaries and logs under scratch/:
- `scratch/nv_defaults_test` (nv_defaults_test.cpp + nv_defaults.cpp): **OK, rc=0**.
- `scratch/arch_kernel_map_test` (+ nv_defaults.cpp): **OK, rc=0**, all four scenarios (default / q8il / off /
  envrow); its printed sm_61 nv-defaults line now shows the five rows without SM75_Q8ROWS1, the sm_75 line still
  has it (scratch/arch_kernel_map_test.log:15,33).
- `tools/test_settings_doc.py` (5 tests): **OK** - covers the two edited SETTINGS.md rows.
- `tools/check_hip_compat.py`: **rc=0** - covers the comment-only native_mmvq.cu edit.

The last two are checks of the step-1 files I touched beyond the plan's named tests; the plan's "the touched tests
only" is otherwise honoured - no serve-tools or full-suite run.

## Files

engines/qfn/src/core/nv_defaults.cpp, engines/qfn/src/kernels/cuda/native_mmvq.cu,
engines/qfn/include/strata/core/nv_defaults.hpp, docs/SETTINGS.md,
engines/qfn/src/core/nv_defaults_test.cpp, engines/qfn/src/kernels/arch_kernel_map_test.cpp, CHANGELOG.md,
this report. serve/qfn_engine.py and engines/qfn/serve/server.py: not touched (the generator is absent from this
tree, DIVERGENCE.md:717-718, and no serve-side code was needed).

## Deviations, disclosed

- The plan's last line says "REPORT-sm61-q8rows1-off.md untracked"; the run's instructions say to commit it.
  Committed with `git add -f` past the shared info/exclude that names it - the house way the earlier reports in
  this tree's history used (bc098bcf74, 1aebd21068); the manager can overrule.
- docs/SETTINGS.md edited beyond the plan's two named comment sites (see step 1 above): the two rows there assert
  the removed behaviour, so leaving them would have shipped stale docs.

## GPU work left to the manager (nothing GPU was run here)

1. **The confirming A/B on a P40** (the report's own numbers, on this tree): 2x P40, Qwen4 Q8_0, defaults vs
   1.3.11-rc1 - expect writing +1.1 to +3.3 %, reads within ~±1 %, identical text.
2. **The opt-in routes on a P40**: `SAGUARO_SM61_Q8ROWS1=1` still takes the rule and still prints
   `saguaro q8rows1 sm61:` (p40_sweep.sh's identity gate keys on that line); an explicit `SAGUARO_SM75_Q8ROWS1=1`
   still takes the rule on sm_6x but prints no line of its own (pre-existing: only the twin logs) - verify by the
   kernel/speed, or note the missing log line.
3. **T4 unchanged** (optional; the CPU tests already pin it): `SAGUARO_SM75_STACK`'s table still sets
   `SAGUARO_SM75_Q8ROWS1=1`.
4. **Other quants on a P40** (open, see below): the same writing A/B on UD-Q4_K_XL / UD-Q6_K if the manager wants
   the row's departure confirmed beyond Q8_0.

## Open questions

- The A/B measured Q8_0 only ("I haven't checked other quants" - the reference). The rule is the dense **Q8_0**
  GEMV rule and the dense Q8_0 projections are the same across the Qwen4 quants, so the gain should carry to
  UD-Q4_K_XL / UD-Q6_K, but it is unmeasured.
- An explicit `SAGUARO_SM75_Q8ROWS1=1` on sm_6x leaves no engine log line (only the twin prints) - pre-existing,
  unchanged here, but it makes the opt-in route harder to confirm from a log alone.
- KQ_SPLIT / EXPERT_V2K stay on the sm_61 table on one reporter's neutral A/B at 1.3.10 (the plan said keep); a
  card re-measurement of the family as a whole was never done ("the combined card load ... is the A/B that admits
  them" was the old comment's bar).
- With `SAGUARO_Q8_SM60=1` (what the setup writes for all-sm_6x PCs) the packed Pascal kernel covers most Q8_0
  shapes anyway, so the default-path effect on a stock P40 install may be smaller than the bare-kernel A/B suggests
  (the reference itself notes the overlap and that #19's `SAGUARO_QKV_PACKED` may make the rule moot).
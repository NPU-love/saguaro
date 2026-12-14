# REPORT-mtp-passes-multicard - SAGUARO_MTP_DRAFT_PASSES=1 refuses to load on a multi-card layer split

Run of PLAN-mtp-passes-multicard.md (card batch 12-13). Base: saguaro/q1-int-138c (= v1.3.9-beta.1,
f929de19cf). Code-only; no GPU touched anywhere in this run (no engine, no nvidia-smi, no CUDA/HIP
test binary); CPU-only tests; the card checks are the manager's (section 6). No sub-agents; every step
done in this worktree, relative paths only, temp output under scratch/.

## 0. Base disclosure (judgement call, before step 1)

The worktree's branch (saguaro/q1-mtp-passes-multicard) stood at cde67168cb - the 1.3.7-rc1 era, the
merge-base of the int-138c integration - **before** SAGUARO_MTP_DRAFT_PASSES existed (the switch was
wired by int-138c merge 6, 297519a09b; `grep SAGUARO_MTP_DRAFT_PASSES` over the tree found nothing).
The plan names the base as saguaro/q1-int-138c (= v1.3.9-beta.1), so the branch was fast-forwarded
(`git merge --ff-only saguaro/q1-int-138c`, cde67168cb is an ancestor, 211 commits) to f929de19cf
before any work. The fast-forward created no commits; if the manager expected the old pointer, moving
the branch back is the only undo. Everything below is against f929de19cf.

The plan's engine log (bench/card-139/mangonel-fail2/loads/on/mtp-draft-passes/serve.log, "copy it
in") is **not in the worktree** - bench/card-139 does not exist here. The plan quotes the failing line
itself, and that line plus the code is all the analysis needs:

    saguaro serve: SAGUARO_MTP_DRAFT_PASSES: mtp: incompatible shared weights (5081 MiB of 15944 MiB VRAM free on this GPU)

## 1. Where the message is raised, and why a layer split fails it (plan step 1)

**Raised at** engines/qfn/src/core/mtp.cpp:368-373, in `MtpDrafter::load`'s shared-weights path:

```cpp
cudaGetDevice(&device_);   // (mtp.cpp:361) a layer split's last stage on another GPU: the drafter lives there
...
if (shared != nullptr) {
    if (shared->device_ != device_ || shared->g_ != &g || shared->dense_ == nullptr ||
        shared->experts_ == nullptr || shared->rt_dir_ != rt_dir) {
        err = "mtp: incompatible shared weights";
        return false;
    }
```

`device_` is the device **current at the call**; `shared->device_` is the device the solo drafter loaded
on. The call chain: generate.cpp:12473-12491 (`if (batch_mtp && mtp_passes_on)`) ->
`MtpPassRunner::setup` (mtp_pass.cpp:47-81) -> `drafter_.load(rt_dir, g, ss, max_rows, err, window,
&rope_from)` (mtp_pass.cpp:60) -> the check above. The error prints at generate.cpp:12482-12484 with
the `saguaro serve: SAGUARO_MTP_DRAFT_PASSES: ` prefix and `vram_free_note()` (generate.cpp:246-257 -
`cudaMemGetInfo` on the **current** device, which is why the log's "5081 MiB of 15944 MiB ... on this
GPU" is CUDA0's figure, not the drafter card's), then `return 1`: the server refused to start.

**Which weights the passes expect to share** (from the solo drafter `mtp`, the runner's `rope_from`):

- `dense_` - the draft layer's dense weights: `fc_embedding.weight`, `fc_hidden.weight`,
  `self_attn.{q,k,v,o}_proj.weight`, `mlp.shared_expert.{gate,up,down}_proj.weight` (mtp.cpp:493-496's
  required list);
- `experts_` - the 512 routed-expert blobs (mtp.cpp:449-492);
- `tensors_` - the dense index (shared at mtp.cpp:376);
- via `bind` (mtp.cpp:908-922): `dhead_`/`dhead_type_`/`dvocab_`/`n_dvocab_` (the draft head / vocab
  subset) and `head2_`/`head2_rows_` (the SAGUARO_MTP_HEAD2 2-bit copy), plus `wt_`/`head_`.

**On which card they live under --split-layers**: the LAST stage's GPU.

- generate.cpp:5667 `GpuStage* const last_st = stages.empty() ? nullptr : stages.back().get();`
- generate.cpp:5672-5673: `mtp_first` requires `o.batch == 0` - false under --batch-mtp, so in batch
  mode the drafter is never on the first card.
- generate.cpp:7253-7256 (the `on_mtp` guard, comment included):

```cpp
        // with a layer split across GPUs the drafter reads the last stage's residual: it lives on that device
        const strata::core::OnDevice on_mtp(last_st && !mtp_first ? last_st->dev : -1);
```

  which scopes `mtp.load(...)` (generate.cpp:7264) - so `mtp.device()` = `last_st->dev` (CUDA3 on
  mangonel's 4-way split). mtp.cpp:361's comment says the same: "a layer split's last stage on another
  GPU: the drafter lives there".

**Why the split fails the check**: the slot drafters - the working reference - are loaded INSIDE that
`on_mtp` scope (generate.cpp:7359-7383, the `if (!o.mtp.empty())` block ends at :7393), so their
`cudaGetDevice` picks up the last stage's GPU and the same-device check passes. The pass runner's setup
ran OUTSIDE the scope with **no OnDevice guard at all**: the engine thread was on the primary device
(CUDA0 - the only unscoped `cudaSetDevice` is the SAGUARO_PRIMARY_DEVICE pick at generate.cpp:4627-4633;
its own comment at :4617-4618: "Every other device switch in the engine saves and restores the current
device, so this single call is where the primary is picked"; every other switch is a save/restore
`OnDevice`, on_device.hpp:10-20). So the pass drafter's `cudaGetDevice` returned 0 while
`shared->device_` was 3 -> the check failed. On mortar (one RX 9070 XT) both are 0 - the switch loads
and is byte-equal (+0.2 % decode), exactly as reported. The other four check conditions cannot fail
here: `shared->g_` is the same static `draft_geometry` (generate.cpp:7222, passed by the setup);
`dense_`/`experts_` are non-null (the solo load succeeded - it would have exited at :7264); `rt_dir_`
is the same `o.mtp`.

## 2. The fix (plan step 2)

### The reference - how QFN's MTP drafter already finds its shared weights across cards

The slot drafters (batch slots' MTP drafters) share the solo drafter's weights across a layer split by
**loading on the solo drafter's card**. generate.cpp:7355-7358:

```cpp
            // Slot b's drafter lives where the solo drafter does (the guard above: the last stage's GPU), carved from the
            // LAST stage's slot-b session (bslot_ss.back(): stage 0's on one GPU): it borrows that session's context
            // length and RoPE table, which are on that device.  Its PLE history is the first stage's slot session: PLE
            // runs on the first stage, as for the solo drafter (`mtp.set_ple_session(&ss)` above).
```

and the load itself, generate.cpp:7364-7366 - inside the `on_mtp` guard of :7256:

```cpp
                if (!d->load(o.mtp, draft_geometry, *bslot_ss.back()[(size_t) b],
                             strata::program::batch_groups::slot_drafter_rows(o.spec, strata::kernels::kVerifyMaxT),
                             err, o.mtp_window, &mtp)) {
```

The head side is shared by `bind`, which carries its own device guard - mtp.cpp:895
(`const OnDevice on_device(device_);`) - and re-checks the same device identity at mtp.cpp:909-913
("mtp: incompatible shared draft head"). The slot drafters' bind in generate.cpp sits under the same
pattern at runtime (generate.cpp:12417 `const strata::core::OnDevice on_slot_mtp(mtp.device());`), and
every runtime interaction with a drafter is guarded the same way (generate.cpp:18218, :18268, :19522,
:19578, :19606, :19626; the runner's own prepare/round_begin/round_poll/idle at mtp_pass.cpp:84, :127,
:185, :229). **The setup site was the one place missing the guard.**

### The change (commit 28c6f49f48)

generate.cpp:12476 - the pass runner's setup now runs under the same guard:

```cpp
                const strata::core::OnDevice on_pass(mtp.device());
```

so `MtpDrafter::load`'s `cudaGetDevice` picks up the last stage's card, the shared-weights check
passes, and all of the pass drafter's own allocations (mapped staging, arena, `pass_setup`'s attention
scratch - mtp.cpp:1722 guards itself) land on the same card as the shared weights. Everything the pass
graphs then touch lives on that one card: the shared dense weights and experts, the participants' K/V
pools and arenas (all slot drafters are on the last stage's GPU - loaded at :7359-7383 inside the same
`on_mtp` scope), the head (`last_st->head`), the mapped host staging. Single-card and Metal paths are
unchanged: the guard is a no-op when the shared weights are already on the current device, or the
device is -1 (Metal's `load` returns before setting `device_`; on_device.hpp:14).

**The fallback** (same commit): a `setup`/`prepare` failure no longer ends the start. It prints ONE
line - generate.cpp:12482-12484:

```
saguaro serve: SAGUARO_MTP_DRAFT_PASSES: <err> - the passes are off for this start: the batch rounds' MTP drafts run slot by slot instead (<vram note>)
```

and `mtp_pass_ok` (new, generate.cpp:7235) stays false, so every round goes through the per-slot path
(the default path, byte-for-byte the switch-off one). The gather gate is now
`strata::core::mtp_pass_gather(mtp_passes_on, mtp_pass_ok, mtp_pass_runner.live())`
(generate.cpp:18885), the new pure rule in mtp_pass.hpp:89-91 - so the decision is CPU-testable
(step 3). Without the flag a failed setup could not be distinguished at the gather site, and a round
would have reached a half-loaded runner.

**Judgement call to ratify**: the plan makes the fallback conditional ("If that is not possible in
this release"); the fix WAS possible, but the plan's principle - "a default-off speed switch must never
stop a server starting" - is unconditional, and this run cannot verify on a card. A fix that cannot be
card-tested here should not be able to turn the speed switch back into a start hazard: if anything else
in setup fails on mangonel (e.g. the last stage's card is too tight for the pass drafter's own
buffers), the server now starts and drafts per-slot with one clear line instead of refusing to load.
One revert of 28c6f49f48's else-branch restores the old hard-fail if the manager prefers it.

## 3. Files changed and commits

| file | change | commit |
| --- | --- | --- |
| engines/qfn/src/program/generate.cpp | the `on_pass` guard (fix 1), the one-line fallback + `mtp_pass_ok` (fix 2), the gather gate via `mtp_pass_gather`, the mtp_pass.hpp include | 28c6f49f48 |
| engines/qfn/include/strata/core/mtp_pass.hpp | the `mtp_pass_gather` rule (the gather decision, host-only) | 28c6f49f48 |
| engines/qfn/tests/core/mtp_pass_rows_test.cpp | 5 checks pinning `mtp_pass_gather` | 1172276477 |
| REPORT-mtp-passes-multicard.md | this report | (this commit) |

Total: 3 files, +39/-8. serve/qfn_engine.py untouched (the generated-file rule moot); no new env
switch, so serve/env_switches.py and tools/test_repeatable_switches.py are unchanged (the switch's
--repeatable classification at test_repeatable_switches.py:72 still holds: --repeatable pins batch 1,
one slot never forms a pass round - `mtp_pass_no` refuses n < 2 - with or without this fix). No
CHANGELOG/VERSION change: the plan is code-only for 1.3.9 and names neither.

## 4. Tests run and their results (plan step 3; CPU-only, one module at a time)

Interpreters/tools: g++ 14.2.0 (Debian), nvcc 13.1 (/usr/local/cuda/bin/nvcc, off-PATH),
/opt/llm/saguaro/.venv/bin/python. No ROCm on this host. Builds and outputs under scratch/build/.

**The CPU test for the decision** - engines/qfn/tests/core/mtp_pass_rows_test.cpp (the module that
pins mtp_pass.hpp's host rules; CMakeLists.txt:589-593), extended with the 5 gather-gate checks
(tests/core/mtp_pass_rows_test.cpp:103-110: gather on switch+runner+no-round-in-flight; no gather with
the switch off, with a failed setup - the fallback - or with another group's round in flight):

| run | result |
| --- | --- |
| standalone: `g++ -std=c++20 -Wall -Wextra -Iengines/qfn/include -o scratch/build/mtp_pass_rows_test ...` then run | "mtp_pass_rows_test: ok", rc 0, zero warnings |
| cmake CPU build: `cmake -S engines/qfn -B scratch/build/cmake-cpu -DSAGUARO_ENABLE_CUDA=OFF -DSAGUARO_BUILD_TESTS=ON` (configures clean - also proves the CPU test tree is well-formed), `cmake --build --target mtp_pass_rows_test`, `ctest -R "^mtp_pass_rows_test$"` | ctest #33 **Passed**, rc 0 (the same module number int-138c's report recorded) |

Only that one module was run, per the run's rules (the plan names no other test module; the change
touches no Python).

**Syntax checks on the touched files.** The plan says "nvcc -fsyntax-only"; nvcc has no
`-fsyntax-only` (the int-138c report's table: .cu files -> `nvcc -c`, .cpp files ->
`g++ -fsyntax-only`), and no touched file is a .cu - generate.cpp and mtp_pass.cpp are host-compiler
files in the real build (the `strata` and `strata_engine` targets compile .cpp with the host compiler;
CMakeLists.txt:894-899, :1140). Both checks were run anyway:

| file | check | result |
| --- | --- | --- |
| engines/qfn/src/program/generate.cpp | `g++ -fsyntax-only -std=c++20 -DSTRATA_VERSION -Iengines/qfn/include -I/usr/local/cuda/include` | rc 0, zero diagnostics |
| engines/qfn/src/core/mtp_pass.cpp (includes the touched mtp_pass.hpp) | same g++ check | rc 0, zero diagnostics |
| engines/qfn/src/program/generate.cpp | `nvcc -std=c++20 -c` (bonus; not how the build compiles it) | rc 0, zero diagnostics |
| engines/qfn/src/core/mtp_pass.cpp | `nvcc -std=c++20 -c` (bonus) | rc 0, zero diagnostics |
| engines/qfn/include/strata/core/mtp_pass.hpp | compiled via the test TU and mtp_pass.cpp above | rc 0 |

**Repo check:**

| check | result |
| --- | --- |
| `/opt/llm/saguaro/.venv/bin/python tools/check_hip_compat.py` | rc 0 ("every CUDA name and header the HIP build compiles has a mapping..."; the `<string>:1` SyntaxWarning is the tool's own pre-existing output, as int-138c's report noted). Scope note: the tool scans the top-level src/include/tests, not engines/qfn (pre-existing scope); the change adds no CUDA runtime names regardless - `OnDevice` is pre-existing and `mtp_pass_gather` is host-only. |

## 5. What the switch does on a multi-card split after this fix (for the reader of the log)

- Setup succeeds (the expected mangonel outcome): the existing success line, now naming the last
  stage's card - `saguaro generate: SAGUARO_MTP_DRAFT_PASSES: the batch rounds' MTP drafts run in
  passes over the drafting slots (the pass drafter on CUDA3, N MiB of its own)` (generate.cpp:12487-12489).
- Setup still fails for any other reason: the ONE fallback line (section 2) and the server starts,
  drafting per-slot. The start never ends on this switch.
- Switch off (the default): byte-for-byte the per-slot path - `mtp_pass_gather(false, ...)` is false,
  the runner is never set up, never gathered, never polled (generate.cpp:18885; mtp_pass.hpp:89-91).

## 6. Card checks for the manager (GPU - left to the manager, none run here)

**The plan's check (<= 5 min), one load:** on mangonel, the failing batch's own config (4x T4,
--split-layers, --batch-mtp, --mtp ...) with `SAGUARO_MTP_DRAFT_PASSES=1`: start the server. Expected:
the server reaches READY with the success line above on CUDA3 (the last stage) - or, if the last stage's
card cannot carry the pass drafter, the one-line fallback and still READY. Either outcome is the fix
working (the old code refused to start on both). One short decode afterwards confirms drafts flow.

**The rest of the GPU list:**

1. mangonel: the parity gate the SWITCH-TABLE prescribes for this switch - decode 2, 4 and 8 chats
   (`--batch-mtp`, greedy) with `=0` vs `=1` on the 4-T4 split, accepted tokens identical arm for arm
   (on mortar the switch was already byte-equal, +0.2 % decode; the split must not change that).
2. mangonel: the throughput spot - draft-phase time / aggregate tok/s at 2/4 slots, off vs on (the
   switch's point; Basalt #2022 measured +1.32/+3.23/+6.66 % at 2/4/8/16 slots).
3. mangonel: one load with the switch OFF to confirm the default path is untouched on the split
   (the off path is byte-identical by construction - section 5 - but the box should say so).
4. mortar (RX 9070 XT, HIP): rebuild and one load with the switch on - the guard is a no-op on one
   card; expect the same loads-and-byte-equal behavior as before (regression check of the single-card
   path against this change).
5. An AMD box: the real HIP compile of generate.cpp / mtp_pass.cpp (ROCm absent on this host; off-card
   `check_hip_compat.py` rc 0 and no new CUDA names, but the HIP compile is the manager's), plus the
   passes on HIP if the batch asks for them (SWITCH-TABLE's HIP row).
6. The card boxes' full CUDA engine builds (this run did syntax checks only; the engine build and its
   on-card test suite are the manager's).

## 7. Open questions

1. **The base** (section 0): the branch was fast-forwarded from cde67168cb to the plan's stated base
   f929de19cf. If that was not intended, the fast-forward is commit-free and reversible by moving the
   branch pointer.
2. **The engine log** was never copied into the worktree (bench/card-139 absent); the plan's quoted
   line was used. If the full serve.log exists on the bench host, it is worth one look for any second
   failure line - the analysis above stands on the quoted line alone.
3. **The fallback's scope** (section 2's judgement call): added beyond the plan's conditional clause,
   on the unconditional principle. Ratify or revert (one else-branch).
4. **A half-set-up runner's VRAM**: if `setup` succeeds but `prepare` fails, the runner's drafter keeps
   its own allocations (mapped staging, arena rows, the head-logits carve, the pass scratch) until
   shutdown - `MtpPassRunner` has no teardown and adding one was out of scope. Nothing downstream is
    squeezed (the slot sessions are sized earlier, generate.cpp:7132-7138, and the expert arena is
    opened earlier still, generate.cpp:7652 `ArenaExpertSource arena_src;`), and the actual mangonel
    failure mode fails at the shared-weights check before any allocation (mtp.cpp:368 precedes every
    alloc in load).
5. **check_hip_compat.py's scope** (section 4): it does not scan engines/qfn (pre-existing). If the
   manager wants the qfn engine's HIP surface checked by it, that is a tool change, not this fix's.
6. **The 4-T4 VRAM margin**: the pass drafter adds its own buffers on the last stage's card (on mortar
   the success line's "MiB of its own" figures it; expect a few hundred MiB at most - mapped staging +
   the T-row arena + the S-row attention scratch). If mangonel's last T4 is tight, the fallback line
   (not a refusal) is what the start will show - the manager may then want --vram-reserve-mib or a
   smaller --mtp-window on that box.
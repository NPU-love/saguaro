# REPORT-ds4-zero-copy-combine

Plan: `PLAN-ds4-zero-copy-combine.md`, one item — Brief 3 of `ref/REPORT-ds4-qfn-ideas.md`, "Zero-copy combine for
DS4's expert sum" (rank #3). Run off-card: no GPU, no engine, no `nvidia-smi`, no CUDA/HIP test binary.

## 1. The code read the study could not finish (the plan's first step)

The plan's caveat was explicit: *"the study could not confirm DS4 has the round-trip QFN removes — the first step is
the code read; if DS4's combine is already in-place, this drops to 'present'."* It is partly present and partly not,
and the split is not where the study looked.

**QFN's shape** (`engines/qfn/src/core/verify.cpp:454-462`, used at `:2642-2681`): the CPU's missed rows land in the
pinned `m_ymiss_` block; `copy_rows_from_mapped` copies them into `parts_out` in VRAM; `native_moe_combine_multi`
then reads them back off the card. With `SAGUARO_ZERO_COPY_COMBINE` the combine reads `m_ymiss_` in place
(`parts_out = m_ymiss_ + tb * K * N`, `:2681`) and both the copy launch and the VRAM round-trips are gone.

**DS4 has three expert sums, and only one of them has that shape.**

| DS4's sum | where | operands | round-trip? |
|---|---|---|---|
| prompt / chunk `moe_combine`, `moe_combine_rows` | `src/ds4/ds4_model.cu:8334-8336`; kernels `src/ds4/ds4_kernels.cu:4191`, `:4520`, wrappers `:4542`, `:4548` | `c.acc`, `c.y`, `c.pos`, `c.rw` — all device | **no.** The CPU-lane experts are *streamed into VRAM* (`c.ring`, DMA'd by `copy_streamed`), not computed on the host: `run_set` runs them on the card and `moe_combine` sums device rows. The study's `:8317` citation is this path, and it is already in place. |
| async decode (`moe_gate_up` / `moe_down`, `win_experts`) | `src/ds4/ds4_model.cu:28167`, `:28192`, `:28222` | `ma.cpu_part = resps[slot].part[0]` | **no.** `resps` is `cudaHostAlloc(cudaHostAllocMapped \| cudaHostAllocPortable)` (`:6043-6048`) and exl3 reads the part in place — `src/kernels/cuda/exl3.cu:963-966` (`m = __fadd_rn(m, *cpu_part)`), used at `:1076` and at `:736` of the legacy twin (`src/kernels/cuda/exl3_legacy.cu`). This is DS4's `DS4_STREAM_ZC`-era zero copy, already there. |
| host-routed decode (`SAGUARO_DS4_SYNC`, or `SAGUARO_DS4_ASYNC_T` < the window) | `src/ds4/ds4_model.cu:28365-28384` | `d.cpu_part` | **yes — this is the one.** |

The host-routed decode is the exact analogue of QFN's:

```
cpu_experts(l, h_x, ents);                 // the CPU lane computes into the pinned h_part block
... h_part[t*D + e] += wv * y[e] ...
cudaMemcpyAsync(d.cpu_part, h_part, T*D*4, cudaMemcpyHostToDevice, s);   // pinned -> VRAM
combine(d.ed, d.cpu_part, d.sh_out, cm, T, D, d.moe_out, s);             // read back off the card
```

`h_part` is allocated by `halloc` (`:3549`), which is `cudaHostAlloc(..., cudaHostAllocPortable)` — pinned but **not
mapped**, so it has no device pointer and cannot be read in place. `d.cpu_part` is a VRAM buffer
(`dalloc(d, d.cpu_part, W * D, err)`, `:5334`). That H2D copy plus the VRAM read is precisely QFN's
`copy_rows_from_mapped` + `parts_out`.

Two adjacent sites were checked and left alone:

- **ERNIE-5.5** (`ernie_moe`, `:27822-27826`) has the same shape (`h_part` -> `d.e_cpu` -> `ernie_combine`). Left
  alone: a different model, outside this brief, and it has its own card tests. Recorded as open question 3.
- **`DS4_EP`**'s partner partial (`ep_res`) is already `hmap`'d and read in place by `ep_add` (`:18409`, `:28247`).
  Nothing to remove.

So the item is **implemented, not dropped** — the round-trip QFN removes does exist in DS4, just not at the site the
study pointed at. But it is not on the default configuration either, which changes what the manager should measure:
see §4.

## 2. What changed

Commit `7148685191` — `SAGUARO_DS4_ZERO_COPY_COMBINE`, default off, mirroring QFN's opt-in.

**`src/ds4/ds4_model.cu`** (three hunks):

1. `:2233-2246` — the switch, a `Model::Impl` member next to `sync_decode`, with the QFN port credited and the
   measurement shape quoted.
2. `:5626-5630` — `h_part` is allocated by `hmap` (host-mapped, `cudaHostAllocMapped | cudaHostAllocPortable`, or
   `ns_alloc(..., mapped=true)`'s `cudaHostRegisterMapped` + `cudaHostGetDevicePointer` with the `dp == m` check,
   `:3316-3334`) instead of `halloc` when the switch is on. Off: byte-for-byte the old allocation.
3. `:28376-28384` — with the switch on, the `cudaMemcpyAsync` into `d.cpu_part` is skipped and `combine` is handed
   `h_part` directly, so `combine_kernel` (`src/ds4/ds4_kernels.cu:3216`) reads the CPU lane's part where the CPU
   wrote it. A `std::atomic_thread_fence(std::memory_order_seq_cst)` orders the block's stores before the launch —
   the same publish idiom the service thread uses before its `seq` (`:19158-19159`).

**Ordering.** What kept the host from rewriting `h_part` while this layer's reads were still in flight was the copy
sitting in the stream: the next layer's route D2H copies (`:28273-28275`) are enqueued after this layer's combine on
`s`, and the host blocks on `cudaEventSynchronize(d.ev)` (`:28284`) recorded after them, so this layer's combine has
completed by then. Removing the copy does not remove that guarantee — the event still follows the combine in the
stream. Verified single-writer: the host-routed path refuses tensor-parallel layers (`:28264`) and
`forward()` takes `forward_serial` when `par` is false (`:25477`), which runs "the layers device after device" on
one thread (`:25512`); with `par` true the window is async and this path is not taken.

**`serve/env_switches.py`** — regenerated (`tools/gen_env_switch_table.py`); one new name. The file is generated and
`serve/test_legacy_env_warn.py` fails while it is not what the scan gives, so it has to travel with the read.

**`docs/SETTINGS.md`** — one row beside `SAGUARO_DS4_COMBINE_ROWS` (`:1088`), stating the path it applies to and
QFN's measured numbers.

**Not changed:** `d.cpu_part` stays allocated (`kWin * dim` floats, a few hundred KiB) so the off/on A/B differs
only in the copy; ERNIE; `moe_combine` / `moe_combine_rows`; anything under `engines/`.

## 3. Tests run and their results

The plan names no CPU-only test module ("CPU-only: none obvious (kernel-level)"), and the run rule is to run only
the modules the plan names — so **no test module was run**. What was run, and its result:

| what | command | result |
|---|---|---|
| the generated switch table is current | `python tools/gen_env_switch_table.py` then `--check` | 1887 switches written; `--check` **rc 0** |
| the switch name is consistent across code / table / docs | grep over `src/ serve/ docs/` | present in all three, nowhere else |
| the edited file is not grossly malformed | comment/string-stripped bracket balance over `src/ds4/ds4_model.cu` | `{}` 4228/4228, `()` 27040/27040, `[]` 5351/5351 — balanced |

`tools/test_settings_doc.py` was **not** run (not named by the plan); by inspection it cannot be affected — its
server-side check reads `serve/` and `saguaro.py`, and its engine-side check works from the hand-kept
`ENGINE_CHECKED` list, which this switch is not on.

**Nothing was compiled.** There is no `nvcc` or `hipcc` in this environment (`which nvcc hipcc` -> neither) and no
build tree, so `src/ds4/ds4_model.cu` is unverified beyond the balance check above. The compile is item 1 of §5.

No GPU was touched: no CUDA/HIP test binary, no engine, no `nvidia-smi`.

## 4. The card load — and why the plan's named one cannot show anything

The plan asks for *"the card load for the manager (4x T4 EP config: 1/2/4 chats decode, 32K read, greedy
byte-compare vs off)"*. **That load would measure nothing**, for two independent reasons:

1. `SAGUARO_DS4_EP` refuses `DS4_SYNC` outright — `src/ds4/ds4_model.cu:18299`:
   `if (sync_decode || async_max_t < kWin) bad += " DS4_SYNC / DS4_ASYNC_T < 16 (EP runs on async windows only)"`.
   EP and the host-routed path are mutually exclusive.
2. The switch only changes the host-routed path. On the default configuration every window is async
   (`kWin = 16`, `async_max_t` defaults to 16, `:2250`), so `SAGUARO_DS4_ZERO_COPY_COMBINE=1` is a **no-op**
   without `SAGUARO_DS4_SYNC=1`. And a 32K read is a prompt, which takes `moe_combine` — the all-device path this
   change does not touch.

**The load that does exercise it** (4x T4, DS4.1 Flash GGUF, greedy, byte-compare off vs on):

- `SAGUARO_DS4_SYNC=1`, **no EP**, and `par` false — `--tp 1` with no `--threads`, so each GPU takes its own layers
  and `forward()` goes through `forward_serial` (`:25477`). `--tp 4` or `--threads` sets `par` (`:4833`), which makes
  every window async and turns the switch into a no-op. A single-GPU run is the cleanest first arm.
- 1 / 2 / 4 chats decoding; record decode tok/s for the switch off and on.
- Greedy answers compared byte for byte, off vs on — the identity check is the point of the exercise, the speed is
  the bonus.
- A repeat on the RX 9070 XT box if one is free (QFN's upside was there, +1.1 %), and on 2x P40 (QFN saw noise).
- Note for interpretation: `DS4_SYNC` also gives up the async path's overlaps and CUDA graphs
  (`graphs_gate()` refuses `sync_decode`, `:25675`), so absolute decode will be well below the default
  configuration's. The A/B is still valid — same configuration, one switch.

**If the manager would rather not carry a `DS4_SYNC`-only measurement**, the honest verdict is that Brief 3 is
*present, not missing* for the shipped configuration: DS4's async decode and its prompt combine are both already
zero-copy, and this switch only trims the older host-routed decode. That is a legitimate outcome under the plan's
own caveat, and it is the study's open question 1 answered.

## 5. GPU tests owed to the manager

1. **Compile** `src/ds4/ds4_model.cu` (nvcc and, if the tree is built for ROCm, hipcc) and the full engine build —
   no toolchain here, so the change is uncompiled.
2. **Load smoke**: a DS4.1 Flash GGUF load with `SAGUARO_DS4_ZERO_COPY_COMBINE=1` and `SAGUARO_DS4_SYNC=1`,
   confirming `hmap`'s host-mapped `h_part` succeeds on the box (`hmap` falls back to `cudaHostAlloc(Mapped)` when
   `ns_alloc`'s mapped registration fails, and reports through `err` if both fail) and one decode step completes.
3. **The A/B and the byte-compare** of §4, off vs on, per arch the box has.
4. Optional, if ERNIE-5.5 is picked up later (open question 3): the same A/B on `ernie_moe` after the same change
   is applied there.

## 6. Open questions

1. **Is `SAGUARO_DS4_SYNC` worth measuring at all?** It is a live engine switch but is not in `docs/SETTINGS.md`
   (nor is `SAGUARO_DS4_ASYNC_T`), which reads as internal rather than user-facing. If it is internal, Brief 3's
   payoff is confined to a debug path and the right call may be to leave the switch off-by-default and undocumented
   beyond the row added here — or to drop the item.
2. **Should `d.cpu_part`'s allocation be skipped when the switch is on?** It is `kWin * dim` floats of dead VRAM in
   that configuration. Left allocated so the A/B differs only in the copy; it would become
   `(zc_combine || dalloc(...))` in the chain at `:5334`.
3. **ERNIE-5.5's `ernie_moe`** (`:27822-27826`) has the identical shape and would take the identical three-line
   change. Deliberately left out of this brief; it wants its own card test.
4. **A per-arch default.** Brief 2 of the study (`ds4-arch-tables`) is the vehicle for making a measured-exact
   switch on by default per arch. If this one measures exact and faster on sm_75 / gfx12, it belongs in that table.

## 7. Run notes

- **Commits:** `7148685191` (the switch, the generated table, the docs row) and this report's commit.
- **Files changed:** `src/ds4/ds4_model.cu`, `serve/env_switches.py`, `docs/SETTINGS.md`, and this report.
- **Constraints honoured:** stayed inside the worktree, relative paths only, no `cd`, no `git stash`, no sub-agents,
  no `git add -A` (named paths only), no `pkill -f` / `pgrep -f`, no GPU of any kind, no questions asked.
  `scratch/` was not needed (no temp files).
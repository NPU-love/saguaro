# REPORT-p2-concurrency-above-8

Plan: `PLAN-p2-concurrency-above-8.md` (role: coder). FEATURES.md work-queue item 9 (read from
`saguaro/q1-d6-feature-matrix:docs/FEATURES.md`): every engine's setup/menus/servers capped conversations
at 8; QFN's reference fix is `0545c2899` (setup `--parallel` up to 32; the server's note says the engine
runs more in pipelined groups on a layer split). For each other engine (GLM, DS4, MM3, IK2, Ling, Hy4):
find the real engine limit; raise the setup/server caps to it where the engine runs more; say the true
limit where it cannot. No legacy switches. QFN untouched (the plan's reference, already done).

## Base

The branch was 114 commits behind its stated base and HEAD was an ancestor of it, so step 0 was a
fast-forward to `saguaro/release/1.3.0` (`e7a94ed45`, Saguaro 1.3.0-rc4) - a merge move, no commit of
its own. Everything below sits on that base. No GPU was built or run; nothing outside the worktree was
read or written (temp work under `scratch/`, which stayed empty - no temp files were needed).

## The real engine limits (found in the engine code, quoted)

| Engine | True limit | Where the engine says so |
|---|---|---|
| GLM-5.3-Flash | **8** | `src/program/generate.cpp:5514-5517`: `--parallel` validated `1..8` ("--parallel takes 1..8", exit 2), sets `SAGUARO_GLM_SEQS`; `src/core/glm_multi.cu:1125-1126`: `std::max(1, std::min(8, std::atoi(v)))` - the state arenas stop at 8 |
| DeepSeek-V4.1-Flash | **8** | `src/ds4/ds4_main.cpp:4801`: `o.seqs = (int) num("--parallel", 1, 8, true)`; the `num` lambda (`:4712-4722`) exits 2 outside 1..8 |
| MiniMax-M3.1-Flash | **8** | `src/mm3/mm3_model.cu:2187`: `o.seqs = std::max(1, std::min(o.seqs, 8))` (silent clamp); usage `src/mm3/mm3_main.cpp:2321`: "1-8: conversations at once" |
| Inkling 2 Mini | **8** | `src/ik2/ik2_main.cu:8010`: `constexpr int kParMax = 8;` (the step's pinned buffers are sized to it, `:8147-8161`); `:11358`: `g_par = std::clamp(std::atoi(...), 1, kParMax)` (silent clamp) |
| Ling-3.2-air | **no fixed count - the card's memory** | `src/ling/ling_main.cu:2624`: `opt.parallel = std::max(1, std::atoi(...))` - no ceiling; `src/ling/ling_model.cu:1302-1316`: `convs_.assign((size_t) o_.parallel, ...)`, per-conversation spans/graphs on the elastic context cache, all dynamic; the engine refuses `--tp` / a layer split / the elastic cache off, and cannot back what the card has not |
| Hy4-Flash | **1** | no `--parallel` flag at all; `src/hy4/hy4_main.cpp:58`: its `--serve` speaks "maya-mm3's protocol, one conversation"; a second request waits for the first (HY4-FLASH.md Limits) |
| Qwen3.8-Flash-Next (reference) | batch window 8 rows; a layer split runs more in pipelined groups | `serve/qfn_engine.py:3675` `PARALLEL_MAX = 8` + the note from `0545c2899`; setup offers 32 |

## What changed

### Step 1 (`54d60d054`) - `saguaro.py`: the setup's per-family cap is the engine's own, said

- `PARALLEL_ENGINE_MAX` next to `PARALLEL_FAMILIES` (saguaro.py:2533-2550): the engine's cap per family,
  each with the engine's own words - glm/deepseek/minimax 8 (quoting generate.cpp's 1..8 check,
  glm_multi.cu's clamp, ds4_main.cpp's range, mm3_model.cu's min(8)), qfn/qwen4 32 (the batch window's 8
  rows run in pipelined groups on a layer split; the engine says how many it uses - `0545c2899`'s design).
  Ling has no entry on purpose: its cap is the card's, not a number (the fit says how many - step 2).
- `check_parallel` (saguaro.py:2552-2583): above a family's engine cap, `--parallel N` is refused with
  the cap said ("pass --parallel 8 or fewer - the engine runs no more than that"). This gates all three
  entry points (setup `:6750`, the dashboard's server start `:5669`, a plain start `:13141`), so a
  config can no longer carry `--parallel 12` for GLM (whose engine exits 2 on it) - the trap `0545c2899`
  left open when it raised the CLI's choices to 1-32 for every family.
- Inkling 2's refusal no longer says "serves one request at a time" (false - its engine answers up to 8
  where one GPU holds every expert): it now says the engine's true limit (8, kParMax) and points at the
  Models page / the config's own `--parallel`, the two paths that do set them. (Wiring `--parallel` into
  the Inkling 2 command line itself is FEATURES item 24, a separate deferred item - not this plan.)
- Hy4's refusal is unchanged: it already says the true limit ("Hy4-Flash serves one request at a
  time"), pinned by `tools/test_setup_hy4.py:84-85`.
- The `--parallel` CLI help now states each family's cap (GLM/DeepSeek/MiniMax at most 8 - their
  engines' own cap; Qwen3.8-Flash-Next up to 32; Ling as many as the card's memory backs).

### Step 2 (`f697d88fd`) - Ling's Answers at once goes to 32 where the card backs it

- `tools/ling_fit.py:327`: `PARALLEL_MAX` 8 -> 32. The old comment said it was "the count every engine's
  menu stops at, as saguaro-ik2's kParMax" - a menu convention, not an engine limit (Ling's engine has
  no kParMax). It is now the menu's ceiling, as the command line's 32; `max_parallel`'s VRAM fit is the
  true per-card number and still refuses what the card does not back.
- `serve/models.py` ling branch (`:723-730`): the page's cap 8 -> 32, comment saying the engine has no
  fixed conversation count and the card's memory is the limit.
- `serve/models.py` comments on the four 8-capped branches (ik2 `:772-775`, minimax `:822-827`, ds4
  `:861-865`, glm `:899-903`): each now says its 8 is the engine's own cap, with the engine's file -
  the limit said where it cannot go higher. No behaviour change (the page already stopped at 8).
- Tests: `tools/test_ling_fit.py` `test_parallel_room` re-pinned (24 GB class at 32K now backs 16, past
  the old menu's 8; `PARALLEL_MAX == 32` pinned); `tools/test_setup_ling.py`
  `test_several_answers_at_once` extended (`--parallel 16` on the 24 GB card at 32K passes, 17 refused);
  `serve/test_models.py` gains `ling_cfg` + `test_ling_answers_at_once_up_to_thirty_two` (the page
  writes 16, refuses 33/0/"lots").

### Step 3 (`25504e211`) - docs say the true limits

- `docs/LING.md`: the engine has no fixed conversation count (the card's memory is the limit); the setup
  and menu offer up to 32 as the command line does and refuse a number the card does not back; the 24 GB
  class figure at 32K corrected 8 -> 16 (what `max_parallel` now says).
- `docs/INKLING2-MINI.md` Limits: answers at once are up to 8 - the engine's own cap, its step buffers
  sized to it - set on the Models page or in the config's own `--parallel` (the setup's command line does
  not take the flag for Inkling 2).
- Hy4: nothing to say - its docs and both refusals already state one conversation at a time.

## Files changed

- `saguaro.py` (check_parallel's per-family caps, the Inkling 2 refusal's true limit, the CLI help)
- `serve/models.py` (Ling's cap 32; the 8-capped branches' comments cite their engine)
- `tools/ling_fit.py` (`PARALLEL_MAX` 8 -> 32, comment)
- `docs/LING.md`, `docs/INKLING2-MINI.md`
- `tools/test_maya_parallel.py` (new `EngineCapsTests`: the 8-caps said, 32 for QFN/Qwen4, Inkling 2's
  refusal names its limit, Hy4's stays), `tools/test_ling_fit.py`, `tools/test_setup_ling.py`,
  `serve/test_models.py` (new Ling page test + `ling_cfg` fixture)

No engine code (C++/CUDA/Metal) was touched - no GPU build was owed. `serve/qfn_engine.py` was not
edited (QFN is the plan's reference and stays as `0545c2899` left it; no re-extract owed).

## Tests run (CPU-only, one module at a time; all green)

| Module | Result |
|---|---|
| `tools.test_maya_parallel` | 15 OK (was 11; +4 `EngineCapsTests`) |
| `tools.test_setup_hy4` | 35 OK |
| `tools.test_setup_qfn` | 169 OK (1 skipped) |
| `tools.test_setup_ik2` | 69 OK |
| `tools.test_setup_ds4` | 83 OK |
| `tools.test_setup_mm3` | 31 OK |
| `tools.test_setup_qwen4` | 91 OK |
| `tools.test_setup_ling` | 37 OK (extended) |
| `tools.test_ling_fit` | 14 OK (re-pinned) |
| `serve.test_models` | 66 OK (+1 Ling page test) |
| `tools.test_docs_new_engines` | 7 OK |

`py_compile` clean on `saguaro.py` and the touched modules (the suites import them).

## GPU tests left to the manager (none run here - the cards serve other work)

No engine binary changed, so the card list is the new numbers' first real run:

1. **Ling above 8** (the setup can now write what the menu never could): on a 24 GB-class card, Ling at
   32K with `--parallel 16` (what `max_parallel` offers): `READY ... multi=16`; 16 conversations decode
   at once; per-rid `STOP`/`PAUSE <rid>`; a prompt's reuse across turns; the server's 16 places and
   `/v1/status`'s concurrency. The engine's >8 path has never run on a card (the menu stopped at 8) -
   this is the one genuinely new shape.
2. **Ling refusal edge**: `--parallel 17` on that card refuses at the setup with the fitting number
   (16) said; the engine at a hand-written 17 either backs it or refuses at its start (whichever the
   elastic cache does) - note which, for the docs.
3. **Regression sanity** (engines untouched, caps now enforced before the engine): GLM/DS4/MM3 start
   once each with `--parallel 8` (the engine's own cap, still accepted); `--parallel 9` is refused by
   the CLI before the config changes (CPU-checkable, but a live pass confirms the message on screen).

## Open questions

1. **QFN's page and question still stop at 8** while its CLI goes to 32: `serve/models.py`'s qfn branch
   (`:791`, pinned by `serve/test_models.py:449`'s `{"parallel": 9}` refusal) and the setup's
   "Answers at once (1-8)?" question (`saguaro.py:9766`). `0545c2899` raised only the CLI and the
   server's note, and the plan treats QFN as done - raising the page/question to 32 is a consistency
   follow-up, deliberately not taken here.
2. **Inkling 2's command line** still refuses `--parallel` outright (FEATURES item 24, "IK2's
   `--parallel` refused by check_parallel", deferred since 1.2.6). This plan only made the refusal tell
   the truth about the engine's limit; wiring `a.parallel` into `write_config_ik2` (with
   `ik2_fit_user_flags`' layout check) is item 24's work.
3. **MM3 and IK2 clamp silently** above 8 in the engine (mm3_model.cu:2187, ik2_main.cu:11358) where
   GLM and DS4 refuse. The setup now refuses above 8, so no config written by the setup reaches the
   clamp; a hand-written one above 8 is still clamped without a word. An engine-side NOTE would need a
   C++ change (a GPU build) - left to the manager or a follow-up.
4. **ERNIE** (the same `saguaro-ds4` engine as DeepSeek, whose `--parallel` takes 1..8) is still refused
   by `check_parallel` as "one request at a time". ERNIE is not among the plan's six engines; if its
   serve path answers several, that is the same follow-up as item 2 above.
5. **Ling's offered counts past 8 are unmeasured**: `max_parallel`'s fit says 16 at 32K on a 24 GB card
   (VRAM arithmetic only); the interleave means 16 conversations each get a 16th of the decode. Whether
   that trade is worth offering as the menu's number (vs. capping Ling's menu lower, say 16) is a
   tuning question for the manager's card runs.
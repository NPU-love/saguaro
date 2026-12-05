# REPORT — p4-crash-trace-page-all

Plan: `PLAN-p4-crash-trace-page-all.md` — FEATURES.md work-queue items 21 (fatal-signal stack trace) and 22
(crash page on a failed load) for every engine that lacks them. Base: this worktree at `e2ff07527` on the
saguaro/release/1.3.0 line. Item text read from `saguaro/q1-d6-feature-matrix:docs/FEATURES.md`; references
checked as commits: QFN `3b94f71dc`, DS4 `f2bed8f91`, MM3 `3c6bd2002`, Ling `ed010710e`/`8dc04ed26`, crash
page `b99538ed5`.

## What changed

**No engine or server code needed changing: both items are already fully present on this base.** The plan's
premise ("GLM, IK2, Hy4 lack them") was true of the feature-matrix branch's snapshot, but the 1.3.0 base this
worktree sits on already carries both — the matrix's `?` cells are stale (see open questions). What was missing
was any test pinning the parity, so a refactor could silently drop it from one engine. That is what this run
adds.

### Item 21 — fatal-signal stack trace (already on the base, verified)

- Shared handler: `include/maya/platform/fatal_trace.hpp` — QFN's `3b94f71dc` handler as
  `maya::platform::install_fatal_trace()`: SIGSEGV/SIGBUS/SIGABRT/SIGFPE/SIGILL print `backtrace()` to stderr
  (the engine log; frames as file offsets for addr2line), then retake the default action. Linux only, as QFN's
  is; the non-Linux install is the documented no-op.
- Installed at the top of every line engine's main, before the model loads (the DS4 port pattern `f2bed8f91`):
  - GLM (`saguaro-glm`, CMakeLists.txt:884): `src/program/generate.cpp:19` include, `:5446` install (`3b1eea285`)
  - DS4 (`maya-ds4`; ERNIE-5.5-Flash rides the same engine): `src/ds4/ds4_main.cpp:43`, `:4645` (`f2bed8f91`)
  - MM3: `src/mm3/mm3_main.cpp:72`, `:2332` (`3c6bd2002`)
  - Hy4: `src/hy4/hy4_main.cpp:119`, `:1945` (`c8ba315f6`)
  - IK2/Inkling (`saguaro-ik2`/`maya-ik2`): `src/ik2/ik2_main.cu:44`, `:11301` (`d5289f86a`)
  - Ling: `src/ling/ling_main.cu:25`, `:2528` (`8dc04ed26`, the a2 parity brief 5 port of `ed010710e`)
- QFN keeps its own identical copy (`engines/qfn/src/program/generate.cpp:2886-2918`, installed in main at
  `:2918`); the compiled Qwen4 runs on the QFN engine, so it is covered by it.

### Item 22 — crash page on a failed load (already on the base, verified)

`b99538ed5` (P125m phase 2) made the page engine-agnostic through the shared server; every engine config
routes through `serve/server.py`'s `engine_kind` to one of two drivers, and both carry the crash fields:

- Line driver (every engine but the qfn ones): `StrataEngine`'s before-READY death raises `EngineStartFailed`
  carrying `exit_code` (the process) and `lines` (the engine's last ~20 log lines) — `serve/server.py:921-931`,
  raise at `:1774-1775`.
- Batch driver (QFN, and any `arch: qwen4exp` config — the compiled Qwen4, the Mac's saguaro-qwen4-metal):
  `EngineDied` gets the same two fields — `serve/qfn_engine.py:429`, `:965-966`; generator source
  `engines/qfn/serve/server.py:742`, `:1415-1416` (the extracted copy is exact; nothing hand-edited).
- The standing page: `LoadState.fail` reads the fields off either exception (`serve/server.py:10202-10215`),
  `/health` of a failed load answers `crashed`/`exit_code`/`exit` (`engine_exit_words`, `:1643`)/`lines`/`again`
  (`:10283-10292`), `POST /api/load-again` → `start_again` (`:10366`, `:10507`) notes the config for
  saguaro.py's RESTART_EXIT loop, and `serve/web/starting.js`' crash view draws the code, a scrollable log box
  and the load-again / last-good buttons.

### The new file (this run's only change)

- `tools/test_crash_trace_page_parity.py` (201 lines, commit `841e7787e`) — 8 checks pinning the parity per
  engine: the header is QFN's handler with the five signals and the SIG_DFL re-raise; every line engine's main
  includes it and installs it within the first lines of main; QFN's own copy is installed in its main; the
  handler proved on a host binary (raise(SIGSEGV) prints `saguaro: FATAL signal 11 - stack` and dies by signal
  11 — Ling's landing smoke `8dc04ed26`, made a permanent test, skips without a host compiler); the routing
  table (every engine binary → line driver, qfn/qwen4exp → batch); both drivers' field attaches; and the
  standing page's reads (`/health` fields, load-again, the crash view's tokens).

## Tests run and results (CPU-only, one module at a time, house venv)

| Module | Result |
| --- | --- |
| `python -m unittest tools.test_crash_trace_page_parity -v` (new) | **8 OK** (0.4 s) |
| `python -m unittest serve.test_load_crash -v` (the reference commit's end-to-end crash-page module: a real subprocess engine dying — exit 43 and a SIGKILL — through StrataEngine, the crash health and its page over HTTP, start_again's refusals and its note, main() standing and load-again ending with RESTART_EXIT 76, the crash view on Node) | **18 OK** (5.1 s) |

No GPU ran: no CUDA/HIP binaries, no engine, no nvidia-smi. The handler smoke compiles and runs a host-only
binary under `scratch/` (cleaned up). Nothing outside the worktree was read, listed or written.

## GPU tests left to the manager (card list)

1. **Fatal trace on a real card, per engine** (the matrix's "unverified" half): build each engine with its
   normal card build (saguaro-glm, maya-ds4 incl. ERNIE, maya-mm3, maya-hy4, saguaro-ik2, saguaro-ling,
   saguaro-qfn/Qwen4-compiled), run one that takes a fatal signal (a real crash or an injected one), and check
   the engine log carries `saguaro: FATAL signal N - stack (…frames), saguaro_fatal_trace at 0x…` plus the
   frame list; resolve a frame with `addr2line -f -C -e <exe> <frame - (printed - nm -C <exe> | grep
   saguaro_fatal_trace)>` (the header's comment says the formula).
2. **Crash page on a real failed load, per engine family**: a config whose engine dies before READY on a card
   (e.g. a VRAM-starved load) — `/health` carries `crashed`/`exit_code`/`exit`/`lines`, the starting page draws
   the crash view, and under a saguaro.sh / START-SAGUARO.bat start the load-again button restarts this config
   and last-good offers the previous one.
3. **Windows**: the handler is a no-op off Linux by design — confirm the Windows engine builds are unaffected —
   and check a crashed engine's page decodes the NTSTATUS via `engine_exit_words`.

## Open questions

1. **Stale matrix**: `saguaro/q1-d6-feature-matrix:docs/FEATURES.md` still shows `?` for GLM/IK2/Hy4/Qwen4 on
   both rows (its table predates `3b1eea285`/`d5289f86a`/`c8ba315f6` and reads the crash page as QFN-only
   though `b99538ed5` is in its own history). This branch carries no `docs/FEATURES.md`; updating that table is
   the matrix branch owner's doc task, not done here.
2. **Metal engines**: `src/metal/main.cpp` and `src/ik2/metal/ik2_metal_main.cpp` carry no stack trace — the
   reference handler is Linux-only by design (QFN's too), and the header's non-Linux install is a documented
   no-op. macOS `backtrace()` would be a follow-up if Mac crash stacks are wanted; the crash page still covers
   them (they route through the line driver).
3. **Branch point**: this worktree's HEAD was 126 commits behind the `saguaro/release/1.3.0` tip (all unrelated
   qfn-geo work). No merge was attempted — the plan names no rebase, and the two items are complete on the base
   as it stands.
4. **QFN-only extras**: the SIGUSR1 host-ring dump (P125z2, `engines/qfn/src/program/generate.cpp:2919+`) and
   the `SAGUARO_FATAL_EXIT_S` override are QFN features beyond items 21/22's scope; not ported, not owed.
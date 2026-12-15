# REVIEW-RESULT - ds4-dspark-1214-cal: FIX-FIRST

FIX-FIRST

Reviewed `git diff aaf9e5805a68cb598fca0620db7a5a79ad56b708..HEAD` (5 commits: `dfaaa63a95` step 1, `8523bf0d1a`
step 2, `b2211a408a` step 3, `f364a3a096` step 4, `6902973c0a` the REPORT; 9 files, +998/-4) against
`PLAN-ds4-dspark-1214-cal.md` and `REPORT-ds4-dspark-1214-cal.md`, read-only. Steps 1-3 are sound (the geometry
chain pinned, the measure path verified and pinned, the VRAM tool correct). Step 4 - the arm script, the branch's
headlin tool, the one that answers the plan's -28 %-question - **cannot produce its figures on a real box**: it
parses engine-log lines that never reach `engine.log` (HIGH-1). On the box every arm would FAIL with
"did not answer its chats to a natural stop" (and the 2/4-chat arms additionally "no DSpark drafts offered"),
whatever the drafter does. Fix HIGH-1 before the manager runs anything.

## FINDINGS

### HIGH-1 - the arm tool reads DONE/DP/VRAM-panel lines from `engine.log`; those are the engine's STDOUT lines and never reach the log - every arm FAILs on a real box

`tools/card_tests/dspark1214_arms.py:75-134` (`parse_facts`) counts the arm's figures from `DONE` lines
(`:87-101`, `DONE_RE` `:54`), the DSpark/lookup split from `DP` lines (`:102-107`, `DP_RE` `:55-56`) and the
drafter's VRAM from the `VRAM dev=... drafter=` panel (`:120-122`, `VRAM_RE` `:60`), out of
`srv.read_engine_log()` (`:199`). But `serve/server.py:1804-1805` starts the engine with `stdout=subprocess.PIPE,
stderr=self.log` - the engine's stdout is consumed in-process (`_pump` `serve/server.py:2011-2033`, the request
routers `:2056-2106`, `_parse_done` `:2359-2366`) and **never written to the log**; only the engine's stderr (plus
the server's own tee'd `[saguaro]` lines, `serve/server.py:12152-12167`) reaches `engine.log`. The DONE lines
(`src/ds4/ds4_main.cpp:2566` single, `:2915` parallel), the DP lines (`:2563`, `:2911`) and the VRAM panel
(built `src/ds4/ds4_model.cu:29308-29320`, printed to stdout `src/ds4/ds4_main.cpp:921`, `:1009-1012`) are all
`std::printf` - stdout. The repo itself records this fact: `tools/card_tests/burst_edit_ab.py`'s commit
(`15c1fa1148`, an ancestor of the base) - "the metrics are the engine's own, read off the engine log's stderr
(which IS the log - serve/server.py:1773; the stdout DONE lines are consumed in-process and never reach it)".

What a real `engine.log` holds for one arm (the ds4 engine's stderr): the single path's serve line
(`src/ds4/ds4_main.cpp:2571-2578`: prompt/generated/decode-ms/CPU-lane), the kept line (`:2579`, only when
`d_off > 0`: "drafts X of Y kept (DSpark A of B)"), the drafter's CPU-lane line (`:2584`, single path only, and
only with `SAGUARO_DS4_DRAFT_VRAM` set), the multi path's per-request line (`:2925-2932`: "... N generated in X
ms (...; drafts A of B kept, DSpark C of D)"), the load's cap line (`src/ds4/ds4_model.cu:9593`, stderr) and the
refusal (`src/ds4/ds4_main.cpp:5627-5629`, stderr). Of the tool's four sources, three are absent from the log;
of the three that exist, `KEPT_RE` (`:57`) matches only the single path's kept line, and the multi path's
request line (", DSpark C of D)") matches none of the tool's regexes.

Consequence on the box, demonstrated in `scratch/review_logsim.py` (a log holding exactly the lines the engine
writes, run through the tool's own `parse_facts`/`grade`): single arm - `done_lines=0`, `answered=False`, no VRAM
panel; parallel arm - `done_lines=0`, `ds_offered=0`. `grade` (`:204-232`) then FAILs every arm: "did not answer
its chats to a natural stop" (the gate needs the DONE lines' finishes, `:133-134`) and, for the 2/4-chat arms,
"no DSpark drafts offered - the drafter loaded but never proposed" (`:220-221`). The acceptance rate, tok/s and
VRAM figures the plan's item 4 exists for are never produced; the run is a wall of misleading FAILs.

The CPU tests do not catch it because they feed the parsers synthetic logs containing the stdout lines
(`tools/card_tests/test_dspark1214_arms.py:22-49`: `single_log`/`parallel_log` embed DONE/DP/VRAM lines) - the
tests pin the wrong contract. (The same latent defect exists in the pre-existing `tools/card_tests/dflash_vs_mtp.py:89-113`,
an ancestor of the base and out of this diff's scope - the new tool copied its pattern; `burst_edit_ab.py` shows
the correct one beside it.)

Fix direction (the author's/manager's call): parse the stderr serve lines that ARE in the log (single:
`ds4_main.cpp:2571` + `:2579`; multi: `:2925-2932`), take the natural-stop gate from the HTTP answers'
`finish_reason` - which the tool already collects via `cardrun.answer_of` (`dspark1214_arms.py:198`;
`dflash_vs_mtp.py:112-113` gates on it) - and/or read the draft counters from the server's in-process state
(`serve/server.py:2359-2366`) or the response; then re-pin the tests on logs shaped like the real ones.

### MEDIUM-1 - the default OFF arm (`--dspark off`) LOADS the drafter: the OFF baseline is not the plan's "without it", and the report does not say so

The arm's default `--drafting-list off,on` (`dspark1214_arms.py:239`) sets `--dspark off` on the OFF arm. The
engine treats `off` and `none` differently: `src/ds4/ds4_main.cpp:5386-5391` - `o.dspark = v != "none"` ("none:
not even loaded"), so `off` loads the mtp blocks (`src/ds4/ds4_model.cu:4959`: `if (!o.dspark) g.n_mtp = 0`) and
their VRAM (the pack's room math counts the `mtp.*` tensors whenever `o.dspark`, `ds4_model.cu:4884-4888`), with
`spec = false` - drafter loaded, idle. With the arm's `--draft-env` on both arms (the plan's cap-32 precedent),
the OFF arm carries the ~2.5 GB drafter footprint REPORT §3 bounds. The engine's own speed calibration compares
`none` (not loaded) vs `on` (`tools/calibrate_ds4.py:111`: `("none", "none", "without drafting")`), and the
plan's reference point is 1214 solo "without it" (-28 % vs 1017). The REPORT's §3/§4 never disclose the
off/none difference, so a manager reading the OFF arm's tok/s as "no drafter" underestimates the drafter's gain
by the drafter's own VRAM pressure on the trunk's experts - the very question the branch exists for. The correct
baseline is runnable (`--drafting-list none,on`) but see NIT-1: the grader breaks on it.

### NIT-1 - `grade()` hardcodes the "off"/"on" modes and ignores `--drafting-list`: the correct baseline (none,on) FAILs spuriously, longer lists drop arms silently

`dspark1214_arms.py:204-232`: `grade` reads `results.get((par, "off"))` / `results.get((par, "on"))` (`:209`)
and never looks at its `modes` argument, while `main` stores every arm under `(par, mode)` for each mode in
`--drafting-list` (`:254-265`). With `--drafting-list none,on` - the baseline MEDIUM-1 asks for, and the value
the stock config itself writes (`saguaro.py:9448-9449`) - the "none" arm's figures are stored under a key
`grade` never reads: `results.get((par, "off"))` is None → "the arm did not run" → a spurious FAIL for a run
that worked. A longer list (e.g. `off,on,none`) runs and pays a server start for arms `grade` never grades.
The default `off,on` works, which is why the 12 CPU tests (all off/on) are green.

### NIT-2 - REPORT §1's "read as `SAGUARO_DS4_DRAFT_VRAM` or `DS4_DRAFT_VRAM`": only the prefixed spelling is read

The table (`REPORT-ds4-dspark-1214-cal.md:27`) repeats the engine's own comment (`src/ds4/ds4_model.cu:8799`:
"read as SAGUARO_DS4_DRAFT_VRAM, or DS4_DRAFT_VRAM"), but `saguaro_env("DS4_DRAFT_VRAM")` reads only
`SAGUARO_DS4_DRAFT_VRAM` (`include/maya/platform/saguaro_env.hpp:10-12`: "reads SAGUARO_DS4_READ_HELP, and only
that (no bare DS4_* / HY4_* fallback)"); the bare spelling appears nowhere in `src/` (`grep` over the tree: the
only bare-ish hit is the pre-existing duplicated `getenv("SAGUARO_DS4_DRAFT_VRAM")` at `src/ds4/ds4_main.cpp:2583`
- both sides the same name, dead code, pre-existing). The arm passes the prefixed spelling
(`dspark1214_arms.py:241-242`), so nothing functional breaks - the report's phrasing is just inaccurate about
pre-existing engine behaviour.

### NIT-3 - the `--trunk` fix turns the empty-trunk crash from TypeError into IndexError, still unhandled and unworded

`tools/ds4/drafter_pack_gguf.py:142`: `sorted(trunk.glob("*.gguf"))[0]` - correct for the reported bug (the old
`next(sorted(...))` was a `TypeError` on any list, so the trunk path never ran; the setup's 1214 converter calls
without `--trunk`, `saguaro.py:8500-8501`, confirming the path was latent). An empty trunk folder now raises a
bare `IndexError` where the old code raised a bare `TypeError` - both unhandled, neither says "the trunk folder
holds no .gguf". Pre-existing shape, the fix is the minimal correct one; a worded refusal would be nicer.

## CHECKS THAT PASSED

* **Feature OFF unchanged / byte-identical paths**: the only production-code change in the diff is the one-line
  `--trunk` fix (`drafter_pack_gguf.py:142`) on a path that previously crashed, so there is no prior behaviour to
  preserve; without `--trunk` the geometry is the file's own keys else the `DSPARK_V41_FLASH` fallback
  (`drafter_pack_gguf.py:132-152`), pinned by the new tests. No engine source, no `serve/`, no `saguaro.py`
  change; every new tool is opt-in (the manager runs it). `serve/qfn_engine.py` (the generated file) is not in
  the diff - the generated-file rule is moot and honoured.
* **The geometry chain (plan item 1)**: `DSPARK_V41_FLASH` = block 5 / noise 128799 / markov rank 256 / 128
  experts top 3 / layers 37-39 (`tools/ds4/pack_gguf.py:222-224`) - the plan's numbers, pinned by
  `test_ds4_drafter.py`'s new test; the six keys are what the engine reads (`src/ds4/ds4_model.cu:614-616`,
  `d_block` 0 + no `mtp.0.attn.wq_a` = not loaded, `:617-620`); the pack writes them to `ds4.txt` and the
  drafter's tensors as `t mtp.*` (`pack_gguf.py:671-688`); `dspark_fill` fills what the trunk lacks from the
  drafter's `.json` (`pack_gguf.py:235-254`), matching the manifest's 1214 note (all but `noise_token_id`).
* **The measure path (plan item 2) - the answer is yes, verified**: `write_config_ds4` writes `--dspark none`
  off `CDS.has_drafter`'s `t mtp.` lines (`saguaro.py:9448-9449`, `tools/calibrate_ds4.py:70-79`);
  `needs_speed_calibration` gates on family + drafter + no recorded calibration, the `--parallel` gate MiniMax's
  alone (`saguaro.py:6463-6476`); `speed_calibration` dispatches deepseek → `speed_calibration_ds4`
  (`saguaro.py:6505-6506`) → `CDS.run`/`with_dspark` (`tools/calibrate_ds4.py:98-123`, `saguaro.py:6626-6678`);
  the calibration's acceptance counters come from the in-process DONE parse (`serve/server.py:2359-2366`), which
  the 1214 engine's DONE shape feeds (`ds4_main.cpp:2566`, multi re-parsed at `serve/server.py:2937`/`:2968`);
  `set_up_ds4`'s 1214 path converts into the model's own `dspark/` and names `--drafter` explicitly
  (`saguaro.py:9620-9631`, `:8486-8505`). Both new step-2 tests pin real code paths.
* **The VRAM tool (plan item 3)**: `drafter_vram.py`'s split/cap arithmetic checked against the engine's
  placement (`ds4_model.cu:8795-8845` `draft_caps`/`vram_cap`, single cap for all blocks suffices for 1214's
  three identical blocks); the report's figures trace to the worktree's anchors (markov 132.6 MB = 2 x
  129280 x 256 x 2 B; seed fc 83.6 MB = 15360 x 5120 / 32 x 34 B - the map report's shapes
  `ref/REPORT-ds4-1214-dflash-map.md:18,22-23`; cap-32 experts 3 x 32 x ~18.9 MB ≈ 1.8 GB, residual ~5.4 GB).
* **Locks / threads / stdout**: no new lock anywhere in the diff, no nested acquire; the tool's
  `ThreadPoolExecutor` (`dspark1214_arms.py:196-197`) shares no mutable state (results via `pool.map`); the tool
  writes no interleaved engine stdout - log reading happens after the replies, `srv.stop()` in `finally`
  (`:200-201`).
* **Tests re-run, one at a time, CPU only, `TMPDIR=scratch`, `nvidia-smi` stubbed for `test_setup_ds4`** - all
  green, counts matching the report exactly: `tools.test_drafter_pack_gguf` 13 OK, `tools.test_ds4_drafter` 13
  OK, `tools.test_setup_ds4` 128 OK, `tools.test_drafter_vram` 4 OK, `tools/card_tests/test_dspark1214_arms.py`
  12 OK; `dspark1214_arms.py --help` rc 0; `py_compile` clean on the four new/changed tool files. Caveat per
  HIGH-1: the arms module's 12 checks pin the parsers against synthetic logs no real `engine.log` holds.
* **Engine/report citations spot-verified**: the refusal (`ds4_main.cpp:5627-5629`), `DRAFT_COST`
  (`:5637-5642`, `docs/SETTINGS.md:1110`), `ROUND_LOG` (`docs/SETTINGS.md:1810`), `MARKOV_Q8`
  (`ds4_model.cu:4685-4692`), the cap line (`ds4_model.cu:9593`), the CPU-lane line (`ds4_main.cpp:2583-2587`,
  single path only - noted in HIGH-1), the DONE/DP field shapes vs the parsers' field indices
  (`ds4_main.cpp:2566`/`:2915` - the mapping is right; the lines' location in the log is the bug).
* **Hygiene**: no paths outside the repo and no secrets in the diff (the two `api_key` grep hits are docstring
  prose about the test copy having none); commit structure matches the report's table one-per-step plus the
  REPORT; no attribution trailers (`git log --format` grep clean); `PLAN-ds4-dspark-1214-cal.md` untracked (the
  shared exclude names it, `git check-ignore`), `scratch/` gitignored (`.gitignore:22`), the REPORT force-added
  past the exclude - the house way.
* **This review**: no GPU, no engine, no CUDA/HIP binary, no `nvidia-smi` load (the stub under `scratch/bin/`);
  relative paths only, no `cd`, no `git stash`, no sub-agents, no questions asked; `scratch/review_logsim.py`
  and the test runs' temp files under `scratch/`; `REVIEW-RESULT.md` the only file written and committed
  (named path, force-added past the shared exclude that names it, the `051046c729` precedent).

## GPU LIST OWED TO THE MANAGER (re-stated from the report; item 4 BLOCKED by HIGH-1)

1. The real conversion: `python tools/ds4/drafter_pack_gguf.py --dflash <the real dflash gguf> --list` (expect 0
   UNMAPPED), then the real conversion + pack (setup's `ds4_1214_drafter_step` does both).
2. The embed/head order confirmation: `python tools/ds4/dspark_ref.py --dump <dump> --shards <1017 drafter shards>
   --pack <the pack> --head` - settles the `markov_w1`/`markov_w2` pair (REPORT open question 1).
3. The exact VRAM budget: `python tools/ds4/drafter_vram.py --dspark <model>/dspark/dspark.json --vram-cap 32`.
4. **The six arms** - `tools/card_tests/dspark1214_arms.py` - **do not run until HIGH-1 is fixed** (and decide
   the OFF baseline per MEDIUM-1/NIT-1: `none` vs `off`). Then with and without `--draft-env`
   (`SAGUARO_DS4_DRAFT_VRAM=32 SAGUARO_DS4_DRAFT_COST=1`).
5. The optional A/Bs the arm's `--draft-env` carries: `SAGUARO_DS4_MARKOV_Q8=1`,
   `SAGUARO_DS4_DRAFT_DEV`/`SAGUARO_DS4_DRAFT_GPU`, `SAGUARO_DS4_ROUND_LOG`.
6. The standing CUDA sm_75 build precondition (the branch changes no engine source; the int-1310d build record
   covers the merge).
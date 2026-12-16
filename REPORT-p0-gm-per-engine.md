# REPORT-p0-gm-per-engine - the GM (memory) gate step per engine (PLAN-p0-gm-per-engine, the 1.4 migration's P0 item 3; base: gate-longctx = RCA step D for QFN)

The plan, item by item, and the commits that carry them:

| Plan item | Commit | What it carries |
|---|---|---|
| 1. the long-ctx step to every production engine (QFN/Qwen4, DS4, GLM; each named in the output) + the impossible-config check (skip line until force_config exists) | `f0e1298366` | the step's per-engine loop, `tools/config_names.py`'s `engine_plan`, the tool's engine naming and session-folder generalization, `longctx_impossible_skip` |
| 2. the 1M conversation from a saved file prepared once per release (a tools/ script builds it), not re-read every gate | `c6724e8752` | `tools/qwen4/prepare_long_session.py`, `long_ctx_check.py --prepared-session` (the ctx-file item), the gate step's artifact branch |
| 3. any refusal or truncation within max_context fails the step; the Paul 12-15 lines must fail it | `487c514162` | the refusal parser's DS4/GLM lines, the restore parser's DS4/GLM evidence, the Paul-lines pin unchanged |
| 4. CPU tests with fakes; card time is the manager's | `4475f6036a` | `tools/qwen4/test_long_ctx_check.py` (22 tests), the test pins of items 1-3's commits |

Run unattended, no GPU touched (no CUDA/HIP binary, no engine, no server start that loads a model, no
nvidia-smi): the step's first real runs are the manager's, listed in section 3.  Relative paths only;
scratch/ (the dry-run outputs, the tests' temp folders) stays out of the tree.

## 1. What changed

### f0e1298366 - step 1 (item 1): the step per production engine

- **The loop**: `tools/release_gate.py`'s long-ctx step now runs once per production engine the install
  carries - QFN/Qwen4, DS4, GLM (the plan's list; SPEC VER-4 / D-036: the GM gate holds for every production
  engine from P0) - on the install's own config per engine, the most recently used one per family.  Each
  engine is named in the output: `long-ctx [<family>]: <config>` per engine, the tool's own
  `engine: <family> (<label>)` and `long-ctx [<family>]: PASS/FAIL` inside the run.  One engine's FAIL fails
  the step (`exit $RC`); an install without any production config says so.  `--config` names one config and
  covers its engine alone.
- **The engine plan**: `tools/config_names.py`'s `engine_plan(root, only)` - one config per family of
  `PRODUCTION_ENGINES = ("qfn", "deepseek", "glm")` (maya_quants.family_of; the non-production families -
  hy4, ik2, ling, minimax - out), newest per family, the production order fixed; its `--engine-plan` CLI
  (with `--config` to narrow) is what the step's script calls on the install.
- **The tool is engine-general**: `tools/qwen4/long_ctx_check.py` reads the engine from the config and names
  it; the saved-conversation folder is the engine's own - QFN's `--session-dir`, DS4's
  `SAGUARO_DS4_SLOT_DIR`, GLM's `SAGUARO_GLM_SLOT_DIR` (the setup's kept_conversations keys) - moved to the
  work folder so a run never writes the install's production state (set with a NOTE when a config names none;
  QFN without `--session-dir` still fails the config: the restore item needs it).  The turn-save wait reads
  the other engines' own save lines: DS4's `wrote a conversation to` (ds4_main.cpp's note - no token count,
  any write inside the conversation's own window counts) and GLM's `glm slots: (fast )?save <n> positions`
  (glm_fast_path.cu - the count rule as QFN's, the RAM move excluded).
- **The impossible-config check**: `longctx_impossible_skip()` - the SKIP line naming CTX-3 and force_config
  (a config CTX-3 rejects must be refused at load with the numbers - need vs have, the largest term, a
  suggested valid config - and run under `force_config: true` labelled FORCED; SPEC CTX-3/CTX-7, D-019).
  Neither is in this tree yet, so each engine run prints the skip line naming them (the plan item 1: "until
  then a skip line naming it"); the check is owed when they land (section 3, item 6).
- docs/RELEASE-CHECKS.md item 7 carries the per-engine scope; tools/test_release_gate.py: the step's pins
  updated (the plan call, the loop, `exit $RC`, `--config` narrowing) + EnginePlan over fake installs + the
  skip line's pin.

### c6724e8752 - step 2 (item 2): the 1M conversation from a per-release saved file

- **The builder**: `tools/qwen4/prepare_long_session.py` - run once per release per host, on the host's
  production config (any engine): the install's own server.py, the config copied with only its port, log and
  the engine's saved-conversation folder moved (long_ctx_check's own lifecycle - the `ServerProc` /
  `copied_config` refactor this commit extracts, so both tools copy a config one way), one conversation grown
  in agent-style turns to `--target` (the config's `--max-context` by default - the plan's 1M) with the
  needle planted and checked (long_ctx_check's growth and verdicts), its turn save waited for in the
  engine's saved-conversation folder, and the artifact written: `DIR/session.json` (format
  `saguaro-longctx-session` v1: family, engine label, config, exe, target, needle, the conversation's history
  exactly as answered, its token count, seed, created, the save's line) + `DIR/sessions/` (the saved-
  conversation files; an existing sessions/ is replaced - a re-prepare never leaves a stale file).  A target
  the box cannot hold fails HERE, at the first refusal or truncation - the artifact only ever exists for a
  box that holds its configured context.
- **The reader**: `long_ctx_check.py --prepared-session DIR`: the artifact checked against the run before the
  server starts (`load_prepared` - missing / malformed / another engine's / another context's / another
  needle's fails with the reason, never silently grown past) and its files seeded into the run's folder
  before the start (`seed_sessions` - the engine reads its folder at start).  With it, the max_context
  conversation is NOT grown live: the **ctx-file** item restores it from the saved file and checks the needle
  AND the restore's own lines - the 1M read is paid once, there (VER-4: "each phase pays the 1M read once" -
  once per gate run) - and the restore item then covers the grown 200K conversation alone.  Without it the
  conversation grows live (grow-ctx), as before; the dry-run's plan names either shape.
- **The gate's branch**: the step picks the artifact up by convention - `$BETA/longctx-session-<engine>`
  (the builder's default `--out`) - passing `--prepared-session` when it is there and NOTEing the live grow
  (naming the builder) when it is not.  The decision to fall back rather than fail is mine (section 4,
  item 3): the gate stays runnable before the first per-release prepare, and the NOTE says what is missing.
- `ServerProc.stop`'s `killpg` on an already-exited server no longer escapes the run's verdict (the
  ProcessLookupError the refactor surfaced - a dead server's exit is the run's FAIL, printed).

### 487c514162 - step 3 (item 3): refusals and truncation on every engine

- **Refusals** (`LONGCTX_REFUSAL_RE`): GLM's elastic refusals - the context budget's "has no room for
  another conversation's state" (glm_multi.cu:849) and the "no expert slots left to give a context" err
  (:570), the lines that stand after paul-kv-giveway-164k-2's item E too - and item E's own last-resort
  refusals on DS4 and GLM ("the expert cache beyond the load's take room gave all it can" - ds4_model.cu's
  el_deep_take; "the expert pool gave all it can" - glm_multi.cu's pool_give; b2c4736473, merged in the
  1.3.10 rc but not in this branch: "gave all it can" names both, so the parser catches them the day they
  land).  The give-down line itself ("the expert cache gives down to its working minimum") stays clean - the
  cache yielding is not a refusal, and the refusal that follows names itself - as do the resident-budget's
  "has no room for any tier" (generate.cpp:7747) and DS4's load-time "has no room for its parts"
  (ds4_model.cu:8689 - a load error the step's server-start fails on).
- **Restore evidence** (`LONGCTX_RESTORE_RE`): DS4's slot keep taking a conversation back ("took back a
  <n>-token conversation" - ds4_main.cpp's note, on stderr and as the NOTE the server echoes) and GLM's slot
  take from disk ("glm slots: fast take <n> positions" - glm_fast_path.cu; the RAM move stays out - not a
  restore of a saved conversation).  The restore item now proves the restore on DS4 and GLM, not only QFN.
- **Truncation**: unchanged from the base - the needle (planted in the first turn, checked in the last) is
  truncation's detector, `longctx_needle_verdict` fails a needle turn that ended `length` or lost the fact,
  and the whole-run refusal scan covers every request's error body.  The growth is built so the needle turn's
  prompt lands under the context with the answer's budget inside it (usage.prompt_tokens-driven), so a
  refusal within max_context is always a bug - and always fails.
- **The Paul 12-15 lines**: unchanged, still pinned to FAIL the parser (LongCtxParsing's
  test_the_paul_12_15_lines_fail_it) - a build that repeats them fails the step on every engine.

### 4475f6036a - step 4 (item 4): the CPU tests with fakes

- **tools/qwen4/test_long_ctx_check.py** (22 tests, the house pattern - scratch/ temp folders, never /tmp;
  no server, no engine, no GPU, the one live process a `pass` that exits before it is stopped): the session
  folder per family (moved / set / left to the caller's FAIL / unknown family says so; copied_config leaves
  the caller's config untouched - the args/env copy this commit adds), the artifact's round trip and
  load_prepared's refusals with their reasons, seed_sessions, the turn-save wait's per-engine lines over
  fake logs (QFN's counted lines, GLM's disk saves with the RAM move out, DS4's uncounted write-aside), both
  tools' dry runs on fake QFN/DS4/GLM configs as subprocesses (the engine named, the skip line, the ctx-file
  item with the artifact and the live grow without it, the bad artifact failing BEFORE any server starts),
  ServerProc's quiet stop, the engine labels.
- tools/test_release_gate.py grew the pins of items 1-3's commits along the way (section 1 above): 144 ->
  153 tests (the 9 new: 2 step-script + 4 EnginePlan + 1 skip line + 1 prepared-session branch + 1
  DS4/GLM refusal parsing; the restore-evidence pin extended with DS4's two lines and GLM's disk take, the
  RAM take and ctx_source=gpu staying clean).

## 2. Tests run and their results (all CPU-only)

- `/opt/llm/saguaro/.venv/bin/python -m unittest tools.test_release_gate` - **153 tests OK** (the 9 new over
  the 144 prior, all prior unchanged).  Run once after step 3 and once more after step 4's commits (the
  second run is the record above); intermediate runs during development caught only the new tests' own bugs
  (a fixed artifact path in the test helper, a wrong index), never the tree's.
- `/opt/llm/saguaro/.venv/bin/python -m unittest tools.qwen4.test_long_ctx_check` - **22 tests OK** (the new
  module), run once after step 4's fixes.
- `python3 -m py_compile` clean on every touched file; the gate's `--dry-run` (mangonel, paul, win) prints
  and runs nothing, the generated long-ctx scripts `bash -n` clean on every host (the module's own
  SyntaxOfTheGeneratedScripts test covers them); the tools' `--dry-run` on fake QFN/DS4/GLM configs print
  the plan (engine named, skip line, either item shape) and send nothing.

No GPU, no engine, no server start that loads a model, no nvidia-smi.

## 3. GPU owed to the manager (none run here)

1. **`prepare_long_session.py`'s first real run, per host and per engine** (QFN on each host that carries
   it; DS4 and GLM on their hosts): builds the per-release artifact (`<install>/longctx-session-<engine>/`)
   and measures the save timing - the soft part of this plan.  QFN's turn-save write-behind lands ~120 s
   after the turn (the base's --save-timeout 300 covers it); DS4 writes a conversation aside when another
   takes the model or its RAM budget spills (an active conversation may not be written at all before the
   run ends - the tool's save FAIL names this and --save-timeout is the knob); GLM's fast save writes on
   displacement and it waits for background writes at exit.  If DS4's save never lands for a conversation
   that stays resident, the fix is an eviction nudge in the prepare tool or a flush at exit - the run
   measures which.
2. **`long_ctx_check.py`'s first per-engine run per host** - especially DS4 and GLM (QFN's shape is the
   base's, already run): the restore evidence lines on the live engines (DS4's "took back a <n>-token
   conversation", GLM's "glm slots: fast take <n> positions" - both pinned from source, the first run
   confirms the needle turn's lines carry them), the save-wait lines, the pair, and the whole-run refusal
   scan.  A restore item that fails for lack of a line is the parser owed the engine's real line (the
   gate-longctx report's open question 1's shape).
3. **The ctx-file item with the artifact**: the 1M conversation restored from the saved file (the read paid
   once), and the validation path on a wrong-engine / wrong-context artifact (FAIL with the reason, before
   any server starts - the CPU tests cover the shape; the run confirms on a real one).
4. **The full gate run with the per-engine step on all hosts** (mangonel, mortar, paul, mac; win SKIPs
   without a card): the step's wall time per host - hosts carrying all three engines pay up to 3x the
   long-ctx time, while the artifact removes the grow-ctx column (the base report's biggest: ~17-40 min per
   host at 1M) from every run after the first.  Measure and correct the base report's section 3.
5. **The pair on the 1-slot host** (Paul's `SAGUARO_ELASTIC_SLOTS=1`): inherited from gate-longctx, now per
   engine where the box carries one.
6. **The impossible-config check when CTX-3 and force_config land** (D-019/D-039): replace
   `longctx_impossible_skip`'s line with the real check - a config the planner rejects refused at load with
   the numbers (need vs have per device and host, the largest term, a suggested valid config), and a
   `force_config: true` run labelled FORCED (the load line, /metrics' saguaro_forced, /health) - the gate
   itself never runs forced (CTX-7).  The skip line's wording names both, so the day they land the step says
   what is missing until then is on the record.
7. **The guaranteed-context line** (the base's open question 1, correction B): unchanged by this plan - when
   paul-kv-giveway-164k-2's engine side lands, pin its wording against `GUARANTEED_RE` and the prepare tool's
   target choice.

## 4. Open questions

1. **DS4/GLM save timing vs the wait** (section 3, item 1): the prepare tool waits for a conversation's save
   to reach the engine's folder before writing the artifact; QFN's write-behind is known (~120 s), DS4's and
   GLM's write-aside timing is not measured in this tree.  The FAIL message and --save-timeout (600 s
   default in the builder) are the knobs; the first run measures.
2. **GLM's restore evidence on the needle turn**: "glm slots: fast take <n> positions" is pinned from
   glm_fast_path.cu (the disk take; the RAM-take variant excluded by the parser).  Whether the needle turn's
   take is the disk take on a real restore - and whether GLM's line carries the position count the same way
   on every path (fast vs sync) - the first run confirms.
3. **The missing-artifact fallback is a NOTE, not a FAIL** (my decision, c6724e8752): the step grows the
   max_context conversation live when `<install>/longctx-session-<engine>/` is not there, saying so and
   naming the builder.  The plan says the 1M conversation "comes from a saved file prepared once per
   release" - if the manager wants the gate to REQUIRE the artifact (fail without it), that is a one-line
   change in the step's branch; the fallback keeps the gate runnable before the first per-release prepare.
4. **"Restore of both from disk" with the artifact**: the 1M conversation's restore-from-disk IS the ctx-file
   item (its needle turn restores from the saved file - the 1M read paid once, there, per VER-4's "each
   phase pays the 1M read once"); the restart's restore item then covers the grown 200K conversation.  The
   alternative reading - re-restore the 1M conversation after the restart too - would pay the 1M read twice
   per run; the plan's item 2 says not to.
5. **Item E's lines are forward-compatible**: b2c4736473 is merged in the 1.3.10 rc branch, not in this
   one - the refusal parser names them now ("gave all it can") so the GM gate catches them on DS4/GLM the
   day the rc's merge lands here.  Until then a pre-E build's DS4/GLM refusal wording (if any differs) is
   not covered - the first per-engine run (section 3, item 2) is the witness.
6. **The pair still grows live** (two >=128K conversations at once): the plan's item 2 names only the 1M
   conversation; a prepared pair would be a second artifact kind - not built.
7. **The win host's step stays single-config**: the VM has no GPU passthrough (the step SKIPs before any
   work) and its install sets up Qwen4 only; the tool names the engine whatever the host runs, so a cardless
   run's output still names it.
8. **One config per engine family**: `engine_plan` takes the most recently used config per family - a host
   running two configs of the same engine (two Qwen4 quants) covers the newer one, the production one.  If
   the manager wants every config gated, the plan call takes a flag; the GM spec says "every production
   engine", not every config.
9. **CHANGELOG**: no entry added - the gate step is an internal QA tool and gate-longctx's and the soak
   step's commits set the precedent (the base report's open question 6, carried).
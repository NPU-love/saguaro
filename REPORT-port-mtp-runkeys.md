# REPORT-port-mtp-runkeys (Strata #9404, MIT credit)

The port's record: what changed and why, the files, the tests run and their results, the card-137-style notes for
the manager's card A/B (both keys as arms, T4 + P40), the GPU tests left to the manager, and the open questions.
Base: `5e3df4a14f` (Saguaro 1.3.6), branch `saguaro/q1-port-mtp-runkeys`. No GPU touched: nothing built, no engine
run, no nvidia-smi; the run rules' worktree-only paths kept (the plan's source report and the card-137 notes were
read from this tree's git history, section 8).

## 1. What changed and why

Strata #9404 (up-smp-1212 report section 2.2, FOR-1.3.8, PORT-S): the QFN engine's MTP drafter already carries two
speed flags - `--mtp-q4 all|proj|head` (the draft layer's projections and/or draft head as 4-bit copies; the field
at engines/qfn/src/program/generate.cpp:1075-1076, the parser's own all/proj/head refusal at :3705-3710, the
`mtp.set_q4` call at :7162) and `--spec-min-p P` (how sure the draft layer must be to extend a verify window by
another guess; the default 0.0 at :975, the parse at :3630, the solo-mode floor at :18560-18563) - but the
run-config surface lacked them: serve/models.py's QFN_KEYS carried no `mtp_q4` / `spec_min_p` key, so neither knob
was readable, settable or validatable through a config's settings.

The port exposes both keys in QFN_KEYS with their fall-back validation:

- **Read** (`_settings_of`, serve/models.py:558): `mtp_q4` the raw flag value or None; `spec_min_p` `_float` of the
  flag or None - the same shape the decimal settings (dspark_conf, cache_gb) read with.
- **Write** (`_apply`, serve/models.py:883-892): `mtp_q4` takes `all`, `proj` or `head` or empty - anything else a
  ValueError ("MTP 4-bit: all, proj or head, or empty for the engine's own"), mirroring the engine parser's own
  refusal (generate.cpp:3707-3709, which exits 2); `spec_min_p` goes through `_dec` (a number from 0 to 1 or empty -
  the range the runtime `strata_tune` key already validates at serve/server.py:2385-2388 and
  serve/qfn_engine.py:1795-1798, and the clamp the engine's own runtime path applies at generate.cpp:24098).
- **Fall-back**: empty drops the flag, so the engine falls back to its own defaults - `mtp_q4` unset (off),
  `spec_min_p` 0.0. **Defaults UNCHANGED**: upstream's hardcoded 0.5 min-p is NOT imported as ours (the survey's
  open question 5; ours stays the engine's 0.0 at generate.cpp:975), and the A/B below decides any default move.
- **Written only where it changes**: a flag the config does not have is added only when its value is set, and
  dropped only when it is there to drop - the GLM branch's expert_cache/prefill guard's shape
  (serve/models.py:992-999), so a config without the flags keeps its command byte-identical through a settings
  round-trip (an older engine keeps its command).

No engine code, no driver code: the driver hands the config's args straight to the engine
(serve/qfn_engine.py's `engine_args`, :3957-4015, and `repeatable_sanitize`, :4062, drops neither flag), and the
setup already writes `--spec-min-p` (saguaro.py:11114 the Flash-Next configs' 0.7, :11873 Qwen4's 0.5, and
`migrate_qwen4_spec_min_p` at :14552-14568 Qwen4's measured 0.7 -> 0.5 move) - the keys make those values visible
and settable per config through the settings schema instead of only by hand.

NOTICE.md carries the Strata PR #9404 MIT credit (the survey's section 6: the section 1/2 ports credit at port
time), before the closing compatibility line.

## 2. Files

| file | what changed | commit |
| --- | --- | --- |
| serve/models.py | QFN_KEYS gains `mtp_q4`, `spec_min_p` (:109-110); `_settings_of`'s qfn branch reads both (:558); `_apply`'s qfn branch writes both with the validation and the written-where-it-changes guard (:883-892) | e3d609edac |
| NOTICE.md | the Strata PR #9404 credit paragraph (idea port: the keys are this tree's plumbing over the engine's existing flags) | e3d609edac |
| serve/test_models.py | `test_qfn_read`'s exact settings dict carries the two keys (`mtp_q4` None, `spec_min_p` 0.7 - the fixture's own `--spec-min-p`); the new `test_qfn_mtp_q4_and_spec_min_p` pins both directions and the refusals | 5c65fe8a34 |
| REPORT-port-mtp-runkeys.md | this report | (this commit) |

Deliberately NOT touched: serve/qfn_engine.py (no driver change owed - section 1; and the generator pair
engines/qfn/serve/server.py + tools/saguaro/extract_qfn_engine.py does not exist in this tree, the file's own header
saying "This file is the source"), engines/qfn/src/program/generate.cpp (the flags pre-exist), saguaro.py (the
setup's own values stay), serve/web/models.js (no Models page field for the keys - section 7's open question 1),
CHANGELOG.md / VERSION (the plan scoped the port to the keys, the tests and this report; the tree is at the 1.3.6
release with no unreleased section - the integration adds the line for 1.3.8).

## 3. Tests run and their results (CPU only, one at a time)

The plan names the off-card tests for the key plumbing; the two modules are serve/test_models.py (the key
plumbing's own module) and serve/test_new_engines_ui.py (its QfnSettings class pins the QFN_KEYS <-> settings_of
invariant at :204 and the full-settings round-trip at :208-209, both touched by the change). Both ran against the
final tree state:

- `/opt/llm/saguaro/.venv/bin/python -m py_compile serve/models.py` - OK.
- `/opt/llm/saguaro/.venv/bin/python -m unittest serve.test_models -v` - **Ran 70 tests ... OK** (the new
  `test_qfn_mtp_q4_and_spec_min_p` green: each of mtp_q4's all/proj/head writes and reads back, clearing drops the
  flag; spec_min_p's 0 / 0.25 / 0.5 / 0.7 / 1 write as `%g` and read back, 0 staying a value and empty dropping the
  flag; the refusals mtp_q4 full/HEAD/q4/4/True and spec_min_p 1.5/-0.1/high/True; and the no-flag config's
  nothing-moves round-trip with a value appending).
- `/opt/llm/saguaro/.venv/bin/python -m unittest serve.test_new_engines_ui -v` - **Ran 47 tests ... OK** (its
  QfnSettings: the settings key set still equals QFN_KEYS minus env, the full-settings apply still moves nothing,
  every written arg still names a flag generate.cpp's parser reads - `--mtp-q4` and `--spec-min-p` are among them,
  :3705 / :3630 - so the module's soundness check passes with the new keys written). The run prints two pre-existing
  ResourceWarnings from its node-subprocess tests; unrelated to this change, the module is OK.

No other module was run (the run brief's rule); the change is serve-side Python only - no C++ was built, so no
engine test or build is owed from this run.

## 4. The card-137-style notes - both keys as arms (the manager's card A/B, T4 + P40)

The survey's card list for #9404: "T4 A/B - `--mtp-q4 head` off/on decode tok/s, and a min-p 0.5 confirmation on our
Q8G path." The plan: both keys as arms, card A/B later on T4 + P40. The notes below follow
scratch/card-137/arms.json's registry shape (commit e59b83cac8's set, extracted to scratch/card-137-arms.json for
this run) with one deviation the shape cannot carry: these arms are **config-level, not env** - each arm is one
engine start with the key written into the config (by hand in the config's "args", or through
POST /api/models/settings now that the keys are in QFN_KEYS), so card_ab.py's env arms do not carry them; the
manager edits the config per arm (the cardrun.py test-copy start shape, its own log and session folder, never the
live box's sessions) or regenerates the set with a config-arms extension.

```json
"mtp-runkeys": {
  "desc": "port-mtp-runkeys (Strata #9404): the MTP drafter's two speed knobs as run-config keys - the config's --mtp-q4 (all|proj|head: the draft layer's projections and/or draft head as 4-bit copies) and --spec-min-p (the draft's confidence floor). The engine flags pre-exist (generate.cpp:1075-1076/:3705-3710, :975/:3630); the port is serve/models.py's plumbing only, no engine code. CONFIG-LEVEL arms (not env): one start per arm with the key in the config's args; the config must run the MTP drafter (--mtp) with drafting on. exact: false - the verify window decides every committed token, so greedy answers are expected equal to the off arm's, but a near-tie can round differently on a T4 (the Inkling 2 hint's caveat): any diff is reported, not failed. Upstream's numbers are sm_86 (dual 3060/3080Ti, IQ4_XS trunk, layer-split 18): --mtp-q4 head decode +5.5%; min-p 0.5 confirmed (0.3 and 0.7 cost -8%/-7%); our Q8G path already changes the Q8_0 mix on Turing, so the A/B decides - and the setup's own Qwen4 migration (saguaro.py's migrate_qwen4_spec_min_p, 0.7 -> 0.5 measured +3.7% on the 9070 XT) is the precedent for a default moving on our cards.",
  "hosts": ["mangonel", "paul"],
  "exact": false,
  "arms": [
    {"name": "q4-off",   "desc": "no --mtp-q4 (the engine's own: the draft layer's fp copies) - the baseline", "config": {}, "exact": false},
    {"name": "q4-all",   "desc": "--mtp-q4 all: the projections AND the head as 4-bit copies (the most bytes saved per draft step)", "config": {"mtp_q4": "all"}, "exact": false},
    {"name": "q4-proj",  "desc": "--mtp-q4 proj: the projections only", "config": {"mtp_q4": "proj"}, "exact": false},
    {"name": "q4-head",  "desc": "--mtp-q4 head: the draft head only (upstream's measured winner, +5.5% decode on sm_86)", "config": {"mtp_q4": "head"}, "exact": false},
    {"name": "minp-00",  "desc": "--spec-min-p 0: the engine's default - every draft extends the window (the key's empty value drops the flag to it)", "config": {"spec_min_p": 0}, "exact": false},
    {"name": "minp-05",  "desc": "--spec-min-p 0.5: upstream's value - the confirmation on our Q8G path (the Qwen4 migration's precedent; the Flash-Next config's own baseline is its setup's 0.7, saguaro.py:11114)", "config": {"spec_min_p": 0.5}, "exact": false}
  ]
}
```

How to run (the manager): the two groups are independent - the q4 arms at the config's own min-p, the minp arms at
the config's own mtp_q4 - so a T4 pass is `q4-off` vs `q4-head` first (the survey's pair; `q4-all` / `q4-proj` if
the head moves), then `minp-05` against the config's standing `--spec-min-p` (0.7 on a Flash-Next config as the
setup writes it; 0 on one that never had the flag). P40 (paul, sm_61, CUDA 12.x only - CUDA 13 dropped sm_61) runs
the same pairs where its config drafts. The figures are the engine's own (its serve lines' decode tok/s, the
draft-acceptance figures the engine logs); the answers' equality is checked per arm against `q4-off` / the config's
own baseline and any diff reported with the near-tie caveat. The box rules are card-137's: mangonel's cards are
shared with the live web UI (each arm under five minutes, the house hold first), the clock lock opt-in
(`--lock-clocks`; without it the figures carry the clock caveat - two clock states on one card moved an unchanged
binary's decode +-47% on paul's night-1 sweep).

## 5. GPU tests left to the manager

- The card A/B above (T4 mangonel + P40 paul): the q4 arm pair's decode tok/s and the min-p confirmation, the
  answers' equality reported per arm, the engine's start proof (the engine's serve line carries the `spec_min_p=`
  figure - generate.cpp:15493/:15510, the shape test_dashboard.py:533 parses - matching the arm's config).
- The engine build carrying the tree (no engine code changed by this port, so the 1.3.6 build already carries the
  flags; a rebuild is only owed with whatever else the integration lands).
- Nothing else: the port is serve-side Python, and its behaviour is pinned off-card (section 3). No card run is
  owed for correctness - the keys write flags the engine already reads, and empty writes no flag at all.

## 6. What was verified here (off-card, no GPU, no engine, no server started)

- The plumbing both directions on the fixture config and on a no-flag config: read, write, read-back, clear,
  refuse, round-trip (serve/test_models.py's new test, section 3).
- The QFN_KEYS <-> settings_of invariant and the full-settings round-trip through the page's send shape
  (serve/test_new_engines_ui.py's QfnSettings, section 3).
- The driver's pass-through read: `engine_args` (serve/qfn_engine.py:3957-4015) hands the config's args to the
  engine and `repeatable_sanitize` (:4062-4104) drops neither flag - so a written key reaches the engine's parser
  (generate.cpp:3630 / :3705) unchanged.
- The page's round-trip without a UI field read: models.js's draft initialises from the server's settings
  (:137) and `toSend` copies every key, converting only the NUMS/DECS lists (:151-164) - the two new keys pass
  through as read, and the server applies through models.apply (serve/server.py:5108); the Reset path's filter
  (serve/models.py:1164-1165) carries them once an as_set_up holds them.
- py_compile over serve/models.py and serve/test_models.py.

## 7. Open questions

1. **The Models page has no field for the two keys** - the plan scoped the port to serve/models.py's QFN_KEYS. The
   keys round-trip through the page's settings draft and are settable by hand or through the settings API, but the
   page renders no row (serve/web/models.js's qfnFields). If the manager wants page fields, that is a follow-up
   (qfnFields rows + a choices entry); the survey's port item asked only for the run-config surface.
2. **#9404's min-p semantics (the survey's open question 5)**: the key is exposed with OUR default (empty -> the
   engine's 0.0); whether 0.5 should become a default anywhere (the Flash-Next setup writes 0.7, saguaro.py:11114;
   Qwen4's migration already moved 0.7 -> 0.5 on the 9070 XT's measurement) is the T4/P40 A/B's call (section 4),
   not this port's.
3. **--mtp-q4's value on our cards is unmeasured**: upstream's +5.5% is sm_86 with an IQ4_XS trunk; our Q8G path
   changes the Q8_0 mix on Turing (the survey's caveat), so whether head/all/proj is worth defaulting or advertising
   waits on the T4 A/B.
4. **CHANGELOG / VERSION**: the plan scoped the port to the keys, the tests and this report; no CHANGELOG line and
   no VERSION bump were made (the tree is at the 1.3.6 release; the plan tags the port 1.3.8) - the integration
   adds the line.
5. **--mtp-draft-vocab** (generate.cpp:1077-1078, the draft head's token subset from a file) is the third flag the
   survey's section 2.2 named; the plan scoped only the two keys, so it is not exposed - a follow-up if the manager
   wants it (it would need a file picker or a path validation the two keys do not).

## 8. Disclosures

- The plan's source - /data/llm/saguaro-q1-up-smp-1212/REPORT-up-smp-1212.md - is outside this worktree and the run
  rules refuse it. Its section 2.2 was read from THIS tree's git history instead: commit 339e27cf71 (up-smp-1212's
  own survey commit) added the report, and its section 2.2 is extracted to scratch/up-smp-1212-report.md for this
  run. The card-137 notes came the same way (commit e59b83cac8's scratch/card-137/, extracted to
  scratch/card-137-README.md / -arms.json / -SWITCH-TABLE.md); that set is not in this branch's tree (it lives on
  the card-prep branch), so the notes in section 4 are written against the extracted registry shape.
- The plan's "scratch/card-137-style notes in REPORT" is read as: the notes live in this report, in the
  card-137 registry's shape (section 4). No scratch file was committed (scratch/ is gitignored, .gitignore:22).
- REPORT-*.md is named by the shared info/exclude (a task-specific line, queried through git check-ignore only);
  this report is force-added named-path past it, the house way cf. 3ed8498dad / 327538c5ae. The PLAN stays
  uncommitted per both the plan and the house rule.
- No attribution lines (no Co-Authored-By / Claude-Session / Assisted-by) in any commit; named-path commits only;
  no sub-agents; no questions asked; relative paths only; no cd / git stash / pkill -f / pgrep -f; temp files under
  scratch/ only; no GPU, no engine, no nvidia-smi.
# REVIEW-RESULT - port-mtp-runkeys (Strata #9404)

MERGE-WITH-NITS

Reviewed `git diff 5e3df4a14f8b8631b72e6be5b3d7d430d3127e5f..HEAD` (3 commits: e3d609edac models.py + NOTICE,
5c65fe8a34 the tests, 88c1204787 the REPORT) against PLAN-port-mtp-runkeys.md and REPORT-port-mtp-runkeys.md.
No correctness bug found; the plan is carried out in full; the report's claims check out (every file:line it
names was opened). Three nits and one manager observation below - none blocks the merge. No GPU touched by this
review: nothing built, no engine run, no nvidia-smi; the two named test modules ran CPU-only, one at a time.

## What was verified (with file:line)

- **The port itself** - QFN_KEYS gains `mtp_q4`, `spec_min_p` (serve/models.py:109-110); the qfn read branch
  takes `mtp_q4` raw-or-None and `spec_min_p` `_float`-or-None (serve/models.py:558), the same shape the decimal
  settings read with; the qfn write branch validates `mtp_q4` against all/proj/head/empty - mirroring the engine
  parser's own refusal (engines/qfn/src/program/generate.cpp:3705-3710, exit 2) - and `spec_min_p` through `_dec`
  (serve/models.py:606-616: 0..1, bools refused), the range the runtime strata_tune key already validates
  (serve/server.py:2385-2388, serve/qfn_engine.py:1795-1798) and the engine's runtime clamp applies
  (generate.cpp:24098). Empty drops the flag to the engine's own defaults - `mtp_q4` unset (off, the field at
  generate.cpp:1075-1076) and `spec_min_p` 0.0 (generate.cpp:975); upstream's hardcoded 0.5 is NOT imported, as
  the plan and the survey's section 2.2 require (scratch/up-smp-1212-report.md:85-93, read from this tree's
  history per the report's disclosure). The written-where-it-changes guard (serve/models.py:883-892) copies the
  GLM branch's expert_cache/prefill guard shape (serve/models.py:992-999).
- **Behaviour with the feature OFF is unchanged** - `apply` merges the patch over the config's current settings
  (`s = {**settings_of(cfg), **settings}`, serve/models.py:673), so a partial apply (the Turbo patch at
  serve/models.py:1392-1396, a partial HTTP POST at serve/server.py:5104-5114) keeps the config's flags; a
  config without the two flags round-trips byte-identical (pinned: serve/test_models.py:521-529, and the
  full-settings round-trip serve/test_new_engines_ui.py:208-209), and a config WITH the setup's flags
  (saguaro.py:11114's 0.7, :11873's 0.5) reads and writes them back unchanged. The page's flow always sends the
  full draft (serve/web/models.js:137 initialises from the server's settings, toSend at :154-164 copies every
  key), so no page path can drop the flags.
- **Locks / threads / stdout** - none added: the change is pure dict/list plumbing, no lock, no thread, no print
  (the refusals raise ValueError). Nothing to interleave.
- **The generated file** - serve/qfn_engine.py is NOT in the diff (the stat shows NOTICE.md, REPORT-*.md,
  serve/models.py, serve/test_models.py only), so the source+generator rule is satisfied vacuously; the generator
  pair engines/qfn/serve/server.py + tools/saguaro/extract_qfn_engine.py does not exist in this tree (checked:
  both absent; the history confirms the generator was deleted by ancestor 3b064de7d9 - the int-137a merge
  messages carry it), as the report discloses. No driver change is owed: `engine_args` (serve/qfn_engine.py:3957-4015)
  hands the config's args to the engine and `repeatable_sanitize` (:4062-4104) drops only --batch/--slots/
  --adapt-every and pins --prefill auto - neither new flag is touched.
- **The tests really exercise the change** - the new `test_qfn_mtp_q4_and_spec_min_p` (serve/test_models.py:495-530)
  pins both directions for both keys: each of all/proj/head writes and reads back, clearing drops the flag, the
  %g writings (0/0.25/0.5/0.7/1) and read-backs, 0 staying a value, the refusals (mtp_q4 full/HEAD/q4/4/True,
  spec_min_p 1.5/-0.1/high/True - `_dec` refuses bools at serve/models.py:611), and the no-flag config's
  nothing-moves round-trip with a value appending; `test_qfn_read`'s exact settings dict carries the two keys
  (serve/test_models.py:439-442) against the fixture's own `--spec-min-p 0.7` (:98). `QfnSettings` pins the
  QFN_KEYS <-> settings_of invariant (serve/test_new_engines_ui.py:204) and the full-settings round-trip
  (:208-209), and its QFN_FLAGS set is extracted from generate.cpp's parser (:32), so the soundness check covers
  `--mtp-q4` / `--spec-min-p` as written (parser at generate.cpp:3705 / :3630).
- **Tests run here, CPU only, one at a time** (the plan's "off-card tests for the key plumbing"; the two modules
  the report names): `/opt/llm/saguaro/.venv/bin/python -m py_compile serve/models.py serve/test_models.py` - OK;
  `serve.test_models` - **Ran 70 tests ... OK**; `serve.test_new_engines_ui` - **Ran 47 tests ... OK** (the two
  pre-existing ResourceWarnings from its node-subprocess tests, unrelated). Both counts match the report's
  section 3. No other module names the plan; none run.
- **No paths outside the repo, no secrets** - the diff adds only the NOTICE credit paragraph (a public URL, the
  file's existing style) and the code/tests; the report's disclosures are accurate: the plan's source report was
  read from this tree's history (commit 339e27cf71 exists; its section 2.2 is extracted to
  scratch/up-smp-1212-report.md, present), the card-137 notes from e59b83cac8's set (scratch/card-137-*.md/json,
  present), and the REPORT is force-added past the shared info/exclude that names REPORT-*.md (confirmed through
  `git check-ignore --no-index`: exclude lines 1124-1125 name the PLAN and REPORT; the house precedent commits
  3ed8498dad / 327538c5ae exist and say the same). scratch/ is gitignored (.gitignore's own line). No secret in
  the diff (scanned).
- **Plan compliance** - both keys exposed with fall-back validation; defaults UNCHANGED (spec_min_p 0.0, mtp_q4
  unset); off-card tests for the plumbing; both keys as arms in card-137-style notes for the manager's T4 + P40
  card A/B (REPORT section 4: q4-off/all/proj/head + minp-00/05, in the registry's shape - desc/hosts/exact/arms -
  with the disclosed config-level-arms deviation, hosts mangonel + paul, exact: false with the near-tie caveat
  matching the Inkling 2 hint at serve/web/models.js's ik2Fields); commits per part (three named-path commits,
  no attribution lines - checked the bodies); REPORT-port-mtp-runkeys.md written. The survey's own numbers quoted
  in the notes check out against scratch/up-smp-1212-report.md:90 (+5.5% sm_86 dual 3060/3080Ti IQ4_XS
  layer-split 18; min-p 0.5 confirmed, 0.3/0.7 -8%/-7%) and saguaro.py's migrate_qwen4_spec_min_p
  (saguaro.py:14552-14568, 0.7 -> 0.5, +3.7% on the 9070 XT). The engine-side references in the report all
  check out: set_q4 at generate.cpp:7162, the solo-mode floor at :18560-18563, the serve line's spec_min_p at
  :15493/:15510 (the shape serve/test_dashboard.py:530-534 parses).

## Findings by severity

### Nits (no fix owed before merge)

1. **%g normalization on write** - serve/models.py:892 writes `f"{sp:g}"` (6 significant digits): a hand-set
   `--spec-min-p 0.12345678` comes back as `0.123457`, and non-canonical forms (`0.50`, `.5`) normalize to `0.5`
   on a settings round-trip. Harmless in effect - the engine parses a double with atof (generate.cpp:3630), so
   every normalized value means the same number, and the setup's own writings (0.7, 0.5) round-trip exactly -
   but the runtime strata_tune path writes the full repr (`float(v)!r`, serve/server.py:2388,
   serve/qfn_engine.py:1798), so the two write paths disagree in precision. If the manager ever wants lossless
   config writes, align the format then; noted, not fixed.
2. **Asymmetric refusal of invalid hand-edited values** - an invalid `--mtp-q4` value in a config is refused with
   a clear error on apply (serve/models.py:885-887; the engine itself exits 2 on it, generate.cpp:3707-3709),
   but an invalid `--spec-min-p` value (say `abc`) reads as None (serve/models.py:558's `_float` cannot tell
   invalid from absent) and the flag is silently DROPPED on a round-trip (serve/models.py:890-892) where before
   the port apply left it alone. The engine's effective behaviour is identical either way - its atof of an invalid
   value yields 0.0, the same as the dropped flag's default - so nothing breaks; the config's command does change
   shape on an already-broken hand edit. Noted for completeness.
3. **Test coverage gap (trivial)** - the mtp_q4 replace-in-place path (a config that ALREADY carries
   `--mtp-q4`, settings changing its value) is not pinned directly: serve/test_models.py:503-509 exercises add
   and drop (the fixture carries no `--mtp-q4`). The replace branch of `set_flag` is pinned for `spec_min_p`
   against the fixture's 0.7 (serve/test_models.py:513-517) and for every other flag in both test modules, so
   the risk is nil; a one-line addition if the manager ever touches this test.

### Observation for the manager (not a finding against the port)

- With `"mtp": false` in a config, the driver's `draft_layer.strip` removes `--spec-min-p` from the engine args
  at every start (engines/qfn/strata_control/draft_layer.py:26,34-48) but not `--mtp-q4` - pre-existing driver
  behaviour, and both flags are inert without the drafter anyway (`mtp.set_q4` sits inside
  `if (!o.mtp.empty())`, generate.cpp:7156-7162). The report's card notes already require the MTP drafter on for
  every arm ("the config must run the MTP drafter (--mtp) with drafting on", REPORT section 4), so the A/B is
  unaffected; the manager just keeps `"mtp"` unset/true on the arm configs.

## GPU tests left to the manager (none run here)

- The card A/B of REPORT section 4 on T4 (mangonel) + P40 (paul): the q4 arm pair's decode tok/s (q4-off vs
  q4-head first; q4-all/q4-proj if the head moves) and the min-p 0.5 confirmation against each config's standing
  `--spec-min-p`, the answers' equality reported per arm with the near-tie caveat, the engine's start proof (the
  serve line's `spec_min_p=` figure, generate.cpp:15493/:15510, matching the arm's config), under the card-137
  box rules (mangonel's 5-minute arms and the house hold, the `--lock-clocks` opt-in with the +-47% clock
  caveat otherwise).
- No engine build is owed for this port (no engine code changed - the 1.3.6 build already carries both flags);
  a rebuild comes with whatever else the integration lands.
- Nothing else: the keys write flags the engine already reads, and empty writes no flag at all.

## Process notes

- Read-only review: no code edited; this file is the only write. Relative paths only, no cd, no git stash, no
  sub-agents, no questions; temp/command output under scratch/ only (none needed beyond the report's own
  extractions, which were read, not written); the two named test modules run one at a time; no GPU, no engine,
  no nvidia-smi; nothing outside the worktree read, listed or written (the shared info/exclude was queried
  through `git check-ignore` only, the house way).
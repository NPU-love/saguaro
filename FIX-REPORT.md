# FIX-REPORT - p1-behaviour-tests-a (pass 23, over the REVIEW-RESULT.md at HEAD - 5abfd359a6, the
# pass-22 review; the tree under review was 292be5bf4a, the pass-21 fix report)

The review carries exactly one FIX-FIRST finding, F1'' (major, narrowed from F1'): the three lints-by-design
(REPORT rows 3, 35, 53) still deferred without the required Ken-signed record. The review names exactly two
paths to MERGE - its own words: "no code defect stands between this job and MERGE once the three lints'
deferral is signed or converted": a Ken-signed PLAN-UPDATE or DECISIONS.md entry accepting the deferral onto
the P1 items 9/11 lint machinery (a manager act - VER-5 at ref/SPEC-saguaro.md:292, "The manager records,
Ken alone signs; agents and the designer may propose"), or the three lints being CONVERTED. The review rules
out both coder-side substitutes for the record ("neither a fabricated entry nor an unsigned proposal is the
fix", the pass-19 wording the pass-20 report quotes, and the pass-22 review confirms the pass-21 report's
decline to fabricate was correct), so this pass took the conversion path as far as it honestly goes for all
three - every conversion path re-examined against the tree, not from the reports' memory - and NONE can be
converted CPU-only on this box: row 3's only whole-network witness is a browser this box does not reliably
have (and even a working one covers less than the scan), rows 35/53 need the engine to run (P1 item 8's fake
does not exist; the real engine is barred here). F1'' therefore stands as the single manager act it has been
since pass 19, re-verified below; this pass changed no code, and the only file written is this report. The
four nits (N8, N2, N3, N7) are all carried by the review as "no action owed" - N8 and N7 as observations,
N2 and N3 as waived - so none is among "the nits that are cheap", and none was changed (the two that could
be "changed" would reverse an explicit waiver or edit product code this job's diff deliberately never
touches). Previous FIX-REPORTs are in git history at 292be5bf4a (pass 21), b4220417e2 (pass 20),
b253dc6a88 (pass 19), f6b550a456 (pass 18), b51c5d376c (pass 17), d4a11be3a9 (pass 16), 1f7afca752 (pass
14), 26ded2b9ae (pass 13), bd0f28b47d (pass 12), 6dec536421 (pass 11), 640bc762cb (pass 10), 74542c4866
(pass 9), a27fe00361 (pass 8), 4b5a2f1765 (pass 7), df01018dca (pass 6), ccdc34d6e9 (pass 4), 42ce6e6973
(pass 3), a83f195477 (pass 2) and f350a8ba9a (pass 1) - all re-verified to exist this pass - this file
replaces the pass-21 content, which lives at 292be5bf4a.

## F1'' (major, the FIX-FIRST driver) - NOT FIXED by this pass: a manager act (Ken's signature), re-verified; every conversion path re-examined against the tree and confirmed closed

### The record, and why the coder cannot write it

- The review's MERGE condition, verbatim: "a Ken-signed PLAN-UPDATE (or DECISIONS.md entry) accepting the
  three lints-by-design's deferral onto the P1 items 9/11 lint machinery (ref/PLAN-migration.md:134 'The
  layering lint', :138 'The no-include-source lint' - re-read; item 7 at :132)". All three items re-read at
  those lines this pass; VER-6's binding clause ("a required item missing or 'deferred' makes the verdict
  FIX-FIRST, never MERGE or MERGE-WITH-NITS", ref/SPEC-saguaro.md:293) and REVIEW-BRIEF.md's copy of it
  re-read.
- VER-5 at ref/SPEC-saguaro.md:292 (re-read): "The manager records, Ken alone signs; agents and the
  designer may propose." ref/DECISIONS.md's header (re-read in full): proposals go in QUESTIONS files and
  "are not entries until signed"; the log's latest entry is still D-039 (the unrelated round-4 sign-off) -
  no entry exists for this job. The PLAN names no PLAN-UPDATE or RCA (it names ref/PLAN-migration.md P1
  item 7 only), and none exists in the tree.
- The review rules out both coder-side substitutes: a fabricated signed entry, or an unsigned proposal
  recorded as the fix. Fabrication is the one move this job has declined on every pass since pass 19, and
  this pass declines again: no DECISIONS entry, no PLAN-UPDATE and no QUESTIONS file was written. The
  record state was re-verified from the tree: git ls-files carries zero PLAN-UPDATE/RCA/QUESTIONS matches;
  no QUESTIONS-for-ken*.md exists in ref/ - and none has ever been added anywhere in this repo's git
  history (git log --all --diff-filter=A -- '*QUESTIONS*': the file DECISIONS.md's own header names,
  QUESTIONS-for-ken-r4.md, does not exist in this repo). This job's established proposal channel is
  therefore the inline sentence below - the form the pass-22 review itself endorsed ("carries the narrowed
  proposal sentence for Ken's signature, explicitly proposal-only per VER-5") - and it is offered in that
  capacity only.

### Row 3 - serve/test_dashboard.py:922 Offline.test_nothing_loaded_from_the_network (re-read at the cited line this pass)

The conversion path examined: a browser-based behaviour test - serve serve/web, load the page, witness no
request leave the box. Closed, four reasons, each verified against the tree this pass:

1. No playwright in the sanctioned venv - executed this pass:
   /opt/llm/saguaro/.venv/bin/python -c "import playwright.sync_api" -> ModuleNotFoundError.
2. The repo's CLI-chromium path is incomplete by its own docstring: tools/card_tests/page_load.py:18 - the
   CLI probe (probe_assets, :174) records "the file the loaded DOM references itself, and only playwright
   sees the whole network". Without playwright, even a successful load gives no whole-network witness, and
   the guarantee IS the whole network.
3. The box's chromium is environment-dependent: the repo's own RealStaticPage test
   (tools/card_tests/test_page_load.py:520) skips under three conditions - no chromium (:555), the preflight
   hung (:569), "the chromium here cannot reach a local http server" (:574). The pass-19 review hit exactly
   that skip; the pass-22 run reached the local server. An environment factor, not code.
4. The coverage gap, decisive on its own: a runtime browser test witnesses only the references the executed
   paths load; the scan covers every static reference in every serve/web/*.{js,css,html,svg,webmanifest}
   file (the scan's own enumeration, re-run this pass: 16 .js, 8 .css, the one index.html, 7 .svg, 1
   .webmanifest - 33 files), including
   references inside code paths a test run never reaches: an error-path fetch, a conditional icon, a
   manifest entry no visited page pulls. Plan item 3 bars deleting the scan until a behaviour test covering
   the whole guarantee exists; no such test can exist on this box. Replacing a deterministic, always-runs
   scan with a partial, skip-prone browser test would trade coverage for coverage (VER-3, the review's own
   point).

Remains deferred onto the P1 items 9/11 lint machinery (or a box with a working playwright) - unchanged.

### Row 35 - tools/test_engine_env_names.py:34 EngineSources.test_no_bare_reads (re-read at the cited line; TREES/EXT re-read at :23-24)

The subject is C/C++/CUDA source - TREES = ("src", "include", "tests"), EXT = .c/.cc/.cpp/.cu/.cuh/.h/.hpp/
.inc/.mm - and the guarantee is a universal negative: no bare getenv/setenv/_putenv_s of a "DS4_*"/"HY4_*"
literal anywhere in any file. A behaviour test needs the engine to RUN: P1 item 8's gpu::fake / models/fake
/ saguaro-fake (ref/PLAN-migration.md:133) does not exist yet, and the real engine is barred on this box
(no CUDA/HIP build, no engine, no nvidia-smi - the cards serve other work). No host-compile extraction
harness reaches it: extracting and running one function proves nothing about the OTHER files' getenv calls
- the guarantee is about every file, not one. The nearest existing machinery, tools/gen_env_switch_table.py
(re-read in full), is itself a source scan: it reads the same trees for the two SAGUARO_ read shapes and
its --check only guarantees serve/env_switches.py is current with the scan - a freshness guarantee for the
generated table (row 33's family), not the bare-name absence. Not convertible CPU-only; remains until the
P1 lints land.

### Row 53 - tools/test_repeatable_switches.py:783 test_every_switch_read_is_classified (re-read at the cited line)

The audit enumerates every SAGUARO_* read literal in engines/qfn/src (the READ regex at :31: a string
literal in a getenv("...") or any *env*-named helper's first argument) and fails while one is in neither
the file's REVIEW list nor its NEUTRAL baseline. The subject re-counted against the tree this pass (git
ls-files engines/qfn/src): 268 .cpp, 95 .cu, 13 .hpp, 9 .cuh, 2 .inl, 2 .inc, 1 .in, 1 .h and 0 .py -
matching the pass-22 review and the pass-21 report exactly. Two independent blocks: (a) the same family as
row 35 - a universal enumeration over C/C++/CUDA source that only the engine runs; a runtime check would
need P1 item 8's fake engine AND would still witness only the switches on executed paths, not the literals
the source carries; (b) the classification itself - REVIEW (what --repeatable does with the switch) versus
NEUTRAL (the frozen baseline) - is a recorded human decision, the module's own docstring saying so ("the
mode's coverage of a new knob is a decision, not an accident"); no run produces it. Not convertible
CPU-only; remains.

### The proposal (proposal-only per VER-5 - not an entry, not signed)

Carried forward verbatim from the pass-21 report, still accurate (the pass-22 review verified both
conversions and all three why-nots this pass): "p1-behaviour-tests-a item 2: the three lints-by-design that
remain (REPORT rows 3, 35, 53 - the remote-URL scan over serve/web/*, the bare-env-name scan over every
engine source, the switch-classification audit over engines/qfn/src) are source audits whose subjects no
CPU-only run can execute (a browser for row 3's static half; the C/C++/CUDA engine for rows 35/53, P1 item
8); they defer onto the P1 items 9/11 lint machinery unchanged; rows 34 and 49 were converted in the
pass-21 fix (the real start path over every config; the real restore_check tool over the fake engine), and
every other source-text test in the first half is converted, an accepted hybrid, an asset check, or listed
for -b under P1 item 8." With that one sentence signed by Ken and recorded by the manager, the review's own
condition ("signed or converted") is met for the whole set: two converted in the pass-21 fix and verified
sound in the pass-22 review, three signed.

## N8 (nit, observation - no action owed) - carried

Row 34's dropped launcher-text assertion: the review re-verified it sound this pass - server_command's own
env adds only SAGUARO_RESTART_ON_UPDATE and (conditionally) PYTHONUNBUFFERED (saguaro.py:7005 region), the
engine's environment is built inside the server process by child_env(cfg) (serve/server.py:12726, re-read
this pass: the line-protocol start path's `env = child_env(cfg)`), which the converted test runs over all
five repo configs, and no repo config carries the switch. The residual the dropped assertion would have
caught - future launcher code putting the switch into the server env outside any config - is a source-text
audit, the rename lint machinery's (P1 items 9/11) home. No action owed; nothing to change.

## N2 (nit, carried waived - no action owed) - carried

The bare TemporaryDirectory() pattern stands, waived ("Standard repo-wide practice"). Spot-verified this
pass at the review's corrected enumeration: serve/test_dashboard.py :36/:453/:976, tools/test_page_check.py
:227, tools/card_tests/test_page_load.py :460, tools/qwen4/test_restore_check.py :462 (the pre-existing
one, untouched by any pass-21 commit), serve/test_read_rate.py none, tools/test_update_cli.py's started-
server test uses dir=scratch; the pattern is repo-wide (the grep this pass runs to check it returns it in
well over a hundred files). This pass touches none of those files. No action.

## N3 (nit, carried waived - no action owed) - carried

tools/test_update_cli.py's started-server test's build/MAYA-BUILD.json fixture (saved and restored in a
finally block) stands as the review verified it; build/ confirmed absent this pass (ls: no such file or
directory - the pass-22 review's test_update_cli run removed it, as that review recorded). No action.

## N7 (nit, observation - no action owed) - carried

bench()'s never-removed sys.path.insert(0, str(ROOT)) (saguaro.py:7691) re-read this pass inside bench()
(beside its "Saguaro is loading on port" fail): harmless, a product-code side effect the harness inherits,
affecting no assertion. Fixing it would mean editing product code this job's diff deliberately never
touches - the product tree has been byte-identical over the whole job range, re-verified this pass (git
diff --stat 03991d8aa7..HEAD over serve/qfn_engine.py, serve/server.py, saguaro.py, src/, include/,
engines/, configs/, docs/, tools/maya_bench.py, tools/page_check.py, tools/card_tests/page_load.py,
tools/saguaro/ -> empty). No action.

## What this pass did

- Read the review, the plan, the REPORT and the pass-21 FIX-REPORT; then the three lint tests at the cited
  locations - serve/test_dashboard.py:922, tools/test_engine_env_names.py:34,
  tools/test_repeatable_switches.py:783, all confirmed at those lines this pass - their subjects and the
  machinery around them: tools/card_tests/page_load.py's CLI-chromium path (:18's own "only playwright sees
  the whole network", probe_assets :174, load_chromium :198, the playwright-only whole-network load :222)
  and RealStaticPage's three skip conditions (test_page_load.py:555/:569/:574); tools/gen_env_switch_table.
  py in full and serve/env_switches.py's generated header (a source scan whose --check guards the generated
  table's freshness - a different guarantee from rows 35/53); ref/DECISIONS.md in full (the header's rule:
  the manager records, Ken alone signs, agents propose in QUESTIONS files, "not entries until signed"; the
  latest entry D-039, unrelated); ref/SPEC-saguaro.md VER-5/VER-6 (:292-293) and REVIEW-BRIEF.md's binding
  plan-conformance clause; ref/PLAN-migration.md items 7/8/9/11 at :132/:133/:134/:138; serve/web's file
  list (the scan's whole subject).
- Environment and tree facts verified this pass (all CPU-only, in-worktree): playwright absent from the
  sanctioned venv (the import run above - the row 3 fact, executed not assumed); engines/qfn/src's file-
  type count re-run (268/95/13/9/2/2/1/1, no .py - matching the review exactly); REPORT section 1's 56 row
  lines re-counted (grep -cE '^\| [0-9]+ \|' -> 56); build/ absent; no @rule markers in serve/ or tools/;
  no spec.lock, no tools/spec/, no QUESTIONS, no PLAN-UPDATE, no RCA in git ls-files; no QUESTIONS-for-ken
  *.md ever added in the repo's git history; the product tree byte-identical over the review range (the
  pathspec diff above); serve/qfn_engine.py's header still states it is the source and tools/saguaro/ holds
  no extract_qfn_engine.py (re-listed: check_monitor.py, fixtures, migrate_configs.py, rename_*.py,
  smoke_profiles.py - no generator run is due); the cited commit hashes re-verified (03991d8aa7, 292be5bf4a,
  fc5143dcc8, 9cf78a407e, 99af28cdf8, d6152cb3a3, e883d34cbc, 5abfd359a6 plus the 19 earlier fix-report
  hashes - all exist); saguaro.py:6855-6856's two renames and serve/server.py:12726's env = child_env(cfg)
  re-read (the row-34 conversion's anchors, unchanged); the N2 sites, the N7 line and .gitignore:22's
  scratch/ re-checked.
- No code changed: the finding is a manager act, every conversion path is closed on this box (above), and
  every nit is carried "no action owed". The only file written is this report; the commit carries it alone.

## Test runs

No test module was run this pass: the pass changed no code (this report is the whole diff), the product
tree is byte-identical to the one the pass-22 review re-ran all eleven named modules against - one at a
time, CPU only, counts matching REPORT section 3 exactly (serve.test_read_heartbeat 17, serve.test_dashboard
103, serve.test_read_rate 35, tools.test_engine_env_names 8, tools.test_setup_clangcl 29,
tools.test_tuning_doc 3, tools.test_bench 81, tools.test_direct_read 6, tools.test_page_check 13,
tools.card_tests.test_page_load 35, tools.test_update_cli 53, all OK) - and the rule is to run only the
named modules, one at a time; none is touched by this pass, so no re-run is owed. What this pass executed
(all CPU, in-worktree): the sanctioned venv python's playwright import (the expected ModuleNotFoundError -
the row 3 environment fact) and read-only git/grep/ls verifications. No GPU, no CUDA/HIP build, no engine,
no nvidia-smi.

## GPU tests owed to the manager

None from this job or pass: nothing was added, built or run with CUDA/HIP; no engine; no nvidia-smi. The
engine-side pins listed "remains for -b" in REPORT section 1 (rows 1, 2, 6-17, 23-26, 33, 39-41, 48, 51-52,
54) need P1 item 8's gpu::fake / models/fake / saguaro-fake or a card; they are listed there for -b and
untouched. The three remaining lints (rows 3, 35, 53) need the P1 items 9/11 lint machinery (rows 35/53
additionally P1 item 8's fake engine; row 3 additionally a box with a working playwright browser) - see the
F1'' entry. The bench harness (tools/test_bench.py) is unchanged and CPU-only by construction; if it grows,
it must keep every card-touching path mocked or barred before any run on this box.

Rules checked: none touched (docs only; no @rule tags or spec.lock in the tree - P0 item 1 not landed,
VER-1/VER-3 not engaged; VER-3 checked for weakening anyway - none, no test changed this pass; VER-5/VER-6
plan conformance is this report's F1'' entry - the three remaining lints need Ken's signed record, which the
coder cannot write, and the proposal above is offered for that purpose only, proposal-only per VER-5). No
GPU, no CUDA/HIP build, no engine, no nvidia-smi; no sub-agents; no questions asked; relative paths only;
nothing outside the worktree read, listed or written; no cd, no git stash, no git add -A; scratch files
only under scratch/ (none needed this pass); serve/qfn_engine.py untouched; named-path commit; no
attribution lines.
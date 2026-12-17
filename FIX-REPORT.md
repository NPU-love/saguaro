# FIX-REPORT - p1-behaviour-tests-a (pass 39, over the REVIEW-RESULT.md at 7a25699ed6 - the pass-38 review;
# the tree under review was 36791d29be, the coder's pass-37 fix report; the pass-38 fix report itself is da8d3b92af)

The pass-38 review carried exactly one FIX-FIRST finding - the three lints-by-design (REPORT rows 3, 35, 53) deferred
without the required Ken-signed record (F1, its heading at REVIEW-RESULT.md:51) - whose resolution the review itself
spelled as "one manager act, either path: (a) a Ken-signed PLAN-UPDATE or DECISIONS.md entry ... or (b) the three
converted by future work once item 8's fake engine / a working playwright browser exists" (REVIEW-RESULT.md:88-93).
Every prior pass correctly declined to fabricate that record (VER-5 at ref/SPEC-saguaro.md:292: "The manager
records, Ken alone signs"), and the review endorsed the declines ("the decline is correct and no work is owed the
coder", :46-47). This pass the manager act landed: Ken signed D-040 in ref/DECISIONS.md (verified on disk this
pass at the entry - the gitignored manager file, read via grep, not fabricated: "Three source scans stay as LINTS
BY DESIGN, not converted to behaviour tests (p1-behaviour-tests-a rows 3, 35, 53) ... Each is a universal property
over every file that no run can prove; kept unchanged, labelled lint-by-design in the test inventory; a later
behaviour test may add to them, never replace them. Signed: Ken (12-16, in chat)."), and the PLAN now carries the
matching MANAGER NOTE (12-16): "Fix round: label those three as lint-by-design in the REPORT's inventory, cite
D-040, change no code; then done." That is exactly what this pass did. One fix commit
(ae7cb27fc4, REPORT-p1-behaviour-tests-a.md only, 19+/14-, docs only), then this report. No code changed, no test
changed - the three test files stand untouched, as D-040 requires ("kept unchanged"). The proposal sentence the
prior passes carried for signature is spent: D-040 is the signed record path (a); nothing further is owed on F1.

## Finding -> what changed or why not

### F1 (major, the FIX-FIRST driver) - the three lints-by-design deferred without the required signed record: FIXED

The manager act the review named as path (a) is on disk: D-040, Ken-signed 12-16, in ref/DECISIONS.md (the file is
gitignored - .git/info/exclude, verified this pass - so it is not in any commit; its entry was re-read verbatim
this pass). Per the PLAN's MANAGER NOTE the fix changes no code. What changed (commit ae7cb27fc4,
REPORT-p1-behaviour-tests-a.md only):

- Row 3 (serve/test_dashboard.py::Offline::test_nothing_loaded_from_the_network): inventory disposition now reads
  "lint by design - D-040 (ref/DECISIONS.md, Ken-signed 12-16) keeps it a lint, not convertible; remains (a later
  behaviour test may add to it, never replace it)".
- Row 35 (tools/test_engine_env_names.py::EngineSources::test_no_bare_reads): same D-040 citation added to its
  "lint by design (the bare-name scan)" disposition.
- Row 53 (tools/test_repeatable_switches.py::test_every_switch_read_is_classified): same D-040 citation added to
  its "lint by design (the switch audit)" disposition.
- The section-1 "lint" definition and the count paragraph now cite D-040 as keeping the three as lints by design.
- Section 2's "lints by design that remain" bullet: D-040 cited in its lead, and its closing ("P1 items 9 and 11
  land the lint machinery; these belong there until item 8's fake engine runs") replaced by D-040's settled
  status - kept unchanged, labelled lint-by-design, a later behaviour test may add, never replace.
- Section 6's open question 2 rewritten as "RESOLVED by D-040" with the entry's substance; no open question
  remains on this item.

The three tests themselves: untouched (D-040: "kept unchanged"). No @rule tag exists to add (the tag mechanism is
not in this tree - P0 item 1, unchanged since the first review). The review's ground facts for the three (why no
CPU-only run can replace them) were re-verified as still true this pass and are unchanged: row 3 - playwright
absent from the sanctioned venv, the CLI-chromium path incomplete by its own docstring, RealStaticPage's skip
environment-dependent, and a runtime witness would cover less than the 33-file scan (plan item 3 bars deleting the
scan without a whole-guarantee replacement); row 35 - a universal negative over every C/C++/CUDA source in
src/+include/+tests/, needing P1 item 8's fake engine, which does not exist (engines/ holds only qfn); row 53 -
engines/qfn/src is 391 C/C++/CUDA files with 0 .py, same family, plus the REVIEW-versus-NEUTRAL classification is
a recorded human decision no run produces. D-040's reasoning matches: each is a universal property no run can
prove. Plan conformance item 2 is now complete for its scope: everything convertible was converted (rows 18-22,
28, 34, 36-38, 42-47, 49-50, 55), everything else is listed - the engine-side pins for -b under P1 item 8, the
three lints kept by signed decision.

### N10 (nit, docs only) - verified FIXED at df39938535, carried; anchors re-run this pass

The review records N10 verified FIXED (REVIEW-RESULT.md:101-104). This report carries the commit counts with the
anchors named, re-run this pass: 88 at da8d3b92af (the pass-38 fix report, HEAD at this pass's start), 89 at
ae7cb27fc4 (this pass's fix commit), 90 at this report's own commit - git rev-list --count 03991d8aa7.. runs,
both logged under scratch/. Nothing else owed.

### N9 (nit) - verified FIXED at ce142b407d, carried; re-verified this pass

bd0f28b47d resolves as a commit (git cat-file -t: commit, run this pass); bd0f0b47d does not resolve
(git rev-parse --verify: fatal, rc=128, run this pass) - the N9-corrected hash stands in the chain. No action owed.

### N2 (waived, carried) - no action owed, not among the cheap nits

Six bare TemporaryDirectory() sites (serve/test_dashboard.py :36/:453/:976, tools/test_page_check.py:227,
tools/card_tests/test_page_load.py:460, tools/qwen4/test_restore_check.py:462) under a repo-wide waiver; the
review is explicit that converting them "would reverse an explicit 'no action owed' and force re-runs of three
named modules for no review-requested benefit" (REVIEW-RESULT.md:107-112), and one site lives in a module outside
the named run-set. Not changed.

### N3 (waived, carried) - no action owed

test_update_cli's stale-stamp fixture lives under build/ (gitignored, saved and restored in a finally block);
build/ confirmed absent after the review's run (REVIEW-RESULT.md:112-114). Nothing to fix.

### N7 (observation, carried) - no action owed, deliberately out of scope

bench()'s never-removed sys.path.insert (saguaro.py:7691): fixing it would edit product code this job's diff
deliberately never touches (the review: "not this job's", REVIEW-RESULT.md:115-116). The product tree remains
byte-identical - this pass's only code-adjacent commit is the docs-only REPORT fix. Not changed.

### N8 (observation, carried) - no action owed

Row 34's conversion drops the launcher-text assertion; the review verified it sound - the real start path
(maya.read_json + the two renames at saguaro.py:6855-6856 + SV.child_env at serve/server.py:12726) runs over
every repo config with negative controls, and the residual (an old spelling in source text no code path reads) is
the rename lint machinery's home (REVIEW-RESULT.md:117-120). Not changed.

The review introduced no new findings this pass.

## Test runs this pass (all CPU only, one module at a time, /opt/llm/saguaro/.venv/bin/python -m unittest)

| Module | Result | Note |
|---|---|---|
| tools.test_tuning_doc | 3 OK | this pass's fresh data point (scratch/t_tuning_doc-pass39.log) |

The other ten named modules were NOT re-run: this pass's fix commit is docs only (REPORT-p1-behaviour-tests-a.md,
19+/14-), the product and test tree is identical to the one the pass-38 review re-ran all eleven one at a time
against (17/103/35/8/29/3/81/6/13/35+1 env skip/53 OK, counts matching REPORT section 3 exactly -
REVIEW-RESULT.md:124-136), and the only commits since are the review's own and the pass-38/39 docs commits (the
pass-23/.../38 precedent). What else this pass executed was read-only verification: the D-040 entry re-read in
ref/DECISIONS.md, the PLAN's MANAGER NOTE re-read, the record state and ignore status re-checked
(git check-ignore -v: ref/ and PLAN-p1-behaviour-tests-a.md are .git/info/exclude entries - manager files, not
tracked), bd0f28b47d/bd0f0b47d resolved (N9), the two rev-list counts (N10 anchors), and the fix commit's diff
re-read before committing.

## GPU tests owed to the manager

None from this job or pass: nothing added, built or run with CUDA/HIP, no engine, no nvidia-smi. The engine-side
pins stay listed "remains for -b" under P1 item 8 (gpu::fake / models/fake / saguaro-fake). The three lints are
now settled by signed decision (D-040) as lints by design - they are not owed conversions; if a later behaviour
test ever adds to them (per D-040, it may add, never replace), rows 35/53 would need P1 item 8's fake engine and
row 3 a working browser. If the bench harness is ever green-lit on a card-serving box, every card-touching path
must be proven mocked or barred before it runs (the pass-17 harness bars them by construction -
tools/test_bench.py:31-41).

## Rules checked

None touched by this pass's diff (docs only). VER-1/VER-3 not engaged (no @rule markers or spec.lock in the
tree); VER-3 checked for weakening anyway - none (no test changed). VER-5/VER-6: F1's resolution is the
Ken-signed DECISIONS.md entry VER-5 names ("DECISIONS.md is the single decision log. The manager records, Ken
alone signs") - D-040, read from the tree this pass, not fabricated; the coder wrote no decision record.

This file replaces the pass-38 content; earlier FIX-REPORTs are in history - the chain (da8d3b92af pass 38,
36791d29be pass 37, 81fc20535a pass 36, df39938535 pass 34, 554acb124f pass 33, ce142b407d pass-33 N9 fix,
fc37c60cbd pass 31, 89738500c2 pass 30, 2ab10b4232 pass 29, bbdfbaac52 pass 27, 5739e6e27a pass 25, 53b4a66213
pass 23, 292be5bf4a pass 21, b4220417e2 pass 20, b253dc6a88 pass 19, ... f350a8ba9a pass 1, the full chain
listed in fc37c60cbd) is preserved in the git log.

No GPU, no CUDA/HIP build, no engine, no nvidia-smi; no sub-agents; no questions asked; relative paths only;
nothing outside the worktree read, listed or written (the sanctioned venv python's test run and the gitignored
manager files ref/DECISIONS.md + PLAN-p1-behaviour-tests-a.md inside the worktree excepted); no cd, no git
stash, no git add -A; scratch files only under scratch/ (gitignored); serve/qfn_engine.py untouched; named-path
commits; no attribution lines.
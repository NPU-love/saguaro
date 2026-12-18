VERDICT: MERGE-WITH-NITS

# REVIEW-RESULT - attr-strings (job A3, saguaro.py/setup.py/engine NOW part)

Read-only review of `git diff 16db01c3afc789de9333b71beee67760b140a1d2..HEAD` (30 files, +578/-149, of
which REPORT-attr-strings.md is +55) against PLAN-attr-strings.md, ref/PLAN-maya-attribution.md's A3 row,
ref/DECISIONS-ken-maya-attribution.md (Q2, Q4) and REPORT-attr-strings.md. Two commits: `0c5542f03a`
(the change, 29 named paths) and `fba5afa9a3` (the REPORT); the chain's parent of `0c5542f03a` is the
plan's base `16db01c3af` (int-p3d). No attribution trailers (verified over both commit messages); author
Ken Sanislo on both. git status clean before this review.

## What was checked, first-hand at this HEAD

**Scope.** The diff touches only A3's own set: saguaro.py, setup.py, six engine files (string literals and
comments only), the download manifests' description text plus the four Q2 source swaps, release_gate.py,
setup_bridge.py/setup_tui.py (docstrings), the new scripted renamer, and six test modules. Zero diff on
serve/, engines/ (so serve/qfn_engine.py - the generated file - is untouched and the generator rule is
trivially satisfied), docs/, LICENSE*, LICENSES/, NOTICE.md, CONTRIBUTING.md, CHANGELOG.md, README.md and
.github/ (A1's FUNDING.yml/badges.yml/hf_badges.py were checked against A1's file list in
ref/PLAN-maya-attribution.md:269 before being left alone - they are A1's, correctly not deleted here).

**Q2 download swaps (the behavioural part).** `file_url` (saguaro.py:5496-5501) and `hf_url`
(saguaro.py:981-983) are the pre-existing mechanisms that read per-file `sources`, `source_folders`,
`hub_names` and an empty `folder` (= repo top); the new manifest keys flow through them unchanged, and
`ds4_model` (saguaro.py:9707-9711) builds `sources`/`source_folders` from the engram section, skipping an
empty folder. `ik2_vision_model`/`ik2_drafter_model` pass `hub_names` (saguaro.py:14246, 14394-14400). The
vision tower's `legacy_names: ["mmproj-BF16.gguf"]` is kept (tools/ik2/download.json), so a tower already
on disk under either name is not re-downloaded; local file names and every size+sha256 in the manifests are
unchanged, and every fetch path sha256-checks against them - a wrong "byte-identical" claim would fail the
download loudly, never silently corrupt a model. The byte-identical claim itself (deepseek-ai/
DeepSeek-V4.1-Flash-1017 @08c8657f02, unsloth/Inkling-2-Mini-GGUF @8078d14928, thinkingmachines/
Inkling-2-Mini @5703cc202c) cannot be re-verified in this worktree - no network here (curl is refused by
the run rules) - so it is taken from REPORT section 1 (HF API metadata, 2026-12-18); see I1.

**No test weakened or turned to refusal.** The six test modules' diffs update expectations to the new
strings/sources and ADD pins (test_setup_ik2's mtp-from-thinkingmachines URL, the hub_names URL shapes, the
folder-less drafter fetch); the one removed assertion (`/Engram-BF16/` in test_setup_ds4) is replaced by an
equally specific URL-shape pin (deepseek-ai repo + endswith the shard name). No `skip`, no `expectedFailure`,
no loosened matcher anywhere in the diff.

**Quant ids and user files.** Maya-L/M/S/XS/S24/S-v2 ids, `was`/legacy name lists, `--gguf-dir`,
`--model-dir`, `--import-model` paths are all untouched (test_maya_quants 26 and test_maya_models 62 pass,
pinning the id tables).

**Behaviour with the change absent / unchanged paths.** A3 has no feature flag; the equivalent check is
that nothing outside the named files moved - verified by the zero-diff list above. No locks, threads,
stdout or interleaving code changed (the diff is strings, manifests and test expectations only).

**No outside-repo paths, no secrets.** The only path-like strings added are user-facing examples
(`D:\models`); no absolute build paths, no tokens (HF_TOKEN appears only as the pre-existing env-var name).

**The script.** tools/saguaro/rename_attr_strings.py is whole-line, idempotent, `--check` exits 1 while an
old line remains - ran `--check` at this HEAD: "nothing left", rc 0. It must be allowlisted in A8's lint
(REPORT says so; noted for the manager).

**Tests re-run here** (CPU only, `CUDA_VISIBLE_DEVICES=`, `TMPDIR=scratch/review/tmp`, one module at a
time, logs in scratch/review/): test_setup_ds4 128 OK, test_setup_ik2 76 OK, test_release_gate 153 OK,
test_setup_tui 25 OK, test_maya_metal 28 OK, test_maya_refresh_targets 3 OK, test_maya_models 62 OK,
test_maya_quants 26 OK, test_setup_hy4 37 OK, test_setup_mm3 37 OK, test_setup_qfn 219 OK (1 skip),
test_docs_testing 4 OK - every count matching REPORT section 4's documented figures (test_setup_mm3's count
was not stated there; 37 measured). The full tools/serve suites and ctest were not re-run here (not
re-run-owed to this review; the report documents the full-tools pre-existing set and full serve green).

## Findings

**N1 (nit) - family prose, not owner prose, replaces some owner prose in help text.** saguaro.py:15766
turns "a Saguaro quant" into "a Maya-tier quant", and ~20 user-visible strings now say "the Maya quants'
..." (e.g. saguaro.py:9377-9379, 9529, 9553-9556, 15796-15798). This is consistent with Q2's "the ids
stay ... only the ownership prose goes" (Maya-S/-M/-XS are the ids; "Maya quants" names the family, not
peasantsmith), and it removes the false "Saguaro's" authorship claims the plan targeted - but a stricter
reading of the MIT-minimum binding ("the only place Maya/Strata are named is LICENSES/THIRD-PARTY") would
neutralise these too. Whatever the call, A8's lint needs an allowlist pattern for "Maya quants"/"Maya-tier"
or a follow-up pass rewrites them; the manager's call, no code needed to merge.

**I1 (INFO) - the byte-identical replacement claim is not re-verifiable here.** No network in this run
(curl refused), so the three swap sources' sizes/sha256 at the pinned revisions rest on REPORT section 1's
2026-12-18 HF API check. Mitigation as above: the download paths sha256-check every byte against the
unchanged published hashes, so a bad swap fails loudly at download time. Worth one networked re-check
(HEAD the three resolve URLs) before the next release cut - manager's list.

**I2 (INFO) - the engine's six C++ edits are compile- and run-unverified here.** ds4_main.cpp (usage,
--version), mm3_main.cpp (usage), ling_parity.cpp (--bench-lane printf), hy4_main.cpp (two comments),
generate.cpp (Windows stall dump name), src/gpu/fake/compat/cuda_runtime.h (fake GPU name) are string
literals/comments only, and REPORT section 4's "no ctest" rests on that; nothing in the tree parses the old
strings (re-grepped: "maya-stall", "maya fake GPU", "maya-ds4 %s" appear nowhere outside the renamer's own
rules and history docs). docs/SETTINGS.md:263 and CHANGELOG.md:3843 still name maya-stall-<pid>.dmp -
docs/CHANGELOG are A2/A5's set, correctly untouched. The engine rebuild + ctest with these TUs is GPU-box
work, listed for the manager below.

**I3 (INFO) - the REPORT's grep counts are scope-ambiguous.** "Project Maya 33->12" does not reproduce over
an obvious single scope (whole tree is now 175 including docs/CHANGELOG history; saguaro.py alone is 10,
and I verified all 10 are comments/docstrings - lines 184, 635, 773, 848, 877 comments; 8912, 9572, 10761,
10779, 10848 docstrings - matching "left items are comments/docstrings (A4)"). The substantive claim (no
owner prose left in user-visible program text outside comments/docstrings and the kept ids) holds; the
counts themselves should not be leaned on.

**I4 (INFO) - the sizes quoted in the new about-lines match the tables**: 96.5/73.4/116.0/156.3 GB
(saguaro.py:199, 243, 261, 301) for the "(96.5 GB)"/"(73 GB)"/"(116 GB)"/"(156 GB)" rewordings; "about"
was dropped on the 73.4 one - cosmetic. The hy4 comment's "./saguaro.sh" names a file that exists.

## GPU work owed to the manager (listed, none run here)

1. The engine rebuild + ctest carrying the six changed C++ TUs (I2), and the fake-backend build that
   compiles src/gpu/fake/compat/cuda_runtime.h.
2. One networked re-check of the three Q2 swap sources (I1): resolve-URL HEAD at the pinned revisions,
   size + sha256 against the manifests.
3. The first real downloads from the new sources (DS4 EXL3 2.9/3.5 Engram pair, IK2 tower + dspark GGUF +
   mtp) on a card box, per the plan's "no card time" being scoped to the text work only.
4. REPORT section 3's owed list stands: serve/ after int-14e (User-Agent x2, /health default, maya-chat/
   maya-code names, serve/models.py, ling_main.cu with its test), maya-metal until A9, the maya-setup.log
   doc references to A2/A2b, A4's comment lines, A6's quantize.py text; the GLM-5.3-Flash Q2 decision and
   the newer unsloth dspark drafter are Ken's calls; A8's lint must allowlist
   tools/saguaro/rename_attr_strings.py (and, per N1, decide on "Maya quants"/"Maya-tier" prose).

## Plan conformance

| # | item (PLAN-attr-strings.md / ref/PLAN-maya-attribution A3 row / DECISIONS) | status |
|---|---|---|
| 1 | Job A3's file set and NOW scope (saguaro.py/setup.py fail/say/ok strings, engine usage/version lines, maya-stall dump, fake GPU name, maya-setup.log -> saguaro-setup.log + the tests pinning them), collides-with list untouched | done (0c5542f03a; the serve/ and docs/ halves are the plan's own later scope, not unkept items) |
| 2 | MIT minimum: no copyright line or permission text altered; no false authorship claimed | done (zero diff on LICENSE*, LICENSES/, NOTICE.md; the false "Saguaro's quant" claims removed, verified by the diff) |
| 3 | Do not touch LICENSE, LICENSES/, NOTICE.md, CONTRIBUTING.md, or another A-job's files (incl. A1's .github set - checked against A1's list first) | done (zero diff on all of them) |
| 4 | Q2: quant ids stay as ids; strip only owner prose; describe quants by bits and size | done (ids verified unchanged via test_maya_quants/test_maya_models; about-lines now bits+size; N1 is the family-prose judgement call, not an unkept item) |
| 5 | Q2: setup stops OFFERING peasantsmith downloads; REPORT's per-model table first; keep + list where no non-peasantsmith file exists; never drop a model; users' own Maya files stay readable | done (REPORT section 1 is the table; four byte-identical swaps; every kept offer listed with its reason; all models still offered; legacy reads untouched - I1 is the re-verification owed, not an unkept item) |
| 6 | User-Agent 'maya' -> 'saguaro' | done for the NOW scope (tools/ds4/vision_pack.py maya-setup -> saguaro-setup); the two serve/ User-Agents are serve/, which the plan's binding puts after int-14e |
| 7 | .github/FUNDING.yml + badge workflow: delete if not in A1's set (check A1's list first) | done (they are in A1's set - ref/PLAN-maya-attribution.md:269 - so correctly left) |
| 8 | Scripted where mechanical: a tools/saguaro/rename_*.py-style script with --check | done (tools/saguaro/rename_attr_strings.py; --check exits 0 at this HEAD) |
| 9 | CPU suites the plan names stay green at their documented pre-existing set | done for the modules at hand (12 single modules re-run here, all rc 0 at the report's counts); full tools/serve/ctest not re-run by this review - the report documents them, and the engine rebuild is GPU-box work (owed list 1) |
| 10 | REPORT-attr-strings.md: counts before/after, what was left and why | done (fba5afa9a3; I3 notes the counts' scope ambiguity) |
| 11 | Commit messages: plain description, no attribution lines; named paths only; no push | done (both commits verified) |

No PLAN-UPDATE or RCA is named by the plan or present in the tree; the plan file is unamended.

Rules checked: none touched (plans/arch-next/SPEC-saguaro.md is absent from this worktree; A3 is
attribution text - no SPEC rule governs it, and the binding conformance above is taken from
PLAN-attr-strings.md and ref/DECISIONS-ken-maya-attribution.md, both present here).

tools/review_lint.py: run on this file, OK. REVIEW-RESULT.md the only file written and committed (named
path); no code edited; no GPU/engine/nvidia-smi; relative paths only; scratch/ for the logs (git-ignored);
no sub-agents; no questions asked; no Co-Authored-By / Claude-Session / Assisted-by lines.
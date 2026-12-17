# REVIEW-RESULT.md - doc-settings-toml review, round 2 (read-only; this file is the only one written)

VERDICT: MERGE

Review of `git diff a8e63bb182ca30ac04c569d1a3a820324bd797f2..HEAD` (branch saguaro/q1-doc-settings-toml) against
PLAN-doc-settings-toml.md, REPORT-doc-settings-toml.md and FIX-REPORT.md. This is the second review round: the first
(807e682b92) returned FIX-FIRST on three correctness findings (F1-F3) and three nits (N1-N3); the coder's six fix
commits and FIX-REPORT.md (32a92de750) followed. I re-verified every fix against its sources, re-checked all plan
clauses, and re-ran the two CPU-only checks. The diff is now 10 commits over the base, four Markdown files
(docs/SETTINGS-TOML.md 100 lines, REPORT-doc-settings-toml.md, REVIEW-RESULT.md, FIX-REPORT.md), no code. Working
tree clean. Docs-only: no code, no engine, no GPU; nothing run here touches a card.

## Verdict

**MERGE.** All six findings from the first review are fixed in the page (F1/F2/F3) and the report (N1), none is
declined (FIX-REPORT.md maps each to its commit); every plan clause is done; no test touched or weakened (the diff
adds no test and changes none); the fixes introduced no new inaccuracy - every new factual claim in the fixed page
traces to a source I verified (below). The one observation left (the original report's narrative describes the
pre-fix page) is explicitly disclosed in FIX-REPORT.md:101-105 and does not affect the report's binding deliverable,
the source table, which stays line-accurate because config/settings.toml is untouched.

## Fix verification (first review's findings, re-checked against sources)

**F1 - start-validation claim - FIXED (fe66287108).** docs/SETTINGS-TOML.md:13-16 now frames the unknown/invalid-key
stop as the schema's contract ("rule CFG-1, error ERR-12 ... the stop is the caller's (P3)"), states "The start does
not run the check yet", and names the self-check as today's enforcement point. Sources verified:
config/settings.toml:58-60 carries the schema's own disclosure ("CFG-1: an unknown or invalid key stops the load -
the stop is the caller's, P3"); ERR-12 covers "unknown/invalid setting (CFG-1)" (ref/SPEC-saguaro.md:183); the only
settings_schema.py wiring at a start remains the two deprecation notes (serve/server.py:12737, saguaro.py:15562 -
unchanged by this diff, re-confirmed). The page's exit-code claim (:22, "exits 0 when the config is clean") matches
tools/settings_schema.py:481-492 (rc 0 clean, 1 problems, 2 read/schema error).

**F2 - configs/ location - FIXED (1792895d74).** docs/SETTINGS-TOML.md:11-13 now says the setup writes the configs
as `saguaro-<model>.json` beside `saguaro.py`, in the Saguaro folder, that the Models page edits the same files, and
that the repo's `configs/` folder holds sample configs, not run configs. Sources verified: tools/config_names.py:1-2
("a setup writes saguaro-<model>.json beside saguaro.py") and :36 (GLOBS saguaro-*/maya-*); saguaro.py lists with
ROOT.glob(CN.NEW + "*.json") (:1080) and configs() = config_names.list_configs(ROOT) (:982-990); docs/SETUP.md:213
("writes `saguaro-<model>.json` and `run-saguaro-<model>.sh`") and :268 ("in the Saguaro folder"); serve/models.py
save() (:1266-1272) writes the run config at its path beside saguaro.py. The repo's configs/ holds three files
(Inkling-2-Mini-UD-Q4_K_XL.json, Inkling-2-Mini-UD-Q4_K_XL.1card.json, Hy4-Flash-Maya-S-IQ2_S.json) matching
neither name family - the page's "sample configs" wording is right.

**F3 - over-allocation section - FIXED (a60afa79a4).** docs/SETTINGS-TOML.md:82-100 now names today's two guards
(:82-83: the self-check and the RAM-is-tight line), frames the rest as the schema's contract whose runtime lands
with the migration (:83-85), and discloses each unwired piece. Verified per bullet:
- Planner bullet (:87-90) matches CTX-3 (ref/SPEC-saguaro.md:37: "need vs have per device and host, largest term",
  "a suggested valid config (lower G, lower context, or both)"; the page's "fewer guaranteed conversations" is a
  fair gloss of "lower G") and discloses non-landing exactly as the tree's gate does
  (tools/release_gate.py:1200-1204 "Neither the CTX-3 planner nor force_config is in this tree yet", skip line
  :1205-1211 - the page's :84-85 "The release gate prints a skip line naming the two missing pieces" is true).
- force_config bullet (:91-94) matches CTX-7 (ref/SPEC-saguaro.md:42: load line and /metrics say FORCED with
  guaranteed vs configured context and the shortfall; "no refusal within max_context; a shortfall uses the
  pause/wait path and may stall"; "A forced load always runs shared") and the gate's existing refusal
  (tools/gate/run.py:143-152 reads force_config and refuses, docstring "it lands with P3" at :145 - the page's
  "the release gate already refuses a force_config config" is true today).
- Memory bullet (:95-98) keeps ContextTooLong as the one size refusal that exists today (CTX-2,
  ref/SPEC-saguaro.md:36; serve/qfn_engine.py:375-381) and honestly discloses that the current engine still answers
  VRAM/RAM exhaustion with a 503 "try it again" (serve/qfn_engine.py:350-391, the raise_bad_finish message at :389,
  GpuBusy :413) against SPEC ERR-8 "(removed)" (:179) and the Removed note (:186-187). "The model gives memory back
  in a fixed order, and a request waits with heartbeats" (:95-96) is the MEM-7/MEM-9 contract (ref/SPEC-saguaro.md:57,
  D-031 "taken from the table in order", D-038 heartbeats), framed as contract.
- RAM-is-tight bullet (:99-100) is tree-backed: warn_tight_ram (serve/server.py:11320-11337) prints the WARNING with
  the close-programs / smaller-size suggestion and refuses nothing.

**N1 - ERR-8 cite - FIXED (bff2cf22e8).** REPORT-doc-settings-toml.md:66 now reads ":179 with :186-187 (the ERR-8
row and the Removed note)"; verified ref/SPEC-saguaro.md:179 is the ERR-8 row and :186-187 the Removed note.

**N2 - Flash-family cap - FIXED (9fa0206daa).** docs/SETTINGS-TOML.md:41-42 now names the three families capped at
8 (GLM-5.3-Flash, DeepSeek-V4.1-Flash, MiniMax-M3.1-Flash) and Qwen3.8-Flash-Next up to 32, matching the schema's
own doc (config/settings.toml:171) and PARALLEL_ENGINE_MAX (saguaro.py:3052-3061).

**N3 - HIP half - FIXED (1f1674401c).** docs/SETTINGS-TOML.md:43-44 now reads "as nvidia-smi (CUDA) or the KFD
topology (HIP) numbers them", matching config/settings.toml:181; backend choices include hip (:185).

## Plan conformance

The PLAN carries no numbered items and names no PLAN-UPDATE or RCA as binding (none exists; nothing references this
plan besides the report and the fix report). The brief's SPEC path plans/arch-next/SPEC-saguaro.md does not exist in
this worktree; the spec is ref/SPEC-saguaro.md, as the report and fix report cite it. Clauses, one row each.

| Item | Plan requirement | Status |
|---|---|---|
| P1 | Base p6-settings-complete; read config/settings.toml and ref/DECISIONS.md | done - 5d7180fdf2's parent is a8e63bb182 (verified); the report's table cites settings.toml line by line and DECISIONS D-001/D-019/D-038 (ref/DECISIONS.md:15, :33, :52, all exist) |
| P2 | Write docs/SETTINGS-TOML.md for users | done (5d7180fdf2), accuracy fixed by fe66287108, 1792895d74, a60afa79a4 |
| P3 | where the file lives | done - schema at config/settings.toml read-only (:9-10); user values in the config JSON's "settings" block, written as saguaro-<model>.json beside saguaro.py (:11-13, F2 fixed); self-check (:15-22) |
| P4 | precedence (settings.toml vs config JSON vs env) | done - schema defaults, the config block, a request's sampling fields winning (config/settings.toml:506), old forms + the one-line note (deprecation wiring serve/server.py:12737, saguaro.py:15562), no key from env (every entry env = false), force_config config-file only (config/settings.toml:73); all verified in round 1, unchanged by the fixes |
| P5 | the 20 settings people change most, one plain line each | done - exactly 20 bullets (:37-67); N2/N3 fixed at :41-44; round 1 checked every bullet against its schema entry, no regression in the fix commits (they touch only :41-44) |
| P6 | how to find any other one | done (:69-77) - the generated table at docs/SETTINGS.md's end (gen_settings_doc --check exit 0, re-run here), the schema entries, the validator CLI (re-run, exit 0), the deprecation line |
| P7 | what the over-allocation WARNING means (never a refusal) | done (:79-100) - F3 fixed: the promise is framed as the contract, today's guards named, each unwired piece disclosed with the gate's own skip line cited |
| P8 | Plain short sentences, no em dashes | done - re-verified: grep for the em dash over the page, the report and the fix report: zero matches |
| P9 | REPORT lists each claim's source line in settings.toml | done (3a404c8204) - the 28-row table (REPORT:31-67); settings.toml cites line-accurate (config/settings.toml untouched by the fixes, so they stay so); N1 cite fixed (bff2cf22e8) |

No required item is missing or deferred; nothing was weakened. No test was changed from "answered" to
"refused/fails" and no assertion weakened - the diff touches no test file (the four changed files are Markdown).

## Checks performed (this round)

- The two CPU-only checks re-run, one at a time, with the venv Python, output under scratch/: tools/settings_schema.py
  on the three configs in the tree - exit 0, no output (scratch/review2_validator.txt); tools/gen_settings_doc.py
  --check - exit 0 (scratch/review2_gendoc.txt). Both match the report and FIX-REPORT.
- Every fix commit's new or changed text traced to its source (the fix-verification section above), including the
  fix report's own cites: tools/release_gate.py:1202-1211, tools/gate/run.py:145-149, serve/qfn_engine.py:350-391
  and :377, serve/server.py:11320-11337, ref/SPEC-saguaro.md:179/:186-187, config/settings.toml:60/:171/:181/:185.
- Diff scope: four Markdown files only (git diff --name-only); serve/, tools/, saguaro.py, setup.py: zero changed
  lines. serve/qfn_engine.py untouched (generated file: no source or generator change, so nothing owed there).
- Feature OFF / byte-identical paths: N/A - no code path in the diff.
- Locks / threads / stdout line interleaving: N/A - no code; the only stdout behaviour the page describes is
  existing (the deprecation note, warn_tight_ram).
- Tests really exercise the change: none exist for a docs page and the plan names none; the report's and fix
  report's two read-only checks (re-run, green) back the page's tool claims. The validator CLI's exit codes
  (tools/settings_schema.py:481-492) back the page's :22 claim directly.
- Paths / secrets: scanned the diff's added lines - no absolute path outside the repo, no secret (all page paths are
  repo-relative; /metrics is an endpoint). I read, listed and wrote nothing outside this worktree; the shared
  info/exclude lives in the common git dir and was not read (the fix report's exclude-line cite is taken on trust -
  its force-added commits exist).
- spec.lock: nothing owed - no test file touched, no @rule tag added.
- Commit hygiene: 10 commits, each touching exactly one named file (verified per commit: page x5, report x2,
  REVIEW-RESULT x1, FIX-REPORT x1); no Co-Authored-By / Claude-Session / Assisted-by lines in any message or
  trailer (grep over full messages: zero); author uniform; working tree clean after the checks (scratch/ is
  excluded).

## Observations (non-blocking)

1. REPORT-doc-settings-toml.md's narrative of the page (:12-24) still describes the pre-fix page ("the configs/ the
   setup writes" :13, "the load-time validation" :13-14, "memory pressure never refuses at runtime" :23-24).
   FIX-REPORT.md:101-105 discloses this explicitly: the report is the original run's record, left as written except
   for the N1 cite fix, and FIX-REPORT.md is the record of the current state. The report's binding deliverable per
   the plan (P9, the per-claim source table) is unaffected because config/settings.toml did not change. Recorded so
   the manager reads the two records in order; no action owed.
2. The plan's phrase "the over-allocation WARNING" is the manager's wording (report OQ1, unchanged): the literal
   string is not in the code, and the page documents the four behaviours it maps to, now correctly framed.

## GPU tests left to the manager

None owed by this diff: four Markdown files, no GPU code, no engine, no build, no card-side behaviour. Nothing run
here touches a GPU: no CUDA/HIP test binary, no engine, no nvidia-smi. For the manager's awareness (as FIX-REPORT
notes), the mechanisms the page now discloses as contract are the migration's owed items: a settings-block reader
at start (F1), the CTX-3 planner and force_config runtime (F3; the release gate skips the impossible-config check
for their absence, tools/release_gate.py:1205-1211, and tools/gate/run.py:145-149 reads force_config ahead of its
landing), and the ERR-8 memory-refusal removal from the engine. When they land, the page's contract descriptions
become true as written and no further doc change is owed for them.

Rules checked: CFG-1, CFG-2, CTX-1, CTX-2, CTX-3, CTX-7, ERR-8, ERR-12, VER-6/R24 (traced: CFG-1/ERR-12 the
validation contract - F1 fixed; CFG-2 the env = false claim - verified; CTX-1/CTX-2 the never-refuse and
ContextTooLong claims; CTX-3/CTX-7 the planner and force_config claims - F3 fixed; ERR-8 the memory-refusal removal
- disclosed as owed, not claimed as present; VER-6/R24 this review - every plan clause mapped above, no test
weakened)
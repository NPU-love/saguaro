# REVIEW-RESULT - p0-gm-per-engine (diff b9542d495a..HEAD, reviewed against PLAN-p0-gm-per-engine.md and REPORT-p0-gm-per-engine.md)

**Verdict: MERGE-WITH-NITS** - all four plan items are done in the mapped commits, both named test modules pass
(verified by running them), no correctness bug found, no production path touched, no secret, no weakened test.
The nits are decisions the manager should confirm, not defects (N1, N2 below).

Rules checked: VER-4, D-036, CTX-3, CTX-7, D-019, D-039 (read at ref/SPEC-saguaro.md and ref/DECISIONS.md -
the brief's plans/arch-next/SPEC-saguaro.md and tools/review_lint.py are not in this worktree; the spec lives
at ref/SPEC-saguaro.md and the cited rules match the code's descriptions there).

## Plan conformance (the brief's binding list)

- **Item 1 - the long-ctx step to every production engine (QFN/Qwen4, DS4, GLM; each named in the output),
  with its sub-parts** - DONE, `f0e1298366`:
  - the per-engine loop, `tools/release_gate.py:1228-1245` (the generated script: `PLAN=$(config_names.py
    --engine-plan)`, `while IFS=$'\t' read -r ENGINE CFG ... done <<< "$PLAN"`, `exit $RC`; verified rendered
    and `bash -n`-clean for both the plain and `--config` shapes);
  - each engine named: `long-ctx [$ENGINE]: $CFG` per engine plus the tool's `engine: <family> (<label>)` and
    `long-ctx [<family>]: PASS/FAIL` (`tools/release_gate.py:1188-1196`, `tools/qwen4/long_ctx_check.py:682`);
  - 200K conversation (grow-200k) and the max_context conversation (grow-ctx, or ctx-file with the artifact)
    and the pair (two >=128K at once) - base items, preserved;
  - restore of both from disk: the restore item covers the grown conversation(s); with an artifact the 1M
    conversation's restore-from-disk is the ctx-file item (its needle turn must show the restore's own lines)
    - the coder's disclosed reading (REPORT OQ4), consistent with VER-4's "each phase pays the 1M read once";
  - the impossible-config check: `longctx_impossible_skip` (`tools/release_gate.py:1205-1210`), printed once
    per engine run (`tools/qwen4/long_ctx_check.py:478`) - the plan's "until then a skip line naming it";
    verified CTX-3's planner and force_config are genuinely not in this tree (grep), so the skip is owed, not
    shirking.
- **Item 2 - the 1M conversation from a saved file prepared once per release (a tools/ script builds it),
  not re-read every gate** - DONE, `c6724e8752`: `tools/qwen4/prepare_long_session.py` (the builder; the
  artifact `session.json` + `sessions/`, re-prepare replaces stale files, a target the box cannot hold fails
  at build), `long_ctx_check.py --prepared-session` (load_prepared's refusals with reasons before the server
  starts, seed_sessions), and the gate's convention branch `$BETA/longctx-session-$ENGINE`
  (`tools/release_gate.py:1237-1244`). The missing-artifact fallback is a disclosed decision - see N1.
- **Item 3 - any refusal or truncation within max_context fails the step; Paul's 12-15 lines must fail it** -
  DONE, `487c514162`: `LONGCTX_REFUSAL_RE` gains the GLM elastic lines and item E's "gave all it can"
  (`tools/release_gate.py:1112-1115`), `LONGCTX_RESTORE_RE` gains DS4's take-back and GLM's disk take with
  the RAM moves excluded (`tools/release_gate.py:1176-1178`); the truncation detector (the needle) unchanged;
  the Paul 12-15 pin (`tools/test_release_gate.py:1296-1300`) is byte-unchanged from the base and still FAILs
  the parser - verified in the suite run.
- **Item 4 - CPU tests with fakes; card time is the manager's; REPORT maps 1-4 to commits** - DONE,
  `4475f6036a` + the report at `989669e080`: `tools/qwen4/test_long_ctx_check.py` (22 tests) and the
  9 new/grown pins in `tools/test_release_gate.py`; the report's table maps items 1-4 to the four commits.

No item is missing or deferred by the coder. Nothing here is FIX-FIRST.

## Verification I ran (CPU-only, no GPU, no engine, no server)

- `/opt/llm/saguaro/.venv/bin/python -m unittest tools.test_release_gate` - **153 tests OK** (the base had 144
  test defs; the diff adds 9 and weakens none - the only removals are docstrings and two extended lists).
- `/opt/llm/saguaro/.venv/bin/python -m unittest tools.qwen4.test_long_ctx_check` - **22 tests OK**.
- The generated long-ctx step script rendered for host paul, plain and with `--config`, `bash -n` clean
  (scratch/review/longctx.sh, scratch/review/longctx-cfg.sh).
- `git diff --name-only b9542d4..HEAD` - only REPORT/docs/tools files: **serve/ and engines/ untouched**, so
  serve/qfn_engine.py (the generated file) is not touched at all, let alone outside its generator.
- No secrets: `copied_config` pops `api_key` from every run config and the test pins it
  (`tools/qwen4/test_long_ctx_check.py:105-116`); the manifest carries no key; the diff's only "secret" is
  the test's fake value.
- Paths: the tools write under their work folder and the artifact dir (both intended); the tests write under
  scratch/ only. No path outside the repo is read or written by any changed code.

## Checklist items from the brief

- **Correctness bugs**: none found. The loop's `RC` survives (herestring, not a pipe), an empty plan fails
  with a named message, `--config` narrowing resolves by path/stem/display name
  (`tools/config_names.py:161-170`), `ServerProc.stop`'s ProcessLookupError fix is right
  (`tools/qwen4/long_ctx_check.py:352-364`), and the caller's config is never mutated (the args/env copy).
- **Feature OFF unchanged**: there is no production feature flag here - the change is QA-tool-only; without
  an artifact the tool grows live exactly as the base did (the old items, the old verdicts), and all 144 base
  test pins pass unchanged. The output lines gained the engine name and the skip line - that IS the feature.
- **Locks / threads / stdout**: no new locks; the pair's two threads (base code) print nothing inside the
  threads; the new ctx-file prints are `flush=True`; the gate's per-engine runs are sequential, so stdout
  interleaving is not newly at risk.
- **Generated file**: serve/qfn_engine.py untouched (above).
- **Tests really exercise the change**: yes - EnginePlan over fake installs, the step-script pins, the
  refusal/restore parsing over recorded DS4/GLM lines, the artifact round trip and every load_prepared refusal,
  the per-engine save-wait lines over fake logs, both tools' dry runs as subprocesses on fake QFN/DS4/GLM
  configs, and the bad artifact failing before any server starts. One gap, N3 below.

## Findings by severity

**None critical, none major.**

- **N1 (manager's decision, disclosed): the missing-artifact fallback is a NOTE, not a FAIL**
  (`tools/release_gate.py:1238-1244`; REPORT OQ3). Plan item 2 says the 1M conversation "comes from a saved
  file prepared once per release"; the step grows it live when `<beta>/longctx-session-<engine>` is absent,
  saying so and naming the builder. That keeps the gate runnable before the first per-release prepare, but it
  means a host that never runs prepare_long_session.py never exercises the artifact path. The coder flagged
  it and the one-line change to require the artifact; the manager should pick. Not a plan violation - the
  item is built and used whenever the artifact exists.
- **N2 (disclosed heuristic): DS4's save-wait counts any "wrote a conversation to" in the window**
  (`tools/qwen4/long_ctx_check.py:250-251`; REPORT OQ1). DS4's write-aside carries no token count, so a
  different conversation's write-aside landing in the same window could satisfy the wait. The window is that
  conversation's own (mark before its needle turn, wait before the next item grows), and the first per-engine
  run measures DS4's timing - but a false PASS here would be silent. Worth a second look once the manager's
  first DS4 run reports.
- **N3 (test gap, minor): the generated loop's runtime semantics are pinned as strings only**
  (`tools/test_release_gate.py:337-360` pins `exit $RC`, the loop, the branch; SyntaxOfTheGeneratedScripts
  runs `bash -n`). No test executes the loop (e.g. with a fake plan on a PATH-stubbed python) to prove one
  engine's FAIL fails the step. The script is simple and renders correctly (I checked both shapes), so this
  is a nit, not a hole.
- **N4 (environment note): the brief's SPEC path does not exist in this worktree.** plans/arch-next/SPEC-
  saguaro.md and tools/review_lint.py are absent; the spec is ref/SPEC-saguaro.md (untracked, as the report
  says of ref/). I checked the cited rule ids there. If review_lint.py is expected to run on this review, the
  manager should note it is not in the tree.
- **N5 (inherited, unchanged): the win host's step stays single-config** (`tools/release_gate.py:1693-1699`;
  REPORT OQ7). The VM has no card (the step SKIPs before any work) and carries Qwen4 only; the Linux step
  covers every production engine. Consistent with the plan's scope - noted so it is on the record.

## GPU left to the manager (none run here)

From REPORT section 3 (I verified none of it ran: no engine, no server, no CUDA/HIP binary, no nvidia-smi in
this review): the builder's first real run per host and engine with the save-timing measurement; the check
tool's first per-engine run (DS4 and GLM first - the restore-evidence and save-wait lines on live engines);
the ctx-file item and the validation path on a real artifact; the full gate run with the per-engine step on
all hosts and the wall-time correction; the pair on the 1-slot host; the impossible-config check when CTX-3
and force_config land; the guaranteed-context line when paul-kv-giveway-164k-2's engine side lands.
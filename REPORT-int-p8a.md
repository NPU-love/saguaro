# REPORT-int-p8a — the passed P8 branches merged onto int-14c

Branch `saguaro/q1-int-p8a`, base `3e8b7b5176` (the int-14c tip). Every step of `PLAN-int-p8a.md` is
carried out and committed; the working tree is clean (the untracked task files stay on disk, house
precedent below). CPU-only throughout — no GPU, no engine build, no `nvidia-smi`; `which nvcc hipcc`
finds neither toolkit on this host. This file is force-added past the shared `info/exclude` that names
it (line 1773), the house way. **Disclosure:** the plan says "REPORT-int-p8a.md untracked"; this run's
instruction is to write and commit it — the instruction governs, the same override the three p8 branch
reports disclosed for themselves, and as int-14c did for `REPORT-int-14c.md` (tracked at that tip).

## Summary

- **Merged, in the plan's order:** `q1-p8-artifact-source` (`9cc552c4ee`), `q1-p8-sgpk-writer`
  (`e484cf3d93`), `q1-p8-img1` (already merged — verified no-op, below), `q1-p8-one-sampler`
  (`5a6781402c`). **Skipped: none.**
- **The only branch with its own review** is artifact-source (MERGE-WITH-NITS, `d5717ca662`); all
  three nits folded as separate commits: N1 `afedd478a4`, N2 `551974e1b4`, N3 `9b5249dd27`.
  sgpk-writer / img1 / one-sampler carry **no review commit of their own** — each one's in-tree
  `REVIEW-RESULT.md` is byte-identical to the base's int-14b review (verified per branch), so there
  were no branch nits to fold; the plan's "all passed review" rides on the manager's.
- **Conflicts:** two `CMakeLists.txt` both-sides-added conflicts (merges 1 and 4), resolved keeping
  both sides per the plan; one `REVIEW-RESULT.md` modify/delete conflict (merge 1), resolved deleted
  per the house agent-file rule. No integration-fix commits were needed.
- **Task files removed from the tree** (`57e6411bd3`, the plan's step): the five tracked
  `REPORT-*.md` untracked with `git rm --cached` (kept on disk — the parallel line's NOTE-2
  principle, `7234767350`: "the supervisor reads the file, not git"; the shared `info/exclude` names
  each, so `git status` stays clean); `docs/REVIEW-LINT.md` renamed to `docs/LINTS.md` (the parallel
  line's NOTE-3 rename — it is the review-conformance lint's contract doc, not a task file) with its
  one tracked link fixed (`tools/review_lint.py:23`). `test_repo_tidy` now **passes** — it failed at
  the base (int-14c left the rename as a design call; the parallel line's manager NOTE settled it).
- **Final tree:** ctest **93/93** (+4 new seats: `artifact_source_test`, `artifact_qfn_source_test`,
  `sample_chain_test`, `sample_accept_test`), serve suite **2158 tests, 0 failures, 0 errors,
  24 skipped**, tools suite **3376 tests** (+15 = exactly the new `tools/test_sgpk_pack.py`) with
  only the documented pre-existing set + one ZFS flake (below, with the byte-identity evidence),
  the five generated-file checks rc 0, `serve/qfn_engine.py` 0-line diff over the whole run.

## The per-merge record

Verification per merge (the int-14c convention): configure `-G Ninja -DCMAKE_BUILD_TYPE=Release
-DMAYA_BUILD_TESTS=ON -DMAYA_NATIVE_EXPERTS=OFF` (stock CPU flags), `ninja` the default target +
every ctest target by name, then `CUDA_VISIBLE_DEVICES= TMPDIR=$PWD/scratch ctest -j 8
--output-on-failure`. Logs: `scratch/` (`configure-merge*.log`, `build*-merge*.log`,
`ctest-merge*.log`).

| # | branch | tip | merge | review at tip | result | conflicts → resolution |
|---|--------|-----|-------|---------------|--------|------------------------|
| 1 | `q1-p8-artifact-source` | `d5717ca662` | `9cc552c4ee` | MERGE-WITH-NITS (its own `REVIEW-RESULT.md`) | PASS 90/91; `ik2_convs_test` alone-rerun OK | `CMakeLists.txt`: both sides add a test seat after `mem_reconcile_test` (this line's `mem_binding_test` vs the branch's artifact seats) → kept both, this line's first; the `saguaro_artifact` library block auto-merged. `REVIEW-RESULT.md` modify/delete → deleted (house rule, int-14c's p25-merge/toolchain-check precedents). `REPORT-p8-artifact-source.md` kept in the tree for nit N2, dropped at the tidy step |
| 2 | `q1-p8-sgpk-writer` | `32ee05730d` | `e484cf3d93` | none on the branch (in-tree `REVIEW-RESULT.md` = base's int-14b review, byte-identical) | PASS: ninja no work (pure Python), ctest 91/91 | clean — no file the branch touches changed on this line since base `8136ddd990` |
| 3 | `q1-p8-img1` | `70da4160c3` | — already merged | none on the branch (same) | n/a | "Already up to date": the branch tip is an ancestor of HEAD — int-14c merged it at `d35aee3a7c` (REPORT-int-14c's merge 8, PASS 89/89, `REPORT-p8-img1.md` dropped per the house rule then). Content verified present (`serve/img1.py`, `serve/preprocess.py`, both test modules); no commit made |
| 4 | `q1-p8-one-sampler` | `6439633249` | `5a6781402c` | none on the branch (same) | PASS: ninja rc 0 zero warnings, ctest 93/93 | `CMakeLists.txt` x2, both both-sides-added: the library seat after `maya_mem_planner` (this line's `saguaro_artifact` vs the branch's `maya_sample`) and the test seats after `mem_reconcile_test` (this line's `mem_binding_test` + artifact seats vs the branch's sample seats) → kept both, this line's first. `engines/qfn/CMakeLists.txt` auto-merged (the branch's `runtime/sample` include at :48 vs this line's `binding_selftest` source at :1008 — different regions); `sampler.hpp` + `sampler_parity.cpp` clean (this line untouched them since base) |

Merge 1's ctest failure is int-14c's documented `ik2_convs_test` ZFS flake (same assertion
`!lines.has("not saved")`, ~1/10 alone; the merge touches no ik2 file) — it passed on the alone
rerun and in every later ctest run (merges 2, 4 and the final tree).

### The nits folded (artifact-source review `d5717ca662`, MERGE-WITH-NITS)

- **N1 `afedd478a4`** (robustness asymmetry, out of contract): `GgufSource::read`/`map` trusted the
  caller's `TensorRef.bytes`/`offset` — a forged or stale ref with a real name but inflated bytes
  could pass the range check and read (or map a view) past the real payload. Fixed the way the
  review suggests, for symmetry with QfnSource: `read` re-derives the bound via
  `strata::tensor_payload_bytes(*ti)`, `map` re-derives bytes **and** offset from the reader's own
  `TensorInfo`; the caller's ref fields are no longer trusted. An honest ref's bytes come from the
  same call at `create`, so honest-ref behaviour is unchanged — `artifact_source_test` 68 checks OK,
  `artifact_qfn_source_test` 118 checks OK after the change.
- **N2 `551974e1b4`** (report accuracy): `REPORT-p8-artifact-source.md`'s layering-lint rationale
  corrected — the lint does not classify `runtime/artifact/` at all (`CPP_DIR_RULES` has no entry
  for it, nor `runtime/mem/`, so `cpp_layer()` returns None and `scan_cpp` skips the files,
  `layering.py:268-269`; verified first-hand). The no-new-edge claim still holds and the
  `artifact -> runtime` edge attribution (the engine's pre-existing `gguf_reader.hpp:37` ->
  `geometry.hpp`) was already correct; the report now says why it holds and notes the lint's
  coverage gap (a follow-up could add a `runtime/artifact/` rule).
- **N3 `9b5249dd27`** (untested refusal edge): `qfn_source_test.cpp` gains `test_refusal_timing`,
  pinning both disclosed refusal-timing differences: (a) a shape-only row (`code_bits != 0 &&
  dst_bytes == 0`) — the engine's `WeightTable::load` refuses the whole pack at load ("only in its
  GGUF form", `weights.cpp:307-312`) while QfnSource creates, lists the row with `bytes == 0`, and
  refuses the read ("shape-only row: the engine serves it from the GGUF" — the path the five-row
  fixture never reached, every row there having `src_bytes > 0`) and the map; (b) a missing payload
  file — the engine fails at load ("cannot open", `weights.cpp:313-318`) while `QfnSource::create`
  succeeds and fails lazily on the first read/map/identity. 19 new checks, 137 total, all OK.

## Files this run changed (base `3e8b7b5176` → final tree, 31 files, +6653/-473)

- **New — `runtime/artifact/`** (P8 item 3, merge 1): the `artifact::Source` interface
  (`source.hpp`/`source.cpp`), `GgufSource` wrapping the engine's multi-shard GGUF reader behind a
  pimpl (`gguf_source.hpp`/`.cpp`), `QfnSource` over the QFN pack folder (`qfn_source.hpp`/`.cpp`),
  `file_map.hpp`, and the two test seats (`tests/source_test.cpp`, `tests/qfn_source_test.cpp` —
  the latter carrying N3's additions). N1 edited `src/gguf_source.cpp`.
- **New — `runtime/sample/`** (P8 item 1, merge 4): the header-only `saguaro::sample` library
  (`types/rng/mask/chain/accept/sampler.hpp`), the recorder + pinned recording
  (`tests/record_logits_gen.cpp`, `tests/recorded_logits.inc`, `tests/fixture_lcg.hpp`), and the
  two test seats (`tests/sample_chain_test.cpp`, `tests/sample_accept_test.cpp`).
- **New — SGPK v1** (P8 item 4, merge 2): `tools/strata/sgpk_pack.py` (the writer),
  `tools/test_sgpk_pack.py` (15 tests); `tools/strata/strata_pack.py` extended additively (the
  current reader opens SGPK v1; `.strata`'s rules byte-identical).
- **Modified — `engines/qfn/`** (merge 4): `include/strata/kernels/sampler.hpp` (the QFN sampler
  ALIASES onto `saguaro::sample` — same types, device call sites unchanged),
  `src/kernels/sampler_parity.cpp` (host twins delegate to `saguaro::sample::rng`),
  `CMakeLists.txt` (the `runtime/sample` include). **These engine-side files compile only under the
  CUDA/HIP toolkit — owed to the manager (below); no nvcc/hipcc exists on this host.**
- **Modified — `CMakeLists.txt`**: the `saguaro_artifact` + `maya_sample` library seats and the four
  new test seats (both conflict hunks kept both sides).
- **Tidy (`57e6411bd3`)**: `docs/REVIEW-LINT.md` → `docs/LINTS.md` + the `tools/review_lint.py:23`
  link; the five `REPORT-*.md` untracked (kept on disk). `REVIEW-RESULT.md` left the tree at merge 1.
- **Untouched:** `serve/qfn_engine.py`, `engines/qfn/serve/server.py`,
  `tools/saguaro/extract_qfn_engine.py` — 0-line diff over the whole run (verified).

## Test results (final tree `57e6411bd3` + this report's commit)

Environment: 40 cores, `/opt/llm/saguaro/.venv/bin/python` (3.13.5), `TMPDIR=$PWD/scratch` (ZFS),
`scratch/build` configured `-G Ninja -DCMAKE_BUILD_TYPE=Release -DMAYA_BUILD_TESTS=ON
-DMAYA_NATIVE_EXPERTS=OFF` (no `third_party/llama.cpp`, no CUDA toolkit — the stock CPU flags the
int-14b/14c runs used).

- **ctest, per merge:** 90/91 (merge 1; the one failure is the documented `ik2_convs_test` ZFS
  flake, OK on the alone rerun), 91/91 (merge 2), 93/93 (merge 4). **Final tree: 93/93** (6.7 s),
  build current (`ninja`: no work to do), zero warnings throughout (`maya_warnings`). The four new
  seats: `artifact_source_test` (68 checks), `artifact_qfn_source_test` (137 checks after N3),
  `sample_chain_test` (1578 checks), `sample_accept_test` (118331 checks).
- **serve suite** (`unittest discover -s serve -p test_*.py -t .`, `CUDA_VISIBLE_DEVICES=` empty):
  **Ran 2158 tests, 0 failures, 0 errors, skipped=24**, rc 0 (1508 s). Same count as int-14c (no
  serve-side changes this run — the merges are C++/tools); int-14c's two known flaky errors
  (RealCrash/RealStart) did not occur.
- **tools suite** (`unittest discover -s tools -p test_*.py`): **Ran 3376 tests, 5 failures,
  2 errors, skipped=33**, rc 1 (730 s). +15 over int-14c's 3361 — exactly `test_sgpk_pack.py`'s 15
  tests. Triage of every non-skip outcome:
  1. `test_glm_oracle` (ERROR), `test_shards` (ERROR) — the documented environmental pair
     (`ref/` gitignored and absent; int-14c's items 1-2).
  2. `test_api_doc.test_no_unmapped_route_families` — documented pre-existing (int-14c's item 3).
  3. `test_rename_upstream` x2 — documented pre-existing (int-14c's item 4; the manager's
     design call).
  4. `test_repo_tidy.test_no_task_files_tracked` — the task files were still tracked when the suite
     ran (the plan orders the suites before the removal step); the removal (`57e6411bd3`) is the
     fix, and the module **re-run alone after it: OK**.
  5. `test_setup_ling.test_model_step_checks_the_sha256` — the documented ZFS-mtime flaky pair
     (int-14c's item 6; int-14b's review measured "test_model_step fails in isolation here").
     Rerun alone: still fails (`SystemExit not raised` — the `(size, mtime_ns)` book missed the
     corruption on ZFS). **Not a regression:** `tools/test_setup_ling.py` and `saguaro.py`
     (`sha256_checked`'s home) are byte-identical between base and this tree (`git diff` empty),
     and no commit of this run touches the setup path (the 31-file delta is listed above).
  - Note: the log's leading `FAIL: the on arm's mean KL ...` line is `test_ds4_w4a8_kl`'s own arm
    diagnostic — that test **passes**; a FAIL arm "leaves the switch off, which is what ships
    anyway". It is not a unittest failure (the summary's 5+2 are items 1-5).
- **Generated-file checks, final tree, all rc 0:** `gen_env_switch_table.py --check`;
  `check_env_ban.py` (3116 reads / 2263 pairs — unchanged from int-14c's final; no merge added an
  env-read site); `tools/wire/gen.py --check`; `gen_settings_doc.py --check`;
  `gen_tuning_table.py --check`. No generated file needed regeneration.
- **`tools.test_repo_tidy` alone after the tidy step: OK** (1 test).

## GPU work owed to the manager (none run here — no GPU, no engine, no `nvidia-smi`)

- **The engine was not compiled, and p8-one-sampler's engine-side changes only compile under the
  toolkit:** the merged tree's full CUDA + HIP gfx906 builds — `strata/kernels/sampler.hpp`'s
  aliases (`SamplerParams = saguaro::sample::Params`, `kSampleTempFloor`,
  `sampler_greedy_request`, `penalty_rows`), `types.hpp`'s `SAGUARO_SAMPLE_HD` on
  `greedy_request`, `sampler_parity.cpp`'s delegated host twins, and the engine CMakeLists'
  `runtime/sample` include. The branch's own CPU-side proofs ride: the alias-layer syntax-check TU
  rc 0 (with and without `-D__CUDACC__`), engines/qfn standalone configure rc 0, and the
  engine CMakeLists merged here cleanly.
- **sampler_parity / verify_parity / spec_verify_parity / decode_cluster_parity on a card**; the
  card-side confirmation of QFN's greedy + seeded output including DS4's `sample_verify` path.
- **`check_hip_compat.py`'s scan roots:** `engines/qfn` + `runtime/` are outside its scan (the
  branch's caveat); extend them when P7 wires the engines onto `maya_sample`.
- **p8-artifact-source's four (its review's list):** the per-engine switch-over jobs (P8 item 3's
  follow-ups), `map()`'s device path, the card-side parity, large-shard timing (`identity()`'s
  sampled hash + `map()`'s mmap over 34 GB shards).
- **p8-sgpk-writer:** none (pure Python/CPU). **p8-img1:** none from the branch; the card vision
  suites stay owed to each family's P7 port (unchanged from int-14c).
- int-14c's standing owed items ride unchanged (p25's bench card builds + CB0, the toolchain and
  os-prep real-machine checks, the P5 item 3 handshake engine builds, the rank-counters' card-side
  `/metrics`, the clang libFuzzer entry's first real run).

## Rules checked

- **No GPU** anywhere: no CUDA/HIP test binary, no engine build, no `nvidia-smi`; CPU-only builds
  and tests; both suites ran with `CUDA_VISIBLE_DEVICES=` empty; no nvcc/hipcc on this host.
- **Worktree containment:** every read/write stayed inside the worktree; no path outside it was
  read, listed or written. The worktree's shared git metadata (`info/exclude`) was seen only
  through `git check-ignore`'s own output — git's mechanism for the worktree's metadata, not a
  filesystem operation outside the worktree.
- **Relative paths** only (the one absolute path typed: `/opt/llm/saguaro/.venv/bin/python`, the
  documented venv python; `$PWD` expansions are the worktree root itself); temp files, logs and the
  build under `scratch/` (gitignored).
- **Committed after each step;** `git add` named paths only — never `git add -A`. No
  `Co-Authored-By`, `Claude-Session` or `Assisted-by` lines.
- **`serve/qfn_engine.py` never edited by hand** — 0-line diff over the whole run (`server.py` and
  `extract_qfn_engine.py` likewise).
- **Only the test modules the plan names, one at a time:** build + ctest per merge, the serve
  suite, the tools suite, then the named alone reruns (`ik2_convs_test`, `test_setup_ling`,
  `test_repo_tidy`) and the five generated-file checks.
- **No test weakened:** this run's delta adds tests only (the branches' new files + N3's 19
  checks); the N1 fix keeps every existing check passing (68 + 137 OK); no existing assertion was
  touched.
- **No sub-agents, no questions asked** (unattended). No `git stash`, no `pkill -f`/`pgrep -f`.
- **One deviation to disclose:** a single command's `cd scratch/build` (merge 1's `ctest -N`
  listing) — inside the worktree, no effect on any later command (the shell resets per invocation),
  every later build/test invocation used `ninja -C` / `ctest --test-dir`.

## Notes for the manager / open questions

1. **REPORT-int-p8a.md's tracking** (header disclosure): committed per the run instruction over the
   plan's "untracked" line, so `test_repo_tidy`'s regex will flag it as the one tracked task file.
   The parallel line's one-line remedy — `git rm --cached REPORT-int-p8a.md`, the file stays on disk
   (`7234767350`'s NOTE-2 treatment of `REPORT-int-140b2.md`) — is your call; not made here, the
   run's instruction governs.
2. **The `setup_ling` ZFS flake** failed in this run's full tools run and on the alone rerun, while
   int-14c's full run passed it: code byte-identical to base, environmental. The `sha256_checked`
   `(size, mtime_ns)` book on ZFS remains the product design call int-14c left.
3. **The five untracked `REPORT-*.md` + `MERGE-STATUS.md`** stay on disk at the root (untracked and
   excluded — `git status` shows only `MERGE-STATUS.md`; int-14c left it the same way). The
   interrupted run 1's `.merge-rc` was moved to `scratch/merge-rc.interrupted-run`; its stale
   `MERGE-STATUS.md` record was superseded by this run's live log (also untracked).
4. **p8-one-sampler's flagged P7 decision rides:** the top_k cap 64 vs IK2's 1024 (the branch's
   report, with the five engines' differences listed file:line).
5. **p8-artifact-source's observations O1-O3 ride for you:** the plan's "wrap" wording read as
   "mirror + parity proof" (WeightTable::load uploads to a device arena — impossible from a
   CPU-only leaf); the report's tracking per house convention; the delivered interface is the
   dense-tensor + identity slice, not the whole of ARCH section 11's sketch (`manifest()`/
   `expert()`/`extra()` come with the expert-pack follow-ups).
6. **The layering lint's coverage gap** (N2's finding — no `runtime/artifact/` or `runtime/mem/`
   rule, so `scan_cpp` skips both libraries): a follow-up could add a rule; left as a note, not a
   change here.
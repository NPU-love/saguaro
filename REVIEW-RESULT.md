# REVIEW-RESULT.md - p11-toolchain-check review (read-only; this file is the only one written)

MERGE-WITH-NITS

Review of `git diff 8136ddd99080d235aed6b12d7c31070089edbab7..HEAD` (base int-14b; 4 commits: `11ce5fcf12`
saguaro.py, `223255d35a` the test module, `0ee0eaaf9b` CHANGELOG, `c7fcab9910` the report) against
PLAN-p11-toolchain-check.md and REPORT-p11-toolchain-check.md. The diff touches exactly four files
(`saguaro.py` +34/-5, `tools/test_toolchain_check.py` new 212 lines, `CHANGELOG.md` +11, the report).
All runs CPU-only: the plan's test module `tools.test_toolchain_check` re-run here, 11 OK; `py_compile saguaro.py`
clean. No GPU: no CUDA/HIP test binary, no engine, no nvidia-smi; the GPU work is listed for the manager below.

## Verdict

**MERGE-WITH-NITS.** No correctness bug found; every plan item done (the table below); no test changed or
weakened (the diff adds a new test file only); the generated file untouched (`serve/qfn_engine.py` 0-line diff);
no new locks, threads or stdout surfaces; nothing outside the repo, no secrets; no attribution lines in the range.
The two nits are cosmetic wording edges; the observations ride for the manager (the report's disclosed deviations
and the GPU work it lists).

## Findings

### Blocking

None.

### Nits

- **N1 (cosmetic, `saguaro.py:2244-2246`).** The mixed line says "the build uses the newest CUDA 12.x installed,
  which compiles both classes". For a mixed set that also spans Blackwell (sm >= 100) with only a sub-12.8 12.x
  installed, that claim is not quite true - but the check's own problems line (`saguaro.py:2643-2646`, window
  `(12.8, 13.0)` from `nvcc_range`, `saguaro.py:2181-2185`) stops the build before any compile, so the note is
  never the last word. Pinned by `tools/test_toolchain_check.py:201-208` (told AND stops). No action required.
- **N2 (cosmetic, `saguaro.py:1895`).** On Linux, `tool_version` returns `(0, 0)` when hipcc exists but reports
  no version (`saguaro.py:1210-1212`), and `(0, 0)` is truthy, so with `SAGUARO_HIP_ALLOW_ROCM6=1` the ok line
  would read "hipcc 0.0". Pre-existing shape (the gate at `saguaro.py:1879-1880` behaved the same before the
  diff), extreme edge, cosmetic. The Windows branch is safe: `hv` is None when hipcc.exe is absent and the line
  omits the suffix (`saguaro.py:1860`).

### Observations (for the manager, not defects of this change)

- **O1 (the report's O1/O2 wording questions - checked against the DECIDED rule, both stand).** The mixed line
  names what the box needs (12.x for the older cards) and that one newest 12.x builds both classes rather than
  demanding two installed toolkits - that matches PLAT-6 verbatim ("a mixed P40 + T4 box = one 12.x build",
  `ref/SPEC-saguaro.md:247`), so the implementation is conformant as written. The sm < 75 cut (Pascal/Volta =
  the older class) matches PLAT-6's "any sm_70 or older means CUDA 12.x ... else 13.x" and CUDA 13's real
  support (Turing sm_75 builds on 13.x); D-014's summary line's "Pascal/Turing/Volta" wording is the looser of
  the two and the report discloses following the code (`REPORT-p11-toolchain-check.md:102-104`). If Ken wants
  either wording changed, both are one-string changes.
- **O2 (the plan's "REPORT untracked" vs the committed report).** `PLAN-p11-toolchain-check.md:9` says the
  report stays untracked; the coder committed it (`c7fcab9910`), disclosing the deviation
  (`REPORT-p11-toolchain-check.md:108-110`) because the job brief requires the report committed. The report
  exists with all the content the brief names; the tracked-vs-untracked point is a harness conflict, disclosed,
  for the manager to confirm.
- **O3 (the report's six other test-module runs - accepted as claimed, spot-checked).** The plan names no test
  modules by name (its test clause is "fake card lists and fake toolkit roots", which is
  `tools/test_toolchain_check.py` - re-run here, 11 OK); the report's other runs (test_maya_pascal 4,
  test_setup_clangcl 29, test_setup_qfn 219 + 1 pre-existing skip, test_setup_all_gpus 4, test_maya_hip 65,
  test_build_py 19) are regression claims over the changed code. This review verified by grep that no existing
  test pins the one changed pre-existing output line (no assertion on the old "ROCm: ...; CPU:" format in
  `tools/test_maya_hip.py`) and that the strings `tools/test_setup_qfn.py:2571,2580,2612` assert on are on
  lines the diff does not touch. A full tools run before merge would close this completely; the manager's call.
- **O4 (GPU work owed to the manager - none run here, by rule; the report lists the same,
  `REPORT-p11-toolchain-check.md:85-93).** (1) A real mixed box (P40 + a sm_75-or-newer card): the setup's
  mixed line, the 12.x pick and the engine build with it. (2) A Pascal box with only CUDA 13 installed: the
  stop-before-build line and hint on the real nvcc scan (the tests stub the versions). (3) The HIP ok line's
  hipcc version on a real ROCm 7 install (Linux and Windows). (4) D-014's card tests when they land: 12.x on
  the P40, 13.x on the T4.

## Verification detail (each item the brief names)

- **Correctness.** `mixed_toolchain_note` (`saguaro.py:2234-2246`): the guard returns None for the empty set,
  None and every one-class set (`not archs or min >= 75 or max < 75`), and min/max make it order-insensitive -
  pinned at `tools/test_toolchain_check.py:86-96`. `check_hip_pc`'s refactor keeps both gates identical: Windows
  `hv is not None and hv < (7, 0)` (`saguaro.py:1860-1862`) is the old `hipcc is not None and tool_version(...)
  < (7, 0)`; Linux `hv < (7, 0)` (`saguaro.py:1879-1880`) is safe because `tool_version` never returns None
  (`saguaro.py:1210-1212`); `hv` is defined on both platform paths before the ok line (`saguaro.py:1895`), and
  the early `return check_hip_pc(...)` recursion (`saguaro.py:1849-1850`) exits before it. `CUDA_HOME`'s
  candidate is falsy-filtered like the pre-existing `CUDA_PATH` one (`saguaro.py:2192` `if c`), so an unset or
  empty `CUDA_HOME` leaves the candidate list byte-identical to base. The mixed warn sits after the toolkit
  check and before the problems fail (`saguaro.py:2652-2656` vs `:2752-2756`), so a mixed box that cannot build
  is told AND stopped - pinned end to end.
- **Behaviour with the feature OFF unchanged.** There is no flag; the change is additive by design. The only
  pre-existing output change is the hipcc version suffix on check_hip_pc's ok line - the plan's own "which
  nvcc/hipcc versions are installed" clause (`PLAN-p11-toolchain-check.md:7-8`) - and no test pins the old
  format (grep above). A one-class card set gets no new line (`tools/test_toolchain_check.py:186-192`), and a
  CUDA-less or single-class CUDA box's output is untouched apart from that.
- **Locks / threads / stdout.** No new locks, no threads, no subprocesses in the diff; the new lines go through
  setup's standard `ok`/`warn` line printers (`saguaro.py:96` import), the same once-per-line stdout discipline
  as the lines around them - no interleaving surface added.
- **Generated file.** `git diff 8136ddd..HEAD -- serve/qfn_engine.py` is empty (0-line diff, verified);
  `engines/qfn/serve/server.py` and `tools/saguaro/extract_qfn_engine.py` are untouched; the diff touches only
  the four files named above.
- **Tests really exercise the change.** `tools.test_toolchain_check` re-run in this review: 11 OK. The module
  pins the plan's clauses on fake cards and fake roots: `nvcc_range`'s window per set including the mixed and
  Blackwell floors (`:59-66`); `pick_nvcc`'s newest-that-fits, only-13-reported, nothing-installed and silent-nvcc
  (`:68-75`); `toolkit_hint` per OS (`:77-84`); `mixed_toolchain_note` directly (`:86-96`); `find_nvcc` over a
  fake cuda-12.8 + cuda-13.0 root pair in a tempdir with the versions stubbed - 12.8 for Pascal, 13.0 for a
  newer set, 12.8 for the mixed set, `--nvcc` honoured as given, a silent root skipped (`:103-127`); `CUDA_HOME`
  a candidate beside PATH's and `/usr/bin`'s with `Path.glob` stubbed deterministic so the real `/usr/local` and
  `/opt` stay out of it (`:129-142`); and `check_pc` end to end on fake card lists - the mixed box (Tesla P40 +
  Tesla T4) told and set up on the 12.8 given, one-class boxes silent, Pascal-with-only-13 stopped before any
  build with the reason, the "CUDA 12.0 or newer but older than 13.0" want and the per-OS hint, and the mixed
  box with only 13.x told AND stopped (`:145-208`). No existing test was changed or weakened: the diff adds the
  module only.
- **No paths outside the repo, no secrets.** The tests' fake toolkit roots live in
  `tempfile.TemporaryDirectory()` (auto-cleaned; the same pattern the existing `tools/test_*.py` modules use);
  no credential-like content anywhere in the diff; the CHANGELOG addition is ASCII-only (verified with
  `grep -P` over the added lines); the only absolute paths in the diff are the report's own text.
- **Commit hygiene.** Four commits, one per numbered step, each touching only its named paths (verified per
  commit with `git show --stat`); zero `Co-Authored-By`/`Claude-Session`/`Assisted-by` lines in the range
  (verified); the report's cited hashes match the log.

## Plan conformance

`PLAN-p11-toolchain-check.md` is one paragraph with no numbered items; each requirement it names is a row
below. No PLAN-UPDATE or RCA is named by the plan; `ref/DECISIONS.md` D-014 and `ref/PLAN-migration.md` P1/P11
item 3 are context it names as binding reading - both were read, and the change was checked against them
(PLAT-6, the DECIDED rule behind D-014, at `ref/SPEC-saguaro.md:247`).

| # | plan item | status |
|---|-----------|--------|
| 1 | The setup checks the toolchain up front, from the detected cards: which toolchain each card set needs (the late mid-compile "Unsupported gpu architecture" stop replaced) | done - the machinery was already in base int-14b (u4 + the Pascal work: `nvcc_range` `saguaro.py:2181`, `find_nvcc` `:2188`, `pick_nvcc` `:2211`, `cuda_arch_refusal` `:2248`, check_pc's problems list `:2636-2650` before any configure/compile - disclosed at `REPORT-p11-toolchain-check.md:14-26`); this run pins it on tests (`tools/test_toolchain_check.py:59-75,194-208`) |
| 2 | Which nvcc/hipcc versions are installed, scanned from all CUDA roots, not only PATH | done - `CUDA_HOME` added beside `CUDA_PATH` and PATH in both platform branches (`saguaro.py:2198-2204`, commit `11ce5fcf12`; pinned `tools/test_toolchain_check.py:129-142`); the hipcc version said on check_hip_pc's ok line, both platform paths (`saguaro.py:1860,1879,1895`, same commit); the root scan itself (PATH, CUDA_PATH, `/usr/local/cuda*`, `/opt/cuda*`, `/usr/bin/nvcc`, Windows Program Files) was in base (`saguaro.py:2205-2210`) |
| 3 | Either pick the right toolkit or stop before any build with one clear line: what is wanted and the install hint per OS | done - base's check_pc problems list with `want` and `toolkit_hint` (`saguaro.py:2637-2650`, `:2219-2231`), failing before any compile (`:2752-2756`); pinned end to end on a Pascal box with only CUDA 13 (`tools/test_toolchain_check.py:194-208`) |
| 4 | A mixed box (P40 + newer) needs both toolchains - say so, before the build | done - `mixed_toolchain_note` (`saguaro.py:2234-2246`) + check_pc's warn (`saguaro.py:2652-2656`), commit `11ce5fcf12`; the wording names both classes, the 12.x need and D-014, and matches PLAT-6's "one 12.x build" (O1); pinned (`tools/test_toolchain_check.py:86-96,177-208`) |
| 5 | Tests with fake card lists and fake toolkit roots (no GPU) | done - `tools/test_toolchain_check.py`, 11 tests, commit `223255d35a`; re-run in this review: 11 OK, CPU-only |
| 6 | A CHANGELOG bullet for the next 1.4 beta | done - `CHANGELOG.md:22-31`, a new "Saguaro 1.4 beta (unreleased)" section, commit `0ee0eaaf9b`; ASCII-only; no test names CHANGELOG sections (`tools/test_changed.py` and `tools/test_docs_new_engines.py` use the file only as content, unaffected - the added section removes nothing they assert) |
| 7 | `REPORT-p11-toolchain-check.md` recording the work | done - commit `c7fcab9910`; the plan's word "untracked" deviated from per the job brief's "until its report is committed", disclosed at `REPORT-p11-toolchain-check.md:108-110` (O2 above) |
| 8 | D-014's remaining clauses (two prebuilt packages, both in CI, the card tests) | not this plan's scope - the plan is P11 item 3 only; the prebuilts are P11 item 6 and the card tests the harness's, flagged for later at `REPORT-p11-toolchain-check.md:111-113` and owed to the manager at O4 |

No item is unmet, and nothing was left by the coder as a design call the plan required it to decide.

Rules checked: PLAT-6 (`ref/SPEC-saguaro.md:247` - two CUDA toolchains, the oldest card decides, the setup
checks the toolkit against the detected cards before building and says which to install - the rule this change
implements); VER-6 (the review-lint contract this file is written under). `plans/arch-next/SPEC-saguaro.md` is
not in this worktree (no `plans/` directory); the in-tree SPEC is `ref/SPEC-saguaro.md`.

---

Review process: read-only apart from this file; relative paths only (the one permitted absolute path:
`/opt/llm/saguaro/.venv/bin/python`); no `cd`, no `git stash`, no `pkill -f`/`pgrep -f`; no sub-agents; no
questions asked (unattended); the plan's test module run once, CPU-only; nothing GPU touched; the tree clean
apart from this file before and after.
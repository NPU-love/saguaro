# REPORT-p1-deletions-b - P1 item 1, batch B: setup_mac.py + duplicate dev utilities + legacy env fallbacks

Plan: PLAN-p1-deletions-b.md (ref/PLAN-migration.md P1 item 1; the A9 3.1 deletion list, batch B of S x4).
Base: 03991d8aa7 (int-1310e review, pass 2). Branch: saguaro/q1-p1-deletions-b. No GPU, no engine, no
nvidia-smi load (the scratch/bin stub, exit 1, was the only nvidia-smi in the run; CUDA_VISIBLE_DEVICES
empty, TMPDIR=scratch on every test run).

Like batch A (REPORT-p1-deletions-a.md), the deletions this batch names were already carried by earlier
work whose commits are ancestors of HEAD - verified with `git merge-base --is-ancestor` - so the batch's
work was the residue: the evidence the plan asks for, the one gate the residue had broken, and the runs.

## 1. Item 1 - setup_mac.py: already deleted (af0bf398bc); the replacement path for each thing it did

**engines/qfn/metal/setup_mac.py is gone.** Deleted by af0bf398bc "Metal: delete engines/qfn/metal/setup_mac.py"
(12-05, ancestor of HEAD): "Strata's Mac setup: saguaro.py never calls it (set_up_qfn_metal is the Mac path) and
its start (:332) launched the deleted --engine strata server." The same commit repointed the comments that named
it (.github/workflows/macos.yml, engines/qfn/metal/tools/metal_repack.py's LOCK_SUFFIX note, saguaro.py's
METAL_CPP_SHA256 comment). Evidence: scratch/evidence/item1-setup-mac.txt - zero tracked files matching
setup_mac, zero references in the tree outside the two plan papers (grep rc=1), the deletion commit verified an
ancestor. The only other setup_mac.py in history (engines/hy4/metal/setup_mac.py, 7bc1bbb3ee) was on a branch
that never reached this line; engines/hy4 is not in this tree.

What it did, and where each thing lives now (the plan asks for the replacement path of each):

| the old file (af0bf398bc^:engines/qfn/metal/setup_mac.py, 583 lines) | the stock setup's path today |
|---|---|
| 1. the Mac checks (Apple Silicon, chip, unified memory, macOS version, Command Line Tools, free disk) via strata_control.mac_fit | saguaro.py's check_pc / first_run_backend (:1704, picked at :15289 with no --backend) and set_up_qfn_metal's memory decisions (:12765: mem_gb, qfn_metal_budget, qfn_metal_streams); mac_fit was Strata's terminal package - its measured figures live on in saguaro.py:12681's comment |
| 2. the model recommendation by memory | set_up_qfn_metal's quant menu with the "(recommended)" line and the streaming/budget decision (:12765+) |
| 3. the Python packages into .venv (cmake, ninja from pip) | saguaro.py's setup step 3 (its docstring :51; setup.py's helpers, imported as S at :95) |
| 4. the Metal engine build: metal-cpp download + SHA-256 check + unpack, llama.cpp's ggml at the pinned commit, build_engine | saguaro.py's metal_cpp_step (:3752) with METAL_CPP_URL / METAL_CPP_SHA256 (:3748-3749, the same pin the old file carried) and build_step on QFN_TARGET; .github/workflows/macos.yml's qfn-metal job mirrors the same steps (its comments were repointed by af0bf398bc) |
| 4b. the old-build-cache cleanup (OLD_BUILD_CACHE / fresh_build, the pre-1.2.5 STRATA_* option names) | saguaro.py's fresh_qfn_build (:3267, QFN_OLD_CACHE) + engines/qfn/cmake/saguaro_old_names.cmake's one-line FATAL refusal (no aliases - see section 3) |
| 5. the model download (setup.py's downloader, resumable, the pinned revision) | qfn_files_step (pinned, sha256-checked; --gguf-dir for yours) - saguaro.py's step 5 inside set_up_qfn_metal |
| 6. the model preparation: the native pack, the MTP draft layer, the experts' file | set_up_qfn_metal's step 6: engines/qfn/metal/tools/metal_repack.py turns the many-shard GGUF into the one file the GPU maps (--verify); its docstring records "No pictures and no MTP draft layer on the Mac yet" for Flash-Next - Qwen4's Mac path (docs/SETUP.md's Mac row) carries pictures via vision-qfn in build-vision-qfn (saguaro.py:6859, :10887) and MTP drafting |
| 7. the config + run-script writers and the server start | saguaro.py's write_config + write_run_script (:5691) + start (:7056) handing serve/server.py (:6984); the old start()'s "--engine strata server" is gone with the alias machinery - the server picks the driver from the config itself (serve/server.py's engine_kind; 3e0ef5fd6c) |
| build_vision (strata-vision, build-vision) | the Mac's vision is vision-qfn in build-vision-qfn (saguaro.py:6859's migrate_qwen4_mac_vision, :10887's vision build on ggml's Metal backend) |
| the repack locks (REPACK_LOCK / PREPARE_LOCK / repack_running / engine_pids) | metal_repack.py's LOCK_SUFFIX ".repack.lock" (the engine and the setup look; af0bf398bc repointed its comment) |

Nothing to delete, nothing to commit for item 1 (batch A's open question 3 asked this batch to confirm or
close it: confirmed and closed).

## 2. Item 2 - duplicate dev utilities: the duplicates are already deleted (26454d1f32); every remaining pair is live

**The A9 item's duplicates were carried by 26454d1f32** "CMake: drop the outer project's Strata dev utilities"
(12-05, ancestor of HEAD): strata-gguf, strata-dequant, strata-plan, strata-load, strata-concurrent and
strata-overlap - "Phase-1 CLIs, built in both projects (engines/qfn has its own) and run by nothing" - their six
mains (src/artifact/{gguf_reader,dequant}.cpp, src/core/{concurrent,load,overlap}_main.cpp,
src/plan/plan_main.cpp) and the expert_arena_load test went with them (783 deletions; strata-device stays, the
cuda/hip_device_selftest ctest runs it). engines/qfn's own same-named targets are the engine's and stay
(engines/qfn/CMakeLists.txt:425-429, :630, :653+). Verified: no tracked files at the outer paths, the six mains
gone from disk, zero references in the build/setup surface (CMakeLists.txt, cmake/, setup.py, saguaro.py,
.github/, tools/build.py - scratch/evidence/item4-import-evidence.txt sections 1 and 4).

The remaining same-name / near-name script pairs (an all-pairs scan of the 602 tracked .py/.sh/.bat files:
scratch/dupscan.txt's same-basename groups, scratch/dupscan2.txt's rare-line Jaccard > 0.5; full list with
evidence in scratch/evidence/item2-pairs.txt) - **every pair is live on both sides or a record; there is nothing
left to delete**:

1. engines/qfn/tools/gguf_writer.py ~ tools/gguf_writer.py (Jaccard 0.96; the whole diff is 4 lines - which
   reader module it imports). Both live: the engines-side copy is what engines/qfn/tools/iq_fixture.py imports
   (the engine's CMake iq_parity_fixtures step, engines/qfn/CMakeLists.txt:1367); the tools-side copy is what
   tools/test_maya_own_quants.py, tools/test_ling_fit.py, tools/canonical_xcheck.py and the other tools tests
   import.
2. engines/qfn/tools/qfn_gguf_reader.py ~ tools/gguf_reader.py (Jaccard 0.90). The engines-side rename is
   deliberate (e0d4240e6e "gguf-reader clash fixed ... git mv, history kept": a full tools run cached the QFN
   module as gguf_reader and saguaro.incomplete lost header_end). Live: tools/qwen4/detok.py,
   tools/qwen4/engram_check.py, tools/qfn/quant_census.py, tools/qwen4/test_qwen4_tools.py and saguaro.py's
   QFN_PACK_TOOLS (saguaro.py:800) import the QFN reader by its new name.
3. engines/qfn/tools/strata_tokenizer.py ~ tools/strata_tokenizer.py (DIVERGED: 635 changed lines of 576/605 -
   no longer copies). Live: saguaro.py's QFN_PACK_TOOLS (:800, hashed at :10830/:11972/:14934) and
   engines/qfn/tools/iq_pack.py. docs/design/arch14/legacy-names.md §7.9's "the two copies should converge" is
   the 1.4 module-rename sweep's job, not a deletion.
4. engines/qfn/tools/_paths.py ~ tools/_paths.py (DIVERGED: 28 lines). Live: engines/qfn/tools/iq_pack.py:114.
5. engines/qfn/tools/iq_pack.py ~ tools/iq_pack.py (DIVERGED: 827 lines - the two engines' pack formats). Both
   live: the engines-side copy is what saguaro.py's qfn_pack_step runs (:10840, for the Qwen3.8-Flash-Next /
   Qwen4 Mac+PC packs); the tools-side copy is what saguaro.py:5337 runs for the GLM pack and
   tools/test_maya_own_quants.py:184 exercises.
6. bench/card-1310/{run_batch,table,arms,ports}.py ~ bench/card-138/ counterparts (run_batch Jaccard 0.84,
   table 0.69) - the per-release card-batch harnesses (the 1.3.10 and 1.3.8 batches, each keyed to its own box);
   records of finished runs, not copies of tools/ scripts.
7. the per-engine tool dirs (tools/ds4/st.py ~ tools/mm3/st.py and the compare/pack/ref/ref_gguf/exl3_torch/
   slot_keep_test/kl/mtp_gguf/pack_gguf/calibrate pairs) - per-engine variants that diverge; each engine's own
   dev tools.

The 40 C++ target names shared by the two CMake projects (iq_parity, s2_gemv_parity, gguf_reader_test ...) are
two projects testing their OWN kernel trees (src/kernels/iq_parity.cpp is 4,102 B, engines/qfn's is 6,507 B,
different content) - not duplicates.

One historical mention left, listed not edited: docs/DIVERGENCE.md:795 "strata-plan stay for the same reason" -
written 11-25 (a620395387) about the T8a/T8b removal's state at the time; the outer strata-plan CLI went with
26454d1f32 (12-05). A deletion batch does not rewrite the divergence record; a stricter sweep is a one-line edit
if the manager wants it (batch A's open-question 2 pattern).

Nothing to delete, nothing to commit for item 2.

## 3. Item 3 - legacy env fallbacks: none are left to remove; the gate's one false positive excused (commit 67e58852df)

**The finding (re-verified at HEAD, not taken on the inventory's word): the tree has no run-time reader of a
MAYA_* or STRATA_* environment variable left.** docs/design/arch14/legacy-names.md §4 (the 12-07 survey) found
the same; this batch re-ran the scan (scratch/evidence/item3-enum.txt): zero getenv/environ reads of either
prefix in the shipped C++ (src/, include/, engines/qfn/src, engines/qfn/include, engines/qfn/metal/src) or the
shipped Python (serve/, saguaro.py, setup.py), and none in tools/ outside tests. The alias machinery is gone
(abd7bbfa6b dropped the mm3/ik2+glm fallbacks and env_alias.hpp; 3e0ef5fd6c dropped the rest - include/
maya/platform/env_alias.hpp and tools/maya_names.py do not exist, include/maya/platform/saguaro_env.hpp:1-2
reads SAGUARO_<name> "and only that (no bare DS4_* / HY4_* fallback)", src/mm3/mm3_env.hpp reads the prefixed
name only). The only getenv-shaped hits in the tree are the rename tools' own test fixtures (five fake names in
tools/test_rename_upstream.py - kept; they are the fixtures the gate's own test names).

**Each remaining old-prefix mapping in the code, listed (the plan's "list each"), with its keep-reason:**

- Migration paths - kept; they are the replacement path for old configs, not fallbacks (the engines never read
  the old names; these rewrite a config so the new names are the ones read):
  - saguaro.py:14758 migrate_env_names - a config's MAYA_X/STRATA_X env keys fold to SAGUARO_X at start (called
    at :6855; MAYA_ wins a suffix clash, as the old alias code said). 3e0ef5fd6c: "the old-name config notice
    became migrate_env_names()".
  - tools/migrate_env_names.py - the standalone renamer (JSON in/out, values unchanged, a .bak kept) the
    server's start line points at.
  - tools/saguaro/migrate_configs.py - the same for configs and llama-swap command lines; legacy-names.md §4:
    "keep rename_env.py --check and migrate_configs.py as the gates that keep it that way".
  - serve/server.py:3624 legacy_env_names / :3638 legacy_env_names_note - the ONE loud start line for a config
    whose env carries bare DS4_*/HY4_* keys; its docstring excludes MAYA_*/STRATA_* on purpose ("nor are the old
    MAYA_* / STRATA_* names (tools/saguaro/migrate_configs.py's)"). Pinned by serve/test_legacy_env_warn (13 OK
    this run).
- Build-option shims - kept; CMake options are not environment settings (3e0ef5fd6c: "CMake options and -D
  flags ... are not settings and stayed"), and the inventory defers the family to 1.4:
  - cmake/maya_old_names.cmake (included at CMakeLists.txt:22 and tools/vision/CMakeLists.txt:11): the top
    project's older STRATA_X build-option spelling still sets MAYA_X with one deprecation line. It maps to
    MAYA_* (the top project's options keep that prefix), not to SAGUARO_*; legacy-names.md §6c: "retires with
    §8" (1.4's build restructure).
  - engines/qfn/cmake/saguaro_old_names.cmake: the opposite - a refusal, not an alias: a -DSTRATA_X or a cache
    holding one FATALs with the SAGUARO_ replacement named (be8aeed535, "no aliases, one clear refusal (Ken: no
    legacy names)"); saguaro.py's fresh_qfn_build (:3267) drops a stale cache folder so the next start
    re-configures. This is the gate that keeps engines/qfn's options one-name.
- On-disk tuning-table magics - kept; file-format compatibility, not env (legacy-names.md §7.4: "dual-read
  (the tuning tables on disk carry it)"): src/prefill/hipblaslt_tuning.hpp:47 (the GLM loader, MAYA_..._V1),
  engines/qfn/src/prefill/hipblaslt_tuning.hpp (the QFN loader, both spellings - d69389cfad),
  engines/qfn/src/prefill/rocblas_tuning.hpp:52, engines/qfn/src/prefill/gemm_autotune.hpp:79,
  engines/qfn/strata_control/hipblaslt_tuning.py:39-42 (HEADER + LEGACY_HEADER, the package side accepts both),
  tools/hip/tune_hipblaslt.cpp:426 (the writer).
- Dev-tool build flags - kept; "build flags, not environment" (legacy-names.md §4): tools/maya_bench.py:1402
  cmake_options carries a build's settings to another checkout and writes the -DSTRATA_ spelling beside every
  -DMAYA_/-DSAGUARO_ one for a pre-rename checkout's cache.
- Test fixtures - kept: tools/test_rename_upstream.py's five fake getenv names (the gate's own test module) and
  the tuning-magic fixtures (tools/test_maya_hip.py, the C++ dual-read test below).
- Stale comments - listed, not edited (GLM kernel headers are the engine workstream's; P1 is no-behaviour-change
  and a deletion batch does not reword engine headers): include/maya/kernels/glmd_batch.hpp:52-53,76,90,103,164
  (MAYA_GLMD_KEY_BLOCK / _Q_SUB / _GATHER_RATIO / MAYA_GLM_UPLOAD_MIN_ROWS / MAYA_GLMD_IDX_WMMA),
  glmd_f16_guard.hpp:31,67 (MAYA_GLM_F16_GUARD), glmd_fast.hpp:177 (MAYA_GLMD_TOPK_HIST), lane_xor.hpp:7
  (MAYA_XOR_BPERMUTE - the compile definition's old spelling), glm_batch.hpp:116 (MAYA_GLM_PREFILL_ATTN, the
  setting reads SAGUARO_GLM_PREFILL_ATTN at src/core/glm_prefill.cu:213), src/kernels/cuda/glmd_batch.cu:1914.
  None of the GLMD_KEY_BLOCK/_Q_SUB/_GATHER_RATIO/UPLOAD_MIN_ROWS/IDX_WMMA/F16_GUARD/TOPK_HIST names is read
  under any prefix (serve/env_switches.py has no such entry - the scan above) - the comments name settings that
  are gone; glmd_f16_guard.hpp:67-77 additionally declares f16_guard_mode/f16_guard_active/f16_guard_rows with
  no definition or caller anywhere in the tree. Noted for the engine workstream.

**Shipped configs:** configs/ holds three configs (Hy4-Flash-Maya-S-IQ2_S, Inkling-2-Mini UD-Q4_K_XL, its 1card
twin) and **none carries a MAYA_*/STRATA_* env key** (scratch/evidence/item3-enum.txt section D: grep rc=1) -
their env blocks are SAGUARO_* plus CUDA_DEVICE_ORDER, which is neither kind. So nothing had to be kept for a
shipped config's sake; the migration paths above serve user configs in the wild.

**The one code change (commit 67e58852df): the settings rename gate's false positive excused.** At the base,
`tools/saguaro/rename_env.py --check` FAILED - "1 renameable use: STRATA_HIPBLASLT_TUNING_V2 in
engines/qfn/tests/prefill/tuning_header_arch_family_test.cpp" - which fails the tree's own pin
(tools/test_rename_upstream.py's test_env_check_does_not_see_the_test_module_fixture asserts CHECK OK; the
module was red at the base on this and the two internal-family tests below). The use is not a setting:
d69389cfad (port-route-win step 2, 12-14) added the magic dimension to the QFN loader's dual-read test - the
file's subject IS the two spellings (the tools/hip tables and the tuner carry the Maya-era
MAYA_HIPBLASLT_TUNING_V1, the engine's own STRATA_HIPBLASLT_TUNING_V1, an unknown magic is refused) - and the
fixture's quoted string in an initializer list reads as a "key" to the settings decision pass (string_is_name),
proving the suffix a setting. The fix is the house mechanism for texts that quote old names on purpose (the
exception list - the M126 / L5 / INT-136C entries in the same table): the file's HIPBLASLT_TUNING_V<digit>
tokens joined EXC_TEXT (tools/saguaro/rename_rules.py, +11 lines). After: `rename_env --check` is **CHECK OK**
(0 renameable uses; the name reports as "exception list"), the pinned test passes, and no shipped code or test
changed. Evidence: scratch/evidence/item3-rename-env-check{,-after}.txt, item3-test-rename-upstream.log.

**The gate's two remaining reds - pre-existing at the base, out of this batch's scope, listed for the manager:**
`rename_upstream.py --check` and `rename_internal_maya.py --check` both fail on the internal family's 8 residue
files (strata::/maya:: references the 12-14/12-15 work introduced): bench/card-138/ports.py,
docs/ARCH-NV-GATING.md, docs/MMVQ_IL_TABLE.md, docs/SETTINGS.md, docs/SM61-FP16-AUDIT.md,
include/maya/spec/suffix_drafter.hpp, src/ds4/ds4_arch_defaults.cpp, tools/qwen4/engram_check.py. The mentions
are references to QFN's REAL strata:: symbols and on-disk keys from outside its tree (strata::geo::select,
strata.ple.format/.scale, the strata_conv wire key, STRATA_DP4A/strata_dp4a's macros and header paths) - the
INT-136C exception entries' pattern (q8_1_finite.hpp, host_ram.hpp, host_mem.py, the pcie card test are excused
the same way), but each file needs the per-file call (exception entry vs reword) the 1.4 internal-rename pass
makes, and two of the eight are shipped C++ - not a deletion batch's edit. tools/test_rename_upstream stands at
35/37 with exactly these two red (baseline evidence: scratch/evidence/item3-rename-{upstream,internal}-check*.txt,
taken before the fix).

## 4. Item 4 - the grep evidence and the CPU tests

**Nothing shipped imports what was deleted** (scratch/evidence/item4-import-evidence.txt, run at 67e58852df):
zero tracked files at the deleted outer paths (the six mains, env_alias.hpp, maya_names.py, src/plan/); zero
setup_mac references outside the two plan papers; zero alias-machinery references (env_alias / maya_names /
alias_env / read_as) outside the rename tools' own folder; zero references to the six dropped CLI targets in
the build/setup surface; the six mains gone from disk. (The engines/qfn same-named files are the engine's own
copies, kept by design - section 2.)

**The CPU tests touching setup, one at a time** - the plan names "CPU tests touching setup pass"; the tree's
setup-test modules are the 22 tools/test_setup_*.py (batch A's reading of the same clause, followed here). All
22 run one at a time, CPU-only, /opt/llm/saguaro/.venv/bin/python -m unittest, CUDA_VISIBLE_DEVICES empty,
TMPDIR=scratch, PATH with the scratch/bin/nvidia-smi stub (exit 1) so no GPU is touched. Logs:
scratch/evidence/test_test_setup_*.log, summary in test_setup_summary.txt.

| Module | Result | Module | Result |
|---|---|---|---|
| test_setup_all_gpus | 4 OK | test_setup_ik2 | 76 OK |
| test_setup_amd | 38 OK | test_setup_intel | 14 OK |
| test_setup_buildlog | 6 OK | test_setup_ling | 38: **37 OK, 1 FAIL (pre-existing, below)** |
| test_setup_clangcl | 29 OK | test_setup_memlock | 9 OK |
| test_setup_dash | 45 OK | test_setup_mm3 | 37 OK |
| test_setup_data_folder | 14 OK | test_setup_qfn | 219 OK (1 skipped) |
| test_setup_download | 5 OK | test_setup_quant_choices | 8 OK |
| test_setup_ds4 | 128 OK | test_setup_qwen4 | 110 OK |
| test_setup_engine_env | 16 OK | test_setup_server_settings | 11 OK |
| test_setup_find_models | 19 OK | test_setup_tui | 25 OK |
| test_setup_hy4 | 37 OK | test_setup_vswhere | 10 OK |

898 tests: 896 pass, 1 skip, 1 fail. Every per-module count matches batch A's table exactly (test_setup_ds4's
128 matches int-1310e's too).

**The one failure is pre-existing and unrelated to this batch** - batch A's open question 1, still open:
tools/test_setup_ling.py's Steps.test_model_step_checks_the_sha256 (:310, "SystemExit not raised") - sha256_checked
(saguaro.py) remembers a matched file by (size, mtime_ns), and this host's filesystem gives two consecutive
rewrites of the same path an identical st_mtime_ns, so the re-read is skipped. This batch's only commit touched
tools/saguaro/rename_rules.py; `git diff 03991d8aa7 HEAD -- tools/test_setup_ling.py saguaro.py` is empty - the
module and saguaro.py are byte-identical to the base, and the failure reproduces identically (the fix - key the
memory on size + content hash, or have the test force a distinct mtime - touches shipped setup code or the
test, outside a deletion batch and outside P1's no-behaviour-change). The manager's call.

**The item-3 layer's pinned module** (run as this batch's verification - it pins the legacy-env machinery
section 3 keeps): serve.test_legacy_env_warn - **13 OK** (the count the int-1310 series recorded).

**The rename layer's module** (the one this batch's commit touched): tools.test_rename_upstream - **35 of 37**;
the two failures are the pre-existing internal-family reds listed in section 3 (the module's env-check pin, the
one this batch's commit repairs, passes). The two worktree gates were also run directly: rename_env --check
**CHECK OK** (was CHECK FAILED at the base), rename_upstream --check and rename_internal_maya --check still fail
on the same 8 files (baseline taken before the fix: scratch/evidence/item3-rename-internal-check-baseline.txt).

## 5. Rules checked

- Unattended: no question asked, no permission sought; every plan step carried to the report.
- No GPU: no CUDA/HIP binary built or run, no engine started, no nvidia-smi load - the scratch/bin/nvidia-smi
  stub (exit 1) was the only nvidia-smi in the run; CUDA_VISIBLE_DEVICES empty and TMPDIR=scratch on every test
  run. No GPU tests are owed by this batch (one rule-table file changed; nothing in the shipped build, serve/ or
  tests differs in a way a card could see).
- Stayed inside the worktree: every path relative (the one sanctioned absolute path is the venv python,
  /opt/llm/saguaro/.venv/bin/python); no /tmp, /opt/llm (beyond the venv python) or other /data/llm folder read,
  listed or written; temp files, logs and evidence under scratch/ only (git-ignored).
- Work alone: no sub-agents (no Task/Explore/General); every step done in one session.
- Only the plan-named test modules run, one at a time: the 22 tools/test_setup_* modules (the plan's "CPU tests
  touching setup"), serve.test_legacy_env_warn (the item-3 layer's pin) and tools.test_rename_upstream (the
  module the batch's one commit touches).
- serve/qfn_engine.py not edited (not touched at all); the extract tool does not exist (batch A), so the
  "change engines/qfn/serve/server.py and re-extract" rule has nothing to act on.
- Commit after each step with named paths (never git add -A): step 1 - no change, no commit; step 2 - no change,
  no commit; step 3 - 67e58852df (tools/saguaro/rename_rules.py); step 4 - evidence + tests, no file change;
  this report - committed past the shared exclude (the house way). No git stash, no pkill -f / pgrep -f, no cd.
- No Co-Authored-By / Claude-Session / Assisted-by lines; PLAN-p1-deletions-b.md stays untracked (the shared
  exclude names it, the house pattern).

## 6. GPU list owed to the manager

None. The batch changed one rename-tool rule table (a dev tool's exception list); nothing in the shipped build,
setup, serve/ or tests differs in a way a card could see.

## 7. Open questions (for the manager)

1. **tools.test_setup_ling.Steps.test_model_step_checks_the_sha256 still fails on this host** - batch A's open
   question 1, unchanged (root cause in section 4; the files byte-identical to the base). The manager's call.
2. **The internal family's 8 residue files keep rename_upstream --check and rename_internal_maya --check red**
   (section 3's list; two reds in tools.test_rename_upstream with them). They are the 1.4 internal-rename
   pass's job (each file needs the exception-entry-vs-reword call; two are shipped C++). Left as found.
3. **The stale GLM kernel comments** (section 3's list: settings named under the old prefix that no code reads
   under any name, plus glmd_f16_guard.hpp's three declared-but-undefined functions) - noted for the engine
   workstream; not a deletion batch's edit.
4. **docs/DIVERGENCE.md:795's "strata-plan stay"** - a past-tense record made stale by 26454d1f32; left as
   found (a deletion batch does not rewrite the divergence record); a one-line edit if the review wants it.
5. Scope note: P1 item 1's other batches (ref/, the ggml duplicate) are not this job; the ggml duplicate is
   visible in the tree (engines/qfn/third_party/ggml's LICENSE / VERSION.txt / ggml-common.h are byte-identical
   to third_party/ggml's) and left to its batch.
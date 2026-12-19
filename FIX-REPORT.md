# FIX-REPORT-settings-1311-env-to-toml - the REVIEW-RESULT's findings, fixed

Branch saguaro/q1-settings-1311-env-to-toml (worktree /data/llm/saguaro-q1-settings-1311-env-to-toml), on top of
c23ec7748a (the branch REPORT). Input: REVIEW-RESULT.md (VERDICT: FIX-FIRST - F1 blocker, F2 major, N1-N4 nits).
One commit per finding; CPU only throughout - no GPU, no engine run, no nvidia-smi. Everything below ran inside
the worktree; scratch/fix/ holds this round's logs and the probe.

## Finding -> what changed (or why not)

| Finding | What I did |
|---|---|
| **F1** (blocker) - generate.cpp:9547's stray `}` closes `if (o.expert_cache < 0)` one block early; the TU does not compile | **Fixed - one-line deletion**, engines/qfn/src/program/generate.cpp, commit 46a413e25c. Verified CPU only, two ways: (1) `g++ -std=c++20 -fsyntax-only` over generate.cpp (`-I src/gpu/fake/compat -I src/gpu/fake -I src -I include -I engines/qfn/include -I engines/qfn/metal/include` + every `runtime/*/include`, `-DSTRATA_VERSION='"1.3.11"'`; the fake/compat stub carries the `CUDART_VERSION 12060` define the review's method used) - **rc 0, zero output** after the deletion; (2) the negative check - the brace put back in place reproduces the review's errors (`'slots' was not declared in this scope` at :9561, `'free_b'` at :9565), then reverted, so the deletion is the whole fix. The review's own finding that no named test module compiles C++ stands: this file's check is a manual g++ run, and it is now green |
| **F2** (major) - saguaro.py's `keep_no_peer` writes the settings block's `no_peer = false` back as `true` | **Fixed**, saguaro.py:11916 - the settings-block branch now carries the value as found (`bool(settings["no_peer"])`), the form the plan's "the carry-over keeps the form found" asks for. The old top-level branch is untouched: guarded by truthiness, and the review says it is right (a top-level `false` equals the entry's default, so writing nothing is behaviour-identical). Commit 4d23ff443b. The review's table re-probed after the fix (scratch/fix/probe_no_peer.py): reads and writes now agree on all five shapes - `{"settings": {"no_peer": false}}` writes `{"settings": {"no_peer": false}}`. The review's "no test covers it": **two regression tests added** to tools/test_setup_qfn.py's PeerTier (the settings-block true and false forms; the false one asserts the peer tier runs, `--peer-device` present, no layer split) - the named affected module, run: tools.test_setup_qfn 225 OK (skipped=1), and the sibling writer's module tools.test_setup_qwen4 119 OK, one at a time; py_compile saguaro.py OK |
| **N1** - kernel_settings.hpp:62 no trailing newline | **Fixed** - the newline added, engines/qfn/include/strata/core/kernel_settings.hpp, commit e5b3d95e04. Content untouched; the header's consumers re-checked: engines/qfn/tests/core/settings_file_test.cpp rebuilt (`g++ -std=c++17 -Wall -Wextra -I include -I ../../src`) and run rc 0, zero warnings |
| **N2** - the engine's `no_peer` branch parses and drops the value | **Not changed - by design.** The review itself says this is right for CFG-1 (the engine never fires the peer tier; a wrong shape is refused) and disclosed in the branch REPORT §3. Nothing to fix; left as the disclosure says |
| **N3** - `spec_pipe_gate` carries no `min` while its siblings do | **Fixed with the doc row, not a `min`** - config/settings.toml's `spec_pipe_gate` doc line now says why: the old `SAGUARO_SPEC_PIPE_GATE` env parse had no floor and the engine's parse matches it (settings_file.hpp:269 refuses negatives only for `spec_pipe_adapt` / `spec_pipe_gate_lo`, the documented floors), so a schema `min = 0` would make the validator stricter than the engine and change behaviour for a hand-edited negative gate. docs/SETTINGS.md's generated section regenerated with tools/gen_settings_doc.py (99 keys, 67 top level; `--check` rc 0). Commit c25a7e7120 |
| **N4** - `SAGUARO_SPEC_PIPE` left `ENGINE_CHECKED` | **Not changed - correct as it stands.** The review itself rules it correct (the list's contract is "a setting the engine really reads"; the C++ no longer reads it; the doc row keeps `test_engine_checked_list_is_documented` passing). Recorded here so the next reader does not call it a coverage loss |

## Test sweep for this round (CPU only, one suite at a time)

| Suite / check | Result |
|---|---|
| engines/qfn/src/program/generate.cpp (`g++ -std=c++20 -fsyntax-only`, the fake/compat stub method) | **rc 0, zero output** (F1; was the review's FAIL) |
| same, negative check (the stray `}` put back, in place, then reverted) | rc 1 with the review's errors - reproduces F1 |
| scratch/fix/probe_no_peer.py (the review's five old-config shapes through no_peer_of / keep_no_peer) | reads and writes agree on all five (F2) |
| tools.test_setup_qfn | 225 OK (skipped=1) - incl. the two new PeerTier tests |
| tools.test_setup_qwen4 | 119 OK |
| engines/qfn/tests/core/settings_file_test.cpp (g++ -std=c++17 -Wall -Wextra, build + run) | build rc 0 zero warnings, run rc 0 |
| tools.test_settings_schema | 45 OK |
| tools.test_gen_settings_doc | OK (writes its scratch copy; `--check` rc 0 after) |
| tools.test_settings_doc | 5 OK |
| serve.test_settings_load | 14 OK |
| tools.test_cfg7_completeness | 15 OK |
| tools/check_env_ban.py | rc 0 (3121 reads, 2267 pairs) |
| py_compile saguaro.py, tools/test_setup_qfn.py | OK |

The review's own sweep table (all the other named suites) needed no re-run: none of this round's edits touch
their inputs - the only files changed here are generate.cpp, saguaro.py, tools/test_setup_qfn.py,
kernel_settings.hpp, config/settings.toml and docs/SETTINGS.md's generated line.

## For the manager (GPU / card box) - none of this ran here

Carried from REVIEW-RESULT.md's list, unchanged by these fixes except as noted:

1. The full engine build (cmake, the real toolchain) - F1's fix makes generate.cpp's `-fsyntax-only` green here
   (the review's owed item is done on CPU), but the real build is still owed, and no named test module compiles
   C++, so keep the `-fsyntax-only` step in the build checklist.
2. `tools/card_tests/spec_pipe_exact.py` on 2x P40 - its arms are settings-block overrides now.
3. The P40 family's card checks on the Pascal box: `hc_p40` / `qkv_packed` auto/on/off (the expert-cache
   give-back lines and the forced log line), `router_p40` 0/8/16, `p40_shgate`, `attn_p40`, `scores_p40`,
   `topk_p40`, `p40_expert` false-arms against their bitwise baselines.
4. The five CUDA TUs' `nvcc -arch=sm_75` compiles (native_router, fused_gr, qsa_decode_attn, qsa_select,
   iq_kernels) - no nvcc on this box, so not re-checkable here; F1's edit touched none of them.
5. After F2: a setup re-run over a config whose `settings.no_peer` is `false`, checking the written config
   keeps `false` - the unit tests and the direct probe cover the helpers here; the end-to-end setup re-run is
   the manager's.

## Commits (this round, on top of c23ec7748a)

| Commit | Finding | Paths |
|---|---|---|
| 46a413e25c | F1 | engines/qfn/src/program/generate.cpp |
| 4d23ff443b | F2 | saguaro.py, tools/test_setup_qfn.py |
| e5b3d95e04 | N1 | engines/qfn/include/strata/core/kernel_settings.hpp |
| c25a7e7120 | N3 | config/settings.toml, docs/SETTINGS.md |

N2 and N4: no change, for the reasons above. Plain commit messages, named paths per commit, no `git add -A`,
no attribution lines, no push. This file is tracked despite the repo's FIX-REPORT.md info/exclude - the house
rule for branch REPORTs (947a000a72's REPORT-*.md rule).
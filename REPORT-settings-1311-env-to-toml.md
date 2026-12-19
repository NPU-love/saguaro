# REPORT-settings-1311-env-to-toml - 1.3.11's 21 env reads + no_peer become settings.toml entries

Branch saguaro/q1-settings-1311-env-to-toml (worktree /data/llm/saguaro-q1-settings-1311-env-to-toml), base
saguaro/q1-int-14f (e4bfb933b6). Brief: PLAN-settings-1311-env-to-toml.md (Ken 12-18), following
ref/REPORT-int-14e.md's 9c2b50af81 follow-up: the 21 (file, name) pairs 1.3.11 added to
config/env_reads_allow.txt, plus 1.3.11's `no_peer` config read (cfg7's X(DESC) pin), belong in
config/settings.toml under the 1.4 env ban (ref/SPEC-saguaro.md, CFG-2) - not in env. CPU only; no card
ran, no engine run.

Commits, one per step (named paths, no `git add -A`, no attribution lines, no push):

| Step | Commit | What |
|---|---|---|
| 1 | 43f5552d09 | `no_peer` -> `[settings.no_peer]`; saguaro.py's four sites; the engine recognises the key; cfg7's pin X(DESC) -> K("no_peer") |
| 2 | 80783135ef | the spec-pipe family's nine reads -> `spec_pipe` + its eight tuning keys; the new kernel_settings.hpp store; the card tool's arms are settings overrides |
| 3 | e2b092b535 | the P40 family's ten reads (nine names) -> `hc_p40` / `qkv_packed` (auto/on/off) + seven bool/int keys; the kernel headers read the store |
| 4 | 3f38947820 | 1.3.11's two test-file pairs reshaped out of the lint's shapes (fixture assertions, not config reads - 2de085eb9d's pattern) |
| 5 | (this) | the REPORT; the full verification sweep re-run |

## 1. The 22 (old name -> setting, default, reader)

Defaults are today's behaviour with the env var unset (the measured defaults; "on where the card is
Pascal" is the readers' own arch guards, untouched - only the read changed).

| # | 1.3.11's read | settings.toml entry | default | reader |
|---|---|---|---|---|
| 1 | top-level config key `no_peer` (cfg7's X(DESC) pin) | `[settings.no_peer]`, bool, `replaces = ["no_peer"]` | false - the peer tier may fire | saguaro.py's four sites via `no_peer_of` / `keep_no_peer` (the settings block's key, or the old top-level key per the entry's replaces; the carry-over keeps the form found); the engine recognises the key (settings_file.hpp) so a config naming it never stops the engine |
| 2 | `SAGUARO_SPEC_PIPE` (generate.cpp) | `spec_pipe`, bool, DRAFT-1 | false - off | generate.cpp's batch pump, from the published store |
| 3 | `SAGUARO_SPEC_PIPE_ROWS` (generate.cpp) | `spec_pipe_rows`, int 2..8, DRAFT-1 | 4 | generate.cpp (the engine's clamp kept) |
| 4 | `SAGUARO_SPEC_PIPE_CHAIN` (generate.cpp) | `spec_pipe_chain`, int 1..7, DRAFT-1 | 7 | generate.cpp (clamp kept) |
| 5 | `SAGUARO_SPEC_PIPE_GATE` (generate.cpp) | `spec_pipe_gate`, float, DRAFT-1 | 0.69 | generate.cpp |
| 6 | `SAGUARO_SPEC_PIPE_COPY` (generate.cpp) | `spec_pipe_copy`, int >= 0, DRAFT-1 | 6 (0: never) | generate.cpp |
| 7 | `SAGUARO_SPEC_PIPE_COPY_ROWS` (generate.cpp) | `spec_pipe_copy_rows`, int 2..8, DRAFT-1 | 8 | generate.cpp (clamp kept) |
| 8 | `SAGUARO_SPEC_PIPE_ADAPT` (generate.cpp) | `spec_pipe_adapt`, float >= 0, DRAFT-1 | 0.0 - off | generate.cpp |
| 9 | `SAGUARO_SPEC_PIPE_ROWS_LO` (generate.cpp) | `spec_pipe_rows_lo`, int 2..8, DRAFT-1 | 2 | generate.cpp (clamp kept) |
| 10 | `SAGUARO_SPEC_PIPE_GATE_LO` (generate.cpp) | `spec_pipe_gate_lo`, float >= 0, DRAFT-1 | 0.2 | generate.cpp |
| 11 | `SAGUARO_HC_P40` (native_dense.cpp) | `hc_p40`, string auto/on/off, PLAT-1 | "auto" - the measured default, given back when the expert cache would shrink | native_dense.cpp's load site (the `hc_p40:` log line names the setting; "on" forces, the log says so) |
| 12 | `SAGUARO_HC_P40` (fused_gr.cu) | (the same key) | (the same) | `hc_p40_pack`'s off-check ("off" -> the GGUF-layout read) |
| 13 | `SAGUARO_QKV_PACKED` (native_dense.cpp) | `qkv_packed`, string auto/on/off, PLAT-1 | "auto" - same expert-cache gate as hc_p40 | native_dense.cpp's load site (the `qkv_packed:` log line) |
| 14 | `SAGUARO_P40_SHGATE` (verify.cpp) | `p40_shgate`, bool, PLAT-1 | true - the gate row runs with the router entry | verify.cpp |
| 15 | `SAGUARO_ATTN_P40` (attn_p40.cuh) | `attn_p40`, bool, PLAT-1 | true - on where the card is Pascal | attn_p40.cuh's on-check (included by qsa_decode_attn.cu) |
| 16 | `SAGUARO_P40_EXPERT` (expert_p40.cuh) | `p40_expert`, bool, PLAT-1 | true - where the sm_61 and shape guards allow | expert_p40.cuh's on-check (included by iq_kernels.cu) |
| 17 | `SAGUARO_ROUTER_P40` (native_router.cu) | `router_p40`, int 0..16, PLAT-1 | 16 - sixteen warps, 16 blocks (8: eight warps, 33 blocks; 0: the path off) | native_router.cu |
| 18 | `SAGUARO_ROUTER_P40_DRY` (native_router.cu) | `router_p40_dry`, bool, PLAT-1 | true | native_router.cu |
| 19 | `SAGUARO_SCORES_P40` (scores_p40.cuh) | `scores_p40`, bool, PLAT-1 | true - on where the card is Pascal | scores_p40.cuh's on-check (included by qsa_select.cu) |
| 20 | `SAGUARO_TOPK_P40` (topk_p40.cuh) | `topk_p40`, bool, PLAT-1 | true - on where the card is Pascal | topk_p40.cuh's on-check (included by qsa_select.cu) |
| 21 | `tools/qwen4/test_restore_check.py` + `SAGUARO_NO_LARGEPAGES` | no setting - reshaped (section 4) | - | the fixture's two recorded-launch assertions read the `NO_LARGEPAGES` constant; the name stays env at pinned.cu's pre-ban PA9 read (allowlisted there, not one of the 21's) |
| 22 | `tools/test_dense_f32_thresholds.py` + `SAGUARO_DENSE_F32` | no setting - reshaped (section 4) | - | the source-shape pin assembles its needle from tokens; the name stays env at gemm.cu's pre-ban route hook (allowlisted there, and the test exists to keep it wired) |

## 2. How the engine reads its settings now

- New engine header `engines/qfn/include/strata/core/kernel_settings.hpp`: `KernelSwitches` (the 18
  engine-read switches - the nine spec-pipe ones + the nine P40 names), the store
  `strata::core::kernel_switches()` and `publish_kernel_switches()`. JSON-free on purpose: the kernel
  headers (`.cuh`) include it inside their namespaces' includers, so it carries no settings_file.hpp
  dependency.
- `settings_file.hpp`: `Settings::switches` carries the family; `kSettingsKeys` grew the 19 keys
  (no_peer + the 18), in the file's order; each key's branch parses with the schema's own type and
  range (the clamps' bounds for the rows/copy rows, 0..16 and the auto/on/off choices for the P40 pair,
  bools for the on/off switches, floats for the gates/adapt). A wrong type/range/choice is a refusal
  (22 new refusals in settings_file_test).
- `generate.cpp` publishes `o.settings.switches` right after the `--settings-file` block, before model
  load and inference; the batch pump reads the spec-pipe family from `o.settings.switches` with the
  engine's clamps kept. The startup and summary lines name the setting now (`spec_pipe: ACTIVE` /
  `not taken` / `windows started ahead`), as do native_dense's two load lines (`hc_p40:` /
  `qkv_packed:` with the size) and generate's two expert-cache give-back lines.
- The four `.cuh` readers are included inside namespaces, so their three including `.cu` files
  (qsa_decode_attn.cu, qsa_select.cu, iq_kernels.cu) take kernel_settings.hpp at global scope and the
  headers reference `::strata::core::kernel_switches()` fully qualified. native_dense.cpp, verify.cpp,
  fused_gr.cu and native_router.cu take the header directly.
- The 18 engine-read keys ride `tools/test_cfg7_completeness.py`'s MECHANISM_SEEDS and
  `tools/test_settings_schema.py`'s SEED_KEYS (oom_priority's precedent: an engine's read rides with
  the seeds), so "nothing in settings.toml is unread" keeps holding. No `replaces` for them: env vars
  are not flags or config keys; the doc rows name the old env name.

## 3. no_peer (the 1.3.11 setup's peer-tier answer)

`[settings.no_peer]`: bool, default false - two mismatched NVIDIA cards may run the engine's
`--peer-device` pair when the fit allows (tools/qfn_fit.py's peer_pair / peer_holds); true keeps the
layout the layer split's, byte for byte. `replaces = ["no_peer"]`: the old top-level config key keeps
working through the settings layer's own replaces path (no new compatibility path invented), and
saguaro.py's carry-overs keep the form found. The engine recognises the key (a bool-shaped parse
branch; the value is left to its consumer - the engine never fires the peer tier itself), so a config
naming it never stops the engine (CFG-1). cfg7's pin table moved X(DESC) -> K("no_peer"): the stopgap
is gone. Rule PLAT-3.

## 4. The two test-file pairs (rows 21-22) - reshaped, not converted

1.3.11 added these two (file, name) pairs when its ram item (restore_check's
`SAGUARO_NO_LARGEPAGES=1` child env) and its source-shape pin (gemm.cu's DENSE_F32 read) landed.
Neither is a config read: they are fixture assertions - one pins the tool's recorded launch env, the
other pins that the engine source still reads the name. The lint sees the read *shape* in the test
text, which is what the allowlist pair carried. Reshaped out of the shapes by the house pattern
(2de085eb9d: the tokens apart, the runtime text the same):

- `tools/qwen4/test_restore_check.py`: the two assertions read the module constant
  `NO_LARGEPAGES = "SAGUARO_" + "NO_LARGEPAGES"` (assembled at the import; the comment says why).
- `tools/test_dense_f32_thresholds.py`: the pin assembles its needle
  `'std::getenv("' + "SAGUARO_DENSE_F32" + '")'` from tokens.

The names stay env on purpose: `SAGUARO_NO_LARGEPAGES` is pinned.cu's pre-ban PA9 large-pages switch
and `SAGUARO_DENSE_F32` gemm.cu's pre-ban route hook (the test exists to keep it wired) - both were
allowlisted at their engine sites long before 1.3.11, and converting them is outside this plan's 22.
After the reshape the two files contribute no reads and the pairs left the allowlist
(`check_env_ban.py --write`: 2267 pairs from 3121 sites, rc 0).

## 5. Regenerated artefacts and ledgers

- `config/settings.toml`: +20 sections (`no_peer` + the 18 engine keys; 99 `[settings.*]` sections,
  67 of them top level), each with type/range/choices, default, `env = false`, rule (PLAT-3 for
  no_peer, DRAFT-1 for the spec-pipe family, PLAT-1 for the P40 family) and the doc line naming the
  old env name.
- `docs/SETTINGS.md`: the generated section regenerated (`tools/gen_settings_doc.py --check` rc 0);
  the ten hand-written rows (SAGUARO_SPEC_PIPE + the nine P40 names) say gone and point at the
  settings, the env name kept present so `tools/test_settings_doc.py`'s coverage check still passes.
- `config/env_reads_allow.txt`: -21 pairs (19 engine reads converted, 2 test-file reads reshaped),
  regenerated with the lint's own `--write` (2267 pairs from 3121 sites; `check_env_ban.py` rc 0).
  The 21's engine reads are gone from `engines/qfn/src` (verified: no `getenv("SAGUARO_*")` remains
  for the 18 names).
- `serve/env_switches.py`: -9 names (the spec-pipe family + the P40 names), regenerated
  (`tools/gen_env_switch_table.py --check` rc 0, 1896 switches).
- `tools/test_repeatable_switches.py`: the nine SPEC_PIPE reviews and nine P40 NEUTRAL entries left
  with the reads. `tools/test_settings_doc.py`: SAGUARO_SPEC_PIPE left ENGINE_CHECKED (the C++ no
  longer reads it). `tools/test_spec_pipe_rollback.py` + `tools/card_tests/spec_pipe_exact.py`: the
  card tool's arms are settings-block overrides now (`arm_overrides`: spec_pipe false / true +
  spec_pipe_adapt 0.8; `--env` stays the passthrough for the env knobs that are still env), its two
  regexes match the new log lines, and its pins follow.

## 6. Tests (CPU only, one suite at a time; the final sweep re-ran everything after step 4)

| Suite / check | Result |
|---|---|
| engines/qfn/tests/core/settings_file_test.cpp (g++ -std=c++17 -Wall -Wextra) | build rc 0, zero warnings; run rc 0 (the known set incl. the 19 new keys, a valid block reading every switch, 22 wrong-type/range/choice refusals) |
| native_dense.cpp, verify.cpp (g++ -std=c++20 -fsyntax-only) | rc 0, zero output |
| the five edited CUDA TUs (native_router, fused_gr, qsa_decode_attn, qsa_select, iq_kernels; nvcc 13.1 -std=c++20 -c -arch=sm_75) | rc 0 each (the pre-existing warnings only) - a syntax check, not an engine build, not a run |
| tools.test_settings_schema | 45 OK |
| serve.test_settings_load | 14 OK |
| tools.test_cfg7_completeness | 15 OK |
| tools.test_gen_settings_doc | 17 OK (99 keys, 67 top level; --check rc 0) |
| tools.test_check_env_ban | 11 OK (the tree check among them) |
| tools.test_repeatable_switches | 5 OK |
| tools.test_settings_doc | 5 OK |
| serve.test_legacy_env_warn | 13 OK |
| tools.test_spec_pipe_rollback | 19 OK |
| tools.test_dense_f32_thresholds | 7 OK |
| tools.qwen4.test_restore_check | 14 OK |
| tools/check_env_ban.py, tools/gen_settings_doc.py --check, tools/gen_env_switch_table.py --check | rc 0 each |

## 7. Disclosures and open questions

- **The old env names are dead.** The engine no longer reads the 21 (18 unique names): a user who
  had `SAGUARO_HC_P40=1` etc. set in their shell now gets nothing from it - the settings layer's
  legacy-env warning path covers config keys whose SAGUARO_\<key\> form the engines read
  (serve/server.py's ENGINE_ENV_SWITCHES migration), not shell env vars, and the plan forbade
  inventing a new compatibility path. `no_peer` is the one name that keeps working, through the
  entry's `replaces` (the schema's own mechanism).
- **The P40 pair's choice validation is new strictness.** The env accepted any non-"0" value as
  "forced"; the setting's choices are exactly auto/on/off and a wrong choice is a refusal
  (settings_file.hpp's parse + the schema test). A user who had e.g. `SAGUARO_HC_P40=yes` now has to
  say `hc_p40 = "on"`. This is the settings layer's validation doing its job; called out because it
  is a behaviour change at the edges.
- **The spec-pipe tuning keys keep the engine's clamps** (rows 2..8, chain 1..7, copy_rows 2..8):
  the schema's ranges mirror them and the clamps stay as the engine's own defence, so a hand-edited
  out-of-range value behaves as before rather than being refused at load.
- **Not built or run here:** the full engine (cmake build) and the engine itself - the plan is CPU
  only, no cards. The verification above is the settings_file_test build+run, two host TUs'
  syntax checks and five CUDA TUs' nvcc syntax checks (sm_75). The P40 readers' arch guards and the
  spec-pipe's behaviour on real cards are unchanged in code, but only a card box can show them.
- **The four `.cuh` readers** are verified through their includers' compiles; a future TU that
  includes them must take kernel_settings.hpp at global scope first (the headers' comment says so).

## 8. Owed to the manager (card box, GPU)

1. The full engine build on the card box (cmake, the real toolchain) - the edited TUs' nvcc syntax
   checks are not a build.
2. `tools/card_tests/spec_pipe_exact.py` on 2x P40 (its arms are settings-block overrides now): the
   spec-pipe family's on/off and the rollback verdicts.
3. The P40 family's card checks on the Pascal box: `hc_p40` / `qkv_packed` auto/on/off (the
   expert-cache gate's give-back lines, the forced log line), `router_p40` 0/8/16, `p40_shgate`,
   `attn_p40`, `scores_p40`, `topk_p40`, `p40_expert` false-arms against their bitwise baselines
   (the doc rows' claims), and the `spec_pipe` startup line's wording on a real run.
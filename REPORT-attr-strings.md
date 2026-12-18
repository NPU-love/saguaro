# REPORT-attr-strings - job A3, NOW part (written by the manager from the Opus agent's hand-back, 12-18)

Commit 0c5542f03a on saguaro/q1-attr-strings (base int-p3d 16db01c3af). Not touched: serve/, docs/, LICENSE*, LICENSES/,
NOTICE.md, CONTRIBUTING.md, CHANGELOG.md, A1's .github files (FUNDING.yml, badges.yml, hf_badges.py are A1's set).

## 1. Q2: peasantsmith downloads and replacements (HF API metadata only, checked 2026-12-18)
Replaced with byte-identical files (same size + sha256; local name unchanged, nothing re-downloads):
- DS4 EXL3 2.9/3.5 bpw Engram tables model-00047/48-of-00048.safetensors -> deepseek-ai/DeepSeek-V4.1-Flash-1017 @08c8657f02
- Inkling-2-Mini mmproj-Inkling-2-Mini-BF16.gguf -> unsloth/Inkling-2-Mini-GGUF @8078d14928 (Hub name mmproj-BF16.gguf, new hub_names key)
- Inkling-2-Mini dspark-Inkling-2-Mini-Q8_0.gguf -> unsloth/Inkling-2-Mini-GGUF @8078d14928 (Hub name ...Q8_0_Old.gguf;
  unsloth now ships a NEWER drafter under the old name, 503889952 bytes - moving to it needs a card test, not done)
- Inkling-2-Mini mtp.safetensors -> thinkingmachines/Inkling-2-Mini @5703cc202c (per-file sources)
Code: ik2_vision_model passes hub_names; ik2_drafter_model takes repo/revision from sources and Hub name from hub_names.

Kept unchanged (for Ken):
- No non-peasantsmith file at all: GLM Maya-M-Derisked; ERNIE-5.5-Flash Maya-XS/S/M (no files listed yet); Ling-3.2-air
  Maya-S/M/L + vision mmproj; CYBER-FROST-3.8-PS Q5_K_M; GLM-5.3-Flash vocab file.
- Different (unverified) files only: GLM-5.3-Flash Maya-S-v2/S24/XS/M/L (GGUF default, only Metal choice; unsloth UD
  IQ1_S 93 GB .. Q4_K_XL 200 GB, ggml-org Q2_K_S/Q2_K/Q4_K; engine reads unsloth GLM GGUFs) - THE MAIN Q2 DECISION;
  GLM vision mmproj (different sha); DS4 Maya-S/XS (dropping them moves the DS4 default to the 508 GB gguf-q8; ISTA
  GSQ-RCO IQ1_M/IQ2_XXS/IQ2_XS and ggml-org Q2_K not in setup yet); DS4 dspark drafters (unsloth dspark Q8_0 GGUF exists);
  DS4 Q6_K Engram pair (unsloth engram-Q6_K.gguf_file 192 bytes smaller - likely same tables, other header; needs pack
  support + check); MiniMax-M3.1 Maya-XS/S + indexers.bin (unsloth UD-IQ1_M 129 GB+, no indexers file); Hy4-Flash Maya
  sizes, n-gram shard, mmproj, MTP (AngelSlim Q4_K_M already offered); Inkling-2-Small quants/vision/MTP (unsloth larger,
  mmproj differs by 768 bytes, MTP only as BF16 safetensors).
Users' own Maya files still read (--gguf-dir, --model-dir, --import-model, was/legacy_names); quant ids unchanged.

## 2. Program text (git grep -c, int-p3d -> now)
Project Maya 33->12, peasantsmith's 7->3, Maya's 102->57, start Maya 3->0, false "Saguaro's" quant claims 40->22,
maya-setup 12->0, peasantsmith/ repo ids 27->23 (the kept offers). Left items are comments/docstrings (A4) and quant-id
possessives. Changes: GLM quant about-lines neutral + size; DS4/MM3/Hy4/Ling/ERNIE rows and help say "a GGUF quant";
engine-changed failures say "Saguaro's ... engine" / "start Saguaro again"; D:\Maya-models -> D:\models; setup log
maya-setup.log -> saguaro-setup.log (TUI + release_gate; old file left alone); User-Agent maya-setup -> saguaro-setup
(tools/ds4/vision_pack.py); saguaro-ds4 usage/--version (nothing parses it), saguaro-mm3 usage, saguaro-ling
--bench-lane, hy4 comments, Windows stall dump saguaro-stall-<pid>.dmp, fake GPU name. Script
tools/saguaro/rename_attr_strings.py (101 whole-line rules, idempotent, --check exits 1 while a rule is left) - A8's lint
must allowlist it.

## 3. Owed
- serve/ (after int-14e): User-Agent "maya" serve/mcp.py:266 + server.py:3310 -> saguaro/<version>; /health default
  or "maya" server.py:4651 (check web app + docs/RESPONSES.md); maya-chat-*.md (chats.js:697), maya-code.* (md.js:237);
  serve/models.py:1025; src/ling/ling_main.cu:1159 with serve/test_new_engines_ui.py:544.
- src/metal/main.cpp:25 "usage: maya-metal" = the real binary name until A9.
- To A2/A2b: maya-setup.log in docs/TESTING.md:55, docs/RELEASE-CHECKS.md:57, .github/ISSUE_TEMPLATE/test-report.md:26
  (+ tools/test_docs_testing.py:39,52).
- To A4: ~45 comment/docstring lines in saguaro.py. To A6: tools/maya_quant/quantize.py --imatrix-dataset default text.
- Conflict risk: saguaro.py (~10 branches), tools/release_gate.py.

## 4. Tests (CPU only)
Updated: test_setup_ik2 (+ mtp from thinkingmachines), test_setup_ds4, test_maya_metal, test_maya_refresh_targets,
test_release_gate, test_setup_tui. Single modules before/after OK (setup_ds4 128, setup_ik2 76, maya_models 62,
maya_quants 26, release_gate 153, setup_tui 25, setup_hy4 37, setup_mm3, setup_qfn 219/1 skip, maya_metal,
maya_refresh_targets, docs_testing 4). Full tools 3188: 6 fail + 2 errors, all pre-existing or known flaky (glm_oracle,
shards, api_doc, rename_upstream x2, repo_tidy, setup_ling + setup_hy4 mtime flake, pass alone). Full serve 2138 OK.
No ctest (string literals/comments only).

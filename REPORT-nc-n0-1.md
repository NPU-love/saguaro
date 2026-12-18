# REPORT nc-n0-1 - NemoChonk N0.1 reference + fixtures (written by the manager from the Opus agent's hand-back, 12-18)

Commit 396c16040b (base int-p3d 16db01c3af). Sources: llama.cpp 3ea58b12 (MIT) built CPU-only in scratch/, params.json,
our gguf_reader. No Maya NemoChonk/qwen4moe paths read. No GPU, nothing under /opt/llm.

Built: tools/nemochonk/{geometry,names,gguf,tiny,ref,goldens,ncg}.py + llama_ref.cpp + test_fixtures.py (16 tests);
models/nemochonk/ref/fixture.hpp (header-only C++ API, no ggml) + models/nemochonk/CMakeLists.txt (target
nemochonk_ref; ctest nemochonk_fixtures FIXTURES_SETUP + nemochonk_ref_test, label nemochonk); tests/fixtures/nemochonk/
(manifest.json + tiny-f32/tiny-mx llama goldens); root CMakeLists add_subdirectory + .gitignore.
Tiny model: dim 128, vocab 256, 8 blocks (GDP+dense, GDP, DSA+MoE, GDP+MoE, GDP, DSA+MoE, GDP+dense, MTP DSA+MoE),
seed 20261218, 40-token prompt chosen for the widest top-k margin (4.6e-3); layouts mx (ggml-org: MXFP4 experts, BF16
dense) and f32; name maps blk and orig (same bytes).

Results ref.py vs llama.cpp 3ea58b12 (rel = max|d|/max|llama|): f32 worst 6.6e-7 (bar 1e-5), all top-k/MoE sets equal;
mx worst 6.3e-3 (bar 1e-2) = llama.cpp's own batch-shape floor (ubatch 1 vs one ubatch 4.1e-3). llama.cpp bitwise
repeatable. nano() from params.json reproduces the plan's numbers (trunk 95.19 B, experts 90.19 B, MTP 3.30 B; 40 blocks
+ MTP; 32 GDP / 8 DSA / 28 MoE / 4 dense). Release-name map vs gguf-py: 981/1075 checked, 0 mismatches (94 = fused
conv1d/experts + mtp_* table, mirrored but uncheckable).

API (for N0.2-N0.10): link nemochonk_ref, #include "nemochonk/ref/fixture.hpp", FIXTURES_REQUIRED nemochonk_fixtures;
Golden g(fixture("tiny-f32.ncg")), Model m(fixture("tiny-mx.blk.gguf")), g.at("llama.logits") / "ref.<seam>-<il>",
m.f32()/raw()/type()/u()/f(), diff().rel(), round_bf16/round_q8_0/decode helpers. Records: llama.* seams (logits,
logits_ub1 = decode golden, logits_ub7, h_nextn, attn_norm, l_out, indexer_score/top_k, kqv_out, ffn_moe_topk/weights,
new_state, mtp.*) and ref.* per-block GDP/DSA/MoE intermediates incl. idx_margin. Python: tools/ on sys.path, from
nemochonk import ref, tiny, names, geometry, gguf, ncg; ref.Model(path) sub-ops take explicit state.
Bars: f32 layout for exact paths; mx layout ~4e-3 floor for quantised; index sets exact on tiny, near-ties on real
weights judged by idx_margin.

Tests: test_fixtures 16 OK (system python + venv); full tools 3204: 4F + 2E, within the base's known set; cmake + ninja
210/210, 0 warnings; ctest 101/101 (CUDA_VISIBLE_DEVICES=); check_env_ban OK.

Not run: real-weight slice goldens - no NemoChonk GGUF on the box. Commands (CPU, <= 16 threads): goldens.py build;
put the ggml-org MXFP4+BF16 GGUF (59.90 GB) on NVMe; goldens.py slice --blocks 7 --mtp (~11 GB); goldens.py run
--tokens 512 --ref and --tokens 3072 --ref (RAM 15-20 GB, minutes / 10-20 min). Open: community release-named GGUF
header (arch prefix, folded vs raw stream logits, fused conv1d/experts) unverified - read one header (~25 MB range read)
before N0.2 relies on the orig map; ref.py decodes F32/F16/BF16/MXFP4/Q8_0 only (no IQ2_M/IQ3_S); tiny GGUFs generated
at test time; models/nemochonk/ref/ needs git add -f in the shared clone (info/exclude has ref/).

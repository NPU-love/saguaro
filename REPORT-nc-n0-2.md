# REPORT nc-n0-2 - NemoChonk N0.2: GGUF loader + describe() + --describe JSON (12-18)

Commit 869c169ed (base 9229089d2 = the N0.1 merge; the tree is N0.1's reviewed tree, ultimately int-p3d 16db01c3af).
Sources: our own maya/artifact/gguf_reader.hpp and tools/nemochonk/{names,geometry}.py from N0.1; the tensor-name
facts are llama.cpp 3ea58b12's conversion/nemochonk.py (MIT) and the release's own safetensors names. No Maya
NemoChonk/qwen4moe path read, cloned or ported (D-043). CPU-only, no GPU, no card time (the N0 rule). Published
quantizations are supported as offered; nothing is requantized.

## What was built

**models/nemochonk/loader/gguf_loader.hpp** (973 lines, header-only, CPU-only, no runtime dependency - the N0 rule;
the GGUF read is maya_artifact's header-only reader, exactly as N0.1's ref/fixture.hpp is reached through
nemochonk_ref's include path):

- `block_geometry_ext`: adds the family's MXFP4 (ggml type 39 - one E8M0 scale + 16 bytes of 4-bit values, 32 values
  a block, ggml's block_mxfp4) to the maya reader's block_geometry table, which does not carry it.
- `Quant` / `quant_for`: MXFP4, BF16, Q8_0, IQ3_S and IQ2_S size from the tree's ggml block table; **IQ2_M is the
  plan's 2.75-bit sizing estimate** (bytes_per_weight 0.34375, the tree's own figure at
  include/maya/kernels/glmd_batch.hpp:95) - the maya reader has no IQ2_M ggml type, so a real 2-bit file's tensors
  are read at whatever type it actually carries (e.g. IQ2_S). Whole blocks only; 0 when the element count does not
  divide into blocks.
- `Geometry` / `Block` + `geometry_from_meta`: the mirror of tools/nemochonk/geometry.py. The block list is rebuilt
  from the three per-block arrays the GGUF carries (attention.head_count_kv -> GDP vs DSA, feed_forward_length ->
  dense, expert_feed_forward_length -> MoE); no pattern string is stored. Throws with the key that is missing,
  truncated or wrong (the per-block arrays must have block_count entries; the MTP block must be DSA + MoE).
- `validate_geometry`: the geometry the N0 kernels are written for - num_householder == 3 and
  squared_relu_tanh_clamp_scale == 16 (the kernels are for 3 and 16), head_dim / indexer key_length multiples of 32
  (the int8 K/V rule), positive latent / expert_hidden, usable GDP shape.
- `read_params_json`: the two constants the GGUF does not carry (the N0.1 review's N2, scoped to N0.2) - a flat
  scan for squared_relu_tanh_clamp_scale and num_householder from the release's own params.json.
- **The two name maps** (mirror of tools/nemochonk/names.py; the facts are llama.cpp's converter at 3ea58b12 and the
  release's safetensors names): `orig_table` (the blk.* kinds -> the release's per-sublayer names), `orig_mtp`
  (nextn.* -> mtp_*), `orig_global` (token_embd/output/output_norm/hc_head_read), `specs` (every tensor's shape and
  F32 rule), `orig_name` / `blk_from_orig` (both directions). load() detects the map from the tensor directory:
  every tensor is blk.* (or a blk-only global) or a release name (or an orig-only global); "output.weight" is valid
  in both and sets neither flag; a mixed file is refused.
- `ModelSpec` / `describe()` / `to_json`: ARCH 3's struct and the plan's section 7 numbers - params (trunk / routed /
  MTP), the expert layout (groups, per-group, topk, latent, hidden, bytes per expert and total), the state sizes
  (K/V, indexer keys, the fixed GDP state, the MTP windows), the decode traffic a token, and the dense bytes split
  trunk / MTP / head / embedding. types (blk name -> type name) gives a real file's per-tensor quantizations; a null
  types is the uniform estimate the plan's section 3/6 tables use.
- `Loaded` / `load()`: reads the GGUF, refuses a split shard (split.count > 1: N0.2 reads a single shard), rebuilds
  the geometry, maps every tensor to its blk name, checks each tensor against the spec (shape, ggml type), records
  the per-tensor types, and detects the quantizations - the expert type from the first expert tensor, the dense type
  by a byte-weighted vote over the non-expert tensors. A metadata-only file (no tensors) needs --expert and --dense.
- **The sidecar expert index** (ARCH 11's GgufSource precedent, IK2/Ling): `build_expert_index` emits one record per
  (block, expert) with the up and down slice offsets + byte counts (the slices are contiguous per expert in the GGUF,
  stride = the expert quant's bytes for one latent x hidden matrix); `expert_index_to_text` / `from_text` round-trip
  a plain-text index; `expert_index_verify` recomputes from the file, compares every record and bounds every slice.

**models/nemochonk/loader/describe_main.cpp** (98 lines): the `nemochonk_describe` CLI - `--describe` prints the
ModelSpec as JSON, a bare file prints a one-line summary, `--params` overlays the two constants, `--expert` /
`--dense` give (or check) the quantizations, `--build-expert-index OUT` / `--expert-index IN` build / verify the
sidecar. This is the family's one executable; the N1 family binary lands later (ARCH 3's "--describe" contract).

**models/nemochonk/tests/loader_test.cpp** (335 lines) and **tools/nemochonk/test_loader.py** (205 lines): the tests
below. **models/nemochonk/CMakeLists.txt**: the nemochonk_describe target (linked to nemochonk_ref, so it reaches the
loader header and maya_artifact the way ref/fixture.hpp does) plus the two ctest tests, both inside the family's
existing if(MAYA_BUILD_TESTS) / if(MAYA_PYTHON3) block with N0.1's configure-time WARNING else-branch.

## Tests run with results

Run one at a time, CPU only, CUDA_VISIBLE_DEVICES= + TMPDIR=scratch/tmp, logs under scratch/.

- **Full ctest 110/110** (the base's tests + the family's four: nemochonk_fixtures, nemochonk_ref_test,
  nemochonk_loader_test, nemochonk_loader_py), after a full build and the 11 EXCLUDE_FROM_ALL targets by name.
- **nemochonk_loader_test: 1616 checks, 0 failures.** The tiny fixtures (N0.1's tiny-mx.blk.gguf / tiny-mx.orig.gguf)
  through both name maps - 193 tensors each, the same bytes tensor for tensor, the release name inverting back to the
  blk name; the nano geometry from metadata at the plan's section 3/6 numbers (the binding test); the refusals (wrong
  architecture, unknown quant, a tampered expert index, householder 4 / scale 8 / head_dim 48, a metadata-only index).
- **test_loader.py: 12 OK** - the CLI end to end: the tiny fixtures through both name maps (orig describes
  identically to blk), the nano geometry at the section 3/6 numbers for every published layout, the params.json
  overlay (good / bad / missing), the refusals, and the expert index build + verify + a tampered reject.
- **test_fixtures.py (N0.1 regression): 17 OK, 2 skipped** - the two skipped are the ones that need the llama.cpp
  3ea58b12 checkout in scratch/, which is not on this box.
- Build: the loader TU force-rebuilt (touch gguf_loader.hpp), **0 warnings**.

The numbers the tests pin, against the plan's section 3 (and section 6's layout split):

| Quantity | Plan | Test asserts |
|---|---|---|
| Trunk / routed / MTP params | 95.19 / 90.19 / 3.30 B | 95192439439 / 90194313216 / 3300300288 |
| One expert (MXFP4) | 3.342 MB | 3342336 B |
| K/V a cell | 9 x 528 = 4752 | 4752 |
| Indexer keys a cell | 9 x 132 = 1188 | 1188 |
| int8 state at 1M | 6.23 GB (5.80 GiB) | 6228541440 B |
| GDP state | 31.7 MB | 31653888 B |
| Decode MXFP4+BF16 | 9.32 GB | 9321493790 |
| Decode mix (MXFP4+Q8_0) | 5.39 GB | 5390725176 |
| Decode IQ3_S+Q8_0 | 5.22 GB | 5211811896 |
| Decode IQ2_M+Q8_0 | 5.05 GB | 5060423736 |
| Layout MXFP4+BF16 | experts 44.63 + MTP 1.59 + dense 6.31 + head 1.50 + emb 1.50 + MTP dense 0.15 | 55.6758 GiB total (44.625 experts) |

## What the card checks later must prove

N0.2 is CPU-only (the N0 rule: no card time in this job); the card checks arrive with the kernel jobs (N0.3-N0.10)
and the N1 gates. What they must prove about what N0.2 hands them:

- **The expert index offsets.** The card's gather kernels (N0.7 MoE, N0.8 CPU lane) read each expert at the byte
  offsets build_expert_index records. The card check must show a slice read at the indexed offset decodes to the same
  values as the same expert read from the whole tensor - i.e. the contiguity and the stride (the expert quant's bytes
  for one latent x hidden matrix) hold on a real publication, not just the tiny fixture.
- **The MXFP4 block geometry.** 32 values a block, 17 bytes (16 code + 1 E8M0). The card's dequant (DS4 mx_dot dp4a,
  the WMMA / iu8 paths) must match the loader's byte accounting; the card check must show the kernel's MXFP4 decode
  equals what the loader sized.
- **The detected layout.** load() picks the expert type from the expert tensors and the dense type by a byte vote. The
  card check must show the layout the kernels actually load is the one load() detected - in particular the MANAGER
  NOTE's correction below (ggml-org's "MXFP4" file is Q8_0-dense, and the vote must land on Q8_0, not BF16).
- **The two validated constants.** num_householder == 3 and squared_relu_tanh_clamp_scale == 16. The GDP step (N0.3)
  and the MoE squared-ReLU-clamp epilogue (N0.7) must use exactly these; the card check must show the kernel honours
  them (the loader refuses any other value at load).
- **The int8 K/V rule.** head_dim and indexer key_length are multiples of 32, and kv_per_layer counts
  2*n_kv*head_dim + 2*n_kv*(head_dim/32) (K + V + their per-32 scales). The DSA K/V and indexer key store (N0.5)
  must lay the scales out so the card check reproduces the loader's per-cell bytes.

## Notes and limitations

- **IQ2_M is a sizing estimate, not a file-readable type.** The maya reader carries IQ3_S (21) and IQ2_S (22) but no
  IQ2_M ggml type, so quant_for("IQ2_M") returns the plan's 2.75-bit estimate (the tree's glmd_batch.hpp:95 figure).
  describe() with --expert IQ2_M produces the section 3/6 sizing rows (tested); reading a real 2-bit file's tensors
  happens at the type the file actually carries. No IQ2_M file is on the box, so the file-read path for the 2-bit
  class is unexercised here (it is exercised for IQ2_S through the same code path the real types use).
- **MANAGER NOTE honoured.** The plan's MANAGER NOTE (12-18) says ggml-org's "MXFP4" file is MXFP4 experts + Q8_0
  dense (some F16, F32 norms), not BF16 dense, and that Q8_0 dense is the primary real-weight path (BF16 dense comes
  from unsloth UD-Q8_K_XL). The loader detects the dense type from the file's tensors, so it lands on Q8_0 for that
  shape; test_mxfp4_q8 covers MXFP4+Q8_0 (decode 5.39 GB, layout 51.24 GiB). The tiny fixture is the older
  MXFP4+BF16 shape and is kept as the both-name-maps byte-identity case.
- **Plan section 6's heading vs its own components.** Section 6 heads "MXFP4+BF16 = 55.84 GiB" but its listed
  components (44.63 + 1.59 + 6.31 + 1.50 + 1.50 + 0.15) sum to 55.68 GiB. The tests pin the component sum
  (55.6758 GiB, experts 44.625), which is what the geometry actually produces; the 55.84 heading looks like an
  arithmetic slip in the plan and is flagged for Ken rather than chased here.
- **Single shard only.** A split GGUF (split.count > 1) is refused at load; N0.2 reads one shard.
- **No real-weight GGUF was loaded.** The loader is tested on the tiny fixtures (both name maps, byte-identical) and
  the nano geometry from metadata; a real publication's two-name-map read is exercised by the tiny fixture's orig map
  and the tensor-for-tensor byte comparison, not by a 59.90 GB file (none is on the box; the real-weight path is
  N1.7 / the goldens).
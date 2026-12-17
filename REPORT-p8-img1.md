# REPORT-p8-img1 - P8 item 2: IMG1, one picture ABI + one preprocessor base

Plan: PLAN-p8-img1.md (base int-14b; ref/PLAN-migration.md P8 item 2; ref/ARCH-saguaro.md 9; D-012, D-026, D-031).
CPU only, unattended. Branch saguaro/q1-p8-img1.

## What changed, by step

1. **IMG1 defined** - `serve/img1.py` (new). The one picture blob the server hands a vision tower, and what the
   tower gives back:
   - Blob (little-endian): int32 magic `IMG1`, int32 count, then per picture in prompt order: int64 `start`
     (the position of its first image token in the prompt's ids; -1 when the tower does not place embeddings
     itself), int32 width, int32 height, then `height x width x 3` uint8 RGB888, row-major, top row first.
     This is the union of today's DSI1 and MMI1 GENI records under one magic - the per-picture record is
     byte-compatible with both (pinned by test).
   - Pixel format: opaque RGB888. The server owns the Pillow decode + re-encode step (decided 12-14,
     auth-first-class): whatever a request carries (data: URL, http(s) URL, local file, any format Pillow reads)
     becomes RGB888 here - EXIF orientation applied, transparent areas flattened onto white - so a tower never
     sees a JPEG, a GIF or a phone's EXIF tag.
   - Size limits: 1 .. 4096 pictures a blob (today's MMI1 readers' own ceiling, src/mm3, src/ling), sides
     1 .. 8192, at most 4194304 pixels a picture (Hy4's maximum - the largest tower maximum in the tree), so
     the worst case is known at load and the vision loan is planned against it (D-026, D-031). Pictures are
     scaled server-side to the tower's maximum input, so a blob never exceeds these even for an unbounded
     request. `write()`/`read_headers()`/`check()` implement and enforce them.
   - What the engine gives back: an in-engine tower's rows replace the token span starting at `start` (the
     family's `placeholder_span()` counts it); an external tower (through 1.4, D-012) returns an SVE1
     embeddings file (`sve1_headers()` reads it: int32 {magic 0x31455653, n_tokens, nx, ny, n_embd} then
     n_tokens x n_embd float32 rows) and the picture's token count.
2. **One preprocessor base** - `serve/preprocess.py` (new):
   - `Family`: one model family's picture facts as data - patch, merge, the resample name and padding of the
     resize policy, the tower's mean/std normalisation constants, optional pixel bounds; `factor = patch x merge`.
   - `Picture`: RGB888 pixels + the tokens the span carries.
   - `smart_resize(height, width, family)`: the HF processors' rule (the one serve/mm3_vision.py applies for
     mm3/hy4), generalised over family data.
   - `Preprocessor`: the server's steps in order - `decode()` (any format Pillow reads to a PIL RGB image as
     viewers see it, EXIF applied #1229, transparent areas white), `resize()` (the family's policy; `resample`
     None leaves the picture to the tower, as today's Qwen4 path), `grid()`, `placeholder_span()`,
     `encode_png()`, and `prepare()` (the whole chain as a Picture for an IMG1 blob).
   - `Qwen4Preprocessor` - the first subclass, the Qwen4 family (qwen3vl_merger tower): family data patch 16,
     merge 2 (factor 32), stretch not pad (its config's `no_pad_resize`, engines/qfn/tools/vision/CMakeLists.txt),
     the Qwen-VL processor's 0.5/0.5/0.5 mean and std (applied inside the tower today); pixel bounds left to the
     tower's `image_min_tokens` 64 and the config's `max_tokens` as today (the tree states those as token
     counts, not pixels - the P7 port converts them once it owns the resize). Its `prepare()` is today's Qwen4
     path byte-identical: serve/qfn_engine.py's `Vision.normalize` - stb-readable formats pass through (a JPEG
     only when its EXIF Orientation is missing, 1 or unreadable), anything else decoded, turned upright,
     flattened onto white, re-encoded to PNG.
3. **Tests over the fixture images** - `serve/test_img1.py` and `serve/test_preprocess.py` (new); see below.
4. **Tower inventory** - below. No server file was rewired and no tower switched: each engine's vision tower
   switches to IMG1 in its own P7 port (the plan's wording), and DSI1/MMI1 stay valid until then.

## Files

- `serve/img1.py` (new, step 1; one fix in step 3: `sve1_headers` refuses an empty file and a record whose
  pixels the file does not hold)
- `serve/preprocess.py` (new, step 2)
- `serve/test_img1.py`, `serve/test_preprocess.py` (new, step 3)
- `REPORT-p8-img1.md` (this file; force-added past the shared info/exclude that names REPORT-*.md, the house way)

Nothing else touched. `serve/qfn_engine.py` not edited (it is generated; the Qwen4 path it holds is the
reference the new subclass is pinned against, not a target of this step).

## Tests run and results (CPU only, one at a time)

- `python -m unittest serve.test_img1 -v` - 7 tests, OK.
- `python -m unittest serve.test_preprocess -v` - 11 tests, OK.
- The byte-identity claim is pinned over 15 fixture images (RGB/RGBA/L/palette-transparent PNGs, JPEGs with no
  tag / tag 1 / EXIF 6 / EXIF 8, BMP, GIF, WebP, TIFF, a broken JPEG, a broken PNG): every one gives identical
  bytes from `Qwen4Preprocessor.prepare()` and today's `serve/qfn_engine.py` `Vision.normalize`; the refusal's
  words are identical for a truncated WebP.
- One test-driven fix: `sve1_headers` accepted an empty file and a header whose pixels were not in the file;
  both now raise (found by the short-record case).

## Each engine's vision tower and its current input format (what its P7 port replaces)

| Tower | Where | Current input format today |
|---|---|---|
| vision-qfn (Qwen4 / qwen3vl_merger, mtmd) | external reader; serve/qfn_engine.py's `Vision` | The server writes a normalised image file `{key}.img` in the encoder's work dir - stb-readable formats (JPEG without an EXIF turn, PNG, BMP, GIF) pass through, anything else is decoded, EXIF-corrected, flattened onto white and re-encoded to PNG - and sends `ENC <image> <out>`. The tower decodes, smart_resizes (stretched, not padded: `no_pad_resize` -> SAGUARO_VISION_QWENVL_NO_PAD), encodes, writes an SVE1 embeddings file and answers `OK <n_tokens>`. Config keys: `no_pad_resize`, `min_tokens` (64), `max_tokens` (GPU 1024 / CPU 300 default). |
| vision-glm (GLM-5.x, mtmd) | external reader; serve/server.py's `Vision` | Same `ENC <image> <out>` line protocol. The server's `normalize` (serve/server.py:3300) passes stb-readable formats through and re-encodes anything else to PNG (no EXIF-turn step, unlike the QFN one). Splice: one `<|image_pad|>` -> the encoder's rows; markers `<|begin_of_image\|><|image\|><|end_of_image\|>`. Videos: `VID` lines, SVE1 records per frame. |
| vision-ik2 (Inkling 2) | external reader; serve/server.py's `Vision` (config `bin/vision-ik2`) | Same `ENC` line protocol, the mmproj alone (no text model); GPU/CPU placement by free memory (ik2_vision_gpu). Placeholder `<|content_image\|><|unused_200054\|>`; pictures only, no videos. |
| ds4 (DeepSeek-V4.1) | in-engine tower; src/ds4/ds4_main.cpp:765 | `GENI <max_new> [keys] <pictures> <ids>` with a **DSI1** blob: int32 magic, int32 count, per picture int64 start, int32 w, int32 h, RGB888. Server: serve/ds4_vision.py - gray padding, 14 px patch, 3x3 merge, max 1024 tokens; the server resizes. |
| mm3 (MiniMax-M3.1-Flash) | in-engine tower; src/mm3/mm3_main.cpp:139 | `GENI` with an **MMI1** blob (same record layout). Server: serve/mm3_vision.py - 28-factor smart_resize, bicubic, max 672 x 672. |
| hy4 (Hy4-Flash) | in-engine tower; src/hy4/hy4_main.cpp:521 | `GENI` with an **MMI1** blob (maya-mm3's format). Server: serve/hy4_vision.py - 32-factor smart_resize, Lanczos, 4096 .. 4194304 pixels, a newline row per merged-patch row. |
| ling | in-engine; src/ling/ling_main.cu:301 | **MMI1** blob (count capped at 4096) or a factor-32 P6 PPM. |

IMG1 is the union: the in-engine readers accept the same records under one magic from day one of their ports;
the external readers' `ENC` line and the server's normalize step are what their ports replace with an IMG1
write (the server's decode + re-encode moves into `Qwen4Preprocessor`/the base, which already produces the
same bytes today).

## GPU tests owed to the manager

None from this step: no GPU code, no engine binary and no card behaviour changed (two new pure-Python server
modules and their tests; nothing imports them yet). The vision suites on the cards (G1's picture prompt, the
loan / overrun counters, the elastic encoder) stay owed to each tower's own P7 port, where IMG1 lands.

## Open questions

1. `start = -1` in IMG1 is for a tower that returns an SVE1 file and the count (the external readers' answer
   shape). Whether an IMG1-writing external reader should keep the `ENC`/`OK` answer or move to a file-per-call
   answer is decided by each tower's P7 port; the format allows both.
2. Qwen4's pixel bounds are recorded as token counts (min 64, max from config), not pixels - the tree never
   states them in pixels. The P7 port that gives Qwen4 server-side resize must convert them (and confirm the
   0.5/0.5/0.5 mean/std against the pin's processor config, which this tree does not carry).
3. The two `normalize` implementations differ (the QFN one turns EXIF-rotated JPEGs, the shared server's does
   not). The base keeps each family's own behaviour (byte-identity first); unifying them is a behaviour change
   for GLM/IK2 and belongs to their ports or a decision, not to this step.
4. `MAX_PIXELS` 4194304 is the largest tower maximum in the tree (Hy4). A family whose maximum grows past it
   (or a request policy that allows more) revisits the constant; `MAX_COUNT` 4096 mirrors the readers' ceiling
   and could tighten to the server's per-request cache (64) when a port owns that policy.

## Rules checked

No GPU (no CUDA/HIP binary, no engine run, no nvidia-smi); no path outside the worktree; relative paths only;
scratch/ for temp work (none needed beyond in-test fixtures); commits after each step with named paths (no
`git add -A`); the plan's test modules run one at a time; no test weakened; no sub-agents; no questions asked;
no `cd`/`git stash`/`pkill -f`; `serve/qfn_engine.py` not edited; no attribution lines.
# REPORT-engram-table-bf16

**Plan:** `PLAN-engram-table-bf16.md` (Ken 12-13, AFTER the v1.3.7 release). Step 1 is this run's (off-card, host q4);
steps 2-3 (the card A/B and the recommendation) are the manager's, in the 1.3.8 card batch, as the plan says.
**Branch:** `saguaro/q1-engram-table-bf16` (base `cde67168cb`, post-1.3.7).  **Commits:** `47b7be747a` (the step-1
tool), this report's commit.

## What this run did, and the one thing it could not

The plan's step 1 says: check NVMe space (`df /opt/llm`), fetch ONLY the safetensors shard(s) holding the PLE table
from `Qwen/Qwen4-35B-A3B` (index json first; HF token `/data/llm/tokens.env`, never printed), build the two companion
GGUFs in `/opt/llm/models/Qwen4-35B-A3B/engram-test/`, verify they load in a CPU-only dry check if the tooling allows.
This run's constraint is to stay inside the worktree - no `/opt/llm`, no `/data/llm`, no `/tmp` - and every path the
download/build half of step 1 needs is outside it, so that half was **not** run here: no `df`, no download, no build
of the real files. What step 1 also asks - "check how the engine finds the table (single file / shard / a --ple path)
and whether the pack's identity hash changes" - is read-only and is answered in full below, together with the dry
check's loader side (the real engine code, CPU-only, against synthetic companions of exactly the shape the real ones
will have), the catalog arithmetic cross-check, and a committed checker the manager runs on the real files in seconds.
The exact download commands for both routes are in the manager's list; steps 2-3 stand as the plan wrote them.

**The finding that changes the plan's shape:** the two companions already exist, published and pinned. unsloth's
`engram/` folder holds the same table at other precisions, and `tools/qwen4/models.json` pins them at the GGUF
revision the setup uses (`400b9113d44de8dfb8541a690aebbeaf8f597d3b`):

| file (Hub name ends `.gguf_file`) | bytes | sha256 | = plan's |
| --- | ---: | --- | --- |
| `Qwen4-35B-A3B-engram-Q8_0.gguf_file` | 21,760,487,616 | `0d6fdae2bf06db3dc0275cc307f147b2b4f74d0c1406f22713a6ee45ce4e31ec` | "Q8_0 (~21 GB)" |
| `Qwen4-35B-A3B-engram-BF16.gguf_file` | 40,960,917,696 | `a58ad32bc6398722fb79ea3a67f3cce6ac43888cec3842aefd0e10d52016a68f` | "BF16 (~41 GB)" |

Both sizes are exactly 192 B of minimal header + 160,003,584 rows x the format's row bytes at Qwen4's 128 width
(Q8_0 136 B, BF16 256 B) - a single table and nothing else, which is the shape `PleTable::open`'s exact-fill check
wants (`engines/qfn/src/kernels/ngram.cpp:327-343`). `docs/MODELS.md:377` already says it: "The repo's `engram/`
folder holds the same table at other precisions (BF16 41 GB, Q8_0 21.8 GB, ...) to swap in by hand; no quant needs
them." So the recommended route is a download, not a build - the plan's safetensors route stays as the fallback for
byte provenance (open question 1). The `.gguf_file` suffix is the Hub's name for a GGUF the size list leaves out
(the convention `tools/hy4/download.json:40` documents; save them `.gguf`).

## How the engine finds the table (step 1's first question)

* `--ple-gguf PATH` (`engines/qfn/src/program/generate.cpp:1163`, parsed at `:3449`). Without it, the shards beside
  `--native` (`strata::gguf_split_paths`, `generate.cpp:4305-4307`) are searched by tensor name and the one holding
  `per_layer_token_embd.weight` becomes the table (`generate.cpp:4316-4321`) - for unsloth's UD-Q4_K_XL, shard 2.
  The setup's CUDA/AMD config passes only `--pack` + `--native <shard 1>` (`write_config_qwen4`, `saguaro.py:11861`)
  and lets that discovery find shard 2; the Metal config passes `--ple-gguf <files[-1]>` explicitly
  (`saguaro.py:12337`).
* A companion anywhere on disk works: `--ple-gguf` overrides the discovery. A PLE-only file marked
  `general.architecture = strata-ple` is kept out of `native_dense_gguf` (`generate.cpp:4352-4362`); an unmarked
  companion is appended to it and is harmless - the engine looks tensors up by name and finds no projections there.
* `--no-ple` and `--ple-gguf` are mutually exclusive (`generate.cpp:4379-4381`); a missing table is fatal unless the
  file also carries no `qwen4exp.ple.layers` metadata, in which case Qwen4's PLE layer runs off
  (`generate.cpp:4322-4327`) - not our case, the table is present.
* The table opens at load through `PleTable::open(o.ple_gguf, ...)` (`generate.cpp:5249`), and the engine says which
  one it opened: `PLE on, table 160003584 rows of <path>` (`generate.cpp:6719-6720`) - the manager's confirmation
  line for every A/B arm.
* I/O mode (`--ple-io`): `direct` (unbuffered SSD reads), `mmap`, `ram` (= Mmap + mlock of the whole table,
  `generate.cpp:5230-5233`), or `auto` - the engine's default, which resolves itself at start by
  `strata::core::pleauto::decide` (`engines/qfn/include/strata/core/ple_auto.hpp`): `ram` when the table fits the
  room (MemAvailable less the expert tier, the committed K/V and the 4 GiB the host-RAM plan keeps), else `direct`
  with the row cache sized from the room (an eighth of it, clamped to [65536, 2^26] rows). The setup writes no
  `--ple-io` (PLAN-ple-disk-stalls item 1) but keeps a hand-set one across setups (`saguaro.py` `keep_args`,
  ~`:11929`) - the plan's "today: --ple-io ram" is such a hand-set value. `mlock` needs the memlock rlimit; on
  failure the engine warns and falls back to faulting the pages in (`ngram.cpp:410-415`).

## The loader's contract for a companion (what "loads" means)

`PleTable::open` (`ngram.cpp:256-343`), all header-level: a tensor named `per_layer_token_embd.weight`;
`shape[0]` == the row's width for the geometry - 128 for Qwen4-35B-A3B (`strata::geo::select(true)` at load,
`engines/qfn/include/strata/core/compiled_geo.hpp:53-62`; `ngram.hpp:34,48`), 160 for Flash-Next - and `shape[1]`
the rows (160,003,584 for Qwen4); the type in the loader's list (`ngram.cpp:184-199`: IQ4_NL, Q4_0, Q5_0, Q5_1,
Q8_0, BF16, and I8 only marked `strata.ple.format` = f8_e4m3 / nvfp4x16 with a positive `strata.ple.scale`); the
#865 overflow guard; and the size arithmetic - rows x the format's row bytes at that width (IQ4_NL/Q4_0 72, Q5_0 88,
Q5_1 96, Q8_0 136, BF16 256, F8_E4M3 128, NVFP4 90 at 128 - `ngram.hpp:49-54`) filling the file from `data_start`,
a single-tensor file EXACTLY (`ngram.cpp:327-343`). BF16 is "self-describing, so no scale and no metadata to trust"
(`ngram.cpp:193-195`); Q8_0 goes through the standard 34-byte-block dequantizer (fp16 scale + 32 int8,
`ngram.cpp:190`, `engines/qfn/include/strata/artifact/dequant.hpp:81-85`). The plan's other notes check out:
`ple_key`/`ple_value` are already BF16 in the pack (`engines/qfn/tools/iq_pack.py:82`), and the table is IQ4_NL
10,986 MiB (11,520,258,048 B) in both shipped GGUFs - unsloth's UD-Q4_K_XL shard 2 and ggml-org's Q8_0 (its
`engram_bytes`, inside the model+table shard; `tools/qwen4/models.json`).

## The pack's identity does NOT change (step 1's second question)

* The table is not in the pack: `NOT_IN_PACK = {"per_layer_token_embd.weight"}`
  (`engines/qfn/tools/iq_pack.py:60`), and the pack builder's contract says "the disk-backed PLE table stay[s]
  unchanged" (`iq_pack.py`'s docstring). The pack's files - `index.txt`, `dense.bin`, `native_experts.txt`,
  `experts.bin` (+ its `.src.json`), `tokenizer/` - hold no table bytes.
* The pack's identity is `sources.json`: per model file {name, size, mtime_ns} (`stamp_pack`, `saguaro.py:5214-5221`;
  `PACK_SOURCES`' comment at `:5165` says sizes and times, not hashes) plus the pack tools' hash; `pack_stale`
  (`saguaro.py:5168-5189`) compares those three fields only. It is a setup-side staleness guard (issue #155); the
  engine never reads `sources.json` (no hit in `engines/qfn/src`).
* So the plan's route - companions in their own folder (`engram-test/`), the engine pointed at them with
  `--ple-gguf` - leaves the pack, its identity and its staleness state untouched: no repack, no expert-profile
  change, no MTP change (`--mtp` is shard 1's blk.40 for the unsloth quants, a separate file for ggml-org's Q8_0).
  Overwriting shard 2 in place instead would trip `pack_stale` (size/mtime) and make the next setup rebuild the pack
  - contents identical, the table is not packed - which the separate-folder route avoids anyway.

## What changed (files)

* **`tools/qwen4/engram_check.py`** (new, commit `47b7be747a`): the header-level dry check - the loader's contract
  above in Python, against the repo's own GGUF v3 reader (`engines/qfn/tools/qfn_gguf_reader.py`, imported the way
  `tools/qwen4/detok.py:10` does it), header only, so a 41 GB file checks in a second and the table's bytes are
  never read. `--selftest [--dir DIR]`: 9 synthetic cases (IQ4_NL/Q8_0/BF16 at 128 wide and an I8+f8_e4m3+scale one
  pass; a 160-wide table, a missing scale, one row short of its header, an F32 type and another tensor's name are
  refused with the loader's own reasons). This is the tooling that allows a CPU-only dry check on q4: the engine's
  own test (`ple_reader_test`, `engines/qfn/CMakeLists.txt:1787-1790`, ctest `ple_reader_selftest`) needs a
  CUDA/HIP configure and q4 has no toolkit (`nvcc`/`hipcc` absent; cmake/ninja/g++ present).
* **`scratch/ple_dry/`** (gitignored, on this worktree): `ple_dry_check.cpp` - a CPU-only driver linking the engine's
  own host-only sources (`src/kernels/ngram.cpp` is host-only per `engines/qfn/CMakeLists.txt:1687`'s note; built
  with plain g++ -std=c++20, no CMake, no toolkit), `catalog_check.py` (the catalog arithmetic), the superseded
  `ple_check.py`/`selftest_ple_check.py` (folded into the committed tool), and the logs (`build.log`, `run.log`,
  `catalog.log`, `selftest.log`, `engram_check_selftest.log`).

## Tests run and results (off-card, CPU-only, one at a time)

The plan names no test module; its step-1 verification is the dry check ("verify they load in a CPU-only dry check
if the tooling allows"). Three runs, all green:

1. **`scratch/ple_dry/ple_dry_check`** - the real `PleTable::open` + the real dequantizers, Qwen4 geometry
   (`geo::select(true)`), synthetic single-tensor companions (IQ4_NL / Q8_0 / BF16, 4096 rows each), Direct and Mmap
   modes: **233 checks passed, 0 failed** (`scratch/ple_dry/run.log`). Covered: the geometry (kPleRow 128, row bytes
   72/136/256, PLE_TABLE_ROWS 160,003,584); open in both modes (Direct's O_DIRECT works on this filesystem - no
   refusal note); `format()`/`rows()`/`row_bytes()`; `read_row` == the format's own dequantizer on pattern rows
   (first, last, random); the 16-row token gather; a 64-token `gather_batch`; close; and the six refusals in both
   modes (160-wide under Qwen4's geometry, one row short, one row long, a 2^64-wrapping row count, an F32 type,
   another tensor's name). Its full-table arithmetic printout matches the catalog pins exactly: IQ4_NL 11,520,258,240;
   Q8_0 21,760,487,616; BF16 40,960,917,696 = 192 + rows x row bytes.
2. **`python3 scratch/ple_dry/catalog_check.py`** - every pinned single-tensor table file in
   `tools/qwen4/models.json` (unsloth's `engram/` x4, every quant's shard 2 x21 = 25 files) equals 192 +
   160,003,584 x row bytes at its format's width (IQ4_NL 72 B for the IQ/Q2-Q4 quants, Q5_1 96 B for the Q5 ones,
   Q8_0 136 B for Q6/Q8); ggml-org Q8_0's `engram_bytes` = 11,520,258,048 = rows x 72; the RAM/cache figures below
   (`scratch/ple_dry/catalog.log`). rc 0.
3. **`python3 tools/qwen4/engram_check.py --selftest --dir scratch/ple_dry/work`** - **9/9 cases**
   (`scratch/ple_dry/engram_check_selftest.log`). rc 0.

No GPU touched: no CUDA/HIP binary built or run, no engine run, no `nvidia-smi`; g++ compiles of host-only engine
sources, python3, git only. No paths outside the worktree were read, listed or written; `serve/qfn_engine.py`
untouched (no engine edit was needed).

## The RAM figures for steps 2-3 (the host rule)

Table = 160,003,584 rows (`scratch/ple_dry/catalog.log`):

| format | table bytes | GiB | `--ple-io ram` mlocks | row cache 2^20 rows | ceiling 2^26 rows |
| --- | ---: | ---: | --- | ---: | ---: |
| IQ4_NL (ships today) | 11,520,258,048 | 10.73 | 10.73 GiB | 72 MiB | 4.50 GiB |
| Q8_0 | 21,760,487,424 | 20.27 | +9.54 GiB vs IQ4_NL | 136 MiB | 8.50 GiB |
| BF16 | 40,960,917,504 | 38.15 | +27.42 GiB vs IQ4_NL | 256 MiB | 16.00 GiB |

* **mangonel (251 GB):** BF16 ram-locked leaves ~213 GB for the expert tier + K/V + OS - fits with room.
* **mortar (96 GB, the plan's "report what BF16 would hold"):** BF16's 38.15 GiB mlock + the 4 GiB OS allowance +
  the K/V come out of the expert tier's room: the tier shrinks by ~27.4 GiB against the IQ4_NL baseline (the
  measured 71 GB RAM-tier config on the RX 9070 XT, `docs/MODELS.md:355`, would become ~44 GB, or the table stays
  `direct`/`mmap` and the tier keeps its size). The A/B measures which it is.
* **Paul:** the plan names no RAM figure - apply the same rule (`ple_auto.hpp`: `ram` only when
  table_bytes <= MemAvailable - tier - committed K/V - 4 GiB; else direct with the cache from the room).
* **the Mac (M2 Max 32 GB):** BF16's 38.15 GiB exceeds the whole RAM - never `ram` there, and the table alone outgrows
  the ~25 GiB working-set share (`tools/qwen4_fit.py` `METAL_SHARE` 0.78), so it is SSD-paged under direct/mmap;
  Q8_0's 20.27 GiB + dense + K/V is tight against 32 GB. Report, don't decide (step 3).
* Load-time note for the A/B: `ram` faults the whole table in before serving (multi-threaded touch, then mlock;
  `ngram.cpp:386-416` notes 106 s for a 54 GB Q8_0 table - a BF16 lock is proportionally longer). "Load time per
  table" in step 2's list will show it.

## The manager's list (step 1's remainder, steps 2-3 - GPU work)

**A. NVMe (the plan's stop rule).** `df /opt/llm`: route A needs **94.1 GB** free (1.5 x 62.7 GB); route B up to
~156 GB (1.5 x the table's safetensors shard - up to ~41 GB, read from the index first - plus the 62.7 GB of
companions; the shard can go after the build). Stop and report if less.

**B. Route A (recommended - the files exist, pinned, checksummed; no conversion):**

```sh
set -a; . /data/llm/tokens.env; set +a     # HF_TOKEN into the environment; never echoed
D=/opt/llm/models/Qwen4-35B-A3B/engram-test
R=400b9113d44de8dfb8541a690aebbeaf8f597d3b   # the unsloth GGUF revision tools/qwen4/models.json pins
mkdir -p "$D"
# the exact file names first (the catalog keys end .gguf_file - the Hub's name for a GGUF the size list
# leaves out; a public repo's API needs no token):
curl -sL "https://huggingface.co/api/models/unsloth/Qwen4-35B-A3B-GGUF/tree/$R/engram"
# the house download (tools/qwen4_dayone.py:112-113: the token on curl's stdin, never a command line):
dl() { local url="https://huggingface.co/unsloth/Qwen4-35B-A3B-GGUF/resolve/$R/$1"
  if [ -n "${HF_TOKEN:-}" ]; then
    printf 'header = "Authorization: Bearer %s"\n' "$HF_TOKEN" |
      curl -fL --retry 5 -C - --create-dirs -o "$D/$2" --config - "$url"
  else curl -fL --retry 5 -C - --create-dirs -o "$D/$2" "$url"; fi; }
dl engram/Qwen4-35B-A3B-engram-Q8_0.gguf_file Qwen4-35B-A3B-engram-Q8_0.gguf
dl engram/Qwen4-35B-A3B-engram-BF16.gguf_file Qwen4-35B-A3B-engram-BF16.gguf
( cd "$D" && sha256sum -c - <<'PINS'
0d6fdae2bf06db3dc0275cc307f147b2b4f74d0c1406f22713a6ee45ce4e31ec  Qwen4-35B-A3B-engram-Q8_0.gguf
a58ad32bc6398722fb79ea3a67f3cce6ac43888cec3842aefd0e10d52016a68f  Qwen4-35B-A3B-engram-BF16.gguf
PINS
)
# then the header check (seconds, no GPU, no engine):
python3 tools/qwen4/engram_check.py "$D/Qwen4-35B-A3B-engram-Q8_0.gguf"
python3 tools/qwen4/engram_check.py "$D/Qwen4-35B-A3B-engram-BF16.gguf"
# expect OK ... [128, 160003584] Q8_0, 136 B a row, 21,760,487,424 B (20.27 GiB) ... fills the file exactly
#      OK ... [128, 160003584] BF16, 256 B a row, 40,960,917,504 B (38.15 GiB) ... fills the file exactly
```

If a download 404s, the listing above shows the real names (the sizes must be the two pins above). Optionally also
`engram-IQ4_NL.gguf_file` (11,520,258,240 B, sha `da740466adc6ca45106b7bb1612a6f47be3c0079364be382c299aa001287ba2b`)
for the provenance note below.

**C. Route B (the plan's literal route - only if byte provenance to the checkpoint matters, or route A's files fail
the check):** index json first - `model.safetensors.index.json` from `Qwen/Qwen4-35B-A3B` at revision
`c06f0c19d9411aba77f8d5948f69ae825c7161cb`, find which shard holds `per_layer_token_embd.weight`, download ONLY that
shard (same house download; the token from `/data/llm/tokens.env`). Then the two companions:
*BF16* - the plan gives the tensor as (160,003,584 x 128), rows-major C-order, which is byte-for-byte GGUF's
[128, 160003584] ne0-fast layout (element (row, dim) at row*128+dim either way): the safetensors blob needs no
transposition, only a minimal single-tensor GGUF header (type BF16 = 30, shape [128, 160003584], offset 0) - verify
the index's `shape` field first. *Q8_0* - the same values in GGUF Q8_0: 32-value blocks of 34 B (fp16 scale d, then
32 int8; `y = qs * d`, `dequant.hpp:81-85`), the standard `d = amax/127` rounding; any conforming file is the same
21,760,487,616 B (the row arithmetic fixes the size - byte-exactness against unsloth's Q8_0 is not achievable and
not needed for a speed A/B). No in-repo Python writer does either type (`engines/qfn/tools/gguf_writer.py` is
Q2_0-only; gguf-py dequantizes but does not quantize); llama-quantize from the `llama.cpp-qwen4` checkout
(`tools/qwen4_dayone.py`'s `DEFAULT_LLAMA`) does Q8_0, and the BF16 one is a header-plus-blob-copy. Then verify as
in B (engram_check + the engine's load line).

**D. The card A/B (plan step 2 - mangonel, clock-locked, beside nothing else, own port, own sessions).** Arms: the
baseline (the shipped IQ4_NL - no `--ple-gguf`, the engine finds shard 2 by name, or `--ple-gguf <shard 2>` to make
it explicit), Q8_0, BF16. Per arm: 8K/32K/128K reads, solo + 2-chat decode, TTFT on a resume, RAM/locked memory and
load time. Mechanics: in `maya-qwen4-35b-a3b-ud-q4_k_xl.json` (the repo-root config, `config_stem`'s qwen4 scheme,
`tools/maya_quants.py:393`) add `"--ple-gguf", "<companion path>"` to `args`; keep the host's `--ple-io` (BF16 `ram`
= 38.15 GiB mlock + the memlock rlimit; `auto` = ple_auto's rule); confirm the load line names the companion
(`PLE on, table 160003584 rows of <path>`, `generate.cpp:6719`). The pack needs no rebuild (above). Optional
pre-check on the card host (a GPU-configured build, CPU-only run): `ple_reader_test --gguf <companion> [--rows N]`
- Direct vs Mmap bytes for N random rows with latencies (`engines/qfn/src/ngram/ple_reader_test.cpp:4-6`).

**E. Per-host fit (plan step 2):** mangonel 251 GB / Paul / mortar 96 GB / the Mac - the figures above.

**F. Step 3:** speeds within noise -> recommend the bigger table as default where RAM allows, with the host RAM rule
(`--ple-io ram` only when table_bytes <= MemAvailable - expert tier - committed K/V - 4 GiB; BF16 = 38.15 GiB). Note
for the "(setup offers it)" clause: the setup does NOT offer the engram swap today - `qwen4_entry` is called only
for quant/mmproj/mtp/dmtp (`saguaro.py:11621, 12070, 12081, 12086`), "engram" has no call site, and the docs say
"swap in by hand" - offering it (or making BF16 the default where RAM allows) is a decision for after the numbers.

## Open questions

1. **Provenance (route A vs B).** unsloth's `engram/` files are separate quantization runs from the shipped tables:
   `engram-IQ4_NL` (sha `da740466...`) is NOT byte-identical to UD-Q4_K_XL's shard 2 (`419b9385...`) at the same
   size, and `engram-Q8_0` (`0d6fdae2...`) differs from the Q8_0 shard 2 UD-Q6_K_XL/UD-Q8_K_XL share
   (`537fac73...`). The A/B baseline is the shipped shard 2 either way; for the speed question "published + pinned +
   checksum-verified" (route A) answers it, and Ken's line - "trust the internet that the bigger table is worth it" -
   points at route A. If byte provenance to `Qwen/Qwen4-35B-A3B`'s safetensors matters (route B), the BF16 companion
   can then also settle whether unsloth's BF16 IS the checkpoint's table (compare the two builds' bytes).
2. **The Mac arm:** BF16 exceeds 32 GB outright - "nothing in RAM, SSD-paged only" is the answer to "what would BF16
   hold"; whether the manager still measures it (direct/mmap paging at 38 GiB over a 25 GiB working set) is theirs.
3. **The 192-byte header assumption:** every pinned table size sits exactly on 192 + data, consistent with a minimal
   single-tensor GGUF; the real files' `data_start` is whatever their header parses to (`engram_check` prints it -
   the synthetic files here parse at 160). Nothing in the loader depends on 192 specifically (it uses the parsed
   `data_start`); the pins' exactness is the evidence the files are one table and nothing else - which
   `engram_check` on the real files confirms or refuses in a second.
4. **A third arm?** `engram-IQ4_NL` vs the shipped shard 2 are two IQ4_NL runs of (presumably) the same table - same
   format, same rows, so no speed delta is expected; worth a run only if the provenance question (1) is live.

## Notes

No GPU touched (no CUDA/HIP build or test binary, no engine run, no `nvidia-smi`); no sub-agents; no questions
asked; relative paths only in everything run here (the absolute paths above are for the manager's shell); no `cd`,
no `git stash`, no `git add -A` (the tool was added by name); scratch files under `scratch/`; `serve/qfn_engine.py`
untouched; the plan's steps 2-3 left to the manager exactly as written. q4 host facts: cmake/ninja/g++ present,
`nvcc`/`hipcc` absent, python3 present - the GPU-guarded C++ tests (`ple_reader_test` and friends) cannot build here,
which is why the dry check is the committed Python checker plus the g++ driver over the host-only sources.
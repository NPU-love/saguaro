# REVIEW-RESULT - engram-table-bf16

**VERDICT: MERGE-WITH-NITS**

Range reviewed: `git diff cde67168cba1de508992100b75664a22f5af2f84..HEAD` - 2 commits, 2 files:
`47b7be747a` adds `tools/qwen4/engram_check.py` (+186, the step-1 dry-check tool), `4583261209` adds
`REPORT-engram-table-bf16.md` (+261). Read against `PLAN-engram-table-bf16.md` and the report. Worktree
was clean at review start; nothing else touched; `serve/qfn_engine.py` not in the diff (the generated-file
rule is moot - no engine change was made or needed).

The change is a new standalone header-only checker plus its report. Its core contract mirroring is
faithful and verified line-by-line against the loader below; the six findings are all off the plan's
actual path (Qwen4 @ 128 wide, IQ4_NL/Q8_0/BF16 companions, route A's two pinned downloads), so the
merge stands with nits to fix before the tool is leaned on for Flash-Next/NVFP4 or exact loader parity.

## Findings

### Nit - correctness

**NIT-1 `tools/qwen4/engram_check.py:66` - the NVFP4 shape check demands the row's WIDTH, the loader
demands the row's BYTE COUNT.** `check()` refuses any table whose `shape[0] != width` (128, or 160 with
`--flash-next`). But for an I8 tensor marked `strata.ple.format = nvfp4x16` the loader wants
`shape[0] == PLE_ROW_BYTES_NVFP4` (`engines/qfn/src/kernels/ngram.cpp:277-279`, `want_ne0 = nvfp4x16 ?
PLE_ROW_BYTES_NVFP4 : PLE_HEAD_DIM`), i.e. 90 at 160 (`engines/qfn/include/strata/kernels/ngram.hpp:54`,
`w/2 + w/16`; the format table's own comment at `ngram.cpp:196-198`: "The tensor is [90, rows]: ne0 is
the row's byte count"). A real NVFP4 table - the only NVFP4 producer the code names is
Qwen3.8-Flash-Next-FP4-Local - is therefore refused by `--flash-next` where the engine would take it.
Confirmed with a synthetic `[90, 512]` I8+nvfp4x16+scale file: the tool prints "expected [160, rows]",
the loader's contract accepts. The tool advertises nvfp4x16 (docstring `:17-18`, `I8_FORMATS :53`) but
the selftest covers only the f8_e4m3 arm (`:134-141`), so the buggy arm is the untested one. The
divergence holds at both geometries (at 128 the loader would want `shape[0] == 72` for such a file).
Scope: cannot fire in this plan's flow - `--flash-next` is Flash-Next geometry, a model the compiled
engine refuses outright (`tools/qwen4/models.json:2`), and route A's files are Q8_0/BF16 at 128.

**NIT-2 `tools/qwen4/engram_check.py:76` - the scale check is stricter than the loader: floats only.**
The tool requires `isinstance(scale, float)`; the loader accepts any positive numeric -
`MetaValue::num()` casts u/i payloads to double (`engines/qfn/include/strata/artifact/gguf_reader.hpp:314`)
and `PleTable::open` tests `s->num() > 0.0` (`ngram.cpp:297`). An I8+f8_e4m3 table carrying its scale as
u32/u64/i64 is refused by the tool, accepted by the engine (confirmed with a synthetic u64 scale=1
file). Hypothetical for real files today: the packers the code names for the I8 forms
(`tools/ple_fp8_pack.py`, `tools/nvfp4_local_pack.py`, cited at `ngram.cpp:194,196-197`) are not in
this tree, so no in-repo writer's scale type can be checked here.

**NIT-3 `tools/qwen4/engram_check.py:62-65` - duplicate tensor names: the tool takes the first, the
loader refuses the file.** The engine's reader rejects a file holding two tensors of one name at parse
(`gguf_reader.hpp:477-482`, the throw names both), so `PleTable::open` fails on such a file; the tool
uses `found[0]` and can pass it. Malformed-input edge only - no real producer emits duplicates - but
the checker is momentarily more permissive than the thing it mirrors.

### Nit - report accuracy

**NIT-4 `REPORT-engram-table-bf16.md:72` - "NVFP4 90 at 128" mixes geometries.** By the loader's own
formula (`ngram.hpp:54`) NVFP4 rows are 72 B at 128; 90 B is the 160-wide value, the geometry NVFP4 is
used at (`ngram.cpp:196-198`). Every other figure in that parenthetical is correct at 128.

**NIT-5 `REPORT-engram-table-bf16.md:60` - keep_args cited "~:11929"; the `--ple-io` keep in the
qwen4 config writer is at `saguaro.py:11911`** (the same comment block the report paraphrases sits at
11907-11910; the claim itself - setup writes no `--ple-io`, a hand-set one survives setups - is correct).

**NIT-6 `REPORT-engram-table-bf16.md:231-233` - the qwen4_entry call list is incomplete.** A fifth
call site exists at `saguaro.py:12109` (mmproj, `need=False`), besides the four named (11621, 12070,
12081, 12086). The claim stands - all five are quant/mmproj/mtp/dmtp, and "engram" has no call site
(grep clean; the `engram` hits in saguaro.py at 612/829/8239-8358 are DeepSeek/HY4's, a different
family) - but the list says "only ... (11621, 12070, 12081, 12086)" as if exhaustive.

### Info

**INFO-1 `tools/qwen4/engram_check.py:39` puts `engines/qfn/tools` at `sys.path[0]` on import.** This
is the convention of `tools/qwen4/detok.py:10` (which the report cites as precedent), but
`tools/qwen4/test_qwen4_tools.py:23-27` deliberately loads the reader by file location to avoid
exactly that shadowing (iq_pack.py, strata_tokenizer.py would shadow the tools' own modules for the
rest of a suite). Harmless today - nothing imports engram_check (grep clean) - worth knowing if the
tool ever joins a test suite.

**INFO-2 the committed test surface is the 9-case `--selftest`; the 233-check C++ driver stays in
scratch.** `scratch/ple_dry/ple_dry_check.cpp` (real `PleTable::open` + dequantizers, CPU-only g++
build) is gitignored by design and disclosed as such by the report; it is not part of the change.
Within the committed tool, the multi-tensor "fits at its own offset" branch (`engram_check.py:89-98`)
has no test - all 9 selftest cases are single-tensor files. The shard case matters for the report's
own discovery story (shard 2 of a split file), so one multi-tensor case would round it out.

## What was verified correct (the bulk of the review)

* **Contract mirror, line by line.** Exact-name first-match find (`ngram.cpp:268` +
  `gguf_reader.hpp:396-400` == `engram_check.py:62-65`); the format set and the I8 marker rules
  (`ngram.cpp:184-199,276-303` == `engram_check.py:45-53,71-84`, including I8-without-marker refusing
  via the loader's first-I8-entry-then-needs_scale path); every row-bytes formula at both geometries
  (`ngram.hpp:49-54`, `ngram.cpp:186,190,192,195` == `engram_check.py:45-53`: IQ4_NL/Q4_0 (w/32)*18,
  Q5_0 (w/32)*22, Q5_1 (w/32)*24, Q8_0 (w/32)*34, BF16 2w, F8 w, NVFP4 w/2+w/16); the #865 overflow
  guard identical (`ngram.cpp:321-326` == `engram_check.py:85`); the size/offset/alone arithmetic
  identical including the longer/shorter split (`ngram.cpp:327-343` == `engram_check.py:87-95`);
  data_start/alignment and the truncated-file cases refuse on both sides (`gguf_reader.hpp:491-503`
  vs `qfn_gguf_reader.py:109-113` - C++ throws or clamps, Python's `have` goes negative and refuses;
  same verdict).
* **Type-id maps agree where it matters.** This fork's GGML numbering is not upstream llama.cpp's
  (20=IQ4_NL, 8=Q8_0, 24=I8, 30=BF16), and the selftest's synthetic ids match the repo's reader
  (`qfn_gguf_reader.py:20-30` == `gguf_reader.hpp:56-130` for every type in play; metadata ids
  string=8/f32=6 match `gguf_reader.hpp:303`'s MetaType). The selftest files are consistent with the
  reader the tool uses and with the engine's reader.
* **Catalog arithmetic, re-derived independently.** All 25 pinned single-tensor table files equal
  192 + 160,003,584 x row bytes: 15 IQ4_NL shards @ 11,520,258,240 (sha 419b9385...), 3 Q5_1 @
  15,360,344,256, 3 Q8_0 @ 21,760,487,616 (sha 537fac73...), engram x4; ggml-org's `engram_bytes`
  11,520,258,048 = rows x 72 (`tools/qwen4/models.json:384,462-481`). Route A's two pins (sizes +
  sha256) match `models.json` exactly; the revision 400b9113... is the catalog's unsloth pin
  (`models.json:62`); open question 1's provenance shas match. The report's RAM table and GiB
  figures recompute (10.73/20.27/38.15 GiB; +9.54/+27.42 deltas; cache and ceiling columns; 94.1 GB
  = 1.5 x 62.7).
* **Citations spot-checked, essentially all exact.** generate.cpp:1163/3449/4305-4327/4352-4362/
  4379-4381/5230-5233/5249/6719-6720 (discovery by name, strata-ple exclusion, mutual exclusion,
  ple-io modes, the load line); CMakeLists.txt:1687 (ngram.cpp host-only note) and :1787-1790 with
  the `SAGUARO_ENABLE_CUDA OR SAGUARO_ENABLE_HIP` guard at :619 - the "needs a GPU configure" claim
  is true; docs/MODELS.md:355,377; tools/qwen4_dayone.py:112-113 (token on curl's stdin - the report's
  download block follows it); tools/hy4/download.json:40 (.gguf_file convention); iq_pack.py:60
  (NOT_IN_PACK) and its docstring's "the disk-backed PLE table stay unchanged" (~:40-42); iq_pack.py:82
  (ple_key/ple_value BF16); dequant.hpp:81-85 (Q8_0 34-byte block); ple_auto.hpp's decide rule and the
  [65536, 2^26] cache clamp; compiled_geo.hpp:53-62 (kPleRow 128 for Qwen4); ngram.hpp:34,48-54;
  qwen4_fit.py METAL_SHARE 0.78; maya_quants.py:393; saguaro.py:5165/5168-5189/5214-5221
  (sources.json = sizes+times, tools hash added at :11708-11710, pack_stale compares size/mtime only)
  and "the engine never reads sources.json" (no hit in engines/qfn/src); gguf_writer.py Q2_0-only;
  ple_reader_test.cpp:4-6. Misses are NIT-4/5/6 above.
* **Feature OFF is unchanged by construction.** The diff adds one standalone tool and one report; no
  engine, setup, serve or CI file changes; nothing imports engram_check (grep clean); the tool reads
  only a path given to it and writes only under `--dir`. No behaviour path exists to change.
* **Locks/threads/stdout:** the tool is single-threaded, takes no lock, prints one line per run -
  nothing to interleave. N/A beyond that.
* **No paths outside the repo in the change; no secrets.** The tool carries no absolute path; the
  report's absolute paths are the manager's shell instructions (the plan itself mandates /opt/llm
  work) and are disclosed as such; HF_TOKEN stays on curl's stdin, never echoed.
* **Commits:** one per step, files added by name, no Co-Authored-By/Claude-Session/Assisted-by
  trailers; the report's force-add past the shared info/exclude (lines 27-28, REPORT-*.md) matches
  the branch's own prior reports (1b18131dcb, 68922a53a7).

## Tests run by this review (CPU-only, in-worktree, one at a time)

1. `python3 tools/qwen4/engram_check.py --selftest --dir scratch/review/selftest` - **9/9, rc 0**,
   reproducing the report's claim; output cross-read against the loader's refusal reasons.
2. Two synthetic edge probes under `scratch/review/edge/` (the NIT-1 nvfp4x16 shape case and the
   NIT-2 integer-scale case) - both confirm the tool/refusal divergences above.

The plan names no test module (the report says so and its step-1 verification is the dry check); no
GPU test was built or run here, no engine run, no nvidia-smi.

## Left to the manager (GPU / outside the worktree - the report's list A-F stands as written)

* The card-host build and `ple_reader_selftest` / `ple_reader_test --gguf <companion>` (needs a
  CUDA/HIP-configured build; CMakeLists.txt:619 guard) - optional pre-check per report D.
* The engine A/B itself (report D): the load line `PLE on, table 160003584 rows of <path>`
  (generate.cpp:6719-6720) is the byte-level confirmation this header-only review cannot give.
* Route A's downloads + `df /opt/llm` (report A/B) and the checksum runs - outside this worktree by
  the plan's own design.
* This review adds nothing to the manager's list.

REVIEW-RESULT.md is the only file written and committed by this review (tracked already; the shared
info/exclude names it at line 42, the house way). Nothing else edited or committed; no GPU touched;
no sub-agents; no questions asked; relative paths only, no cd, no git stash, no git add -A; scratch
files under scratch/review/.
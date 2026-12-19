# REPORT-planner-metal-lines - the planner's text on Metal + the gate's turn-3 helper

saguaro/q1-planner-metal-lines on 18591cb07 (int-14g): four commits, the plan's three fixes (item 2 in two).
CPU only - no GPU, no engine build, no Mac; generate.cpp is -fsyntax-only clean in both configs.

Commits: f98083d04 (item 1), 23f8860a2 (item 2), b9935b769 (item 3), a07721725 (item 2 cont., the plan table).

## Item 1 - one source of the "guaranteed at load" sentence on Metal (f98083d04)

The Mac's load printed two contradictory sentences: the plan's "--max-context 262144 is guaranteed at load: ..."
and the Metal engine's own load-time check's "not guaranteed ... holds 205048 or less".  The plan's sentence is
not the plan's to print on Metal: it judges on a static pool, while the check judges on the window's
unified-memory figures - what macOS can give now less the guard's floor - which do not exist at the plan's point
(the window comes up later).  One yields:

- engines/qfn/src/program/generate.cpp: the plan block's "guaranteed at load" fprintf sits under
  `#if !defined(SAGUARO_GPU_METAL)`; the Metal arm is a comment naming metal_ctx_check (ctx_check.h,
  metal-ctx-check-1311) as the load's source of that sentence.  The plan table and the over-allocated flag print
  for every backend, untouched.  The CUDA/HIP arm is byte for byte as before.
- runtime/mem/include/saguaro/mem/planner.hpp: MetalFacts gains `footprint_cap_bytes` (0 = not read, the term
  does not bind); the unified capacity is now min(pool - OS allowance, working set, wired limit, footprint cap).
  The fixture parser reads an optional fifth metal figure (the fixtures as they are keep their verdicts - the
  table text names the term: "the engine's footprint cap").
- engines/qfn/src/program/generate.cpp probe_metal_facts: fills the cap by CALLING mac_facts.hpp's
  footprint_cap - the same function window.cpp's kv_room caps the K/V by (the plan's rule: do not duplicate the
  arithmetic, call it) - with the window's own inputs: the working set, the file-cache floor read from
  vm.vm_page_filecache_min, SAGUARO_METAL_LEAVE_SHARE when set.

The host_grow_room.hpp pattern (paul-oom-140b6): the header is not in this tree; its shape - one pure source of
the arithmetic, callers call it - is what is followed here (footprint_cap / arena_keep called, never copied; the
check's line is the load's on Metal).

## Item 2 - the load report's device names and memory words come from the backend (23f8860a2, a07721725)

The Mac's load named its GPU "CUDA0" and its memory "VRAM" ("2 slot sessions on CUDA0 (5.45 GiB each)") - a
machine with no cards and no VRAM.

- engines/qfn/src/program/generate.cpp: one helper pair in the anonymous namespace (backend_device_name /
  backend_mem_word) - Metal: "GPU" (no card index), "unified memory"; CUDA/HIP: "CUDA<index>", "VRAM", byte for
  byte as before (the format strings keep their layout; the helper reproduces the old figures).  The five lines
  of the --batch slot report - the block the Mac's line came from - take both from it: the session-does-not-fit
  WARNING, "N slot sessions on <dev>", the lean-slots line, "the slot sessions take ... of <mem> on <dev>", and
  the SAGUARO_BATCH_SLOT_RECLAIM line.  The elastic-mode-2 lines (SAGUARO_ELASTIC_IDLE, "elastic slots on
  CUDA%d", the no-budget WARNING) stay CUDA's: Metal runs slot mode 0/1 and never prints them.
- runtime/mem/include/saguaro/mem/planner.hpp (a07721725): the plan table - which the load prints on every
  backend - takes the memory word from the plan's own r.unified for its two labels ("... pinned host: X,
  <word> window Y" and "experts ... -> <word> A / pinned RAM / SSD"): the Apple table says "unified memory",
  the card tables keep "VRAM" byte for byte.  to_json keeps its keys (the machine-readable form P3's --update
  reads).

## Item 3 - the gate's disk step parses 1.4's reuse line (b9935b769)

The release gate's restart-saves step printed "?" for the read-back reuse on 1.4: the engine's per-request
reuse line changed shape (p5-conv-identity) - "saguaro conv: slot N takes the request: <mode> (hint H), R of P
prompt tokens served by the slot's state, tier <tier>" - and tools/qwen4/vision_smoke.py's reads_after only knew
the two older shapes.  vision_smoke.py gains CONV_READS for the new line and reads_after tries it between the
two old ones (the solo request's "prompt N tokens = R reused + X read" line and the batch slot's admission
line), so a newer and an older engine's log both parse; the returned triples keep their meaning (prompt, reused,
read) and the report's "?" stays only for a genuinely missing line.

## Tests (CPU, one at a time)

- tests/mem_planner_test.cpp: 268 checks OK (the cap binds / does not bind when unread / the parser's optional
  fifth figure and its absence; the table's two arms - mac fixture: "unified memory window", no "VRAM" anywhere
  in the table; discrete: "VRAM window" / "->  VRAM" / the JSON's vram_bytes key).
- engines/qfn/src/core/load_plan_test.cpp: 34 checks OK (aggregate-init compatibility of MetalFacts).
- tools/test_planner_metal_lines.py (new): 8 OK - the source pins for all three items (the guarded guaranteed
  line, the probe calling footprint_cap, the naming helper, the five report lines, the block carrying no
  hardcoded CUDA0 / "of VRAM", the table's r.unified branch).
- tools/qwen4/test_vision_smoke_saves.py: 7 OK (the conv line in its shapes - continue / new (tier none) /
  branch, the two old shapes unchanged, anchor scoping, no-line case).
- serve/test_paul_kv_180k.py: 18 OK (regression: it pins generate.cpp's source text).
- generate.cpp -fsyntax-only -std=c++20 -Wall -Wextra: 0 errors in both configs (Metal and the fake-CUDA
  Linux); the two warnings (generate.cpp:20196 -Waddress, :13171 -Wunused-but-set-variable) sit in base code
  this branch does not touch - the same two were recorded before these edits, at the lines my additions shift
  by exactly their count (20180 / 13155).

## For the manager

- GPU / Mac verification is yours: the Metal build and the load's lines on the Mac (the plan's quoted lines and
  the ctx check's) - CPU-only work here, syntax-clean in the Metal config.
- D-046: the plan names the arena footprint cap "D-046", but that decision id appears nowhere in the tree or
  the branches searched.  What the code carries is mac_facts.hpp's footprint_cap - the cap window.cpp's kv_room
  already binds the K/V by - which is what item 1 calls.  If D-046 means another decision, point at it.
- Left as they are (out of the plan's scope, noted so nothing looks missed): vram_free_note()'s error-note
  suffix "(X MiB of Y MiB VRAM free on this GPU)"; the elastic-mode-2 lines above (never printed on Metal); the
  dashboard's "VRAM window" marker (serve/test_dashboard.py, setup_dash.py - a separate surface); the plan
  table's "pinned host:" label on Metal (kv_pinned = kv_total there; the tier name is the planner's own
  vocabulary, not a backend device/memory word).
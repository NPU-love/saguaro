# REPORT-p6-tuning-tomls.md - P6 item 2: tuning/*.toml for every family with the class tree

Plan: PLAN-p6-tuning-tomls.md (base int-14b, CPU only). Carried out step by step; one commit per
step (plus one fix commit the step-3 test found in step 1's emission). Nothing reads the new files
yet - the plan's "No behaviour change" holds and a test pins it. No GPU, no engine, no nvidia-smi;
no path outside the worktree; scratch work under scratch/ (not committed).

## What the item asked (ref/PLAN-migration.md P6 item 2, exact text)

> tuning/*.toml for every family with the class tree; capabilities declared per class, not
> inherited; tuning cuts (CFG-5) (L).

Plus, from PLAN-p6-tuning-tomls.md: the class tree; capabilities declared per class (not
inherited); values moved from today's compiled defaults with their source line cited; a loader +
schema check in tools/; a test that the TOML values equal today's compiled defaults; a report
(per family: what moved, what stays compiled and why, open questions).

Sources read: ref/PLAN-migration.md (P6 item 2 + the exit lines), ref/SPEC-saguaro.md (CFG-5's
classes and capability vocabulary, CFG-6's profile schema, CFG-7), ref/ARCH-saguaro.md (section 4
and 4.1: the config layers, the ArchClass struct, the resolve order, "caps DECLARED, never
inherited", sm_100/RDNA4 non-inheritance), ref/DECISIONS.md (D-005 designed configuration,
D-001 answer_reserve, D-002/D-027 the give-way table and recent_s, D-024 profile precedence,
D-018/D-032/D-035 the compiled-table policy constants), and today's compiled defaults themselves
(tools/gen_tuning_table.py + the committed header, engines/qfn/src/core/nv_defaults.cpp,
engines/qfn/src/core/arch_defaults.cpp, src/ds4/ds4_arch_defaults.cpp, the gfx_arch.hpp /
dp4a.hpp / arch_defaults.hpp capability evidence).

## Files

| File | What it is |
|---|---|
| tuning/qfn.toml | the qfn family: policy + the 25-class tree + 7 rows (4 CUDA cc tables, gfx12, gfx1151, the gfx1103 integrated prompt set) |
| tuning/ds4.toml | the ds4 family: policy + tree + 3 rows (sm_61, sm_75, gfx12 - all empty today, cited as such) |
| tuning/glm.toml, tuning/ik2.toml, tuning/hy4.toml, tuning/ling.toml, tuning/mm3.toml | policy + tree, no rows (no arch-default table exists for these families; noted in-file) |
| tools/tuning_schema.py | the loader + schema check (settings_schema.py's contract: load() raises TuningError carrying every problem; CLI checks all seven, exit 1 on any) |
| tools/test_tuning_tomls.py | the equality test: 27 tests, CPU only, discovered by the CI's `unittest discover -s tools` |

Commits (this branch, on top of int-14b):

1. c60d7dcd8a - step 1: the seven tuning/<family>.toml files.
2. 99f20cff49 - step 2: tools/tuning_schema.py.
3. 0991b2dc72 - step 1 fix: nv.c60's pattn_sm60 adjuster (found by step 3's test) + one quoting style.
4. bd553314ce - step 3: tools/test_tuning_tomls.py.
5. (this report) - step 4.

## Schema (what a family file carries)

`schema = 1`, `family`, `[policy]` (answer_reserve_cells, recent_s - each citing D-001 / D-027 and
the generator's lines), `[[class]]` x25 (id, match, tuning_parent, arch_specific, tuning_cut,
adjusters, `[class.capabilities]` with ALL TWELVE of CFG-5's capabilities declared - the
declaration is the class's own, never inherited), and `[[row]]` xN (arch, class, off_switch,
when, source `file:lines`, note, `[row.values]` under their SAGUARO_* names - the renaming is
P6 item 5's names.csv classification).

The class tree is hardware (CFG-5), so it is identical in all seven files - emitted from one data
set (scratch/gen_tomls.py, not committed) and pinned identical in all seven by the test, and
against the compiled generator's ARCH_CLASSES / ARCH_CUTS / ARCH_ADJUSTERS. The plan's wording
attaches the class tree to every family file; that reading is followed literally (seven copies,
test-pinned), which a later refactor could collapse into one shared file if Ken prefers.

Parent chains (tuning values flow down; capabilities never do): NVIDIA linear Pascal->Turing->
Ampere->Ada->Hopper->Blackwell (nv.c61 cuts fp16 from nv.c60 - CFG-5's own example); AMD's RDNA
lineage chained (rdna2<-rdna3<-rdna35<-rdna4) with gcn5 and cdna roots of their own; Apple
M1<-M2<-M3/M4; the CPU feature accumulations (avx1<-avx2<-avx512<-avx512vnni, neon<-dotprod<-
i8mm). A root's parent is "" - the backend generic, where ARCH 4.1's resolve order ends.
arch_specific true only on the two `a` classes (nv.c90a, nv.c100a). The chains are a judgement
call where CFG-5 names no lineage (open question 2 below).

## Per family: what moved, what stays compiled and why

### qfn - 7 rows moved, values verbatim, source lines cited

| Row (arch) | Class | Source cited | Values |
|---|---|---|---|
| sm_86 | nv.c80 | engines/qfn/src/core/nv_defaults.cpp:21-35 | 9 switches (ADAPT_NOWAIT, ADAPT_LAG, CPU_IQ_ALL_EXACT1, SIDE_MIXER, ATTN_DAILY, GR_UP75, GU_SWIGLU, QSA_ROWS, B6_MMVQ_ROWS) |
| sm_75 | nv.c75 | engines/qfn/src/core/nv_defaults.cpp:36-55 | 9 switches (the T4 table, incl. KQ_SPLIT, EXPERT_V2K, SM75_Q8ROWS1, MMQ_DIRECT) |
| sm_60 | nv.c60 | engines/qfn/src/core/nv_defaults.cpp:56-68 | 8 switches (incl. FUSE_WAIT, FUSE_DECODE, PATTN_SM60) |
| sm_61 | nv.c61 | engines/qfn/src/core/nv_defaults.cpp:69-107 | 6 switches (PATTN_SM60, DENSE_F32, KQ_SPLIT, EXPERT_V2K, SM75_Q8ROWS1, SM61_EXPERT_GRP) |
| gfx1200/gfx1201 | amd.rdna4 | engines/qfn/src/core/arch_defaults.cpp:14-47 | 6 switches (the gfx1151 prompt half + Q8_PACKED; the batch-stack rows stay out per the 12-13 mortar crash note) |
| gfx1151 | amd.rdna35 | engines/qfn/src/core/arch_defaults.cpp:49-76 | 19 switches (the Aurora-measured table, TOPK_REG_MIN_BLOCKS = 4096 included) |
| gfx1103 | amd.rdna3 | engines/qfn/src/core/arch_defaults.cpp:84-91,105-124 | 5 switches (the integrated 780M prompt set; when = "integrated, not windows" - the default-on ruling of arch_defaults.hpp:28-32) |

Each row also carries its table's off switch (SAGUARO_SM86_PERF, SAGUARO_SM75_STACK,
SAGUARO_SM60_PERF, SAGUARO_SM61_DEFAULTS, SAGUARO_GFX12_DEFAULTS, SAGUARO_GFX1151_DEFAULTS,
SAGUARO_IGPU_PROMPT_SET). The test re-parses the cited C++ and compares pair by pair, and checks
every cited line range covers the pairs it cites.

Stays compiled in qfn, and why:

- nv_defaults.cpp:138-157's apply_spec_adapt_default (SAGUARO_SPEC_ADAPT_EVERY=2,
  SAGUARO_SPEC_ADAPT_WARM=200 on sm_86): opt-in, not a default - it fires only with
  SAGUARO_SPEC_ADAPT_SM86=1, which no production config sets today; a row would misrepresent it.
- The exact-cc matching itself (mj == 8 && mn == 6 etc., ARCH 4's "an sm_87 or sm_89 card gets
  nothing"): the rows keep the exact arch in their `arch` field so the move is faithful; deleting
  the matching is P6 item 6 (p6-arch-rows owns arch_defaults.cpp/nv_defaults.cpp - untouched here).
- The igpu UMA-arena default (arch_defaults.cpp:93-103): a memory-layout behaviour, not a tuning
  value (the header itself says "NOT a default" for the arena pin); it belongs to the planner/
  memory side (P3), not the tuning table.
- The policy constants that are not per-family (rank weights, aging, resume grace, legacy class
  ranks, the give-way order): they live once in the compiled generator (tools/gen_tuning_table.py
  -> the committed header) and are pinned there by tools/test_gen_tuning_table.py; duplicating
  them per family would create seven drift surfaces for one value. The per-family copies that DO
  exist today (answer_reserve, recent_s) moved.

### ds4 - 3 rows, all empty today, cited as such

sm_61 (SAGUARO_DS4_SM61_DEFAULTS, ds4_arch_defaults.cpp:35-49), sm_75
(SAGUARO_DS4_SM75_DEFAULTS, :50-61), gfx1200/gfx1201 (SAGUARO_DS4_GFX12_DEFAULTS, :65-78): each
cited table is empty - the source says why (no tensor-core switch exists on sm_61; the sm_75 and
gfx12 candidates are unmeasured per arch or already on by default in ds4_kernels.cu). The rows
carry the emptiness and the candidates' provenance in their notes; the test re-parses the branches
and pins them empty, so a row joins only with a measured value (D-005: "tuned values must be real
defaults"). Stays compiled: the candidates themselves (SAGUARO_DS4_INDEX_TC_*, ATTN_V7_T4,
ROUTE_FUSE family) - they are pending card measurements, not defaults.

### glm, ik2, hy4, ling, mm3 - nothing moved; nothing to move yet

No arch-default table exists for these families today: their kernel choice is compile-time
(the `#if defined(__gfx...)` / cc guards inside src/kernels/cuda/glm_*.cu, src/ik2, src/hy4,
src/ling, src/mm3), not an env-injected default - the test pins the absence (no
`*<family>*default*` source under src/ or engines/). Their files carry the policy values and the
tree, and a note: rows arrive by calibration (CFG-6, `saguaro calibrate`) and reviewed promotion
(D-005), or with the P7 per-engine ports. Stays compiled: everything - there is no compiled
default table in these engines to move.

### ernie - not in the plan's list (open question 1)

ARCH 17's table and the compiled generator's FAMILIES carry eight families (ERNIE-5.5 its own,
riding the ds4 engine); PLAN-p6-tuning-tomls.md names seven. The seven files exist as the plan
lists; the test pins that they are a subset of the compiled table's families. If ERNIE deserves
its own file (it diverges from DS4 - its own family per ARCH 17), it is one more emission from
the same data set.

## The loader + schema check (tools/tuning_schema.py)

settings_schema.py's contract: `load(family)` parses tuning/<family>.toml and raises TuningError
carrying every problem; `check_all()` reports per family; the CLI
(`python3 tools/tuning_schema.py [families...]`) checks the plan's seven - exit 0 with a clean
line per file, exit 1 naming every problem. Checks: schema = 1; family matches the file name;
top-level keys closed; [policy] exactly {answer_reserve_cells > 0, recent_s > 0}; the tree carries
all 25 CFG-5 classes, unique, with string match/tuning_parent, bool arch_specific, list
tuning_cut/adjusters, and [class.capabilities] holding ALL TWELVE capability names and nothing
else (a missing or extra name is a problem - the declaration is the class's own); tuning_parent
chains must not cycle; every [[row]] names one of the file's classes, cites file:lines, carries a
SAGUARO_* off switch, and its values are numbers or bools (an exact choice, CFG-6) - an empty
values table is valid. Verified: all seven clean; the four negative probes (missing class, missing
capability, string value, parent cycle) each reported.

## Tests run and their results

Run one at a time, CPU only (the plan's named test module; nothing else was run):

- `python3 tools/tuning_schema.py` - rc 0, all seven files clean (qfn 7 rows, ds4 3, the rest 0).
- `python3 -m unittest tools.test_tuning_tomls` - **27 tests, OK** (SchemaTests 4, ClassTreeTests
  13, PolicyTests 1, QfnRowTests 4, Ds4RowTests 2, NoTableFamilyTests 2, NoBehaviourChangeTests 1).
  The row tests RE-PARSE the cited C++ (nv_defaults.cpp, arch_defaults.cpp, ds4_arch_defaults.cpp)
  and compare every value pair, off switch and cited line range; the policy tests compare against
  the compiled generator's constants AND the committed header's kAnswerReserve/kRecentS; the
  behaviour-change test scans src/, engines/, serve/, include/ - no file names a
  tuning/<family>.toml, so nothing reads the files yet.

The test found two defects in step 1's emission, both fixed before the final green run: nv.c60's
missing pattn_sm60 adjuster (fix commit 0991b2dc72) and the gfx1103 row's off-switch slice
selection in the test itself (SAGUARO_IGPU_PROMPT_SET is read by igpu_prompt_set_enabled, the
row's first cited range - the test now checks it there).

Not run (the plan names no other module; adjacent pins were checked by grep instead):
test_gen_tuning_table.py's header scan looks for the literal "tuning_table_generated" under
tools/ - the new files carry 0 occurrences (grep-verified), so its "nothing reads the header yet"
pin is unaffected; check_env_ban.py scans .py files for SAGUARO_* read shapes - the new Python
carries no getenv/environ read (grep-verified), and the TOML files are not scanned.

## GPU tests owed to the manager

None from this item: everything here is CPU-only Python and data (no binary was built or run).
The card-side work of P6 belongs to its other items and is NOT done here: the CFG-7 completeness
test's build matrix (CUDA sm_60..current, HIP gfx9/10/11/12, Metal) and the fake-device resolves
(sm_86/89 complete row; sm_100 no wgmma kernel) are items 3/7; the kernel-variant registry that
would consume these rows' `class`/`arch` keys is item 3; the arch-table row conversion is item 6
(p6-arch-rows). When those land, the card hosts (mangonel/mortar/Paul/the Mac) owe the usual gate
rounds - nothing in this item changes a running engine.

## Open questions

1. **ERNIE's file.** The plan names seven families; ARCH 17 / the compiled table carry eight
   (ERNIE its own family on the ds4 engine). One more emission from the same data set if Ken
   wants tuning/ernie.toml.
2. **The parent chains.** CFG-5 names the classes and the one documented cut (sm_61's fp16) but
   no lineages. The chains used (NVIDIA linear; AMD's RDNA chained with gcn5/cdna as roots;
   Apple and the CPU accumulations) are a judgement call - they carry tuning values only and no
   values flow yet, so nothing depends on them until calibration fills rows; a reviewed correction
   is a one-line edit per class plus the test's cut/adjuster pins.
3. **Capability declarations without in-tree evidence.** Most declarations cite a source (dp4a's
   6.1 note, the WMMA lists, ARCH 4.1's non-inheritance lines, the sm_75+ int8 note, the Metal and
   CPU kernels). Three rest on hardware knowledge the tree does not state: fp8 on nv.c120
   (Blackwell consumer), simdgroup_mm on apple7/apple8 (the tree's kernels use the ops
   unconditionally, but per-chip availability is not documented in-tree), and dp4a on
   x86.avx512vnni / arm.dotprod / mma_i8 on arm.i8mm (the ISA-role mapping). The CFG-7
   completeness test (P6 item 7) and a card pass are the right place to confirm or cut them.
4. **smem_kb / regs.** ARCH 4.1's Capabilities struct also carries per-class smem_kb and regs
   (ints); CFG-5's capability vocabulary is the twelve bools and the plan asks for "capabilities
   declared per class", so the ints are not declared. They arrive with the kernel registry
   (item 3), where CFG-7's "every field set and in range" can pin them.
5. **tuning_abi.** CFG-6's profile validity hash waits for the kernel-variant ids and the
   exact-choice field definitions (the generator's own note); nothing here mints it.
6. **p6-arch-rows' PLAN.md.** PLAN-p6-tuning-tomls.md says to copy plans/q1/p6-arch-rows/PLAN.md
   to ref/ - that path is not in this worktree and reading outside it is refused, so the copy
   could not be made and the coordination was done from ref/ alone: arch_defaults.cpp and
   nv_defaults.cpp are untouched (they own those files' rows); the qfn rows keep the exact-cc
   `arch` keys so item 6's matching removal has the mapping to convert.
7. **The seven copies of the tree.** Emitted identically and test-pinned identical; if the
   resolver (P3) prefers one shared classes file over seven copies, the collapse is mechanical.

## Rules checked

CFG-5 (classes, declared-not-inherited capabilities, the cut, adjusters, `a` kernels), CFG-6
(exact choices, promotion is a reviewed edit), D-005 (tuned values are real defaults - the empty
ds4 rows stay empty), D-001/D-027 (the per-family policy values moved with their decisions),
ARCH 4/4.1 (the layer model, the resolve order's end, the struct's fields), the plan's
"No behaviour change" (pinned by a test that scans the trees). No GPU, no engine, no nvidia-smi;
no CUDA/HIP binary built or run; no path outside the worktree; scratch/ only for temp work;
named-path commits, no git add -A; no cd, no stash; no sub-agents; no questions asked;
serve/qfn_engine.py untouched; no attribution lines.
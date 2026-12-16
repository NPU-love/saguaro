# p2-tuning-gen - REPORT

**1.4 P2 item 7 (P2a)** (`ref/PLAN-migration.md:161-162`): the tuning-table generator with the policy
constants (`answer_reserve`, `recent_s`, rank weights, `age_step_s`, the give-way order).  Both plan
deliverables landed, one commit each: the generator + the table it emits `70faf13921`, the pin `5aa15d7e0d`.
CPU-only: no GPU, no CUDA/HIP binary, no engine, no `nvidia-smi`; no behaviour change - the engines don't
read the table yet (the plan's own words), and a test pins that until P3 wires it on purpose.

## What changed

- **`tools/gen_tuning_table.py`** (new, 317 lines) - the generator, one source file.  It holds the
  compiled table's source data - one constant per decision, each citing the rule it carries - and emits
  the table as one generated header.  CLI in `tools/gen_env_switch_table.py`'s shape: writes the header,
  `--check` exits 1 while the header is not what the generator gives.
- **`include/saguaro/config/tuning_table_generated.hpp`** (new, generated, 166 lines) - the compiled
  table: the policy constants and the per-arch rows, in `saguaro::config` (ARCH 4.1's namespace), with
  every constant's rule cited next to it.  Nothing includes it yet; no build file touched.
- **`tools/test_gen_tuning_table.py`** (new, 238 lines) - 17 CPU tests; the plan's "a test that pins the
  give-way order" (D-002: "a test pins the order"; MEM-7: "The order is pinned by a test; changing it
  needs Ken"), plus every constant against its reference and the generator's own contract.
- **`REPORT-p2-tuning-gen.md`** - this report, force-added past the shared `info/exclude` that names
  `REPORT-*.md`, the house way.

`serve/`, `setup.py`, `saguaro.py`, the engines, `serve/qfn_engine.py` and every build file are
untouched.  `PLAN-p2-tuning-gen.md` and `ref/` stay untracked (the shared exclude); `scratch/` is
gitignored.

## The compiled table

The policy constants (all compiled, none a user setting - D-018):

| constant | value | rule |
|---|---|---|
| `kAnswerReserve` | 32768 cells, per family, for ARCH 17's eight families (qfn, ds4, ernie, glm, mm3, hy4, ik2, ling) | D-001 ("answer_reserve 32K, compiled per family"), ARCH 3/5.4 |
| `kRecentS` | 120.0 s, ONE value for all families | D-027/r2-Q10, MEM-7 - see the open question below |
| `kRankWeight[0..9]` | w(r) = 2^((r-5)/2); rank 5 = 1, rank 9 = 4, rank 1 = 0.25; rank 0 idle-only, weight unused | D-018/r2-Q1, SCHED-6, ARCH 7 RankPolicy |
| `kAgeStepS` / `kAgeCap` / `kRankCap` | 60 s / +3 / 9; rank 0 never ages; effective rank for admission order only, base rank after admission | SCHED-5, D-018, D-032/rv-Q3 |
| `kResumeGraceS` | 30 s anti-thrash grace after a resume | D-032/rv-Q3, SCHED-9 |
| `kDefaultRank` | 5 | D-018, D-035 |
| `kLegacyClassRanks` | low -> 2, normal -> 5, high -> 8 | D-018/r2-Q1, D-035/rv-Q6 |
| `kGiveWayOrder` | MEM-7's nine steps, first to last (below) | MEM-7, D-002 |

The give-way order as emitted (ids are the stable keys the broker will carry):

| # | id | step (MEM-7's wording) |
|---|---|---|
| 1 | `saved_ram_copies` | RAM copies of conversations already saved to disk |
| 2 | `page_cache` | page cache of weight files |
| 3 | `idle_vram_old` | VRAM of conversations idle longer than recent_s, moved to RAM |
| 4 | `ple_rows` | PLE rows |
| 5 | `expert_ram_tier` | expert RAM tier, coldest first |
| 6 | `idle_vram_recent` | VRAM of conversations that finished a turn within recent_s (an agent between tool calls), moved to RAM |
| 7 | `expert_vram_cache` | expert VRAM cache, coldest first, down to the staging ring |
| 8 | `lower_rank_pause` | running conversations of lower BASE rank are paused (SCHED-9) |
| 9 | `deadlock_break` | the equal-rank deadlock break (SCHED-9a) |

The header carries the order's side rules beside it: ranks 3 and 6 split by `recent_s` (ARCH 5.3), cost
only breaks ties inside a rank, one log line per give (`mem.give{...}`), the write rule (RAM copies not
yet on disk are written first, then count as (1)), the vision loan counts in (7) between encodes and is
the MEM-5 exception during one (D-031/rv-Q2), and steps (8)/(9) pause rather than give (SCHED-9,
SCHED-9a; D-030).  D-002's "~60 s" window is noted as superseded by D-027.

The per-arch rows: CFG-5's 25 capability classes as the row keys (capabilities declared per class and
never inherited; the parent link carries TUNING values only), sm_61's FP16 cut (CFG-5's example: FP16
runs at 1/64 rate on sm_61), and the three adjusters ARCH 4.1 names (`nv.c60.pattn_sm60`,
`nv.c61.expert_grp`, `amd.rdna4.q8_packed`).  **No tuning values**: values arrive by calibration
(CFG-6, `saguaro calibrate`) and reviewed promotion (D-005: "tuned values must be real defaults");
inventing numbers today would violate exactly that.  The resolve order and the (arch/class, family,
quant, topology) row keys land with the resolver (P3).

## The pin (the plan's test)

`tools/test_gen_tuning_table.py`, 17 tests in four groups:

- **Give-way order** (4): the test carries its own copy of MEM-7's nine steps - rank, id, wording - so
  the pin survives a change of the generator's data; ranks 1..9 in order; ids unique; and the committed
  header's `kGiveWayOrder` block is parsed (adjacent string literals joined back) and compared entry by
  entry, so the artifact is pinned too.
- **Policy constants** (7): each constant above against its reference, in the generator's data AND in
  the committed header - including `recent_s`'s provenance: a test parses
  `src/ds4/ds4_main.cpp:2804-2807`'s `SAGUARO_DS4_ELASTIC_HOLD_S` default and requires it to equal
  `recent_s`, so the D-027 fold cannot drift silently - if DS4's hold changes, the test fails and
  `recent_s` gets re-derived.
- **Per-arch rows** (2): CFG-5's 25 classes in the spec's order; the cut and the adjusters, each naming
  a real class.
- **The generator's contract** (4): `--check` exits 0; `render()` is the committed header byte for
  byte; the GENERATED banner/pragma/namespace are there; and nothing in `src/`, `engines/`, `serve/`,
  `tools/`, `include/` names the header but the generator, the test and the header itself - the plan's
  "No behaviour change: the engines don't read it yet", pinned until P3 wires it on purpose.

## Tests run and their results

All CPU-only, `/opt/llm/saguaro/.venv/bin/python`, no GPU, no engine.  Per the plan, only the module the
plan names was run, once:

| command | result |
|---|---|
| `python -m unittest tools.test_gen_tuning_table -v` | **Ran 17 tests in 0.230s - OK** |
| `python3 tools/gen_tuning_table.py --check` | exit 0 (the committed header is what the generator gives) |
| `python3 tools/gen_tuning_table.py` | wrote the header: 9 give-way steps, 25 arch classes, 8 families |
| `python -m py_compile tools/gen_tuning_table.py tools/test_gen_tuning_table.py` | clean |
| `g++ -std=c++20 -Wall -Wextra -Iinclude` on a scratch TU including the header (`scratch/p2-tuning-gen/tu.cpp`) | clean; built and run: rank 1 first, `kRecentS == 120.0`, `kRankWeight[5] == 1.0` - the constants initialize |
| mutation check (`scratch/p2-tuning-gen/mutation_check.py`, no tracked file touched) | all four bites: a reordered order in the data fails the data pin; a swapped header is caught by the parse+compare; a changed weight parses out unequal; tampered data renders a different header |

## Rules checked

- **MEM-7 / D-002** (the give-way table): the nine steps compiled first to last in MEM-7's wording, the
  order pinned by a test (the plan's deliverable), the side rules (recency split at 3/6, cost breaks ties
  only, one log line per give, the write rule, the vision-loan note, steps 8/9 pause) carried beside the
  table; "changing it needs Ken" is what the pin enforces.
- **D-001** (`answer_reserve`): 32K cells, compiled per family, ARCH 17's eight families; the claim shape
  (ARCH 5.4) cited.
- **D-027 / r2-Q10** (`recent_s`): ONE compiled value for all families; DS4's 120 s folds in (the fold
  pinned against the source); D-002's "~60 s" noted as superseded; the `saguaro_return_after_give_total`
  counter's 2 x window noted.
- **D-018 / r2-Q1, SCHED-5, SCHED-6** (the rank policy): weights w(r) = 2^((r-5)/2) with SCHED-6's named
  values; aging +1 per 60 s capped at +3 and at 9, rank 0 never ages; default rank 5; the old classes
  2/5/8; "weights and aging live in the compiled tuning table, not a user setting" honoured - nothing
  here is a setting.
- **D-032 / rv-Q3**: the effective rank is admission-only, base rank after admission; the 30 s
  anti-thrash resume grace.
- **D-004** (ranks 0-9, rank 0 idle-only), **D-035 / rv-Q6** (the client-may-lower rule and the old-class
  map cited beside the table).
- **CFG-5** (classes): the 25 capability classes as row keys; capabilities declared per class and never
  inherited; the parent link carries TUNING values only; the sm_61 FP16 cut; unknown newer cards take
  the generic path, cited.
- **D-005 / CFG-6** (values and profiles): no tuned value is invented - values wait for calibration and
  reviewed promotion; `tuning_abi` waits for the kernel-variant ids and field definitions (hashing
  nothing would mint a constant that looks real).
- **D-030 / D-031** (steps 9 and 7's side rules): cited beside the table.
- **BLD-1** (generated files): the GENERATED banner, the regeneration command and the `--check` mode in
  the house shape; the build-time DEPENDS wiring lands with P3's first include.
- **The plan's own rules**: no behaviour change (nothing reads the header; a test pins it), one source
  file for the generator, a test that pins the give-way order, no GPU.

## GPU tests left to the manager

**None owed.**  This branch adds two `tools/` modules and one generated header; no engine, server,
setup or GPU code changed, nothing was built with CUDA/HIP, and no card was touched.  The CPU checks
above are the full verification.  (For the record: the g++ run above is a CPU host compile of a
plain C++ header - no device code.)

## Open questions

1. **`recent_s` is provisional at 120 s.**  D-027 wants the rounded ~p90 of measured real agent gaps
   (PLAN-migration P0 item 6); the numbers do not exist yet - the `tools/measure/agent_gaps.py` lineage
   refuses today's production logs (no conversation identity, `turn_log` off) and waits for a tagged
   production build, and that tool is not on this branch.  Until then the compiled value is DS4's 120 s
   hold folded in, exactly as D-027 permits, and the test pins the fold's source.  When the measurement
   lands: a DECISIONS entry (P0 item 6's ask), then one constant + a regeneration here - the pin keeps
   validating the provenance until then.
2. **The plan cites "Q11" among the DECISIONS references, and DECISIONS.md has no Q11.**  Q11 appears
   only in `ref/SPEC-saguaro.md` as the DECIDED source of PERF-1/3/4/5 - the performance floors, which
   D-011 makes gate measurements and perf-ledger goals ("never gates"), not tuning-table constants;
   nothing from Q11 was folded in.  The round-1 decision files (DECISIONS-ken-round1.md, where a Q11
   could live) are not in this worktree's `ref/`.  Flagging in case the plan meant a different question.
3. **`idle_grace_s`** (ARCH 7's RankPolicy sketch) has no documented value or rule anywhere in `ref/`;
   it is not emitted rather than invented.  It needs a decision before P3's RankPolicy consumer lands.
4. **The tuning-parent chain** is not emitted: no `ref/` document gives the full class tree, so only the
   documented facts are carried (sm_61's FP16 cut, the three adjusters).  The chain and the resolve()
   walk (ARCH 4.1) land with P3's resolver and the class table.
5. **The CPU class names are fully qualified** (`x86.avx2`, `x86.avx512vnni`, `arm.dotprod`,
   `arm.i8mm`): CFG-5 writes them with the vendor prefix elided ("`x86.avx1`, `avx2`, `avx512`,
   `avx512vnni`; `arm.neon`, `dotprod`, `i8mm`"); the generator's comment records the reading.
6. **Deliberately not in the table**: the per-client rank defaults (opencode 2, Hermes 4, browser 5 -
   D-035) are the server's rank-source policy (ARCH 7 "The rank's source"), not compiled tuning
   constants; the drafting-method rows (DRAFT-1/D-010: exact match vs rejection by temperature band)
   have no decided bands yet; `tuning_abi` waits for the kernel registry (item above).
7. **P3 wires the table** (`ref/PLAN-migration.md:183-187`): claims with `answer_reserve` (item 1), the
   broker over the give-way table (item 2), evictables idle by `recent_s` (item 3).  The inertness test
   fails the day something reads the header outside that wiring - which is the point: P3's first include
   updates the pin on purpose.
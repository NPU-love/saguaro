# FIX-REPORT - p7-prep-ds4: the REVIEW-RESULT.md fixes (FIX-FIRST)

Every finding in `REVIEW-RESULT.md` - B1 and N1-N10 - addressed: eight fixed across three commits
(`74eaf8d154` B1 + N1-N5, `d7f1432121` N7/N8, `8aaf2a1c21` N6 + the report's counts), two need no
action (N9/N10, disclosures the review itself verified). Each fix below was re-verified against this
tree before it was made; the commands are listed so the manager can re-run them. No code changed -
the diff is three markdown files. No GPU, no engine, no `nvidia-smi`, no build; the plan
(`PLAN-p7-prep-ds4.md`) is design-only and names no test module, so no test was run (the only
execution was the design's read-only pin, `scratch/coverage.py`, rc 0).

## B1 (blocking) - the inventory missed 20 runtime-read names: fixed (`74eaf8d154`)

**What was wrong** (the review's finding, re-verified): the inventory was built from full-prefix
literals plus direct `saguaro_env("DS4_...")` calls only, so every `DS4_*` literal read through a
wrapper was missed - 20 behaviour-changing names carried no verdict, the design's completeness
claim ("every runtime-read name (394) lands in exactly one verdict") was false, and the pin
(`scratch/coverage.py`) was one-directional: it checked inventory-names-are-in-the-design, never
that the inventory covers what the engine actually reads.

**What changed:**

- Inventory (`scratch/ds4_switches_all.txt`): 394 -> 417 names = 416 runtime-read (410 engine-source
  + 3 kernel-library + 3 serve) + `HIP_VMM` (a configure-time definition, N2).
- All 20 flagged names classified, each at its verified read site:
  - the 11 `STORE_*` (ds4_model.cu:9822-9903, via `store_env` :9802) -> the 3b "RAM store,
    --ssd-cache" family, 2 -> 13 names (the planner's RAM-tier sizing; the policy a Residency row);
  - `UMA_FREE` (:148) / `UMA_HEADROOM_GIB` (:154, via the `env` alias :147) -> joined the 3a
    APU_DEDICATED_GB/COMMIT_CAP_GB row (the planner's capacity model; docs/SETTINGS.md:1959-1960);
  - `Q8_SHARE` (ds4_gguf.cu:1477, via `q8_env` :1458) -> the 3b kernel/quant picks, 61 -> 62;
  - `PREFETCH_SLOTS/MAX/RANK/LOG` (:15572-15575, via the `envi` lambda :15568) -> the 3b prefetch
    family;
  - `ELASTIC_HYST_MB` (:12073) / `ELASTIC_TAKE_STEP_MB` (:12062, via `el_env_mb` :11348) -> new 3a
    rows (the give-back hysteresis becomes a compiled constant of Broker::settle; the take step dies
    with el_take as Residency's quiet-point release);
  - `HELPER_RECENT_NEED/_WIN/_FILLS` - beyond the review's 20, disclosed below -> the 3b prefetch
    family, 25 -> 32.
- Counts: 3a 123 -> 127, 3b 271 -> 290; 127 + 290 = 417.
- The pin is two-directional (`scratch/coverage.py`, rc 0): (1) every name the engine reads - every
  read shape - is in the inventory (the direction the old pin lacked); (2) every inventory name is
  mentioned in the design; (3) every 3a name is an inventory name (no typos); (4) 3a/3b disjoint and
  their union is the inventory exactly. The engine's reads come from a new extractor,
  `scratch/extract_engine_reads.py` -> `scratch/engine_reads_all.txt` (410 names), covering: the
  full-prefix and direct literals; the wrappers (`env` alias, `cs_env` - the one that prepends the
  prefix itself, ds4_model.cu:2649-2651 - `store_env`, `q8_env`, the `envi`/`el_env_mb` lambdas, the
  `env_f`/`env_tri`/`env_num`/`env_count`/`env_on`/`one_gpu_or` family); and the three dynamic
  shapes, each asserted by site: SLOT_RAM_GB read through a variable (ds4_main.cpp:1069),
  NO_HUGEPAGES in an array loop (ds4_os.hpp:570-571), the helper Knob loop (below).

**Beyond the review - disclosure.** The review's own all-shapes extraction found 407 engine reads;
the true number is 410. Three names - `HELPER_RECENT_NEED`, `HELPER_RECENT_WIN`,
`HELPER_RECENT_FILLS` - are read through `saguaro_env(k.name)` in the helper Knob loop
(ds4_model.cu:17554-17559; the Knob table at the loop's head carries the short literals), guarded at
:17497-17499 (any of the four set without `DS4_HELPER` is a startup error), with `helper_parse`
called at :4523 and the values driving the recent slots at :18017-18035; documented at
docs/SETTINGS.md:1732-1734. A literal-site extraction misses them because the read passes a
variable; the design's first pass had misfiled them as "documented but not read", and the review's
N5 repeated that filing. So the review's 413 runtime-read names become 416 (407 -> 410 engine), and
the trio joins the prefetch family's verdict.

**Verification** (read-only, this worktree):

- `python3 scratch/coverage.py` -> rc 0: "inventory: 417 | engine reads (all shapes): 410 | 3a: 127
  | 3b: 290 | 3a+3b: 417".
- `sed -n '17552,17560p' src/ds4/ds4_model.cu` -> the Knob loop and its `saguaro_env(k.name)` read;
  `sed -n '17495,17500p'` -> the guard; `sed -n '4523p'` -> the `helper_parse` call.
- `git grep -n "HELPER_RECENT_NEED" -- src/ds4/ds4_model.cu docs/SETTINGS.md` -> the guard table,
  the Knob table, the docs rows.
- Each of the review's 20 read sites re-checked in place before classifying (the `store_env` block
  :9822-9903, `env` :147-154, `q8_env` ds4_gguf.cu:1477, `envi` :15572-15575, `el_env_mb`
  :12062/:12073).

## N1 (stale 3b header) - fixed (`74eaf8d154`)

The 3b header's "268 names" (the pre-394 figure the earlier fix-up commit missed) -> "290 names",
with the corrected family sum in the counts paragraph (copy 18 + prefetch 32 + engram 9 + comm 20 +
stream 24 + lane 13 + flow 12 + helper 6 + load 15 + store 13 + misc 13 + arch 16 + kernel 62 +
debug 37 = 290).

## N2 (HIP_VMM miscounted as a runtime read) - fixed (`74eaf8d154`)

`HIP_VMM` dropped from the runtime-read count: a configure-time compile definition
(CMakeLists.txt:1094, `target_compile_definitions(maya-ds4 PRIVATE SAGUARO_DS4_HIP_VMM=1)`),
consumed only via `#elif defined` (ds4_elastic.hpp:343). It stays in the inventory (417) with its
comm-family verdict; the section 3 intro and the comm row now say what it is. The runtime-read set
is 416.

## N3 (RESTORE_TAIL attribution) - fixed (`74eaf8d154`)

RESTORE_TAIL reattributed: the engine mentions it only in comments (ds4_main.cpp:709,
ds4_marks.hpp:73); its reader is the serve stack - `restore_point_settings` reads RESTORE_POINTS +
RESTORE_TAIL (serve/server.py:1593-1601, the reads on :1601). The 3a row now says the deletion
migrates that serve-side reader, not engine code; the serve count 2 -> 3. (RESTORE_TAIL_AUTO /
RESTORE_KEEP_EARLY remain the engine's reads, ds4_main.cpp:1886.)

## N4 (serve touchpoints undercounted) - fixed (`74eaf8d154`)

The section 3 intro now names every serve-side touchpoint: the RESTORE_POINTS/RESTORE_TAIL reader
(server.py:1593-1601 + the SERVER_ENV list :11424); the STREAM_WIN/LAND #1120 warning
(server.py:11446-11457); and qfn_engine.py setting SLOT_KEEP/SLOT_GB/SLOT_DIR when it spawns the
engine (:4635-4639) - with the generated-file rule: a port change there goes through its source +
the generator (neither is in this tree; the file self-declares its source). The SLOT_DIR,
RESTORE_POINTS and RESTORE_TAIL 3a rows carry the same notes.

## N5 (tree-wide tally wrong) - fixed (`74eaf8d154`)

Redone: 432 distinct full-prefix strings (`git grep -ohE 'SAGUARO_DS4_[A-Z0-9_]+'` over tracked
files, the command stated in the design) = 414 of the inventory's 417 - three names (ELASTIC_HYST_MB,
ELASTIC_TAKE_STEP_MB, PREFETCH_LOG) carry no full-prefix literal, only the short form through a
wrapper - + 18 outside: 11 setup/docs/test names (DRAFTER, BENCH_EXPERTS, BENCH_TOKENS,
ATTN_TEST_EXTREME, PARK_GB, IQ2V/IQ3V/IQ4V/IQ_Q4X/Q4XV/IQ_TC_RM), EXL3_NT2 (docs-only), and 6 parse
artifacts (the SAGUARO_DS4_X placeholder server.py:3732, the RESIDENT_* glob serve/test_turbo.py:25,
and the DBG_TAKE_/DISK_SKIP_/ELASTIC_/STORE_ family globs - CHANGELOG.md:612, docs/SETTINGS.md:1259,
the design's own deletion lists). Reconciliation with the review's 433/39: the review's token set
also counts the bare `SAGUARO_DS4_` (this redo's regex needs 1+ name chars -> 432), and files the 17
literal-carrying missed names outside (they are now inside the inventory -> inside the 414); its
"14 setup/docs/test names" included the HELPER_RECENT trio (now inventory -> 11 outside). 39 - 17 -
3 - 1 = 18.

## N6 (report: ds4_slots.hpp line count) - fixed (`8aaf2a1c21`)

`ds4_slots.hpp` (950) -> (162) (`wc -l src/ds4/ds4_slots.hpp`). The other figures on the same report
line re-verified while there: ds4_main.cpp 6,015, ds4_model.cu 29,816, ds4_elastic.hpp 833,
tuning/ds4.toml 631 - all correct.

## N7 (citation nits) - fixed (`d7f1432121`)

Four citations, each re-verified against the tree:

- Solo loop: `while (!multi)` opens at ds4_main.cpp:2391 and its closing brace is at :2589 (:2590
  starts the multi-conversation comment), so the old 2394-2598 was off at both ends -> 2391-2589 in
  both design cites (piece 19's row, U4's text) and in the report's open question 7.
- `Model::drafter()` is ref/ARCH-saguaro.md:305 (:304 is the decode pure virtual) -> piece 15's
  "ARCH 3:304" -> 305.
- R4's binding glob: the files are runtime/mem/include/saguaro/mem/binding*.hpp (binding.hpp,
  binding_selftest.hpp, binding_selftest_core.hpp) -> glob corrected, the three files named.
- R10's ARCH 8 quote: :779 is the comment line (QFN kernels/cuda/sampler.cu + core/verify.cpp) with
  no "as-is"; "One sampler replaces >= 8 samplers (A9 2.6)" is at :781; the "as-is" the design
  half-remembered is :774's, about spec/controller.hpp -> the row now quotes :781 and describes
  :779's comment.

## N8 (piece 1's "67 sites" matches nothing) - fixed (`d7f1432121`)

Split into the verified counts: 48 raw call lines (31 `cudaMalloc(` + 17 `cudaHostAlloc(`) and 184
wrapper call lines (150 `dalloc(` + 34 `halloc(`) in ds4_model.cu - 48 + 184 = 232, the review's
call-line tally; ds4_kernels.cu (1) unchanged. Per-token `grep -c` over the file, so either tally
reconciles.

## N9 (disclosed deviation: the report committed) - no action

The review verified the disclosure is accurate and house precedent carries it. This round keeps the
precedent: `FIX-REPORT.md` is committed with `git add -f` - the shared exclude names it, as it names
the report; git's own `check-ignore` output reports which rule does (the exclude file itself was
neither read nor modified, per the original disclosure).

## N10 (observation, the good) - no action

A positive observation; nothing to fix.

## Tests

None - the plan is design-only and names no test module (the run rule: run only the modules the plan
names), and this round changed no code either (three markdown files). The only execution was the
design's read-only pin (`scratch/coverage.py`, rc 0) and the read-only verifications quoted above
(`git grep`, `sed`, `wc`, `grep -c`). No GPU, no engine, no `nvidia-smi`, no build.

## GPU tests owed to the manager

None new this round - the fixes change no code path and add no gate; the review's own check concurs
("None for this diff - design only", the report's list "accurate as a list"). The owed list is
unchanged and lives in `REPORT-p7-prep-ds4.md` ("GPU / card tests owed to the manager (listed, not
run)"), restated here so this file stands alone:

- The clean stamped-build re-measure of both DS4 PERF-3 rows before the port's first A/B (PERF-8):
  mangonel 4xT4 (DS4 1214 + xs2: decode 20.8 / 13.0 / 8.2 per chat at 1/2/4; 8K read 299; 32K read
  470 at 35.2K, drafting off) and mortar RX 9070 XT (17.3 solo / 444 8K / 746 at 35.2K, drafting
  off). ERNIE has no row - its references are ERNIE55.md section 6's field numbers.
- Per unit: GS (stamp/clean); G2 (KL - DS4 <= 1.5x the base-vs-base floor, SPEC:151; ERNIE's
  `ref_ernie55.py` parity - layer 0 to 1e-4, median logits KL 0.008-0.012); G3 (the row above,
  clock-locked, interleaved, 2 loads per arm); decode during a 32K read (the row's own gate, ARCH
  18:1145-1149); GM (VER-4: 200K + max_context + restores + two long + the impossible config + the
  1M from the per-release saved file - CTX-4 pending P7); G4 where behaviour moves (save -> restart
  -> restore, the exit budget, a give-way mid-read, the drafter); the lone-chat speed from every
  origin after U4 deletes the solo loop (SCHED-1/2).
- The quiet-point waits (`saguaro_quiet_wait_seconds`) measured during a read on cards - the take's
  ~0.6 s worst-case estimate (design R2; ARCH 21 lists it pending P3).
- The pointer-table A/B inside U2's G3 on T4 if P2.5 says pointer tables (PERF-7, D-025: > 0.5 %
  goes to Ken).
- The 2xP40 ERNIE case (ERNIE55.md section 6) for E1/E2; Paul P40 idle-only.
- Windows (clang-cl) builds + the Windows support level in docs (the per-engine exit list).
- The ERNIE_RX helper library's CI build (HIP, as today) if E2 ships.

## Commits

| Commit | File | What |
|---|---|---|
| `74eaf8d154` | DESIGN-p7-ds4.md | B1 + N1-N5: the inventory completed (416 runtime-read + HIP_VMM = 417; every read shape; the 20 + the 3 Knob-loop names classified), the counts 127 + 290 = 417, the tally redone (432 = 414 + 18), the pin two-directional, the serve readers named |
| `d7f1432121` | DESIGN-p7-ds4.md | N7/N8: the four citations (solo loop 2391-2589 both places, ARCH 3:305, the binding glob, ARCH 8:781/:779) and piece 1's allocation counts (48 raw + 184 wrapper call lines) |
| `8aaf2a1c21` | REPORT-p7-prep-ds4.md | N6 (ds4_slots.hpp 162) + the counts (417/416/410/127/290/432) + open question 7's cite + the commit table + the "Post-review corrections" section |
| (this commit) | FIX-REPORT.md | this file (`git add -f`; the shared exclude names it) |

Each a named-path `git add` (never `git add -A`); no `Co-Authored-By`, `Claude-Session` or
`Assisted-by` lines.

## Rules checked

Worktree containment (relative paths only; the one absolute path in play is git's own
check-ignore output, as in the original disclosure); no `cd`, no `git stash`, no `pkill -f`/`pgrep
-f`; scratch files only under `scratch/` (gitignored, `.gitignore:22`); no sub-agents; no questions
asked; no GPU/engine/`nvidia-smi`/build; `serve/qfn_engine.py` untouched (its SLOT_DIR setter is
named in the design for the port, per N4); no code, build, test, `ref/`, config, tuning or spec file
changed (`git diff --name-status` over the fix round: the three markdown files, nothing else); no
attribution trailers.
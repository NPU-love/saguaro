# REPORT-p40-thread-leftovers

Plan: PLAN-p40-thread-leftovers.md (1.3.10 small fixes from GitHub issue #4; base saguaro/q1-rel-139 = v1.3.9,
worktree branch saguaro/q1-p40-thread-leftovers). Five numbered items plus one no-code note; each item checked
against the tree first and fixed, or skipped with evidence, per the plan's rule. Three commits (items 1, 3, 5),
two items already fixed in the tree (items 2, 4 - skipped with evidence, no changes, so no commits for them).
No GPU touched: no engine, no CUDA/HIP test binaries, no nvidia-smi load; every test run below is CPU-only, one
module at a time, temp files under scratch/ (gitignored), the PLAN left uncommitted per the shared exclude and
this REPORT force-added past it the house way.

## What changed, per item

### 1. p40_sweep.sh "HOME: unbound variable" under systemd-run - FIXED, commit dc4ed31301

`tools/card_tests/p40_sweep.sh:179` (HEAD's line) was `OUT=${XDG_CACHE_HOME:-$HOME/.cache}/saguaro-sweep/...`
under `set -u -o pipefail`: a systemd-run unit gets neither variable, and the fallback's bare `$HOME` stopped the
sweep before it wrote anything. Reproduced on HEAD's own copy (`env -u HOME -u XDG_CACHE_HOME bash
scratch/p40_sweep_head.sh --report-only` -> "line 179: HOME: unbound variable").

The fix keeps the script's fail-closed style: the default resolves through XDG_CACHE_HOME, else `$HOME/.cache`,
else the passwd database's home directory for this uid (`getent passwd "$(id -u)"` - the same place `$HOME/.cache`
would have pointed); if none resolves, OUT stays empty and a STOP line after the argument loop says so and names
the two ways out (`-p Environment=XDG_CACHE_HOME=<folder>` under systemd-run, or `--out DIR`). `--out` still
wins: it is parsed after the default. Verified: the fixed script under `env -u HOME -u XDG_CACHE_HOME --report-only`
resolves via getent and behaves; `XDG_CACHE_HOME=` set is honoured unchanged; the STOP branch fires with getent/id
unreachable; `bash -n` clean.

Same shape exists at `tools/card_tests/minp_sweep.sh:70` (`OUT=${XDG_CACHE_HOME:-$HOME/.cache}/saguaro-minp/...`)
- NOT touched: the plan names p40_sweep.sh only. A one-line fix is available if the manager wants it (open
questions below).

### 2. Setup finding the models outside the new default folder - ALREADY FIXED, skipped with evidence

Implemented by c0abb07d28 ("setup: find the models outside the default folder before offering a download
(issue #4)", 2026-12-08 - its message names this very report: "the issue #4 tester's 51 GB Qwen4 Q8_0") and
completed by 63c1cdefa5 ("setup find-models: wire the MTP drafter, picture tower and DMTP drafter downloads into
the search (review M1)"); both are ancestors of HEAD (v1.3.9 base).

- `saguaro.py:2837 models_folder()`: --models-dir, else the config's own `installer.models_dir` / `data_dir`'s
  models/, else the default - and `data_folder_note()` says which data folder is used when more than one exists.
- `saguaro.py:2854 config_model_dirs()`: the folders the existing configs' model paths point at (every
  saguaro-<model>.json / maya-<model>.json's installer.models_dir, data_dir/models, files_dir / model_dir /
  gguf_dir / gguf's folder), then every data folder's models/ - existing dirs only, deduplicated.
- `saguaro.py:2896 find_model_on_disk()`: each root tried as a models folder (`root/rel`) and as the folder
  holding the files directly; `whole` skips a truncated copy so a partial download neither is used nor shadows a
  whole one.
- Wired into the Qwen4 setup before any download offer: `qwen4_files_step` (saguaro.py:11638-11645) and
  `qwen4_part_files` for the MTP drafter / picture tower / DMTP parts (saguaro.py:11601-11611), both saying
  "already on disk - used from <folder> (no download)" - the folder it uses is said.
- Pinned by `tools/test_setup_find_models.py` - run as evidence: 19 tests OK (CPU only, temp dirs only).

Note (open questions): the look-aside is wired into the Qwen4 paths only; the other families' download offers do
not consult the configs' model folders. The issue's case (Qwen4 Q8_0 on the 2x P40 box) is covered.

### 3. p40_sweep.sh's "before" sample catching idle clocks - FIXED, commit e40752c38e

The run's "before" card sample was taken in `run_one()` before the server started - between two runs the resting
P40 sits at its idle clocks (sm=544 mem=405), and a run recorded in that state never pairs with the hot state its
measured figures belong to: the idle-clock befores fed the table drift drops and SIGN-SPLIT rows.

- `measure()` now takes the "before" sample itself, right after the run's warm-up request has the card up at its
  working clocks (`state_before = card_sample()` after `wait_summary(0, "warm-up")`), records it in the runs.jsonl
  line's `gpu_state.before`, and prints it beside during/after. `measure()`'s state argument is gone
  (`measure <switch> <pair> <arm> [record=1]`); `run_one()` and `warm_run()` no longer sample the resting card
  (warm_run's post-stop "card after" echo stays - a card at rest after the pass is what that line is for).
- The pairing is UNCHANGED: `p40_gpu_state.run_sig` still compares the two hot samples (during/after); "before"
  remains the printed sample and the fallback a run with no usable hot sample pairs on - which now falls back to a
  warm sample instead of an idle one. `p40_gpu_state.py`'s comment over HOT_SAMPLES updated (it said "before" is
  the card at rest). The sweep header's state-samples sentence updated to match.
- `p40_repeatability.py` already samples its "before" with the engine up (after wait_ready); untouched.

Verified: `bash -n` clean, measure()'s embedded python parses (ast), `tools/test_p40_sweep_split.py` 13 OK
(CPU only, no card: the split guard, write_cfg arms, lock booking, run_sig drift, the split table, the dry-runs).
The card-visible effect (warm "before" lines, fewer drift drops) rides the manager's next real sweep.

### 4. First turn of a brand-new conversation: restore_ms 2106, 0 reused - ALREADY FIXED, skipped with evidence

Where the time went: the engine's per-request conversation lookup in the serve loop. Before the stall-disk-wait
fix, a request's fetch site took the stdin reader's queued prefetch job and waited on it unconditionally
(`job->wait()`), so a brand-new chat sat behind the reader pool's queue of other conversations' file reads -
folder I/O the request would never use - and then found nothing (`fetch_run` reads nothing when no entry matches
deeper than the beat: `engines/qfn/src/core/session_dir.cpp:1157`). On a box whose pool was moving GB-scale
session files that wait is the ~2 s; the lookup then "found nothing" and the prompt read from 0 (0 reused).
The plan's first suspect is empty: `serve/qfn_engine.py` has no per-request session lookup - `generate()` /
`generate_batched()` only write the GEN/BGEN line and stream the engine's answers, `session_file()` (the
SAVE/RESTORE protocol) is the explicit /v1 sessions API, and `TurnReuse` is in-memory; the lookup lives in the
engine's C++ serve loop.

The fix is in the tree (merged with 1.3.6):

- `engines/qfn/src/program/generate.cpp:25263-25290` - the fetch-site gate: "stall-disk-wait: a request that
  needs no saved conversation never waits for the folder's I/O. fetch_run only takes an entry deeper than this
  beat, and best_tokens is the same in-memory match (it reads nothing), so best_tokens <= beat is exactly when
  the fetch below would do no work: a new chat skips the reader pool's queue wait (job->wait) and the read
  instead of sitting behind it." `take_fetch_job` / `job->wait()` / `fetch` all sit inside
  `if (sdir->best_tokens(ids32, req_imgs, want_cvec) > beat)`.
- `CHANGELOG.md:251` (1.3.6): "a request that needs no saved conversation no longer waits behind folder I/O it
  would not use".
- Commits: 0e149ceb59 (step 2a, the gate), e486511b28 + cb07ab7300 (step 2b + the review fix), merged via
  ce9d4ad739 (int-136f); all ancestors of HEAD. The user's report predates 1.3.6 (they were on 1.3.2+).
- The plan's "add a test" is already satisfied: `engines/qfn/src/core/session_dir_test.cpp:1174-1201` pins the
  gate's contract - "gate: a new chat matches nothing" (best_tokens 0), "gate: fetch returns nothing for a new
  chat", "gate: fetch returns nothing at beat == best_tokens", and the returning conversation still matching.
  No new test added: the pin exists and covers exactly the skip-or-shortcut the plan asks for. (The C++ test was
  not built/run here - the plan names no test modules and the engine build is the manager's; listed below.)

Residual shapes found while checking, NOT addressed (the plan's item is the reported one; these are open
questions below): (a) the batch admission's saved-copy search (`adm_saved`, generate.cpp:~20945-20990) takes a
queued fetch job and waits without the best_tokens gate - a new chat's own job settles without a read when
nothing matches, but it can sit behind a busy pool's other reads; the solo serve loop (the user's shape) is
gated. (b) A file that DOES prefix-match (a new chat sharing a system prompt with a saved conversation) passes
the gate, reads the file, and can still end with 0 reused when its stage count or validation refuses it
(generate.cpp:25367-25390) - "found a file that could not be used", a different shape from "matches nothing".
(c) The turn record's `restore_ms` field is the engine's staging time (serve/server.py:5704-5706 from the RHB
heartbeats, :12526 from the BRA lines), and a pre-read fetch wait does not feed stage_ms - so if the 2106 was
seen on >= 1.3.6, the original log line would be needed to pin which figure it was.

### 5. docs/MODELS.md: the 12-07 MTP weights line - DONE, commit b9ef3b33d6

One sentence added under Qwen4-35B-A3B's "Drafting and pictures" bullet (docs/MODELS.md:464-466): Qwen's 12-07
updated MTP weights (unsloth's re-upload, "Update MTP weights (1207)" - the bytes the standalone
`MTP/mtp-Qwen4-35B-A3B-Q8_0.gguf` carries, the file the setup already downloads for ggml-org's Q8_0) load with
`--mtp <file>`; on a 2x Tesla P40 split they measured +5-7 % decode on new code and about the same on edits,
with no retuning (user report, issue #4). The catalog already pins the 12-07 revision (tools/qwen4/models.json's
header: the updated MTP draft layer in every quant's shard 1, blk.40; the graft path for older revisions), so the
line only records what the user measured with the standalone file. Verified: `tools/test_models_doc` 6 OK (the
doc gate over MODELS.md).

## The note the plan asked for: SAGUARO_MMQ_DIRECT and the draft verify windows

Question (the user's, from the issue #4 thread): SAGUARO_MMQ_DIRECT=1 gave +6.4 % on 8K reads but -3 to -4 % on
decode on the 2x P40 split - do the draft verify windows (T 2..8) take the MMQ path under MMQ_DIRECT?

**Answer: no.** MMQ - and the DIRECT in-place pointer-table read - exists only in the prompt/chunk-read path.
The verify windows run on the expert pool + Verifier, whose GPU expert groups are computed by the grouped
DECODE kernels; neither file mentions MMQ anywhere (grep over `engines/qfn/src/core/verify.cpp` and
`engines/qfn/src/core/expert_source.cpp`: zero hits for mmq/MMQ).

The chain, from the code:

- MMQ_DIRECT acts on the prompt path only: `prefill.cpp:1474-1493` builds the per-layer `p.direct` plan when
  `mmq::direct_mode() == 1` and prints "prompt MMQ reads resident experts in place (SAGUARO_MMQ_DIRECT=1): N of
  M layers"; `prefill.cpp:5819` takes it inside the prompt read's gather decision (`const bool direct = use_mmq
  && lay.native && m.cache && mmq_plan().direct[l] && !wmma_l;`) and `prefill.cpp:5864-5873` gives a resident
  expert with guard room its own address in the group's pointer tables (`tgu.p[q] = blob_dev;`,
  `++stats_.experts_direct`) instead of gathering it; `use_mmq` itself is the prompt read loop's flag
  (`prefill.cpp:4941`). The switch's own documentation says "prompt MMQ" (docs/SETTINGS.md:2470), and its
  default-table entry is the sm_75 one with the comment "K3: prompt MMQ reads resident experts in place, no
  per-chunk gather" (nv_defaults.cpp:52) - it is NOT in the sm_61/P40 table (nv_defaults.cpp:69-88), so on the
  user's box it is the operator's explicit setting, exactly as the sweep's Qwen4 list carries it.
- The verify window is a different executor: a window goes drive_pool_multi (generate.cpp:1669-1690) ->
  expert_pool_dispatch_multi (expert_source.cpp:5537, whose refusal text is the window's own: "a verify window
  has more tokens than the multi-token expert kernel takes"). The window's GPU share is published as GpuPlanSink
  groups - "what the GPU computes in a verify window's layer" (expert_source.hpp:442) - whose pointers address
  the VRAM expert-cache slots directly (expert_source.cpp:5663-5716: a resident expert is `kd = 0` with
  `P.ptr[groups]` = its slot's address; no gather, no pointer-table MMQ). The Verifier computes those groups
  with `native_expert_grouped` (verify.cpp:2597, the native packs) or `moe_grouped_s2` (verify.cpp:2600, the
  non-native layouts) - the decode-side grouped kernels; qwen4_quant_exact.cpp:7 documents exactly this split:
  "native_expert_grouped: the decode kernels at 1 entry a group, the multi-entry kernels at 2..8" - the window's
  T 2..8 multi-entry kernels are decode kernels.
- So under MMQ_DIRECT the windows' experts are computed exactly as they are without it, from the same cache
  slots at the same addresses. The only decode-side effect of MMQ_DIRECT visible in the code is the cache-slot
  guard: with direct mode on, every sized expert-cache slot keeps `kSlotGuard` = 256 bytes after its blob
  (moe_mmq.hpp:181; `direct_mode()` / `direct_slot_guard()` at moe_mmq.cu:779-794; wired at generate.cpp:4612-4614
  and `xcache.set_slot_guard(slot_guard)` with its start lines at generate.cpp:8784-8791; `slot_stride` adds the
  guard at expert_cache.cpp:586-591). 256 B behind an MB-scale Q8_0 blob moves the arena's expert count by a
  rounding, and the guard sits after the blob the decode/window kernels read - it cannot slow the window's math.

Readings of the -3 to -4 %: (i) it is inside the noise this sweep's own machine showed - night 1's NOISE arm
(unset against unset) claimed +-4 % on the same cards (p40_sweep.sh's header), and the table's own significance
bar is the NOISE arm's worst same-state pair, floored at 1 % (p40_sweep.sh:550); MMQ_DIRECT is bitwise the gather
by design (SETTINGS.md:2470: "every tile summed in the same order: bitwise the same as gathering"), so a real
decode-side mechanism would have to be the guard's capacity effect, negligible at these blob sizes. (ii) If the
manager wants it settled rather than argued: a decode-only A/B on the card - `CFG=... p40_sweep.sh --only
SAGUARO_MMQ_DIRECT=1` with the decode contexts only - is on the list below. The +6.4 % on the 8K read is the
expected side: the prompt's chunked MMQ reading resident experts in place skips the per-chunk gather.

## Files changed

- tools/card_tests/p40_sweep.sh (commits dc4ed31301, e40752c38e)
- tools/card_tests/p40_gpu_state.py (commit e40752c38e - comment only)
- docs/MODELS.md (commit b9ef3b33d6)

No changes under serve/, engines/ or saguaro.py: items 2 and 4 were already fixed in the tree. The brief's
generated-file rule (edit engines/qfn/serve/server.py + run tools/saguaro/extract_qfn_engine.py, never
serve/qfn_engine.py by hand) is moot here - see open questions.

## Tests run (CPU-only, one module at a time, TMPDIR under scratch/)

| What | Result |
| --- | --- |
| `bash -n tools/card_tests/p40_sweep.sh` (after each edit) | clean |
| HEAD-copy reproduction: `env -u HOME -u XDG_CACHE_HOME bash scratch/p40_sweep_head.sh --report-only` | "line 179: HOME: unbound variable" (the bug) |
| Fixed script, same env: `--report-only` | resolves via getent (~/.cache), behaves |
| Fixed script with `XDG_CACHE_HOME=` set / with `--out` | honoured unchanged |
| STOP branch with getent/id/cut unreachable | stops with the named message, rc 1 |
| measure()'s embedded python `ast.parse` | clean |
| `tools/test_p40_sweep_split.py` (after item 3) | 13 OK |
| `tools/test_setup_find_models.py` (item 2's evidence) | 19 OK |
| `tools/test_models_doc.py` (item 5's gate) | 6 OK |

Nothing GPU was built or run; the sweep script itself was only driven on its --report-only / dry-run paths (no
card, no server). No full suite was run (the plan: no card time, no full suite).

## Open questions

1. `tools/card_tests/minp_sweep.sh:70` carries the identical `${XDG_CACHE_HOME:-$HOME/.cache}` shape under
   `set -u` - the same systemd-run failure. Left alone (the plan names p40_sweep.sh); the one-line fix is the
   same chain as item 1's.
2. Item 2's look-aside is wired into the Qwen4 setup paths only (qwen4_files_step / qwen4_part_files); the other
   families' download offers do not consult the existing configs' model folders. In scope for a follow-up?
3. Item 4's residual shapes (a)-(c) above - the batch admission's ungated job wait, the prefix-match-then-refuse
   read, and the restore_ms field question. (a) is the one with a card-visible shape; (b) and (c) need the user's
   original log line to tell apart.
4. The brief's rule "never edit serve/qfn_engine.py by hand: change engines/qfn/serve/server.py and run
   tools/saguaro/extract_qfn_engine.py" names paths this tree does not have: 3b064de7d9 (2026-12-05, "QFN:
   serve/qfn_engine.py is the source; delete Strata's dead server") deleted the generator and engines/qfn/serve,
   and serve/qfn_engine.py is edited directly since. Nothing in this plan touched serve/qfn_engine.py, so the
   rule was moot - flagged in case the brief was written against another tree.
5. session_dir_test (the C++ pin for item 4's gate) was not built or run here: the plan names no test modules,
   and the engine's test build is the manager's. The evidence for item 4 is the gate's code, its CHANGELOG line,
   the committed test source and the two fix commits' history.

## Left to the manager (card time)

- The next real p40_sweep.sh run on the 2x P40: the per-run "card before" line should now show the card up at
  its working clocks (not sm=544 mem=405), and pairs should drop less often for an idle-clock "before".
- One sweep started under systemd-run with no HOME (or trust the dry-run evidence above): it should resolve the
  folder via the passwd database instead of dying on the unbound variable.
- Optional, to settle the MMQ_DIRECT decode question: decode-only A/B `--only SAGUARO_MMQ_DIRECT=1` (the sweep's
  own noise floor then judges the -3 to -4 %), and/or the MMQ_DIRECT_LOG totals line (prefill.cpp:7106-7113) to
  see how many experts the prompt path actually read in place.
- Optional re-pin: session_dir_test under a CPU-only engine-test configure (CUDA hidden), the way the
  stall-disk-wait round ran it.
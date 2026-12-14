# REPORT-ernie-bench-split

Plan: PLAN-ernie-bench-split.md (1.3.10 fixes from GitHub issue #9; base saguaro/q1-rel-139 = v1.3.9, worktree
branch saguaro/q1-ernie-bench-split). Three items: the two bench bugs the reporter hit on ERNIE-5.5-Flash Maya-M,
2x Tesla P40 24 GB, layer split (`"gpu": [0, 1]`), Saguaro 1.3.4 - and the profiling-zeros item Ken added 12-14.
Three commits, one per item. No GPU touched: no engine, no CUDA/HIP test binaries, no nvidia-smi load; every test
run below is CPU-only, one module at a time, with the venv python (`/opt/llm/saguaro/.venv/bin/python` - the system
python3 lacks jinja2 for one serve-importing test, pre-existing), scratch under scratch/ (gitignored). The PLAN
stays uncommitted per the shared exclude; this REPORT is force-added past it the house way.

## What changed, per item

### 1. The bench's prompt figures on a kept-conversation readback - FIXED, commit 067c23244a

**Cause.** The engine keeps conversations by default (`SAGUARO_DS4_SLOT_KEEP`: the pack's `slots/`, or the config's
`SAGUARO_DS4_SLOT_DIR`; `slot_put` saves each evicted conversation). A `--bench` run saved its own fixed 2K / 8K
prompts there - `feed_mark` (src/ds4/ds4_model.cu:29261) checkpoints a conversation at the position before its last
token at every prompt's end, and `prompt_end`'s `checkpoint(0)` at the prompt end. The next `--bench` run on the
same pack found a saved conversation matching each fixed prompt at exactly `prompt.size() - 1` (`slot_best`'s
checkpoint rule, src/ds4/ds4_main.cpp:1408-1429), restored at that checkpoint and read one new token: the bench's
prompt speed is `(prompt - reused) / prompt_ms` off the engine's DONE line (tools/maya_bench.py:129-131) with the
"prompt reuse seen" flag the summed `reused` (saguaro.py's bench note), so the split's `--bench` printed 9 / 8 tok/s
prompt lines where the reads themselves ran 67 tok/s (the reporter's direct 35K test on the same split) and 76 / 63
on one card (that run was first on the folder - nothing to read back, clean figures). `--compare` had exactly this
defect fixed on 12-01 (38f10fea56, `MB.throwaway_conversations`, tools/maya_bench.py:1450) - a plain `--bench`
never got it.

**Fix.** `tools/maya_bench.py`: `bench_session_conversations(cfg, family, root)` (:1485) - `throwaway_conversations`
pointed at a fresh `.bench-builds/conversations/bench` (`BENCH_CONV_DIR`, :1482), a crashed run's leftovers removed
first. `saguaro.py` `bench()`: the non-compare session starts from that config (`bcfg`, :7741) and the `finally`
removes the folder with the run, the smoke run with it (:7792). The user's own conversations are neither read by a
bench nor written to it; `--compare` keeps its own throwaway folder as before.

**Tests.** `tools/test_bench.py` `PlainBenchKeptConversations` (:1125), 4 CPU-only tests: the fresh throwaway folder
(the named dir redirected, keeping stays set, the config and the user's folder untouched), the stale leftovers gone,
a default-folder config redirected too, and the `bench()` wiring (source assertion, the `test_maya_bench_compare.py`
precedent). `tools.test_bench` 79 OK after this commit (80 after item 2's).

### 2. The bench line's drafter label - FIXED, commit 48b61db647

**Cause.** ERNIE runs the engine's DSpark off (`ernie_supported` clears `o.dspark`, src/ds4/ds4_model.cu:27312 - the
pack has no `mtp.*` blocks) but the prompt-lookup (suffix) drafter runs by default (`suffix_draft = 3`,
src/ds4/ds4_main.cpp:5296; the engine creates the lookup for every family, ERNIE included). The per-request line
carries DSpark's own share - zero - plus the lookup's rounds (src/ds4/ds4_main.cpp:2533 `... (DSpark 0 of 0)`, :2550
`prompt lookup: N rounds, ... kept`), and the deepseek branch of `drafting_choice` (tools/maya_bench.py:147) matched
any `(dspark <digit` - so the bench said "DSpark, 33% / 81% of drafts accepted" for lookup drafts. v1.3.4 carries the
same regex and the same engine lines, which is why the reporter saw it there too. The docs were wrong both ways:
docs/ERNIE55.md §2 said the n-gram lookup drafter is off for ERNIE, and §6 / saguaro.py's ERNIE docstrings said
ERNIE drafts nothing.

**Decision.** The engine's behaviour stays - the lookup runs by default and helps decode (81% of its drafts accepted
on the split); what was wrong is the label and the docs.

**Fix.** `tools/maya_bench.py`: the branch parses DSpark's own share - "DSpark" when it is over zero (or the CLI's
`dspark:` line, src/ds4/ds4_main.cpp:5854, says it ran); "prompt lookup" when its rounds did and DSpark's share did
not. `docs/ERNIE55.md`: §2 now says the prompt-lookup drafter runs by default (`--suffix-draft N`, 3; `0` turns it
off) and the bench line's drafts are its own; §6's two notes record both corrections (the drafter's, and the bench's
low prompt figures on the split - item 1's cause). `saguaro.py`: `write_config_ernie` / `set_up_ernie` docstrings.

**Tests.** `tools/test_bench.py` `test_drafting_choice_of_ernie_drafts_are_the_lookups` (:421): the ERNIE line pair
(and the lookup line alone) says "prompt lookup, 33% of drafts accepted"; DSpark over zero and DSpark-plus-lookup
still say DSpark; lookup off and DSpark off still say "no drafting"; the existing deepseek test unchanged. Modules
exercising `drafting_choice` / the ERNIE config writers, one at a time: `tools.test_bench` 80 OK,
`tools.test_qfn_calibrate` 25 OK, `tools.test_setup_ds4` 97 OK, `tools.test_calibrate_ds4_tp` 26 OK,
`tools.test_setup_ling` 38 OK.

### 3. ERNIE's decode profiling prints zeros - FIXED, commit 0e4ecf9bdd

**Cause.** Two separate gaps, both "the marks and counters were DeepSeek's alone".

(a) `SAGUARO_DS4_PROF=1`: every stage of "GPU per token (DS4_PROF)" read 0.00 ms because ERNIE's decode path
(`layer_ernie`, dispatched from `layer` for `g.ernie` - ERNIE's windows are host-routed, `plan_window` forces
`wp.async = false`) called `prof_mark` nowhere; the marks, their collection and the per-GPU lines were DeepSeek's
(`layer`'s marks 0-5). The prompt's chunk path (`layer_chunk_ernie`) already had its marks, so only decode was
blank: `prof_window` is set for T == 1 windows (src/ds4/ds4_model.cu:25451), `prof_collect` still counted tokens
with an empty mark list, and the line printed zeros for all six stages.

(b) `SAGUARO_DS4_CPU_STATS=1`: "per call: gate/up 0.000 ms ..." read zeros because ERNIE's pack's experts are all
low-bit (IQ1_S / IQ2_XXS / IQ3_S - docs/ERNIE55.md's SiTU line; gate and up of different types in some layers).
The pack's typed expert tensors take the engine's typed layout (`expert_layout_mx`, which sets
`l.lay.fmt = kFmtMXFP4` for any typed layout, src/ds4/ds4_model.cu:4088), the CPU dispatcher's MXFP4 branch catches
them, and `cpu_experts_mx`'s per-role type check sends an all-IQ layer to `cpu_experts_iq` - which ran the lane's
flow (the default) with no phase counters, while the EXL3 dispatcher (`cpu_experts`) turns the flow off under the
switch so the steps' batches are the phases' walls ("DS4_CPU_STATS times them, so it takes them too") and times
them itself. The dispatcher still incremented `cpu_calls` (the line printed) with `cpu_ph_ms` all zero.

**Fix.** (a) `layer_ernie` marks 0 (start, src/ds4/ds4_model.cu:27836), 1 (after the attention, :27845) and 5
(after the FFN's post, :27853); `ernie_moe` marks 2 (after the routing, the shared expert and the picks' wait for
the host, :27644), 3 (after the VRAM experts' gate / up, SiTU and down, with the picks' host grouping before them,
:27754) and 4 (after the CPU lane's and the helper's calls - ERNIE's decode waits for them inline, :27808);
`ernie_dense` marks 3 and 4 adjacent (:27618-27619: no routing, no shared expert, no CPU lane - stages 2 and 4 stay
empty for a dense layer, the down and the post fall in 5's). The stage meanings are the profiler line's labels:
between layers, attention, routing + shared, experts gate/up, waiting for the CPU lane, down + post. On the layer
split the per-GPU lines (GPU0 / GPU1 per step) come out per device on their own - marks are recorded on each
layer's own stream, and `prof_collect` accumulates per device.

(b) `cpu_experts_iq`: the dispatcher's own `stats` / `tph` / `phase` pattern (:13694-13704), the flow off under the
switch as the dispatcher's is (:13759), `phase(0/1/2)` around the gate / up batch, the serial h quantization and
the down batch (:13796-13806). For an IQ expert phase 1 - "bands" on the line - is the h quantization between gate
/ up and down (an IQ expert's gate / up writes h whole; the EXL3 lane's bands step carries its h part too), and
phase 3 ("down bands") stays empty: an IQ expert has no separate down bands step.

**BAR - switches off, the path unchanged.** The eight new `prof_mark` calls each hit `prof_mark`'s early return at
src/ds4/ds4_model.cu:2939 (`if (!prof_window && !prof_chunk) return;` - `prof_window` false at :25451 without
`SAGUARO_DS4_PROF`, `prof_chunk` false) before the mutex at :2940: no events created, no lock, no timing - the
calls sit in host code that was already running. `cpu_experts_iq` without `SAGUARO_DS4_CPU_STATS`: the `phase`
lambda returns at :13700, `tph` takes no timestamp (:13698, `stats ? now_ms() : 0.0`), and the flow expression at
:13759 (`!stats && (...)`) reduces to its former form - the same path, the same batches, the same sums. And with
the switch on, the steps' outputs are the flow's bit for bit (the flow_check contract compares them, :13856),
so the profiled run answers the same tokens.

**Verified off-card.** nvcc 13.1 (`/usr/local/cuda`, compile only - no GPU run) `-std=c++20` compiles
src/ds4/ds4_model.cu clean before and after the change (both objects built, exit 0); `tools/check_pre75.py` passes
(184 sources, the Pascal-tier gate - no sm_70+ intrinsic added; the marks are host-side CUDA-event API).

## Tests run (all CPU-only, one module at a time)

- `tools/test_bench.py`: 79 OK after item 1 (4 new), 80 OK after item 2 (1 new).
- `tools/test_qfn_calibrate.py` 25 OK, `tools/test_setup_ds4.py` 97 OK, `tools/test_calibrate_ds4_tp.py` 26 OK,
  `tools/test_setup_ling.py` 38 OK (after item 2).
- `tools/check_pre75.py`: passes (after item 3). nvcc compile check of src/ds4/ds4_model.cu, baseline and edited:
  exit 0 both (after item 3).
- No GPU, no engine, no full suite, per the plan.

## Card checks owed (the manager's)

1. (item 1) The reporter's shape: ERNIE Maya-M, 2x P40 layer split, `--bench` twice in a row on the same
   pack/config. Expect: prompt figures cold on both runs (the split's ~67 tok/s class; the 2K / 8K bench prompts up
   from 9 / 8), no "prompt reuse seen", decode unchanged (the 12.9 tok/s class). And the user's own kept
   conversations untouched: the bench's folder is `.bench-builds/conversations/bench`, removed with the run; the
   config's `SAGUARO_DS4_SLOT_DIR` / the pack's `slots/` keep what they held.
2. (item 2) Any ERNIE `--bench` line: the drafter names "prompt lookup" (not DSpark) with the accepted share (the
   33% / 81% class); a DeepSeek DSpark run still says DSpark.
3. (item 3, the plan's BAR) ERNIE decode with both switches off vs the v1.3.9 build: within noise (the path is
   unchanged - see the BAR above).
4. (item 3) With `SAGUARO_DS4_PROF=1`: nonzero stage times that add up to roughly the token time - the six stages
   of "GPU per token (DS4_PROF)" summing to about the decode's per-token ms; per-GPU lines on the split.
5. (item 3) With `SAGUARO_DS4_CPU_STATS=1`: "per call: gate/up / bands / down" nonzero on ERNIE's IQ experts (bands
   = the h quantization; "down bands" stays 0.000 by design), and the profiled run answering the same tokens as
   with the switch off (`SAGUARO_DS4_CPU_FLOW_CHECK=1` compares the steps' against the flow's in-tree).

## Open questions

1. The MXFP4 (`cpu_experts_mx`) and mixed (`cpu_experts_both`) CPU paths still print zero phase times - DeepSeek's
   MX quants, outside issue #9's ERNIE scope. The same fix shape applies if the manager wants it.
2. ERNIE55.md §6's historical numbers are left as reported; their notes now carry the corrections.
   docs/BENCHMARKS.md's issue #9-#12 rows are historical and untouched.
3. The bench's throwaway folder is per-root and removed at the run's end; a crashed run's leftovers are removed at
   the next run's start (pinned by the test). Whether the manager wants the folder kept on failure for post-mortem
   is a policy call this fix does not make (it removes it always, like `--compare`'s).

Commits: 067c23244a (item 1), 48b61db647 (item 2), 0e4ecf9bdd (item 3) - on saguaro/q1-ernie-bench-split, off
saguaro/q1-rel-139. Force-added past the shared info/exclude that names REPORT-ernie-bench-split.md, the house
way; the PLAN stays uncommitted per both; named-path commit of this file only; no attribution lines.
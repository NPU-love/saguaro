# REPORT-p5-fuzz-replay.md - P5 item 9: a fuzz target for the wire-3 codecs + replay tests

Base: int-p5a (the integration line's tip ad5fbaaaa5; wire/schema.toml + the
generated codecs, the two-stage handshake, the error envelope, the rank counters).  Plan:
PLAN-p5-fuzz-replay.md (items 1-3).  CPU only - no GPU, no engine, no nvidia-smi, no card touched;
every run below is host Python or the host C++ compiler.

The plan's brief says "grep WIRE-" in ref/SPEC-saguaro.md: the WIRE-* rule ids do not exist there
(as every prior wire review found - ref/ carries PLAN-migration.md and SPEC-saguaro.md only).  The
spec basis used instead: ref/SPEC-saguaro.md:302, round 1 Q6's required tests - "Wire replay both
sides; decoder fuzz; schema-version check" - of which this plan delivers the first two (the
schema-version check is the handshake's proto/schema_hash refusal, ERR-12, already pinned by
serve/test_wire_handshake.py), plus D-006 and the wire rules as they live in wire/schema.toml,
docs/WIRE.md and the two codec libraries.

The whole line: 14 files, +934/-9 across the three step commits (a9d7dd41f7, 4ad9642d5b,
7d04723255) plus this report - all test/tooling/fixture/docs/CI: no engine code, no serve code
(serve/qfn_engine.py, serve/server.py and engines/ are 0-line diffs against the base).

## What changed, by step

### Step 1 - the fuzz targets (commit a9d7dd41f7)

The plan: "a libFuzzer entry (C++ side) and/or a Python atheris-free random/mutation harness for
the serve side, whichever the codecs have; seeded corpus from real frames (handshake, TOKEN,
error).  Bar: no crash, no hang, every malformed frame is refused with the closed error the spec
names.  A short bounded run (e.g. 60 s) is a unit test; the long run is a tool."  Both codecs
exist (Python serve/wire/, C++ runtime/wire/), so both sides got a target.

* `runtime/wire/tests/wire_fuzz.cpp` (new) - the C++ fuzz target.  A libFuzzer entry
  (`LLVMFuzzerTestOneInput`; the clang `-fsanitize=fuzzer` build is in the file's header) AND a
  standalone build (`-DSAGUARO_WIRE_FUZZ_MAIN`, any host compiler - no clang on this box) whose
  deterministic splitmix64 driver fuzzes a corpus of REAL frames - the handshake library's two
  stages with the real proto + schema hash, a TOKEN frame (solo + batch), an error frame (serr) -
  mutated and spliced (the same five mutations as the Python harness: flip, cut, extend, overwrite,
  splice) plus pure junk (25%).  The contract (the plan's bar): every input either decodes - and
  then re-encodes to a frame that decodes - or fails loudly with `wire_error`; a hello/hello_ack
  frame also goes through the handshake library's check entries (return or `handshake_error`, never
  anything else); any OTHER exception escaping is the bug the target exists to catch (libFuzzer
  reports it as a crash, the standalone driver prints the input and fails).  No hang: every parse
  is bounded by the frame's own length, the run by the iteration count.
* `runtime/wire/tests/wire_dispatch.hpp` (new) - the kind->codec dispatcher the fuzz target and
  the replay test drive: the generated codec gives one `decode_<name>`/`encode_<name>` per message
  and no generic entry, so the tests dispatch on the frame's kind themselves.  Header-only,
  test-only; nothing in the engine or the server includes it; the generated codecs are untouched.
* `tools/test_wire_cpp_fuzz.py` (new) - the C++ target's bounded run: host-compiler build
  (-Wall -Wextra -Werror) + a bounded seed-1 x 20000-iteration run, asserting PASS.  The long run
  is the tool: the same binary takes SEED and ITERATIONS as argv.
* `tools/wire/fuzz_decode.py` - gains `--seconds`: the bounded run (fuzz until the clock says so,
  whatever the pace; measured ~26K iterations/s, so a 60 s run is ~1.6M inputs).  `--iterations`
  keeps its 20000 default when no bound is given.  The Python harness itself (stdlib only, no
  atheris, no libFuzzer) is unchanged in its contract from the wire-schema/handshake phases.
* `serve/test_wire_fuzz.py` (new) - the bounded parts as unit tests: seed 42 x 2000 iterations
  (deterministic) and the time-bounded run (the plan's "e.g. 60 s" default; the budget is
  SAGUARO_WIRE_FUZZ_SECONDS-overridable for a quick check).

### Step 2 - the replay tests (commit 4ad9642d5b)

The plan: "record a short real exchange's frames once (fixtures in-tree, small), replay them
through the decoder/encoder and the server's session logic, assert byte-identical re-encode and
the same state transitions."

* `tools/wire/record_replay.py` (new) - the recorder.  Records
  `wire/fixtures/replay-exchange.frames` (527 bytes, 4 frames): the two-stage handshake's hello +
  hello_ack with the house values serve/test_wire_handshake.py drives (family qfn, version
  1.4.2-rc1, build stamp stamp-42, the caps/settings of that module), one TOKEN frame (req
  305419896, tokens [10653, 450, 923], flags 0), one session-error frame (serr: io / published /
  "the slot file is gone").  `--check` compares the committed fixture against what the codec
  records now.
* `wire/fixtures/replay-exchange.frames` (new) - the fixture: a golden.  The hello frames carry
  the codec's own PROTO and SCHEMA_HASH, so a schema change moves the fixture; the sync test fails
  loudly and the fix is a deliberate re-record.  Recording is deterministic (two records, one
  sha256: e0615801c0...).
* `.gitattributes` - `wire/fixtures/** -text`: the TOKEN frame's payload is binary; the fixture is
  compared byte for byte, so it is never line-ending-converted (the house rule for such fixtures -
  bench/prompts, the deepseek_v41 fixtures).
* `serve/test_wire_replay.py` (new, 6 tests) - the Python half: the fixture is in sync with what
  the codec records now; every frame replays - `decode_frame` gives back its message and
  re-encoding the answer is BYTE-IDENTICAL to the recorded bytes; the recorded fields survive (the
  announcement, the settings, the token's ids, the serr's words); the same state transitions - the
  server's session logic (`serve/wire/handshake.py`) accepts stage 1 then stage 2 in order and the
  data frames flow after, the stages do not cross, and a data frame where a hello is expected is
  refused loudly (HandshakeError, one line, never accepted).
* `runtime/wire/tests/wire_replay_test.cpp` + `tools/test_wire_cpp_replay.py` (new, 1 test) - the
  C++ half, "Wire replay both sides" (Q6): the SAME bytes replayed through the C++ codec and
  handshake library, host compiler -Werror.  The fixture splits into the four frames; every frame
  decodes to its message; the binary frames (token, serr) re-encode byte-identically; the JSON
  frames re-encode to the same values with the C++ re-encode byte-stable; the fields survive; the
  session's transitions and refusals match the Python side's.

### Step 3 - the suite and the CI list (commit 7d04723255)

The plan: "wire both into the test suite (the bounded parts only) and the CI list."

* The suite: the four new modules sit where CI's unittest discovery already looks -
  serve/test_wire_fuzz.py + serve/test_wire_replay.py under the "Server tests" step's
  `discover -s serve -p test_*.py -t .`; tools/test_wire_cpp_fuzz.py + tools/test_wire_cpp_replay.py
  under "Installer and tools tests"' `discover -s tools -p test_*.py`.  Verified: both tools
  modules run green under that exact invocation.
* `.github/workflows/tests.yml` - the two discovery steps now say so by name (comments, the house
  way; the long fuzz run stays a tool, only the bounded parts ride CI).  The YAML parses.
* `tools/wire/gen.py`'s docs bullets + `docs/WIRE.md` regenerated - the Codecs section's Tests/Fuzz
  entries now name the fuzz targets' bounded runs, the replay tests, the fixture and its recorder,
  and the C++ target's libFuzzer/standalone builds.  `gen.py --check` green at 46 messages,
  sha256:2c352d63... unchanged (the schema did not move; the generated codecs are pure).

## Tests run and their results (CPU only, one module at a time)

The plan names no test modules; the list is the four new modules, the four wire regression modules
(the gen.py change and the corpus changes touch their territory), the two `--check` gates and the
fuzz tools' long runs - disclosed, the int-p5a precedent.

| run | result |
|---|---|
| `serve.test_wire_codec` (regression; gen.py changed) | 11 tests OK |
| `serve.test_wire_handshake` (regression) | 11 tests OK |
| `tools.test_wire_cpp_codec` (regression; host compiler) | 1 test OK |
| `tools.test_wire_cpp_handshake` (regression; host compiler) | 1 test OK |
| `serve.test_wire_fuzz` (full default budget) | 2 tests OK - seed 42 x 2000 clean; the 60 s bounded run: 1,638,310 iterations clean (225,804 decoded, the rest refused loudly) |
| `serve.test_wire_fuzz` (budget 5, the step-1/2 checks) | 2 tests OK |
| `tools.test_wire_cpp_fuzz` | 1 test OK - seed 1 x 20000: 4087 decoded / 15913 refused loudly |
| `serve.test_wire_replay` | 6 tests OK |
| `tools.test_wire_cpp_replay` | 1 test OK (host compiler -Werror) |
| `tools/wire/gen.py --check` | green (46 messages, sha256:2c352d63...) |
| `tools/wire/record_replay.py --check` | in sync (527 bytes, 4 frames) |
| `tools/wire/fuzz_decode.py --seed 1 --iterations 20000` (long run, tool) | clean (2773 decoded) |
| `tools/wire/fuzz_decode.py --seed 42 --iterations 20000` (long run, tool) | clean (2780 decoded) |
| `scratch/wire_fuzz_long` seed 1 x 500000 (long run, tool; -O2 build) | clean (101568 decoded) |
| `scratch/wire_fuzz_long` seed 42 x 500000 (long run, tool) | clean (101974 decoded) |
| `.github/workflows/tests.yml` YAML parse | OK |
| CI discovery invocations for the two tools modules | both OK |

The Python 20000-iteration decode counts (2773/2780) differ from the wire-schema/handshake
phases' (2715/2739) because the corpus now carries the four recorded frames - expected, as in
those phases where the counts moved with the corpus.  The C++ standalone runs at seeds 7 and
12345 (x 50000) were also clean during step 1.

## Findings

The bar held everywhere: no crash, no hang, every malformed input refused with the loud family
(`wire_error` / `WireError` / `handshake_error` / `HandshakeError`) - no crash or refusal gap to
fix.  One finding, measured, not fixed because it is not small:

* **F1 (recorded, deferred): cross-language byte identity does not hold for a JSON frame with
  k=v entries or a real.**  The replay fixture is recorded by the Python codec; re-encoding the
  same frame with the C++ codec gives different BYTES for hello and hello_ack, though the values
  are equal.  Two causes, measured against the fixture (scratch/_xlang.cpp's output):
  1. k=v entry order - the C++ codec's `Kv` is a `std::map`, so it writes kv entries sorted
     (`{"drafters":2,"images":true,"kv_host_tier":false,"layer_pause":true}`); the Python codec
     writes dict order (`{"images":true,"layer_pause":true,"kv_host_tier":false,"drafters":2}`).
  2. Real format - the C++ codec writes reals with `%.17g` (0.7 -> `0.69999999999999996`); the
     Python codec writes `repr`'s shortest round-trip form (0.7 -> `0.7`).
  Within each language every round trip IS byte-identical (pinned: serve/test_wire_replay.py,
  runtime/wire/tests/wire_gen_test.cpp, the fuzz harness's idempotence check); binary frames and
  JSON frames without kv/reals (token, serr) are byte-identical across languages too.  This is the
  wire-schema review's N2 family - the codecs' canonical forms/failure contracts to align before
  the wire is wired in (P5 item 3); aligning them changes both codecs' emitted code plus the tests
  pinning today's behaviour, so it is not small.  The C++ replay test pins what DOES hold across
  languages (same message, same values, C++-byte-stable re-encode, binary frames byte-identical)
  and says why in its header; the Python replay test pins the plan's byte-identical re-encode.
  The manager should hold the fix pass to it at the wiring review, as the wire-schema review asked.

## Open questions

* **O1 (F1's home):** when exactly do the two codecs' canonical forms align - before P5 item 3's
  EngineClient wiring, as N2 asks?  Until then, nothing talks over the wire, so the divergence is
  latent (the handshake libraries check values, not bytes).
* **O2:** the libFuzzer entry itself has never run - no clang on this box.  The standalone build
  pins the same contract with the same entry function; a clang machine should run
  `clang++ -fsanitize=fuzzer` over it (the build line is in the target's header) for the real
  fuzzing engine's coverage guidance.  Tooling, not GPU.
* **O3:** the C++ fuzz target's idempotence is re-decode-level (the re-encode decodes to the same
  message), not per-field struct equality - the Python harness checks full field-level idempotence.
  Field equality per message would need eq functions for all 46 structs; nil risk today (the Python
  side covers it), pin or extend at the wiring review.
* **O4:** the handshake check fuzz extension still checks the exception type, not the returned
  answer (the handshake review's N2, fuzz_decode.py's check()) - unchanged here, still nil risk.
* **O5:** the replay fixture covers 4 of 46 messages (the exchange's own).  Growing it with the
  messages the wire actually carries first (done, bgen, stat...) is item-3 territory, when the
  exchange is real rather than recorded.
* **O6:** the fixture is a golden keyed to SCHEMA_HASH: every schema edit re-records it.  That is
  the deliberate discipline (the sync test names the re-record command); if schema edits become
  frequent during wiring, the hello frames could move to a separately-versioned fixture - not
  decided here.

## GPU work owed to the manager

None from this job: the task is CPU-only by the plan's framing (fuzz harnesses, replay tests,
fixtures, docs, CI comments - no engine, no serve code, no card).  No GPU tests were run and none
are required by this plan; the engine's CUDA+HIP builds and the card-side gates remain with P5's
item 3, as in every prior wire phase.  O2 (the clang libFuzzer run) is a tooling gap, not GPU.

## Deliberately not done

* No engine/serve change: serve/qfn_engine.py 0-line diff (untouched; the file declares itself the
  source and the generator route is inapplicable in this tree, as every prior phase verified);
  serve/server.py untouched; the generated codecs untouched (gen.py's diff is docs text only,
  --check green).
* No CMake/ctest registration for the new C++ tests - the house pattern for the wire's C++ tests
  is the Python driver that compiles with the host compiler (tools/test_wire_cpp_codec.py's
  precedent), not ctest.
* spec.lock untouched: no WIRE-* rule id exists to pin (the plan's brief's grep finds none); Q6's
  line is a required-tests list, not a rule-table row, and the trace's pending list does not name
  this item.
* No engine-side fuzzing harness beyond the decoder targets - the plan's item is the codecs'.

## Rules checked

No GPU, no engine, no nvidia-smi; worktree containment (relative paths only; no path outside the
worktree read, listed or written - scratch files under scratch/, gitignored); named-path commits,
no `git add -A`; no `git stash`; no sub-agents; no questions asked (unattended run); relative
paths only; no `cd`/`cd ..`; only the modules listed above run, one at a time; no test weakened
(the four regression modules' content is byte-untouched; the new modules only add); generated files
carry no hand-edited side (gen.py --check green); serve/qfn_engine.py untouched; no secrets; no
attribution lines.  The report is committed against the plan's "untracked" note per the run
instruction's "commit it" (the int-p5a/int-14b precedent): the file is force-added past the shared
info/exclude that names REPORT-*.md, the house way - the deviation is the tracking status only.
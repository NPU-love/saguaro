# REVIEW-RESULT - git diff 39c27c37a5..HEAD (5 commits) vs PLAN-p5-handshake.md / REPORT-p5-handshake.md

Verdict: MERGE-WITH-NITS

Every PLAN-required item is done with a commit, none deferred; no test weakened (serve/test_wire_codec.py
and tools/test_wire_cpp_codec.py are untouched - the 46-message round trip picks hello/hello_ack up
automatically). Three nits below, all disclosed or cosmetic; none blocks the merge.

## What was verified

- **Correctness.** The two schema messages (wire/schema.toml:87-140: `hello` kind 3 engine->server with
  proto/schema_hash/family/version/build_stamp/caps; `hello_ack` kind 4 server->engine with
  proto/schema_hash/settings) match the plan's two stages and ARCH-saguaro.md section 1's "Handshake"
  ("the first frames are `hello` both ways"; a proto/schema_hash mismatch stops the load with both
  values, ERR-12). Kinds 3-4 are new - no collision with the 1-2 token / 20-30 command / 40+ event bands
  (all 46 kinds listed, none reused). The Python library (serve/wire/handshake.py) and the C++ library
  (runtime/wire/handshake.hpp:39-53, handshake.cpp) mirror each other entry for entry; the mismatch
  refusals carry both values on one line in both languages (handshake.py:65-70/:78-83,
  handshake.cpp:35-42/:53-60), and the side labels are right in both directions (the checker names the
  peer's value as "engine" when it is the server checking, and vice versa). `_decode_wanting`
  (handshake.py:87-97) converts every decode failure and every foreign kind into HandshakeError - one
  line, no other exception type - and `frame[4]` is only read after a successful decode, so it cannot
  index out of range. The C++ `expect_refusal` (runtime/wire/tests/wire_handshake_test.cpp:129-146)
  catches handshake_error before wire_error and fails on a bare wire_error or an acceptance - the right
  order for the subclass.
- **Feature OFF byte-identical.** 0-line diff on serve/qfn_engine.py, serve/server.py and engines/
  (verified by `git diff --stat` over the range); the only touched live-adjacent files are the generated
  wire artifacts and docs. Nothing outside the tests, the fuzzer and the generator imports serve.wire or
  links runtime/wire (grep over serve/, runtime/, tools/, engines/); no CMake target references the new
  libraries, so no build path changes. The new code has no locks, no threads and no stdout writes
  (grep clean); the C++ test binary's printf is a standalone test process, not engine code - no
  interleaving surface.
- **Generated files only via source + generator.** wire/schema.toml is the only hand-edited source;
  runtime/wire/wire_gen.{hpp,cpp}, serve/wire/wire_gen.py, serve/wire/__init__.py and docs/WIRE.md are
  regenerated (new hash sha256:2c352d63... in both codecs, wire_gen.hpp:27, wire_gen.py:24) and
  `python3 tools/wire/gen.py --check` is green at HEAD (46 messages) - the check compares every emitted
  file byte for byte (gen.py:1145-1170). The two handshake libraries are hand-written by design (logic
  over the generated codec, not codec) and carry house doc headers naming the plan and D-006.
  tools/wire/gen.py's diff is doc-text only (no new emit rules).
- **Tests exercise the change.** Python: serve/test_wire_handshake.py drives both stages over a real
  os.pipe() pair byte for byte (11 tests: exchange, empty caps/settings, the ack's JSON header from
  offset 5 - the pre-commit NUL-prefix bug the report describes is indeed fixed at :123 - both sides'
  proto and schema_hash refusals one-line-with-both-values, non-crossing, foreign gen/token frames,
  truncated/broken frames). C++: runtime/wire/tests/wire_handshake_test.cpp does the same over pipe(2)
  (_pipe on Windows), built with the host compiler only
  (-std=c++17 -Wall -Wextra -Werror, tools/test_wire_cpp_handshake.py:39-42; its temp dir is under
  ROOT/scratch - inside the repo). The fuzz entry point (tools/wire/fuzz_decode.py:104-115, :126-129)
  now drives every decoded hello/hello_ack through the library's check entries and carries the
  library's own frames in the corpus, so the accept path is exercised beside the refusal path.
- **No outside-repo paths, no secrets.** Grep over all new/changed files: no absolute /data, /tmp or
  /opt paths, no credentials.
- **All seven test runs reproduce the report exactly, CPU only, one at a time:** gen.py --check rc 0
  (46 messages, sha256:2c352d63...); serve.test_wire_codec 11 OK; tools.test_wire_cpp_codec 1 OK;
  serve.test_wire_handshake 11 OK; tools.test_wire_cpp_handshake 1 OK (host c++ -Werror); fuzz seed 1 x
  20000 clean at 2715 decoded; fuzz seed 42 x 20000 clean at 2739 decoded. No GPU, no engine build, no
  nvidia-smi anywhere in the runs.

## Findings by severity

### Nits (non-blocking)

- **N1 - "first frame" wording in the stage-2 refusals.** serve/wire/handshake.py:93 and :95 say "the
  first frame is ... not decodable / is 'X' ..." even when called as check_hello_ack, where the frame is
  the SECOND frame of the exchange; runtime/wire/handshake.cpp:33 and :51 say "the first frame is not a
  hello_ack" the same way. Cosmetic - the line stays one line and the contract holds - but at the P5
  item 3 wiring the stage-2 message should say "second frame" (or the helper take a stage name).
- **N2 - the fuzz handshake extension checks the exception type, not the answer.** tools/wire/
  fuzz_decode.py:104-115 asserts the check entry "returns or raises WireError", but a checker that
  returned a wrong dict would still pass; the docstring's "never a wrong answer" is only as strong as
  the library's pass-through (handshake.py returns the decoded object unchanged, so the risk is nil
  today). Worth pinning the returned fields against the frame when the wiring review touches this.
- **N3 - the refusal-line flavour divergence between the languages** (Python names the arriving message
  kind; C++ wraps the generated decoder's line because it has no kind->name registry) - disclosed in the
  report's Open questions as extending item 1's N2. Agree with deferring the alignment to the wiring
  review, where the registry question resolves anyway.

## Plan conformance

The plan (PLAN-p5-handshake.md) names no PLAN-UPDATE or RCA; its binding references are ref/DECISIONS.md
D-006, ref/ARCH-saguaro.md section 1 ("Handshake", Wire 3), ref/PLAN-migration.md P5 item 2 and
docs/design/arch14/D-handshake.md (built on, not a step list). Every requirement, with its commit:

| # | requirement (plan's words) | status |
|---|---|---|
| 1 | two-stage handshake on the new wire schema: stage 1 the engine announces its schema version + capabilities; stage 2 the server sends the settings it resolved | done (1939239b7d - wire/schema.toml:87-140, hello kind 3 / hello_ack kind 4; D-006's addition, the only messages no line protocol carries) |
| 2 | either side refuses a version mismatch with one clear line | done (d3b26536bb - serve/wire/handshake.py:59-84; 46f0518f93 - runtime/wire/handshake.cpp:28-62; one line carrying both values, ERR-12; HandshakeError/handshake_error are WireError/wire_error subclasses, pinned by the tests in both languages) |
| 3 | a library in both languages (runtime/wire, serve/wire) | done (d3b26536bb - serve/wire/handshake.py; 46f0518f93 - runtime/wire/handshake.hpp/.cpp, entry for entry) |
| 4 | tests on a pipe pair | done (d3b26536bb - serve/test_wire_handshake.py over os.pipe(), 11 OK; 46f0518f93 - runtime/wire/tests/wire_handshake_test.cpp over pipe(2)/_pipe, run by tools/test_wire_cpp_handshake.py with the host compiler, 1 OK) |
| 5 | the fuzz entry point extended | done (a40768b964 - tools/wire/fuzz_decode.py drives the check entries and carries the library's frames; seeds 1/42 x 20000 clean, 2715/2739 decoded, reproduced here) |
| 6 | not wired into the live engine yet (P5) | done and verified (0-line diff on serve/server.py, serve/qfn_engine.py, engines/; no importer outside tests/fuzz/generator; the --handshake argv flag and CMake target are item 3's EngineClient wiring, as the report states) |
| 7 | REPORT-p5-handshake.md with "Rules checked" | done (a431df9876, committed; the report's Rules checked section and test table both reproduce exactly) |
| 8 | CPU only, no GPU | done (every run in this review and the report's is CPU: host compiler only, no engine, no card) |
| 9 | regenerated codecs stay pure (schema's own rule: no hand-edited side) | done (1939239b7d + 46f0518f93 - all downstream files emitted by tools/wire/gen.py; --check green at HEAD, 46 messages, sha256:2c352d63...) |

D-006's own test list ("replay both sides, decoder fuzz, schema-version check"): the schema-version check
is this job (item 2 above) and the decoder fuzz is extended here; the recorded-session replay is
PLAN-migration.md P5 item 9's, not this plan's. The report's disclosed non-items (no --handshake argv
flag, no CMake target for runtime/wire, spec.lock untouched - the wire/handshake rules are not tracked
there, and WIRE-* rule ids do not exist in ref/) match the plan's own scope line and item 1's precedent;
BLD-1's build-time generation comes with the wiring, as the report says.

Rules checked: ERR-12 (the mismatch refusal - implemented and pinned in both languages), VER-3 (no spec
lock change, no test outcome weakened: the two regression modules are byte-untouched and the round-trip
coverage grew), VER-6 (this review); D-006 as the decision. The brief's plans/arch-next/SPEC-saguaro.md
path is absent (ref/SPEC-saguaro.md is the spec, as in the previous review) and the plan's WIRE-* rule
ids do not exist in ref/ (0 matches). tools/review_lint.py run on this file: OK.

GPU work owed to the manager: none from this job - CPU-side code only, every check above ran on the
CPU. When P5 item 3 wires the codecs in, the engine-side builds (CUDA + HIP) of whatever they touch are
the manager's, as usual.
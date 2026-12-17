# FIX-REPORT.md - the fix pass on REVIEW-RESULT.md (FIX-FIRST) against PLAN-p5-wire-schema.md

Base: 707b2a5b25 (the review's own commit).  Five fix commits on top, each one finding, named paths
only, no attribution lines:

| # | Finding | Fix | Commit |
|---|---|---|---|
| F1 | `stat` (kind 59) dropped `vram_hit` | FIXED | ee6ae56e20 |
| F2 | `done` (kind 47) dropped `paused_layer`/`paused_chunk`/`paused_at` | FIXED | d007da8713 |
| N1 | gen.py's tokens-decode loop bound used `m.{n}` not `m.{cn(n)}` | FIXED | 775f627417 |
| N2 | the two codecs disagree on the failure contract | NOT FIXED - deferred to P5 items 2-3, see below | - |
| N3 | the validator does not reject a field named `bin` | FIXED | 38a16d7649 |
| N4 | the gen/geni line notes misplace the sampling keys | FIXED | dec03c91d7 |
| N5 | the "bin" fix landed split across commits in the wrong order | NOT FIXED - history hygiene, see below | - |
| N6 | the C++ round-trip is representative, not all 44 | NOT FIXED - a note, not a defect, see below | - |

## What changed, per finding

**F1 - FIXED (ee6ae56e20).** `wire/schema.toml`'s `stat` gains `vram_hit` as an optional f64, in line
order between `ms_tok` and `ram_fetch` - where today's line emits it (generate.cpp:16816-16819 builds
`vhit_s = "vram_hit=%.4f "` and the format string places it there; optional because the engine emits
the key only when the tier sample has a hit rate, `vhit >= 0`).  The message's `line` and `note` now
name the key and say the dashboard's tier series (server.py:6655) and the PROM_STAT gauge
(server.py:6692) read it.  Both codecs and docs/WIRE.md regenerated with tools/wire/gen.py;
--check green (schema hash 332e0865... at that commit).  The round-trip tests pick the field up
automatically - they build samples from MESSAGES - and pass with it in and out.

**F2 - FIXED (d007da8713).** `done` gains `paused_layer`, `paused_chunk`, `paused_at` as optional
i64 fields.  One correction to the review's suggested placement: the review's fix text listed the
three after the newer suffixes' note but the DONE format string (generate.cpp:29133-29141) appends
`lp_note` as the LAST `%s`, after `experts_streamed=` - so the schema's fields sit in true line
order: ..., chain, chunk, experts_streamed, paused_layer, paused_chunk, paused_at (the wire is a
named-key JSON header, so order is cosmetic, but the schema's convention is line order and the
encoder writes in schema order).  The `line` and `note` name the suffix, its P125j origin, and the
consumer (the cancel response, server.py:7810-7815; _parse_done, qfn_engine.py:1729-1735).
Regenerated; --check green (schema hash d28d0477... at that commit); the round-trip tests pass with
the three in and out.

**N1 - FIXED (775f627417).** tools/wire/gen.py:987 now emits the tokens-decode loop's bound as
`m.{cn(n)}.size()`, matching the resize (:986) and the store (:990).  Today's only `tokens` fields
are named `tokens`, not a C++ keyword, so `cn("tokens") == "tokens"` and the generated codecs are
byte-identical - nothing was regenerated, --check stayed green at the same schema hash.  A future
keyword-named tokens field (say `new`) can no longer emit `m.new` in the loop bound.

**N3 - FIXED (38a16d7649).** gen.py's Schema validator now rejects a field named `bin` on a message
that carries a `tokens` field (SchemaError: it would collide with the framing's own payload-length
key, which the encoder writes and the decoder reads).  Pinned in serve/test_wire_codec.py's
test_schema_rules_are_enforced: a tokens-carrying JSON-frame message plus a `bin` field must raise.
The module's 11 tests pass (the new case included - the test was strengthened, none weakened).

**N4 - FIXED (dec03c91d7).** The gen/geni `line` notes now read `GEN <max_new> [k=v ...]
<id,id,...>` and `GENI <max_new> [k=v ...] <file> <id,id,...>` - the keys between max_new and the
ids/file, where today's lines carry them (server.py:2590-2594 builds `GEN{I} <max_new>{keys}
[file]` and appends the ids; generate.cpp:25246's comment says the keys sit between max_new and the
ids; for GENI the file is the first token without an `=`, generate.cpp:25293).  The citations now
name the server writers too (server.py:2590-2594, qfn_engine.py:3095 - both build the head).  The
wire form is unaffected (sampling is a typed kv field either way); regenerated, --check green
(schema hash 0970503b... at HEAD).

## What did not change, and why

**N2 - deferred to P5 items 2-3, as the review itself allows** ("align them or document the
divergence then").  The four divergences (the C++ encode's missing kMaxFrame check, the C++
decode's missing integer-range checks, the C++ decode's silent truncation of a partial token
payload, Python's encode raising UnicodeEncodeError rather than WireError on lone surrogates in a
str field) are all latent - nothing talks over the wire yet, both codecs are generated from one
schema, and aligning them means changing the generator's emitted code on both sides plus the tests
that pin today's behaviour; that is P5 wiring work, not a cheap nit fix.  Recorded here so the
divergence is disclosed until then: when items 2-3 wire both ends in, the C++ side should grow the
cap check in finish_frame, range checks in the int decoders, a loud failure on a payload that is
not whole i32 tokens, and Python's encode should wrap the str-field encode failure in WireError.

**N5 - not fixed: it is history hygiene, not a tree defect.** The review verified the end state is
consistent (--check green at HEAD, re-verified here at every commit above).  Repairing the middle
commits' ordering would mean rewriting two published commits (rebase/filter), which risks more than
the blemish is worth and is outside a fix pass's remit; the fix commits above each carry their
generator and its regenerated codecs in ONE commit, which is the discipline N5 asked for going
forward.

**N6 - not fixed: it is a note, not a defect.** The plan's "round-trip tests in both languages" is
met (the review's own conformance table, item 5); extending runtime/wire/tests/wire_gen_test.cpp
from ~20 representative structs to all 44 is new coverage work for P5's wiring items, not a fix of
anything the review found wrong.

## Tests run (CPU only, one at a time; nothing GPU, no engine, no nvidia-smi)

- `python tools/wire/gen.py --check` - rc 0 at HEAD: "44 messages,
  sha256:0970503b6dddc2a28b43fd2ebc378c54ba59e692786fc107514f345a47dfa5ae" (run after every
  regeneration above; green at each fix commit).
- `python -m unittest serve.test_wire_codec -v` - 11 tests OK (twice: after N3 and again at HEAD
  after N4's regeneration; the new `vram_hit`/`paused_*` fields round-trip in and out, the new bin
  rule raises).
- `python -m unittest tools.test_wire_cpp_codec -v` - 1 test OK: the host `c++` builds
  runtime/wire/tests/wire_gen_test.cpp against the regenerated codec (the widened `Done` struct
  included) and it passes.  CPU only - host compiler, no CUDA/HIP, no engine.
- `python tools/wire/fuzz_decode.py --seed 1 --iterations 20000` - clean, 2687 inputs decoded.
- `python tools/wire/fuzz_decode.py --seed 42 --iterations 20000` - clean, 2732 inputs decoded.
  (The decoded counts differ from the review's 2724/2742 because the four new optional fields change
  the corpus frames the fuzzer mutates - expected; what matters is that both runs are clean and the
  decoder fails loudly or succeeds, never anything else.)

Python: /opt/llm/saguaro/.venv/bin/python (3.13.5).  Temp: none needed; scratch/ untouched by this
pass (the fuzz writes no reproducers when clean).

## Invariants re-checked after the fix pass

- Feature still OFF, byte-identical where it must be: `git diff edc1808e66..HEAD --name-status` is
  all A (added) files - 0 modified, 0 removed; serve/qfn_engine.py, serve/server.py and engines/
  have 0-line diffs; nothing outside the tests, the fuzz and the generator imports serve.wire (the
  test_new_engines_ui/test_priority hits are the unrelated src/*/..._serve_wire.hpp headers).
- serve/qfn_engine.py never hand-edited (standing rule); the generated files carry the GENERATED
  header and --check is CI's gate.
- No test weakened: the only test change ADDS a case (the bin rule); 0 lines removed from any test.
- No GPU: this pass touched a schema, one generator line, one validator rule, two line notes and
  regenerated codecs; the only compilation is the host-compiler C++ test.

## GPU work owed to the manager

None from this fix pass - it stayed CPU-only end to end, as the review's own closing section says
the F1/F2 fix pass does.  The engine-side CUDA + HIP builds remain owed with P5's later items
(2-3: the handshake, EngineClient) when the codecs get wired into the engine and the server, as
before.

## Rules checked

No GPU (no CUDA/HIP test binaries, no engine, no nvidia-smi); worktree containment (every path
read/written relative, nothing outside); scratch/ only for temp (none needed); one commit per
finding with named paths, never git add -A; no Co-Authored-By / Claude-Session / Assisted-by lines;
no git stash, no cd .., no pkill/pgrep -f; no sub-agents; only the plan's test modules, one at a
time; serve/qfn_engine.py untouched; FIX-REPORT.md force-added past the shared info/exclude that
names it (the house way, as with REPORT-*.md and REVIEW-RESULT.md).
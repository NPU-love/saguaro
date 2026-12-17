# REPORT-p5-wire-schema - PLAN-p5-wire-schema carried out (1.4 P5 item 1 started early as new files)

Base: int-14b (edc1808e66). CPU only: no GPU, no engine, no nvidia-smi, no CUDA/HIP binary run.
Everything below is new files plus generated output - the interim line protocol stays in charge;
nothing switches to the wire yet (the plan's own words: "no engine wiring yet", "Nothing switches
to it yet").

## What changed

P5 item 1 (ref/PLAN-migration.md, ref/ARCH-saguaro.md section 1's "Wire 3", ref/DECISIONS.md
D-006; D-006's handshake is item 2, not this job) landed as three commits:

1. **426b0bd341 - the schema and the generated codecs.**
   - `wire/schema.toml` - the one source of every engine<->server message the interim line protocol
     carries today: 44 messages, each with a stable u8 kind, a direction, its text form today (cited
     to serve/qfn_engine.py's parsers and the engine's protocol_printf writers) and typed fields.
     Listed from the current code, not invented: the two TOKEN frames (`token` = today's `T <id>`,
     `batch_token` = `BT <slot> <id>` with the slot in the frame's flags), the eleven server->engine
     commands (`gen`, `geni`, `bgen`, `bgeni`, `stop`, `bstop`, `byield`, `vram_target`, `vlend`,
     `vreclaim`, `quit`) and the thirty-one engine->server events (`ready`, `info`, `pp`, `resume`,
     `reused`, `rhb`, `rdone`, `done`, `bdone`, `badm`, `bq`, `brp`, `bra`, `bre`, `yielded`, `err`,
     `fatal`, `bstat`, `pstat`, `stat`, `hmem`, `kmem`, `bidle`, `vram_report`, `vlent`,
     `vreclaimed`, `session`, `swait`, `saved`, `restored`, `serr`). The framing is ARCH's:
     `u32 length | u8 kind | header | optional binary payload`, little-endian; the TOKEN kinds the
     fixed binary header `{u32 req, u16 n, u16 flags}` + n x i32 and no JSON; every other kind a
     NUL-terminated UTF-8 JSON object whose integer `"bin"` is the payload's byte count. The
     schema's sha256 and proto 3 are embedded in both codecs for the item 2 handshake (ERR-12).
   - `tools/wire/gen.py` - the generator (house pattern of tools/gen_env_switch_table.py:
     GENERATED header, `--check` for CI). It validates the schema (unique names/kinds, kind in the
     u8, known types, one binary payload, token frames exactly req/tokens/flags) and emits:
     - `runtime/wire/wire_gen.hpp` / `wire_gen.cpp` - the C++ codec, namespace `saguaro::wire`:
       one struct per message (`msg_kind`/`msg_name` constants; a field named like a C++ keyword -
       today's `new=` - gets `_` on the C++ side only), `encode_<name>`/`decode_<name>`,
       `split_frame`, `finish_frame`, `wire_error`, `Value`/`Kv` for the k=v lines, and a
       self-contained minimal JSON (the tree has no JSON library and the generated files carry no
       hand-edited side, so the parser/serializer is emitted once into the .cpp).
     - `serve/wire/__init__.py` / `serve/wire/wire_gen.py` - the Python codec: `encode(name, obj)`,
       `decode_frame(data) -> (name, dict)`, `WireError`, `PROTO`, `SCHEMA_HASH`, `MESSAGES`.
     - `docs/WIRE.md` - the wire's documentation (ARCH's schema line names it).
2. **7d4e4436ad - the tests and the fuzz** (both languages' round trips + the decoder fuzz entry).
3. **67a85fbf19 - one codec fix the tests caught**: the generated Python decoder read the payload
   length from the header's field name instead of `"bin"`; regenerated, `--check` green.

Files (all new except the two regenerated-by-fix):

```
wire/schema.toml                          the schema (44 messages)
tools/wire/gen.py                         the generator (--check)
runtime/wire/wire_gen.hpp                 generated C++ codec
runtime/wire/wire_gen.cpp                 generated C++ codec
runtime/wire/tests/wire_gen_test.cpp      the C++ round-trip test (host compiler)
serve/wire/__init__.py                    generated Python package
serve/wire/wire_gen.py                    generated Python codec
serve/test_wire_codec.py                  the Python test module (unittest)
tools/test_wire_cpp_codec.py              compiles + runs the C++ test (unittest)
tools/wire/fuzz_decode.py                 the decoder fuzz entry point (CPU, stdlib only)
docs/WIRE.md                              generated wire documentation
```

Not done, by the plan's own line: no engine wiring, no CMake target yet (the C++ codec is built by
the test driver with the host compiler; BLD-1's build-time generation and the CMake wiring belong
to the P5 items that switch over - item 3's EngineClient), no change to serve/qfn_engine.py or
serve/server.py (0-line diff, verified), and D-006's handshake is item 2.

## Tests run and their results (all CPU only, one at a time)

| command | result |
|---|---|
| `python3 tools/wire/gen.py --check` | rc 0 - "wire codecs are up to date with wire/schema.toml (44 messages, sha256:69ff985b...)" |
| `python -m unittest serve.test_wire_codec -v` | 11 tests OK (all 44 messages round-trip with optionals in and out, byte-identical re-encode; TOKEN/JSON frame layouts; loud failures; encode rejections; --check as a test; the generator's schema rules) |
| `python -m unittest tools.test_wire_cpp_codec -v` | 1 test OK (host `c++ -std=c++17 -Wall -Wextra -Werror` builds runtime/wire/tests/wire_gen_test.cpp against the codec; the test's ~60 checks pass: round trips, escapes, optionals, split_frame, wire_error on every bad frame) |
| `python3 tools/wire/fuzz_decode.py --seed 1 --iterations 20000` | clean - 2724 inputs decoded, the rest failed loudly (WireError), as the wire demands |
| `python3 tools/wire/fuzz_decode.py --seed 42 --iterations 20000` | clean - 2742 decoded |

The C++ codec also compiles clean on its own (`c++ -std=c++17 -Wall -Wextra -Werror
-Iruntime/wire -c runtime/wire/wire_gen.cpp`), and a scratch smoke (scratch/wire/, gitignored)
round-tripped token/bgen/rhb and a truncated frame before the test module existed.

## GPU work owed to the manager

None from this job: the wire is CPU-side code (a schema, a generator, two codecs, tests) and every
check above ran on the CPU. When P5's later items wire the codecs in, the engine-side builds
(CUDA + HIP) of whatever they touch belong to the manager, as usual - nothing here compiles or
runs engine code.

## Open questions

- The `stat` line's third key is today's `[v]ram_fetch=` (the tier picks `vram_fetch` or
  `ram_fetch`); the schema names it `ram_fetch` once (noted in the schema and docs/WIRE.md). If the
  wire-in prefers the tier's own name, it is a one-line schema change + regenerate.
- `kmem` keeps four parallel int lists instead of one record per card (today's line repeats a
  record); noted in the schema. A `records` array-of-objects type would need a new field type in
  both codecs - left out as not worth it for one message.
- The GEN/GENI/BGEN/BGENI sampling key table is the schema's `kv` (ARCH calls sampling "one key
  table"); its ~20 known keys are not typed individually. Typing them is possible later without
  breaking the wire (a kv stays a kv) if a consumer wants per-key types.
- `info` and `vram_report` are k=v maps by design (their keys are the engine's to choose); a typed
  subset can grow beside them if the server ever needs one.

## Rules checked

- No GPU: no CUDA/HIP test binaries, no engine build, no nvidia-smi; the C++ test builds with the
  host compiler only.
- Worktree containment: every path read/written is inside the worktree, relative; temp files and
  command output under scratch/ (scratch/wire/).
- Commits after each step, named paths only, no `git add -A`; no Co-Authored-By / Claude-Session /
  Assisted-by lines; no `git stash`; serve/qfn_engine.py untouched (never hand-edited, per the
  standing rule - and this job does not touch the engine at all).
- Only the plan's test modules run, one at a time (serve.test_wire_codec, tools.test_wire_cpp_codec,
  tools/wire/fuzz_decode.py); no test weakened; no sub-agents.
- Generated files carry no hand-edited side: everything downstream of wire/schema.toml is emitted by
  tools/wire/gen.py and gated by `--check`.
# REPORT-p1-stdout-swap - 1.4 P1 item 15: the engine stdout carries only protocol frames

PLAN-p1-stdout-swap.md, ref/ARCH-saguaro.md section 1's "Protocol fd". No GPU was run, built-against or
touched: every check below is CPU-only (compiles and the two CPU tests); the card-run list is section 6.

## 1. What the plan asked, and what each item maps to

| Plan item | Commit | What landed |
|---|---|---|
| 1. each engine main dups the real stdout fd for the protocol writer, points fd 1 at stderr, _O_BINARY on Windows | `28a892aef8` | the protocol writer + the swap in the seven mains + every stdout write routed through it |
| 2. tools/lint/stdout_lint.py, failing on direct stdout writes outside the protocol writer, expiring allowlist | `b9163263fa` | the lint + tools/lint/stdout_allowlist.txt (274 files, 1855 grandfathered writes, expiring 2027-06-14) |
| 3. CPU test: an engine-like harness prints junk to stdout, the protocol stream stays clean | `734c08f576` | tests/stdout_swap_test.cpp + its CMake registration |
| 4. this report, mapping 1-3 to commits, with "Rules checked" | (this commit) | |

## 2. What changed, and why

### The protocol writer (item 1, first half)

`include/maya/platform/protocol_out.hpp` (namespace `maya::platform`) and
`engines/qfn/include/strata/platform/protocol_out.hpp` (`strata::platform`) - header-only, identical modulo
the namespace and the path comment (verified with a diff):

- `protocol_init()` - serve's first act: `dup(1)` (the server's pipe) becomes the protocol fd, the dup is set
  `_O_BINARY` on Windows (`_setmode`, the plan's Windows clause), then `dup2` points fd 1 at stderr. A failed
  dup/dup2 is said on stderr and leaves fd 1 alone (the engine serves as it always did rather than not
  serving). Called once, before any thread starts.
- `protocol_write()` / `protocol_printf()` - the dup'd fd written directly, one `write(2)` per call: a line
  arrives whole however many threads emit (the writers need no lock); a line past the 4 KiB stack buffer is
  formatted on the heap, never truncated.
- `protocol_fd()` / `protocol_swapped()` - the fd in use and whether the swap happened.
- **The pre-init fallback**: before `protocol_init()` the fd is 1, so a line written outside serve mode
  (`--version`, `--families`, a CLI check) lands exactly where it always did. This is what makes converting
  every stdout write in the mains behaviour-preserving in both modes.

### The swap in the seven engines (item 1, second half)

The plan names QFN generate.cpp, DS4 ds4_main.cpp and the GLM/MM3/Hy4/IK2/Ling/ERNIE mains. ERNIE has no
main of its own - it runs on saguaro-ds4 (saguaro.py:668-679, "ERNIE-5.5-Flash-Preview on the same engine")
- so the seven are:

| Engine | Binary | Swap site |
|---|---|---|
| GLM | saguaro-glm | `glm_pack_generate()`, `if (o.serve)` - src/program/generate.cpp |
| DS4 + ERNIE | saguaro-ds4 | top of `serve()` - src/ds4/ds4_main.cpp |
| MM3 | saguaro-mm3 | the `if (serve_mode)` block in main - src/mm3/mm3_main.cpp |
| Hy4 | saguaro-hy4 | top of `serve()` - src/hy4/hy4_main.cpp |
| IK2 | saguaro-ik2 | main, `if (serve)` right after arg parsing (before the first NOTE) - src/ik2/ik2_main.cu |
| Ling | saguaro-ling | top of `serve_loop()` - src/ling/ling_main.cu |
| QFN | saguaro-qfn | main, `if (o.serve)` right after arg parsing (--version/--families return before it) - engines/qfn/src/program/generate.cpp |

**Decision recorded**: the swap runs at the start of the serve session, not at the literal top of `main()`.
The threat the plan names is the protocol ("a stray printf/puts/cout can never corrupt the protocol"), and
the protocol exists only under `--serve` (serve/server.py spawns `[exe, "--serve", ...]`); swapping in CLI
modes would send every bench/check report to stderr and break the tools that read those stdout reports.
ARCH's "At startup the engine does three things" is read as the start of the protocol session.

### Every stdout write in the seven mains goes through the writer

With the swap in place, anything still written to fd 1 would be harmless (it lands on stderr) - but anything
written to fd 1 that the SERVER reads would be lost, so the rule applied is: every stdout write in a served
engine's main goes through the writer, and only the writer reaches the pipe.

- All 797 `std::printf` sites in the seven mains became `protocol_printf` (glm 82, ds4 70, mm3 63, hy4 46,
  ling 56, ik2 208, qfn 272 - mechanical rename, arguments untouched; the CLI reports keep their behaviour
  through the pre-init fallback). Their now-dead `std::fflush(stdout)` lines were dropped (277) and the four
  comma-form flushes in ik2 folded into the call.
- Non-printf stdout writes: ling's CLI `--print-text` `fwrite` and qfn's HMEM/KMEM `fwrite`s became
  `protocol_write` (the HMEM/KMEM lines are protocol - serve/qfn_engine.py parses them; the comment's "one
  write" guarantee holds, `protocol_write` is one `write(2)`).
- IK2 needed no classification: the server reads its plain stdout lines too (the pre-READY head lines become
  the Monitor's facts and the log, serve/server.py:1828-1846, 1905-1912, 1973-1980; "decode stats:" /
  "prefill stats:" / "prefill sources:" are parsed per request), so every stdout write in ik2_main.cu is
  writer-bound.
- The protocol emitters beside the mains went with them:
  - `include/maya/program/read_beat.hpp` - the RHB beat (all six non-QFN engines; it can run on a pipeline
    thread - one `protocol_printf`, no lock needed).
  - `engines/qfn/include/strata/core/device_error.hpp` - the FATAL sticky-device-error line.
  - `include/maya/program/exit_save.hpp` - `INFO exit_save_s=...` is a protocol line (the server's `close()`
    waits for it), but `Exit` took `FILE* out = stdout`: after the swap that stream is stderr and the line
    would be lost. The parameter became `bool say = true` through the writer; glm/ik2 pass their serve flag
    exactly where they passed `o.serve ? stdout : nullptr` / `serve_maya ? stdout : nullptr`; mm3/hy4/ling
    keep the default. `tests/exit_save_test.cpp` follows the API and captures the line by pointing fd 1 at a
    file - the swap's own shape.

### The lint (item 2)

`tools/lint/stdout_lint.py` scans every C/C++ source under `src/`, `engines/qfn/src/`, `include/` and
`engines/qfn/include/` (.c .cc .cpp .cu .cuh .h .hpp) with a scanner that skips comments and string literals
(one master regex: strings, char literals - digit separators kept out - line and block comments first, then
the hits). It fails on a direct write to stdout in code: `printf`/`vprintf`, `puts`/`putchar`,
`fprintf(stdout, ...)`, `fputs`/`fputc`/`fwrite` with `stdout`, `std::cout`/`std::wcout`, `write(1, ...)`/
`_write(1, ...)`; the family's other spellings (`snprintf`, `fprintf` to another stream, `pwrite`) are not
matches. The seven mains, `read_beat.hpp`, `device_error.hpp`, `exit_save.hpp` and the two `protocol_out.hpp`
are clean and stay off the list.

The allowlist (`tools/lint/stdout_allowlist.txt`, generated, one entry per line
`<path> <count> expires:<date>`): 274 files, 1855 writes - the tests, the parity tools, the benches, the Mac
engines (`src/metal`, `src/ik2/metal`: not in the plan's engine list) and the CLI tools beside the engines
(`device_main.cpp`, `gguf_reader.cpp`, `dequant.cpp`, the `*_main.cpp` benches). The ratchet: a file's count
may go down, never up; an entry whose date passed fails the lint whether the count grew or not (migrate the
file, or renew). `--update` rewrites the counts and keeps the expiries. Expiry chosen: 180 days
(2027-06-14) - see open question 2.

### The CPU test (item 3)

`tests/stdout_swap_test.cpp`, registered beside `exit_save_test` under `MAYA_BUILD_TESTS`
(`add_test(NAME stdout_swap_test ...)`). An engine-like harness in one process: fd 1 stands in for the
server's pipe, fd 2 for the engine log, both captures files in the temp dir (the swap's mechanics -
`dup`/`dup2`/`write(2)` - are the same on a file as on a pipe, and the test stays portable and GPU-free).
It checks: the pre-init fallback (a `protocol_printf` before the swap lands on fd 1); after
`protocol_init()`, junk through every stray spelling (`printf`, `puts`, `fprintf(stdout)`, `fputs`,
`fwrite`) reaches the stderr capture and none of it the server's capture; the writer's lines - READY, T, a
5000-byte line (the heap path), a raw `protocol_write` - arrive in the server's capture exactly, in order;
no protocol line on the log. Portable wrappers for the Windows `_*` spellings (the `_O_BINARY` branch itself
is the manager's to run on Windows - open question 4).

## 3. Files

Changed (step 1, `28a892aef8`): `include/maya/platform/protocol_out.hpp` (new),
`engines/qfn/include/strata/platform/protocol_out.hpp` (new), `include/maya/program/read_beat.hpp`,
`include/maya/program/exit_save.hpp`, `engines/qfn/include/strata/core/device_error.hpp`,
`src/program/generate.cpp`, `src/ds4/ds4_main.cpp`, `src/mm3/mm3_main.cpp`, `src/hy4/hy4_main.cpp`,
`src/ling/ling_main.cu`, `src/ik2/ik2_main.cu`, `engines/qfn/src/program/generate.cpp`,
`tests/exit_save_test.cpp` (13 files, +1131/-1104).
Added (step 2, `b9163263fa`): `tools/lint/stdout_lint.py`, `tools/lint/stdout_allowlist.txt`.
Added (step 3, `734c08f576`): `tests/stdout_swap_test.cpp`, `CMakeLists.txt` (+7: the test's registration).
Untouched by design: `serve/qfn_engine.py`, `serve/server.py` and the rest of `serve/` (no hand-edit rule
owed nothing - the server side needs no change: it reads the same pipe, and the lines are byte-identical).

## 4. Tests run, and their results (all CPU-only, one at a time)

| Check | Command | Result |
|---|---|---|
| the new CPU test (item 3) | `g++ -std=c++20 -O2 -Iinclude tests/stdout_swap_test.cpp` then run | **ok** (0 failures) |
| its negative control | the same build with `protocol_write` temporarily pointed at fd 1 | **fails as it must** (server-capture mismatch, protocol on the log) - the test really tests the swap; the header was restored byte-identical (diff verified) and the test re-passed |
| exit_save_test (API changed) | `g++ -std=c++20 -O1 -Iinclude tests/exit_save_test.cpp` then run | **ok** |
| the lint on the tree | `python3 tools/lint/stdout_lint.py` | **ok** - 274 allowlisted files, 1855 grandfathered writes, no new ones (rc 0); ~12 s |
| the lint's negative cases | a temp file with a real printf (fails, rc 1); printfs inside comments/strings/`snprintf`/`fprintf(stderr)` (not flagged); an entry's expiry moved to 2020-01-01 (fails) | all as intended |
| syntax: the six .cpp mains + qfn's main | `g++ -std=c++20 -fsyntax-only` with the CUDA annotation stubs and the targets' include dirs | all pass |
| compile: ik2_main.cu (the one main with device code) | `/usr/local/cuda/bin/nvcc -std=c++20 -c ... --generate-code arch=compute_80,code=sm_80` | **compiles**, 0 errors; the 7 warnings are the file's own never-referenced ones (`split_order_lane` et al.), pre-existing |
| the two headers standalone | `g++ -fsyntax-only` on a TU including each | pass |
| read_beat.hpp | `g++ -fsyntax-only` on a TU calling `beat()` | pass |

No GPU test binary was run, no engine started, no `nvidia-smi` (the nvcc above only compiles - no card
touched). The plan named no existing test module; `exit_save_test` was run because step 1 changed its
header's API and it had to keep passing.

## 5. Open questions

1. **The Mac engines are outside the plan's list.** `src/metal/main.cpp` + `src/metal/serve.cpp` (maya-metal)
   and `src/ik2/metal/ik2_metal_main.cpp` (saguaro-ik2-metal) have `--serve` modes with stdout `printf`s;
   the plan names seven mains and these are not among them, so they keep their stdout writes and sit on the
   expiring allowlist. If they should swap too, the writer header ports as-is.
2. **The allowlist expiry (2027-06-14, 180 days) is a choice, not a rule** - the plan says "an expiring
   allowlist if needed" without a date. The manager may want a different horizon; `--update` rewrites the
   counts and keeps the dates.
3. **`exit_save::Exit`'s API changed** (`FILE* out = stdout` -> `bool say = true`). Every in-tree call site
   is updated (glm, ds4 via the shared header's defaults, mm3, hy4, ik2, ling, the test); an out-of-tree
   user of the header would need the same.
4. **Windows is untested here.** The `_O_BINARY` branch of `protocol_init()` compiles in shape but no
   Windows run happened in this worktree; the test's Windows wrappers (`_dup`/`_dup2`/`_open`) are
   unexercised.
5. **IK2's stdout is not "protocol only" in the Wire-3 sense** - its startup head lines share the pipe with
   the protocol lines (the server sorts them by prefix; serve/server.py:1828-1846). That is the design the
   server already implements; the swap preserves it exactly (the lines still reach the server). Wire 3's
   frame protocol would retire the head lines when it lands.
6. **The swap site is the serve entry, not the literal top of `main()`** (section 2's recorded decision). If
   the manager reads the plan as "top of main() in every mode", the change is mechanical - but CLI modes
   would then send their reports to stderr, breaking the tools that read them (e.g. tools/maya_quant/kl_eval.py
   reads a CLI engine's SCORE line from stdout).

## 6. GPU work owed to the manager (none run here)

1. Build all seven engines for the manager's cards (the syntax/compile checks above are not a build).
2. Per engine, one served conversation through serve/server.py: READY/INFO/VRAM/NOTE head, T/DONE/STAT/PP
   per request, RHB beats during a prompt read, NOTE sessions, RESUME on a continued prompt - byte-identical
   to the pre-swap wire (the lines are unchanged; only the fd they travel on is).
3. saguaro-ik2 specifically: the pre-READY head lines still reach the server (the Monitor's facts,
   `ik2_log_facts`), and "decode stats:"/"prefill stats:"/"prefill sources:" still parse.
4. saguaro-qfn specifically: the batch wire (BQ/BT/BDONE/BRA/BRE/BRP/BADM/BSTAT/PSTAT/BIDLE), the HMEM/KMEM
   gauge lines, the RHB beats, and the FATAL sticky-device-error line (its device_error_test on the card).
5. QUIT on each engine: the `INFO exit_save_s=` line arrives and the server's close() waits on it (the
   exit_save API change's runtime half).
6. A stray-write drill on one engine (e.g. DS4 with SAGUARO_DS4_WATCHDOG_S): the engine log (stderr) still
   takes the debug lines, the protocol pipe stays clean.
7. Windows: the `_O_BINARY` protocol fd and the `_dup`/`_dup2` test path (windows.yml).
8. `ctest` for `stdout_swap_test` and `exit_save_test` in the manager's CPU CI (both pass standalone here).

## 7. Rules checked

- No GPU: no CUDA/HIP test binary run, no engine started, no `nvidia-smi` (the nvcc call only compiles);
  the GPU list is section 6, for the manager.
- Stayed inside the worktree: every path relative (the one absolute path is the sanctioned venv-free toolchain
  check `which`/`ls` of /usr/local - read-only, and /usr/local/cuda/bin/nvcc for the compile); temp files and
  command output under scratch/ only (convert_stdout.py, the header check TUs, ik2_syntax.log, the
  allowlist backup, the negative-control binaries - all untracked, scratch/ gitignored); nothing read,
  listed or written outside it.
- No cd, no git stash, no pkill -f/pgrep -f, no sub-agents; every step done in one request at a time.
- Run only the test modules the work needed, one at a time: stdout_swap_test (the plan's item 3) and
  exit_save_test (its header's API changed in step 1); the lint is a tool, run as the plan's item 2 asks.
- serve/qfn_engine.py never touched by hand (it was never touched at all); engines/qfn's own
  extract_qfn_engine.py rule owed nothing this run.
- Committed after each numbered step (28a892aef8, b9163263fa, 734c08f576), `git add` by name only, never
  `git add -A`; this report force-added past the shared info/exclude that names it, the house way; no
  Co-Authored-By / Claude-Session / Assisted-by lines.
- No questions asked, unattended: every ambiguity decided and recorded (sections 2, 5, 6).
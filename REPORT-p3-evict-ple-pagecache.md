# REPORT-p3-evict-ple-pagecache - PLE rows (rank 4) and the weight files' page cache (rank 2) as Evictables

Base `saguaro/q1-int-p3a` (tip `bcd95ddcbc`). Plan: `PLAN-p3-evict-ple-pagecache.md` (items 1-3), ref
`ARCH-saguaro.md` 5.3, `SPEC-saguaro.md` MEM-7, `P3-BREAKDOWN.md`'s p3-evict-ple-pagecache line.
CPU only: no GPU, no engine build, no `nvidia-smi`. Three numbered steps, three commits, this report
force-added past the shared `info/exclude` that names it (the house way); `PLAN-*` and `ref/` stay
untracked, `scratch/` stays out.

## Summary

- **Item 1** (`235206fc7a`): the adapter `engines/qfn/src/program/evict_ple_cache.{hpp,cpp}` -
  `PleRows` (rank `ple_rows`, `Owner::ple`) and `WeightPageCache` (rank `page_cache`,
  `Owner::weights`), both `saguaro::mem::Evictable` over p3-broker-lib's interface, plus the
  platform layer (`system_page_hooks`: Linux mincore + `posix_fadvise(POSIX_FADV_DONTNEED)`;
  macOS/Windows the no-op that says so, once).
- **Item 2** (`816467de07`): `EvictRegistry` + `evict_registry()` in the same files - where
  p3-grow-path finds both; `add_to(Broker&)` hands them over. Nothing calls release in this job.
- **Item 3** (`653654787c`): `engines/qfn/src/program/evict_ple_cache_test.cpp`, 60 checks, + the
  CMake seat beside the other `src/program` CPU tests.
- The ranks are read from the compiled table (`config::kGiveWayOrder` via `give_rank(id)`), never
  retyped (D-002); the test pins `ple_rows` = 4 and `page_cache` = 2.
- The plan's Don kept: `--ple-io`'s behaviour at load is untouched (`generate.cpp` not modified).

## What changed, per item

### Item 1 - the two evictables and the platform layer (`235206fc7a`)

`engines/qfn/src/program/evict_ple_cache.hpp` (declarations + the why) and `.cpp` (arithmetic +
platform layer), namespace `strata::program`:

- `give_rank(id)` - the rank of a table id, read from `config::kGiveWayOrder`, never retyped
  (D-002). An unknown id answers -1: no table step carries it, so the evictable is never given
  through - the safe direction.
- `FileRange` - one file range the engine has mapped or read (`fd`, `path`, file `offset`/`length`,
  the mapping `base`; `base` null = read without a mapping, no resident read).
- `PageHooks` - every OS contact goes through one (`resident(base, length)` = mincore; `drop(fd,
  offset, length)` = DONTNEED). An unset hook answers 0/false: an unwired evictable gives nothing.
  The CPU test drives the arithmetic with fakes; the real layer is the only OS-facing code.
- `PleRows` (MEM-7 rank 4, `Owner::ple`, Q17): the `--ple-io ram` table (ple_auto.hpp's ram arm;
  load region ~G:7982-8083) can drop rows to the file path and read them back - `releasable` is
  the resident rows beyond what `--ple-io auto` needs to stay correct, x the format's row bytes.
  The keep is the engine's figure at load: on Metal the decode window's bytes
  (`strata::metal_engine::ple_auto_window_bytes`, G:207, counted with the tier at G:8122), elsewhere
  the auto rule's room arithmetic. `release` drops the TAIL rows (whole rows, rounded up - a row is
  the unit the file path reads back; the Broker caps what it takes) with one hook call over the
  table file's byte range, counted only when the platform ran the drop. The figure answers on the
  host's slots; a device slot answers 0.
- `WeightPageCache` (MEM-7 rank 2, `Owner::weights`): the weight/expert files the engine mmaps or
  reads. `releasable` is the mincore resident bytes over the registered ranges; `release` walks the
  ranges in order and DONTNEEDs each contributing one whole (the file range is the unit the engine
  registered and the unit DONTNEED takes), the count capped at the ask; a refused range gives
  nothing and the walk moves on. On macOS/Windows the rank gives nothing at all, said once (the OS
  reclaims the cache itself). `Owner::weights` tags both file kinds - the rank decides the give
  order, the owner tags the Ledger's counters (MEM-1).
- `system_page_hooks()` (`.cpp`): Linux - mincore over the page-aligned span (resident pages x the
  page size) and `posix_fadvise(POSIX_FADV_DONTNEED)`; macOS/Windows - the no-op that says so: one
  note on the first drop, then silent (the Broker's walk asks every grow; a line per grow would
  bury the log).

### Item 2 - the registry (`816467de07`)

`EvictRegistry` (same files): one process-wide holder of the two evictables; `ple_rows()` /
`page_cache()` reach them, `add_to(Broker&)` hands both to the Broker (the pointers it holds are
the registry's members'). `evict_registry()` is the one instance - a function-local static: the
Broker holds the evictables by pointer, so the registry must outlive it (thread-safe init, C++11).
Nothing calls release in this job: the engine's load region sets the figures (PleRows' table and
keep, the page cache's ranges, the platform hooks) when the files are mapped, and the Broker's walk
(`give_through_table`) is release's only caller once they are.

### Item 3 - the test and the CMake seat (`653654787c`)

`engines/qfn/src/program/evict_ple_cache_test.cpp` - 60 checks, the broker_test pattern, no GPU, no
model, no engine, no temp file:

- the ranks read from the table (`ple_rows` 4, `page_cache` 2 - the plan's two; an unknown id
  matches no step) and carried by the two evictables (owners, cost 1.0);
- `PleRows`' releasable arithmetic on a fake table: ram locks the whole table; releasable = the
  rows beyond the keep x row_bytes; the host's slots answer, unified once, a device slot 0; a keep
  past the table never wraps; the Metal wiring's shape (the keep = `ple_auto_window_bytes()`'s
  bytes over the row bytes);
- `PleRows`' release with a fake platform hook: the tail rows drop whole (900 bytes = 10 x 90), a
  partial row rounds up, the ask caps at the droppable and the rows stop at the keep, DONTNEED on
  the table file's right byte range each time (fd 7: `990*90/10*90`, then `988*90/2*90`, then
  `400*90/588*90`), want 0 and a device slot give nothing, a refused drop gives nothing and the
  rows stay counted, unwired is inert;
- `WeightPageCache`: releasable = mincore over the mapped ranges (the unmapped range contributes
  nothing; host slots answer, device 0); release DONTNEEDs the contributing whole file ranges in
  order capped at the ask (fd 3 `[0,1MB)` then fd 4 `[1MB,2MB)` for a 400-byte ask), a refused
  range gives nothing and the walk moves on, nothing resident / unwired / no ranges all inert;
- the registry: `evict_registry()` is one instance, `add_to` registers both with the Broker, and
  the table's order stands across the two ranks - grow with no free bytes gives rank 2 first
  (`mem.give{from_owner=weights,bytes=1000,for_conv=9,rank=2}`) then rank 4
  (`mem.give{from_owner=ple,bytes=9000,for_conv=9,rank=4}`), DONTNEED on the page-cache range then
  the drop over the table file's whole row range; free bytes still come first (no give with room).

`engines/qfn/CMakeLists.txt`: the target seats in the `SAGUARO_BUILD_TESTS OR
SAGUARO_BUILD_CONVERSATION_TESTS` block beside the other `src/program` CPU tests (include dirs:
`src/program` + the top's `include/` for the generated tuning table the ranks are read from;
`runtime/mem/include` is directory-scoped above). The platform layer compiles with it, no engine
involved.

## Files

| file | change |
|------|--------|
| `engines/qfn/src/program/evict_ple_cache.hpp` | new - the two evictables, `FileRange`, `PageHooks`, `give_rank`, the registry |
| `engines/qfn/src/program/evict_ple_cache.cpp` | new - the arithmetic, the platform layer, the registry's instance |
| `engines/qfn/src/program/evict_ple_cache_test.cpp` | new - the CPU test, 60 checks |
| `engines/qfn/CMakeLists.txt` | the test target + ctest seat (one block beside the other src/program CPU tests) |
| `scratch/p3-evict-ple-pagecache/` | untracked: the smoke TUs, the configure/build logs, the qfn-build dir |

Nothing else touched: `generate.cpp`, `serve/qfn_engine.py`, ple_auto.hpp and the `--ple-io` load
path are untouched (the plan's Don).

## Tests run and their results (CPU only, one at a time, the plan's modules only)

| module | how | result |
|--------|-----|--------|
| `evict_ple_cache_test` | `g++ -std=c++20 -Wall -Wextra -Werror` build + run | **60 checks OK** |
| `evict_ple_cache_test` | same, under ASan+UBSan (`-fno-sanitize-recover`) | **60 checks OK**, clean |
| `evict_ple_cache_test` | cmake configure (CPU, CUDA/HIP off) + build + `ctest -R "^evict_ple_cache_test$"` | **1/1 Passed** |
| `ple_auto_test` | `g++ -std=c++20 -Wall -Wextra` build + run | **61 checks passed** |
| `ple_auto_test` | cmake build (`-DSAGUARO_BUILD_CONVERSATION_TESTS=ON` - its existing seat) + `ctest -R "^ple_auto_test$"` | **1/1 Passed** |

Scratch smokes (not test modules, under `scratch/p3-evict-ple-pagecache/`):

- `tu_smoke.cpp` - 9 checks OK: the ranks read 4/2, the releasable arithmetic, both evictables
  inert unwired, the Linux hooks filled, the registry one instance, `add_to` registers both.
- `tu_pagehooks.cpp` - the REAL Linux layer on a real temp file: mincore sees the touched pages of
  a shared mapping resident (65536 of 65536), `posix_fadvise(DONTNEED)` succeeds on the fd, the
  read-back after the drop is the file's truth. The caveat it printed (open question 1): the
  still-mapped, touched shared range kept its pages through the DONTNEED (65536 after) - best-effort
  while mapped, the same pair the engine's own cleanup runs (`expert_source.cpp:879-882`).

No GPU work was run or needed for the branch itself: no CUDA/HIP test binary, no engine, no
`nvidia-smi`.

## GPU work owed to the manager

- **None owed by this branch** - the adapter is CPU-only library code; no engine binary, kernel or
  card path changed.
- P3-BREAKDOWN's line names **CB1 smoke** as this item's card check: it belongs to the job that
  WIRES the adapter into the engine (p3-grow-path / the load region G:7980-8090, after
  plan-at-load) - the give-way over a real `--ple-io ram` table and real weight files on a card.
- The Metal-side keep derivation (`ple_auto_window_bytes()` over the row bytes) is Mac-gate work at
  that wiring, not this branch's.

## Rules checked

- **MEM-7 ranks 2/4** - `page_cache` (2) and `ple_rows` (4) are the table's steps, read from
  `config::kGiveWayOrder` and never retyped (D-002); the test pins both, and the Broker's walk gave
  through them in the table's order (rank 2 before rank 4, one `mem.give` line each - MEM-7's one
  log line per give).
- **CTX-5** - contexts not in use cost nothing: the bytes these evictables give never touch a
  context's guarantee. PLE rows read back from the table file's path (the mode moves where the
  bytes are read from, never what they are - ple_auto.hpp's exactness); the page cache is a cache -
  the smoke's read-back after the drop is the file's truth. Nothing here changes load memory or
  makes it depend on `max_context`.
- Also checked while building: **D-002** (the order is the compiled table's; the test pins it),
  **Q17/MEM-1** (`Owner::ple` named and charged; the owner tags the Ledger's counters),
  **ARCH 5.3** (the `Evictable` interface method-for-method), **MEM-5** (grow never refuses - the
  registry's Broker check ends `granted`, and free bytes come first).

## Open questions for the manager

1. **DONTNEED on a still-mapped range is best-effort** (the smoke's evidence): on this host
   `posix_fadvise(DONTNEED)` does not evict the pages of a mapped, touched shared range (mincore
   stayed 65536; the pages are mapped, mapcount > 0), and `madvise(MADV_DONTNEED)` left them too.
   The engine's own "leave the page cache as it was" pair (`expert_source.cpp:879-882`) is the same
   best-effort. For ranges the engine KEEPS mapped, the load-region wiring decides: munmap-then-
   fadvise, madvise where it works, or accept best-effort (the kernel reclaims the cache itself).
   The hook shape (`fd`, `offset`, `length`) takes any of these; the plan named fadvise and that is
   what is implemented.
2. **PleRows' drop on a LOCKED table**: the `--ple-io ram` table is mlocked; fadvise DONTNEED on
   the table file does not evict locked pages. The real mechanism (munlock + madvise/munmap of the
   row range, re-mmap on read) is the load region's to wire; the adapter models the drop as the one
   hook call over the table file's byte range the plan describes, and the hook takes the real call.
3. **The keep figure outside Metal**: the plan pins Metal's window (`ple_auto_window_bytes()`);
   the figure the auto rule leaves elsewhere (its room arithmetic) is the engine's at load - the
   load region sets `set_keep_rows`; the adapter takes it as input (tested with a fake).
4. **`Owner::weights` also tags the expert files' cache** (the rank decides the give order; the
   owner tags the Ledger's counters - MEM-1). If a separate tag for the expert files' cache is
   wanted, it is a one-line change plus the Ledger's row.
5. **The macOS/Windows no-op path** (`#else` in `system_page_hooks`) compiles only where it lives
   and could not run on this Linux host; the Linux path is smoke-tested on a real file (above) and
   the unit test drives the arithmetic with fake hooks everywhere.
6. **`give_rank`'s unknown id answers -1** (never given through - the safe direction); no caller
   can hit it with the two ids this adapter owns.
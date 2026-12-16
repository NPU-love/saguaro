# REPORT-paul-kv-180k.md

The job: `./PLAN-paul-kv-180k.md` - v1.3.10-rc1 still cannot hold a ~180K conversation on Paul's 24 GB P40
(`./ref/paul.out`: `ERR no VRAM is left for this request's context (180268 tokens)` ... six times over, with
`--kv-resident 32768`, `--resident-budget-gib 8`, `--max-context 1048576`, `SAGUARO_ELASTIC_SLOTS=1` + `_GIVE=1`),
under Ken's binding rule (SPEC CTX-1/CTX-3, `./ref/RCA-paul-164k-20261215.md`): **a conversation within the
configured max context is never refused; the configured context is guaranteed at load, else the config is rejected
at load/setup with numbers.** Base `saguaro/q1-rel-1310-rc1`, worktree `saguaro/q1-paul-kv-180k`.

No GPU work was done here: no CUDA/HIP test binaries, no engine run, no nvidia-smi. Everything below was verified
on the CPU (the house pattern: `g++ -fsyntax-only` over a CUDA stub for the engine source, pure-header arithmetic
as compiled C++ tests, fakes for the driver). The card checks for the manager are in section 4.

Commits (named-path, no attribution lines):

| commit | what |
|---|---|
| `f4189040cb` | item 3: the relief's deep give + the CTX-3 load guarantee (generate.cpp, kv_ctx_guarantee.hpp, its CPU test, CMake) |
| `0c998bb197` | item 4: `serve/test_paul_kv_180k.py` (13 tests) |
| `4dd8d89e55` | the CHANGELOG bullet under Saguaro 1.3.10-rc1 |
| (this commit) | this report (force-added past the shared exclude's line naming it, the house way) |

One stale instruction, noted: the plan's surroundings reference `engines/qfn/serve/server.py` and
`tools/saguaro/extract_qfn_engine.py`. Neither exists; commit `3b064de7d9` deleted the generator and made
`serve/qfn_engine.py` the source ("This file is the source: edit it directly"). Editing the driver was therefore
correct by construction - and this fix needed no driver change at all (section 3).

## 1. Item 1 - the budget on that card, from the code and Paul's numbers

Arithmetic scripts and outputs: `scratch/paul-kv-180k/budget.py`, `budget2.py` (outputs `budget1-out.txt`,
`budget-out.txt`; scratch, not committed). Model figures from `tools/qwen4/models.json` + `tools/qwen4_fit.py`
(the same `qwen4_fit.fit` the setup's own check prices from, `serve/test_paul_kv_giveway.py:377`).

**The model** (Qwen4-35B-A3B UD-Q4_K_XL, 40 layers of 256 routed experts):

- weights on disk: **23.02 GiB**; dense fraction 0.0570 -> must-stay (attention, embeddings, shared expert,
  router): **1.31 GiB**; routed experts: **21.71 GiB**.
- QSA (full-attention) layers: **10 of 40** (interval 4).
- K/V bytes per token per QSA layer, int8: **1056 B** (K 2x256 + V 2x256 + 32 B scales; `kv_per_slot`,
  `engines/qfn/src/core/layer.cpp`) -> all 10 layers: **10560 B/token = 10.31 KiB** (the engine's own
  `INFO kv_bytes_token=` line, `engines/qfn/src/program/generate.cpp:15945`).

**The card and the config** (one Tesla P40, 24 GB; `--max-context 1048576 --resident-budget-gib 8
--kv-resident 32768`, `SAGUARO_ELASTIC_SLOTS=1` lean + `_GIVE=1`):

- `qwen4_fit.fit`: expert room (the auto-sized cache's room - the give-way room): **20.3 GiB**; experts computed
  on the CPU from RAM: 1.43 GiB; must-stay per card: 3.7 GiB.
- must-stay on the card, itemised: dense 1.31 + resident K/V window 0.32 + activations 1.4 + reserve 0.68 =
  **3.72 GiB**. The window is `--kv-resident 32768`: 32768 cells x 10560 B = **330 MiB** of VRAM.
- slot budget (lean): `min(SAGUARO_ELASTIC_SLOTS_MIB default 1024 MiB, reserved)` = **1024 MiB**.
- expert RAM tier: `--resident-budget-gib 8` -> **8.00 GiB**.
- the minimum expert residency the engine keeps: `give_floor = 128` slots (`generate.cpp:17070`), one slot
  ~2.17 MiB (21.71 GiB / 40x256) -> **~278 MiB**. That floor is the ROUTINE give's; an admission, a decoding
  slot's grow, the solo window, YaRN - and since `f4189040cb`, the context backing's relief - give to the working
  minimum 0 (evicted experts compute from the RAM tier).

**The conversation's K/V** (the host tier, int8 - see section 2 for where it lives):

| tokens | pinned host K/V (one conversation) |
|---|---|
| 131072 | 1.29 GiB |
| 164374 | 1.62 GiB |
| 180268 | 1.77 GiB |
| 200000 | 1.97 GiB |
| 262144 | 2.58 GiB |
| 400000 | 3.93 GiB |
| 1048576 | 10.31 GiB |

**The VRAM-side context-scaled arrays** (SAGUARO_KV_VRAM_ELASTIC's follow pools - the thing that actually
refused): per cell, page table 1 B + pooled keys 128 B x 10 layers + scores 4 B = **1285 B/cell** (~1.25 KiB),
plus RoPE rows 256 B/cell shared, backed to 262144 at load (`kRopeBase`, `layer.cpp:2806`). At 180268 cells the
follow pools alone are **221 MiB**; at 1M they are 1285 MiB.

**At what token count VRAM alone runs out** - three tiers:

1. **The budget alone, the cache giving nothing** (the relief hook's old quiet gate - `generate.cpp:24514`'s
   hook took the budget's SPARE only during a read / beside a decoding conversation): 1024 MiB / 1285 B =
   **835597 cells** if the whole budget were free - but the load's start steps eat it first (32768 cells x
   1285 B = 40 MiB per conversation holder), and a read gets the spare left: single-digit MiB once windows fly.
   180268 cells need 221 MiB of follow arrays on top of the start step - **this is the observed refusal**.
2. **The budget + the expert cache's give-way room, the cache giving to its working minimum** (what the
   admission / solo / YaRN grows have done since paul-kv-giveway-164k step 2; `f4189040cb` extends it to the
   context backing's relief): (20.3 GiB + 1 GiB) / 1285 B = **~17.8M cells** - past the 1M configured context.
   With the give running, **VRAM is not the binding limit in range**.
3. **The whole K/V in VRAM** (no streaming, `--kv-resident 0`): (24 - 3.39) GiB / (10560 + 1285 + 256) B =
   **~1.83M tokens** - and that assumes the cache gave ALL it can (every expert from the RAM tier: the slowest
   the engine runs).

**The binding limit at 1M on Paul's box** (streamed, everything working) is **RAM**: one conversation's
pinned K/V at 1048576 is 10.31 GiB, the expert RAM tier asks 8 GiB, the plan's headroom 4 GiB. The 1.3.6-rc1
gate's Paul box reads ~20.71 GiB available (`generate.cpp:7973`'s comment). The guarantee prices the holders'
whole-context K/V reserves against what the box can give (section 3): ONE holder at 1M fits (10.31 GiB against
~16.71 GiB of room); TWO holders at 1M (20.62 GiB) do not - the box cannot hold its configured context twice,
and CTX-3 now rejects that config at LOAD with these numbers, never a request. The expert tier does not stack on
top of the K/V's claim: it is sized with the K/V pool's COMMIT counted (the resident budget cap,
`generate.cpp:7931-7945` - what is backed now plus one growth step, never `--max-context` x slots;
`resident::budget_cap`), K/V first, caches second.

## 2. Item 2 - where K/V beyond VRAM can live in this engine today, and why it was not used here

The engine already has three places for K/V beyond VRAM, and Paul's config used the first two:

1. **The authoritative host K/V (KV streaming)** - `engines/qfn/include/strata/kernels/kv_stream.hpp:1-20`:
   a streamed QSA layer keeps its AUTHORITATIVE K/V in pinned, device-mapped host memory, laid out exactly as a
   resident pool with the identity page table; VRAM holds a pool of pages (4 cells each, 4224 B in int8) and the
   page table becomes a RESIDENCY MAP. The readers are unchanged; `kv_stream_resolve` makes every selected block
   resident inside the captured graphs (clock sweep, one claim per miss, a copy kernel over PCIe); the writers
   (`kv_append_*`) write the host copy always, so slots never go stale. The map's own sizing:
   `KvStreamMap` / `kv_stream_map_bytes` (`kv_stream.hpp:66,87`).
2. **SAGUARO_KV_HOST_ELASTIC** - `engines/qfn/src/core/layer.cpp:684-700`: the streamed state's host copy is one
   address range for the whole context (MAP_NORESERVE - no RAM until pinned), backed and pinned as the
   conversation's cells grow (`qsa_host_grow`, from `session_slot_fit` / `session_host_fit`), given back when
   trimmed - memory follows USE, not `--max-context` (a 1M setting costs the ~32768-cell start step, like 262144
   does). Default on with elastic slots and `--serve`; the load says so in its `KV streaming:` line
   (`generate.cpp:7653`). Paul's `--kv-resident 32768` is exactly this path: the 330 MiB VRAM window plus the
   pinned host copy as the authoritative K/V.
3. **The elastic resident window and the VRAM elastic pools** - SAGUARO_KV_RESIDENT_ELASTIC
   (`layer.cpp:705-712`, `docs/design/kv-vram-elastic.md`, `kv_resident_elastic.hpp`, `kv_elastic_vram.hpp`):
   the window grows into free VRAM and gives it back behind the giveway band; the VRAM-follow state's pools are
   the budget's lowest-priority borrower. Default off; this is the tier the follow pools (section 1's 1285 B/cell)
   live in.

**Why it was not used for this conversation - it was.** The K/V itself never refused: the 1.77 GiB of the 180268
tokens' K/V lived in the pinned host tier (path 1+2, the load's `KV streaming:` line), and the host tier had RAM
for it. What was NOT used was the **expert cache's give-way for the conversation's VRAM-side context backing**:
the follow pools' page tables and pooled keys, the block-score scratch and the RoPE rows grow with the
conversation (1285 B/cell -> 221 MiB at 180268), their room step (`vmm_grow_room`) asks the card through the
`vram_relief` hook (`generate.cpp:24514`), and that hook gave the expert cache only when the card was QUIET -
`!conc_serving && !in_prompt_read && lazy_fly.empty()` - while a read in flight or a second conversation decoding
(the gate's pair) is never quiet. The cache held ~20 GiB and gave nothing; the budget's spare was short; the solo
request's pre-read fit died with `ERR no VRAM is left for this request's context (180268 tokens)`
(`generate.cpp:25463`'s device-state branch, after `solo_host_fit_r` + `qsa_dev_pin_failed()`). The quiet gate
was the last path in the engine that refused while a cache could still give - the admission's fits, a decoding
slot's grow, the solo window and the YaRN rows had all been giving to floor 0 since paul-kv-giveway-164k step 2.
The rule's other face - `ERR no RAM is left to pin this request's context` (`generate.cpp:25467`), a mid-answer
refusal when the RAM cannot pin the growth - is what the load-time guarantee now makes unreachable by config
(section 3).

## 3. Item 3 - the fix (commit `f4189040cb`)

Two changes, both the 12-07 rule (RULE-context-wins-over-caches) on the paths that still broke it:

**(a) The context backing's relief gives the expert cache down to the working minimum** - `engines/qfn/src/program/generate.cpp`:
`free_to_driver` gained a `deep` parameter (`generate.cpp:17861`): the deep branch gives the whole shortfall
`if (spare < n && give_on && gv[k].lo > 0) give(k, n - spare, 0)` (`:17866`); the routine branch is byte-for-byte
what it was (`} else if (spare < n && may_give && give_on && gv[k].lo > give_floor) { give(k, n - spare,
give_floor); }`, `:17868`, floor 128 at `:17070`). The `vram_relief` hook (`:24514`) passes `deep = mine` - the
serve thread asking is, by construction, a conversation's OWN context backing (the follow pools' room step, the
scores scratch, the RoPE rows) - and gives the cache the whole shortfall, quiet or not. An evicted expert computes
from the RAM tier: slower, never wrong, never a refusal. Any other thread keeps the spare-only shape; the routine
gives (the settles, the takeover, the floor checks) keep the quiet gate and give_floor. Paul's 180268-token read
now gets its ~221 MiB of context arrays from the cache mid-read, with a second conversation decoding beside it.

**(b) The configured context is guaranteed at load** - CTX-3. A streamed conversation's pinned K/V copy grows
with the conversation (addresses reserved for the whole `--max-context`, RAM pinned as cells arrive - section 2's
path 2), so a box whose RAM cannot pin the configured context's whole-context copies would refuse the request
mid-conversation - the rule forbids it. The arithmetic is one pure header, `engines/qfn/include/strata/core/kv_ctx_guarantee.hpp`
(the `kv_host_growth.hpp` pattern: no GPU, no allocation): the room is `min(MemAvailable under the cgroup limits,
the commit capacity) - 4 GiB headroom` (`kCtxHeadroomBytes`, the same reserve `host_ram_plan.hpp:31` and the
resident headroom keep), taking `SAGUARO_KV_HOST_MIB`'s cap when one is set; the need is the holders'
whole-context reserve (`qsa_kv_host_reserved_bytes`); a copy already pinned whole has committed at load (always
fits); an elastic copy's growth must fit, and the verdict carries the largest context the room holds (per-cell
figure rounded up - never a context the room does not hold). The load runs it after the sessions' copies are
sized (`generate.cpp:7662-7701`): where it does not fit the CONFIG is rejected - the ERROR line with the numbers
and the context the box holds, `return 1` (`:7687-7695`); where it fits the load says the context is guaranteed
(`:7697`). The expert tier then takes what the guarantee leaves (the PLE-room rule turned around: K/V first,
caches second - the tier's own clamp already counts the K/V's commit, `generate.cpp:7931-7945`).

The driver needed no change: a load refusal is the engine exiting before READY, which `serve/qfn_engine.py`
already turns into `EngineDied` with the log's last lines (the request path's 503 handler, #1527's shape) - and
the exit said why, so it is not retried (`transient_start_failure`, `serve/qfn_engine.py:582`). Pinned by the
fake-engine tests in `serve/test_paul_kv_180k.py`.

## 4. Item 4 - CPU tests, and the exact card check for the manager

**CPU tests (all run, one module at a time, on this host - no GPU, no engine run):**

- `engines/qfn/src/core/kv_ctx_guarantee_test.cpp` - the pure header's arithmetic, 23 checks OK (built and run
  with `g++ -std=c++20 -I engines/qfn/include` from the final tree; registered in `engines/qfn/CMakeLists.txt:281`
  beside `kv_host_growth_test` for the manager's build): Paul's box - one holder at 1M fits; the pair at 1M does
  not and its figure is the largest the room holds, honest both ways; the card-check 200K/400K pairs fit;
  pinned-whole always fits; the cap counts; no reading checks nothing; a full box holds no context; the one line
  carries the numbers.
- `serve/test_paul_kv_180k.py` - 13 tests OK (`/opt/llm/saguaro/.venv/bin/python -m unittest
  serve.test_paul_kv_180k -v`): the CTX-3 arithmetic mirrored in Python (the same figures as the C++ test, so
  the two cannot drift); the fake engine refusing at load (the CTX-3 line, exit 1 before READY) -> `EngineDied`
  with the engine's own numbers, never `EngineOutOfVram`, never a retry; the fake whose load says the context is
  guaranteed starts as today; the source pins (the relief's deep give with the routine gives' quiet gate and
  give_floor kept, the load's verdict and `return 1`, the pure header and its registered test).
- The adjacent modules the plan names, re-run one at a time after the engine change:
  `serve.test_paul_kv_giveway` **16 OK** (the routine-give pins stand - `give(k, n - spare, give_floor)`,
  `give_floor = 128`, the quiet gate), `serve.test_batch_admit_fallback` **14 OK**.
- `engines/qfn/src/program/generate.cpp` passes `g++ -fsyntax-only -std=c++20 -Wall -Wextra
  -DSAGUARO_HAVE_DFLASH2` (the scratch CUDA stub, `scratch/paul-kv-180k/stub/` - no nvcc and no
  `third_party/llama.cpp` on this host; the house pattern). The CHANGELOG carries the bullet under Saguaro
  1.3.10-rc1.

**The exact card check for the manager (Paul GPU 1 - build, deploy, run; none of it was done here):**

1. Build on Paul's box with his toolkit (the engine was syntax-checked here, never compiled - no nvcc on this
   host), deploy to Paul GPU 1, and confirm `/health`'s `engine_stamp` is the tree's (the harness refuses a stale
   stamp).
2. Start with Paul's exact config (`--max-context 1048576 --kv-resident 32768 --resident-budget-gib 8`,
   `SAGUARO_ELASTIC_SLOTS=1`, `SAGUARO_ELASTIC_SLOTS_GIVE=1`). Expect the load's guarantee line - `the
   configured --max-context 1048576 is guaranteed at load: ...` - or, if the box's RAM reading is tighter than
   the gate rig's ~20.71 GiB, the CTX-3 rejection with the numbers and `return 1`. Record which; either is the
   rule working, and the rejection names the way out (lower `--max-context`, fewer conversations at once, or
   raise `SAGUARO_KV_HOST_MIB` when the cap binds).
3. **200K conversation**: grow one conversation to ~200K tokens (the release gate's long-ctx step,
   `tools/qwen4/long_ctx_check.py`, or agent-style turns), complete its turn: `finish=stop`, the recall intact,
   no `ERR` line in the log. Slower tokens are EXPECTED during the read - the expert cache gives its experts to
   back the context arrays and they compute from the RAM tier; that is the rule (the context wins over the
   caches), not a regression.
4. **400K conversation**: the same, at 400K (the follow pools alone are ~490 MiB of VRAM there - they now come
   from the give-way, mid-read, even with another conversation decoding).
5. **Restore**: save both conversations, restore them from disk, continue each - no refusal, the K/V's host
   copies re-pin as the cells arrive (the growth steps, not the whole context, at restore).
6. **The negative check (CTX-3)**, on any card: start with a config the box cannot hold (e.g. `SAGUARO_KV_HOST_MIB`
   set under the reserve, or `--max-context` raised past the RAM) - the load must exit 1 with the ERROR line and
   the numbers, and the driver must report `EngineDied` once, NOT retry and NOT `EngineOutOfVram` ("try it
   again").
7. While the 400K read runs, watch `nvidia-smi` once: the follow pools' ~490 MiB appears as the cache's slots
   give (the cache's bytes fall), and the read completes. No other GPU work is owed.

## Rules checked

- **CTX-1 (a conversation within the configured max context is never refused)**: the relief - only ever asked for
  a conversation's OWN context backing - gives the expert cache to the working minimum, quiet or not
  (`generate.cpp:17866`, `:24534`); the admission's fits, a decoding slot's grow, the solo window and the YaRN
  rows have given to floor 0 since paul-kv-giveway-164k (pinned by `serve/test_paul_kv_giveway.py`); the routine
  gives keep their quiet gate and floor. Pinned by `serve/test_paul_kv_180k.py`'s source pins.
- **CTX-3 (the configured context is guaranteed at load, else the config is rejected at load with numbers)**:
  the load proves the holders' whole-context K/V reserves against the RAM the box can give and returns 1 on a
  config it cannot hold, with the numbers and the context the box holds (`generate.cpp:7662-7701`); the pure
  arithmetic (`kv_ctx_guarantee.hpp`) with its 23-check C++ test and its Python mirror; the driver's
  `EngineDied`-not-retry behaviour pinned by the fake-engine tests.
- **The 12-07 rule (RULE-context-wins-over-caches)**: said in both load lines, and the fix's own comments carry
  it where the behaviour changes.
- **K/V first, caches second (the PLE-room rule turned around)**: the guarantee prices the K/V copies first; the
  expert tier is sized with the K/V pool's commit counted (`generate.cpp:7931-7945`, `resident::budget_cap`), so
  the two claims do not stack.
- **The stale instruction**: `engines/qfn/serve/server.py` and `tools/saguaro/extract_qfn_engine.py` do not
  exist; `serve/qfn_engine.py` is the source (`3b064de7d9`). The driver was not touched by this fix.
- **No GPU**: no CUDA/HIP test binaries built, no engine run, no nvidia-smi load on this host - the engine
  source was syntax-checked (`g++ -fsyntax-only`, the scratch stub) and the arithmetic and driver behaviour were
  verified as pure C++/Python tests. The card checks above are the manager's.
- **Process**: worktree only; relative paths (the sanctioned `/opt/llm/saguaro/.venv/bin/python` the one absolute
  path); no `git stash`, no `pkill -f`/`pgrep -f`; scratch and outputs under `scratch/paul-kv-180k/` (untracked);
  the plan-named test modules run one at a time; named-path commits (`f4189040cb`, `0c998bb197`, the CHANGELOG,
  this report force-added past the shared exclude's line naming it); no `git add -A`; no attribution lines; no
  sub-agents; no questions asked.
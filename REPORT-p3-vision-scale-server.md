# REPORT - p3-vision-scale-server (1.4 P3 item 10, the server half)

Pictures scaled to the tower maximum, the planned loan, the overrun.  Base int-14a
(`ec13d46d15`); the P3 base int-14b was not ready, so this merges into int-p3 later,
as the plan says.  Run unattended, CPU-only, no GPU touched.

## What changed

The server now bounds a picture before it is encoded, plans the encoder's worst-case
loan from a measured peak, and absorbs an overrun without ever stopping the encode
(SPEC MEM-13 / MEM-12; D-026, D-031; ARCH 5.8; P3-BREAKDOWN Q12).

1. **Scaling to the tower maximum** (goal 1).  New `serve/vision_scale.py` is the one
   helper every family's preprocessor shares:
   - `scale_to_tower(data, max_pixels, grid=None)` scales a picture **down** to the
     tower's maximum input - aspect kept, never enlarged, optional patch-grid snap -
     and re-encodes it PNG.  A picture already inside the budget, an unreadable one,
     or a box without Pillow passes the bytes through untouched, so calling it is
     always safe (a bound, never a forced resize).
   - `tower_max_pixels(max_tokens, patch, merge, explicit)` reads that maximum: the
     config's explicit `max_pixels` wins, else the image-token cap on the tower's
     28x28 patch grid (Qwen4/QFN defaults `patch=14`, `merge=2`).
   - `scaled_size(...)` is the pure size arithmetic.

   Wired into the **Qwen4/QFN tower first** - both of its encoders.  The resident and
   on-demand encoder (`serve/server.py` `Vision`): `Vision.max_pixels` comes from the
   config and `Vision.encode` scales every picture to it before the encoder sees it.
   The elastic VLEND reader (`serve/qfn_engine.py` `Vision`, built by `start_qfn`):
   that file is the reader's source and the server does not hand-edit it, so
   `start_qfn` stamps the tower maximum onto the reader (`scale_elastic_vision`, its
   `max_pixels`) and `Service.prepare` scales every picture to it before the reader's
   encode sees it.  Either way the encoder never runs above the input its stored peak
   was measured at and the worst-case loan is known at load.  The scaled size is
   recorded (`last_picture_wh`) for the overrun's `picture_wh`.

2. **The planned loan** (goal 2).  `serve/server.py`:
   - `vision_cache_key` / `vision_max_cap` name the vision-memory.json entry the
     measurement wrote (the same key `vision_footprint` uses - its inline key was
     extracted into `vision_cache_key`, byte-identical, verified).
   - `vision_loan_mib` reads the peak **stored** at the tower's maximum input;
     `vision_loan_args` exposes it to the engine at load as `--vision-loan-mib <n>` -
     the one number the planner counts (CTX-3), the name coordinated with p3-plan-at-load.
   - Added to the engine argv on both starts: the `--serve` (StrataEngine) path and the
     batch (QFN, `start_qfn`) path.  The service keeps the loan, the peak and the cache
     entry (`svc.vision_loan_mib / _peak_mib / _cache_file / _peak_key`) for the overrun.

3. **The overrun** (goal 3).  `serve/server.py`:
   - `vision_overrun(used_mib, loan_mib, picture_wh, ...)` is the decision: an encode
     whose measured use passed the loan is logged (`vision.loan_overrun{proc, loan,
     used, picture_wh}`), counted (`saguaro_vision_overrun_total`), absorbed through the
     engine (`VOVER <excess MiB>`, the give-way table takes it in order -
     p3-vision-loan-engine) and raises the stored peak in vision-memory.json
     (`vision_raise_peak`, only ever up).  Above ~2x the stored peak it is logged
     `vision.suspect_bug{proc, loan, used, picture_wh}` and the peak is **not** raised
     (a probable vision bug, not a measurement); the excess is still absorbed.  The
     encode is **never** stopped.
   - `Service._vision_overrun` wires it to the encoder's telemetry and the counters;
     `Service._vision_used_mib` reads the encoder pid's device memory from the Monitor's
     own card snapshot (NVML `procs`), the same figure the loan is planned against - no
     host-RSS fallback, so a wrong metric can never raise the peak on a false overrun.
     `Service._vision_vover` sends the fire-and-forget `VOVER` line; the QFN engine
     adapter's `vision_overrun(mib)` writes it to the engine's stdin.
   - The check runs after a turn's pictures encode (inside the encode region, encoder
     up), gated on a planned loan and wrapped so it can never break the turn.
   - Prometheus carries `saguaro_vision_overrun_total` and `saguaro_vision_suspect_bug_total`.

## Files

- `serve/vision_scale.py` - new, the one scaling helper (90 lines).
- `serve/server.py` - the scaling wiring in `Vision`, the loan helpers, the overrun
  handling and its trigger, the counters and the Prometheus rows (+252 / -9).
- `serve/test_vision_scale_server.py` - new, the tests (371 lines).

No web page change (the plan's "Don't").  `serve/qfn_engine.py` untouched (the VOVER
sender lives in the server's own QFN engine adapter).

## Tests run and results (CPU-only, TMPDIR=scratch, no GPU)

Run one at a time, the plan's vision tests only:

- `serve.test_vision_scale_server` - **23 tests, OK** (2.6 s).  New module:
  - `ScalingBound` (6): the helper scales down to the maximum and never up, keeps
    aspect, snaps to a grid, passes an inside-budget picture through, no budget = no
    scaling, `tower_max_pixels` reads the config.  *(scaling bound)*
  - `VisionScalesToTower` (2): `Vision.max_pixels` from the config; `Vision.encode`
    scales a picture over the maximum before the encoder (a fake encoder process
    captures the scaled picture) and records its size.  *(scaling bound, wired)*
  - `LoanPlan` (5): the loan is the stored peak at the maximum input, exposed as
    `--vision-loan-mib`; a damaged file is no loan; the peak raise stores the measured
    one and never lowers it.  *(peak raise)*
  - `OverrunLogic` (7): an overrun raises the peak and sends `VOVER <excess>`; above
    ~2x it is flagged without a raise (excess still absorbed); exactly 2x is not
    flagged; a VOVER that never lands never breaks the overrun.  *(peak raise, >2x flag,
    VOVER sent)*
  - `ServiceOverrun` (4): on a lending engine the Service's check sends the VOVER line,
    counts the overruns, raises the stored peak - and never stops the encode (the
    encoder still runs, nothing unloaded, nothing reclaimed); the Prometheus counters
    follow.  *(VOVER sent, no stop mid-encode)*
- `serve.test_vision_elastic` - **25 tests, OK** (5.3 s).  The plan's named module,
  re-run to show no regression in the elastic VLEND path it shares with this change.

A scratch check (not a test module) confirmed the `vision_footprint` key extraction is
byte-identical and its cache-hit path still reads the stored entry, so the refactor
behind `test_server.py`'s coverage is safe; `test_server.py` itself was not run (the
plan names only the vision tests).  The additive Prometheus rows cannot break
`test_server.py`'s prometheus test, which parses into a dict and asserts specific keys.

## GPU / integration tests left to the manager

Not runnable here (no GPU, no engine process); listed for the manager:

1. **`--vision-loan-mib` reaches a real engine and the planner counts it** - needs the
   engine-side halves (p3-vision-loan-engine / p3-plan-at-load) to accept the argument;
   start a lending config with a measured vision-memory.json peak and confirm the engine
   logs/counts the loan.
2. **The overrun fires on a real encoder** - an encode whose device memory passes the
   loan: confirm `saguaro_vision_overrun_total` rises, `VOVER <mib>` is absorbed through
   the give-way table (BWAIT / giveway counters), and vision-memory.json's peak is
   raised to the measured one.
3. **The >2x suspect flag on a real runaway** - confirm `vision.suspect_bug{...}` logs
   with the picture's dimensions and the peak is not raised.
4. **Scaling bounds a real picture's memory** - a large picture is scaled to the tower
   maximum and the encoder's peak stays at the planned loan.
5. **The encode is never stopped mid-encode** under an overrun (the conversation's
   answer completes; the encoder is not unloaded / reclaimed during the encode).

## Open questions

1. **The engine must accept `--vision-loan-mib`.**  It is added only when a loan is
   measured (a vision-memory.json peak for that mmproj/GPU/cap), so setups without one
   are unaffected; but an engine that stops at a flag it does not know (as ik2/ling do)
   would refuse the argument.  This is the coordinated engine-side change (the plan names
   the argument and the p3-plan-at-load brief); it lands with p3-vision-loan-engine /
   p3-plan-at-load in int-p3.
2. **The tower's patch/merge geometry.**  `vision_scale` defaults to the Qwen4/QFN
   14x14 patch merged 2x2 (28x28 px per token).  If a tower reports a different
   `vision_patch` / `vision_merge`, `tower_max_pixels` should take it (the helper already
   takes `patch` / `merge` arguments); the config's explicit `max_pixels` overrides it.
3. **The other families' preprocessors.**  The plan asks for one helper "used by every
   family's preprocessor"; the helper is the shared one and the Qwen4/QFN tower is wired
   ("first", as the plan says).  ds4 / hy4 / mm3 keep their own already-tested
   geometry-based resize (their towers report exact patch/merge/min/max pixels); folding
   them onto the helper is a follow-up that must not double-scale.
4. **`_vision_used_mib` reads the encoder's device memory from the Monitor's card
   snapshot.**  That is the right figure, but it is the encoder's *current* use at the
   check (after the pictures encode), not a per-encode peak sample; a peak-sampling
   pressure thread (ARCH 5.8's `pressure` thread) is the refinement if a between-sample
   peak is ever missed.

## Rules checked

- **MEM-13** (vision sizing and overrun): pictures are scaled to the tower's maximum
  input before encoding (`vision_scale` + `Vision.encode`; for the QFN elastic reader,
  `scale_elastic_vision` + `Service.prepare`, which scales through the same helper); the
  planned loan is the measured peak at that maximum input from
  configs/vision-memory.json (`vision_loan_mib`), known at load and counted by the
  planner; an overrun is logged + counted (`saguaro_vision_overrun_total`), absorbed
  through the give-way table (`VOVER`), the vision process is never stopped mid-encode,
  the stored peak is raised to the measured one, and an encode above ~2x the peak is
  flagged `vision.suspect_bug{...}` without raising it.  Met.
- **MEM-12** (loans): the vision loan is the ledger loan this item plans and absorbs;
  reclaim stays the encode's end (the elastic idle stop's VRECLAIM, untouched).  Met
  (the server half of the vision loan).
- **D-026** (overrun decision): logged + counted, the next loan grows to the measured
  peak (vision-memory.json), absorbed like foreign pressure through the give-way table,
  the vision process never stopped mid-encode, > ~2x flagged as a probable vision bug
  with the picture's dimensions, pictures scaled to the tower's maximum so the worst-case
  loan is known at load.  Met.
- **D-031** (the planner counts the loan): the planned loan is exposed to the engine at
  load as `--vision-loan-mib <n>` (the number the planner counts in the guarantee); the
  loan is not reclaimable during an encode and the encode is never stopped for an
  overrun (the one named MEM-5 exception).  Met (the server exposes the loan; the
  planner's counting is p3-plan-at-load / the engine half).

## Commits

- `72ba1d3ea3` steps 1-3: the scaling helper, the loan + `--vision-loan-mib`, the
  overrun handling (log/count/VOVER/raise/flag, never stop).
- `55b8ce5cd8` step 4: `serve/test_vision_scale_server.py` (23 tests).
- `58ebacec63` step 3 wiring: the post-encode overrun check on the encoder's GPU use.
- `b5fc8aae76` the overrun's `picture_wh` is the picture the encoder was given.
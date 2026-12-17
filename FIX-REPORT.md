# FIX-REPORT - p3-vision-scale-server (over the REVIEW-RESULT.md at HEAD d7312b092a, verdict FIX-FIRST)

The review's two FIX-FIRST findings (H1, M1) and all seven nits (N1-N7) are fixed, one commit per fix, in the
order below.  serve/qfn_engine.py is untouched over the whole fix range (verified: the pathspec diff is empty).
CPU-only throughout: no GPU, no engine, no nvidia-smi; the plan's two named test modules re-run one at a time
with TMPDIR=scratch after every change (final state: test_vision_scale_server 31 OK, test_vision_elastic 25 OK -
the review's 23/25 plus the eight new tests and the strengthened pins).  No sub-agents, no questions asked,
relative paths only, nothing outside the worktree read/listed/written (the sanctioned venv python excepted),
no cd, no git stash, no git add -A (named-path commits), no attribution lines.

## H1 (HIGH) - the QFN elastic encoder did not scale pictures - FIXED (5675f56ebd)

The review's first fix direction (scale in the QFN elastic reader's preprocessing, i.e. serve/qfn_engine.py's
`Vision.encode`) was NOT taken, and the review's alternative was: serve/qfn_engine.py must not be hand-edited
(this job's binding rule), and its sanctioned edit path does not exist in this tree - the generator
tools/saguaro/extract_qfn_engine.py was deleted in 3b064de7d9 ("serve/qfn_engine.py is the source") and
engines/qfn/serve/server.py is not in the tree at all (the review itself noted the extract-tool rule "had
nothing to bite here").  So the scaling was wired entirely in serve/server.py, the review's `Service.prepare`
alternative, and every family's encoder is covered by the one helper:

- new `scale_elastic_vision(vision, vcfg)` (serve/server.py, beside the loan helpers): stamps the tower's
  maximum input onto the elastic reader as its `max_pixels` - the config's explicit `max_pixels` when it names
  one, else the reader's own image-token limit (`Vision.token_limit`, the `--max-tokens` the reader runs with)
  on the tower's 28x28 grid - and initialises `last_picture_wh`.  `start_qfn` calls it right where it builds
  `QE.Vision` for `"elastic": true`.
- new `Service._vision_encode_image(src)`: for an encoder that carries a budget of its own and does not scale
  inside its encode (the QFN elastic reader), it loads + normalizes + scales the picture through
  `vision_scale.scale_to_tower` - the one helper - and hands the bytes to `QE.Vision.encode` (which takes
  bytes), setting `last_picture_wh` per picture.  serve/server.py's `Vision` scales inside its own encode
  (isinstance check - it gets the source, no double scaling); the ds4/hy4/mm3 readers carry no budget of their
  own and resize inside their own geometry (they get the source untouched, as before); an elastic reader whose
  limit is 0 (no limit, as the config asks) gets no budget and passes through, as everywhere.
- the `prepare` encode call site now goes through `_vision_encode_image`.
- the finding's second symptom is fixed with it: `picture_wh` in the overrun/suspect logs is the picture the
  elastic reader was actually given, not always `(0, 0)` (the attribute the trigger reads now exists on that
  path and is set per picture).
- tests (the review's "a test that the elastic encoder's encode receives a bounded picture belongs with it"):
  `ElasticReaderScales` (2) - the budget stamped at the start (explicit `max_pixels` wins; else the reader's
  256-token limit * 28 * 28), and `prepare` handing the REAL `QE.Vision` a picture inside the budget (a fake
  encoder process captures the ENC bytes: 2000x2000 -> 448x448 at the 256-token budget, `last_picture_wh`
  matching).  No GPU, no engine process.
- the REPORT's inaccurate wiring claim is corrected in the same commit (it called serve/server.py's `Vision`
  "the elastic VLEND encoder" - that class carries no `elastic` attribute and is not the reader `start_qfn`
  builds), and its MEM-13 rule check now names the elastic reader's wiring.  Open question 3 (ds4/hy4/mm3 keep
  their own geometry resize) stands and is now the only unwired family left, as it says.

## M1 (MEDIUM) - the loan was read from the RAW vision config - FIXED (3c10aee84b)

Both sites the review names now read the loan from the NORMALIZED config:

- the argv site (the `--serve`/StrataEngine path): `vision_loan_args(vcfg, ...)` - vision_plan's output, whose
  `max_tokens` is re-stamped to the cap the on-demand measurement chose (and stored the peak under), so a card
  whose chosen cap is below 4096 no longer looks up a key that was never written.  Without a vision config the
  args stay `[]`, feature-OFF unchanged; with a failed measurement `vcfg` differs from the raw only in `gpu`,
  the cap (and the key) as before.
- the `svc.vision_*` setup: `vcfg_run = vcfg or cfg.get("vision") or None` - `vcfg` is initialized `None`
  before the kind branches, so the batch (QFN) path keeps the raw config, which is correct there: start_qfn
  runs no vision_plan and plans no cap, so its own loan read (`vision_loan_args(vcfg, ...)` in start_qfn) and
  the service's loan and peak key all name the same entry, as the review's consistency requires.
- test: `LoanPlan.test_the_loan_is_read_at_the_cap_the_measurement_chosen` - a mocked footprint choosing 2048
  on a config that names no cap: the entry stored under the chosen cap is found by NO loan from the raw config
  (the bug, pinned), the normalized config's loan is 1800 MiB, `--vision-loan-mib 1800`, and the svc's peak
  key names the very same entry.  (main()'s two call sites are the fix; the test pins the reading they now
  do - running main() itself needs a server start, which is the manager's card batch below.)

## N1 - the raised-peak entry created with total: 0 - FIXED (d63b635995)

`vision_raise_peak` now creates a missing entry as `{"bytes": <the raised peak>, "total": <the raised peak>}`:
the card held at least the raised peak, the entry passes `vision_footprint`'s validity check (bytes>0 AND
total>0), and the next load plans the raised peak instead of measuring again and overwriting it (MEM-13: "the
next load plans it").  The 15% cap-fit check then treats it like any measured entry.  The create-path test now
pins bytes AND total.  (Still unreachable through the Service, as the review says - the fix is for the path
the test exercises and for a hand-raised file.)

## N2 - the in-memory peak could drift below the stored one - FIXED (70b5678710)

`vision_raise_peak` now returns the peak the entry holds after the call - the used one when this call raised
it, the STORED one when the file was already at or above, None when there is nothing to raise or the write
failed - instead of a bare True; `vision_overrun` reports it as `new_peak_mib`.  `Service._vision_overrun`'s
existing assignment therefore moves `vision_peak_mib` up to the stored peak even when another writer raised
the file in between - it can no longer land below the stored one (the old code set it to the smaller use), and
the next loan/suspect bound is planned from the true peak.  The dict's shape and every pinned case are
unchanged (a True return is still any nonzero int, so `assertTrue` callers hold).  Tests: LoanPlan (the
already-higher raise reports the stored peak, the entry untouched) and ServiceOverrun (stored 3000 vs in-memory
1000, use 1800: `new_peak_mib` and `svc.vision_peak_mib` are the stored 3000, the excess over the loan still
absorbed, the file untouched).

## N3 - the overrun counters incremented without a lock - FIXED (d33e129419)

`Service._vision_overrun` increments both counters under `self.status_lock` - the very lock `prometheus()`
copies them under - so the increments and the /metrics copy are one atomic pair.  The lock wraps only the two
dict increments: the VOVER send, the log lines and the file write all run outside it, and no caller holds
status_lock when `_vision_overrun` runs (the prepare trigger sits in the FIFO turn + encode region, verified
against every status_lock site), so no nested acquire of the non-reentrant lock is introduced.  No new test:
the existing counter tests run the path under the lock, and a race test would be flaky by nature.

## N4 - a video-only turn logged the previous turn's picture size - FIXED (62d9917c96)

`prepare` resets `last_picture_wh` to None at the start of the encode region (inside the same lock, for every
encoder that carries the attribute - the elastic reader's and serve/server.py's; the ds4/hy4/mm3 readers carry
none and are untouched), so a turn without a picture logs `(0, 0)` - honest - in the overrun line instead of a
stranger's picture.  Image turns are unaffected (every image encode sets it).  Test: `VideoTurnPictureWh`
drives a video-only turn through prepare with the size pre-set and finds it reset.

## N5 - scaled_size's grid walk could exit past the budget - FIXED (8e412866bb)

When one grid cell alone is over the budget (`grid*grid > max_pixels` - only for absurdly small ones), the
walk used to end at `grid x grid`, past `max_pixels`, breaking the function's contract.  It now falls back to
the unsnapped scaled size in that case: the bound is the point, the grid snap is a convenience.  Normal budgets
are untouched (the fallback fires only when the walked result still exceeds the budget).  Test:
`ScalingBound.test_a_grid_larger_than_the_budget_keeps_the_budget` (1000x1000 into 100 px with grid 28: inside
the budget, was 28x28 = 784).

## N6 - serve/vision_scale.py lacked a trailing newline - FIXED (9053b06f33)

The file now ends with a newline.  No code change.

## N7 - the in-prepare overrun trigger only exercised no-op - FIXED (d092eefd59d)

The fake `Reader` now carries the encoder's process (pid 4242), and the new test
`ServiceOverrun.test_the_in_prepare_trigger_fires_on_the_encoders_measured_use` gives the Service a telemetry
whose card snapshot lists that pid's device bytes at 1400 MiB: the trigger `prepare` runs after the pictures
encode fires on its own - VOVER 400 sent, the overrun counted, the stored peak raised to 1400, the encode not
stopped - not only `_vision_overrun` driven by hand.  A Service without telemetry still reads nothing (the
snapshot path is gated on it), so every other test's trigger stays a no-op exactly as before.

## Tests run (CPU-only, TMPDIR=scratch, the plan's named modules, one at a time)

- `serve.test_vision_scale_server` - 31 OK (was 23 at the review; +8: ElasticReaderScales 2, the M1 reading 1,
  N1's create pin (existing test strengthened), N2 2, N4 1, N5 1, N7 1).  Re-run after every fix commit.
- `serve.test_vision_elastic` - 25 OK, unchanged, re-run after every commit that touches the shared prepare
  path (H1, N4) and at the end.
- No other module was run (the plan's "Run ONLY: those vision tests").  test_server.py and the rest stay the
  manager's; the changed surfaces they cover (vision_plan's callers, prepare's encode site) are exercised here
  through the fakes above.

## GPU tests left to the manager (none run here - no GPU, no engine, no nvidia-smi)

Carried from the review, unchanged:

1. `--vision-loan-mib` reaches a real engine and the planner counts it (needs p3-vision-loan-engine /
   p3-plan-at-load to accept the argument; an engine that stops at an unknown flag would refuse it).
2. The overrun fires on a real encoder: counter rises, VOVER absorbed through the give-way table, peak raised
   in vision-memory.json.
3. The >2x suspect flag on a real runaway, with the picture's dimensions, peak not raised.
4. Scaling bounds a real picture's memory: a large picture scaled to the tower maximum, encoder peak stays at
   the planned loan.
5. The encode is never stopped mid-encode under an overrun.

Added for the fixes, as the review asked:

6. The same 2-5 on the QFN elastic encoder (H1 fixed): an overrun on a real elastic encoder counts and absorbs,
   the >2x flag names the real picture dimensions, scaling bounds a real picture on the elastic path (the
   reader's peak stays at the planned loan), and the encode is never stopped.
7. M1: a small-card on-demand config whose chosen cap is below 4096 - confirm `--vision-loan-mib` is exposed at
   load, the planner counts it, and the overrun check is active (the raw-config read gated it off).

## Rules checked

- **MEM-13** (vision sizing and overrun): pictures reach BOTH Qwen4/QFN encoders inside the tower's maximum
  input (H1: serve/server.py's `Vision` scales inside its encode; the elastic reader through
  `scale_elastic_vision` + `Service._vision_encode_image`, the one helper); the planned loan is the stored peak
  at that input, now read at the cap the measurement chose (M1); an overrun is logged + counted, absorbed
  (VOVER), the stored peak raised - and the next load PLANS the raised peak (N1) with no in-memory drift (N2);
  above ~2x flagged without a raise; the encode never stopped.  Met.
- **MEM-12** (loans): the vision loan stays the ledger loan this item plans and absorbs; reclaim stays the
  encode's end (the elastic idle stop's VRECLAIM, untouched by any fix).  Met.
- **D-026** (overrun decision): the decision itself is unchanged (log + count + VOVER excess + raise-only-up,
  >2x flagged without a raise, never stop); the counters are now race-free (N3) and the peak bookkeeping
  cannot drift (N2).  Met.
- **D-031** (the planner counts the loan): the planned loan is exposed at load as `--vision-loan-mib <n>`, now
  read from the config the measurement actually wrote (M1); the loan is not reclaimable during an encode and
  the encode is never stopped for an overrun.  Met (the server half; the planner's counting is the engine half).
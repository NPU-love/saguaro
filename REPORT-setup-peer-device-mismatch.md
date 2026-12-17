# REPORT-setup-peer-device-mismatch

Plan: PLAN-setup-peer-device-mismatch.md (the stock setup picks `--peer-device` for mismatched two-card NVIDIA
boxes, 1.3.11). This report maps the plan's steps 1-4 to what changed, the tests run, the GPU checks owed to the
manager, and the open questions. No GPU was touched: no CUDA/HIP test binary, no engine, no `nvidia-smi` load -
every test below is CPU only (file reads and pure functions), run under the tree's own python. Branch
`saguaro/q1-setup-peer-device-mismatch`, base 84a81a62e8; commits: step 2 48c5d92f14, step 3 bc66db4cf4, step 4
28d0bbd88d, this report's commit last.

## Step 1 - what the tree said (no commit; the reading)

- **Where the setup turns two GPUs into a layer split**: `saguaro.py`'s two config writers - `write_config_qfn`
  (Qwen3.8-Flash-Next, ~11050) and `write_config_qwen4` (Qwen4-35B-A3B, ~11852) - both take the plan's `QF.plan`
  layout (`tools/qfn_fit.py`), which for two cards produces a `layer_split` ("24" on 2x P40, "12" on an 8+24 pair)
  plus the split's args (`--trim-stage-weights --prefill-pipe ...`) and env (`QF.layout_env`). The server side
  (`serve/qfn_engine.py`) then reads `"layer_split"` as `--layer-split` (`layer_split_of`, :4013-4017) and orders
  the cards for the split (`ordered_gpus`, :4395).
- **The engine's peer checks** (`engines/qfn/src/program/generate.cpp`): `--peer-device` refuses
  `--layer-split` and `--expert-cache-device1..3` (:4468-4470, "cannot be combined with"); it needs
  `--expert-profile` and the expert cache (:9356-9358, "--peer-device needs --expert-profile and the expert
  cache"); with a peer on, session saves to disk are switched off with one line (:19769-19771's
  "does not support --peer-device" -> :19852-19854's `--session-dir off: ...`); `--pipeline-windows` and a few
  auto features also stay off beside a peer (:5528, :5543-5544, :6611, :14465, :14481) - all split-only features
  anyway. The peer tier itself is `engines/qfn/src/core/peer_experts.cpp`: CUDA peer-access APIs with a
  data-integrity probe of the pair (#2666: `cudaDeviceCanAccessPeer` can say yes and `cudaMemcpyPeerAsync` move
  nothing behind a host bridge; the probe copies a pattern each way first, `SAGUARO_PEER_NO_P2P` is the test
  knob). Paul's measured run needed no P2P - the engine's host route carried it (ref/paul-peer-device-run.log
  line 13: peer filled 1088 experts, 2.12 GiB, in 2.2 s).
- **HIP / Metal: unchanged, as the plan asks (step 3's "check, and say")**: the setup already refuses more than
  one AMD GPU outright for both models (`saguaro.py:11380` and `:12089`, "runs on one GPU on AMD in this setup"),
  Metal is one unified-memory card with no multi-GPU path in these writers, and the engine's peer tier is CUDA
  peer-access code. The new rule additionally gates on the config's backend being `cuda`, so an AMD or Metal box
  keeps today's layout whatever the cards.
- **The brief's stale instruction**: it said to edit `engines/qfn/serve/server.py` and run
  `tools/saguaro/extract_qfn_engine.py`. Neither exists: the QFN driver's generator was deleted and
  `serve/qfn_engine.py` is the source now (docs/DIVERGENCE.md:717-718, "(removed)
  tools/saguaro/extract_qfn_engine.py"). Nothing to regenerate - and nothing to change on the serve side at all:
  `layer_split_of` is already False with `--peer-device` in the args (:4013-4017, #665) and `ordered_gpus`
  already keeps the config's order for it (:4406-4410, via `"gpu_order": "as_given"` or the flag itself), while
  `CUDA_VISIBLE_DEVICES` comes from the config's own `"gpu"` list (:4549) - so a config ordering the cards
  `[big, small]` runs big as device 0 (the primary) and the peer as device 1, exactly what `--peer-device 1`
  expects. The plan's hand configs (ref/mkcfg.py -> ref/mkcfg2.py: `gpu [1,0]`, `"gpu_order": "as_given"`,
  `--peer-device 1`) are what the writers now produce.

## Step 2 - the rule as built (commit 48c5d92f14)

**The rule** (`tools/qfn_fit.py:541-577`, one place both writers share):

- `PEER_MISMATCH = 0.60` (:541) - the pair is mismatched when the smaller card's usable VRAM is below 60 % of
  the larger's (P40 24 + GTX 1080 8 = 33 %; T4 15 + P40 24 = 62.5 % is not, 2x P40 / 2x T4 / 4x T4 are not).
- `peer_pair(cards)` (:545) - the measured pair as `(big, small)`, or None: one card, three or more, an unread
  VRAM (0), equal or near-equal cards. Order-independent: it sorts by VRAM, so a config listing the small card
  first still gets the pair.
- `PEER_MIN_EXPERT_GIB = 1.0` (:542) and `peer_holds(non_expert_gib, big_vram_gb)` (:561) - the larger card must
  hold everything that is not an expert plus a real expert share (a GiB to spare; the draft layer's ~0.9 GB and
  the engine's expert-cache floor are why 1.0, not 0). Priced with each family's own fit numbers - no second
  estimator: QFN's `dense_gib(quant) + kv_resident_gib(kv_resident) + ACTIVATIONS_GIB (1.4) + RESERVE_GIB
  (700/1024)` = 6.032 GiB on the plan's [24,8] Flash-Next case; Qwen4's `weights_gib * dense_fraction +
  kv_gib(min(ctx, KV_RESIDENT)) +` the same two constants = 3.717 GiB on 35b-a3b UD-Q4_K_XL. A 24 GB card clears
  both with ~18 / ~20 GiB to spare.
- `split_args_out(args)` (:569) - drops `--trim-stage-weights` and `--prefill-pipe` with its value and nothing
  else (the peer tier has no stages to trim or pipeline; generate.cpp refuses the pair's split flags anyway).

**The writers** (`saguaro.py`). QFN (:11107-11131, :11168, :11238, :11263-11264), Qwen4 (:11888-11918, :11971,
:12020, :12036-12037), same shape: the peer tier fires when - the layout has a layer split to replace (Qwen4:
`len(cards) > 1` and not a dense model), exactly two cards, the backend is `cuda`, an expert profile exists for
the tier to start from (Qwen4 checks the shipped pack's shape or `var/expert-profile.bin` - generate.cpp's
requirement), `peer_pair` finds a mismatched pair, and `peer_holds` clears the larger card's floor - and none of
the config's `"no_peer"` is set. Then:

- `gpu` becomes `[big, small]` (the config orders the cards itself; the serve side runs them in that order, so
  big = device 0, peer = 1) and gains `"gpu_order": "as_given"` - the measured hand configs' own key;
- `args += ["--peer-device", "1"]` beside the `--expert-profile` / `--expert-cache` the writer already puts in;
- no `"layer_split"`, no `--layer-split`, no `--trim-stage-weights` / `--prefill-pipe`, and the env is the
  single-card layout's (`QF.layout_env(False, ...)`) - the Pascal Q8 tuning kept (`pascal=QF.pascal_only(...)`),
  the split's read-beside family out;
- one plain setup line says why (the plan's ask): "the two cards are mismatched (8 GB and 24 GB): the 8 GB card
  holds the experts that do not fit on the 24 GB card as an expert-cache tier (--peer-device 1) instead of
  splitting the layers - ... (+39-44 % prompt reads, 1.3.11)".

**The escape hatch**: the config's `"no_peer": true` (the plan's "a config key ... lets a user force the layer
split back") - both writers refuse the peer tier when the old config carries it and keep the key across a setup
again (:11263-11264, :12036-12037). Documented in SETTINGS.md's config-keys table (step 4).

**Byte-identical where the rule does not fire** (the plan's hard requirement): every peer path is behind
`if peer is not None:` / the gate's `else` branch. Equal or near-equal cards (2x P40, 2x/4x T4), three or more
cards, an AMD or Metal box, a dense model, no expert profile, a larger card under the floor, and `"no_peer"` all
take the old code path unchanged - the whole pre-existing suite passes with the implementation in place (step
3's numbers), which is the test the plan asked for.

## Step 3 - the CPU tests (commit bc66db4cf4)

Three `PeerTier` classes, 18 tests, all CPU only (no engine, no GPU, mocked `nvidia-smi`-free card lists):

- `tools/test_qfn_fit.py` (+6; module 58 -> 64, all pass): `peer_pair` takes the measured pair either way round
  and refuses 2x P40 / 2x T4 / 4x T4 / T4+P40 (62.5 %), one card, three or more, unread VRAM; the 60 % threshold
  is the smaller card's share (exactly 60 % is not below it); `peer_holds` keeps the 1.0 GiB floor (exactly the
  floor holds, a hair under does not); `split_args_out` drops the split's two flags and nothing else.
- `tools/test_setup_qwen4.py` (+8; 110 -> 118, all pass) - the model Paul's box ran: P40 + 1080 writes the peer
  tier (`gpu [1, 0]`, `"gpu_order": "as_given"`, no `"layer_split"`, `--peer-device 1` beside `--expert-profile`
  and `--expert-cache`, no split args or env, the Pascal tuning kept, the one plain line why); 2x P40 keeps the
  "22" split byte for byte; T4+P40, three cards, a large card under the floor, an AMD pair and a missing profile
  all keep the split; `"no_peer": true` forces the split back and survives the setup again.
- `tools/test_setup_qfn.py` (+4; 219 -> 223, all pass; the one skip is the pre-existing jinja2 one): the same
  rule on Flash-Next's writer - the measured pair runs the peer tier, 2x P40 keeps the even "24" split,
  `"no_peer"` forces the "12" split back and is kept, no profile keeps the split.

Run one at a time, whole modules: `python tools/test_qfn_fit.py` 64 OK, `python tools/test_setup_qwen4.py` 118
OK, `python tools/test_setup_qfn.py` 223 OK (one pre-existing skip). The pre-change counts (58 / 110 / 219) pass
against the implementation - no regression on any untouched path.

## Step 4 - the docs (commit 28d0bbd88d)

- **CHANGELOG.md**: the 1.3.11 bullet - the rule, what it writes, the measured P40 + GTX 1080 figures, everything
  that keeps the layer split byte for byte, the `"no_peer"` key, and the rule's home (`tools/qfn_fit.py`'s three
  helpers). VERSION stays 1.3.11-dev; the bullet sits under the existing "### Saguaro 1.3.11 (unreleased)"
  heading, so serve/test_update.py's pin is untouched (31 tests OK).
- **docs/SETTINGS.md**: the `--peer-device N` row carries the setup's new behaviour, the measured figures and
  the refusal list; the config-keys table gains `"no_peer"`; the Qwen4 section's "What the setup writes"
  paragraph says the peer tier replaces the split's flags on a mismatched pair.
- **docs/TUNING.md**: the "Qwen4-35B-A3B on several GPUs" section gains the mismatched-pair bullet with the same
  figures and the `"no_peer"` escape.
- **docs/FEATURES.md**: the "Peer device" bullet and the server config-keys list carry it too.
- Checked: `tools/test_settings_doc.py` (5 OK), `tools/test_tuning_doc.py` (3 OK),
  `tools/test_docs_new_engines.py` (7 OK, it scans CHANGELOG.md), `serve/test_update.py` (31 OK).

## The measured case (the plan's numbers, from the ref logs)

Paul's box: Tesla P40 24 GB + GTX 1080 8 GB, Qwen4-35B-A3B UD-Q4_K_XL, v1.3.10, one chat, the same prompts and
bench both arms (ref/paul-layer-split-run.log vs ref/paul-peer-device-run.log; the hand configs ref/mkcfg.py ->
ref/mkcfg2.py):

| | layer split (what the setup wrote before) | `--peer-device 1` (P40 primary) |
|---|---|---|
| read 6K / 24K / 45K (the logs' 8K / 32K / 60K-decode reads) | 768 / 752 / 719 tok/s | 1071 / 1084 / 1019 tok/s (+39..44 %) |
| decode @3K / @45K (the logs' @4K / @60K) | 66.5 / 53.8 tok/s | 64.6 / 59.8 tok/s |

Peer mode put ALL 10240 experts on the GPUs (P40 9152 + 1080 1088 = 2.12 GiB on the peer, filled in 2.2 s;
ref/paul-peer-device-run.log line 13) with no P2P - the engine's host route, which its own data probe vets
(peer_experts.cpp's #2666 check). The peer run was `--batch 1` (log line 3); `SAGUARO_PEER_HOT` ran at its
0.45 default (log line 4). The setup now writes exactly that config from the stock detection.

## GPU tests left to the manager

1. **Paul's box through the stock setup** (the plan's "no card time - the manager re-checks on Paul"): P40 +
   GTX 1080, Qwen4 UD-Q4_K_XL - the setup must write the peer tier (the one plain line why, `gpu [1, 0]`,
   `"gpu_order": "as_given"`, `--peer-device 1` beside `--expert-profile`, no `--layer-split` /
   `--trim-stage-weights` / `--prefill-pipe`) and the bench must land near the peer arm's numbers (reads
   1071/1084/1019, decode 64.6/59.8).
2. **A 2x P40 box** (issue #4's, or any equal pair): the setup must still write the "22" split with the split's
   env and args, byte for byte as 1.3.10 - no peer keys anywhere.
3. **`"no_peer": true` on a mismatched box**: the split comes back and a setup again keeps the key.
4. **Qwen3.8-Flash-Next on a mismatched pair** (if a box has one): the same rule fires in `write_config_qfn`
   (the plan's [24,8] case: non-expert 6.032 GiB, the split it replaces was "36", slow with kv_resident 4096);
   no Flash-Next mismatched-pair measurement exists in the tree - the rule's QFN side is tested on the plan's
   numbers only.
5. **Session saves under a peer** (open question 2 below): confirm on Paul's box that the engine's one
   `--session-dir off: does not support --peer-device` line is what shows, and that the owner accepts conversations
   not persisting across restarts on that layout.

## Open questions

1. **Batch + peer is unmeasured.** `"parallel"` is deliberately left untouched by this change (the peer bench
   ran `--batch 1`). The engine does not refuse `--batch` beside `--peer-device`, but several auto features stay
   off with a peer (generate.cpp:5528, :6611, :14465, :14481 - pipeline windows, kv-grow, the decode defaults
   and the pcie-frac auto), and no run in the tree measured batch slots on a peer tier. Whether a mismatched box
   should keep `"parallel"` at 1, or offer more once measured, is the manager's call; the writers write what the
   user's config had, as before.
2. **Session saves are off with a peer - an engine limit, not a setup choice.** generate.cpp:19769-19771 switches
   the session dir off when `--peer-device >= 1` ("does not support --peer-device", one line at start). The
   setup still writes `--session-dir` / `--session-dir-gib auto` in the peer config (Paul's hand config did too -
   ref/paul-peer-device-run.log line 3), which is harmless: the engine logs the reason once and the conversations
   live in RAM only. Dropping the flags from the peer config instead would be a product decision (the line vs a
   quieter start); not done here, the plan does not ask.
3. **The thresholds are the plan's.** 60 % mismatch and the 1.0 GiB expert floor are Ken's numbers from the plan;
   they put T4+P40 (62.5 %) on the split side and P40+1080 (33 %) on the peer side, which is the intent. A pair
   nearer the boundary (say 2x 12 GB cards' worth of mismatch) has not been measured either way - the rule errs
   to the proven split.
4. **The 1.3.11 heading is shared with the sibling branches.** This run adds its CHANGELOG bullet under the
   existing "### Saguaro 1.3.11 (unreleased)" heading (created by the p40-dense-f32-thresholds run) and does not
   touch VERSION (1.3.11-dev). If the integration branch already carries 1.3.10/1.3.11 headings from siblings,
   the merge collides there and the release owner's VERSION + CHANGELOG commit settles the final number - the
   same flag the sibling report raises.
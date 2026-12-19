# REPORT-host-guarantee-l1-l2 - the two LOW items from the paul-oom-140b6 round-2 review

Branch saguaro/q1-host-guarantee-l1-l2 on 1.4.0-beta.9 (ba4dc3f9b): a0f1b6739 (L1), 2a47f7eed (L2).
CPU only - no GPU touched (no nvcc run, no engine, no nvidia-smi); the "other"-growth item untouched (paul-oom-followups owns it).

## L1 - the card WARNING names the binding limit (a0f1b6739)

The load's per-card line prints min(card_guaranteed, host_guaranteed) (paul-oom-140b6), but its WARNING always
blamed the card ("cannot be reached on this card even after the expert cache gives all it can").  When the host
RAM is the smaller number the operator is sent to the wrong knob.

* engines/qfn/include/strata/core/host_grow_room.hpp: new `host_ram_binds(card_guaranteed, host_guaranteed)` -
  true when the host's number is the smaller (or equal).  An unjudged host (RAM unknown / no streamed copy,
  host_guaranteed == max_context) leaves the card's own number to speak.
* engines/qfn/src/program/generate.cpp (the eslots loop): the WARNING branches on it - the host-binding text says
  "the binding limit is the host RAM (the guaranteed context is N cells; the card's own bound is M)"; the
  card-binding text is the old one verbatim (serve/test_paul_kv_giveway.py pins it, incl. the literal wrap).
* engines/qfn/src/core/host_grow_room_test.cpp: 5 checks - host smaller binds, equal names the host, card
  smaller binds, unjudged host at the configured context binds the card, host under a full card bound binds host.

## L2 - the guarantee counts SAGUARO_KV_HOST_MIB (2a47f7eed)

`guaranteed_cells` ignored the cap: with SAGUARO_KV_HOST_MIB set below what RAM allows, the printed guarantee
claimed cells the grow path would refuse (layer.cpp's host_cap fails the step past the cap).

* host_grow_room.hpp: new `cap_cells(cap_bytes, reserved, max_context)` - the cap over the holders' per-cell copy
  bytes, per-cell rounded UP exactly as kv_ctx_guarantee.hpp rounds it (the answer is never a context the cap does
  not hold; the cap counts the pinned K/V copies only, never the park pool's image).  `guaranteed_cells` gains a
  trailing `cap` parameter (cells, 0: no cap): the result is min(RAM-derived, cap), still capped at max_context.
  Unknown RAM still returns max_context unjudged (as before).
* generate.cpp (the serve host-guarantee block): reads SAGUARO_KV_HOST_MIB (already allowlisted for this file,
  config/env_reads_allow.txt), passes host_grow::cap_cells into guaranteed_cells, and prints one extra line when
  the cap - not the RAM - bound the figure ("the SAGUARO_KV_HOST_MIB cap of N MiB binds the guarantee at C cells
  (the RAM above would hold more)").  The existing host line and WARNING are unchanged.
* host_grow_room_test.cpp: 6 checks on Paul's round-2 numbers (~435K from the RAM): cap_cells arithmetic and its
  three zero cases; no cap = the RAM's figure; a 6000 MiB cap (270,774 cells) binds below it; a 64 GiB cap changes
  nothing; unknown RAM stays unjudged with a cap set.  (Run output: 434,697 cells from the RAM, 270,774 under a
  6000 MiB cap.)

## Tests run (all CPU)

* cmake configure engines/qfn -DSAGUARO_BUILD_CONVERSATION_TESTS=ON (scratch/build-qfn);
  host_grow_room_test built and `ctest -R ^host_grow_room_test$`: Passed (49 checks total: the 38 prior + 5 L1 + 6 L2).
* generate.cpp: `g++ -std=c++20 -fsyntax-only` (host g++, CUDA headers for the include only, no nvcc): rc 0, no
  output - after L1 and again after L2.
* serve: `python -m unittest serve.test_paul_kv_giveway` 16/16 OK (the module pins the card WARNING string; run
  after L1 - one failure from a re-wrapped literal, fixed - and again after L2).
* tools: `python tools/check_env_ban.py` rc 0 (3126 reads, all in the allowlist) after the new getenv.

## GPU checks owed to the manager (not run here)

* Paul long-ctx on the beta.9+ this branch: with the host RAM binding, the CUDA0 WARNING names the host RAM and
  quotes the card's own bound; with the card binding (e.g. a small --vram-reserve or a tight slot budget) the old
  card text stands.
* A load with SAGUARO_KV_HOST_MIB set under the RAM's room: the host guarantee line prints the cap's cells, the
  new cap-binds line appears, and the printed guarantee is reachable (no mid-conversation cap refusal).
* CUDA sm_75 full compile+link of engines/qfn (generate.cpp changed; only a host syntax check was possible here).

## Open questions

* When both numbers are equal and below max_context the WARNING names the host RAM (the tie-break choice) - fine
  per the plan ("name the real binding limit"), but a both-limits line is conceivable if the manager prefers.
* kv_ctx_guarantee.hpp's load-time guarantee_ctx_at_load already counts the cap for its own verdict; the two
  cap cell figures (per-cell copy only, both) are deliberately different - the plan asked for the guarantee's
  per_cell minus nothing, i.e. the copy's per-cell here; noted so a future reader does not "unify" them blind.
# p3-conv-owned-kv - 1.4 P3 item 6 (part 2): the conversation owns its K/V chunks; a row is a view bound at admission
ref: arch-next/SPEC-saguaro.md (MEM-6, LIFE-I1, LIFE-I2, SCHED-3, PERF-7), arch-next/ARCH-saguaro.md (5.5, 20),
arch-next/p3/P3-BREAKDOWN.md (Q8, Q11), saguaro-q1-p3-binding-probe/REPORT-p3-binding-probe.md, REPORT-vmm-remap.md
Base: int-p3a (manager 12-16). CPU only.

Today each slot b owns per-card SessionState `bslot_ss[k][b]` whose VRAM window lives in a VmmRange
(include/strata/core/vmm.hpp); a turn that comes back to another slot is COPIED in (`copy_to_slot` ~G:18627,
`copy_from_slot` ~G:18680). Target (ARCH 5.5): physical chunks belong to the conversation (Ledger Owner::kv +
conv id); the slot keeps a fixed VA window (captured graphs keep pointers, `batch_graph_layouts` ~G:3167).
1. A small `engines/qfn/src/program/conv_chunks.{hpp,cpp}`: per conversation, its chunk handles per card per state
   part, tagged in the Ledger; `bind(slot, conv)` maps them into the slot's window (VmmRange::map_range with a
   take() that hands the conversation's chunks), `unbind(slot)` unmaps without freeing; binding only at admission
   and resume, never inside a step (rows never rotate, SCHED-3).
2. Where the probe chose `remap`: admission/resume call bind/unbind instead of the device copy. Where it chose
   `copy` (Metal, Windows; Q11): today's copy stays. Paused conversations keep their slot (Q8).
   Add one registered, expiring test override (CFG-3, read through SAGUARO_OVERRIDE only) `binding=copy` so CB1
   can A/B remap vs copy in ONE load; it is printed at start and refused in production configs.
3. CPU tests on gpu::fake: bind/unbind keeps bytes charged once to the conversation, a second slot cannot bind a
   bound conversation, unbind frees nothing, a captured-pointer checksum survives remap (fake).
Run ONLY: the new tests + vmm_test, vmm_grow tests.  Speed: CB1 measures admission/resume ms and G1/G3.
REPORT-p3-conv-owned-kv.md with "Rules checked" (MEM-6, LIFE-I1, LIFE-I2, SCHED-3, PERF-7).

## AMENDMENT (post-review, closes REVIEW-RESULT.md B1 by its second named route: split the seam)

REVIEW-RESULT.md B1 (FIX-FIRST): item 2's required wiring - "admission/resume call bind/unbind instead of the
device copy" - is missing.  Verified and real: `copy_to_slot`/`copy_from_slot` (generate.cpp:18657/18710) are
untouched and `ConvChunks::bind`/`unbind` have no caller in the tree, because the two prerequisites the report
names are not in this tree:

1. **A conversation identity at the call sites.**  The engine carries no ConvId / conv_id / conversation hint
   anywhere in generate.cpp; the server tracks slot_conv/main_conv for its own figures only (serve/qfn_engine.py:1369-1379)
   and sends no such hint to the engine.  `bind(slot, conv)` has no `conv` to take at those sites.
2. **Conversation-owned chunks.**  The windows' chunks belong to the per-card slot budget, handed back on
   trim/park (docs/design/kv-vram-elastic.md:208-211, §3.6 - "the windows of one card draw on that card's ONE
   budget").  Making them the conversation's is the budget/give-path rewiring, plus ARCH 5.5's per-device gates
   (VMM support, the 10-iteration load self-test) and their tool (tools/bench/vmm_remap_bench.cu) - none in this
   tree, and REPORT-vmm-remap.md (the verdict the table's one remap row stands on) is not here either.

This plan is therefore amended to SPLIT item 2, and the split is the record of what is and is not done:

- **2-mechanism (DONE in this branch, `97be6ac70f`)**: the binding verdict as data (slot_binding.{hpp,cpp}), the
  SAGUARO_OVERRIDE gates and the `binding=copy|remap` override (overrides.{hpp,cpp}), the VmmWindow adapter
  (vmm_window.hpp), and the start block that names the choice at load (generate.cpp:3864-3870).  Mechanism,
  tested on CPU; the data path is byte-identical.
- **2-wiring (NOT DONE - deferred to a follow-up plan of its own)**: admission/resume call bind/unbind instead
  of the device copy, gated on `slot_binding::choice` being remap for the stage's card; unbind at slot teardown
  and a slot's admission to ANOTHER conversation, never on a pause (Q8).  Its entry conditions, carried here so
  they are not lost:
  - prerequisite 1 and 2 above (a conversation identity the serve protocol carries; the conversation-owned chunk
    allocation with the budget/give-path rewiring and ARCH 5.5's per-device gates + self-test tool);
  - REPORT-p3-conv-owned-kv.md's open question 4 (which worktree/plan carries the prerequisites) answered first;
  - REVIEW N3's threading answer: the registry holds no lock - the wiring plan must say whether the
    admission/resume call sites serialize against each other or the registry grows a lock;
  - REVIEW N2's window gap: bind must bind into a window it owns - the real VmmRange::map_range skips
    already-mapped slots, so on a partially-mapped window a bind's take() would hand the conversation's handles
    to the UNMAPPED slots only and the part-order layout can shift;
  - REVIEW N5's production signal: serve ALWAYS passes --settings-file (serve/server.py:12735-12750, called at
    :12764 before every spawn), so every serve-spawned engine refuses SAGUARO_OVERRIDE - CB1's A/B must run the
    engine standalone, or CFG-3 needs a different production signal.

**The arm stays CLOSED by construction until 2-wiring lands**: every admission/resume copies, no pause unbinds,
and the load line is worded pending (REVIEW N1) so it promises nothing the build does not keep.  The arm is NOT
called done on the strength of the mechanism - the review's binding rule.  The manager may still close B1 by the
first route instead (land the prerequisites, then open the arm at the two sites); until then this amendment is
the record, and 2-wiring is outstanding work, not a closed item.

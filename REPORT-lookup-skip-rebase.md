# REPORT-lookup-skip-rebase (1.3.10)

Carried out PLAN-lookup-skip-rebase.md step by step on top of v1.3.9 (6741fa171e). The branch
saguaro/q1-port-lookup-drafter-skip (Basalt #2403's port, reviewed MERGE on the 1.3.7 base cde67168cb)
had six commits: the four code fixes plus its REPORT and REVIEW-RESULT, which were left out as the plan
says. Its four code commits are cherry-picked here in order, one commit per part:

| part | branch commit | this branch | files |
|---|---|---|---|
| fix 1 the shared predicate | b3bb2e30ae | 5c5b95619c | engines/qfn/include/strata/spec/suffix_drafter.hpp, engines/qfn/src/spec/suffix_drafter_test.cpp |
| fix 2 the lookup-only window | 014b4a77fd | 97ae27bd2e | engines/qfn/include/strata/program/window_plan.hpp, engines/qfn/tests/program/window_plan_test.cpp |
| fix 3 the engine wiring | 62967eaa1a | 9f924eee8d | engines/qfn/src/program/generate.cpp, NOTICE.md |
| fix 4 the switch table | fb9df96a62 | 7c1d49028d | serve/env_switches.py, tools/test_repeatable_switches.py |

Fixes 1, 2 and 4 applied clean (fix 4's serve/env_switches.py - the generated table - auto-merged its one
new name between SAGUARO_SESSION_IO_PRIO and SAGUARO_SHORT_READS, and test_repeatable_switches.py's
freshness check passes, so the merge is the regenerated table's own content). Fix 3 conflicted in
engines/qfn/src/program/generate.cpp exactly as the plan expected, in one block only; the rest of its
seven hunks (the plan_limits.sfx_skip setup at :7185-7193, plan_slot's follow at :16598-16608,
plan_round's lesson gate at :16628-16635, the sfx_skips/sfx_launches counters at :18655, the skip block
in pm_verdict's loop, the verdict lesson, the idle line's skip rate and its reset) auto-merged.

## The resolved hunk (quoted)

The conflict: 1.3.9's batched MTP draft-pass round (SAGUARO_MTP_DRAFT_PASSES) declared its round members
where the 1.3.7-based branch declared its new skip flag. Resolution - both, the pass-runner declarations
first (HEAD's block untouched), then the branch's flag:

```cpp
#if !defined(SAGUARO_GPU_METAL)
            const size_t stride = (size_t) g.hc * (size_t) g.n_embd;
#endif
            // SAGUARO_MTP_DRAFT_PASSES: the window's drafting members gathered into one MtpPassRunner::Round -
            // the layer's rest runs for every member's rows in one pass per draft step instead of one weight
            // re-read per member (mtp_pass.hpp's rules).  The per-member residual-rows copy and the lane prefill
            // stay as they are; the round launches after the loop (one round per window, the runner's).
            strata::core::MtpPassRunner::Round pround;
            std::vector<int> pt;
            bool sfx_skipped = false;   // SAGUARO_SFX_SKIP: a slot's launch the lookup replaced this round
```

## Why the skip applies on BOTH paths

The skip block sits at the top of pm_verdict's per-slot loop (generate.cpp:18880-18900), before the
residual-rows copy, before the lane prefill, before the per-slot draft_launch AND before the
mtp_pass_gather branch: a skipped slot `continue`s, so it is neither copied nor launched nor gathered
into MtpPassRunner::Round - the skip is path-blind by construction. The gathered (not skipped) members
launch exactly as 1.3.9 has them (the runner's passes when round_drafts carries the window, slot by slot
when it does not). Two follow-through points, both verified:

- The verdict lesson (`sfx_skipped && G.drafting == 0`, :18955-18959) keeps the branch's position,
  right after the loop and before the round's launch block. That is sound on both paths because the
  skip is gated on `live <= plan_limits.copy_active_max` and copy_active_max is 1 (:7184): at most one
  slot is active engine-wide, so a group can never mix a skipped slot with a gathered or launched one.
  With one active slot per group, G.drafting == 0 at the check means "nothing launched this round" -
  a skipped slot's lesson is taken at the verdict; a gathered slot's is taken at pm_collect's landing
  as 1.3.9 has it (its G.drafting is only incremented in the post-loop launch block, and sfx_skipped
  is false there, so the check does not fire).
- ONE ADDITION beyond the branch's text (disclosed): the branch counted a launch with `++sfx_launches`
  only on the per-slot path, which was complete when only that path existed. On 1.3.9 a gathered
  member's launch happens after the loop, so the counter would miss it and the idle line's skip rate
  would read high whenever SAGUARO_MTP_DRAFT_PASSES gathers. The resolution adds `++sfx_launches` in
  the gather branch (generate.cpp:18936-18937), where each gathered member is committed to exactly one
  launch either way (the runner's passes when round_drafts returns D >= 1, slot by slot when it refuses;
  a failed round_begin ends the run with an error, so no unlaunched member survives the count):

```cpp
                    pround.t.push_back(L.n[t]);
                    pt.push_back(t);
                    ++sfx_launches;   // the round launches after the loop (one launch per member either way: the
                                      // runner's passes when round_drafts carries the window, slot by slot when not)
                    continue;
```

The switch and default are exactly the branch's: SAGUARO_SFX_SKIP, read once at setup, on only when it
is "1" AND copy_drafts > 0, default 0 (off) (generate.cpp:7185-7193); classified inert under
--repeatable in tools/test_repeatable_switches.py; one row in the generated serve/env_switches.py.

Feature-OFF identity: every new path stays gated on `plan_limits.sfx_skip > 0` (the setup block, the
skip block, plan_slot's follow condition, plan_round's gate, the idle line), so with the switch off the
tree behaves as v1.3.9 - the one exception is the added `++sfx_launches` line, which only feeds the
idle line's rate under `plan_limits.sfx_skip > 0` and moves no token.

## Tests run (CPU-only, one at a time) and results

- suffix_drafter_test (the branch's added test; rebuilt from this HEAD with g++ 14.2.0,
  `-std=c++20 -O1 -I engines/qfn/include` plus the strata_spec sources, as its CMake target and the
  branch's own rebuild do): **OK, rc 0**.
- window_plan_test (the branch's other added test; same build line): **all passed, rc 0** - including
  the lookup_alone window checks on both sides of the switch.
- mtp_pass_rows_test (the plan's named test; no configured build directory exists in this worktree and
  configuring the project needs the CUDA language enabled, so it was built directly with g++ exactly as
  engines/qfn/CMakeLists.txt:591-593 defines it - the test file plus the include dir, nothing linked,
  nothing run on a card; the test's own header says "CPU only, no GPU and no CUDA toolkit"): **ok, rc 0**.
- tools/test_repeatable_switches.py (the module fix 4 touches; /opt/llm/saguaro/.venv/bin/python):
  **Ran 5 tests, OK, rc 0** - the new switch classified and the generated table fresh.
- Rebuild check, the house's off-card precedent: engines/qfn/src/program/generate.cpp through
  /usr/local/cuda/bin/nvcc 13.1.115, compile-only (`-std=c++20 -c -DSTRATA_VERSION='"0.1.49.2"'
  -I engines/qfn/include -I /usr/local/cuda/include`, nothing linked, nothing executed): **zero
  diagnostics, rc 0** - the conflict resolution and the added counter compile clean.

No GPU was touched: no engine run, no CUDA/HIP test binary executed, no nvidia-smi. Stayed inside the
worktree; relative paths only; scratch under scratch/ (scratch/bin/* test binaries,
scratch/nvcc_generate.log, scratch/branch-report.md). One commit per cherry-picked part; no
Co-Authored-By / Claude-Session / Assisted-by trailers; serve/qfn_engine.py untouched (the port does not
reach the generated engine file, so no re-extraction is owed).

## Card test owed (left to the manager)

The engine build (CUDA device passes + link) and the A/B, per the plan's bar - greedy answers
byte-equal, decode not slower - in four arms: SAGUARO_SFX_SKIP off/on crossed with
SAGUARO_MTP_DRAFT_PASSES off/on, on the setup-written Qwen4 config with its MTP (--mtp, --spec >= 2,
--suffix-draft at its default 3) and parallel 1 (the skip fires only at copy_active_max = 1, the agent
shape). Pass condition: byte-identical greedy tokens across all arms; the skip-rate line
("SAGUARO_SFX_SKIP: N of M drafter launches skipped", generate.cpp:19441-19446) should show a healthy
rate on the switch-on arms in BOTH pass-runner modes now that gathered launches are counted, and tok/s
no slower than the switch-off baseline.

## Open questions

- The full engine rebuild (nvcc device passes, the .cu kernels, the link) was not run off-card - the
  house precedent leaves it to the card box; generate.cpp is compile-clean here, the rest of the engine
  is untouched by the port.
- The gather-branch `++sfx_launches` addition is a resolution judgment (the plan's "resolve the
  conflict" clause), not the branch's text; if the manager prefers the branch byte-exact, deleting the
  one line restores it at the cost of a skewed skip-rate readout under SAGUARO_MTP_DRAFT_PASSES.
- SAGUARO_SFX_SKIP still has no SETTINGS.md row / ENGINE_CHECKED entry (the branch REVIEW's INFO-3);
  owed only if the manager wants it guarded at merge.
- The version stays 1.3.9 in the tree (VERSION, CHANGELOG): the plan names this work 1.3.10 but asks
  only for the cherry-pick, the resolution, the rebuild and the tests; the version bump is the
  release step's, not this run's.
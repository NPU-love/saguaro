# REVIEW-RESULT.md - review of `git diff 8136ddd990..HEAD` (p9-exec-choose) against PLAN-p9-exec-choose.md / REPORT-p9-exec-choose.md

VERDICT: MERGE-WITH-NITS

Read-only review. I edited no code and committed only this file (not ignored in this worktree -
`git check-ignore REVIEW-RESULT.md` rc 1, so a plain add; the int-14b review's line-42 exclude note did not
apply here). No GPU, no engine, no `nvidia-smi`; no path outside the worktree; relative paths only; the plan's
test module run one at a time; tools run: `tools/spec/trace.py --check` (spec.lock gate) and
`tools/review_lint.py` (this review's own gate, named by the brief); scratch logs under `scratch/`.

## What I re-ran (CPU-only)

`cmake -S . -B scratch/build -G Ninja -DCMAKE_BUILD_TYPE=Release -DMAYA_BUILD_TESTS=ON
-DMAYA_NATIVE_EXPERTS=OFF` rc 0; `ninja exec_choose_test` after touching the four headers + the test: rc 0,
clean under maya_warnings (no warning lines in scratch/review_build2.log); `./scratch/build/exec_choose_test`:
**1744 checks OK**, rc 0 - the report's figure reproduced exactly; `ctest -R ^exec_choose_test$` 1/1;
`python3 tools/spec/trace.py --check` rc 0 ("ok (129 DECIDED rules covered or pending)") - the spec.lock
PLAT-3 pending->pin shrink (spec.lock:114) is VER-1-legal (the pending list only shrinks).

## Findings by severity

**Blocking: none.** Correctness: I read all four headers line by line; the rule table's first-match order
(rules.hpp:70-86) covers the plan's four measured cases plus the two defaults, the fallback never refuses
(choose.hpp:262, 385-410), `split_layers`' cuts are monotone and capped consistently with the callers'
`i < cuts.size()` reads (choose.hpp:315, 395 - the step-2 fix at 947ee64658 is correct: cuts.size() is
stages-1, the last stage takes `model.n_layers`), the over-branch returns cut points (choose.hpp:186-191,
pinned by choose_test.cpp:379-380), and `summarize`'s group/p2p_local derivation (choose.hpp:94-137) is
conservative for unplaced cards. The three disclosed step-2 bug fixes are real in the diff (git show
947ee64658). Cost pins re-derived by hand: mangonel 2x(4096x20/10e9x1000) + 4096/5e9x1000 = 0.0172032 ms and
V100 4096x1.5x40/25e9x1000 = 0.0098304 ms - both match the report and the test's own arithmetic
(choose_test.cpp:184-188, 270).

Nits (non-blocking):

- **N1 - the report is committed although the plan's last line says "untracked".**
  PLAN-p9-exec-choose.md:10 ("REPORT-p9-exec-choose.md untracked: ...") vs commit f34a685b6d. The coder
  disclosed it (REPORT-p9-exec-choose.md:134-138, open question O1) and followed the house pattern (REPORT-int-14b.md
  `edc1808e66`, REPORT-p11-os-prep.md, REPORT-p5-fuzz-replay.md all committed past the shared info/exclude).
  Nothing is absent or deferred - the report exists with both asks - so this is a disclosed deviation in the
  over-delivering direction, not a conformance failure; the manager should simply know. (The shared exclude
  named REPORT-*.md at line 1673 per the coder; I did not read it - outside the worktree.)
- **N2 - peer-tier cost charges the 0.45 share even when no expert moves.**
  runtime/exec/include/saguaro/exec/choose.hpp:374-377 prices the peer move at `kPeerHotShare` of the
  activations per layer, but the homes placed on the peer use `on_peer = lround(n_experts * kPeerHotShare)`
  (choose.hpp:351-352, 366): for a model with 1 expert, `on_peer` = 0, no ExpertHome goes to the peer, yet the
  stage still costs `2 x ms(0.45 x act x layers)`. Unreachable for the production shape (8 experts -> 4 on the
  peer, pinned by choose_test.cpp:237-252) and the cost model is documented as an estimate
  (choose.hpp:8-16), but charging the rounded share (`on_peer / n_experts`) would keep the estimate honest at
  the edge. One-line change when P9 item 2 touches this file; not owed now.
- **N3 - the report's CMake line counts.** REPORT-p9-exec-choose.md:22-23 says "+11"/"+7"; the commits add
  12/8 lines counting the blank separator (git show 5189ebba0d / 947ee64658 -- CMakeLists.txt). Cosmetic.

Checked and clean (with file:line):

- **Feature OFF unchanged / byte-identical paths:** the diff is purely additive - 4 new headers, 1 new test,
  2 CMakeLists hunks (CMakeLists.txt:290-301 the `maya_exec_choose` INTERFACE target out of the
  MAYA_BUILD_TESTS guard like `maya_mem_planner` at :287-288; :2296-2302 the test target under the guard),
  1 spec.lock line. No existing target links the library (grep of every CMakeLists under engines/, src/,
  serve/, tests/: no match), so no build path changes for anything. `serve/qfn_engine.py` and
  `engines/qfn/serve/server.py`: 0-line diff (git diff --stat 8136ddd..HEAD lists 8 files, neither present);
  the generator rule is not engaged.
- **No engine switched:** the report's claim verified by the same grep - `maya_exec_choose` is linked only by
  `exec_choose_test` (CMakeLists.txt:2301).
- **Locks / threads / stdout:** no locks, no threads, no I/O in the library - header-only pure functions;
  `to_string` returns a string (choose.hpp:418-439); the `measured_rules()` static is initialized thread-safe
  (C++11). The only stdout/stderr writes are the test's single summary line (choose_test.cpp:401-404). No
  interleaving surface.
- **Tests exercise the change:** the plan's five topologies are all pinned as fake facts
  (choose_test.cpp:72-119: mangonel 4xT4 two-socket P2P-within-pair, mortar one card, Paul P40+GTX 1080 no
  P2P, fake 4xV100 NVLink, fake 8-card), each to its rule id, stage/devs/layer ranges, tp/ep, CommKinds,
  expert-home spread and exact costs (mangonel :167-218 incl. the EP-off, TP-cap and batch levers; mortar
  :150-165; Paul :220-253; V100 :255-276; 8-card :278-298), plus the no-P2P and mixed defaults (:300-338),
  the no-match fallback (:340-357), the edges (:359-383) and the words (:385-398). The fixture geometry the
  test pins matches tests/fixtures/mem_planner/mangonel.txt (4x T4 15 GiB = 16106127360, 2+2 sockets,
  weights 24719106144, experts 23311270389, hidden 2048) and mortar.txt (RX 9070 XT 16 GiB). No test was
  changed from "answered" to "refused/fails" and no assertion weakened - the only test change in the diff is
  the new module; spec.lock's PLAT-3 line moved pending->pinned, which VER-1 allows and `trace.py --check`
  (re-run, rc 0) confirms.
- **Citations spot-checked (all accurate):** SAGUARO_PEER_HOT default 0.45 at engines/qfn/src/program/
  generate.cpp:5927; the peer P2P probe + host route at engines/qfn/src/core/peer_experts.cpp:145-166;
  SAGUARO_DS4_EP_PAIRS default "0:1,2:3" at src/ds4/ds4_model.cu:18507; the 15.75 GB/s PCIe 3.0 x16 figure at
  engines/qfn/include/strata/core/pcie_fast_link.hpp:11; ARCH 6's Comm/HostBounceComm/two-plus-two/N-way text
  at ref/ARCH-saguaro.md:706-715; "Main runs the LAST stage" at engines/qfn/strata_control/gpu_roles.py:4;
  the "gpu" row at docs/SETTINGS.md:2625; the Several-GPUs table + link-pick row at docs/FEATURES.md:495-501.
  (The report writes these paths unqualified - e.g. "generate.cpp:5927", "strata/core/pcie_fast_link.hpp:11" -
  they resolve under engines/qfn/; noted, not a defect.)
- **No paths outside the repo, no secrets:** grep of runtime/exec/ for `/data`, `/tmp`, `/opt`, `http` - no
  match. No credentials, tokens or host paths in the diff or the report.
- **Commit hygiene:** the three commits (5189ebba0d library, 947ee64658 tests + the three disclosed fixes +
  spec.lock, f34a685b6d report) each touch only their named files; no `git add -A` residue; no Co-Authored-By
  / Claude-Session / Assisted-by / Generated lines in any of the three messages (git log trailer grep rc 1).
- **PLAT-1 / sm_70 kept:** nothing in the library gates on compute capability; `cc_major/cc_minor` are only
  compared between cards for homogeneity (facts.hpp:27-28, choose.hpp:87-88). D-014/PLAT-6 respected by
  omission as the report says.

## Plan conformance

| # | Item (PLAN-p9-exec-choose.md) | Status |
|---|---|---|
| 1 | Read ref/PLAN-migration.md P9, ref/ARCH-saguaro.md (exec::choose / parallel plan / Comm), the multi-GPU decisions (ref/DECISIONS.md); N-way + topology-aware, sm_70 kept | done (5189ebba0d) - ARCH 6 cited through the headers (choose.hpp:1-6, rules.hpp:8-26, plan.hpp:1-9); the DECISIONS entry that bears on it is D-014 (sm_70/toolchain), respected: no capability gate anywhere (facts.hpp:27-28) |
| 2 | Add runtime/exec/: `exec::choose(facts, model shape, config)` -> a plan | done (5189ebba0d) - choose.hpp:213 `choose(const ModelShape&, const TopologyFacts&, const ChooseConfig&)`, pure, header-only, no I/O |
| 3 | The plan carries layer split / TP / EP per card set, which link each step uses (NVLink / P2P one socket / host bounce across sockets / none), and the expected cost | done - plan.hpp:30-59 (StagePlan's devs/tp/ep/within/handoff/cost_ms, ExpertHome, Plan); the four CommKinds are plan.hpp:19-24 |
| 4 | Today's measured rules as data, not code: 2+2 across sockets (P2P only within a pair), layer split default for a mixed or no-P2P box, the P40 + 1080 peer-device case, one-card | done - rules.hpp:70-86: six rows in match order (one-card, nvlink-flat, socket-pairs, peer-tier, no-p2p-split, mixed-split) + the fallback id (rules.hpp:89); a new box is a new row, no branch (test pins the table's shape, choose_test.cpp:140-147) |
| 5 | Tests: mangonel 4xT4 two-socket, mortar one card, Paul P40 + GTX 1080 no P2P, fake 4xV100 NVLink box, fake 8-card box | done (947ee64658) - all five present as fake facts (choose_test.cpp:72-119) and pinned (see above); re-run by me: 1744 checks OK, ctest 1/1 |
| 6 | No engine switches to it (P9 item 3 is per engine, later) | done - verified: no CMakeLists under engines/, src/, serve/, tests/ links maya_exec_choose; only exec_choose_test does (CMakeLists.txt:2301) |
| 7 | REPORT-p9-exec-choose.md: the facts it needs, how each engine's current choice maps onto it | done (f34a685b6d) - the sources table (REPORT-p9-exec-choose.md:64-77) and the engine-mapping table (:79-93), both complete; see N1 for the committed-vs-"untracked" note |

Nothing on the plan (or on the PLAN-migration P9 items it names as in scope - item 1 only; items 2-3 and the
exit are explicitly later work, REPORT-p9-exec-choose.md:123-130) is absent or postponed by the coder.

## GPU work owed to the manager

None from this change - it is a CPU-only library and its tests; no engine switched, so no card-side check
exists for it and I ran no GPU code, binary or tool. The card-side remainder of P9 is items 2-3 (the Comm
implementations, each engine switched only where its G3 is at least today's speed) and the load-time probe
that fills TopologyFacts per host - all listed by the coder at REPORT-p9-exec-choose.md:123-130 and open
questions O2-O3 (mangonel's stage granularity and the 4-way EP question are G3 decisions, not reviewable
here).

Rules checked: PLAT-1, PLAT-3, PLAT-5, PLAT-6 (via D-014), VER-1 (spec.lock pending shrink + @rule tag +
trace.py --check), CTX-3a (the NUMA figure's meaning), CFG-5 (the tuning-table pattern the rules follow);
the SPEC lives at ref/SPEC-saguaro.md in this worktree (the brief's plans/arch-next/ path does not exist
here); ARCH 6 / PLAN-migration P9 item 1 checked as the plan names them.
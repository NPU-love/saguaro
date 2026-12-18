# REVIEW-RESULT - mu-5-mac-facts (1.4 P3 item 17, MU-5): arena_budget.h -> runtime/mem/platform/mac_facts.hpp

VERDICT: MERGE-WITH-NITS

Reviewed `git diff dc22ce06f7880da28aa3752859bd76b80ba3e1f0..HEAD` (base int-14d) on branch
`saguaro/q1-mu-5-mac-facts`: 5 commits (`3c5b725099`, `f86c761404`, `5c38584f59`, `2025360814`, `417dc63385` = the
report), 11 files + the report, against PLAN-mu-5-mac-facts.md and REPORT-mu-5-mac-facts.md. Read-only review: no
code edited; the only file written is this one.

## 1. What the reviewer ran and verified (CPU only, one test module, one at a time)

| check | how | result |
|---|---|---|
| the plan's named unit test | `ctest --test-dir scratch/build -R "^mac_facts_test$" --output-on-failure` (test #10) + the binary directly (`scratch/review/ctest_run.log`) | 1/1 passed; "all passed", rc 0; 62 `check(...)` calls (63 hits minus the definition) |
| the build behind the test | `ninja -C scratch/build -n` at HEAD; `scratch/build_full.log` | "no work to do" (build current with HEAD); the log ends 226/226, 0 "warning", 0 "error"/"FAILED" |
| body identity of the move | `diff` of the base's `engines/qfn/metal/src/engine/arena_budget.h` vs `runtime/mem/platform/mac_facts.hpp` (re-done by the reviewer, not trusted from the report) | identical except the file's header comment, the namespace line (`strata::metal_engine` -> `saguaro::mem`) and the missing trailing newline (nit 1) |
| test identity | `diff` of the base's `engines/qfn/metal/tests/arena_budget_test.cpp` vs `runtime/mem/tests/mac_facts_test.cpp` | identical except the header comment, the include line, the `using` line - the 62 checks byte-identical; nothing weakened |
| git sees both as renames | `git diff --name-status -M` | R094 (header), R097 (test) - the move is what it claims |
| no env knob added/moved | `git diff` grep for `^+.*getenv` / `^-.*getenv` over the range | 0 / 0; `config/env_reads_allow.txt` untouched and still accurate (its metal rows are in files whose getenv lines did not move) |
| no sampler left in window.cpp | grep for `task_info` / `host_statistics64` / `memorystatus` / `HOST_VM_INFO64` | only comments; the kept `hw.memsize` / `vm.vm_page_filecache_min` reads are the ones REPORT section 5.2 says stay (MU-2/MU-3 rework them) |
| no stale include of the old header | `git grep 'include.*arena_budget'` | none; the three consumers include `platform/mac_facts.hpp` (window.cpp:18, stream.cpp:6, generate.cpp:78) |
| include-path rewiring sound | read `engines/qfn/metal/CMakeLists.txt` | `strata_metal_kernels` gains `runtime/mem` (:160-161); the `strata` target's `src/engine` entry (:184) was used only by generate.cpp's old `arena_budget.h` include - generate.cpp's and evict_conversations.cpp's other includes resolve via the existing entries; `"strata/platform/mac_memory.hpp"` reaches window.cpp through `strata_metal_host`/`mtl_rt`'s PUBLIC `engines/qfn/include` export; no `src/platform` dir can shadow `platform/mac_facts.hpp` |
| workflow yaml | `yaml.safe_load` (documented venv python) + step list | parses; qfn-metal's steps are checkout x2, metal-cpp cache + download, configure, build, `--help` - the dead `arena_budget_test` step is out, no other job touched |
| generated files | `git diff --name-status` | `serve/qfn_engine.py` and `engines/qfn/serve` 0-line diff; no extract tool owed |
| commits | `git log` over the range | one commit per numbered step + the report; plain messages; 0 Co-Authored-By / Claude / Assisted-by lines; branch has no upstream (no push) |
| worktree containment | `git status`, the diff body | clean tree; scratch/ is git-ignored and holds every log; no path outside the repo and no secret in the diff (the only `/tmp`//`/opt`//`/data` strings are the report's own prose about the rules it honoured) |

Not re-run (and why): the full ctest suite and the engines/qfn sub-build - the brief runs only the plan-named test
module; the Metal TUs - macOS-only, cannot build here (the coder's `-fsyntax-only` parses of generate.cpp both shapes
and the three mac_memory.hpp consumers are in `scratch/mu5/`, logs zero bytes = zero output; the stub
`scratch/mu5/stub/sys/sysctl.h` is a sane Linux stand-in for the parse).

## 2. Behaviour-preservation analysis (the review brief's correctness checks)

- **The arithmetic**: body-identical (verified above), so every reachable case is unchanged; the 62 checks pin the
  rule on the sizes of the Macs it was measured on.
- **`mem_pressure()`** (window.cpp:3322-3341): the old failure path mapped a failed level read to normal (`v=1` -> 0)
  and the new one too (`mac_pressure_state`'s level 0 -> 0); `pct` is -1 unreadable both ways. One disclosed edge:
  a successful sysctl returning a negative pct (not a real memorystatus_level value) would have kept its value before
  and maps to -1 now - unreachable in practice, disclosed (REPORT section 5.4). The 0.5 s cadence, the
  `SAGUARO_METAL_PRESSURE=0` gate and the 0/1/2 mapping are untouched.
- **`stream_arena`'s `avail_now` lambda** (window.cpp:1556-1565): the host_statistics64-failure fallback
  (`phys - allocated`) kept; the five counts and the page-size multiply are the same (the `vm_statistics64` fields
  are 64-bit, so `(double) vp.free * pg` is the old `vs.free_count * pg`); `host_page_size()` returns the same value
  the `vm_page_size` global carried.
- **`mac_avail_now()`** (window.cpp:3312-3317): same composition, failure still returns 0.
- **`proc_mem()`** (window.cpp:1524-1531): `mac_process_memory` maps `resident_size`/`phys_footprint` identically and
  returns false on failure -> 0/0 as before; the extra `getrusage` is disclosed and ignored by the caller.
- **`mac_memory_pressure()`** (mac_memory.hpp:125): the delegation returns the same raw level (0 unknown); its one
  consumer (conversation_memory.cpp:292, `>= 2`) is unaffected. The extra pct sysctl read per call is disclosed
  (REPORT section 5.4).
- **Feature OFF**: there is no runtime switch; the concern is the non-Metal build. On Linux the only touched code is
  the additive ctest seat (CMakeLists.txt:437-444) and `mac_memory.hpp`'s new readers, whose Linux arms return
  false/`{}`; generate.cpp's changed block sits inside `#if defined(SAGUARO_GPU_METAL)` (generate.cpp:76-79). The
  top-level build at HEAD is current and green (226/226, zero warnings) - the Linux side is byte-for-byte as before
  apart from the added test.
- **Locks / threads / stdout**: the diff adds no lock, no thread and no output statement; `mem_pressure`'s statics
  and the give/grow `fprintf` lines are pre-existing and unchanged (only qualifications moved around them), so no
  new interleaving or nested-acquire surface exists.
- **SPEC MEM-14** (the arena rule's behaviour) is preserved by construction (body-identical move + pinned checks +
  mechanical call sites); **CFG-2**: no getenv added or moved; **BLD-1**: the two CMakeLists re-track the header's
  new home (the Mac half of that tracking is pending the Mac build - section 4).

## 3. Plan conformance

The plan names ref/DESIGN-metal-unify.md (MU-5 row + 3.1), ref/PLAN-migration.md P3 item 17 and
ref/DECISIONS-ken-metal-unify.md; item 17's text is the binding requirement set (move / pure + Linux-tested /
deduplicate / delete the W:3311-3340 copies), plus the plan's own sentences (mechanical call sites + the REPORT
says what the Mac build must check; no SAGUARO_* env knobs; the report file; named paths, plain commits, no
attribution, no push). No PLAN-UPDATE or RCA is named. Every item:

| # | required item | status |
|---|---|---|
| 1 | arena budget arithmetic moved from `engines/qfn/metal/src/engine/arena_budget.h` into `runtime/mem/platform/mac_facts.hpp`, pure functions over plain inputs | done (`3c5b725099`; reviewer re-verified body identity by diff; pure: no Metal/Apple APIs, no env reads, no I/O in the header). Note: the plan's "(RAM, wired limit, footprint, pressure level)" parenthetical - the old header had no wired-limit field (the wired limit is planner.hpp's `MetalFacts` `wired_limit_bytes`, read by `probe_metal_facts` beside the moved `arena_keep`, generate.cpp:3354-3367); the coder treated the arithmetic + its 62 pinned checks as the contract and disclosed the reading (REPORT section 5.3). Reviewer agrees: adding a field would break the body-identity the move is judged on |
| 2 | unit-tested on Linux in ctest | done (`3c5b725099`: the test moved with the policy, `runtime/mem/tests/mac_facts_test.cpp`, seat at `CMakeLists.txt:441-444`; reviewer ran it: 1/1, 62 checks green). DESIGN 3.1's "runs on Linux CI" is a repo-wide aspiration: no workflow configures the top-level project with `MAYA_BUILD_TESTS=ON` yet (gpuless-ci.md:26's own note, its open item 4; REPORT section 5.5) - a pre-existing gap for every top-level test, not specific to this job |
| 3 | Mac samplers deduplicated with `mac_memory.hpp` | done (`5c38584f59`: `mac_vm_pages` + `mac_pressure_state` added, `mac_memory_pressure` delegates; window.cpp composes them; reviewer grep-verified no sampler shape left in window.cpp) |
| 4 | the duplicated copies the plan names deleted (W:3311-3340, found by content) | done (`5c38584f59`: the base window.cpp:3311-3340 region held exactly the two raw sampler bodies - the `host_statistics64` reader and the two `sysctlbyname` reads; both raw bodies are gone, the reads now exist once in mac_memory.hpp. What remains is `mac_avail_now()` / `mem_pressure()` as thin composition + cadence wrappers (REPORT section 5.1) - not copies: they carry no sampler code. Reviewer accepts the reading; the stricter "functions themselves gone" follow-up is the coder's open question 1 for the manager) |
| 5 | the Metal code calls the new header; call sites kept mechanical; the REPORT says what the Mac build must check | done (`f86c761404`: window.cpp / stream.cpp / generate.cpp's metal block qualified `saguaro::mem::`, the two CMakeLists include entries re-pointed, the old header `git rm`'d; REPORT section 3 lists the five Mac-build checks) |
| 6 | no SAGUARO_* env knobs | done (reviewer: 0 getenv lines added or removed over the range; the callers' existing reads are untouched where they were) |
| 7 | REPORT-mu-5-mac-facts.md | done (`417dc63385`; contents match the commits - file list, step boundaries, test results all verified against the tree) |
| 8 | named paths, plain commit messages, no attribution lines, no push | done (5 commits verified: one per step + the report; `git add` of named paths only; 0 attribution lines; no upstream on the branch) |

No test was changed from "answered" to "refused/fails"; no assertion weakened (the moved test is byte-identical).

## 4. Findings by severity

**Correctness bugs**: none found. The move is body-identical, the rewiring is mechanical, and every behaviour note
in the report (pressure-failure mapping, page size, the extra sysctl, the getrusage) checks out against the code.

**Nits (non-blocking)**:

1. `runtime/mem/platform/mac_facts.hpp:218` - the file ends without a trailing newline ("\ No newline at end of
   file"); the base header had one. Cosmetic.
2. Stale line references carried into updated text (pre-existing at the base, not introduced): `.github/workflows/
   macos.yml:179`'s comment cites `engines/qfn/metal/CMakeLists.txt:67-70` for runtime_hello's ctest entry - the
   `add_test` is at `engines/qfn/metal/CMakeLists.txt:88`; `docs/design/arch14/gpuless-ci.md:154` keeps
   `:43-49`/`:69-70` for the same file (the glob is at :54-60, the `add_test` at :88). Both were already off before
   this change; a drive-by fix would be welcome but is not this job's.

**For the manager (disclosed by the coder, judged consistent with the plan - not FIX-FIRST)**:

- The two interpretations above (rows 1 and 4 of the conformance table): the wired-limit parenthetical and the
  kept composition wrappers. If Ken reads either strictly, the follow-ups are mechanical.
- No CI lane runs the top-level ctest yet, so `mac_facts_test` runs wherever the suite is run manually (green here,
  1/1) but not in CI - gpuless-ci.md's open item 4, pre-existing.
- `mac_memory_pressure()` now reads both pressure sysctls per call (the discarded pct); negligible at its call
  frequency (REPORT section 5.4).

**GPU / Mac work left to the manager (none run in this review - no GPU, no engine, no `nvidia-smi`; the CUDA
toolkit headers appear only in the coder's `-fsyntax-only` parses)**:

- On a Mac (macos.yml's qfn-metal job on the next push, or the manager's Mac): the `engines/qfn/metal` configure +
  build - the include-path rewiring is the real test of this change (REPORT section 3.1); `saguaro-qfn --help`;
  `runtime_hello`; then the parity herd on Mac hardware.
- The arena-regrow / pressure scenario on the M2 Max - MU-2's acceptance card, after MU-2 lands (REPORT section 4).
- The usual manager rounds untouched by this job: the V100 parity round (CONTRIBUTING.md), the engines/qfn GPU
  suite, the top-level ctest GPU block.

Rules checked: MEM-14 (the Metal arena rule - behaviour preserved: body-identical move, 62 pinned checks, mechanical call sites), CFG-2 (no getenv added or moved; env_reads_allow.txt owes no regeneration), BLD-1 (the header's source dependencies re-tracked in both CMakeLists; the Linux build green at HEAD, the Mac half pending the Mac build), VER-6 (this review's own process rule: the conformance table and the rules-checked line above).
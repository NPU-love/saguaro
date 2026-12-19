# REPORT-int-14h - the 12-19 1.4 integration onto v1.4.0-beta.7 (= 1.4.0-beta.8)
(Manager-written from the Opus integrator's hand-back; the harness refused its write.)

saguaro/q1-int-14h on v1.4.0-beta.7 (b793d8b6ef): all 18 branches merged (--no-ff, one each): paul-oom-140b6,
mac-pressure-tick-restore, settings-1311-env-to-toml, mu-7-host-no-carve, attr-notices, plan-check-block-count,
p8-metal-gguf-readers, attr-lint, mac-sampling-14, nc-n0-1/2/3, p4-unit-8/10/11/12. None left out.
Int fixes: d949b10b0 (kl.py YAML_DOCS lost the deleted badges.yml), 39669772d (Metal build compiles
src/platform/host_telemetry.cpp, moved by p4-unit-8). Conflict resolutions: env_reads_allow regenerated; CMake target
lists kept from both sides; tools/test_attribution.py = attr-lint's full A8 guard; env_switches keeps the settings
removal + SAGUARO_SPEC_GUMBEL; unit 8's strata::platform:: qualification carried into unit 12's ChunkPlanState lambdas.
paul-oom round-2 review: no blocking finding; D-053 respected; LOW R2-1 (take-back reserves up to one image too many),
R2-2 (no take-back without a RAM reading), R2-3 (ledger line Linux-only); INFO R2-4 (every >=128 KiB buffer block
mmap'd - check park/restore speed). Still open from round 1: M1 planner line (Ken D-entry), L1, L2.
Tests (CPU): top-level ctest 131/131; engines/qfn 144/146 (pool_tasks/pool_cores host state, same as beta.7);
conversation-tests build 178/178; serve 2443 OK; tools 3756 with beta.7's 3 failures; CUDA sm_75 saguaro-qfn rc 0;
HIP 91/91; check_non_linux rc 0 (32/33); spec trace the same 2; env ban / region map / switch table rc 0.
Card checks owed: Paul long-ctx on beta.8 + park/restore speed on mangonel/mortar; the Mac build + gate + soak;
settings on a peer-tier host, P40, spec-pipe; HIP builds for mu-7 and p4 units; --plan on Qwen4; nc-n0-3 gdp.cu hipcc.
CHANGELOG "Fixed since beta.7": low-RAM kill fixed, Mac memory pressure, Mac sampling, --plan on Qwen4, settings.

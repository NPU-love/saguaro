// runtime/mem/tests/binding_test.cpp - the p3-binding-probe CPU unit test (PLAN-p3-binding-probe step 3:
// "choose() truth table on CPU"; ref/ARCH-saguaro.md 5.5, ref/SPEC-saguaro.md PERF-7, ref/DECISIONS.md D-025,
// ref/P3-BREAKDOWN.md Q11). Pure: it includes only saguaro/mem/binding.hpp - no GPU, no CUDA, no engine, no VMM -
// and pins the probe's whole truth table, including the conservative "P2.5 unmeasured -> never remap" state that
// holds on this base (REPORT-vmm-remap.md is absent; ref/P3-BREAKDOWN.md Q1).
#include "saguaro/mem/binding.hpp"

#include <cstdio>
#include <cstdlib>
#include <cstring>

using namespace saguaro::mem;

namespace {

int checks = 0;
void check(bool ok, const char* label) {
    ++checks;
    if (!ok) {
        std::fprintf(stderr, "FAIL: %s\n", label);
        std::exit(1);
    }
}

DeviceFacts facts(BindingBackend backend, BindingOs os, bool vmm, int dev = 0) {
    DeviceFacts f;
    f.backend = backend;
    f.os = os;
    f.vmm_supported = vmm;
    f.dev = dev;
    return f;
}

// choose() must return `want`, set a non-null `why`, and (when `why_has` is not null) put that substring in it.
void check_choose(DeviceFacts f, RemapVerdict verdict, bool selftest, Binding want, const char* why_has,
                  const char* label) {
    const char* why = nullptr;
    const Binding got = choose(f, verdict, selftest, &why);
    check(got == want, label);
    check(why != nullptr, label);
    if (why_has != nullptr) check(why != nullptr && std::strstr(why, why_has) != nullptr, label);
}

}  // namespace

int main() {
    // ---- binding_name
    check(std::strcmp(binding_name(Binding::remap), "remap") == 0, "binding_name(remap)");
    check(std::strcmp(binding_name(Binding::pointer_table), "pointer_table") == 0, "binding_name(pointer_table)");
    check(std::strcmp(binding_name(Binding::copy), "copy") == 0, "binding_name(copy)");

    // ---- has_pointer_table_path: Q11 - only CUDA/HIP (not Windows, not Metal) have the pointer-table path
    check(has_pointer_table_path(BindingBackend::cuda, BindingOs::linux), "cuda/linux has a pointer-table path");
    check(has_pointer_table_path(BindingBackend::hip, BindingOs::linux), "hip/linux has a pointer-table path");
    check(!has_pointer_table_path(BindingBackend::metal, BindingOs::macos), "Metal has no pointer-table path (Q11)");
    check(!has_pointer_table_path(BindingBackend::cuda, BindingOs::windows), "Windows keeps copy-into-slot (Q11)");
    check(!has_pointer_table_path(BindingBackend::hip, BindingOs::windows), "HIP-Windows keeps copy-into-slot (Q11)");

    // ---- the compiled verdict table: every row P2.5 has not measured yet (REPORT-vmm-remap.md absent, Q1), so
    // choose() never returns remap by default. An (backend, os) with no row reads unmeasured too.
    for (const VerdictRow& r : kRemapVerdictTable)
        check(r.verdict == RemapVerdict::unmeasured, "every verdict row is unmeasured until P2.5 lands");
    check(remap_verdict_for(BindingBackend::cuda, BindingOs::linux) == RemapVerdict::unmeasured,
          "cuda/linux verdict is unmeasured on this base");
    check(remap_verdict_for(BindingBackend::hip, BindingOs::linux) == RemapVerdict::unmeasured,
          "hip/linux verdict is unmeasured on this base");
    check(remap_verdict_for(BindingBackend::metal, BindingOs::macos) == RemapVerdict::unmeasured,
          "metal/macos verdict is unmeasured");
    // a (backend, os) pair with no row: read unmeasured (defensive)
    check(remap_verdict_for(BindingBackend::metal, BindingOs::linux) == RemapVerdict::unmeasured,
          "an unlisted (backend, os) reads unmeasured");

    // ---- choose(): the remap corner - all three conditions hold (VMM + verdict ok + self-test)
    check_choose(facts(BindingBackend::cuda, BindingOs::linux, true), RemapVerdict::ok, true, Binding::remap,
                 "self-test passed", "remap: cuda/linux vmm+verdict-ok+selftest");
    check_choose(facts(BindingBackend::hip, BindingOs::linux, true), RemapVerdict::ok, true, Binding::remap,
                 "self-test passed", "remap: hip/linux vmm+verdict-ok+selftest");

    // ---- choose(): each condition failing alone drops remap, to pointer_table where the backend has that path
    // (cuda/hip on Linux), with the reason naming the condition that failed.
    check_choose(facts(BindingBackend::cuda, BindingOs::linux, true), RemapVerdict::ok, false, Binding::pointer_table,
                 "self-test failed", "self-test fail -> pointer_table");
    check_choose(facts(BindingBackend::cuda, BindingOs::linux, true), RemapVerdict::fail, true, Binding::pointer_table,
                 "D-025", "verdict fail -> pointer_table (D-025)");
    check_choose(facts(BindingBackend::cuda, BindingOs::linux, true), RemapVerdict::unmeasured, true,
                 Binding::pointer_table, "until measured", "verdict unmeasured -> pointer_table");
    check_choose(facts(BindingBackend::cuda, BindingOs::linux, false), RemapVerdict::ok, true, Binding::pointer_table,
                 "no VMM", "no VMM -> pointer_table");
    check_choose(facts(BindingBackend::hip, BindingOs::linux, false), RemapVerdict::unmeasured, true,
                 Binding::pointer_table, "no VMM", "no VMM (hip) -> pointer_table");

    // ---- choose(): the platforms with no pointer-table path (Q11) fall to copy, never pointer_table
    // Metal (no VMM in reality, and no pointer-table kernels):
    check_choose(facts(BindingBackend::metal, BindingOs::macos, false), RemapVerdict::unmeasured, true, Binding::copy,
                 "copy-into-slot", "Metal (no VMM) -> copy");
    check_choose(facts(BindingBackend::metal, BindingOs::macos, false), RemapVerdict::ok, true, Binding::copy,
                 "copy-into-slot", "Metal (verdict ok, still no VMM/path) -> copy");
    // Metal degenerate (claims VMM): the unmeasured verdict + the missing pointer-table path still keep it off
    // remap and off pointer_table.
    check_choose(facts(BindingBackend::metal, BindingOs::macos, true), RemapVerdict::unmeasured, true, Binding::copy,
                 "copy-into-slot", "Metal degenerate (vmm claimed, verdict unmeasured) -> copy");
    // Windows (CUDA / HIP): the current reality is an unmeasured verdict, so even a VMM card lands on copy.
    check_choose(facts(BindingBackend::cuda, BindingOs::windows, true), RemapVerdict::unmeasured, true, Binding::copy,
                 "copy-into-slot", "Windows (VMM, verdict unmeasured) -> copy");
    check_choose(facts(BindingBackend::hip, BindingOs::windows, false), RemapVerdict::unmeasured, true, Binding::copy,
                 "copy-into-slot", "HIP-Windows (no VMM) -> copy");
    // ... and the OS-agnostic corner: were P2.5 ever to measure Windows CUDA remap-ok with VMM + a passing
    // self-test, choose() returns remap (PERF-7: "pointer tables until a measured run passes").
    check_choose(facts(BindingBackend::cuda, BindingOs::windows, true), RemapVerdict::ok, true, Binding::remap,
                 "self-test passed", "Windows CUDA measured remap-ok -> remap");

    // ---- the default state on this base: with the table as shipped (all unmeasured), no device remaps.
    for (const VerdictRow& r : kRemapVerdictTable) {
        const DeviceFacts f = facts(r.backend, r.os, r.backend != BindingBackend::metal);
        const char* why = nullptr;
        const Binding b = choose(f, remap_verdict_for(r.backend, r.os), true, &why);
        check(b != Binding::remap, "shipped table: no backend remaps (P2.5 pending)");
        check(why != nullptr, "shipped table: every choice carries a reason");
    }

    // ---- choose() with no `why` out-parameter still works (the pointer is optional)
    check(choose(facts(BindingBackend::cuda, BindingOs::linux, true), RemapVerdict::ok, true) == Binding::remap,
          "choose() works without a why out-parameter");

    std::printf("mem_binding_test: %d checks OK\n", checks);
    return 0;
}
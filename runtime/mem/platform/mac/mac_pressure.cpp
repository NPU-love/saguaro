// runtime/mem/platform/mac/mac_pressure.cpp - MU-3's Mac sampler (1.4 P3 item 19;
// ref/DESIGN-metal-unify.md 4's "macOS pressure (foreign pressure, MEM-9)" + 6's MU-3 row;
// ref/SPEC-saguaro.md MEM-9, MEM-14): the adapter, and NOTHING but the Apple API calls.
//
// DESIGN-metal-unify 4 names the four readers: kern.memorystatus_vm_pressure_level (warn/critical),
// kern.memorystatus_level, phys_footprint (reconcile.hpp:58's one process figure) and vm.swapusage;
// hw.memsize and the raised iogpu.wired_limit_mb (MEM-11's dedicated-mode figure) ride along so the
// sample is one read per beat and the log line carries them. The same readers exist in
// engines/qfn/include/strata/platform/mac_memory.hpp and window.cpp's mem_pressure (W:3311-3340) -
// MU-5 deduplicates them with mac_facts.hpp (NOT merged into this base); until then this is the
// pressure path's one copy, deliberately mechanical: no state, no decisions (all in
// saguaro/mem/mac_pressure.hpp, Linux-tested), no caching (the thread beats at 1 Hz).
//
// The window's SAGUARO_METAL_PRESSURE=0 off-switch is NOT ported: the pressure thread runs in
// shared mode only (MEM-11), and a Mac that wants it off runs dedicated - an env read here would
// need an env_reads_allow entry for a switch the mode already carries.
//
// macOS-only (the CMake target is APPLE-gated); the Mac build is what verifies this compiles and
// the six reads answer - REPORT-mu-3-mac-pressure.md lists the checks.
#if defined(__APPLE__)

#include "saguaro/mem/mac_pressure.hpp"

#include <mach/mach.h>
#include <sys/sysctl.h>
#include <sys/types.h>

#include <cstdint>

namespace saguaro::mem {

MacUseFigures mac_sample_pressure(uint64_t pool_used) {
    MacUseFigures f;
    f.pool_used = pool_used;

    // The level (DESIGN 4's first reader): 1 normal, 2 warn, 4 critical -> 0/1/2. Unreadable: the
    // sample is invalid - unknown is neither pressure nor clear (the monitor's rule).
    int v = 1;
    size_t len = sizeof v;
    if (sysctlbyname("kern.memorystatus_vm_pressure_level", &v, &len, nullptr, 0) != 0) return f;
    f.valid = true;
    f.level = v >= 4 ? 2 : v >= 2 ? 1 : 0;

    // The share of the RAM available now (%), -1 when unknown (the hysteresis's figures).
    int pct = -1;
    len = sizeof pct;
    f.pct = sysctlbyname("kern.memorystatus_level", &pct, &len, nullptr, 0) == 0 ? static_cast<double>(pct) : -1.0;

    // The RAM size (the hysteresis's room is a share OF phys).
    uint64_t mem = 0;
    len = sizeof mem;
    if (sysctlbyname("hw.memsize", &mem, &len, nullptr, 0) == 0) f.phys = mem;

    // The process's one figure (MEM-3: never RSS + Metal) - logged, reconciled by the reconcile path.
    task_vm_info_data_t vmi{};
    mach_msg_type_number_t cnt = TASK_VM_INFO_COUNT;
    if (task_info(mach_task_self(), TASK_VM_INFO, reinterpret_cast<task_info_t>(&vmi), &cnt) == KERN_SUCCESS)
        f.footprint = vmi.phys_footprint;

    // The raised wired limit (MEM-11's dedicated check; 0 when unset - the log line says so).
    int wired = 0;
    len = sizeof wired;
    if (sysctlbyname("iogpu.wired_limit_mb", &wired, &len, nullptr, 0) == 0 && wired > 0)
        f.wired_limit = static_cast<uint64_t>(wired) << 20;

    // The swap in use (DESIGN 4's fourth reader) - logged only; the decisions never read it.
    struct xsw_usage su {};
    len = sizeof su;
    if (sysctlbyname("vm.swapusage", &su, &len, nullptr, 0) == 0) f.swap_used = su.xsu_used;

    return f;
}

}  // namespace saguaro::mem

#endif  // defined(__APPLE__)
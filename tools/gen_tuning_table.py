#!/usr/bin/env python3
"""tools/gen_tuning_table.py - generate include/saguaro/config/tuning_table_generated.hpp: the compiled
tuning table, the policy constants and the per-arch rows (1.4 P2 item 7; ARCH 4, 4.1; SPEC MEM-7,
SCHED-5, SCHED-6, CFG-5; DECISIONS D-001, D-002, D-004, D-018, D-027, D-032, D-035).

    python3 tools/gen_tuning_table.py           (writes the header)
    python3 tools/gen_tuning_table.py --check   (exit 1 while the header is not what this file gives)

The source data lives here - one constant per decision, each citing the rule it carries - and the
emitted header is the compiled table (ARCH 4: "Compiled tuning tables ... -> generated struct Tuning").
Nothing reads the header yet (the plan's own words: "No behaviour change: the engines don't read it
yet"); P3 wires it (ref/PLAN-migration.md P3 items 1-3: claims with answer_reserve, the broker over the
give-way table, evictables idle by recent_s).  tools/test_gen_tuning_table.py pins the give-way order
(D-002: "a test pins the order"; MEM-7: "The order is pinned by a test; changing it needs Ken") and
every constant below.  CPU only, no engine, no GPU.
"""
from __future__ import annotations

import argparse
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / "include" / "saguaro" / "config" / "tuning_table_generated.hpp"

# ---- the policy constants (compiled, not user settings - D-018: "Weights and aging live in the
# compiled tuning table, not a user setting") ----

# The families, ARCH 17's table: QFN/Qwen4, DeepSeek-V4.1-Flash, ERNIE-5.5 (its own family), GLM-5.3-Flash,
# MiniMax-M3.1, Hy4-Flash, Inkling-2, Ling-3.2.
FAMILIES = ("qfn", "ds4", "ernie", "glm", "mm3", "hy4", "ik2", "ling")

# answer_reserve, cells, per family (D-001: "answer_reserve 32K, compiled per family"; ARCH 3
# ModelSpec.answer_reserve = 32768).  A claim is min(max_context, prompt + min(max_new, answer_reserve))
# cells, grown in answer_reserve steps (ARCH 5.4).
ANSWER_RESERVE_CELLS = 32768

# recent_s, seconds - ONE compiled value for all families (D-027/r2-Q10; SPEC MEM-7): the window that
# splits the give-way table's idle ranks, (3) idle longer than recent_s vs (6) finished a turn within
# recent_s (ARCH 5.3).  120 s is DS4's elastic hold folded in (src/ds4/ds4_main.cpp, the
# SAGUARO_DS4_ELASTIC_HOLD_S default 120.0; D-027: "DS4's 120 s folds in"; D-002's "~60 s" window is
# superseded by D-027) until the P0 agent-gap measurement sets the value (PLAN-migration P0 item 6: the
# rounded p90 of real agent gaps becomes recent_s in a DECISIONS entry; the numbers wait for a
# production build that logs the conversation identity).  tools/test_gen_tuning_table.py pins the value
# against src/ds4/ds4_main.cpp's default, so the fold cannot drift silently.
RECENT_S = 120.0

# Ranks (D-004: 0-9, higher ranks get precedence and a larger share; rank 0 = idle time only).
RANK_COUNT = 10
DEFAULT_RANK = 5          # D-018; D-035: the default rank, and behind llama-swap without auth
# Aging (SCHED-5, D-018/r2-Q1): the effective rank - admission order only (D-032/rv-Q3) - is
# min(RANK_CAP, base + AGE_CAP, base + floor(wait / AGE_STEP_S)); rank 0 never ages.  Once admitted a
# request is at its BASE rank for displacement, shares and expert-cache weighting (D-032/rv-Q3).
AGE_STEP_S = 60.0
AGE_CAP = 3
RANK_CAP = 9
# Anti-thrash (D-032/rv-Q3; SCHED-9): a displaced conversation that resumed gets this much decoding
# before it can be displaced again.
RESUME_GRACE_S = 30.0
# Shares (SCHED-6, D-018/r2-Q1): w(r) = 2^((r-5)/2) - rank 5 = 1, rank 9 = 4, rank 1 = 0.25.  Rank 0 is
# idle-only and its weight is unused (ARCH 7 RankPolicy).  The draft-token budget per step splits by
# w(base rank) times the controller-proposed width; prompt-read slices go to the higher rank first.
RANK_WEIGHTS = tuple(2.0 ** ((r - 5) / 2) for r in range(RANK_COUNT))
# The old FairLock classes map onto ranks (D-018/r2-Q1, D-035/rv-Q6).  A client may request a lower rank
# than its principal's, never higher (D-035).
LEGACY_CLASS_RANKS = (("low", 2), ("normal", 5), ("high", 8))

# The give-way order (SPEC MEM-7, D-002) - first to last.  The test pins it; changing it needs Ken
# (D-002).  Steps (8) and (9) pause rather than give (SCHED-9, SCHED-9a; D-030, D-032).
GIVE_WAY_ORDER = (
    (1, "saved_ram_copies", "RAM copies of conversations already saved to disk"),
    (2, "page_cache", "page cache of weight files"),
    (3, "idle_vram_old", "VRAM of conversations idle longer than recent_s, moved to RAM"),
    (4, "ple_rows", "PLE rows"),
    (5, "expert_ram_tier", "expert RAM tier, coldest first"),
    (6, "idle_vram_recent", "VRAM of conversations that finished a turn within recent_s "
                            "(an agent between tool calls), moved to RAM"),
    (7, "expert_vram_cache", "expert VRAM cache, coldest first, down to the staging ring"),
    (8, "lower_rank_pause", "running conversations of lower BASE rank are paused (SCHED-9)"),
    (9, "deadlock_break", "the equal-rank deadlock break (SCHED-9a)"),
)

# ---- the per-arch rows (CFG-5; ARCH 4, 4.1) ----

# The capability classes - the table's row keys (CFG-5).  Capabilities are declared per class and never
# inherited; the parent link carries TUNING values only (CFG-5).  An unknown newer card uses the generic
# PTX/LLVM-IR path of its nearest older class, never an "a" kernel, and says so once (CFG-5).  The CPU
# classes carry their vendor prefix throughout (CFG-5 writes "x86.avx1, avx2, ..." with the prefix elided).
ARCH_CLASSES = (
    ("nv.c60", "sm_60"),
    ("nv.c61", "sm_61/62"),
    ("nv.c70", "sm_70/72"),
    ("nv.c75", "sm_75"),
    ("nv.c80", "sm_80/86/87"),
    ("nv.c89", "sm_89"),
    ("nv.c90a", "sm_90a"),
    ("nv.c100a", "sm_100a/103a"),
    ("nv.c120", "sm_120/121"),
    ("amd.gcn5", "gfx900/906"),
    ("amd.cdna", "gfx908/90a/94x"),
    ("amd.rdna2", "gfx103x"),
    ("amd.rdna3", "gfx110x"),
    ("amd.rdna35", "gfx115x"),
    ("amd.rdna4", "gfx120x"),
    ("apple7", "M1"),
    ("apple8", "M2"),
    ("apple9", "M3/M4"),
    ("x86.avx1", ""),
    ("x86.avx2", ""),
    ("x86.avx512", ""),
    ("x86.avx512vnni", ""),
    ("arm.neon", ""),
    ("arm.dotprod", ""),
    ("arm.i8mm", ""),
)

# Fields a class does not take from its parent (ARCH 4.1 tuning_cut; CFG-5's example): sm_61 runs FP16
# at 1/64 rate, so it cuts the FP16 tuning it would otherwise take from sm_60.
ARCH_CUTS = (("nv.c61", "fp16"),)

# Adjusters registered on a class (ARCH 4.1); inert on every other class, and an override naming one on
# the wrong class is a load error.
ARCH_ADJUSTERS = (
    ("nv.c60", "pattn_sm60"),
    ("nv.c61", "expert_grp"),
    ("amd.rdna4", "q8_packed"),
)

# No tuning values yet: the rows' values arrive by the machine profile's calibration (CFG-6,
# `saguaro calibrate`) and reviewed promotion into this table (CFG-6; D-005: "tuned values must be real
# defaults").  The resolve order - override > machine profile > exact arch row > class > tuning_parent...
# > backend generic > generic (ARCH 4.1) - and the row keys (arch or class, family, quant, topology
# class; ARCH 4) land with the resolver (P3).  tuning_abi (CFG-6: a hash of the kernel-variant ids and
# the exact-choice field definitions, generated with the tuning tables) waits for the kernel registry and
# the field definitions to exist; hashing nothing today would mint a constant that looks real.


def _cstr(text: str) -> str:
    """A C++ string literal for text (no escapes occur in this table's data)."""
    assert '"' not in text and "\\" not in text, text
    return f'"{text}"'


def _giveway_lines() -> list:
    """The kGiveWayOrder array's lines; a `what` too long for one line splits into two adjacent
    literals (C++ concatenates them), so the MEM-7 wording stays whole and the line stays short."""
    lines = []
    for rank, gid, what in GIVE_WAY_ORDER:
        head = f"    {{{rank}, {_cstr(gid)}, "
        whole = head + _cstr(what) + "},"
        if len(whole) <= 120:
            lines.append(whole)
            continue
        mid = len(what) // 2
        spaces = [i for i, ch in enumerate(what) if ch == " "]
        cut = min(spaces, key=lambda i: abs(i - mid))
        # the joining space stays inside the first literal, so C++'s concatenation rebuilds `what` whole
        lines.append(head + _cstr(what[:cut] + " "))
        lines.append(" " * len(head) + _cstr(what[cut + 1:]) + "},")
    return lines


def render() -> str:
    out = []
    a = out.append
    a("// include/saguaro/config/tuning_table_generated.hpp - the compiled tuning table (ARCH 4, 4.1).")
    a("//")
    a("// GENERATED - do not edit by hand:  python3 tools/gen_tuning_table.py   (writes this file; --check")
    a("// verifies it).  The generator (tools/gen_tuning_table.py) holds the source data - the policy")
    a("// constants and the per-arch rows - and emits this header.")
    a("//")
    a("// Nothing reads it yet: the plan's own words, \"No behaviour change: the engines don't read it")
    a("// yet\".  P3 wires it (ref/PLAN-migration.md P3 items 1-3): claims with answer_reserve, the broker")
    a("// over the give-way table, evictables idle by recent_s.  tools/test_gen_tuning_table.py pins the")
    a("// give-way order (MEM-7: \"The order is pinned by a test; changing it needs Ken\" - D-002) and")
    a("// every constant here.")
    a("#pragma once")
    a("")
    a("#include <cstdint>")
    a("")
    a("namespace saguaro::config {")
    a("")
    a("// ---- policy constants: compiled, not user settings (D-018: \"Weights and aging live in the")
    a("// compiled tuning table, not a user setting\") ----")
    a("")
    a("// Ranks (D-004): 0-9, higher ranks get precedence and a larger share; rank 0 = idle time only.")
    a(f"constexpr int kRankCount = {RANK_COUNT};")
    a(f"constexpr int kDefaultRank = {DEFAULT_RANK};   // D-018; D-035: behind llama-swap without auth")
    a("")
    a("// Aging (SCHED-5, D-018/r2-Q1): the effective rank - admission order only (D-032/rv-Q3) - is")
    a("// min(kRankCap, base + kAgeCap, base + floor(wait / kAgeStepS)); rank 0 never ages.  Once admitted")
    a("// a request is at its BASE rank for displacement, shares and expert-cache weighting (D-032/rv-Q3).")
    age = (
        (f"constexpr double kAgeStepS = {AGE_STEP_S};", "SCHED-5: one effective rank per 60 s of waiting"),
        (f"constexpr int kAgeCap = {AGE_CAP};", "SCHED-5: at most +3"),
        (f"constexpr int kRankCap = {RANK_CAP};", "SCHED-5: capped at 9"),
    )
    pad = max(len(code) for code, _ in age) + 2
    for code, note in age:
        a(f"{code:<{pad}}// {note}")
    a("")
    a("// Anti-thrash (D-032/rv-Q3; SCHED-9): a displaced conversation that resumed gets this much")
    a("// decoding before it can be displaced again.")
    a(f"constexpr double kResumeGraceS = {RESUME_GRACE_S};")
    a("")
    a("// Shares (SCHED-6, D-018/r2-Q1): w(r) = 2^((r-5)/2) - rank 5 = 1, rank 9 = 4, rank 1 = 0.25.")
    a("// Rank 0 is idle-only and its weight is unused (ARCH 7 RankPolicy).  The draft-token budget per")
    a("// step splits by w(base rank) times the controller-proposed width; prompt-read slices go to the")
    a("// higher rank first.")
    a(f"constexpr double kRankWeight[kRankCount] = {{")
    vals = [f"{w!r}," for w in RANK_WEIGHTS]
    vpad = max(len(v) for v in vals) + 3
    for r, (v, w) in enumerate(zip(vals, RANK_WEIGHTS)):
        note = "r=0 (idle only - unused)" if r == 0 else f"r={r}"
        a(f"    {v:<{vpad}}// {note}")
    a("};")
    a("")
    a("// answer_reserve, cells, per family (D-001: \"answer_reserve 32K, compiled per family\"; ARCH 3")
    a("// ModelSpec.answer_reserve).  A claim is min(max_context, prompt + min(max_new, answer_reserve))")
    a("// cells, grown in answer_reserve steps (ARCH 5.4).  The families are ARCH 17's.")
    a("struct FamilyAnswerReserve { const char* family; int64_t cells; };")
    a("constexpr FamilyAnswerReserve kAnswerReserve[] = {")
    for family in FAMILIES:
        a(f"    {{{_cstr(family)}, {ANSWER_RESERVE_CELLS}}},")
    a("};")
    a("")
    a("// recent_s, seconds - ONE compiled value for all families (D-027/r2-Q10; SPEC MEM-7).  It splits")
    a("// the give-way table's idle ranks: (3) idle longer than recent_s, (6) finished a turn within")
    a("// recent_s (an agent between tool calls) (ARCH 5.3).  120 s is DS4's elastic hold folded in")
    a("// (src/ds4/ds4_main.cpp, SAGUARO_DS4_ELASTIC_HOLD_S's default 120.0; D-027: \"DS4's 120 s folds")
    a("// in\"; D-002's \"~60 s\" window is superseded by D-027) until the P0 agent-gap measurement sets")
    a("// the value (PLAN-migration P0 item 6: the rounded p90 of real agent gaps becomes recent_s in a")
    a("// DECISIONS entry).  saguaro_return_after_give_total counts a conversation that returns within")
    a("// 2 x recent_s after its VRAM gave way (MEM-7).")
    a(f"constexpr double kRecentS = {RECENT_S};")
    a("")
    a("// The old FairLock classes map onto ranks (D-018/r2-Q1, D-035/rv-Q6).  A client may request a")
    a("// lower rank than its principal's, never higher (D-035).")
    a("struct LegacyClassRank { const char* legacy; int rank; };")
    a("constexpr LegacyClassRank kLegacyClassRanks[] = {")
    for legacy, rank in LEGACY_CLASS_RANKS:
        a(f"    {{{_cstr(legacy)}, {rank}}},")
    a("};")
    a("")
    a("// The give-way order (SPEC MEM-7, D-002) - the compiled table the broker gives through, first to")
    a("// last.  The order is pinned by tools/test_gen_tuning_table.py; changing it needs Ken (D-002).")
    a("// Ranks 3 and 6 split the idle conversations by recent_s (ARCH 5.3).  Cost only breaks ties")
    a("// inside a rank (MEM-7); one log line per give: mem.give{from_owner, bytes, for_conv, rank}")
    a("// (ARCH 5.3).  Write rule: RAM copies not yet on disk are written first, then count as (1).")
    a("// Between encodes the vision loan's memory is back with its lender and counts in (7); during an")
    a("// encode it is the MEM-5 exception (D-031/rv-Q2).  Steps (8) and (9) pause rather than give")
    a("// (SCHED-9, SCHED-9a; D-030, D-032).")
    a("struct GiveWayStep { int rank; const char* id; const char* what; };")
    a("constexpr GiveWayStep kGiveWayOrder[] = {")
    out.extend(_giveway_lines())
    a("};")
    a("")
    a("// ---- per-arch rows (CFG-5; ARCH 4, 4.1) ----")
    a("")
    a("// The capability classes - the table's row keys.  Capabilities are declared per class and never")
    a("// inherited; the parent link carries TUNING values only (CFG-5).  An unknown newer card uses the")
    a("// generic PTX/LLVM-IR path of its nearest older class, never an \"a\" kernel, and says so once")
    a("// (CFG-5).")
    a("constexpr const char* kArchClasses[] = {")
    for cls, note in ARCH_CLASSES:
        suffix = f"{'':<{18 - len(cls)}}// {note}" if note else ""
        a(f"    {_cstr(cls)},{suffix}")
    a("};")
    a("")
    a("// Fields a class does not take from its parent (ARCH 4.1 tuning_cut): sm_61 runs FP16 at 1/64")
    a("// rate, so it cuts the FP16 tuning it would otherwise take from sm_60 (CFG-5's example).")
    a("struct ArchCut { const char* cls; const char* field; };")
    a("constexpr ArchCut kArchCuts[] = {")
    for cls, field in ARCH_CUTS:
        a(f"    {{{_cstr(cls)}, {_cstr(field)}}},")
    a("};")
    a("")
    a("// Adjusters registered on a class (ARCH 4.1); inert on every other class, and an override naming")
    a("// one on the wrong class is a load error (it would be inert).")
    a("struct ArchAdjuster { const char* cls; const char* name; };")
    a("constexpr ArchAdjuster kArchAdjusters[] = {")
    for cls, name in ARCH_ADJUSTERS:
        a(f"    {{{_cstr(cls)}, {_cstr(name)}}},")
    a("};")
    a("")
    a("// No tuning values yet: the rows' values arrive by the machine profile's calibration (CFG-6,")
    a("// `saguaro calibrate`) and reviewed promotion into this table (CFG-6; D-005: \"tuned values must")
    a("// be real defaults\").  The resolve order - override > machine profile > exact arch row > class >")
    a("// tuning_parent... > backend generic > generic (ARCH 4.1) - and the row keys (arch or class,")
    a("// family, quant, topology class; ARCH 4) land with the resolver (P3).  tuning_abi (CFG-6) waits")
    a("// for the kernel-variant ids and the exact-choice field definitions to exist.")
    a("")
    a("}  // namespace saguaro::config")
    return "\n".join(out) + "\n"


def main(argv=None) -> int:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--check", action="store_true",
                    help="exit 1 while the header is not what this file gives")
    a = ap.parse_args(argv)
    text = render()
    if a.check:
        now = OUT.read_text(encoding="utf-8") if OUT.is_file() else None
        if now != text:
            print(f"{OUT.relative_to(ROOT)} is not what the generator gives - run: "
                  "python3 tools/gen_tuning_table.py", file=sys.stderr)
            return 1
        return 0
    OUT.parent.mkdir(parents=True, exist_ok=True)
    OUT.write_text(text, encoding="utf-8")
    print(f"{OUT.relative_to(ROOT)}: {len(GIVE_WAY_ORDER)} give-way steps, {len(ARCH_CLASSES)} arch "
          f"classes, {len(FAMILIES)} families written")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
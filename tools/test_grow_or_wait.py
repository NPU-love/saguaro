"""tools/test_grow_or_wait.py - 1.3.11 (grow-or-wait-1311): a running answer is never ended for memory - the
engine's grow-short wiring in engines/qfn/src/program/generate.cpp as the source states it: no GPU, no build.

The 1.3.10 behaviour the hotfix replaces: slot_grow_or_end ended a decoding slot whose K/V could not grow with
slot_end(b, "ram" | "vram"), and serve/qfn_engine.py's raise_bad_finish turned that into a 503 AFTER the answer
was already streaming.  The fix (the plan's steps 1-3, ref/P3-BREAKDOWN.md Q13): the decision is the pure
header strata/program/grow_wait.hpp (its logic is pinned by engines/qfn/src/program/grow_wait_test.cpp on the
CPU); generate.cpp's wiring is pinned here - the ram/vram short is a WAIT (the slot stays, the give-way runs,
the window retries, the wait is named in a log line), `length` (the slot budget) keeps its end, the one case a
wait can never answer (RAM give-way exhausted, nothing else holding memory, nothing produced yet) ends with the
clear error before any output, and slot_end's remaining ram/vram callers are exactly the documented ones:
end_slots_vram (a window that found no VRAM on its stage - the window itself, not the K/V grow) and slot_yarn's
faults (the SAGUARO_TEST_YARN_REFUSE hook and a failed move to YaRN).

    python -m unittest tools.test_grow_or_wait -v
"""
from pathlib import Path
import unittest

ROOT = Path(__file__).resolve().parents[1]
GEN = ROOT / "engines" / "qfn" / "src" / "program" / "generate.cpp"
HDR = ROOT / "engines" / "qfn" / "include" / "strata" / "program" / "grow_wait.hpp"


def _body(text: str, start: str, end: str) -> str:
    """The source between two anchors (each lambda's body, in generate.cpp's declaration order)."""
    i = text.index(start)
    j = text.index(end, i + len(start))
    return text[i:j]


class GrowOrEndWaits(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.gen = GEN.read_text(encoding="utf-8")
        cls.grow = _body(cls.gen, "auto slot_grow_or_end = [&]", "auto copy_from_slot = [&]")   # (copy_to_slot: gone, PLAN-p3-delete-solo-session)
        cls.yarn = _body(cls.gen, "auto slot_yarn = [&]", "auto stage_verifier = [&]")
        cls.end_vram = _body(cls.gen, "auto end_slots_vram = [&]", "std::mutex bell_mu;")
        cls.slot_end = _body(cls.gen, "auto slot_end = [&]", "// a STOP is for the request on the control lines")

    # The 1.4 line (int-14e's forward port of 1.3.11): slot_grow_or_end's half of this hotfix is p3-grow-path's
    # step 1 there - the same rule (ref/P3-BREAKDOWN.md Q13, CTX-1: a memory shortfall never ends a running answer)
    # on the claim book + Broker, the wait said as `BWAIT <slot> memory|vision` once per wait, and `length` left
    # to max_context alone (CTX-2: the verdict's own end, never the slot budget).  grow_wait.hpp's decide() is not
    # wired there, and its EndMemory case (the one wait nothing can answer) is the driver's wait-forever bound
    # (serve/qfn_engine.py ROOM_IDLE_REFUSALS_MAX) plus the pause engine on this line.  These pins follow the 1.4
    # code; slot_yarn's wait (below) is 1.3.11's as merged.
    def test_grow_short_is_a_wait_not_an_end(self):
        self.assertNotIn('slot_end(b, ram ? "ram"', self.grow)
        self.assertNotIn('slot_end(b, vram', self.grow)
        self.assertNotIn('"vram" : "length"', self.grow)
        self.assertIn("return 2;", self.grow)
        self.assertIn('strata::platform::protocol_printf("BWAIT %d %s\\n", b, vision_hold ? "vision" : "memory");',
                      self.grow)

    def test_no_memory_end_in_the_grow_path(self):
        # CTX-2: `length` is max_context's alone - the grow path ends no slot for memory or the slot budget
        self.assertNotIn('"length", true)', self.grow)
        self.assertNotIn('slot_end(b, "ram"', self.grow)

    def test_a_stopped_wait_ends_at_once(self):
        # Ken's rule: running answers finish on stop.  A waiting slot has no window coming to process its stop,
        # so the wait ends it as a window's verdict would - "cancel", and a lane slot keeps nothing of a
        # cancelled read (the fl_verdict precedent) - in both wait paths
        self.assertIn("if (sl.bwait_mem && sl.stop) {", self.grow)
        self.assertIn('slot_end(b, "cancel", !sl.lane);', self.grow)
        self.assertIn("if (sl.stop) {", self.yarn)
        self.assertIn('slot_end(b, "cancel", !sl.lane);', self.yarn)

    def test_yarn_memory_short_waits(self):
        # slot_yarn's "no VRAM for its YaRN RoPE rows": the same wait (the plan's second cited end, 1.3.10's
        # "vram" at :18878), while its faults keep the end: the test hook and a failed move (a fault is not a
        # memory short - the move failure's slot is tainted)
        self.assertIn('if (why == "no VRAM for its YaRN RoPE rows") {', self.yarn)
        wait_branch = _body(self.yarn, 'if (why == "no VRAM for its YaRN RoPE rows") {',
                            "SAGUARO_YARN_ELASTIC: slot %d ends")
        self.assertIn("return 2;", wait_branch)
        self.assertIn("elastic_idle(k, true, b)", wait_branch)
        self.assertIn("progress_beat()", wait_branch)
        self.assertIn('slot_end(b, "vram", true)', self.yarn)   # the faults' end, kept
        self.assertIn("SAGUARO_TEST_YARN_REFUSE", self.yarn)

    def test_end_slots_vram_unchanged(self):
        # the documented exception: end_slots_vram - a window that found no VRAM on its stage (the stages before
        # may have run it; not the K/V grow) keeps its end
        self.assertIn('slot_end(b, "vram", false)', self.end_vram)

    def test_slot_end_clears_a_waiting_slots_state(self):
        # a slot's memory wait ends with the slot: a new request in it waits and says so anew
        self.assertIn("grow_waits[(size_t) b].waiting = false;", self.slot_end)

    def test_the_serve_loop_paces_a_wait(self):
        # with a slot waiting for room and nothing in flight, the loop polls at a pace instead of spinning
        self.assertIn("grow_wait_active()", self.gen)
        self.assertIn("if (!pipe_inflight() && grow_wait_active())", self.gen)


class TheDecisionHeader(unittest.TestCase):
    def test_the_header_carries_the_rule(self):
        hdr = HDR.read_text(encoding="utf-8")
        # Ken's binding rule, in the header's own words; the wait is the default for a memory short
        self.assertIn("never refused for memory", hdr)
        self.assertIn("if (vram) return Verdict::Wait;", hdr)
        self.assertIn("return produced > 0 ? Verdict::Wait", hdr)
        self.assertIn("Verdict::EndMemory;", hdr)


if __name__ == "__main__":
    unittest.main()
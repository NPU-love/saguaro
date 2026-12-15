"""tools/card_tests/test_dspark1214_arms.py - the 1214 DSpark card arms (tools/card_tests/dspark1214_arms.py):
the arm args' --parallel / --dspark surgery, the verdict pinned by RECORDED engine logs - the DONE lines (the
rid leading with --parallel, src/ds4/ds4_main.cpp:2566 / :2915), the DP and per-request kept lines that split
DSpark's drafts from the prompt lookup's, the SAGUARO_DS4_DRAFT_VRAM figures, the per-device VRAM panel and the
no-drafter refusal - and the grade's PASS / FAIL cases.  CPU only: no server, no card, no GPU, every temp file
under the worktree's scratch/.

    python3 tools/card_tests/test_dspark1214_arms.py -v
"""
from __future__ import annotations

import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import dspark1214_arms as arms    # noqa: E402

ANS = [("answer one", "stop")]


def single_log(gen=256, dms=4000.0, acc=180, off=640, ds_acc=150, ds_off=600, cap=True, picks=True):
    """One arm's engine log, the single-request path's lines (src/ds4/ds4_main.cpp:2566-2586, :9593, :2584,
    ds4_model.cu:29310): a DONE line, the per-request kept line with the DSpark split, the DRAFT_VRAM figures and
    the VRAM panel."""
    lines = []
    if cap:
        lines.append("saguaro ds4: DSpark block 0: 32 of its 128 experts' slots in VRAM, at most 32 "
                     "(DS4_DRAFT_VRAM), the profile's hottest; the rest on the CPU lane")
    lines.append("saguaro ds4 serve: prompt 120 tokens = 0 reused + 120 read in 800.0 ms (150.0 tok/s), "
                 f"{gen} generated in {dms:.1f} ms (64.00 tok/s); CPU lane 90.0% of the experts")
    if ds_off:
        lines.append(f"saguaro ds4 serve: drafts {acc} of {off} kept (DSpark {ds_acc} of {ds_off}); ...")
    if picks:
        lines.append("saguaro ds4 serve: drafter experts: 300 picks, 120 of them on the CPU lane (this "
                     "request's decode; DS4_DRAFT_VRAM)")
    lines.append("VRAM dev=0 pci=00000000:01:00.0 total=15360 free=2048 weights=9000000000 kv=100000000 kv_ram=0 "
                 "act=1000000 drafter=2500000000 window=0 pool=0 helper=0 tail=0 borrow=0 vision=0 vision_own=0 "
                 "prompt=0 tp=1 tp_n=1 slots=1 ctx=32768 layers=0-39 kv_room=0 kv_ram_room=0 parked=0")
    lines.append(f"DONE {gen} 120 800.0 {dms:.1f} stop {acc} {off} 0 0 0")
    return "\n".join(lines)


def parallel_log(rid=3, gen=256, dms=4000.0, acc=170, off=600, ds_acc=140, ds_off=560):
    """One arm's engine log, the --parallel path's lines (src/ds4/ds4_main.cpp:2911-2917): the DP line with the
    DSpark / lookup split and the rid-leading DONE line."""
    return (f"DP {rid} kept={acc} offered={off} ds_kept={ds_acc} ds_offered={ds_off} lk_kept={acc - ds_acc} "
            f"lk_offered={off - ds_off} rounds=140\n"
            f"DONE {rid} {gen} 120 800.0 {dms:.1f} stop {acc} {off} 0 0 0\n")


class ArmArgs(unittest.TestCase):
    def test_set_arm_args_replaces_then_appends(self):
        self.assertEqual(arms.set_arm_args(["--pack", "p", "--parallel", "4", "--dspark", "none"], 2, "on"),
                         ["--pack", "p", "--parallel", "2", "--dspark", "on"])
        self.assertEqual(arms.set_arm_args(["--pack", "p"], 1, "off"),
                         ["--pack", "p", "--parallel", "1", "--dspark", "off"])
        self.assertEqual(arms.set_arm_args(["--dspark", "on"], 4, "off"),
                         ["--dspark", "off", "--parallel", "4"])


class ParseFacts(unittest.TestCase):
    def test_the_single_path(self):
        f = arms.parse_facts(single_log(), ANS)
        self.assertEqual((f["generated"], f["done_lines"]), (256, 1))
        self.assertEqual((f["ds_accepted"], f["ds_offered"]), (150, 600))     # (the kept line's DSpark split)
        self.assertEqual((f["accepted"], f["offered"]), (180, 640))           # (the DONE totals, lookup included)
        self.assertEqual(f["caps"], [(0, 32, 128, 32)])
        self.assertEqual((f["draft_picks"], f["cpu_lane"]), (300, 120))
        self.assertEqual(f["vram"][0]["drafter"], 2500000000)
        self.assertFalse(f["no_drafter"])
        self.assertTrue(f["answered"])
        self.assertAlmostEqual(arms.tok_s(f), 256 / 4.0, places=3)
        self.assertEqual(arms.acceptance(f), "150/600 (25%)")

    def test_the_parallel_path(self):
        f = arms.parse_facts(parallel_log(), ANS)
        self.assertEqual((f["ds_accepted"], f["ds_offered"]), (140, 560))     # (the DP line's split)
        self.assertEqual((f["generated"], f["done_lines"]), (256, 1))
        self.assertTrue(f["answered"])

    def test_no_split_lines_falls_back_to_the_done_totals(self):
        f = arms.parse_facts("DONE 256 120 800.0 4000.0 stop 180 640 0 0 0", ANS)
        self.assertEqual((f["ds_accepted"], f["ds_offered"]), (180, 640))

    def test_the_refusal_and_an_unnatural_stop(self):
        f = arms.parse_facts(single_log().replace(
            "DONE 256 120 800.0 4000.0 stop 180 640 0 0 0",
            "saguaro ds4: warning: --dspark on, but this pack has no DSpark drafter blocks (mtp.* tensors): "
            "decoding without it\nDONE 256 120 800.0 4000.0 stop 0 0 0 0 0"), ANS)
        self.assertTrue(f["no_drafter"])
        f = arms.parse_facts(single_log().replace(" stop 180", " length 180"), ANS)
        self.assertFalse(f["answered"])                       # (a length stop is not a natural one)
        f = arms.parse_facts(single_log(), [("  ", "stop")])
        self.assertFalse(f["answered"])                       # (an empty answer)
        f = arms.parse_facts(single_log(), ANS + [("answer two", "stop")])
        self.assertFalse(f["answered"])                       # (one DONE for two answers asked: a request died)

    def test_tok_s_without_decode_time(self):
        self.assertIsNone(arms.tok_s({"generated": 0, "decode_ms": 0}))


class Grade(unittest.TestCase):
    def facts(self, par=1, on=True):
        if on:
            return arms.parse_facts(single_log(), ANS)
        return arms.parse_facts(single_log(acc=0, off=0, ds_acc=0, ds_off=0, picks=False),
                                ANS)

    def test_pass_the_pair_answered_and_the_arms_differ_only_by_dspark(self):
        results = {(1, "off"): self.facts(on=False), (1, "on"): self.facts(on=True)}
        ok, line = arms.grade(results, [1], ["off", "on"])
        self.assertTrue(ok, line)
        self.assertIn("150/600 (25%)", line)
        self.assertIn("answers match", line)
        self.assertIn("drafter VRAM 2500 MB", line)
        self.assertIn("120 of 300 drafter picks on the CPU lane", line)

    def test_fail_the_on_arm_never_drafted(self):
        results = {(1, "off"): self.facts(on=False),
                   (1, "on"): arms.parse_facts(single_log(acc=0, off=0, ds_acc=0, ds_off=0, picks=False), ANS)}
        ok, line = arms.grade(results, [1], ["off", "on"])
        self.assertFalse(ok)
        self.assertIn("never proposed", line)

    def test_fail_the_on_arm_refused_the_drafter(self):
        log = single_log().replace(
            "DONE 256 120 800.0 4000.0 stop 180 640 0 0 0",
            "saguaro ds4: warning: --dspark on, but this pack has no DSpark drafter blocks (mtp.* tensors): "
            "decoding without it\nDONE 256 120 800.0 4000.0 stop 0 0 0 0 0")
        results = {(1, "off"): self.facts(on=False), (1, "on"): arms.parse_facts(log, ANS)}
        ok, line = arms.grade(results, [1], ["off", "on"])
        self.assertFalse(ok)
        self.assertIn("refused the drafter", line)

    def test_fail_the_off_arm_drafted_too(self):
        results = {(1, "off"): self.facts(on=True), (1, "on"): self.facts(on=True)}
        ok, line = arms.grade(results, [1], ["off", "on"])
        self.assertFalse(ok)
        self.assertIn("the two arms are the same run", line)

    def test_fail_an_arm_that_did_not_answer(self):
        on = arms.parse_facts(single_log().replace(" stop 180", " length 180"), ANS)
        results = {(1, "off"): self.facts(on=False), (1, "on"): on}
        ok, line = arms.grade(results, [1], ["off", "on"])
        self.assertFalse(ok)
        self.assertIn("did not answer", line)

    def test_answers_differ_are_reported_not_gated(self):
        off_log = single_log(acc=0, off=0, ds_acc=0, ds_off=0, picks=False, cap=False)
        two = off_log + "\n" + off_log                      # (two chats asked, two DONE lines, no drafts)
        on_two = single_log() + "\n" + single_log()
        off = arms.parse_facts(two, [("a", "stop"), ("b", "stop")])
        on = arms.parse_facts(on_two, [("a", "stop"), ("c", "stop")])
        self.assertTrue(off["answered"] and on["answered"])
        ok, line = arms.grade({(1, "off"): off, (1, "on"): on}, [1], ["off", "on"])
        self.assertTrue(ok, line)
        self.assertIn("differ", line)


if __name__ == "__main__":
    unittest.main()
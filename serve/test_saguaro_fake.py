"""serve/test_saguaro_fake.py - the saguaro-fake stand-in (PLAN-p1-gpu-fake item 2; ARCH-saguaro 15's L2 line:
"server suites against saguaro-fake (no mocks of the engine protocol)"): the real driver (serve/qfn_engine.py's
StrataEngine) against models/fake/saguaro_fake.py - no GPU, no engine build, no inline fake in the test.

What the stand-in owes the server, and what these pin:
  * it starts and says what it is (the INFO facts, READY with its capability words), so a config that names it
    loads like any engine;
  * a request is answered with the fake model's tokens (models/fake: logits = hash(tokens)) - the same tokens the
    model declares, so a test can pin them without a card;
  * an admission the card cannot hold fails the request honestly (BADM 0 solo -> EngineOutOfVram, the
    batch-admit-fallback property: nothing runs to give its memory back, so the request is not answered silently);
  * a card too small for the prompt's K/V refuses it the same way (the capacity rule itself, not just the knob);
  * a long prompt read gives way to a waiting shorter request (BYIELD -> YIELDED), and the read goes on from where
    it stopped - the give-way's shape on the fakes (the plan's item 1: what serve/ and the QFN admission/give-way
    path need).

    python -m unittest serve.test_saguaro_fake -v
"""
import os
import sys
import tempfile
import threading
import time
import unittest
from pathlib import Path
from unittest import mock

ROOT = Path(__file__).resolve().parents[1]
if str(ROOT) not in sys.path:
    sys.path[:0] = [str(ROOT)]

from serve import qfn_engine as QE
from serve.qfn_engine import EngineOutOfVram
import models.fake as MF

SCRIPT = ROOT / "models" / "fake" / "saguaro_fake.py"
KNOBS = ("SAGUARO_FAKE_VRAM_MIB", "SAGUARO_FAKE_ADMIT_FAIL", "SAGUARO_FAKE_ADMIT_WHY",
         "SAGUARO_FAKE_CHUNK", "SAGUARO_FAKE_CHUNK_MS")


class SaguaroFakeTest(unittest.TestCase):
    """The driver against the stand-in: each test starts its own engine (the knobs go in BEFORE the start - the
    stand-in is a child and reads them from the environment at its start)."""

    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        self.log = Path(self.tmp.name) / "requests.log"
        for key in KNOBS:                       # every knob restored to what it was, whatever a test sets
            old = os.environ.get(key)

            def restore(key=key, old=old):
                if old is None:
                    os.environ.pop(key, None)
                else:
                    os.environ[key] = old

            self.addCleanup(restore)
        self.eng = None
        self.addCleanup(self._unload)

    def _unload(self):
        if self.eng is not None:
            self.eng.unload()

    def start(self, **knobs):
        """Start the stand-in under the real driver (the Popen mock swaps the executable for the script)."""
        for k, v in knobs.items():
            os.environ["SAGUARO_FAKE_" + k] = str(v)
        real = QE.subprocess.Popen
        with mock.patch.object(QE.subprocess, "Popen",
                               lambda cmd, **kw: real([sys.executable, str(SCRIPT), *cmd[1:]], **kw)):
            self.eng = QE.StrataEngine("saguaro-fake", ["--batch", "2", "--log", str(self.log)])

    def ask(self, ids, max_new=8):
        """One request through the real driver; returns its tokens."""
        return [t for t in self.eng.generate_batched(list(ids), max_new, {}, threading.Event()) if t is not None]

    def wait_for_log(self, text, timeout=15):
        deadline = time.monotonic() + timeout
        while time.monotonic() < deadline:
            if self.log.exists() and text in self.log.read_text(encoding="utf-8"):
                return True
            time.sleep(0.02)
        return False

    def test_it_starts_and_says_what_it_is(self):
        self.start()
        self.assertTrue(self.eng.alive(), "the stand-in started")
        self.assertEqual(self.eng.info.get("batch_slots"), 2)
        self.assertEqual(self.eng.info.get("context"), 262144)
        self.assertEqual(self.eng.info.get("kv_bytes_token"), MF.SPEC.kv_bytes_token)
        self.assertEqual(self.eng.info.get("engine"), "saguaro-fake")
        self.assertEqual(self.eng.max_context, 262144)
        self.assertIn("stop", self.eng.ready_words)
        self.assertTrue(self.eng.can_stop)

    def test_a_request_is_answered_with_the_fake_model_s_tokens(self):
        self.start()
        ids = [1000 + i % 90 for i in range(64)]
        tokens = self.ask(ids, 8)
        self.assertEqual(tokens, MF.answer_tokens(ids, 8), "the model's own tokens, hash and all")
        self.assertEqual(self.eng.last.get("generated"), 8)
        self.assertEqual(self.eng.last.get("prompt_tokens"), 64)
        self.assertEqual(self.eng.last.get("finish"), "length")

    def test_an_admission_the_card_cannot_hold_fails_honestly(self):
        self.start(ADMIT_FAIL=1)
        with self.assertRaises(EngineOutOfVram):
            self.ask([7, 8, 9], 4)
        self.assertTrue(self.wait_for_log("refused=solo"), "the refusal is in the engine's log")
        # the engine goes on: the next request is answered (the knob refused ONE admission)
        self.assertEqual(self.ask([1, 2, 3], 2), MF.answer_tokens([1, 2, 3], 2))

    def test_a_card_too_small_for_the_prompt_refuses_it(self):
        # 1 MiB of card: a 128-token prompt's K/V (128 x 15360 B) does not fit - the capacity rule itself refuses
        self.start(VRAM_MIB=1)
        ids = list(range(128))
        self.assertGreater(MF.SPEC.prompt_bytes(len(ids)), 1 << 20)
        with self.assertRaises(EngineOutOfVram):
            self.ask(ids, 4)
        self.assertTrue(self.wait_for_log("refused=solo"), "the refusal is in the engine's log")

    def test_a_long_read_gives_way_to_a_shorter_one(self):
        self.start(CHUNK=64, CHUNK_MS=10)
        long_ids = [1000 + i % 90 for i in range(4000)]     # 63 chunks at 10 ms: about 0.6 s of reading
        short_ids = [2000 + i % 90 for i in range(200)]
        done = {}

        def ask(name, ids):
            out = self.ask(ids, 8)
            done[name] = (time.monotonic(), out)

        a = threading.Thread(target=ask, args=("long", long_ids))
        a.start()
        self.assertTrue(self.wait_for_log("BGEN 0 4000"), "the long read started")
        time.sleep(0.15)                                    # the long read is under way
        b = threading.Thread(target=ask, args=("short", short_ids))
        b.start()
        a.join(60)
        b.join(60)
        self.assertEqual(done["long"][1], MF.answer_tokens(long_ids, 8))
        self.assertEqual(done["short"][1], MF.answer_tokens(short_ids, 8))
        self.assertLess(done["short"][0], done["long"][0], "the short one was answered during the long read")
        log = self.log.read_text(encoding="utf-8").splitlines()
        y = [ln for ln in log if ln.startswith("YIELDED")]
        self.assertEqual(len(y), 1, log)
        slot, at = int(y[0].split()[1]), int(y[0].split()[2])
        resend = [ln for ln in log if ln.startswith(f"BGEN {slot} 4000")]
        self.assertTrue(resend, log)
        self.assertEqual(int(resend[-1].split("reused=")[1]), at,
                         "it went on where it gave way, nothing re-read")


if __name__ == "__main__":
    unittest.main()
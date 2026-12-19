"""tools/test_check_non_linux.py - two release gates started at once from one tree must not share the stubs
check's work folder: 12-18 (mangonel + paul, beta.5) they both wrote scratch/check-non-linux/*.o in the tree and
overwrote each other's objects - one gate refused to deploy on an "nm failed" its own parallel run had caused.
Every run now takes a fresh tempfile.mkdtemp folder under the tree's scratch/ (tools/check_non_linux.py's main),
so this runs two mains at once against a mini repo with the compile replaced by a recorder: the two runs' work
folders differ, each run's folder exists while it checks and holds its own stub-header copy, and neither is left
behind.  No compiler, no GPU, no engine - nothing is built, nothing is run.

    python -m unittest tools.test_check_non_linux
"""
import contextlib
import io
import shutil
import sys
import tempfile
import threading
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import check_non_linux as C  # noqa: E402

REPO = Path(__file__).resolve().parents[1]


def fixture(root: Path):
    """a mini repo: one platform/ source in the metal build's host set and the metal_compat stub folder it
    copies from - enough for main() to reach check_one, which the test replaces."""
    (root / "engines/qfn/metal/include/metal_compat").mkdir(parents=True)
    (root / "engines/qfn/src/platform").mkdir(parents=True)
    (root / "engines/qfn/metal/CMakeLists.txt").write_text(
        "set(SAGUARO_METAL_HOST_SOURCES\n"
        "    ${S}/platform/dummy.cpp   # (the only source this fixture checks)\n"
        ")\n")
    (root / "engines/qfn/src/platform/dummy.cpp").write_text("// the non-Linux world's stub\n")
    (root / "engines/qfn/metal/include/metal_compat/dummy.h").write_text("#pragma once\n")


class TwoRunsAtOnce(unittest.TestCase):
    def setUp(self):
        (REPO / "scratch").mkdir(exist_ok=True)
        self.tmp = Path(tempfile.mkdtemp(prefix="cnl-fixture-", dir=REPO / "scratch"))
        self.addCleanup(shutil.rmtree, self.tmp, ignore_errors=True)
        fixture(self.tmp)
        self.calls = []                     # (out_dir, stubs, existed_while_checking) each run's check_one saw
        self.errors = []
        self.barrier = threading.Barrier(2, timeout=60)
        self._patch(C, "compiler", lambda: "c++")     # (a compiler on the box or the run SKIPs, never reaching
                                                       #  check_one - and no compiler is run: the recorder is)
        self._patch(C, "check_one", self.record)

    def _patch(self, module, name, value):
        real = getattr(module, name)
        setattr(module, name, value)
        self.addCleanup(setattr, module, name, real)

    def record(self, args):
        """the recorder in place of the compile: it notes the run's work folder and its stub copy while the run
        holds them, waits for the other run to be here too (the two mains overlap for real), then passes."""
        out_dir, stubs = Path(args[1]), Path(args[2]["stubs"])
        self.calls.append((out_dir, stubs, out_dir.is_dir()))
        try:
            self.barrier.wait()
        except threading.BrokenBarrierError as e:
            self.errors.append(str(e))
        return args[0], "ok", ""

    def run_main(self):
        with contextlib.redirect_stdout(io.StringIO()):
            C.main([str(self.tmp)])

    def test_two_runs_at_once_use_different_folders(self):
        threads = [threading.Thread(target=self.run_main) for _ in range(2)]
        for t in threads:
            t.start()
        for t in threads:
            t.join(timeout=120)
        self.assertEqual(self.errors, [], "the two runs did not overlap (the barrier broke)")
        self.assertEqual(len(self.calls), 2, "each run must reach check_one once (one source in the fixture)")
        first, second = (call[0] for call in self.calls)
        self.assertNotEqual(first, second, "two runs at once shared one work folder")
        for out_dir, stubs, existed in self.calls:
            self.assertTrue(existed, f"the run's work folder {out_dir} was not there while it checked")
            self.assertTrue(stubs.is_relative_to(out_dir),
                            f"the stub copy {stubs} is not inside the run's own folder {out_dir}")
            self.assertFalse(out_dir.exists(), f"the run's work folder {out_dir} was left behind")
        leftovers = [p for p in (self.tmp / "scratch").glob("check-non-linux-*")]
        self.assertEqual(leftovers, [], f"work folders left in the tree's scratch/: {leftovers}")


if __name__ == "__main__":
    unittest.main()
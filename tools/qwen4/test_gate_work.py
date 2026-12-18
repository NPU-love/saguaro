"""tools/qwen4/test_gate_work.py - the gate steps' work folders are on disk, not /tmp, and lose their sessions/ on
every exit path (12-18: 61 GB of long-ctx sessions left in tmpfs /tmp got the production engine OOM-killed).

A fake "server" (the --python the checker spawns serve/server.py with) writes a saved conversation into the
config's --session-dir and then fails the load, or hangs until the checker is sent SIGTERM.  CPU only.
"""
from __future__ import annotations

import json
import os
import pathlib
import signal
import subprocess
import sys
import tempfile
import time
import unittest

HERE = pathlib.Path(__file__).resolve().parent
ROOT = HERE.parents[1]
sys.path.insert(0, str(HERE))
import gate_work as GW  # noqa: E402

FAKE_SERVER = r'''import json, sys, time, pathlib
args = sys.argv[1:]
cfg = json.loads(pathlib.Path(args[args.index("--config") + 1]).read_text())
a = cfg["args"]
d = pathlib.Path(a[a.index("--session-dir") + 1])
d.mkdir(parents=True, exist_ok=True)
(d / "conv-1.bin").write_bytes(b"x" * 4096)          # (a saved conversation: what piled up in /tmp)
print(f"SESSIONS {d}", flush=True)
if "{mode}" == "hang":
    time.sleep(600)
sys.exit(1)                                          # (the load fails: the server exits before /health answers)
'''


def config(d: pathlib.Path) -> pathlib.Path:
    p = d / "saguaro-qfn.json"
    p.write_text(json.dumps({"exe": "build/qfn/saguaro-qfn", "port": 8080, "installer": {"family": "qwen"},
                             "args": ["--max-context", "262144", "--session-dir", "/opt/llm/saguaro/sessions"]}))
    return p


@unittest.skipIf(os.name == "nt", "the fake server is a POSIX script")
class TheLongCtxWorkFolder(unittest.TestCase):
    def setUp(self):
        base = ROOT / "scratch" if (ROOT / "scratch").is_dir() else None
        self.d = pathlib.Path(tempfile.mkdtemp(prefix="gate-work-test-", dir=base))
        self.root = self.d / "install"                   # (the install being gated: --root)
        (self.root / "serve").mkdir(parents=True)
        (self.root / "serve" / "server.py").write_text("")

    def tearDown(self):
        import shutil
        shutil.rmtree(self.d, ignore_errors=True)

    def fake_python(self, mode: str) -> pathlib.Path:
        py = self.d / f"fake-python-{mode}"
        script = self.d / f"fake-server-{mode}.py"
        script.write_text(FAKE_SERVER.replace("{mode}", mode))
        py.write_text(f"#!/bin/sh\nexec {sys.executable} {script} \"$@\"\n")
        os.chmod(py, 0o755)
        return py

    def cmd(self, mode: str) -> list:
        return [sys.executable, str(HERE / "long_ctx_check.py"), "--config", str(config(self.d)), "--root",
                str(self.root), "--python", str(self.fake_python(mode)), "--port", "18999", "--load-timeout", "60"]

    def work_of(self) -> pathlib.Path:
        works = list((self.root / "var" / "gate-work").glob("longctx-*"))
        self.assertEqual(len(works), 1, works)
        return works[0]

    def test_a_failed_run_works_on_disk_and_removes_its_sessions(self):
        r = subprocess.run(self.cmd("fail"), capture_output=True, text=True, cwd=str(ROOT), timeout=120)
        self.assertNotEqual(r.returncode, 0, r.stdout[-800:])
        work = self.work_of()
        self.assertFalse(str(work.resolve()).startswith("/tmp/"), work)          # (on disk, under the install)
        self.assertTrue((work / "server.out").read_text().startswith("SESSIONS " + str(work / "sessions")))
        self.assertFalse((work / "sessions").exists(), "the saved conversations must not outlive the run")
        self.assertTrue((work / "server.out").is_file())                         # (the small logs stay)

    def test_sigterm_mid_run_removes_the_sessions_too(self):
        p = subprocess.Popen(self.cmd("hang"), stdout=subprocess.PIPE, stderr=subprocess.STDOUT, cwd=str(ROOT),
                             start_new_session=True)
        try:
            t0 = time.time()
            work = None
            while time.time() - t0 < 60:
                works = list((self.root / "var" / "gate-work").glob("longctx-*"))
                if works and (works[0] / "sessions" / "conv-1.bin").is_file():
                    work = works[0]
                    break
                time.sleep(0.2)
            self.assertIsNotNone(work, "the fake server never wrote its session")
            p.send_signal(signal.SIGTERM)                # (the gate's own kill, or a Ctrl-C's cousin)
            p.wait(timeout=60)
        finally:
            if p.poll() is None:
                os.killpg(p.pid, signal.SIGKILL)
            subprocess.run(["pkill", "-9", "-g", str(p.pid)], capture_output=True)   # (the fake server's group)
        self.assertFalse((work / "sessions").exists())


class TheHelper(unittest.TestCase):
    def test_default_work_is_under_the_root_and_run_main_cleans_on_an_exception(self):
        base = ROOT / "scratch" if (ROOT / "scratch").is_dir() else None
        with tempfile.TemporaryDirectory(dir=base) as d:
            GW._WORK.clear()
            work = GW.default_work(pathlib.Path(d), "x-")
            self.assertEqual(work.parent, pathlib.Path(d) / "var" / "gate-work")
            (work / "sessions").mkdir()
            (work / "server.log").write_text("log")

            def boom():
                raise RuntimeError("the step failed")
            with self.assertRaises(RuntimeError):
                GW.run_main(boom)
            self.assertFalse((work / "sessions").exists())
            self.assertTrue((work / "server.log").is_file())
            GW._WORK.clear()


if __name__ == "__main__":
    unittest.main()

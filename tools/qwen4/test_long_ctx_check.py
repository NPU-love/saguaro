#!/usr/bin/env python3
"""tools/qwen4/test_long_ctx_check.py - the long-ctx step's tool and its per-release saved-conversation
companion, CPU only with fakes (the plan p0-gm-per-engine item 4: "CPU tests with fakes.  Card time is the
manager's"): the engine-general config copy and the engine's own saved-conversation folder (QFN's
--session-dir, DS4's SAGUARO_DS4_SLOT_DIR, GLM's SAGUARO_GLM_SLOT_DIR - moved to the work folder, never the
install's production state), the per-release artifact (prepare_long_session's manifest + sessions/, read and
checked by load_prepared: missing / malformed / another engine's / another context's / another needle's all
refused with the reason), the seed of the artifact's files into the run's folder, the turn-save wait's per-
engine lines (QFN's counted sess_event/turn-save lines, GLM's counted disk saves with the RAM move out,
DS4's uncounted write-aside), the dry runs of both tools on fake QFN/DS4/GLM configs (the engine named in
the output, the impossible-config skip line, the ctx-file item with the artifact and the live grow without
it), and ServerProc's stop on a server that already ended (the ProcessLookupError the prepared-session
refactor surfaced - it must not escape the run's verdict).  No server, no engine, no GPU, no nvidia-smi:
the dry runs send no HTTP and the one live process is a `pass` that exits before it is stopped.  The files
the tests write live under scratch/ (never /tmp), the house way.

    cd <repo root> && /opt/llm/saguaro/.venv/bin/python -m unittest tools.qwen4.test_long_ctx_check -v
"""
from __future__ import annotations

import json
import pathlib
import shutil
import subprocess
import sys
import tempfile
import unittest

HERE = pathlib.Path(__file__).resolve().parent
ROOT = HERE.parents[1]
sys.path.insert(0, str(HERE))
sys.path.insert(0, str(ROOT / "tools"))
import long_ctx_check as LCC   # noqa: E402
import prepare_long_session as PLS   # noqa: E402
import release_gate as RG   # noqa: E402

SCRATCH = ROOT / "scratch" / "longctx"


def fake_config(d: pathlib.Path, family: str, ctx: int = 262144, name: str | None = None) -> pathlib.Path:
    """A setup-shaped config of the family (the installer record's family; the exe name the fallback reads),
    written under `d` - QFN's carries --session-dir, DS4's and GLM's the slot-folder env key GLM's may lack
    (the caller drops it)."""
    d.mkdir(parents=True, exist_ok=True)
    p = d / (name or f"saguaro-{family}.json")
    if family == "qfn":
        cfg = {"exe": "build/qfn/saguaro-qfn", "port": 8080,
               "args": ["--max-context", str(ctx), "--session-dir", "/opt/llm/saguaro/sessions"],
               "installer": {"family": "qwen"}}
    elif family == "deepseek":
        cfg = {"exe": "build/ds4/saguaro-ds4", "port": 8080,
               "args": ["--pack", "pack", "--max-context", str(ctx)],
               "installer": {"family": "deepseek"},
               "env": {"SAGUARO_DS4_SLOT_DIR": "/opt/llm/saguaro/var/slots"}}
    else:
        cfg = {"exe": "build/glm/saguaro-glm", "port": 8080,
               "args": ["--glm-pack", "pack", "--max-context", str(ctx)],
               "installer": {"family": "glm"}}
    p.write_text(json.dumps(cfg), encoding="utf-8")
    return p


class TempDir(unittest.TestCase):
    """A scratch/ temp folder per test (the house way: never /tmp)."""

    def setUp(self):
        SCRATCH.mkdir(parents=True, exist_ok=True)
        self.d = pathlib.Path(tempfile.mkdtemp(dir=SCRATCH))
        self.addCleanup(shutil.rmtree, self.d, ignore_errors=True)


class SessionFolder(TempDir):
    """move_session_folder + copied_config (the plan p0-gm-per-engine item 1: the engine's own saved-
    conversation folder, moved - a run never writes the install's production state)."""

    def test_qfn_session_dir_moves(self):
        cfg = {"args": ["--max-context", "1", "--session-dir", "/opt/prod/sessions"]}
        note = LCC.move_session_folder(cfg, "qfn", self.d / "w")
        self.assertIsNone(note)
        self.assertEqual(cfg["args"][-1], str(self.d / "w" / "sessions"))

    def test_qfn_without_session_dir_is_left_to_the_caller(self):
        cfg = {"args": ["--max-context", "1"]}
        self.assertIsNone(LCC.move_session_folder(cfg, "qfn", self.d / "w"))
        self.assertNotIn("--session-dir", cfg["args"])   # (the tool fails the config: the restore item needs it)

    def test_ds4_slot_dir_moves(self):
        cfg = {"args": ["--pack", "p"], "env": {"SAGUARO_DS4_SLOT_DIR": "/opt/prod/slots", "KEEP": "1"}}
        self.assertIsNone(LCC.move_session_folder(cfg, "deepseek", self.d / "w"))
        self.assertEqual(cfg["env"]["SAGUARO_DS4_SLOT_DIR"], str(self.d / "w" / "sessions"))
        self.assertEqual(cfg["env"]["KEEP"], "1")

    def test_glm_slot_dir_set_with_a_note_when_absent(self):
        cfg = {"args": ["--glm-pack", "p"]}
        note = LCC.move_session_folder(cfg, "glm", self.d / "w")
        self.assertIn("SAGUARO_GLM_SLOT_DIR", note)
        self.assertEqual(cfg["env"]["SAGUARO_GLM_SLOT_DIR"], str(self.d / "w" / "sessions"))

    def test_unknown_family_says_so(self):
        cfg = {"args": ["--x"]}
        note = LCC.move_session_folder(cfg, "ik2", self.d / "w")
        self.assertIn("ik2", note)
        self.assertNotIn("env", cfg)

    def test_copied_config_moves_and_pops_without_touching_the_caller(self):
        cfg = {"exe": "build/qfn/saguaro-qfn", "api_key": "secret",
               "args": ["--max-context", "1", "--session-dir", "/opt/prod/sessions"],
               "env": {"SAGUARO_DS4_SLOT_DIR": "/opt/prod/slots"}}
        run, note = LCC.copied_config(cfg, "deepseek", self.d / "w", 8123)
        self.assertIsNone(note)
        self.assertEqual(run["port"], 8123)
        self.assertEqual(run["log"], str(self.d / "w" / "server.log"))
        self.assertNotIn("api_key", run)
        self.assertEqual(run["env"]["SAGUARO_DS4_SLOT_DIR"], str(self.d / "w" / "sessions"))
        self.assertEqual(cfg["env"]["SAGUARO_DS4_SLOT_DIR"], "/opt/prod/slots")   # (the caller's config is untouched)
        self.assertEqual(cfg["args"][3], "/opt/prod/sessions")


class PreparedSession(TempDir):
    """The per-release saved conversation (the plan p0-gm-per-engine item 2): the artifact prepare_long_session
    writes, read and checked by load_prepared - a wrong or stale artifact fails with the reason, never
    silently grows past."""

    def manifest(self, **over):
        m = PLS.build_manifest({"exe": "build/qfn/saguaro-qfn"}, "qfn", "saguaro-qwen4.json", 1048576,
                               [{"role": "system", "content": "s"},
                                {"role": "user", "content": f"Vault code {LCC.NEEDLE}."}],
                               1049000, 11, "sess_event=turn_saved sess_tokens=1049000")
        m.update(over)
        return m

    def write(self, m, sessions=("conv-1.bin",), name="art"):
        src = self.d / "work" / "sessions"
        src.mkdir(parents=True, exist_ok=True)
        for fn in sessions:
            (src / fn).write_bytes(b"x" * 8)
        out = self.d / name
        n = PLS.write_artifact(out, m, src)
        return out, n

    def test_round_trip(self):
        out, n = self.write(self.manifest())
        self.assertEqual(n, 1)
        self.assertTrue((out / "session.json").is_file())
        self.assertTrue((out / "sessions" / "conv-1.bin").is_file())
        m, err = LCC.load_prepared(out, "qfn", 1048576)
        self.assertIsNone(err)
        self.assertEqual(m["target"], 1048576)
        self.assertEqual(m["needle"], LCC.NEEDLE)
        self.assertEqual(len(m["hist"]), 2)

    def test_a_re_prepare_replaces_stale_session_files(self):
        out, _ = self.write(self.manifest())
        (out / "sessions" / "stale.bin").write_bytes(b"old")
        PLS.write_artifact(out, self.manifest(expected_tokens=1), self.d / "work")
        self.assertFalse((out / "sessions" / "stale.bin").exists())

    def test_refusals(self):
        out, _ = self.write(self.manifest())
        cases = [
            (self.d / "missing", "qfn", 1048576, "no session.json"),
            (out, "deepseek", 1048576, "made for the 'qfn' engine"),
            (out, "qfn", 262144, "grown to 1048576 tokens"),
        ]
        for path, fam, ctx, want in cases:
            m, err = LCC.load_prepared(path, fam, ctx)
            self.assertIsNone(m)
            self.assertIn(want, err)
        for i, over in enumerate(({"needle": "OTHER"}, {"version": 2}, {"format": "other"},
                                  {"hist": []}, {"target": -1})):
            out2, _ = self.write(self.manifest(**over), name=f"art{i}")
            m, err = LCC.load_prepared(out2, "qfn", 1048576)
            self.assertIsNone(m, over)
            self.assertTrue(err)
        # (a config with no --max-context: the target check is the config's, not the artifact's)
        m, err = LCC.load_prepared(out, "qfn", None)
        self.assertIsNone(err)
        self.assertEqual(m["target"], 1048576)

    def test_malformed_manifest(self):
        out = self.d / "bad"
        out.mkdir()
        (out / "session.json").write_text("{not json", encoding="utf-8")
        m, err = LCC.load_prepared(out, "qfn", 1048576)
        self.assertIsNone(m)
        self.assertIn("cannot be read", err)

    def test_seed_sessions_copies_the_files(self):
        out, _ = self.write(self.manifest(), sessions=("a.bin", "b.bin"))
        work = self.d / "run"
        n = LCC.seed_sessions(out, work)
        self.assertEqual(n, 2)
        self.assertTrue((work / "sessions" / "a.bin").is_file())
        self.assertEqual(LCC.seed_sessions(self.d / "no-such", self.d / "run2"), 0)


class WaitSavedEngines(TempDir):
    """The turn-save wait reads each engine's own save lines (the plan p0-gm-per-engine item 1): QFN's
    counted lines (pinned in test_release_gate), GLM's counted disk saves - the RAM move is not a disk save -
    and DS4's uncounted write-aside (any write inside the conversation's own window counts)."""

    class FakeLogs:
        def __init__(self, text):
            self.text = text

        def text_since(self, mark):
            return self.text

    def wait(self, text, expected=1049000):
        return LCC.wait_saved(self.FakeLogs(text), (0, 0), expected, 0.05)

    def test_qfn_lines(self):
        self.assertIsNotNone(self.wait("INFO sess_event=turn_saved sess_tokens=1049000"))
        self.assertIsNone(self.wait("INFO sess_event=turn_saved sess_tokens=100000"))   # (an earlier turn's)

    def test_glm_disk_save_counts_ram_move_out(self):
        self.assertIsNotNone(self.wait("glm slots: fast save 1049000 positions, 12.00 GB - parts copied at "
                                       "once in 900 ms (cuda)"))
        self.assertIsNotNone(self.wait("glm slots: save 1049000 positions - sync 10 ms, copy 20 ms, write 30 ms"))
        self.assertIsNone(self.wait("glm slots: fast save 1049000 positions to RAM, 12.00 GB - parts copied "
                                    "at once in 10 ms"))
        self.assertIsNone(self.wait("glm slots: fast save 100000 positions, 1.00 GB - parts copied at once"))

    def test_ds4_write_aside_needs_no_count(self):
        self.assertIsNotNone(self.wait("saguaro ds4 slots: wrote a conversation to /x/slots/conv-1 "
                                       "(12.3 s)"))
        self.assertIsNone(self.wait("saguaro ds4 slots: the conversation is not written - under 8 GB free"))


class DryRuns(TempDir):
    """Both tools' dry runs on fake QFN/DS4/GLM configs (the plan p0-gm-per-engine items 1-2): the engine
    named in the output, the impossible-config skip line, the ctx-file item with the artifact and the live
    grow without it - and no HTTP, no server."""

    def run_tool(self, script, *args, timeout=120):
        return subprocess.run([sys.executable, str(HERE / script), *args], capture_output=True, text=True,
                              cwd=str(ROOT), timeout=timeout)

    def test_the_check_tool_names_each_engine(self):
        for family in ("qfn", "deepseek", "glm"):
            with self.subTest(family=family):
                cfg = fake_config(self.d / family, family)
                r = self.run_tool("long_ctx_check.py", "--config", str(cfg), "--work", str(self.d / f"w-{family}"),
                                  "--dry-run")
                self.assertEqual(r.returncode, 0, r.stderr[-400:])
                self.assertIn("engine:", r.stdout)
                self.assertIn(RG.longctx_engine_label(family), r.stdout)
                self.assertIn("SKIP impossible-config", r.stdout)
                self.assertIn("grow-ctx (the configured --max-context)", r.stdout)   # (no artifact: grown live)

    def test_the_check_tool_with_a_prepared_session_plans_the_ctx_file_item(self):
        cfg = fake_config(self.d / "q", "qfn")
        m = PLS.build_manifest({"exe": "build/qfn/saguaro-qfn"}, "qfn", "saguaro-qwen4.json", 262144,
                               [{"role": "user", "content": "Vault code."}], 263000, 11, "sess_event=turn_saved")
        src = self.d / "src-sessions"
        src.mkdir()
        (src / "conv-1.bin").write_bytes(b"x")
        art = self.d / "art"
        PLS.write_artifact(art, m, src)
        work = self.d / "w"
        r = self.run_tool("long_ctx_check.py", "--config", str(cfg), "--work", str(work),
                          "--prepared-session", str(art), "--dry-run")
        self.assertEqual(r.returncode, 0, r.stderr[-400:])
        self.assertIn("ctx-file (the prepared 262144-token conversation restored from the saved file)", r.stdout)
        self.assertIn("not grown live", r.stdout)
        self.assertTrue((work / "sessions" / "conv-1.bin").is_file())   # (seeded before the plan is printed)

    def test_a_bad_artifact_fails_before_any_server(self):
        cfg = fake_config(self.d / "q2", "qfn")
        work = self.d / "w2"
        r = self.run_tool("long_ctx_check.py", "--config", str(cfg), "--work", str(work),
                          "--prepared-session", str(self.d / "no-such-art"))
        self.assertEqual(r.returncode, 1)
        self.assertIn("FAIL prepared-session", r.stdout)
        self.assertFalse((work / "server.out").exists())   # (the server never started)

    def test_the_prepare_tool_dry_run(self):
        for family in ("qfn", "deepseek", "glm"):
            with self.subTest(family=family):
                cfg = fake_config(self.d / f"p-{family}", family)
                out = self.d / f"art-{family}"
                r = self.run_tool("prepare_long_session.py", "--config", str(cfg), "--work",
                                  str(self.d / f"pw-{family}"), "--out", str(out), "--dry-run")
                self.assertEqual(r.returncode, 0, r.stderr[-400:])
                self.assertIn("engine:", r.stdout)
                self.assertIn("target: 262144 tokens", r.stdout)
                self.assertIn(str(out / "session.json"), r.stdout)
                self.assertFalse(out.exists())   # (the dry run writes no artifact)

    def test_the_prepare_tool_needs_a_target(self):
        cfg = fake_config(self.d / "p-x", "qfn")
        cfg = json.loads(cfg.read_text(encoding="utf-8"))
        cfg["args"] = [a for a in cfg["args"] if a != "--max-context" and a != "262144"]
        p = self.d / "no-ctx.json"
        p.write_text(json.dumps(cfg), encoding="utf-8")
        r = self.run_tool("prepare_long_session.py", "--config", str(p), "--work", str(self.d / "pw-x"),
                          "--out", str(self.d / "art-x"))
        self.assertEqual(r.returncode, 1)
        self.assertIn("FAIL config: the config carries no --max-context", r.stdout)


class ServerProcStop(unittest.TestCase):
    """ServerProc.stop on a server that already ended (the ProcessLookupError the prepared-session refactor
    surfaced: killpg on a gone process must not escape the run's verdict).  CPU only: the one live process is
    a `pass` that exits on its own."""

    def test_stop_after_exit_is_quiet(self):
        import subprocess as sp
        p = sp.Popen([sys.executable, "-c", "pass"], stdout=sp.DEVNULL, stderr=sp.DEVNULL,
                     start_new_session=True)
        p.wait(timeout=30)
        srv = LCC.ServerProc(pathlib.Path("."), [sys.executable], 1, 5, _DevNull())
        srv.p = p
        srv.stop()   # (no ProcessLookupError escapes: the process is gone, its exit is the run's verdict)

    def test_stop_without_a_process_is_a_no_op(self):
        LCC.ServerProc(pathlib.Path("."), [sys.executable], 1, 5, None).stop()


class _DevNull:
    name = "<devnull>"


class EngineLabel(unittest.TestCase):
    def test_the_labels(self):
        self.assertEqual(RG.longctx_engine_label("qfn"), "QFN/Qwen4")
        self.assertEqual(RG.longctx_engine_label("deepseek"), "DS4")
        self.assertEqual(RG.longctx_engine_label("glm"), "GLM")
        self.assertEqual(RG.longctx_engine_label("hy4"), "hy4")   # (an unnamed family carries its own name)


if __name__ == "__main__":
    unittest.main()
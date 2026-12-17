"""tools/test_calibrate_driver.py - the one calibrate driver (P6 item 4) without a GPU, no engine, no card:
the machine tuning profile layer (CFG-6, ARCH 4.2; D-024, S-16) on recorded results, and - as each family
lands in the driver - the same outputs the old tools made on the same recorded inputs.

    python -m unittest tools.test_calibrate_driver -v
"""
from __future__ import annotations

import sys
import tempfile
import tomllib
import unittest
from pathlib import Path
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
sys.path.insert(0, str(ROOT))
from calibrate_driver import profile as PF  # noqa: E402

DATE = "2026-12-17"
STAMP = "test-stamp-0123"
MAJOR = 580


def device(key="nv:10de:1eb8:sm_75", **kw):
    d = {"key": key, "name": "Tesla T4", "driver_major": MAJOR, "host_cpu": "Test CPU"}
    d.update(kw)
    return d


def made(**kw):
    m = {"tool": "saguaro calibrate test", "date": DATE, "build_stamp": STAMP, "tuning_abi": "abi1"}
    m.update(kw)
    return m


class Numbers(unittest.TestCase):
    def test_number_keeps_a_measurement_own_value(self):
        self.assertEqual(PF.number("500"), 500)
        self.assertEqual(PF.number("0.20"), 0.2)
        self.assertEqual(PF.number(0.55), 0.55)              # (a float is never truncated through int)
        self.assertEqual(PF.number(8), 8)
        self.assertEqual(PF.number("auto"), "auto")
        self.assertIsNone(PF.number(None))
        self.assertIs(PF.number(True), True)

    def test_quant_of(self):
        self.assertEqual(PF.quant_of({"installer": {"quant": "UD-Q4_K_XL"}}), "UD-Q4_K_XL")
        self.assertEqual(PF.quant_of({"installer": {"qwen_quant": "q5_k_m"}}), "q5_k_m")
        self.assertEqual(PF.quant_of({"model_name": "qwen3.8-flash-next-q2_0"}), "qwen3.8-flash-next-q2_0")
        self.assertEqual(PF.quant_of({}), "unknown")

    def test_engine_family(self):
        self.assertEqual(PF.engine_family("strata", {}), "qfn")
        self.assertEqual(PF.engine_family("glm", {}), "glm")
        self.assertEqual(PF.engine_family("ds4-tp", {}), "ds4")
        self.assertEqual(PF.engine_family("mm3-prefill", {}), "mm3")
        # (the drafter A/B families measure a config decision, not a tuning field: no row)
        for fam in ("draft", "ds4", "qfn"):
            self.assertIsNone(PF.engine_family(fam, {}))


class RowsStrata(unittest.TestCase):
    """tools/calibrate.py's recorded output shape (test_calibrate.py's fakes produce exactly this)."""

    RESULT = {"settings": {"--pcie-frac": "0.20", "--spec-min-p": "0.70"},
              "report": {"default": {"pcie_frac": 0.55, "spec_min_p": 0.5, "pool_workers": 6},
                         "pcie_sweep": {"0.2": [55.0]}, "min_p_sweep": {"0.7": [58.0]},
                         "confirm": {"0.55/0.5": [50.0, 51.0], "0.2/0.7": [60.0, 61.0]},
                         "tok_s": 60.5, "seconds": 300}}

    def rows(self, result=None, cfg=None, **kw):
        return PF.rows_for("strata", cfg or {"model_name": "strata-q2_0"}, result or self.RESULT,
                           date=DATE, build_stamp=STAMP, driver_major=MAJOR, **kw)

    def test_the_won_settings_become_the_row(self):
        rows, lines = self.rows()
        self.assertEqual(lines, [])
        self.assertEqual(len(rows), 1)
        row = rows[0]
        self.assertEqual((row["family"], row["quant"]), ("qfn", "strata-q2_0"))
        self.assertEqual(row["values"], {"pcie_frac": 0.2, "spec_min_p": 0.7})
        ev = row["evidence"]
        self.assertEqual(ev["solo"], 60.5)
        self.assertEqual(ev["gain"], round(60.5 / 50.5 - 1.0, 4))     # (the confirm medians: 60.5 over 50.5)
        self.assertEqual((ev["date"], ev["build_stamp"], ev["driver_major"]), (DATE, STAMP, MAJOR))

    def test_a_pipe_only_calibration_carries_the_pipe(self):
        result = {"settings": {"--prefill-pipe": "500"},
                  "report": {"default": {"pcie_frac": 0.55, "spec_min_p": 0.5, "pool_workers": 6},
                             "confirm": {}, "pipe_sweep": {"500": [980.0], "1.0": [680.0]},
                             "pipe_confirm": {"500": [970.0], "1": [680.0]}, "tok_s": 60.0}}
        rows, lines = self.rows(result)
        self.assertEqual(lines, [])
        self.assertEqual(rows[0]["values"], {"prefill_pipe": 500})

    def test_no_settings_no_row(self):
        rows, lines = self.rows({"settings": {}, "report": {"default": {}, "confirm": {}, "tok_s": 50.0}})
        self.assertEqual(rows, [])
        self.assertEqual(lines, [])

    def test_a_lossy_field_is_rejected_with_one_line_the_rest_still_applies(self):
        # (the guardrail: a profile never carries a Turbo feature - D-024, DET-6)
        result = {"settings": {"--pcie-frac": "0.20", "--prefill-pipe": "500", "turbo_drop": "3"},
                  "report": {"default": {}, "confirm": {}, "tok_s": 60.0}}
        with patch.object(PF, "STRATA_FLAGS", dict(PF.STRATA_FLAGS, **{"turbo_drop": "turbo_drop"})):
            rows, lines = self.rows(result)
        self.assertEqual(rows[0]["values"], {"pcie_frac": 0.2, "prefill_pipe": 500})
        self.assertEqual(len(lines), 1)
        self.assertIn("turbo_drop", lines[0])
        self.assertIn("rejected", lines[0])


class RowsGlm(unittest.TestCase):
    def test_the_won_env_settings_become_the_row(self):
        result = {"settings": {"SAGUARO_GLM_PCIE_SHARE": "0.25", "SAGUARO_GLM_CPU_LANE": "20"},
                  "report": {"default": {"pcie_share": 0.0, "cpu_threads": 40},
                             "share_sweep": {"own": [18.0], "0.25": [22.0]},
                             "thread_sweep": {"20": [23.0]}, "confirm": {}, "tok_s": 23.0}}
        rows, lines = PF.rows_for("glm", {"model_name": "glm-5.3-flash"}, result, date=DATE,
                                  build_stamp=STAMP, driver_major=MAJOR)
        self.assertEqual(lines, [])
        self.assertEqual(rows[0]["family"], "glm")
        self.assertEqual(rows[0]["values"], {"pcie_frac": 0.25, "cpu_threads": 20})
        self.assertEqual(rows[0]["evidence"]["solo"], 23.0)
        self.assertEqual(rows[0]["evidence"]["own"], 18.0)
        self.assertEqual(rows[0]["evidence"]["gain"], round(23.0 / 18.0 - 1.0, 4))

    def test_read_chunks(self):
        result = {"settings": {"SAGUARO_GLM_READ_CHUNKS": "4"},
                  "report": {"share_sweep": {"own": [12.6]}, "tok_s": 14.5}}
        rows, _ = PF.rows_for("glm", {}, result, date=DATE, build_stamp=STAMP, driver_major=MAJOR)
        self.assertEqual(rows[0]["values"], {"read_chunks": 4})


class RowsDs4Tp(unittest.TestCase):
    def test_the_won_args_become_the_row_and_the_engines_own_stay_out(self):
        result = {"args": {"--tp": 8, "--cpu-threads": None},
                  "report": {"own": {"--tp": 2, "--cpu-threads": 44}, "tok_s": 151.0, "own_tok_s": 103.0,
                             "prompt_tok_s": 607, "long_prompt_tokens": 16384}}
        rows, lines = PF.rows_for("ds4-tp", {"model_name": "ds4-1214"}, result, date=DATE,
                                  build_stamp=STAMP, driver_major=MAJOR)
        self.assertEqual(lines, [])
        self.assertEqual(rows[0]["family"], "ds4")
        self.assertEqual(rows[0]["values"], {"tp": 8})              # (None: the engine's own - no override)
        ev = rows[0]["evidence"]
        self.assertEqual((ev["decode"], ev["own_decode"], ev["read"]), (151.0, 103.0, 607))
        self.assertEqual(ev["gain"], round(151.0 / 103.0 - 1.0, 4))

    def test_no_win_no_row(self):
        rows, _ = PF.rows_for("ds4-tp", {}, {"args": {"--tp": None, "--cpu-threads": None}, "report": {}},
                              date=DATE, build_stamp=STAMP, driver_major=MAJOR)
        self.assertEqual(rows, [])


class RowsMm3(unittest.TestCase):
    RESULT = {"chunk": 4096, "gemm": "hipblaslt", "tok_s": 300.0, "default_tok_s": 120.0, "tokens": 4096,
              "key": "this-pc", "file": "/m/pack/prefill-tune.txt", "trials": []}

    def rows(self, result=None):
        return PF.rows_for("mm3-prefill", {"model_name": "minimax-m3.1-flash"}, result or self.RESULT,
                           date=DATE, build_stamp=STAMP, driver_major=MAJOR)

    def test_the_chunk_becomes_the_row_and_the_gemm_backend_is_rejected(self):
        # (the guardrail: a GEMM backend can round differently - not a bit-identical choice; it stays in
        # the engine's own prefill-tune.txt.  The rest still applies: ARCH 4.2, D-024)
        rows, lines = self.rows()
        self.assertEqual(rows[0]["family"], "mm3")
        self.assertEqual(rows[0]["values"], {"chunk": 4096})
        self.assertEqual(len(lines), 1)
        self.assertIn("prefill_gemm", lines[0])
        self.assertIn("round differently", lines[0])
        ev = rows[0]["evidence"]
        self.assertEqual((ev["read"], ev["default_read"], ev["tokens"]), (300.0, 120.0, 4096))
        self.assertEqual(ev["gain"], round(300.0 / 120.0 - 1.0, 4))

    def test_no_chunk_no_row_but_the_gemm_note_still(self):
        rows, lines = self.rows({"gemm": "blas", "tok_s": 150.0, "default_tok_s": 150.0})
        self.assertEqual(rows, [])
        self.assertEqual(len(lines), 1)


class RowsDrafterFamilies(unittest.TestCase):
    def test_a_drafter_choice_is_a_config_decision_not_a_tuning_field(self):
        for fam, result in (("draft", {"keep": "dflash2", "gain": 0.25}),
                            ("ds4", {"keep": "dspark", "gain": 0.3}),
                            ("qfn", {"keep": "on", "gain": 0.3})):
            rows, lines = PF.rows_for(fam, {}, result, date=DATE, build_stamp=STAMP, driver_major=MAJOR)
            self.assertEqual(rows, [], fam)
            self.assertEqual(len(lines), 1, fam)
            self.assertIn("no profile row", lines[0])


class Render(unittest.TestCase):
    def test_render_round_trips_through_tomllib(self):
        rows = [{"family": "qfn", "quant": "UD-Q4_K_XL",
                 "values": {"prefill_pipe": 1536, "pcie_frac": 0.2, "cpu_workers": 19},
                 "evidence": {"solo": 78.9, "gain": 0.021, "date": DATE, "build_stamp": STAMP,
                              "driver_major": MAJOR}}]
        text = PF.render(device(), made(), rows)
        data = tomllib.loads(text)
        self.assertEqual(data["schema"], 1)
        self.assertEqual(data["device"], device())
        self.assertEqual(data["made_by"], made())
        self.assertEqual(data["row"][0]["family"], "qfn")
        self.assertEqual(data["row"][0]["values"], rows[0]["values"])
        self.assertEqual(data["row"][0]["evidence"], rows[0]["evidence"])

    def test_render_is_deterministic_and_rows_sorted(self):
        rows = [{"family": "glm", "quant": "b", "values": {"cpu_threads": 8}, "evidence": {}},
                {"family": "qfn", "quant": "a", "values": {"tp": 1}, "evidence": {}}]
        first = PF.render(device(), made(), rows)
        self.assertEqual(first, PF.render(device(), made(), list(reversed(rows))))
        self.assertLess(first.index('family = "glm"'), first.index('family = "qfn"'))

    def test_strings_are_escaped(self):
        text = PF.render(device(key='nv:a"b\\c'), made(build_stamp='say "hi"'), [])
        data = tomllib.loads(text)
        self.assertEqual(data["device"]["key"], 'nv:a"b\\c')
        self.assertEqual(data["made_by"]["build_stamp"], 'say "hi"')


class Write(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        self.dir = Path(self.tmp.name)
        self.lines = []
        self.say = self.lines.append
        # (the tree's own ABI/driver probes out of it: these tests pin the writer and the row guardrails)
        for p in (patch.object(PF, "current_tuning_abi", lambda: "abi1"),
                  patch.object(PF, "driver_major", lambda *a, **k: MAJOR)):
            p.start()
            self.addCleanup(p.stop)

    def write(self, rows, key="nv:10de:1eb8:sm_75", **kw):
        return PF.write_profile(self.dir, device(key), made(**kw), rows, say=self.say)

    ROW_QFN = {"family": "qfn", "quant": "UD-Q4_K_XL", "values": {"pcie_frac": 0.2},
               "evidence": {"solo": 60.5, "date": DATE, "build_stamp": STAMP, "driver_major": MAJOR}}
    ROW_GLM = {"family": "glm", "quant": "Maya-L", "values": {"cpu_threads": 20},
               "evidence": {"solo": 23.0, "date": DATE, "build_stamp": STAMP, "driver_major": MAJOR}}

    def test_write_then_read(self):
        path = self.write([self.ROW_QFN])
        self.assertEqual(path, self.dir / "nv_10de_1eb8_sm_75.toml")     # (the key's colons: out of the name)
        data = tomllib.loads(path.read_text(encoding="utf-8"))
        self.assertEqual(data["row"][0]["values"], {"pcie_frac": 0.2})

    def test_a_second_calibration_replaces_its_own_row_and_keeps_the_others(self):
        self.write([self.ROW_QFN, self.ROW_GLM])
        newer = dict(self.ROW_QFN, values={"pcie_frac": 0.35}, evidence=dict(self.ROW_QFN["evidence"], solo=63.0))
        self.write([newer])
        data = tomllib.loads((self.dir / "nv_10de_1eb8_sm_75.toml").read_text(encoding="utf-8"))
        by_family = {r["family"]: r for r in data["row"]}
        self.assertEqual(by_family["qfn"]["values"], {"pcie_frac": 0.35})
        self.assertEqual(by_family["glm"]["values"], {"cpu_threads": 20})
        self.assertEqual(len(data["row"]), 2)

    def test_an_unreadable_file_is_replaced_with_one_line(self):
        (self.dir / "nv_10de_1eb8_sm_75.toml").write_text("this is not = = toml", encoding="utf-8")
        self.write([self.ROW_QFN])
        self.assertTrue(any("replaced" in x for x in self.lines), self.lines)
        data = tomllib.loads((self.dir / "nv_10de_1eb8_sm_75.toml").read_text(encoding="utf-8"))
        self.assertEqual(data["schema"], 1)

    def test_a_row_the_guardrails_reject_does_not_survive_a_rewrite(self):
        bad = {"family": "qfn", "quant": "x", "values": {"pcie_frac": 0.2, "turbo_drop": 3},
               "evidence": {"date": DATE}}
        (self.dir / "nv_10de_1eb8_sm_75.toml").write_text(PF.render(device(), made(), [bad]), encoding="utf-8")
        self.write([self.ROW_GLM])
        text = (self.dir / "nv_10de_1eb8_sm_75.toml").read_text(encoding="utf-8")
        self.assertNotIn("turbo_drop", text)
        self.assertTrue(any("turbo_drop" in x for x in self.lines), self.lines)


class Validate(unittest.TestCase):
    def data(self, rows=None, **kw):
        d = {"schema": 1, "device": device(), "made_by": made(), "row": rows or []}
        d.update(kw)
        return d

    def test_a_current_profile_is_used(self):
        ok, kept, lines = PF.validate_profile(self.data(), tuning_abi="abi1", driver_major_cur=MAJOR)
        self.assertTrue(ok)
        self.assertEqual(kept, [])
        self.assertEqual(lines, [])

    def test_a_stale_tuning_abi_is_ignored_with_one_line(self):
        # (S-16: the ABI, not the build stamp, decides - a profile from another ABI waits for re-calibration)
        ok, kept, lines = PF.validate_profile(self.data(made_by=made(tuning_abi="abi0")),
                                              tuning_abi="abi1", driver_major_cur=MAJOR)
        self.assertFalse(ok)
        self.assertEqual(kept, [])
        self.assertEqual(len(lines), 1)
        self.assertIn("abi0", lines[0])
        self.assertIn("re-calibrated", lines[0])

    def test_the_build_stamp_does_not_decide(self):
        # (S-16 amended D-024's "another build" clause: the stamp is recorded for bug reports only)
        ok, _, _ = PF.validate_profile(self.data(made_by=made(build_stamp="some-other-build")),
                                       tuning_abi="abi1", driver_major_cur=MAJOR)
        self.assertTrue(ok)

    def test_a_foreign_driver_major_is_ignored_with_one_line(self):
        ok, kept, lines = PF.validate_profile(self.data(device=device(driver_major=570)),
                                              tuning_abi="abi1", driver_major_cur=580)
        self.assertFalse(ok)
        self.assertEqual(kept, [])
        self.assertEqual(len(lines), 1)
        self.assertIn("570", lines[0])

    def test_an_unreadable_driver_here_does_not_block_but_says_so(self):
        with patch.object(PF, "driver_major", lambda *a, **k: None):
            ok, _, lines = PF.validate_profile(self.data(), tuning_abi="abi1", driver_major_cur=None)
        self.assertTrue(ok)
        self.assertEqual(len(lines), 1)
        self.assertIn("not compared", lines[0])

    def test_a_stale_schema_is_ignored(self):
        ok, _, lines = PF.validate_profile(self.data(schema=2), tuning_abi="abi1", driver_major_cur=MAJOR)
        self.assertFalse(ok)
        self.assertEqual(len(lines), 1)

    def test_a_missing_profile_is_ignored(self):
        ok, _, lines = PF.validate_profile(None, path="var/tuning/x.toml")
        self.assertFalse(ok)
        self.assertEqual(len(lines), 1)

    def test_a_row_of_an_unknown_family_is_rejected_and_the_rest_applies(self):
        good = {"family": "qfn", "quant": "q", "values": {"pcie_frac": 0.2}, "evidence": {}}
        bad = {"family": "llama", "quant": "q", "values": {"cpu_threads": 4}, "evidence": {}}
        ok, kept, lines = PF.validate_profile(self.data([bad, good]), tuning_abi="abi1",
                                              driver_major_cur=MAJOR)
        self.assertTrue(ok)
        self.assertEqual(kept, [good])
        self.assertEqual(len(lines), 1)
        self.assertIn("llama", lines[0])

    def test_a_lossy_field_is_rejected_and_the_rest_applies(self):
        # (the required test of r2-Q7 / D-024: "a profile with a lossy field is rejected")
        good = {"family": "qfn", "quant": "q", "values": {"pcie_frac": 0.2}, "evidence": {}}
        lossy = {"family": "qfn", "quant": "q", "values": {"pcie_frac": 0.2, "turbo_drop": 3},
                 "evidence": {}}
        ok, kept, lines = PF.validate_profile(self.data([lossy, good]), tuning_abi="abi1",
                                              driver_major_cur=MAJOR)
        self.assertTrue(ok)
        self.assertEqual(kept, [good])
        self.assertEqual(len(lines), 1)
        self.assertIn("turbo_drop", lines[0])
        self.assertIn("lossy", lines[0])

    def test_a_non_tuning_field_is_rejected(self):
        row = {"family": "mm3", "quant": "q", "values": {"chunk": 4096, "prefill_gemm": 1}, "evidence": {}}
        ok, kept, lines = PF.validate_profile(self.data([row]), tuning_abi="abi1", driver_major_cur=MAJOR)
        self.assertTrue(ok)
        self.assertEqual(kept, [])
        self.assertEqual(len(lines), 1)
        self.assertIn("prefill_gemm", lines[0])

    def test_a_row_without_a_device_key_is_ignored(self):
        ok, _, lines = PF.validate_profile(self.data(device={"key": "", "name": "x"}),
                                           tuning_abi="abi1", driver_major_cur=MAJOR)
        self.assertFalse(ok)
        self.assertEqual(len(lines), 1)


class Abi(unittest.TestCase):
    def test_this_tree_mints_pending_until_the_registry_lands(self):
        # (tools/gen_tuning_table.py deliberately mints nothing today - "hashing nothing would mint a
        # constant that looks real"; the seam reads the generated header when it does)
        self.assertEqual(PF.current_tuning_abi(), "pending")
        header = "constexpr const char* kTuningAbi[] = \"a3f9c1\";\n"
        with patch.object(PF, "TUNING_HEADER") as h:
            h.read_text.return_value = header
            self.assertEqual(PF.current_tuning_abi(), "a3f9c1")
        with patch.object(PF, "TUNING_HEADER") as h:
            h.read_text.side_effect = OSError
            self.assertEqual(PF.current_tuning_abi(), "pending")

    def test_made_by_carries_the_trees_abi(self):
        with patch.object(PF, "current_tuning_abi", lambda: "abiX"):
            self.assertEqual(PF.made_by(tool_version="1.3.10", date=DATE, build_stamp=STAMP)["tuning_abi"], "abiX")
            self.assertEqual(PF.made_by(tool_version="1.3.10", date=DATE)["tool"], "saguaro calibrate 1.3.10")


class Probes(unittest.TestCase):
    def test_driver_major_from_procfs_text(self):
        text = "NVRM version: NVIDIA UNIX x86_64 Kernel Module  580.65.06\n"
        self.assertEqual(PF.driver_major(text=text), 580)
        self.assertIsNone(PF.driver_major(text="nothing here"))
        self.assertIsNone(PF.driver_major(path="/nonexistent/probe/path"))

    def test_host_cpu(self):
        with tempfile.TemporaryDirectory() as d:
            p = Path(d) / "cpuinfo"
            p.write_text("processor\t: 0\nmodel name\t: AMD EPYC 7R13 48-Core Processor\ncore id\t: 0\n")
            self.assertEqual(PF.host_cpu(str(p)), "AMD EPYC 7R13 48-Core Processor")
            self.assertEqual(PF.host_cpu(str(Path(d) / "none")), "unknown" if not PF.platform.processor()
                             else PF.platform.processor())

    def test_drm_nvidia_cards(self):
        with tempfile.TemporaryDirectory() as d:
            base = Path(d)
            for card, vendor, dev in (("card0", "0x10de", "0x1eb8"), ("card1", "0x1002", "0x73bf"),
                                      ("card2", "0x10de", "0x2236"), ("notacard", "0x10de", "0x1eb8")):
                (base / card / "device").mkdir(parents=True)
                (base / card / "device" / "vendor").write_text(vendor)
                (base / card / "device" / "device").write_text(dev)
            self.assertEqual(PF.drm_nvidia_cards(str(base)), [("0x10de", "0x1eb8"), ("0x10de", "0x2236")])
            self.assertEqual(PF.drm_nvidia_cards(str(base / "none")), [])

    def test_device_block_explicit_wins(self):
        said = []
        b = PF.device_block({"model_name": "m", "device": {"key": "cfg-key"}}, key="given", name="N",
                            driver_major_=570, host_cpu_="C", probe=False, say=said.append)
        self.assertEqual(b, {"key": "given", "name": "N", "driver_major": 570, "host_cpu": "C"})
        self.assertEqual(said, [])

    def test_device_block_from_the_config(self):
        said = []
        b = PF.device_block({"device": {"key": "cfg-key", "name": "Cfg", "driver_major": 550,
                                        "host_cpu": "H"}}, probe=False, say=said.append)
        self.assertEqual(b["key"], "cfg-key")
        self.assertEqual(b["driver_major"], 550)
        self.assertEqual(said, [])

    def test_device_block_synthesizes_and_says_so(self):
        said = []
        b = PF.device_block({"model_name": "test-model"}, probe=False, say=said.append)
        self.assertEqual(b["key"], "unknown:test-model")
        self.assertEqual(len(said), 1)
        self.assertIn("synthesized", said[0])

    def test_device_block_from_a_single_drm_card(self):
        with tempfile.TemporaryDirectory() as d:
            base = Path(d)
            (base / "card0" / "device").mkdir(parents=True)
            (base / "card0" / "device" / "vendor").write_text("0x10de")
            (base / "card0" / "device" / "device").write_text("0x1eb8")
            said = []
            with patch.object(PF, "drm_nvidia_cards", lambda *a, **k: [("0x10de", "0x1eb8")]):
                b = PF.device_block({"model_name": "m"}, probe=True, say=said.append)
            self.assertEqual(b["key"], "nv:10de:1eb8")
            self.assertEqual(len(said), 1)          # (still synthesized: the sm is unknown without a card query)

    def test_profile_path_keeps_the_key_out_of_nothing(self):
        self.assertEqual(PF.profile_path(Path("var/tuning"), "nv:10de:1eb8:sm_75"),
                         Path("var/tuning/nv_10de_1eb8_sm_75.toml"))

    def test_build_stamp_of_no_engine_is_none(self):
        self.assertEqual(PF.build_stamp_of(None), "none")


if __name__ == "__main__":
    unittest.main()
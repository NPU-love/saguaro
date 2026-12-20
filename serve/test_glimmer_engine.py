"""CPU-only tests for Saguaro's Glimmer-to-llama.cpp line-protocol bridge."""
from __future__ import annotations

import json
import tempfile
import unittest
from pathlib import Path

from serve import glimmer_engine


class GlimmerBridgeTests(unittest.TestCase):
    def test_saguaro_penalty_keys_reach_llama_cpp(self):
        body = glimmer_engine.completion_body(10, {
            "penalty_repeat": "1.1", "penalty_freq": "0.2", "penalty_present": "0.3", "penalty_last_n": "64",
        }, [1, 2])
        self.assertEqual(body["repeat_penalty"], 1.1)
        self.assertEqual(body["frequency_penalty"], 0.2)
        self.assertEqual(body["presence_penalty"], 0.3)
        self.assertEqual(body["repeat_last_n"], 64)

    def test_context_argument_aliases(self):
        for flag in ("--context", "--max-context", "--ctx-size"):
            with self.subTest(flag=flag):
                self.assertEqual(glimmer_engine.parse_args(["--serve", flag, "123"]).context, 123)

    def test_stop_ids_come_from_the_tokenizer(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            (root / "tokenizer.json").write_text(json.dumps({"added_tokens": [
                {"id": 200001, "content": "<|end_of_text|>", "special": True},
                {"id": 200008, "content": "<|eot|>", "special": True},
            ]}), encoding="utf-8")
            self.assertEqual(glimmer_engine.tokenizer_stop_ids(str(root)), (200008, 200001))

    def test_ggml_special_id_aliases_are_accepted(self):
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "tokenizer.json"
            path.write_text(json.dumps({"special_ids": {
                "tokenizer.ggml.eot_token_id": 777, "tokenizer.ggml.eos_token_id": 666,
            }}), encoding="utf-8")
            self.assertEqual(glimmer_engine.tokenizer_stop_ids(str(path)), (777, 666))

    def test_a_supplied_but_missing_tokenizer_fails_explicitly(self):
        with tempfile.TemporaryDirectory() as directory:
            with self.assertRaisesRegex(ValueError, "neither tokenizer.json nor vocab.json"):
                glimmer_engine.tokenizer_stop_ids(directory)


if __name__ == "__main__":
    unittest.main()

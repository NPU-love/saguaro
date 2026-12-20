"""CPU-only Muse Glimmer 1.5 prompt and streaming-parser regressions.

The template under test is the pinned official glimmer_1_5 template.  These tests do not need a model, GPU, or
network; they pin the adapter behavior that Saguaro's line engine and the official serving adapter share.
"""
from __future__ import annotations

import hashlib
import json
import unittest
from pathlib import Path

from serve.frontend import ChatTemplate, GlimmerRewriter, OutputParser, glimmer_messages, openai_to_messages

ROOT = Path(__file__).resolve().parents[1]
TEMPLATE = ROOT / "serve" / "glimmer_chat_template.jinja"


def function_tool(name="lookup", **function):
    return {"type": "function", "function": {"name": name, "parameters": {"type": "object", "properties": {}},
                                               **function}}


def namespace_tool():
    return {"type": "namespace", "name": "math", "description": "math tools", "tools": [
        {"function": {"name": "add", "description": "add", "parameters": {
            "type": "object", "properties": {"x": {"type": "integer"}}}}},
    ]}


class GlimmerPromptTests(unittest.TestCase):
    def test_template_is_the_pinned_15_template(self):
        self.assertEqual(hashlib.sha256(TEMPLATE.read_bytes()).hexdigest(),
                         "ea996e9c9830d740c1527fbd51a3dd88ef2633bbfce9a6e969b2d617af5f5be3")

    def test_plain_tool_and_history_use_the_serving_wire_name(self):
        tool = function_tool(parameters={"type": "object", "properties": {"q": {"type": "string"}}})
        messages = [
            {"role": "user", "content": "find"},
            {"role": "assistant", "content": "", "tool_calls": [
                {"id": "c1", "function": {"name": "lookup", "arguments": {"q": "x"}}}]},
            {"role": "tool", "tool_call_id": "c1", "content": "result"},
        ]
        converted_messages, converted_tools = glimmer_messages(messages, [tool])
        self.assertEqual(converted_tools[0]["function"]["name"], "lookup.lookup")
        self.assertEqual(converted_messages[1]["tool_calls"][0]["function"]["name"], "lookup.lookup")
        self.assertEqual(converted_messages[2]["name"], "lookup.lookup")
        self.assertEqual(converted_messages[1]["tool_calls"][0]["function"]["arguments"], {"q": "x"})
        self.assertEqual(messages[1]["tool_calls"][0]["function"]["name"], "lookup")
        rendered = ChatTemplate(TEMPLATE).render(messages, tools=[tool], add_generation_prompt=True)
        self.assertIn('to=lookup.lookup<|message|>', rendered)
        self.assertIn('<tool_output name="lookup.lookup">', rendered)

    def test_namespace_members_are_not_prefixing_twice(self):
        namespace = namespace_tool()
        namespace["tools"][0]["function"]["name"] = "math::add"
        messages, tools = glimmer_messages([
            {"role": "assistant", "content": "", "tool_calls": [
                {"id": "c1", "namespace": "math", "function": {"name": "add", "arguments": {"x": 2}}}]},
            {"role": "tool", "tool_call_id": "c1", "content": "3"},
        ], [namespace])
        self.assertEqual(tools[0]["tools"][0]["function"]["name"], "add")
        self.assertEqual(messages[0]["tool_calls"][0]["function"]["name"], "math.add")
        self.assertEqual(messages[1]["name"], "math.add")
        rendered = ChatTemplate(TEMPLATE).render(messages, tools=tools, add_generation_prompt=True)
        self.assertIn('to=math.add<|message|>', rendered)
        self.assertNotIn('math.math.add', rendered)

    def test_reasoning_strength_alias_and_conflict(self):
        request = {"messages": [{"role": "user", "content": "hi"}],
                   "chat_template_kwargs": {"reasoning_strength": "medium"}}
        _messages, _tools, kwargs = openai_to_messages(request, glimmer=True)
        self.assertEqual(kwargs["effort_name"], "medium")
        rendered = ChatTemplate(TEMPLATE).render(request["messages"], **kwargs)
        self.assertIn("Reasoning strength: 32.", rendered)
        with self.assertRaisesRegex(ValueError, "Conflicting reasoning effort controls"):
            openai_to_messages({"messages": [], "reasoning_effort": "low",
                                "chat_template_kwargs": {"reasoning_strength": "high"}}, glimmer=True)

    def test_named_namespace_tool_choice_is_qualified_for_prefill(self):
        request = {"messages": [{"role": "user", "content": "hi"}], "tools": [namespace_tool()],
                   "tool_choice": {"type": "function", "namespace": "math", "function": {"name": "add"}}}
        _messages, _tools, kwargs = openai_to_messages(request, glimmer=True)
        self.assertEqual(kwargs["_force_tool"], "math::add")


class GlimmerStreamTests(unittest.TestCase):
    def test_headerless_visible_text_survives_both_end_markers(self):
        for marker in ("<|eom|>", "<|eot|>", "<|end_of_text|>"):
            with self.subTest(marker=marker):
                parser = GlimmerRewriter(thinking=False)
                output = parser.feed("visible text" + marker) + parser.finish()
                self.assertIn("visible text", output)

    def test_malformed_recipient_header_does_not_drop_text(self):
        parser = GlimmerRewriter(thinking=False)
        output = parser.feed("before<|message|>after") + parser.finish()
        self.assertIn("before", output)
        self.assertIn("after", output)

    def test_reasoning_and_answer_channels(self):
        parser = OutputParser(thinking=True, glimmer=True)
        events = []
        text = " to=self<|message|>thinking<|eom|> to=user<|message|>answer<|eot|>"
        for index in range(0, len(text), 7):
            events.extend(parser.feed(text[index:index + 7]))
        events.extend(parser.finish())
        self.assertIn("thinking", "".join(event.text for event in events if event.kind == "reasoning"))
        self.assertIn("answer", "".join(event.text for event in events if event.kind == "content"))

    def test_namespace_call_gets_schema_and_namespace_metadata(self):
        parser = OutputParser(thinking=False, tools=[namespace_tool()], glimmer=True)
        text = (' to=math.add<|message|><atem:function_calls>\n'
                '<atem:invoke name="math.add">\n'
                '<atem:parameter name="x">42</atem:parameter>\n'
                '</atem:invoke>\n</atem:function_calls><|eom|>')
        events = []
        for index in range(0, len(text), 5):
            events.extend(parser.feed(text[index:index + 5]))
        events.extend(parser.finish())
        calls = [event.call for event in events if event.kind == "tool_call"]
        self.assertEqual(len(calls), 1)
        self.assertEqual(calls[0].name, "math::add")
        self.assertEqual(calls[0].namespace, "math")
        self.assertEqual(calls[0].arguments, {"x": 42})


if __name__ == "__main__":
    unittest.main()

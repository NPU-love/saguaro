#!/usr/bin/env python3
"""serve/glimmer_engine.py - Saguaro line-protocol bridge to a running llama.cpp server for Muse Glimmer 1.5.

Saguaro's StrataEngine starts `[exe, "--serve", *args]` and exchanges:
  stdin:  GEN <max_new> [k=v ...] <id,id,...>  |  STOP  |  QUIT
  stdout: INFO ..., READY <ctx> stop, PP ..., T <id>, DONE <generated> <prompt> <prompt_ms> <decode_ms> <finish>

This bridge sends each GEN's prompt token ids to llama.cpp's `/completion` endpoint (stream=true,
return_tokens=true), emits each generated token id as `T <id>`, stops on Muse Glimmer's <|eot|> (200008) and
<|end_of_text|> (200001) without emitting the end token, and answers DONE.  STOP closes the HTTP stream and answers
DONE finish=stop.  It uses only the Python standard library.
"""
from __future__ import annotations

import argparse
import http.client
import json
import queue
import sys
import threading
import time
import urllib.parse
from pathlib import Path


def out(line: str) -> None:
    sys.stdout.write(line + "\n")
    sys.stdout.flush()


def parse_args(argv: list[str]):
    p = argparse.ArgumentParser(add_help=False)
    p.add_argument("--serve", action="store_true")
    p.add_argument("--llama-url", default="http://127.0.0.1:8080")
    p.add_argument("--context", "--max-context", "--ctx-size", dest="context", type=int, default=32768)
    p.add_argument("--eot-id", type=int, default=200008)
    p.add_argument("--eos-id", type=int, default=200001)
    p.add_argument("--tokenizer", help="the extracted glimmer_1_5 tokenizer directory or tokenizer.json")
    p.add_argument("--timeout", type=float, default=3600.0)
    ns, _unknown = p.parse_known_args(argv)
    return ns


def tokenizer_stop_ids(path: str, default_eot: int = 200008, default_eos: int = 200001) -> tuple[int, int]:
    """Read Glimmer's end-of-turn and end-of-text ids from its tokenizer, not from a second hardcoded table.

    The official pack has a ``tokenizer.json`` with ``added_tokens``; an extracted GGUF pack can instead carry
    ``vocab.json`` and/or GGML's ``tokenizer.ggml.*_token_id`` keys.  Accept any of those, while keeping the
    command-line defaults useful for a standalone bridge with no tokenizer pack.
    """
    if not path:
        return int(default_eot), int(default_eos)
    root = Path(path)
    meta_path = root / "tokenizer.json" if root.is_dir() else root
    vocab_path = root / "vocab.json" if root.is_dir() else root.parent / "vocab.json"
    if not meta_path.is_file() and not vocab_path.is_file():
        raise ValueError("Glimmer tokenizer has neither tokenizer.json nor vocab.json: %s" % root)
    added = {}
    special = {}
    vocab = {}
    try:
        if meta_path.is_file():
            meta = json.loads(meta_path.read_text(encoding="utf-8"))
            for token in meta.get("added_tokens") or []:
                if isinstance(token, dict) and token.get("special") and token.get("content") is not None:
                    added[str(token["content"])] = int(token["id"])
            value = meta.get("special_ids") or {}
            if isinstance(value, dict):
                special = value
        if vocab_path.is_file():
            value = json.loads(vocab_path.read_text(encoding="utf-8"))
            if isinstance(value, dict):
                vocab = value
    except (OSError, ValueError, TypeError) as e:
        raise ValueError("cannot read Glimmer tokenizer stop ids from %s: %s" % (root, e)) from e

    def one(names, keys, fallback):
        for name in names:
            for table in (added, vocab):
                if name in table:
                    return int(table[name])
        for key in keys:
            if key in special:
                return int(special[key])
        return int(fallback)

    eot = one(("<|eot|>", "<|end_of_turn|>"),
              ("eot", "tokenizer.ggml.eot_token_id", "tokenizer.ggml.end_of_turn_token_id"), default_eot)
    eos = one(("<|end_of_text|>", "<|endoftext|>", "<|eos|>"),
              ("eos", "tokenizer.ggml.eos_token_id"), default_eos)
    return eot, eos


def parse_gen(line: str):
    """GEN <max_new> [k=v ...] <id,id,...> -> (max_new, opts, ids)."""
    parts = line.split()
    if len(parts) < 3:
        raise ValueError("GEN needs max_new and token ids")
    max_new = int(parts[1])
    ids = [int(x) for x in parts[-1].split(",") if x != ""]
    opts = {}
    for tok in parts[2:-1]:
        if "=" in tok:
            k, v = tok.split("=", 1)
            opts[k] = v
    return max_new, opts, ids


def completion_body(max_new: int, opts: dict, ids: list[int]) -> dict:
    body = {
        "prompt": ids,
        "n_predict": max_new if max_new > 0 else -1,
        "stream": True,
        "return_tokens": True,
        "cache_prompt": True,
    }
    for k, v in opts.items():
        try:
            if k == "temperature":
                body["temperature"] = float(v)
            elif k == "top_p":
                body["top_p"] = float(v)
            elif k == "top_k":
                body["top_k"] = int(float(v))
            elif k == "min_p":
                body["min_p"] = float(v)
            elif k == "seed":
                body["seed"] = int(float(v))
            elif k in ("repetition_penalty", "repeat_penalty", "penalty_repeat"):
                body["repeat_penalty"] = float(v)
            elif k in ("penalty_last_n", "repeat_last_n"):
                body["repeat_last_n"] = int(float(v))
            elif k in ("frequency_penalty", "penalty_freq"):
                body["frequency_penalty"] = float(v)
            elif k in ("presence_penalty", "penalty_present"):
                body["presence_penalty"] = float(v)
        except ValueError:
            continue
    return body


def run_request(scheme: str, host: str, port: int, path: str, body: dict, timeout: float,
                events: queue.Queue, holder: dict) -> None:
    conn = resp = None
    try:
        if scheme == "https":
            conn = http.client.HTTPSConnection(host, port, timeout=timeout)
        else:
            conn = http.client.HTTPConnection(host, port, timeout=timeout)
        holder["conn"] = conn
        payload = json.dumps(body).encode("utf-8")
        conn.request("POST", path, payload, {"Content-Type": "application/json"})
        resp = conn.getresponse()
        holder["resp"] = resp
        if resp.status >= 400:
            text = resp.read().decode("utf-8", "replace")[:600]
            events.put(("err", "llama.cpp /completion HTTP %d: %s" % (resp.status, text)))
            return
        while True:
            raw = resp.readline()
            if not raw:
                break
            line = raw.decode("utf-8", "replace").strip()
            if not line or not line.startswith("data:"):
                continue
            data = line[5:].strip()
            if not data:
                continue
            if data == "[DONE]":
                break
            try:
                chunk = json.loads(data)
            except ValueError:
                continue
            toks = chunk.get("tokens")
            if isinstance(toks, list) and toks:
                events.put(("tokens", toks))
            if chunk.get("stop") is True:
                events.put(("final", chunk))
                break
    except Exception as e:  # noqa: BLE001 - a closed connection on STOP lands here too
        events.put(("err", "llama.cpp request failed: %s" % e))
    finally:
        for obj in (resp, conn):
            try:
                if obj is not None:
                    obj.close()
            except Exception:  # noqa: BLE001
                pass
        holder.pop("resp", None)
        holder.pop("conn", None)
        events.put(("end", None))


def main(argv: list[str]) -> int:
    args = parse_args(argv)
    u = urllib.parse.urlsplit(args.llama_url)
    scheme = u.scheme or "http"
    host = u.hostname or "127.0.0.1"
    port = u.port or (443 if scheme == "https" else 80)
    path = (u.path.rstrip("/") or "") + "/completion"
    try:
        eot_id, eos_id = tokenizer_stop_ids(args.tokenizer, args.eot_id, args.eos_id)
    except ValueError as e:
        out("ERR %s" % str(e).replace("\\n", " "))
        return 1
    stop_ids = {eot_id, eos_id}

    out("INFO engine=glimmer-bridge engine_kind=glimmer version=0.1.0")
    out("READY %d stop" % int(args.context))

    cmds: queue.Queue = queue.Queue()
    cancel = {"evt": None, "quit": False}

    def reader() -> None:
        try:
            for raw in sys.stdin:
                line = raw.strip()
                if not line:
                    continue
                verb = line.split(None, 1)[0].upper()
                if verb == "STOP":
                    ev = cancel["evt"]
                    if ev is not None:
                        ev.set()
                    continue
                if verb == "QUIT":
                    cancel["quit"] = True
                    ev = cancel["evt"]
                    if ev is not None:
                        ev.set()
                    cmds.put(("QUIT", line))
                    return
                cmds.put((verb, line))
        finally:
            cmds.put(("QUIT", "QUIT"))

    threading.Thread(target=reader, daemon=True).start()

    while True:
        verb, line = cmds.get()
        if verb == "QUIT":
            return 0
        if verb not in ("GEN", "GENI"):
            # PAUSE and other protocol lines are not generated by this engine; ignore unknown commands
            continue
        try:
            max_new, opts, ids = parse_gen(line)
        except Exception as e:  # noqa: BLE001
            out("ERR %s" % str(e).replace("\n", " "))
            out("DONE 0 0 0.0 0.0 error")
            continue
        n = len(ids)
        body = completion_body(max_new, opts, ids)
        evt = threading.Event()
        cancel["evt"] = evt
        events: queue.Queue = queue.Queue()
        holder: dict = {}
        t0 = time.monotonic()
        out("PP 0 %d 0.0 0.0 0" % n)
        th = threading.Thread(target=run_request, args=(scheme, host, port, path, body, args.timeout, events, holder),
                              daemon=True)
        th.start()
        produced = 0
        finish = None
        err = None
        first_t = None
        prompt_ms = 0.0
        decode_ms = 0.0
        final_chunk = None
        last_beat = t0
        cancel_deadline = None

        while True:
            try:
                kind, val = events.get(timeout=0.2)
            except queue.Empty:
                now = time.monotonic()
                if evt.is_set():
                    if finish is None:
                        finish = "stop"
                    # closing the response unblocks the worker's readline
                    for key in ("resp", "conn"):
                        obj = holder.get(key)
                        try:
                            if obj is not None:
                                obj.close()
                        except Exception:  # noqa: BLE001
                            pass
                    if cancel_deadline is None:
                        cancel_deadline = now + 15.0
                    if now >= cancel_deadline:
                        break
                elif finish is None and first_t is None and now - last_beat >= 5.0:
                    out("PP 0 %d 0.0 0.0 0" % n)
                    last_beat = now
                continue
            if evt.is_set() and finish is None:
                finish = "stop"
            if kind == "tokens":
                if finish is not None:
                    for key in ("resp", "conn"):
                        obj = holder.get(key)
                        try:
                            if obj is not None:
                                obj.close()
                        except Exception:  # noqa: BLE001
                            pass
                    continue
                for tid in val:
                    try:
                        tid = int(tid)
                    except (TypeError, ValueError):
                        continue
                    if tid in stop_ids:
                        finish = "stop"
                        evt.set()
                        break
                    out("T %d" % tid)
                    produced += 1
                    if first_t is None:
                        first_t = time.monotonic()
                        prompt_ms = (first_t - t0) * 1000.0
                        rate = (n / (prompt_ms / 1000.0)) if prompt_ms > 0 else 0.0
                        out("PP %d %d %.1f %.1f 0 new_read=%d read_ms=%.1f"
                            % (n, n, prompt_ms, rate, n, prompt_ms))
                if finish is not None:
                    for key in ("resp", "conn"):
                        obj = holder.get(key)
                        try:
                            if obj is not None:
                                obj.close()
                        except Exception:  # noqa: BLE001
                            pass
            elif kind == "final":
                final_chunk = val
                if finish is None:
                    finish = "length" if str(val.get("stop_type") or "") == "limit" else "stop"
            elif kind == "err":
                if evt.is_set():
                    continue
                if err is None:
                    err = str(val)
            elif kind == "end":
                break
        cancel["evt"] = None

        now = time.monotonic()
        if final_chunk is not None:
            timings = final_chunk.get("timings") or {}
            try:
                if timings.get("prompt_ms") is not None:
                    prompt_ms = float(timings["prompt_ms"])
                if timings.get("predicted_ms") is not None:
                    decode_ms = float(timings["predicted_ms"])
            except (TypeError, ValueError):
                pass
        if decode_ms <= 0.0 and first_t is not None:
            decode_ms = (now - first_t) * 1000.0
        if finish is None:
            if err is not None:
                finish = "error"
            elif max_new > 0 and produced >= max_new:
                finish = "length"
            else:
                finish = "stop"
        if err is not None and finish == "error":
            out("ERR %s" % err.replace("\n", " ")[:600])
        out("DONE %d %d %.1f %.1f %s" % (produced, n, prompt_ms, decode_ms, finish))


if __name__ == "__main__":
    raise SystemExit(main(sys.argv[1:]))

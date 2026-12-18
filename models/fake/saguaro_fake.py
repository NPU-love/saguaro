#!/usr/bin/env python3
"""models/fake/saguaro_fake.py - the `saguaro-fake` engine stand-in (PLAN-p1-gpu-fake item 2; ARCH-saguaro 15's L2
line: "server suites against saguaro-fake (no mocks of the engine protocol)").

It speaks the engine protocol serve/qfn_engine.py's StrataEngine drives - the batch lines the compiled engine
writes (INFO, READY, RESUME, PP, RDONE, T, BT, DONE, BADM, BYIELD/YIELDED, BDONE, ERR) - and answers with the fake
model's tokens (models/fake: logits = hash(tokens)), so the server tests run with no GPU and no engine build.  The
line shapes are the compiled engine's, as the reference fakes in serve/test_batch_admit_fallback.py and
serve/test_qwen4_yield.py spell them; the admission and the give-way behave the way the plan's item 1 asks of the
fake: the card's memory is accounted (a prompt the card cannot hold is refused with BADM <slot> 0 solo, and a read
that gives way to a shorter request says YIELDED and goes on from where it stopped), on the same rules
gpu::fake (src/gpu/fake) gives the C++ side.

Usage (the driver spawns `exe --serve <args>`; --serve is accepted and ignored):
    python models/fake/saguaro_fake.py --serve --batch 2 --max-context 262144 --log requests.log

Knobs (environment; the stand-in is a child, so a test sets them before it starts):
    SAGUARO_FAKE_VRAM_MIB    the fake card's VRAM (default 24576 - a fake 24 GB P40)
    SAGUARO_FAKE_ADMIT_FAIL  refuse the first N admissions (default 0: none) - the refusal path on demand
    SAGUARO_FAKE_ADMIT_WHY   the refusal's marker (default "solo"; "ram" is the other the driver knows)
    SAGUARO_FAKE_CHUNK       prompt tokens per PP chunk (default 128)
    SAGUARO_FAKE_CHUNK_MS    wall milliseconds per chunk (default 2.0)
    SAGUARO_FAKE_PLAN_MIB    the `--plan` need in MiB (default: the fake card's whole - its expert cache fills it)

Modes:
    --serve <args>           the engine protocol (the default; what the driver spawns)
    --plan [--json]          the memory plan's need without loading (PLAN-p3-unloaded-wait / MEM-9: the server
                             measures the card's free memory against it before a load): one JSON line,
                             {"need_mib": N, "engine": "saguaro-fake"} - the shape p3-plan-at-load's engine gives
"""

from __future__ import annotations

import json
import os
import queue
import sys
import threading
import time
from pathlib import Path

ROOT = str(Path(__file__).resolve().parents[2])
if ROOT not in sys.path:
    sys.path.insert(0, ROOT)

from models.fake import SPEC, answer_tokens  # noqa: E402


def _env_int(name: str, default: int) -> int:
    try:
        return int(os.environ.get(name, "") or default)
    except ValueError:
        return default


def _env_float(name: str, default: float) -> float:
    try:
        return float(os.environ.get(name, "") or default)
    except ValueError:
        return default


class FakeCard:
    """The fake card's memory (gpu::fake's semantics in miniature): a total, what the conversations hold, and the
    free figure the admission reads.  take() is the slot's K/V landing; give() is its memory coming back."""

    def __init__(self, total_bytes: int):
        self.total = total_bytes
        self.used = 0
        self._lock = threading.Lock()

    def free(self) -> int:
        with self._lock:
            return self.total - self.used

    def take(self, n: int) -> bool:
        with self._lock:
            if n > self.total - self.used:
                return False
            self.used += n
            return True

    def give(self, n: int) -> None:
        with self._lock:
            self.used = max(0, self.used - n)


class SaguaroFake:
    def __init__(self, slots: int, max_context: int, log_path: str | None):
        self.slots = slots
        self.max_context = max_context
        self.card = FakeCard(_env_int("SAGUARO_FAKE_VRAM_MIB", 24576) << 20)
        self.admit_fail = _env_int("SAGUARO_FAKE_ADMIT_FAIL", 0)
        self.admit_why = os.environ.get("SAGUARO_FAKE_ADMIT_WHY", "") or "solo"
        self.chunk = max(1, _env_int("SAGUARO_FAKE_CHUNK", 128))
        self.chunk_ms = _env_float("SAGUARO_FAKE_CHUNK_MS", 2.0)
        self.log = open(log_path, "a", encoding="utf-8") if log_path else None
        self.held: dict[int, list[int]] = {}      # slot -> the prompt prefix the slot holds
        self.held_bytes: dict[int, int] = {}      # slot -> the card bytes its hold costs
        self.yields: dict[int, bool] = {}         # slot -> a BYIELD is waiting for it
        self.busy: set[int] = set()               # slots being served now (PLAN-p5-conv-identity: the engine places)
        self.lines: queue.Queue = queue.Queue()
        self.quit = threading.Event()
        self.out_lock = threading.Lock()

    # ---- the protocol's lines (stdout, flushed: the driver reads them live)
    def say(self, text: str) -> None:
        with self.out_lock:
            sys.stdout.write(text + "\n")
            sys.stdout.flush()

    def note(self, text: str) -> None:
        if self.log is not None:
            self.log.write(text + "\n")
            self.log.flush()

    # ---- the stdin reader: BYIELD arms a yield; STOP/BSTOP/PAUSE are ignored (the tests do not cancel);
    # QUIT or a closed stdin ends the engine.
    def reader(self) -> None:
        for line in sys.stdin:
            line = line.strip()
            if not line:
                continue
            if line == "QUIT":
                self.quit.set()
                return
            if line.startswith("BYIELD "):
                try:
                    self.yields[int(line.split()[1])] = True
                except (IndexError, ValueError):
                    pass
                continue
            if line == "STOP" or line.startswith("BSTOP") or line.startswith("PAUSE"):
                continue
            self.lines.put(line)
        self.quit.set()

    # ---- one request: BGEN <max_new> [keys] <ids> (the batch path - the engine places the row, PLAN-p5-conv-identity
    # item 5, and answers BPLACE naming it before the read) or GEN <max_new> <ids> (solo, slot -1)
    def serve(self, line: str) -> None:
        f = line.split()
        if not f:
            return
        if f[0] == "BGEN":
            max_new = int(f[1])
            ids = [int(x) for x in f[-1].split(",")]
            slot = self.place(ids)
            self.busy.add(slot)
            reuse = self.held_prefix(slot, ids)
            self.say(f"BPLACE {slot} {'continue' if reuse else 'new'} "
                     f"{'slot' if self.held.get(slot) else 'none'}")
        elif f[0] == "GEN":
            slot = -1
            max_new = int(f[1])
            ids = [int(x) for x in f[-1].split(",")]
        else:
            return   # an unknown line is nothing the stand-in owes an answer (the driver sends none of these)
        self.request(slot, max_new, ids)

    def place(self, ids: list[int]) -> int:
        """The row this prompt is placed into (PLAN-p5-conv-identity item 5, D-003): the slot whose held prefix it
        continues - the conversation's own row, so a give-way's resend or the next turn lands back on it - else the
        first slot not being served.  The driver's admission gate keeps BGENs to room, so a free row is there."""
        best, best_len = None, 0
        for s in range(self.slots):
            h = self.held.get(s)
            if h:
                n = 0
                while n < len(h) and n < len(ids) and h[n] == ids[n]:
                    n += 1
                if n > best_len:
                    best, best_len = s, n
        if best is not None and best_len > 0:
            return best
        for s in range(self.slots):
            if s not in self.busy:
                return s
        return 0

    def held_prefix(self, slot: int, ids: list[int]) -> int:
        """The tokens the slot already holds that this prompt continues from (the give-way's resumption)."""
        h = self.held.get(slot)
        if not h:
            return 0
        n = 0
        while n < len(h) and n < len(ids) and h[n] == ids[n]:
            n += 1
        return n

    def request(self, slot: int, max_new: int, ids: list[int]) -> None:
        reuse = self.held_prefix(slot, ids) if slot >= 0 else 0
        fresh = len(ids) - reuse
        # a different conversation taking the slot lets the old one's hold go first (the slot keeps one
        # conversation); a resume keeps its own: the give-way's resumption continues on it
        if slot >= 0 and reuse == 0 and self.held.get(slot):
            self.card.give(self.held_bytes.get(slot, 0))
            self.held_bytes[slot] = 0
            self.held[slot] = []
        # the admission (gpu::fake's rule: an allocation the card cannot hold refuses - here BADM <slot> 0 with the
        # marker).  The slot reserves the prompt's whole K/V at its first admission; a resume (the give-way's
        # resending, the next turn) pays only for what the reservation does not cover yet.  The on-demand refusal
        # knob (SAGUARO_FAKE_ADMIT_FAIL) refuses the first N whatever the card says - the refusal path's test shape.
        held_for_conv = self.held_bytes.get(slot, 0) if slot >= 0 else 0
        incremental = max(0, SPEC.prompt_bytes(len(ids)) - held_for_conv)
        if self.admit_fail > 0:
            self.admit_fail -= 1
            self.note(f"{'BGEN' if slot >= 0 else 'GEN'} {slot} {len(ids)} reused={reuse} refused={self.admit_why}")
            if slot >= 0:
                self.say(f"BADM {slot} 0 {self.admit_why}")
                self.busy.discard(slot)        # (refused with nothing read: its row is free again)
            return
        if incremental > self.card.free():
            self.note(f"{'BGEN' if slot >= 0 else 'GEN'} {slot} {len(ids)} reused={reuse} "
                      f"refused={self.admit_why} free={self.card.free()} need={incremental}")
            if slot >= 0:
                self.say(f"BADM {slot} 0 {self.admit_why}")
                self.busy.discard(slot)        # (refused with nothing read: its row is free again)
            return
        self.card.take(incremental)
        if slot >= 0:
            self.held_bytes[slot] = held_for_conv + incremental
        self.note(f"{'BGEN' if slot >= 0 else 'GEN'} {slot} {len(ids)} reused={reuse}")
        # the read: the per-chunk PP lines, a BYIELD taken at a chunk boundary (the give-way), then RDONE
        self.say(f"INFO ctx_source={'gpu' if reuse else 'none'} ctx_reused={reuse} ctx_prompt={len(ids)}")
        self.say(f"RESUME {reuse}")
        got, t0, yielded_at = 0, time.time(), None
        while got < fresh:
            got = min(fresh, got + self.chunk)
            time.sleep(self.chunk_ms / 1000.0)
            ms = (time.time() - t0) * 1000.0
            self.say(f"PP {got} {fresh} {ms:.0f} {got / max(ms, 1e-3) * 1000.0:.1f} "
                     f"new_read={got} read_ms={ms:.1f} rid=0")
            if slot >= 0 and self.yields.pop(slot, False) and got < fresh and fresh - got > self.chunk:
                yielded_at = reuse + got
                break
        if slot >= 0:
            self.held[slot] = ids[:reuse + got]
        self.say(f"RDONE rid=0 new={got} ms={(time.time() - t0) * 1000.0:.1f}")
        if yielded_at is not None:
            # the read gave way: the part read waits in the slot (its bytes stay taken), the driver sends the
            # prompt again and the read goes on from where it stopped
            self.note(f"YIELDED {slot} {yielded_at}")
            self.say(f"YIELDED {slot} {yielded_at}")
            self.say(f"DONE 0 {len(ids)} 5.0 0.0 cancel 0 0 {reuse} 0 0 0 0 0.0 {got} 0")
            self.say(f"BADM {slot} 0")
            return
        # the answer: the fake model's tokens (hash(tokens)), the first on the control lines, the rest on the
        # slot's - the compiled engine's shape (serve/qfn_engine.py's generate_batched reads exactly this)
        tokens = answer_tokens(ids, max(0, max_new))
        finish = "length"   # the fake model never stops on its own: it answers its whole budget
        if slot >= 0:
            if tokens:
                self.say(f"T {tokens[0]}")
            self.say(f"DONE {len(tokens)} {len(ids)} 5.0 1.0 {finish} 0 0 {reuse} 0 0 0 0 0.0 {got} 0")
            self.say(f"BADM {slot} 1")
            for t in tokens[1:]:
                self.say(f"BT {slot} {t}")
            self.say(f"BDONE {slot} {len(tokens)} {finish} 1.0")
            self.busy.discard(slot)        # (answered: the row is free for the next admission; it KEEPS this
                                           #  conversation's hold, so the next turn's held-prefix placement lands back)
        else:
            for t in tokens:
                self.say(f"T {t}")
            self.say(f"DONE {len(tokens)} {len(ids)} 5.0 1.0 {finish} 0 0 {reuse} 0 0 0 0 0.0 {got} 0")
        # the slot keeps the conversation and its bytes (the next turn's read resumes on them; a different
        # conversation's admission lets them go - the card's figure stays bounded by the slots)

    def run(self) -> None:
        threading.Thread(target=self.reader, daemon=True).start()
        self.say(f"INFO batch_slots={self.slots} slot_cache=1 layer_pause=1 slot_admit=1")
        self.say(f"INFO context={self.max_context} kv=int8 kv_resident=0 kv_bytes_token={SPEC.kv_bytes_token} "
                 f"mtp=0 turbo=0 engine=saguaro-fake")
        self.say(f"READY {self.max_context} stop pause keepread")
        # every request queued before the end still gets its answer (QUIT closes the stdin, not the queue)
        while not self.lines.empty() or not self.quit.is_set():
            try:
                line = self.lines.get(timeout=0.2)
            except queue.Empty:
                continue
            self.serve(line)


def main(argv: list[str]) -> int:
    args = argv[1:]
    slots, max_context, log_path = 1, SPEC.context, None
    i = 0
    while i < len(args):
        a = args[i]
        if a == "--batch" and i + 1 < len(args):
            slots = max(1, int(args[i + 1]))
            i += 2
        elif a == "--max-context" and i + 1 < len(args):
            max_context = int(args[i + 1])
            i += 2
        elif a == "--log" and i + 1 < len(args):
            log_path = args[i + 1]
            i += 2
        elif a == "--serve":
            i += 1   # the driver's own flag: accepted, nothing to do
        else:
            i += 1   # any other flag: ignored (the stand-in answers the protocol, not the engine's full CLI)
    if "--plan" in args:
        # --plan [--json]: the memory plan's need without loading (MEM-9 / PLAN-p3-unloaded-wait): the MiB a load
        # requires - the fake card's whole (its expert cache fills it), or SAGUARO_FAKE_PLAN_MIB's figure.  One
        # JSON line, the shape the server reads (need_mib).
        need = _env_int("SAGUARO_FAKE_PLAN_MIB", _env_int("SAGUARO_FAKE_VRAM_MIB", 24576))
        print(json.dumps({"need_mib": need, "engine": "saguaro-fake"}))
        return 0
    SaguaroFake(slots, max_context, log_path).run()
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
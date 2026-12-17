"""families/ling.py - Ling-3.2-air (the "ling" family): its descriptor.

inclusionAI's 128B MoE (42 trunk layers = 35 KDA + 7 MLA, 40 MoE layers x 512 experts top-8, optional MTP
blk.42) on its own engine (saguaro-ling; program and CMake target share the Saguaro name), a GGUF of the user's
own or Project Maya's sizes once tools/ling/download.json lists their files.  Its engine answers several
conversations at once as many as the card's memory backs (no fixed count of its own).  No --plan: a P7 job.
"""
from __future__ import annotations

FAMILY = "ling"
NAME = "Ling-3.2-air"                      # the --model id (the installer record's model; maya_quants.MODEL)
SHOWN = "Ling-3.2-air"                     # the model question's row (maya_quants.SHOWN["ling"])
IDS = ("Ling-3.2-air",)

ENGINE = {"target": "saguaro-ling", "exe": "saguaro-ling", "planner": False}

QUANTS = {"manifest": "tools/ling/download.json",
          "catalog": None,
          "shown": None,                   # (maya_quants.QUANTS' ling rows: "maya-s" -> Ling-3.2-air-Maya-S ...)
          "keys": ("maya-s", "maya-m", "maya-l"),
          "default": "local"}              # a GGUF of the user's own (--model-dir): no table entry

VISION = None

DRAFTER = {"mtp": "the optional MTP blk.42 (the catalog's models name their own)"}

CONTEXTS = [8192, 16384, 32768, 65536, 131072, 262144, 524288, 1048576]   # the trained reach is 262,144; past it
                                                                            # the elastic caches reach further
DEFAULT_CONTEXT = None                     # (the fit planner's recommendation, until the engine plans)

PARALLEL = {"supported": True, "max": None,
            "why": None}                   # (no fixed count of its own: the card's memory backs as many as it can)

BACKENDS = ("cuda", "hip")
MIN_CC = 61                                # Pascal 6.1 on (1.2.8 (l5): saguaro-ling builds for sm_61)
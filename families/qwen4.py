"""families/qwen4.py - Qwen4-35B-A3B (the "qwen4" family): its descriptor.

A model choice of its own whose configs are QFN's family (one engine, saguaro-qfn - the qwen4exp graph compiled
for the model's sizes; its kernels compiled for these sizes too).  Its catalog is tools/qwen4/models.json (the
models, their quants and sizes); offered once the catalog names a released model.  The engine answers
`--plan --json` (saguaro-qfn, p3-plan-at-load), as QFN's does.  The drafter is the MTP block ("dmtp": Qwen4's
own drafting choice); pictures through the QFN vision reader.
"""
from __future__ import annotations

FAMILY = "qwen4"
NAME = "Qwen4"                             # the --model id (the installer record's model; maya_quants.QWEN4)
SHOWN = "Qwen4 (saguaro-qfn)"              # the model question's row (saguaro.py QWEN4_SHOWN)
IDS = ("Qwen4",)

ENGINE = {"target": "saguaro-qfn", "exe": "saguaro-qfn", "planner": True}

QUANTS = {"manifest": None,
          "catalog": "tools/qwen4/models.json",   # the models and their quants (tools/qwen4_fit -> families)
          "shown": None,
          "default": None,                  # (the catalog's default_quant per model)
          "recommend": None}

VISION = {"note": "pictures through QFN's picture reader (families/qfn.py VISION); the catalog's models name "
                  "their own mmproj files"}

DRAFTER = {"mtp": "the model's MTP block (the default)", "dmtp": "Qwen4-35B-A3B's own drafting choice"}

CONTEXTS = None                            # (the menu comes from the catalog's model entry: cat["contexts"])
DEFAULT_CONTEXT = None

PARALLEL = {"supported": True, "max": 32,
            "why": "Qwen3.8-Flash-Next's batch window holds 8 rows; a layer split runs more in pipelined groups "
                   "and the engine says how many it uses"}

BACKENDS = ("cuda", "hip", "metal")
MIN_CC = 60                                # (QFN's engine's floor: it reads the sizes from the GGUF)
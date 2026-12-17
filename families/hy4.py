"""families/hy4.py - Hy4-Flash (the "hy4" family): its descriptor.

Tencent's 512-expert MoE with an n-gram table on its own engine (saguaro-hy4, build target "maya-hy4"; the CMake
target keeps its old name "maya-hy4"), in Project Maya's GGUF quants pinned in tools/hy4/download.json - made
for four cards (the layout measured on 4x Tesla T4), fewer NVIDIA cards run it with most experts on the CPU.  One
conversation at a time (--parallel is not a setup flag for it) and no drafter is packed (no gain measured on T4s).
No --plan: a P7 job.
"""
from __future__ import annotations

FAMILY = "hy4"
NAME = "Hy4-Flash"                         # the --model id (the installer record's model; maya_quants.MODEL)
SHOWN = "Hy4-Flash"                        # the model question's row (maya_quants.SHOWN["hy4"])
IDS = ("Hy4-Flash",)

ENGINE = {"target": "maya-hy4", "exe": "saguaro-hy4", "planner": False}

QUANTS = {"manifest": "tools/hy4/download.json",
          "catalog": None,
          "shown": None,                   # (maya_quants.QUANTS' hy4 rows: "maya-s" -> Hy4-Flash-Maya-S ...)
          "keys": ("maya-xs", "maya-s", "maya-m", "maya-l"),
          "default": "maya-s"}             # the size measured on 4x T4

VISION = None

DRAFTER = None                             # (no drafter is packed: no gain measured on T4s)

CONTEXTS = [8192, 32768, 65536, 131072, 262144, 524288, 1048576]   # 1M: the model's own trained context
DEFAULT_CONTEXT = None                     # (the layout's measured context - the fit planner's, until the engine plans)

PARALLEL = {"supported": False, "max": None, "why": None}

BACKENDS = ("cuda", "hip")
MIN_CC = 70                                # the engine's kernels: V100 on (sm_75 is what the measured layout runs)
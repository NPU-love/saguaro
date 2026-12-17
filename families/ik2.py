"""families/ik2.py - Inkling-2-Mini (the "ik2" family): its descriptor.

thinkingmachines' 26B looped MoE (8 of 128 experts a token) on its own engine (saguaro-ik2; program and CMake
target share the Saguaro name), in unsloth's UD-Q4_K_XL GGUF pinned in tools/ik2/download.json; NVIDIA V100 /
Tesla T4 / RTX 20 and newer with 8 GB or more, or an AMD RDNA 3 / 4 GPU with 12 GB or more; on the Mac
saguaro-ik2-metal (src/ik2/metal) once ik2's METAL_READY.  Its engine answers up to 8 conversations at once
where one GPU holds every expert, but the setup's command line does not take --parallel for it.  No --plan: a
P7 job.
"""
from __future__ import annotations

FAMILY = "ik2"
NAME = "Inkling-2-Mini"                    # the --model id (the installer record's model; maya_quants.MODEL)
SHOWN = "Inkling 2 Mini"                   # the model question's row (maya_quants.SHOWN["ik2"] - the spaced name)
IDS = ("Inkling-2-Mini",)

ENGINE = {"target": "saguaro-ik2", "exe": "saguaro-ik2", "planner": False}

QUANTS = {"manifest": "tools/ik2/download.json",
          "catalog": None,
          "shown": None,
          "keys": None,                   # (one quant: unsloth's UD-Q4_K_XL, the manifest's own files)
          "default": None}

VISION = {"note": "its vision tower, 0.6 GB (the manifest's own files)"}

DRAFTER = {"drafting": "on where the defaults say drafting pays (the fit planner's default_drafting, until the "
                       "engine plans); --drafting off / on"}

CONTEXTS = [32768, 65536, 131072, 262144, 524288, 1048576]   # up to the trained 1,048,576
DEFAULT_CONTEXT = None                     # (the layout's recommendation - the fit planner's, until it plans)

PARALLEL = {"supported": False, "max": None, "why": None}   # (the engine answers up to 8 where one GPU holds every
                                                            #  expert, but --parallel is not a setup flag: the
                                                            #  Models page or the config's own --parallel)

BACKENDS = ("cuda", "hip", "metal")
MIN_CC = 60                                # the engine's kernels: Pascal on (its own FP32 kernels, no tensor cores)
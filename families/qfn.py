"""families/qfn.py - Qwen3.8-Flash-Next (the "qfn" family): its descriptor.

unsloth's GGUFs on its own engine, saguaro-qfn (engines/qfn, the build's <build>/qfn/saguaro-qfn; the files are
pinned and sha256-checked in tools/qfn/download.json), on NVIDIA (one card, or up to four equal ones splitting
the layers) and AMD (one RDNA GPU), and on the Mac (engines/qfn/metal).  The engine answers `--plan --json`
(p3-plan-at-load): the setup's fit check (saguaro.py setup_plan_check) and --update's CTX-8 check read it.
The drafter is the Lamina MTP layer; CYBER-FROST-3.8-PS carries its own (the NextN block inside its file,
tools/mtp_from_gguf.py).
"""
from __future__ import annotations

FAMILY = "qfn"
NAME = "Qwen3.8-Flash-Next"                # the --model id (the installer record's model; maya_quants.QFN_SHOWN)
SHOWN = "Qwen3.8-Flash-Next (saguaro-qfn)"  # the model question's row (saguaro.py QFN_SHOWN)
IDS = ("Qwen3.8-Flash-Next",)

ENGINE = {"target": "saguaro-qfn", "exe": "saguaro-qfn", "planner": True}

QUANTS = {"manifest": "tools/qfn/download.json",
          "catalog": None,
          "shown": None,                   # (maya_quants.QFN_QUANTS is the shared name table)
          "default": "ud-q4_k_xl",
          "recommend": ("ud-q4_k_xl", "gsq-iq3_s", "gsq-coder-iq1_m")}   # P124o: the largest that RUNS first

VISION = {"config": {"max_tokens": 1024, "elastic": True, "elastic_mib": 1536, "elastic_idle_s": 30,
                     "elastic_keep_s": 600},
          "exe": "vision-qfn",             # (vision-qfn-hip on AMD; saguaro.py qfn_vision_exe)
          "note": "the base model's mmproj, every quant (CYBER-FROST too); the config's vision entry as the live "
                  "T4 machine runs it"}

DRAFTER = {"mtp": "the MTP draft layer (the Lamina block); CYBER-FROST's own quant: the NextN block inside its "
                  "file (tools/mtp_from_gguf.py, tools/mtp_rt.py)"}

CONTEXTS = [32768, 65536, 131072, 262144, 524288, 1048576]   # past 256K the elastic YaRN offers 512K and 1M
DEFAULT_CONTEXT = 65536                    # measured: 64K, prompts up to 60K tokens

PARALLEL = {"supported": True, "max": 32,
            "why": "Qwen3.8-Flash-Next's batch window holds 8 rows; a layer split runs more in pipelined groups "
                   "and the engine says how many it uses"}

BACKENDS = ("cuda", "hip", "metal")
MIN_CC = 60                                # Pascal and newer (v1.2.1-B: a Tesla P40 ran QFN by its FP32 kernels)
"""serve/metrics.py - metrics, status, and rate tracking (P11 server split part A).

Moved from serve/server.py: metrics, v1_status, _gpu_map, read/write rate group, _note_hb.
prometheus stays in server.py (edited by active branches).
Service keeps thin delegating methods so callers and tests do not change.
"""

import time
from serve import gpu_map


class MetricsTracker:
    """Metrics and rate tracking for the Service."""

    def __init__(self, service):
        """Initialize with the Service instance."""
        self.service = service

    def metrics(self, all_requests=False) -> dict:
        """GET /metrics: what the Monitor and other tools read - the totals, the requests, the engine's state."""
        # This is a placeholder - the actual implementation will be moved from server.py
        pass

    def v1_status(self) -> dict:
        """GET /v1/status: what this server is and does, for a client that would rather ask than guess."""
        # This is a placeholder - the actual implementation will be moved from server.py
        pass

    def _gpu_map(self, cards):
        """What fills each GPU (serve/gpu_map.py): the engine's VRAM lines and NVML's cards."""
        report = getattr(self.service.engine, "vram", None)
        if not report:
            return None
        proc = getattr(self.service.engine, "proc", None)
        v = self.service.vision
        vproc = getattr(v, "proc", None) if v is not None else None
        lent = v is not None and getattr(v, "lend", None) is not None and (vproc is not None or getattr(v, "owed", False))
        listed = {pid for c in cards or [] for pid in c.get("procs") or {}}
        return gpu_map.view(report, cards, gpu_map.nvml_pids(proc.pid if proc is not None else None, listed),
                            gpu_map.nvml_pids(vproc.pid if vproc is not None else None, listed), lent, now=time.monotonic())
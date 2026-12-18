"""NCG1: the golden file format. Little endian: "NCG1", u32 count, then per record u32 name length, name,
u32 dtype (0 f32, 1 i32), u32 ndim, u64 dims[ndim] (numpy order, row-major), the data."""
from __future__ import annotations

import pathlib
import struct

import numpy as np

_DT = {0: np.float32, 1: np.int32}


def read(path) -> dict:
    b = pathlib.Path(path).read_bytes()
    if b[:4] != b"NCG1":
        raise ValueError(f"{path}: not an NCG1 file")
    (n,) = struct.unpack_from("<I", b, 4)
    pos, out = 8, {}
    for _ in range(n):
        (ln,) = struct.unpack_from("<I", b, pos)
        name = b[pos + 4:pos + 4 + ln].decode()
        pos += 4 + ln
        dt, nd = struct.unpack_from("<II", b, pos)
        dims = struct.unpack_from(f"<{nd}Q", b, pos + 8)
        pos += 8 + 8 * nd
        cnt = int(np.prod(dims)) if nd else 1
        out[name] = np.frombuffer(b, dtype=_DT[dt], count=cnt, offset=pos).reshape(dims).copy()
        pos += 4 * cnt
    return out


def write(path, recs: dict) -> pathlib.Path:
    path = pathlib.Path(path)
    out = bytearray(b"NCG1" + struct.pack("<I", len(recs)))
    for name in sorted(recs):
        a = np.ascontiguousarray(recs[name])
        dt = 1 if a.dtype.kind in "iu" else 0
        a = a.astype(np.int32 if dt else np.float32)
        nb = name.encode()
        out += struct.pack("<I", len(nb)) + nb + struct.pack("<II", dt, a.ndim)
        out += struct.pack(f"<{a.ndim}Q", *a.shape) + a.astype("<i4" if dt else "<f4").tobytes()
    path.write_bytes(bytes(out))
    return path

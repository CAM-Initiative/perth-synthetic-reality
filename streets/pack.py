"""Write the street data the Mac app loads: named arrays in one gzip file.

Layout: b"PSTR", u32 count, then count records of (char name[12], u32 type, u32 rows, u32 columns,
u32 offset), then the arrays, each aligned to 8 bytes. src/street_pack.hpp reads the same layout.
"""

import gzip
import struct
from pathlib import Path

import numpy as np

TYPES = {"u1": 0, "i1": 1, "u2": 2, "i2": 3, "i4": 4, "u4": 5, "f4": 6, "i8": 7, "f8": 8}


def write(path, arrays):
    head, body, at = [], [], 8 + 28 * len(arrays)
    at += -at % 8
    for name, a in arrays.items():
        a = np.ascontiguousarray(a)
        a = a.reshape(len(a), -1) if a.ndim != 1 else a[:, None]
        kind = a.dtype.str[1:]
        data = a.astype("<" + kind).tobytes()
        assert len(name) <= 12, name
        head.append(struct.pack("<12sIIII", name.encode(), TYPES[kind], a.shape[0], a.shape[1], at))
        pad = -len(data) % 8
        body.append(data + b"\0" * pad)
        at += len(data) + pad
    raw = b"PSTR" + struct.pack("<I", len(arrays)) + b"".join(head)
    raw += b"\0" * (-len(raw) % 8) + b"".join(body)
    Path(path).write_bytes(gzip.compress(raw, 9, mtime=0))
    return len(raw), Path(path).stat().st_size


def text(strings):
    """A list of strings as one byte blob and its offsets."""
    raw = [s.encode() for s in strings]
    return np.frombuffer(b"".join(raw) or b"\0", "u1"), np.cumsum([0] + [len(r) for r in raw]).astype("i4")


def delta(grid):
    """Row-wise differences compress far better than the grid itself."""
    return np.diff(grid.astype("i4"), axis=1, prepend=0).astype("i2")

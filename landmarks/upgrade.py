"""Strip exactly the visitor geometry from the original, checksummed scene release."""

import hashlib
import sys
from pathlib import Path

BASE = Path(__file__).parent
RELEASE = "5e34b6cb949b00a07cc9b0ca63cd17afbfd542a433ebbfc477c2de7210a12bff"
CLEAN = "faa747a4cee4869a60fb86f0ecbe6df9aabc94ac78da25dd29bfb797a929f167"


def without_visitors(source: Path, destination: Path):
    # Each [first, end) pair was recorded at the mesh writer before and
    # after a group of visitor draws in the original seed 417062 bake.
    data = source.read_bytes()
    if hashlib.sha256(data).hexdigest() == RELEASE:
        chunks = []
        pos = 0
        for line in (BASE / "v1-visitors.txt").read_text().splitlines():
            start, end = (int(x) * 192 for x in line.split())
            chunks.append(data[pos:start])
            pos = end
        data = b"".join(chunks + [data[pos:]])
        if hashlib.sha256(data).hexdigest() != CLEAN:
            raise ValueError("Unexpected landmark upgrade digest")
    destination.write_bytes(data)


if __name__ == "__main__":
    without_visitors(Path(sys.argv[1]), Path(sys.argv[2]))

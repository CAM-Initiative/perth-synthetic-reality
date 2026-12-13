"""Check the WebGL payload and optionally compare its close-up with the native scene."""

import argparse
import gzip
from pathlib import Path

import numpy as np
from PIL import Image

ROOT = Path(__file__).resolve().parent


def verify(folder, native):
    # Same decode as the WebGL vertex shader, independent of exporter internals.
    with gzip.open(folder / "city.gz", "rb") as stream:
        mesh = np.frombuffer(stream.read(), dtype="<i2").reshape(-1, 3, 8)
    if not len(mesh) or not np.all(mesh[:, :, 3] == mesh[:, :1, 3]):
        raise ValueError("Empty scene or inconsistent per-triangle materials")
    tag = mesh[:, 0, 3]
    if not np.all(((tag & 15) <= 14) & (tag >= 0) & (tag < 32)):
        raise ValueError("Unrecognised material")
    civic = mesh[(tag & 16) != 0]
    xyz = civic[:, :, :3].astype(np.float32) / 256 + [-355, 80, 1456]
    for name, x, z, lo, hi in (
        ("Mill Point", -376, 1429, 136, 170),
        ("Mends", -334, 1483, 60, 92),
    ):
        near = (np.abs(xyz[:, :, 0] - x) < 26) & (np.abs(xyz[:, :, 2] - z) < 26)
        peak = xyz[:, :, 1][near].max(initial=0)
        if not lo < peak < hi:
            raise ValueError(f"{name} elevation {peak:.1f} m is outside the expected range")
    if native:
        source = np.memmap(native, "<f4", "r").reshape(-1, 3, 16)
        zone = (np.abs(source[:, :, 0] + 355) < 65).all(axis=1) & (
            np.abs(source[:, :, 2] - 1456) < 65
        ).all(axis=1)
        wanted = source[zone]
        np.testing.assert_array_equal(civic[:, :, 3] & 15, wanted[:, :, 3])
        np.testing.assert_allclose(xyz, wanted[:, :, :3], atol=1 / 512, rtol=0)
    for name, size in (("sky.jpg", (2048, 512)), ("ground.jpg", (2048, 2048))):
        with Image.open(folder / name) as texture:
            if texture.size != size:
                raise ValueError(f"Incorrect dimensions for {name}")
            texture.load()
    print(f"Verified {len(mesh):,} triangles, {len(civic):,} Civic Heart triangles, both textures.")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--folder", type=Path, default=ROOT)
    parser.add_argument("--native", type=Path, help="Path to the matching data/landmarks.bin")
    args = parser.parse_args()
    verify(args.folder, args.native)

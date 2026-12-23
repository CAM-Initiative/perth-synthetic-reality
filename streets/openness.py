"""Bake how much sky each street can see, so light in the canyons of the city falls off as it should.

Output: streets/openness.gz, RGBA8 on an 8 m grid: open share, lean east, lean south, clear height / 280 m.
"""

import pickle
import sys
from pathlib import Path

import cv2
import numba as nb
import numpy as np
from scipy import ndimage as nd

sys.path.insert(0, str(Path(__file__).parent))
from osm import X0, X1, Z0, Z1  # noqa: E402
from pack import write  # noqa: E402
from pack_ground import heights  # noqa: E402

FINE, CELL = 2.0, 8.0


@nb.njit(parallel=True, cache=True)
def bake(top, ground, cols, rows, ratio):
    out = np.zeros((rows, cols, 4), np.float32)
    H, W = top.shape
    for j in nb.prange(rows):
        for i in range(cols):
            y, x = int((j + .5) * ratio), int((i + .5) * ratio)
            g = ground[y, x] + 1.5
            share, ex, ez, clear, weight = 0.0, 0.0, 0.0, 0.0, 0.0
            for d in range(20):
                a = (d + .5) / 20 * 2 * np.pi
                dx, dz = np.cos(a), np.sin(a)
                best, high, s = 0.0, 0.0, 2.0
                while s < 110:
                    u, v = int(x + dx * s), int(y + dz * s)
                    if u < 0 or v < 0 or u >= W or v >= H:
                        break
                    t = (top[v, u] - g) / (s * 2.0)
                    if t > best:
                        best, high = t, top[v, u]
                    s += 1.0 + s * .05
                see = 1 / (1 + best * best)  # cos squared of the horizon angle
                share += see / 20
                ex += see * dx / 20
                ez += see * dz / 20
                w = 1 - see
                clear += high * w
                weight += w
            out[j, i, 0] = share
            out[j, i, 1] = ex
            out[j, i, 2] = ez
            out[j, i, 3] = clear / weight if weight > .02 else g
    return out


if __name__ == "__main__":
    build, data = Path(sys.argv[1]), Path(sys.argv[2])
    items = pickle.loads((build / "buildings.pkl").read_bytes())
    W, H = int((X1 - X0) / FINE), int((Z1 - Z0) / FINE)
    g = heights(build).astype("f4") / 128
    ground = cv2.resize(g[:-1, :-1], (W, H), interpolation=cv2.INTER_LINEAR)
    top = ground.copy()
    for q in sorted(items, key=lambda q: q["h"]):
        if q["kind"] == "canopy":
            continue
        ring = np.rint((q["rings"][0] - [X0, Z0]) / FINE * 16).astype(np.int32)
        cv2.fillPoly(top, [ring], float(q["base"] + q["h"]), shift=4)
    inside = top > ground + 2
    ratio = CELL / FINE
    cols, rows = int((X1 - X0) / CELL), int((Z1 - Z0) / CELL)
    out = bake(top, ground, cols, rows, ratio)
    # Cells inside a footprint take the value of the street beside them.
    mask = inside[(np.arange(rows) * ratio + ratio / 2).astype(int)][:, (np.arange(cols) * ratio + ratio / 2).astype(int)]
    near = nd.distance_transform_edt(mask, return_distances=False, return_indices=True)
    out = out[near[0], near[1]]
    out = nd.gaussian_filter(out, (.7, .7, 0))
    pack = np.stack([out[..., 0], out[..., 1] * .5 + .5, out[..., 2] * .5 + .5, out[..., 3] / 280], -1)
    raw = np.rint(np.clip(pack, 0, 1) * 255).astype("u1")
    size = write(data / "openness.gz", dict(grid=np.array([cols, rows], "i4"), open=raw.reshape(rows, cols * 4)))
    print(cols, rows, size, "bytes; open share in the core", out[170:200, 380:420, 0].mean().round(2))

"""Common city-space height sampler (x east, z south, y metres above Swan River)."""

from pathlib import Path
import numpy as np

EXTENT = 7800
CELL = 4
DEM = Path(__file__).with_name("height.npy")
HEIGHTS = np.load(DEM, mmap_mode="r") if DEM.exists() else None


def height(x, z):
    x, z = np.broadcast_arrays(np.asarray(x, float), np.asarray(z, float))
    if HEIGHTS is None:
        # Nominal foreshore levels until bake is available, useful for blockouts.
        return np.where(z < 0, 2.4 + np.clip((-z - 280) * 0.033, 0, 18), 2.1)
    f = np.clip((x + EXTENT) / CELL, 0, HEIGHTS.shape[1] - 1.0001)
    g = np.clip((z + EXTENT) / CELL, 0, HEIGHTS.shape[0] - 1.0001)
    i, j = f.astype(int), g.astype(int)
    u, v = f - i, g - j
    return ((1 - u) * HEIGHTS[j, i] + u * HEIGHTS[j, i + 1]) * (1 - v) + (
        (1 - u) * HEIGHTS[j + 1, i] + u * HEIGHTS[j + 1, i + 1]
    ) * v


def narrows_height(x, z):
    """Deck elevation on Kwinana Freeway / Mandurah rail at the Narrows."""
    u = np.clip((np.asarray(z) - 189) / 359, 0, 1)
    return 3.8 + 4.6 * 4 * u * (1 - u)

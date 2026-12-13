"""Turn a CC0 HDR panorama into a sun-aligned, half-float upper hemisphere."""

from pathlib import Path
import sys
import cv2
import numpy as np

name = sys.argv[1] if len(sys.argv) > 1 else "sunset"
sky = cv2.imread(f"build/{name}.hdr", cv2.IMREAD_UNCHANGED)[:, :, ::-1]
h, w = sky.shape[:2]
assert (w, h) == (8192, 4096)
sun_y, sun_x = np.unravel_index(sky[:, :, 1].argmax(), (h, w))
print(w, h, "solar pixel", sun_x, sun_y, "elevation", 90 - 180 * sun_y / h)
sky = np.roll(sky[: h // 2 + 3], w // 2 - sun_x, axis=1)
sky *= 0.49 / np.median(sky[h // 3 : h // 2, :, 1])
# Redistribute the lowest elevations to align the captured and analytic sun.
source_altitude = 90 - 180 * sun_y / h
angles = (h / 2 - np.arange(len(sky))) * 180 / h
target = 8.794
mapped = np.interp(angles, [-1, 0, target, 36, 90], [-1, 0, source_altitude, 36, 90])
index = np.clip((90 - mapped) * h / 180, 0, len(sky) - 1)
out = np.memmap("data/sky.rgba16", dtype="<f2", mode="w+", shape=(*sky.shape[:2], 4))
for j, x in enumerate(index):
    lo = int(x)
    hi = min(lo + 1, len(sky) - 1)
    row = sky[lo] * (1 - (x - lo)) + sky[hi] * (x - lo)
    out[j, :, :3] = np.minimum(24, row)
    out[j, :, 3] = 1
out.flush()

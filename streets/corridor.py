"""The strip along the foreshore whose road, paths and verges are modelled by hand in src/motor_*.hpp.

Everything outside it comes from ground.py. Input: the triangle dumps listed below, taken from the
drive scene by build/native. Output: streets/corridor.json, one list of rings per polygon.
"""

import json
import pickle
import sys
from pathlib import Path

import numpy as np
import shapely
from shapely.geometry import LineString, box

if __name__ == "__main__":
    big, road = pickle.loads(Path(sys.argv[1]).read_bytes())
    route = LineString(np.fromfile(sys.argv[2], "f4").reshape(-1, 2))
    # The city blocks of The Esplanade and William Street use the general streets.
    city = box(-400, -520, 700, -178)
    keep = shapely.union_all([big.difference(city), road.difference(city).intersection(route.buffer(17))])
    keep = keep.buffer(1.6, join_style="mitre").buffer(-1.6, join_style="mitre")
    out = []
    for q in shapely.get_parts(keep):
        if q.area < 60:
            continue
        q = shapely.set_precision(q.simplify(.12), .01)
        out.append([[[round(x, 2), round(z, 2)] for x, z in r.coords[:-1]] for r in (q.exterior, *[h for h in q.interiors if shapely.Polygon(h).area > 6])])
    Path(sys.argv[3]).write_text(json.dumps(out, separators=(",", ":")))
    print(len(out), "polygons", round(keep.area), "m2")

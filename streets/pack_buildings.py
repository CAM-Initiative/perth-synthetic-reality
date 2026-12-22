"""Write streets/buildings.gz: footprints, heights, uses, wall flags, roof wings and shop names.

Usage: python streets/pack_buildings.py build/streets streets
"""

import json
import pickle
import re
import sys
from pathlib import Path

import mapbox_earcut as earcut
import numpy as np

sys.path.insert(0, str(Path(__file__).parent))
from buildings import K, ROOFS  # noqa: E402
from pack import text, write  # noqa: E402

if __name__ == "__main__":
    build, out = Path(sys.argv[1]), Path(sys.argv[2])
    items = pickle.loads((build / "buildings.pkl").read_bytes())
    kept = set(json.loads((Path(__file__).parent / "kept.json").read_text()))
    # Named facades by their place in the table that the app compiles in.
    table = (Path(__file__).parents[1] / "src/street_styles.hpp").read_text()
    style = {n: i for i, n in enumerate(re.findall(r'\.name = "(\w+)"', table))}
    # Neighbours in the file are neighbours on the ground, so culling blocks stay small.
    items.sort(key=lambda q: (int((q["z"] + 2200) // 128), int((q["x"] + 3200) // 128), q["id"]))
    meta, size, rings, points, flags, wings, roof, roofs = [], [], [], [], [], [], [], []
    for q in items:
        meta.append((K[q["kind"]], ROOFS[q["roof"]], len(q["rings"]), len(q["wings"]), min(q["floors"], 255), q["seed"], style[q["own"]["style"]] if "style" in q["own"] else 255,
                     int(q["urban"]) | 2 * int(q["id"] in kept) | 4 * int(q["own"].get("custom", False)) | 8 * int(q["own"].get("slate", False))))
        size.append((q["base"], q["high"], q["h"], q["low"]))
        for r in q["rings"]:
            rings.append(len(r) - 1)
            points.append(np.rint(r[:-1] * 50).astype("i4"))
        flags += q["flags"]
        flat = np.vstack([r[:-1] for r in q["rings"]])
        ends = np.cumsum([len(r) - 1 for r in q["rings"]]).astype("u4")
        t = np.asarray(earcut.triangulate_float64(flat, ends)).reshape(-1, 3)
        roofs.append(len(t))
        roof.append(t.astype("u2"))
        wings += [tuple(w) for w in q["wings"]]
    place = {q["id"]: i for i, q in enumerate(items)}
    shops = [s for s in json.loads((build / "shops.json").read_text()) if s["b"] in place]
    uses = sorted({s["u"] for s in shops})
    blob, at = text([s["n"] for s in shops])
    name, nat = text([q["name"] if q["urban"] or q["area"] > 500 else "" for q in items])
    raw, packed = write(out / "buildings.gz", dict(
        id=np.array([q["id"] for q in items], "i8"), meta=np.array(meta, "u1"), size=np.array(size, "f4"),
        ring=np.array(rings, "u2"), point=np.vstack(points), flag=np.array(flags, "u1"), wing=np.array(wings, "f4"),
        roofs=np.array(roofs, "u2"), roof=np.vstack(roof),
        name=name, nameat=nat, shop=np.array([(place[s["b"]], s["e"], round(s["at"] * 100), uses.index(s["u"])) for s in shops], "i4"),
        shopname=blob, shopat=at))
    print(len(items), "buildings", len(kept), "kept", len(shops), "shops", uses, raw, packed)

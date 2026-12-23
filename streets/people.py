"""Pack pedestrians for the street mode: streets/people.gz with their shapes and movements, and
streets/people-cloth.gz and streets/people-skin.gz with their pictures (see people_maps.py).

Input: avatars and clips from the Microsoft Rocketbox library (MIT licence), as FBX and TGA files:
SRC/src/<avatar>/*.fbx|*.tga, SRC/clips/*.fbx and SRC/list.txt with one "F|M path/<avatar>" per line.
Needs Blender's Python module and Embree: pip install bpy embreex trimesh. Usage: python streets/people.py SRC streets
"""

import sys
from pathlib import Path

import bpy
import bmesh  # comes with bpy
import numpy as np
import trimesh
from trimesh.ray.ray_pyembree import RayMeshIntersector

sys.path.insert(0, str(Path(__file__).parent))
from pack import text, write  # noqa: E402
from people_maps import maps  # noqa: E402

# Joints kept for street distances. Faces follow the head, and fingers bend in two joints.
JOINTS = ["Pelvis", "Spine", "Spine1", "Spine2", "Neck", "Head"] + [f"{s} {j}" for s in "LR" for j in (
    "Clavicle", "UpperArm", "Forearm", "Hand", "Finger2", "Finger21", "Thigh", "Calf", "Foot", "Toe0")]
PARENT = [-1, 0, 1, 2, 3, 4, 3, 6, 7, 8, 9, 10, 0, 12, 13, 14, 3, 16, 17, 18, 19, 20, 0, 22, 23, 24]
CLIPS = ["walk_neutral", "walk_neutral_01", "walk_fast_01", "run_neutral", "idle_breathe_01", "idle_waiting_01", "idle_look_around_01",
         "cell_phone_textmessage", "gestic_talk_neutral_02", "gestic_talk_relaxed_01", "sit_chair_idle_neutral_01", "cell_phone_talk_02"]
MOVING = 4       # the first clips travel
SLOW = 12        # frames a second kept for the rest
LEVELS = (1.0, .24, .065)  # share of triangles in each level of detail
SWAP = np.array([[-1, 0, 0], [0, 0, 1], [0, 1, 0]], float)  # Blender's axes to the scene's


def load(path):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.import_scene.fbx(filepath=str(path))
    arm = next(o for o in bpy.data.objects if o.type == "ARMATURE")
    return arm


def rotation(m):
    m = np.array(m)[:3, :3]
    return m / np.linalg.norm(m, axis=0)


def facing(left, right):
    """Turn about the vertical that brings a figure round to face -y, from its hip joints."""
    across = np.asarray(left) - np.asarray(right)
    a = np.arctan2(across[1], across[0])  # a figure facing -y has its left hip towards +x
    c, s = np.cos(-a), np.sin(-a)
    return np.array([[c, -s, 0], [s, c, 0], [0, 0, 1]])


def quaternion(m):
    t = np.trace(m)
    if t > 0:
        s = np.sqrt(t + 1) * 2
        q = [(m[2, 1] - m[1, 2]) / s, (m[0, 2] - m[2, 0]) / s, (m[1, 0] - m[0, 1]) / s, s / 4]
    else:
        i = int(np.argmax(np.diag(m)))
        j, k = (i + 1) % 3, (i + 2) % 3
        s = np.sqrt(max(1e-12, 1 + m[i, i] - m[j, j] - m[k, k])) * 2
        q = [0, 0, 0, (m[k, j] - m[j, k]) / s]
        q[i], q[j], q[k] = s / 4, (m[j, i] + m[i, j]) / s, (m[k, i] + m[i, k]) / s
    return np.array(q) / np.linalg.norm(q)


def joint_of(name):
    """Reduced joint that a bone's weights go to."""
    n = name.replace("Bip01 ", "")
    if n in JOINTS:
        return JOINTS.index(n)
    side = n[0] if n[:2] in ("L ", "R ") else ""
    if "Finger" in n and side:
        k = n.split("Finger")[1]
        if k[0] == "0":
            return JOINTS.index(f"{side} Hand")
        return JOINTS.index(f"{side} Finger2{'1' if len(k) > 1 else ''}")
    if side and "Toe" in n:
        return JOINTS.index(f"{side} Toe0")
    return JOINTS.index("Head") if "Nub" not in n or "Head" in n else JOINTS.index("Head")


def clip(path, moving):
    arm = load(path)
    scene = bpy.context.scene
    action = arm.animation_data.action
    a, b = (int(round(v)) for v in action.frame_range)
    step = 1 if moving else 30 / SLOW
    frames = np.arange(a, b + (0 if moving else 1e-6), step)
    names = ["Bip01 " + j for j in JOINTS]
    R, P, feet = [], [], []
    for f in frames:
        scene.frame_set(int(f), subframe=float(f - int(f)))
        w = arm.matrix_world
        m = {n: np.array(w @ arm.pose.bones[n].matrix) for n in names}
        R.append([rotation(m[n]) for n in names])
        P.append([m[n][:3, 3] for n in names])
    R, P = np.array(R), np.array(P)
    turn = facing(P[:, JOINTS.index("L Thigh")].mean(0), P[:, JOINTS.index("R Thigh")].mean(0))
    R = SWAP @ turn @ R
    P = P @ turn.T @ SWAP.T
    speed = 0.0
    if moving:
        # Stride speed: how fast the planted foot slides back under the body.
        t = np.arange(len(frames)) / 30
        body = P[:, 0]
        back = []
        for s in "LR":
            q = P[:, JOINTS.index(f"{s} Toe0")]
            v = np.gradient(q[:, 2] - body[:, 2], 1 / 30)
            back.append(v[q[:, 1] < q[:, 1].min() + .012])
        speed = float(np.median(np.concatenate(back)))
        drift = np.polyfit(t, body[:, [0, 2]], 1)[0]
        P[:, :, [0, 2]] -= (t[:, None] * drift)[:, None]
    pelvis = P[:, 0].copy()
    pelvis[:, [0, 2]] -= pelvis[:, [0, 2]].mean(0)
    q = np.array([[quaternion(m) for m in f] for f in R])
    # Keep neighbouring frames on the same side of the hypersphere for clean blending.
    for i in range(1, len(q)):
        flip = (q[i] * q[i - 1]).sum(-1) < 0
        q[i][flip] *= -1
    ankle = P[:, [JOINTS.index("L Foot"), JOINTS.index("R Foot")], 1].min()
    print(path.name, len(q), "frames, speed", round(speed, 2), "pelvis", pelvis[:, 1].mean().round(3), "ankle", ankle.round(3))
    return q, pelvis, speed, 30.0 if moving else float(SLOW)


def daylight(level, solid):
    """How much of the sky each corner sees past the rest of the body, from 0 to 1."""
    key = np.round(np.hstack([level["p"] * 2000, level["n"] * 8])).astype(int)
    _, first, back = np.unique(key, axis=0, return_index=True, return_inverse=True)
    p, n = level["p"][first], level["n"][first]
    lift = np.where(level["k"][first] == 3, .0004, .004)[:, None]  # eyes lie close behind their lids
    rng = np.random.default_rng(5)
    side = np.cross(n, np.where(np.abs(n[:, 1:2]) < .9, [[0, 1, 0]], [[1, 0, 0]]))
    side /= np.linalg.norm(side, axis=1, keepdims=True)
    other = np.cross(n, side)
    seen, rays = np.zeros(len(p)), 160
    for k in range(rays):
        a, r = 2 * np.pi * (k * .618034 + rng.random(len(p)) * .1), np.sqrt((k + rng.random(len(p))) / rays)
        d = side * (np.cos(a) * r)[:, None] + other * (np.sin(a) * r)[:, None] + n * np.sqrt(np.maximum(1 - r * r, 1e-4))[:, None]
        # Skin close by blocks the light. What is far away hardly does.
        at, ray, _ = solid.intersects_location(p + n * lift, d, multiple_hits=False)
        far = np.full(len(p), 9.0)
        far[ray] = np.linalg.norm(at - (p + n * lift)[ray], axis=1)
        seen += np.clip(far / .55, 0, 1) ** .6
    return (seen / rays)[back.ravel()]


def undercover(mesh, kinds):
    """Drop the faces that the rest of the body hides from every side, such as the linings of jackets. They would show
    through once a coarser level of detail, or a rounder one, moves the cloth above them."""
    data = mesh.data
    data.calc_loop_triangles()
    world = np.array(mesh.matrix_world)
    at = np.array([v.co for v in data.vertices]) @ world[:3, :3].T + world[:3, 3]
    kind = np.array([kinds[t.material_index] for t in data.loop_triangles])
    face = np.array([t.polygon_index for t in data.loop_triangles])[kind != 2]
    q = at[np.array([t.vertices for t in data.loop_triangles])[kind != 2]]
    solid = RayMeshIntersector(trimesh.Trimesh(q.reshape(-1, 3), np.arange(len(q) * 3).reshape(-1, 3), process=False))
    n = np.cross(q[:, 1] - q[:, 0], q[:, 2] - q[:, 0])
    n /= np.linalg.norm(n, axis=1, keepdims=True) + 1e-12
    middle = q.mean(1)
    k = np.arange(96)
    up, a = 1 - (2 * k + 1) / 96, k * 2.399963
    way = np.c_[np.cos(a) * np.sqrt(1 - up * up), np.sin(a) * np.sqrt(1 - up * up), up]
    seen = np.zeros(len(q), bool)
    for spot in (middle, *(middle * .25 + q[:, i] * .75 for i in range(3))):
        for d in way:
            todo = np.flatnonzero(~seen)
            side = np.where(n[todo] @ d < 0, -1, 1)[:, None]
            seen[todo] = ~solid.intersects_any(spot[todo] + n[todo] * side * .0002, np.repeat(d[None], len(todo), 0))
    hidden = np.setdiff1d(face, face[seen])
    b = bmesh.new()
    b.from_mesh(data)
    b.faces.ensure_lookup_table()
    bmesh.ops.delete(b, geom=[b.faces[i] for i in hidden], context="FACES")
    b.to_mesh(data)
    b.free()
    return len(hidden)


def grain(p, n, uv, at):
    """Which way the pictures run at each corner: the turn of their right-hand direction about the normal, as 0 to 255,
    and whether they are mirrored there. Corners that share a vertex and a place on the map share the direction."""
    q, t = p.reshape(-1, 3, 3), uv.reshape(-1, 3, 2) * [1, -1]
    a, b, s, r = q[:, 1] - q[:, 0], q[:, 2] - q[:, 0], t[:, 1] - t[:, 0], t[:, 2] - t[:, 0]
    det = s[:, 0] * r[:, 1] - r[:, 0] * s[:, 1]
    k = np.sign(det)[:, None]
    right, down = (a * r[:, 1:] - b * s[:, 1:]) * k, (b * s[:, :1] - a * r[:, :1]) * k  # weighed by area
    _, where = np.unique(np.hstack([at[:, None], np.round(uv * 2048)]).astype(int), axis=0, return_inverse=True)
    where = where.ravel()
    sums = np.zeros((2, where.max() + 1, 3))
    for i, v in enumerate((right, down)):
        np.add.at(sums[i], where, np.repeat(v, 3, 0))
    right, down = sums[0][where], sums[1][where]
    side = np.cross(n, np.where(np.abs(n[:, 1:2]) < .9, [[0, 1, 0]], [[1, 0, 0]]))
    side /= np.linalg.norm(side, axis=1, keepdims=True) + 1e-9
    other = np.cross(n, side)
    turn = np.arctan2((right * other).sum(1), (right * side).sum(1))
    return np.round(turn / (2 * np.pi) * 256).astype(int) % 256, (np.cross(n, right) * down).sum(1) < 0


def avatar(folder):
    arm = load(next(folder.glob("*.fbx")))
    mesh = max((o for o in bpy.data.objects if o.type == "MESH"), key=lambda o: len(o.data.polygons))
    w = arm.matrix_world
    bones = {j: np.array(w @ arm.data.bones["Bip01 " + j].matrix_local) for j in JOINTS}
    turn = facing(bones["L Thigh"][:3, 3], bones["R Thigh"][:3, 3])
    place = np.array([SWAP @ turn @ bones[j][:3, 3] for j in JOINTS])
    bind = np.array([quaternion(SWAP @ turn @ rotation(bones[j])) for j in JOINTS])
    slot = [joint_of(g.name) for g in mesh.vertex_groups]
    kinds = [2 if "opacity" in m.name else 6 if "helmet" in m.name else 1 if "head" in m.name else 0 for m in mesh.data.materials]
    hidden = undercover(mesh, kinds)
    levels = []
    for share in LEVELS:
        mods = []
        if share < 1:
            d = mesh.modifiers.new("less", "DECIMATE")
            d.ratio = share
            mods.append(d)
            for m in mesh.modifiers:  # decimate the bind pose, not a posed copy
                if m.type == "ARMATURE":
                    m.show_viewport = False
        else:
            for m in mesh.modifiers:
                if m.type == "ARMATURE":
                    m.show_viewport = False
        g = bpy.context.evaluated_depsgraph_get()
        e = mesh.evaluated_get(g)
        d = e.to_mesh()
        d.calc_loop_triangles()
        world = np.array(mesh.matrix_world)
        co = np.array([v.co for v in d.vertices]) @ world[:3, :3].T + world[:3, 3]
        co = co @ turn.T @ SWAP.T
        flat = np.linalg.inv(world[:3, :3]).T
        nor = np.array([v.normal for v in d.vertices]) @ flat.T @ turn.T @ SWAP.T
        nor /= np.linalg.norm(nor, axis=1, keepdims=True) + 1e-9
        joint, weight = np.zeros((len(co), 4), "u1"), np.zeros((len(co), 4))
        for i, v in enumerate(d.vertices):
            sums = {}
            for x in v.groups:
                sums[slot[x.group]] = sums.get(slot[x.group], 0) + x.weight
            top = sorted(sums.items(), key=lambda t: -t[1])[:4] or [(0, 1)]
            total = sum(t[1] for t in top) or 1
            for k, (j, x) in enumerate(top):
                joint[i, k], weight[i, k] = j, x / total
        uv = d.uv_layers.active.data
        rows = []
        for t in d.loop_triangles:
            k = kinds[t.material_index] if t.material_index < len(kinds) else 0
            if k == 2 and share < .1:
                continue
            for l, v in zip(t.loops, t.vertices):
                rows.append((v, uv[l].uv[0], uv[l].uv[1], k))
        rows = np.array(rows)
        idx = rows[:, 0].astype(int)
        # All heads keep their eyes in one place on the map. A scarf round the head is cloth, not hair, and so are its tassels.
        part, u, v = rows[:, 3], rows[:, 1] % 1, 1 - rows[:, 2] % 1
        eye = (part == 1) & (np.hypot(u - .262, v - .930) < .072)
        if folder.name in SCARVES:
            part[(part == 1) | (part == 2)] += 3
        part[eye] = 3
        p, n = co[idx], nor[idx].copy()
        # Loose hair hangs in flat cards. Lit as part of a round head, they don't show.
        if share == 1:
            face = p[part == 1] if (part == 1).any() else p[part == 4]
            middle = np.array([0, face[:, 1].max() - .125, face[face[:, 1] > face[:, 1].max() - .2][:, 2].mean()])
        card = part == 2
        out_ = p[card] - middle
        out_ /= np.linalg.norm(out_, axis=1, keepdims=True) + 1e-9
        side = np.where((n[card] * out_).sum(1, keepdims=True) < 0, -1, 1)
        n[card] = n[card] * side * .45 + out_ * .55
        n[card] /= np.linalg.norm(n[card], axis=1, keepdims=True) + 1e-9
        way, mirrored = grain(p, np.round(n * 127) / 127, rows[:, 1:3], idx)  # as the shader will know it
        levels.append(dict(p=p, n=n, uv=rows[:, 1:3], k=part, j=joint[idx], w=weight[idx], turn=way, mirrored=mirrored))
        if share == 1:
            firm = levels[0]["p"][part != 2].reshape(-1, 3)
            solid = RayMeshIntersector(trimesh.Trimesh(firm, np.arange(len(firm)).reshape(-1, 3), process=False))
        levels[-1]["sky"] = daylight(levels[-1], solid)
        e.to_mesh_clear()
        for m in mods:
            mesh.modifiers.remove(m)
    print(folder.name, [len(l["p"]) // 3 for l in levels], "hidden", hidden, "height", round(float(levels[0]["p"][:, 1].max()), 2))
    return bind, place, levels


# Where the parts lie on a person's pictures, in shares of their width and height: clothes on the left of the page,
# head and eyes on the right, and loose hair on a picture of its own.
SCARVES = ("Female_Adult_06",)
CELLS = {0: (0, .5), 1: (.5, .5), 2: (0, 1), 3: (.5, .5), 4: (.5, .5), 5: (0, 1), 6: (0, 1)}
EDGE = 1.5 / 1024


if __name__ == "__main__":
    src, out = Path(sys.argv[1]), Path(sys.argv[2])
    people = [l.split() for l in (src / "list.txt").read_text().splitlines() if l.strip()]
    quats, hips, clips = [], [], []
    start = 0
    for g in "MF":
        for i, c in enumerate(CLIPS):
            q, p, speed, rate = clip(src / "clips" / f"{g.lower()}_{c}.fbx", i < MOVING)
            quats.append(q)
            hips.append(p)
            clips.append((start, len(q), speed, rate))
            start += len(q)
    quats, hips = np.concatenate(quats), np.concatenate(hips)
    verts, ranges, binds, places, names = [], [], [], [], []
    cloth, skin = [], []
    at = 0
    for i, (g, path) in enumerate(people):
        folder = src / "src" / Path(path).name
        bind, place, levels = avatar(folder)
        binds.append(bind)
        places.append(place)
        names.append(folder.name)
        for l in levels:
            u = l["uv"].copy()
            u[:, 1] = 1 - u[:, 1]
            u -= np.floor(u.clip(-4, 4) - 1e-7) * ((u < 0) | (u > 1))
            u = EDGE + u * (1 - 2 * EDGE)
            for k, (x, w) in CELLS.items():
                m = l["k"] == k
                u[m, 0] = x + u[m, 0] * w
            n = len(l["p"])
            v = np.zeros(n, [("p", "<i2", 3), ("k", "<i2"), ("n", "i1", 3), ("z", "i1"), ("uv", "<u2", 2), ("j", "u1", 4), ("w", "u1", 4)])
            v["p"] = np.round(l["p"] * 10000)
            v["k"] = (l["k"].astype(int) + 8 * l["mirrored"] + 256 * l["turn"]).astype("u2").view("i2")
            v["n"] = np.round(l["n"] * 127)
            v["z"] = np.round(l["sky"] * 127)
            v["uv"] = np.round(u.clip(0, 1) * 65535)
            v["j"] = l["j"]
            w = np.round(l["w"] * 255)
            w[:, 0] += 255 - w.sum(1)
            v["w"] = w
            verts.append(v.tobytes())
            ranges.append((at, n))
            at += n
        first, *rest = maps(folder, folder.name in SCARVES)[0]
        cloth.append(first)
        skin += rest
    blob, off = text(names)
    raw = np.frombuffer(b"".join(verts), "u1").reshape(-1, 24)
    size = write(out / "people.gz", dict(
        clip=np.array([c[:2] for c in clips], "i4"), rate=np.array([c[2:] for c in clips], "f4"), quat=np.round(quats * 32767).astype("i2").reshape(-1, 4),
        hip=hips.astype("f4"), parent=np.array(PARENT, "i4"), bind=np.array(binds, "f4").reshape(-1, 4), place=np.array(places, "f4").reshape(-1, 3),
        range=np.array(ranges, "i4"), vert=raw, woman=np.array([g == "F" for g, _ in people], "i4"), name=blob, nameat=off))
    for name, pictures in (("cloth", cloth), ("skin", skin)):
        blob = dict(jpeg=np.frombuffer(b"".join(pictures), "u1"), at=np.cumsum([0] + [len(p) for p in pictures]).astype("i4"))
        print(name, write(out / f"people-{name}.gz", blob))
    print(len(people), "people", at // 3, "triangles", len(quats), "frames", size)

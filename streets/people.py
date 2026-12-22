"""Pack pedestrians for the street mode: streets/people.gz and its two texture stacks.

Input: avatars and clips from the Microsoft Rocketbox library (MIT licence), as FBX and TGA files:
SRC/src/<avatar>/*.fbx|*.tga, SRC/clips/*.fbx and SRC/list.txt with one "F|M path/<avatar>" per line.
Needs Blender's Python module: pip install bpy. Usage: python streets/people.py SRC streets
"""

import sys
from pathlib import Path

import bpy
import numpy as np
from PIL import Image

sys.path.insert(0, str(Path(__file__).parent))
from pack import text, write  # noqa: E402

# Joints kept for street distances. Faces follow the head, and fingers bend in two joints.
JOINTS = ["Pelvis", "Spine", "Spine1", "Spine2", "Neck", "Head"] + [f"{s} {j}" for s in "LR" for j in (
    "Clavicle", "UpperArm", "Forearm", "Hand", "Finger2", "Finger21", "Thigh", "Calf", "Foot", "Toe0")]
PARENT = [-1, 0, 1, 2, 3, 4, 3, 6, 7, 8, 9, 10, 0, 12, 13, 14, 3, 16, 17, 18, 19, 20, 0, 22, 23, 24]
CLIPS = ["walk_neutral", "walk_neutral_01", "walk_fast_01", "run_neutral", "idle_breathe_01", "idle_waiting_01", "idle_look_around_01",
         "cell_phone_textmessage", "gestic_talk_neutral_02", "gestic_talk_relaxed_01", "sit_chair_idle_neutral_01", "cell_phone_talk_02"]
MOVING = 4       # the first clips travel
SLOW = 12        # frames a second kept for the rest
LEVELS = (1.0, .20, .055)  # share of triangles in each level of detail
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


def avatar(folder):
    arm = load(next(folder.glob("*.fbx")))
    mesh = max((o for o in bpy.data.objects if o.type == "MESH"), key=lambda o: len(o.data.polygons))
    w = arm.matrix_world
    bones = {j: np.array(w @ arm.data.bones["Bip01 " + j].matrix_local) for j in JOINTS}
    turn = facing(bones["L Thigh"][:3, 3], bones["R Thigh"][:3, 3])
    place = np.array([SWAP @ turn @ bones[j][:3, 3] for j in JOINTS])
    bind = np.array([quaternion(SWAP @ turn @ rotation(bones[j])) for j in JOINTS])
    slot = [joint_of(g.name) for g in mesh.vertex_groups]
    kinds = [2 if "opacity" in m.name else 1 if "head" in m.name else 0 for m in mesh.data.materials]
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
        levels.append(dict(p=co[idx], n=nor[idx], uv=rows[:, 1:3], k=rows[:, 3], j=joint[idx], w=weight[idx]))
        e.to_mesh_clear()
        for m in mods:
            mesh.modifiers.remove(m)
    print(folder.name, [len(l["p"]) // 3 for l in levels], "height", round(float(levels[0]["p"][:, 1].max()), 2))
    return bind, place, levels


# One 1152 x 768 page per person: body on the left, head and hair cards on the right.
PAGE = (1152, 768)
CELLS = [(0, 0, 768, 768), (768, 0, 384, 384), (768, 384, 384, 384)]


def page(folder):
    colour, alpha = Image.new("RGB", PAGE, (90, 70, 60)), Image.new("L", (384, 384), 255)
    for k, name in enumerate(("body", "head", "opacity")):
        f = next(folder.glob(f"*_{name}_color.tga"), None)
        if not f:
            continue
        im = Image.open(f)
        x, y, w, h = CELLS[k]
        if k == 2:
            im = im.convert("RGBA")
            a = im.getchannel("A").resize((w, h), Image.LANCZOS)
            alpha.paste(a)
            # Spread the strands' colour under the clear parts so edges stay clean.
            c = np.asarray(im.resize((w, h), Image.LANCZOS)).astype(float)
            m = c[..., 3:] / 255
            mean = (c[..., :3] * m).sum((0, 1)) / max(1e-3, m.sum())
            im = Image.fromarray((c[..., :3] * m + mean * (1 - m)).astype("u1"))
        else:
            im = im.convert("RGB").resize((w, h), Image.LANCZOS)
        colour.paste(im, (x, y))
    return colour, alpha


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
    sheet, mask = Image.new("RGB", (PAGE[0], PAGE[1] * len(people))), Image.new("L", (384, 384 * len(people)))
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
            for k, (x, y, w, h) in enumerate(CELLS):
                m = l["k"] == k
                inset = 1.5
                u[m, 0] = (x + inset + u[m, 0] * (w - 2 * inset)) / PAGE[0]
                u[m, 1] = (y + inset + u[m, 1] * (h - 2 * inset)) / PAGE[1]
            n = len(l["p"])
            v = np.zeros(n, [("p", "<i2", 3), ("k", "<i2"), ("n", "i1", 3), ("z", "i1"), ("uv", "<u2", 2), ("j", "u1", 4), ("w", "u1", 4)])
            v["p"] = np.round(l["p"] * 10000)
            v["k"] = l["k"]
            v["n"] = np.round(l["n"] * 127)
            v["uv"] = np.round(u.clip(0, 1) * 65535)
            v["j"] = l["j"]
            w = np.round(l["w"] * 255)
            w[:, 0] += 255 - w.sum(1)
            v["w"] = w
            verts.append(v.tobytes())
            ranges.append((at, n))
            at += n
        c, a = page(folder)
        sheet.paste(c, (0, PAGE[1] * i))
        mask.paste(a, (0, 384 * i))
    blob, off = text(names)
    raw = np.frombuffer(b"".join(verts), "u1").reshape(-1, 24)
    size = write(out / "people.gz", dict(
        clip=np.array([c[:2] for c in clips], "i4"), rate=np.array([c[2:] for c in clips], "f4"), quat=np.round(quats * 32767).astype("i2").reshape(-1, 4),
        hip=hips.astype("f4"), parent=np.array(PARENT, "i4"), bind=np.array(binds, "f4").reshape(-1, 4), place=np.array(places, "f4").reshape(-1, 3),
        range=np.array(ranges, "i4"), vert=raw, woman=np.array([g == "F" for g, _ in people], "i4"), name=blob, nameat=off))
    sheet.save(out / "people-colour.jpg", quality=86, subsampling=0)
    mask.save(out / "people-cut.jpg", quality=88)
    print(len(people), "people", at // 3, "triangles", len(quats), "frames", size)

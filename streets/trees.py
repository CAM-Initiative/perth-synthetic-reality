"""Grow the trees of the street mode: streets/trees.gz and the two halves of its leaf atlas.

Twelve kinds stand in for the species of Perth's streets and parks. Branches come from space colonisation
inside a crown of the right habit, leaves are cards cut from drawn sprays, and the farthest level is a
picture of the same tree. src/street_trees.hpp plants them. Usage: python streets/trees.py streets
"""

import math
import sys
from pathlib import Path

import cairocffi as cairo
import cv2
import numpy as np
from scipy.spatial import cKDTree

sys.path.insert(0, str(Path(__file__).parent))
from pack import write  # noqa: E402

N = 512           # pixels in a layer of the atlas
VARIANTS = 2

# height, crown radius, clear trunk (share of height), trunk radius, habit, bark, cards, card size, droop, density
KINDS = {
    "plane": (11.0, 5.2, .24, .20, "dome", 0, 1500, (.62, .62), .10, .60),
    "lemon gum": (17.0, 5.6, .36, .24, "airy", 1, 1500, (.56, .82), .80, .42),
    "rough gum": (13.0, 6.2, .24, .32, "airy", 2, 1600, (.56, .78), .62, .46),
    "jacaranda": (8.5, 5.4, .22, .17, "vase", 4, 1300, (.66, .66), .22, .50),
    "brush box": (9.0, 3.9, .22, .19, "dome", 2, 1500, (.50, .50), .05, .70),
    "fig": (13.0, 8.6, .15, .62, "umbrella", 4, 1900, (.80, .80), .08, .75),
    "paperbark": (8.5, 3.0, .24, .26, "column", 3, 1250, (.46, .54), .15, .55),
    "peppermint": (8.0, 4.4, .22, .25, "dome", 2, 1400, (.42, .92), 1.0, .55),
    "sheoak": (10.0, 3.0, .20, .17, "cone", 2, 1250, (.46, .84), .66, .45),
    "banksia": (5.4, 2.7, .24, .15, "dome", 2, 820, (.48, .48), .05, .50),
    "shrub": (2.5, 1.5, .06, .05, "bush", 4, 620, (.36, .36), .02, .60),
    "grass tree": (1.9, 1.0, .45, .16, "tuft", 5, 150, (.34, .95), 0, 1.0),
}
NAMES = list(KINDS)


def unit(v):
    v = np.asarray(v, float)
    return v / max(1e-9, np.linalg.norm(v))


def rows(v):
    return v / np.maximum(np.linalg.norm(v, axis=1, keepdims=True), 1e-9)


# Sprays of leaves, drawn base down ------------------------------------------------------------------------------------
def leaf(ctx, x, y, angle, length, width, colour, rng, shape="oval", rib=.55):
    ctx.save()
    ctx.translate(x, y)
    ctx.rotate(angle)
    if shape == "oval":
        ctx.move_to(0, 0)
        ctx.curve_to(width * .75, -length * .22, width * .62, -length * .72, 0, -length)
        ctx.curve_to(-width * .62, -length * .72, -width * .75, -length * .22, 0, 0)
    elif shape == "sickle":
        b = width * rng.uniform(.6, 1.6) * rng.choice([-1, 1])
        ctx.move_to(0, 0)
        ctx.curve_to(width * .6 + b, -length * .25, width * .5 + b, -length * .7, 0, -length)
        ctx.curve_to(-width * .3 + b, -length * .7, -width * .4 + b, -length * .25, 0, 0)
    elif shape == "maple":
        pts = []
        for k, (a, r) in enumerate([(-150, .30), (-118, .74), (-88, .42), (-58, .92), (-28, .46), (0, 1.0), (28, .46), (58, .92), (88, .42), (118, .74), (150, .30)]):
            t = math.radians(a + rng.uniform(-5, 5))
            pts.append((math.sin(t) * r * width, -length * .42 - math.cos(t) * r * length * .56))
        ctx.move_to(0, -length * .06)
        for (px, py), (qx, qy) in zip(pts, pts[1:] + [(0, -length * .06)]):
            ctx.line_to(px, py)
            ctx.line_to((px + qx) / 2, (py + qy) / 2)
        ctx.close_path()
    elif shape == "comb":
        ctx.move_to(0, 0)
        n = 9
        for k in range(1, n + 1):
            ctx.line_to(width * (.55 if k % 2 else .30) * math.sin(math.pi * min(1, k / n * 1.02)) ** .5, -length * k / n)
        for k in range(n, 0, -1):
            ctx.line_to(-width * (.55 if k % 2 else .30) * math.sin(math.pi * min(1, k / n * 1.02)) ** .5, -length * k / n)
        ctx.close_path()
    c = np.clip(np.asarray(colour, float), 0, 1)
    g = cairo.LinearGradient(-width * .6, 0, width * .6, -length * .3)
    g.add_color_stop_rgb(0, *np.clip(c * .80, 0, 1))
    g.add_color_stop_rgb(.5, *c)
    g.add_color_stop_rgb(1, *np.clip(c * 1.16 + .02, 0, 1))
    ctx.set_source(g)
    ctx.fill()
    if rib:
        ctx.set_source_rgba(*np.clip(c * 1.35 + .05, 0, 1), rib)
        ctx.set_line_width(max(1., width * .05))
        ctx.move_to(0, 0)
        ctx.line_to(0, -length * .92)
        ctx.stroke()
    ctx.restore()


def twig(ctx, pts, width, colour):
    ctx.set_source_rgb(*colour)
    ctx.set_line_width(width)
    ctx.set_line_cap(cairo.LINE_CAP_ROUND)
    ctx.move_to(*pts[0])
    for p in pts[1:]:
        ctx.line_to(*p)
    ctx.stroke()


def spray(kind, seed, bloom=False):
    """One leafy shoot as RGBA, straight alpha."""
    rng = np.random.default_rng(seed)
    s = cairo.ImageSurface(cairo.FORMAT_ARGB32, N, N)
    ctx = cairo.Context(s)
    brown = (.30, .25, .19)

    def tone(base, spread=.16, young=.10):
        k = 1 + rng.normal() * spread
        c = np.array(base) * k
        if rng.random() < young:
            c = c * [1.25, 1.22, .95]
        return c

    # Shoots fan out from the base; leaves sit along them, the far ones drawn first.
    def fan(count, spread, reach):
        out = []
        for i in range(count):
            a = (i + .5) / count * 2 - 1
            a = a * spread + rng.normal() * .09
            l = N * reach * (1 - .28 * abs(a) / max(spread, .01)) * rng.uniform(.86, 1.05)
            bend = rng.normal() * .25
            pts = []
            for t in np.linspace(0, 1, 9):
                q = a + bend * t
                pts.append((N / 2 + math.sin(q) * l * t, N * .985 - math.cos(q) * l * t))
            out.append(pts)
        return out

    def along(pts, t):
        u = t * (len(pts) - 1)
        i = min(len(pts) - 2, int(u))
        (x0, y0), (x1, y1) = pts[i], pts[i + 1]
        return x0 + (x1 - x0) * (u - i), y0 + (y1 - y0) * (u - i), math.atan2(x1 - x0, y0 - y1)

    leaves = []
    if kind == "plane":
        shoots = fan(5, 1.05, .92)
        for p in shoots:
            for t in np.linspace(.18, 1, 7):
                x, y, a = along(p, t)
                leaves.append((x, y, a + rng.uniform(-1.3, 1.3), rng.uniform(100, 134), rng.uniform(72, 94), tone((.345, .425, .215), .13, .08), "maple"))
    elif kind in ("lemon gum", "rough gum"):
        base = (.43, .47, .32) if kind == "lemon gum" else (.355, .405, .265)
        shoots = fan(7, 1.0, .72)
        for p in shoots:
            for t in np.linspace(.15, 1, 7):
                x, y, a = along(p, t)
                leaves.append((x, y, a * .55 + rng.normal() * .5, rng.uniform(118, 178), rng.uniform(17, 24), tone(base, .15, .14), "sickle"))
    elif kind == "jacaranda":
        shoots = fan(8, 1.25, .94)
        for p in shoots:
            for t in np.linspace(.12, 1, 17):
                x, y, a = along(p, t)
                r = 92 * math.sin(math.pi * (.12 + .8 * t)) ** .6
                for side in (-1, 1):
                    b = a + side * 1.05
                    for k in np.linspace(.10, 1, 11):
                        px, py = x + math.sin(b) * r * k, y - math.cos(b) * r * k
                        for e in (-1, 1):
                            leaves.append((px, py, b + e * .95, 13.5, 6.6, tone((.355, .44, .225), .12, .04), "oval"))
    elif kind == "brush box":
        shoots = fan(8, 1.2, .84)
        for p in shoots:
            for t in np.linspace(.2, 1, 7):
                x, y, a = along(p, t)
                for e in (-1, 1):
                    leaves.append((x, y, a + e * rng.uniform(.35, 1.1), rng.uniform(78, 108), rng.uniform(30, 40), tone((.255, .345, .175), .13, .07), "oval"))
    elif kind == "fig":
        shoots = fan(8, 1.2, .86)
        for p in shoots:
            for t in np.linspace(.2, 1, 6):
                x, y, a = along(p, t)
                for e in (-1, 1):
                    leaves.append((x, y, a + e * rng.uniform(.3, 1.15), rng.uniform(80, 112), rng.uniform(42, 54), tone((.205, .29, .15), .13, .06), "oval"))
    elif kind == "paperbark":
        shoots = fan(11, 1.25, .88)
        for p in shoots:
            for t in np.linspace(.12, 1, 15):
                x, y, a = along(p, t)
                for e in (-1, 1):
                    leaves.append((x, y, a + e * rng.uniform(.4, .95), rng.uniform(50, 72), rng.uniform(11, 15), tone((.365, .42, .285), .13, .07), "oval"))
    elif kind == "peppermint":
        shoots = fan(8, .62, .95)
        for p in shoots:
            for t in np.linspace(.06, 1, 14):
                x, y, a = along(p, t)
                for e in (-1, 1):
                    leaves.append((x, y, a + e * rng.uniform(.15, .55), rng.uniform(88, 128), rng.uniform(9, 12), tone((.385, .45, .285), .13, .08), "sickle"))
    elif kind == "sheoak":
        for p in fan(64, .85, .98):
            twig(ctx, p, rng.uniform(3.2, 4.6), np.clip(tone((.38, .42, .29), .16, .05), 0, 1))
    elif kind == "banksia":
        shoots = fan(7, 1.2, .80)
        for p in shoots:
            for t in np.linspace(.2, 1, 5):
                x, y, a = along(p, t)
                for k in range(4):
                    leaves.append((x, y, a + (k - 1.5) * .62 + rng.normal() * .15, rng.uniform(98, 140), rng.uniform(22, 28), tone((.365, .415, .285), .13, .07), "comb"))
    elif kind == "shrub":
        shoots = fan(10, 1.3, .86)
        for p in shoots:
            for t in np.linspace(.1, 1, 9):
                x, y, a = along(p, t)
                for e in (-1, 1):
                    leaves.append((x, y, a + e * rng.uniform(.4, 1.2), rng.uniform(42, 60), rng.uniform(19, 26), tone((.305, .385, .20), .13, .08), "oval"))
    elif kind == "grass tree":
        shoots = []
        for p in fan(58, .42, 1.0):
            twig(ctx, p, rng.uniform(4.5, 6.5), np.clip(tone((.40, .47, .24), .16, .12), 0, 1))
    if kind not in ("sheoak", "grass tree"):
        for p in shoots:
            twig(ctx, p, 5, brown)
        for q in sorted(leaves, key=lambda q: rng.random()):
            leaf(ctx, *q[:3], q[3], q[4], q[5], rng, q[6], 0 if kind == "jacaranda" else .5)
    if bloom:
        for _ in range(330):
            p = shoots[rng.integers(len(shoots))]
            x, y, a = along(p, rng.uniform(.45, 1))
            x, y = x + rng.normal() * 24, y + rng.normal() * 24
            leaf(ctx, x, y, rng.uniform(-2.6, 2.6), rng.uniform(30, 44), rng.uniform(15, 21), tone((.50, .37, .80), .10, 0), rng, "oval", .3)
    raw = np.frombuffer(s.get_data(), "u1").reshape(N, N, 4).astype("f4") / 255
    alpha = raw[..., 3]
    return np.dstack([raw[..., 2::-1] / np.maximum(alpha, 1e-3)[..., None], alpha])


def clump(near, seed):
    """Several sprays on one card, for the larger cards of the middle distance: the leaves keep their size."""
    rng = np.random.default_rng(seed)
    s = cairo.ImageSurface(cairo.FORMAT_ARGB32, N, N)
    ctx = cairo.Context(s)
    raw = np.dstack([near[..., 2::-1] * near[..., 3:], near[..., 3]])
    tile = cairo.ImageSurface.create_for_data(bytearray((np.clip(raw, 0, 1) * 255 + .5).astype("u1").tobytes()), cairo.FORMAT_ARGB32, N, N, N * 4)
    spots = [(.50, .60, 0), (.24, .52, -.75), (.76, .52, .75), (.36, .30, -.35), (.64, .30, .35), (.50, .98, .1), (.20, .86, -1.1), (.80, .86, 1.1), (.50, .16, 0)]
    for x, y, a in spots:
        k = .56 * rng.uniform(.9, 1.08)
        ctx.save()
        ctx.translate(x * N, y * N)
        ctx.rotate(a + rng.normal() * .15)
        ctx.scale(k * rng.choice([-1, 1]), k)
        ctx.set_source_surface(tile, -N / 2, -N * .80)
        ctx.paint_with_alpha(1)
        ctx.restore()
    raw = np.frombuffer(s.get_data(), "u1").reshape(N, N, 4).astype("f4") / 255
    a = raw[..., 3]
    return np.dstack([raw[..., 2::-1] / np.maximum(a, 1e-3)[..., None], a])


def bled(img):
    """Carry the leaf colour out under the cut, so that small mips keep it."""
    rgb, a = img[..., :3], img[..., 3]
    fill, weight = rgb * a[..., None], a.copy()
    out = rgb.copy()
    done = a > .5
    for k in (3, 9, 27, 81, 161):
        f, w = cv2.blur(fill, (k, k)), cv2.blur(weight, (k, k))
        ok = ~done & (w > 1e-4)
        out[ok] = (f / np.maximum(w, 1e-6)[..., None])[ok]
        done |= ok
    out[~done] = rgb[a > .5].mean(0) if (a > .5).any() else 0
    return np.dstack([out, a])


# Crowns ---------------------------------------------------------------------------------------------------------------
def envelope(habit, high, radius, clear, rng, count):
    """Points where shoots want to be."""
    top, low = high, high * clear
    out = []
    lobes = []
    if habit == "airy":
        for i in range(13):
            a = i * 2.4 + rng.uniform(-.4, .4)
            h = low + (top - low) * (.22 + .66 * (i / 12) ** .85)
            r = radius * (.80 - .62 * abs((h - low) / (top - low) - .42)) * rng.uniform(.75, 1.1)
            lobes.append((np.array([math.cos(a) * r, h, math.sin(a) * r]), radius * rng.uniform(.30, .44)))
        lobes.append((np.array([0, top - radius * .35, 0]), radius * .42))
    bumps = rows(rng.normal(size=(9, 3)))
    while len(out) < count:
        p = rng.uniform([-1, 0, -1], [1, 1, 1])
        q = np.array([p[0] * radius, low + p[1] * (top - low), p[2] * radius])
        t, r = p[1], math.hypot(p[0], p[2])
        if habit == "airy":
            c, s = lobes[rng.integers(len(lobes))]
            d = unit(rng.normal(size=3)) * rng.random() ** .4
            out.append(c + d * s * [1, .72, 1])
            continue
        if habit == "dome":
            lim = math.sqrt(max(0, 1 - (max(0, t - .38) / .62) ** 2)) * min(1, .62 + t * 1.1)
        elif habit == "vase":
            lim = min(1, .25 + 1.25 * t) * math.sqrt(max(0, 1 - max(0, (t - .55) / .45) ** 2))
        elif habit == "umbrella":
            lim = math.sqrt(max(0, 1 - (max(0, t - .30) / .70) ** 2.4)) * min(1, .72 + t * 1.2)
        elif habit == "column":
            lim = (1 - max(0, t - .7) / .36) * (.75 + .25 * math.sin(t * 9 + 1)) * min(1, .5 + t * 2)
        elif habit == "cone":
            lim = (1.02 - t) ** .85 * min(1, .4 + t * 4)
        else:  # bush
            lim = math.sqrt(max(0, 1 - (max(0, t - .25) / .75) ** 2))
        d = unit([p[0], (t - .4) * 1.2, p[2]])
        lim *= .86 + .22 * max(0, float(np.max(bumps @ d)) - .35) / .65
        if r < lim and (r > lim * .45 or t > .74 or rng.random() < .35):
            out.append(q)
    return np.array(out)


def branches(habit, high, radius, clear, girth, rng):
    """Nodes, their parents, and the thickness of each."""
    goals = envelope(habit, high, radius, clear, rng, {"umbrella": 900, "bush": 260, "airy": 760}.get(habit, 760))
    step = high * .028
    nodes, parent = [np.zeros(3)], [-1]
    lean = rng.normal(size=2) * .05
    stems = 5 if habit == "bush" else 1
    if stems > 1:
        for k in range(stems):
            a = k * 2 * math.pi / stems + rng.uniform(-.4, .4)
            last = 0
            for i in range(1, 5):
                nodes.append(np.array([math.cos(a) * .10 * i, step * 1.6 * i, math.sin(a) * .10 * i]))
                parent.append(last)
                last = len(nodes) - 1
    else:
        n = max(2, int(high * clear / step))
        for i in range(1, n + 1):
            t = i / n
            wob = math.sin(t * 5 + lean[0] * 40) * high * .006
            nodes.append(np.array([lean[0] * high * t * t + wob, high * clear * t, lean[1] * high * t * t]))
            parent.append(len(nodes) - 2)
    alive = np.ones(len(goals), bool)
    reach, kill = high * .55, step * 1.9
    for _ in range(140):
        if not alive.any():
            break
        tree = cKDTree(np.array(nodes))
        d, i = tree.query(goals[alive])
        idx = np.flatnonzero(alive)
        ok = d < reach
        pull = {}
        for g, n in zip(idx[ok], i[ok]):
            if n == 0 and stems == 1:
                continue
            pull.setdefault(n, []).append(goals[g] - nodes[n])
        if not pull:
            break
        for n, v in pull.items():
            v = rows(np.array(v)).sum(0)
            grow = nodes[n] - nodes[parent[n]] if parent[n] >= 0 else np.array([0, 1, 0])
            v = unit(unit(v) + unit(grow) * .55 + rng.normal(size=3) * .14 + np.array([0, .10, 0]))
            nodes.append(nodes[n] + v * step)
            parent.append(n)
        fresh = np.array(nodes[-len(pull):])
        near, _ = cKDTree(fresh).query(goals)
        alive &= near > kill
        if len(nodes) > 6000:
            break
    nodes, parent = np.array(nodes), np.array(parent)
    # Thickness by the pipe model, tips first.
    power, tip = 2.35, .0085 * (high / 10) ** .3
    area = np.zeros(len(nodes))
    kids = np.zeros(len(nodes), int)
    for i in range(len(nodes) - 1, 0, -1):
        if kids[i] == 0:
            area[i] = tip ** power
        area[parent[i]] += area[i]
        kids[parent[i]] += 1
    r = np.maximum(area, tip ** power) ** (1 / power)
    r *= (girth / r[0]) ** np.clip((np.log(r / tip) / math.log(max(r[0] / tip, 1.01))), 0, 1)
    if stems == 1:
        flare = np.exp(-nodes[:, 1] / (girth * 1.6))
        r *= 1 + .35 * flare
    return nodes, parent, r, kids


def limbs(nodes, parent, r, kids, least, stride):
    """Join nodes into longer pieces, from each fork to the next."""
    out = []
    for i in range(1, len(nodes)):
        if r[i] < least:
            continue
        end = kids[i] != 1 or i == len(nodes) - 1
        if not end:
            child = np.flatnonzero(parent == i)
            end = len(child) == 0 or r[child[0]] < least
        if not end:
            # Keep every stride-th node along a run.
            j, n = i, 0
            while parent[j] > 0 and kids[parent[j]] == 1:
                j = parent[j]
                n += 1
            end = n % stride == stride - 1
        if not end:
            continue
        j = parent[i]
        while j > 0 and kids[j] == 1:
            k, n = j, 0
            while parent[k] > 0 and kids[parent[k]] == 1:
                k = parent[k]
                n += 1
            if n % stride == stride - 1:
                break
            j = parent[j]
        out.append((*nodes[j], *nodes[i], max(r[j] if kids[j] == 1 else min(r[j], r[i] * 1.35), r[i]), r[i]))
    return np.array(out, "f4").reshape(-1, 8)


def cards(name, nodes, parent, r, rng):
    high, radius, clear, girth, habit, bark, count, size, droop, dense = KINDS[name]
    if habit == "tuft":
        head = np.array([0, high * clear, 0])
        a = rng.uniform(0, 2 * math.pi, count)
        e = np.arcsin(rng.uniform(-.62, 1, count))
        v = np.c_[np.cos(a) * np.cos(e), np.sin(e), np.sin(a) * np.cos(e)]
        u = rows(np.cross(v, rows(rng.normal(size=(count, 3)))))
        size = np.array(size) / 2 * rng.uniform(.8, 1.1, (count, 1))
        c = head + v * size[:, 1:]
        n = rows(v * .5 + [0, .6, 0])
        ao = np.clip(.55 + .5 * v[:, 1], .3, 1)
        return c, u * size[:, :1], v * size[:, 1:], n, ao
    thin = np.flatnonzero((r < np.quantile(r, .80)) & (nodes[:, 1] > high * clear * .85))
    pick = rng.choice(thin, count, replace=len(thin) < count)
    par = np.maximum(parent[pick], 0)
    t = rng.random((count, 1))
    p = nodes[pick] * t + nodes[par] * (1 - t) + rng.normal(size=(count, 3)) * np.array(size).mean() * .22
    along = rows(nodes[pick] - nodes[par] + 1e-6)
    leafy = nodes[thin]
    middle = np.array([0, np.quantile(leafy[:, 1], .42), 0])
    away = rows(p - middle)
    v = rows(along * .45 + away * .55 + rng.normal(size=(count, 3)) * .38 + np.array([0, -1.7 * droop, 0]))
    face = rows(away * .55 + np.array([0, .75 - .45 * droop, 0]) + rng.normal(size=(count, 3)) * .45)
    u = rows(np.cross(v, face))
    grow = rng.uniform(.78, 1.22, (count, 1))
    half = np.array(size) / 2 * grow
    c = p + v * half[:, 1:] * .62
    normal = rows(away * .80 + np.array([0, .38, 0]) + rng.normal(size=(count, 3)) * .22)
    # Shade towards the middle and the underside of the crown.
    tree = cKDTree(c)
    crowd = np.array([len(q) for q in tree.query_ball_point(c + away * high * .06, high * .075)], float)
    crowd /= np.quantile(crowd, .9)
    ao = np.clip(1.05 - .62 * np.clip(crowd, 0, 1.1) + .16 * away[:, 1], .28, 1)
    return c, u * half[:, :1], v * half[:, 1:], normal, ao


def picture(tree, sprays, bark, high, radius, view):
    """The whole tree as seen from the side or from above, 256 px square."""
    px, M = 256, 64
    s = cairo.ImageSurface(cairo.FORMAT_ARGB32, 2 * px, 2 * px)
    ctx = cairo.Context(s)
    c, u, v, n, ao = tree["cards"]
    limb = tree["limbs"]
    half = tree["half"]
    k = 2 * px / (2 * half)
    if view == "side":
        def flat(p):
            return p[..., 0] * k + px, 2 * px - (p[..., 1] - high / 2 + half) * k
        depth, limbdepth = c[:, 2], (limb[:, 2] + limb[:, 5]) / 2
    else:
        def flat(p):
            return p[..., 0] * k + px, p[..., 2] * k + px
        depth, limbdepth = c[:, 1], (limb[:, 1] + limb[:, 4]) / 2
    levels = 10
    tiles = []
    for l in range(levels):
        shade = .42 + .66 * l / (levels - 1)
        img = cv2.resize(np.dstack([sprays[..., :3] * sprays[..., 3:], sprays[..., 3]]), (M, M), interpolation=cv2.INTER_AREA)
        img[..., :3] = np.clip(img[..., :3] * shade, 0, 1)
        img[..., :3] = np.minimum(img[..., :3], img[..., 3:])
        raw = (np.dstack([img[..., 2], img[..., 1], img[..., 0], img[..., 3]]) * 255 + .5).astype("u1").copy()
        tiles.append((cairo.ImageSurface.create_for_data(bytearray(raw.tobytes()), cairo.FORMAT_ARGB32, M, M, M * 4)))
    order = [(d, 0, i) for i, d in enumerate(depth)] + [(d, 1, i) for i, d in enumerate(limbdepth)]
    for _, what, i in sorted(order):
        if what:
            (x0, y0), (x1, y1) = (np.array(flat(limb[i, :3])), np.array(flat(limb[i, 3:6])))
            ctx.set_source_rgb(*(np.array(bark) * .8))
            ctx.set_line_cap(cairo.LINE_CAP_ROUND)
            ctx.set_line_width(max(1.2, (limb[i, 6] + limb[i, 7]) * k))
            ctx.move_to(x0, y0)
            ctx.line_to(x1, y1)
            ctx.stroke()
            continue
        o = np.array(flat(c[i]))
        a, b = np.array(flat(c[i] + u[i])) - o, np.array(flat(c[i] + v[i])) - o
        if abs(a[0] * b[1] - a[1] * b[0]) < 1:
            continue
        ctx.save()
        e = o - a + b
        ctx.transform(cairo.Matrix(2 * a[0] / M, 2 * a[1] / M, -2 * b[0] / M, -2 * b[1] / M, e[0], e[1]))
        light = ao[i] * (.86 + .14 * max(0, n[i][1]))
        ctx.set_source_surface(tiles[int(np.clip(light * levels, 0, levels - 1))], 0, 0)
        ctx.paint()
        ctx.restore()
    raw = np.frombuffer(s.get_data(), "u1").reshape(2 * px, 2 * px, 4).astype("f4") / 255
    raw = cv2.resize(raw, (px, px), interpolation=cv2.INTER_AREA)
    a = raw[..., 3]
    return np.dstack([raw[..., 2::-1] / np.maximum(a, 1e-3)[..., None], a])


BARK = [(.60, .57, .46), (.80, .76, .69), (.40, .34, .28), (.74, .69, .60), (.50, .47, .42), (.13, .11, .10)]


def main(out):
    layers, models, big, small, wood, thinwood = [], [], [], [], [], []
    leafy = {}
    for i, name in enumerate(NAMES):
        leafy[name] = bled(spray(name, 40 + i))
        layers.append(leafy[name])
    layers.append(bled(spray("jacaranda", 71, True)))
    first_clump = len(layers)
    for i, name in enumerate(NAMES):
        layers.append(bled(clump(layers[i], 300 + i)))
    layers.append(bled(clump(layers[len(NAMES)], 371)))
    first_picture = len(layers)
    for i, name in enumerate(NAMES):
        high, radius, clear, girth, habit, bark, count, size, droop, dense = KINDS[name]
        page = np.zeros((N, N, 4), "f4")
        for variant in range(VARIANTS):
            rng = np.random.default_rng(900 + i * 17 + variant)
            if habit == "tuft":
                nodes = np.array([[0, 0, 0], [.02, high * clear * .5, .01], [0, high * clear, 0]])
                parent, r, kids = np.array([-1, 0, 1]), np.array([girth * 1.1, girth, girth * .9]), np.array([1, 1, 0])
                full = np.array([[0, 0, 0, .02, high * clear * .5, .01, girth * 1.1, girth], [.02, high * clear * .5, .01, 0, high * clear, 0, girth, girth * .9]], "f4")
                if variant:
                    full = np.vstack([full, [[0, high * clear, 0, .05, high * clear + 1.5, 0, .02, .035]]]).astype("f4")
                bare = full
            else:
                nodes, parent, r, kids = branches(habit, high, radius, clear, girth, rng)
                full = limbs(nodes, parent, r, kids, .010 * (high / 10) ** .5, 3)
                bare = limbs(nodes, parent, r, kids, max(.045, girth * .16), 5)
            c, u, v, n, ao = cards(name, nodes, parent, r, rng)
            half = max(high / 2 * 1.03, np.abs(np.c_[c[:, 0], c[:, 2]]).max() + max(size) * .6)
            tree = {"cards": (c, u, v, n, ao), "limbs": full, "half": half}
            for w, view in enumerate(("side", "top")):
                img = bled(picture(tree, leafy[name], BARK[bark], high, radius, view))
                page[w * 256:w * 256 + 256, variant * 256:variant * 256 + 256] = img
            # A third of the cards, larger, stand in for them all at middle distance.
            keep = np.sort(rng.choice(len(c), max(60, int(len(c) * .30)), replace=False))
            if habit == "tuft":
                keep = np.arange(0, len(c), 3)
            models.append((i, bark, len(big) and sum(map(len, big)), len(c), sum(map(len, small)), len(keep), sum(map(len, wood)), len(full), sum(map(len, thinwood)), len(bare),
                           round(high * 100), round(half * 100)))
            tilt = rng.integers(0, 256, len(c))
            big.append(np.c_[c * 200, u * 200, v * 200, n * 8000, ao * 255, tilt])
            small.append(np.c_[c[keep] * 200, u[keep] * 200 * 1.72, v[keep] * 200 * 1.62, n[keep] * 8000, ao[keep] * 255, tilt[keep]])
            wood.append(full)
            thinwood.append(bare)
            print(f"{name:10s} {variant} nodes {len(nodes):5d} limbs {len(full):4d}/{len(bare):3d} cards {len(c)}/{len(keep)} half {half:.1f}")
        layers.append(page)
    stack = np.concatenate(layers)
    cv2.imwrite(str(out / "leaves-colour.jpg"), (np.clip(stack[..., 2::-1], 0, 1) * 255 + .5).astype("u1"), [cv2.IMWRITE_JPEG_QUALITY, 88, cv2.IMWRITE_JPEG_SAMPLING_FACTOR, cv2.IMWRITE_JPEG_SAMPLING_FACTOR_444])
    cv2.imwrite(str(out / "leaves-cut.jpg"), (np.clip(stack[..., 3], 0, 1) * 255 + .5).astype("u1"), [cv2.IMWRITE_JPEG_QUALITY, 90])

    def twigs(q):
        return np.round(np.concatenate(q) * np.array([200] * 6 + [2000] * 2)).astype("i2")

    info = write(out / "trees.gz", dict(
        model=np.array(models, "i4"), atlas=np.array([[first_picture, len(NAMES), VARIANTS, first_clump]], "i4"),
        card=np.round(np.concatenate(big)).astype("i2"), far=np.round(np.concatenate(small)).astype("i2"), limb=twigs(wood), farlimb=twigs(thinwood)))
    print(len(stack) // N, "layers", info)


if __name__ == "__main__":
    main(Path(sys.argv[1]))

"""Compose the native 4:5 flight, with an optional spoken and subtitled cut."""

import json
import math
import re
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor
from contextlib import ExitStack
from functools import lru_cache
from pathlib import Path

from PIL import Image, ImageDraw, ImageFilter

from encode import FFMPEG, VIDEO, mux
from reveal import COPPER, ICE, WHITE, darken, ease, end_card, font, label

WORK = Path("build/social")
DEST = Path("film/social")
W, H = 1080, 1350
FPS = 24
FRAMES = WORK / "portrait"
INK = "#080f1a"
MAP = Path(__file__).with_name("quay-map.json")


def extract_map():
    """Run with geo/.venv after geo/extract.py and geo/elevation.py.

    Only load the locally generated features cache. Heights in this teaching
    diagram use mapped values or simplified estimates, not survey data.
    """
    import pickle

    import shapely

    sys.path.insert(0, "geo")
    from terrain import height

    extent = shapely.box(-830, -1380, 1060, 340)
    with Path("geo/features.pkl").open("rb") as cache:
        features = pickle.load(cache)
    assert Path("geo/height.npy").exists()
    roads, blocks, water = [], [], []
    for shape, tags in features["road"]:
        if not extent.intersects(shape) or tags["highway"] not in {
            "motorway",
            "motorway_link",
            "trunk",
            "trunk_link",
            "primary",
            "secondary",
            "tertiary",
            "residential",
            "unclassified",
            "pedestrian",
            "living_street",
            "service",
            "primary_link",
            "secondary_link",
        }:
            continue
        for part in shapely.get_parts(shape.intersection(extent)):
            if part.length < 5:
                continue
            path = list(part.simplify(0.9).coords)
            roads.append([[round(x), round(z), round(float(height(x, z)))] for x, z in path])

    def numeric(tags, key):
        m = re.search(r"\d+(?:\.\d+)?", tags.get(key, ""))
        return float(m.group()) if m else 0

    for shape, tags in features["building"]:
        if (
            not extent.intersects(shape)
            or shape.area < 110
            or tags.get("location") == "underground"
        ):
            continue
        centre = shape.centroid

        h = round(numeric(tags, "height") or numeric(tags, "building:levels") * 3.55 or 9)
        base = round(float(height(centre.x, centre.y)))
        blocks.append(
            [
                round(centre.y),
                base,
                h,
                [[round(x), round(z)] for x, z in shape.simplify(1.4).exterior.coords],
            ]
        )
    for shape, _ in features["water"]:
        if not extent.intersects(shape) or shape.area < 1500:
            continue
        for part in shapely.get_parts(shape.intersection(extent)):
            if part.area > 100:
                water.append(
                    [
                        [[round(x), round(z)] for x, z in ring.coords]
                        for ring in [part.simplify(1.0).exterior, *part.interiors]
                    ]
                )
    content = {
        "attribution": "© OpenStreetMap contributors, https://www.openstreetmap.org/copyright, ODbL 1.0 https://opendatacommons.org/licenses/odbl/1-0/",
        "terrain": "produced using Copernicus WorldDEM-30 © DLR e.V. 2010-2014 and © Airbus Defence and Space GmbH 2014-2018 provided under COPERNICUS by the European Union and ESA; all rights reserved.",
        "description": "Central Perth illustrative subset. Local metres east and south of 115.855 E, 31.96 S. Roads [x,z,elevation]. Blocks [centre z,base,height,outline]. Heights include estimates. Water [outer ring, holes...].",
        "water": water,
        "roads": roads,
        "blocks": sorted(blocks),
    }
    MAP.write_text(json.dumps(content, ensure_ascii=False, separators=(",", ":")) + "\n")
    print(len(roads), "roads,", len(blocks), "buildings,", len(water), "water polygons")


@lru_cache(maxsize=1)
def map_data():
    return json.loads(MAP.read_text())


def map_lesson(frame, t):
    """Turn Perth's road network and flat outlines into a small 3D diagram."""
    alpha = ease((t - 18.8) / 0.55) * ease((29.25 - t) / 0.52)
    if not alpha:
        return
    data = map_data()
    tilt = ease((t - 23.8) / 2.8)
    growth = ease((t - 26.05) / 2.0)
    show = ease((t - 21.65) / 1.0)
    # Orthographic camera. The same coordinates drive every stage of the inset.
    zoom = 0.65 + 0.095 * ease((t - 19) / 10)
    angle = 1.15 * tilt
    sx = 2 * zoom
    sz = sx * math.cos(angle)
    sy = sx * math.sin(angle)
    cx = W - 110 * sx
    cz = 490 + 242 * tilt + sz * 330

    def project(x, z, h=0):
        return (round(cx + x * sx), round(cz + sz * z - sy * h))

    picture = Image.new("RGB", (W * 2, 1090), "#122331")
    draw = ImageDraw.Draw(picture)
    for rings in data["water"]:
        for n, ring in enumerate(rings):
            draw.polygon(
                [project(*p) for p in ring],
                fill="#185469" if not n else "#122331",
                outline="#4d9eac",
                width=2,
            )
    for line in data["roads"]:
        draw.line([project(*p) for p in line], fill="#8eb9c5", width=5, joint="curve")
    if show:
        tint = tuple(
            round(v + (target - v) * show) for v, target in zip((18, 35, 49), (213, 158, 108))
        )
        for _, base, h, outline in data["blocks"]:
            top = [project(*p, base + h * growth) for p in outline]
            if max(y for x, y in top) < -h * sy or min(y for x, y in top) > 1090:
                continue
            if growth:
                floor = [project(*p, base) for p in outline]
                for a, b, c, d in zip(floor, floor[1:], top[1:], top):
                    if abs(b[0] - a[0]) < 1:
                        continue
                    shade = "#6e4940" if (b[1] - a[1]) * (b[0] - a[0]) < 0 else "#a66948"
                    draw.polygon([a, b, c, d], fill=shade, outline="#423039")
            draw.polygon(top, fill=tint, outline="#ffd39f" if show > 0.8 else tint, width=2)
    lesson = picture.resize((W, 545), Image.Resampling.LANCZOS)
    darken(lesson, 1, 168, 76, 0.91)
    darken(lesson, 1, 414, 496, 0.9)
    d = ImageDraw.Draw(lesson)
    title = "OpenStreetMap" if t < 23.95 else "Copernicus GLO-30" if t < 26.23 else "Perth CBD"
    stage = (
        "01   ROADS"
        if t < 21.8
        else "02   FOOTPRINTS"
        if t < 23.95
        else "03   TERRAIN"
        if t < 26.23
        else "04   ESTIMATED HEIGHTS"
    )
    label(d, (68, 55), title, "bold", 42)
    d.text((W - 68, 66), stage, font=font(27, "mono"), fill=COPPER, anchor="rt")
    label(d, (68, 482), "© OpenStreetMap contributors", "regular", 24, WHITE)
    d.line((0, 543, W, 543), fill=ICE, width=2)
    frame.paste(lesson, (0, 0), Image.new("L", lesson.size, round(255 * alpha)))


def artwork(frame, f):
    if f < 960:
        return
    if f >= 1320:
        end_card(frame, f)
        return
    else:
        a = ease((f - 960) / 12) * ease((1320 - f) / 13)
        art = Image.new("RGBA", (W, 280))
        d = ImageDraw.Draw(art)
        darken(frame, 1, 395, 0, 0.81 * a)
        offset = 0
        label(d, (72, 93), "ELIZABETH QUAY", "bold", 42)
        orbit = f >= 1080
        label(
            d,
            (74, 159),
            "00:18:00  /  " + ("FREE CAMERA" if orbit else "PAUSED"),
            "mono",
            26,
            COPPER,
        )
        if orbit:
            left, right = 654, 1000
            label(d, (left, 112), "SUNSET", "mono", 22)
            d.text((right, 112), "NIGHT", anchor="rt", font=font(22, "mono"), fill=WHITE)
            n = ease((f / FPS - 46.5) / 7.0)
            x = round(left + (right - left) * n)
            d.line((left, 166, right, 166), "#adb7c1", 4)
            d.line((left, 166, x, 166), COPPER, 5)
            d.ellipse((x - 11, 155, x + 11, 177), fill=COPPER)
        else:
            for x in (950, 979):
                d.rounded_rectangle((x, 103, x + 14, 167), radius=2, fill=WHITE)
    if a > 0:
        frame.paste(art, (0, offset), art.getchannel("A").point(lambda v: round(v * a)))


@lru_cache(maxsize=32)
def titles(text, first, last):
    # White subtitles, with a single warm emphasis at the opening.
    rows = text.splitlines()
    size = 86 if first else 52 if last else 56
    while max(font(size, "bold").getlength(r) for r in rows) > W - 145:
        size -= 1
    im = Image.new("RGBA", (W, 280))
    d = ImageDraw.Draw(im)
    for i, row in enumerate(rows):
        y = 134 + round((i - (len(rows) - 1) * 0.5) * size * 1.17)
        d.text(
            (W // 2, y),
            row,
            font=font(size, "bold"),
            anchor="mm",
            fill=COPPER if first and ("6.3" in row or "hype" in row) else "#fffefa",
            stroke_width=2,
            stroke_fill=(4, 9, 15, 155),
        )
    shadow = Image.new("RGBA", im.size, INK)
    shadow.putalpha(im.getchannel("A").filter(ImageFilter.GaussianBlur(7)))
    out = Image.new("RGBA", im.size)
    out.alpha_composite(shadow, (0, 6))
    out.alpha_composite(im)
    return out


@lru_cache(maxsize=1)
def script():
    return json.loads((WORK / "captions.json").read_text())


def subtitle(frame, f):
    t = f / FPS
    if t < 55:
        band = frame.crop((0, 809, W, H))
        darken(band, 1, 0, 440, 0.56 * (1 - ease((t - 54.4) / 0.6)))
        frame.paste(band, (0, 809))
    for start, end, text in script():
        if start <= t < end:
            overlay = titles(text, start < 4, t >= 55)
            frame.paste(overlay, (0, 958 if t >= 55 else 936), overlay)
            return


def compose(f):
    i = f if f < 960 else max(1080, min(f, 1320))
    with Image.open(FRAMES / f"{i:04d}.jpg") as pic:
        assert pic.size == (1440, 1800)
        frame = pic.resize((W, H), Image.Resampling.LANCZOS)
    artwork(frame, f)
    bed = frame.tobytes()
    map_lesson(frame, f / FPS)
    subtitle(frame, f)
    return bed, frame.tobytes()


def preview():
    p = WORK / "check"
    p.mkdir(parents=True, exist_ok=True)
    for i in (
        18,
        58,
        130,
        190,
        246,
        312,
        402,
        488,
        554,
        594,
        625,
        651,
        675,
        689,
        728,
        810,
        890,
        1008,
        1176,
        1272,
        1380,
    ):
        _a, b = compose(i)
        Image.frombytes("RGB", (W, H), b).save(p / f"{i:04}.jpg", quality=95)
    print(p)


def encode():
    DEST.mkdir(parents=True, exist_ok=True)
    outputs = [
        ("ambient", "data/audio.wav", "Perth - 4x5", "Ambient"),
        ("narrated", WORK / "mix.wav", "Perth - 4x5 narrated", "Narrated"),
    ]
    video = VIDEO.copy()
    video[video.index("-vf") + 1] = (
        "scale=in_range=full:out_range=tv:out_color_matrix=bt709,format=yuv420p,setsar=1"
    )
    video[video.index("-threads") + 1] = "4"
    video[video.index("-preset") + 1] = "fast"
    video[video.index("-crf") + 1] = "16"
    with ExitStack() as stack:
        procs = []
        for stem, *_ in outputs:
            cmd = (
                FFMPEG
                + [
                    "-f",
                    "rawvideo",
                    "-pix_fmt",
                    "rgb24",
                    "-s",
                    f"{W}x{H}",
                    "-r",
                    str(FPS),
                    "-i",
                    "pipe:0",
                ]
                + video
                + [str(WORK / (stem + ".mp4"))]
            )
            procs.append(stack.enter_context(subprocess.Popen(cmd, stdin=subprocess.PIPE)))
        with ThreadPoolExecutor(max_workers=4) as pool:
            # Bounded pipeline so only a handful of raw frames are held in RAM.
            queue = {}
            for i in range(1440):
                j = i + 8
                if i == 0:
                    queue.update({n: pool.submit(compose, n) for n in range(j)})
                if j < 1440:
                    queue[j] = pool.submit(compose, j)
                frames = queue.pop(i).result()
                for p, frame in zip(procs, frames):
                    p.stdin.write(frame)
                if (i + 1) % 120 == 0:
                    print(i + 1, flush=True)
        for p in procs:
            p.stdin.close()
        for p in procs:
            if p.wait():
                raise RuntimeError("H.264 encoding failed")
    for stem, track, name, version in outputs:
        mux(
            ["-i", str(WORK / (stem + ".mp4"))],
            track,
            DEST / (name + ".mp4"),
            "Perth: Synthetic Reality — 4:5 / " + version,
        )


if __name__ == "__main__":
    if "--extract-map" in sys.argv:
        extract_map()
    elif "--preview" in sys.argv:
        preview()
    else:
        encode()

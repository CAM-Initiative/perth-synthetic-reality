"""Add a five-second freeze, ten-second 3D orbit and five-second invitation to try the demo."""

import argparse
import os
import time
from functools import lru_cache
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

OUT = Path("build/reveal")
OUT.mkdir(parents=True, exist_ok=True)
ORBIT = Path("build/orbit")
W, H = 3840, 2160
FONT = Path("/System/Library/Fonts")
WHITE = "#f2f3ee"
COPPER = "#ffc088"
ICE = "#8ed3da"


@lru_cache
def font(size, face="regular"):
    if face == "mono":
        return ImageFont.truetype(str(FONT / "SFNSMono.ttf"), size)
    return ImageFont.truetype(
        str(FONT / "HelveticaNeue.ttc"), size, index={"regular": 0, "bold": 1, "light": 7}[face]
    )


def ease(t):
    t = max(0, min(1, t))
    return t * t * (3 - 2 * t)


def darken(frame, axis, start, end, alpha):
    # Use a 1D alpha ramp to preserve the skyline behind the typography.
    length = frame.size[axis]
    values = [round(255 * alpha * ease((x - start) / (end - start))) for x in range(length)]
    ramp = Image.new("L", (1, length) if axis else (length, 1))
    ramp.putdata(values)
    frame.paste((5, 12, 19), (0, 0, *frame.size), ramp.resize(frame.size))


def label(draw, xy, text, face, size, color=WHITE):
    draw.text(xy, text, font=font(size, face), fill=color, anchor="lt")


def lower_third(frame, f):
    alpha = ease((f - 960) / 15) * ease((1320 - f) / 13)
    if not alpha:
        return
    text = Image.new("RGBA", (W, 360))
    d = ImageDraw.Draw(text)
    orbit = f >= 1080
    mode = "FREE CAMERA" if orbit else "PAUSED"
    label(d, (158, 96), "ELIZABETH QUAY", "bold", 51)
    label(d, (158, 193), "00:18:00     /     " + mode, "mono", 34, COPPER)
    if orbit:
        label(d, (3050, 113), "SUNSET", "mono", 30)
        label(d, (3544, 113), "NIGHT", "mono", 30)
        d.line((3050, 202, 3656, 202), fill="#99a4ae", width=3)
        n = ease((f / 24 - 46.5) / 7.0)
        x = round(3050 + 606 * n)
        d.line((3050, 202, x, 202), fill=COPPER, width=5)
        d.ellipse((x - 10, 192, x + 10, 212), fill=COPPER)
    else:
        for x in [3596, 3630]:
            d.rounded_rectangle((x, 123, x + 17, 196), radius=3, fill=WHITE)
    darken(frame, 1, H - 568, H, 0.79 * alpha)
    text.putalpha(text.getchannel("A").point(lambda x: int(x * alpha)))
    frame.paste(text, (0, H - 360), text)


REPOSITORY = "https://github.com/elcronos/perth-synthetic-reality"
CREDITS = ("Map data © OpenStreetMap contributors  ·  ODbL 1.0", "openstreetmap.org/copyright")


def repository_qr(scale):
    import qrcode

    # Keep the full quiet zone and a whole number of pixels per module.
    qr = qrcode.QRCode(error_correction=qrcode.constants.ERROR_CORRECT_M, box_size=scale, border=4)
    qr.add_data(REPOSITORY)
    qr.make(fit=True)
    return qr.make_image(fill_color="#071320", back_color="white").convert("RGBA")


@lru_cache(maxsize=2)
def invitation(portrait):
    """Design the title, invitation and URL for each camera aspect ratio."""
    w, h = (1080, 1350) if portrait else (W, H)
    art = Image.new("RGBA", (w, h))
    d = ImageDraw.Draw(art)
    address = REPOSITORY.removeprefix("https://")
    if portrait:
        x, right = 68, 1012
        label(d, (x, 92), "PERTH", "bold", 99)
        label(d, (x + 3, 210), "Synthetic Reality", "light", 60)
        qr = repository_qr(7)
        art.alpha_composite(qr, (right - qr.width, 580))
        label(d, (x, 638), "Try it yourself", "bold", 91, COPPER)
        label(d, (x + 2, 768), "ON GITHUB", "mono", 33, WHITE)
        rule_y, url_y, size = 899, 933, 45
        for k, line in enumerate(CREDITS):
            d.text((w // 2, 1213 + k * 33), line, anchor="mt", font=font(24), fill="#c9d1d8")
    else:
        x, right = 256, 2160
        label(d, (x, 360), "PERTH", "bold", 226)
        label(d, (x + 4, 631), "Synthetic Reality", "light", 135)
        qr = repository_qr(14)
        art.alpha_composite(qr, (right - qr.width, 862))
        label(d, (x, 978), "Try it yourself", "bold", 182, COPPER)
        label(d, (x + 4, 1230), "ON GITHUB", "mono", 68, WHITE)
        rule_y, url_y, size = 1510, 1589, 90
        for k, line in enumerate(CREDITS):
            label(d, (x, 1840 + k * 59), line, "regular", 41, "#c9d1d8")
    d.line((x, rule_y, right, rule_y), "#71818e", 2)
    while font(size, "bold").getlength(address) > right - x:
        size -= 1
    d.text(
        (x, url_y),
        address,
        font=font(size, "bold"),
        fill=WHITE,
        anchor="lt",
        stroke_width=1 if portrait else 3,
        stroke_fill="#071320",
    )
    return art


def end_card(frame, f):
    alpha = ease((f - 1320) / 15)
    if not alpha:
        return
    portrait = frame.height > frame.width
    art = invitation(portrait)
    if portrait:
        darken(frame, 1, 396, 674, 0.957 * alpha)
        darken(frame, 1, 352, 77, 0.42 * alpha)
    else:
        darken(frame, 0, 3000, 1200, 0.948 * alpha)
    frame.paste(art, (0, 0), art.getchannel("A").point(lambda a: round(a * alpha)))


def compose(f, src, refresh=False):
    target = OUT / f"{f:04}.jpg"
    if target.exists() and not refresh:
        return
    if f in range(976, 1080):
        os.link(OUT / "0975.jpg", target)
        return
    if f in range(1342, 1440):
        tmp = target.with_suffix(".part")
        tmp.unlink(missing_ok=True)
        os.link(OUT / "1341.jpg", tmp)
        tmp.replace(target)
        return
    frame = Image.open(src).convert("RGB")
    if frame.size != (W, H):
        raise ValueError(src)
    if f < 1320:
        lower_third(frame, f)
    else:
        end_card(frame, f)
    tmp = target.with_suffix(".part")
    frame.save(tmp, format="JPEG", quality=97, subsampling=0)
    tmp.replace(target)


def run(follow, end_only=False):
    for f in range(1320 if end_only else 960, 1440):
        src = ORBIT / f"{max(1080, min(1320, f)):04d}.jpg"
        start = time.monotonic()
        while follow and not src.exists() and time.monotonic() - start < 1400:
            time.sleep(0.5)
        compose(f, src, refresh=end_only)
        if f % 48 == 0:
            print("Composited", f, flush=True)


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--follow", action="store_true")
    parser.add_argument(
        "--refresh-end-card", action="store_true", help="Rebuild only the final five seconds"
    )
    args = parser.parse_args()
    run(args.follow, args.refresh_end_card)

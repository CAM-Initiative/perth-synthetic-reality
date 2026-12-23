"""The maps of one figure for the street mode: colour, relief, gloss, and the lie of the hair.

Used by people.py. Reads the TGA files of a Microsoft Rocketbox avatar (MIT licence) and returns JPEG pictures:
  cloth    2048 x 2048      clothes, hands and feet
  head     1024 x 1024      face, eyes and the hair painted on the head
  relief   2048 x 2048      how far the surface leans to the right (top half) and down the map (bottom half), with the
                            clothes on the left and the head on the right
  nature   1024 x 512       what it is made of: above the middle grey bare skin, below it cloth, and both brighter where they
                            are glossier; hair on the head is below it too, and darkens towards the skin it grows out of
  hair     1024 x 1024      the strands of loose hair, or the helmet of those who wear one
  cut      1024 x 1024      where those strands are
  strands   512 x 512       which way hair runs, as the cosine (top) and sine (bottom) of twice the angle:
                            the hair painted on the head on the left, loose hair on the right
"""

import io

import cv2
import numpy as np
from PIL import Image
from scipy import ndimage as nd

SIZE = 1024
MAPS = ("cloth", "head", "relief", "nature", "hair", "cut", "strands")


def read(folder, kind):
    f = next(folder.glob(f"*_{kind}.tga"), None)
    return np.asarray(Image.open(f)) if f else None


def shrink(a, w, h):
    return cv2.resize(a, (w, h), interpolation=cv2.INTER_AREA)


def finer(a, w, h):
    """Shrink, and give back the crispness that averaging takes away."""
    b = shrink(a, w, h).astype(np.float32)
    return np.clip(b + .35 * (b - cv2.GaussianBlur(b, (0, 0), 1)), 0, 255).astype("u1")


def lined(rgb):
    """The insides of sleeves and skirts lie on the black, unused parts of the map. Give those the colour of the cloth
    beside them, in shade."""
    empty = (rgb.astype(int).sum(2) < 9).astype("u1")
    _, island, box, _ = cv2.connectedComponentsWithStats(empty)
    empty = (empty > 0) & (box[:, cv2.CC_STAT_AREA] > 1500)[island]
    fill = rgb[tuple(nd.distance_transform_edt(empty, return_distances=False, return_indices=True))]
    fill = cv2.GaussianBlur(fill, (0, 0), 16).astype(np.float32) * .55
    return np.where(empty[..., None], fill, rgb).astype("u1")


def blob(cx, cy, rx, ry, soft=.25):
    y, x = np.mgrid[0:SIZE, 0:SIZE].astype(np.float32) / SIZE
    return 1 - np.clip((np.hypot((x - cx) / rx, (y - cy) / ry) - 1 + soft) / soft, 0, 1)


def spread(m, used, sigma=2.5):
    """Blur a mask inside the used parts of a map, and carry it over their edges."""
    def fill(value, weight, s):
        return cv2.GaussianBlur(value * weight, (0, 0), s), cv2.GaussianBlur(weight, (0, 0), s)
    a, b = fill(m, used, sigma)
    r, near = a / np.maximum(b, 1e-4), (b > .02).astype(np.float32)
    a, b = fill(r, near, 9)
    return np.where(near > 0, r, np.where(b > 1e-3, a / np.maximum(b, 1e-3), 0))


def lab_of(rgb):
    return cv2.cvtColor(rgb.astype(np.float32) / 255, cv2.COLOR_RGB2LAB), (rgb.astype(int).sum(2) > 12).astype(np.float32)


def bare_head(rgb):
    """Share of bare skin on the map of a head: close to the colour of the cheeks, and without the grain of hair. Also the
    colour of the cheeks, and how surely the rest is hair."""
    lab, used = lab_of(rgb)
    cheeks = np.concatenate([lab[330:400, 400:440].reshape(-1, 3), lab[330:400, 584:624].reshape(-1, 3), lab[180:230, 470:550].reshape(-1, 3)])
    tone = np.median(cheeks, 0)
    d = lab - tone
    far = cv2.GaussianBlur(np.sqrt((d[..., 0] * .55) ** 2 + d[..., 1] ** 2 + d[..., 2] ** 2), (0, 0), 3)
    fine = lab[..., 0] - cv2.GaussianBlur(lab[..., 0], (0, 0), 5)
    grain = np.sqrt(cv2.GaussianBlur(fine * fine, (0, 0), 7))
    # All heads share one layout. Shade under the chin and the folds of the ears are still skin, and so are lips and lids.
    ease = np.maximum(blob(.5, .62, .30, .22) * .7, np.maximum(blob(.243, .357, .045, .075), blob(.757, .357, .045, .075)))
    # Fair hair differs from the skin by its grain alone. Next to dark hair, grain on the skin is a few loose strands.
    top = lab[60:130, 200:420][used[60:130, 200:420] > 0]
    dark = len(top) > 500 and np.linalg.norm(np.median(top, 0) - tone) > 32
    calm = 1 - np.clip((grain - (4.2 if dark else 1.9) - ease * 4) / 1.6, 0, 1)
    m = (1 - np.clip((far - 14 - ease * 9) / 12, 0, 1)) * calm
    m = np.maximum.reduce([m, blob(.5, .385, .118, .115), blob(.405, .296, .05, .030), blob(.595, .296, .05, .030)])
    m = spread(m, used)
    # Brows, moles and stubble belong to the skin. Hair is what grows together with the hair on top of the head.
    _, island, box, middle = cv2.connectedComponentsWithStats(((m < .5) & (used > 0)).astype("u1"))
    for i in range(1, len(box)):
        if box[i, cv2.CC_STAT_AREA] < 40000 and abs(middle[i][0] - 512) < 230 and 150 < middle[i][1] < 760:
            m[cv2.dilate((island == i).astype("u1"), np.ones((9, 9))) > 0] = 1
    # Next to dark hair, whatever is as pale as the face is skin, even between strands.
    sure = np.clip((far - 12) / 12, 0, 1) if dark else np.ones_like(far)
    return cv2.GaussianBlur(m, (0, 0), 1.5), tone, sure


def bare_body(rgb, tone):
    """Share of bare skin on the map of the clothes: arms, legs, hands and feet."""
    lab, used = lab_of(rgb)
    lab = cv2.GaussianBlur(lab, (0, 0), 2)
    far = np.full(lab.shape[:2], 1e9, np.float32)
    for shift in ((0, 0, 0), (6, -1, -5), (2, 5, -1)):  # hands are paler and pinker than faces
        d = lab - (tone + np.array(shift, np.float32))
        far = np.minimum(far, np.sqrt((d[..., 0] * .42) ** 2 + d[..., 1] ** 2 + d[..., 2] ** 2))
    m = 1 - np.clip((far - 8.5) / 5, 0, 1)
    m = cv2.morphologyEx(cv2.morphologyEx(m, cv2.MORPH_OPEN, np.ones((9, 9))), cv2.MORPH_CLOSE, np.ones((13, 13)))
    return spread(m, used)


def nature(specular, skin, hair=None):
    g = shrink(specular[..., :3], SIZE, SIZE).astype(np.float32).mean(2)
    gloss = np.clip((g - 7) / 90, 0, 1) ** .8
    if hair is not None:
        gloss = np.clip((.5 - cv2.GaussianBlur(skin, (0, 0), 11)) * 2.6, 0, 1) * hair
    return np.where(skin > .5, .57 + .43 * np.clip(g / 70, 0, 1) ** .7, .43 * gloss)


def lean(normal):
    """How far a relief map leans to the right and down, averaged as directions. The library's green is up."""
    v = shrink(normal[..., :3].astype(np.float32) / 127.5 - 1, SIZE, SIZE)
    v /= np.linalg.norm(v, axis=2, keepdims=True) + 1e-6
    return v[..., :2] * np.array([1, -1], np.float32)


def lie(rgb, weight):
    """Which way strands run on a picture of hair, as the cosine and sine of twice the angle."""
    light = cv2.GaussianBlur(cv2.cvtColor(rgb, cv2.COLOR_RGB2GRAY).astype(np.float32), (0, 0), 1)
    gx, gy = cv2.Sobel(light, cv2.CV_32F, 1, 0) * weight, cv2.Sobel(light, cv2.CV_32F, 0, 1) * weight
    xx, xy, yy = (cv2.GaussianBlur(a, (0, 0), 7) for a in (gx * gx, gx * gy, gy * gy))
    c, s = yy - xx, -2 * xy  # across the steepest change of light
    n = np.hypot(c, s) + .02 * (xx + yy) + 1e-3
    c, s = cv2.GaussianBlur(c / n, (0, 0), 6), cv2.GaussianBlur(s / n, (0, 0), 6)
    c -= .03  # without strands to follow, down the map
    n = np.hypot(c, s) + 1e-4
    return np.stack([shrink(c / n, 256, 256), shrink(s / n, 256, 256)])


def jpeg(a, quality, grey=False):
    b = io.BytesIO()
    a = a if a.dtype == np.uint8 else np.clip(np.round(a), 0, 255).astype("u1")
    Image.fromarray(a, "L" if grey else "RGB").save(b, "JPEG", quality=quality, subsampling=2, optimize=True)
    return b.getvalue()


def maps(folder, scarf=False):
    head, cloth = finer(read(folder, "head_color")[..., :3], SIZE, SIZE), read(folder, "body_color")[..., :3]
    assert cloth.shape[:2] == (2 * SIZE, 2 * SIZE), folder
    body = shrink(cloth, SIZE, SIZE)
    skin, tone, hair = bare_head(head)
    bare = bare_body(body, tone)
    out = {"cloth": jpeg(lined(cloth), 79), "head": jpeg(head, 88)}
    slope = np.concatenate([lean(read(folder, "body_normal")), lean(read(folder, "head_normal"))], 1)
    out["relief"] = jpeg(np.vstack([slope[..., 0], slope[..., 1]]) * 127 + 128, 74, True)
    out["nature"] = jpeg(shrink(np.hstack([nature(read(folder, "body_specular"), bare), nature(read(folder, "head_specular"), skin, None if scarf else hair)]), SIZE, SIZE // 2) * 255, 88, True)
    loose, helmet = read(folder, "opacity_color"), read(folder, "helmet_color")
    runs = [lie(head, 1 - skin)]
    if helmet is not None:
        out["hair"], out["cut"] = jpeg(finer(helmet[..., :3], SIZE, SIZE), 82), jpeg(np.full((SIZE, SIZE), 255), 82, True)
        runs.append(np.zeros_like(runs[0]))
    elif loose is None:
        out["hair"], out["cut"] = b"", b""
        runs.append(np.zeros_like(runs[0]))
    else:
        c, a = finer(loose[..., :3], SIZE, SIZE).astype(np.float32), shrink(loose[..., 3], SIZE, SIZE).astype(np.float32)
        a = np.clip((a - 24) / 215, 0, 1) * 255  # the clear parts are not quite clear
        # Spread the strands' colour under the clear parts, so edges stay clean.
        m = a[..., None] / 255
        wide = cv2.GaussianBlur(c * m, (0, 0), 6) / np.maximum(cv2.GaussianBlur(m, (0, 0), 6)[..., None], 1e-3)
        mean = (c * m).sum((0, 1)) / max(1e-3, m.sum())
        near = np.clip(cv2.GaussianBlur(m, (0, 0), 6)[..., None] * 8, 0, 1)
        c = c * m + (wide * near + mean * (1 - near)) * (1 - m)
        out["hair"], out["cut"] = jpeg(c, 82), jpeg(a, 82, True)
        runs.append(lie(c.astype("u1"), m[..., 0]))
    out["strands"] = jpeg(np.concatenate(runs, 2).reshape(512, 512) * 127 + 128, 85, True)
    return [out[k] for k in MAPS], tone

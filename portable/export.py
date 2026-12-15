"""Convert the baked Perth scene into a portable, quantised WebGL snapshot."""

import gzip
import sys
import tempfile
from pathlib import Path

import numpy as np
from PIL import Image

HERE = Path(__file__).resolve().parent
DATA = HERE.parent / "data"
sys.path.insert(0, str(HERE.parent / "landmarks"))
from upgrade import without_visitors

# Keep balcony railings and fins on a 1/256 m grid. Bit 4 in the material
# field selects this second local coordinate system in shaders.js.
CIVIC_ORIGIN = np.array([-355, 80, 1456], dtype="<f4")
CIVIC_BIT = 16


def civic_mask(positions):
    """Select complete triangles on the shared podium, excluding nearby Aurelia."""
    return (np.abs(positions[:, :, 0] - CIVIC_ORIGIN[0]) < 65).all(axis=1) & (
        np.abs(positions[:, :, 2] - CIVIC_ORIGIN[2]) < 65
    ).all(axis=1)


def mesh(name):
    # Reference FORMAT.md. Select by triangle, never by individual vertex.
    source = DATA / f"{name}.bin"
    if name == "landmarks":
        with tempfile.TemporaryDirectory() as folder:
            cleaned = Path(folder) / source.name
            without_visitors(source, cleaned)
            tris = np.fromfile(cleaned, "<f4").reshape(-1, 3, 16)
    else:
        tris = np.memmap(source, "<f4", mode="r").reshape(-1, 3, 16)
    pos = tris[:, :, :3]
    centre = pos.mean(1)
    area = (
        np.linalg.norm(np.cross(pos[:, 1] - pos[:, 0], pos[:, 2] - pos[:, 0]), axis=1)
        / 2
    )
    m = tris[:, 0, 3]
    radius = np.hypot(centre[:, 0], centre[:, 2] + 200)
    if name == "geo":
        keep = (
            (m == 5)
            | ((radius < 2460) & (area > 0.8))
            | ((area > 32) & (radius < 3360))
        )
    elif name == "landmarks":
        civic = civic_mask(pos)
        keep = civic | ((m != 6) & (area > 0.035)) | (area > 0.55)
    else:
        keep = ((radius < 1250) & ((area > 1.5) | ((m == 7) & (area > 0.18)))) | (
            area > 6
        )
    # Leave enough headroom for the 1/8 m horizontal quantisation.
    keep &= np.max(np.abs(pos[:, :, ::2]), axis=(1, 2)) < 4095
    vertices = tris[keep].reshape(-1, 16)
    packed = pack(vertices)
    if name == "landmarks":
        local = np.repeat(civic[keep], 3)
        relative = vertices[local, :3] - CIVIC_ORIGIN
        if np.max(np.abs(relative)) >= 127.99:
            raise ValueError("Civic Heart geometry exceeds the local coordinate grid.")
        packed[local, :3] = np.rint(relative * 256)
        packed[local, 3] |= CIVIC_BIT
    print(name, len(vertices) // 3, "triangles")
    return packed


def pack(vertices):
    packed = np.empty((len(vertices), 8), dtype="<i2")
    packed[:, :4] = np.rint(vertices[:, :4] * [8, 64, 8, 1])
    packed[:, 4:6] = np.clip(np.rint(vertices[:, 8:10] * 16), -32767, 32767)
    rgba = packed.view("u1")[:, 12:]
    rgba[:, :3] = np.rint(np.clip(vertices[:, 12:15], 0, 1) * 255)
    rgba[:, 3] = np.rint(np.clip(vertices[:, 7], 0, 15.9) * 16)
    return packed


def canopies():
    # An eight-face crown replaces each high-detail vegetation template.
    faces = []
    for i in range(4):
        a, b = i * np.pi / 2, (i + 1) * np.pi / 2
        for h in [0.03, 1]:
            faces.extend(
                [(np.cos(a), 0.55, np.sin(a)), (np.cos(b), 0.55, np.sin(b)), (0, h, 0)]
            )
    for template in range(12):
        inst = np.fromfile(DATA / f"tree{template}.inst", "<f4").reshape(-1, 8)
        inst = inst[np.hypot(inst[:, 0], inst[:, 2]) < 1660]
        # The regional tree scatter predates the shared podium. Remove ground
        # trees inside its envelope so their tips don't cross the rooftop deck.
        delta = inst[:, (0, 2)] - CIVIC_ORIGIN[[0, 2]]
        inside = (np.abs(delta @ [0.62, 0.785]) < 55) & (
            np.abs(delta @ [0.785, -0.62]) < 20
        )
        inst = inst[~inside]
        original = np.fromfile(DATA / f"tree{template}.bin", "<f4").reshape(-1, 16)
        canopy = original[original[:, 3] == 6]
        scale = canopy[:, :3].max(0) * [0.87, 1.0, 0.87]
        verts = np.zeros((len(inst), 24, 16), dtype="f")
        verts[:, :, :3] = inst[:, None, :3] + inst[:, None, 3:4] * (faces * scale)
        verts[:, :, 3] = 6
        verts[:, :, 12:15] = inst[:, None, 5:8] * canopy[:, 12:15].mean(0) * 1.26
        yield pack(verts.reshape(-1, 16))


def textures():
    # The trusted source atlas is 16k. Request a quarter-scale JPEG decode.
    Image.MAX_IMAGE_PIXELS = 16384**2
    with Image.open(DATA / "ground.jpg") as atlas:
        assert atlas.size == (16384, 16384)
        atlas.draft("RGB", (4096, 4096))
        atlas.crop((1024, 1024, 3072, 3072)).save(HERE / "ground.jpg", quality=90)
    sky = np.memmap(DATA / "sky.rgba16", "<f2", "r", shape=(2051, 8192, 4))
    light = sky[:2048, :, :3].reshape(512, 4, 2048, 4, 3).mean(axis=(1, 3), dtype="f")
    sky_rgb = np.sqrt(light / (0.62 + light))
    Image.fromarray(np.rint(255 * sky_rgb).astype("u1")).save(
        HERE / "sky.jpg", quality=95
    )


def export_city(path):
    with (
        path.open("wb") as raw,
        gzip.GzipFile(
            filename="", fileobj=raw, mode="wb", mtime=0, compresslevel=5
        ) as stream,
    ):
        for source in ("landmarks", "geo", "life"):
            stream.write(mesh(source))
        for crowns in canopies():
            stream.write(crowns)


if __name__ == "__main__":
    export_city(HERE / "city.gz")
    textures()

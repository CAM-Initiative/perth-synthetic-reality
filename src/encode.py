"""Encode a contiguous frame stream, optionally while the GPU is still writing it."""

import subprocess
import sys
import time
from pathlib import Path

MASTER = Path("film/Perth - Synthetic Reality.mp4")
SOCIAL = Path("film/Perth - The Reveal.mp4")
CREDIT = (
    "Map data © OpenStreetMap contributors, ODbL 1.0, https://www.openstreetmap.org/copyright. "
    "Microsoft Global ML Building Footprints, CDLA-Permissive-2.0. "
    "Terrain produced using Copernicus WorldDEM-30 © DLR e.V. 2010-2014 and © Airbus Defence and Space GmbH "
    "2014-2018 provided under COPERNICUS by the European Union and ESA; all rights reserved. "
    "Industrial Sunset (Pure Sky) by Sergej Majboroda and Jarod Guest, Poly Haven CC0."
)
FFMPEG = ["ffmpeg", "-nostdin", "-hide_banner", "-loglevel", "error", "-y"]
VIDEO = [
    "-an",
    "-vf",
    "scale=in_range=full:out_range=tv:in_color_matrix=bt601:out_color_matrix=bt709,format=yuv420p",
    "-colorspace",
    "bt709",
    "-color_primaries",
    "bt709",
    "-color_trc",
    "bt709",
    "-c:v",
    "libx264",
    "-threads",
    "6",
    "-preset",
    "medium",
    "-crf",
    "15",
    "-g",
    "48",
    "-video_track_timescale",
    "24000",
]


def encode_sequence(files, target, follow, video_options=VIDEO):
    cmd = (
        FFMPEG
        + ["-f", "image2pipe", "-framerate", "24", "-vcodec", "mjpeg", "-i", "pipe:0"]
        + video_options
        + [str(target)]
    )
    with subprocess.Popen(cmd, stdin=subprocess.PIPE) as proc:
        for frame, path in enumerate(files):
            started = time.monotonic()
            while follow and not path.exists() and time.monotonic() - started < 900:
                time.sleep(0.25)
            proc.stdin.write(path.read_bytes())
            if frame % 96 == 95:
                print(target, frame + 1, flush=True)
        proc.stdin.close()
        if proc.wait():
            raise RuntimeError("H.264 encoding failed")


def mux(video, audio, target, title):
    tmp = target.with_suffix(".partial.mp4")
    cmd = (
        FFMPEG
        + video
        + [
            "-i",
            audio,
            "-map",
            "0:v:0",
            "-map",
            "1:a:0",
            "-c:v",
            "copy",
            "-c:a",
            "aac",
            "-b:a",
            "320k",
            "-movflags",
            "+faststart",
            "-metadata",
            "title=" + title,
            "-metadata",
            "comment=" + CREDIT,
            str(tmp),
        ]
    )
    subprocess.run(cmd, check=True)
    tmp.replace(target)
    print("Finished", target, flush=True)


def master():
    files = [Path("film/frames") / f"{i:04d}.jpg" for i in range(960)]
    encode_sequence(files, Path("build/flight.mp4"), "--follow" in sys.argv)
    mux(["-i", "build/flight.mp4"], "data/audio40.wav", MASTER, "Perth: Synthetic Reality")


def drive(share=False):
    # Keep renders from the original --drive plate separate from the live cockpit.
    root = Path("build/drive")
    files = [root / "frames" / f"{i:04d}.jpg" for i in range(960)]
    label = "1080p" if share else "4K"
    video = root / ("drive-share.mp4" if share else "drive.mp4")
    options = VIDEO.copy()
    if share:
        vf = options.index("-vf") + 1
        options[vf] = options[vf].replace("scale=", "scale=1920:1080:flags=lanczos:")
        options[options.index("-crf") + 1] = "19"
    encode_sequence(files, video, "--follow" in sys.argv, options)
    mux(
        ["-i", str(video)],
        str(root / "audio.wav"),
        Path(f"film/Perth - Riverside Drive (legacy) {label}.mp4"),
        "Perth — Riverside Drive (legacy)",
    )


def reveal():
    files = [Path("build/reveal") / f"{i:04d}.jpg" for i in range(960, 1440)]
    encode_sequence(files, Path("build/reveal.mp4"), "--follow" in sys.argv)
    Path("build/join.txt").write_text("file 'flight.mp4'\nfile 'reveal.mp4'\n")
    mux(
        ["-f", "concat", "-safe", "0", "-i", "build/join.txt"],
        "data/audio.wav",
        SOCIAL,
        "Perth: Synthetic Reality — The Reveal",
    )


if __name__ == "__main__":
    if "drive" in sys.argv:
        drive("--share" in sys.argv)
    elif "reveal" in sys.argv:
        reveal()
    else:
        master()

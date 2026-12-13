"""Check the finished extended film, including its deliberately stationary sections."""

import json
import subprocess
import sys
import time
from fractions import Fraction
from pathlib import Path

import numpy as np
from encode import MASTER, SOCIAL


def decode(path, count):
    metadata = json.loads(
        subprocess.check_output(
            ["ffprobe", "-v", "error", "-show_streams", "-show_format", "-of", "json", str(path)]
        )
    )
    (video,) = [s for s in metadata["streams"] if s["codec_type"] == "video"]
    (audio,) = [s for s in metadata["streams"] if s["codec_type"] == "audio"]
    assert (video["width"], video["height"]) == (3840, 2160)
    assert Fraction(video["avg_frame_rate"]) == Fraction(24)
    assert audio["channels"] == 2 and int(audio["sample_rate"]) == 48000
    assert abs(float(video["start_time"]) - float(audio["start_time"])) < 0.05
    assert all(abs(float(s["duration"]) - count / 24) < 0.06 for s in (video, audio, metadata["format"]))
    raw = subprocess.check_output(
        [
            "ffmpeg",
            "-nostdin",
            "-v",
            "error",
            "-xerror",
            "-i",
            str(path),
            "-map",
            "0:v:0",
            "-vf",
            "scale=160:90:flags=area,format=gray",
            "-fps_mode",
            "passthrough",
            "-f",
            "rawvideo",
            "pipe:1",
            "-map",
            "0:a:0",
            "-f",
            "null",
            "-",
        ]
    )
    frames = np.frombuffer(raw, np.uint8).reshape(-1, 90, 160)
    assert len(frames) == count and frames.std(axis=(1, 2)).min() > 2
    return metadata, frames


def main():
    _, flight = decode(MASTER, 960)
    deadline = time.monotonic() + 600
    while "--follow" in sys.argv and not SOCIAL.exists() and time.monotonic() < deadline:
        time.sleep(0.5)
    probe, extended = decode(SOCIAL, 1440)
    matches = bool(np.array_equal(flight, extended[:960]))
    assert matches, "Opening 960 frames differ between movies"
    # Ignore the labels and timeline for freeze and night checks.
    view = extended[:, 8:72, 5:-5].astype(np.float32)
    freeze = float(np.abs(view[980:1079] - view[980]).mean())
    orbit = float(np.abs(view[1100] - view[1319]).mean())
    card = float(np.abs(view[1342:] - view[1342]).mean())
    assert freeze < 1.5 and orbit > 12 and card < 1.5
    stats = {
        "passed": True,
        "decoded_frames": len(extended),
        "first_960_decoded_thumbnails_match": matches,
        "hold_mean_absolute_change": freeze,
        "orbit_mean_absolute_change": orbit,
        "source_card_mean_absolute_change": card,
        "ffprobe": probe,
    }
    Path("film/verification/reveal.json").write_text(json.dumps(stats, indent=2) + "\n")
    print(
        "PASS. Decoded 1440 frames with stereo audio. Verified opening, hold, lighting change and end card."
    )


if __name__ == "__main__":
    main()

"""Decode the two social exports and check the picture edit, audio and subtitles."""

import json
import re
import subprocess
from fractions import Fraction
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw

BASE = Path("film/social/Perth - 4x5")
REPORT = Path("film/verification")
FPS, LENGTH, SR = 24, 60, 48000


def captions(text):
    def seconds(stamp):
        assert re.fullmatch(r"00:00:[0-5]\d,\d{3}|00:01:00,000", stamp), stamp
        return int(stamp[3:5]) * 60 + float(stamp[6:].replace(",", "."))

    cues = []
    end = 0
    for i, block in enumerate(re.split(r"\n\s*\n", text.strip()), 1):
        index, timing, *lines = block.splitlines()
        assert int(index) == i and " ".join(lines).strip(), f"Missing caption {i}"
        start, stop = map(seconds, timing.split(" --> "))
        assert end <= start < stop <= LENGTH, timing
        cues.append((start, stop))
        end = stop
    assert cues[0][0] < 4 and end > 55, "Subtitles do not cover the opening and closing"
    for word in ("astra", "perth", "claude", "openstreetmap", "footprints", "elevation"):
        assert word in text.lower(), f"Missing {word} in subtitles"
    return cues


def media(path, *args):
    return subprocess.check_output(
        ["ffmpeg", "-nostdin", "-v", "error", "-xerror", "-i", str(path), *args, "pipe:1"]
    )


def decode(path):
    probe = json.loads(
        subprocess.check_output(
            ["ffprobe", "-v", "error", "-show_streams", "-show_format", "-of", "json", str(path)]
        )
    )
    (video,) = [s for s in probe["streams"] if s["codec_type"] == "video"]
    (audio,) = [s for s in probe["streams"] if s["codec_type"] == "audio"]
    assert (video["width"], video["height"], video["codec_name"]) == (1080, 1350, "h264")
    assert video.get("sample_aspect_ratio", "1:1") in ("1:1", "N/A")
    assert all(Fraction(video[key]) == FPS for key in ("avg_frame_rate", "r_frame_rate"))
    assert int(audio["sample_rate"]) == SR and audio["channels"] == 2
    for stream in (audio, video, probe["format"]):
        assert abs(float(stream["duration"]) - LENGTH) < 1 / FPS, path
        assert abs(float(stream["start_time"])) < 1 / FPS, path
    raw = media(
        path,
        "-map",
        "0:v:0",
        "-vf",
        "scale=128:160:flags=area,format=gray",
        "-fps_mode",
        "passthrough",
        "-f",
        "rawvideo",
    )
    frames = np.frombuffer(raw, np.uint8).reshape(-1, 160, 128)
    assert len(frames) == FPS * LENGTH and frames.std(axis=(1, 2)).min() > 2, path
    pcm = np.frombuffer(media(path, "-map", "0:a:0", "-f", "f32le"), "<f4").reshape(-1, 2)
    assert abs(len(pcm) - SR * LENGTH) < 1024, "Truncated audio"
    rms = np.sqrt(np.mean(pcm**2, axis=0, dtype=np.float64))
    assert np.all(rms > 0.001) and np.max(np.abs(pcm)) < 1.0, f"Check audio levels in {path}"
    return (
        frames,
        pcm,
        {
            "ffprobe": probe,
            "decoded_frames": len(frames),
            "stereo_samples": len(pcm),
            "channel_rms_dbfs": (20 * np.log10(rms)).tolist(),
            "sample_peak_dbfs": float(20 * np.log10(np.abs(pcm).max())),
        },
    )


def edit_checks(frames):
    view = frames.astype(np.int16)

    # Exclude transitions and compare every interior frame with the start of each hold.
    def hold(start, stop):
        return float(np.abs(view[start:stop] - view[start]).mean(axis=(1, 2)).max())

    freeze = hold(41 * FPS, 45 * FPS)
    card = hold(57 * FPS, 60 * FPS)
    change = float((view[46 * FPS] - view[54 * FPS]).mean())
    drops = int(np.count_nonzero(np.all(np.diff(view[: 40 * FPS], axis=0) == 0, axis=(1, 2))))
    assert drops == 0, f"{drops} duplicate thumbnails in the flight"
    assert freeze < 1.5 and card < 1.5, f"Unexpected movement in stills: {freeze}, {card}"
    assert change > 12, "Orbit did not transition to night"
    return {
        "duplicate_flight_frames": drops,
        "max_freeze_change": freeze,
        "max_card_change": card,
        "orbit_luma_drop": change,
    }


def contact_sheet(path):
    seconds = [1, 3, 8, 13, 17, 20, 23, 25, 28, 31, 36, 42, 46, 49, 53, 58]
    choices = "+".join(f"eq(n\\,{t * FPS})" for t in seconds)
    w, h = 252, 315
    raw = media(
        path,
        "-map",
        "0:v:0",
        "-vf",
        f"select={choices},scale={w}:{h}:flags=lanczos",
        "-fps_mode",
        "passthrough",
        "-pix_fmt",
        "rgb24",
        "-f",
        "rawvideo",
    )
    frames = np.frombuffer(raw, np.uint8).reshape(len(seconds), h, w, 3)
    sheet = Image.new("RGB", (4 * w, 4 * (h + 20)), "#11161b")
    draw = ImageDraw.Draw(sheet)
    for i, (frame, t) in enumerate(zip(frames, seconds)):
        x, y = i % 4 * w, i // 4 * (h + 20)
        sheet.paste(Image.fromarray(frame), (x, y))
        draw.text((x + 6, y + h + 3), f"00:{t:02d}", fill="white")
    sheet.save(REPORT / "portrait-review.jpg", quality=93)


def main():
    if not __debug__:
        raise RuntimeError("Run without -O to enable checks")
    cues = captions(BASE.with_suffix(".srt").read_text(encoding="utf-8-sig"))
    narrated = BASE.with_name(BASE.name + " narrated.mp4")
    clean, bed, clean_stats = decode(BASE.with_suffix(".mp4"))
    voice, mix, voice_stats = decode(narrated)
    edit = edit_checks(clean)
    # Four stages of the map graphic appear above the narrated cut only.
    map_times = np.array([20, 23, 25, 28]) * FPS
    maps = voice[map_times, :60].astype(np.int16)
    map_delta = np.abs(maps - clean[map_times, :60]).mean(axis=(1, 2))
    assert np.min(map_delta) > 12, "Missing map illustration"
    assert np.min(np.abs(np.diff(maps, axis=0)).mean(axis=(1, 2))) > 9, "Map stages unchanged"
    edit["map_luma_differences"] = map_delta.tolist()
    n = min(len(bed), len(mix))
    correlation = float(np.corrcoef(bed[:n, 0], mix[:n, 0])[0, 1])
    assert abs(correlation) < 0.98, "Narrated version has the same soundtrack"
    # At subtitle midpoints, foreground letters should change high-contrast pixels.
    times = [int((a + b) * FPS / 2) for a, b in cues]
    # Restrict this test to the caption strip to exclude the animated map.
    diff = np.abs(voice[times, 109:143].astype(np.int16) - clean[times, 109:143])
    visible = int(np.count_nonzero((diff > 40).sum(axis=(1, 2)) > 10))
    assert visible >= len(cues) * 0.9, f"Check burned captions: {visible}/{len(cues)} visible"
    contact_sheet(narrated)
    stats = {
        "passed": True,
        "ambient": clean_stats,
        "narrated": voice_stats,
        "cues": len(cues),
        "visible_cue_samples": visible,
        "audio_correlation": correlation,
        "edit": edit,
    }
    (REPORT / "portrait-checks.json").write_text(json.dumps(stats, indent=2) + "\n")
    print(f"PASS. Two complete portrait films. {visible}/{len(cues)} cue samples visible.")


if __name__ == "__main__":
    main()

"""Decode and compare the frame sequence and its delivery movie.

Run with the life Python environment. ffprobe and ffmpeg must be on PATH.
The JSON report includes ffprobe's full stream and container descriptions.
"""

import argparse
from concurrent.futures import ThreadPoolExecutor
from fractions import Fraction
import json
from pathlib import Path
import subprocess
import sys

import numpy as np
from PIL import Image, ImageStat

THUMB = (160, 90)


def decode_frame(path):
    with Image.open(path) as image:
        if image.format != "JPEG":
            raise ValueError(f"Expected JPEG at {path}")
        image.load()
        gray = image.convert("L")
        stats = ImageStat.Stat(gray)
        thumb = np.asarray(gray.resize(THUMB, Image.Resampling.BOX), np.uint8)
        return image.size, stats.mean[0], stats.stddev[0], thumb


def examine_sequence(folder, count, jobs, errors):
    paths = [folder / f"{n:04d}.jpg" for n in range(count)]
    missing = [p.name for p in paths if not p.is_file()]
    extras = sorted(p.name for p in set(folder.glob("*.jpg")).difference(paths))
    if missing or extras:
        raise ValueError(f"Frame sequence mismatch. Missing {missing[:16]}, extra {extras[:16]}")
    with ThreadPoolExecutor(jobs) as pool:
        decoded = list(pool.map(decode_frame, paths))
    sizes, means, deviations, thumbs = zip(*decoded)
    if any(s != sizes[0] for s in sizes):
        errors.append("Frame dimensions change within the sequence.")
    if sizes[0] not in ((3840, 2160), (1920, 1080)):
        errors.append(f"Unexpected pixel dimensions {sizes[0]}.")
    means = np.asarray(means)
    deviations = np.asarray(deviations)
    blank = np.flatnonzero((means < 5) | (means > 250) | (deviations < 2)).tolist()
    thumbs = np.stack(thumbs)
    delta = np.abs(np.diff(thumbs.astype(np.int16), axis=0)).mean(axis=(1, 2))
    duplicates = (np.flatnonzero(delta == 0) + 1).tolist()
    outliers = []
    for k, val in enumerate(delta):
        # Local motion changes during the banking turn. Test against neighbours,
        # excluding this transition, and impose a noise floor for nearly static views.
        adjacent = np.concatenate((delta[max(0, k - 12) : k], delta[k + 1 : k + 13]))
        if len(adjacent) < 3:
            continue
        baseline = np.median(adjacent)
        mad = np.median(np.abs(adjacent - baseline))
        if val > max(5.0, 2.5 * baseline, baseline + 10 * mad):
            outliers.append(
                dict(
                    frame=k + 1, luma_change=round(float(val), 3), local_median=round(float(baseline), 3)
                )
            )
    if blank or duplicates or outliers:
        errors.append(
            "Review blank frames, exact thumbnail duplicates or sudden changes in the sequence."
        )
    stats = dict(
        count=count,
        first=paths[0].name,
        last=paths[-1].name,
        dimensions=sizes[0],
        frame_mean_luma_range=[float(means.min()), float(means.max())],
        minimum_luma_stddev=float(deviations.min()),
        blank=blank,
        consecutive_duplicate_thumbnails=duplicates,
        temporal_outliers=outliers,
        consecutive_mean_absolute_luma_difference_percentiles=dict(
            zip(["minimum", "median", "p95", "maximum"], np.percentile(delta, [0, 50, 95, 100]).tolist())
        ),
    )
    return stats, thumbs


def examine_movie(path, frames, thumbs, fps, errors):
    probe = json.loads(
        subprocess.check_output(
            ["ffprobe", "-v", "error", "-show_streams", "-show_format", "-of", "json", str(path)]
        )
    )
    (video,) = [s for s in probe["streams"] if s["codec_type"] == "video"]
    (audio,) = [s for s in probe["streams"] if s["codec_type"] == "audio"]
    if (video["width"], video["height"]) != frames["dimensions"]:
        errors.append("Movie size and source frame size differ.")
    if Fraction(video["avg_frame_rate"]) != fps or Fraction(video["r_frame_rate"]) != fps:
        errors.append(f"Expected {fps} frames per second.")
    if audio.get("channels") != 2 or int(audio["sample_rate"]) != 48000:
        errors.append("Expected a stereo 48 kHz track.")
    for name, record in [("container", probe["format"]), ("video", video), ("audio", audio)]:
        expected = frames["count"] / fps
        seconds = float(record.get("duration", probe["format"]["duration"]))
        if abs(seconds - expected) > 0.075:
            errors.append(f"{name} duration {seconds} differs from expected {expected}.")
    if abs(float(video.get("start_time", 0)) - float(audio.get("start_time", 0))) > 0.05:
        errors.append("Stream starts differ by more than 50 ms.")
    # Decode every compressed video frame, in order, and decode the full audio side
    # by side. Avoid storing the full movie in memory. Check for codec errors.
    raw = subprocess.check_output(
        [
            "ffmpeg",
            "-nostdin",
            "-hide_banner",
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
    movie = np.frombuffer(raw, dtype=np.uint8).reshape(-1, THUMB[1], THUMB[0])
    comparison = {"decoded_frames": len(movie)}
    if len(movie) != len(thumbs):
        errors.append(f"Decoded {len(movie)} frames from movie, expected {len(thumbs)}.")
    else:
        discrepancy = np.abs(movie.astype(np.int16) - thumbs).mean(axis=(1, 2))
        comparison["source_vs_movie_luma_mean_abs_error"] = float(discrepancy.mean())
        comparison["source_vs_movie_luma_max_frame_error"] = float(discrepancy.max())
        comparison["largest_error_index"] = int(discrepancy.argmax())
        if discrepancy.max() > 12:
            errors.append("Movie differs substantially from JPEG frames. Review encoding and timing.")
    return probe, comparison


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("frames", type=Path)
    cli.add_argument("movie", type=Path)
    cli.add_argument("--json", type=Path, help="Write full JSON report here instead of stdout.")
    cli.add_argument("--jobs", type=int, default=5)
    cli.add_argument("--count", type=int, default=960)
    cli.add_argument("--fps", type=int, default=24)
    args = cli.parse_args()
    errors = []
    report = {"errors": errors}
    try:
        frames, thumbs = examine_sequence(args.frames, args.count, args.jobs, errors)
        report["frames"] = frames
        report["ffprobe"], report["movie_check"] = examine_movie(
            args.movie, frames, thumbs, args.fps, errors
        )
    except (OSError, ValueError, IndexError, KeyError, subprocess.CalledProcessError) as exc:
        errors.append(str(exc))
    report["passed"] = not errors
    body = json.dumps(report, indent=2) + "\n"
    if args.json:
        args.json.write_text(body)
        print(
            body if errors else f"PASS. Checked {args.count} JPEGs and decoded both streams. {args.json}"
        )
    else:
        print(body)
    return int(bool(errors))


if __name__ == "__main__":
    sys.exit(main())

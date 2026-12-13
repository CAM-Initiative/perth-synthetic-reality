"""Record the timed social read locally. Use the isolated Kokoro environment."""

import json
import re
import subprocess
from pathlib import Path

import numpy as np
import soundfile as sf
from kokoro_onnx import Kokoro

# A vertical bar splits a caption. A slash breaks a line inside a caption.
CUES = [
    (0.23, 4.23, "The hype is real!|Astra 6.3 is/just amazing!"),
    (
        4.42,
        11.90,
        "In about half an hour/of active work,|it built a 3D model/of Perth from scratch|and rendered this/flight in 4K.",
    ),
    (12.03, 14.68, "A usage limit split that/into two sessions."),
    (14.92, 18.90, "When I tried this with Claude,|it took me several/more hours."),
    (18.90, 23.83, "I asked Astra to use/OpenStreetMap|for Perth’s roads/and building footprints."),
    (
        24.02,
        29.18,
        "Elevation data/shaped the terrain.|Astra raised the outlines/into 3D buildings.",
    ),
    (29.40, 33.26, "It even wrote its own renderer|in C++ and Metal."),
    (
        33.48,
        39.59,
        "My M1 Max rendered|all 960 frames|in nine and a half minutes.",
    ),
    (40.10, 44.75, "Here’s my favourite part.|Let’s freeze time/over Elizabeth Quay."),
    (45.35, 49.76, "Even the ripples stop.|But I can still fly/around the city."),
    (50.08, 54.55, "And with one slider,|I can turn sunset/into night."),
    (55.28, 59.69, "Now it’s your turn.|Grab the code and demo/on GitHub!"),
]
READ = {
    "6.3": "six point three",
    "GitHub": "Git Hub",
    "OpenStreetMap": "Open Street Map",
    "4K": "four K",
    "3D": "three D",
    "C++": "C plus plus",
    "M1": "M one",
    "960": "nine hundred and sixty",
    "Quay": "Key",
    "’": "'",
}
WORK = Path("build/social")
DEST = Path("film/social")
RATE = 24000


def spoken(s):
    for k, v in READ.items():
        s = s.replace(k, v)
    return s.replace("/", " ")


def stamp(t):
    t = round(t * 1000)
    return f"00:{t // 60000:02}:{t // 1000 % 60:02},{t % 1000:03}"


def record():
    DEST.mkdir(parents=True, exist_ok=True)
    model = Kokoro(str(WORK / "kokoro-v1.0.onnx"), str(WORK / "voices-v1.0.bin"))
    track = np.zeros(RATE * 60, dtype=np.float32)
    captions = []
    script = ["PERTH  /  SYNTHETIC REALITY", "60-second voiceover   •   4:5", ""]
    for n, (start, stop, line) in enumerate(CUES):
        parts = line.split("|")
        text = " ".join(parts).replace("/", " ")
        script.extend([f"{stamp(start)[3:8]}  {text}", ""])
        speed = 1.0
        for count in range(4):
            a, sr = model.create(spoken(text), voice="am_puck", speed=speed, lang="en-us")
            assert sr == RATE
            # Retain the delivery while fitting the cut, without stretching the signal.
            ratio = len(a) / RATE / (stop - start)
            if 0.9 < ratio <= 1.0 or (speed <= 0.91 and ratio < 1):
                break
            speed = max(0.91, speed * ratio * 1.04)
        print(
            f"{n:2d} {start:5.2f} {len(a) / RATE:4.2f}s / {stop - start:4.2f}s  speed {speed:.3f}  {text}",
            flush=True,
        )
        assert start + len(a) / RATE <= stop + 0.12
        a[:120] *= np.linspace(0, 1, 120)
        a[-240:] *= np.linspace(1, 0, 240)
        a *= 0.122 / np.sqrt(np.mean(a * a))
        track[round(start * RATE) : round(start * RATE) + len(a)] = a
        # Snap phrase boundaries to a nearby break in speech.
        lengths = np.array(
            [
                len(re.sub(r"[^a-zA-Z]", "", model.tokenizer.phonemize(spoken(p), "en-us")))
                + 0.45 * len(spoken(p))
                for p in parts
            ]
        )
        bounds = [start]
        env = np.sqrt(np.mean(np.square(a[: len(a) // 240 * 240].reshape(-1, 240)), axis=1))
        for r in np.cumsum(lengths)[:-1] / lengths.sum():
            t = r * len(env)
            k = np.arange(max(2, int(t) - 22), min(len(env) - 2, int(t) + 23))
            idx = k[np.argmin(np.log(0.002 + env[k] + env[k - 1]) + 0.007 * np.square(k - t))]
            bounds.append(start + idx / 100.0)
        bounds.append(min(stop + 0.10, start + len(a) / RATE + 0.1))
        for p, lo, hi in zip(parts, bounds, bounds[1:]):
            captions.append([round(lo, 3), round(hi, 3), p.replace("/", "\n")])
    sf.write(WORK / "voice.wav", track, RATE, subtype="FLOAT")
    (WORK / "captions.json").write_text(json.dumps(captions, ensure_ascii=False, indent=2))
    (DEST / "Perth - 4x5.srt").write_text(
        "".join(
            f"{i}\n{stamp(lo)} --> {stamp(hi)}\n{s}\n\n"
            for i, (lo, hi, s) in enumerate(captions, 1)
        )
    )
    (DEST / "Perth - Script.txt").write_text("\n".join(script))
    # Level the narration, then duck the original stereo field under the voice.
    graph = (
        "[0:a]aresample=48000,highpass=f=76,acompressor=threshold=0.13:ratio=2.3:attack=12:release=105:makeup=1.6,"
        "pan=stereo|c0=c0|c1=c0,asplit=2[vo][key];"
        "[1:a]volume=0.47[bg];[bg][key]sidechaincompress=threshold=0.035:ratio=3:attack=35:release=500[amb];"
        "[vo][amb]amix=inputs=2:normalize=0,alimiter=limit=0.82:level=false:latency=1,atrim=duration=60[mix]"
    )
    subprocess.run(
        [
            "ffmpeg",
            "-y",
            "-loglevel",
            "error",
            "-i",
            WORK / "voice.wav",
            "-i",
            "data/audio.wav",
            "-filter_complex",
            graph,
            "-map",
            "[mix]",
            "-c:a",
            "pcm_s24le",
            WORK / "mix.wav",
        ],
        check=True,
    )


if __name__ == "__main__":
    record()

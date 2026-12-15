"""Synthesize the continuous 40 s Perth drive, inside a right-hand-drive car.

Run python scripts/drive_audio.py with NumPy, SciPy and FFmpeg installed.
The sound design is authored for this shot, independent of the aerial film.
"""

import subprocess
from pathlib import Path

import numpy as np
from scipy import signal

RATE = 48_000
TIME = np.arange(40 * RATE) / RATE
OUT = Path(__file__).resolve().parents[1] / "build/drive/audio.wav"


def mix_drive():
    rng = np.random.default_rng(603)

    def noise(lo, hi, size=TIME.size):
        sos = signal.butter(2, [lo, hi], "bandpass", fs=RATE, output="sos")
        x = signal.sosfilt(sos, rng.standard_normal(size, dtype=np.float32))
        return (x / x.std()).astype(np.float32)

    def envelope(times, values):
        f = np.interp(TIME, times, np.arange(len(times)))
        i = np.minimum(f.astype(int), len(times) - 2)
        w = 0.5 - 0.5 * np.cos(np.pi * (f - i))
        v = np.asarray(values)
        return ((1 - w) * v[i] + w * v[i + 1]).astype(np.float32)

    def drift(rate):
        times = np.arange(0, 40 + 1 / rate, 1 / rate)
        return envelope(times, rng.uniform(-1, 1, len(times)))

    def phase(hz):
        return np.cumsum(hz, dtype=np.float64) * (2 * np.pi / RATE)

    # Along-road speed from drive::position, before projection onto the x axis.
    speed = 11 + 0.05 * TIME
    load = envelope(
        [0, 3, 4.8, 5.4, 7, 12, 20, 24, 28, 35, 40],
        [0.63, 0.94, 0.78, 0.19, 0.61, 0.38, 0.2, 0.32, 0.85, 0.59, 0.28],
    )
    # One gentle upshift, with some slip under load.
    rpm = speed * envelope([4.8, 5.5], [175, 133]) + 145 * load

    # Four-stroke engine. Two firings per revolution, with a hint of uneven
    # combustion between cylinders and muffled induction noise on throttle.
    crank = phase((rpm + 11 * drift(1.7) + 6 * drift(13)) / 60)
    motor = np.zeros(TIME.size, dtype=np.float32)
    for order, gain in [
        (1, 0.048),
        (2, 0.37),
        (2.5, 0.055),
        (3, 0.063),
        (4, 0.19),
        (6, 0.105),
        (8, 0.064),
        (10, 0.039),
        (12, 0.022),
        (16, 0.012),
    ]:
        motor += gain * np.sin(order * crank + rng.uniform(0, 6.28) + 0.09 * drift(10))
    pulse = (0.5 + 0.5 * np.sin(2 * crank)) ** 3
    motor += (0.7 + 0.9 * pulse) * (0.19 * noise(77, 146) + 0.088 * noise(178, 415))
    motor *= (0.39 + 0.74 * load) * (1 + 0.05 * drift(3))
    mix = np.stack([motor, motor])

    # The low bands are shared through the chassis. The high bands have
    # more independent detail at each ear as air moves past the mirrors.
    rolls = phase(speed / 2.04)  # rolling circumference in metres
    asphalt = (speed / 12) * (1 + 0.11 * drift(0.72) + 0.08 * drift(6) + 0.04 * np.sin(rolls))
    wind = (speed / 12) ** 2 * (1 + 0.19 * drift(0.48) + 0.09 * drift(2.7))
    for low, high, gain, coherence, volume in [
        (34, 84, 0.18, 0.92, asphalt),
        (95, 240, 0.145, 0.78, asphalt),
        (220, 570, 0.093, 0.55, asphalt),
        (600, 1160, 0.045, 0.36, asphalt),
        (85, 350, 0.084, 0.74, wind),
        (465, 1880, 0.053, 0.35, wind),
        (1460, 4050, 0.026, 0.23, wind),
        (3650, 9100, 0.009, 0.11, wind),
    ]:
        centre = noise(low, high) * np.sqrt(coherence)
        for channel in mix:
            channel += gain * volume * (centre + np.sqrt(1 - coherence) * noise(low, high))

    # Small seams give two soft impulses, one for each axle. Low suspended
    # body resonance trails the short hit and the dashboard's faint rattle.
    t = TIME[: RATE // 2]
    for at, gain in [
        (2.4, 0.39),
        (7.15, 0.55),
        (7.73, 0.4),
        (13.1, 0.32),
        (17.43, 0.64),
        (22.8, 0.41),
        (27.2, 0.33),
        (30.34, 0.53),
        (30.9, 0.4),
        (37.2, 0.53),
    ]:
        side = rng.uniform(-0.27, 0.27)
        for axle in (0, 1):
            start = int(RATE * (at + axle * 2.72 / speed[int(at * RATE)]))
            impact = np.sin(2 * np.pi * (58 * t + 0.44 * (1 - np.exp(-100 * t))))
            impact = (impact + 0.49 * noise(87, 175, t.size)) * np.exp(-20 * t)
            impact += 0.43 * noise(260, 1600, t.size) * np.exp(-75 * t)
            impact += 0.065 * noise(1850, 4540, t.size) * np.exp(-32 * t)
            mix[:, start : start + t.size] += (
                gain
                * (1 - axle * 0.21)
                * np.outer([1 - side, 1 + side], impact * (1 - np.exp(-650 * t)))
            )

    # Overtakers (+m/s) and oncoming cars (-m/s) pass the right window.
    # Integrate their separation along the road from the time of the pass.
    for at, velocity, offset, pitch, level in [
        (5.9, -12, 8, 88, 0.62),
        (9.5, 16, 3.5, 93, 1.04),
        (15.2, -12, 10, 73, 0.67),
        (20.1, -12, 8, 104, 0.55),
        (29, 16, 3.5, 76, 1.11),
        (32.7, -12, 8, 86, 0.65),
    ]:
        z = (TIME - at) * (11 - velocity + 0.025 * (TIME + at))
        distance = np.hypot(z, offset)
        engine = phase(pitch * (1 - (speed - velocity) * z / distance / 343))
        source = 0.18 * np.sin(engine) + 0.062 * np.sin(2 * engine)
        source += 0.29 * noise(105, 410) + 0.25 * noise(440, 1500) + 0.087 * noise(1420, 3450)
        direct = level * source * offset / distance
        # Direct sound through the window, then the far ear and a diffuse return.
        mix[1] += direct
        mix[0, 23:] += 0.52 * direct[:-23]
        mix[0, 1740:] += 0.19 * direct[:-1740]

    # Short, unequal reflections in the cabin. Keep space for AAC peaks.
    for side, delay in enumerate([197, 283]):
        mix[side, delay:] += 0.12 * mix[1 - side, :-delay]
        mix[side, 3 * delay :] -= 0.065 * mix[side, : -3 * delay]
    mix = signal.sosfilt(signal.butter(3, 30, "highpass", fs=RATE, output="sos"), mix)
    mix *= envelope([0, 0.38, 38.95, 40], [0, 1, 1, 0])
    return 0.78 * np.tanh(0.45 * mix)


if __name__ == "__main__":
    samples = mix_drive()
    OUT.parent.mkdir(exist_ok=True, parents=True)
    subprocess.run(
        [
            "ffmpeg",
            "-v",
            "error",
            "-y",
            "-f",
            "f32le",
            "-ar",
            str(RATE),
            "-ac",
            "2",
            "-i",
            "pipe:0",
            "-c:a",
            "pcm_s24le",
            str(OUT),
        ],
        input=samples.T.astype("<f4").tobytes(),
        check=True,
    )
    print(OUT)

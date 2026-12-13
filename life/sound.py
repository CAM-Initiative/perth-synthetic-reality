"""Aircraft interior / aerial ambience. All sources synthesized in the time domain."""

from pathlib import Path
import subprocess

import numpy as np
from scipy import signal

RATE = 48000
DURATION = 60
SIZE = RATE * DURATION
T = np.arange(SIZE, dtype=np.float64) / RATE
RNG = np.random.default_rng(871361)
OUTPUT = Path(__file__).resolve().parents[1] / "data"


def curve(knots, values):
    """Smooth automation without overshoot or discontinuities in the first derivative."""
    phase = np.interp(T, knots, np.arange(len(knots)))
    lo = np.minimum(phase.astype(int), len(knots) - 2)
    f = (1 - np.cos((phase - lo) * np.pi)) * 0.5
    vals = np.asarray(values)
    return (vals[lo] * (1 - f) + vals[lo + 1] * f).astype(np.float32)


def weather(rate):
    times = np.arange(0, DURATION + 2 / rate, 1 / rate)
    return curve(times, RNG.uniform(-1, 1, len(times)))


def band(low, high, sample=None):
    if sample is None:
        sample = RNG.standard_normal(SIZE, dtype=np.float32)
    sos = signal.butter(2, (low, high), fs=RATE, btype="bandpass", output="sos")
    vals = signal.sosfilt(sos, sample).astype(np.float32)
    return vals / vals.std()


def pan(source, p):
    return np.stack((source * np.sqrt(1 - p), source * np.sqrt(1 + p)), axis=0)


def broad(low, high, coherence=0.6):
    mono = band(low, high)
    private = np.stack([band(low, high), band(low, high)])
    return mono * np.sqrt(coherence) + private * np.sqrt(1 - coherence)


def phase(hz):
    return np.cumsum(hz, dtype=np.float64) * (2 * np.pi / RATE)


# Rotor speed remains governed during the collective changes. Subtle beating, a
# slightly unequal blade load and asynchronous air noise prevent mechanical loops.
anchors = [0, 5, 10, 15.5, 18, 22.5, 26.5, 30, 34, 39.5, 42, 45, 49, 54.8, 60]
load = curve(
    anchors, [0.97, 0.87, 0.75, 0.78, 0.99, 1.18, 1.14, 0.98, 0.88, 0.76, 0.76, 0.76, 0.82, 0.72, 0.65]
)
slip = curve(
    anchors,
    [0, 0.06, 0.16, 0.16, 0.08, -0.04, -0.12, -0.20, -0.36, -0.26, -0.2, -0.12, 0.08, 0.25, 0.15],
)
rpm = 6.41 + 0.013 * weather(2.2) + 0.025 * weather(0.41) + 0.009 * weather(13) - 0.042 * (load - 0.9)
shaft = phase(rpm)
blade = shaft * 4
blade_cycle = 0.48 + 0.52 * np.cos(blade + 0.28 * np.sin(shaft))
slap = (0.32 + 0.92 * blade_cycle**5) * (1 + 0.11 * np.sin(shaft))
low = np.zeros(SIZE, dtype=np.float32)
for i, amp in enumerate([0.64, 0.50, 0.31, 0.16, 0.14, 0.06, 0.05, 0.035, 0.024, 0.025, 0.011], 1):
    low += amp * np.sin(blade * i + RNG.random() * 3 + 0.17 * weather(3.2))
low += 0.34 * band(27, 83) + 0.35 * band(52, 134) * slap
low *= load * (1 + 0.11 * weather(0.81))
mix = pan(low, slip * 0.21)
mix += broad(98, 346) * (0.23 * slap + 0.10) * load
mix += broad(305, 1270, 0.38) * (0.21 * slap + 0.08) * load
mix += broad(850, 3400, 0.45) * (0.09 * slap + 0.035) * load
# Tail gear, turbine and transmission. The tonal layer is kept behind the air.
gear = phase(119.7 + 0.19 * weather(4) + 1.2 * (rpm - 6.41))
gear_noise = band(310, 510)
tail = 0.06 * np.sin(gear) + 0.037 * np.cos(gear * 2) + 0.013 * np.sin(gear * 4)
tail += 0.145 * gear_noise * (0.70 + 0.3 * np.sin(gear))
whine = phase(820 + 2.3 * weather(0.93) + 1.6 * weather(7.8) + 6.7 * load)
tail += 0.012 * np.cos(whine) + 0.007 * np.sin(whine * 1.99) + 0.048 * band(785, 890)
mix += pan(tail * (0.78 + 0.14 * weather(0.72)), 0.21 + 0.18 * slip)
# Wind buffeting, cabin air and muffled window hiss, stereo-uncorrelated at the top.
air = curve(anchors, [0.93, 1.12, 1.16, 1.11, 0.92, 0.8, 0.88, 1.01, 1.15, 1, 1, 1, 0.82, 0.95, 0.9])
gusts = air * (1 + 0.182 * weather(0.54) + 0.095 * weather(3.6) + 0.038 * weather(7.8))
mix += broad(34, 123, 0.70) * 0.27 * gusts
mix += broad(125, 725, 0.56) * 0.24 * gusts
mix += broad(500, 1880, 0.20) * 0.118 * gusts
mix += broad(1120, 4400, 0.11) * 0.056 * gusts
mix += broad(3750, 10700, 0.19) * 0.018 * gusts
# The city recedes over the Swan, then swells during the pass over the CBD.
city = curve(
    anchors, [0.6, 0.4, 0.14, 0.26, 0.72, 1, 0.9, 0.76, 0.58, 0.40, 0.31, 0.31, 0.61, 0.74, 0.64]
)
urban = broad(95, 280) * 0.25 + broad(216, 880, 0.36) * 0.18 + broad(830, 2910, 0.20) * 0.13
urban *= city * (1 + 0.16 * weather(0.6))
for at, spread, pitch, direction in [
    (3.5, 2, 71, 1),
    (12.8, 2.7, 88, -1),
    (19.7, 2.6, 118, 1),
    (22.3, 1.7, 92, -1),
    (26, 2.5, 94, 1),
    (32.4, 3.4, 68, 1),
]:
    dt = (T - at) / spread
    pan_pos = dt / np.sqrt(1 + dt * dt)
    motor = phase(pitch * (1 - 0.15 * pan_pos + 0.012 * weather(1.6)))
    body = 0.068 * np.sin(motor) + 0.04 * np.cos(motor * 2) + 0.018 * np.cos(motor * 3)
    urban += pan((body + 0.12 * band(275, 1120)) / (1 + dt * dt), 0.64 * direction * pan_pos)
# Early reflections inside an aircraft cabin and a slightly dark, distant exterior tail.
for side, delay in enumerate([0.0081, 0.0103]):
    for scale, gain in [(1, 0.09), (2.14, -0.045), (3.48, 0.022)]:
        frames = int(delay * scale * RATE)
        mix[side, frames:] += mix[1 - side, :-frames] * gain
mix *= curve([0, 39.68, 40.6, 44.5, 45.9, 54.0, 56, 60], [1, 1, 0.045, 0.045, 0.28, 0.20, 0.06, 0.01])
mix += urban * curve([0, 40, 41.5, 45, 53, 55, 57, 60], [1, 1, 0.57, 0.6, 0.86, 0.75, 0.34, 0.1])
mix += broad(90, 370, 0.80) * curve([0, 39, 41, 45, 50, 55, 59], [0, 0, 0.085, 0.12, 0.20, 0.08, 0.005])
mix = signal.sosfilt(signal.butter(3, 31, fs=RATE, btype="highpass", output="sos"), mix)
mix *= curve([0, 0.63, 58.2, 60], [0, 1, 1, 0])
mix = 0.92 * np.tanh(mix * 0.17)
for seconds, filename in [(60, "audio.wav"), (40, "audio40.wav")]:
    cut = mix[:, : RATE * seconds].copy()
    if seconds == 40:
        fade_len = int(0.86 * RATE)
        cut[:, -fade_len:] *= 0.5 + 0.5 * np.cos(np.linspace(0, np.pi, fade_len))
    subprocess.run(
        [
            "ffmpeg",
            "-hide_banner",
            "-loglevel",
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
            str(OUTPUT / filename),
        ],
        input=cut.T.astype("<f4").tobytes(),
        check=True,
    )
    print(
        filename,
        "peak dBFS",
        20 * np.log10(np.abs(cut).max()),
        "RMS dBFS",
        10 * np.log10((cut**2).mean()),
    )

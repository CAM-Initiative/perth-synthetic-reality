"""Verify the published GitHub link in the decoded last shot, including a small display."""

import sys
from pathlib import Path

import cv2

EXPECTED = "https://github.com/elcronos/perth-synthetic-reality"


def verify(path):
    movie = cv2.VideoCapture(str(path))
    if not movie.isOpened():
        raise ValueError(f"Cannot load {path}")
    try:
        for t in (56, 58, 59.75):
            movie.set(cv2.CAP_PROP_POS_MSEC, t * 1000)
            ok, frame = movie.read()
            if not ok:
                raise ValueError(f"Missing frame at {t} in {path}")
            for scale in (1, 0.5):
                sample = cv2.resize(frame, None, fx=scale, fy=scale, interpolation=cv2.INTER_AREA)
                address, _, _ = cv2.QRCodeDetector().detectAndDecode(sample)
                if address != EXPECTED:
                    raise ValueError(f"QR check failed in {path} at {t}s, scale {scale}")
        print(f"Verified GitHub QR on six samples in {path}")
    finally:
        movie.release()


if __name__ == "__main__":
    for name in sys.argv[1:] or [
        "film/Perth - The Reveal.mp4",
        "film/social/Perth - 4x5.mp4",
        "film/social/Perth - 4x5 narrated.mp4",
    ]:
        verify(Path(name))

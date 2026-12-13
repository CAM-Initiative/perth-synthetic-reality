from PIL import Image, ImageDraw
from pathlib import Path
import sys

root = Path(sys.argv[1])
paths = sorted(root.glob("*.jpg"))[:: int(sys.argv[2]) if len(sys.argv) > 2 else 1]
width = int(sys.argv[3]) if len(sys.argv) > 3 else 512
height = width * 9 // 16
out = Image.new("RGB", (width * 3, (height + 22) * ((len(paths) + 2) // 3)))
draw = ImageDraw.Draw(out)
for i, path in enumerate(paths):
    pic = Image.open(path)
    pic.draft("RGB", (width, height))
    x, y = i % 3 * width, i // 3 * (height + 22)
    out.paste(pic.resize((width, height), Image.Resampling.LANCZOS), (x, y))
    draw.text((x + 5, y + height + 3), f"{path.stem}    {int(path.stem) / 24:.2f}s", fill="white")
out.save(root / "sheet.png")

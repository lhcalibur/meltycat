import sys
from pathlib import Path
from PIL import Image
root = Path(sys.argv[1])
before = after = 0
for png in sorted(root.rglob("*.png")):
    if png.name == "meltycat-icon.png":
        continue
    im = Image.open(png)
    out = png.with_suffix(".webp")
    im.save(out, "WEBP", quality=88, alpha_quality=100, method=6)
    before += png.stat().st_size
    after += out.stat().st_size
    png.unlink()
print(f"{before/1e6:.1f} MB -> {after/1e6:.1f} MB")

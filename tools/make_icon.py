#!/usr/bin/env python3
"""Generate the iPad app icon from the instrument's own geometry.

The icon is the product: six concentric strings on an ivory plate, with the
balls that play them. Drawn here rather than hand-exported so it stays in sync
with kStringR / the ball colours in PluginEditor.h.
"""
from PIL import Image, ImageDraw
import pathlib

S = 1024
PAPER = (247, 244, 237)
INK = (29, 28, 25)
BALLS = [(196, 22, 92), (42, 91, 168), (204, 138, 20)]

# kStringR in the model, 0.260 .. 0.880 of the plate radius
STRINGS = [0.260, 0.384, 0.508, 0.632, 0.756, 0.880]

img = Image.new("RGB", (S, S), PAPER)
d = ImageDraw.Draw(img)

cx = cy = S / 2
R = S * 0.46

# rim
d.ellipse([cx - R, cy - R, cx + R, cy + R], outline=INK, width=int(S * 0.016))
# strings
for r in STRINGS:
    rr = R * r
    d.ellipse([cx - rr, cy - rr, cx + rr, cy + rr], outline=INK, width=max(2, int(S * 0.004)))
# hub
d.ellipse([cx - S * 0.012, cy - S * 0.012, cx + S * 0.012, cy + S * 0.012], fill=INK)

# three balls on the plate, offset from each other like the voices
import math
for i, col in enumerate(BALLS):
    ang = math.radians(-120 + i * 105 + 8)
    rad = R * [0.72, 0.55, 0.40][i]
    x, y = cx + math.cos(ang) * rad, cy + math.sin(ang) * rad
    br = S * 0.030
    d.ellipse([x - br, y - br, x + br, y + br], fill=col)

out = pathlib.Path(__file__).resolve().parent.parent / "assets"
out.mkdir(exist_ok=True)
img.save(out / "icon-1024.png")
img.resize((256, 256), Image.LANCZOS).save(out / "icon-256.png")
print("wrote", out / "icon-1024.png")

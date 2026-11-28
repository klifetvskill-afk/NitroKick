#!/usr/bin/env python3
"""Converts PPM screenshots (+ text sidecar) from inktest into PNGs and builds a contact sheet."""
import sys, os, glob
from PIL import Image, ImageDraw, ImageFont

d = sys.argv[1]
FONT = "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf"
SCALE = 2
fonts = {}
def font(h):
    k = max(6, int(h * SCALE * 1.05))
    if k not in fonts: fonts[k] = ImageFont.truetype(FONT, k)
    return fonts[k]

out = []
for ppm in sorted(glob.glob(os.path.join(d, "*.ppm"))):
    im = Image.open(ppm).convert("RGBA").resize(None or (Image.open(ppm).width * SCALE, Image.open(ppm).height * SCALE), Image.NEAREST)
    layer = Image.new("RGBA", im.size, (0, 0, 0, 0))
    dr = ImageDraw.Draw(layer)
    txt = ppm + ".txt"
    if os.path.exists(txt):
        for line in open(txt, encoding="utf-8", errors="replace"):
            p = line.rstrip("\n").split("\t", 5)
            if len(p) < 6: continue
            x, y, h, c, al, s = float(p[0]), float(p[1]), float(p[2]), int(p[3]), int(p[4]), p[5]
            col = (c & 255, (c >> 8) & 255, (c >> 16) & 255, (c >> 24) & 255)
            f = font(h)
            w = dr.textlength(s, font=f)
            xx = x * SCALE - (w / 2 if al == 1 else (w if al == 2 else 0))
            dr.text((xx, y * SCALE - h * SCALE * 0.2), s, font=f, fill=col)
    im = Image.alpha_composite(im, layer).convert("RGB")
    png = ppm[:-4] + ".png"
    im.save(png)
    out.append(png)
print("\n".join(out))

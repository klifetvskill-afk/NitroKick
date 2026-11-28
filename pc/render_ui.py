# Zeichnet die protokollierten 2D-Befehle (pc/ui_log.c) und kombiniert sie mit dem 3D-Bild
import sys, glob, os
from PIL import Image, ImageDraw, ImageFont
FONT = '/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf'
_fonts = {}
def font(px):
    px = max(6, int(round(px)))
    if px not in _fonts: _fonts[px] = ImageFont.truetype(FONT, px)
    return _fonts[px]
def col(u):
    u = int(u); return (u & 255, (u >> 8) & 255, (u >> 16) & 255, (u >> 24) & 255)
def draw(base, cmds, S=3):
    W, H = base.size
    img = base.convert('RGBA').resize((W * S, H * S), Image.NEAREST)
    for line in cmds:
        p = line.rstrip('\n').split(' ')
        t = p[0]
        layer = Image.new('RGBA', img.size, (0, 0, 0, 0)); d = ImageDraw.Draw(layer)
        if t == 'R':
            x, y, w, h = [float(v) * S for v in p[1:5]]
            if w > 0 and h > 0: d.rectangle([x, y, x + w - 1, y + h - 1], fill=col(p[5]))
        elif t == 'G':
            x, y, w, h = [float(v) * S for v in p[1:5]]
            tl, tr, bl, br = [col(v) for v in p[5:9]]
            if w < 1 or h < 1: continue
            g = Image.new('RGBA', (2, 2)); g.putpixel((0, 0), tl); g.putpixel((1, 0), tr); g.putpixel((0, 1), bl); g.putpixel((1, 1), br)
            g = g.resize((int(w), int(h)), Image.BILINEAR)
            layer.paste(g, (int(x), int(y)))
        elif t == 'C':
            x, y, r = [float(v) * S for v in p[1:4]]
            d.ellipse([x - r, y - r, x + r, y + r], fill=col(p[4]))
        elif t == 'T':
            pts = [float(v) * S for v in p[1:7]]
            d.polygon([(pts[0], pts[1]), (pts[2], pts[3]), (pts[4], pts[5])], fill=col(p[7]))
        elif t == 'L':
            x0, y0, x1, y1, w = [float(v) * S for v in p[1:6]]
            d.line([(x0, y0), (x1, y1)], fill=col(p[6]), width=max(1, int(w)))
        elif t == 'X':
            x, y, size = float(p[1]) * S, float(p[2]) * S, float(p[3])
            c = col(p[4]); al = int(p[5]); s = ' '.join(p[6:])
            f = font(size * 26 * S)
            w = d.textlength(s, font=f)
            if al == 1: x -= w / 2
            elif al == 2: x -= w
            d.text((x, y + size * 2 * S), s, font=f, fill=c)
        img = Image.alpha_composite(img, layer)
    return img.resize((W * 2, H * 2), Image.LANCZOS)
d = sys.argv[1]
names = sorted(set(os.path.basename(f)[:-8] for f in glob.glob(d + '/*_top.ppm')))
for n in names:
    top = Image.open(f'{d}/{n}_top.ppm')
    t = draw(top, open(f'{d}/{n}_top.txt').readlines())
    b = draw(Image.new('RGB', (320, 240), (9, 13, 30)), open(f'{d}/{n}_bot.txt').readlines())
    out = Image.new('RGB', (800, 960), (0, 0, 0))
    out.paste(t.convert('RGB'), (0, 0)); out.paste(b.convert('RGB'), (80, 480))
    out.save(f'{d}/{n}.png')
print('ok', len(names))

#!/usr/bin/env python3
"""Erzeugt Icon, Banner, Banner-Ton, QR-Code und Screenshot-Collage aus den PC-Renderbildern.
Aufruf: python3 tools/make_meta.py <ordner-mit-ppm>"""
import sys, os, math, wave, struct
from PIL import Image, ImageDraw, ImageFont, ImageFilter
import qrcode

src = sys.argv[1]
meta = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'meta')
FONT = '/usr/share/fonts/truetype/dejavu/DejaVuSerif-Bold.ttf'
if not os.path.exists(FONT):
    FONT = '/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf'

# Icon 48x48
im = Image.open(os.path.join(src, 'icon.ppm')).convert('RGB')
icon = im.crop((110, 10, 290, 190)).resize((48, 48), Image.LANCZOS)
d = ImageDraw.Draw(icon)
d.rectangle([0, 0, 47, 47], outline=(150, 110, 200), width=1)
icon.save(os.path.join(meta, 'icon.png'))

# Banner 256x128: nur der Name
b = Image.open(os.path.join(src, 'banner.ppm')).convert('RGB').crop((0, 0, 400, 200)).resize((256, 128), Image.LANCZOS)
d = ImageDraw.Draw(b)
f = ImageFont.truetype(FONT, 40)
for dx, dy in ((3, 3), (2, 2), (1, 1)):
    d.text((128 + dx, 98 + dy), 'UMBRA', font=f, fill=(0, 0, 0), anchor='mm')
d.text((128, 98), 'UMBRA', font=f, fill=(236, 226, 244), anchor='mm')
b.save(os.path.join(meta, 'banner.png'))

# Klang im HOME-Menue (2.8 s): tiefer Schlag + aufsteigendes Rauschen, dunkler Glockenakkord, Schimmer, Glitzern
import random
rnd = random.Random(7)
rate = 32000
n = int(rate * 2.8)
L = [0.0] * n; R = [0.0] * n
def mf(m): return 440 * 2 ** ((m - 69) / 12)
lp = 0.0
for i in range(n):
    t = i / rate
    v = 0.0
    # tiefer, weicher Schlag
    v += math.sin(2 * math.pi * (42 + 30 * math.exp(-t * 8)) * t) * math.exp(-t * 3.2) * 0.55
    # aufsteigendes Rauschen (Wind), gefiltert
    nz = rnd.uniform(-1, 1)
    cut = 0.02 + 0.25 * min(1, t / 0.6)
    lp += (nz - lp) * cut
    v += lp * 0.5 * min(1, t / 0.35) * math.exp(-max(0, t - 0.5) * 3.5)
    # Grundton-Flaeche D2/A2
    v += (math.sin(2 * math.pi * mf(38) * t) + 0.6 * math.sin(2 * math.pi * mf(45) * t)) * 0.12 * min(1, t / 0.4) * math.exp(-t * 0.9)
    L[i] = v; R[i] = v
# Glockenakkord (d-Moll mit None), leicht verstimmt links/rechts, ab 0.25 s
for (m, st, amp) in ((74, 0.25, 0.22), (77, 0.32, 0.18), (81, 0.39, 0.17), (88, 0.48, 0.12)):
    f0 = mf(m)
    for i in range(int(st * rate), n):
        tt = i / rate - st
        env = math.exp(-tt * 1.4) * min(1, tt / 0.004)
        b1 = math.sin(2 * math.pi * f0 * tt) + 0.4 * math.sin(2 * math.pi * f0 * 2.76 * tt) * math.exp(-tt * 3) + 0.2 * math.sin(2 * math.pi * f0 * 5.4 * tt) * math.exp(-tt * 6)
        b2 = math.sin(2 * math.pi * f0 * 1.003 * tt) + 0.4 * math.sin(2 * math.pi * f0 * 2.78 * tt) * math.exp(-tt * 3)
        L[i] += b1 * amp * env; R[i] += b2 * amp * env
# Glitzern zum Schluss
for k in range(9):
    st = 1.25 + k * 0.09 + rnd.uniform(0, 0.03)
    f0 = mf(96 + rnd.choice([0, 3, 5, 7, 10, 12]))
    pan = rnd.uniform(0.2, 0.8)
    for i in range(int(st * rate), min(n, int((st + 0.5) * rate))):
        tt = i / rate - st
        e = math.sin(2 * math.pi * f0 * tt) * math.exp(-tt * 9) * 0.07
        L[i] += e * (1 - pan); R[i] += e * pan
# einfacher Hall
for ch in (L, R):
    for dly, g in ((int(0.083 * rate), 0.25), (int(0.131 * rate), 0.18), (int(0.197 * rate), 0.12)):
        for i in range(n - 1, dly - 1, -1):
            ch[i] += ch[i - dly] * g
peak = max(max(abs(x) for x in L), max(abs(x) for x in R)) or 1
fade = int(0.25 * rate)
frames = bytearray()
for i in range(n):
    g = min(1, (n - i) / fade)
    frames += struct.pack('<hh', int(L[i] / peak * 26000 * g), int(R[i] / peak * 26000 * g))
with wave.open(os.path.join(meta, 'banner.wav'), 'wb') as w:
    w.setnchannels(2); w.setsampwidth(2); w.setframerate(rate); w.writeframes(bytes(frames))

# QR-Code fuer FBI
url = 'https://github.com/klifetvskill-afk/NitroKick/releases/latest/download/Umbra.cia'
q = qrcode.QRCode(border=2, box_size=6)
q.add_data(url); q.make(fit=True)
q.make_image(fill_color='black', back_color='white').save(os.path.join(meta, 'qr_fbi.png'))

# Screenshot-Collage
names = ['cut_wake', 'a_c0s', 'forest_hall', 'boss1', 'boss2', 'lumi_close']
W, H = 400, 240
col = Image.new('RGB', (W * 2, H * 3))
for i, nm in enumerate(names):
    p = os.path.join(src, nm + '.ppm')
    if os.path.exists(p):
        col.paste(Image.open(p).convert('RGB'), ((i % 2) * W, (i // 2) * H))
col.save(os.path.join(meta, 'screenshots.png'))
print('ok')

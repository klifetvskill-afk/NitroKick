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

# Banner 256x128
b = Image.open(os.path.join(src, 'banner.ppm')).convert('RGB').crop((0, 0, 400, 200)).resize((256, 128), Image.LANCZOS)
d = ImageDraw.Draw(b)
f = ImageFont.truetype(FONT, 30)
for dx, dy in ((2, 2), (1, 1)):
    d.text((128 + dx, 96 + dy), 'UMBRA', font=f, fill=(0, 0, 0), anchor='mm')
d.text((128, 96), 'UMBRA', font=f, fill=(236, 226, 244), anchor='mm')
f2 = ImageFont.truetype(FONT, 11)
d.text((128, 118), 'Schatten von Veyra', font=f2, fill=(220, 180, 120), anchor='mm')
b.save(os.path.join(meta, 'banner.png'))

# Banner-Ton: dunkler Akkord mit Glocke (2.6 s)
rate = 22050
n = int(rate * 2.6)
frames = bytearray()
notes = [50, 53, 57, 62]
for i in range(n):
    t = i / rate
    v = 0
    for k, m in enumerate(notes):
        fq = 440 * 2 ** ((m - 69) / 12)
        v += math.sin(2 * math.pi * fq * t) * 0.12 * min(1, t * 3) * math.exp(-t * 0.8)
    bell = 440 * 2 ** ((74 - 69) / 12)
    if t > 0.4:
        tt = t - 0.4
        v += (math.sin(2 * math.pi * bell * tt) + 0.3 * math.sin(2 * math.pi * bell * 2.01 * tt)) * 0.25 * math.exp(-tt * 2.2)
    v = max(-1, min(1, v))
    frames += struct.pack('<h', int(v * 26000))
with wave.open(os.path.join(meta, 'banner.wav'), 'wb') as w:
    w.setnchannels(1); w.setsampwidth(2); w.setframerate(rate); w.writeframes(bytes(frames))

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

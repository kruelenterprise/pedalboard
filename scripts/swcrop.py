#!/usr/bin/env python3
"""Folha de recortes ampliados (2.5x) ao redor do LED do POWER, com grade de 20 px. Uso: swcrop.py <DotSkins> <saida.png> num [num...]  (imprime LEDs achados)"""
import sys, glob, os
import numpy as np, cv2
from PIL import Image, ImageDraw, ImageFont
def leds(im):
    a = np.array(im.convert("RGBA")); rgb = a[:, :, :3]; hsv = cv2.cvtColor(rgb, cv2.COLOR_RGB2HSV)
    hue = (hsv[:, :, 0] >= 13) & (hsv[:, :, 0] <= 28) & (hsv[:, :, 1] > 120); m = ((hsv[:, :, 2] > 225) & (hue | (hsv[:, :, 1] < 70)) & (a[:, :, 3] > 200)).astype(np.uint8)
    m = cv2.morphologyEx(m, cv2.MORPH_CLOSE, np.ones((3, 3), np.uint8)); n, lab, st, cen = cv2.connectedComponentsWithStats(m); out = []
    for i in range(1, n):
        x, y, w, h, ar = st[i]
        if 80 < ar < 1500 and 0.75 < w / h < 1.33 and ar / (w * h) > 0.6 and (hue & (lab == i)).sum() > 0.25 * ar: out.append((float(cen[i][0]), float(cen[i][1]), (w + h) / 4))
    return out
if __name__ == "__main__":
    sk, outp = sys.argv[1], sys.argv[2]; tiles = []; F = ImageFont.load_default(size=12); Z = 2.5
    for n in sys.argv[3:]:
        ov = None; rect = None
        if '%' in n: n, o = n.split('%'); rect = tuple(int(v) for v in o.split(',')); Z = 1.6
        if '@' in n: n, o = n.split('@'); ov = tuple(float(v) for v in o.split(','))
        p = sorted(glob.glob(os.path.join(sk, f"ed-audio-{n}-*.png")))[0]; im = Image.open(p).convert("RGBA"); L = leds(im); print(n, [(round(x), round(y), round(r, 1)) for x, y, r in L])
        cx, cy = ov if ov else (max(L, key=lambda t: t[2])[:2] if L else (im.width - 150, im.height / 3)); x0, y0, x1, y1 = rect if rect else (int(max(0, cx - 300)), int(max(0, cy - 30)), int(min(im.width, cx + 90)), int(cy + 110))
        bg = Image.new("RGBA", im.size, (70, 70, 70, 255)); bg.alpha_composite(im); c = bg.convert("RGB").crop((x0, y0, x1, y1)).resize((int((x1 - x0) * Z), int((y1 - y0) * Z)), Image.LANCZOS); d = ImageDraw.Draw(c)
        for x in range((x0 // 20 + 1) * 20, x1, 20): X = (x - x0) * Z; d.line((X, 0, X, c.height), fill=(0, 200, 200) if x % 100 == 0 else (0, 110, 110)); 
        for x in range((x0 // 40 + 1) * 40, x1, 40 if Z > 2 else 80): d.text(((x - x0) * Z + 2, 2), str(x), fill=(255, 255, 0), font=F)
        for y in range((y0 // 20 + 1) * 20, y1, 20): Y = (y - y0) * Z; d.line((0, Y, c.width, Y), fill=(0, 200, 200) if y % 100 == 0 else (0, 110, 110)); d.text((2, Y + 1), str(y), fill=(255, 255, 0), font=F)
        t = Image.new("RGB", (c.width, c.height + 14)); ImageDraw.Draw(t).text((4, 0), n, fill=(255, 255, 255)); t.paste(c, (0, 14)); tiles.append(t)
    W = max(t.width for t in tiles); H = sum(t.height for t in tiles); sh = Image.new("RGB", (W, H)); y = 0
    for t in tiles: sh.paste(t, (0, y)); y += t.height
    sh.save(outp)

#!/usr/bin/env python3
"""Folha de faixas (1.2x) na altura do POWER para ler as chaves de escolha. Uso: chsheet.py <DotSkins> <saida.png> num..."""
import sys, glob, os, json
from PIL import Image, ImageDraw, ImageFont
sk, outp = sys.argv[1], sys.argv[2]; F = ImageFont.load_default(size=11); Z = 1.2; tiles = []
sw = json.load(open(os.path.join(os.path.dirname(__file__), "switch_layouts.json")))
for n in sys.argv[3:]:
    p = sorted(glob.glob(os.path.join(sk, f"ed-audio-{n}-*.png")))[0]; im = Image.open(p).convert("RGBA")
    pw = [s for s in sw.get(n, []) if s[0] == "Power"]; cy = (pw[0][2] + pw[0][4] / 2) if pw else im.height / 3
    x0, y0, x1, y1 = 120, int(cy - 55), im.width, int(cy + 55)
    bg = Image.new("RGBA", im.size, (70, 70, 70, 255)); bg.alpha_composite(im); c = bg.convert("RGB").crop((x0, y0, x1, y1)).resize((int((x1 - x0) * Z), int((y1 - y0) * Z)), Image.LANCZOS); d = ImageDraw.Draw(c)
    for x in range((x0 // 20 + 1) * 20, x1, 20):
        X = (x - x0) * Z; d.line((X, 0, X, c.height), fill=(0, 200, 200) if x % 100 == 0 else (0, 90, 90))
        if x % 100 == 0: d.text((X + 2, 2), str(x), fill=(255, 255, 0), font=F)
    for y in range((y0 // 20 + 1) * 20, y1, 20): Y = (y - y0) * Z; d.line((0, Y, c.width, Y), fill=(0, 90, 90)); d.text((2, Y + 1), str(y), fill=(255, 255, 0), font=F)
    t = Image.new("RGB", (c.width, c.height + 14)); ImageDraw.Draw(t).text((4, 0), n, fill=(255, 255, 255)); t.paste(c, (0, 14)); tiles.append(t)
W = max(t.width for t in tiles); H = sum(t.height for t in tiles); sh = Image.new("RGB", (W, H)); y = 0
for t in tiles: sh.paste(t, (0, y)); y += t.height
sh.save(outp)

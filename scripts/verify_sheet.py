#!/usr/bin/env python3
"""Folhas de conferencia: desenha nome/circulo/ponteiro de cada knob do layout sobre a skin. Uso: verify_sheet.py <Assets/DotSkins> <saida-prefixo>"""
import sys, json, glob, os, math
from PIL import Image, ImageDraw, ImageFont
fs = [f for f in sorted(glob.glob(os.path.join(sys.argv[1], "*.json")))]; tiles = []
for f in fs:
    L = json.load(open(f)); im = Image.open(f[:-5] + ".png").convert("RGBA"); bg = Image.new("RGBA", im.size, (60, 60, 60, 255)); bg.alpha_composite(im); im = bg.convert("RGB"); d = ImageDraw.Draw(im)
    for k in L["knobs"]:
        a = math.radians(k["a0"]); d.ellipse((k["x"]-k["r"], k["y"]-k["r"], k["x"]+k["r"], k["y"]+k["r"]), outline=(0, 255, 0), width=3)
        d.line((k["x"], k["y"], k["x"]+k["r"]*1.3*math.sin(a), k["y"]-k["r"]*1.3*math.cos(a)), fill=(255, 0, 0), width=4)
        d.text((k["x"]-k["r"], k["y"]-k["r"]*1.9), k["name"][:9], fill=(255, 255, 0), font=ImageFont.load_default(size=int(max(14, k["r"]*0.7))))
    ys = [k["y"] for k in L["knobs"]]; y0 = max(0, int(min(ys)-120)); y1 = min(im.height, int(max(ys)+120))
    c = im.crop((0, y0, im.width, y1)); c.thumbnail((900, 300)); t = Image.new("RGB", (900, 320), (0, 0, 0)); t.paste(c, (0, 18)); ImageDraw.Draw(t).text((4, 2), os.path.basename(f)[9:-5], fill=(255, 255, 255)); tiles.append(t)
for i in range(0, len(tiles), 10):
    sh = Image.new("RGB", (1800, 1600), (0, 0, 0))
    for j, t in enumerate(tiles[i:i+10]): sh.paste(t, ((j % 2) * 900, (j // 2) * 320))
    sh.save(f"{sys.argv[2]}{i//10}.png")
print(len(tiles))

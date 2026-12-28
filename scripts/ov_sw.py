#!/usr/bin/env python3
"""Confere as chaves: recortes com retangulo (verde) e LED (vermelho) desenhados. Uso: ov_sw.py <DotSkins> <saida.png> num [num...]"""
import sys, glob, os, json
from PIL import Image, ImageDraw
sk, outp = sys.argv[1], sys.argv[2]; Z = 2; tiles = []
for n in sys.argv[3:]:
    p = sorted(glob.glob(os.path.join(sk, f"ed-audio-{n}-*.png")))[0]; d = json.load(open(p[:-4] + ".json")); im = Image.open(p).convert("RGBA"); S = d["switches"]
    if not S: continue
    x0 = int(max(0, min(s["x"] for s in S) - 30)); x1 = int(min(im.width, max(s["x"] + s["w"] for s in S) + 40)); y0 = int(max(0, min(s["y"] - (s["led"]["r"] * 3 if "led" in s else 0) for s in S) - 20)); y1 = int(max(s["y"] + s["h"] for s in S) + 30)
    bg = Image.new("RGBA", im.size, (70, 70, 70, 255)); bg.alpha_composite(im); c = bg.convert("RGB").crop((x0, y0, x1, y1)).resize(((x1 - x0) * Z, (y1 - y0) * Z), Image.LANCZOS); dr = ImageDraw.Draw(c)
    for s in S:
        dr.rectangle(((s["x"] - x0) * Z, (s["y"] - y0) * Z, (s["x"] + s["w"] - x0) * Z, (s["y"] + s["h"] - y0) * Z), outline=(0, 255, 0), width=2); dr.text(((s["x"] - x0) * Z, (s["y"] - y0) * Z - 12), s["name"], fill=(255, 255, 0))
        if "led" in s: l = s["led"]; dr.ellipse(((l["x"] - l["r"] - x0) * Z, (l["y"] - l["r"] - y0) * Z, (l["x"] + l["r"] - x0) * Z, (l["y"] + l["r"] - y0) * Z), outline=(255, 0, 0), width=2)
    t = Image.new("RGB", (c.width, c.height + 14)); ImageDraw.Draw(t).text((4, 0), n, fill=(255, 255, 255)); t.paste(c, (0, 14)); tiles.append(t)
cols = 2; rows = (len(tiles) + 1) // 2; cw = max(t.width for t in tiles); ch = max(t.height for t in tiles); sh = Image.new("RGB", (cw * cols, ch * rows))
for i, t in enumerate(tiles): sh.paste(t, ((i % cols) * cw, (i // cols) * ch))
sh.save(outp)

#!/usr/bin/env python3
"""Varios recortes com grade numa folha. Uso: grid_multi.py <DotSkins> <saida.png> slug-parcial:x0,y0,x1,y1 [...]"""
import sys, glob, os, subprocess
from PIL import Image
tiles = []
for i, a in enumerate(sys.argv[3:]):
    key, box = a.split(":"); p = next(p for p in sorted(glob.glob(os.path.join(sys.argv[1], "ed-audio-*.png"))) if key in os.path.basename(p))
    t = f"/tmp/_gm{i}.png"; subprocess.run(["python3", os.path.join(os.path.dirname(__file__), "grid_crop.py"), p, box, t], check=True); tiles.append(Image.open(t))
H = sum(t.height for t in tiles); W = max(t.width for t in tiles); sh = Image.new("RGB", (W, H)); y = 0
for t in tiles: sh.paste(t, (0, y)); y += t.height
sh.save(sys.argv[2])

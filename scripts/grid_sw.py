#!/usr/bin/env python3
"""Folha de recortes (lado direito, altura dos knobs) com grade para ler chaves. Uso: grid_sw.py <DotSkins> <saida.png> <x0> num [num...]"""
import sys, glob, json, os, subprocess, statistics
from PIL import Image
sk, out, x0 = sys.argv[1], sys.argv[2], int(sys.argv[3]); tiles = []
for i, n in enumerate(sys.argv[4:]):
    p = sorted(glob.glob(os.path.join(sk, f"ed-audio-{n}-*.png")))[0]; d = json.load(open(p[:-4] + ".json")); y = statistics.median(k["y"] for k in d["knobs"]); im = Image.open(p)
    box = f"{x0},{max(0,int(y)-80)},{im.width},{int(y)+100}"; t = f"/tmp/_gs{i}.png"; subprocess.run(["python3", os.path.join(os.path.dirname(__file__), "grid_crop.py"), p, box, t], check=True); tiles.append((n, Image.open(t)))
W = max(t.width for _, t in tiles); H = sum(t.height + 14 for _, t in tiles); sh = Image.new("RGB", (W, H)); y = 0
from PIL import ImageDraw
for n, t in tiles: ImageDraw.Draw(sh).text((4, y), n, fill=(255, 255, 255)); sh.paste(t, (0, y + 14)); y += t.height + 14
sh.save(out)

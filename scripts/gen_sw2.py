#!/usr/bin/env python3
"""Grava chaves (switches) nos layouts a partir de scripts/switch_layouts.json: "NNN": [[nome, x, y, w, h, pintada(0/1), led(0/1)], ...] lidos a olho (pixels da skin).
O centro de cada chave e refinado por simetria 180 graus (a chave desligada e o retangulo girado), o LED vem do blob laranja mais proximo.
Uso: gen_sw2.py <DotSkins> [num ...]"""
import sys, os, json, glob
import numpy as np, cv2
from PIL import Image
sys.path.insert(0, os.path.dirname(__file__)); from swcrop import leds

def refine(g, x, y, w, h, R=0):
    best = None; H, W = g.shape
    for dy in range(-R, R + 1):
        for dx in range(-R, R + 1):
            x0, y0 = int(round(x + dx)) - 3, int(round(y + dy)) - 3; x1, y1 = int(round(x + dx + w)) + 3, int(round(y + dy + h)) + 3
            if x0 < 0 or y0 < 0 or x1 > W or y1 > H: continue
            c = g[y0:y1, x0:x1].astype(np.float32); sc = float(np.abs(c - c[::-1, ::-1]).mean())
            if best is None or sc < best[0]: best = (sc, x + dx, y + dy)
    return best[1], best[2]

def main():
    sk = sys.argv[1]; only = sys.argv[2:]; spec = json.load(open(os.path.join(os.path.dirname(__file__), "switch_layouts.json")))
    for key, sws in spec.items():
        if key.startswith("_") or (only and key not in only): continue
        p = sorted(glob.glob(os.path.join(sk, f"ed-audio-{key}-*.png")))[0]; jp = p[:-4] + ".json"; d = json.load(open(jp)); im = Image.open(p).convert("RGBA")
        g = cv2.cvtColor(np.array(im)[:, :, :3], cv2.COLOR_RGB2GRAY); L = leds(im); out = []
        for name, x, y, w, h, painted, led in sws:
            rx, ry = refine(g, x, y, w, h); o = dict(name=name, x=round(float(rx), 1), y=round(float(ry), 1), w=float(w), h=float(h), painted=int(painted))
            if isinstance(led, list): o["led"] = dict(x=led[0], y=led[1], r=led[2])
            elif led and L:
                cx, cy = rx + w / 2, ry + h / 2; b = min(L, key=lambda t: (t[0] - cx) ** 2 + (t[1] - cy) ** 2 * 0.5)
                if abs(b[0] - cx) < 1.2 * w and 0 < cy - b[1] < 2.5 * h: o["led"] = dict(x=round(b[0], 1), y=round(b[1], 1), r=round(b[2] * 0.75, 1))
            out.append(o)
        d["switches"] = out; json.dump(d, open(jp, "w"), indent=1); print(key, "ok", [(o["name"], o["x"], o["y"], "led" in o) for o in out])
main()

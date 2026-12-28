#!/usr/bin/env python3
"""Layouts a partir de posicoes lidas a olho (scripts/manual_layouts.json: slug -> [[x,y,r], ...] na ordem dos controles rotativos do contrato).
Cada ponto e "ajustado" (snap) ao anel/disco do knob mais proximo; o angulo do ponteiro e medido. Uso: gen_manual.py <clones> <DotSkins> [slug-parcial ...]"""
import sys, os, json, math, importlib.util
import cv2, numpy as np
from PIL import Image
src = open(os.path.join(os.path.dirname(__file__), "gen_skin_layouts.py")).read().rsplit("\nmain()", 1)[0]; G = {}; exec(compile(src, "g", "exec"), G)

def snap(im, x, y, r):
    W, H = im.size; a = np.array(im.convert("RGBA")); g = cv2.cvtColor(a[:, :, :3], cv2.COLOR_RGB2GRAY); g[a[:, :, 3] < 128] = 0
    pad = int(2.2 * r); X0, Y0 = max(0, int(x - pad)), max(0, int(y - pad)); sub = g[Y0:int(y + pad), X0:int(x + pad)]
    cs = cv2.HoughCircles(cv2.GaussianBlur(sub, (7, 7), 2), cv2.HOUGH_GRADIENT, dp=1, minDist=int(0.5 * r), param1=100, param2=12, minRadius=int(0.75 * r), maxRadius=int(1.35 * r))
    best = None
    if cs is not None:
        for cx, cy, cr in cs[0]:
            d = math.hypot(cx + X0 - x, cy + Y0 - y)
            if d < 0.6 * r and (best is None or d < best[0]): best = (d, cx + X0, cy + Y0, cr)
    return (best[1], best[2], r) if best and best[0] < 0.35 * r else (x, y, r)

def main():
    base, skins = sys.argv[1], sys.argv[2]; only = sys.argv[3:]
    spec = json.load(open(os.path.join(os.path.dirname(__file__), "manual_layouts.json")))
    for key, pts in spec.items():
        if key.startswith("_"): continue
        slug = next((os.path.basename(p)[:-4] for p in sorted(__import__("glob").glob(os.path.join(skins, "ed-audio-*.png"))) if key in os.path.basename(p)), None)
        if not slug or (only and not any(o in slug for o in only)): continue
        ctl = G["controls_of"](os.path.join(base, slug)); im = Image.open(os.path.join(skins, slug + ".png")).convert("RGBA")
        labels = [c["label"] for c in ctl if c.get("type") in ("rotary", "knob", "slider", None)] if ctl else []
        named = [pt for pt in pts if isinstance(pt[0], str)]
        if named: labels = [pt[0] for pt in pts]; pts = [pt[1:] for pt in pts]
        if len(labels) != len(pts): print(slug[9:], f"ERRO: {len(pts)} pontos x {len(labels)} controles {labels}"); continue
        out = []
        for (x, y, r), lab in zip(pts, labels):
            sx, sy, sr = snap(im, x, y, r); sr = 0.9 * sr; k = dict(x=sx, y=sy, r=sr)
            out.append(dict(name=lab, x=round(float(sx), 1), y=round(float(sy), 1), r=round(float(sr), 1), a0=float(G["pointer_angle"](im, k))))
        json.dump(dict(w=im.width, h=im.height, knobs=out, switches=[]), open(os.path.join(skins, slug + ".json"), "w"), indent=1); print(slug[9:], "ok", len(out))
main()

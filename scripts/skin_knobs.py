#!/usr/bin/env python3
"""Deteta os knobs redondos de uma skin do Dot (Hough) e mede o angulo do ponteiro pintado. Uso: skin_knobs.py <skin.png> [y_max_frac]
Imprime JSON {"w":..,"h":..,"knobs":[{"x","y","r","a0"}...]} em coordenadas normalizadas (x,y,r relativos a LARGURA)."""
import sys, json, math
import cv2, numpy as np
from PIL import Image
def knobs(path, ymax=1.0):
    im = Image.open(path).convert("RGBA"); W, H = im.size
    a = np.array(im); g = cv2.cvtColor(a[:, :, :3], cv2.COLOR_RGB2GRAY); g[a[:, :, 3] < 128] = 0
    sub = g[:int(H * ymax)]
    c = cv2.HoughCircles(cv2.GaussianBlur(sub, (5, 5), 1.5), cv2.HOUGH_GRADIENT, dp=1, minDist=int(W * 0.04), param1=120, param2=22, minRadius=int(W * 0.018), maxRadius=int(W * 0.040))
    out = []
    for x, y, r in (np.round(c[0]).astype(int) if c is not None else []):
        yy, xx = np.mgrid[0:H, 0:W]; d = np.hypot(xx - x, yy - y)
        dk = (d < 1.25 * r) & (g < 95)   # centro e raio reais: massa escura do corpo do knob (o Hough erra uns pixels por causa do aro de cobre)
        if dk.sum() > 40: x, y, r = float(xx[dk].mean()), float(yy[dk].mean()), float(np.sqrt(dk.sum() / math.pi)) * 1.04; d = np.hypot(xx - x, yy - y)
        # ponteiro = linha clara (creme) do centro para a borda: varre raios de 1 em 1 grau e fica com o de maior brilho medio (0.18r..0.72r)
        ts = np.arange(-180, 180, 1.0); rr = np.linspace(0.18 * r, 0.72 * r, 14); sc = []
        for t in ts:
            px = np.clip((x + rr * math.sin(math.radians(t))).round().astype(int), 0, W - 1); py = np.clip((y - rr * math.cos(math.radians(t))).round().astype(int), 0, H - 1)
            sc.append(g[py, px].astype(float).mean())
        sc = np.array(sc); sm = np.convolve(np.r_[sc[-2:], sc, sc[:2]], np.ones(3) / 3, "valid")[:360]
        k = int(np.argmax(sm)); a0 = float(ts[k])
        if sm[k] < 110: continue
        out.append({"x": round(x / W, 4), "y": round(y / H, 4), "r": round(0.97 * r / W, 4), "a0": round(a0, 1)})
    return {"w": W, "h": H, "knobs": out}
if __name__ == "__main__":
    print(json.dumps(knobs(sys.argv[1], float(sys.argv[2]) if len(sys.argv) > 2 else 1.0)))

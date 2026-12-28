#!/usr/bin/env python3
"""Chaves de escolha pintadas (CHANNEL, VOICING, LOAD NOMINAL...). Le scripts/channel_layouts.json  {"NNN": [[nome, xa, xb]]}  (extremos x da pista, lidos a olho),
acha a pastilha selecionada pela cor, calcula limites dos segmentos e grava d["choices"] no JSON do layout. Uso: gen_ch.py <DotSkins>"""
import sys, glob, os, json
import numpy as np, cv2
from PIL import Image
here = os.path.dirname(os.path.abspath(__file__)); sk = sys.argv[1]
spec = json.load(open(os.path.join(here, "channel_layouts.json"))); con = json.load(open(os.path.join(here, "choice_contracts.json"))); sw = json.load(open(os.path.join(here, "switch_layouts.json")))
def hexc(c): return "ff%02x%02x%02x" % tuple(int(v) for v in c)
for n, items in sorted(spec.items()):
    jp = sorted(glob.glob(f"{sk}/ed-audio-{n}-*.json"))[0]; d = json.load(open(jp)); im = Image.open(jp[:-5] + ".png").convert("RGBA"); a = np.array(im); hsv = cv2.cvtColor(a[:, :, :3], cv2.COLOR_RGB2HSV); out = []
    pw = [s for s in sw.get(n, []) if s[0] == "Power"]; cy = (pw[0][2] + pw[0][4] / 2) if pw else float(items[0][3]) if len(items[0]) > 3 else im.height / 3
    for it in items:
        name, xa, xb = it[0], int(it[1]), int(it[2]); yc = it[3] if len(it) > 3 else cy; labels = con[n][name]; nn = len(labels)
        m = ((hsv[:, :, 2] > 150) & (hsv[:, :, 1] > 40) & (hsv[:, :, 0] >= 6) & (hsv[:, :, 0] <= 34)).astype(np.uint8); y0, y1 = int(yc - 75), int(yc + 75)
        best = None
        for ker, mw, mh in ((7, 25, 18), (5, 16, 12)):
            sub = np.zeros_like(m); sub[y0:y1, xa:xb] = m[y0:y1, xa:xb]; sub = cv2.morphologyEx(sub, cv2.MORPH_OPEN, np.ones((ker, ker), np.uint8)); k, lab, st, cen = cv2.connectedComponentsWithStats(sub)
            for i in range(1, k):
                x, y, w, h, ar = st[i]
                if not (w > mw and h > mh and ar / (w * h) > 0.72): continue
                vv = hsv[:, :, 2]
                side = np.r_[vv[y + 3:y + h - 3, xa:x].ravel(), vv[y + 3:y + h - 3, x + w:xb].ravel()]
                if side.size < 50 or np.percentile(side, 25) > 85: continue   # ao lado ha segmentos escuros
                if best is None or ar > best[4]: best = (x, y, w, h, ar, i)
            if best: break
        if not best: print(n, name, "SEM PASTILHA"); continue
        px, py, pwid, ph, _, li = (int(v) for v in best); px -= 1; py -= 1; pwid += 2; ph += 2
        mask = (lab == li); col = np.median(a[:, :, :3][mask], axis=0)
        track_y, track_h = py - 2, ph + 4
        left = max(0, px - xa); right = max(0, xb - (px + pwid))
        ls = int(round(left / max(1.0, (xb - xa - pwid) / max(1, nn - 1)))) if nn > 1 else 0; ls = min(max(ls, 0), nn - 1); rs = nn - 1 - ls
        segs = [float(xa) + left * j / ls for j in range(ls)] if ls else []
        segs += [float(px), float(px + pwid)] if ls else [float(px), float(px + pwid)]
        if not ls: segs[0] = float(xa)
        segs += [px + pwid + right * (j + 1) / rs for j in range(rs)]
        if rs: segs[-1] = float(xb)
        else: segs[-1] = float(xb)
        # cor da pista (escura, fora da pastilha) e do texto claro
        reg = a[track_y + 3:track_y + track_h - 3, xa + 2:xb - 2, :3].reshape(-1, 3).astype(float); v = reg.max(axis=1); dark = reg[v < 90]
        ec = np.median(dark, axis=0) if len(dark) else np.array([30, 26, 22]); lit = reg[(v > 190)]; lc = np.median(lit, axis=0) if len(lit) else np.array([234, 220, 196])
        out.append(dict(name=name, x=float(xa), y=float(track_y), w=float(xb - xa), h=float(track_h), sel=int(ls), segs=[round(s, 1) for s in segs], labels=labels, pill=[int(px), int(py), int(pwid), int(ph)], pc=hexc(col), ec=hexc(ec), lc=hexc(lc), tc="ff2b1a0a"))
        print(n, name, "sel", ls, "of", nn, "pill", (px, py, pwid, ph), "segs", [round(s) for s in segs])
    d["choices"] = out; json.dump(d, open(jp, "w"), indent=1)

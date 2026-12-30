#!/usr/bin/env python3
"""Layouts interativos das 13 skins Valve Series (Dot, 020-032) -> Assets/DotSkins/ed-audio-valve-NNN-*.json.
As posicoes vem do proprio codigo de cada plugin (editor do Dot, em pixels da skin ORIGINAL 2172x724 / 2158x729):
  020-026: knobGeometry/buttonGeometry do <plugin>.cpp (copiados abaixo);  027-032: include/ValveModel.h (lido automaticamente).
Tudo e reescalado para a skin do app (1400 px de largura). O angulo do ponteiro e a pastilha selecionada sao medidos na imagem.
Uso: gen_valve.py <pasta com os clones ed-audio-valve-*> <Assets/DotSkins>   (grava tambem <tmp>/valve_ov_NNN.png se OVERLAY=pasta)"""
import sys, os, re, json, glob, math
import numpy as np, cv2
from PIL import Image, ImageDraw
here = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, here)
from swcrop import leds
G = {}; exec(compile(open(os.path.join(here, "gen_skin_layouts.py")).read().rsplit("\nmain()", 1)[0], "g", "exec"), G)
pointer_angle = G["pointer_angle"]

# ---- 020-026: (knob nomes, [(x, y, r_face)], escolhas [(nome, labels, [(x,w)], y, h)], toggles [(nome, x, w, y, h, pintada, tem_led)])
OLD = {
 "020": dict(k=["Volume", "Bass", "Middle", "Treble", "Presence"], kp=[(c, 478, 53) for c in (262, 525, 787, 1048, 1302)],
             ch=[("Channel", ["Normal", "Bright"], [(1492, 124), (1623, 118)], 455, 60)], tg=[("Power", 1867, 108, 460, 61, 1, 1)]),
 "021": dict(k=["Volume", "Bass", "Middle", "Treble", "Presence"], kp=[(x, 473, 58 * .83) for x in (379, 609, 841, 1074, 1303)],
             ch=[("Channel", ["Normal", "Bright"], [(1470, 118), (1591, 121)], 445, 59)], tg=[("Power", 1808, 113, 454, 62, 1, 1)]),
 "022": dict(k=["Volume", "Bass", "Middle", "Treble", "Presence"], kp=[(x, 462, 65 * .83) for x in (320, 558, 800, 1037, 1272)],
             ch=[("Channel", ["Normal", "Bright"], [(1472, 129), (1604, 121)], 437, 66)], tg=[("Power", 1840, 122, 440, 62, 1, 1)]),
 "023": dict(k=["Gain", "Bass", "Middle", "Treble", "Presence", "Master"], kp=[(x, 453, 55 * .83) for x in (339, 547, 757, 963, 1168, 1375)],
             ch=[("Sensitivity", ["High", "Low"], [(1534, 109), (1647, 103)], 432, 59)], tg=[("Power", 1841, 107, 436, 60, 1, 1)]),
 "024": dict(k=["Gain", "Bass", "Middle", "Treble", "Presence", "Master"], kp=[(x, 451, 65 * .83) for x in (209, 428, 644, 855, 1074, 1287)],
             ch=[("Channel", ["Rhythm", "Lead"], [(1623, 118), (1743, 109)], 423, 61)],
             tg=[("Boost", 1451, 89, 425, 60, 0, 0), ("Power", 1945, 106, 426, 63, 1, 1)]),
 "025": dict(k=["Gain", "Bass", "Middle", "Treble", "Presence", "Resonance", "Master"], kp=[(x, 452, 50 * .83) for x in (236, 391, 550, 703, 854, 1005, 1161)],
             ch=[("Channel", ["Clean", "Crunch", "OD1", "OD2"], [(1274, 78), (1355, 74), (1432, 73), (1507, 74)], 433, 49),
                 ("Mode", ["Green", "Amber", "Red"], [(1628, 77), (1708, 79), (1790, 76)], 433, 49)], tg=[("Power", 1926, 92, 437, 52, 1, 1)]),
 "026": dict(k=["Gain", "Bass", "Middle", "Treble", "Master"], kp=[(x, 490, 62 * .83) for x in (322, 566, 808, 1044, 1274)],
             ch=[("Channel", ["Clean", "Heavy"], [(1473, 120), (1596, 116)], 462, 54)], tg=[("Power", 1834, 108, 470, 56, 1, 1)]),
}

def model(path):   # ValveModel.h -> dict(knobs, faders, choices, toggles) em pixels originais
    s = open(path).read(); out = dict(k=[], f=[], c=[], t=[], lamp=None)
    for m in re.finditer(r'\{"(\w+)","([^"]+)",\s*Kind::(\w+),\s*([-\d.]+)f?,\s*([-\d.]+)f?,\s*([-\d.]+)f?,\s*"([^"]*)",\s*\{(\d+),(\d+),(\d+),(\d+)\}\}', s):
        i, lab, kind, lo, hi, ini, ch, x, y, w, h = m.groups(); r = (int(x), int(y), int(w), int(h))
        {"knob": out["k"], "fader": out["f"], "choice": out["c"], "toggle": out["t"]}[kind].append((lab, ch, r, float(ini)))
    m = re.search(r"lamp\{(\d+),(\d+),(\d+),(\d+)\}", s); out["lamp"] = tuple(int(v) for v in m.groups()) if m else None
    return out

def hexc(c): return "ff%02x%02x%02x" % tuple(int(v) for v in c)

def pill(a, hsv, xa, xb, yc, n):   # mesmo metodo do gen_ch.py: acha a pastilha dourada selecionada e os limites dos segmentos
    m = ((hsv[:, :, 2] > 150) & (hsv[:, :, 1] > 40) & (hsv[:, :, 0] >= 6) & (hsv[:, :, 0] <= 34)).astype(np.uint8); y0, y1 = int(yc - 50), int(yc + 50); best = None
    for ker, mw, mh in ((7, 25, 18), (5, 16, 12), (3, 10, 8)):
        sub = np.zeros_like(m); sub[y0:y1, xa:xb] = m[y0:y1, xa:xb]; sub = cv2.morphologyEx(sub, cv2.MORPH_OPEN, np.ones((ker, ker), np.uint8)); k, lab, st, _ = cv2.connectedComponentsWithStats(sub)
        for i in range(1, k):
            x, y, w, h, ar = st[i]
            if not (w > mw and h > mh and ar / (w * h) > 0.70): continue
            vv = hsv[:, :, 2]; side = np.r_[vv[y + 3:y + h - 3, xa:x].ravel(), vv[y + 3:y + h - 3, x + w:xb].ravel()]
            if side.size < 30 or np.percentile(side, 25) > 85: continue
            if best is None or ar > best[4]: best = (x, y, w, h, ar, i, lab)
        if best: break
    return best

def build_choice(a, hsv, name, labels, xa, xb, yc, segw=None):
    n = len(labels); b = pill(a, hsv, xa, xb, yc, n)
    if not b: print("   SEM PASTILHA", name); return None
    px, py, pw, ph, _, li, lab = b; px -= 1; py -= 1; pw += 2; ph += 2
    col = np.median(a[:, :, :3][lab == li], axis=0); ty, th = py - 2, ph + 4
    if segw:   # limites exatos dos botoes do plugin
        bounds = [float(xa)] + [float(xa + sum(segw[:i + 1])) for i in range(n - 1)] + [float(xb)]
        sel = min(range(n), key=lambda i: abs((bounds[i] + bounds[i + 1]) / 2 - (px + pw / 2)))
        bounds = [bounds[0]] + [(segw_x) for segw_x in bounds[1:-1]] + [bounds[-1]]
    else:
        left = max(0, px - xa); right = max(0, xb - (px + pw)); step = max(1.0, (xb - xa - pw) / max(1, n - 1)); sel = min(max(int(round(left / step)), 0), n - 1); rs = n - 1 - sel
        bounds = [float(xa) + left * j / sel for j in range(sel)] if sel else []; bounds += [float(px), float(px + pw)]
        bounds += [px + pw + right * (j + 1) / rs for j in range(rs)] if rs else []
        bounds[0] = float(xa); bounds[-1] = float(xb)
    reg = a[ty + 3:ty + th - 3, xa + 2:xb - 2, :3].reshape(-1, 3).astype(float); v = reg.max(axis=1); dark = reg[v < 90]; lit = reg[v > 190]
    ec = np.median(dark, axis=0) if len(dark) else np.array([30, 26, 22]); lc = np.median(lit, axis=0) if len(lit) else np.array([234, 220, 196])
    return dict(name=name, x=float(xa), y=float(ty), w=float(xb - xa), h=float(th), sel=int(sel), segs=[round(s, 1) for s in bounds], labels=labels,
                pill=[int(px), int(py), int(pw), int(ph)], pc=hexc(col), ec=hexc(ec), lc=hexc(lc), tc="ff2b1a0a")

def refine(g, x, y, w, h, R=4):   # centraliza a chave pela simetria de 180 graus (chave desligada = retangulo girado)
    best = None; H, W = g.shape
    for dy in range(-R, R + 1):
        for dx in range(-R, R + 1):
            x0, y0, x1, y1 = int(round(x + dx)) - 3, int(round(y + dy)) - 3, int(round(x + dx + w)) + 3, int(round(y + dy + h)) + 3
            if x0 < 0 or y0 < 0 or x1 > W or y1 > H: continue
            c = g[y0:y1, x0:x1].astype(np.float32); sc = float(np.abs(c - c[::-1, ::-1]).mean())
            if best is None or sc < best[0]: best = (sc, x + dx, y + dy)
    return best[1], best[2]

def main():
    base, sk = sys.argv[1], sys.argv[2]; ov = os.environ.get("OVERLAY")
    for d in sorted(glob.glob(os.path.join(base, "ed-audio-valve-0*"))):
        slug = os.path.basename(d); num = slug[15:18]; png = os.path.join(sk, slug + ".png")
        if not os.path.exists(png): continue
        src = sorted(glob.glob(os.path.join(d, "assets", "skins", "*.png")))[0]; ow = Image.open(src).size[0]
        im = Image.open(png).convert("RGBA"); W, H = im.size; s = W / ow; a = np.array(im); hsv = cv2.cvtColor(a[:, :, :3], cv2.COLOR_RGB2HSV); gray = cv2.cvtColor(a[:, :, :3], cv2.COLOR_RGB2GRAY)
        L = leds(im); knobs, sws, chs, fds = [], [], [], []
        if num in OLD:
            o = OLD[num]
            for nm, (x, y, r) in zip(o["k"], o["kp"]): knobs.append((nm, x * s, y * s, r * s))
            for nm, labels, segs, y, h in o["ch"]:
                xa = segs[0][0]; xb = segs[-1][0] + segs[-1][1]; chs.append((nm, labels, int(round(xa * s)), int(round(xb * s)), (y + h / 2) * s, [w * s for _, w in segs[:-1]]))
            for nm, x, w, y, h, painted, led in o["tg"]: sws.append((nm, x * s, y * s, w * s, h * s, painted, led, None))
        else:
            M = model(os.path.join(d, "include", "ValveModel.h"))
            for lab, _, (x, y, w, h), _i in M["k"]: knobs.append((lab, (x + w / 2) * s, (y + h / 2) * s, w / 2 * s))
            for lab, ch, (x, y, w, h), _i in M["c"]: chs.append((lab, ch.split("|"), int(round(x * s)), int(round((x + w) * s)), (y + h / 2) * s, None))
            for lab, ch, (x, y, w, h), ini in M["t"]:
                lamp = M["lamp"] if lab == "Power" else None
                sws.append((lab, x * s, y * s, w * s, h * s, 1 if ini >= .5 else 0, 1 if lab in ("Power", "Graphic EQ", "Bright") else 0, lamp))
            for lab, _, (x, y, w, h), _i in M["f"]: fds.append((lab, (x + w / 2) * s, y * s, (y + h) * s))
        out = dict(w=W, h=H, knobs=[], switches=[], choices=[], faders=[])
        for nm, x, y, r in knobs:
            k = dict(x=x, y=y, r=r); out["knobs"].append(dict(name=nm, x=round(x, 1), y=round(y, 1), r=round(r, 1), a0=pointer_angle(im, k)))
        for nm, x, y, w, h, painted, led, lamp in sws:
            rx, ry = refine(gray, x, y, w, h); o = dict(name=nm, x=round(float(rx), 1), y=round(float(ry), 1), w=round(w, 1), h=round(h, 1), painted=int(painted))
            if led and L:
                cx, cy = rx + w / 2, ry + h / 2; b = min(L, key=lambda t: (t[0] - cx) ** 2 + (t[1] - cy) ** 2 * 0.5)
                if abs(b[0] - cx) < 1.2 * w and 0 < cy - b[1] < 2.5 * h: o["led"] = dict(x=round(b[0], 1), y=round(b[1], 1), r=round(b[2] * 0.75, 1))
            if led and "led" not in o and lamp: o["led"] = dict(x=round((lamp[0] + lamp[2] / 2) * s, 1), y=round((lamp[1] + lamp[3] / 2) * s, 1), r=round(lamp[2] / 2 * s * .75, 1))
            out["switches"].append(o)
        for nm, labels, xa, xb, yc, segw in chs:
            c = build_choice(a, hsv, nm, labels, xa, xb, yc, segw)
            if c: out["choices"].append(c)
        for nm, x, ya, yb in fds:   # fader: pastilha pintada no meio (0 dB); curso = faixa inteira menos meia pastilha
            ch, cw = 19.0, 36.0; out["faders"].append(dict(name=nm, x=round(x, 1), y0=round(ya + ch / 2 + 2, 1), y1=round(yb - ch / 2 - 2, 1), cy=round((ya + yb) / 2, 1), cw=cw, ch=ch))
        json.dump(out, open(png[:-4] + ".json", "w"), indent=1)
        print(num, "knobs", len(out["knobs"]), "sw", len(out["switches"]), "ch", [(c["name"], c["sel"], len(c["labels"])) for c in out["choices"]], "fd", len(out["faders"]))
        if ov:
            img = im.convert("RGB"); dr = ImageDraw.Draw(img)
            for k in out["knobs"]:
                dr.ellipse([k["x"] - k["r"], k["y"] - k["r"], k["x"] + k["r"], k["y"] + k["r"]], outline=(0, 255, 0), width=2)
                dr.line([k["x"], k["y"], k["x"] + k["r"] * math.sin(math.radians(k["a0"])), k["y"] - k["r"] * math.cos(math.radians(k["a0"]))], fill=(255, 0, 0), width=2)
            for q in out["switches"]:
                dr.rectangle([q["x"], q["y"], q["x"] + q["w"], q["y"] + q["h"]], outline=(0, 200, 255), width=2)
                if "led" in q: dr.ellipse([q["led"]["x"] - q["led"]["r"], q["led"]["y"] - q["led"]["r"], q["led"]["x"] + q["led"]["r"], q["led"]["y"] + q["led"]["r"]], outline=(255, 0, 255), width=2)
            for c in out["choices"]:
                dr.rectangle([c["x"], c["y"], c["x"] + c["w"], c["y"] + c["h"]], outline=(255, 255, 0), width=1); dr.rectangle([c["pill"][0], c["pill"][1], c["pill"][0] + c["pill"][2], c["pill"][1] + c["pill"][3]], outline=(255, 128, 0), width=2)
                for sg in c["segs"]: dr.line([sg, c["y"], sg, c["y"] + c["h"]], fill=(255, 255, 255), width=1)
            for f in out["faders"]: dr.rectangle([f["x"] - f["cw"] / 2, f["y0"] - f["ch"] / 2, f["x"] + f["cw"] / 2, f["y1"] + f["ch"] / 2], outline=(255, 0, 0), width=1); dr.rectangle([f["x"] - f["cw"] / 2, f["cy"] - f["ch"] / 2, f["x"] + f["cw"] / 2, f["cy"] + f["ch"] / 2], outline=(0, 255, 0), width=1)
            img.save(os.path.join(ov, f"valve_ov_{num}.png"))
main()

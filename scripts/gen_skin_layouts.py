#!/usr/bin/env python3
"""Gera Assets/DotSkins/<produto>.json para os produtos ED AUDIO: acha os knobs pintados (Hough), le o rotulo impresso embaixo (OCR) e liga ao
controle do contrato do produto (docs/*.json do repositorio, campo controls[].label). Knob sem rotulo reconhecido fica de fora (nao gira).
Uso: gen_skin_layouts.py <pasta com os clones ed-audio-NNN-*> <Assets/DotSkins> [slug-parcial ...]"""
import sys, os, json, glob, math, re, subprocess, difflib, io
import cv2, numpy as np
from PIL import Image
import pytesseract

def norm(s): return re.sub(r"[^a-z0-9]", "", s.lower())

def controls_of(repo):
    names = subprocess.run(["git", "-C", repo, "ls-tree", "-r", "--name-only", "origin/HEAD"], capture_output=True, text=True).stdout.split()
    for f in sorted([n for n in names if n.lower().endswith(".json") and n.startswith("docs/")], key=lambda n: ("param" not in n.lower() and "contrato" not in n.lower(), n)):
        try: j = json.loads(subprocess.run(["git", "-C", repo, "show", "origin/HEAD:" + f], capture_output=True, text=True).stdout)
        except Exception: continue
        c = j.get("controls") or j.get("parameters")
        if isinstance(c, list) and c and all(isinstance(x, dict) and "label" in x for x in c): return c
    return None

def detect(im, ymax=1.0):
    W, H = im.size; a = np.array(im.convert("RGBA")); g = cv2.cvtColor(a[:, :, :3], cv2.COLOR_RGB2GRAY); g[a[:, :, 3] < 128] = 0; g[int(H * ymax):] = 0
    c = cv2.HoughCircles(cv2.GaussianBlur(g, (5, 5), 1.5), cv2.HOUGH_GRADIENT, dp=1, minDist=int(W * 0.03), param1=120, param2=18, minRadius=int(W * 0.010), maxRadius=int(W * 0.042))
    out = []; yy, xx = np.mgrid[0:H, 0:W]
    for x, y, r in (np.round(c[0]).astype(int) if c is not None else []):
        d = np.hypot(xx - x, yy - y); dk = (d < 1.25 * r) & (g < 95)
        if dk.sum() < 0.35 * math.pi * r * r: continue          # knob = massa escura
        x, y, r = float(xx[dk].mean()), float(yy[dk].mean()), float(np.sqrt(dk.sum() / math.pi)) * 1.04
        ts = np.arange(-180, 180, 1.0); rr = np.linspace(0.18 * r, 0.72 * r, 14); sc = []
        for t in ts:
            px = np.clip((x + rr * math.sin(math.radians(t))).round().astype(int), 0, W - 1); py = np.clip((y - rr * math.cos(math.radians(t))).round().astype(int), 0, H - 1); sc.append(g[py, px].astype(float).mean())
        sc = np.array(sc); sm = np.convolve(np.r_[sc[-2:], sc, sc[:2]], np.ones(3) / 3, "valid")[:360]; k = int(np.argmax(sm))
        if sm[k] < 110: continue
        out.append(dict(x=x, y=y, r=r, a0=float(ts[k])))
    # remove duplicados (circulos sobrepostos)
    out.sort(key=lambda k: -k["r"]); keep = []
    for k in out:
        if all(math.hypot(k["x"] - q["x"], k["y"] - q["y"]) > 0.8 * max(k["r"], q["r"]) for q in keep): keep.append(k)
    return keep

def ocr_label(im, k):
    W, H = im.size; r = k["r"]
    box = (int(max(0, k["x"] - 2.2 * r)), int(min(H - 1, k["y"] + 1.15 * r)), int(min(W, k["x"] + 2.2 * r)), int(min(H, k["y"] + 3.6 * r)))
    cr = im.convert("RGBA").crop(box); bg = Image.new("RGBA", cr.size, (255, 255, 255, 255)); bg.alpha_composite(cr)
    gray = np.array(bg.convert("L")).astype(float); gray = 255 * (gray - gray.min()) / max(1, np.ptp(gray)); res = []
    for inv in (False, True):
        t = (255 - gray) if inv else gray; t = Image.fromarray(t.astype(np.uint8)).resize((cr.width * 3, cr.height * 3), Image.LANCZOS)
        for psm in (6, 7): res.append(pytesseract.image_to_string(t, config=f"--psm {psm} -c tessedit_char_whitelist=ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789 ").replace("\n", " "))
    return res

def match(texts, labels, used):
    best = (0.0, None)
    for lab in labels:
        if lab in used: continue
        L = norm(lab)
        for t in texts:
            T = norm(t)
            if not T: continue
            s = 1.0 if (L == T) else (0.9 if (len(L) >= 4 and L in T) else difflib.SequenceMatcher(None, L, T).ratio())
            if s > best[0]: best = (s, lab)
    return best[1] if best[0] >= 0.72 else None

def rows(knobs, H):
    """agrupa knobs em fileiras (mesmo y e raio parecido); devolve so fileiras com >=3 knobs, ordenadas de cima para baixo"""
    out = []
    for k in sorted(knobs, key=lambda k: k["y"]):
        for row in out:
            if abs(row[0]["y"] - k["y"]) < 0.02 * H and 0.8 < k["r"] / row[0]["r"] < 1.25: row.append(k); break
        else: out.append([k])
    good = [sorted(r, key=lambda k: k["x"]) for r in out if len(r) >= 3]
    return sorted(good, key=lambda r: r[0]["y"])

def pointer_angle(im, k):
    a = np.array(im.convert("RGBA")); g = cv2.cvtColor(a[:, :, :3], cv2.COLOR_RGB2GRAY).astype(float); H, W = g.shape; r = k["r"]
    ts = np.arange(-180, 180, 1.0); rr = np.linspace(0.18 * r, 0.72 * r, 14); sc = []
    for t in ts:
        px = np.clip((k["x"] + rr * math.sin(math.radians(t))).round().astype(int), 0, W - 1); py = np.clip((k["y"] - rr * math.cos(math.radians(t))).round().astype(int), 0, H - 1); sc.append(g[py, px].mean())
    sc = np.array(sc); sm = np.convolve(np.r_[sc[-2:], sc, sc[:2]], np.ones(3) / 3, "valid")[:360]; med = np.median(sm)
    return float(ts[int(np.argmax(sm if med < 120 else np.abs(sm - med)))])   # knob escuro: ponteiro claro (maximo); knob claro: maior contraste

def fill_gaps(R, g_img):
    out = []
    for row in R:
        row = sorted(row, key=lambda k: k["x"]); gaps = [b["x"] - a["x"] for a, b in zip(row, row[1:])]
        if len(gaps) < 2: out.append(row); continue
        base = min(gaps); new = [row[0]]
        for a, b in zip(row, row[1:]):
            n = round((b["x"] - a["x"]) / base)
            if n >= 2 and n <= 3 and abs((b["x"] - a["x"]) / n - base) < 0.25 * base:
                for j in range(1, n): new.append(dict(x=a["x"] + (b["x"] - a["x"]) * j / n, y=a["y"] + (b["y"] - a["y"]) * j / n, r=(a["r"] + b["r"]) / 2, a0=pointer_angle(g_img, dict(x=a['x'] + (b['x'] - a['x']) * j / n, y=a['y'] + (b['y'] - a['y']) * j / n, r=(a['r'] + b['r']) / 2)), filled=True))
            new.append(b)
        out.append(new)
    return out

def main():
    base, skins = sys.argv[1], sys.argv[2]; only = sys.argv[3:]
    rep = {}
    for png in sorted(glob.glob(os.path.join(skins, "ed-audio-*.png"))):
        slug = os.path.basename(png)[:-4]
        if only and not any(o in slug for o in only): continue
        repo = os.path.join(base, slug); ctl = controls_of(repo) if os.path.isdir(repo) else None
        if not ctl: rep[slug] = "SEM CONTRATO"; continue
        labels = [c["label"] for c in ctl if c.get("type") in ("rotary", "knob", "slider", None)] or [c["label"] for c in ctl]
        im = Image.open(png).convert("RGBA"); knobs = detect(im, 0.30 if im.width / im.height < 1.6 and int(slug[9:12]) <= 45 else 1.0); R = rows(knobs, im.height)
        if R:   # fileira "principal" = a com mais knobs; so entram fileiras com raio parecido com o dela (o resto e parafuso, grade, logo)
            main_r = float(np.median([k["r"] for k in max(R, key=len)])); R = [[k for k in r if 0.8 < k["r"] / main_r < 1.25] for r in R]; R = [r for r in R if len(r) >= 3]
        R = fill_gaps(R, im); seq = [k for r in R for k in r]
        outk = []; how = "ordem"
        if os.environ.get("ORDER") == "1" and len(seq) == len(labels): pairs = list(zip(seq, labels)); how = "ordem"
        elif len(seq) == len(labels) and sum(1 for k, lab in zip(seq, labels) if match(ocr_label(im, k), [lab], set())) * 2 >= len(seq): pairs = list(zip(seq, labels))
        else:   # contagem difere: so aceita o que o OCR confirmar
            how = "ocr"; used = set(); pairs = []
            for k in seq:
                lab = match(ocr_label(im, k), labels, used)
                if lab: used.add(lab); pairs.append((k, lab))
        for k, lab in pairs: outk.append(dict(name=lab, x=round(k["x"], 1), y=round(k["y"], 1), r=round(k["r"], 1), a0=k["a0"]))
        used = {n["name"] for n in outk}
        if len(outk) < len(labels):   # cobertura incompleta: nao grava (o app usa o painel generico, sem knob parado)
            rep[slug] = f"INCOMPLETO [{how}] {len(seq)} detectados, {len(outk)}/{len(labels)} ligados; sem par: {[l for l in labels if l not in used]}"; print(slug[9:], rep[slug], flush=True); continue
        json.dump(dict(w=im.width, h=im.height, knobs=outk, switches=[]), open(os.path.join(skins, slug + ".json"), "w"), indent=1)
        rep[slug] = f"[{how}] {len(seq)} detectados, {len(outk)} ligados de {len(labels)} controles; sem par: {[l for l in labels if l not in used]}"
        print(slug[9:], rep[slug], flush=True)
main()

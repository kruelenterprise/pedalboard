#!/usr/bin/env python3
"""Layout de knobs por familia: caixa (x0,y0,x1,y1 normalizados) onde ficam os N knobs; acha os N circulos mais "knob" (massa escura) e liga aos controles do contrato em ordem (fileira a fileira).
Uso: gen_box.py <clones> <DotSkins> <x0,y0,x1,y1> <N> <rmin,rmax (x largura)> <padrao-slug> [...]"""
import sys, os, json, glob, math, importlib.util
import cv2, numpy as np
from PIL import Image
spec = importlib.util.spec_from_file_location("g", os.path.join(os.path.dirname(__file__), "gen_skin_layouts.py"))
src = open(os.path.join(os.path.dirname(__file__), "gen_skin_layouts.py")).read().rsplit("\nmain()", 1)[0]; G = {}; exec(compile(src, "g", "exec"), G)

def pick(im, box, n, rr=(0.045, 0.075)):
    """n knobs numa fileira: Hough no anel do knob (raio entre rr[0]..rr[1] x largura), escolhe o subconjunto de n com mesmo y, mesmo raio e espacamento regular"""
    import itertools
    W, H = im.size; x0, y0, x1, y1 = [int(v) for v in (box[0] * W, box[1] * H, box[2] * W, box[3] * H)]
    a = np.array(im.convert("RGBA")); g = cv2.cvtColor(a[:, :, :3], cv2.COLOR_RGB2GRAY); g[a[:, :, 3] < 128] = 0
    cs = cv2.HoughCircles(cv2.GaussianBlur(g, (7, 7), 2), cv2.HOUGH_GRADIENT, dp=1, minDist=int(W * 0.04), param1=100, param2=22, minRadius=int(rr[0] * W), maxRadius=int(rr[1] * W))
    if cs is None: return None
    cand = [dict(x=float(x), y=float(y), r=float(r), rank=i) for i, (x, y, r) in enumerate(cs[0]) if x0 <= x <= x1 and y0 <= y <= y1][:30]; best = None
    for sub in itertools.combinations(cand, n):
        ys = [c["y"] for c in sub]; rs = [c["r"] for c in sub]
        if max(ys) - min(ys) > 0.03 * H or max(rs) / min(rs) > 1.15: continue
        xs = sorted(c["x"] for c in sub); gaps = [b - a for a, b in zip(xs, xs[1:])]
        if gaps and max(gaps) / max(1, min(gaps)) > 1.3: continue
        sc = sum(c["rank"] for c in sub)
        if best is None or sc < best[0]: best = (sc, sorted(sub, key=lambda c: c["x"]))
    return best[1] if best else None

def main():
    base, skins, box, n = sys.argv[1], sys.argv[2], [float(v) for v in sys.argv[3].split(",")], int(sys.argv[4]); rr = tuple(float(v) for v in sys.argv[5].split(",")); pats = sys.argv[6:]
    for png in sorted(glob.glob(os.path.join(skins, "ed-audio-*.png"))):
        slug = os.path.basename(png)[:-4]
        if not any(p in slug for p in pats): continue
        if os.environ.get("SKIP") == "1" and os.path.exists(os.path.join(skins, slug + ".json")): continue
        ctl = G["controls_of"](os.path.join(base, slug)); im = Image.open(png).convert("RGBA")
        if not ctl: print(slug[9:], "SEM CONTRATO"); continue
        labels = [c["label"] for c in ctl if c.get("type") in ("rotary", "knob", "slider", None)]
        if len(labels) != n: print(slug[9:], f"contrato tem {len(labels)} rotativos, esperado {n}: {labels}"); continue
        ks = pick(im, box, n, rr)
        if not ks: print(slug[9:], "knobs nao achados"); continue
        R = G["rows"](ks, im.height) or [ks]; seq = [k for r in R for k in r]
        if len(seq) != n: seq = sorted(ks, key=lambda k: (round(k["y"] / (0.08 * im.height)), k["x"]))
        out = []
        for k, lab in zip(seq, labels): out.append(dict(name=lab, x=round(k["x"], 1), y=round(k["y"], 1), r=round(k["r"], 1), a0=G["pointer_angle"](im, k)))
        json.dump(dict(w=im.width, h=im.height, knobs=out, switches=[]), open(os.path.join(skins, slug + ".json"), "w"), indent=1); print(slug[9:], "ok", labels)
main()

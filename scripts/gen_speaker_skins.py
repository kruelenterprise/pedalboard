#!/usr/bin/env python3
"""Alto-falantes ED AUDIO (076-089): tira da skin o painel de knobs pintado e mantem so o falante + a placa com o nome/descricao.
Le o original de <base>/ed-audio-NNN-speaker-*/assets/skins/*.png, recorta pela area opaca, escala a altura original para 1100
(mesma densidade das demais skins) e grava <saida>/<slug>.png.
Uso: python3 scripts/gen_speaker_skins.py /home/user Assets/DotSkins"""
import sys, glob, os
import numpy as np
from PIL import Image
base, out = sys.argv[1], sys.argv[2]
def runs(ys):
    r = []
    for y in ys:
        if r and y == r[-1][1] + 1: r[-1][1] = y
        else: r.append([y, y])
    return r
for d in sorted(glob.glob(os.path.join(base, 'ed-audio-0[78][0-9]-speaker-*'))):
    slug = os.path.basename(d); im = Image.open(glob.glob(os.path.join(d, 'assets/skins/*.png'))[0]).convert('RGBA')
    im = im.crop(im.getchannel('A').point(lambda v: 255 if v > 40 else 0).getbbox()); a = np.array(im); H, W = a.shape[:2]
    op = (a[:, :, 3] > 40).sum(axis=1) / W; lum = a[:, :, :3].astype(float).mean(axis=2)
    framed = int(slug[9:12]) >= 80      # 080-089 tem moldura lateral continua; 076-079 nao
    if not framed:   # placa do nome, vao transparente, painel de knobs: corta no inicio do ultimo vao (8 px de sombra)
        gaps = runs([y for y in range(int(H * .55), int(H * .9)) if op[y] < .02]); cut = gaps[-1][0] + 8
        res = im.crop((0, 0, W, cut))
    else:            # tira o miolo do painel (do topo do painel ate o filete claro da placa de baixo) e emenda a moldura
        y0 = next(y for y in range(int(H * .55), H) if op[y] > .97 and op[y + 4] > .97)
        yl = max(range(int(H * .78), int(H * .93)), key=lambda y: lum[y, int(W * .3):int(W * .7)].mean()); y1 = yl - 6
        res = Image.new('RGBA', (W, H - (y1 - y0)), (0, 0, 0, 0)); res.paste(im.crop((0, 0, W, y0)), (0, 0)); res.paste(im.crop((0, y1, W, H)), (0, y0))
    s = 1100 / H; res = res.resize((round(res.width * s), round(res.height * s)), Image.LANCZOS); res.save(os.path.join(out, slug + '.png'), optimize=True)
    print(slug[9:12], 'framed' if framed else 'plain', (W, H), '->', res.size)

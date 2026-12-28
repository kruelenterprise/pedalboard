#!/usr/bin/env python3
"""Recorte com grade (coordenadas em pixels da skin) para ler a posicao dos knobs a olho. Uso: grid_crop.py <skin.png> <x0,y0,x1,y1> <saida.png> [passo=50]"""
import sys
from PIL import Image, ImageDraw, ImageFont
im = Image.open(sys.argv[1]).convert("RGBA"); bg = Image.new("RGBA", im.size, (70, 70, 70, 255)); bg.alpha_composite(im); im = bg.convert("RGB")
x0, y0, x1, y1 = [int(v) for v in sys.argv[2].split(",")]; step = int(sys.argv[4]) if len(sys.argv) > 4 else 50
c = im.crop((x0, y0, x1, y1)); d = ImageDraw.Draw(c); F = ImageFont.load_default(size=13)
for x in range((x0 // step + 1) * step, x1, step): d.line((x - x0, 0, x - x0, c.height), fill=(0, 255, 255) if x % 100 == 0 else (0, 120, 120), width=1); d.text((x - x0 + 2, 2), str(x), fill=(255, 255, 0), font=F)
for y in range((y0 // step + 1) * step, y1, step): d.line((0, y - y0, c.width, y - y0), fill=(0, 255, 255) if y % 100 == 0 else (0, 120, 120), width=1); d.text((2, y - y0 + 2), str(y), fill=(255, 255, 0), font=F)
c.save(sys.argv[3])

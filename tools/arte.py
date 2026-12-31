"""Icono, LiveArea y pantalla de carga a partir de dos capturas propias (titulo y fase 1). Uso: arte.py TITULO.bmp FASE.bmp"""
import os, sys
from PIL import Image, ImageDraw, ImageEnhance
t = Image.open(sys.argv[1]).convert('RGB').crop((0, 2, 960, 542)).resize((960, 544), Image.LANCZOS)
f = Image.open(sys.argv[2]).convert('RGB').crop((0, 2, 960, 542)).resize((960, 544), Image.LANCZOS)
logo = t.crop((60, 70, 900, 270)); os.makedirs('motor/vita/arte/livearea/contents', exist_ok=True)
def p8(i, n): i.convert('RGB').quantize(255, method=Image.Quantize.MEDIANCUT, dither=Image.Dither.FLOYDSTEINBERG).save('motor/vita/arte/' + n, optimize=True)
def icono(marca):
    i = t.crop((208, 0, 752, 544)).resize((128, 128), Image.LANCZOS); i = ImageEnhance.Brightness(i).enhance(.45)
    l = logo.resize((124, 30), Image.LANCZOS); i.paste(l, (2, 40)); n = f.crop(NAVE).resize((92, 46), Image.NEAREST) if NAVE else None
    if marca: d = ImageDraw.Draw(i); d.rectangle((0, 104, 127, 127), fill=(200, 60, 0)); d.text((34, 110), 'PRUEBAS', fill='white')
    return i
NAVE = None
p8(icono(0), 'icon0.png'); p8(icono(1), 'icon0_pruebas.png'); p8(t, 'pic0.png')
p8(ImageEnhance.Brightness(f).enhance(.8).resize((882, 500), Image.LANCZOS).crop((21, 0, 861, 500)), 'livearea/contents/bg.png')
p8(t.resize((280, 158), Image.LANCZOS), 'livearea/contents/startup.png')
ImageEnhance.Brightness(t).enhance(.5).save('motor/vita/arte/carga.png')

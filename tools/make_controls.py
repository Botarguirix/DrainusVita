"""Mapa de controles (docs/controls.png), dibujado a mano, sin arte del juego. Uso: make_controls.py SALIDA.png"""
import sys
from PIL import Image, ImageDraw, ImageFont
W, H = 1920, 1120
im = Image.new('RGB', (W, H), '#EEF2F7'); d = ImageDraw.Draw(im)
F = 'C:/Windows/Fonts/'
def f(s, b=False, sym=False): return ImageFont.truetype(F + ('seguisym.ttf' if sym else 'segoeuib.ttf' if b else 'segoeui.ttf'), s)
INK, BODY, BTN, LIGHT, MUT, ACC = '#16213E', '#1F2F56', '#33477A', '#E8EEF9', '#5B6783', '#D9622B'
d.text((60, 36), 'DRAINUS · PS Vita', font=f(52, True), fill=INK)
d.text((62, 108), 'Controles / Controls', font=f(30), fill=MUT)
d.text((W - 60, 56), 'en desarrollo / in development', font=f(28), fill=MUT, anchor='ra')
# consola
d.rounded_rectangle((430, 340, 1370, 760), 150, fill=BODY)
d.rounded_rectangle((600, 385, 1200, 715), 12, fill='#0B1226')
d.text((900, 550), '960 × 544', font=f(30), fill='#44557F', anchor='mm')
d.rounded_rectangle((480, 315, 650, 355), 18, fill=BTN); d.text((565, 335), 'L', font=f(30, True), fill=LIGHT, anchor='mm')
d.rounded_rectangle((1150, 315, 1320, 355), 18, fill=BTN); d.text((1235, 335), 'R', font=f(30, True), fill=LIGHT, anchor='mm')
cx, cy = 515, 470
d.rounded_rectangle((cx - 18, cy - 55, cx + 18, cy + 55), 6, fill=BTN); d.rounded_rectangle((cx - 55, cy - 18, cx + 55, cy + 18), 6, fill=BTN)
def circ(x, y, r, t='', sz=30, col=BTN):
    d.ellipse((x - r, y - r, x + r, y + r), fill=col)
    if t: d.text((x, y), t, font=f(sz, sym=True), fill=LIGHT, anchor='mm')
circ(520, 610, 40); circ(520, 610, 24, col='#4A5F99'); circ(1280, 610, 40); circ(1280, 610, 24, col='#4A5F99')
tri, cir, cro, sq = (1285, 420), (1335, 470), (1285, 520), (1235, 470)
for p, t in ((tri, '△'), (cir, '○'), (cro, '✕'), (sq, '□')): circ(p[0], p[1], 27, t)
d.rounded_rectangle((1180, 668, 1236, 692), 12, fill=BTN); d.text((1232, 710), 'SELECT', font=f(18), fill=LIGHT, anchor='mm')
d.rounded_rectangle((1256, 668, 1312, 692), 12, fill=BTN); d.text((1290, 710), 'START', font=f(18), fill=LIGHT, anchor='mm')
def mix(x, y, t, size, col, bold, der):
    """texto con los simbolos en su propia fuente"""
    trozos = [(c, f(size, sym=True)) if c in '△○✕□' else (c, f(size, bold)) for c in t]
    if der: x -= sum(d.textlength(c, font=ff) for c, ff in trozos)
    for c, ff in trozos: d.text((x, y + size * .8), c, font=ff, fill=col, anchor='ls'); x += d.textlength(c, font=ff)
def lab(x, y, es, en, pts, der=False):
    d.line(pts, fill=ACC, width=4, joint='curve'); d.ellipse((pts[-1][0] - 7, pts[-1][1] - 7, pts[-1][0] + 7, pts[-1][1] + 7), fill=ACC)
    mix(x, y, es, 30, INK, True, der); mix(x, y + 42, en, 26, MUT, False, der)
lab(60, 225, 'L · Cambiar velocidad', 'Change speed', [(400, 245), (450, 245), (492, 322)])
lab(60, 430, 'Cruceta · Mover', 'D-pad · Move', [(320, 468), (466, 468)])
lab(60, 590, 'Palanca izq. · Mover', 'Left stick · Move', [(370, 610), (486, 610)])
lab(W - 60, 215, 'R · Ir lento', 'Move slowly', [(1545, 235), (1340, 235), (1300, 320)], True)
lab(W - 60, 320, '△ · Logros (en la pausa)', 'Achievements (pause)', [(1365, 345), (1340, 350), (1300, 405)], True)
lab(W - 60, 450, '○ · Superbomba / Cancelar', 'Super bomb / Cancel', [(1362, 470), (1350, 470)], True)
lab(W - 60, 590, '✕ · Absorber y contraatacar', 'Absorb (hold), release to strike', [(1360, 600), (1340, 590), (1300, 540)], True)
lab(720, 175, '□ · Disparo y misil', 'Shot and missile', [(900, 265), (900, 300), (1175, 420), (1215, 455)])
lab(60, 840, 'SELECT + L + R · Menú MODS', 'MODS menu', [(520, 860), (1100, 860), (1208, 682)])
lab(W - 60, 840, 'START · Pausa y mejoras', 'Pause and upgrades', [(1390, 860), (1370, 860), (1290, 682)], True)
d.rounded_rectangle((60, 950, W - 60, 1070), 18, fill='white')
d.text((90, 972), '✕ también acepta en los menús. Panel trasero para absorber: opcional, apagado de serie. Pantalla táctil: no se usa.', font=f(27, sym=True), fill=INK)
d.text((90, 1020), '✕ also confirms in menus. Rear touch pad to absorb: optional, off by default. Front touch screen: not used.', font=f(25, sym=True), fill=MUT)
im.save(sys.argv[1])

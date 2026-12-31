"""Iconos propios de los botones de la Vita (16 cuadros de 26x18, mismo orden que los avisos del juego) -> motor/vita/botones.png"""
from PIL import Image, ImageDraw
F = {'S': '111100111001111', 'T': '111010010010010', 'A': '010101111101101', 'R': '110101110101101', 'E': '111100110100111', 'L': '100100100100111', 'C': '111100100100111', 'P': '110101110100100', '2': '111001111100111'}
o = Image.new('RGBA', (26 * 16, 18))
def letras(d, x, y, s, c, e=1):
    for ch in s:
        for k, b in enumerate(F[ch]):
            if b == '1': d.rectangle((x + k % 3 * e, y + k // 3 * e, x + k % 3 * e + e - 1, y + k // 3 * e + e - 1), fill=c)
        x += 4 * e
def redondo(d, tinta):
    d.ellipse((5, 1, 20, 16), fill=(12, 14, 20)); d.ellipse((6, 2, 19, 15), fill=(58, 62, 74), outline=(150, 156, 172))
def placa(d, s, e=1):
    a = (4 * len(s) - 1) * e; x = (26 - a) // 2; h = 5 * e; y = (18 - h) // 2
    d.rounded_rectangle((max(0, x - 3), y - 3, min(25, x + a + 2), y + h + 2), 2, fill=(58, 62, 74), outline=(150, 156, 172)); letras(d, x, y, s, (255, 255, 255), e)
for k in range(16):
    i = Image.new('RGBA', (26, 18)); d = ImageDraw.Draw(i)
    if k == 0: redondo(d, 0); [d.line((9, 5 + q, 16 - 0, 12 + q), fill=(150, 190, 255)) or d.line((16, 5 + q, 9, 12 + q), fill=(150, 190, 255)) for q in (0,)]; [d.point(p, (150, 190, 255)) for p in ((12, 9), (13, 8), (10, 5), (15, 5), (10, 12), (15, 12))]
    elif k == 1: redondo(d, 0); d.ellipse((8, 4, 17, 13), outline=(255, 110, 110), width=2)
    elif k == 2: redondo(d, 0); d.rectangle((9, 5, 16, 12), outline=(255, 160, 225), width=1); d.rectangle((9, 5, 16, 5), fill=(255, 160, 225))
    elif k == 3: redondo(d, 0); d.polygon(((12, 4), (13, 4), (17, 12), (8, 12)), outline=(90, 240, 170)); d.line((8, 12, 17, 12), fill=(90, 240, 170))
    elif k in (4, 5): placa(d, 'LR'[k - 4], 2)
    elif k in (6, 7, 12, 13): placa(d, 'LR'[k % 2] + '2')
    elif k in (8, 9): placa(d, ('START', 'SELECT')[k - 8])
    elif k == 10: placa(d, 'PS')
    elif k == 11: d.rounded_rectangle((0, 1, 25, 16), 2, fill=(58, 62, 74), outline=(150, 156, 172))
    else: redondo(d, 0); letras(d, 10, 4, 'LR'[k - 14], (255, 255, 255), 2)
    o.paste(i, (26 * k, 0))
o.save('motor/vita/botones.png', optimize=True)

# Imagenes de los logros (color y gris) y sus nombres en ingles, desde el esquema local de Steam a <vsdata>/logros.
# Uso: python -I tools/logros_iconos.py <UserGameStatsSchema_1975360.bin> work/datos4/vsdata/logros
# Lo que genera es del juego: es de cada usuario y no se comparte.
import io, os, re, struct, sys, urllib.request
from PIL import Image

APP = 1975360


def leer(d, i):
    out = {}
    while i < len(d):
        t = d[i]; i += 1
        if t == 8:
            break
        e = d.index(b'\0', i); k = d[i:e].decode('utf8', 'replace'); i = e + 1
        if t == 0:
            v, i = leer(d, i)
        elif t == 1:
            e = d.index(b'\0', i); v = d[i:e].decode('utf8', 'replace'); i = e + 1
        elif t in (2, 3, 4, 6):
            v = struct.unpack_from('<i', d, i)[0]; i += 4
        else:
            v = 0; i += 8
        out[k] = v
    return out, i


res = {}


def andar(n):
    if isinstance(n, dict):
        if 'name' in n and isinstance(n.get('display'), dict) and re.fullmatch(r'drainus_\d\d', str(n['name'])):
            res[n['name']] = n['display']
        for v in n.values():
            andar(v)


andar(leer(open(sys.argv[1], 'rb').read(), 0)[0])
out = sys.argv[2]; os.makedirs(out, exist_ok=True); total = 0; nombres = []
for k, d in sorted(res.items()):
    for clave, suf in (('icon', ''), ('icon_gray', '_gris')):
        h = d.get(clave, '')
        if not re.fullmatch(r'[0-9a-f]{40}\.jpg', h):
            sys.exit(f'{k}: nombre de imagen inesperado')
        url = f'https://cdn.cloudflare.steamstatic.com/steamcommunity/public/images/apps/{APP}/{h}'
        raw = urllib.request.urlopen(urllib.request.Request(url, headers={'User-Agent': 'icon-fetch'}), timeout=30).read()
        total += len(raw)
        Image.open(io.BytesIO(raw)).convert('RGBA').resize((64, 64), Image.LANCZOS).save(f'{out}/{k}{suf}.png')
    nm, ds = d.get('name'), d.get('desc', '')
    nm = nm.get('english', '') if isinstance(nm, dict) else nm or ''
    ds = ds.get('english', '') if isinstance(ds, dict) else ds
    nombres.append(f'{k}\t{nm}\t{ds}\n')
open(f'{out}/nombres_en.txt', 'w', encoding='utf8', newline='\n').writelines(nombres)
print(len(res), 'logros,', total // 1024, 'KB bajados')

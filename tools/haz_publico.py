"""Copia al repositorio publico solo lo permitido. Uso: haz_publico.py CARPETA_DEL_REPOSITORIO
Lista cerrada de carpetas y extensiones; se niega si ve datos privados. README, imagenes y docs/controls.png viven alli."""
import os, re, shutil, sys

RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
CARPETAS = ['motor', 'tools', 'fuentes']
SUELTOS = ['LICENSE', 'docs/ROADMAP.md', 'docs/VIABILIDAD.md']
EXT = {'.cpp', '.h', '.inc', '.py', '.sh', '.md', '.txt', '.png', '.xml', '.ttf'}
FUERA_DIR = {'__pycache__', 'sce_sys_personal'}
FUERA = {'tools/va.sh'}
PRIVADO = re.compile(r'192\.168\.|10\.0\.0\.\d|andrey|/home/bota|[A-Z]:[\\/]+Users[\\/]|wsl-agent', re.I)

archivos = list(SUELTOS)
for c in CARPETAS:
    for b, ds, fs in os.walk(os.path.join(RAIZ, c)):
        ds[:] = [d for d in ds if d not in FUERA_DIR]
        for f in fs:
            r = os.path.relpath(os.path.join(b, f), RAIZ).replace('\\', '/')
            if r in FUERA or r == 'tools/local.env':
                continue
            if os.path.splitext(f)[1].lower() not in EXT and f != 'CMakeLists.txt':
                sys.exit(f'archivo de un tipo no previsto: {r}')
            archivos.append(r)

for r in archivos:
    if os.path.splitext(r)[1].lower() not in {'.png', '.ttf'} and r != 'tools/haz_publico.py':
        m = PRIVADO.search(open(os.path.join(RAIZ, r), encoding='utf-8', errors='replace').read())
        if m:
            sys.exit(f'dato privado en {r}: "{m[0]}"')

destino = sys.argv[1]
for r in archivos:
    d = os.path.join(destino, r)
    os.makedirs(os.path.dirname(d), exist_ok=True)
    shutil.copyfile(os.path.join(RAIZ, r), d)
print(len(archivos), 'archivos copiados')

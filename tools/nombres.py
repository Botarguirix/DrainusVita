"""Lista de funciones con nombre del juego (tabla nombre/direccion del .exe). Uso: nombres.py EXE SALIDA.tsv
Solo vale para la version comprobada por vpk_personal.py. La salida deriva del juego: no se publica."""
import sys, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from yyx64 import Exe, BASE

TABLA = 0x30323b0

x = Exe(sys.argv[1])
filas = []
a = TABLA
while True:
    n, f = x.u64(a), x.u64(a + 8)
    if not (BASE < n < BASE + 0x4000000 and BASE < f < BASE + 0x4000000):
        break
    filas.append((f - BASE, x.size.get(f - BASE, 0), x.cstr(n - BASE)))
    a += 24
with open(sys.argv[2], 'w', encoding='utf8', newline='\n') as s:
    for f, z, n in sorted(filas):
        s.write(f'{f:x}\t{z}\t{n}\n')
print('funciones con nombre', len(filas))

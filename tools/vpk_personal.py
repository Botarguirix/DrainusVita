"""DRAINUS para PS Vita: fabrica TU VPK desde TU copia de Steam.

Uso:  python tools/vpk_personal.py ["carpeta de DRAINUS"] [--desde PASO]

Deja en build/personal/:  drainus.vpk (el juego) y datos.vpk (los datos, se instala una vez).
Lo que sale lleva logica y datos del juego: es solo para ti, no se comparte.
La carpeta del juego solo se lee.

Hace falta: Python 3, MSYS2 (C:/msys64, con gcc, zlib y bzip2 de ucrt64), VitaSDK (variable VITASDK) con vitaGL,
CMake y Ninja. Se pueden indicar otras rutas con las variables MSYS2 y VITASDK.
"""
import argparse, concurrent.futures as cf, glob, hashlib, os, shutil, subprocess, sys, time, zipfile

RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
MSYS = os.environ.get('MSYS2', 'C:/msys64').replace('\\', '/')
SDK = os.environ.get('VITASDK', 'C:/vitasdk').replace('\\', '/')
JUEGO = 'C:/Program Files (x86)/Steam/steamapps/common/DRAINUS'
SHA = {'DRAINUS.exe': '1c9874c745f6a4f7855e7a5937cd52fe679165f3a4cf831b46609f4d74d3c6c3',
       'data.win': '1a05a0d1ce66917fda1500b2aab617783d610c0e3e88cc0022d566a216d9c666'}
BASE = 0x140000000
OBJDUMP = MSYS + '/ucrt64/bin/objdump.exe'
GCC = SDK + '/bin/arm-vita-eabi-gcc.exe'


def falla(m):
    print('\nNO SE PUDO: ' + m)
    sys.exit(1)


def corre(cmd, log=None, **kw):
    """ejecuta en la raiz; la salida va a work/conversor/<log>.log"""
    os.makedirs('work/conversor', exist_ok=True)
    p = f'work/conversor/{log or "otros"}.log'
    if not os.path.isfile(cmd[0]):   # Windows busca el programa en el PATH de este proceso, no en el que le pasamos
        cmd = [shutil.which(cmd[0], path=kw.get('env', os.environ)['PATH']) or cmd[0], *cmd[1:]]
    with open(p, 'ab') as f:
        r = subprocess.run(cmd, stdout=f, stderr=subprocess.STDOUT, **kw)
    if r.returncode:
        cola = open(p, encoding='utf-8', errors='replace').read()[-2000:]
        falla(f'fallo "{os.path.basename(cmd[0])}" (registro: {p})\n{cola}')


def py(script, *args, **kw):
    corre([sys.executable, script, *args], **kw)


def comprueba(j):
    for n, h in SHA.items():
        p = os.path.join(j, n)
        if not os.path.isfile(p):
            falla(f'no encuentro {n} en "{j}". Pasa la carpeta de tu DRAINUS de Steam.')
        if hashlib.sha256(open(p, 'rb').read()).hexdigest() != h:
            falla(f'{n} no es de la version admitida (Steam 1.0.6.1, build 10363188).')
    for p, q in ((OBJDUMP, 'MSYS2 con binutils de ucrt64'), (MSYS + '/ucrt64/bin/g++.exe', 'g++ de MSYS2 ucrt64'),
                 (MSYS + '/usr/bin/bash.exe', 'bash de MSYS2'), (GCC, 'VitaSDK')):
        if not os.path.isfile(p):
            falla(f'falta {q} ({p})')
    for n in ('cmake', 'ninja'):
        if not shutil.which(n, path=rutas()['PATH']):
            falla(f'falta {n}')


def rutas():
    e = dict(os.environ, VITASDK=SDK)
    e['PATH'] = os.pathsep.join([SDK + '/bin', MSYS + '/ucrt64/bin', e.get('PATH', ''), MSYS + '/usr/bin'])
    return e


def desensambla(exe):
    os.makedirs('work/logica', exist_ok=True)
    sys.path.insert(0, 'tools')
    from yyx64 import Exe
    # .text en cuatro partes, cortando siempre donde empieza una funcion: un corte en mitad de una instruccion la pierde
    ini = [a for a, _, _ in Exe(exe).frag]
    paso = (0x2220000 - 0x1000) // 4
    c = [0x1000] + [min(a for a in ini if a >= 0x1000 + k * paso) for k in (1, 2, 3)] + [0x2220000]

    def uno(k):
        with open(f'work/logica/dis{k}.txt', 'wb') as f:
            subprocess.run([OBJDUMP, '-d', '-M', 'intel', '--no-show-raw-insn', f'--start-address={BASE + c[k]}', f'--stop-address={BASE + c[k + 1]}', exe],
                           stdout=f, check=True)
    with cf.ThreadPoolExecutor(4) as p:
        list(p.map(uno, range(4)))


def lee_juego(exe):
    os.makedirs('work/logica', exist_ok=True)
    py('tools/nombres.py', exe, 'work/logica/funcs.tsv', log='leer')
    desensambla(exe)
    py('tools/censo_logica.py', exe, log='leer')
    py('tools/prepara_logica.py', exe, log='leer')


def traduce(exe):
    g = 'work/logica/gen'
    shutil.rmtree(g, ignore_errors=True)
    env = dict(os.environ, X64_TABLAS='work/logica/tablas.tsv', X64_RUNTIME='/nada', PYTHONHASHSEED='0')
    py('tools/recomp/x64c.py', exe, 'work/logica/sel.txt', 'work/logica/funcs_x64.tsv', g, '-', 'work/logica/repl.tsv', log='traducir', env=env)
    for f in glob.glob(g + '/*'):
        s = open(f, 'rb').read().replace(b'\r\n', b'\n')
        if f.endswith('.c') and os.path.basename(f).startswith('f'):
            s = s.replace(b'rax=N_251ad40(rcx,rdx,r8,r9,rsp-8);', b';')
        open(f, 'wb').write(s)
    shutil.copy('tools/recomp/x64rapido.h', g)
    corre([MSYS + '/usr/bin/bash.exe', 'tools/recomp/rapido.sh', g], log='atajos', env=rutas())
    py('tools/recomp/solodib.py', g, log='atajos')
    shutil.copy('tools/recomp/x64rt.h', g)


def compila_logica():
    o = 'build/logica_vita2'
    shutil.rmtree(o, ignore_errors=True)
    os.makedirs(o)
    flags = ('-std=gnu11 -O2 -mthumb -mcpu=cortex-a9 -mfpu=neon -mfloat-abi=hard -fno-strict-aliasing -fno-tree-vectorize '
             '-fno-asynchronous-unwind-tables -fno-unwind-tables -ffixed-r9 -DIMG_BASE=0x2563000u -w -Itools/recomp').split()
    cs = sorted(glob.glob('work/logica/gen/*.c'), key=os.path.getsize, reverse=True)

    def uno(c):
        corre([GCC, *flags, '-c', c, '-o', f'{o}/{os.path.basename(c)[:-2]}.o'], log='compilar')
    with cf.ThreadPoolExecutor(int(os.environ.get('J', '4'))) as p:
        list(p.map(uno, cs))


def compila_motor():
    e = rutas()
    corre(['cmake', '-S', 'motor', '-B', 'build/vita', '-G', 'Ninja', '-DCMAKE_TOOLCHAIN_FILE=' + SDK + '/share/vita.toolchain.cmake'], log='motor', env=e)
    corre(['ninja', '-C', 'build/vita', '-j' + os.environ.get('J', '4')], log='motor', env=e)


def iconos(j, destino):
    """opcional: iconos de los logros, que Steam publica; si algo falta, el juego va igual sin ellos"""
    steam = os.path.dirname(os.path.dirname(os.path.dirname(j)))
    esquema = os.environ.get('ESQUEMA_LOGROS', steam + '/appcache/stats/UserGameStatsSchema_1975360.bin')
    r = os.path.isfile(esquema) and subprocess.run([sys.executable, '-I', 'tools/logros_iconos.py', esquema, destino], capture_output=True, text=True)
    if not r or r.returncode:
        print('      sin iconos de logros (hacen falta Pillow, internet y el esquema de logros que guarda Steam)')


def datos(j):
    e, o = rutas(), 'build/conv'
    os.makedirs(o, exist_ok=True)
    os.makedirs('build/personal', exist_ok=True)
    gpp = MSYS + '/ucrt64/bin/g++.exe'
    fuentes = ['motor/src/convert.cpp', 'motor/src/convert_vsd.cpp', 'motor/src/stbimpl.cpp', 'motor/tools/vsconv.cpp']
    corre([gpp, '-std=gnu++17', '-O2', '-static', '-Imotor/src', *fuentes, '-o', o + '/vsconv.exe', '-lz', '-lbz2'], log='datos', env=e)
    d = 'work/conversor/datos'
    shutil.rmtree(d, ignore_errors=True)
    corre([os.path.abspath(o + '/vsconv.exe'), 'all', j + '/data.win', j, d], log='datos', env=e)
    iconos(j, d + '/vsdata/logros')
    corre([SDK + '/bin/vita-mksfoex.exe', '-s', 'TITLE_ID=DRNS00003', '-s', 'APP_VER=01.00', 'DRAINUS datos', 'build/personal/param.sfo'], log='datos', env=e)
    arte = 'motor/vita/sce_sys_personal' if os.path.isfile('motor/vita/sce_sys_personal/icon0.png') else 'motor/vita/arte'
    with zipfile.ZipFile('build/personal/datos.vpk', 'w', zipfile.ZIP_STORED) as z:
        z.write('build/personal/param.sfo', 'sce_sys/param.sfo')
        z.write('build/vita/eboot.bin', 'eboot.bin')
        z.write(arte + '/icon0.png', 'sce_sys/icon0.png')
        for raiz, dest in ((d + '/vsdata', 'datos/vsdata'), (j + '/data', 'datos/data')):
            for b, _, fs in os.walk(raiz):
                for n in sorted(fs):
                    p = os.path.join(b, n)
                    z.write(p, dest + '/' + os.path.relpath(p, raiz).replace('\\', '/'))
        z.write(j + '/DRAINUS.exe', 'datos/DRAINUS.exe')
        z.writestr('datos/listo.txt', '1')
    shutil.copy('build/vita/vsvita.vpk', 'build/personal/drainus.vpk')


def main():
    a = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    a.add_argument('juego', nargs='?', default=JUEGO)
    a.add_argument('--desde', default='leer', choices=['leer', 'traducir', 'compilar', 'motor', 'datos'], help='repetir desde un paso')
    o = a.parse_args()
    j = os.path.abspath(o.juego).replace('\\', '/')
    os.chdir(RAIZ)
    comprueba(j)
    exe = j + '/DRAINUS.exe'
    pasos = [('leer', 'Leyendo el juego', lambda: lee_juego(exe)), ('traducir', 'Traduciendo la logica (lo mas largo)', lambda: traduce(exe)),
             ('compilar', 'Compilando la logica', compila_logica), ('motor', 'Compilando el motor', compila_motor),
             ('datos', 'Preparando los datos', lambda: datos(j))]
    empieza = [p[0] for p in pasos].index(o.desde)
    t = time.time()
    for k, (_, texto, f) in enumerate(pasos[empieza:], empieza + 1):
        print(f'[{k}/{len(pasos)}] {texto}...', flush=True)
        t0 = time.time()
        f()
        print(f'      hecho en {(time.time() - t0) / 60:.1f} min', flush=True)
    print(f'\nLISTO en {(time.time() - t) / 60:.0f} min.\n  build/personal/datos.vpk    instalalo una vez\n  build/personal/drainus.vpk  el juego\n'
          'Son solo para ti: llevan datos y logica del juego.')


if __name__ == '__main__':
    main()

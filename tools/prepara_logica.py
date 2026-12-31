"""Prepara la entrada del traductor: desensamblado filtrado a lo alcanzable desde las gml_* y lista de funciones.
Uso: prepara_logica.py EXE   (lee work/logica/dis*.txt y censo.pkl; escribe work/logica/{sel.txt,fix.txt,funcs_x64.tsv,repl.tsv})"""
import bisect, pickle, re, subprocess, sys
sys.path.insert(0, 'tools')
from concurrent.futures import ThreadPoolExecutor
from yyx64 import Exe, BASE
exe = sys.argv[1]; x = Exe(exe); vis, ext, _ = pickle.load(open('work/logica/censo.pkl', 'rb'))
MOTOR = 0x221bd10; DATOS = {0xaa30, 0x1fb810}   # grabaciones de las demos: 3 MB de codigo que solo son datos; las lee yyc.cpp
motor = sorted([t for t in ext if MOTOR <= t < 0x2563000] + list(DATOS))
names = [int(l.split('\t')[0], 16) for l in open('work/logica/funcs.tsv')]
ent = sorted(set(x.size) | set(names) | vis)
tr = [(a, b) for a, b, r in x.frag if r in vis]
con = {r for _, _, r in x.frag}
for f in vis:
    if f not in con and f < MOTOR: tr.append((f, min(ent[bisect.bisect_right(ent, f)], f + 4096)))
tr.sort(); ini = [t[0] for t in tr]
L = {}
for k in range(4):
    for l in open(f'work/logica/dis{k}.txt'):
        p = l.split(':\t', 1)
        if len(p) != 2: continue
        a = int(p[0], 16) - BASE; i = bisect.bisect_right(ini, a) - 1
        if i >= 0 and a < tr[i][1]: L[a] = l
mal = [t for t in tr if t[0] not in L]
ks = sorted(L); 
for a, b in tr:   # restos de datos leidos como codigo dentro del tramo
    i = bisect.bisect_left(ks, a); j = bisect.bisect_left(ks, b)
    if (a, b) not in mal and any('(bad)' in L[k] for k in ks[i:j]): mal.append((a, b))
print('tramos', len(tr), 'desalineados', len(mal))
def dis(t):
    o = subprocess.run(['C:/msys64/ucrt64/bin/objdump.exe', '-d', '-M', 'intel', '--no-show-raw-insn', f'--start-address={BASE+t[0]}', f'--stop-address={BASE+t[1]}', exe], capture_output=True, text=True).stdout
    return [l + '\n' for l in o.splitlines() if ':\t' in l]
for a, b in mal:
    for k in ks[bisect.bisect_left(ks, a):bisect.bisect_left(ks, b)]: L.pop(k, None)
with ThreadPoolExecutor(4) as p:
    for r in p.map(dis, mal):
        for l in r: L[int(l.split(':\t')[0], 16) - BASE] = l
# tablas de salto de clang (dentro de .text): cmp I,N; ja; [lea B,TABLA]; movsxd R,[B+I*4]; add R,B; jmp R
# se deja en R el indice y se apunta la lista de destinos: el traductor hace un switch y no hay que cargar la tabla
R64 = ['rax','rbx','rcx','rdx','rsi','rdi','rbp','rsp'] + [f'r{k}' for k in range(8, 16)]
R32 = dict(zip(R64, ['eax','ebx','ecx','edx','esi','edi','ebp','esp'] + [f'r{k}d' for k in range(8, 16)])); FAM = {v: k for k, v in R32.items()}; FAM.update({k: k for k in R64})
for q in 'abcd': FAM[q + 'l'] = FAM[q + 'x'] = f'r{q}x'
for q in ('si', 'di', 'bp', 'sp'): FAM[q + 'l'] = FAM[q] = 'r' + q
for k in range(8, 16): FAM[f'r{k}b'] = FAM[f'r{k}w'] = f'r{k}'
def tx(k): return re.sub(r'\s+', ' ', L[k].split(':\t', 1)[1].split('#')[0]).strip()
ks = sorted(L); pos = {k: i for i, k in enumerate(ks)}; dueno = {}; tramos = {}
for a, b, r in x.frag: tramos.setdefault(r, []).append((a, b))
tablas = {}; dudas = []; amb = []; leas = {}
def funcion(k):
    i = bisect.bisect_right(ini, k) - 1; a, b = tr[i]
    for r in con_ini.get(a, ()): return r, tramos[r]
    return a, [(a, b)]
con_ini = {}
for a, b, r in x.frag: con_ini.setdefault(a, []).append(r)
def busca_leas(r, rg):
    if r not in leas:
        d = leas[r] = {}
        for a, b in rg:
            for k in ks[bisect.bisect_left(ks, a):bisect.bisect_left(ks, b)]:
                m = re.search(r'\tlea\s+(\w+),\[rip[^#]*# 0x([0-9a-f]+)', L[k])
                if m and 0x1000 <= int(m[2], 16) - BASE < 0x2563000: d.setdefault(m[1], []).append((k, int(m[2], 16) - BASE))
    return leas[r]
for k in ks:
    m = re.match(r'jmp (r\w+)$', tx(k))
    if not m: continue
    i = pos[k]; ma = re.match(r'add (r\w+),(r\w+)$', tx(ks[i - 1])); mm = None; j = i - 1
    while mm is None and j > i - 6: j -= 1; mm = re.match(r'movsxd (r\w+),DWORD PTR \[(r\w+)\+(r\w+)\*4(?:\+0x0)?\]$', tx(ks[j]))
    if not ma or not mm or ma[1] != m[1] or mm[1] != m[1] or ma[2] != mm[2]:
        if '(bad)' not in ''.join(L[q] for q in ks[max(0, i - 6):i]): dudas.append((hex(k), 'forma'))
        continue
    base = mm[2]; idx = mm[3]; n = None
    for q in range(j - 1, j - 14, -1):
        t = tx(ks[q]); c = re.match(r'cmp (\w+),(0x[0-9a-f]+|\d+)$', t)
        if c and FAM.get(c[1]) == idx: n = int(c[2], 0) + 1; break
    r, rg = funcion(k); cop = re.match(r'mov (r\w+),(r\w+)$', tx(ks[j - 1])); fuente = cop[2] if cop and cop[1] == base else base
    dentro = lambda v: any(a <= v < b for a, b in rg) and v in L
    if n is None: dudas.append((hex(k), 'sin cota')); continue
    cand = []
    for kl, t in busca_leas(r, rg).get(fuente, []):
        ds = [(t + x.u32(t + 4 * q)) & 0xffffffff for q in range(n)]
        if all(dentro(v) for v in ds): cand.append((kl, t, ds))
    if not cand: dudas.append((hex(k), 'sin tabla')); continue
    prev = [c for c in cand if c[0] < k] or cand; el = max(prev, key=lambda c: c[0])
    if len({c[1] for c in cand}) > 1: amb.append((k, el, cand))
    tablas[k] = el[2]; L[ks[j]] = f'   {BASE+ks[j]:x}:\tmov    {R32[m[1]]},{R32[idx]}\n'; L[ks[i - 1]] = f'   {BASE+ks[i-1]:x}:\tnop\n'
print('tablas de salto', len(tablas), 'dudosas', len(dudas), dudas[:12], 'con varias posibles', len(amb))
lejos = [(k, el, c) for k, el, c in amb if pos[k] - pos[el[0]] > 5]; usadas = {}
for k, el, c in amb: usadas.setdefault(el[1], []).append(k)
# comprobacion: camino hacia atras desde el salto; la primera carga de la base que aparece por cada camino tiene que ser la elegida
pred = {}
def previos(r, rg):
    if r not in pred:
        d = pred[r] = {}
        for a, b in rg:
            for k in ks[bisect.bisect_left(ks, a):bisect.bisect_left(ks, b)]:
                t = tx(k); op = t.split(' ')[0]; m = re.match(r'j\w+ 0x([0-9a-f]+)$', t)
                if m: d.setdefault(int(m[1], 16) - BASE, []).append(k)
                if k in tablas:
                    for v in tablas[k]: d.setdefault(v, []).append(k)
                if op not in ('jmp', 'ret', 'ud2', 'int3') and pos[k] + 1 < len(ks): d.setdefault(ks[pos[k] + 1], []).append(k)
    return pred[r]
mal2 = 0
for k, el, c in lejos:
    r, rg = funcion(k); d = previos(r, rg); reg = re.search(r'lea\s+(\w+),', L[el[0]])[1]; vis2 = set(); pila = [k]; halla = set()
    while pila:
        q = pila.pop()
        for p2 in d.get(q, ()):
            if p2 in vis2: continue
            vis2.add(p2); t = tx(p2); m = re.match(r'(\w+) (\w+)(,|$)', t)
            if m and m[1] not in ('cmp', 'test', 'push', 'call', 'jmp', 'bt', 'ucomisd', 'comisd') and FAM.get(m[2]) == reg: halla.add(p2)
            else: pila.append(p2)
    if halla != {el[0]}: mal2 += 1; print('   REVISAR', hex(k), 'elegida', hex(el[0]), 'llegan', [(hex(h), tx(h)) for h in halla][:5])
print('elegidas de lejos', len(lejos), 'mal', mal2)
open('work/logica/tablas.tsv', 'w', newline='\n').write(''.join(f'{k:x}\t' + ' '.join(f'{v:x}' for v in t) + '\n' for k, t in sorted(tablas.items())))
for t in motor: L[t] = f'   {BASE+t:x}:\tret\n'
open('work/logica/sel.txt', 'w', newline='\n').writelines(L[k] for k in sorted(L))
fs = sorted({f for f in vis if f < MOTOR and f not in DATOS and f in L and any(a <= f < b for a, b in tr[max(0, bisect.bisect_right(ini, f) - 1):][:1])})
open('work/logica/funcs_x64.tsv', 'w', newline='\n').write(''.join(f'{f:x}\t{"p" if f in x.size else "c"}\n' for f in fs))
open('work/logica/repl.tsv', 'w', newline='\n').write(''.join(f'{t:x}\tN_{t:x}\n' for t in motor))
print('funciones', len(fs), 'motor', len(motor), 'instrucciones', len(L), 'bad restantes', sum('(bad)' in l for l in L.values()))

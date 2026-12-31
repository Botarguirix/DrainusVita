"""Lectura del ejecutable YYC de 64 bits (GameMaker 2.3+): secciones, .pdata y tabla gml. Solo lee; lo derivado va a work/."""
import re, struct
BASE = 0x140000000
class Exe:
    def __init__(s, ruta):
        d = s.d = open(ruta, 'rb').read(); e = struct.unpack_from('<I', d, 60)[0]
        n = struct.unpack_from('<H', d, e + 6)[0]; o = e + 24 + struct.unpack_from('<H', d, e + 20)[0]
        s.sec = {}
        for k in range(n):
            s.sec[d[o:o+8].rstrip(b'\0').decode('latin1')] = struct.unpack_from('<4I', d, o + 8); o += 40
        vs, va, rs, ro = s.sec['.pdata']; s.size = {}; s.frag = []
        for k in range(vs // 12):
            a, b, u = struct.unpack_from('<3I', d, ro + 12 * k)
            if a: r = s.raiz(a, u); s.size[r] = s.size.get(r, 0) + b - a; s.frag.append((a, b, r))
        s.frag.sort()
    def off(s, rva):
        for vs, va, rs, ro in s.sec.values():
            if va <= rva < va + rs: return ro + rva - va
        return None
    def raiz(s, a, u):
        while True:
            q = s.off(u)
            if not (s.d[q] >> 3) & 4: return a
            c = s.d[q + 2]; a, _, u = struct.unpack_from('<3I', s.d, q + 4 + 2 * ((c + 1) & ~1))
    def u32(s, r): return struct.unpack_from('<I', s.d, s.off(r))[0]
    def u64(s, r): return struct.unpack_from('<Q', s.d, s.off(r))[0]
    def cstr(s, r):
        o = s.off(r)
        return None if o is None else s.d[o:s.d.index(b'\0', o)].decode('utf8', 'replace')

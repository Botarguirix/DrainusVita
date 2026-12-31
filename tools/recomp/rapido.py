# rapido.py DIR : funciones del C generado con el mismo cuerpo que una ya acelerada (copias por archivo) -> su atajo R_*
import re,glob,sys,hashlib
A=['1bbacd0','1ac0','1910','9310','4700','36b0','35f0','37d0','194860','1a40','9010','9210','6600','1bee50','1cd240']
F={}; fs=glob.glob(sys.argv[1]+'/f*.c'); T={}
def norma(b,n):
    b=re.sub(r'\bR_|\bG_','G_',b); b=re.sub(r'\bL_[0-9a-f]+','L',b); b=re.sub(r'/\*.*?\*/','',b); b=re.sub(r'IMG\+0x[0-9a-f]+u\);\s*\n\s*rax=\(uint32_t\)\(\(uint32_t\)rax\);\s*\n\s*;?\s*\n?\s*switch','switch',b)
    b=b.replace(n,'YO'); return re.sub(r'\s+',' ',b)
for f in fs:
    s=T[f]=open(f,encoding='utf8').read()
    for m in re.finditer(r'^uint64_t G_([0-9a-f]+)\((.*?)\) \{\n(.*?)^\}',s,re.M|re.S):
        if len(m[3])<16000: F[m[1]]=(m[2],norma(m[3],m[1]))
inv={}
for n,(a,b) in F.items(): inv.setdefault((a.count(','),b),[]).append(n)
M={}
for k in A+['1890']:
    if k not in F: continue
    a,b=F[k]
    for n in inv[(a.count(','),b)]:
        if n not in A: M[n]='1bbacd0' if k=='1890' else k
print({k:list(M.values()).count(k) for k in set(M.values())})
n=0
for f,s in T.items():
    def r(m):
        global n
        if m[1] in M: n+=1; return '=R_'+M[m[1]]+'('
        return m[0]
    t=re.sub(r'=G_([0-9a-f]+)\(',r,s)
    if t!=s: open(f,'w',encoding='utf8',newline='\n').write(t)
print(n,'llamadas')

# solodib.py DIR : eventos Draw que solo dibujan la propia imagen (draw_self) -> gen/dibuja.c, para no entrar en la logica por cada uno
import re,sys,glob
N={}
for l in open('work/logica/funcs.tsv',encoding='utf8'): a=l.rstrip('\n').split('\t'); N[a[0]]=a[-1]
r=[]
for f in sorted(glob.glob(sys.argv[1]+'/f*.c')):
    for t in ('\n'+open(f,encoding='utf8').read()).split('\nuint64_t G_')[1:]:
        t=t[:t.find('\n}')]; n=N.get(t[:t.find('(')],'')
        if '_Draw_' not in n or len(t)>6000: continue
        c=re.findall(r'(?:\b[NFGR]N?_[0-9a-f]+|RVAR|CALLN|x64_\w+)\(',t)
        if c==['N_227bff0('] and 'if(' not in t: r.append((t[:t.find('(')],n))
open(sys.argv[1]+'/dibuja.c','w',newline='\n').write('#include <stdint.h>\nconst uint32_t g_solodib[]={'+','.join('0x'+a+'u' for a,_ in r)+',0};\n')
print(len(r),[n for _,n in r][:200:9])

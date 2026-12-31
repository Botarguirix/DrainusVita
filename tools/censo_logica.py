import sys,re,collections,bisect,pickle
from multiprocessing import Pool
sys.path.insert(0,'tools'); from yyx64 import *
rx=re.compile(r'^\s+([0-9a-f]+):\t(call|jmp|lea)\s+(.*)$'); hx=re.compile(r'0x(1[0-9a-f]{8})\b')
def trozo(k):
    out=[]
    for l in open(f'work/logica/dis{k}.txt'):
        if '\tcall' in l or '\tjmp' in l or ('\tlea' in l and '# 0x' in l):
            m=rx.match(l)
            if m:
                h=hx.search(m[3]); t=int(h[1],16)-BASE if h else None
                if m[2]=='lea' and (t is None or t>=0x2563000): continue
                if m[2]=='jmp' and t is None: continue
                out.append((int(m[1],16)-BASE,m[2],t,None if t is not None else m[3].strip()))
    return out
if __name__=='__main__':
    with Pool(4) as p: E=[e for q in p.map(trozo,range(4)) for e in q]
    x=Exe(sys.argv[1]); g={int(l.split('\t')[0],16):l.rstrip('\n').split('\t')[2] for l in open('work/logica/funcs.tsv')}
    fr=x.frag; ini=[f[0] for f in fr]
    def dueno(a):
        i=bisect.bisect_right(ini,a)-1
        return fr[i][2] if i>=0 and fr[i][0]<=a<fr[i][1] else None
    por=collections.defaultdict(list); hoja=collections.defaultdict(list)
    ent=sorted(set(g)|set(x.size))
    for a,o,t,s in sorted(set(E),key=lambda e:e[0]):
        d=dueno(a)
        if d is None: d=ent[bisect.bisect_right(ent,a)-1]; 
        por[d].append((a,o,t,s))
    LIM=0x221bd10
    vis=set();pila=[a for a in g];ext=collections.Counter();quien=collections.defaultdict(set);ind=collections.Counter();leas=collections.Counter()
    while pila:
        f=pila.pop()
        if f in vis: continue
        vis.add(f)
        for a,o,t,s in por.get(f,()):
            if o=='lea': leas[t]+=1; continue
            if t is None: ind[re.sub(r'(QWORD PTR |\s)','',s)[:24]]+=1; continue
            if t>=LIM: ext[t]+=1; quien[t].add(f)
            elif dueno(t)==f and t!=f: continue
            elif o=='jmp' and t not in x.size and t not in g: continue
            else: pila.append(t)
    aux=[a for a in vis if a not in g]
    print('alcanzadas',len(vis),'auxiliares',len(aux),'bytes',sum(x.size.get(a,0) for a in vis),'aux bytes',sum(x.size.get(a,0) for a in aux))
    print('motor: destinos',len(ext),'llamadas',sum(ext.values())); 
    for t,n in ext.most_common(400): print(hex(t),n,len(quien[t]),x.size.get(t),sorted(g.get(q,hex(q)) for q in quien[t])[0][:50])
    print('INDIRECTAS',ind.most_common(25)); print('LEA codigo',[(hex(a),n) for a,n in leas.most_common(30)])
    pickle.dump((vis,dict(ext),dict(quien)),open('work/logica/censo.pkl','wb'))

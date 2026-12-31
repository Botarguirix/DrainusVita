# directos.py DIR : las funciones del juego que tienen version directa en yyc.cpp la prueban primero (r_pausa, r_fuera, r_corre, r_humo)
import re,sys,glob
A={'1ba120':('uint32_t r_pausa(uint32_t,uint32_t);','r_pausa((uint32_t)rcx,(uint32_t)r8)','r8'),
 '1d14c0':('uint32_t r_fuera(uint32_t,uint32_t,int32_t,uint32_t);','r_fuera((uint32_t)rcx,(uint32_t)r8,(int32_t)r9,(uint32_t)L64(rsp+0x28u))','r8'),
 '1ba9e0':('uint32_t r_corre(uint32_t,int32_t,uint32_t);','r_corre((uint32_t)r8,(int32_t)r9,(uint32_t)L64(rsp+0x28u))','r8'),
 '6b0130':('uint32_t r_humo(uint32_t);','r_humo((uint32_t)rcx)','0')}
for f in glob.glob(sys.argv[1]+'/f*.c'):
    s=open(f,encoding='utf8',newline='').read(); o=s
    for r,(d,c,v) in A.items():
        if d in s: continue
        k=' FENTER(0x'+r+');'
        if k in s: assert s.count(k)==1; s=s.replace(k,' {extern '+d+' if('+c+') return '+v+';}\n'+k)
    if 'uint64_t G_194ff0(uint32_t rsp, uint64_t rcx' in s and 'r_sinPunto' not in s:   # TestCollision
        i=s.index('uint64_t G_194ff0(uint32_t rsp, uint64_t rcx'); j=s.index('\n}',i); t=s[i:j]
        for k,v in ((' X6.q[0]=L64((IMG+0x25654a0u));X6.q[1]=0;\n',' {extern uint32_t r_sinPunto(uint32_t,uint32_t); r_sinPunto((uint32_t)rbx,(uint32_t)rbp);}\n'),
                    ('L_1969e9:;\n',' {extern int r_casilla(uint32_t); int q=r_casilla((uint32_t)rbp); if(q==1) goto L_1978d1; if(q==2) goto L_19787d;}\n')):
            assert t.count(k)==1; t=t.replace(k,k+v)
        s=s[:i]+t+s[j:]
    if s!=o: open(f,'w',encoding='utf8',newline='').write(s); print(f)

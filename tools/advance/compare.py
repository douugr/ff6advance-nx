#!/usr/bin/env python3
"""Compare screens of two smoke.sh runs: compare.py RUN_A RUN_B"""
import sys,glob,os,json,re
a,b=sys.argv[1:3];same=tot=0
for f in sorted(glob.glob(a+'/*/dump/*.fb.bgrx')):
    g=f.replace(a,b,1);tot+=1
    if not os.path.exists(g):print('missing',g);continue
    x,y=open(f,'rb').read(),open(g,'rb').read()
    n=sum(x[i:i+3]!=y[i:i+3] for i in range(0,min(len(x),len(y)),4))
    if n==0:same+=1
    else:
        w=[open(p.replace('.fb.bgrx','.wram.bin'),'rb').read() for p in(f,g)]
        print(f'{f[len(a)+1:]}: {100*n/(len(x)//4):.1f}% pixels, {sum(p!=q for p,q in zip(*w))} WRAM bytes')
print('identical screens',same,'of',tot)
def ex(d):
    r={}
    for f in glob.glob(d+'/*/log.txt'):
        m=re.search(r'\{"snesrecomp_execution":(\{.*?\})\}',open(f,errors='replace').read())
        if m:e=json.loads(m[1]);n,i=e['native_bus_cycles'],e['interpreted_bus_cycles'];r[f.split('/')[-2]]=(f'{100*n/(n+i):.0f}%',e['interpreted_instructions'])
    return r
A,B=ex(a),ex(b)
for k in sorted(A):print(k,'native share',A[k][0],'->',B.get(k,('?',))[0])

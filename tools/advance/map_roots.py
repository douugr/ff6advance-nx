#!/usr/bin/env python3
"""Relocate FF6 USA v1.1 analysis roots onto a modified ROM.

Original instruction boundaries come from recomp/disassembly-layout.json. Each
original instruction is matched by opcode, ignoring operands that relinking can
move; banks are then aligned as sequences, so inserted code is tolerated.
"""
import json,re,sys,glob,collections,bisect
orig=open(sys.argv[1],'rb').read(); new=open(sys.argv[2],'rb').read(); recomp=sys.argv[3]; out=sys.argv[4]
lay=json.load(open(recomp+'/disassembly-layout.json'))
ins={}
for a,n in lay['instructions']: ins[int(a,16)&0x3fffff]=n
# operand kept (not relocatable): implied, immediates, dp forms, sep/rep
REL8={0x10,0x30,0x50,0x70,0x80,0x90,0xB0,0xD0,0xF0}
def pat(o,n):
    op=orig[o]
    if n==1 or op in(0xC2,0xE2): return [(j,orig[o+j]) for j in range(n)]
    if n==2 and op not in REL8: return [(0,op),(1,orig[o+1])]
    return [(0,op)]
def fpat(start,maxi):
    p=[];o=start;k=0
    while o in ins and k<maxi:
        p+=[(o-start+j,b) for j,b in pat(o,ins[o])];o+=ins[o];k+=1
        if orig[o-1] in(0x60,0x6B,0x40) and ins.get(o-1)==1: break
    return p,o-start,k
def rx(p,l):
    b=[b'.']*l
    for j,v in p:b[j]=re.escape(bytes([v]))
    return re.compile(b'(?=('+b''.join(b)+b'))',re.S)
roots=[]
for f in sorted(glob.glob(recomp+'/candidate-roots-*.toml')):
    t=open(f).read()
    for nm,a,bk in re.findall(r'name = "(\w+)"\s*\naddr = "(\w+)"\s*\nbank = 0x(\w+)',t):
        roots.append((((int(bk,16)&0x3f)<<16)|int(a,16),nm))
roots=sorted(set(roots))
cand={}
for a,nm in roots:
    p,l,k=fpat(a,24)
    if not p: cand[a]=(0,[]);continue
    bk=a&0x3f0000
    hits=[bk+m.start() for m in rx(p,l).finditer(new[bk:bk+0x10000])]
    cand[a]=(sum(1 for _ in p),hits)
# monotone alignment per bank: longest increasing chain weighted by pattern strength, unique hits first
res={};bybank=collections.defaultdict(list)
for a,nm in roots:bybank[a>>16].append(a)
for bk,L in bybank.items():
    nodes=[(a,h,min(cand[a][0],40)/len(cand[a][1])) for a in L for h in cand[a][1][:200]]
    nodes.sort()
    best=[0]*len(nodes);prev=[-1]*len(nodes);tree={}
    # fenwick for prefix max on h
    F=[(0,-1)]*65538
    def q(i):
        r=(0,-1)
        while i>0:
            if F[i][0]>r[0]:r=F[i]
            i-=i&-i
        return r
    def u(i,v):
        while i<65538:
            if v[0]>F[i][0]:F[i]=v
            i+=i&-i
    i=0
    while i<len(nodes):
        j=i
        while j<len(nodes) and nodes[j][0]==nodes[i][0]:
            s,p=q(nodes[j][1]&0xffff);best[j]=s+nodes[j][2];prev[j]=p;j+=1
        for k in range(i,j):u((nodes[k][1]&0xffff)+1,(best[k],k))
        i=j
    if nodes:
        k=max(range(len(nodes)),key=lambda z:best[z])
        while k>=0:res[nodes[k][0]]=nodes[k][1];k=prev[k]
stat=collections.Counter();un=[]
for a,nm in roots:
    b=0xC0+(a>>16)
    if a in res:stat[(b,'mapped')]+=1;stat[(b,'moved')]+=res[a]!=a
    elif len(cand[a][1])==1 and cand[a][0]>=12:res[a]=cand[a][1][0];stat[(b,'out-of-order unique')]+=1
    else:un.append((a,nm,cand[a][0],len(cand[a][1])));stat[(b,'unmapped')]+=1
for k,v in sorted(stat.items()):print(f'{k[0]:02X} {k[1]}: {v}')
json.dump({'map':{f'{a+0xC00000:06X}':f'{r+0xC00000:06X}' for a,r in sorted(res.items())},'names':{f'{a+0xC00000:06X}':n for a,n in roots},'unmapped':[(f'{a+0xC00000:06X}',n,s,h) for a,n,s,h in un]},open(out,'w'),indent=0)
print('unmapped sample',[(f'{a+0xC00000:06X}',n,s,h) for a,n,s,h in un[:40]])

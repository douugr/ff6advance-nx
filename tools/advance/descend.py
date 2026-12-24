#!/usr/bin/env python3
"""Recursive-descent 65816 walk with M/X tracking: finds call targets.
usage: descend.py ROM seeds.json out.json [layout.json for validation]
seeds: {"C00000":[m,x] or null}"""
import json,sys,collections
rom=open(sys.argv[1],'rb').read();seeds=json.load(open(sys.argv[2]))
N=len(rom)
L=[2,2,2,2,2,2,2,2,1,2,1,1,3,3,3,4, 2,2,2,2,2,2,2,2,1,3,1,1,3,3,3,4, 3,2,4,2,2,2,2,2,1,2,1,1,3,3,3,4, 2,2,2,2,2,2,2,2,1,3,1,1,3,3,3,4,
 1,2,2,2,3,2,2,2,1,2,1,1,3,3,3,4, 2,2,2,2,3,2,2,2,1,3,1,1,4,3,3,4, 1,2,3,2,2,2,2,2,1,2,1,1,3,3,3,4, 2,2,2,2,2,2,2,2,1,3,1,1,3,3,3,4,
 2,2,3,2,2,2,2,2,1,2,1,1,3,3,3,4, 2,2,2,2,2,2,2,2,1,3,1,1,3,3,3,4, 2,2,2,2,2,2,2,2,1,2,1,1,3,3,3,4, 2,2,2,2,2,2,2,2,1,3,1,1,3,3,3,4,
 2,2,2,2,2,2,2,2,1,2,1,1,3,3,3,4, 2,2,2,2,2,2,2,2,1,3,1,1,3,3,3,4, 2,2,2,2,2,2,2,2,1,2,1,1,3,3,3,4, 2,2,2,2,3,2,2,2,1,3,1,1,3,3,3,4]
assert len(L)==256
MI={0x09,0x29,0x49,0x69,0x89,0xA9,0xC9,0xE9};XI={0xA0,0xA2,0xC0,0xE0};BR={0x10,0x30,0x50,0x70,0x90,0xB0,0xD0,0xF0}
def off(a):
    b=a>>16;o=((b&0x3f)<<16)|(a&0xffff)
    if b>=0xC0 or (0x80<=b<0xC0 and a&0x8000) or (b<0x40 and a&0x8000): return o if o<N else None
    return None
def norm(a):
    o=off(a);return None if o is None else 0xC00000|o
exits={};info={};tables={}
def table(pc,t):
    bk=pc&0xff0000;r=[];lo=0x10000;a=t
    while a<lo and len(r)<256:
        o=off(bk|a)
        if o is None or o+1>=N:break
        w=rom[o]|rom[o+1]<<8
        if w==0 or w==0xffff:break
        if w>=t:lo=min(lo,w)
        elif abs(w-t)>0x6000:break
        r.append(bk|w);a+=2
    return r
def walk(f,m,x):
    seen={};calls=collections.Counter();ex=set();bad=0;st=[(f,m,x,())];dyn=[]
    while st:
        pc,m,x,fl=st.pop()
        while 1:
            if (pc,m,x) in seen or len(seen)>6000:break
            o=off(pc)
            if o is None or o+3>=N:bad+=1;break
            op=rom[o];n=L[op]+((op in MI and not m) or (op in XI and not x));seen[(pc,m,x)]=n
            if op in(0,2,0xDB,0x42):bad+=1;break
            nx=(pc&0xff0000)|((pc+n)&0xffff);a1=rom[o+1];w=a1|rom[o+2]<<8
            if op==0xC2:m,x=m and not a1&32,x and not a1&16
            elif op==0xE2:m,x=m or bool(a1&32),x or bool(a1&16)
            elif op==0x08:fl=(fl+((m,x),))[-6:]
            elif op==0x28:
                if fl:(m,x),fl=fl[-1],fl[:-1]
            elif op in BR or op in(0x80,0x82):
                d=((a1^128)-128) if op!=0x82 else ((w^0x8000)-0x8000);t=(pc&0xff0000)|((pc+n+d)&0xffff)
                if op in BR:st.append((t,m,x,fl))
                else:pc=t;continue
            elif op in(0x20,0x22):
                t=norm(((pc&0xff0000)|w) if op==0x20 else (w|rom[o+3]<<16))
                if t is None:
                    if op==0x20:bad+=1;break
                else:
                    k=(t,bool(m),bool(x));calls[k]+=1;e=exits.get(k)
                    if e is not None:
                        if len(e)==1:m,x=next(iter(e))
                        elif not e:break
            elif op in(0x4C,0x5C):
                t=norm(((pc&0xff0000)|w) if op==0x4C else (w|rom[o+3]<<16))
                if t is None:ex.add((bool(m),bool(x)));break
                pc=t;continue
            elif op in(0x7C,0xFC):
                e=table(pc,w);tables[pc]=(w,e)
                for t in e:
                    t=norm(t)
                    if t:dyn.append((t,bool(m),bool(x)))
                if op==0x7C:ex.add((bool(m),bool(x)));break
            elif op in(0x6C,0xDC):ex.add((bool(m),bool(x)));break
            elif op in(0x60,0x6B,0x40):ex.add((bool(m),bool(x)));break
            m,x=bool(m),bool(x);pc=nx
    return dict(ins=seen,calls=calls,exits=ex,bad=bad,dyn=dyn)
def infer(f):
    # width whose straight-line walk hits fewest bad opcodes; tie -> M1X0
    best=None
    for r,(m,x) in enumerate([(True,False),(True,True),(False,False),(False,True)]):
        w=walk(f,m,x);s=(w['bad'],r)
        if best is None or s<best[0]:best=(s,(m,x))
    return best[1]
start=[]
for k,v in seeds.items():
    a=int(k,16);start.append((a,)+(tuple(map(bool,v)) if v else infer(a)))
for it in range(5):
    todo=collections.deque(start);done={}
    while todo:
        k=todo.popleft()
        if k in done:continue
        w=walk(*k);done[k]=w
        if w['bad'] and k not in start and it: continue   # do not follow calls out of garbage
        todo.extend(w['calls']);todo.extend(w['dyn'])
    ne={k:w['exits'] for k,w in done.items()}
    ch=sum(ne.get(k)!=exits.get(k) for k in ne);exits=ne
    print('iter',it,'function variants',len(done),'exit changes',ch,file=sys.stderr)
    if not ch:break
cov={}
for w in done.values():
    if w['bad']:continue
    for (pc,m,x),n in w['ins'].items():cov.setdefault(0xC00000|(off(pc)),set()).add(n)
targets=collections.defaultdict(lambda:[0,1,set()])
for k,w in done.items():
    if w['bad']:continue
    for (t,m,x),c in w['calls'].items():
        q=targets[t];q[0]+=c;q[2].add((m,x))
for t in list(targets):
    if all(done[(t,m,x)]['bad'] for m,x in targets[t][2]):targets[t][1]=0
json.dump({'targets':{f'{t:06X}':{'calls':v[0],'clean':v[1],'mx':sorted(v[2])} for t,v in sorted(targets.items())},'tables':{f'{p:06X}':[f'{t:04X}',len(e)] for p,(t,e) in sorted(tables.items())},'covered':{f'{a:06X}':sorted(v) for a,v in cov.items()}},open(sys.argv[3],'w'))
print('call targets',len(targets),'clean',sum(v[1] for v in targets.values()),'instructions',len(cov),'tables',len(tables))
if len(sys.argv)>4:
    lay={int(a,16):n for a,n in json.load(open(sys.argv[4]))['instructions']}
    ok=sum(1 for a,v in cov.items() if a in lay and lay[a] in v);miss=[a for a in cov if a not in lay]
    print('VALIDATION instr correct',ok,'of',len(cov),'not on a boundary',len(miss),'coverage of authority',f'{sum(a in cov for a in lay)/len(lay):.3f}')
    print('clean call targets on boundary',sum(1 for t,v in targets.items() if v[1] and t in lay),'off',[f'{t:06X}' for t,v in targets.items() if v[1] and t not in lay][:20])

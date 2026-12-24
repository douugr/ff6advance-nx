#!/usr/bin/env python3
"""Build recomp/disassembly-layout.json for the modified ROM.
usage: make_layout.py ORIG_ROM NEW_ROM orig_layout.json map.json descend.json out.json
Keeps only instruction boundaries carried over from the original disassembly, or
reached by the call walk without overlapping any other decoding."""
import json,sys,hashlib,collections
O=open(sys.argv[1],'rb').read();H=open(sys.argv[2],'rb').read();lay=json.load(open(sys.argv[3]));m=json.load(open(sys.argv[4]));d=json.load(open(sys.argv[5]))
ins={int(a,16)&0x3fffff:n for a,n in lay['instructions']}
REL8={0x10,0x30,0x50,0x70,0x80,0x90,0xB0,0xD0,0xF0}
def same(o,h,n):
    if h+n>len(H) or O[o]!=H[h]:return False
    op=O[o]
    if op in(0xC2,0xE2):return O[o+1]==H[h+1]
    return True
got={}
carried=0
for a,r in m['map'].items():
    o=int(a,16)&0x3fffff;h=int(r,16)&0x3fffff
    while o in ins and same(o,h,ins[o]):
        if h in got:break
        n=ins[o];got[h]=n;o+=n;h+=n
# unchanged stretches at the same address
for o,n in ins.items():
    if O[o:o+n]==H[o:o+n] and O[max(0,o-8):o+n+8]==H[max(0,o-8):o+n+8]:got.setdefault(o,n)
own=collections.Counter()
for h,n in got.items():
    for j in range(n):own[h+j]+=1
got={h:n for h,n in got.items() if all(own[h+j]==1 for j in range(n))}
carried=len(got)
own=set()
for h,n in got.items():own.update(range(h,h+n))
cov={int(a,16)&0x3fffff:v for a,v in d['covered'].items()}
c2=collections.Counter()
for h,v in cov.items():
    for j in range(max(v)):c2[h+j]+=1
for h,v in cov.items():
    if len(v)==1 and h not in got and all(c2[h+j]==1 and h+j not in own for j in range(v[0])):got[h]=v[0]
code=set()
for h,n in got.items():code.update(range(h,h+n))
dr=[]
for x in lay['data_regions']:
    s=int(x['start_pc24'],16)&0x3fffff;e=int(x['end_pc24'],16)&0x3fffff or len(O)
    if O[s:e]==H[s:e] and not any(q in code for q in range(s,min(e,s+70000))):dr.append(x)
# banks where the walk ran into data on this ROM: leave them to the interpreter
got={h:n for h,n in got.items() if (h>>16)+0xC0 not in (0xCA,0xDC,0xE8,0xFC,0xFE)}
out={'schema':lay['schema'],'rom_sha256':hashlib.sha256(H).hexdigest(),'provenance':{'method':'relocated from the v1.1 layout plus call walk (tools/advance)'},'probe_entry_modes':True,
 'instructions':[[f'0x{h+0xC00000:06X}',n] for h,n in sorted(got.items())],'entries':[],'data_regions':dr,'dispatches':[]}
json.dump(out,open(sys.argv[6],'w'),indent=0)
print('instructions',len(got),'carried',carried,'data regions kept',len(dr),'of',len(lay['data_regions']))
if hashlib.sha256(H).digest()==hashlib.sha256(O).digest():print('self-check wrong boundaries',sum(h not in ins or ins[h]!=n for h,n in got.items()))
else:print(dict(sorted(collections.Counter(f'{(h>>16)+0xC0:02X}' for h in got).items())))

import json,collections,re,sys
def filt(d,known):
    cov={int(a,16):v for a,v in d['covered'].items()}
    # byte ownership by instructions with a single observed length
    inner=set()
    for a,v in cov.items():
        if len(v)==1:
            for j in range(1,v[0]):inner.add(a+j)
    r=[]
    for t,v in d['targets'].items():
        a=int(t,16)
        if v['clean'] and a not in known and a not in inner:r.append((a,v['calls']))
    return r
o=json.load(open('d_orig.json'));h=json.load(open('d_hack.json'));m=json.load(open('map.json'))
lay={int(a,16) for a,_ in json.load(open('../ff6recomp/recomp/disassembly-layout.json'))['instructions']}
K={int(a,16) for a in m['names']}
fo=filt(o,K);print('original: extra targets kept',len(fo),'on true boundary',sum(a in lay for a,_ in fo))
alltg={int(t,16) for t,v in o['targets'].items() if v['clean']};print('original: official roots',len(K),'rediscovered',len(K&alltg))
MK={int(a,16) for a in m['map'].values()}
fh=filt(h,MK);print('hack: mapped',len(MK),'new',len(fh),dict(sorted(collections.Counter(f'{a>>16:02X}' for a,_ in fh).items())))
print('new in expanded banks',[f'{a:06X}x{c}' for a,c in fh if a>=0xF00000][:80])
json.dump([[f'{a:06X}',c] for a,c in fh],open('new.json','w'))
O=open('../ff6recomp/Final Fantasy III (USA) (Rev 1).sfc','rb').read();H=open('../roms/FFVI_SNES_Advance_v1.8_Regular.sfc','rb').read()
for pc in ('C09B59','C15E4E','C1450F','C10005','C50160','C31370','C311CE','C31577'):
    x=int(pc,16)&0x3fffff;print(pc,'orig',O[x-6:x+6].hex(' '),'| hack same place',H[x-6:x+6].hex(' '))
    op=O[x];ctx=O[x-10:x+1];bk=x&0x3f0000;i=H.find(ctx,bk,bk+65536);print('   10-byte context found at',hex(0xC00000+i+10) if i>=0 else None, H[i+10:i+13].hex(' ') if i>=0 else '')
print('vectors orig',O[0xffe4:0x10000].hex(' '));print('vectors hack',H[0xffe4:0x10000].hex(' '));print('ff00',O[0xff00:0xff18].hex(' '),'|',H[0xff00:0xff18].hex(' '))
for b in range(0xF0,0x100):
    s=H[(b&63)<<16:((b&63)+1)<<16];print(f'{b:02X}: ff/00 fill {100*(s.count(255)+s.count(0))//65536}% jsl-into-refs',len(re.findall(b'[\x22\x5c]..'+re.escape(bytes([b])),H[:0x300000],re.S)),end='; ')

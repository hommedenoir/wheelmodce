# Finds the two GTA IV automatic-shift jumps by byte pattern. Usage: python gearbox_sigscan.py GTAIV.exe [EFLC.exe ...]
import struct,sys,re
def load(f):
    b=open(f,'rb').read()
    pe=struct.unpack_from('<I',b,0x3c)[0]
    ns=struct.unpack_from('<H',b,pe+6)[0]; osz=struct.unpack_from('<H',b,pe+20)[0]
    base=struct.unpack_from('<I',b,pe+24+28)[0]
    secs=[]
    o=pe+24+osz
    for i in range(ns):
        name=b[o:o+8].rstrip(b'\0'); vs,va,rs,ra=struct.unpack_from('<IIII',b,o+8)
        secs.append((name,va,vs,ra,rs)); o+=40
    return b,base,secs
def va2off(base,secs,va):
    r=va-base
    for n,v,vs,ra,rs in secs:
        if v<=r<v+max(vs,rs): return r-v+ra
def off2va(base,secs,off):
    for n,v,vs,ra,rs in secs:
        if ra<=off<ra+rs: return off-ra+v+base
def compile_sig(s):
    return re.compile(b''.join(b'.' if t=='??' else re.escape(bytes([int(t,16)])) for t in s.split()), re.S)
SIGS={
 'up  ': ('0F 2F F5 76 ?? 0F B6 76 ?? 3B C6 0F 8D ?? ?? ?? ?? 0F 2F DA 76 ??', 11),
 'down': ('66 83 FA 01 7E ?? F3 0F 10 54 86 ?? F3 0F 59 05 ?? ?? ?? ??', 4),
}
for f in sys.argv[1:]:
    b,base,secs=load(f); print(f.split('/')[-1])
    for k,(s,off) in SIGS.items():
        hits=[m.start() for m in compile_sig(s).finditer(b)]
        print(' ',k,len(hits),'match(es):',[hex(off2va(base,secs,h+off)) for h in hits], [b[h+off:h+off+6].hex(' ') for h in hits])

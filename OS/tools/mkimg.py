#!/usr/bin/env python3
"""Baut Kernel und FAT-Images.  Module: Volume (FAT12/16 lesen/schreiben).
 mkimg.py kernel                     -> build/kernel.bin + kernel.sym
 mkimg.py hd IMAGE [datei[=ZIEL] ..] -> neues 7945-Image (55 MB) mit Bootsektor, Kernel, Dateien
 mkimg.py fd IMAGE [datei ..]        -> 5,25-Zoll-Image (286720 Byte), startfaehig
 mkimg.py fd8 IMAGE [datei ..]       -> 8-Zoll-Image 9895A
 mkimg.py ls|get|put|del IMAGE ...   -> Dateien im Image bearbeiten"""
import sys,os,struct,time
sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
import hpc
ROOT=os.path.dirname(os.path.dirname(os.path.abspath(__file__))); B=os.path.join(ROOT,'build')
KORG=0xB800  # ROM-Lader benutzt 9000-9004, FA00-FA15, FB00-FB7F: dort nichts hinladen
GEO={'hd':(108416,4,512,110,2,0xF8,224,32,7),'fd':(560,1,64,72,1,0xFD,3,16,2),'fd8':(2250,1,64,72,1,0xE5,7,30,2)}
#      512er-Sektoren, Sekt/Cluster, Wurzeleintraege, reserviert, FATs, Medium, Sekt/FAT, Sekt/Spur(256), Koepfe
def kernel():
    w,g=hpc.compile_(os.path.join(ROOT,'src','kernel.c'),KORG,0xFE48,hpc.BOOTF,'kernel','kernel')
    if hpc.KLOAD+len(w)>0xCF80 or g.end>0xF9E0: raise hpc.Err('Kernel zu gross: Ende %04X'%g.end)
    if g.lab['__reloc']-g.lab['__relocf']!=2: raise hpc.Err('Einsprungpunkte')
    n=(len(w)+127)//128
    if n>142: raise hpc.Err('Kernel passt nicht in die reservierten Sektoren')
    open(B+'/kernel.bin','wb').write(struct.pack('>2H',hpc.KLOAD+g.lab['__reloc']-KORG,n)+struct.pack('>%dH'%len(w),*w))
    open(B+'/kernel.sym','w').write('\n'.join('%04X %s'%(a,s) for s,a in sorted(g.sym.items(),key=lambda x:x[1])))
    print('Kernel: %d Woerter (%d Bloecke), Code bis %04X, Ende %04X, Base Page %d/%d, ausgelagert %d'%(len(w),n,g.codeend,g.end,g.used,0xFF60-0xFE48,len(g.spill)))
    if g.unused: print('  ungenutzt:',*g.unused)
def boot(kind):
    n,spc,root,res,nf,med,spf,spt,hd=GEO[kind]
    k=open(B+'/kernel.bin','rb').read(); entry,cnt=struct.unpack('>2H',k[:4]); k=k[4:]
    b=bytearray(512); b[0:3]=b'\xeb\xfe\x90'; b[3:11]=b'DOS64   '
    struct.pack_into('<HBHBHHBHHHLL',b,11,512,spc,res,nf,root,n if n<65536 else 0,med,spf,spt,hd,0,0 if n<65536 else n)
    b[0x24]=0x80 if kind=='hd' else 0; b[0x26]=0x29; struct.pack_into('<L',b,0x27,0x64100A if kind=='hd' else int(time.time())&0xffffffff)
    b[0x2b:0x36]=b'DOS64      '; b[0x36:0x3e]=b'FAT16   ' if kind=='hd' else b'FAT12   '
    if kind=='fd':
        # Interne Laufwerke: ROM verlangt Wort 13=0C45, 14=1234 und 20-mal die Summe der Woerter 0..14 ab Wort 15
        struct.pack_into('>2H',b,26,0x0C45,0x1234); q=sum(struct.unpack('>15H',b[:30]))&0xffff
        struct.pack_into('>20H',b,30,*[q]*20); at=0x46
    else: at=0x40; b[0x4a:0x50]=b'DOS/64'
    struct.pack_into('>5H',b,at,hpc.KLOAD,1,hpc.KLOAD+128,cnt-1,entry-2 if kind=='fd' else entry); b[510:512]=b'\x55\xaa'
    # Kernel ab 256-Byte-Block 1: Block 1 = zweite Haelfte von Sektor 0 -> 55AA liegt am Ende dieses Blocks!
    return b,k
class Volume:
    def __init__(s,path): s.f=open(path,'r+b'); s.mount()
    def mount(s):
        b=s.rd(0,512); s.bps,s.spc,s.res,s.nf,s.root,n16,med,s.spf=struct.unpack_from('<HBHBHHBH',b,11); n=n16 or struct.unpack_from('<L',b,32)[0]
        s.rs=s.res+s.nf*s.spf; s.ds=s.rs+s.root//16; s.ncl=(n-s.ds)//s.spc; s.f16=s.ncl>=4085; s.csz=s.spc*512
        s.fat=bytearray(s.rd(s.res*512,s.spf*512))
    def rd(s,o,n): s.f.seek(o); return s.f.read(n)
    def wr(s,o,d): s.f.seek(o); s.f.write(d)
    def get(s,c):
        if s.f16: return struct.unpack_from('<H',s.fat,c*2)[0]
        v=struct.unpack_from('<H',s.fat,c*3//2)[0]; v=v>>4 if c&1 else v&0xfff; return v|0xf000 if v>=0xff0 else v
    def set(s,c,v):
        if s.f16: return struct.pack_into('<H',s.fat,c*2,v)
        o=c*3//2; x=struct.unpack_from('<H',s.fat,o)[0]; v&=0xfff
        struct.pack_into('<H',s.fat,o,(x&0xf)|v<<4 if c&1 else (x&0xf000)|v)
    def chain(s,c):
        r=[]
        while 2<=c<0xfff0:
            r.append(c); c=s.get(c)
            if len(r)>s.ncl: raise Exception('FAT-Schleife')
        return r
    def coff(s,c): return (s.ds+(c-2)*s.spc)*512
    def sync(s):
        for i in range(s.nf): s.wr((s.res+i*s.spf)*512,s.fat)
        s.f.flush()
    def alloc(s,n):
        r=[]; c=2
        while len(r)<n:
            if c>=s.ncl+2: raise Exception('voll')
            if s.get(c)==0: r.append(c)
            c+=1
        for i,x in enumerate(r): s.set(x,r[i+1] if i+1<n else 0xffff)
        return r
    def dirspans(s,d): return [(s.rs*512,s.root*32)] if d==0 else [(s.coff(c),s.csz) for c in s.chain(d)]
    def entries(s,d):
        for o,n in s.dirspans(d):
            b=s.rd(o,n)
            for i in range(0,n,32):
                yield o+i,b[i:i+32]
    @staticmethod
    def n83(n):
        a,_,e=n.upper().partition('.'); return (a[:8].ljust(8)+e[:3].ljust(3)).encode()
    def find(s,d,n):
        for o,e in s.entries(d):
            if e[0]==0: break
            if e[0]!=0xe5 and e[:11]==s.n83(n) and not e[11]&8: return o,e
    def walk(s,p):
        ps=[x for x in p.replace('\\','/').split('/') if x]; d=0
        for x in ps[:-1]: d=struct.unpack_from('<H',s.find(d,x)[1],26)[0]
        return d,ps[-1] if ps else ''
    def add(s,p,data,attr=0x20):
        d,n=s.walk(p); old=s.find(d,n)
        if old:
            for c in s.chain(struct.unpack_from('<H',old[1],26)[0]): s.set(c,0)
            o=old[0]
        else:
            o=next((o for o,e in s.entries(d) if e[0] in(0,0xe5)),None)
            if o is None:
                if d==0: raise Exception('Wurzelverzeichnis voll')
                x=s.alloc(1)[0]; s.set(s.chain(d)[-1],x); s.wr(s.coff(x),bytes(s.csz)); o=s.coff(x)     # Verzeichnis um einen Cluster verlaengern
        cl=s.alloc((len(data)+s.csz-1)//s.csz) if data else []
        for i,c in enumerate(cl): s.wr(s.coff(c),data[i*s.csz:(i+1)*s.csz].ljust(s.csz,b'\0'))
        t=time.localtime(); dt=(t.tm_year-1980)<<9|t.tm_mon<<5|t.tm_mday; tm=t.tm_hour<<11|t.tm_min<<5|t.tm_sec//2
        s.wr(o,s.n83(n)+bytes([attr])+bytes(10)+struct.pack('<HHHL',tm,dt,cl[0] if cl else 0,0 if attr&16 else len(data))); s.sync(); return cl
    def mkdir(s,p):
        d,n=s.walk(p)
        if s.find(d,n): return
        c=s.add(p,bytes(s.csz),16)[0]
        e=lambda nm,cl:nm.ljust(11).encode()+b'\x10'+bytes(14)+struct.pack('<HL',cl,0)
        s.wr(s.coff(c),e('.',c)+e('..',d)); s.f.flush()
    def read(s,p):
        d,n=s.walk(p); o,e=s.find(d,n); c,z=struct.unpack_from('<HL',e,26); return b''.join(s.rd(s.coff(x),s.csz) for x in s.chain(c))[:z]
    def check(s):
        """Konsistenzpruefung: liefert Liste der Fehler"""
        err=[]; used={}
        def dirw(d,p):
            for o,e in s.entries(d):
                if e[0]==0: break
                if e[0]==0xe5 or e[11]&8 or e[0]==0x2e: continue
                c,z=struct.unpack_from('<HL',e,26); nm=p+'/'+(e[:8].decode('latin1').strip()+'.'+e[8:11].decode('latin1').strip()).rstrip('.')
                try: ch=s.chain(c) if c else []
                except Exception as x: err.append(nm+': '+str(x)); continue
                for x in ch:
                    if x in used: err.append('%s: Cluster %d doppelt mit %s'%(nm,x,used[x]))
                    used[x]=nm
                if ch and s.get(ch[-1])<0xfff8: err.append('%s: Kette endet mit %04X'%(nm,s.get(ch[-1])))
                if e[11]&16: dirw(c,nm)
                elif (z+s.csz-1)//s.csz!=len(ch): err.append('%s: Groesse %d, %d Cluster'%(nm,z,len(ch)))
        dirw(0,'')
        lost=[c for c in range(2,s.ncl+2) if s.get(c) and c not in used]
        if lost: err.append('verlorene Cluster: %s'%lost[:10])
        for i in range(s.nf):
            if s.rd((s.res+i*s.spf)*512,s.spf*512)!=bytes(s.fat): err.append('FAT-Kopie %d abweichend'%i)
        return err
def new(kind,path):
    n,spc,root,res,nf,med,spf,_,_=GEO[kind]; b,k=boot(kind)
    with open(path,'wb') as f:
        # Block 0 = Bootsektor (256 B); Block 1.. = Kernel.  Der Kernel ueberdeckt 55AA in Sektor 0 nicht: siehe sysimg
        f.truncate({'fd8':1182720}.get(kind,n*512)); f.write(sysimg(b,k))
        f.seek(res*512)
        for i in range(nf): f.seek((res+i*spf)*512); f.write(bytes([med,0xff,0xff])+(b'\xff' if spf>100 else b''))
    return Volume(path)
def sysimg(b,k):
    """Bootsektor (512 B) + Kernel. Das ROM laedt ab 256-Byte-Block 1, dessen Ende 55AA sein muss (fuer PC-Werkzeuge).
    Der Kernel haelt dafuer in Wort 127 seines ersten Blocks einen Platzhalter frei."""
    k=bytearray(k)
    if k[254:256]!=b'\x55\xaa': raise hpc.Err('Kernel-Wort 127 ist nicht 55AA')
    return bytes(b[:256])+bytes(k)
def d88(img,out):
    """Rohimage 35x2x16x256 -> D88 (von MAME les- und schreibbar)"""
    d=open(img,'rb').read(); body=b''; off=[]
    for t in range(70):
        off.append(688+len(body))
        for r in range(16): body+=bytes([t>>1,t&1,r,1])+struct.pack('<H',16)+bytes(8)+struct.pack('<H',256)+d[(t*16+r)*256:][:256]
    open(out,'wb').write(b'DOS64'.ljust(26,b'\0')+b'\0\0'+struct.pack('<L',688+len(body))+struct.pack('<164L',*(off+[0]*94))+body)
def und88(f,out):
    d=open(f,'rb').read(); img=bytearray(286720); n=0
    for o in struct.unpack_from('<164L',d,32):
        if not o or o>=len(d): continue
        cnt=struct.unpack_from('<H',d,o+4)[0]
        for _ in range(cnt):
            c,h,r=d[o:o+3]; z=struct.unpack_from('<H',d,o+14)[0]
            if c<35 and r<16 and z==256: img[(c*32+h*16+r)*256:][:0]=b''; p=(c*32+h*16+r)*256; img[p:p+256]=d[o+16:o+272]; n+=1
            o+=16+z
    open(out,'wb').write(img); print(n,'Sektoren')
def imd(img,out):
    """Rohimage -> IMD (ImageDisk, zum Schreiben echter Disketten am PC)"""
    d=open(img,'rb').read(); b=b'IMD 1.18: DOS/64\r\n\x1a'
    for t in range(70):
        b+=bytes([5,t>>1,t&1,16,1])+bytes(range(16))
        for r in range(16):
            s=d[(t*16+r)*256:][:256]; b+=b'\2'+s[:1] if s==s[:1]*256 else b'\1'+s
    open(out,'wb').write(b)
def put(v,args):
    for a in args:
        s,_,d=a.partition('='); d=d or os.path.basename(s)
        dd=''
        for x in d.replace('\\','/').split('/')[:-1]: dd+='/'+x; v.mkdir(dd)
        v.add(d,open(s,'rb').read())
if __name__=='__main__':
    c,a=sys.argv[1],sys.argv[2:]
    try:
        if c=='kernel': kernel()
        elif c in GEO: put(new(c,a[0]),a[1:])
        elif c=='ls':
            v=Volume(a[0]); d=0
            for x in (a[1].split('/') if len(a)>1 else []): d=struct.unpack_from('<H',v.find(d,x)[1],26)[0]
            for o,e in v.entries(d):
                if e[0]==0: break
                if e[0]!=0xe5: print(e[:11].decode('latin1'),'%02X'%e[11],struct.unpack_from('<HL',e,26))
        elif c=='get': open(a[2] if len(a)>2 else os.path.basename(a[1]),'wb').write(Volume(a[0]).read(a[1]))
        elif c=='put': put(Volume(a[0]),a[1:])
        elif c in('d88','und88','imd'): globals()[c](a[0],a[1])
        elif c=='check':
            e=Volume(a[0]).check(); print('\n'.join(e) or 'Dateisystem in Ordnung'); sys.exit(bool(e))
    except hpc.Err as e: sys.exit(str(e))

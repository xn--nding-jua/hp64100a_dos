#!/usr/bin/env python3
"""HP-IB-Plattenemulator fuer MAME (Slot remote488).
Aufruf: hpibdisk.py PORT ADR:TYP:IMAGE[:IMAGE2] ...   TYP = 7945 (CS/80), 9895 (AMIGO) oder mess (Messgeraet zum Testen, IMAGE beliebig)
MAME:   -ieee_rem remote488 -bitb socket.localhost:PORT
Schreibt direkt in die Image-Dateien. Option -v protokolliert, -1 beendet nach einer Verbindung."""
import socket, sys, os, struct
V='-v' in sys.argv or '-vv' in sys.argv
def log(*a):
    if V: print(*a,flush=True)

class CS80:
    ident=b'\x02\x20'
    def __init__(s,adr,files):
        s.adr=adr; s.f=open(files[0],'r+b'); s.n=os.path.getsize(files[0])//256
        s.lba=0; s.len=256; s.q=2; s.err=0; s.exec=None; s.stat=bytes(20)
        s.pp=True; s.wr=bytearray(); log('CS80 adr',adr,'Bloecke',s.n)
    def clear(s): s.lba=0; s.len=0xffffffff; s.q=0; s.exec=None; s.pp=True; s.stat=bytes(20)
    def fail(s,bit):
        b=bytearray(20); b[0]=0; b[1]=0xff; b[2+bit//8]|=0x80>>(bit%8); s.stat=bytes(b); s.q=1; s.exec=None; log('CS80 Fehler',bit)
    def listen(s,sec,d,end):
        if sec==0x05: s.command(bytes(d))
        elif sec==0x0e and s.exec=='w':
            s.wr+=d
            if end:
                if len(s.wr)!=s.len: s.fail(12)
                else:
                    s.f.seek(s.lba*256); s.f.write(s.wr); s.f.flush(); s.lba+=(len(s.wr)+255)//256
                    log('  geschrieben',len(s.wr))
                s.wr=bytearray(); s.exec=None
            else: return
        elif sec==0x12:
            if 8 in d[:2]: s.clear()
        elif sec==0x10: s.pp=False; return
        else: s.fail(10)
        s.pp=True
    def command(s,d):
        log('CS80 cmd',d.hex()); i=0
        if s.q==2: return
        s.q=0
        try:
            while i<len(d):
                b=d[i]; i+=1
                if b&0xf0==0x20 or b==0x34 or b&0xf8==0x40: pass
                elif b==0x10:
                    a=int.from_bytes(d[i:i+6],'big'); i+=6
                    if a>=s.n: return s.fail(7)
                    s.lba=a
                elif b==0x18: s.len=int.from_bytes(d[i:i+4],'big'); i+=4
                elif b==0x48: i+=1
                elif b==0x39: i+=2
                elif b==0x3b: i+=1
                elif b==0: s.exec='r' if s.len else None
                elif b==2: s.exec='w'; s.wr=bytearray()
                elif b==4: pass
                elif b==0x0d: s.exec='s'
                elif b==0x35: s.exec='d'
                else: return s.fail(5)
        except IndexError: s.fail(9)
    def talk(s,sec):
        if sec==0x10:
            q=s.q
            if s.q==2: s.q=0
            return bytes([q]),'q'
        if sec==0x0e:
            e,s.exec=s.exec,None
            if e=='r':
                n=min(s.len,(s.n-s.lba)*256); s.f.seek(s.lba*256); r=s.f.read(n).ljust(n,b'\0'); log('  gelesen',s.lba,n); s.lba+=(n+255)//256; return r,'x'
            if e=='s': r=s.stat; s.stat=bytes(20); return r,'x'
            if e=='d':
                u=b'\x80\x01\x00\x64\x04'+b'\x00\x07\x94\x50'+struct.pack('>HB',256,1)+bytes(12)+b'\0'+struct.pack('>HBH',967,6,31)+struct.pack('>HL',0,s.n-1)+b'\1'
                return u,'x'
        s.fail(10); return b'\1','x'

class Amigo:
    ident=b'\x00\x81'; G=(77,2,30)
    def __init__(s,adr,files):
        s.adr=adr; s.f=[open(f,'r+b') for f in files]; s.u=0; s.lba=[0,0]; s.dsj=2; s.s1=0; s.st=None; s.pp=True; s.fbit=[1,1]
    def clear(s): s.dsj=0; s.s1=0; s.st=None; s.pp=True; s.lba=[0,0]
    def bad(s,e): s.dsj=1; s.s1=e; s.st=None; log('AMIGO Fehler',e)
    def listen(s,sec,d,end):
        d=bytes(d); s.pp=True; log('AMIGO',sec,d.hex()[:24])
        if sec==0 and s.st=='w':
            s.f[s.u].seek(s.lba[s.u]*256); s.f[s.u].write(d.ljust(256,b'\0')[:256]); s.f[s.u].flush(); s.lba[s.u]+=1; s.dsj=0; s.st=None; return
        if sec==0x10: s.pp=False; return
        if len(d)<2: return s.bad(10)
        op=d[0]
        if d[1]>=len(s.f): return s.bad(0x17)
        s.u=d[1]
        if sec in(8,10) and op==3:
            r=0
            if s.fbit[s.u]: r|=8; s.fbit[s.u]=0
            s.stat=bytes([s.s1,s.u,6<<1,r]); s.st='s'; s.dsj=0; s.s1=0; return
        if s.fbit[s.u]: return s.bad(0x13)
        if op in(2,12) and len(d)==6:
            c,h,x=d[2]*256+d[3],d[4],d[5]
            if c>=77 or h>1 or x>=30: return s.bad(0x1f)
            s.lba[s.u]=(c*2+h)*30+x; s.dsj=0
        elif op==5: s.st='r'; s.dsj=0
        elif op==8: s.st='w'; s.dsj=0
        elif op==0x18: s.f[s.u].seek(0); s.f[s.u].write(bytes([d[4]])*(77*60*256)); s.dsj=0
        else: s.bad(1)
    def talk(s,sec):
        if sec==0x10:
            if s.st: s.bad(10)          # DSJ vor der Datenphase ist ein Protokollfehler
            d=s.dsj; s.dsj=0 if d==2 else d; return bytes([d]),'q'
        if sec==8 and s.st=='s': s.st=None; return s.stat,'x'
        if sec==0 and s.st=='r':
            s.st=None; s.f[s.u].seek(s.lba[s.u]*256); s.lba[s.u]+=1; return s.f[s.u].read(256).ljust(256,b'\0'),'x'
        s.bad(10); return b'\1','x'

class Geraet:
    """einfaches IEEE-488-Messgeraet (Typ mess): kein Identify, antwortet auf *IDN?, Serial Poll, Trigger, Clear"""
    ident=None; pp=False; srq=None
    def __init__(s,adr,files): s.adr=adr; s.n=0; s.r=None; s.trg=0
    def clear(s): s.r=None; s.n=0; log('GERAET clear')
    def trigger(s): s.trg+=1; s.srq=True; log('GERAET trigger')
    def listen(s,sec,d,end):
        log('GERAET empfaengt',bytes(d)); s.r=b'HP,TESTGERAET,0,1.0\r\n' if d.upper().startswith(b'*IDN?') else None
    def talk(s,sec):
        if sec=='spoll':
            s.srq=False; return b'\x42','q'
        r=s.r or b'+%d.%03dE+00,T%d\r\n'%(s.n,s.n*7%1000,s.trg); s.n+=not s.r; s.r=None; return r,'q'

class Bus:
    spe=False
    def __init__(s,conn,devs): s.c=conn; s.d=devs; s.atn=False; s.mode={}; s.ppb=None; s.buf=bytearray(); s.unt=False; s.tk=None
    def send(s,b):
        if '-vv' in sys.argv and b!=b'K:00,': log('>',b[:12],len(b))
        s.c.sendall(b)
    def pp(s):
        b=0
        for d in s.d:
            if d.pp: b|=0x80>>d.adr
            if getattr(d,'srq',None) is not None: s.send(b'R:08,' if d.srq else b'S:08,'); d.srq=None
        if b!=s.ppb: s.ppb=b; s.send(b'P:%02x,'%b)
    def flush(s,end):
        for d in s.d:
            m=s.mode.get(d)
            if m and m[0]=='l' and (s.buf or end) and m[1] is not None: d.listen(m[1],s.buf,end)
        s.buf=bytearray(); s.pp()
    def cmd(s,b):
        b&=0x7f; g=b&0x60; a=b&0x1f
        if g!=0x60 and s.buf: s.flush(False)
        if b in(0x14,4):
            for d in s.d:
                if b==0x14 or s.mode.get(d,'x')[0]=='l': d.clear()
            s.pp()
        elif b in(0x18,0x19): s.spe=b==0x18
        elif b==8:
            for d in s.d:
                if s.mode.get(d,'x')[0]=='l' and hasattr(d,'trigger'): d.trigger(); s.pp()
        elif b==0x3f: s.mode={d:m for d,m in s.mode.items() if m[0]!='l'}
        elif g==0x20:
            for d in s.d:
                if d.adr==a: s.mode[d]=('l',-1 if d.ident is None else None); d.pp=False; s.last=('l',d)
                elif s.mode.get(d,'x')[0]=='l': pass
            s.pp()
        elif g==0x40:
            s.mode={d:m for d,m in s.mode.items() if m[0]!='t'}; s.tk=None; s.last=('u',None) if a==31 else None
            for d in s.d:
                if d.adr==a: s.mode[d]=('t',None); s.last=('t',d); d.pp=False; s.tk=(d,'spoll' if s.spe else None) if d.ident is None else None
            s.pp()
        elif g==0x60 and s.last:
            if s.last[0]=='u':
                for d in s.d:
                    if d.adr==a and d.ident: s.tk=(None,d.ident)
            elif s.last[0]=='l': s.mode[s.last[1]]=('l',a)
            else: s.tk=(s.last[1],a)
        if g not in(0x60,) and g not in(0x20,0x40): s.last=None
    last=None
    def run(s):
        s.pp(); rest=b''
        while True:
            x=s.c.recv(65536)
            if not x: return
            rest+=x; *ms,rest=rest.replace(b'\n',b',').replace(b' ',b',').split(b',')
            for m in ms:
                if len(m)<4: continue
                t=chr(m[0]); v=int(m[2:],16)
                if '-vv' in sys.argv and t not in 'J': log('<',m.decode())
                if t=='D': s.cmd(v) if s.atn else s.buf.append(v)
                elif t=='E': s.buf.append(v); s.flush(True)
                elif t=='J': s.send(b'K:00,')
                elif t=='Q': s.send(b'P:%02x,'%(s.ppb or 0))
                elif t=='X': s.send(b'Y:00,')
                elif t=='R' and v&1: s.atn=True
                elif t=='S' and v&1:
                    s.atn=False
                    if s.tk:
                        d,q=s.tk; s.tk=None
                        r,k=(q,'i') if d is None else d.talk(q)
                        s.send(b''.join(b'D:%02x,'%y for y in r[:-1])+b'E:%02x,X:00,'%r[-1])
                        if k=='x': d.pp=True
                        s.pp()
def main():
    a=[x for x in sys.argv[1:] if x[0]!='-']; devs=[]
    for x in a[1:]:
        adr,typ,*fs=x.split(':'); fs=[f.replace('|',':') for f in fs]
        devs.append({'7945':CS80,'9895':Amigo,'mess':Geraet}[typ](int(adr),fs))
    srv=socket.socket(); srv.setsockopt(socket.SOL_SOCKET,socket.SO_REUSEADDR,1); srv.bind(('127.0.0.1',int(a[0]))); srv.listen(1)
    while True:
        c,_=srv.accept(); c.setsockopt(socket.IPPROTO_TCP,socket.TCP_NODELAY,1); log('verbunden')
        try: Bus(c,devs).run()
        except ConnectionError: pass
        log('getrennt')
        if '-1' in sys.argv: return
if __name__=='__main__': main()

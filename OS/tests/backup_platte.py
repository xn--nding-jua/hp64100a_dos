#!/usr/bin/env python3
"""HP 7945 mit Fehlern, Gegenstelle fuer HPDISK /B.  backup_platte.py PORT ABBILD ART
ART: ok | einschalt (Einschaltstatus wie eine echte Platte) | defekt (Bloecke in BAD nicht lesbar, 130 erst beim 3. Versuch)
     warnung (Daten gut, aber Status "mit Wiederholung gelesen") | tot (verstummt ab Block 200) | hustet (verstummt einmal kurz)
     amigo (keine CS/80-Platte)
Meldet am Ende alle empfangenen Kommandos, die nicht in ERLAUBT stehen."""
import sys,os
sys.path.insert(0,os.path.join(os.path.dirname(os.path.abspath(__file__)),'..','tools'))
import hpibdisk as h
BAD={5,127,128,299}; port,abbild,art=sys.argv[1:4]
class Platte(h.CS80):
    n130=0; stumm=False; gehustet=False; fremd=set()
    def __init__(s,a,f): super().__init__(a,f); s.q=2 if art!='ok' else 0; s.ein=art!='ok'; s.gut=0
    def clear(s):
        q=s.q; super().clear()
        if s.gut>=0 and art=='hustet': s.stumm=False
        if s.ein: s.ein=False; s.fail(30)            # Power Fail bleibt bis Request Status stehen
    def listen(s,sec,d,end):
        if sec==0x0e: s.fremd.add('Daten zur Platte!')
        super().listen(sec,d,end)
        if s.stumm: s.pp=False
    def command(s,d):
        i=0
        while i<len(d):
            b=d[i]; i+=1+{0x10:6,0x18:4,0x3b:1,0x48:1}.get(b,0)
            if b not in(0,0x0d,0x10,0x18,0x20,0x2f,0x34,0x35,0x3b,0x40): s.fremd.add('%02X'%b)
        super().command(d)
        if s.exec=='r':
            if art=='tot' and s.lba>=200 or art=='hustet' and s.lba>=128 and not s.gehustet: s.stumm=s.gehustet=True; s.exec=None
    def talk(s,sec):
        if sec==0x0e and s.exec=='r':
            a=s.lba; m=a+s.len//256; r=super().talk(sec); boese=[b for b in BAD if a<=b<m]
            if art=='defekt':
                if a<=130<m: s.n130+=1; boese+=[130]*(s.n130<3)
                if boese: k=(min(boese)-a)*256+100; s.fail(41); return (r[0][:k],'x')
            if art=='warnung': s.fail(60)
            return r
        return super().talk(sec)
if art=='amigo': Platte=type('A',(h.Amigo,),{'fremd':set()}); 
import socket
d=Platte(0,[abbild]); srv=socket.socket(); srv.bind(('127.0.0.1',int(port))); srv.listen(1); srv.settimeout(60); c,_=srv.accept()
c.setsockopt(socket.IPPROTO_TCP,socket.TCP_NODELAY,1)
try: h.Bus(c,[d]).run()
except ConnectionError: pass
print('PLATTE fremde Kommandos:',sorted(d.fremd))

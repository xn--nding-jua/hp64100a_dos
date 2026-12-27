"""Gegenstelle fuer Tests: xmtest.py PORT send|recv|sendtext DATEI   (TCP-Server, den MAME als RS-232 benutzt)"""
import socket,sys,time
def crc(b):
    c=0
    for x in b:
        c^=x<<8
        for _ in range(8): c=(c<<1^0x1021 if c&0x8000 else c<<1)&0xffff
    return c
s=socket.socket(); s.bind(('127.0.0.1',int(sys.argv[1]))); s.listen(1); s.settimeout(55); c,_=s.accept(); c.settimeout(50); m,f=sys.argv[2:4]
def r1():
    b=c.recv(1)
    if not b: sys.exit('getrennt')
    return b[0]
if m=='send':
    d=open(f,'rb').read()
    while r1()!=67: pass
    for n in range(1,(len(d)+127)//128+1):
        b=d[(n-1)*128:n*128].ljust(128,b'\x1a'); k=crc(b)
        for t in range(5):
            x=bytearray(b)
            if n==3 and t==0: x[5]^=1     # absichtlicher Uebertragungsfehler
            c.sendall(bytes([1,n&255,255-(n&255)])+x+bytes([k>>8,k&255])); a=r1()
            while a==67: a=r1()
            if a==6: break
    c.sendall(b'\4'); print('gesendet, Quittung',r1(),flush=True)
elif m=='recv':
    o=b''; c.sendall(b'C'); c.settimeout(3)
    while True:
        try: h=r1()
        except TimeoutError: c.sendall(b'C'); continue
        c.settimeout(50)
        if h==4: c.sendall(b'\6'); break
        if h!=1: continue
        b=b''.join(bytes([r1()]) for _ in range(132)); ok=b[0]==255-b[1] and crc(b[2:130])==b[130]<<8|b[131]
        if ok: o+=b[2:130]
        c.sendall(b'\6' if ok else b'\x15')
    open(f,'wb').write(o); print('empfangen',len(o),flush=True)
time.sleep(4)

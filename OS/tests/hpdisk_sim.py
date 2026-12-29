#!/usr/bin/env python3
"""Fuehrt hpdisk/HPDISK.COM ohne 486er aus: CPU = Unicorn (liegt in tests/pylib), GPIB-Chip = Modell des uPD7210,
Bus = MAME-Slot remote488.  hpdisk_sim.py PORT [-lahm|-stumm] [-trace] -- ARGUMENTE FUER HPDISK
-lahm:  HPDISK sieht Kommandobytes erst, wenn der Host sich schon abgemeldet hat (UNL).
-host:  HPDISK /B: der Chip ist Controller und verbindet sich mit einem Plattenemulator auf PORT (hpibdisk.py, backup_platte.py
        oder ein zweites hpdisk_sim.py). -zeit=N laesst die Uhr N-mal schneller laufen, -esc=N drueckt ESC nach N Tastaturabfragen,
        -frei=N meldet N freie Cluster zu 32 KB.
-stumm: wie -lahm, und der Chip vergisst dabei "Byte da" (DI/END). Boesester Fall fuer 1-Byte-Kommandos wie 0D.
Grenze: Das Modell folgt dem Datenblatt-Verhalten nach bestem Wissen; Zeitverhalten bildet es nicht ab."""
import sys,socket,select,time,os
sys.path.insert(0,os.path.join(os.path.dirname(os.path.abspath(__file__)),'pylib'))
from unicorn import *; from unicorn.x86_const import *
TRACE='-trace' in sys.argv
HERE=os.path.dirname(os.path.abspath(__file__))
class Chip:
    def __init__(s,conn,stumm,lahm=False):
        s.lahm=lahm or stumm; s.c=conn; s.stumm=stumm; s.q=[]; s.rest=b''; s.idle=0; s.warn=[]; s.pps=None; s.dirsrc=0; s.lost=0; s.reset(); s.atn=False
    def reset(s):
        s.LA=s.TA=s.LP=s.TP=s.MJ=False; s.isr1=s.isr2=0; s.hold=False; s.dir=0; s.full=False; s.cptr=0; s.seoi=False
        s.adr=[0,0x60]; s.mode=0; s.ppr=0x70; s.ist=False; s.last=False
    def pp(s):
        r=0
        if not s.ppr&0x10 and s.ist==bool(s.ppr&8): r=1<<(s.ppr&7)
        if s.hold or s.q: r=0                       # echter Bus: Host steht im Handshake und kann nicht pollen
        if r!=s.pps: s.pps=r; s.c.sendall(b'P:%02x,'%r)
    def pump(s):
        s.idle+=1
        try: r=select.select([s.c],[],[],0.001 if s.idle>40 else 0)[0]
        except OSError: raise SystemExit
        if r:
            try: x=s.c.recv(65536)
            except ConnectionError: x=b''
            if not x: raise SystemExit
            s.idle=0; s.rest+=x; *ms,s.rest=s.rest.replace(b'\n',b',').replace(b' ',b',').split(b',')
            for m in ms:
                if len(m)<4: continue
                t=chr(m[0]); v=int(m[2:],16)
                if TRACE: print('<',m.decode(),file=sys.stderr)
                if t=='Y':
                    if s.last: s.last=False; s.isr1|=0 if s.stumm else 2    # -stumm: auch das letzte DO fehlt
                else: s.q.append((t,v))
        s.run()
    def run(s):
        while s.q and not s.hold:
            t,v=s.q[0]
            if t in 'DE' and not s.atn and s.LA:
                if s.full: break
                s.dir=v; s.full=True; s.isr1|=1|(0x10 if t=='E' else 0)
            elif t in 'DE' and s.atn: s.cmd(v&0x7f)
            elif t=='J': s.c.sendall(b'K:00,')
            elif t=='X': s.c.sendall(b'Y:00,')
            elif t=='Q': s.pps=None
            elif t=='R':
                if v&1: s.atn=True; s.last=False
                if v&2: s.LA=s.TA=s.LP=s.TP=False
            elif t=='S' and v&1 and s.atn:
                s.atn=False
                if s.TA: s.isr1|=2
            s.q.pop(0)
        s.pp()
    def cmd(s,b):
        g=b&0x60; own=s.adr[0]&0x7f; mi=s.adr[1]&0x7f
        if g==0x60:
            if s.LP or s.TP: s.cptr=b; s.isr1|=0x40; s.hold=True
            return
        s.LP=s.TP=False
        if b==0x14 or (b==4 and s.LA): s.isr1|=8
        elif b==0x3f:
            if s.LA and s.stumm and s.isr1&1: s.isr1&=~0x11; s.lost+=1
            if s.LA: s.isr2|=1
            s.LA=False
        elif g==0x20 and not own&0x20 and b&31==own&31: s.LP=True; s.MJ=False
        elif g==0x20 and not mi&0x20 and b&31==mi&31: s.LP=True; s.MJ=True
        elif g==0x40:
            s.TA=False
            if not own&0x40 and b&31==own&31: s.TP=True; s.MJ=False
            elif not mi&0x40 and b&31==mi&31: s.TP=True; s.MJ=True
    def read(s,r):
        if r==1:
            s.pump(); v=s.isr1; s.isr1=0; return v
        if r==0: s.full=False; v=s.dir; s.run(); return v
        if r==2: v=s.isr2; s.isr2=0; return v
        if r==4: return (0 if s.atn else 0x40)|s.LP<<4|s.TP<<3|s.LA<<2|s.TA<<1|s.MJ
        if r==5: return s.cptr
        if r in(6,7): return s.adr[r-6]
        return 0
    def write(s,r,v):
        s.idle=0
        if TRACE: print('   > reg%d=%02X hold=%d LA%d TA%d atn%d'%(r,v,s.hold,s.LA,s.TA,s.atn),file=sys.stderr)
        if r==0:
            if s.TA and not s.atn:
                if s.seoi: s.c.sendall(b'E:%02x,X:00,'%v); s.last=True
                else: s.c.sendall(b'D:%02x,'%v); s.isr1|=2
            else: s.warn.append('CDOR ohne TACS')
            s.seoi=False
        elif r==4: s.mode=v
        elif r==6: s.adr[v>>7]=v&0x7f
        elif r==5:
            if v==2: s.reset()
            elif v==6: s.seoi=True
            elif v in(1,9): s.ist=v==9
            elif v>>5==3: s.ppr=v&0x1f
            elif v in(0x0f,7):
                if not s.hold: s.warn.append('Freigabe ohne APT')
                s.hold=False
                if v==0x0f:
                    if s.TP: s.TA=True; s.LA=False
                    elif s.LP: s.LA=True; s.TA=False
                elif s.TP: s.TA=False
                s.run()
                if s.lahm and s.LA:                 # PC so langsam, dass der Host schon UNL gesendet hat, bevor er nachsieht
                    t=time.time()+0.05
                    while time.time()<t and s.LA and not(s.full and s.q): s.idle=0; s.pump()
            s.pp()
class HostChip:
    """uPD7210 als System-Controller, streng nach NEC-Unterlagen: Fehlbedienung landet in warn"""
    lost=0
    def __init__(s,conn): s.c=conn; s.rest=b''; s.warn=[]; s.atn=False; s.idle=0; s.reset()
    def reset(s):
        if s.atn: s.c.sendall(b'S:01,')
        s.LA=s.TA=s.cic=s.atn=s.full=s.seoi=s.co=s.ppy=False; s.isr1=s.isr2=s.dir=s.cptr=0; s.own=None; s.busy=None; s.rx=[]
    def on(s):
        s.c.sendall(b'R:01,'); s.atn=True
        if s.rx: s.warn.append('Daten nach ATN verworfen')
        s.rx=[]; s.isr1&=~3; s.cocome()
    def cocome(s): s.co=True; s.isr2|=8
    def pump(s):
        s.idle+=1
        r=select.select([s.c],[],[],0.001 if s.idle>40 and not s.rx else 0)[0]
        if r:
            try: x=s.c.recv(65536)
            except ConnectionError: x=b''
            if not x: raise SystemExit
            s.idle=0; s.rest+=x; *ms,s.rest=s.rest.replace(b'\n',b',').replace(b' ',b',').split(b',')
            for m in ms:
                if len(m)<4: continue
                t=chr(m[0]); v=int(m[2:],16)
                if TRACE: print('<',m.decode(),file=sys.stderr)
                if t in 'DEX': s.rx.append((t,v))
                elif t=='Y':
                    b,s.busy=s.busy,None
                    if b=='c': s.cocome()
                    elif b=='d': s.isr1|=2
                    elif b=='p': s.busy='P'
                elif t=='P' and s.busy=='P': s.busy=None; s.cptr=v; s.cocome()
        s.step()
    def step(s):
        while s.rx and not s.atn and s.LA:
            t,v=s.rx[0]
            if t=='X': s.c.sendall(b'Y:00,')
            elif s.full: break
            else: s.dir=v; s.full=True; s.isr1|=0x11 if t=='E' else 1
            s.rx.pop(0)
    def read(s,r):
        if r==1: s.pump(); v=s.isr1; s.isr1=0; return v
        if r==2: s.pump(); v=s.isr2; s.isr2=0; return v
        if r==0: s.full=False; v=s.dir; s.step(); return v
        if r==4: return s.cic<<7|(not s.atn)<<6|s.LA<<2|s.TA<<1
        if r==5: return s.cptr
        if r==6: return s.adr6
        if r==7: return s.adr7
        return 0
    adr6=adr7=0
    def write(s,r,v):
        s.idle=0; w=s.warn.append
        if TRACE: print('   > reg%d=%02X'%(r,v),file=sys.stderr)
        if r==6:
            if v&0x80: s.adr7=v&0x7f
            else: s.adr6=v; s.own=v&31
        elif r==0 and s.atn:
            if not s.co or s.busy: w('Kommando ohne CO')
            s.co=False; s.isr2&=~8; s.busy='c'; s.c.sendall(b'D:%02x,X:00,'%v); g=v&0x60; a=v&31
            if v==0x3f: s.LA=False
            elif v==0x5f: s.TA=False
            elif g==0x20 and a==s.own: s.LA=True; s.TA=False
            elif g==0x40: s.TA=a==s.own; s.LA=s.LA and not s.TA
        elif r==0:
            if not s.TA or s.busy: w('Daten ohne DO')
            s.busy='d'; s.isr1&=~2; s.c.sendall((b'E' if s.seoi else b'D')+b':%02x,X:00,'%v); s.seoi=False
        elif r==5:
            if v==2: s.reset()
            elif v==0x1e: s.c.sendall(b'R:02,'); s.cic=True; s.LA=s.TA=False; s.busy=None; s.t=time.time()
            elif v==0x16:
                if time.time()-s.t<0.0001: w('IFC zu kurz')
                s.c.sendall(b'S:02,'); s.on()
            elif v==6: s.seoi=True
            elif v==0x13:
                if not s.atn: w('ltn ohne CACS')
                s.LA=True; s.TA=False
            elif v==0x10:
                if not s.atn or s.busy: w('gts ohne CACS')
                s.atn=s.co=False; s.isr2&=~8; s.c.sendall(b'S:01,')
                if s.TA: s.isr1|=2
                s.step()
            elif v==0x11: s.on()
            elif v==0x12:
                if s.LA and s.full: s.step2()
                else: w('tcs ohne wartendes Byte')
            elif v==0x1d:
                if not s.atn or s.busy: w('rpp ohne CACS')
                s.co=False; s.isr2&=~8; s.busy='p'; s.c.sendall(b'X:00,Q:00,')
    def step2(s):                                       # tcs: das letzte Byte ist abgenommen, der Sender bekommt sein Y
        while s.rx and s.rx[0][0]=='X': s.c.sendall(b'Y:00,'); s.rx.pop(0)
        s.on()
def run(com,tail,chip,port=0x2b8,out=sys.stdout,zeit=1,esc=None,frei=2000):
    u=Uc(UC_ARCH_X86,UC_MODE_16); u.mem_map(0,0x110000); SEG=0x1000; B=SEG*16
    u.mem_write(B+0x100,b'\xa5'*(0xa0000-B-0x100))         # DOS loescht den Speicher nicht: Reste des letzten Laufs nachstellen
    u.mem_write(B+0x100,open(com,'rb').read()); u.mem_write(B+2,b'\0\xa0')
    t=b' '+tail.encode('latin1'); u.mem_write(B+0x80,bytes([len(t)])+t+b'\r')
    for r in(UC_X86_REG_CS,UC_X86_REG_DS,UC_X86_REG_ES,UC_X86_REG_SS): u.reg_write(r,SEG)
    files={}; st={'code':None,'n':0,'exc':None}; t0=time.time()
    R=lambda r:u.reg_read(r)
    AX,BX,CX,DX=UC_X86_REG_AX,UC_X86_REG_BX,UC_X86_REG_CX,UC_X86_REG_DX
    def cf(v):
        f=R(UC_X86_REG_EFLAGS); u.reg_write(UC_X86_REG_EFLAGS,f|1 if v else f&~1)
    def zstr(end):
        a=R(UC_X86_REG_DS)*16+R(DX); m=bytes(u.mem_read(a,600)); return m[:m.index(end)].decode('latin1')
    def intr(uc,n,_):
        ah=R(AX)>>8
        if n==0x16:
            st['key']=st.get('key',0)+1
            if esc and st['key']>=esc:
                u.reg_write(AX,0x11b); u.reg_write(UC_X86_REG_EFLAGS,R(UC_X86_REG_EFLAGS)&~0x40); return
            f=R(UC_X86_REG_EFLAGS); u.reg_write(UC_X86_REG_EFLAGS,f|0x40); return
        if n!=0x21: st['exc']='INT %02X'%n; u.emu_stop(); return
        if ah==9: out.write(zstr(b'$').replace('\r\n','\n')); out.flush()
        elif ah==0x36: u.reg_write(AX,64); u.reg_write(BX,frei); u.reg_write(CX,512); u.reg_write(DX,65000)
        elif ah in(0x3d,0x3c,0x5b):
            try:
                f=open(zstr(b'\0'),'w+b' if ah==0x3c else 'x+b' if ah==0x5b else 'rb' if R(AX)&3==0 else 'r+b'); h=5+len(files); files[h]=f; u.reg_write(AX,h); cf(0)
            except OSError as e: u.reg_write(AX,0x50 if isinstance(e,FileExistsError) else 2); cf(1)
        elif ah==0x42:
            f=files[R(BX)]; f.seek(R(CX)<<16|R(DX),R(AX)&255); p=f.tell(); u.reg_write(AX,p&0xffff); u.reg_write(DX,p>>16); cf(0)
        elif ah==0x3f:
            d=files[R(BX)].read(R(CX)); u.mem_write(R(UC_X86_REG_DS)*16+R(DX),d); u.reg_write(AX,len(d)); cf(0)
        elif ah==0x40:
            try: files[R(BX)].write(bytes(u.mem_read(R(UC_X86_REG_DS)*16+R(DX),R(CX)))); u.reg_write(AX,R(CX)); cf(0)
            except OSError: u.reg_write(AX,5); cf(1)
        elif ah in(0x68,0x3e): files[R(BX)].flush(); cf(0)
        elif ah==0x4c: st['code']=R(AX)&255; u.emu_stop()
        else: st['exc']='INT 21 AH=%02X'%ah; u.emu_stop()
    def uhr(uc,acc,adr,size,val,_): u.mem_write(0x46c,(int((time.time()-t0)*18.2*zeit)&0xffff).to_bytes(2,'little'))
    def inp(uc,p,size,_):
        st['n']+=1
        if st['n']&63==0: uhr(*[0]*6)
        try: return chip.read(p-port) if port<=p<port+8 else 0xff
        except SystemExit: st['code']='Verbindung beendet'; u.emu_stop(); return 0
    def outp(uc,p,size,v,_):
        if port<=p<port+8:
            try: chip.write(p-port,v&255)
            except OSError: st['code']='Verbindung beendet'; u.emu_stop()
    if isinstance(chip,HostChip): u.hook_add(UC_HOOK_MEM_READ,uhr,None,0x46c,0x46d)     # wartet auch ohne Portzugriff; bremst
    u.hook_add(UC_HOOK_INTR,intr); u.hook_add(UC_HOOK_INSN,inp,None,1,0,UC_X86_INS_IN); u.hook_add(UC_HOOK_INSN,outp,None,1,0,UC_X86_INS_OUT)
    try: u.emu_start(B+0x100,0)
    except UcError as e: st['exc']='%s bei IP=%04X'%(e,R(UC_X86_REG_IP))
    if st['exc']: out.write('\nABSTURZ: '+st['exc']+'\n')
    # HPDISK konnte sein Protokoll nicht selbst schreiben, wenn MAME zuerst endet
    for f in files.values(): f.flush()
    return st,u,B,files
class NoBus:
    def sendall(s,b): pass
    def fileno(s): raise OSError
if __name__=='__main__':
    i=sys.argv.index('--'); o=sys.argv[1:i]; tail=' '.join(sys.argv[i+1:])
    opt=lambda n,d:next((int(x.split('=')[1]) for x in o if x.startswith('-%s='%n)),d)
    com=os.path.join(HERE,'..','hpdisk','HPDISK.COM')
    if '-host' in o:
        c=socket.create_connection(('127.0.0.1',int(o[0])),10); c.setsockopt(socket.IPPROTO_TCP,socket.TCP_NODELAY,1)
        chip=HostChip(c); st,*_=run(com,tail,chip,zeit=opt('zeit',1),esc=opt('esc',None),frei=opt('frei',2000))
        print('\nENDE',st['code'],'Warnungen:',sorted({(w,chip.warn.count(w)) for w in chip.warn})); sys.exit()
    srv=socket.socket(); srv.bind(('127.0.0.1',int(o[0]))); srv.listen(1); srv.settimeout(60)
    c,_=srv.accept(); c.setsockopt(socket.IPPROTO_TCP,socket.TCP_NODELAY,1)
    chip=Chip(c,'-stumm' in o,'-lahm' in o); st,*_=run(com,tail,chip)
    print('\nENDE',st['code'],'verlorene DI:',chip.lost,'Warnungen:',sorted({(w,chip.warn.count(w)) for w in chip.warn}))

"""Baut den Compiler: Phasen mit hcc.exe, Bibliothek mit dem neuen Compiler im Simulator.
   Ergebnis: Verzeichnis disk/ mit dem Aufbau fuer die Festplatte (BIN/CC.PRG, CC/...)"""
import os,sys,shutil,subprocess
R=os.path.dirname(os.path.dirname(os.path.abspath(__file__))); HCC=os.environ.get('HCC','C:/Claude/HP64100A/CC/hcc.exe')
D=os.path.join(R,'disk'); SRC=os.path.join(R,'src'); SIM=os.path.join(R,'tools','sim.exe')
PH={'CC':['cc'],'CC1':['cc1'],'CC2':['cc2','types'],'CC3':['cc3','types'],'CC4':['cc4'],'CC5':['cc5'],'CCA':['cca']}
LIB=['plot.c','stdio.c','stdlib.c','math.c','float.c','string.c','ctype.c','dos64.c','rt.s']     # Rufende vor Gerufenen
def text(src,dst): open(dst,'wb').write(open(src,'rb').read().replace(b'\r\n',b'\n').replace(b'\n',b'\r\n'))
def sim(cwd,*a,limit='4000'):
    p=subprocess.run([SIM,'-root',D,'-cd',cwd,'-limit',limit,*a],stdout=subprocess.PIPE,stderr=subprocess.STDOUT); return p.stdout.decode('latin-1')
def records(b):
    """Objektdatei in Datensaetze zerlegen (Reihenfolge wird umgedreht: Rufende zuerst)"""
    w=[b[i]<<8|b[i+1] for i in range(0,len(b)-1,2)]; p=0; r=[]
    def name(p):
        while True:
            x=w[p]; p+=1
            if not x>>8 or not x&255: return p
    while p<len(w):
        q=p; k=w[p]; p+=1
        if k==1: pass
        elif k==5: p=name(p)
        elif k==4: p=name(p)+2
        elif k==3:
            p=name(p)+2; n=w[p]; p+=1
            for _ in range(n): p=name(p+3)
            p+=w[p]+1
        elif k==2:
            p=name(p)+7; n=w[p]; p+=1
            for _ in range(n): p=name(p+1)
            p+=w[p]*2+1; p+=w[p]*2+1
        else: raise SystemExit('bad object record %d'%k)
        r.append((k,b[q*2:p*2]))
    return r
def lib():
    out=b''; W=os.path.join(D,'WORK'); os.makedirs(W,exist_ok=True)
    for f in LIB:
        n=f.upper(); o=n.split('.')[0]+'.O'; text(os.path.join(R,'lib',f),os.path.join(W,n)); t=sim('WORK','CC',n,'/C')
        if t.strip()!=n or not os.path.exists(os.path.join(W,o)): print(f+':',t); raise SystemExit(1)
        r=records(open(os.path.join(W,o),'rb').read()); u=[b for k,b in r if k in(1,5)]; out+=b''.join(u)+b''.join(b for k,b in reversed(r) if k not in(1,5))
    open(os.path.join(D,'CC','LIB','C.LIB'),'wb').write(out); shutil.rmtree(W); print('C.LIB:',len(out),'bytes')
def phases():
    for p,f in PH.items():
        t=os.path.join(D,'BIN' if p=='CC' else 'CC',p+'.PRG'); x=subprocess.run([HCC]+[os.path.join(SRC,n+'.c') for n in f+['cio']]+['-o',t,'-q'],stdout=subprocess.PIPE,stderr=subprocess.STDOUT)
        if x.returncode: raise SystemExit(x.stdout.decode('latin-1'))
def files():
    text(os.path.join(SRC,'cc.msg'),os.path.join(D,'CC','CC.MSG'))
    for f in os.listdir(os.path.join(R,'include')): text(os.path.join(R,'include',f),os.path.join(D,'CC','INCLUDE',f.upper()))
if __name__=='__main__':
    for d in('BIN','CC/INCLUDE','CC/LIB'): os.makedirs(os.path.join(D,d),exist_ok=True)
    files(); phases(); lib()

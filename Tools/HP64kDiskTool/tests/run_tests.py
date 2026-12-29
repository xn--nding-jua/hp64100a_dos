"""Prüft hpi.exe gegen die unabhängige Referenz mkimg.py. Arbeitet nur mit Kopien im Temp-Ordner.
Aufruf: python run_tests.py [Startwert] [Test ...]"""
import sys,os,random,shutil,subprocess,tempfile,struct,time
from concurrent.futures import ThreadPoolExecutor
HERE=os.path.dirname(os.path.abspath(__file__)); H=os.path.join(HERE,'..','hpi.exe'); OS64=r'C:\Claude\HP64100A\OS'; HP=r'C:\Claude\HP64100A'
sys.path[:0]=[OS64+r'\tools',HP+r'\Analyse']; sys.dont_write_bytecode=True
import mkimg
A=[x for x in sys.argv[1:] if x.isdigit()]; ONLY=[x for x in sys.argv[1:] if not x.isdigit()]; SEED=int(A[0]) if A else 1
T=tempfile.mkdtemp(prefix='hpitest-')
def hpi(*a,ok=True):
    r=subprocess.run([H,*map(str,a)],capture_output=True,text=True,encoding='cp850',errors='replace')
    if ok is not None: assert (r.returncode==0)==ok,(a,r.returncode,r.stdout[-500:],r.stderr[-500:])
    return r.stdout+r.stderr
def tree(img):
    v=mkimg.Volume(img); e=v.check(); assert not e,e; out={}
    def walk(d,p):
        for o,x in v.entries(d):
            if x[0]==0: break
            if x[0] in(0xE5,0x2E) or x[11]&8: continue
            n=x[:8].decode().rstrip()+('.'+x[8:11].decode().rstrip()).rstrip('.'); c,s=struct.unpack_from('<HL',x,26)
            if x[11]&16: out[p+n]=None; walk(c,p+n+'\\')
            else: out[p+n]=b''.join(v.rd(v.coff(k),v.csz) for k in (v.chain(c) if c else []))[:s]
    walk(0,''); v.f.close(); return out
def stress(kind,n,fmt=None):
    """Zufällige Änderungen, Soll-Modell als dict, Vergleich mit mkimg"""
    r=random.Random(f'{SEED}{kind}{fmt}'); w=os.path.join(T,f'stress-{kind}-{fmt}'); os.mkdir(w); img=os.path.join(w,'t.'+(fmt or 'img')); hpi('new',kind,img); m={}; big={'fd':20000,'fd8':60000,'hd':300000}[kind]; fails=0
    def raw():
        if fmt=='imd': hpi('convert',img,img+'.img'); x=tree(img+'.img'); os.remove(img+'.img'); return x
        if fmt=='d88': mkimg.und88(img,img+'.img'); x=tree(img+'.img'); os.remove(img+'.img'); return x
        return tree(img)
    for i in range(n):
        dirs=['']+[k for k,v in m.items() if v is None]; files=[k for k,v in m.items() if v is not None]; op=r.choice('pppppmmdkk'); d=r.choice(dirs)
        j=lambda d,x:(d+'\\' if d else '')+x
        if op=='p':
            x=f'F{r.randrange(40)}.{r.choice(["TXT","COM","C"])}'; b=r.randbytes(r.choice([0,1,511,512,513,2048,r.randrange(big)])); open(os.path.join(w,x),'wb').write(b); q=hpi('-nobak','put',img,os.path.join(w,x),'-d',d,ok=None); p=j(d,x)
            if 'Fehler' in q: assert 'Platz' in q or 'voll' in q,q; fails+=1
            else: m[p]=b
        elif op=='k':
            p=j(d,f'D{r.randrange(12)}'); q=hpi('-nobak','md',img,p,ok=None)
            if 'Fehler' in q: assert p in m or len(p)>60 or 'Platz' in q or 'voll' in q,q; fails+=1
            else: assert p not in m; m[p]=None
        elif m:
            s=r.choice(list(m))
            if op=='d' and (r.random()<.6 or m[s] is not None): hpi('-nobak','del',img,s); [m.pop(k) for k in list(m) if k==s or k.startswith(s+'\\')]
            elif op=='m':
                x=s.split('\\')[-1] if r.random()<.6 else 'M%d'%r.randrange(30); t=j(d,x); q=hpi('-nobak','mv',img,s,t,ok=None)
                if t in m and m[t] is None and 'Fehler' not in q: t=t+'\\'+s.split('\\')[-1]     # in vorhandenen Ordner hinein
                if 'Fehler' in q: assert 'gibt es schon' in q or 'sich selbst' in q or 'zu lang' in q or 'voll' in q or 'Platz' in q,q; fails+=1
                elif t!=s:
                    assert t not in m
                    for k in [k for k in m if k==s or k.startswith(s+'\\')]: m[t+k[len(s):]]=m.pop(k)
        if i%10==9 or i==n-1: g=raw(); assert g==m,(i,op,set(g)^set(m),[k for k in g if k in m and g[k]!=m[k]])
    assert 'in Ordnung' in hpi('check',img); return f'{n} Schritte, {fails} erwartete Ablehnungen, am Ende {len(m)} Einträge'
def roundtrip():
    s=OS64+r'\images\dos64-floppy'; o=open(s+'.img','rb').read()
    for a in('.imd','.d88','.img'):
        for b in('imd','d88','img'):
            t=os.path.join(T,'r'+a[1:]+b); hpi('convert',s+a,t+'.'+b); hpi('convert',t+'.'+b,t+'x.img'); assert open(t+'x.img','rb').read()==o,(a,b)
    mkimg.und88(os.path.join(T,'rimgd88.d88'),os.path.join(T,'u.img')); assert open(os.path.join(T,'u.img'),'rb').read()==o; return '9 Wandlungen gleich'
def safety():
    img=os.path.join(T,'s.hpi'); src=OS64+r'\images\dos64-8zoll.hpi'; shutil.copy(src,img); o=open(img,'rb').read(); f=os.path.join(T,'Langer Dateiname öäü.text'); open(f,'w').write('x')
    big=os.path.join(T,'BIG.BIN'); open(big,'wb').write(b'x'*1107968); assert 'Platz' in hpi('put',img,f,big,ok=False); assert open(img,'rb').read()==o and not os.path.exists(img+'.bak'),'Abbruch hat geschrieben'
    assert 'LANGERDA.TEX' in hpi('put',img,f); assert open(img+'.bak','rb').read()==o; assert open(img,'rb').read()[256:72*512]==o[256:72*512],'Systembereich'
    hpi('md',img,'A'); hpi('md',img,r'A\B'); hpi('mv',img,'A',r'A\B',ok=False); hpi('put',img,f,'-d','NIX',ok=False); hpi('md',img,'A B',ok=False); assert open(img+'.bak','rb').read()==o
    b=bytearray(open(img,'rb').read()); b[72*512+3+3]^=0x55; d=os.path.join(T,'kaputt.hpi')     # Kette von README.TXT stören
    for k in range(72*512+3,72*512+9): b[k]=0x33
    open(d,'wb').write(b); hpi('check',d,ok=False); assert 'beschädigt' in hpi('md',d,'X',ok=False); assert open(d,'rb').read()==b
    for n,x in(('leer',b''),('null',bytes(286720)),('rnd',random.Random(1).randbytes(300000)),('imd',b'IMD 1.18: x\x1a\x05\x00\x00\x10\x01'),('td',b'TD\0'+bytes(600))):
        p=os.path.join(T,n+'.img'); open(p,'wb').write(x); assert 'Fehler' in hpi('ls',p,ok=False)
    return 'Rücknahme, Sicherung, Ablehnung beschädigter Images'
def original():
    import td0_to_img,zipfile,glob
    L=glob.glob(HP+r'\Operation System R2.11\*.TD0')+glob.glob(HP+r'\Programme\*.TD0'); z=os.path.join(T,'zip'); n=c=0
    for a in glob.glob(HP+r'\Programme\*.zip'):
        with zipfile.ZipFile(a) as q:
            for x in q.namelist():
                if x.lower().endswith('.td0'): p=os.path.join(z,str(len(L))+'.td0'); os.makedirs(z,exist_ok=True); open(p,'wb').write(q.read(x)); L.append(p)
    def one(p):
        S=td0_to_img.dec(p)[0]; ref=b''.join((S.get((k//32,k//16&1,k&15)) or bytes(256)) for k in range(1120)); t=os.path.join(T,'o%d.img'%L.index(p)); q=hpi('convert',p,t); g=open(t,'rb').read(); bad=sum(g[i:i+256]!=ref[i:i+256] for i in range(0,len(ref),256))
        l=hpi('ls',p); assert 'in Ordnung' in hpi('check',p); o=t+'d'; k=l.count('\n')-2; hpi('get',p,'*','-o',o); assert len(os.listdir(o))==k,(p,k,len(os.listdir(o)))
        W=lambda a:ref[a]<<8|ref[a+1]; e=sum(1 for a in range(68*2048,70*2048,32) if ref[a] and 0<W(a+16)<0x8000); assert e==k,(p,e,k); return bad,k
    with ThreadPoolExecutor(6) as x: R=list(x.map(one,L))
    assert len(L)==44; return f'{len(L)} Disketten, {sum(k for _,k in R)} Dateien, abweichende Sektoren zur Referenz: {sum(b for b,_ in R)}'
J={'fd':lambda:stress('fd',250),'fd-imd':lambda:stress('fd',120,'imd'),'fd-d88':lambda:stress('fd',120,'d88'),'fd8':lambda:stress('fd8',250),'hd':lambda:stress('hd',100),'umwandeln':roundtrip,'sicherheit':safety,'hp-original':original}
import traceback
def run(n):
    t=time.time()
    try: return n,True,J[n](),time.time()-t
    except Exception as e: return n,False,traceback.format_exc()[-1500:],time.time()-t
with ThreadPoolExecutor(8) as x: R=list(x.map(run,ONLY or J))
for n,ok,s,t in R: print('ok    ' if ok else 'FEHLER',f'{n:12}{t:5.0f}s ',s)
if all(r[1] for r in R): shutil.rmtree(T,ignore_errors=True)
else: print('Dateien:',T); sys.exit(1)

"""Alle Tests im Simulator, gleichzeitig (unter einer Minute):  alle.py      Vorher tools/build.py ausfuehren."""
import os,sys,shutil,random
from concurrent.futures import ThreadPoolExecutor
H=os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0,os.path.join(H,'..','tools')); sys.dont_write_bytecode=True; import build,zufall
build.D=os.environ.get('DISK',build.D); nr=0
def neu(files):
    global nr; nr+=1; w='TEST%d'%nr; d=os.path.join(build.D,w); shutil.rmtree(d,ignore_errors=True); os.makedirs(d)
    for n,t in files.items(): open(os.path.join(d,n),'wb').write(t.replace('\r\n','\n').replace('\n','\r\n').encode('latin-1'))
    return w,d
def lies(n): return open(os.path.join(H,n),newline='',encoding='latin-1').read()
def prog(name,files,args,soll):         # uebersetzen, starten, Ausgabe vergleichen
    w,d=neu(files); m=build.sim(w,'CC',*args); o=build.sim(w,args[0].split('.')[0]).replace('\r',''); shutil.rmtree(d); ok=o.strip()==soll.strip() if '\n' in soll else soll in o
    return name,ok,'' if ok else m[-300:]+o[-600:]
def fehler(name,text,soll):
    w,d=neu({'F.C':text}); m=build.sim(w,'CC','F.C'); ok=soll in m and not os.path.exists(d+'/F.PRG') and sorted(os.listdir(d))==['F.C']; shutil.rmtree(d); return name,ok,'' if ok else m[-300:]
Q=lambda n:lies(n).replace('\r\n','\n')
J=[(prog,'sprache',{'SPRACHE.C':Q('sprache.c')},['SPRACHE'],'93 tests, 0 errors'),(prog,'biblio',{'BIBLIO.C':Q('biblio.c')},['BIBLIO'],'70 tests, 0 errors'),
 (prog,'komma',{'KOMMA.C':Q('komma.c')},['KOMMA'],Q('komma.txt')),(prog,'makro',{'MAKRO.C':Q('makro.c')},['MAKRO'],Q('makro.txt')),
 (prog,'mehrere Dateien',{'NEU1.C':Q('neu1.c'),'NEU2.C':Q('neu2.c'),'NEU3.S':Q('neu3.s'),'NEU.H':Q('neu.h')},['NEU1','NEU2','NEU3.S','/M'],'120 tests, 0 errors'),
 (prog,'eigene Namen',{'U.C':'int printf(const char *f, ...); int strlen(int x) { return x * 2; } int malloc = 5; char *strdup(const char *s);\nint main(void) { printf("%d %d %s", strlen(4), malloc, strdup("own")); return 0; }\n'},['U'],'8 5 own'),
 (prog,'Rekursion /R',{'R1.C':'#include <stdio.h>\nint down(int n, int *p); int up(int n) { int a[3]; a[0] = n; a[1] = n * 2; if (n) down(n - 1, a); return a[0] + a[1]; }\nint main(void) { printf("%d", up(5)); return 0; }\n','R2.C':'int up(int n); int down(int n, int *p) { p[0] += up(n); return 0; }\n'},['R1','R2','/R'],'45'),
 (prog,'Stapelueberlauf',{'V.C':'int f(int n) { int a[50]; a[0] = n; return f(n + 1) + a[0]; }\nint main(void) { return f(1); }\n'},['V'],'Stack overflow')]
for n,t,s in [('Name','int main(void) { a = 1; }','F.C(1): error: \'a\' is not declared'),('Semikolon','int main(void) {\n int a\n return a; }',"F.C(2): error: ';' expected"),('Include','#include <nix.h>\n','cannot open include file nix.h'),('Argumente','int f(int a); int main(void) { return f(1, 2); }','wrong number of arguments'),
 ('Marke','int main(void) { goto x; }',"label 'x' is missing"),('endif','#if 1\nint x;\n','missing #endif'),('Kommentar','int x; /* \n','unterminated comment'),('Konstante','int y; int x = y;','constant expression'),('Division','int main(void) { return 1/0; }','division by zero'),('fehlt','int f(int a); int main(void) { return f(1); }','undefined: f, used in main'),
 ('zu gross','int a[15000]; int main(void) { return a[1]; }','too large'),('doppelt','int f(void) { return 1; } int f(void) { return 2; }',"defined twice"),('case','int main(void) { switch (1) { case 1: case 1: ; } }',"wrong 'case'")]: J.append((fehler,'Fehler: '+n,t+'\n',s))
r=random.Random(); 
for i in range(24): s=r.randrange(10**6); a='int' if i<18 else 'float'; J.append((prog,'zufall.py %d %s'%(s,a),{'Z.C':(zufall.ints(random.Random(s),100) if a=='int' else zufall.floats(random.Random(s),300))},['Z'],' 0 errors'))
with ThreadPoolExecutor(6) as ex: R=list(ex.map(lambda j:j[0](*j[1:]),J))
for n,ok,t in R:
    if not ok: print('FEHLER',n,'\n',t)
print('%d von %d bestanden'%(sum(ok for _,ok,_ in R),len(R))); sys.exit(not all(ok for _,ok,_ in R))

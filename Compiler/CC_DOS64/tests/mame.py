"""Test auf DOS/64 in MAME mit einer Kopie des Abbilds:  mame.py SEKUNDEN DATEI... -- BEFEHL [-- BEFEHL ...]
   Die Befehle laufen als Batchdatei, die Ausgabe jedes Befehls geht in eine Datei und wird danach gezeigt."""
import os,sys,shutil,subprocess,tempfile
sys.dont_write_bytecode=True; H=os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0,os.path.join(H,'..','tools')); import install; from install import mkimg
OS=os.environ.get('DOS64','C:/Claude/HP64100A/OS')
def run(sek,files,cmds,log=None):
    d=tempfile.mkdtemp(); img=os.path.join(d,'t.hpi'); shutil.copy(os.path.join(OS,'images','dos64-hd.hpi'),img); e=install.install(img); assert not e,e
    v=mkimg.Volume(img); v.mkdir('/T')
    for f in files: b=open(f,'rb').read(); v.add('/T/'+os.path.basename(f).upper(),b if f.lower().endswith('.prg') else b.replace(b'\r\n',b'\n').replace(b'\n',b'\r\n'))
    v.add('/T/ZZ.BAT',''.join('%s > O%d.TXT\r\n'%(c,i) for i,c in enumerate(cmds)).encode()+b'VER > ENDE.TXT\r\n'); v.sync(); v.f.close()
    a=['-hd',img]+(['-log',log] if log else []); r=subprocess.run([sys.executable,os.path.join(OS,'tools','run.py')]+a+['18:cd \\T\\nzz\\n;%d:!dump;%d:!exit'%(18+sek,18+sek)],capture_output=True,text=True,errors='replace').stdout
    v=mkimg.Volume(img); out=[]
    for i in range(len(cmds)):
        try: out.append(v.read('/T/O%d.TXT'%i).decode('latin1').replace('\r',''))
        except Exception as x: out.append('KEINE AUSGABE')
    try: v.read('/T/ENDE.TXT'); ok=True
    except Exception: ok=False
    e=v.check(); v.f.close(); return out,ok,e,r,img
if __name__=='__main__':
    a=sys.argv[2:]; g=[[]]
    for x in a:
        if x=='--': g.append([])
        else: g[-1].append(x)
    out,ok,e,r,img=run(int(sys.argv[1]),g[0],[' '.join(x) for x in g[1:]])
    for c,o in zip(g[1:],out): print('==',' '.join(c)); print(o)
    print('fertig' if ok else 'NICHT FERTIG GEWORDEN\n'+r[-2500:]); print('Dateisystem:',e or 'in Ordnung')

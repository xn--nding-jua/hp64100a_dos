#!/usr/bin/env python3
"""Uebersetzt C-Quellen, fuehrt jede in einem eigenen MAME aus (parallel) und zeigt ihre Ausgabe.
lauf.py [-t Sekunden je Programm] datei.c ..."""
import sys,os,subprocess,shutil
from concurrent.futures import ThreadPoolExecutor
H=os.path.dirname(os.path.abspath(__file__)); CC=os.path.dirname(H); OS=os.path.join(os.path.dirname(CC),'OS'); sys.dont_write_bytecode=True
sys.path.insert(0,os.path.join(OS,'tools')); import mkimg
def lauf(ordner,quelle,sek=10,args='',taste=''):
    """liefert (Ausgabe des Programms, Meldungen des Compilers)"""
    os.makedirs(ordner,exist_ok=True); img=os.path.join(ordner,'cc.hpi'); shutil.copy(os.path.join(OS,'images','dos64-hd.hpi'),img)
    p=subprocess.run([os.path.join(CC,'hcc.exe'),quelle,'-o',os.path.join(ordner,'T.PRG'),'-disk',img,'-q'],capture_output=True,text=True); m=p.stdout+p.stderr
    if p.returncode: return None,m
    r=subprocess.run([sys.executable,os.path.join(OS,'tools','run.py'),'-hd',img,'18:t %s> t.txt\\n;%s%d:!dump;%d:!exit'%(args and args+' ',taste,18+sek,18+sek)],capture_output=True,text=True,errors='replace').stdout
    v=mkimg.Volume(img)
    try: o=v.read('T.TXT').decode('latin1').replace('\r','')
    except TypeError: o=''
    e=v.check(); v.f.close()
    if e: m+='DATEISYSTEM: %s\n'%e
    if not o: m+='KEINE AUSGABE\n'+r[-2200:]
    return o,m
if __name__=='__main__':
    a=sys.argv[1:]; t=10
    if a[0]=='-t': t=int(a[1]); a=a[2:]
    w=os.path.join(os.environ.get('TEMP','.'),'hcc-lauf')
    with ThreadPoolExecutor(6) as ex:
        for q,(o,m) in zip(a,ex.map(lambda x:lauf(os.path.join(w,str(x[0])),x[1],t),enumerate(a))): print('=====',os.path.basename(q)); print(m,o or '',sep='')

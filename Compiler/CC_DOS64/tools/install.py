"""Kopiert den Compiler in ein Plattenabbild (HP 7945, .hpi):  install.py ABBILD
   Benutzt das Abbild-Werkzeug von DOS/64 (HP64100A/OS/tools/mkimg.py)."""
import os,sys
sys.dont_write_bytecode=True; R=os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0,os.path.join(os.environ.get('DOS64','C:/Claude/HP64100A/OS'),'tools')); import mkimg
def install(img,disk=os.path.join(R,'disk')):
    v=mkimg.Volume(img)
    for d in('BIN','CC','CC/INCLUDE','CC/LIB'):
        v.mkdir('/'+d)
        for f in sorted(os.listdir(os.path.join(disk,d))):
            p=os.path.join(disk,d,f)
            if os.path.isfile(p): v.add('/'+d+'/'+f,open(p,'rb').read())
    v.sync(); e=v.check(); v.f.close(); return e
if __name__=='__main__':
    if len(sys.argv)!=2: sys.exit(__doc__)
    e=install(sys.argv[1]); print('\n'.join(e) or 'Compiler installiert, Dateisystem in Ordnung'); sys.exit(bool(e))

#!/usr/bin/env python3
"""Fuehrt Gespraeche mit HEDWIG in MAME (parallel, je eigene Abbildkopie) und druckt sie.
  python test/gespraech.py [datei.txt ...]     je Zeile eine Eingabe, "!neu" startet HEDWIG noch einmal"""
import os, re, shutil, subprocess, sys, tempfile
from concurrent.futures import ThreadPoolExecutor
sys.dont_write_bytecode = True; H = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, os.path.dirname(H)); import baue
sys.path.insert(0, os.path.join(baue.HP, 'OS', 'tools')); import mkimg
def lauf(f):
    t = tempfile.mkdtemp(prefix='hedwig-'); img = os.path.join(t, 'x.hpi'); shutil.copy(os.path.join(baue.H, 'HEDWIG.HPI'), img)
    ein = [z.strip() for z in open(f, encoding='ascii') if z.strip()]; s = ['18:hedwig\\n', '24:!dump']; z = 25.
    for e in ein:
        x = 'hedwig' if e == '!neu' else e; s.append('%.1f:%s\\n' % (z, x)); z += 4 + len(x) * .12; s.append('%.1f:!dump' % z); z += .3
    s.append('%.1f:!exit' % z)
    o = subprocess.run([sys.executable, os.path.join(baue.HP, 'OS', 'tools', 'run.py'), '-hd', img, ';'.join(s)], capture_output=True, text=True, errors='replace').stdout
    r = []
    for d in o.split('--- t=')[1:]:
        l = [x[3:] for x in d.split('\n')[1:] if re.match(r'[ 1-9]\d\|', x) and not x.startswith(' 0')]
        k = [i for i, x in enumerate(l) if x.startswith('> ') and len(x) > 2 or x.startswith('C:\\')]; r += l[k[-1]:] if k else l
    v = mkimg.Volume(img); fe = v.check()
    try: mem = v.read('BIN/HEDWIG.MEM').decode('latin1').replace('\r', '')
    except Exception: mem = '(keins)'
    v.f.close(); shutil.rmtree(t, ignore_errors=True)
    return '\n'.join(x for x in r if x not in ('>', '')) + '\n--- Gedaechtnis:\n' + mem + ('' if not fe else '\nDATEISYSTEM: %s' % fe) + ('' if r else o[-1500:])
if __name__ == '__main__':
    fs = sys.argv[1:] or sorted(os.path.join(H, x) for x in os.listdir(H) if x.endswith('.txt'))
    with ThreadPoolExecutor(4) as ex:
        for f, o in zip(fs, ex.map(lauf, fs)): print('=====', os.path.basename(f)); print(o)

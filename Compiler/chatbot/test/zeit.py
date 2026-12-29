"""misst, wie lange HEDWIG (in emulierten Sekunden) nach Enter bis zur Eingabezeile braucht"""
import os, re, shutil, subprocess, sys, tempfile
sys.dont_write_bytecode = True; H = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); sys.path.insert(0, H); import baue
t = tempfile.mkdtemp(prefix='hedwig-'); img = os.path.join(t, 'x.hpi'); shutil.copy(os.path.join(H, 'HEDWIG.HPI'), img); s = ['18:hedwig\\n']; z = 26
for e in ('hallo', 'ich habe gestern eine alte Uhr gekauft', 'gestern verschwand mein Nachbarskaninchen'):
    s.append('%d:%s' % (z, e)); z += 8; s.append('%d:\\n' % z); s += ['%.2f:!dump' % (z + i * .25) for i in range(1, 25)]; z += 8
s.append('%d:!exit' % z)
o = subprocess.run([sys.executable, os.path.join(baue.HP, 'OS', 'tools', 'run.py'), '-hd', img, ';'.join(s)], capture_output=True, text=True, errors='replace').stdout
for d in o.split('--- t=')[1:]:
    l = [x[3:] for x in d.strip().split('\n') if re.match(r'[ \d]\d\|', x)]; print(d.split(' ')[0], '|', l[-1])
shutil.rmtree(t, ignore_errors=True)

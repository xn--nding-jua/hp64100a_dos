#!/usr/bin/env python3
"""Startet MAME mit DOS/64.  run.py [-w] [-hd IMAGE] [-fd8 IMG] [-a IMG] [-b IMG] [-boot fd] [-mess ADR] [-com HOST:PORT] [-bus HOST:PORT] "skript"
 -w = Fenster in Originalgeschwindigkeit (interaktiv), sonst Skriptlauf ohne Bild (Syntax siehe Test/run.lua)"""
import sys,os,subprocess,socket,time
R=os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))); T=os.path.join(R,'Test')
a=sys.argv[1:]; o={}; scr=None; win=False
while a:
    x=a.pop(0)
    if x=='-w': win=True
    elif x[0]=='-': o[x[1:]]=a.pop(0)
    else: scr=x
s=socket.socket(); s.bind(('127.0.0.1',0)); port=s.getsockname()[1]; s.close()
dv=[]; q=lambda p:os.path.abspath(p).replace(':','|')
if 'hd' in o: dv.append('0:7945:'+q(o['hd']))
if 'hd2' in o: dv.append('2:7945:'+q(o['hd2']))
if 'fd8' in o: dv.append('1:9895:'+':'.join(q(x) for x in o['fd8'].split(',')))
if 'mess' in o: dv.append(o['mess']+':mess:x')
em=subprocess.Popen([sys.executable,os.path.join(R,'OS','tools','hpibdisk.py'),str(port)]+dv+(['-vv' if 'vv' in o else '-v'] if 'log' in o else [])+['-1'],stdout=open(o['log'],'w') if 'log' in o else subprocess.DEVNULL)
time.sleep(.5)
import tempfile,shutil
cfg=tempfile.mkdtemp(); shutil.copy(os.path.join(T,'cfg_floppy' if o.get('boot')=='fd' else 'cfg_bus','hp64k.cfg'),cfg)
c=[os.path.join(T,'mame','mame.exe'),'hp64k','-rompath','roms','-cfg_directory',cfg,'-snapshot_directory',os.path.abspath(o.get('snap',os.path.join(T,'snap'))),'-skip_gameinfo','-nonvram_save']
bus=o.get('bus') or (dv and 'localhost:%d'%port)      # -bus HOST:PORT = fremder Emulator statt hpibdisk.py
if bus: c+=['-ieee_rem','remote488']
if 'com' in o: c+=['-rs232','null_modem','-bitb1','socket.'+o['com']]
if bus: c+=['-bitb2' if 'com' in o else '-bitb','socket.'+bus]
for k,f in(('a','-flop1'),('b','-flop2')):
    if k in o: c+=[f,os.path.abspath(o[k])]
if win: c+=['-window','-natural']+(['-autoboot_script','run.lua','-autoboot_delay','0'] if scr else [])
else: c+=['-video','none','-sound','none','-throttle','-speed',o.get('speed','4'),'-autoboot_script','run.lua','-autoboot_delay','0']
e=dict(os.environ); 
if scr: e['HP_SCRIPT']=scr
try: p=subprocess.run(c,cwd=T,env=e,capture_output=not win,text=True,timeout=None if win else 280); 
except subprocess.TimeoutExpired as x: print('ZEITUEBERSCHREITUNG',(x.stdout or b'')[-3000:])
else:
    if not win: print(p.stdout); print('\n'.join(l for l in p.stderr.split('\n') if l and 'Average speed' not in l)[-1500:])
finally: em.terminate()

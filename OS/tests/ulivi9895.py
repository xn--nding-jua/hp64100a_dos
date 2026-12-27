"""Startet F. Ulivis Amigo-Emulator ohne Oberflaeche: ulivi9895.py PORT IMAGE1 IMAGE2   (HP 9895A an Adresse 1)"""
import sys,os,types
sys.path.insert(0,os.path.join(os.path.dirname(os.path.abspath(__file__)),'ulivi')); sys.dont_write_bytecode=True
class Leer:
    def __init__(s,*a,**k): pass
    def emit(s,*a): pass
    def connect(s,*a): pass
Q=types.ModuleType('PyQt6'); C=types.ModuleType('PyQt6.QtCore')
C.QObject=C.QThread=C.pyqtSignal=Leer; C.pyqtSlot=lambda *a,**k:(lambda f:f); Q.QtCore=C
sys.modules['PyQt6']=Q; sys.modules['PyQt6.QtCore']=C
import rem488 as r, hp_disk_protocol as p
r.RemotizerIO.MSGS['Q']=lambda s,d: s.send_msg('P',s.pp_state or 0)       # MAME 0.277 fragt den Parallel Poll aktiv ab
io=r.RemotizerIO(int(sys.argv[1]),True); io.set_address(1); io.set_pp_response(0x40)
s=p.AmigoDriveState(io,[x for x in p.DRIVE_MODELS if x.name=='9895'][0])
for i in (0,1): s.units[i].load_image(sys.argv[2+i])
while True:
    e=io.get_event(60)
    if e is None or isinstance(e,r.RemotizerConnection) and e.status==1: break
    s.process_ev(e)
os._exit(0)

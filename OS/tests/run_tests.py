#!/usr/bin/env python3
"""Testsuite fuer DOS/64 in MAME.
  python tests/run_tests.py              alle Tests (parallel)
  python tests/run_tests.py xmodem edit  nur Tests, deren Name einen der Begriffe enthaelt
  Optionen: -l auflisten   -j N parallele Laeufe (Standard 6)   -b vorher bauen (tools/mk.sh)
Jeder Test arbeitet auf eigenen Kopien in build/testlauf/NAME. Bei Erfolg wird der Ordner geloescht,
bei Fehler bleibt er samt Ausgabe (ausgabe.txt) liegen. Rueckgabewert 0 = alles bestanden."""
import sys,os,shutil,subprocess,socket,threading,time,hashlib,random,re
from concurrent.futures import ThreadPoolExecutor
OS=os.path.dirname(os.path.dirname(os.path.abspath(__file__))); D=os.path.join(OS,'tests','data'); W=os.path.join(OS,'build','testlauf')
sys.path.insert(0,os.path.join(OS,'tools')); sys.dont_write_bytecode=True
import mkimg
TESTS={}
def test(f): TESTS[f.__name__]=f; return f
class Fehler(Exception): pass
def data(n): return open(os.path.join(D,n),'rb').read()
def freeport():
    with socket.socket() as s: s.bind(('127.0.0.1',0)); return s.getsockname()[1]
class Lauf:
    def __init__(s,name): s.dir=os.path.join(W,name); shutil.rmtree(s.dir,ignore_errors=True); os.makedirs(s.dir); s.log=''; s.kids=[]
    def p(s,n): return os.path.join(s.dir,n)
    def hd(s,n='hd.img',test=True): shutil.copy(os.path.join(OS,'build/hd.img' if test else 'images/dos64-hd.hpi'),s.p(n)); return s.p(n)
    def img(s,kind,n,*files):                       # neues Abbild: files = (Name im Abbild, Inhalt)
        v=mkimg.new(kind,s.p(n)); s.close(v); s.put(n,*files); return s.p(n)
    def close(s,v): v.f.close()
    def put(s,n,*files):
        v=mkimg.Volume(s.p(n))
        for z,b in files:
            if '/' in z: v.mkdir('/'+z.split('/')[0])
            v.add(z,b)
        s.close(v)
    def read(s,n,f):
        v=mkimg.Volume(s.p(n))
        try: return v.read(f)
        except TypeError: raise Fehler('%s fehlt in %s'%(f,n))
        finally: s.close(v)
    def d88(s,raw,out): mkimg.d88(raw,s.p(out)); return s.p(out)
    def leer(s,n):                                   # unformatierte 5,25-Zoll-Diskette
        open(s.p(n+'.raw'),'wb').write(b'\xe5'*286720); return s.d88(s.p(n+'.raw'),n)
    def check(s,n):
        v=mkimg.Volume(s.p(n)); e=v.check(); s.close(v)
        if e: raise Fehler('%s: %s'%(n,'; '.join(e)))
    def start(s,*a):
        k=subprocess.Popen([sys.executable]+list(a),cwd=OS,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True); s.kids.append(k); return k
    def mame(s,script,*a):
        """run.py ausfuehren; liefert die Liste der Bildschirme (!dump)"""
        try: o=subprocess.run([sys.executable,os.path.join(OS,'tools','run.py')]+list(a)+[script],cwd=OS,capture_output=True,text=True,errors='replace',timeout=300).stdout
        except subprocess.TimeoutExpired: raise Fehler('run.py nach 300 s nicht fertig')
        s.log+='\n##### %s %s\n%s'%(' '.join(a),script,o)
        b=re.split(r'^--- .*$',o,flags=re.M)[1:]
        if len(b)!=script.count('!dump'): raise Fehler('MAME-Lauf unvollstaendig: %d von %d Bildschirmen'%(len(b),script.count('!dump')))
        return b
    def end(s):
        for k in s.kids:
            if k.poll() is None: k.kill()
            s.log+='\n##### Hilfsprozess\n'+(k.communicate()[0] or '')
def soll(bild,*texte):
    pos=0
    for t in texte:                                  # in dieser Reihenfolge
        i=bild.find(t,pos)
        if i<0: raise Fehler('nicht (oder nicht in dieser Reihenfolge) gefunden: %r'%t)
        pos=i+len(t)
def folge(z,*befehle):
    """Skript aus Befehlen; Abstand nach Tippzeit (MAME tippt langsam) plus Zeit zum Ausfuehren"""
    o=[]
    for b in befehle:
        if not isinstance(b,str): z+=b; continue            # Zahl = zusaetzliche Pause
        o.append('%.1f:%s'%(z,b if b[0]=='!' else b+'\\n')); z+=.2 if b[0]=='!' else 1.8+.13*len(b)
    return ';'.join(o+['%.1f:!exit'%z])
def nicht(bild,*texte):
    for t in texte:
        if t in bild: raise Fehler('unerwartet: %r'%t)
def gleich(a,b,was):
    if a!=b: raise Fehler('%s: Inhalt verschieden (%d / %d Byte)'%(was,len(a),len(b)))
def sha(p): return hashlib.sha1(open(p,'rb').read()).hexdigest()
def zufall(n): return random.Random(64100).randbytes(n)
PRG=lambda n:('BIN/%s.PRG'%n,open(os.path.join(OS,'build',n.lower()+'.prg'),'rb').read())

# ---------------------------------------------------------------- Start
@test
def start_platte(t):
    t.hd(test=False)
    b=t.mame("18:ver\n;19:drives\n;21:!dump;21:dir \\bin\n;24:!dump;24:!exit",'-hd',t.p('hd.img'))
    soll(b[0],'DOS/64 Version 1.0','A:  internal','C:  CS/80 disk, HP-IB address 0'); soll(b[1],'BASIC.RTL','EDIT.PRG','FORMAT.PRG','15 file(s)','C:\\>'); t.check('hd.img')
@test
def start_diskette_d88(t):
    shutil.copy(os.path.join(OS,'images/dos64-floppy.d88'),t.p('a.d88'))
    b=t.mame("30:dir\n;34:type readme.txt\n;44:!dump;44:!exit",'-boot','fd','-a',t.p('a.d88')); soll(b[0],'CTRL-C or RESET','A:\\>')
@test
def start_diskette_imd(t):
    shutil.copy(os.path.join(OS,'images/dos64-floppy.imd'),t.p('a.imd'))
    b=t.mame("30:dir\n;33:!dump;33:!exit",'-boot','fd','-a',t.p('a.imd')); soll(b[0],'DOS/64  Version 1.0','A:\\>dir','README.TXT','1 file(s)')
@test
def startlaufwerk_bei_diskette_und_platte(t):       # von Diskette gestartet muss A: aktuell sein, obwohl eine Platte da ist
    t.hd(); t.d88(t.img('fd','a.img',('HALLO.TXT',data('hallo.txt'))),'a.d88')
    b=t.mame("32:dir\n;35:!dump;35:!exit",'-boot','fd','-a',t.p('a.d88'),'-hd',t.p('hd.img')); soll(b[0],'A:\\>dir','HALLO.TXT'); nicht(b[0],'GROSS.TXT')
@test
def neustart(t):
    t.hd(); b=t.mame("18:cls\n;19:reboot\n;41:ver\n;43:!dump;43:!exit",'-hd',t.p('hd.img')); soll(b[0],'DOS/64  Version 1.0','Willkommen','DOS/64 Version 1.0'); nicht(b[0],'Rebooting')

# ---------------------------------------------------------------- Dateibefehle
@test
def dateibefehle(t):
    t.hd()
    b=t.mame(folge(18,'cls','ren hallo.txt h.txt','type h.txt','md d','mv h.txt d','dir d','rd d','del d\\h.txt','rd d','cd d','!dump',
      'cls','dir > x.txt','type nix.txt','blabla','attrib +r x.txt','del x.txt','attrib -r x.txt','del x.txt','dir z:','copy lang.txt lang.txt','!dump',
      'cls','date 24.12.2026','date','date 31.2.2026','time 12:34','time','mem','!dump','cls','more lang.txt',4,'!dump','q',4,'help',5,'!dump'),'-hd',t.p('hd.img'))
    soll(b[0],'Hallo HP 64100A!','H.TXT','1 file(s)','Directory not empty','C:\\>cd d','Path not found')
    soll(b[1],'File not found','Bad command or file name','R- X.TXT','Access denied','-- X.TXT','Invalid drive','Access denied')
    soll(b[2],'24.12.2026','Invalid date','12:34','28640 bytes')
    soll(b[3],'Zeile 1:','Zeile 23:','-- more --'); soll(b[4],'C:\\>help','REN old new','FORMAT d:','C:\\>')
    t.check('hd.img'); gleich(t.read('hd.img','LANG.TXT'),data('lang.txt'),'LANG.TXT')
def eintraege(t,img,ordner):
    v=mkimg.Volume(t.p(img)); s=v.find(0,ordner)[1]; n=0
    for o,e in v.entries(int.from_bytes(s[26:28],'little')):
        if e[0]==0: break
        n+=e[0]!=0xe5
    t.close(v); return n
@test
def viele_dateien_anlegen(t):                        # 70 Dateien per Umleitung, Verzeichnis waechst ueber einen Cluster hinaus
    t.hd(); t.put('hd.img',('ST.BAT',data('st1.bat')))
    b=t.mame("18:st\n;75:!dump;75:!exit",'-hd',t.p('hd.img')); soll(b[0],'FERTIG','C:\\>'); t.check('hd.img')
    for i in range(70): soll(t.read('hd.img','S/F%d.TXT'%i).decode(),'Datei %d'%i)
    gleich(b'%d'%eintraege(t,'hd.img','S'),b'72','Zahl der Eintraege'); soll(t.read('hd.img','LISTE.TXT').decode(),'F69.TXT','70 file(s)')
@test
def viele_dateien_bearbeiten(t):                     # Platzhalter, Umbenennen, Verschieben, Verzeichnis umbenennen, Anhaengen
    t.hd(); t.put('hd.img',('ST.BAT',data('st2.bat')),*[('S/F%d.TXT'%i,b'Datei %d \r\n'%i) for i in range(70)])
    b=t.mame("18:st\n;60:!dump;60:!exit",'-hd',t.p('hd.img')); soll(b[0],'Directory not empty','R- G2.TXT','Access denied','FERTIG','C:\\S\\UNTER>'); t.check('hd.img')
    gleich(t.read('hd.img','G2.TXT'),data('gross.txt'),'G2.TXT'); soll(t.read('hd.img','S/F5.TXT').decode(),'Datei 5','angehaengt'); soll(t.read('hd.img','S/UNTER/NEU.TXT').decode(),'Datei 20')
    gleich(b'%d'%eintraege(t,'hd.img','S'),b'61','Zahl der Eintraege')
@test
def diskette_voll(t):                                # COPY darf bei voller Diskette keine halben Dateien hinterlassen
    t.hd(); t.put('hd.img',('VOLL.BAT',data('voll.bat')))
    b=t.mame("18:format a: /q\n;20:YES\n;36:voll\n;90:!dump;90:!exit",'-hd',t.p('hd.img'),'-a',t.leer('a.d88'))
    soll(b[0],'0 bytes used','Disk full','Disk full','1.TXT','2.TXT','3.TXT','3 file(s)       186300','187392 bytes used','124928 bytes used'); nicht(b[0],'4.TXT'); t.check('hd.img')
@test
def diskette_kopieren(t):                            # Platte -> interne Diskette -> Platte
    t.hd(); b=t.mame("18:format a: /q\n;20:YES\n;36:copy gross.txt a:\n;50:copy a:gross.txt g2.txt\n;64:!dump;64:!exit",'-hd',t.p('hd.img'),'-a',t.leer('a.d88'))
    soll(b[0],'Format complete','1 file(s) copied','1 file(s) copied'); t.check('hd.img'); gleich(t.read('hd.img','G2.TXT'),data('gross.txt'),'G2.TXT')

# ---------------------------------------------------------------- Schutz fremder Daten und FORMAT
@test
def fremde_platte_bleibt_unberuehrt(t):              # Sicherheit: ohne FORMAT + YES kein Schreibzugriff
    t.hd(); f=t.p('fremd.img'); open(f,'wb').write((b'HP 64000 '*7+b'\0')*(216832*4)); h=sha(f)
    b=t.mame("18:cls\n;19:dir d:\n;21:copy hallo.txt d:\n;23:del d:x\n;25:md d:x\n;27:echo x > d:x\n;29:!dump;30:format d:\n;32:yes\n;34:format d: /s\n;36:\n;38:!dump;38:!exit",'-hd',t.p('hd.img'),'-hd2',f)
    soll(b[0],*['Not a DOS/64 disk']*5); soll(b[1],'ORIGINAL HP 64000','Cancelled','ORIGINAL HP 64000','Cancelled')
    if sha(f)!=h: raise Fehler('FREMDE PLATTE WURDE VERAENDERT')
@test
def format_diskette_startfaehig(t):
    t.hd(); b=t.mame("18:cls\n;18.5:format c: /s\n;20:format a: /s /q\n;22:YES\n;42:copy hallo.txt a:\n;48:!dump;48:!boot fd;49:reboot\n;82:dir\n;85:type hallo.txt\n;93:!dump;93:!exit",'-hd',t.p('hd.img'),'-a',t.leer('a.d88'))
    soll(b[0],'Cannot copy the system onto its own drive','Copying system','Format complete','1 file(s) copied'); soll(b[1],'DOS/64  Version 1.0','A:\\>dir','HALLO.TXT','Hallo HP 64100A!'); t.check('hd.img')
def _blanko(t,n):                                    # Diskette ganz ohne Spuren
    import struct; open(t.p(n),'wb').write(b'LEER'.ljust(26,b'\0')+b'\0\0'+struct.pack('<L',688)+bytes(656)); return t.p(n)
@test
def format_fabrikneue_diskette(t):                   # Spuren wirklich schreiben und pruefen, danach davon starten
    t.hd(); b=t.mame('18:format a: /s\n;24:y;25:YES\n;'+folge(122,'!dump','copy gross.txt a:',14,'copy a:gross.txt g2.txt',14,'!dump','!boot fd','reboot',30,'dir','!dump'),'-hd',t.p('hd.img'),'-a',_blanko(t,'a.d88'))
    soll(b[0],'Drive cannot be read','all tracks verified','Copying system','Format complete'); soll(b[1],'1 file(s) copied','1 file(s) copied')
    soll(b[2],'DOS/64  Version 1.0','A:\\>dir','GROSS.TXT'); t.check('hd.img'); gleich(t.read('hd.img','G2.TXT'),data('gross.txt'),'G2.TXT')
@test
def sysdisk_startfaehige_diskette(t):                # leere Diskette -> Systemdiskette mit allen Programmen, davon starten und BASIC benutzen
    t.hd(); b=t.mame("18:sysdisk a:\n;22:y;23:YES\n;165:!dump;165:!boot fd;165.2:reboot\n;196:cls\n;197:snake\n;203:q;204:dir \\bin\n;208:!dump;208:!exit",'-hd',t.p('hd.img'),'-a',_blanko(t,'a.d88'))
    soll(b[0],'all tracks verified','Copying system','Copying programs','BASIC.PRG','15 file(s) copied','System disk ready'); soll(b[1],'Score','A:\\>dir','BASIC.RTL','SYSDISK.PRG','15 file(s)')
@test
def sysdisk_schuetzt_startlaufwerk(t):
    t.hd(); h=sha(t.p('hd.img')); b=t.mame('18:sysdisk c:\n;21:!dump;21:!exit','-hd',t.p('hd.img')); soll(b[0],'onto its own drive'); gleich(h.encode(),sha(t.p('hd.img')).encode(),'hd.img')
# ---------------------------------------------------------------- BASIC, GPIB, Spiele
@test
def basic_selbsttest(t):                             # bt.bas prueft 41 Ausdruecke, Schleifen, Dateien ... und zaehlt Fehler
    t.hd(); t.put('hd.img',('BT.BAS',data('bt.bas')))
    b=t.mame('18:cls\n;19:basic bt\n;30:bt\n;46:21,abc\n;49:!dump;49:!exit','-hd',t.p('hd.img')); soll(b[0],'bytes free','41 Pruefungen, 0 Fehler','42 ABC       x'); nicht(b[0],'FEHLER'); t.check('hd.img')
@test
def basic_fehlermeldungen(t):
    t.hd(); t.put('hd.img',*[('E%d.BAS'%i,x) for i,x in enumerate((b'PRINT 1\r\nX=5+*2\r\n',b'DIM A(5)\nFOR I=0 TO 9\nA(I)=I\nNEXT\n',b'10 GOTO 50\n',b'A$="x"+1\n',b'A=0\nPRINT 5/A\n',b'10 GOTO 10\n',b'FOR I=1 TO 3\n'))])
    b=t.mame('18:cls\n;19:basic e0\n;23:basic e1\n;27:e1\n;29:basic e2\n;33:basic e3\n;37:basic e4\n;41:e4\n;43:!dump;43:cls\n;44:basic e5\n;48:e5\n;50:!RESET;52:basic e6\n;56:ver\n;58:!dump;58:!exit','-hd',t.p('hd.img'))
    soll(b[0],'Line 2: Syntax error','Index out of range in line 3','Line 1: Line number not found','Line 1: Type mismatch','Division by zero in line 2'); soll(b[1],'Break in line 10','FOR without NEXT','DOS/64 Version')
@test
def basic_beispiele(t):
    t.hd(test=False); b=t.mame('18:cd \\demo\n;20:basic primes\n;26:primes\n;29:30\n;32:basic guess\n;38:guess\n;41:0\n;43:101\n;45:!dump;45:!exit','-hd',t.p('hd.img')); soll(b[0],'2  3  5  7  11  13  17  19  23  29','10 primes found','Too small','Too big')
@test
def gpib_betrachter(t):                              # Messgeraet auf Adresse 9, Platte auf 0 darf nicht angesprochen werden
    t.hd(); l=t.p('bus.log')
    b=t.mame('18:cls\n;19:gpib\n;20:scan\n;44:read 9\n;47:query 9 *IDN?\n;51:poll 9\n;53:trig 9\n;55:hex\n;57:read 9\n;60:write 0 X\n;62:read 12\n;68:clear 9\n;70:read 9\n;73:!dump;73:quit\n;75:cls\n;76:type hallo.txt\n;78:!dump;78:!exit','-hd',t.p('hd.img'),'-mess','9','-log',l)
    soll(b[0],'0: ID 0220','CS/80','9: instrument, status 42','2 device(s) found','+0.000E+00,T0','HP,TESTGERAET','SRQ','2B 31 2E 30 30 37','disk drive - not touched','No data from address 12','+0.000E+00,T1'); soll(b[1],'Hallo HP 64100A!')
    soll(open(l).read(),"empfaengt b'*IDN?",'GERAET trigger','GERAET clear')
@test
def basic_gpib(t):                                   # OUTPUT, ENTER, SPOLL, SRQ, SCALE ... mit simuliertem Messgeraet; Platte bleibt tabu
    t.hd(); t.put('hd.img',('G1.BAS',data('gpib.bas'))); l=t.p('bus.log')
    b=t.mame('18:cls\n;19:basic g1\n;27:g1\n;37:1\n;40:!dump;40:cls\n;41:g1\n;51:2\n;55:!dump;55:!exit','-hd',t.p('hd.img'),'-mess','9','-log',l)
    soll(b[0],' 1235  0 -1 -13  32767','12.34 -0.005 7 -3.2767 1230  100','HP,TESTGERAET,0,1.0','TESTGERAET/HP 0','+0.000E+00,T0 0',' 0 -1  66  0','+1.007E+00,T1','[] 1  0',' 32767  3',' 2','GPIB address is a disk drive in line 17')
    soll(b[1],'No answer from GPIB device in line 18'); soll(open(l).read(),"empfaengt b'*IDN?",'trigger','clear',"empfaengt b'F2R7'"); t.check('hd.img')
@test
def basic_messreihe(t):                              # Beispiel MEASURE.BAS
    t.hd(test=False); b=t.mame('18:basic \\demo\\measure\n;28:\\demo\\measure\n;32:9\n;33:3\n;34:1\n;35:2\n;36:log.txt\n;43:!dump;43:!exit','-hd',t.p('hd.img'),'-mess','9'); soll(b[0],'3 2.01','Saved to log.txt'); gleich(t.read('hd.img','LOG.TXT'),b'1;0.00\r\n2;1.01\r\n3;2.01\r\n','LOG.TXT')
# ---------------------------------------------------------------- HCC, C-Compiler fuer Windows (../CC)
CC=os.path.join(os.path.dirname(OS),'CC'); sys.path.insert(0,os.path.join(CC,'tests')); import lauf as cclauf, zufall as cczufall
def _cc(t,quelle,sek,*texte):
    if '\n' in quelle: open(t.p('q.c'),'w').write(quelle); quelle=t.p('q.c')
    else: quelle=os.path.join(CC,'tests',quelle)
    o,m=cclauf.lauf(t.dir,quelle,sek); t.log+='%s\n%s'%(m,o)
    if m: raise Fehler('hcc: '+m[:200])
    soll(o,*texte); return o
@test
def cc_sprache(t): _cc(t,'sprache.c',12,'93 tests, 0 errors')
@test
def cc_bibliothek(t): _cc(t,'biblio.c',20,'70 tests, 0 errors')
@test
def cc_komma(t): o=_cc(t,'komma.c',12,'zero'); gleich(o.encode(),open(os.path.join(CC,'tests','komma.txt'),'rb').read().replace(b'\r',b''),'Ausgabe')
@test
def cc_zufall_ganzzahl(t): _cc(t,cczufall.ints(random.Random(101),100),12,'100 random tests, 0 errors')     # Sollwerte aus Python
@test
def cc_zufall_komma(t): _cc(t,cczufall.floats(random.Random(102),300),12,'300 float tests, 0 errors')
@test
def cc_system(t):                                    # argv, HP-IB (Platte tabu), Baenke, Eingabe, Stapelueberlauf
    t.hd(test=False)
    for q in 'system','eingabe':
        p=subprocess.run([os.path.join(CC,'hcc.exe'),os.path.join(CC,'tests',q+'.c'),'-o',t.p(q+'.prg'),'-disk',t.p('hd.img'),'-q'],capture_output=True,text=True)
        if p.returncode or p.stderr: raise Fehler(p.stderr)
    b=t.mame('18:system /x one two\\n;28:!dump;28:cls\\n;29:eingabe\\n;32:21 1.5\\n;35:hi there\\n;38:ver\\n;40:!dump;40:!exit','-hd',t.p('hd.img'),'-mess','9')
    soll(b[0],'argc 3 [SYSTEM] [one] [two] opt 1 0','hpib -2 -2 -2 0 21 HP,TESTGERAET','trig 0 poll 66','scr bc','bank 1234 77','delay 1','mkdir 0','copy 0','hallo','ABABAB'); soll(b[1],'<42> <1.50> <hi there>','Stack overflow','DOS/64 Version'); t.check('hd.img')
@test
def cc_namen(t): _cc(t,'namen.c',8,'6 xyabc 99 140000|ab   |')
@test
def cc_zeichnen(t):                                  # plot, unplot, point, line gegen eigene Rechnung; Beispiel CURVE
    t.hd(test=False); t.put('hd.img',('W.TXT',b''.join(b'%d;%d.5\r\n'%(i,i) for i in range(1,31))))
    for q in 'tests/plot','examples/curve':
        p=subprocess.run([os.path.join(CC,'hcc.exe'),os.path.join(CC,q+'.c'),'-o',t.p(os.path.basename(q)+'.prg'),'-disk',t.p('hd.img'),'-q'],capture_output=True,text=True)
        if p.returncode or p.stderr: raise Fehler(p.stderr)
    b=t.mame('18:plot\\n;22:!dump;22:q;23:curve w.txt\\n;30:!dump;30:q;31:curve\\n;50:!dump;50:q;51:ver\\n;53:!dump;53:!exit','-hd',t.p('hd.img')); pt=set()
    def ln(x,y,u,v):
        dx,dy=abs(u-x),abs(v-y); e=dx-dy
        while True:
            pt.add((x,y))
            if (x,y)==(u,v): return
            f=2*e
            if f>-dy: e-=dy; x+=1 if u>x else -1
            if f<dx: e+=dx; y+=1 if v>y else -1
    for l in ((0,0,79,49),(79,0,0,49),(3,40,3,10),(20,45,60,45),(-30,60,100,-20),(70,5,75,44),(5,5,5,5)): ln(*l)
    pt-={(i,45) for i in range(30,50)}; z=[''.join(" '.:"[((x,2*y) in pt)+2*((x,2*y+1) in pt)] for x in range(80)) for y in range(25)]; z[0]=z[0][:30]+'GOOD'+z[0][34:]
    ist={int(l[:2]):l[3:] for l in b[0].split('\n') if re.match(r'[ \d]\d\|',l)}
    for y in range(25):
        if ist.get(y+1,'')!=z[y].rstrip(): raise Fehler('Zeile %d: %r statt %r'%(y,ist.get(y+1,''),z[y].rstrip()))
    soll(b[1],'30.5','1.5','30 values'); soll(b[2],'70 values'); soll(b[3],'DOS/64 Version')
@test
def cc_seriell(t):                                   # hcc -send gegen RECV
    t.hd(test=False); p=freeport(); k=subprocess.Popen([os.path.join(CC,'hcc.exe'),os.path.join(CC,'examples','hello.c'),'-o',t.p('HELLO.PRG'),'-send','tcp:%d'%p],stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True); t.kids.append(k); time.sleep(1)
    b=t.mame('18:recv hello.prg\\n;45:hello eins zwei\\n;50:!dump;50:!exit','-hd',t.p('hd.img'),'-com','localhost:%d'%p); soll(b[0],'file complete','Hello from the HP 64100A!','Argument 2: zwei'); t.check('hd.img')
@test
def hwtest_automatisch(t):                           # alles heil: jeder automatische Test muss bestehen, Platte unveraendert
    t.hd(); h=sha(t.p('hd.img')); b=t.mame('18:hwtest\n;21:2;25:!dump;25:0;112:!dump;112:q;114:ver\n;116:!dump;116:!exit','-hd',t.p('hd.img'))
    soll(b[0],'known HP boot ROM   OK','CPU speed'); nicht(b[0],'ERROR'); soll(b[1],'bank 0   OK','bank 1   OK','program area   OK','system area   OK','screen memory   OK','DSR   OK','compared   OK','registers   OK','start from HP-IB','KB/s   OK','RESULT: all automatic tests passed'); soll(b[2],'DOS/64 Version'); gleich(h.encode(),sha(t.p('hd.img')).encode(),'hd.img')
@test
def hwtest_findet_ram_fehler(t):                     # haengende Bits muessen mit dem richtigen Baustein gemeldet werden
    t.hd(); b=t.mame('18:!fault 4123 2004;18.1:!fault FB00 0001;18.2:!fault B000 8000;18.5:hwtest\n;20:1;78:!dump;78:!exit','-hd',t.p('hd.img'))
    soll(b[0],'bank 0   *** ERROR','2004','first at 4123','U43 U25','program area   *** ERROR','8000','first at B000','U45','system area   OK','screen memory   *** ERROR','0001','U23')
@test
def hwtest_diskette_lesen(t):
    t.hd(); b=t.mame('18:hwtest\n;20:7;21:a;55:!dump;55:7;56:b;60:!dump;60:!exit','-hd',t.p('hd.img'),'-a',t.leer('a.d88')); soll(b[0],'300.','rpm (300 expected)   OK','0 bad track sides   OK','KB/s'); soll(b[1],'First sector: Disk I/O error')
@test
def hwtest_diskette_schreiben(t):                    # loescht erst nach YES
    t.hd(); b=t.mame('18:hwtest\n;20:8;21:a;24:no\n;26:!dump;26:8;27:a;30:YES\n;140:!dump;140:!exit','-hd',t.p('hd.img'),'-a',t.leer('a.d88')); soll(b[0],'Cancelled'); nicht(b[0],'writing'); soll(b[1],'5A5A','0 bad track sides   OK','E00F','0 bad track sides   OK','Use FORMAT')
@test
def hwtest_tastatur(t):
    t.hd(); b=t.mame('18:hwtest\n;20:3;22:abc;24:!Cursor Up;25:!SK8;27:!dump;27:!SK8;29:!dump;29:!exit','-hd',t.p('hd.img')); soll(b[0],'05 of 76'); soll(b[1],'5 of 76 keys tested, missing: CTL w'); nicht(b[1],' UP ')
@test
def spiele(t):                                       # starten, spielen, verlieren, neu anfangen, beenden
    t.hd(); b=t.mame('18:snake\n;21:!dump;26:!dump;27:y;29:!dump;29:q;31:pacman\n;34:!dump;58:!dump;59:n;61:asteroid\n;64:   ;65:!dump;65:q;67:tetris\n;70:!dump;70: ;70.4: ;70.8: ;71.2: ;71.6: ;72: ;72.4: ;72.8: ;73.2: ;73.6: ;74: ;74.4: ;74.8: ;75.2: ;76:!dump;76:n;78:ver\n;80:!dump;80:!exit','-hd',t.p('hd.img'))
    soll(b[0],'SNAKE','O O @'); soll(b[1],'GAME OVER'); soll(b[2],'length 003','O O @'); nicht(b[2],'GAME OVER'); soll(b[3],'P A C M A N','M','~==~'); soll(b[4],'GAME OVER'); soll(b[5],'ASTEROID','/---\\'); soll(b[6],'T E T R I S','Next'); soll(b[7],'[][]','GAME OVER'); soll(b[8],'Score','DOS/64 Version')
@test
def format_schreibgeschuetzt(t):
    p=t.leer('a.d88'); os.chmod(p,0o444); t.hd()
    try: b=t.mame('18:format a:\n;22:YES\n;34:!dump;34:!exit','-hd',t.p('hd.img'),'-a',p)
    finally: os.chmod(p,0o666)
    soll(b[0],'Disk is write protected'); nicht(b[0],'Format complete')
@test
def format_schnell_ohne_spuren_scheitert(t):         # /Q darf nicht formatieren: auf leerer Diskette muss ein Fehler kommen
    t.hd(); b=t.mame('18:format a: /q\n;24:y;25:YES\n;40:!dump;40:!exit','-hd',t.p('hd.img'),'-a',_blanko(t,'a.d88')); soll(b[0],'Type YES to continue: YES','Writing file system','Disk I/O error'); nicht(b[0],'Format complete','verified')
def _platte(t,s):
    t.hd(); open(t.p('neu.img'),'wb').write(b'\x11'*(216832*256))
    b=t.mame("18:format d:%s\n;20:YES\n;40:copy hallo.txt d:\n;43:!dump;43:!exit"%s,'-hd',t.p('hd.img'),'-hd2',t.p('neu.img')); soll(b[0],'Format complete','1 file(s) copied')
    t.check('neu.img'); gleich(t.read('neu.img','HALLO.TXT'),data('hallo.txt'),'HALLO.TXT')
    return t.mame("20:dir\n;23:!dump;23:!exit",'-hd',t.p('neu.img'))[0]
@test
def format_platte_ohne_system(t): b=_platte(t,''); soll(b,'NO SYSTEM')
@test
def format_platte_startfaehig(t): b=_platte(t,' /s'); soll(b,'DOS/64  Version 1.0','C:\\>dir','HALLO.TXT')
@test
def installation_von_diskette(t):
    open(t.p('neu.img'),'wb').write(b'\x11'*(216832*256)); t.d88(t.img('fd','a.img',PRG('FORMAT')),'a.d88')
    b=t.mame("32:format c: /s\n;34:YES\n;55:!dump;55:!exit",'-boot','fd','-a',t.p('a.d88'),'-hd',t.p('neu.img')); soll(b[0],'Copying system','Format complete')
    t.check('neu.img'); soll(t.mame("20:!dump;20:!exit",'-hd',t.p('neu.img'))[0],'DOS/64  Version 1.0','C:\\>')

# ---------------------------------------------------------------- Editor
@test
def edit_funktionen(t):
    t.hd(); t.put('hd.img',('W.TXT',data('w.txt')))
    b=t.mame("18:edit w.txt\n;22:!SK2;23:suchwort\n;25:!dump;25.2:!SK3;26:!dump;26.5:!SK4;27:2\n;28:!Shift;28.08:!Cursor Right;29:!dump;30:!Shift;30.08:!Cursor Left;31:X;32:!SK7;33:!dump;34: ;35:!SK8;36:!dump;37:y;40:!exit",'-hd',t.p('hd.img'))
    soll(b[0],'Line 3  Col 1'); soll(b[1],'Line 4  Col 6'); soll(b[2],'Line 2  Col 201'); soll(b[3],'EDIT - keys'); soll(b[4],'Save changes')
    t.check('hd.img'); gleich(t.read('hd.img','W.TXT'),data('w.txt').replace(b'\n000.',b'\nX000.'),'W.TXT')
@test
def edit_grosse_datei(t):                            # 62 KB: ans Ende springen, aendern, speichern
    t.hd(); b=t.mame("18:edit gross.txt\n;26:!SK4;27:890\n;34:!dump;35:Z;36:!SK1;48:!SK8;50:!dump;50:!exit",'-hd',t.p('hd.img')); soll(b[0],'Line 890','0889 Grosse'); soll(b[1],'C:\\>')
    t.check('hd.img'); gleich(t.read('hd.img','GROSS.TXT'),data('gross.txt').replace(b'\n0889',b'\nZ0889'),'GROSS.TXT')

# ---------------------------------------------------------------- Seriell
@test
def xmodem_empfangen(t):                             # Gegenstelle baut absichtlich einen Uebertragungsfehler ein
    t.hd(); z=zufall(4000); open(t.p('z'),'wb').write(z); p=freeport(); t.start('tools/xmtest.py',str(p),'send',t.p('z')); time.sleep(.6)
    b=t.mame("18:recv b.dat\n;45:!dump;45:!exit",'-hd',t.p('hd.img'),'-com','localhost:%d'%p); soll(b[0],'32 blocks received'); t.check('hd.img'); gleich(t.read('hd.img','B.DAT')[:4000],z,'B.DAT')
@test
def xmodem_senden(t):
    t.hd(); z=zufall(4000); t.put('hd.img',('Z.DAT',z)); p=freeport(); t.start('tools/xmtest.py',str(p),'recv',t.p('aus')); time.sleep(.6)
    b=t.mame("18:send z.dat\n;45:!dump;45:!exit",'-hd',t.p('hd.img'),'-com','localhost:%d'%p); soll(b[0],'32 blocks sent'); gleich(open(t.p('aus'),'rb').read()[:4000],z,'gesendete Datei')
def _pc(f):
    l=socket.socket(); l.bind(('127.0.0.1',0)); l.listen(1); l.settimeout(60)
    def run():
        c,_=l.accept(); c.settimeout(40)
        try: f(c)
        except OSError: pass
        c.close(); l.close()
    h=threading.Thread(target=run,daemon=True); h.start(); return 'localhost:%d'%l.getsockname()[1]
def bis(c,e):
    r=b''
    while not r.endswith(e):
        x=c.recv(1)
        if not x: break
        r+=x
    return r
@test
def text_senden_und_terminal(t):
    t.hd(); r=[]
    def pc(c):
        x=b''
        while len(x)<len(data('lang.txt')): x+=c.recv(4096)
        r.append(x); r.append(bis(c,b'los')); c.sendall(b''.join(b'Mitschnitt %d\r\n'%i for i in range(100))); c.recv(1)
    b=t.mame("18:send /t lang.txt\n;30:term\n;32:!SK2;33:m.txt\n;35:los;45:!SK2;47:!SK8;49:!dump;49:!exit",'-hd',t.p('hd.img'),'-com',_pc(pc))
    soll(b[0],'Mitschnitt 99','capture closed','C:\\>')
    if len(r)<2: raise Fehler('Gegenstelle hat nicht alles empfangen')
    gleich(r[0],data('lang.txt'),'gesendeter Text'); gleich(t.read('hd.img','M.TXT'),b''.join(b'Mitschnitt %d\r\n'%i for i in range(100)),'Mitschnitt'); t.check('hd.img')
@test
def text_empfangen(t):
    t.hd(); x=b''.join(b'Textzeile %d\r\n'%i for i in range(200))
    def pc(c): bis(c,b'los'); c.recv(1); time.sleep(3); c.sendall(x+b'\x1a'); c.recv(1)
    b=t.mame("18:term\n;20:los!;21:!SK8;22:recv /t t.txt\n;55:!dump;55:!exit",'-hd',t.p('hd.img'),'-com',_pc(pc)); t.check('hd.img'); gleich(t.read('hd.img','T.TXT'),x,'T.TXT')

# ---------------------------------------------------------------- HP 9895A
@test
def hp9895_eigener_emulator(t):
    t.hd(); t.img('fd8','d.img',('LANG.TXT',data('lang.txt'))); t.img('fd8','e.img')
    b=t.mame("18:drives\n;20:copy d:lang.txt e:\n;27:format d:\n;29:YES\n;40:copy gross.txt d:\n;60:!dump;60:!exit",'-hd',t.p('hd.img'),'-fd8',t.p('d.img')+','+t.p('e.img'))
    soll(b[0],'D:  AMIGO disk','E:  AMIGO disk','1 file(s) copied','Format complete','1 file(s) copied')
    for i in 'd.img','e.img': t.check(i)
    gleich(t.read('e.img','LANG.TXT'),data('lang.txt'),'LANG.TXT'); gleich(t.read('d.img','GROSS.TXT'),data('gross.txt'),'GROSS.TXT')
@test
def hp9895_ulivi(t):                                 # unabhaengige Gegenprobe des AMIGO-Protokolls
    t.img('fd8','1.img',('LANG.TXT',data('lang.txt'))); t.img('fd8','2.img'); t.d88(t.img('fd','a.img',('HALLO.TXT',data('hallo.txt'))),'a.d88'); p=freeport()
    t.start('tests/ulivi9895.py',str(p),t.p('1.img'),t.p('2.img')); time.sleep(1.5)
    b=t.mame("31:drives\n;33:copy c:lang.txt d:\n;43:copy d:lang.txt c:l3.txt\n;56:!dump;56:!exit",'-bus','localhost:%d'%p,'-boot','fd','-a',t.p('a.d88')); soll(b[0],'C:  AMIGO','D:  AMIGO','1 file(s) copied','1 file(s) copied')
    t.check('1.img'); t.check('2.img'); gleich(t.read('2.img','LANG.TXT'),data('lang.txt'),'LANG.TXT'); gleich(t.read('1.img','L3.TXT'),data('lang.txt'),'L3.TXT')

# ---------------------------------------------------------------- HPDISK.COM (486er) mit simuliertem uPD7210
def _hpdisk(t,modus,opt,skript,*mehr):
    p=freeport(); k=t.start('tests/hpdisk_sim.py',str(p),*modus,'--',os.path.relpath(t.p('hd.img'),OS),*opt); time.sleep(1.5)
    b=t.mame(skript,'-bus','localhost:%d'%p,*mehr); o=k.communicate(timeout=30)[0]; t.log+='\n##### HPDISK\n'+o
    nicht(o,'ABSTURZ','ohne TACS'); soll(o,'Ready:','ENDE'); return b[0],o
@test
def hpdisk_dateien(t):
    t.hd(); b,_=_hpdisk(t,[],[],folge(18,'copy gross.txt g2.txt',8,'md t','copy bin\\*.* t',22,'drives','!dump'))
    soll(b,'1 file(s) copied','15 file(s) copied','C:  CS/80 disk, HP-IB address 0'); t.check('hd.img')
    gleich(t.read('hd.img','G2.TXT'),data('gross.txt'),'G2.TXT')
    for n in 'EDIT','DUMP': gleich(t.read('hd.img','T/%s.PRG'%n),PRG(n)[1],n)
@test
def hpdisk_einbyte_kommando_verloren(t):             # Fehlerbild von HPDrive am echten Geraet: Status 2, Chip meldet 0D nicht
    t.hd(); b,o=_hpdisk(t,['-stumm'],['-Q'],folge(20,'copy lang.txt l2.txt',4,'!dump'))
    soll(b,'1 file(s) copied'); nicht(o,'verlorene DI: 0'); t.check('hd.img'); gleich(t.read('hd.img','L2.TXT'),data('lang.txt'),'L2.TXT')
@test
def hpdisk_langsamer_pc_format(t):                   # von Diskette gestartet: Platte an HPDISK formatieren, danach davon starten
    t.hd(); shutil.copy(os.path.join(OS,'images/dos64-floppy.d88'),t.p('a.d88'))
    b,_=_hpdisk(t,['-lahm'],['-Q'],folge(31,'format c: /s','YES',20,'copy readme.txt c:',2,'!dump'),'-boot','fd','-a',t.p('a.d88'))
    soll(b,'Format complete','1 file(s) copied'); t.check('hd.img')
    b,_=_hpdisk(t,['-lahm'],[],folge(20,'dir','!dump')); soll(b,'DOS/64  Version 1.0','README.TXT','1 file(s)')
@test
def hpdisk_schreibschutz(t):
    t.hd(); h=sha(t.p('hd.img')); b,_=_hpdisk(t,[],['-R'],folge(18,'copy hallo.txt x.txt',4,'!dump')); nicht(b,'1 file(s) copied')
    if sha(t.p('hd.img'))!=h: raise Fehler('Abbild trotz /R veraendert')

# HPDISK /B: echte Platte sichern; Gegenstelle ist eine nachgebildete Platte (backup_platte.py), ohne MAME
def _backup(t,art,*sim,opt=(),code=0,n=300,quelle=None):
    q=t.p('q.img'); open(q,'wb').write(quelle or random.Random(1).randbytes(n*256)); p=freeport()
    k=t.start('tests/backup_platte.py',str(p),q,art); time.sleep(1)
    h=t.start('tests/hpdisk_sim.py',str(p),'-host',*sim,'--',os.path.relpath(t.p('b.img'),OS),'-B','-L:'+os.path.relpath(t.p('b.log'),OS),*opt)
    o=h.communicate(timeout=100)[0]; o2=k.communicate(timeout=30)[0]; t.log+='\n##### BACKUP\n'+o+o2
    nicht(o,'ABSTURZ'); soll(o,'ENDE %d Warnungen: []'%code); soll(o2,'fremde Kommandos: []')
    return o,open(q,'rb').read(),open(t.p('b.img'),'rb').read() if os.path.exists(t.p('b.img')) else None
@test
def backup_gut(t):
    for art in 'ok','einschalt','warnung':
        o,q,b=_backup(t,art); soll(o,'Drive: HP 7945, 300 blocks','Backup complete: 76800 bytes'); gleich(b,q,art); os.remove(t.p('b.img'))
        if art=='warnung': soll(o,'3 transfers with a drive warning')
@test
def backup_defekte_bloecke(t):
    o,q,b=_backup(t,'defekt','-zeit=10',code=2); soll(o,'Unreadable block 5 ','Unreadable block 127 ','Unreadable block 128 ','Unreadable block 299 ','4 UNREADABLE')
    nicht(o,'Unreadable block 130'); soll(len(b)==len(q) and str([i for i in range(300) if b[i*256:i*256+256]!=q[i*256:i*256+256]]),'[5, 127, 128, 299]')
@test
def backup_platte_verstummt(t):
    o,q,b=_backup(t,'hustet','-zeit=20'); soll(o,'Backup complete'); gleich(b,q,'nach kurzem Aussetzer'); os.remove(t.p('b.img'))
    o,q,b=_backup(t,'tot','-zeit=100',code=1); soll(o,'stopped responding','INCOMPLETE image, valid blocks: 256'); gleich(b,q[:65536],'Teilabbild')
@test
def backup_abgelehnt(t):
    o,q,b=_backup(t,'ok','-frei=1',code=1); soll(o,'Not enough free disk space'); gleich(b,None,'Datei')
    o,q,b=_backup(t,'amigo',code=1); soll(o,'not a CS/80 drive'); gleich(b,None,'Datei')
    o,q,b=_backup(t,'ok','-zeit=20',opt=['-A:3'],code=1); soll(o,'No answer'); gleich(b,None,'Datei')
    open(t.p('b.img'),'wb').write(b'alt'); o,q,b=_backup(t,'ok',code=1); soll(o,'already exists'); gleich(b,b'alt','vorhandene Datei')
    os.remove(t.p('b.img')); o,q,b=_backup(t,'ok','-esc=2',code=1); soll(o,'Aborted','INCOMPLETE'); gleich(b,q[:len(b)],'Teilabbild')
@test
def backup_von_hpdisk(t):                            # HPDISK sichert eine von HPDISK emulierte Platte
    q=random.Random(2).randbytes(700*256); open(t.p('q.img'),'wb').write(q); p=freeport()
    k=t.start('tests/hpdisk_sim.py',str(p),'--',os.path.relpath(t.p('q.img'),OS),'-A:2','-R'); time.sleep(1.5)
    o=t.start('tests/hpdisk_sim.py',str(p),'-host','--',os.path.relpath(t.p('b.img'),OS),'-B','-A:2').communicate(timeout=60)[0]
    o2=k.communicate(timeout=30)[0]; t.log+=o+o2; nicht(o+o2,'ABSTURZ','ohne TACS'); soll(o,'Backup complete','ENDE 0 Warnungen: []'); gleich(open(t.p('b.img'),'rb').read(),q,'Abbild')

LANG='format_platte installation viele_dateien fremde diskette_kop'.split()    # zuerst starten, das verkuerzt die Gesamtzeit
def einer(n):
    t=Lauf(n); z=time.time(); e=None
    try: TESTS[n](t)
    except Fehler as x: e=str(x)
    except Exception as x: e='%s: %s'%(type(x).__name__,x)
    t.end()
    if e: open(t.p('ausgabe.txt'),'w',encoding='utf-8').write(e+'\n'+t.log)
    else: shutil.rmtree(t.dir,ignore_errors=True)
    print('%-7s %-40s %4.0f s%s'%('FEHLER' if e else 'ok',n,time.time()-z,'   '+e if e else ''),flush=True); return e
def bash():                                          # Git Bash; "bash" im Windows-PATH kann WSL sein
    g=shutil.which('git'); k=[os.path.join(os.path.dirname(os.path.dirname(g)),'bin','bash.exe')] if g else []
    return next((x for x in k+['C:/Program Files/Git/bin/bash.exe'] if os.path.exists(x)),'bash')
def veraltet():
    q=[os.path.join(r,f) for d in('src','tools') for r,_,fs in os.walk(os.path.join(OS,d)) for f in fs if f in('hpc.py','mkimg.py') or r.startswith(os.path.join(OS,'src'))]
    return max(map(os.path.getmtime,q))>os.path.getmtime(os.path.join(OS,'images','dos64-hd.hpi'))
def main():
    a=sys.argv[1:]; j=6
    if '-l' in a: print('\n'.join(TESTS)); return 0
    if '-j' in a: i=a.index('-j'); j=int(a[i+1]); del a[i:i+2]
    if '-b' in a:
        a.remove('-b')
        if subprocess.run([bash(),'tools/mk.sh'],cwd=OS).returncode: return 1
    if veraltet(): print('ABBRUCH: Quelltexte sind neuer als images/. Erst bauen (Option -b).'); return 2
    n=[x for x in TESTS if not a or any(b in x for b in a)]
    n.sort(key=lambda x:next((i for i,l in enumerate(LANG) if x.startswith(l)),99))
    if not n: print('Kein passender Test, siehe -l'); return 2
    z=time.time()
    with ThreadPoolExecutor(j) as p: e=list(p.map(einer,n))
    f=[x for x,y in zip(n,e) if y]; print('\n%d von %d bestanden, %.0f s'%(len(n)-len(f),len(n),time.time()-z))
    if f: print('Einzelheiten: build/testlauf/NAME/ausgabe.txt')
    return bool(f)
if __name__=='__main__': sys.exit(main())

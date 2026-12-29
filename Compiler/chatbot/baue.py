#!/usr/bin/env python3
"""Baut HEDWIG: gespraech.txt + woerter.txt + stopp.txt -> HEDWIG.DAT und tabelle.h, hedwig.c -> HEDWIG.PRG,
dazu HEDWIG.HPI (Kopie des DOS/64-Plattenabbilds mit beiden Dateien in \\BIN).
  python baue.py          alles bauen
  python baue.py -run     danach in MAME starten (auf einer Wegwerfkopie)"""
import itertools, math, os, re, shutil, struct, subprocess, sys, tempfile, zlib
sys.dont_write_bytecode = True
H = os.path.dirname(os.path.abspath(__file__)); HP = os.environ.get('HP64100A', os.path.join(os.path.dirname(H), 'HP64100A'))
AKT = ['', 'MERKE', 'MERKEWORT', 'ABRUF', 'LISTE', 'NOTIZ', 'VERGISS', 'WISSEN', 'ENDE', 'QUIZ', 'RATEN', 'ZEIT']
STAR, TILDE, MAXLEN = 0xFFFF, 0xFFFE, 19
def lies(n): return [z.strip() for z in open(os.path.join(H, n), encoding='ascii') if z.strip() and z[0] != ';']
def woerter(s): return re.findall(r'[a-z0-9]+|[*~]', s.lower())

def tabellen():
    eintr = []; e = None
    for z in lies('gespraech.txt'):
        k, r = z[0], z[1:].strip()
        if k == '#': e = dict(name=r, q=[], pat=[], akt='', arg='', j='', n='', a='', s='', v=[]); eintr.append(e)
        elif k == '?': e['q'] += [woerter(x) for x in r.split('|')]
        elif k in '=-': e['pat'].append((k == '=', r))
        elif k == '>': e['akt'], _, e['arg'] = r.partition(' ')
        elif k == '!': e['v'].append(r)
        elif k in 'jnas': e[k] = r
        else: sys.exit('gespraech.txt: ' + z)
    nr = {e['name']: i + 1 for i, e in enumerate(eintr)}            # 0 = kein Eintrag
    if len(nr) != len(eintr): sys.exit('Eintrag doppelt: %s' % [n for n in nr if sum(e['name'] == n for e in eintr) > 1])
    gruppe = {}                                                     # Wort -> Leitwort
    for z in lies('woerter.txt'):
        for w in z.split():
            if w in gruppe: sys.exit('woerter.txt: doppelt: ' + w)
            gruppe[w] = z.split()[0]
    stop = set(' '.join(lies('stopp.txt')).split()); leit = lambda w: gruppe.get(w, w)
    # Muster ausmultiplizieren
    def aus(p):
        teile = re.split(r'(\([^)]*\)|\[[^\]]*\])', p); wahl = [t[1:-1].split('|') + ([''] if t[0] == '[' else []) if t[:1] in ('(', '[') and t else [t] for t in teile]
        r = [tuple(woerter(' '.join(x))) for x in itertools.product(*wahl)]
        if len(r) > 60: sys.exit('Muster zu verzweigt: ' + p)
        return r
    muster, gesehen = [], set()
    for i, e in enumerate(eintr):
        for stark, p in e['pat']:
            for t in aus(p):
                c = tuple(leit(w) for w in t)
                if (stark, c) in gesehen: continue
                gesehen.add((stark, c)); fest = [w for w in c if w not in '*~']
                if not fest or len(c) > 12: sys.exit('Muster unbrauchbar: ' + p)
                muster.append((not stark, -sum(1 if w in ('der', 'ein') else 3 for w in fest), i + 1, c))
    muster.sort(key=lambda m: m[:3])
    phr = [(i + 1, sorted({leit(w) for w in q})) for i, e in enumerate(eintr) for q in e['q']]
    alle = set(gruppe) | stop | {w for _, q in phr for w in q} | {w for e in eintr for q in e['q'] for w in q} | {w for m in muster for w in m[3] if w not in '*~'}
    alle = {w for w in alle if len(w) <= MAXLEN}
    # Bedeutungen: zuerst die, die in Beispielen oder Mustern vorkommen
    beg = sorted({leit(w) for w in alle}); cid = {w: i for i, w in enumerate(beg)}
    df = {}
    for _, q in phr:
        for w in q: df[w] = df.get(w, 0) + 1
    gew = {w: max(1, min(12, round(1.5 * math.log2(len(phr) / df[w])))) if w in df else 8 for w in beg}
    for w in ('der', 'ein', 'bitte', 'denn', 'so', 'es', 'hedwig'):
        if w in gew: gew[w] = 1
    # Woerter nach Laenge, darin sortiert: Suche durch Halbieren
    voc, start, anz, cw = b'', [], [], []
    for L in range(MAXLEN + 1):
        ws = sorted(w for w in alle if len(w) == L); start.append((len(voc) // 2, len(cw))); anz.append(len(ws))
        for w in ws: voc += w.encode().ljust((L + 1) // 2 * 2, b'\0'); cw.append(cid[leit(w)] | (0x8000 if w in stop else 0))
    post = {w: [] for w in beg}
    for p, (_, q) in enumerate(phr):
        for w in q: post[w].append(p)
    T = [voc]; adr = {}; pos = len(voc) // 2
    def tab(name, l): nonlocal pos; adr[name] = 0x4000 + pos; T.append(struct.pack('>%dH' % len(l), *l)); pos += len(l)
    tab('KONZ', cw)
    o, pp = 0, []
    for w in beg: pp.append(o); o += len(post[w])
    tab('PZEIG', pp + [o]); tab('POST', [p for w in beg for p in post[w]]); tab('GEWICHT', [gew[w] for w in beg])
    tab('PHR', [e << 7 | min(127, sum(gew[w] for w in q)) for e, q in phr])
    m = []
    for schwach, _, e, c in muster: m += [e | (0x8000 if schwach else 0), len(c)] + [STAR if w == '*' else TILDE if w == '~' else cid[w] for w in c]
    tab('MUSTER', m)
    # Antworttexte: Kopf (Aktion, j, n, a, Anzahl), Argument, Schluessel, dann die Antworten, alles mit 0 beendet
    tx, zeig = b'', [0, 0]
    ref = lambda e, k: 0 if not e[k] else nr[e[k]] if e[k] in nr else sys.exit('%s: Eintrag %s fehlt' % (e['name'], e[k]))
    for e in eintr:
        if not e['v'] or e['akt'] not in AKT: sys.exit('Eintrag %s: Antwort fehlt oder Aktion unbekannt' % e['name'])
        if len(nr) > 255: sys.exit('mehr als 255 Eintraege')
        zeig += [len(tx) >> 9, len(tx) & 511]
        tx += bytes([AKT.index(e['akt']), ref(e, 'j'), ref(e, 'n'), ref(e, 'a'), len(e['v'])]) + e['arg'].encode() + b'\0' + e['s'].encode() + b'\0' + b''.join(v.encode() + b'\0' for v in e['v'])
    tab('TEXT', zeig)
    b = b''.join(T); kenn = zlib.crc32(b + tx) & 0xFFFF; b += struct.pack('>H', kenn); adr['KENN'] = 0x4000 + pos
    if len(b) > 32768: sys.exit('Tabellen zu gross: %d Byte' % len(b))
    sekt = (len(b) + 511) // 512; b = b.ljust(sekt * 512, b'\0') + tx
    h = '/* erzeugt von baue.py, nicht von Hand aendern */\n' + ''.join('#define T_%s 0x%Xu\n' % x for x in adr.items())
    h += '#define KENNUNG 0x%Xu\n#define SEKTOREN %d\n#define PHRASEN %d\n#define MUSTERZAHL %d\n#define EINTRAEGE %d\n#define WORTMAX %d\n' % (kenn, sekt, len(phr), len(muster), len(eintr) + 1, MAXLEN)
    h += 'const unsigned vadr[] = { %s };\n' % ', '.join('0x%X' % (0x4000 + a) for a, _ in start) + 'const int vnr[] = { %s };\n' % ', '.join(str(n) for _, n in start) + 'const int vanz[] = { %s };\n' % ', '.join(map(str, anz))
    h += ''.join('#define A_%s %d\n' % (a, i) for i, a in enumerate(AKT) if a) + ''.join('#define R_%s %d\n' % x for x in nr.items())
    h += ''.join('#define C_%s %d\n' % (w.upper(), cid[w]) for w in ('ja', 'nein', 'mein', 'hallo', 'hedwig'))
    open(os.path.join(H, 'tabelle.h'), 'w', newline='\n').write(h); open(os.path.join(H, 'HEDWIG.DAT'), 'wb').write(b)
    print('%d Eintraege, %d Beispielsaetze, %d Muster, %d Woerter, Tabellen %d von 32768 Byte, HEDWIG.DAT %d Byte' % (len(eintr), len(phr), len(muster), len(alle), sekt * 512, len(b)))

def baue():
    tabellen(); cc = os.path.join(HP, 'CC', 'hcc.exe')
    if subprocess.run([cc, os.path.join(H, 'hedwig.c'), '-I', H, '-o', os.path.join(H, 'HEDWIG.PRG')]).returncode: sys.exit(1)
def abbild(ziel):
    shutil.copy(os.path.join(HP, 'OS', 'images', 'dos64-hd.hpi'), ziel); sys.path.insert(0, os.path.join(HP, 'OS', 'tools')); import mkimg
    v = mkimg.Volume(ziel)
    for n in ('HEDWIG.PRG', 'HEDWIG.DAT'): v.add('BIN/' + n, open(os.path.join(H, n), 'rb').read())
    f = v.check(); v.f.close()
    if f: sys.exit('Abbild fehlerhaft: %s' % f)
if __name__ == '__main__':
    baue(); z = os.path.join(H, 'HEDWIG.HPI'); abbild(z); print('HEDWIG.HPI fertig')
    if '-run' in sys.argv:
        t = os.path.join(tempfile.gettempdir(), 'hedwig-lauf.hpi'); shutil.copy(z, t); subprocess.run([sys.executable, os.path.join(HP, 'OS', 'tools', 'run.py'), '-w', '-hd', t, '18:hedwig\\n'])

#!/usr/bin/env python3
"""hpc - Cross-Compiler + Assembler fuer die HP 5061-3011 (HP 64100A).

Sprache: kleine C-Teilmenge, einziger Typ ist das 16-Bit-Wort (vorzeichenlos).
  const N = 5;   int g;  int a[10];  int t[] = {1,2,3};  int s[] = "text";
  int f(int a, int b) { ... }        interrupt f { asm {...} }
  export f, g;                       Systemaufruf-Tabelle (Kernel)
  import 3 f(2);                     Systemaufruf Nr. 3 mit 2 Argumenten (Programme)
Strings sind gepackt (2 Zeichen/Wort, hoeherwertiges Byte zuerst, 0-terminiert).
Eingebaut: in(pa,ic) out(pa,ic,v) ldb(p,i) stb(p,i,v) neg(x) callp(p,a) lsr/lsl ueber >> <<
Keine Rekursion (Variablen liegen statisch, ueberlagert nach Aufrufgraph).
"""
import re, sys, os, struct

KLOAD  = 0x9100      # Ladeadresse des Kernels: frei von Variablen des Boot-ROMs
BOOTF  = 0xFF5F      # 0 = vom internen Laufwerk gestartet (Einsprung __relocf = __reloc-2), sonst HP-IB
SYSTAB = 0xFE00      # Sprungtabelle der Systemaufrufe (64 Woerter)
SYSARG = 0xFE40      # Argumente 3..8 der Systemaufrufe

class Err(Exception): pass
TOK = re.compile(r'''\s*(?:(//[^\n]*|/\*.*?\*/)|(0x[0-9a-fA-F]+|\d+)|([A-Za-z_]\w*)|("(?:\\.|[^"\\])*")|('(?:\\.|[^'\\])')|(<<=|>>=|<<|>>|<=|>=|==|!=|&&|\|\||\+\+|--|[-+*/%&|^]=|[-+*/%&|^~!<>=(){}\[\];,?:.@#]))''', re.S)
ESC = {'n':10,'r':13,'t':9,'0':0,'\\':92,'"':34,"'":39,'e':27,'b':8}
def unesc(s):
    out=[];i=0
    while i<len(s):
        if s[i]=='\\':
            i+=1
            if s[i]=='x': out.append(int(s[i+1:i+3],16)); i+=2
            else: out.append(ESC[s[i]])
        else: out.append(ord(s[i]))
        i+=1
    return out
def pack(b):
    b=list(b)+[0]
    if len(b)&1: b.append(0)
    return [b[i]<<8|b[i+1] for i in range(0,len(b),2)]

def load(path, seen=None):
    seen = seen if seen is not None else set()
    path=os.path.abspath(path)
    if path in seen: return ''
    seen.add(path); out=[]
    for ln in open(path,encoding='utf-8').read().split('\n'):
        m=re.match(r'\s*include\s+"([^"]+)"',ln)
        if m: out.append(load(os.path.join(os.path.dirname(path),m.group(1)),seen))
        else: out.append(ln)
    return '\n'.join(out)

# ---------------------------------------------------------------- Opcodes
MEMOP={k:i<<11 for i,k in enumerate('LDA LDB CPA CPB ADA ADB STA STB JSM ISZ AND DSZ IOR JMP'.split())}
SKIP={'RZA':0x7400,'RZB':0x7C00,'RIA':0x7440,'RIB':0x7C40,'SDS':0x74C0,'SZA':0x7500,'SZB':0x7D00,'SIA':0x7540,
 'SIB':0x7D40,'SFS':0x7480,'SFC':0x7580,'SDC':0x75C0,'SSS':0x7C80,'SSC':0x7D80,'SHS':0x7CC0,'SHC':0x7DC0,
 'SLA':0x7600,'SLB':0x7E00,'RLA':0x7700,'RLB':0x7F00,'SAP':0xF400,'SBP':0xFC00,'SAM':0xF500,'SBM':0xFD00,
 'SOC':0xF600,'SOS':0xF700,'SEC':0xFE00,'SES':0xFF00}
INV={}
for p in 'RZA SZA,RZB SZB,SAP SAM,SBP SBM,SEC SES,SLA RLA,SLB RLB,SFS SFC,SOC SOS'.split(','):
    a,b=p.split(); INV[a]=b; INV[b]=a
FIX={'NOP':0,'TCA':0xF020,'TCB':0xF820,'CMA':0xF060,'CMB':0xF860,'CLA':0xF14F,'CLB':0xF94F,'EIR':0x7110,'DIR':0x7118,
 'DMA':0x7120,'PCM':0x7128,'DDR':0x7138,'SDO':0x7100,'SDI':0x7108,'DBL':0x7140,'CBL':0x7148,'DBU':0x7150,'CBU':0x7158}
SHIFT={'AAR':0xF100,'ABR':0xF900,'SAR':0xF140,'SBR':0xF940,'SAL':0xF180,'SBL':0xF980,'RAR':0xF1C0,'RBR':0xF9C0}
REG={n:i for i,n in enumerate('A B P R R4 R5 R6 R7 IV PA W DMAPA DMAMA DMAC C D'.split())}
STACK={'PWC':0x7160,'PWD':0x7168,'PBC':0x7960,'PBD':0x7968,'WWC':0x7170,'WWD':0x7178,'WBC':0x7970,'WBD':0x7978}
# Konstanten, die das Boot-ROM in seiner Base Page bereitstellt (auch R2.11 nutzt sie)
ROMC={}
for n in range(-32,128): ROMC[n&0xffff]=0x42+n
for i in range(16): ROMC.setdefault(1<<i,0xC3+i)
for a,v in ((0xDB,0xFF),(0xDC,0x1FF),(0xDD,0x3FF),(0xDE,0x7FF),(0xDF,0xFFF),(0xE0,0x1FFF),(0xE1,0x3FFF),(0xE2,0x7FFF),
 (0xE3,0xC000),(0xE4,0xE000),(0xE5,0xF000),(0xE6,0xF800),(0xE7,0xFC00),(0xE8,0xFE00),(0xE9,0xFF00),(0xEA,0xFF80),(0xEB,0xFFC0),(0xEC,0x2020)): ROMC.setdefault(v,a)

# Operanden: ('M',addr,ind) Base Page;  ('L',(sym|None,off),ind) Literal;  ('V',name,ind) Variable
class Asm:
    """Items: L label | M op operand | W wort | J label | S skip label | C label(call) | D wert | P sicherer Punkt | B Ende (kein Durchlauf)"""
    def __init__(s): s.it=[]
    def put(s,*x): s.it.append(x)

def assemble(items, base, resolve):
    long_=set(); far=set()
    for rnd in range(60):
        addr=base; lab={}; pos=[]; pools=[]; pend={}; reach={}; litref={}; laid=[]
        def dump(jump):
            nonlocal addr,pend
            if jump: laid.append(('jmp',addr,addr+1+len(pend))); addr+=1
            for v in pend:
                laid.append(('lit',addr,v)); reach[v]=addr
                for i in pend[v]: litref[i]=addr
                addr+=1
            pend={}
        def need(i,v):
            r=reach.get(v)
            if r is not None and addr-r<=505: litref[i]=r
            else: pend.setdefault(v,[]).append(i)
        n=len(items)
        dist=[0]*(n+1); acc=9999
        for i in range(n-1,-1,-1):
            k=items[i][0]; acc=0 if k in('P','B') else acc+(2 if k=='S' else 1); dist[i]=acc
        oldest=lambda: min(r[0] for r in pend.values())
        first=None
        for i,t in enumerate(items):
            k=t[0]; pos.append(addr)
            if pend:
                o=pos[min(r[0] for r in pend.values())]
                used=addr+len(pend)+dist[i]-o
            else: used=0
            if k=='L': lab[t[1]]=addr
            elif k=='P':
                nxt=dist[i+1] if i+1<n else 0
                if pend and used+nxt>470: dump(True); pos[i]=addr
            elif k=='B':
                nxt=dist[i+1] if i+1<n else 0
                if pend and (used+nxt>300 or i==n-1 or t[1:]==('end',) and used>150): dump(False)
            elif k=='M':
                o=t[2]
                if o[0]=='L':
                    need(i,o[1])
                laid.append(('i',addr,i)); addr+=1
            elif k=='J' or k=='C':
                if i in far: need(i,(t[1],0))
                laid.append(('i',addr,i)); addr+=1
            elif k=='S':
                laid.append(('i',addr,i)); addr+=2 if i in long_ else 1
                if (i,'f') in far: need((i),(t[2],0))
            elif k in 'WD': laid.append(('i',addr,i)); addr+=1
            else: raise Err(k)
        if pend: dump(False)
        ch=False
        for i,t in enumerate(items):
            if t[0] in 'JC' and i not in far:
                d=lab[t[1]]-pos[i]
                if not -512<=d<=511: far.add(i); ch=True
            elif t[0]=='S':
                d=lab[t[2]]-pos[i]
                if i not in long_ and not -32<=d<=31: long_.add(i); ch=True
                if i in long_ and (i,'f') not in far and not -511<=d<=512: far.add((i,'f')); ch=True
        if not ch: break
    else: raise Err('layout konvergiert nicht')
    end=addr
    def val(v):
        if v[0] is None: return v[1]&0xffff
        x=lab.get(v[0]); 
        if x is None: x=resolve(v[0],end)
        return (x+v[1])&0xffff
    def mem(op,a,target,ind=0):
        w=op|(0x8000 if ind else 0)
        if target<0x200 or target>=0xFE00: return w|(target&0x3ff)
        d=target-a
        if not -512<=d<=511: raise Err('Reichweite %04X->%04X'%(a,target))
        return w|0x400|(d&0x3ff)
    out=[]; lst=[]
    for kind,a,x in laid:
        assert a==base+len(out),(a,base+len(out))
        if kind=='lit': out.append(val(x)); continue
        if kind=='jmp': out.append(mem(MEMOP['JMP'],a,x)); continue
        t=items[x]; k=t[0]
        if k=='W': out.append(t[1])
        elif k=='D': out.append(val(t[1]))
        elif k=='M':
            op=MEMOP[t[1]]; o=t[2]
            if o[0]=='M': out.append(mem(op,a,o[1],o[2]))
            elif o[0]=='A': out.append(mem(op,a,lab[o[1]],o[2]))
            else: out.append(mem(op,a,litref[x],o[2]))
        elif k in 'JC':
            op=MEMOP['JMP' if k=='J' else 'JSM']
            out.append(mem(op,a,litref[x],1) if x in far else mem(op,a,lab[t[1]]))
        elif k=='S':
            d=lab[t[2]]-a
            if x in long_:
                out.append(SKIP[INV[t[1]]]|2)
                out.append(mem(MEMOP['JMP'],a+1,litref[x],1) if (x,'f') in far else mem(MEMOP['JMP'],a+1,lab[t[2]]))
            else: out.append(SKIP[t[1]]|(d&0x3f))
    return out,lab,end

# ---------------------------------------------------------------- Parser
class Parser:
    def __init__(s,text):
        s.t=[];p=0;line=1
        while True:
            m=TOK.match(text,p)
            if not m:
                if text[p:].strip()=='' : break
                raise Err('Zeile %d: Zeichen %r'%(text.count('\n',0,p)+1,text[p:p+20]))
            ln=text.count('\n',0,m.end())+1; p=m.end()
            c,n,i,st,ch,o=m.groups()
            if c: continue
            if n: s.t.append(('n',int(n,0),ln))
            elif i: s.t.append(('i',i,ln))
            elif st: s.t.append(('s',unesc(st[1:-1]),ln))
            elif ch: s.t.append(('n',unesc(ch[1:-1])[0],ln))
            else: s.t.append(('o',o,ln))
        s.t.append(('e',None,0)); s.p=0
        s.const={}; s.glob={}; s.func={}; s.imp={}; s.exports=[]
    def err(s,m): raise Err('Zeile(erweitert) %d: %s, bei %r'%(s.t[s.p][2],m,s.t[s.p][1]))
    def nx(s): s.p+=1; return s.t[s.p-1]
    def isop(s,v): return s.t[s.p][0] in 'oi' and s.t[s.p][1]==v
    def acc(s,v):
        if s.isop(v): s.p+=1; return True
    def exp(s,v):
        if not s.acc(v): s.err('%r erwartet'%v)
    def ident(s):
        t=s.nx()
        if t[0]!='i': s.p-=1; s.err('Name erwartet')
        return t[1]
    def cexpr(s):
        e=fold(s.ternary(),s)
        if e[0]!='num': s.err('Konstante erwartet')
        return e[1]
    def program(s):
        while s.t[s.p][0]!='e':
            if s.acc('const'):
                while True:
                    n=s.ident(); s.exp('='); s.const[n]=s.cexpr()
                    if not s.acc(','): break
                s.exp(';')
            elif s.acc('export'):
                while True:
                    s.exports.append(s.ident())
                    if not s.acc(','): break
                s.exp(';')
            elif s.acc('import'):
                n=s.cexpr(); f=s.ident(); s.exp('('); a=s.cexpr(); s.exp(')'); s.exp(';'); s.imp[f]=(n,a)
            elif s.acc('interrupt'):
                n=s.ident(); s.func[n]=dict(name=n,params=[],locals=[],body=s.block(),irq=True)
            elif s.acc('int'):
                n=s.ident()
                if n in s.func or n in s.glob: s.err('doppelt: '+n)
                if s.acc('('):
                    ps=[]
                    while not s.acc(')'):
                        s.exp('int'); ps.append(s.ident()); s.acc(',')
                    s.locals=[]
                    b=s.block()
                    s.func[n]=dict(name=n,params=ps,locals=s.locals,body=b,irq=False)
                else:
                    while True:
                        s.vardef(n,s.glob)
                        if not s.acc(','): break
                        n=s.ident()
                    s.exp(';')
            else: s.err('Deklaration erwartet')
    def vardef(s,n,where):
        if s.acc('['):
            size=None if s.isop(']') else s.cexpr(); s.exp(']'); init=None
            if s.acc('='):
                if s.t[s.p][0]=='s': init=[('num',w) for w in pack(s.nx()[1])]
                else:
                    s.exp('{'); init=[]
                    while not s.acc('}'):
                        e=fold(s.ternary(),s)
                        init.append(e); s.acc(',')
            where[n]=('arr',size if size is not None else len(init),init)
        else:
            init=None
            if s.acc('='): init=s.cexpr()
            where[n]=('var',1,init)
    def block(s):
        s.exp('{'); r=[]
        while not s.acc('}'): r.append(s.stmt())
        return ('block',r)
    def stmt(s):
        ln=s.t[s.p][2]
        if s.isop('{'): return s.block()
        if s.acc(';'): return ('block',[])
        if s.acc('int'):
            r=[]
            while True:
                n=s.ident()
                if s.acc('['):
                    s.locals.append((n,s.cexpr())); s.exp(']')
                else:
                    s.locals.append((n,0))
                    if s.acc('='): r.append(('expr',('set','=',('id',n),s.ternary())))
                if not s.acc(','): break
            s.exp(';'); return ('block',r)
        if s.acc('if'):
            s.exp('('); c=s.expr(); s.exp(')'); a=s.stmt(); b=None
            if s.acc('else'): b=s.stmt()
            return ('if',c,a,b)
        if s.acc('while'):
            s.exp('('); c=s.expr(); s.exp(')'); return ('for',None,c,None,s.stmt())
        if s.acc('do'):
            b=s.stmt(); s.exp('while'); s.exp('('); c=s.expr(); s.exp(')'); s.exp(';'); return ('do',b,c)
        if s.acc('for'):
            s.exp('('); a=None if s.isop(';') else s.expr(); s.exp(';')
            c=None if s.isop(';') else s.expr(); s.exp(';')
            i=None if s.isop(')') else s.expr(); s.exp(')'); return ('for',a,c,i,s.stmt())
        if s.acc('switch'):
            s.exp('('); e=s.expr(); s.exp(')'); s.exp('{'); r=[]
            while not s.acc('}'):
                if s.acc('case'): r.append(('case',s.cexpr())); s.exp(':')
                elif s.acc('default'): r.append(('default',)); s.exp(':')
                else: r.append(s.stmt())
            return ('switch',e,r)
        if s.acc('break'): s.exp(';'); return ('break',)
        if s.acc('continue'): s.exp(';'); return ('continue',)
        if s.acc('return'):
            e=None if s.isop(';') else s.expr(); s.exp(';'); return ('return',e)
        if s.acc('asm'):
            s.exp('{'); lines=[];cur=[];cl=None
            while not s.acc('}'):
                t=s.nx()
                if t[1]==';' : 
                    if cur: lines.append(cur)
                    cur=[];cl=None;continue
                if cl is not None and t[2]!=cl:
                    lines.append(cur);cur=[]
                cl=t[2]; cur.append(t)
            if cur: lines.append(cur)
            return ('asm',lines)
        e=s.expr(); s.exp(';'); return ('expr',e)
    def expr(s):
        e=s.assign()
        while s.acc(','): e=('comma',e,s.assign())
        return e
    def assign(s):
        l=s.ternary()
        t=s.t[s.p]
        if t[0]=='o' and t[1] in('=','+=','-=','*=','/=','%=','&=','|=','^=','<<=','>>='):
            s.p+=1; return ('set',t[1],l,s.assign())
        return l
    def ternary(s):
        c=s.binary(0)
        if s.acc('?'):
            a=s.assign(); s.exp(':'); return ('?',c,a,s.ternary())
        return c
    LV=[('||',),('&&',),('|',),('^',),('&',),('==','!='),('<','>','<=','>='),('<<','>>'),('+','-'),('*','/','%')]
    def binary(s,l):
        if l==len(s.LV): return s.unary()
        e=s.binary(l+1)
        while s.t[s.p][0]=='o' and s.t[s.p][1] in s.LV[l]:
            o=s.nx()[1]; e=('bin',o,e,s.binary(l+1))
        return e
    def unary(s):
        for o in('-','~','!','*','&'):
            if s.t[s.p][0]=='o' and s.t[s.p][1]==o: s.p+=1; return ('un',o,s.unary())
        for o in('++','--'):
            if s.acc(o): return ('set',o[0]+'=',s.unary(),('num',1))
        e=s.prim()
        while True:
            if s.acc('['): i=s.expr(); s.exp(']'); e=('un','*',('bin','+',e,i))
            elif s.acc('('):
                a=[]
                while not s.acc(')'): a.append(s.assign()); s.acc(',')
                if e[0]!='id': s.err('Aufruf')
                e=('call',e[1],a)
            elif s.acc('++'): e=('post','+',e)
            elif s.acc('--'): e=('post','-',e)
            else: return e
    def prim(s):
        t=s.nx()
        if t[0]=='n': return ('num',t[1]&0xffff)
        if t[0]=='s': return ('str',tuple(t[1]))
        if t[0]=='i':
            if t[1] in s.const: return ('num',s.const[t[1]]&0xffff)
            return ('id',t[1])
        if t[1]=='(':
            e=s.expr(); s.exp(')'); return e
        s.p-=1; s.err('Ausdruck erwartet')

def fold(e,ps=None):
    k=e[0]
    if k=='bin':
        a=fold(e[2]);b=fold(e[3]);o=e[1]
        if a[0]=='num' and b[0]=='num':
            x,y=a[1],b[1]
            f={'+':lambda:x+y,'-':lambda:x-y,'*':lambda:x*y,'/':lambda:x//y,'%':lambda:x%y,'&':lambda:x&y,'|':lambda:x|y,'^':lambda:x^y,
              '<<':lambda:x<<y,'>>':lambda:x>>y,'==':lambda:int(x==y),'!=':lambda:int(x!=y),'<':lambda:int(x<y),'>':lambda:int(x>y),
              '<=':lambda:int(x<=y),'>=':lambda:int(x>=y),'&&':lambda:int(bool(x and y)),'||':lambda:int(bool(x or y))}[o]
            return ('num',f()&0xffff)
        if o=='+' and a[0]=='num': a,b=b,a
        if o=='-' and b[0]=='num': o='+'; b=('num',-b[1]&0xffff)
        if o=='+' and b[0]=='num':
            if b[1]==0: return a
            if a[0]=='bin' and a[1]=='+' and a[3][0]=='num': return fold(('bin','+',a[2],('num',a[3][1]+b[1]&0xffff)))
        if o=='*' and a[0]=='num': a,b=b,a
        return ('bin',o,a,b)
    if k=='un':
        a=fold(e[2])
        if a[0]=='num' and e[1] in '-~!': return ('num',{'-':-a[1],'~':~a[1],'!':int(not a[1])}[e[1]]&0xffff)
        if e[1]=='*' and a[0]=='un' and a[1]=='&': return a[2]
        return ('un',e[1],a)
    if k=='set': return ('set',e[1],fold(e[2]),fold(e[3]))
    if k=='post': return ('post',e[1],fold(e[2]))
    if k=='?':
        c=fold(e[1])
        if c[0]=='num': return fold(e[2] if c[1] else e[3])
        return ('?',c,fold(e[2]),fold(e[3]))
    if k=='comma': return ('comma',fold(e[1]),fold(e[2]))
    if k=='call': return ('call',e[1],[fold(x) for x in e[2]])
    return e

BUILTIN={'in','out','ldb','stb','neg','callp'}
def hascall(e):
    if e[0]=='call':
        if e[1] not in BUILTIN or e[1]=='callp': return True
    return any(hascall(x) for x in e if isinstance(x,tuple) and x and isinstance(x[0],str)) or (e[0]=='call' and any(hascall(x) for x in e[2]))

RUNTIME='''
__mul:  STA __t0 ; STB __t1 ; CLA ; STA __t2 ; 
m1: LDB __t1 ; SZB m9 ; SLB m2 ; LDA __t2 ; ADA __t0 ; STA __t2 ;
m2: LDB __t1 ; SBR 1 ; STB __t1 ; LDA __t0 ; SAL 1 ; STA __t0 ; JMP m1 ;
m9: LDA __t2 ; RET 1 ;
__div:  STA __t0 ; STB __t1 ; CLA ; STA __t2 ; LDB =-16 ; STB __t3 ;
d1: LDA __t0 ; LDB __t2 ; SBL 1 ; SAP d2 ; IOR_B1 ;
d2: SAL 1 ; STA __t0 ; STB __t2 ; LDA __t1 ; TCA ; SEC d3,C ;
d3: ADA __t2 ; SEC d4,C ; STA __t2 ; ISZ __t0 ; NOP ;
d4: ISZ __t3 ; JMP d1 ; LDA __t0 ; LDB __t2 ; RET 1 ;
__mod: JSM __div ; LDA B ; RET 1 ;
__ldb: RLB l1 ; SBR 1 ; ADA B ; LDA A,I ; SAR 8 ; RET 1 ;
l1: SBR 1 ; ADA B ; LDA A,I ; AND =255 ; RET 1 ;
__stb: STA __t0 ; SBR 1 ; ADB __t1 ; LDA __t2 ; AND =255 ; STA __t2 ; LDA __t0 ; SLA s1 ;
 LDA B,I ; AND =0xff00 ; IOR __t2 ; STA B,I ; RET 1 ;
s1: LDA __t2 ; SAL 8 ; STA __t2 ; LDA B,I ; AND =255 ; IOR __t2 ; STA B,I ; RET 1 ;
__shl: SZB h1 ; TCB ; ADB =1 ;
h0: SAL 1 ; RIB h0 ;
h1: RET 1 ;
__shr: SZB r1 ; TCB ; ADB =1 ;
r0: SAR 1 ; RIB r0 ;
r1: RET 1 ;
'''
class Gen:
    def __init__(s,ps,org,vlo,vhi,startup):
        s.ps=ps; s.org=org; s.vlo=vlo; s.vhi=vhi; s.a=Asm(); s.n=0; s.strs={}; s.vaddr={}; s.bss=[]; s.startup=startup
        s.calls={}; s.data=[]; s.rt=set()
    def lab(s): s.n+=1; return '.%d'%s.n
    def put(s,*x):
        it=s.a.it
        if x[0]=='M' and x[1]=='LDA' and it and it[-1]==('M','STA',x[2]) and x[2][2]==0: return
        it.append(x)
    # --- Variablen
    def lookup(s,n):
        f=s.f
        if f:
            k=f['name']+'.'+n
            if k in s.kind: return k
        if n in s.kind: return n
        return None
    def lit(s,v):
        v&=0xffff
        if v in ROMC: return ('M',ROMC[v],0)
        return ('L',(None,v),0)
    def var(s,k): # skalare Variable
        return ('V',k,0)
    def simple(s,e):
        if e[0]=='num': return s.lit(e[1])
        if e[0]=='str': return ('L',(s.string(e[1]),0),0)
        if e[0]=='id':
            k=s.lookup(e[1])
            if k is None:
                if e[1] in s.ps.func: return ('L',(e[1],0),0)
                raise Err('%s: unbekannt: %s'%(s.f and s.f['name'],e[1]))
            if s.kind[k]=='var': return ('V',k,0)
            return ('L',(k,0),0)
        if e[0]=='un' and e[1]=='&' and e[2][0]=='id':
            k=s.lookup(e[2][1])
            if k is None: return s.simple(e[2])
            s.addrof.add(k); return ('L',(k,0),0)
        if e[0]=='un' and e[1]=='*':
            a=e[2]
            if a[0]=='id':
                k=s.lookup(a[1])
                if k and s.kind[k]=='var': return ('V',k,1)
                if k: return ('L',(k,0),1)
            if a[0]=='num': return ('L',(None,a[1]),1)
            if a[0]=='bin' and a[1]=='+' and a[3][0]=='num' and a[2][0]=='id':
                k=s.lookup(a[2][1])
                if k and s.kind[k]=='arr': return ('L',(k,a[3][1]),1)
        if e[0]=='bin' and e[1]=='+' and e[3][0]=='num' and e[2][0]=='id':
            k=s.lookup(e[2][1])
            if k and s.kind[k]=='arr': return ('L',(k,e[3][1]),0)
        return None
    def string(s,t):
        if t not in s.strs: s.strs[t]='"%d'%len(s.strs)
        return s.strs[t]
    def tmp(s):
        k='%s.%%%d'%(s.f['name'],s.tn); s.tn+=1
        if k not in s.kind: s.kind[k]='var'; s.frame.append(k)
        return ('V',k,0)
    def rel(s,mark): s.tn=mark
    def op(s,o,m): s.put('M',o,m)
    def fixop(s,n,k=None):
        s.put('W',FIX[n] if k is None else SHIFT[n]|(k-1))
    # --- Ausdruecke -> A
    def gen(s,e):
        k=e[0]; m=s.simple(e)
        if m: s.op('LDA',m); return
        mark=s.tn
        if k=='un':
            o=e[1]
            if o=='*': s.gen(e[2]); s.op('LDA',('M',0,1))
            elif o=='-': s.gen(e[2]); s.fixop('TCA')
            elif o=='~': s.gen(e[2]); s.fixop('CMA')
            elif o=='!': s.boolval(e)
            elif o=='&' and e[2][0]=='un' and e[2][1]=='*': s.gen(e[2][2])
            else: raise Err('unaer '+o)
        elif k=='bin': s.binop(e[1],e[2],e[3])
        elif k=='set': s.assign(e,True)
        elif k=='post':
            m=s.lval(e[2]); s.op('LDA',m); s.op('ISZ' if e[1]=='+' else 'DSZ',m); s.fixop('NOP')
        elif k=='comma': s.effect(e[1]); s.gen(e[2])
        elif k=='?':
            l1,l2=s.lab(),s.lab(); s.cond(e[1],l1,False); s.gen(e[2]); s.put('J',l2); s.put('L',l1); s.gen(e[3]); s.put('L',l2)
        elif k=='call': s.call(e)
        else: raise Err('Ausdruck '+repr(e))
        s.rel(mark)
    def boolval(s,e):
        l1,l2=s.lab(),s.lab(); s.cond(e,l1,False); s.op('LDA',s.lit(1)); s.put('J',l2); s.put('L',l1); s.op('LDA',s.lit(0)); s.put('L',l2)
    def two(s,l,r,comm):
        """liefert Operand fuer r und laedt l nach A"""
        m=s.simple(r)
        if m: s.gen(l); return m
        if comm:
            m=s.simple(l)
            if m: s.gen(r); return m
        s.gen(r); t=s.tmp(); s.op('STA',t); s.gen(l); return t
    def toB(s,l,r): # l -> A, r -> B
        m=s.two(l,r,False); s.op('LDB',m)
    def binop(s,o,l,r):
        if o in('==','!=','<','>','<=','>=','&&','||'): return s.boolval(('bin',o,l,r))
        if o in '+&|': m=s.two(l,r,True); s.op({'+':'ADA','&':'AND','|':'IOR'}[o],m); return
        if o=='-':
            m=s.simple(l)
            if m: s.gen(r); s.fixop('TCA'); s.op('ADA',m); return
            s.toB(l,r); s.fixop('TCB'); s.op('ADA',('M',1,0)); return
        if o=='^':
            m=s.two(l,r,True)
            t=s.tmp(); s.op('LDB',('M',0,0)); s.op('AND',m); s.fixop('TCA'); s.op('STA',t); s.op('LDA',('M',1,0)); s.op('IOR',m); s.op('ADA',t); return
        if r[0]=='num':
            n=r[1]; p=n.bit_length()-1; pw=n and n==1<<p
            if o in('<<','>>'):
                s.gen(l)
                if n: s.fixop('SAL' if o=='<<' else 'SAR',min(n,16))
                return
            if pw and o in '*/':
                s.gen(l)
                if p: s.fixop('SAL' if o=='*' else 'SAR',p)
                return
            if pw and o=='%': return s.binop('&',l,('num',n-1))
        s.toB(l,r); s.rtcall({'*':'__mul','/':'__div','%':'__mod','<<':'__shl','>>':'__shr'}[o])
    def rtcall(s,n): s.rt.add(n); s.put('C',n)
    def lval(s,e):
        m=s.simple(e)
        if m and (e[0]=='un' or m[0]=='V'): return m
        if e[0]=='un' and e[1]=='*': s.gen(e[2]); t=s.tmp(); s.op('STA',t); return ('V',t[1],1)
        raise Err('%s: kein L-Wert %r'%(s.f['name'],e))
    def assign(s,e,want):
        _,o,l,r=e
        if o!='=':
            o=o[:-1]; m=s.simple(l)
            if not want and o in '+-' and r==('num',1): m=m or s.lval(l); s.op('ISZ' if o=='+' else 'DSZ',m); s.fixop('NOP'); return
            if m is None:
                m=s.lval(l); l=('mem',m)
            s.binop2(o,l,r); s.op('STA',m); return
        m=s.simple(l)
        if m:
            s.lval(l); s.gen(r); s.op('STA',m); return
        if l[0]!='un' or l[1]!='*': raise Err('%s: Zuweisung an %r'%(s.f['name'],l))
        v=s.simple(r)
        if v is None: s.gen(r); v=s.tmp(); s.op('STA',v)
        s.gen(l[2]); s.op('STB_A',None) if 0 else s.op('STA',('M',1,0)); s.op('LDA',v); s.op('STA',('M',1,1))
    def binop2(s,o,l,r):
        if l[0]=='mem':
            m=l[1]; old=s.simple; s.simple=lambda x:m if x is l else old(x)
            try: s.binop(o,l,r)
            finally: del s.simple
        else: s.binop(o,l,r)
    def effect(s,e):
        mark=s.tn
        if e[0]=='set': s.assign(e,False)
        elif e[0]=='post': s.op('ISZ' if e[1]=='+' else 'DSZ',s.lval(e[2])); s.fixop('NOP')
        elif e[0]=='comma': s.effect(e[1]); s.effect(e[2])
        else: s.gen(e)
        s.rel(mark)
    def call(s,e):
        n,a=e[1],e[2]
        if n=='in':
            s.op('LDB',s.lit(a[0][1])); s.op('STB',('M',9,0)); s.op('LDA',('M',4+a[1][1],0)); return
        if n=='out':
            s.gen(a[2]); s.op('LDB',s.lit(a[0][1])); s.op('STB',('M',9,0)); s.op('STA',('M',4+a[1][1],0)); return
        if n=='ldb': s.toB(a[0],a[1]); s.rtcall('__ldb'); return
        if n=='stb':
            m=[s.simple(x) for x in a]
            for i in range(3):
                if m[i] is None: s.gen(a[i]); m[i]=s.tmp(); s.op('STA',m[i])
            s.op('LDA',m[2]); s.op('STA',('V','__t2',0)); s.op('LDA',m[0]); s.op('STA',('V','__t1',0))
            s.op('LDA',m[1]); s.op('LDB',('M',0,0)); s.rtcall('__stb'); return
        if n=='callp':
            m=s.simple(a[0])
            if m is None: s.gen(a[0]); m=s.tmp(); s.op('STA',m)
            if m[0]!='V': raise Err('callp braucht Variable')
            if len(a)>1: s.gen(a[1])
            s.calls[s.f['name']].update(s.ps.exports)  # Programme rufen Systemfunktionen auf
            s.op('JSM',('V',m[1],1)); return
        if n in s.ps.imp:
            num,cnt=s.ps.imp[n]
            if len(a)!=cnt: raise Err('%s: %d Argumente erwartet'%(n,cnt))
            dst=[('V','__sa0',0),('V','__sa1',0)]+[('M',SYSARG+i,0) for i in range(6)]
            tgt=('M',SYSTAB+num,1)
        elif n in s.ps.func:
            f=s.ps.func[n]
            if len(a)!=len(f['params']): raise Err('%s ruft %s: %d Argumente erwartet'%(s.f['name'],n,len(f['params'])))
            s.calls[s.f['name']].add(n); dst=[('V',n+'.'+p,0) for p in f['params']]; tgt=None
        else: raise Err('%s: unbekannte Funktion %s'%(s.f['name'],n))
        val=[None]*len(a); hc=[i for i in range(len(a)) if hascall(a[i])]
        for i in hc[:-1]: s.gen(a[i]); val[i]=s.tmp(); s.op('STA',val[i])
        order=hc[-1:]+[i for i in range(len(a)) if i not in hc]+hc[:-1]
        if tgt and len(a)>1: # A/B-Konvention: Argumente ab 2 zuerst ablegen
            pass
        for i in order:
            if tgt and len(a)==1: s.gen(a[0]); break
            if val[i]: s.op('LDA',val[i])
            else: s.gen(a[i])
            s.op('STA',dst[i])
        if tgt:
            if len(a)>1: s.op('LDB',dst[1]); s.op('LDA',dst[0])
            s.op('JSM',tgt)
        else: s.put('C',n)
    # --- Bedingungen: springe nach L wenn e==sense
    def cond(s,e,L,sense):
        mark=s.tn; k=e[0]
        if k=='num':
            if bool(e[1])==sense: s.put('J',L)
        elif k=='un' and e[1]=='!': s.cond(e[2],L,not sense)
        elif k=='bin' and e[1] in('&&','||'):
            if (e[1]=='&&')==sense:
                x=s.lab(); s.cond(e[2],x,not sense); s.cond(e[3],L,sense); s.put('L',x)
            else: s.cond(e[2],L,sense); s.cond(e[3],L,sense)
        elif k=='bin' and e[1] in('==','!='):
            eq=(e[1]=='==')==sense
            a,b=e[2],e[3]
            if a==('num',0): a,b=b,a
            if b==('num',0): s.gen(a); s.put('S','SZA' if eq else 'RZA',L)
            else:
                m=s.two(a,b,True); s.op('CPA',m)
                if eq: s.put('J',L)
                else:
                    x=s.lab(); s.put('J',x); s.put('J',L); s.put('L',x)
        elif k=='bin' and e[1] in('<','>','<=','>='):
            o,a,b=e[1:]
            if o in('>','<='): a,b=b,a
            # a<b  <=>  Uebertrag(~a + b);  o in (>=,<=) negiert
            if o in('>=','<='): sense=not sense
            mb=s.simple(b)
            if mb: s.gen(a); s.fixop('CMA'); s.put('W',SKIP['SEC']|0x80|1); s.op('ADA',mb)
            else:
                ma=s.simple(a)
                if ma: s.gen(b); s.op('LDB',ma)
                else: s.gen(a); t=s.tmp(); s.op('STA',t); s.gen(b); s.op('LDB',t)
                s.fixop('CMB'); s.put('W',SKIP['SEC']|0x80|1); s.op('ADA',('M',1,0))
            s.put('S','SES' if sense else 'SEC',L)
        elif k=='call' and e[1]=='neg': s.gen(e[2][0]); s.put('S','SAM' if sense else 'SAP',L)
        elif k=='bin' and e[1]=='&' and e[3]==('num',0x8000): s.gen(e[2]); s.put('S','SAM' if sense else 'SAP',L)
        else: s.gen(e); s.put('S','RZA' if sense else 'SZA',L)
        s.rel(mark)
    # --- Anweisungen
    def stmt(s,t,br=None,co=None):
        k=t[0]
        if k=='block':
            for x in t[1]: s.stmt(x,br,co)
            return
        s.put('P')
        if k=='expr': s.effect(fold(t[1]))
        elif k=='if':
            l1=s.lab(); c=fold(t[1])
            if t[2]==('break',) and t[3] is None: s.cond(c,br,True); return
            if t[2]==('continue',) and t[3] is None: s.cond(c,co,True); return
            s.cond(c,l1,False); s.stmt(t[2],br,co)
            if t[3]: l2=s.lab(); s.put('J',l2); s.put('B'); s.put('L',l1); s.stmt(t[3],br,co); s.put('L',l2)
            else: s.put('L',l1)
        elif k=='for':
            top,nx,end=s.lab(),s.lab(),s.lab()
            if t[1]: s.effect(fold(t[1]))
            s.put('L',top)
            if t[2]: s.cond(fold(t[2]),end,False)
            s.stmt(t[4],end,nx); s.put('L',nx)
            if t[3]: s.effect(fold(t[3]))
            s.put('J',top); s.put('B'); s.put('L',end)
        elif k=='do':
            top,nx,end=s.lab(),s.lab(),s.lab(); s.put('L',top); s.stmt(t[1],end,nx); s.put('L',nx); s.cond(fold(t[2]),top,True); s.put('L',end)
        elif k=='switch':
            end=s.lab(); s.gen(fold(t[1])); labs=[]; dflt=end
            for x in t[2]:
                if x[0]=='case': l=s.lab(); labs.append(l); s.op('CPA',s.lit(x[1])); s.put('J',l)
                elif x[0]=='default': dflt=s.lab(); labs.append(dflt)
            s.put('J',dflt); s.put('B'); i=0
            for x in t[2]:
                if x[0] in('case','default'): s.put('L',labs[i]); i+=1
                else: s.stmt(x,end,co)
            s.put('L',end)
        elif k=='break': s.put('J',br); s.put('B')
        elif k=='continue': s.put('J',co); s.put('B')
        elif k=='return':
            if t[1]: s.gen(fold(t[1]))
            s.put('W',0xF081); s.put('B')
        elif k=='asm': s.asm([[ (y[0],y[1]) for y in l] for l in t[1]])
        else: raise Err(k)
    def asm(s,lines):
        pre='%s@%d:'%(s.f['name'] if s.f else '',s.n); s.n+=1
        def L(n): return n if n in s.ps.func or n.startswith('__') else pre+n
        for l in lines:
            l=list(l)
            while len(l)>1 and l[1]==('o',':'):
                s.put('L',L(l[0][1])); l=l[2:]
            if not l: continue
            op=l[0][1]; a=l[1:]; opt=set()
            while len(a)>=2 and a[-2]==('o',',') : opt.add(a[-1][1]); a=a[:-2]
            def num(x):
                sg=1
                if x and x[0]==('o','-'): sg=-1; x=x[1:]
                v=x[0][1] if x[0][0]=='n' else s.ps.const[x[0][1]]
                return sg*v&0xffff
            if op=='IOR_B1': s.op('ADB',s.lit(1)); continue
            if op=='WORD': s.put('W',num(a))
            elif op=='BARRIER': s.put('B')
            elif op in FIX: s.put('W',FIX[op])
            elif op in SHIFT: s.put('W',SHIFT[op]|(num(a)-1))
            elif op in STACK: s.put('W',STACK[op]|REG[a[0][1]]|(0x80 if 'D' in opt else 0))
            elif op=='RET':
                s.put('W',0xF080|(num(a)&63)|(0x40 if 'P' in opt else 0)); s.put('B')
            elif op in SKIP:
                if opt: # nur Nahsprung
                    s.put('X',op,L(a[0][1]),0xC0 if 'S' in opt else 0x80)
                else: s.put('S',op,L(a[0][1]))
            elif op in MEMOP:
                ind=1 if 'I' in opt else 0; x=a[0]
                if x==('o','='):
                    if a[1][0]=='i' and a[1][1] not in s.ps.const:
                        n=a[1][1]; k=s.lookup(n) or n
                        if k in s.kind: s.addrof.add(k)
                        s.op(op,('L',(k,0),ind))
                    else:
                        m=s.lit(num(a[1:])); s.op(op,(m[0],m[1],ind))
                elif x[0]=='n' or x[1] in s.ps.const: s.op(op,('M',num(a),ind))
                elif x[1] in REG: s.op(op,('M',REG[x[1]],ind))
                elif s.lookup(x[1]): s.op(op,('V',s.lookup(x[1]),ind))
                elif op=='JMP' and not ind: s.put('J',L(x[1])); 
                elif op=='JSM' and not ind:
                    if x[1] in s.ps.func: s.calls[s.f['name']].add(x[1])
                    s.put('C',L(x[1]))
                else: s.op(op,('A',L(x[1]),ind))
            else: raise Err('asm: '+op)
    # --- Gesamtprogramm
    def build(s,entry):
        ps=s.ps; s.kind={}; s.addrof=set(); s.f=None; s.frames={}
        glob=['__t0','__t1','__t2','__t3','__sa0','__sa1']
        for g in glob: s.kind[g]='var'
        for n,(k,size,init) in ps.glob.items():
            s.kind[n]=k
            if k=='var': glob.append(n)
        for n,f in ps.func.items():
            fr=[]
            for p in f['params']: s.kind[n+'.'+p]='var'; fr.append(n+'.'+p)
            for l,sz in f['locals']:
                k=n+'.'+l; s.kind[k]='arr' if sz else 'var'
                if sz: s.bss.append((k,sz))
                elif k not in fr: fr.append(k)
            s.frames[n]=fr
        code={}
        for n,f in ps.func.items():
            s.f=f; s.frame=s.frames[n]; s.tn=0; s.calls[n]=set(); s.a=Asm(); s.put('L',n)
            s.stmt(f['body'])
            if s.a.it[-1][0]!='B' and not f['irq']: s.put('W',0xF081)
            if s.a.it[-1][0]=='B': s.a.it.pop()
            s.put('B','end'); code[n]=s.a.it
        # erreichbar?
        reach=set(); st=[entry]+[n for n,f in ps.func.items() if f['irq']]+ps.exports
        lit_used=set()
        def refs(n):
            for t in code[n]:
                for x in t:
                    if isinstance(x,tuple) and len(x)==3 and x[0]=='L' and x[1][0] in ps.func: yield x[1][0]
        for n in ps.glob:
            if ps.glob[n][2] and ps.glob[n][0]=='arr': st+= [x[1] for x in ps.glob[n][2] if x[0]=='id' and x[1] in ps.func]
        while st:
            n=st.pop()
            if n in reach: continue
            reach.add(n); st+=list(s.calls[n])+list(refs(n))
        s.unused=[n for n in ps.func if n not in reach]
        # Ueberlagerung
        depth={}; vis=set()
        def size(n):
            if n in vis: raise Err('Rekursion ueber '+n)
            if n in depth: return depth[n]
            vis.add(n); depth[n]=max([size(c)+len(s.frames[c]) for c in s.calls[n]] or [0]); vis.discard(n); return depth[n]
        # Rahmen von unten: Blattfunktionen bei 0
        mainmax=irqmax=0; irqset=set()
        def mark(n):
            if n in irqset: return
            irqset.add(n)
            for c in s.calls[n]: mark(c)
        for n in reach:
            if ps.func[n]['irq']: mark(n)
        # Funktionen, die per Zeiger benutzt werden, bekommen eigenen Platz
        ptr=set(x for n in reach for x in refs(n) if not ps.func[x]['irq'])
        for n in ps.glob:
            if ps.glob[n][2] and ps.glob[n][0]=='arr': ptr|= {x[1] for x in ps.glob[n][2] if x[0]=='id' and x[1] in ps.func}
        order=sorted(glob,key=lambda g:0); s.where={}
        cur=s.vlo; spill=[]
        def place(k):
            nonlocal cur
            if cur<s.vhi: s.where[k]=cur; cur+=1
            else: spill.append(k)
        for g in order: place(g)
        off={}
        for n in reach: off[n]=size(n)
        def region(fs):
            nonlocal cur
            top=max([off[n]+len(s.frames[n]) for n in fs] or [0]); b=cur
            for n in fs:
                for i,k in enumerate(s.frames[n]):
                    a=b+off[n]+i
                    if a<s.vhi: s.where[k]=a
                    else: spill.append(k)
            cur=min(s.vhi,b+top); return top
        region([n for n in reach if n in irqset])
        fs=[n for n in reach if n not in irqset]
        tops=region(fs)
        # Startcode
        s.f=dict(name='__start'); s.kind['__start']='x'; s.calls['__start']=set(); s.frame=[]; s.tn=0; s.a=Asm()
        s.put('L','__start')
        if s.startup=='kernel': s.asm(lex('LDA =__stack ; STA R'))
        s.asm(lex('LDB =%d ; CLA ; z1: STA B,I ; ADB =1 ; CPB =%d ; JMP z2 ; JMP z1 ; z2: LDB =__bss ; z3: CPB =__bssend ; JMP z4 ; STA B,I ; ADB =1 ; JMP z3 ; z4: NOP'%(s.vlo,cur)))
        for g,(k,sz,init) in ps.glob.items():
            if k=='var' and init: s.op('LDA',s.lit(init)); s.op('STA',('V',g,0))
        for i,x in enumerate(ps.exports):
            s.op('LDA',('L',('$'+x,0),0)); s.op('STA',('M',SYSTAB+i,0))
        s.put('J',entry); s.put('B'); start=s.a.it
        if s.startup=='kernel':
            # Verschieber: laeuft an der Ladeadresse (alles PC-relativ), kopiert absteigend und springt zum Kernel
            s.a=Asm(); s.put('L','__relocf'); s.asm(lex('CLA')); s.put('J','__relocc'); s.put('L','__reloc'); s.asm(lex('CLA ; CMA')); s.put('L','__relocc'); s.op('STA',('M',BOOTF,0)); s.asm(lex('DIR')); s.op('LDA',('L',('__loadend',0),0)); s.op('STA',('M',0xF,0)); s.op('LDA',('L',('__codeend',0),0)); s.op('STA',('M',0xE,0))
            s.op('LDB',('L',('__codelen',0),0)); s.asm(lex('TCB ; ADB =1 ; q1: WWD A,D ; PWC A,D ; RIB q1')); s.op('JMP',('L',('__start',0),1)); s.put('B')
            start=s.a.it+start
        s.a=Asm()
        for x in ps.exports:
            s.put('L','$'+x); p=ps.func[x]['params']
            for i,q in enumerate(p):
                if i==1: s.op('STB',('V',x+'.'+q,0))
                else:
                    if i>1: s.op('LDA',('M',SYSARG+i-2,0))
                    s.op('STA',('V',x+'.'+q,0))
            s.put('J',x); s.put('B')
        stubs=s.a.it
        s.a=Asm(); s.f=None; r=lex(RUNTIME); s.f=dict(name='__rt'); s.calls['__rt']=set(); s.asm(r); s.put('B'); rt=s.a.it
        items=start+rt+stubs
        head=[]
        if s.startup=='kernel': head=[('L','keymap')]+[('W',v[1]) for v in ps.glob['keymap'][2]]+[('B',)]
        items=head+items
        for n in ps.func:
            if n in reach: items+=code[n]
        # Daten
        for g,(k,sz,init) in ps.glob.items():
            if k!='arr' or (g=='keymap' and s.startup=='kernel'): continue
            if init is None: s.bss.append((g,sz)); continue
            items.append(('L',g))
            for i in range(sz):
                v=init[i] if i<len(init) else ('num',0)
                if v[0]=='num': items.append(('W',v[1]))
                elif v[0]=='str': items.append(('D',(s.string(v[1]),0)))
                elif v[0]=='id': items.append(('D',(v[1],0)))
                else: raise Err('Initialisierung '+g)
            items.append(('B',))
        for t,l in s.strs.items():
            items.append(('L',l)); items+= [('W',w) for w in pack(t)]
        items.append(('B',))
        # Variablen einsetzen
        out=[]
        for t in items:
            if t[0]=='M' and t[2][0]=='V':
                _,k,ind=t[2]
                if k in s.where: t=('M',t[1],('M',s.where[k],ind))
                elif not ind: t=('M',t[1],('L',(k,0),1))
                else: # ausgelagerter Zeiger: ueber W-Register-freien Weg
                    if t[1] in('LDA',): out.append(('M','LDA',('L',(k,0),1))); t=('M','LDA',('M',0,1))
                    elif t[1]=='STA': out.append(('M','LDB',('L',(k,0),1))); t=('M','STA',('M',1,1))
                    else: out.append(('M','LDB',('L',(k,0),1))); t=('M',t[1],('M',1,1))
            elif t[0]=='X':
                out.append(('S',t[1],t[2],t[3])); continue
            out.append(t)
        sp=[(k,1) for k in spill]
        bss=[(k,z) for k,z in s.bss if '.' not in k or k.split('.')[0] in reach]+sp
        if s.startup=='kernel': bss.append(('__stack',64))
        def resolve(n,end):
            if n in s.where: return s.where[n]
            a=end
            if n=='__bss': return end
            if n=='__codeend': return end
            if n=='__codelen': return end-s.org
            if n=='__loadend': return KLOAD+end-s.org-1
            for k,z in bss:
                if k==n: return a
                a+=z
            if n=='__bssend': return a
            raise Err('Symbol '+n)
        # Zusatzbits der Skips
        words,lab,end=assemble_ext(out,s.org,resolve)
        s.end=resolve('__bssend',end); s.lab=lab; s.codeend=end; s.spill=spill; s.used=cur-s.vlo; s.tops=tops
        s.sym={**{k:v for k,v in lab.items() if k[0] not in '."$'},**s.where,**{k:resolve(k,end) for k,_ in bss}}
        return words
def assemble_ext(items,base,resolve):
    words,lab,end=assemble([t[:3] if t[0]=='S' else t for t in items],base,resolve)
    # Skips mit ,S/,C: Position ueber Marken nachtragen
    if any(t[0]=='S' and len(t)==4 for t in items):
        it=[];n=0
        for t in items:
            if t[0]=='S' and len(t)==4: it.append(('L','!%d'%n)); n+=1; it.append(t[:3])
            else: it.append(t)
        words,lab,end=assemble(it,base,resolve); n=0
        for t in items:
            if t[0]=='S' and len(t)==4:
                a=lab.pop('!%d'%n)-base; n+=1
                if words[a]&~0x3f!=SKIP[t[1]]: raise Err('Skip mit Option zu weit')
                words[a]|=t[3]
    return words,lab,end
def lex(t):
    p=Parser(t); r=[];c=[]
    for x in p.t[:-1]:
        if x[1]==';': r.append(c); c=[]
        else: c.append((x[0],x[1]))
    if c: r.append(c)
    return [x for x in r if x]

def compile_(src,org,vlo,vhi,startup,entry='main'):
    p=Parser(load(src)); p.program(); g=Gen(p,org,vlo,vhi,startup); w=g.build(entry); return w,g
if __name__=='__main__':
    # Programm: hpc.py quelle ziel.prg
    src,dst=sys.argv[1:3]
    try: w,g=compile_(src,0x8010,0xFF60,0xFFF0,'prog')
    except Err as e: sys.exit('%s: %s'%(src,e))
    # Kopf (8 Woerter): Kennung "64DOS", Lade-, Startadresse, Laenge, Ende inkl. BSS
    h=[0x3634,0x4458,0x8010,g.lab['__start'],len(w),g.end,0,0]
    open(dst,'wb').write(struct.pack('>%dH'%(len(h)+len(w)),*h,*w))
    print('%s: %d Woerter, Ende %04X, Base Page %d%s'%(os.path.basename(dst),len(w),g.end,g.used,', ausgelagert %d'%len(g.spill) if g.spill else ''))
    if g.unused and '-v' in sys.argv: print('  ungenutzt:',*g.unused)

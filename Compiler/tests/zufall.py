#!/usr/bin/env python3
"""Zufallstests: erzeugt C-Programme, deren Sollwerte Python unabhaengig vom Compiler ausrechnet.  zufall.py ZIEL.c [Startwert] [int|float]"""
import random,struct,sys
def w16(v): v&=0xffff; return v-65536 if v&0x8000 else v
def w32(v): v&=0xffffffff; return v-(1<<32) if v>>31 else v
T={'int':(16,1),'unsigned':(16,0),'long':(32,1),'unsigned long':(32,0),'char':(8,0),'signed char':(8,1)}
def wrap(v,t): b,s=T[t]; v&=(1<<b)-1; return v-(1<<b) if s and v>>(b-1) else v
def lit(v,t):
    if t=='int': return '(%d)'%v if v!=-32768 else '(-32767-1)'
    if t=='long': return '(%dL)'%v if v!=-(1<<31) else '(-2147483647L-1)'
    if t=='unsigned': return '%du'%v
    if t=='unsigned long': return '%dul'%v
    return '((%s)%d)'%(t,v)
RANK=['int','unsigned','long','unsigned long']
class G:
    def __init__(s,r): s.r=r; s.vars=[]
    def val(s,t):
        b,sg=T[t]; k=s.r.random()
        v=s.r.choice([0,1,2,-1,3,7,8,10,255,256,1<<(b-1),(1<<(b-1))-1,(1<<b)-1]) if k<.4 else s.r.randrange(1<<b) if k<.8 else s.r.randrange(-20,20)
        return wrap(v,t)
    def expr(s,d):
        r=s.r
        if d==0 or r.random()<.12:
            if r.random()<.7: return r.choice(s.vars)
            t=r.choice(list(T)); v=s.val(t); return lit(v,t),t,v
        k=r.random()
        if k<.08:
            a,t,v=s.expr(d-1); t=t if t in RANK else 'int'; return r.choice([('(-%s)'%a,t,wrap(-v,t)),('(~%s)'%a,t,wrap(~v,t)),('(!%s)'%a,'int',int(v==0))])
        if k<.2: a,t,v=s.expr(d-1); n=r.choice(list(T)); return '((%s)%s)'%(n,a),n,wrap(v,n)
        if k<.28: c,_,x=s.expr(d-1); a,t,v=s.expr(d-1); b,u,z=s.expr(d-1); n=s.common(t,u); return '(%s ? %s : %s)'%(c,a,b),n,wrap(v if x else z,n)
        a,t,v=s.expr(d-1); b,u,z=s.expr(d-1); o=r.choice(['+','-','*','/','%','&','|','^','<<','>>','<','>','<=','>=','==','!=','&&','||'])
        if o in('<<','>>'): t=t if t in RANK else 'int'; n=r.randrange(T[t][0]); e=lit(n,'int') if r.random()<.5 else '((%s) & %d)'%(b,T[t][0]-1); n=n if e[1]!='(' else z&(T[t][0]-1); return '(%s %s %s)'%(a,o,e),t,wrap(v<<n if o=='<<' else v>>n,t)
        if o in('&&','||'): return '(%s %s %s)'%(a,o,b),'int',int(bool(v and z) if o=='&&' else bool(v or z))
        n=s.common(t,u); v=wrap(v,n); z=wrap(z,n)
        if o in('<','>','<=','>=','==','!='): return '(%s %s %s)'%(a,o,b),'int',int(eval('v%sz'%o))
        if o in '/%':
            if z==0 or z==-1: return '(%s + %s)'%(a,b),n,wrap(v+z,n)
            q=abs(v)//abs(z); q=-q if (v<0)!=(z<0) else q; return '(%s %s %s)'%(a,o,b),n,wrap(q if o=='/' else v-q*z,n)
        return '(%s %s %s)'%(a,o,b),n,wrap(eval('v%sz'%o),n)
    @staticmethod
    def common(a,b): a=a if a in RANK else 'int'; b=b if b in RANK else 'int'; return max(a,b,key=RANK.index)
def ints(r,n):
    g=G(r); decl=[]; body=[]
    for i in range(18):
        t=list(T)[i%6]; v=g.val(t); g.vars.append((['g%d','l%d','ar[%d]'][0 if i<6 else 1]%i,t,v)); decl.append((i<6,t,i,v))
    out='#include <stdio.h>\nint bad;\nvoid no(int n, unsigned long got, unsigned long want) { bad++; if (bad < 15) printf("%d: got %lx want %lx\\n", n, got, want); }\n'
    out+=''.join('%s g%d = %s;\n'%(t,i,lit(v,t)) for gl,t,i,v in decl if gl); k=0; parts=[]
    while k<n:
        f='void f%d(int r) {\n'%len(parts)+''.join('  %s l%d = %s;\n'%(t,i,lit(v,t)) for gl,t,i,v in decl if not gl)+('  { char *q = &l10; int *z = &l6; *q = *q; *z = *z; }\n' if len(parts)&1 else '')+('  if (r) f%d(r - 1);\n'%len(parts) if len(parts)%3==2 else '')
        for _ in range(20):
            e,t,v=g.expr(r.randrange(2,5)); f+='  if ((%s) != %s) no(%d, (unsigned long)(%s), %dul);\n'%(e,lit(v,t),k,e,v&0xffffffff); k+=1
        parts.append(f+'}\n')
    return out+''.join(parts)+'int main(void) { '+' '.join('f%d(2);'%i for i in range(len(parts)))+' printf("%%d random tests, %%d errors\\n", %d, bad); return 0; }\n'%n
def f32(x):
    try: b=struct.pack('>f',x)
    except OverflowError: b=struct.pack('>f',float('inf') if x>0 else float('-inf'))
    return struct.unpack('>f',b)[0]
def bits(x): return struct.unpack('>L',struct.pack('>f',x))[0]
def floats(r,n):
    rows=[]
    while len(rows)<n:
        def v():
            k=r.random()
            if k<.2: return float(r.randrange(-1000,1000))
            if k<.3: return f32(r.choice([1,-1])*(1+r.randrange(16)*2.0**-23)*2.0**r.randrange(-3,4))
            return f32(r.choice([1,-1])*r.uniform(1,2)*2.0**(r.randrange(-12,12) if k<.7 else r.randrange(-60,60)))
        a,b=v(),v(); o=r.randrange(4)
        if o==3 and b==0: continue
        c=f32([a+b,a-b,a*b,a/b if b else 0][o])
        if c and abs(c)<2**-126 or abs(c)==float('inf'): continue
        rows.append((bits(a),bits(b),o,bits(c),(a>b)-(a<b)))
    s='#include <stdio.h>\nunsigned long t[] = {\n'+''.join(' 0x%Xul,0x%Xul,%d,0x%Xul,%d,\n'%(a,b,o,c,x+1) for a,b,o,c,x in rows)+'};\n'
    return s+'''union u { float f; unsigned long l; };
int main(void) { int i, bad = 0, x; union u a, b, c; unsigned long *p = t;
 for (i = 0; i < %d; i++, p += 5) { a.l = p[0]; b.l = p[1]; switch ((int)p[2]) { case 0: c.f = a.f + b.f; break; case 1: c.f = a.f - b.f; break; case 2: c.f = a.f * b.f; break; default: c.f = a.f / b.f; }
  x = (a.f > b.f) - (a.f < b.f); if (c.l != p[3] && !(c.l << 1 == 0 && p[3] << 1 == 0) || x + 1 != (int)p[4] || (a.f == b.f) != (x == 0) || (a.f <= b.f) != (x <= 0)) if (++bad < 15) printf("%%lx op%%d %%lx = %%lx want %%lx, cmp %%d\\n", a.l, (int)p[2], b.l, c.l, p[3], x); }
 printf("%%d float tests, %%d errors\\n", i, bad); return 0; }
'''%len(rows)
if __name__=='__main__':
    r=random.Random(int(sys.argv[2]) if len(sys.argv)>2 else 1); open(sys.argv[1],'w',newline='\n').write(floats(r,300) if sys.argv[3:]==['float'] else ints(r,100))

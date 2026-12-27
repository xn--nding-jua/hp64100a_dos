#!/usr/bin/env python3
"""Uebersetzt src/basrt.c nach build/basic.rtl und schreibt dessen Adressen nach build/basdef.c (fuer src/bin/basic.c)."""
import os,sys,struct,re
sys.dont_write_bytecode=True
R=os.path.dirname(os.path.dirname(os.path.abspath(__file__))); sys.path.insert(0,os.path.join(R,'tools')); import hpc
FPT=0xFFAA; src=open(os.path.join(R,'src','basrt.c'),encoding='utf-8').read(); tmp=os.path.join(R,'src','~basrt.c')
def bau(bpv):
    open(tmp,'w',encoding='utf-8').write('const BPV = %d;\n'%bpv+src)
    try: return hpc.compile_(tmp,0x8010,0xFF60,FPT-1,'prog')
    finally: os.remove(tmp)
w,g=bau(FPT); bpv=0xFF60+g.used; w,g=bau(bpv)
f=[x[1] for x in g.ps.glob['rtab'][2]]; assert not g.spill and len(f)<=70 and 'i < %d; i++) *(FPT'%len(f) in src, (len(f),g.spill)
c=['// erzeugt von tools/mkrt.py','const RT_END = 0x%X, BPV = 0x%X, BPE = 0x%X;'%(g.end,bpv,FPT-1)]
c+=['const F_%s = 0x%X;'%(n[2:].upper(),FPT+i) for i,n in enumerate(f)]
c+=['const V_%s = 0x%X;'%(n.upper().strip('_'),g.sym[n]) for n in 'ln adr ix p2 dbase dend dptr t0_'.split()]
assert [g.sym['t%d_'%i]-g.sym['t0_'] for i in range(8)]==list(range(8))
open(os.path.join(R,'build','basdef.c'),'w').write('\n'.join(c)+'\n')
open(os.path.join(R,'build','basic.rtl'),'wb').write(struct.pack('>%dH'%(8+len(w)),0x3634,0x4458,0x8010,g.lab['__start'],len(w),g.end,0,0,*w))
print('basic.rtl: %d Woerter, Ende %04X, Base Page %d, frei fuer BASIC %d'%(len(w),g.end,g.used,FPT-1-bpv))

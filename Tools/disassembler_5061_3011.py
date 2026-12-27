# HP 5061-3011 (BPC+IOC) disassembler, relative mode; table after MAME hphybrid_dasm (BSD-3)
REG={0:'A',1:'B',2:'P',3:'R',4:'R4',5:'R5',6:'R6',7:'R7',8:'IV',9:'PA',0xb:'DMAPA',0xc:'DMAMA',0xd:'DMAC',0xe:'C',0xf:'D'}
MEM=['LDA','LDB','CPA','CPB','ADA','ADB','STA','STB','JSM','ISZ','AND','DSZ','IOR','JMP']
def sx(v,b): return v-(1<<b) if v>>(b-1)&1 else v
SK={0x7400:'RZA',0x7c00:'RZB',0x7440:'RIA',0x7c40:'RIB',0x74c0:'SDS',0x7500:'SZA',0x7d00:'SZB',0x7540:'SIA',0x7d40:'SIB',0x7480:'SFS',0x7580:'SFC',0x75c0:'SDC',0x7c80:'SSS',0x7d80:'SSC',0x7cc0:'SHS',0x7dc0:'SHC'}
SC={0x7600:'SLA',0x7e00:'SLB',0x7700:'RLA',0x7f00:'RLB',0xf400:'SAP',0xfc00:'SBP',0xf500:'SAM',0xfd00:'SBM',0xf600:'SOC',0xf700:'SOS',0xfe00:'SEC',0xff00:'SES'}
ONE={0:'NOP',0xf020:'TCA',0xf820:'TCB',0xf060:'CMA',0xf860:'CMB',0xf14f:'CLA',0xf94f:'CLB',0x7110:'EIR',0x7118:'DIR',0x7120:'DMA',0x7128:'PCM',0x7138:'DDR',0x7100:'SDO',0x7108:'SDI',0x7140:'DBL',0x7148:'CBL',0x7150:'DBU',0x7158:'CBU'}
SH={0xf100:'AAR',0xf900:'ABR',0xf140:'SAR',0xf940:'SBR',0xf180:'SAL',0xf980:'SBL',0xf1c0:'RAR',0xf9c0:'RBR'}
ST={0x7160:'PWC',0x7168:'PWD',0x7960:'PBC',0x7968:'PBD',0x7170:'WWC',0x7178:'WWD',0x7970:'WBC',0x7978:'WBD'}
EMC={0x7200,0x7220,0x7260,0x7280,0x7340,0x73c0,0x7a00,0x7a21,0x7b00,0x7b21,0x7b40,0x7b61,0x7b8f}
def nm(a):
    a&=0xffff
    return REG.get(a,'%04X'%a)
def dis(pc,w):
    if w in ONE:return ONE[w]
    if w&0x7800<0x7000:
        off=sx(w&0x3ff,10);b=pc if w&0x400 else 0
        return '%s %s%s'%(MEM[(w>>11)&15],nm(b+off),',I' if w&0x8000 else '')
    if w&0x7fe0==0x7000:return 'EXE %s%s'%(nm(w&31),',I' if w&0x8000 else '')
    if w&0xffc0 in SK:return '%s %s'%(SK[w&0xffc0],nm(pc+sx(w&63,6)))
    if w&0xff00 in SC:return '%s %s%s'%(SC[w&0xff00],nm(pc+sx(w&63,6)),(',S' if w&0x40 else ',C') if w&0x80 else '')
    if w&0xff80==0xf080:return 'RET %d%s'%(sx(w&63,6),',P' if w&0x40 else '')
    if w&0xfff0 in SH:return '%s %d'%(SH[w&0xfff0],(w&15)+1)
    if w&0xff78 in ST:return '%s %s,%s'%(ST[w&0xff78],nm(w&7),'D' if w&0x80 else 'I')
    if w in EMC:return 'EMC?'
    return '???'
if __name__=='__main__':
    import sys
    f,off,org,n=sys.argv[1],*[int(x,0) for x in sys.argv[2:5]]
    d=open(f,'rb').read()
    for i in range(n):
        w=d[off+2*i]<<8|d[off+2*i+1];t=''.join(chr(c) if 32<=c<127 else '.' for c in d[off+2*i:off+2*i+2])
        print('%04X  %04X %s  %s'%(org+i,w,t,dis(org+i,w)))

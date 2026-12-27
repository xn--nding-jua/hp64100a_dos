import sys,struct,os
def dec(p):
    d=open(p,'rb').read(); assert d[:2]==b'TD',p
    pos=12; com=''
    if d[7]&0x80:
        l=struct.unpack_from('<H',d,14)[0]; com=d[22:22+l].replace(b'\0',b'|').decode('latin1'); pos=22+l
    S={};notes=[]
    while d[pos]!=255:
        n,c,h,_=d[pos:pos+4];pos+=4
        for i in range(n):
            sc,sh,sn,sz,fl,_=d[pos:pos+6];pos+=6
            size=128<<(sz&7); data=None
            if not fl&0x30:
                L=struct.unpack_from('<H',d,pos)[0];b=d[pos+2:pos+2+L];pos+=2+L
                e=b[0];b=b[1:]
                if e==0:data=b
                elif e==1:
                    k=struct.unpack_from('<H',b)[0];data=b[2:4]*k
                else:
                    o=bytearray();q=0
                    while q<len(b):
                        if b[q]==0:
                            k=b[q+1];o+=b[q+2:q+2+k];q+=2+k
                        else:
                            r=b[q]*2;k=b[q+1];o+=b[q+2:q+2+r]*k;q+=2+r
                    data=bytes(o)
                if len(data)!=size:notes.append(('len',c,h,sn,len(data)))
            if fl:notes.append(('flag',c,h,sn,hex(fl)))
            S[(c,h&1,sn)]=data if data is not None else b'\0'*size
    return S,com,notes
if __name__=='__main__':
    out=sys.argv[1]
    for p in sys.argv[2:]:
        S,com,n=dec(p)
        cy=sorted({k[0] for k in S});hd={k[1] for k in S};sn=sorted({k[2] for k in S});sz={len(v) for v in S.values()}
        img=b''.join(S.get((c,h,s),b'\0'*256) for c in range(35) for h in(0,1) for s in sn)
        o=os.path.join(out,os.path.splitext(os.path.basename(p))[0]+'.img')
        open(o,'wb').write(img)
        print(os.path.basename(p),'cyl',cy[0],cy[-1],'hd',hd,'sec',sn[0],sn[-1],'size',sz,'n',len(S),'img',len(img),'notes',len(n),n[:4],repr(com[:100]))

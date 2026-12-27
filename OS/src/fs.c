// Dateisystem FAT12/FAT16, 512-Byte-Sektoren, 8.3-Namen, Unterverzeichnisse
const ND = 8, NH = 5, NONE = 0xFFFF;
const E_NF=1, E_PATH=2, E_FULL=3, E_IO=4, E_FMT=5, E_EXIST=6, E_NEMPTY=7, E_DENY=8, E_MANY=9, E_NAME=10, E_DRV=11, E_WP=12;
int emsg[] = {"", "File not found", "Path not found", "Disk full", "Disk I/O error", "Not a DOS/64 disk",
   "File exists", "Directory not empty", "Access denied", "Too many open files", "Invalid name", "Invalid drive", "Write protected"};
int err;
int dtyp[ND]; int dadr[ND]; int dun[ND]; int did[ND];             // Laufwerkstabelle
int vok[ND]; int vsh[ND]; int vspc[ND]; int vfat[ND]; int vnf[ND]; int vspf[ND]; int vrs[ND]; int vrn[ND]; int vds[ND]; int vncl[ND]; int v16[ND]; int vhint[ND];
int cdc[ND]; int cwd[256];                                        // aktuelles Verzeichnis: Cluster und Text (32 Woerter je Laufwerk)
int drv, bootdrv, ndrv;
int swp(int x) { asm { LDA x ; RAR 8 } }

int drvinit() {
    int a, k, u; ndrv = 2;
    dtyp[0] = T_FLP; dtyp[1] = T_FLP; dun[1] = 1;
    for (k = 0; k < 2; k++) for (a = 0; a < 8; a++) {
        if (k == 0) { u = hident(a); cdc[a] = u; } else u = cdc[a];
        if (ndrv >= ND || u == 0) continue;
        if (k == 0 && (u >> 8) == 2) { if (csinit(a) == 0 || csinit(a) == 0) { dtyp[ndrv] = T_CS80; dadr[ndrv] = a; did[ndrv++] = u; } }
        if (k == 1 && u == 0x0081) { did[ndrv] = u; dtyp[ndrv] = T_AMIGO; dadr[ndrv++] = a;
            if (ndrv < ND) { did[ndrv] = u; dtyp[ndrv] = T_AMIGO; dadr[ndrv] = a; dun[ndrv++] = 1; } hstat1(a); amstat(a,0); amstat(a,1); }
    }
    fillw(cdc, ND, 0);
    drv = 0; if (*0xFF5F && ndrv > 2 && mount(2) == 0) drv = 2;      // Startmerker, siehe BOOTF in hpc.py
    bootdrv = drv;
}
int dskind(int d, int what) { if (what == 0) return dtyp[d]; if (what == 1) return dadr[d]; if (what == 2) return dun[d]; if (what == 3) return ndrv; if (what == 4) return drv; return vncl[d]; }

// n Sektoren zu 512 Byte uebertragen
int dio(int d, int wr, int hi, int lo, int n, int buf) {
    int r, i;
    hi = (hi<<1) | (lo>>15); lo = lo<<1; n = n<<1;
    if (dtyp[d] == T_CS80) r = csio(dadr[d], wr, hi, lo, buf, n);
    else if (dtyp[d] == T_FLP) { if (lo + n > 1120) r = 1; else r = flio(d, wr, lo, buf, n); }
    else if (dtyp[d] == T_AMIGO) { r = 0; for (i = 0; i < n && r == 0; i++) r = amio(dadr[d], dun[d], wr, lo+i, buf + (i<<7)); }
    else { err = E_DRV; return 1; }
    if (r) { err = r == 2 ? E_WP : E_IO; return 1; }
    return 0;
}
int dread(int d, int hi, int lo, int n, int buf) { return dio(d,0,hi,lo,n,buf); }
int dwrite(int d, int hi, int lo, int n, int buf) { return dio(d,1,hi,lo,n,buf); }

int dsize(int d, int part) {                 // Laufwerksgroesse in 512-Byte-Sektoren (part 1 = hoeherwertig)
    int h, l;
    if (dtyp[d] == T_FLP) l = 560; else if (dtyp[d] == T_AMIGO) l = 2250;    // 75 Datenspuren
    else { if (csdesc(dadr[d])) return 0; h = dsc[16]; l = dsc[17]; if (++l == 0) h++; l = (l>>1) | (h<<15); return part ? h>>1 : l; }
    return part ? 0 : l;
}
// ---- Puffer
int fbuf[256]; int fbd = NONE, fbs, fbdirty;     // FAT-Sektor (relativ zum FAT-Anfang)
int dbuf[256]; int dbd = NONE, dbh, dbl;         // Verzeichnis-Sektor
int fflush() {
    int i; if (!fbdirty) return 0;
    fbdirty = 0;
    for (i = 0; i < vnf[fbd]; i++) if (dwrite(fbd, 0, vfat[fbd] + i*vspf[fbd] + fbs, 1, fbuf)) return 1;
    return 0;
}
int dinval() { if (fbd != NONE) fflush(); fbd = NONE; dbd = NONE; fillw(vok, ND, 0); }
int fload(int d, int s) {
    if (fbd == d && fbs == s) return 0;
    if (fflush()) return 1;
    fbd = NONE; if (dread(d, 0, vfat[d]+s, 1, fbuf)) return 1;
    fbd = d; fbs = s; return 0;
}
int dload(int d, int h, int l) {
    if (dbd == d && dbl == l && dbh == h) return 0;
    dbd = NONE; if (dread(d, h, l, 1, dbuf)) return 1;
    dbd = d; dbh = h; dbl = l; return 0;
}
int dsave() { return dwrite(dbd, dbh, dbl, 1, dbuf); }

int mount(int d) {
    int n, r;
    if (d >= ndrv) { err = E_DRV; return 1; }
    if (vok[d]) { if (dtyp[d] != T_FLP) return 0; if (flon && getticks() - fltime < 100) return 0;
                  if (dbd == d) dbd = NONE; if (fbd == d) { if (fflush()) return 1; fbd = NONE; } }
    dbd = NONE;
    if (dread(d, 0, 0, 1, dbuf)) return 1;
    // BPB liegt little-endian und teils auf ungeraden Adressen
    vspc[d] = ldb(dbuf,13); r = bpw(14); vnf[d] = ldb(dbuf,16); vrn[d] = bpw(17); n = bpw(19); vspf[d] = bpw(22);
    err = E_FMT;
    if (dbuf[255] != 0x55AA || bpw(11) != 512 || vspc[d] == 0 || vnf[d] == 0 || vnf[d] > 2 || vspf[d] == 0 || vspf[d] > 256 || r == 0 || (vrn[d] & 15)) return 1;
    vsh[d] = 0; while ((1 << vsh[d]) < vspc[d]) vsh[d]++;
    vfat[d] = r; vrs[d] = r + vnf[d]*vspf[d]; vrn[d] = vrn[d] >> 4; vds[d] = vrs[d] + vrn[d];
    if (n) { n = (n - vds[d]) >> vsh[d]; }
    else {                                      // 32-Bit-Groesse
        n = bpw(32); r = bpw(34); if (n < vds[d]) r--; n = n - vds[d];
        if (vsh[d]) { if (r >> vsh[d]) return 1; n = (r << (16-vsh[d])) | (n >> vsh[d]); } else if (r) return 1;
    }
    if (n > 65520) return 1;
    vncl[d] = n; v16[d] = n >= 4085; if (!vok[d]) { vhint[d] = 2; }
    vok[d] = 1; err = 0; return 0;
}
int bpw(int o) { return ldb(dbuf,o) | (ldb(dbuf,o+1) << 8); }

// ---- FAT
int fget(int d, int c) {
    int o, v;
    if (v16[d]) { if (fload(d, c>>8)) return NONE; return swp(fbuf[c&255]); }
    o = c + (c>>1); if (fload(d, o>>9)) return NONE; v = ldb(fbuf, o&511);
    if (fload(d, (o+1)>>9)) return NONE; v = v | (ldb(fbuf,(o+1)&511) << 8);
    if (c & 1) v = v >> 4; else v = v & 0xFFF;
    return v >= 0xFF0 ? v | 0xF000 : v;
}
int fset(int d, int c, int v) {
    int o, x;
    if (v16[d]) { if (fload(d, c>>8)) return 1; fbuf[c&255] = swp(v); fbdirty = 1; return 0; }
    o = c + (c>>1); v = v & 0xFFF;
    if (fload(d, o>>9)) return 1; x = ldb(fbuf, o&511);
    if (c & 1) x = (x & 15) | ((v&15) << 4); else x = v & 255;
    stb(fbuf, o&511, x); fbdirty = 1;
    o++; if (fload(d, o>>9)) return 1; x = ldb(fbuf, o&511);
    if (c & 1) x = v >> 4; else x = (x & 0xF0) | (v >> 8);
    stb(fbuf, o&511, x); fbdirty = 1; return 0;
}
int falloc(int d, int prev) {                    // neuen Cluster anhaengen; 0 = voll/Fehler
    int c, n, v; c = prev ? prev+1 : vhint[d];
    for (n = vncl[d]; n; n--) {
        if (c >= vncl[d]+2) c = 2;
        v = fget(d,c);
        if (v == 0) { if (fset(d,c,NONE)) return 0; if (prev) if (fset(d,prev,c)) return 0; vhint[d] = c+1; return c; }
        if (v == NONE && fbd == NONE) return 0;
        c++;
    }
    err = E_FULL; return 0;
}
int fchfree(int d, int c) {
    int n, k; k = vncl[d];
    while (c >= 2 && c < 0xFFF0 && k) { n = fget(d,c); if (fbd == NONE) return 1; if (fset(d,c,0)) return 1; if (c < vhint[d]) vhint[d] = c; c = n; k--; }
    return 0;
}
int csh, csl;
int csec(int d, int c, int s) {                  // Cluster -> Sektor (csh,csl)
    c = c - 2; csh = vsh[d] ? c >> (16 - vsh[d]) : 0; csl = c << vsh[d];
    csl = csl + vds[d]; if (csl < vds[d]) csh++;
    csl = csl + s; if (csl < s) csh++;
}

// ---- Verzeichnis durchlaufen.  Cluster 0 = Wurzel
int xd, xc, xs, xi;                              // Zustand: Laufwerk, Cluster, Sektor, Eintrag
int dopen(int d, int c) { xd = d; xc = c; xs = 0; xi = NONE; }
int dnext() {                                    // -> Zeiger auf 16-Wort-Eintrag oder 0 am Ende
    int n;
    if (++xi >= 16) { xi = 0; xs++; }
    if (xc == 0) { if (xs >= vrn[xd]) return 0; csh = 0; csl = vrs[xd] + xs; }
    else {
        if (xs >= vspc[xd]) { n = fget(xd, xc); if (n < 2 || n >= 0xFFF0) return 0; xc = n; xs = 0; }
        csec(xd, xc, xs);
    }
    if (dload(xd, csh, csl)) return 0;
    return dbuf + (xi<<4);
}
int ddnext() {                                   // naechster gueltiger Eintrag (ohne geloeschte, ohne Label)
    int e, c;
    while (e = dnext()) { c = *e >> 8; if (c == 0) return 0; if (c != 0xE5 && !(e[5] & 8)) return e; }
    return 0;
}

// ---- Pfade
int pn[6]; int pd, pc, wild;                     // Ergebnis: Name (11 Bytes gepackt), Laufwerk, Verzeichnis-Cluster
int pname(int s, int i) {                        // zerlegt eine Komponente nach pn; liefert neue Position
    int c, k, e; wild = 0; k = 0; e = 8;
    fillw(pn, 6, 0x2020); 
    if (ldb(s,i) == '.') { stb(pn,0,'.'); i++; if (ldb(s,i) == '.') { stb(pn,1,'.'); i++; } return i; }
    while (1) {
        c = upc(ldb(s,i));
        if (c == 0 || c == '\\' || c == '/') break;
        i++;
        if (c == '.') { k = 8; e = 11; continue; }
        if (c == '*') { wild = 1; while (k < e) stb(pn, k++, '?'); continue; }
        if (c == '?') wild = 1;
        else if (c <= 32 || c >= 127 || c == ':' || c == '"' || c == '<' || c == '>' || c == '|' || c == ',' || c == ';' || c == '=' || c == '+' || c == '[' || c == ']') { err = E_NAME; return NONE; }
        if (k < e) stb(pn, k++, c);
    }
    return i;
}
int match(int e) {
    int i, c;
    for (i = 0; i < 11; i++) { c = ldb(pn,i); if (c != '?' && c != ldb(e,i)) return 0; }
    return 1;
}
int find() { int e; dopen(pd, pc); while (e = ddnext()) if (match(e)) return e; return 0; }   // sucht pn in pc
int resolve(int s) {                             // Pfad -> pd,pc,pn; leerer Name: pn beginnt mit Leerzeichen. 0 = ok
    int i, e, c; i = 0; pd = drv; err = 0;
    if (ldb(s,1) == ':') { pd = upc(ldb(s,0)) - 'A'; i = 2; if (pd >= ndrv) { err = E_DRV; return 1; } }
    if (mount(pd)) return 1;
    pc = cdc[pd]; c = ldb(s,i);
    if (c == '\\' || c == '/') { pc = 0; i++; }
    while (1) {
        i = pname(s,i); if (i == NONE) return 1;
        if (ldb(s,i) == 0) return 0;
        i++;
        if (enter()) return 1;
    }
}
int enter() {                                    // wechselt in das Unterverzeichnis pn
    int e;
    if ((*pn >> 8) == ' ') return 0;
    if ((*pn >> 8) == '.' && (pc == 0 || (*pn & 255) == ' ')) return 0;
    e = find(); if (e == 0 || !(e[5] & 16)) { if (err == 0) err = E_PATH; return 1; }
    pc = swp(e[13]); return 0;
}

// ---- offene Dateien
int hm[NH]; int hd[NH]; int hst[NH]; int hcl[NH]; int hs[NH]; int hb_[NH]; int hzh[NH]; int hzl[NH]; int hrh[NH]; int hrl[NH];
int heh[NH]; int hel[NH]; int hei[NH]; int hdt[NH]; int hbuf[1280];
// hm: 0 frei, 1 lesen, 2 schreiben. hs = naechster Sektor im Cluster, hb_ = Byteposition im Puffer, hr = Restbytes (lesen)
int stamp(int e) {
    e[11] = swp((hour_<<11) | (min_<<5) | (sec_>>1)); e[12] = swp((year_-1980)<<9 | (mon_<<5) | day_);
}
int newent(int at) {                             // freien Eintrag im Verzeichnis pd/pc belegen und mit pn fuellen
    int e, c, i, last;
    if ((*pn>>8) == ' ' || (*pn>>8) == '.' || wild) { err = E_NAME; return 0; }
    dopen(pd,pc); last = pc;
    while (e = dnext()) { c = *e >> 8; last = xc; if (c == 0 || c == 0xE5) break; }
    if (e == 0) {
        if (err) return 0; 
        if (pc == 0) { err = E_FULL; return 0; }
        c = falloc(pd,last); if (c == 0) return 0;
        if (clrcl(pd,c)) return 0;
        xc = c; xs = 0; xi = 0; csec(pd,c,0); if (dload(pd,csh,csl)) return 0; e = dbuf;
    }
    fillw(e, 16, 0); copyw(e, pn, 5); e[5] = (pn[5] & 0xFF00) | at; stamp(e); return e;
}
int clrcl(int d, int c) {
    int i; dbd = NONE; fillw(dbuf,256,0);
    for (i = 0; i < vspc[d]; i++) { csec(d,c,i); if (dwrite(d,csh,csl,1,dbuf)) return 1; }
    return 0;
}
int fopen(int name, int mode) {                  // 0 lesen, 1 neu schreiben, 2 anhaengen -> Nr. oder NONE
    int h, e, i, z;
    for (h = 0; h < NH; h++) if (hm[h] == 0) break;
    if (h == NH) { err = E_MANY; return NONE; }
    if (resolve(name)) return NONE;
    if (wild) { err = E_NAME; return NONE; }
    if ((*pn>>8) == ' ' || (*pn>>8) == '.') { err = E_NF; return NONE; }
    e = find(); if (err) return NONE;
    if (e == 0 && mode == 0) { err = E_NF; return NONE; }
    if (e) {
        if ((e[5] & 16) || (mode && (e[5] & 1))) { err = E_DENY; return NONE; }
        for (i = 0; i < NH; i++) if (hm[i] && (mode || hm[i] == 2) && hd[i] == pd && heh[i] == dbh && hel[i] == dbl && hei[i] == xi) { err = E_DENY; return NONE; }
    } else { e = newent(32); if (e == 0) return NONE; mode = 1; }
    hd[h] = pd; heh[h] = dbh; hel[h] = dbl; hei[h] = xi; hdt[h] = 0;
    hst[h] = swp(e[13]); hzl[h] = swp(e[14]); hzh[h] = swp(e[15]); hcl[h] = 0; hs[h] = 0; hb_[h] = 512;
    if (mode == 0) { hm[h] = 1; hrh[h] = hzh[h]; hrl[h] = hzl[h]; return h; }
    if (mode == 1) {
        i = hst[h]; e[13] = 0; e[14] = 0; e[15] = 0; stamp(e); if (dsave()) return NONE;
        if (i) if (fchfree(pd,i)) return NONE; 
        if (fflush()) return NONE;
        hst[h] = 0; hzl[h] = 0; hzh[h] = 0; hb_[h] = 0;
    } else {                                      // ans Ende gehen
        hb_[h] = hzl[h] & 511; i = hst[h];
        if (i) {
            while ((z = fget(pd,i)) < 0xFFF0 && z >= 2) i = z;
            hcl[h] = i; hs[h] = (hzl[h] >> 9) & (vspc[pd]-1);
            if (hb_[h]) { csec(pd,i,hs[h]); if (dread(pd,csh,csl,1,hbuf+(h<<8))) return NONE; }
            else if (hs[h] == 0 && (hzl[h] || hzh[h])) hs[h] = vspc[pd];
        }
    }
    hm[h] = 2; return h;
}
int rdnext(int h) {                               // Sektorposition weiterschalten (lesen): csh/csl
    int d; d = hd[h];
    if (hcl[h] == 0) { hcl[h] = hst[h]; hs[h] = 0; }
    else if (hs[h] >= vspc[d]) { hcl[h] = fget(d, hcl[h]); hs[h] = 0; }
    if (hcl[h] < 2 || hcl[h] >= vncl[d]+2) { err = E_IO; return 1; }
    csec(d, hcl[h], hs[h]); hs[h]++; return 0;
}
int fgetc(int h) {
    if (hrl[h] == 0) { if (hrh[h] == 0) return NONE; hrh[h]--; }
    hrl[h]--;
    if (hb_[h] == 512) {
        if (rdnext(h) || dread(hd[h], csh, csl, 1, hbuf+(h<<8))) { hrl[h] = 0; hrh[h] = 0; return NONE; }
        hb_[h] = 0;
    }
    return ldb(hbuf+(h<<8), hb_[h]++);
}
int fread(int h, int buf, int nsec) {             // ganze Sektoren direkt; liefert Bytezahl (max. 127 Sektoren), 0 = Ende/Fehler
    int tot, d, need, run, sh, sl, n; tot = 0; d = hd[h]; err = 0;
    need = hrh[h] ? 128 : (hrl[h] >> 9) + ((hrl[h] & 511) != 0);
    if (hrh[h] == 0 && nsec > need) nsec = need;
    while (nsec) {
        if (rdnext(h)) return 0;
        sh = csh; sl = csl; run = 1;
        while (run < nsec) {                       // zusammenhaengende Sektoren in einem Zug
            if (rdnext(h)) return 0;
            if (csl != sl + run) { hs[h]--; break; }
            run++;
        }
        if (dread(d, sh, sl, run, buf)) return 0;
        buf = buf + (run<<8); nsec = nsec - run; n = run << 9;
        if (hrh[h] == 0 && n > hrl[h]) { n = hrl[h]; }
        tot = tot + n; if (hrl[h] < n) hrh[h]--; hrl[h] = hrl[h] - n;
    }
    return tot;
}
int wrnext(int h) {
    int d; d = hd[h];
    if (hcl[h] == 0 || hs[h] >= vspc[d]) {
        d = falloc(d, hcl[h]); if (d == 0) return 1;
        if (hst[h] == 0) hst[h] = d;
        hcl[h] = d; hs[h] = 0; d = hd[h];
    }
    csec(d, hcl[h], hs[h]); return 0;
}
int fputc(int h, int c) {                         // 0 = ok
    if (hb_[h] == 512) { hb_[h] = 0; }
    if (hb_[h] == 0 && hdt[h] == 2) return 1;
    stb(hbuf+(h<<8), hb_[h], c); hb_[h]++; hdt[h] = 1;
    if (++hzl[h] == 0) hzh[h]++;
    if (hb_[h] == 512) return fspill(h);
    return 0;
}
int fspill(int h) {                               // vollen Puffer schreiben
    if (wrnext(h) || dwrite(hd[h], csh, csl, 1, hbuf+(h<<8))) { hdt[h] = 2; hb_[h] = 0; return 1; }
    hs[h]++; hb_[h] = 0; hdt[h] = 0; return 0;
}
int fwrite(int h, int buf, int n) {               // n Bytes; schnell, wenn an Sektorgrenze
    int run, sh, sl, d, i, o; i = 0; err = 0;
    if (hb_[h] == 0 || hb_[h] == 512) {
        hb_[h] = 0; d = hd[h];
        while (n >= 512) {
            if (wrnext(h)) return 1;
            sh = csh; sl = csl; run = 1; hs[h]++;
            while (((run+1) << 9) <= n && run < 64) {
                if (wrnext(h)) return 1;
                if (csl != sl + run) break;
                run++; hs[h]++;
            }
            if (dwrite(d, sh, sl, run, buf)) return 1;
            buf = buf + (run<<8); o = run << 9; n = n - o;
            hzl[h] = hzl[h] + o; if (hzl[h] < o) hzh[h]++;
        }
    }
    for (i = 0; i < n; i++) if (fputc(h, ldb(buf,i))) return 1;
    return 0;
}
int fclose(int h) {                               // 0 = ok
    int e, r, m; r = 0; m = hm[h]; hm[h] = 0;
    if (m != 2) return 0;
    if (hdt[h] == 1) { if (wrnext(h) || dwrite(hd[h], csh, csl, 1, hbuf+(h<<8))) r = 1; }
    else if (hdt[h] == 2) r = 1;
    if (r) { if (hzl[h] < 512 && hzh[h] == 0) { hzl[h] = 0; } }
    if (fflush()) r = 1;
    if (dload(hd[h], heh[h], hel[h])) return 1;
    e = dbuf + (hei[h]<<4); 
    if (r) { hzl[h] = 0; hzh[h] = 0; if (hst[h]) { fchfree(hd[h], hst[h]); fflush(); hst[h] = 0; if (err == 0) err = E_FULL; } }
    e[13] = swp(hst[h]); e[14] = swp(hzl[h]); e[15] = swp(hzh[h]); stamp(e);
    if (dsave()) return 1;
    return r;
}
int fsize(int h, int part) { return part ? hzh[h] : hzl[h]; }
int isopen(int e) { int i; for (i = 0; i < NH; i++) if (hm[i] && hd[i] == xd && heh[i] == dbh && hel[i] == dbl && hei[i] == xi) return 1; return 0; }
int delent(int e) {                               // Datei des Eintrags e (in dbuf) loeschen
    int c; if (e[5] & 1 || isopen(e)) { err = E_DENY; return 1; }
    c = swp(e[13]); *e = 0xE500 | (*e & 255); if (dsave()) return 1;
    if (c) if (fchfree(xd,c)) return 1;
    return fflush();
}
int fdelete(int name) {
    int e; if (resolve(name)) return 1; if (wild) { err = E_NAME; return 1; }
    e = find(); if (e == 0) { if (!err) err = E_NF; return 1; }
    if (e[5] & 16) { err = E_DENY; return 1; }
    return delent(e);
}

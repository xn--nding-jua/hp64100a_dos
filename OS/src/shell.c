// Kommandozeile
const PROG = 0x8010, PTOP = 0xB800;
int line[48]; int lp; int t1[40]; int t2[40]; int name[8]; int sw;     // sw: Schalter als Bitmaske A..P
int bath, batl[40]; int batdrv;
int cmds[] = { "DIR", c_dir, "LS", c_dir, "CD", c_cd, "CHDIR", c_cd, "MD", c_md, "MKDIR", c_md, "RD", c_rd, "RMDIR", c_rd,
  "TYPE", c_type, "CAT", c_type, "MORE", c_more, "COPY", c_copy, "CP", c_copy, "DEL", c_del, "ERASE", c_del, "RM", c_del,
  "REN", c_ren, "MV", c_ren, "CLS", cls, "CLEAR", cls, "VER", c_ver, "DATE", c_date, "TIME", c_time, "ECHO", c_echo,
  "MEM", c_mem, "DF", c_df, "CHKDSK", c_df, "DRIVES", c_drives, "MOUNT", c_drives, "ATTRIB", c_attr, "PAUSE", c_pause, "REM", c_rem, "HELP", c_help, "?", c_help, "REBOOT", c_reboot, 0, 0 };

int perr() { puts(emsg[err]); putc(10); err = 0; }
int setredir(int h) { outh = h; }
int sysinfo(int w) {
    switch (w) { case 0: return VERSION; case 1: return drv; case 2: return line; case 3: return err; case 4: return brk;
      case 5: return t1; case 6: return sovr; case 7: return bootdrv; case 8: return year_; case 9: return mon_; case 10: return day_; case 11: return hour_; case 12: return min_; case 13: return sec_; case 14: return sw; case 15: return outh; }
    return 0;
}
int token(int buf) {                                // naechstes Wort nach buf; Laenge
    int c, n;
    while ((c = ldb(line,lp)) == ' ' || c == 9) lp++;
    n = 0;
    while ((c = ldb(line,lp)) && c != ' ' && c != 9) { if (n < 78) stb(buf, n++, c); lp++; }
    stb(buf,n,0); return n;
}
int switches() {                                    // alle Schalter /X vorab einsammeln und aus der Zeile tilgen
    int i, c, p; p = ' ';
    for (i = lp; c = ldb(line,i); i++) {
        if (c == '/' && p == ' ') { c = ldb(line,i+2); if (upc(ldb(line,i+1)) >= 'A' && (c == 0 || c == ' ' || c == '/')) {
            sw = sw | (1 << (upc(ldb(line,i+1)) & 15)); stb(line,i,' '); stb(line,i+1,' '); c = ' '; i++; } }
        p = c;
    }
}
int prompt() { putc('A'+drv); putc(':'); putc('\\'); puts(cwd + (drv<<5)); putc('>'); }
int nl() { putc(10); }

int pgl;
int page() {                                        // Seitenweise; 1 = Abbruch
    if (outh != NONE) return 0;
    if (++pgl < 23) return brk;
    pgl = 0; puts("-- more --"); if ((getkey()|32) == 'q' || kbuf[(kout-1)&31] == 3) { nl(); return 1; }
    cx = 0; puts("          "); cx = 0; ca = SCR + (cy<<5) + (cy<<3); return 0;
}
int shell() {
    int i, k; bath = NONE;
    if (mount(drv) == 0) startbat("AUTOEXEC.BAT"); else { puts("No system disk: "); perr(); }
    err = 0;
    while (1) {
        outh = NONE; brk = 0;
        for (i = 0; i < NH; i++) if (hm[i] && i != bath) fclose(i);
        err = 0;
        if (bath != NONE) {
            if (batline()) continue;
            if (ldb(line,0) == '@') stb(line,0,' '); else { prompt(); puts(line); nl(); }
        } else { if (cx) nl(); prompt(); readline(line, 78); }
        docmd();
        if (outh != NONE) { i = outh; outh = NONE; if (fclose(i)) perr(); }
        if (flon && bath == NONE) floff();
    }
}
int startbat(int n) { int h; h = fopen(n,0); if (h == NONE) return 1; if (bath != NONE) fclose(bath); bath = h; return 0; }
int batline() {                                     // 1 = Datei zu Ende
    int c, n; n = 0;
    while (1) {
        c = fgetc(bath);
        if (c == NONE && n == 0 || c == 26) { fclose(bath); bath = NONE; return 1; }
        if (c == 13) continue;
        if (c == 10 || c == NONE) break;
        if (n < 78) stb(line, n++, c);
    }
    stb(line,n,0); return 0;
}
int redir() {                                       // > und >> abtrennen
    int i, c, m, l; l = strlen(line);
    for (i = 0; i < l; i++) if (ldb(line,i) == '>') {
        m = 1; stb(line,i,0); lp = i+1; if (ldb(line,lp) == '>') { m = 2; lp++; }
        if (token(t2) == 0) { err = E_NAME; return 1; }
        i = fopen(t2, m); if (i == NONE) return 1; outh = i; return 0;
    }
    return 0;
}
int docmd() {
    int i, n, c, f;
    if (redir()) { perr(); return; }
    lp = 0; sw = 0; pgl = 0;
    // "CD.." und "DIR/P" wie unter DOS erlauben
    while (ldb(line,lp) == ' ') lp++;
    n = 0; while ((c = upc(ldb(line,lp))) && c != ' ' && c != '/' && !(c == '.' && n == 2 && (t1[0] == 0x4344))) { if (n < 78) stb(t1,n++,c); lp++; if (c == '\\' && n == 3 && t1[0] == 0x4344) { n = 2; lp--; break; } }
    stb(t1,n,0); if (n == 0) return;
    if (strcmp(t1,"ECHO") && strcmp(t1,"REM")) switches();
    if (n == 2 && ldb(t1,1) == ':') {
        i = ldb(t1,0) - 'A'; if (i >= ndrv) { err = E_DRV; perr(); return; }
        vok[i] = 0; if (mount(i)) { perr(); return; }
        drv = i; return;
    }
    for (i = 0; cmds[i]; i = i + 2) if (strcmp(cmds[i], t1) == 0) { f = cmds[i+1]; callp(f); if (err) perr(); return; }
    runprog(n);
}
int phdr[256];
int runprog(int n) {                                // NAME[.PRG] im aktuellen Verzeichnis, sonst im Startlaufwerk \BIN
    int h, i, k, e, dot; dot = 0; e = 0;
    for (i = 0; i < n; i++) { k = ldb(t1,i); if (k == '.') dot = 1; if (k == '\\' || k == '/') { dot = 0; e = 1; } if (k == ':') e = 1; }
    h = NONE;
    for (i = 0; i < 4 && h == NONE; i++) {
        if (dot && (i&1)) continue; if (e && i >= 2) break;
        fillw(t2,40,0); k = 0;
        if (i >= 2) { t2[0] = ('A'+bootdrv)<<8 | ':'; t2[1] = 0x5C42; t2[2] = 0x494E; t2[3] = 0x5C00; k = 7; }
        for (dot = dot; ldb(t1,k - (i >= 2 ? 7 : 0)) && k < 70; k++) stb(t2, k, ldb(t1, k - (i >= 2 ? 7 : 0)));
        if (!dot) { stb(t2,k++,'.'); if (i&1) { stb(t2,k++,'B'); stb(t2,k++,'A'); stb(t2,k++,'T'); } else { stb(t2,k++,'P'); stb(t2,k++,'R'); stb(t2,k++,'G'); } }
        err = 0; h = fopen(t2,0);
        if (h == NONE && err != E_NF && err != E_PATH) { perr(); return; }
    }
    if (h == NONE) { puts("Bad command or file name: "); puts(t1); nl(); err = 0; return; }
    k = strlen(t2);
    if (ldb(t2,k-1) == 'T' && ldb(t2,k-3) == 'B') { if (bath != NONE) fclose(bath); bath = h; return; }
    e = fsize(h,1) || fsize(h,0) > 0x6FC0 || fsize(h,0) < 16;
    if (!e) { fread(h, PROG-8, 64); if (err) { fclose(h); perr(); return; } }
    fclose(h);
    if (e || *(PROG-8) != 0x3634 || *(PROG-7) != 0x4458 || *(PROG-6) != PROG || *(PROG-3) > PTOP) { puts("Not a DOS/64 program\n"); return; }
    e = *(PROG-5); callp(e); brk = 0;
}

int pent(int e) {                                   // Name eines Eintrags ausgeben, liefert Laenge
    int i, c, n; n = 0;
    for (i = 0; i < 11; i++) { c = ldb(e,i); if (c == ' ') continue; if (i >= 8 && i == 8) { putc('.'); n++; } else if (i > 8 && ldb(e,8) == ' ') {} putc(c); n++; }
    return n;
}
int ename(int e, int b, int k) {                    // Name des Eintrags als "NAME.EXT" nach b ab Position k
    int i, c;
    for (i = 0; i < 11; i++) { c = ldb(e,i); if (c == ' ') continue; if (i == 8) stb(b,k++,'.'); stb(b,k++,c); }
    stb(b,k,0); return k;
}
int free_() {                                       // freie Cluster zaehlen
    int c, n, m; n = 0; m = vncl[pd] + 2;
    for (c = 2; c < m; c++) { if (fget(pd,c) == 0) n++; if (brk || fbd == NONE) break; }
    return n;
}
int pcl(int d, int n, int w) {                      // Clusterzahl als Bytes ausgeben
    int s; s = vsh[d] + 9; put32(n >> (16-s), n << s, w);
}
int c_dir() {
    int e, nf, nd, sh, sl, n, x, l, w;
    if (token(t1) == 0) { t1[0] = 0x2A2E; t1[1] = 0x2A00; }
    if (resolve(t1)) return;
    if ((*pn>>8) == '.') { if (enter()) return; fillw(pn,6,0x3F3F); }
    else if ((*pn>>8) == ' ') fillw(pn,6,0x3F3F);
    else if (!wild) { e = find(); if (err) return; if (e) if (e[5] & 16) { pc = swp(e[13]); fillw(pn,6,0x3F3F); } }
    puts(" Directory of "); putc('A'+pd); putc(':'); if (pd == drv && pc == cdc[pd]) { putc('\\'); puts(cwd+(pd<<5)); } else puts(pc ? "..." : "\\"); nl(); nl(); pgl = 2;
    nf = 0; nd = 0; sh = 0; sl = 0; w = 0; dopen(pd,pc);
    while (e = ddnext()) {
        if (!match(e)) continue;
        if (brk) return;
        if (e[5] & 16) nd++; else { nf++; x = swp(e[14]); sl = sl + x; if (sl < x) sh++; sh = sh + swp(e[15]); }
        if (sw & 128) {                              // /W
            n = pent(e); if (e[5] & 16) { putc('/'); n++; }
            if (++w == 5) { w = 0; nl(); if (page()) return; } else while (n++ < 16) putc(' ');
            continue;
        }
        n = pent(e); while (n++ < 14) putc(' ');
        if (e[5] & 16) puts("    <DIR>   "); else { put32(swp(e[15]), swp(e[14]), 11); putc(e[5] & 1 ? 'R' : ' '); }
        x = swp(e[12]); puts("  "); put2(x & 31); putc('.'); put2((x>>5) & 15); putc('.'); putn(1980 + (x>>9), 4);
        x = swp(e[11]); puts("  "); put2(x >> 11); putc(':'); put2((x>>5) & 63); nl();
        if (page()) return;
    }
    if (err) return;
    if (w) nl();
    if (nf + nd == 0) { err = E_NF; return; }
    putn(nf,6); puts(" file(s) "); put32(sh,sl,12); puts(" bytes\n"); putn(nd,6); puts(" dir(s)  "); 
    if (v16[pd] && !(sw & 64)) { puts("  (DF shows free space)\n"); return; }
    pcl(pd, free_(), 12); puts(" bytes free\n");
}
int c_cd() {
    int i, k, c, w;
    if (token(t1) == 0) { putc('A'+drv); putc(':'); putc('\\'); puts(cwd+(drv<<5)); nl(); return; }
    if (resolve(t1)) return; if (wild) { err = E_NAME; return; }
    if (enter()) return;
    cdc[pd] = pc; w = cwd + (pd<<5); i = 0; if (ldb(t1,1) == ':') i = 2;
    k = strlen(w); c = ldb(t1,i); if (c == '\\' || c == '/') k = 0;
    while (ldb(t1,i)) {
        c = ldb(t1,i); if (c == '\\' || c == '/') { i++; continue; }
        i = pname(t1,i);
        if (*pn == 0x2E2E) { while (k && ldb(w,k-1) != '\\') k--; if (k) k--; }
        else if ((*pn>>8) != '.') { if (k > 48) { cdc[pd] = 0; k = 0; err = E_PATH; break; } if (k) stb(w,k++,'\\'); k = ename(pn, w, k); }
    }
    stb(w,k,0);
}
int c_md() {
    int c, e, x1, x2, x3;
    if (token(t1) == 0) { err = E_NAME; return; }
    if (resolve(t1)) return; if (find()) { err = E_EXIST; return; } if (err) return;
    if ((*pn>>8) == ' ' || (*pn>>8) == '.' || wild) { err = E_NAME; return; }
    c = falloc(pd,0); if (c == 0) return;
    e = 0; if (clrcl(pd,c) == 0) e = newent(16);
    if (e == 0) { fset(pd,c,0); fflush(); return; }
    e[13] = swp(c); if (dsave()) return;
    fillw(dbuf,256,0); csec(pd,c,0); dbd = pd; dbh = csh; dbl = csl;
    fillw(dbuf,6,0x2020); fillw(dbuf+16,6,0x2020); dbuf[0] = 0x2E20; dbuf[16] = 0x2E2E; dbuf[5] = 0x2010; dbuf[21] = 0x2010;
    dbuf[13] = swp(c); dbuf[29] = swp(pc); stamp(dbuf); stamp(dbuf+16); dsave(); fflush();
}
int c_rd() {
    int e, c, i, s1;
    if (token(t1) == 0) { err = E_NAME; return; }
    if (resolve(t1)) return; e = 0; if (!wild && (*pn>>8) != '.' && (*pn>>8) != ' ') e = find();
    if (err) return; if (e == 0 || !(e[5] & 16)) { err = E_PATH; return; }
    c = swp(e[13]); if (c == cdc[pd] || c < 2) { err = E_DENY; return; }
    dopen(pd,c); while (e = ddnext()) if ((*e>>8) != '.') { err = E_NEMPTY; return; }
    if (err) return;
    e = find(); if (e) { *e = 0xE500 | (*e & 255); if (dsave()) return; fchfree(pd,c); fflush(); }
}
int c_type() {
    int h, c;
    if (token(t1) == 0) { err = E_NAME; return; }
    h = fopen(t1,0); if (h == NONE) return;
    while ((c = fgetc(h)) != NONE && c != 26 && !brk) { if (c == 10 || c == 9 || c >= 32 && c < 127) putc(c); else if (c != 13) putc('.'); 
        if (kbhit()) if (kbuf[kout] == 19) { getkey(); getkey(); } }
    fclose(h); if (outh == NONE && cx) nl();
}
int c_more() {
    int h, c;
    if (token(t1) == 0) { err = E_NAME; return; }
    h = fopen(t1,0); if (h == NONE) return;
    while ((c = fgetc(h)) != NONE && c != 26) {
        if (c == 10) { nl(); if (page()) break; } else if (c == 9 || c >= 32 && c < 127) { putc(c); if (cx == 0 && page()) break; } }
    fclose(h);
}
int srcd, srcc, spat[6], dpat[40], dl, sx1, sx2, sx3, nc;
int copy1(int src, int dst) {
    int h, g, n, r;
    h = fopen(src,0); if (h == NONE) return 1;
    g = fopen(dst,1); if (g == NONE) { n = err; fclose(h); err = n; return 1; }
    bank(0); r = 0;
    while (n = fread(h, 0x4000, 64)) { if (fwrite(g, 0x4000, n)) { r = 1; break; } if (brk) { r = 1; break; } }
    if (err) r = 1;
    n = err; fclose(h); if (r) hdt[g] = 2;
    if (fclose(g)) r = 1;
    if (r) { if (n == 0) n = err; err = 0; if (resolve(dst) == 0) if (g = find()) delent(g); err = n; }   // keine halben Dateien liegen lassen
    return r;
}
int splitdir(int s) { int i, k; k = 0; for (i = 0; ldb(s,i); i++) if (ldb(s,i) == '\\' || ldb(s,i) == '/' || ldb(s,i) == ':') k = i+1; return k; }
int full[48]; int full2[48];
int c_copy() {
    int e, i, k, isd, c;
    if (token(t1) == 0) { err = E_NAME; return; }
    if (token(dpat) == 0) { dpat[0] = 0x2E00; }
    if (resolve(dpat)) return;
    // Ziel ein Verzeichnis?
    isd = 0; c = *pn >> 8;
    if (c == ' ' || c == '.') isd = 1; else if (!wild) { e = find(); if (err) return; if (e) if (e[5] & 16) isd = 1; }
    if (wild) { stb(dpat, splitdir(dpat), 0); isd = 1; if (ldb(dpat,0) == 0) dpat[0] = 0x2E00; }
    dl = strlen(dpat); if (isd) { c = ldb(dpat,dl-1); if (c != '\\' && c != '/' && c != ':') { stb(dpat,dl++,'\\'); stb(dpat,dl,0); } }
    if (resolve(t1)) return;
    if (!wild) { e = find(); if (err) return; if (e) if (e[5] & 16) { k = strlen(t1); stb(t1,k++,'\\'); stb(t1,k++,'*'); stb(t1,k++,'.'); stb(t1,k++,'*'); stb(t1,k,0); if (resolve(t1)) return; } }
    if (wild && !isd) { err = E_PATH; return; }
    k = splitdir(t1); stb(t1,k,0); copyw(spat,pn,6); nc = 0; srcd = pd; srcc = pc; dopen(pd,pc);
    while (e = ddnext()) {
        copyw(pn,spat,6); if (!match(e) || (e[5] & 16)) continue;
        copyw(full,t1,40); ename(e,full,k); copyw(full2,dpat,40); if (isd) ename(e,full2,dl);
        sx1 = xc; sx2 = xs; sx3 = xi;
        if (sw & 0) {} 
        if (nc || wild) { puts(full); nl(); }
        if (copy1(full,full2)) return;
        nc++; dopen(srcd,srcc); xc = sx1; xs = sx2; xi = sx3;
        if (brk) return;
    }
    if (err) return; if (nc == 0) { err = E_NF; return; }
    putn(nc,6); puts(" file(s) copied\n");
}
int c_del() {
    int e, n, w; n = 0;
    if (token(t1) == 0) { err = E_NAME; return; }
    if (resolve(t1)) return;
    if ((*pn>>8) == ' ' || (*pn>>8) == '.') { err = E_NAME; return; }
    e = find(); if (err) return; if (e && !wild) if (e[5] & 16) { fillw(pn,6,0x3F3F); pc = swp(e[13]); }
    if (pn[0] == 0x3F3F && pn[4] == 0x3F3F) { puts("Delete all files, are you sure (Y/N)? "); if (!yes()) return; }
    dopen(pd,pc);
    while (e = ddnext()) if (match(e) && !(e[5] & 16)) { if (delent(e)) return; n++; if (brk) return; }
    if (err) return; if (n == 0) err = E_NF;
}
int npat[6];
int syscmd(int op, int s) {                          // MD und COPY fuer Programme
    copyw(line, s, 40); lp = 0; sw = 0; pgl = 0; err = 0;
    if (op) c_copy(); else c_md();
    if (err) { perr(); return 1; } return brk;
}
int c_ren() {
    int e, d, c, k, i, sd, sc, w1_[6];
    if (token(t1) == 0 || token(t2) == 0) { err = E_NAME; return; }
    if (resolve(t2)) return; sd = pd; sc = pc; copyw(npat,pn,6); if (wild) { err = E_NAME; return; }
    c = *pn >> 8;
    if (c == ' ' || c == '.') { if (enter()) return; sc = pc; npat[0] = 0; }
    else { e = find(); if (err) return; if (e) { if (!(e[5] & 16)) { err = E_EXIST; return; } sc = swp(e[13]); npat[0] = 0; } }
    if (resolve(t1)) return; if (wild || (*pn>>8) == '.' || (*pn>>8) == ' ') { err = E_NAME; return; }
    if (ldb(t2,1) != ':' && splitdir(t2) == 0 && npat[0]) { sd = pd; sc = pc; }      // REN alt neu: gleiches Verzeichnis
    if (sd != pd) { puts("Use COPY between drives\n"); return; }
    e = find(); if (err) return; if (e == 0) { err = E_NF; return; } if (isopen(e)) { err = E_DENY; return; }
    copyw(w1_, pn, 6);
    if (sc == pc) {
        if (npat[0] == 0) { err = E_EXIST; return; }
        copyw(e, npat, 5); e[5] = (npat[5] & 0xFF00) | (e[5] & 255); dsave(); return;
    }
    if (e[5] & 16) { err = E_DENY; return; }           // Verzeichnisse nur umbenennen
    copyw(full, e, 16); i = pc; pc = sc; if (npat[0]) copyw(pn,npat,6);
    if (find()) { err = E_EXIST; return; } if (err) return;
    e = newent(32); if (e == 0) return;
    copyw(e+6, full+6, 10); e[5] = (e[5] & 0xFF00) | (full[5] & 255); if (dsave()) return;
    pc = i; copyw(pn,w1_,6); e = find(); if (e) { *e = 0xE500 | (*e & 255); dsave(); } fflush();
}
int c_attr() {
    int e, m; m = 0;
    if (token(t1) == 0) { err = E_NAME; return; }
    if (strcmp(t1,"+R") == 0) m = 1; if (strcmp(t1,"-R") == 0) m = 2;
    if (m) if (token(t1) == 0) { err = E_NAME; return; }
    if (resolve(t1)) return; dopen(pd,pc);
    while (e = ddnext()) if (match(e)) {
        if (m && !(e[5] & 16)) { e[5] = m == 1 ? e[5] | 1 : e[5] & 0xFFFE; if (dsave()) return; }
        putc(e[5] & 1 ? 'R' : '-'); putc(e[5] & 16 ? 'D' : '-'); putc(' '); pent(e); nl(); if (page()) return;
    }
}
int num;
int getnum() {                                      // Zahl aus t1 ab num
    int c, n; n = 0; while ((c = ldb(t1,num)) >= '0' && c <= '9') { n = n*10 + c - '0'; num++; } if (c) num++; return n;
}
int c_date() {
    int d, m, y;
    if (token(t1) == 0) { put2(day_); putc('.'); put2(mon_); putc('.'); putn(year_,4); puts("   (set: DATE dd.mm.yyyy)\n"); return; }
    num = 0; d = getnum(); m = getnum(); y = getnum(); if (y < 100) y = y + 2000;
    if (d == 0 || m == 0 || m > 12 || d > mlen[m-1] + (m == 2 && (y&3) == 0) || y < 1980 || y > 2107) { puts("Invalid date\n"); return; }
    day_ = d; mon_ = m; year_ = y;
}
int c_time() {
    int h, m, s;
    if (token(t1) == 0) { put2(hour_); putc(':'); put2(min_); putc(':'); put2(sec_); puts("   (set: TIME hh:mm)\n"); return; }
    num = 0; h = getnum(); m = getnum(); s = getnum();
    if (h > 23 || m > 59 || s > 59) { puts("Invalid time\n"); return; }
    hour_ = h; min_ = m; sec_ = s;
}
int c_echo() { if (ldb(line,lp) == ' ') lp++; while (ldb(line,lp)) putc(ldb(line,lp++)); nl(); }
int c_ver() { puts("DOS/64 Version 1.0 - HP 64100A, CPU HP 5061-3011\n"); }
int c_rem() { }
int c_pause() { puts("Press any key . . ."); getkey(); nl(); }
int c_reboot() { puts("Rebooting ...\n"); fflush(); asm { DIR ; JMP 0x20 } }     // Einschaltroutine des ROMs
int c_mem() {
    puts("64 K words RAM: "); putn((PTOP-PROG)<<1,0); puts(" bytes for programs, 65536 bytes banked data memory\n");
}
int c_df() {
    int f, u; if (token(t1) == 0) { t1[0] = ('A'+drv)<<8 | ':'; t1[1] = 0; } 
    if (resolve(t1)) return; f = free_(); if (err) return; if (brk) return;
    puts("Drive "); putc('A'+pd); puts(v16[pd] ? ": FAT16" : ": FAT12"); nl();
    pcl(pd,vncl[pd],12); puts(" bytes total\n"); pcl(pd,vncl[pd]-f,12); puts(" bytes used\n"); pcl(pd,f,12); puts(" bytes free\n");
}
int c_drives() {
    int i; for (i = 0; i < ndrv; i++) {
        putc('A'+i); puts(":  ");
        if (dtyp[i] == T_FLP) puts("internal 5.25\" floppy");
        else { puts(dtyp[i] == T_CS80 ? "CS/80 disk" : "AMIGO disk"); puts(", HP-IB address "); putn(dadr[i],0); puts(" unit "); putn(dun[i],0); puts(", ID "); puthex(did[i],4); }
        nl(); }
}
int c_help() {
    puts("DIR [path] [/W]    list files (LS)          CD [path]          change directory\nMD path            make directory           RD path            remove directory\n");
    puts("TYPE file          show text (CAT)          MORE file          show page by page\nCOPY from to       copy files (CP)          DEL file           delete (RM)\n");
    puts("REN old new        rename or move (MV)      ATTRIB [+R|-R] f   write protection\nDATE, TIME         show or set clock        DF [d:]            free space\n");
    puts("DRIVES             list drives              MEM, VER, CLS, ECHO, PAUSE, REBOOT\n\nPrograms (\\BIN):\n");
    puts("EDIT file          text editor              TERM               serial terminal\nSEND file          send by XMODEM           RECV file          receive by XMODEM\n");
    puts("FORMAT d:          prepare a disk           DUMP file          hex view\nSYSDISK d:         make a system disk       BASIC file         compile BASIC program\nGPIB               HP-IB bus viewer         HWTEST             hardware test\nGames:  SNAKE  PACMAN  ASTEROID  TETRIS\n\n");
    puts("X:  changes drive.   cmd > file  and  cmd >> file  redirect output   *.BAT files\nKeys: arrows edit and recall, CTRL-C or RESET stops, CLR LINE clears the line.\n");
}

// Kern von FORMAT und SYSDISK
include "sys.c"
int a[40]; int s0[256]; int z[3100]; int tp; int fd;
int le(int o, int v) { stb(s0,o,v & 255); stb(s0,o+1,v >> 8); }
int wr(int d, int lo, int n, int buf) { if (dwrite(d,0,lo,n,buf)) { perr(); return 1; } return 0; }
int nosys() { asm {                          // wird auf Datentraeger ohne System kopiert (lageunabhaengig, < 64 Woerter, ohne Konstantenpool)
    LDA t1 ; STA a1,I ; LDA t2 ; STA a2,I ; LDA t3 ; STA a3,I ; LDA t4 ; STA a4,I ; LDA t5 ; STA a5,I ; LDA two ; STA PA
x:  STA R4 ; JMP x
    BARRIER
a1: WORD 0xFA18
a2: WORD 0xFA19
a3: WORD 0xFA1A
a4: WORD 0xFA1B
a5: WORD 0xFA1C
t1: WORD 0x4E4F
t2: WORD 0x2053
t3: WORD 0x5953
t4: WORD 0x5445
t5: WORD 0x4D20
two: WORD 2
} }
int trk(int v, int n) { while (n) { stb(z,tp++,v); n--; } }
int low(int d) {                                         // 35 Spuren x 2 Seiten x 16 Sektoren (0..15) zu 256 Byte, MFM
    int t, h, s, r;
    for (t = 0; t < 35; t++) {
        puts("\rFormatting track "); putn(t,0); puts(" ");
        for (h = 0; h < 2; h++) {
            tp = 0; trk(0x4E,80); trk(0,12); trk(0xF6,3); trk(0xFC,1); trk(0x4E,50);
            for (s = 0; s < 16; s++) {
                trk(0,12); trk(0xF5,3); trk(0xFE,1); trk(t,1); trk(h,1); trk(s,1); trk(1,1); trk(0xF7,1); trk(0x4E,22);
                trk(0,12); trk(0xF5,3); trk(0xFB,1); trk(0xE5,256); trk(0xF7,1); trk(0x4E,48);
            }
            trk(0x4E,100); if (tp & 1) trk(0x4E,1);
            r = fltrack(d,t,h,z,tp>>1);
            if (r) { puts(r == 2 ? "\nDisk is write protected\n" : "\nDrive not ready or write error\n"); return 1; }
            if (brk()) { puts("\nStopped\n"); return 1; }
        }
        for (h = 0; h < 2; h++) if (dread(d,0,(t<<4) + (h<<3),8,z)) {
            puts("\nBad track "); putn(t,0); puts(", side "); putn(h,0); puts(": "); perr();
            puts("Use double density (DD, 360 KB) disks. HD (1.2 MB) disks do not work reliably.\n"); return 1;
        }
    }
    puts("\rFormatting done, all tracks verified.\n"); return 0;
}
int format(int all) {                                    // all = 1: Systemdiskette. 0 = ok
    int sys, d, t, hi, lo, spc, sh, res, nf, root, spf, med, spt, hd, i, n, b, k, id;
    if (token(a) == 0 || ldb(a,1) != ':') { puts(all ? "SYSDISK d: [/Q]     makes a bootable disk with all programs   /Q = quick, keep sectors\n" : "FORMAT d: [/S] [/Q]     /S = make bootable   /Q = quick, keep sectors\n"); return 1; }
    d = (ldb(a,0) & 0xDF) - 'A'; if (d >= dskind(0,3)) { puts("Invalid drive\n"); return 1; }
    fd = d; sys = all || (sysinfo(14) & 8); dinval(); t = dskind(d,0); b = sysinfo(7);
    if (sys) {                               // alles pruefen, BEVOR etwas geloescht wird
        if (d == b) { puts("Cannot copy the system onto its own drive\n"); return 1; }
        if (dread(b,0,0,1,z)) { puts("System drive: "); perr(); return 1; }
        k = dskind(b,0) == 1 ? 35 : 32;
        if (z[2] != 0x4F53 || z[255] != 0x55AA || z[k+1] == 0) { puts("System drive has no system\n"); return 1; }
    }
    if (d == b) puts("*** This is the drive the system was started from! ***\n");
    if (dread(d,0,0,1,s0)) { puts("Drive cannot be read: "); perr(); puts("Continue anyway (Y/N)? "); if (!yes()) return 1; }
    else if (s0[255] == 0x55AA && s0[2] == 0x4F53 && s0[3] == 0x3634) puts("Disk contains a DOS/64 file system.\n");
    else {
        puts("WARNING: the disk is not a DOS/64 disk.\n"); n = 0; for (i = 0; i < 255; i++) if (s0[i] != s0[i+1]) n++;
        if (n) puts("It contains other data - possibly the ORIGINAL HP 64000 SYSTEM!\n");
    }
    puts("ALL DATA ON DRIVE "); putc('A'+d); puts(": WILL BE LOST. Type YES to continue: ");
    readline(a,8); if (a[0] != 0x5945 || a[1] != 0x5300)     // genau "YES": strcmp unterscheidet Gross/Klein nicht
    { puts("Cancelled\n"); return 1; }
    lo = dsize(d,0); hi = dsize(d,1); if (lo == 0 && hi == 0) { puts("Unknown disk size\n"); return 1; }
    nf = 2; res = 72; spc = 1; sh = 0; spt = 30; hd = 2; med = 0xE5;
    if (t == 1) { nf = 1; root = 64; spf = 3; med = 0xFD; spt = 16; }
    else if (t == 3) { nf = 1; root = 64; spf = 7; }
    else {
        root = 512; res = 110; spt = 32; hd = 7; med = 0xF8; if (hi > 7) { puts("Disk too large\n"); return 1; }
        while (hi >> sh) sh++;                            // Cluster so gross, dass die Anzahl in 16 Bit passt
        if (sh < 2) sh = 2; spc = 1 << sh;
        n = (hi << (16-sh)) | (lo >> sh); spf = (n >> 8) + 1;
        if (n < 4200) { puts("Disk too small\n"); return 1; }
    }
    fillw(s0,256,0); s0[0] = 0xEBFE; stb(s0,2,0x90); for (i = 0; i < 8; i++) stb(s0,3+i,ldb("DOS64   ",i));
    le(11,512); stb(s0,13,spc); le(14,res); stb(s0,16,nf); le(17,root); if (hi == 0) le(19,lo); else { le(32,lo); le(34,hi); }
    stb(s0,21,med); le(22,spf); le(24,spt); le(26,hd); if (t == 2) stb(s0,36,0x80); stb(s0,38,0x29);
    id = getticks(); le(39,id); le(41,sysinfo(13) + (sysinfo(12)<<8));
    for (i = 0; i < 11; i++) stb(s0,43+i,ldb("DOS64      ",i)); for (i = 0; i < 8; i++) stb(s0,54+i,ldb(t == 2 ? "FAT16   " : "FAT12   ",i));
    s0[255] = 0x55AA;
    if (t == 1) {                      // interne Laufwerke: Kennung fuer das Boot-ROM
        s0[13] = 0x0C45; s0[14] = 0x1234; n = 0; for (i = 0; i < 15; i++) n = n + s0[i];
        if (sys) for (i = 15; i < 35; i++) s0[i] = n; }
    if (t == 1 && !(sysinfo(14) & 2)) if (low(d)) return 1;
    puts("Writing file system ...\n");
    fillw(z,2048,0);
    n = nf*spf + (root>>4); i = res;
    while (n) { k = n > 8 ? 8 : n; if (wr(d,i,k,z)) return 1; i = i + k; n = n - k; if (brk()) { puts("Stopped\n"); return 1; } }
    fillw(z,256,0); z[0] = (med<<8) | 255; z[1] = t == 2 ? 0xFFFF : 0xFF00;
    for (i = 0; i < nf; i++) if (wr(d, res + i*spf, 1, z)) return 1;
    if (sys) {
        puts("Copying system ...\n");
        if (dread(b,0,0,1,z)) { perr(); return 1; }
        k = dskind(b,0) == 1 ? 35 : 32; id = t == 1 ? 35 : 32;
        if (z[2] != 0x4F53 || z[255] != 0x55AA || z[k+1] == 0) { puts("System drive has no system\n"); return 1; }
        n = (z[k+1] + z[k+3] + 2) >> 1; for (i = 0; i < 5; i++) s0[id+i] = z[k+i]; s0[id+4] = z[k+4] + (k == 35 ? 2 : 0) - (id == 35 ? 2 : 0); for (i = 128; i < 256; i++) s0[i] = z[i];
        if (n >= res) { puts("System too large\n"); return 1; }
        for (i = 1; i <= n; i = i + 8) { if (dread(b,0,i,8,z)) { perr(); return 1; } if (wr(d,i,8,z)) return 1; }
    } else if (t != 1) { s0[32] = 0x9100; s0[33] = 1; s0[34] = 0x9180; s0[35] = 1; s0[36] = 0x9100; k = nosys; for (i = 0; i < 64; i++) s0[128+i] = *(k+i); }
    if (wr(d,0,1,s0)) return 1;
    dinval(); puts("Format complete.\n"); return 0;
}

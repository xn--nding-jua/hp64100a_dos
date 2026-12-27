// DUMP datei - Hex-Anzeige
include "../sys.c"
int fn[40]; int b[8];
int main() {
    int h, c, n, i, l, r;
    if (token(fn) == 0) { puts("DUMP file\n"); return; }
    h = fopen(fn,0); if (h == NONE) { perr(); return; }
    l = 0; r = 0;
    do {
        for (n = 0; n < 16; n++) { c = fgetc(h); if (c == NONE) break; stb(b,n,c); }
        if (n == 0) break;
        puthex(l,4); puts("  ");
        for (i = 0; i < 16; i++) { if (i < n) puthex(ldb(b,i),2); else puts("  "); putc(' '); if (i == 7) putc(' '); }
        putc(' '); for (i = 0; i < n; i++) { c = ldb(b,i); putc(c < 32 || c > 126 ? '.' : c); }
        putc(10); l = l + 16;
        if (++r == 23 && sysinfo(15) == NONE) { r = 0; puts("-- more --"); if ((getkey()|32) == 'q') break; putc(13); }
        if (brk()) break;
    } while (n == 16);
    fclose(h);
}

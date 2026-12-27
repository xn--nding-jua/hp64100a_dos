// TERM - serielles Terminal mit Mitschnitt
include "../sys.c"
int fn[40];
int main() {
    int c, k, echo, h, t; echo = 0; h = NONE;
    puts("TERM   SK1 = local echo   SK2 = capture to file   SK8 or CTRL-] = exit\n");
    k = serstat(); if (!(k & 0x80)) puts("(DSR is off - check cable or partner)\n");
    serinit(0x4E);
    while (1) {
        while ((c = serget()) != NONE) {
            c = c & 127;
            if (h != NONE) if (c != 13) { if (c == 10) fputc(h,13); fputc(h,c); }
            if (c >= 32 && c < 127 || c == 10 || c == 13 || c == 8 || c == 9 || c == 7) putc(c);
        }
        if (!kbhit()) continue;
        k = getkey();
        if (k == K_F1+7 || k == 29) break;
        if (k == K_F1) { echo = !echo; puts(echo ? "[echo on]\n" : "[echo off]\n"); continue; }
        if (k == K_F1+1) {
            if (h != NONE) { fclose(h); h = NONE; puts("[capture closed]\n"); continue; }
            puts("\nCapture to file: "); if (readline(fn,40)) { h = fopen(fn,1); if (h == NONE) perr(); } continue; }
        if (k == K_F1+2) { serput(13); serput(10); continue; }
        if (k >= 128) { switch (k) { case K_UP: k = 'A'; break; case K_DOWN: k = 'B'; break; case K_RIGHT: k = 'C'; break; case K_LEFT: k = 'D'; break; default: continue; } serput(27); serput('['); serput(k); continue; }
        if (serput(k)) puts("[no CTS]");
        if (echo) { putc(k); if (k == 13) putc(10); }
    }
    if (h != NONE) if (fclose(h)) perr();
    nlx();
}
int nlx() { putc(10); }

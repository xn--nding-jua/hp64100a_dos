// RECV datei      - Datei per XMODEM (CRC oder Pruefsumme) empfangen.  /B: Fuellzeichen 1A am Ende behalten
// RECV /T datei   - reinen Text mitschreiben bis CTRL-Z oder CTRL-C
include "../xmodem.c"
int last[70]; int have;
int out_(int h, int n) { int i; for (i = 0; i < n; i++) if (fputc(h, ldb(last,i))) return 1; return 0; }
int main() {
    int h, c, n, i, try, mode, x, ok, a, b, done;
    if (token(fn) == 0) { puts("RECV [/T] [/B] file\n"); return; }
    h = fopen(fn,1); if (h == NONE) { perr(); return; }
    serinit(0x4E);
    if (sysinfo(14) & 16) {
        puts("Receiving text. End with CTRL-Z from the sender or CTRL-C here.\n"); n = 0;
        while (!brk()) { c = serget(); if (c == NONE) continue; if (c == 26) break; if (fputc(h,c)) break; if (++n == 0) putc('.'); if (c == 10) putc('.'); }
        if (fclose(h)) perr(); if (sysinfo(6)) puts("\nWARNING: characters lost"); putc(10); return;
    }
    puts("XMODEM receive - start the transfer on the other computer (CTRL-C = stop)\n");
    n = 1; try = 0; mode = 'C'; done = 0; have = 0; serput(mode);
    while (!done) {
        if (brk()) { serput(CAN); serput(CAN); serput(CAN); puts("\nStopped\n"); fclose(h); fdelete(fn); return; }
        c = rx(n == 1 && !have ? 150 : 500);
        if (c == EOT) { serput(ACK); done = 1; break; }
        if (c == CAN) { if (rx(50) == CAN) break; continue; }
        if (c != SOH) { if (c != NONE) purge(); if (++try > 20) break; if (n == 1 && !have && try > 4) mode = NAK; serput(n == 1 && !have ? mode : NAK); continue; }
        a = rx(50); b = rx(50); ok = (a + b) == 255;
        for (i = 0; i < 128; i++) { c = rx(50); if (c == NONE) { ok = 0; break; } stb(blk,i,c); }
        x = rx(50); if (mode == 'C') x = (x<<8) | rx(50);
        if (ok) { calc(blk); ok = mode == 'C' ? x == crc : x == sum; }
        if (!ok) { purge(); if (++try > 20) break; serput(NAK); continue; }
        try = 0;
        if (a == ((n-1) & 255) && have) { serput(ACK); continue; }        // Wiederholung
        if (a != (n & 255)) break;
        if (have) if (out_(h,128)) { serput(CAN); serput(CAN); perr(); break; }
        for (i = 0; i < 64; i++) last[i] = blk[i]; have = 1; serput(ACK); prog(n); n++;
    }
    if (done && have) { i = 128; if (!(sysinfo(14) & 4)) while (i && ldb(last,i-1) == 26) i--; if (out_(h,i)) done = 0; }
    if (fclose(h)) { perr(); done = 0; }
    if (done) { putc(13); putn(n-1,6); puts(" blocks received, file complete\n"); } else { puts("\nTransfer FAILED\n"); fdelete(fn); }
}

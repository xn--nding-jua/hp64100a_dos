// SEND datei - per XMODEM senden.   SEND /T datei - als Text mit XON/XOFF senden
include "../xmodem.c"
int main() {
    int h, c, n, i, try, mode, eof, a;
    if (token(fn) == 0) { puts("SEND [/T] file\n"); return; }
    h = fopen(fn,0); if (h == NONE) { perr(); return; }
    serinit(0x4E);
    if (sysinfo(14) & 16) {
        while ((c = fgetc(h)) != NONE && !brk()) {
            if (serget() == 19) { while (serget() != 17 && !brk()) ; }
            if (serput(c)) { puts("No CTS\n"); break; } }
        fclose(h); puts("Text sent\n"); return;
    }
    puts("XMODEM send - start receiving on the other computer (CTRL-C = stop)\n");
    mode = 0; while (!mode) { c = serget(); if (c == 'C' || c == NAK) mode = c; if (brk()) { fclose(h); return; } }
    n = 1; eof = 0;
    while (1) {
        if (eof) break;
        for (i = 0; i < 128; i++) { c = eof ? 26 : fgetc(h); if (c == NONE) { eof = 1; if (i == 0) break; c = 26; } stb(blk,i,c); }
        if (i == 0) break;
        calc(blk);
        for (try = 0; try < 10; try++) {
            serput(SOH); serput(n & 255); serput(255 - (n & 255)); for (i = 0; i < 128; i++) serput(ldb(blk,i));
            if (mode == 'C') { serput(crc >> 8); serput(crc & 255); } else serput(sum);
            do a = rx(500); while (a == 'C' && n == 1);
            if (a == ACK || a == CAN || brk()) break;
        }
        if (a != ACK) { serput(CAN); serput(CAN); fclose(h); puts("\nTransfer FAILED\n"); return; }
        prog(n); n++;
    }
    for (try = 0; try < 10; try++) { serput(EOT); if (rx(250) == ACK) break; }
    fclose(h); putc(13); putn(n-1,6); puts(" blocks sent\n");
}

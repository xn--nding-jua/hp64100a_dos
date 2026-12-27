include "sys.c"
const SOH=1, EOT=4, ACK=6, NAK=21, CAN=24;
int fn[40]; int blk[70]; int crc, sum;
int rx(int tm) {                                // Byte mit Zeitlimit (Ticks)
    int t, c; t = getticks();
    while ((c = serget()) == NONE) if (getticks() - t > tm || brk()) return NONE;
    return c;
}
int calc(int b) {                               // CRC-16/CCITT und Summe ueber 128 Bytes
    int i, k, c; crc = 0; sum = 0;
    for (i = 0; i < 128; i++) { c = ldb(b,i); sum = sum + c; crc = crc ^ (c<<8);
        for (k = 8; k; k--) if (crc & 0x8000) crc = (crc<<1) ^ 0x1021; else crc = crc << 1; }
    sum = sum & 255;
}
int purge() { while (rx(15) != NONE) ; }
int prog(int n) { if ((n & 7) == 0) { putc(13); putn(n,6); puts(" blocks"); } }

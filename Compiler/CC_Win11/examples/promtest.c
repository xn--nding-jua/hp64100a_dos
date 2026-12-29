/* Tests the PROM programmer card HP 64501A together with the module 64502A.
   Same tests as 01-27 in HP's service manual 64500-90910, tables 4-1 and 4-2.
   Use ONLY the module 64502A, socket EMPTY and nothing connected to it. */
#include <stdio.h>
#include <dos64.h>

/* The bus is active low: use ~ for all values */
#define PP_DATA  0x4000                 /* write DW0-7, read DR0-7 */
#define PP_VOLT  0x5000                 /* write voltage VP3, read module ID and overload */
#define PP_ADDR  0x6000                 /* write A0-A15 */
#define PP_TIMER 0x7000                 /* write: restart the 0.5 s safety timer */

/* address outputs, bits to check, expected bits */
unsigned t[] = {
    0xFFFF, 0x20, 0x20,  0xFFFF, 0x40, 0x40,  0xEFFF, 0x20, 0x00,  0xDFFF, 0x40, 0x00,
    0xFFFF, 0x01, 0x01,  0xBFFF, 0x01, 0x00,  0xFFFF, 0x10, 0x10,  0xFFFF, 0x1E, 0x10,
    0x7FFF, 0x10, 0x00,  0x7FFF, 0x1E, 0x04,  0x7FFE, 0x1E, 0x1E,  0x7FFD, 0x1E, 0x1C,
    0x7FFB, 0x1E, 0x1A,  0x7FF7, 0x1E, 0x18,  0x7FEF, 0x1E, 0x16,  0x7FDF, 0x1E, 0x14,
    0x7FBF, 0x1E, 0x12,  0x7F7F, 0x1E, 0x10,  0x7EFF, 0x1E, 0x0E,  0x7DFF, 0x1E, 0x0C,
    0x7BFF, 0x1E, 0x0A,  0x77FF, 0x1E, 0x08,  0x3FFF, 0x1E, 0x06
};
int card, col;

unsigned test(unsigned addr, unsigned data, unsigned reg)
{
    unsigned v;
    outport(10, 1, card << 8);
    poke(PP_TIMER, 0);
    poke(PP_VOLT, ~0);                  /* 1.2 V */
    poke(PP_ADDR, ~addr);
    poke(PP_DATA, ~data);
    delay(2);
    v = ~peek(reg) & 0xFF;
    bank(0);
    return v;
}

int show(int n, unsigned v, unsigned mask, unsigned want)
{
    int bad = (v & mask) != want;
    printf("%02X:%02X %s", n, v, bad ? "BAD" : "ok ");
    if (++col % 6) printf("   "); else putchar('\n');
    return bad;
}

int main(void)
{
    int s, n, i, b1 = 0, b2 = 0, b3 = 0;
    unsigned v, m;

    card = -1;
    for (s = 0; s < 10; s++) {
        outport(10, 0, s << 8);
        v = peek(0x4000);
        bank(0);
        if (v == 0x1000) card = s;
    }
    if (card < 0) {
        puts("No PROM programmer control card (ID 1000) found");
        return 1;
    }
    printf("64501A in slot %d. Test:value read\n", card);
    for (n = 0; n < 23; n++) {
        v = test(t[n * 3], 0, PP_VOLT);
        i = show(n + 1, v, t[n * 3 + 1], t[n * 3 + 2]);
        if (n < 4) b1 += i; else b2 += i;
    }
    for (n = 0; n < 16; n++) {
        m = 1 << (n >> 1);
        v = test(0x7FFF, n & 1 ? ~m & 0xFF : m, PP_DATA);
        b3 += show(n + 0x18, v, m, n & 1 ? 0 : m);
    }
    test(0, 0xFF, PP_DATA);
    printf("\nControl card 01-04: %d bad\nModule 05-17:       %d bad\nData pins 18-27:    %d bad\n", b1, b2, b3);
    if (b1) puts("-> Card does not store outputs: timer/reset or decoder on the 64501A");
    else if (b2 > 9) puts("-> Card works, module does not answer: cable or +5 V of the module");
    else if (b2 + b3) puts("-> Card and module answer, single parts are bad");
    else puts("-> Everything works");
    return 0;
}

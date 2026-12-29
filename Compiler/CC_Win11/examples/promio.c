/* Looks for the PROM programmer control card (HP 64501A) and shows the
   data pins D0-D7 of the programmer module 64502A as inputs.
   Remove any EPROM from the socket first! Connect a data pin to GND
   (socket pin 12): its bit must change from 1 to 0. CTRL-C ends. */
#include <stdio.h>
#include <dos64.h>

/* Card registers, visible after the slot has been selected. The bus is active low: use ~ */
#define PP_DATA  0x4000                 /* write DW0-7, read DR0-7 */
#define PP_VOLT  0x5000                 /* write voltage VP3, read module ID and overload */
#define PP_ADDR  0x6000                 /* write A0-A15 */
#define PP_TIMER 0x7000                 /* write: restart the 0.5 s safety timer */

int main(void)
{
    int s, i, card = -1;
    unsigned id, in, old = 0xFFFF;

    for (s = 0; s < 10; s++) {
        outport(10, 0, s << 8);         /* slot s, read identification */
        id = peek(0x4000);
        bank(0);
        if (id != 0 && id != 0xFFFF) printf("Slot %d: ID %04X\n", s, id);
        if (id == 0x1000) card = s;
    }
    if (card < 0) {
        puts("No PROM programmer control card (ID 1000) found");
        return 1;
    }
    printf("PROM programmer in slot %d\n", card);
    puts("D7..D0, CTRL-C ends");
    while (!brk()) {
        outport(10, 1, card << 8);      /* slot, normal access */
        poke(PP_TIMER, 0);
        poke(PP_VOLT, ~0x00);           /* lowest voltage, 1.2 V */
        poke(PP_ADDR, ~0x0000);         /* all address outputs low */
        poke(PP_DATA, ~0xFF);           /* 1 = driver off, pin can be used as input */
        delay(1);
        in = ~peek(PP_DATA) & 0xFF;
        bank(0);
        if (in != old) {
            for (i = 7; i >= 0; i--) putchar(in >> i & 1 ? '1' : '0');
            putchar('\n');
            old = in;
        }
    }
    return 0;
}

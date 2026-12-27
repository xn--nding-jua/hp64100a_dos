/* Systemfunktionen; erwartet simuliertes Messgeraet an Adresse 9 und die Platte an 0 */
#include <stdio.h>
#include <string.h>
#include <dos64.h>
int main(int argc, char **argv) {
    char b[80], *o = "x*IDN?"; int i; unsigned t; FILE *f;
    printf("argc %d", argc); for (i = 0; i < argc; i++) printf(" [%s]", argv[i]); printf(" opt %d %d\n", option('X'), option('Y'));
    printf("hpib %d %d %d", hpib_write(0, "x", 1), hpib_read(0, b, 10, 4), hpib_poll(0)); printf(" %d", hpib_write(9, o + 1, 5)); i = hpib_read(9, b, 79, 12); if (i > 0) { b[i] = 0; printf(" %d %s\n", i, b); } printf("trig %d poll %d no %d\n", hpib_trigger(9), hpib_poll(9), hpib_write(12, "x", 1));
    vputs(70, 3, "abc"); printf("scr %c%c\n", vgetc(71, 3), vgetc(72, 3)); bank(1); poke(0x4000, 1234); bank(0); poke(0x4000, 77); bank(1); printf("bank %d ", peek(0x4000)); bank(0); printf("%d\n", peek(0x4000));
    t = ticks(); delay(25); t = ticks() - t; printf("delay %d\n", t >= 25 && t < 28); printf("mkdir %d\n", mkdir("\\CCD")); f = fopen("\\CCD\\A.TXT", "w"); fputs("hallo\n", f); fclose(f); printf("copy %d\n", copyfile("\\CCD\\A.TXT", "\\CCD\\B.TXT")); f = fopen("\\CCD\\B.TXT", "r"); fgets(b, 80, f); fclose(f); printf("%s", b);
    fillwords(wordaddr(b), 3, 0x4142); b[6] = 0; puts(b); return 0;
}

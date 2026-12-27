/* Reads an HP-IB instrument and writes the values to a file: MEASURE address count file */
#include <stdio.h>
#include <stdlib.h>
#include <dos64.h>

int main(int argc, char **argv)
{
    char reply[80];
    int adr, n, i, r;
    float v, sum = 0;
    FILE *f;

    if (argc != 4) {
        puts("MEASURE address count file");
        return 1;
    }
    adr = atoi(argv[1]);
    n = atoi(argv[2]);
    f = fopen(argv[3], "w");
    if (!f) {
        perror(argv[3]);
        return 1;
    }
    for (i = 1; i <= n && !brk(); i++) {
        hpib_trigger(adr);
        r = hpib_read(adr, reply, sizeof reply - 1, 12);    /* wait 3 seconds at most */
        if (r < 0) {
            puts(r == -2 ? "This address is a disk drive" : "No answer from the instrument");
            break;
        }
        reply[r] = 0;
        v = atof(reply);
        sum += v;
        printf("%3d  %10.4f\n", i, v);
        fprintf(f, "%d;%.4f\n", i, v);
        delay(50);                                          /* one second */
    }
    fclose(f);
    if (i > 1)
        printf("Average %.4f\n", sum / (i - 1));
    return 0;
}

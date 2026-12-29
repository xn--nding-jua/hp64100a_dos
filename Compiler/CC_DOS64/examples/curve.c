/* Draws a curve. CURVE file shows the values written by MEASURE, without a file a decaying oscillation */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <dos64.h>

#define MAX 500
float v[MAX];

int main(int argc, char **argv)
{
    char text[80], *p;
    float lo, hi;
    int n = 0, i, x, y, ox, oy;
    FILE *f;

    if (argc > 1) {
        f = fopen(argv[1], "r");
        if (!f) {
            perror(argv[1]);
            return 1;
        }
        while (n < MAX && fgets(text, sizeof text, f)) {
            p = strchr(text, ';');                  /* number;value  or only  value */
            v[n++] = atof(p ? p + 1 : text);
        }
        fclose(f);
    } else {
        puts("Calculating ...");
        for (n = 0; n < 70; n++)
            v[n] = exp(-n / 25.0) * cos(n / 4.0);
    }
    if (n < 2) {
        puts("At least 2 values are needed");
        return 1;
    }
    lo = hi = v[0];
    for (i = 1; i < n; i++) {
        if (v[i] < lo) lo = v[i];
        if (v[i] > hi) hi = v[i];
    }
    if (hi == lo)
        hi = lo + 1;

    cls();
    line(9, 0, 9, 46);                              /* axes */
    line(9, 46, 79, 46);
    sprintf(text, "%8.3g", hi);
    vputs(0, 0, text);
    sprintf(text, "%8.3g", lo);
    vputs(0, 22, text);
    for (i = 0; i < n; i++) {
        x = 10 + (int)((long)i * 69 / (n - 1));
        y = 45 - (int)((v[i] - lo) / (hi - lo) * 45 + 0.5);
        if (i)
            line(ox, oy, x, y);
        ox = x;
        oy = y;
    }
    sprintf(text, "%d values. Press any key", n);
    vputs(10, 24, text);
    getch();
    cls();
    return 0;
}

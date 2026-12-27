#include <stdio.h>
#include <stdlib.h>
#include <math.h>
int main(void) {
    float x = 3.25, y; int i = 7; long l = 100000; double d = 0.1;
    printf("%f %.2f %8.3f|%-8.1f|%e %g %g %g\n", x, 2.0 / 3, -x, x, 12345.678, 0.0001, 1e10, 100.0);
    printf("%.0f %.0f %.3f %g %g %G\n", 0.5, 99.6, 0.0004, 1.0 / 3, 0.00001234, 1e-20);
    printf("%d %ld %u\n", (int)(x * i), (long)(l * 1.5), (unsigned)40000.0); y = i; y += 0.5; y *= 2; printf("%f %f\n", y, d * 3 + l);
    printf("%.5f %.5f %.5f %.5f\n", sqrt(2), sin(1), cos(1), tan(1)); printf("%.5f %.5f %.5f %.5f\n", atan(1) * 4, exp(1), log(10), pow(2, 0.5));
    printf("%.4f %.4f %.4f %.4f %g\n", asin(0.5), acos(0.5), atan2(-1, -1), log10(1000), pow(2, 10)); printf("%g %g %g %g\n", floor(-2.5), ceil(-2.5), fmod(10.5, 3), fabs(-4));
    printf("%g %g %g %g\n", atof("3.14"), atof("-2.5e3"), atof("1e-10"), sinh(1)); sscanf("2.75 -1e2", "%f %f", &x, &y); printf("%g %g %d\n", x, y, x > y); printf("%g %g\n", 1 / (x - x), sqrt(-1)); if (x) puts("true"); if (!(x - x)) puts("zero");
    printf("%.3f %.3f %.4f\n", sin(100), cos(-30), exp(-5.5)); return 0;
}

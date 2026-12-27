#include <math.h>
#include <ctype.h>
#include <stdlib.h>
float fabs(float x) { return __float(__bits(x) & 0x7FFFFFFF); }
float ldexp(float x, int n) { unsigned long b = __bits(x); int e = (unsigned)(b >> 16) >> 7 & 255; if (!e || e == 255) return x; e += n; if (e <= 0) return 0; if (e >= 255) return __float(b & 0x80000000 | 0x7F800000); return __float(b & 0x807FFFFF | (unsigned long)((unsigned)e << 7) << 16); }
float frexp(float x, int *e) { unsigned long b = __bits(x); int k = (unsigned)(b >> 16) >> 7 & 255; if (!k || k == 255) { *e = 0; return x; } *e = k - 126; return __float(b & 0x807FFFFF | 0x3F000000); }
float floor(float x) { float r; if (fabs(x) >= 8388608.0f) return x; r = (long)x; return r > x ? r - 1 : r; }
float ceil(float x) { return -floor(-x); }
float fmod(float x, float y) {
    float a = fabs(x), b = fabs(y), t; int ea, eb, n; if (b == 0) return __float(0x7FC00000);
    while (a >= b) { frexp(a, &ea); frexp(b, &eb); n = ea - eb; t = ldexp(b, n); if (t > a) t = ldexp(b, n - 1); a -= t; } return x < 0 ? -a : a;
}
float sqrt(float x) { float r; int e, i; if (x < 0) return __float(0x7FC00000); if (x == 0) return 0; r = frexp(x, &e); if (e & 1) { r *= 2; e--; } r = ldexp(0.59016f + 0.41731f * r, e / 2); for (i = 0; i < 3; i++) r = 0.5f * (r + x / r); return r; }
static float ksin(float x) { float z = x * x; return x + x * z * (-1.6666654611e-1f + z * (8.3321608736e-3f - z * 1.9515295891e-4f)); }
static float kcos(float x) { float z = x * x; return 1 - 0.5f * z + z * z * (4.166664568298827e-2f + z * (-1.388731625493765e-3f + z * 2.443315711809948e-5f)); }
static float sc(float x, int q) {            // Winkel auf -pi/4..pi/4 bringen, q = Quadrant
    float k = floor(x * 0.636619772f + 0.5f); q += (int)(long)fmod(k, 4) + 4; x = ((x - k * 1.5703125f) - k * 4.837512969970703e-4f) - k * 7.549789948768648e-8f;
    x = q & 1 ? kcos(x) : ksin(x); return q & 2 ? -x : x;
}
float sin(float x) { return sc(x, 0); }
float cos(float x) { return sc(x, 1); }
float tan(float x) { return sc(x, 0) / sc(x, 1); }
float atan(float x) {
    float y = 0, z; int g = x < 0; if (g) x = -x; if (x > 2.414213562f) { y = 1.5707963268f; x = -1 / x; } else if (x > 0.4142135624f) { y = 0.7853981634f; x = (x - 1) / (x + 1); }
    z = x * x; y += (((8.05374449538e-2f * z - 1.38776856032e-1f) * z + 1.99777106478e-1f) * z - 3.33329491539e-1f) * z * x + x; return g ? -y : y;
}
float atan2(float y, float x) { if (x == 0) return y > 0 ? 1.5707963268f : y < 0 ? -1.5707963268f : 0; if (x > 0) return atan(y / x); return y < 0 ? atan(y / x) - 3.1415926536f : atan(y / x) + 3.1415926536f; }
float asin(float x) { return atan2(x, sqrt((1 - x) * (1 + x))); }
float acos(float x) { return atan2(sqrt((1 - x) * (1 + x)), x); }
float exp(float x) {
    float k; if (x > 88.72f) return HUGE_VAL; if (x < -87.3f) return 0; k = floor(x * 1.44269504088896341f + 0.5f); x = x - k * 0.693359375f + k * 2.12194440e-4f;
    return ldexp(1 + x + x * x * (5.0000001201e-1f + x * (1.6666665459e-1f + x * (4.1665795894e-2f + x * (8.3334519073e-3f + x * (1.3981999507e-3f + x * 1.9875691500e-4f))))), (int)(long)k);
}
float log(float x) {
    float z, y; int e; if (x < 0) return __float(0x7FC00000); if (x == 0) return -HUGE_VAL; x = frexp(x, &e); if (x < 0.707106781f) { e--; x = x + x - 1; } else x = x - 1;
    z = x * x; y = ((((((((7.0376836292e-2f * x - 1.1514610310e-1f) * x + 1.1676998740e-1f) * x - 1.2420140846e-1f) * x + 1.4249322787e-1f) * x - 1.6668057665e-1f) * x + 2.0000714765e-1f) * x - 2.4999993993e-1f) * x + 3.3333331174e-1f) * x * z;
    y = y - 2.12194440e-4f * e - 0.5f * z; return x + y + 0.693359375f * e;
}
float log10(float x) { return log(x) * 0.4342944819f; }
float pow(float x, float y) {
    float r = 1; long n; if (y == 0) return 1; if (x == 0) return y > 0 ? 0 : HUGE_VAL;
    if (y == floor(y) && fabs(y) < 1024) { n = (long)fabs(y); while (n) { if (n & 1) r *= x; n >>= 1; if (n) x *= x; } return y < 0 ? 1 / r : r; }
    if (x < 0) return __float(0x7FC00000); return exp(y * log(x));
}
float sinh(float x) { float e = exp(x); return (e - 1 / e) * 0.5f; }
float cosh(float x) { float e = exp(x); return (e + 1 / e) * 0.5f; }
float tanh(float x) { float e; if (x > 9) return 1; if (x < -9) return -1; e = exp(2 * x); return (e - 1) / (e + 1); }
static const float big[] = { 1e32f, 1e16f, 1e8f, 1e4f, 1e2f, 1e1f }, sml[] = { 1e-31f, 1e-15f, 1e-7f, 1e-3f, 1e-1f, 1e0f };
float __frexp10(float x, int *e) { int i, k = 32, n = 0; for (i = 0; i < 6; i++, k >>= 1) { if (x >= big[i]) { x /= big[i]; n += k; } else if (x < sml[i]) { x *= big[i]; n -= k; } } *e = n; return x; }
float strtod(const char *s, char **end) {
    unsigned long m = 0; int e = 0, g = 0, n = 0, dot = 0, i, k = 32; const char *z = s; float r; while (isspace(*s)) s++; if (*s == '-') { g = 1; s++; } else if (*s == '+') s++;
    for (;; s++) { if (*s == '.' && !dot) { dot = 1; continue; } if (!isdigit(*s)) break; n = 1; if (m < 100000000) { m = m * 10 + (unsigned)(*s - '0'); if (dot) e--; } else if (!dot) e++; }
    if (n) z = s; if (n && (*s | 32) == 'e') { int x = 0, q = 0; s++; if (*s == '-') { q = 1; s++; } else if (*s == '+') s++; if (isdigit(*s)) { while (isdigit(*s)) { if (x < 1000) x = x * 10 + *s - '0'; s++; } z = s; e += q ? -x : x; } }
    r = m; if (end) *end = (char *)z; if (m) { if (e > 40) r = HUGE_VAL; else if (e < -50) r = 0; else { if (e < -38) { r /= 1e10f; e += 10; } for (i = 0; i < 6; i++, k >>= 1) { if (e >= k) { r *= big[i]; e -= k; } else if (-e >= k) { r /= big[i]; e += k; } } } } return g ? -r : r;
}
float atof(const char *s) { return strtod(s, 0); }

// IEEE 754 mit einfacher Genauigkeit, gerundet zur naechsten geraden Zahl. Denormalisierte Zahlen gelten als 0.
#define U unsigned long
#define EXP(a) ((unsigned)((a) >> 16) >> 7 & 255)
static float pack(unsigned s, int e, U m) {   // m: 24 Bit Mantisse + 6 Schutzbits (Bit 29 = fuehrende 1), s = Vorzeichen 0x8000
    U r; unsigned g = (unsigned)m & 63;
    m = m >> 6; if (g > 32 || g == 32 && ((unsigned)m & 1)) { m++; if (m & 0x1000000) { m >>= 1; e++; } }
    if (e >= 255) r = 0x7F800000; else if (e <= 0) r = 0; else r = (m & 0x7FFFFF) | (U)((unsigned)e << 7) << 16;
    return __float(r | (U)s << 16);
}
static U shrs(U m, int n) { U r; if (n > 31) return m != 0; r = m >> n; if (r << n != m) r |= 1; return r; }      // Bits, die hinausfallen, merken
float __fadd(float x, float y) {
    U a = __bits(x), b = __bits(y), t; unsigned s, sb; int ea, eb;
    if ((a & 0x7FFFFFFF) < (b & 0x7FFFFFFF)) { t = a; a = b; b = t; }
    s = (unsigned)(a >> 16) & 0x8000; sb = (unsigned)(b >> 16) & 0x8000; ea = EXP(a); eb = EXP(b);
    if (ea == 255) { if (a << 9 || eb == 255 && s != sb) return __float(0x7FC00000); return __float(a); }
    if (eb == 0) { if (ea == 0) return __float((U)(s & sb) << 16); return __float(a); }
    a = (a & 0x7FFFFF | 0x800000) << 6; b = shrs((b & 0x7FFFFF | 0x800000) << 6, ea - eb);
    if (s == sb) { a += b; if (a & 0x40000000) { a = shrs(a, 1); ea++; } }
    else { a -= b; if (!a) return __float(0); while (!(a & 0x20000000)) { a <<= 1; ea--; } }
    return pack(s, ea, a);
}
float __fneg(float x) { return __float(__bits(x) ^ 0x80000000); }
float __fsub(float x, float y) { return __fadd(x, __fneg(y)); }
float __fmul(float x, float y) {
    U a = __bits(x), b = __bits(y), h, m; unsigned s = (unsigned)((a ^ b) >> 16) & 0x8000, ah, al, bh, bl; int ea = EXP(a), eb = EXP(b);
    if (ea == 255 || eb == 255) { if (ea == 255 && a << 9 || eb == 255 && b << 9 || !ea || !eb) return __float(0x7FC00000); return __float((U)(s | 0x7F80) << 16); }
    if (!ea || !eb) return __float((U)s << 16);
    a = a & 0x7FFFFF | 0x800000; b = b & 0x7FFFFF | 0x800000;                          // 24 x 24 Bit aus Teilen zu 12 Bit
    ah = (unsigned)(a >> 12); al = (unsigned)a & 0xFFF; bh = (unsigned)(b >> 12); bl = (unsigned)b & 0xFFF;
    m = (U)ah * bl + (U)al * bh; b = (U)al * bl; h = (U)ah * bh + (m >> 12); m = ((m & 0xFFF) << 12) + b; h += m >> 24; m &= 0xFFFFFF;    // Produkt = h * 2^24 + m
    ea += eb - 126; a = h << 6 | m >> 18; if (a & 0x20000000) { if (m & 0x3FFFF) a |= 1; } else { a = h << 7 | m >> 17; ea--; if (m & 0x1FFFF) a |= 1; }
    return pack(s, ea, a);
}
float __fdiv(float x, float y) {
    U a = __bits(x), b = __bits(y), q; unsigned s = (unsigned)((a ^ b) >> 16) & 0x8000; int ea = EXP(a), eb = EXP(b), i;
    if (ea == 255) return __float(a << 9 || eb == 255 ? 0x7FC00000 : (U)(s | 0x7F80) << 16); if (eb == 255) return __float(b << 9 ? 0x7FC00000 : (U)s << 16);
    if (!eb) return __float(ea ? (U)(s | 0x7F80) << 16 : 0x7FC00000); if (!ea) return __float((U)s << 16);
    a = a & 0x7FFFFF | 0x800000; b = b & 0x7FFFFF | 0x800000; ea = ea - eb + 127; if (a < b) { a <<= 1; ea--; }
    q = 0; for (i = 0; i < 30; i++) { q += q; if (a >= b) { a -= b; q |= 1; } a += a; } if (a) q |= 1; return pack(s, ea, q);
}
int __fcmp(float x, float y) {                // -1, 0, 1;  NaN ist zu allem ungleich (Ergebnis 2)
    U a = __bits(x), b = __bits(y); unsigned sa = (unsigned)(a >> 16) & 0x8000, sb = (unsigned)(b >> 16) & 0x8000;
    a &= 0x7FFFFFFF; b &= 0x7FFFFFFF; if (a > 0x7F800000 || b > 0x7F800000) return 2; if (a < 0x800000) a = 0; if (b < 0x800000) b = 0;
    if (a == b && (sa == sb || !a)) return 0; if (sa != sb) return sa ? -1 : 1; return a > b == !sa ? 1 : -1;
}
float __uitof(U v) {
    int e = 156; if (!v) return __float(0); while (!(v & 0xFF000000)) { v <<= 8; e -= 8; } while (!(v & 0x80000000)) { v <<= 1; e--; } e += 2;
    return pack(0, e, shrs(v, 2));
}
float __itof(long v) { if (v < 0) return __fneg(__uitof(-(U)v)); return __uitof(v); }
U __ftoui(float x) { U a = __bits(x), r; int e = EXP(a) - 150; if (e < -23) return 0; r = a & 0x7FFFFF | 0x800000; if (e > 8) return 0xFFFFFFFF; r = e >= 0 ? r << e : r >> -e; return a & 0x80000000 ? -r : r; }
long __ftoi(float x) { U a = __bits(x), r; int e = EXP(a) - 150; if (e < -23) return 0; r = a & 0x7FFFFF | 0x800000; if (e > 7) r = 0x80000000; else { r = e >= 0 ? r << e : r >> -e; if (a & 0x80000000) r = -r; } return r; }

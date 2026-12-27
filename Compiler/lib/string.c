#include <string.h>
#include <stdlib.h>
#include <ctype.h>
#define W(p) (0x8000u | (unsigned)(p) >> 1)
void *memcpy(void *d, const void *s, size_t n) {
    char *a = d; const char *b = s;
    if (!(((unsigned)a | (unsigned)b) & 1)) { size_t w = n >> 1; if (w) __wcopy(W(a), W(b), w); if (n & 1) a[n-1] = b[n-1]; return d; }
    while (n--) *a++ = *b++; return d;
}
void *memmove(void *d, const void *s, size_t n) {
    char *a = d; const char *b = s;
    if ((unsigned)a <= (unsigned)b || (unsigned)a >= (unsigned)b + n) return memcpy(d, s, n);
    while (n--) a[n] = b[n]; return d;
}
void *memset(void *d, int c, size_t n) {
    char *a = d;
    if (n && ((unsigned)a & 1)) { *a++ = c; n--; }
    if (n >> 1) __wfill(W(a), n >> 1, (c & 255) << 8 | (c & 255)); if (n & 1) a[n-1] = c; return d;
}
int memcmp(const void *a, const void *b, size_t n) { const char *p = a, *q = b; while (n--) { if (*p != *q) return *p - *q; p++; q++; } return 0; }
void *memchr(const void *s, int c, size_t n) { const char *p = s; c = c & 255; while (n--) { if (*p == c) return (void *)p; p++; } return 0; }
size_t strlen(const char *s) { const char *p = s; while (*p) p++; return p - s; }
char *strcpy(char *d, const char *s) { char *p = d; while (*p++ = *s++) ; return d; }
char *strncpy(char *d, const char *s, size_t n) { char *p = d; while (n && *s) { *p++ = *s++; n--; } while (n) { *p++ = 0; n--; } return d; }
char *strcat(char *d, const char *s) { strcpy(d + strlen(d), s); return d; }
char *strncat(char *d, const char *s, size_t n) { char *p = d + strlen(d); while (n && *s) { *p++ = *s++; n--; } *p = 0; return d; }
int strcmp(const char *a, const char *b) { while (*a && *a == *b) { a++; b++; } return *a - *b; }
int strncmp(const char *a, const char *b, size_t n) { while (n && *a && *a == *b) { a++; b++; n--; } return n ? *a - *b : 0; }
int stricmp(const char *a, const char *b) { while (*a && toupper(*a) == toupper(*b)) { a++; b++; } return toupper(*a) - toupper(*b); }
char *strchr(const char *s, int c) { c = c & 255; while (*s != c) if (!*s++) return 0; return (char *)s; }
char *strrchr(const char *s, int c) { const char *r = 0; c = c & 255; do if (*s == c) r = s; while (*s++); return (char *)r; }
char *strstr(const char *s, const char *t) { size_t n = strlen(t); for (;; s++) { if (!strncmp(s, t, n)) return (char *)s; if (!*s) return 0; } }
size_t strspn(const char *s, const char *t) { size_t n = 0; while (s[n] && strchr(t, s[n])) n++; return n; }
size_t strcspn(const char *s, const char *t) { size_t n = 0; while (s[n] && !strchr(t, s[n])) n++; return n; }
char *strpbrk(const char *s, const char *t) { s += strcspn(s, t); return *s ? (char *)s : 0; }
char *strtok(char *s, const char *t) {
    static char *nx; char *r;
    if (s) nx = s; if (!nx) return 0; nx += strspn(nx, t); if (!*nx) { nx = 0; return 0; }
    r = nx; nx += strcspn(nx, t); if (*nx) *nx++ = 0; else nx = 0; return r;
}
char *strdup(const char *s) { char *p = malloc(strlen(s) + 1); return p ? strcpy(p, s) : 0; }

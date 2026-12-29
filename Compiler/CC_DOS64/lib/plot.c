// Grafik aus Textzeichen: jede Zelle hat oben (') und unten (.) einen Punkt, beide zusammen sind :
#include <dos64.h>
static int cell(int x, int y) { int c; if ((unsigned)x > 79 || (unsigned)y > 49) return -1; c = vgetc(x, y >> 1); return c == '\'' ? 1 : c == '.' ? 2 : c == ':' ? 3 : 0; }
static void put(int x, int y, int c) { vputc(x, y >> 1, " '.:"[c]); }
void plot(int x, int y) { int c = cell(x, y); if (c >= 0) put(x, y, c | (y & 1 ? 2 : 1)); }
void unplot(int x, int y) { int c = cell(x, y); if (c > 0) put(x, y, c & (y & 1 ? 1 : 2)); }
int point(int x, int y) { int c = cell(x, y); return c > 0 && (c & (y & 1 ? 2 : 1)) != 0; }
void line(int x1, int y1, int x2, int y2) {              // Bresenham
    int dx = x2 - x1, dy = y2 - y1, sx = 1, sy = 1, e, f;
    if (dx < 0) { dx = -dx; sx = -1; } if (dy < 0) { dy = -dy; sy = -1; } e = dx - dy;
    while (1) { plot(x1, y1); if (x1 == x2 && y1 == y2) return; f = e * 2; if (f > -dy) { e -= dy; x1 += sx; } if (f < dx) { e += dx; y1 += sy; } }
}

/* A ball on the screen, controlled with the arrow keys. Q ends the program */
#include <dos64.h>

int main(void)
{
    int x = 40, y = 12, dx = 1, dy = 1, i;

    cls();
    for (i = 0; i < 80; i++) {
        vputc(i, 0, '#');
        vputc(i, 24, '#');
    }
    vputs(28, 0, " Arrow keys, Q = quit ");
    while (!kbhit() || (getch() | 32) != 'q') {
        vputc(x, y, ' ');
        if (keydown(KD_LEFT))  dx = -1;
        if (keydown(KD_RIGHT)) dx = 1;
        if (keydown(KD_UP))    dy = -1;
        if (keydown(KD_DOWN))  dy = 1;
        x += dx;
        y += dy;
        if (x <= 0 || x >= 79) { dx = -dx; beep(); }
        if (y <= 1 || y >= 23) dy = -dy;
        vputc(x, y, 'O');
        delay(3);
    }
    cls();
    return 0;
}

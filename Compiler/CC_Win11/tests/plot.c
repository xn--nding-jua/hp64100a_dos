/* Zeichenfunktionen; der Bildschirm wird vom PC aus mit einer eigenen Rechnung verglichen */
#include <dos64.h>
int main(void) {
    int i, bad = 0; cls(); line(0, 0, 79, 49); line(79, 0, 0, 49); line(3, 40, 3, 10); line(20, 45, 60, 45); line(-30, 60, 100, -20); line(70, 5, 75, 44); line(5, 5, 5, 5);
    for (i = 30; i < 50; i++) unplot(i, 45); plot(80, 0); plot(-1, 5); plot(0, 50); plot(3, -1); unplot(90, 90);
    if (!point(79, 49) || point(35, 45) || !point(25, 45) || point(80, 1) || point(-1, -1)) bad = 1; vputs(30, 0, bad ? "BAD" : "GOOD"); getch(); cls(); return 0;
}

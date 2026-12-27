/* Eigene Namen, die auch in der Bibliothek vorkommen */
#include <stdio.h>
#include <string.h>
int line = 5; char plot[10] = "abc"; int point; long delay(long x) { return x * 2; } unsigned strlen(const char *s) { return 99; }
int main(void) { char b[20]; line++; strcpy(b, "xy"); strcat(b, plot); point = strlen(b); printf("%d %s %d %ld|%-5s|\n", line, b, point, delay(70000), "ab"); return 0; }

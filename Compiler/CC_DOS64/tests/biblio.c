/* Selbsttest der Bibliothek */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
int bad, cnt;
#define T(x) do { cnt++; if (!(x)) { bad++; printf("line %d: %s\n", __LINE__, #x); } } while (0)
int ga[5] = { 1, 2, 3 };
int main(void)
{
    int i, j, a[10]; char buf[40], *s;
    s = "hello"; T(strlen(s) == 5 && s[4] == 'o' && *s == 'h' && "abc"[1] == 'b' && *(s + 1) == 'e'); strcpy(buf, s); strcat(buf, " w" "orld"); T(!strcmp(buf, "hello world")); T(strchr(buf, 'w') == buf + 6 && strrchr(buf, 'o') == buf + 7 && strstr(buf, "lo w") == buf + 3 && !strstr(buf, "xyz")); T(strcmp("a", "b") < 0 && strncmp("abc", "abd", 2) == 0 && stricmp("HeLLo", "hello") == 0);
    memmove(buf + 1, buf, 11); T(!strncmp(buf, "hhello", 6)); memcpy(buf + 1, "XYZ", 3); T(!strncmp(buf, "hXYZlo", 6)); memset(buf + 3, '-', 4); T(!memcmp(buf, "hXY----", 7)); strcpy(buf, "a,b;;c"); s = strtok(buf, ",;"); T(*s == 'a'); s = strtok(0, ",;"); T(*s == 'b'); s = strtok(0, ",;"); T(*s == 'c' && !strtok(0, ",;"));
    { char *m[20], *z; unsigned f0 = _heapfree(); for (i = 0; i < 20; i++) { m[i] = malloc(i * 7 + 1); T(m[i] != 0); memset(m[i], i, i * 7 + 1); } for (i = 0; i < 20; i += 2) free(m[i]); for (i = 1; i < 20; i += 2) T(m[i][0] == i && m[i][i * 7] == i); m[0] = calloc(30, 2); T(m[0][59] == 0); m[1] = realloc(m[1], 200); T(m[1][7] == 1); free(m[0]); for (i = 1; i < 20; i += 2) free(m[i]); T(_heapfree() == f0); T(!malloc(60000)); z = strdup("dup"); T(!strcmp(z, "dup")); free(z); }
    T(atoi(" -123x") == -123 && atol("1234567") == 1234567 && strtol("0x1F", &s, 0) == 31 && *s == 0 && strtoul("777", 0, 8) == 511 && strtol("zz", &s, 10) == 0); T(!strcmp(itoa(-321, buf, 10), "-321") && !strcmp(ltoa(1000000, buf, 10), "1000000") && !strcmp(utoa(255, buf, 2), "11111111"));
    T(isalpha('Z') && !isalpha('[') && isdigit('5') && isspace('\t') && toupper('q') == 'Q' && tolower('Q') == 'q' && ispunct('!') && isxdigit('f') && !isxdigit('g'));
    srand(1); i = rand(); j = rand(); T(i >= 0 && j >= 0 && i != j); srand(1); T(rand() == i);
    sprintf(buf, "%d|%5d|%-5d|%05d", -5, 42, 42, -42); T(!strcmp(buf, "-5|   42|42   |-0042")); sprintf(buf, "%u|%x|%X|%o|%c|%%", 65535u, 255, 255, 8, 'z'); T(!strcmp(buf, "65535|ff|FF|10|z|%")); sprintf(buf, "%s|%8s|%-8s|%.2s", "ab", "cd", "ef", "ghi"); T(!strcmp(buf, "ab|      cd|ef      |gh"));
    sprintf(buf, "%ld|%lu|%lx|%+d|% d|%#x", -2147483647L - 1, 4294967295ul, 0xABCDEF12ul, 5, 6, 255); T(!strcmp(buf, "-2147483648|4294967295|abcdef12|+5| 6|0xff")); sprintf(buf, "%*d|%.3d|%-*d|", 4, 7, 5, 3, 1); T(!strcmp(buf, "   7|005|1  |")); T(snprintf(buf, 5, "%s", "abcdefgh") == 8 && !strcmp(buf, "abcd"));
    { char w[10]; int h; long z; unsigned o; T(sscanf(" 12 -99999 abc ff", "%d %ld %s %x", &i, &z, w, &o) == 4 && i == 12 && z == -99999 && !strcmp(w, "abc") && o == 255); T(sscanf("x=5,y", "x=%d,%c", &h, w) == 2 && h == 5 && *w == 'y'); T(sscanf("q", "%d", &h) == 0); T(sscanf("", "%d", &h) == EOF); T(sscanf("ab12", "%[a-z]%d", w, &h) == 2 && h == 12); }
    { FILE *f = fopen("cctest.tmp", "w"); T(f != 0); fprintf(f, "line %d\nsecond\n", 1); fputs("end", f); T(fclose(f) == 0); f = fopen("cctest.tmp", "a"); fputc('!', f); fclose(f); f = fopen("cctest.tmp", "r"); T(fgets(buf, 40, f) && !strcmp(buf, "line 1\n")); T(fscanf(f, "%s", buf) == 1 && !strcmp(buf, "second")); fgetc(f); T(fgets(buf, 40, f) && !strcmp(buf, "end!")); T(!fgets(buf, 40, f) && feof(f)); fclose(f); T(remove("cctest.tmp") == 0 && !fopen("cctest.tmp", "r"));
      f = fopen("cctest.bin", "wb"); T(fwrite(ga, 2, 5, f) == 5); fputc(10, f); fclose(f); f = fopen("cctest.bin", "rb"); T(fread(a, 2, 5, f) == 5 && a[2] == 3 && fgetc(f) == 10 && fgetc(f) == EOF); fclose(f); remove("cctest.bin"); }
    printf("%d tests, %d errors\n", cnt, bad); return 0;
}

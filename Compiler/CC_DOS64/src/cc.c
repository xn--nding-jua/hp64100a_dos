/* CC.PRG: Kommandozeile lesen, Steuerblock fuellen, erste Phase starten */
#include "cc.h"
static int there(int d) { static char n[] = "C:\\CC\\CC1.PRG"; int h; n[0] = d; h = __syscall(9, wordaddr(n), 0); if (h == -1) return 0; __syscall(12, h); return 1; }
int main(int argc, char **argv) {
    int i, d, n = 0; unsigned p = 0; char b[84], f[80], *s; static char t[96];
    if (argc < 2) {
        print("CC " VERSION " - C compiler for DOS/64\n\nCC file.C [more files] [name.PRG] [/C] [/M]\n\n  .C and .S files are compiled, .O files are linked in\n  name.PRG   name of the program (default: name of the first file)\n  -Dname=val define a macro      -Idir  additional include directory\n  /C         compile only, keep the .O files\n  /M         write a list of all addresses to name.MAP\n  /R         needed for recursion across several source files\n");
        return 1;
    }
    bank(0); for (i = CB; i < CB + 0x80; i++) poke(i, 0); poke(C_SRC, -1);
    d = 'A' + __syscall(25, 7); if (!there(d)) { d = 'A' + __syscall(25, 1); if (!there(d)) fatal("directory \\CC not found"); }
    poke(C_HOME, d); poke(C_SRC, -1); poke(C_OPT, (option('C') ? O_COMP : 0) | (option('M') ? O_MAP : 0) | (option('K') ? O_KEEP : 0) | (option('R') ? O_REC : 0));
    for (i = 1; i < argc; i++) {
        s = argv[i]; for (d = 0; f[d] = s[d]; d++) if (s[0] != '-') f[d] = upc(s[d]);
        if (f[0] != '-') { while (d && f[d] != '.' && f[d] != '\\') d--; if (f[d] != '.') ext(f, "C"); if (!extis(f, 'C') && !extis(f, 'S') && !extis(f, 'O') && (slen(f) < 5 || f[slen(f)-1] != 'G')) { print(f); fatal(": unknown kind of file"); } if (f[slen(f)-1] != 'G') n++; }
        for (d = 0; f[d]; d++) t[p++] = f[d]; t[p++] = 0; if (p > 90) fatal("command line too long");
    }
    if (!n) fatal("no source file"); t[p++] = 0; for (i = 0; i < 48; i++) poke(C_ARGS + i, t[i*2] << 8 | t[i*2+1]);
    nextsrc(); return 0;
}

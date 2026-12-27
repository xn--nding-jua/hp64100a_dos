// SYSDISK d: [/Q]   macht aus dem laufenden System eine startfaehige Diskette mit allen Programmen
include "../format.c"
int cmd[40];
int txt(int s, int c, int k) { int i; for (i = 0; c = ldb(s,i); i++) stb(cmd,k++,c); stb(cmd,k,0); return k; }
int main() {
    int b, k; b = 'A' + sysinfo(7);
    if (format(1)) return;
    puts("Copying programs ...\n");
    cmd[0] = ('A'+fd)<<8 | ':'; txt("\\BIN",0,2); if (syscmd(0,cmd)) return;
    cmd[0] = b<<8 | ':'; k = txt("\\BIN\\*.* ",0,2); stb(cmd,k++,'A'+fd); txt(":\\BIN",0,k);
    if (syscmd(1,cmd)) { puts("System disk is NOT complete.\n"); return; }
    puts("System disk ready. Set the rear switches to start from it.\n");
}

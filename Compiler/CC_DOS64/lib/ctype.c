int isdigit(int c) { return (unsigned)(c - '0') < 10; }
int isupper(int c) { return (unsigned)(c - 'A') < 26; }
int islower(int c) { return (unsigned)(c - 'a') < 26; }
int isalpha(int c) { return (unsigned)((c | 32) - 'a') < 26; }
int isalnum(int c) { return (unsigned)((c | 32) - 'a') < 26 || (unsigned)(c - '0') < 10; }
int isspace(int c) { return c == 32 || (unsigned)(c - 9) < 5; }
int isxdigit(int c) { return (unsigned)(c - '0') < 10 || (unsigned)((c | 32) - 'a') < 6; }
int isprint(int c) { return (unsigned)(c - 32) < 95; }
int isgraph(int c) { return (unsigned)(c - 33) < 94; }
int iscntrl(int c) { return (unsigned)c < 32 || c == 127; }
int ispunct(int c) { return isgraph(c) && !isalnum(c); }
int toupper(int c) { return (unsigned)(c - 'a') < 26 ? c - 32 : c; }
int tolower(int c) { return (unsigned)(c - 'A') < 26 ? c + 32 : c; }

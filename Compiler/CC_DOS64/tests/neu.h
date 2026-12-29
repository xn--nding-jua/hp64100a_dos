#ifndef NEU_H
#define NEU_H
int get(void); int getc2(void); int getcommon(void); int twice(int); int third(int, int, int); int callback(int (*f)(int, int), int n); int cb_local(int, int);
enum { E0, E1 = 5, offs }; 
#if defined(NEU_H) && (E9 + 1 == 1) && !defined FOO && 'A' == 65
#else
#error wrong
#endif
#endif

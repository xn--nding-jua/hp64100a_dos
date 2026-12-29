#include "neu.h"
#include "neu.h"
int shared = 77; char sharedc = 'S'; int common; static int counter = 3;
int get(void) { return shared; } int getc2(void) { return sharedc; } int getcommon(void) { return common + counter - 3; }
int callback(int (*f)(int, int), int n) { return f(n, n); } int cb_local(int a, int b) { return a * b; }

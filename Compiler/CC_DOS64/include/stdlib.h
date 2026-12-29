#ifndef _STDLIB_H
#define _STDLIB_H
#include <stddef.h>
#define RAND_MAX 32767
#define EXIT_SUCCESS 0
#define EXIT_FAILURE 1
void *malloc(size_t n); void *calloc(size_t n, size_t size); void *realloc(void *p, size_t n); void free(void *p);
size_t _heapfree(void);                                     /* largest block malloc can return */
int atoi(const char *s); long atol(const char *s); float atof(const char *s);
long strtol(const char *s, char **end, int base); unsigned long strtoul(const char *s, char **end, int base); float strtod(const char *s, char **end);
char *itoa(int v, char *buf, int base); char *utoa(unsigned v, char *buf, int base); char *ltoa(long v, char *buf, int base);
int rand(void); void srand(unsigned seed);
int abs(int v); long labs(long v);
void exit(int code); void abort(void);
void qsort(void *base, size_t n, size_t size, int (*cmp)(const void *, const void *));
void *bsearch(const void *key, const void *base, size_t n, size_t size, int (*cmp)(const void *, const void *));
#endif

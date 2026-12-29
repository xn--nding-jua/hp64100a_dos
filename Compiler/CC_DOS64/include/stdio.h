#ifndef _STDIO_H
#define _STDIO_H
#include <stddef.h>
#include <stdarg.h>
#define EOF (-1)
#define BUFSIZ 512
#define FOPEN_MAX 8
typedef struct { int h, mode, back, bin; } FILE;            /* mode: 0 closed, 1 read, 2 write; +16 end of file, +32 error */
extern FILE __file[8];
#define stdin (&__file[0])
#define stdout (&__file[1])
#define stderr (&__file[2])
FILE *fopen(const char *name, const char *mode);            /* "r" "w" "a", with b = binary; text mode converts CR LF to \n */
int fclose(FILE *f); int fgetc(FILE *f); int fputc(int c, FILE *f); int ungetc(int c, FILE *f);
char *fgets(char *s, int n, FILE *f); int fputs(const char *s, FILE *f);
size_t fread(void *p, size_t size, size_t n, FILE *f); size_t fwrite(const void *p, size_t size, size_t n, FILE *f);
int feof(FILE *f); int ferror(FILE *f); void clearerr(FILE *f); int fflush(FILE *f); int remove(const char *name); void perror(const char *s);
int getchar(void); int putchar(int c); int puts(const char *s); char *gets(char *s);
int printf(const char *f, ...); int fprintf(FILE *o, const char *f, ...); int sprintf(char *s, const char *f, ...); int snprintf(char *s, size_t n, const char *f, ...);
int vprintf(const char *f, va_list a); int vfprintf(FILE *o, const char *f, va_list a); int vsprintf(char *s, const char *f, va_list a); int vsnprintf(char *s, size_t n, const char *f, va_list a);
int scanf(const char *f, ...); int fscanf(FILE *i, const char *f, ...); int sscanf(const char *s, const char *f, ...);
#define getc(f) fgetc(f)
#define putc(c, f) fputc(c, f)
#endif

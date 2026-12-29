#undef assert
#ifdef NDEBUG
#define assert(x) ((void)0)
#else
void __assert(const char *x, const char *file, int line);
#define assert(x) ((x) ? (void)0 : __assert(#x, __FILE__, __LINE__))
#endif

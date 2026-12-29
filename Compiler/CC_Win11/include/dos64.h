#ifndef _DOS64_H
#define _DOS64_H
/* Direct access to DOS/64 and the hardware of the HP 64100A */

/* ---- Screen, 80 x 25. Attribute characters occupy one position and are valid up to the next attribute */
#define NORMAL  0x80
#define INVERSE 0x90
#define UNDERLINE 0xA0
void cls(void); void gotoxy(int x, int y);
void putch(int c);                                          /* like putchar */
void vputc(int x, int y, int c);                            /* writes directly to the screen memory, no scrolling, cursor stays */
void vputs(int x, int y, const char *s); int vgetc(int x, int y);

/* ---- Graphics made of ' . and : with 80 x 50 points. x 0-79, y 0-49, 0/0 is at the top left.
   Points outside the screen are ignored. A point replaces text in the same position */
void plot(int x, int y); void unplot(int x, int y); int point(int x, int y);        /* set, clear, test */
void line(int x1, int y1, int x2, int y2);                  /* coordinates from -8000 to 8000 */

/* ---- Keyboard */
int kbhit(void); int getch(void);                           /* getch: without echo, special keys see below */
int keydown(int kd);                                        /* is this key held down right now? */
int brk(void);                                              /* CTRL-C pressed? */
#define K_UP 0x80
#define K_DOWN 0x81
#define K_LEFT 0x82
#define K_RIGHT 0x83
#define K_PGUP 0x84
#define K_PGDN 0x85
#define K_INS 0x88
#define K_DEL 0x89
#define K_F1 0x8A                                           /* soft keys SK1 to SK8 = K_F1 .. K_F1+7 */
#define KD_UP 94
#define KD_DOWN 126
#define KD_LEFT 110
#define KD_RIGHT 111
#define KD_SPACE 118

/* ---- Time: 50 ticks per second (60 with 60 Hz mains) */
unsigned ticks(void); void delay(unsigned ticks); void beep(void);

/* ---- RS-232, speed and format are set by the rear switches */
void ser_init(int mode);                                    /* 0x4E = 8 bits, no parity, 1 stop bit */
int ser_get(void);                                          /* -1 = nothing received */
int ser_put(int c);                                         /* 0 = ok, 1 = timeout */

/* ---- HP-IB. Addresses of disk drives are refused with -2 */
int hpib_write(int adr, const char *s, int n);              /* sends n bytes with EOI, 0 = ok, -1 = error. A missing device is not always noticed */
int hpib_read(int adr, char *buf, int max, int quarters);   /* up to EOI or LF, at most 256 bytes; time limit in 0.25 s; number of bytes, -1 = no answer */
int hpib_poll(int adr); int hpib_clear(int adr); int hpib_trigger(int adr); int hpib_srq(void);

/* ---- Files and commands */
int mkdir(const char *path); int copyfile(const char *from, const char *to);
int option(int letter);                                     /* was /X given in the command line? */

/* ---- Memory. Word addresses; 4000-7FFF exists twice (bank 0 and 1) and is free for programs */
void bank(int n);
#define peek(w) __peek(w)
#define poke(w, v) __poke(w, v)
#define wordaddr(p) (0x8000u | (unsigned)(p) >> 1)          /* pointer to an even address -> word address */
void copywords(unsigned to, unsigned from, unsigned n); void fillwords(unsigned at, unsigned n, unsigned v);
#define inport(pa, reg) __in(pa, reg)                       /* I/O registers, both arguments constant */
#define outport(pa, reg, v) __out(pa, reg, v)
#define disable() __di()
#define enable() __ei()
#endif

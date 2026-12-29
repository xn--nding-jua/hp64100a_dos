/* CC - C-Compiler, der unter DOS/64 auf dem HP 64100A laeuft. Gemeinsame Festlegungen aller Phasen.
   CC.PRG   Kommandozeile
   CC1.PRG  Praeprozessor                      NAME.C  -> CC1.TMP (Token)
   CC2.PRG  Syntax und Deklarationen           CC1.TMP -> CC2.TMP (Baeume ohne Typen), Zeichenketten nach NAME.O
   CC3.PRG  Typpruefung, Rechnen mit Konstanten CC2.TMP -> CC3.TMP (Baeume mit Typen), Daten nach NAME.O
   CC4.PRG  Codeerzeugung                      CC3.TMP -> NAME.O
   CC5.PRG  Binder                             *.O, \CC\LIB -> NAME.PRG
   CCA.PRG  Assembler                          NAME.S  -> NAME.O
   Jede Phase laedt die naechste ueber sich selbst. Was erhalten bleiben muss, steht in den Speicherbaenken. */
#include <dos64.h>
#define VERSION "1.0"

/* ---- Bank 0: 4000 Namen, Typen und Symbole (aufwaerts), 7900 Puffer, 7E00 Steuerblock, 7E80 Grundtypen, 7FC0 Lader */
#define HASH    0x4000                  /* 128 Listenkoepfe */
#define PRE     0x4080                  /* Adressen der vorab eingetragenen Namen: Schluesselwoerter, dann N_... */
#define NAMES   0x40C0
#define BTOP    0x78FF
#define OBUF    0x7900                  /* 256 Woerter: Objektdatei */
#define WBUF    0x7A00                  /* 512 Woerter: Ausgabe */
#define RBUF    0x7C00                  /* 512 Woerter: Eingabe */
#define CB      0x7E00
#define C_OPT   (CB+0)                  /* Schalter */
#define C_SRC   (CB+1)                  /* Nummer der laufenden Quelldatei */
#define C_TOP   (CB+2)                  /* erstes freies Wort hinter den Namen */
#define C_HOME  (CB+3)                  /* Laufwerksbuchstabe von \CC */
#define C_ERR   (CB+4)
#define C_TAB   (CB+5)                  /* Untergrenze der Tabellen in Bank 1 */
#define C_USE   (CB+6)                  /* Formate in Zeichenketten: 1 Kommazahlen, 2 long */
#define C_NAM   (CB+7)                  /* erstes freies Wort hinter den Namen (ohne Typen und Symbole) */
#define C_ARGS  (CB+0x10)               /* Argumente, je mit 0 beendet, Ende: leere Zeichenkette (als Bytes) */
#define C_FILE  (CB+0x40)               /* Name der laufenden Quelldatei */
#define C_PHASE (CB+0x70)               /* Pfad der naechsten Phase */
#define STUB    0x7FC0
#define O_COMP  1                       /* /C nur uebersetzen */
#define O_MAP   2                       /* /M Adressliste */
#define O_KEEP  4                       /* /K Zwischendateien behalten */
#define O_REC   8                       /* /R Funktionen auch fuer Rekursion ueber Dateigrenzen vorbereiten */

/* ---- Name: Kopf und gepackter Text */
#define N_NEXT  0
#define N_SYM   1
#define N_TAG   2
#define N_MAC   3
#define N_KW    4
#define N_STR   5

/* ---- Token (CC1.TMP). Einzelzeichen = ASCII, Namen = Adresse 4000-7FFF, 8000+Zeile */
#define T_END   0
#define T_ARROW 0x80
#define T_INC   0x81
#define T_DEC   0x82
#define T_SHL   0x83
#define T_SHR   0x84
#define T_LE    0x85
#define T_GE    0x86
#define T_EQ    0x87
#define T_NE    0x88
#define T_LAND  0x89
#define T_LOR   0x8A
#define T_PASTE 0x8B
#define T_ELL   0x8C
#define T_ASS   0x90                    /* += -= *= /= %= &= |= ^= <<= >>= */
#define T_KW    0x100
#define T_NUM   0x200                   /* + 1 u, 2 l, 4 hex/oktal; 2 Woerter */
#define T_FLT   0x208                   /* 2 Woerter */
#define T_STR   0x300                   /* Bytezahl, Bytes */
#define T_FILE  0x301                   /* Name */
enum { K_AUTO = T_KW, K_BREAK, K_CASE, K_CHAR, K_CONST, K_CONTINUE, K_DEFAULT, K_DO, K_DOUBLE, K_ELSE, K_ENUM, K_EXTERN, K_FLOAT, K_FOR, K_GOTO, K_IF, K_INLINE, K_INT, K_LONG, K_REGISTER, K_RETURN, K_SHORT, K_SIGNED, K_SIZEOF, K_STATIC, K_STRUCT, K_SWITCH, K_TYPEDEF, K_UNION, K_UNSIGNED, K_VOID, K_VOLATILE, K_WHILE, K_BOOL,
       K_SYSCALL, K_IN, K_OUT, K_PEEK, K_POKE, K_BITS, K_TOFLOAT, K_EXIT, K_DI, K_EI, K_WCOPY, K_WFILL, K_LAST };
#define NKW     (K_LAST - T_KW)
#define N_VA    (NKW + 0)               /* __va */
#define N_FFMT  (NKW + 1)               /* __ffmt */
#define N_SFLT  (NKW + 2)
#define N_LFMT  (NKW + 3)

/* ---- Typen (Klassen) */
enum { VOID, CHAR, SCHAR, INT, UINT, LONG, ULONG, FLOAT, PTR, ARR, STRUCT, FUNC };

/* ---- Baumknoten in Praefixform, jeweils ein Wort op * 16 + Typklasse und dahinter:
   E_NUM Wert (1 oder 2 Woerter)   E_VAR, E_SA, E_FN Bezug, Nummer, Abstand (CC2.TMP: Typ)   E_HOLD Nummer
   E_ASSOP, E_POSTOP, E_BUILT, E_SCOPY ein Wort (Operator bzw. Nummer, Funktion, Groesse)   E_DOT Name   CC2.TMP: E_CAST Typ
   dann die Unterbaeume. Binaeroperatoren in der Reihenfolge von T_ASS */
enum { E_NONE, E_NUM, E_VAR, E_SA, E_FN, E_HOLD, E_DEREF, E_CAST, E_NEG, E_NOT, E_LNOT, E_PLUS, E_ADDR, E_SIZEOF, E_DOT, E_BITS,
       E_ADD, E_SUB, E_MUL, E_DIV, E_MOD, E_AND, E_OR, E_XOR, E_SHL, E_SHR,
       E_EQ, E_NE, E_LT, E_GT, E_LE, E_GE, E_LAND, E_LOR,
       E_COND, E_COMMA, E_ASSIGN, E_ASSOP, E_POSTOP, E_SCOPY, E_CALL, E_ARG, E_BUILT };
/* Anweisungen, dahinter:  FUNC Name Nummer Parameter Typ   END Marken [Variablen..]   LABEL, JUMP Marke   TRUE, FALSE Marke Baum
   SWITCH Marke Baum   CASES Anzahl (Wert Wert Marke).. Marke   DATA Name Nummer Variable   ELEM Abstand Typ Baum   CHARS Abstand Anzahl Bytes   EDATA Typ */
enum { S_EOF = 1, S_FUNC, S_END, S_EXPR, S_LABEL, S_JUMP, S_TRUE, S_FALSE, S_RET, S_RETV, S_SWITCH, S_CASES, S_DATA, S_ELEM, S_CHARS, S_EDATA, S_FILE };
/* 8000 + Zeile vor einer Anweisung = Zeilennummer */

/* ---- Objektdatei */
#define R_UNIT  1                       /* Beginn einer Uebersetzungseinheit */
#define R_FUNC  2
#define R_DATA  3
#define R_BSS   4
#define R_USE   5                       /* Name wird gebraucht, falls erreichbar (Formate von printf) */
#define R_END   6
/* Art eines Literals (obere 4 Bit), Rest = Nummer des Symbols */
enum { L_NUM, L_WORD, L_BYTE, L_FPTR, L_CALL, L_SLW, L_SLB, L_AGW, L_AGB };
/* Codeelement: 2 Woerter, erstes = Art << 12 | Operation << 8 | Zusatz */
enum { I_W, I_M, I_L, I_J, I_S, I_C, I_RET, I_JX, I_B };
/* Operand von I_M (Zusatz), +80 = indirekt */
enum { M_ABS, M_LIT, M_SLOT, M_GLOB, M_PAR, M_ARG };
#define IND     0x80
enum { LDA, LDB, CPA, CPB, ADA, ADB, STA, STB, JSM, ISZ, AND, DSZ, IOR, JMP };
/* Merkmale einer Funktion */
#define F_ICALL 1                       /* ruft ueber Zeiger auf */
#define F_REC   2                       /* fuer Rekursion uebersetzt: Felder liegen auf dem Stapel */
#define F_MEM   4                       /* Felder oder Adressen lokaler Variablen liegen fest */
/* Variablen der Laufzeit ab FF60 */
#define BP      0xFF60
enum { T0 = BP, T1, T2, T3, T4, T5, T6, T7, T8, L0, L1, SP, FP, HL, SR, BPFREE };

#define BANK0   __out(10, 1, 0x0A00)
#define BANK1   __out(10, 2, 0x0A00)

/* cio.c */
extern int rh, wh;
unsigned get1(unsigned a); void put1(unsigned a, unsigned v);
int upc(int c); int slen(const char *s);
void bputs(unsigned a, const char *s); void bgets(char *d, unsigned a, int max);
void print(const char *s); void bprint(unsigned a); void num(unsigned n); void nl(void);
void tmp(int ph); void cleanup(int last); void quit(void); void fatal(const char *s);
void ropen(const char *n); unsigned rw(void); void rskip(unsigned n); void rclose(void); int rend(void);
void wopen(const char *n, int mode); void ww(unsigned w); void wclose(void);
void chain(int ph); void args(char *b); int arg(int n, char *d); void ext(char *n, const char *e); void nextsrc(void); int extis(const char *n, int c);
/* ---- Typ: Klasse, Groesse in Bytes (Funktion: 1 = ..., 2 = ohne Prototyp), Grundtyp / Liste der Elemente, Laenge / Parameter / fertig, zugehoeriger Zeigertyp */
#define TK(t)   peek(t)
#define TS(t)   peek((t) + 1)
#define TB(t)   peek((t) + 2)
#define TL(t)   peek((t) + 3)
#define BT(k)   (0x7E80 + (k) * 5)      /* Grundtypen */
/* Meldungen: Nummer = Zeile in CC.MSG. % = Name */
enum { M_NAME = 1, M_TYPE, M_STOR, M_LL, M_TWICE, M_BITF, M_INCOMP, M_ASIZE, M_STRPAR, M_NOCONST, M_CONFL, M_NOMEM, M_MANY, M_LONGS, M_LABEL, M_CASE, M_BRK, M_VOIDRET, M_UNDECL, M_OPER, M_LVAL, M_PTR, M_ARGN, M_NOFUN, M_COMPLEX, M_FULL, M_EOF, M_DIV0, M_BUILT, M_BIG, M_COND, M_LOCALS, M_VOIDVAR,
       W_PTR, W_INTPTR, W_EMPTY, W_EQ, W_RET, W_FMT, W_FMTN };
/* types.c */
extern unsigned hp, file, en; extern int lno;
void err(int m); void warn(int m); void openobj(int mode); void closeobj(void); void ow(unsigned w); void oname(unsigned s, unsigned num);
unsigned alloc(int n); unsigned mkt(int k, unsigned size, unsigned base, unsigned len); unsigned ptr(unsigned b);
int isbyte(unsigned t); int isint(unsigned t); int isagg(unsigned t); int wide(int k); int uns(int k); int same(unsigned a, unsigned b); void complete(unsigned t); long wrap(long v, int k);
void objname(char *d, unsigned s, unsigned num);
/* Bezug auf globale Namen: Name (0 = Zeichenkette), Nummer: 0 global, 1 static, ab 2 laufend; +4000 = einzelnes char (liegt im niederwertigen Byte eines Wortes) */
#define BYTEVAR 0x4000
/* Lokale Variable: Groesse in Woertern (0 = einzelnes char) und Merkmale; Tabelle in Bank 1 abwaerts ab TABTOP, je Funktion:
   Merkmale der Variablen.., aufgerufene Funktionen (+8000 = Adresse genommen).., Anzahl Variable, Anzahl Aufrufe, Merkmale, Name, Nummer, Laenge des Blocks */
#define V_TAKEN 0x8000
#define V_AGG   0x4000
#define V_SIZE  0x3FFF
#define TABTOP  0x7FC0
#define TABMIN  0x7000
#define VAB     0x100                   /* ab dieser Nummer: von CC3 angelegte Variable */

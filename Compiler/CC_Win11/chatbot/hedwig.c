/* HEDWIG - ein Gespraechsprogramm fuer den HP 64100A unter DOS/64
 *
 * Ein Satz durchlaeuft mehrere Stufen, die erste passende antwortet:
 *   laufendes Spiel, ja/nein auf eine Rueckfrage, Rechnen, fast woertlicher Beispielsatz, sicheres Muster (merken, abfragen),
 *   Antwort auf eine eigene Frage, aehnlicher Beispielsatz, Gelerntes, schwaches Muster (Aussage zurueckspiegeln), Ausweichantwort.
 * Wortschatz, Beispielsaetze und Muster liegen in Speicherbank 0, die Antworten in HEDWIG.DAT, Gemerktes in HEDWIG.MEM.
 * Alle Texte stehen in gespraech.txt, baue.py macht daraus HEDWIG.DAT und tabelle.h.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <dos64.h>
#include "tabelle.h"

#define MAXW 24
#define UNBEKANNT 0x7FFF
#define STERN 0xFFFFu
#define TILDE 0xFFFEu
typedef unsigned int u16;

const char *const orte[2] = { "\\BIN\\HEDWIG", "HEDWIG" };      /* hier wird HEDWIG.DAT gesucht */
char datname[20], memname[20];

/* ---- Zustand des Gespraechs */
char zeile[82], norm[84], vorige[84];           /* Eingabe, dieselbe klein und ohne Satzzeichen, die davor */
char *wort[MAXW]; int roh[MAXW], rohend[MAXW];  /* Woerter in norm[], ihre Stelle in zeile[] */
u16 konz[MAXW]; int stopw[MAXW], nw, frage;     /* Bedeutung, inhaltsleer?, Anzahl, ist es eine Frage? */
char kap1[82], kap2[82], wert[84], schl[84], merk[40];  /* $1, $2, $v, Schluessel, frueheres Thema */
char slot[84]; int fja, fnein, fsonst;          /* erwartete Antworten */
int spiel, geheim, versuche, ende;              /* spiel: 1 Zahlenraten, 2 Quiz */
int k1a, k1e;                                   /* Woerter von $1 */
char loesung[60], name[40];
char naechste[EINTRAEGE];                       /* naechste Antwort jedes Eintrags, damit sich nichts sofort wiederholt */
char punkte[PHRASEN];
int bestr, bestp;

/* ---- Dateien sektorweise lesen */
char sek[512]; int sh = -1, spos, slen;
int nachladen(void) { slen = __syscall(13, sh, wordaddr(sek), 1); spos = 0; return slen; }
int oeffne(const char *n, int sektor)
{
    static char p[20]; strcpy(p, n);
    sh = __syscall(9, wordaddr(p), 0); if (sh == -1) return 0;
    slen = 512; do if (!nachladen()) return 0; while (sektor--);
    return 1;
}
int lies(void) { if (spos >= slen && (slen < 512 || !nachladen())) return -1; return sek[spos++]; }
void zu(void) { if (sh != -1) __syscall(12, sh); sh = -1; }

/* ---- Ausgabe mit Umbruch am Wortende */
char aus[82]; int an, spalte;
void ausraus(void)
{
    if (!an) return; aus[an] = 0;
    if (spalte + an > 77) { putch('\n'); spalte = 0; if (aus[0] == ' ') { strcpy(aus, aus + 1); an--; } }
    fputs(aus, stdout); spalte += an; an = 0;
}
void zeig(int c) { if (c == ' ') ausraus(); if (an < 76) aus[an++] = c; }
void zeigs(const char *s) { while (*s) zeig(*s++); }
void neuzeile(void) { ausraus(); putch('\n'); spalte = 0; }

/* ---- Gedaechtnis: Zeilen "schluessel=wert", die letzte gilt, leerer Wert = vergessen */
int suche(const char *k)
{
    static int c, i, gut, da; da = 0;
    if (!oeffne(memname, 0)) { zu(); return 0; }
    c = lies();
    while (c != -1) {
        gut = 1; i = 0;
        while (c != -1 && c != '=' && c != 10) { if (c != 13 && gut) { if (k[i] == c) i++; else gut = 0; } c = lies(); }
        if (c != '=') { if (c != -1) c = lies(); continue; }
        if (k[i]) gut = 0;
        i = 0; c = lies();
        while (c != -1 && c != 10) { if (gut && c != 13 && i < 80) wert[i++] = c; c = lies(); }
        if (gut) { wert[i] = 0; da = i > 0; }
        if (c != -1) c = lies();
    }
    zu(); return da;
}
void merke(const char *k, const char *v)
{
    FILE *f = fopen(memname, "a");
    if (!f) { puts("(Ich kann mir gerade nichts merken: Platte voll oder schreibgeschuetzt.)"); return; }
    fputs(k, f); fputc('=', f); fputs(v, f); fputc('\n', f); fclose(f);
}

/* ---- Woerter erkennen */
int vergleiche(u16 p, const char *s, int n)     /* <0, 0, >0 wie strcmp, Wort in der Bank gegen s */
{
    static u16 w, v; static int i;
    for (i = 0; i < n; i += 2) {
        w = peek(p++); v = (u16)s[i] << 8 | (i + 1 < n ? s[i+1] : 0);
        if (w != v) return w < v ? -1 : 1;
    }
    return 0;
}
int genau(const char *s, int n)                 /* Nummer des Wortes oder -1 */
{
    static int a, e, m, r, b; if (n < 1 || n > WORTMAX) return -1;
    a = 0; e = vanz[n] - 1; b = (n + 1) >> 1;
    while (a <= e) { m = (a + e) >> 1; r = vergleiche(vadr[n] + m * b, s, n); if (!r) return vnr[n] + m; if (r < 0) a = m + 1; else e = m - 1; }
    return -1;
}
int aehnlich(const char *s, int n)              /* ein Tippfehler: falsch, fehlend, zu viel oder vertauscht */
{
    static char t[WORTMAX + 3]; static int l, i, k, v, h, kurz; static u16 p, w, erst;
    erst = s[0];
    for (l = n - 1; l <= n + 1; l++) {
        if (l < 4 || l > WORTMAX) continue;
        p = vadr[l]; kurz = l < n ? l : n;
        for (i = 0; i < vanz[l]; i++, p += (l + 1) >> 1) {
            w = peek(p); if (w >> 8 != erst) { if (w >> 8 > erst) break; continue; }
            for (k = 0; k < l; k += 2) { w = peek(p + (k >> 1)); t[k] = w >> 8; t[k+1] = w; }
            for (v = 0; v < kurz && t[v] == s[v]; v++) ;
            for (h = 0; h < kurz - v && t[l-1-h] == s[n-1-h]; h++) ;
            if (l != n ? v + h >= kurz : v + h == n - 1 || v + h == n - 2 && t[v] == s[v+1] && t[v+1] == s[v]) return vnr[l] + i;
        }
    }
    return -1;
}
void erkenne(int i)
{
    static int n, k; static char *s; static u16 w;
    s = wort[i]; n = strlen(s); k = genau(s, n);
    if (k < 0 && n > 5 && !isdigit(*s)) {       /* Endungen -en -er -es -em -st */
        if (s[n-2] == 'e' && strchr("nrsm", s[n-1]) || s[n-2] == 's' && s[n-1] == 't') { k = genau(s, n - 2); if (k < 0) k = genau(s, n - 1); }
    }
    if (k < 0 && n > 4 && !isdigit(*s)) k = aehnlich(s, n);
    if (k < 0) { konz[i] = UNBEKANNT; stopw[i] = 0; return; }
    w = peek(T_KONZ + k); konz[i] = w & 0x7FFF; stopw[i] = w >> 15;
}
void zerlege(int a, int e)                      /* zeile[a..e) in Woerter */
{
    static int i, c, n; nw = n = 0;
    for (i = a; i < e && nw < MAXW; ) {
        c = zeile[i]; if (!isalnum(c)) { i++; continue; }
        wort[nw] = norm + n; roh[nw] = i;
        while (i < e && (isalnum(c = zeile[i]) || (c == '.' || c == ',') && isdigit(zeile[i-1]) && isdigit(zeile[i+1]))) { norm[n++] = tolower(c); i++; }
        rohend[nw++] = i; norm[n++] = 0;
    }
    for (i = 0; i < nw; i++) erkenne(i);
}
/* Woerter a..e-1 zu einem Schluessel verbinden; nur Inhalt = ohne inhaltsleere Woerter */
void verbinde(char *z, int a, int e, int inhalt)
{
    static int n; n = 0; z[0] = 0;
    for (; a < e; a++) if (!inhalt || !stopw[a]) { if (n + strlen(wort[a]) > 70) return; if (n) z[n++] = ' '; strcpy(z + n, wort[a]); n = strlen(z); }
}
/* Woerter a..e-1 aus meiner Sicht: ich <-> du, mein <-> dein ... */
const char *const tausch[] = { "ich", "du", "mich", "dich", "mir", "dir", "mein", "dein", "meine", "deine", "meinen", "deinen", "meinem", "deinem",
    "meiner", "deiner", "bin", "bist", "habe", "hast", "will", "willst", "kann", "kannst", "muss", "musst", "war", "warst", "weiss", "weisst", "mag", "magst", 0 };
void spiegle(char *z, int a, int e)
{
    static int n, i, l; static const char *t; n = 0;
    for (; a < e; a++) {
        t = 0;
        for (i = 0; tausch[i]; i++) if (!strcmp(wort[a], tausch[i])) {
            /* Verbformen nur neben ihrem Fuerwort: "das war schoen" bleibt */
            if (i < 16 || a && !strcmp(wort[a-1], tausch[i & 1]) || a + 1 < nw && !strcmp(wort[a+1], tausch[i & 1])) t = tausch[i ^ 1];
            break;
        }
        if (n) z[n++] = ' ';
        if (t) { strcpy(z + n, t); n += strlen(t); }
        else { l = rohend[a] - roh[a]; if (n + l > 78) break; memcpy(z + n, zeile + roh[a], l); n += l; }
        if (n > 70) break;
    }
    z[n] = 0;
}

/* ---- Antworten */
void sag(int r);
void setze(const char *s, char *z)              /* Schluesselvorlage: $1 -> schl */
{
    static int n; for (n = 0; *s; s++) if (*s == '$') { s++; strcpy(z + n, schl); n = strlen(z); } else z[n++] = *s; z[n] = 0;
}
void hole(int r) { static u16 t; t = T_TEXT + r + r; oeffne(datname, SEKTOREN + peek(t)); spos = peek(t + 1); }
void liste(void)
{
    static int c, n, i, z; static char k[84]; n = 0;
    /* jede Zeile einmal: gezeigt wird nur, was noch gilt. Die Datei ist kurz, deshalb genuegt die Position zum Wiederfinden */
    for (z = 0; ; z++) {
        if (!oeffne(memname, 0)) { zu(); break; }
        for (i = 0; i < z; i++) while ((c = lies()) != 10 && c != -1) ;
        for (i = 0; (c = lies()) != '=' && c != -1; ) if (i < 80) k[i++] = c;
        k[i] = 0;
        for (i = 0; c != -1 && (c = lies()) != 10 && c != -1; ) if (c != 13 && i < 80) kap2[i++] = c;
        kap2[i] = 0; zu(); if (!k[0]) break;
        if (*kap2 && suche(k) && !strcmp(wert, kap2)) {
            if (!n++) { sag(R_UEBER_MICH); }
            if (!strncmp(k, "notiz", 5)) strcpy(k, "Notiz"); else if (!strncmp(k, "f ", 2)) strcpy(k, k + 2); else if (!strncmp(k, "ich ", 4)) strcpy(k, k + 4); else if (!strncmp(k, "mein ", 5)) strcpy(k, k + 5);
            k[0] = toupper(k[0]); if (!strcmp(k, "Mag")) strcpy(k, "Du magst"); if (!strcmp(k, "Mag nicht")) strcpy(k, "Du magst nicht");
            zeigs("   "); zeigs(k); zeigs(": "); zeigs(wert); neuzeile();
        }
        if (brk()) break;
    }
    if (!n) sag(R_LISTE_LEER);
}
void zeit(void) { sprintf(wert, "%d:%02d Uhr am %d.%d.%d", __syscall(25, 11), __syscall(25, 12), __syscall(25, 10), __syscall(25, 9), __syscall(25, 8)); }

/* Eintrag r ausfuehren und eine seiner Antworten zeigen */
void sag(int r)
{
    static int c, i, n, akt, j, nn, a, satz; static char arg[40], s[40];
    hole(r); akt = lies(); j = lies(); nn = lies(); a = lies(); n = lies();
    i = 0; do { c = lies(); arg[i++] = c; } while (c > 0); i = 0; do { c = lies(); s[i++] = c; } while (c > 0);
    if (akt == A_MERKEWORT) { for (i = 0; i < nw - 1 && konz[i] != C_MEIN; i++) ; strcpy(schl, wort[i+1]); strcpy(arg, "mein $1"); akt = A_MERKE; }
    if (akt && akt != A_QUIZ && akt != A_ENDE) {
        zu();
        if (akt == A_MERKE) { char k[84]; setze(arg, k); merke(k, kap2[0] ? kap2 : kap1); if (r == R_NAME_NEU) strncpy(name, kap1, 38); if (!strcmp(arg, "ich mag")) strncpy(merk, kap1, 38); }
        else if (akt == A_ABRUF) { char k[84]; setze(arg, k); if (!suche(k)) { sag(nn); return; } nn = 0; }
        else if (akt == A_WISSEN) { char k[84]; strcpy(k, "f "); strcat(k, schl); if (suche(k)) { sag(R_GEWUSST); return; } }
        else if (akt == A_NOTIZ) { char k[12]; sprintf(k, "notiz%u", ticks()); zeile[rohend[k1e-1]] = 0; merke(k, zeile + roh[k1a]); }
        else if (akt == A_VERGISS) { remove(memname); name[0] = merk[0] = 0; }
        else if (akt == A_ZEIT) zeit();
        else if (akt == A_RATEN) { spiel = 1; geheim = rand() % 100 + 1; versuche = 0; }
        else if (akt == A_LISTE && !fsonst) { fsonst = 1; liste(); return; }
        hole(r); for (i = 0; i < 5; i++) lies(); for (i = 0; i < 2; i++) while (lies() > 0) ;
    }
    if (akt == A_ENDE) ende = 1;
    fja = j; fnein = nn; fsonst = a; slot[0] = 0;
    if (s[0]) { if (s[0] == 'f') { strcpy(slot, "f "); strcat(slot, schl); } else setze(s, slot); }
    if (naechste[r] == 255) naechste[r] = rand() % n;
    i = naechste[r]; if (i >= n) i = 0; naechste[r] = i + 1 >= n ? 0 : i + 1;
    while (i--) while (lies() > 0) ;
    satz = 1;
    while ((c = lies()) > 0) {
        if (akt == A_QUIZ && c == '#') { i = 0; while ((c = lies()) > 0) loesung[i++] = c; loesung[i] = 0; spiel = 2; break; }
        if (c != '$') { zeig(c); if (c != ' ' && c != '"') satz = c == '.' || c == '!' || c == '?'; continue; }
        c = lies(); if (satz) kap1[0] = toupper(kap1[0]); if (c == '1') zeigs(kap1); else if (c == '2') zeigs(kap2); else if (c == 'v') zeigs(wert); else if (c == 'n' && name[0]) { zeig(','); zeig(' '); zeigs(name); }
    }
    zu(); if (r == R_WERBISTDU && !name[0]) { zeigs(" Und wer bist du?"); strcpy(slot, "ich name"); }
    neuzeile();
}

/* ---- aehnlichster Beispielsatz: bestr = Eintrag, bestp = Aehnlichkeit 0-100 */
void beispiel(void)
{
    static int i, k, sum, c; static u16 p, e, w, g; sum = 0; bestr = bestp = 0;
    memset(punkte, 0, PHRASEN);
    for (i = 0; i < nw; i++) {
        c = konz[i]; if (c == UNBEKANNT) { sum += 12; continue; }
        for (k = 0; k < i && konz[k] != c; k++) ; if (k < i) continue;
        g = peek(T_GEWICHT + c); sum += g; p = T_POST + peek(T_PZEIG + c); e = T_POST + peek(T_PZEIG + c + 1);
        for (; p < e; p++) { w = peek(p); punkte[w] += g; }
    }
    for (i = 0; i < PHRASEN; i++) if (punkte[i]) {
        w = peek(T_PHR + i); g = (u16)punkte[i] * 200 / (sum + (w & 127));
        if (g > bestp || g == bestp && !frage) {     /* gleich gut: Fragen ("bist du dumm") stehen vor Aussagen ("du bist dumm") */
            bestp = g; bestr = w >> 7; }
    }
}

/* ---- Muster. Liefert den Eintrag und setzt $1, $2 und schl (erstes Textstueck als Schluessel) */
int muster(int schwach)
{
    static int m, i, t, n, ts, is, k, sn; static u16 p, w; static int von[4], bis[4];
    p = T_MUSTER;
    for (m = 0; m < MUSTERZAHL; m++) {
        n = peek(p + 1); w = peek(p); p += 2;
        if ((w >> 15) != schwach) { p += n; continue; }
        t = i = sn = 0; ts = -1;
        for (;;) {
            if (t < n) {
                k = peek(p + t);
                if (k == TILDE || k == STERN) {
                    if (k == STERN) { if (i >= nw) goto zurueck; von[sn] = i; bis[sn++] = ++i; }
                    ts = t++; is = i; continue;
                }
                if (i < nw && konz[i] == k) { t++; i++; continue; }
            } else if (i == nw) break;
zurueck:    if (ts < 0 || ++is > nw) { ts = -2; break; }
            i = is; t = ts + 1; sn = 0; for (k = 0; k <= ts; k++) if (peek(p + k) == STERN) sn++;
            if (peek(p + ts) == STERN) bis[sn-1] = is;
        }
        if (ts != -2) {
            kap1[0] = kap2[0] = 0;
            if (sn) { k1a = von[0]; k1e = bis[0]; spiegle(kap1, k1a, k1e); verbinde(schl, von[0], bis[0], (w & 0x7FFF) == R_LEXIKON); }
            if (sn > 1) spiegle(kap2, von[1], bis[1]);
            return w & 0x7FFF;
        }
        p += n;
    }
    return 0;
}

/* ---- Rechnen mit Bruechen: + - * / hoch, Punkt vor Strich, "wurzel aus", Zahlwoerter bis zwoelf. 1 = beantwortet */
const char *const zahlw[] = { "null", "eins", "zwei", "drei", "vier", "fuenf", "sechs", "sieben", "acht", "neun", "zehn", "elf", "zwoelf", 0 };
const char *const opw[] = { "plus", "+", "und", "+", "minus", "-", "mal", "*", "x", "*", "durch", "/", "geteilt", " ", "hoch", "^", "wurzel", "w", "aus", " ", "was", " ", "ist", " ", "sind", " ",
    "wieviel", " ", "wie", " ", "viel", " ", "gibt", " ", "macht", " ", "ergibt", " ", "rechne", " ", "bitte", " ", "berechne", " ", "die", " ", "von", " ", "mir", " ", "doch", " ", "mal", " ", 0 };
int zugross;
long mul(long a, long b) { if (a && b && labs(a) > 2000000000 / labs(b)) { zugross = 1; return 1; } return a * b; }
long plus(long a, long b) { if (labs(a) > 1000000000 || labs(b) > 1000000000) { zugross = 1; return 1; } return a + b; }
int rechne(void)
{
    static long z[10], d[10], x, y; static char op[10], t[24]; static int n, i, k, c, wurzel, nops, erwartet;
    n = nops = wurzel = zugross = 0; erwartet = 1; op[0] = 0;
    for (i = 0; c = zeile[i]; ) {
        if (isdigit(c)) {
            if (!erwartet || n == 10) return 0; x = 0; y = 1;
            while (isdigit(c = zeile[i]) || (c == ',' || c == '.') && y == 1 && isdigit(zeile[i+1])) { i++; if (c == ',' || c == '.') { y = 0; k = 1; break; } x = plus(mul(x, 10), c - '0'); }
            if (!y) { y = 1; while (isdigit(c = zeile[i])) { x = plus(mul(x, 10), c - '0'); y = mul(y, 10); i++; } }
zahl:       if (wurzel) { static long q; if (y != 1) return 0; for (q = 0; q < 46340 && (q + 1) * (q + 1) <= x; q++) ; if (q * q != x) return 0; x = q; wurzel = 0; nops++; }
            z[n] = x; d[n++] = y; erwartet = 0; continue;
        }
        if (isalpha(c)) {
            for (k = 0; isalpha(zeile[i]); i++) if (k < 22) t[k++] = tolower(zeile[i]); t[k] = 0;
            for (k = 0; zahlw[k]; k++) if (!strcmp(t, zahlw[k])) break;
            if (zahlw[k]) { if (!erwartet || n == 10) return 0; x = k; y = 1; goto zahl; }
            for (k = 0; opw[k]; k += 2) if (!strcmp(t, opw[k])) break;
            if (!opw[k]) return 0; c = opw[k+1][0]; if (c == ' ') continue; if (c == 'w') { wurzel = 1; continue; }
        } else { i++; if (c == ':') c = '/'; if (!strchr("+-*/^", c)) { if (strchr(" ?=.!", c)) continue; return 0; } }
        if (erwartet) { if (c == '*') continue; return 0; }     /* "rechne mal 3 plus 4" */
        op[n] = c; nops++; erwartet = 1;
    }
    if (!nops || !n || erwartet) return 0;
    for (k = 0; k < 3; k++) for (i = 1; i < n; ) {              /* erst hoch, dann Punkt, dann Strich */
        c = op[i]; if (k == 0 ? c != '^' : k == 1 ? c != '*' && c != '/' : 0) { i++; continue; }
        if (c == '^') { if (d[i] != 1 || z[i] > 31) zugross = 1; else { x = y = 1; for (c = 0; c < (int)z[i]; c++) { x = mul(x, z[i-1]); y = mul(y, d[i-1]); } } }
        else if (c == '*') { x = mul(z[i-1], z[i]); y = mul(d[i-1], d[i]); }
        else if (c == '/') { if (!z[i]) { sag(R_RECHNEN_NULL); return 1; } x = mul(z[i-1], d[i]); y = mul(d[i-1], z[i]); if (y < 0) { x = -x; y = -y; } }
        else { x = mul(z[i-1], d[i]); y = mul(z[i], d[i-1]); x = plus(x, c == '+' ? y : -y); y = mul(d[i-1], d[i]); }
        z[i-1] = x; d[i-1] = y; for (c = i; c < n - 1; c++) { z[c] = z[c+1]; d[c] = d[c+1]; op[c] = op[c+1]; } n--;
        if (zugross) break;
    }
    if (zugross) { sag(R_RECHNEN_GROSS); return 1; }
    x = labs(z[0]); y = x % d[0]; x /= d[0]; k = 0;
    if (y) { if (d[0] > 20000000) { y /= 100; d[0] /= 100; } y = (y * 100 + d[0] / 2) / d[0]; k = (int)y; if (k == 100) { x++; k = 0; } }
    sprintf(wert, k ? "%s%ld,%02d" : "%s%ld", z[0] < 0 && (x || k) ? "-" : "", x, k); if (k && wert[strlen(wert)-1] == '0') wert[strlen(wert)-1] = 0;
    sag(R_RECHNEN); return 1;
}

/* ---- Spiele. 1 = Eingabe verbraucht */
int spielen(void)
{
    static int i, n; static char *p, *q;
    if (spiel == 1) {
        for (i = 0; i < nw; i++) if (!strncmp(wort[i], "aufge", 5) || !strcmp(wort[i], "ende") || !strcmp(wort[i], "stop")) { spiel = 0; itoa(geheim, wert, 10); sag(R_RATEN_AUFGEBEN); return 1; }
        for (i = 0; i < nw; i++) if (isdigit(wort[i][0])) break;
        if (i == nw) { if (nw > 3) { spiel = 0; return 0; } sag(R_RATEN_WAS); return 1; }
        n = atoi(wort[i]); versuche++;
        if (n == geheim) { spiel = 0; itoa(n, wert, 10); itoa(versuche, kap1, 10); sag(R_RATEN_TREFFER); } else sag(n < geheim ? R_RATEN_GROESSER : R_RATEN_KLEINER);
        return 1;
    }
    spiel = 0;
    for (p = loesung; p; p = q) {               /* Loesungen durch | getrennt; ein Wort muss passen, kleine Tippfehler am Ende egal */
        q = strchr(p, '|'); if (q) *q++ = 0;
        for (i = 0; i < nw; i++) { n = strlen(p); if (!strcmp(wort[i], p) || n > 5 && !strncmp(wort[i], p, n - 1)) { sag(R_QUIZ_RICHTIG); return 1; } }
    }
    strcpy(wert, loesung); wert[0] = toupper(wert[0]); sag(R_QUIZ_FALSCH); return 1;
}

/* ---- ein Satz */
const char *const fragew[] = { "wer", "was", "wo", "wann", "wie", "warum", "wieso", "weshalb", "welche", "welcher", "welches", "wohin", "woher", "wieviel", "wem", "wen",
    "ist", "sind", "bist", "hast", "kannst", "kennst", "weisst", "magst", "gibt", "kann", "soll", 0 };
void antworte(void)
{
    static int r, i, ja, nein, sonst; static char slot2[84];
    ja = fja; nein = fnein; sonst = fsonst; strcpy(slot2, slot); fja = fnein = fsonst = 0; slot[0] = 0; kap1[0] = kap2[0] = 0;
    if (!nw) { sag(R_LEER); return; }
    if (spiel && spielen()) return;
    if (nw <= 3) { if (ja && konz[0] == C_JA) { sag(ja); return; } if (nein && konz[0] == C_NEIN) { sag(nein); return; } }
    /* Anrede am Anfang weglassen: "Hallo Hedwig, wie geht es dir?" */
    for (i = 0; i < nw && (konz[i] == C_HALLO || konz[i] == C_HEDWIG); i++) ;
    if (i && nw - i >= 2) { for (r = i; r < nw; r++) { wort[r-i] = wort[r]; roh[r-i] = roh[r]; rohend[r-i] = rohend[r]; konz[r-i] = konz[r]; stopw[r-i] = stopw[r]; } nw -= i; }
    if (!frage) for (i = 0; fragew[i]; i++) if (!strcmp(wort[0], fragew[i])) { frage = 1; break; }
    beispiel(); if (bestp >= 95) { sag(bestr); return; }
    if (r = muster(0)) { sag(r); return; }
    if (slot2[0] && !frage && (slot2[0] == 'f' || nw <= 4) && bestp < 80) {     /* Antwort auf meine Frage */
        i = nw > 1 && strstr(" in aus der die das ein eine ist er sie es ", wort[0]) && slot2[0] != 'f' ? 1 : 0;
        if (konz[0] != C_NEIN) { spiegle(kap1, i, nw); if (slot2[0] == 'f') { memcpy(kap1, zeile + roh[0], i = rohend[nw-1] - roh[0]); kap1[i] = 0; } kap1[0] = toupper(kap1[0]); if (!strcmp(slot2, "ich name")) { sag(R_NAME_NEU); return; } merke(slot2, kap1); if (sonst) sag(sonst); else sag(R_GELERNT); return; }
    }
    if (bestp >= 76) { sag(bestr); return; }
    if (frage) {
        strcpy(schl, "f "); verbinde(schl + 2, 0, nw, 1);
        if (schl[2] && suche(schl)) { sag(R_GEWUSST); return; }
    }
    if (bestp >= 64) { sag(bestr); return; }
    if (r = muster(1)) { if (!frage && kap1[0] && strlen(kap1) < 30 && r == R_ICHHABE) strcpy(merk, kap1); sag(r); return; }
    if (frage) {
        verbinde(schl, 0, nw, 1);
        if (schl[0] && strlen(schl) < 40 && (!strcmp(wort[0], "was") || !strcmp(wort[0], "wer") || !strcmp(wort[0], "wo") || !strcmp(wort[0], "wann") || !strcmp(wort[0], "wie"))) { sag(R_WEISSNICHT_FRAGE); strcpy(slot, "f "); strcat(slot, schl); }
        else sag(R_WEISSNICHT_KURZ);
        return;
    }
    if (sonst) { sag(sonst); return; }
    if (merk[0] && (rand() & 3) == 0) { strcpy(wert, merk); merk[0] = 0; sag(R_ERINNERUNG); return; }
    sag(R_UNKLAR);
}

int starte(void)
{
    static int i, h; static u16 n; bank(0);
    for (i = 0; i < 2; i++) {
        strcpy(datname, orte[i]); strcpy(memname, datname); strcat(datname, ".DAT"); strcat(memname, ".MEM");
        h = __syscall(9, wordaddr(datname), 0); if (h != -1) break;
    }
    if (h == -1) { puts("HEDWIG.DAT fehlt. Die Datei gehoert nach \\BIN."); return 0; }
    n = __syscall(13, h, 0x4000, SEKTOREN); __syscall(12, h);
    if (peek(T_KENN) != KENNUNG) { puts("HEDWIG.DAT passt nicht zum Programm, oder Speicherbank 0 (4000-7FFF) ist defekt."); return 0; }
    return 1;
}
int main(void)
{
    static int i, a, wiederholt;
    if (!starte()) return 1;
    memset(naechste, 255, EINTRAEGE); srand(ticks()); cls();
    puts("  H E D W I G"); puts("  Gespraechsprogramm fuer den HP 64100A          Ende mit: tschuess"); puts("");
    if (suche("ich name")) { strncpy(name, wert, 38); sag(R_START_BEKANNT); } else sag(R_START_NEU);
    while (!ende) {
        fputs("\n> ", stdout); if (!gets(zeile)) break; srand(rand() ^ ticks()); putch('\n');
        wiederholt = !stricmp(zeile, vorige) && strlen(zeile) > 12; strcpy(vorige, zeile);
        if (wiederholt) { sag(R_WIEDERHOLT); vorige[0] = 0; continue; }
        if (spiel != 1 && spiel != 2 && rechne()) continue;
        /* an Satzzeichen teilen, hoechstens die letzten beiden Saetze beantworten */
        {
            static int von[8], bis[8], fr[8], n, c, k; n = 0; a = 0;
            for (i = 0; ; i++) { c = zeile[i];
                if (!c || c == '?' || c == '!' || c == ';' || c == '.' && !isdigit(zeile[i+1])) {
                    for (k = a; k < i && !isalnum(zeile[k]); k++) ;
                    if (k < i && n < 8) { von[n] = a; bis[n] = i; fr[n++] = c == '?'; } a = i + 1; if (!c) break; } }
            if (!n) { nw = 0; antworte(); continue; }
            for (k = n > 2 ? n - 2 : 0; k < n && !ende; k++) {
                zerlege(von[k], bis[k]); frage = fr[k];
                if (k < n - 1 && nw <= 2 && (konz[0] == C_HALLO || konz[0] == C_JA || konz[0] == C_NEIN)) continue;
                antworte();
            }
        }
    }
    return 0;
}

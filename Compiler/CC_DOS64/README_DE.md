# CC – C-Compiler, der auf dem HP 64100A läuft

`CC` übersetzt C-Programme direkt unter DOS/64, ohne PC. Er versteht dieselbe Sprache und Bibliothek wie der Windows-Compiler `hcc`. Beschreibung von Sprache, Datentypen und `dos64.h`: `HP64100A\CC\HANDBUCH.md`.

## Installieren

`image\dos64-cc.hpi` ist eine Kopie von `dos64-hd.hpi` mit fertig installiertem Compiler. In ein eigenes Abbild kommt er so (vorher eine Kopie anlegen, das Abbild darf nicht in Gebrauch sein):

    python tools\install.py D:\hp\mein.hpi

Auf der Platte stehen danach `\BIN\CC.PRG` und der Ordner `\CC` (Compilerphasen, `INCLUDE`, `LIB`). Der Compiler sucht `\CC` erst auf dem Startlaufwerk, dann auf dem aktuellen Laufwerk.

## Benutzen

    EDIT HELLO.C
    CC HELLO
    HELLO

| Aufruf | Wirkung |
|---|---|
| `CC A B C.S D.O` | mehrere Quellen übersetzen und binden. Ohne Endung gilt `.C`, das Programm heißt wie die erste Datei |
| `CC A NAME.PRG` | anderer Programmname |
| `CC A /C` | nur übersetzen, `A.O` bleibt. Später `CC A.O B` |
| `CC A /M` | schreibt alle Adressen nach `A.MAP` |
| `CC A /R` | nötig, wenn sich Funktionen aus verschiedenen Dateien gegenseitig aufrufen. Der Binder verlangt es dann selbst |
| `CC A /K` | Zwischendateien (`CC1.TMP` …, `.O`) behalten |
| `-DNAME=WERT`, `-IORDNER` | Makro setzen, weiterer Ordner für `#include` (Großschreibung bleibt erhalten) |

CTRL-C bricht ab. Übersetzt wird bis zum ersten Fehler, die Meldung nennt Datei und Zeile. Die Zwischendateien entstehen im aktuellen Ordner, die Platte braucht etwas freien Platz.

Dauer (in MAME gemessen):

| Programm | Übersetzen und Binden |
|---|---|
| Test der Kommazahlen (1 KB Quelltext, bindet `math.h` ein) | 26 s |
| Sprachtest mit 93 Prüfungen, ergibt 16 KB Programm | 65 s |
| Phase `CC4` des Compilers selbst, ergibt 21 KB Programm | 130 s |

## Grenzen

- Programm und Variablen zusammen: 14 320 Wörter, wie bei `hcc`.
- Eine Funktion: 160 Variablen, 24 `goto`-Marken, 120 `case`-Marken. Ein Ausdruck: 300 Teile. Zeichenkette: 1022 Bytes. `#include`: 5 Ebenen. Makro: 24 Parameter. Ist etwas zu groß, kommt eine Meldung.
- Sehr tief verschachtelte Ausdrücke können den Compiler mit `Stack overflow` beenden. Dann den Ausdruck aufteilen und übrig gebliebene `CC?.TMP` löschen.
- `sizeof` in Konstanten geht mit Typen und einfachen Variablen.
- Rechnen mit Kommazahlen in Konstanten von Feldgrenzen und `case` geht nicht, in Vorbelegungen schon.
- Es fehlt dasselbe wie bei `hcc`: Bitfelder, `long long`, Strukturen als Parameter oder Rückgabewert.

## Assembler (`.S`)

Für einzelne schnelle Funktionen. Parameter und eigene Variablen heißen `%0`, `%1` …, ein Ergebnis steht in `A` (`long`: `B` hoch, `A` niedrig).

    // int twice(int x);
    .func twice 1          // Name, Zahl der Parameterwörter, wahlweise Zahl aller Plätze
    LDA %0
    ADA %0
    RET 1

- Trennung durch Zeilenende oder `;`, Marken mit `:`, Kommentar ab `//`.
- Operanden: `A B R`, `T0`–`T8`, `=5`, `=0x1F`, `=name+1` (Wortadresse), `name` (globale Variable), `T0,I` (indirekt). `JSM name` ruft eine Funktion auf, `WORD n` legt ein Wort ab.
- Beispiele: `lib\rt.s` und `tests\neu3.s`.

## Aufbau

Der Speicher reicht nicht für einen Compiler am Stück. Deshalb laufen Phasen nacheinander, jede lädt die nächste über sich selbst. Namen und Typen bleiben in den Speicherbänken stehen.

| Phase | Quelle | Aufgabe |
|---|---|---|
| `CC` | `cc.c` | Kommandozeile |
| `CC1` | `cc1.c` | Präprozessor |
| `CC2` | `cc2.c` | Syntax, Deklarationen |
| `CC3` | `cc3.c` | Typprüfung, Rechnen mit Konstanten |
| `CC4` | `cc4.c` | Codeerzeugung |
| `CC5` | `cc5.c` | Binder: nimmt nur Benutztes auf, überlagert lokale Variablen, verteilt die Base Page |
| `CCA` | `cca.c` | Assembler |

Gemeinsam: `cc.h` (alle Formate), `cio.c`, `types.c`, `cc.msg` (Meldungstexte). Bibliothek: `lib\`, `include\`.

## Bauen und testen (am PC)

    python tools\build.py              baut alles nach disk\ (braucht hcc.exe aus HP64100A\CC)
    python tests\alle.py               45 Tests im Simulator, wenige Sekunden
    bash tests/selbst.sh disk disk2    der Compiler übersetzt sich selbst nach disk2
    python tests\mame.py 60 examples\hello.c -- CC HELLO -- HELLO        in MAME, mit Kopie des Abbilds

`tools\sim.exe` (Quelle `sim.cs`) führt DOS/64-Programme in einem Windows-Ordner aus. Er kennt weder Bildschirmspeicher noch HP-IB.

Die Sperre der Laufwerksadressen am HP-IB (`isdisk` in `lib\dos64.c`) ist unverändert übernommen und darf nicht abgeschwächt werden.

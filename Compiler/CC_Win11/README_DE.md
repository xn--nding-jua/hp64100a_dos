# HCC – C-Compiler für den HP 64100A unter DOS/64

`hcc.exe` läuft unter Windows 10/11 ohne Installation (benutzt das vorhandene .NET Framework 4) und erzeugt fertige `.PRG`-Dateien. `include\` und `lib\` müssen neben `hcc.exe` liegen.

## Schnellstart

```
cd C:\Claude\HP64100A\CC
.\hcc examples\hello.c -run                          übersetzen und in MAME starten
.\hcc examples\hello.c -disk D:\hp\dos64-hd.hpi      ins Plattenabbild kopieren (nach \BIN)
.\hcc examples\hello.c -send COM1                    seriell zum HP 64100A senden
```

| Option | Wirkung |
|---|---|
| `-o NAME.PRG` | anderer Name. Höchstens 8 Zeichen |
| `-disk ABBILD`, `-dir \ORDNER` | Programm in ein DOS/64-Abbild kopieren (`.hpi`, `.img`). Der Ordner muss vorhanden sein |
| `-send COMx`, `-baud N` | per XMODEM senden (Standard 9600 Baud, 8N1). Am HP vorher oder innerhalb von 60 s `RECV NAME.PRG` eingeben |
| `-run` | in MAME auf einer Wegwerfkopie des Abbilds starten (braucht Python) |
| `-I ORDNER`, `-D NAME=WERT` | wie bei anderen Compilern |
| `-map` | Liste aller Adressen |

Das Abbild darf beim Kopieren nicht in Gebrauch sein (HPDISK auf dem 486er vorher beenden). Mehrere Quelldateien: einfach alle angeben.

## Sprache

C89 mit häufig benutzten Teilen von C99 (`//`, Deklarationen überall, `for (int i…)`, `{ .x = 1 }`). Rekursion, Zeiger, Strukturen, `union`, Funktionszeiger, `long` und Kommazahlen gehen.

| Typ | Größe |
|---|---|
| `char` | 8 Bit, **ohne Vorzeichen** (`signed char` mit) |
| `int`, `short`, Zeiger | 16 Bit |
| `long` | 32 Bit |
| `float`, `double` | beide 32 Bit, etwa 7 Stellen. Per Software gerechnet, langsam |

**Es fehlen:** Bitfelder, `long long`, Strukturen als Parameter oder Rückgabewert (Zeiger benutzen), `fseek`, Dateien gleichzeitig lesen und schreiben, `setjmp`, `time`.

## Bibliothek

`stdio.h` (mit `printf`, `scanf`, Dateien), `stdlib.h` (`malloc`, `qsort`, `rand` …), `string.h`, `ctype.h`, `math.h`, `stdarg.h`, `stdint.h`, `stdbool.h`, `limits.h`, `float.h`, `stddef.h`, `assert.h`.

`dos64.h` bietet den direkten Zugriff auf Bildschirm, Tasten, Zeit, RS-232, HP-IB, Speicherbänke und I/O-Register. Die Datei ist kommentiert. HP-IB-Funktionen lehnen Laufwerksadressen ab.

### Zeichnen

Der HP 64100A kann nur Text darstellen. `dos64.h` setzt deshalb grobe Punkte aus `'`, `.` und `:` zusammen: 80 × 50 Punkte, `0,0` ist oben links.

| Funktion | Wirkung |
|---|---|
| `plot(x, y)`, `unplot(x, y)` | Punkt setzen, löschen |
| `point(x, y)` | 1, wenn der Punkt gesetzt ist |
| `line(x1, y1, x2, y2)` | Linie. Teile außerhalb des Bildschirms werden weggelassen |

Vorher `cls()` aufrufen. Beschriften geht mit `vputs(Spalte, Zeile, Text)` (Zeile = y / 2). Beispiel: `examples\curve.c` zeigt die von `MEASURE` geschriebene Datei als Kurve (`CURVE datei`).

## Gut zu wissen

- Eigene Funktionen und Variablen dürfen heißen wie solche der Bibliothek (z. B. `line`), solange der zugehörige Header nicht eingebunden ist.

- **CTRL-C bricht ein C-Programm nicht von selbst ab.** In langen Schleifen `if (brk()) return 0;` einbauen, sonst hilft bei einer Endlosschleife nur Aus- und Einschalten.
- Platz für Programm, Variablen, Heap und Stapel zusammen: 14 320 Wörter (28 KB). `printf` braucht etwa 1200 Wörter, Kommazahlen weitere 3000 bis 4000. Große Datenmengen passen in die Bänke (`bank`, `peek`, `poke`, 2 × 32 KB).
- Zu tiefe Rekursion endet mit `Stack overflow`. Feldgrenzen und Zeiger prüft niemand: Ein Fehler kann das Betriebssystem überschreiben. Neue Programme deshalb zuerst mit `-run` testen.
- Schalter wie `/X` liefert `option('X')`, sie stehen nicht in `argv`. `argv[0]` ist der eingetippte Name.
- Textdateien werden mit CR LF geschrieben. Für Binärdaten `"rb"` und `"wb"`.
- Programmnamen des Systems (`EDIT`, `BASIC` …) lehnt `-disk` ab.

## Aufbau und Test

`src\build.cmd` baut `hcc.exe` mit dem C#-Compiler von Windows. Quellen: `lexer.cs` (Präprozessor), `parser.cs`, `codegen.cs`, `asm.cs`, `runtime.cs` (Assembler-Laufzeit), `main.cs`. Geprüft wird mit der Testsuite von DOS/64 (`python OS\tests\run_tests.py cc_`), einzelne Programme mit `python tests\lauf.py DATEI.c`.

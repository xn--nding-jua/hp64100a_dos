# DOS/64 – Kommandozeilen-Betriebssystem für den HP 64100A

Stand: 27.12.2026, Version 1.0. Startet auf dem echten HP 64100A (27.12.2026), ausführlich geprüft bisher nur im Emulator MAME.

## 1. Sofort ausprobieren (am Windows-PC)

    cd C:\Claude\HP64100A\OS
    copy images\dos64-hd.hpi build\spiel.hpi
    python tools\run.py -w -hd build\spiel.hpi

Nach knapp 20 Sekunden erscheint `C:\>`. Mit einer Kopie arbeiten, denn DOS/64 schreibt in das Abbild.
Diskettenstart: `python tools\run.py -w -boot fd -a images\dos64-floppy.d88` (Änderungen an `.d88` speichert MAME nicht).

## 2. Bedienung

| Befehl | Zweck |
|---|---|
| `DIR` / `LS` `[pfad] [/W]` | Dateien anzeigen |
| `CD`, `MD`, `RD` | Verzeichnis wechseln, anlegen, löschen |
| `TYPE` / `CAT`, `MORE` | Text anzeigen, seitenweise anzeigen |
| `COPY` / `CP`, `DEL` / `RM`, `REN` / `MV` | kopieren, löschen, umbenennen oder verschieben (`*` und `?` möglich) |
| `ATTRIB +R datei` / `-R` | Schreibschutz setzen, aufheben |
| `DF [d:]`, `DRIVES`, `MEM`, `VER` | freier Platz, Laufwerke, Speicher, Version |
| `DATE tt.mm.jjjj`, `TIME hh:mm` | Uhr stellen (kein Uhrenbaustein: nach jedem Start neu) |
| `ECHO`, `PAUSE`, `REM`, `CLS`, `HELP`, `REBOOT` | wie von DOS gewohnt |
| `EDIT datei` | Editor, bis 65 000 Byte, Funktionen auf den Softkeys, `SK8` = Ende |
| `TERM` | Terminal; `SK1` Echo, `SK2` Mitschnitt in Datei, `SK8` Ende |
| `RECV datei`, `SEND datei` | Datei per XMODEM empfangen, senden |
| `RECV /T datei`, `SEND /T datei` | reiner Text (Empfang endet mit CTRL-Z) |
| `DUMP datei` | Hex-Anzeige |
| `FORMAT d: [/S] [/Q]` | Datenträger vorbereiten, `/S` = startfähig (danach `\BIN` kopieren). Interne Disketten werden dabei physisch formatiert und geprüft (ca. 1,5 Minuten), `/Q` legt nur das Dateisystem an |
| `SYSDISK d: [/Q]` | startfähige Systemdiskette aus dem laufenden System: formatieren, System und alle Programme kopieren (ca. 2,5 Minuten) |
| `BASIC datei` | BASIC-Compiler, macht aus `datei.BAS` das Programm `datei.PRG`, siehe Abschnitt 3 |
| `GPIB` | HP-IB-Betrachter, siehe Abschnitt 4 |
| `HWTEST` | Hardwaretest, siehe unten |
| `SNAKE`, `PACMAN`, `ASTEROID`, `TETRIS` | Spiele: Pfeiltasten, Leertaste = Pause, Feuer bzw. Fallenlassen, `Q` = Ende |

`befehl > datei` und `>> datei` leiten die Ausgabe um. `*.BAT` sind Stapeldateien, `AUTOEXEC.BAT` läuft beim Start.
Pfeiltasten holen frühere Zeilen zurück, `CTRL-C` oder `RESET` bricht ab.

**Laufwerke:** `A:` `B:` interne 5¼"-Laufwerke (246 KB frei), ab `C:` alles am HP-IB: CS/80-Platten (HP 7945, 55 MB) und HP 9895A.
Dateinamen haben das Format 8.3, das Dateisystem ist echtes FAT12/FAT16.

**Dateien ohne serielle Leitung austauschen:** `python tools\mkimg.py put ABBILD datei=ZIEL`, ebenso `get`, `ls`, `check`.

**Seriell:** Baudrate und Format bestimmen die Rückwandschalter S4/S5. Für XMODEM sind **8 Datenbits ohne Parität** nötig.

### HWTEST

`0` führt alle automatischen Prüfungen aus (ca. 1,5 Minuten): RAM, ROM, CPU, RS-232, HP-IB und Platte. Einzeln gibt es außerdem Tastatur, Bildschirm, Piepser und Disketten.

- **RAM:** beide Bänke, Programm-, System- und Bildspeicher. Bei Fehlern werden die verdächtigen Chips genannt (Zuordnung laut HP-Servicehandbuch, Bestückung vor dem Tausch prüfen).
- **RS-232:** benutzt die eingebauten Prüfrelais, es wird kein Stecker gebraucht. Angeschlossene Geräte vorher abziehen.
- **Disketten:** `7` liest nur und misst die Drehzahl (Soll 300 rpm). `8` **löscht die Diskette** und fragt vorher nach.
- **Platte:** wird nur gelesen.
- **CPU-Tempo:** 100 % entsprechen dem echten HP 64100A an 50 Hz (gemessen am 27.12.2026). MAME zeigt etwa 112 %.

## 3. BASIC-Compiler

Quelltext mit `EDIT` schreiben, `BASIC NAME` übersetzt ihn in Maschinencode, `NAME` startet das fertige Programm. Beispiele liegen in `\DEMO`.
Groß-/Kleinschreibung ist egal, mehrere Anweisungen trennt `:`. Zeilennummern braucht nur, wer dorthin springt. `CTRL-C` bricht Schleifen ab.

| Bereich | Umfang |
|---|---|
| Zahlen | nur ganze Zahlen von -32768 bis 32767, hexadezimal `&HFF`. Überlauf wird nicht gemeldet |
| Text | `A$`, höchstens 79 Zeichen, verbinden mit `+`, vergleichen mit `= <> < > <= >=` |
| Felder | `DIM A(20), B(5,6), N$(10)`, Index ab 0, ohne `DIM` 0 bis 10 |
| Rechnen | `+ - * / MOD`, `AND OR XOR NOT`, Vergleiche liefern -1 oder 0 |
| Ablauf | `IF … THEN … ELSE`, mehrzeilig mit `ELSEIF`, `ELSE`, `END IF`; `FOR … TO … STEP`, `NEXT`; `WHILE`, `WEND`; `GOTO`, `GOSUB`, `RETURN`, `ON … GOTO/GOSUB`; `END`, `STOP` |
| Ein-/Ausgabe | `PRINT` (`;` `,` `TAB(n)`), `INPUT`, `LINE INPUT`, `CLS`, `LOCATE zeile,spalte`, `BEEP`, `INKEY$`, `KEYDOWN(tastencode)` |
| Dateien | `OPEN n$ FOR INPUT/OUTPUT/APPEND AS #1` (bis #4), `PRINT #1`, `INPUT #1`, `LINE INPUT #1`, `EOF(1)`, `CLOSE` |
| Daten | `DATA`, `READ`, `RESTORE` (immer zum Anfang) |
| Funktionen | `ABS SGN SQR RND(n)` (0 bis n-1) `LEN ASC VAL CHR$ STR$ HEX$ UCASE$ LEFT$ RIGHT$ MID$ INSTR STRING$ TIMER PEEK` |
| GPIB | siehe unten |
| Sonstiges | `RANDOMIZE`, `SLEEP n` und `TIMER` in 1/50 Sekunde, `POKE adresse,wert` (ganze Wörter, ohne Schutz) |

**GPIB in BASIC** (wie im BASIC von HP):

| Anweisung | Zweck |
|---|---|
| `OUTPUT 9;"F2";N` | Text und Zahlen an Adresse 9 senden, dahinter CR LF. Ein `;` am Ende lässt CR LF weg |
| `ENTER 9;A$` | Antwort lesen (höchstens 79 Zeichen). Mehrere Ziele, z. B. `ENTER 9;A$,B`, teilen sie an Kommas |
| `SCALE(A$,3)` | Messwert als ganze Zahl mal 10³: aus `+1.234E+00` wird 1234 |
| `DEC$(V,3)` | umgekehrt für die Ausgabe: aus 1234 wird `1.234` |
| `TRIGGER 9`, `CLEAR 9` | Messung auslösen, Gerät zurücksetzen |
| `SPOLL(9)`, `SRQ` | Statusbyte abfragen; -1, wenn ein Gerät Bedienung anfordert |
| `TIMEOUT 5` | höchstens 5 Sekunden auf eine Antwort warten (Standard 3) |
| `ON ERROR RESUME NEXT`, `ERR` | bei Fehlern weiterlaufen. `ERR` liefert den letzten Fehler einmal: 1 = keine Antwort, 2 = Datei nicht zu öffnen, 3 = Zahl zu groß. Zurück mit `ON ERROR GOTO 0` |

Laufwerke am Bus lehnt BASIC ab („GPIB address is a disk drive“). `\DEMO\MEASURE` ist ein fertiger Messwert-Logger.

Es gibt keine Kommazahlen, keine Unterprogramme mit Parametern und kein `PRINT USING`. Ein Programm hat rund 23 KB für Code und Daten.

## 4. GPIB-Betrachter

`GPIB` startet eine eigene Eingabezeile. Der HP 64100A ist dabei der Controller am Bus.

| Befehl | Zweck |
|---|---|
| `SCAN` | Adressen 0–29 absuchen (Identify und Serial Poll, bis ca. 20 Sekunden) |
| `READ n`, `WATCH n` | eine Nachricht lesen, laufend mitlesen |
| `WRITE n text`, `QUERY n text` | Befehl senden, Befehl senden und Antwort lesen, z. B. `QUERY 9 *IDN?` |
| `POLL n`, `TRIG n`, `CLEAR n` | Statusbyte abfragen, auslösen, Gerät zurücksetzen |
| `HEX`, `EOL`, `QUIT` | Hex-Anzeige, CR LF am Ende senden (an/aus), Ende |

Laufwerke werden erkannt, aber nie gelesen oder beschrieben. Fremden Verkehr zwischen anderen Geräten zeigt das Programm nicht,
und manche Geräte antworten nicht auf `SCAN`, lassen sich aber mit `READ` und `WRITE` ansprechen.

## 5. Weg zur echten Maschine

Jede Stufe erst beginnen, wenn die vorige klappt.

**Stufe 0 – Originalplatte sichern.** Den 64100A abstecken, die HP 7945 an die GPIB-Karte des 486ers (unter Windows 95):

    hpdir -scan
    hpdir -info 700:
    hpdir -dup 700: original.hpi

**Reihenfolge beachten: erst Quelle, dann Ziel.** Vertauscht würde die Platte überschrieben. `original.hpi` muss danach
rund 55 MB groß sein (216 832 × 256 = 55 508 992 Byte). Die Datei auf einen zweiten PC kopieren.

**Stufe 1 – Originalplatte vom HP-IB trennen.** Kabel ab, nicht nur ausschalten. Sie benutzt dieselbe Adresse 0 wie die Emulation.

**Stufe 2 – Original-Betriebssystem emuliert starten.** 486er als Platte, mit einer *Kopie* der Sicherung.
Dafür `HPDISK.COM` benutzen (siehe unten), HPDrive verliert am HP 64100A das Kommando „Request Status“ („DISC 0 DOWN“, Test vom 27.12.2026):

    HPDISK KOPIE.HPI /L:HPDISK.LOG

**Stufe 3 – DOS/64 emuliert starten:** `HPDISK DOS64-HD.HPI /L:HPDISK.LOG`. Rückwandschalter bleiben wie beim Plattenstart.

### HPDISK.COM – Plattenemulator für den 486er

Liegt in `images/`, läuft ab 386 unter reinem DOS (auch Windows 95 „Im MS-DOS-Modus neu starten“), ohne Treiber.
Emuliert eine HP 7945 auf einer Karte mit NEC µPD7210. Erst HPDISK starten, dann den HP 64100A einschalten. **ESC beendet.**

| Option | Bedeutung |
|---|---|
| `/P:2B8` | E/A-Adresse der Karte, hexadezimal (Standard 2B8) |
| `/A:0` | HP-IB-Adresse 0–7 (Standard 0) |
| `/R` | nur lesen, das Abbild bleibt unverändert |
| `/L:datei` | Protokoll schreiben (nach 1 Sekunde Ruhe und bei ESC) |
| `/Q` | Einschaltstatus melden wie eine echte Platte (nur zum Testen) |

Der HP 64100A schreibt direkt in das Abbild, also Kopien verwenden. Nicht den Rechner ausschalten, bevor HPDISK mit ESC beendet ist.

**Stufe 4 – Diskette (wahlweise):** `dos64-floppy.imd` mit ImageDisk auf eine formatierte oder leere 5¼"-DD-Diskette schreiben
(35 Spuren, 2 Seiten, 16 × 256 Byte) und die Rückwand auf Start vom internen Laufwerk stellen.
Oder am HP selbst: `SYSDISK A:`, auch mit fabrikneuen oder PC-formatierten Disketten. **Nur DD-Disketten (360 KB)** verwenden, HD (1,2 MB) ist für diese Laufwerke magnetisch ungeeignet.

**Die Originalplatte erst wieder anschließen, wenn eine geprüfte Sicherung existiert.** DOS/64 rührt fremde Datenträger
nicht an („Not a DOS/64 disk“). Einzige Ausnahme ist `FORMAT`: Es warnt vor dem HP-System und verlangt `YES`.

## 6. Was geprüft ist

| Bereich | Ergebnis (MAME 0.277) |
|---|---|
| Start von CS/80-Platte und interner Diskette, `REBOOT`, Start von selbst formatierter Diskette und Platte | bestanden |
| Dateibefehle, Umleitung, Stapeldatei mit 70 Dateien, Platte voll | bestanden, Abbild danach fehlerfrei |
| XMODEM senden/empfangen (mit absichtlichem Übertragungsfehler), Text, Terminal-Mitschnitt | bestanden, bytegleich |
| HP 9895A gegen den unabhängigen Emulator von F. Ulivi | bestanden, bytegleich |
| CS/80-Treiber | nur gegen den eigenen Emulator geprüft, **nicht gegen HPDrive** |
| Editor: suchen, springen, speichern, 62-KB-Datei | bestanden |
| `HPDISK.COM` | mit simuliertem µPD7210 gegen MAME bestanden, am echten HP 64100A startet DOS/64 damit (27.12.2026) |
| `SYSDISK`, BASIC-Compiler samt GPIB, `HWTEST`, `GPIB` mit simuliertem Messgerät, Spiele | bestanden, **am echten Gerät noch nicht geprüft** |
| HPDrive am echten HP 64100A | Start scheitert (27.12.2026), Block 0 wird fehlerfrei gelesen |
| echter HP 64100A: `EDIT` und Speichern auf die HPDISK-Platte | bestanden (27.12.2026) |
| echter HP 64100A: Disketten, seriell, 9895A | **noch nicht geprüft** |

## 7. Bekannte Grenzen

- Ein Programm zur Zeit, höchstens 28 KB groß. Kein Multitasking.
- Nur ASCII, keine Umlaute.
- Bei großen Dateien ist der Editor träge: Sprung in Zeile 890 einer 62-KB-Datei dauert 2 bis 4 Sekunden.
- `FORMAT` formatiert nur interne 5¼"-Disketten physisch, 8"-Disketten und Platten nicht.
- Editor und `COPY` nutzen umschaltbare Speicherbänke. Ist im echten Gerät weniger RAM als in MAME, fallen diese zuerst aus.
- Die HP-Entwicklungswerkzeuge (Assembler, Emulation) laufen nur unter dem Original.

## 8. Aufbau

`src/` Kernel und Programme · `tools/hpc.py` Compiler · `tools/mkimg.py` Abbilder · `tools/hpibdisk.py` Plattenemulator für MAME ·
`tools/mk.sh` baut alles (Git Bash) · `tests/run_tests.py` prüft alles in MAME (ca. 7 Minuten) · `images/` fertige Abbilder · `build/` Zwischenstände.
Eigene Programme: mit dem C-Compiler `hcc.exe` für Windows, siehe `..\CC\HANDBUCH.md`.

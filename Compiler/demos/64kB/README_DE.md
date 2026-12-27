# DOOM und MEGADEMO für den HP 64100A (DOS/64)

Beide Programme sind in C geschrieben und mit `hcc.exe` übersetzt. Geprüft in MAME, **auf dem echten Gerät noch nicht**.
**64 KB RAM genügen.** Die Bänke 4000–7FFF werden nicht benutzt (in MAME durch Mitzählen der Zugriffe geprüft: 0).

| Datei | Inhalt |
|---|---|
| `DOOM.PRG`, `doom.c` | Spiel mit eigenem Level und eigener Grafik (keine Daten des Originals) |
| `MEGADEMO.PRG`, `megademo.c`, `quad.inc` | neun Demo-Effekte (`quad.inc` = vorberechnete Tunneltabelle) |
| `doom.png`, `megademo.png` | Bildschirmfotos aus MAME |

## Starten

```
cd C:\Claude\DOS64_Tools\demos
C:\Claude\HP64100A\CC\hcc doom.c -run                    in MAME starten
..\hcc doom.c -disk D:\hp\dos64-hd.hpi                   ins Plattenabbild kopieren
..\hcc doom.c -send COM1                                 seriell senden (am HP: RECV DOOM.PRG)
```

`-run` funktioniert nur mit dem `hcc` im Ordner `HP64100A\CC`, weil es dort `..\OS` findet.

## DOOM

| Taste | Wirkung |
|---|---|
| Pfeile | gehen, drehen |
| SHIFT dazu | rennen |
| Z, X | seitwärts |
| Leertaste | schießen |
| E oder RETURN | Tür öffnen, Schalter |
| 1, 2 | Pistole, Schrotflinte |
| M | Karte |
| D | halbe Auflösung (etwa ein Drittel schneller) |
| F | Bilder pro Sekunde anzeigen |
| Q | Ende |

Ziel: blauen Schlüssel finden, blaue Tür im Hof öffnen, am Ende den Schalter `X` drücken.

Vorhanden: Räume mit verschiedenen Boden- und Deckenhöhen, Treppen, Fenster, Türen, Lift, Himmel, Nukage, flackerndes Licht, zwei Gegnerarten, Feuerbälle, explodierende Fässer, Gegenstände, Statuszeile mit Gesicht, Karte.
Nicht vorhanden: WAD-Dateien, schräge Wände, Musik, Speichern, weitere Level.

Tempo in MAME: 2,5 bis 5 Bilder/s, mit `D` 3,3 bis 6,5. HWTEST zufolge ist das echte Gerät etwa 10 % langsamer als MAME.

## MEGADEMO

`MEGADEMO` zeigt alles (ca. 2,5 Minuten), `MEGADEMO 4` nur Teil 4. Leertaste = weiter, S = Ton, Q = Ende.

**Hinweis:** In Plasma, Tunnel, Rotozoomer und Interferenz blitzt der ganze Bildschirm alle 2,5 Sekunden kurz auf.

| Nr. | Effekt | Bilder/s in MAME |
|---|---|---|
| 1 | Sternenflug mit Logo | 24 |
| 2 | Plasma | 39 |
| 3 | gefüllter 3D-Würfel | 10 |
| 4 | Tunnel | 39 |
| 5 | Rotozoomer | 22 |
| 6 | Feuer | 12 |
| 7 | Interferenzringe | 27 |
| 8 | Voxel-Landschaft | 8 |
| 9 | Sinus-Laufschrift | 39 |

## Wie es geht

- **Flächen im Textmodus:** Inverse Leerzeichen sind durchgehend halbhell. Das Attributzeichen belegt selbst eine (schwarze) Zelle, es sitzt deshalb genau auf den Kanten und zeichnet dort die Umrisse.
- **Blitz mit einem Byte:** Ein Attribut gilt bis zum nächsten. Das Zeichen oben links kehrt also den ganzen Bildschirm um.
- **Keine Multiplikation in der CPU:** `a*b = (a+b)²/4 − (a−b)²/4` mit einer Tabelle der Quadrate. Projektion, Kehrwerte und Texturen sind ebenfalls Tabellen.
- **Wenig Speicher:** DOOM belegt 13 879 von 14 320 Wörtern, `doom.c` hat also kaum noch Platz für Erweiterungen. Die Projektion rechnet mit Logarithmen (578 statt 8448 Wörter Tabelle plus 256 Wörter Logarithmen). Titelbild und Leveltext werden nach dem Start mit Tabellen überschrieben. In MEGADEMO berechnet jeder Teil seine Tabellen in denselben Puffer.
- **Bewusst nicht benutzt:** Umprogrammieren des Bildschirm-Controllers 8275 (andere Zeilenhöhe). Das würde die Bildfrequenz ändern und könnte den Monitor des echten Geräts belasten.

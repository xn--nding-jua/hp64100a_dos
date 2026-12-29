# HEDWIG – ein Chatbot für den HP 64100A (DOS/64)

HEDWIG plaudert auf Deutsch, merkt sich Dinge dauerhaft, rechnet, erzählt Witze und spielt Quiz, Rätsel und Zahlenraten.
Kein Sprachmodell, sondern Regeln, Beispielsätze und ein kleines Gedächtnis. Geprüft in MAME, **noch nicht auf dem echten Gerät**.

## Starten

- **In MAME:** `python baue.py -run` (auf einer Wegwerfkopie, Gemerktes geht danach verloren)
- **486er mit HPDISK:** `HEDWIG.HPI` ist ein fertiges Plattenabbild. Am HP `HEDWIG` eingeben.
- **Vorhandenes Abbild oder Diskette:** `HEDWIG.PRG` und `HEDWIG.DAT` nach `\BIN` kopieren, oder am HP mit `RECV` empfangen. Beide Dateien gehören zusammen.

HEDWIG braucht die Speicherbank 0 (4000–7FFF). Fehlt dort RAM, meldet das Programm es beim Start.

## Ausprobieren

`Mein Hund heisst Rex` … `Wie heisst mein Hund?` · `Ich wohne in Kassel` · `Was weisst du ueber mich?` · `Was ist 17 mal 23?` ·
`Was ist ein Dackel?` (kennt sie nicht, lernt es aber) · `Merke dir, dass …` · `Erzaehl mir einen Witz` · `Quiz` · `Vergiss alles` · `Tschuess`

Umlaute als ae, oe, ue, ss. Kleine Tippfehler sind erlaubt. Gemerktes steht als Text in `\BIN\HEDWIG.MEM`.

## Erweitern

Alle Texte stehen in `gespraech.txt`, das Format ist dort oben erklärt. Beispiel:

    # AQUARIUM
    ? ich habe ein aquarium | ich habe fische
    ! Fische sind angenehm leise. Wie viele hast du?
    a INTERESSANT

Danach `python baue.py`. `woerter.txt` enthält gleichbedeutende Wörter, `stopp.txt` Wörter ohne eigenen Inhalt.
Grenzen: 255 Einträge (derzeit 188), Tabellen 32 KB (derzeit 20 KB). Compiler und Abbild kommen aus `..\HP64100A` (anderer Ort: Umgebungsvariable `HP64100A`).
`python test/gespraech.py` führt die Testgespräche in `test/` in MAME und druckt sie.

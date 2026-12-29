# HPITool

Dateimanager für Images des HP 64100A, Bedienung wie beim 7-Zip-Fenster. `HPITool.exe` starten und ein Image hineinziehen, keine Installation nötig (Windows 10/11, .NET Framework 4 ist dort enthalten). `hpi.exe` kann dasselbe auf der Kommandozeile.

## Was geht mit welchem Image?

| Inhalt | Dateien | Lesen | Ändern |
|---|---|---|---|
| DOS/64 auf HP 7945 (FAT16) | `.hpi` `.img` | ja | ja |
| DOS/64 auf 8"-Diskette HP 9895A (FAT12) | `.hpi` `.img` | ja | ja |
| DOS/64 auf 5¼"-Diskette (FAT12) | `.img` `.imd` `.d88` | ja | ja |
| Originale HP-64000-Disketten | `.td0` `.imd` `.d88` `.img` | ja | nein |
| Original HP-64000 auf Festplatte | `.hpi` | ungeprüft | nein |

Das Format wird am Inhalt erkannt, nicht an der Endung. TeleDisk (`.td0`) ist immer schreibgeschützt; mit *Umwandeln* entsteht daraus `.img`, `.imd` oder `.d88`.

## Bedienung

| Aktion | Taste | Maus |
|---|---|---|
| Hinzufügen | Einfg | Dateien oder Ordner aus dem Explorer hineinziehen |
| Entpacken | F5 | in den Explorer ziehen |
| Verschieben | F6 | auf einen Ordner in der Liste ziehen |
| Umbenennen | F2 | |
| Löschen | Entf | |
| Neuer Ordner | F7 | |
| Ansehen, Ordner öffnen | Eingabe | Doppelklick |
| Bearbeiten mit Notepad | F4 | Rechtsklick |
| Ordner zurück | Rücktaste | Symbol links neben der Adresszeile |

- **Bearbeiten:** in Notepad speichern und zu HPITool zurückkehren, dann fragt es, ob die Datei im Image aktualisiert werden soll.
- **Ein einzelnes Image**, das ins Fenster gezogen wird, wird geöffnet. Soll es als Datei in das offene Image, *Hinzufügen* benutzen.
- **Namen:** DOS/64 kennt nur 8 + 3 Zeichen. Längere Namen werden gekürzt und danach angezeigt.
- **Neues Image:** leer oder startfähig. Für ein startfähiges Image wird das System aus einem vorhandenen DOS/64-Image übernommen, die Programme aus `BIN` kommen danach per Hinzufügen dazu.
- **HP-Originaldateien** heißen auf dem PC `Name_Benutzer.typ`. `source` und `listing` werden als lesbarer Text entpackt, abschaltbar unter *Extras*.

## Schutz vor Datenverlust

- Änderungen werden sofort ins Image geschrieben, es gibt kein „Speichern" und kein Rückgängig.
- Vor der ersten Änderung entsteht `IMAGE.bak`. Eine vorhandene `.bak` wird nie überschrieben, sie zeigt also den Stand vor der allerersten Änderung. Abschaltbar unter *Extras*.
- Jeder Vorgang wird im Speicher ausgeführt und geprüft, bevor geschrieben wird. Schlägt er fehl (zum Beispiel zu wenig Platz), bleibt das Image unverändert.
- Images mit beschädigtem Dateisystem werden nur zum Lesen geöffnet.
- Ein Image nicht bearbeiten, während HPDISK, HPDrive oder MAME es benutzt. Änderungen anderer Programme erkennt HPITool nur, bis es selbst schreibt.

## Kommandozeile

```
hpi ls IMAGE [ORDNER]
hpi get IMAGE PFAD... [-o ZIEL] [-raw]      PFAD * = alles
hpi put IMAGE DATEI... [-d ORDNER]          ersetzt vorhandene Dateien ohne Rückfrage
hpi mv IMAGE VON NACH
hpi md IMAGE ORDNER
hpi del IMAGE PFAD... [-f]                  ohne Rückfrage
hpi check IMAGE
hpi new hd|fd|fd8 IMAGE [-sys VORLAGE]
hpi convert IMAGE NEU
```

`-nobak` unterdrückt die Sicherung.

## Bauen und testen

`build.cmd` benutzt den C#-Compiler, der zu Windows gehört. `python tests\run_tests.py [Startwert] [Test ...]` vergleicht mit der unabhängigen Referenz `C:\Claude\HP64100A\OS\tools\mkimg.py`, dauert rund 20 Sekunden und arbeitet nur mit Kopien.

| Datei | Inhalt |
|---|---|
| `src\image.cs` | Containerformate |
| `src\fs.cs` | Dateisysteme DOS/64 und HP 64000 (mit Beschreibung des Originalformats) |
| `src\gui.cs`, `src\cli.cs` | Fenster, Kommandozeile |

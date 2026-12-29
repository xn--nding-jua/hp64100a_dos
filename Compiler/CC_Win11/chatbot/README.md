# HEDWIG – A Chatbot for the HP 64100A (DOS/64)

HEDWIG chats in German, remembers information persistently, performs calculations, tells jokes, and hosts quizzes, riddles, and number-guessing games.
It is not a language model; rather, it relies on rules, example sentences, and a small memory. Tested in MAME—**not yet verified on actual hardware**.

## Getting Started

- **In MAME:** Run `python baue.py -run` (note: this uses a disposable copy; any information remembered during the session will be lost afterward).
- **486-based system with HPDISK:** `HEDWIG.HPI` is a ready-to-use disk image. Enter `HEDWIG` on the HP terminal.
- **Existing disk image or floppy disk:** Copy `HEDWIG.PRG` and `HEDWIG.DAT` to the `\BIN` directory, or transfer them to the HP using the `RECV` command. Both files must be kept together.

HEDWIG requires memory bank 0 (addresses 4000–7FFF). If RAM is missing in this range, the program will notify you upon startup.

## Trying It Out

`Mein Hund heisst Rex` (My dog ​​is named Rex) … `Wie heisst mein Hund?` (What is my dog's name?) · `Ich wohne in Kassel` (I live in Kassel) · `Was weisst du ueber mich?` (What do you know about me?) · `Was ist 17 mal 23?` (What is 17 times 23?) ·
`Was ist ein Dackel?` (What is a dachshund? — it may not know yet, but it will learn) · `Merke dir, dass …` (Remember that…) · `Erzaehl mir einen Witz` (Tell me a joke) · `Quiz` · `Vergiss alles` (Forget everything) · `Tschuess` (Goodbye)

Use `ae`, `oe`, `ue`, and `ss` for German umlauts and the letter 'ß'. Minor typos are acceptable. Information that has been "remembered" is stored as text in `\BIN\HEDWIG.MEM`.

## Expanding

All text content is located in `gespraech.txt`; the format is explained at the top of that file. Example:

# AQUARIUM
? I have an aquarium | I have fish
! Fish are pleasantly quiet. How many do you have? 
a INTERESTING

Then run `python baue.py`. `woerter.txt` contains synonymous words, while `stopp.txt` contains words that carry no independent meaning.
Limits: 255 entries (currently 188), tables 32 KB (currently 20 KB). The compiler and image are sourced from `..\HP64100A` (or an alternative location specified by the `HP64100A` environment variable).
`python test/gespraech.py` executes the test conversations located in `test/` within MAME and outputs the results.
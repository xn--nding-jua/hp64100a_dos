// FORMAT d: [/S] [/Q]   legt ein leeres DOS/64-Dateisystem an.  /S uebertraegt das System (startfaehig)
// Interne Laufwerke werden vorher physisch formatiert und gelesen; /Q laesst das weg
include "../format.c"
int main() { format(0); }

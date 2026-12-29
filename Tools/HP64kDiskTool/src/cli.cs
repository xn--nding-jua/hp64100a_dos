// hpi.exe - Kommandozeile zu HPITool
using System; using System.Collections.Generic; using System.IO; using System.Text;

static class Cli {
    const string USAGE = @"hpi 1.0 - Images des HP 64100A bearbeiten (.hpi .img .imd .d88 .td0)

hpi ls IMAGE [ORDNER]                 Inhalt anzeigen, samt Unterordnern
hpi get IMAGE PFAD... [-o ZIEL] [-raw] auf den PC entpacken (PFAD * = alles)
hpi put IMAGE DATEI... [-d ORDNER]    Dateien und Ordner hinzufügen, vorhandene ersetzen
hpi mv IMAGE VON NACH                 verschieben oder umbenennen
hpi md IMAGE ORDNER                   Ordner anlegen
hpi del IMAGE PFAD... [-f]            löschen, Ordner samt Inhalt (-f = auch schreibgeschützte)
hpi check IMAGE                       Dateisystem prüfen
hpi new hd|fd|fd8 IMAGE [-sys VORLAGE] leeres Image; mit VORLAGE startfähig
hpi convert IMAGE NEU                 umwandeln, Format nach Endung (.img .hpi .imd .d88)

-raw = HP-Quelltexte unverändert statt als PC-Text.  -nobak = keine Sicherung IMAGE.bak anlegen
";
    static int Main(string[] arg) {
        List<string> a = new List<string>(); string o = ".", d = "", sys = null; bool raw = false, force = false;
        try {
            for (int i = 0; i < arg.Length; i++) {
                string x = arg[i]; if (x == "-raw") raw = true; else if (x == "-f") force = true; else if (x == "-nobak") DiskImage.Backup = false;
                else if (x == "-o" || x == "-d" || x == "-sys") { if (++i >= arg.Length) throw new ImgErr("Wert fehlt nach " + x); if (x == "-o") o = arg[i]; else if (x == "-d") d = arg[i]; else sys = arg[i]; }
                else if (x.StartsWith("-")) throw new ImgErr("Unbekannte Option " + x); else a.Add(x);
            }
            string c = a.Count > 0 ? a[0] : ""; int need = "ls check".IndexOf(c) >= 0 ? 2 : c == "mv" ? 4 : 3; if (c == "" || a.Count < need) { Console.Write(USAGE); return 1; }
            if (c == "new") {
                if (File.Exists(a[2])) throw new ImgErr(a[2] + " gibt es schon."); FatFs s = null; if (sys != null) { s = FileSys.Open(sys) as FatFs; if (s == null) throw new ImgErr("Die Vorlage ist kein DOS/64-Image."); }
                DiskImage.Export(FatFs.Create(a[1], s), a[2]); return 0;
            }
            if (c == "convert") { if (File.Exists(a[2])) throw new ImgErr(a[2] + " gibt es schon."); DiskImage.Export(DiskImage.Open(a[1]).Data, a[2]); return 0; }
            FileSys v = FileSys.Open(a[1]); v.TextMode = !raw; FatFs w = v as FatFs; if ("put mv md del".IndexOf(c) >= 0 && w == null) throw new ImgErr(v.ReadOnlyReason);
            if (c == "ls") { Console.WriteLine(v.Kind + ", " + v.Img.Format + (v.ReadOnlyReason != null ? ", nur lesen: " + v.ReadOnlyReason : "")); Ls(v, a.Count > 2 ? a[2] : ""); Console.WriteLine(v.Free + " Byte frei"); }
            else if (c == "check") { List<string> e = v.Check(); foreach (string s in e) Console.WriteLine(s); if (e.Count == 0) Console.WriteLine("Dateisystem in Ordnung"); return e.Count == 0 ? 0 : 1; }
            else if (c == "get") { Directory.CreateDirectory(o); for (int i = 2; i < a.Count; i++) if (a[i] == "*") foreach (Entry e in v.List("")) v.Extract(e, o, null); else v.Extract(v.Need(a[i]), o, null); }
            else if (c == "put") { List<string> r = new List<string>(); w.Change(delegate { for (int i = 2; i < a.Count; i++) { if (!File.Exists(a[i]) && !Directory.Exists(a[i])) throw new ImgErr("Datei nicht gefunden: " + a[i]); w.AddFromPc(a[i], d, null, r); } }); foreach (string s in r) Console.WriteLine("umbenannt: " + s); }
            else if (c == "md") w.MkDir(a[2]);
            else if (c == "del") w.Change(delegate { for (int i = 2; i < a.Count; i++) w.Delete(a[i], force); });
            else if (c == "mv") { Entry t = w.Find(a[3]); if (FileSys.Norm(a[3]) == "" || t != null && t.IsDir) w.Move(a[2], a[3], FileSys.Leaf(FileSys.Norm(a[2])), false); else w.Move(a[2], FileSys.Parent(FileSys.Norm(a[3])), FileSys.Leaf(FileSys.Norm(a[3])), false); }
            else throw new ImgErr("Unbekannter Befehl " + c); return 0;
        } catch (Exception e) { if (!(e is ImgErr || e is IOException || e is UnauthorizedAccessException)) throw; Console.Error.WriteLine("Fehler: " + e.Message); return 1; }
    }
    static void Ls(FileSys v, string dir) { foreach (Entry e in v.List(dir)) { Console.WriteLine("{0,-28}{1,10}  {2}{3}", e.FullPath, e.IsDir ? "<DIR>" : e.Size.ToString(), e.Time.HasValue ? e.Time.Value.ToString("dd.MM.yyyy HH:mm") : "", e.Locked && v is FatFs ? "  R" : ""); if (e.IsDir) Ls(v, e.FullPath); } }
}

// Dateisysteme: DOS/64 (FAT12/FAT16, lesen und schreiben) und HP 64000 (Original, nur lesen)
using System; using System.Collections.Generic; using System.IO; using System.Text;

public class Entry {
    public string Name, Dir = "", Type = "", User = "", ExportName;
    public bool IsDir; public long Size; public DateTime? Time; public int Attr, Start; public int Off;
    public string FullPath { get { return Dir == "" ? Name : Dir + "\\" + Name; } }
    public bool Locked { get { return (Attr & 1) != 0; } }
}

public abstract class FileSys {
    public DiskImage Img; public string Kind, ReadOnlyReason; public long Free, Total;
    public bool TextMode = true;                                     // HP: Quelltexte beim Entpacken in PC-Text wandeln
    public abstract List<Entry> List(string dir);
    public abstract byte[] Read(Entry e);
    public abstract List<string> Check();
    public static FileSys Mount(DiskImage m) {
        if (FatFs.Looks(m.Data)) return new FatFs(m);
        if (HpFs.Looks(m.Data)) return new HpFs(m);
        throw new ImgErr("Kein bekanntes Dateisystem gefunden.\nErkannt werden DOS/64 (FAT12/FAT16) und Datenträger des originalen HP-64000-Systems.");
    }
    public static FileSys Open(string path) { return Mount(DiskImage.Open(path)); }
    public static string Norm(string p) { return string.Join("\\", p.Split(new[] { '\\', '/' }, StringSplitOptions.RemoveEmptyEntries)); }
    public static string Parent(string p) { int i = p.LastIndexOf('\\'); return i < 0 ? "" : p.Substring(0, i); }
    public static string Leaf(string p) { return p.Substring(p.LastIndexOf('\\') + 1); }
    public Entry Find(string path) {
        path = Norm(path); if (path == "") return null; string n = Leaf(path);
        foreach (Entry e in List(Parent(path))) if (string.Equals(e.Name, n, StringComparison.OrdinalIgnoreCase)) return e; return null;
    }
    public Entry Need(string path) { Entry e = Find(path); if (e == null) throw new ImgErr("Nicht gefunden: " + path); return e; }
    /// Datei oder Ordner auf den PC entpacken; confirm(Ziel) entscheidet über das Überschreiben
    public int Extract(Entry e, string dir, Func<string, bool> confirm) {
        string t = Path.Combine(dir, e.ExportName ?? e.Name);
        if (e.IsDir) { Directory.CreateDirectory(t); int n = 0; foreach (Entry x in List(e.FullPath)) n += Extract(x, t, confirm); return n; }
        byte[] b = Read(e); if (File.Exists(t) && confirm != null && !confirm(t)) return 0;
        File.WriteAllBytes(t, b); if (e.Time.HasValue) File.SetLastWriteTime(t, e.Time.Value); return 1;
    }
}

public class FatFs : FileSys {
    readonly byte[] d; readonly int spc, res, nf, root, spf, rs, ds, ncl, csz; readonly bool f16;
    static int W(byte[] b, int o) { return b[o] | b[o+1] << 8; }
    static void SW(byte[] b, int o, int v) { b[o] = (byte)v; b[o+1] = (byte)(v >> 8); }
    public static bool Looks(byte[] b) {
        if (b.Length < 512 || b[510] != 0x55 || b[511] != 0xAA || W(b, 11) != 512) return false; int spc = b[13], nf = b[16], root = W(b, 17), spf = W(b, 22), res = W(b, 14);
        if (spc == 0 || (spc & spc - 1) != 0 || nf == 0 || nf > 2 || spf == 0 || spf > 256 || res == 0 || root == 0 || (root & 15) != 0) return false;
        long n = W(b, 19); if (n == 0) n = BitConverter.ToUInt32(b, 32); long s = res + nf * spf + root / 16; return n > s && n * 512 <= b.Length && (n - s) / spc <= 65520;
    }
    public FatFs(DiskImage m) {
        Img = m; d = m.Data; spc = d[13]; res = W(d, 14); nf = d[16]; root = W(d, 17); spf = W(d, 22); long n = W(d, 19); if (n == 0) n = BitConverter.ToUInt32(d, 32);
        rs = res + nf * spf; ds = rs + root / 16; ncl = (int)((n - ds) / spc); f16 = ncl >= 4085; csz = spc * 512;
        if ((ncl + 2) * (f16 ? 4 : 3) / 2 > spf * 512) throw new ImgErr("Die FAT ist kleiner als das Dateisystem, das Image ist beschädigt.");
        Kind = "DOS/64 (" + (f16 ? "FAT16" : "FAT12") + ")"; ReadOnlyReason = m.ReadOnlyReason; Count();
        foreach (string s in Check()) if (!s.StartsWith(LOST) && ReadOnlyReason == null) ReadOnlyReason = "Das Dateisystem ist beschädigt (" + s + ").";
    }
    const string LOST = "Verlorene Cluster";
    void Count() { int k = 0; for (int c = 2; c < ncl + 2; c++) if (Get(c) == 0) k++; Free = (long)k * csz; Total = (long)ncl * csz; }

    // ---- FAT
    int Get(int c) { int o = res * 512; if (f16) return W(d, o + c * 2); int v = W(d, o + c * 3 / 2); v = (c & 1) != 0 ? v >> 4 : v & 0xFFF; return v >= 0xFF0 ? v | 0xF000 : v; }
    void Set(int c, int v) {
        for (int i = 0; i < nf; i++) {
            int o = (res + i * spf) * 512 + (f16 ? c * 2 : c * 3 / 2), w = v; if (!f16) { int x = W(d, o); w &= 0xFFF; w = (c & 1) != 0 ? x & 15 | w << 4 : x & 0xF000 | w; }
            Touch(o, 2); SW(d, o, w);
        }
    }
    List<int> Chain(int c) {
        List<int> r = new List<int>(); if (c == 0) return r;
        while (c < 0xFFF8) { if (c < 2 || c >= ncl + 2) throw new ImgErr("ungültiger Cluster " + c + " in der FAT"); r.Add(c); if (r.Count > ncl) throw new ImgErr("Schleife in der FAT"); c = Get(c); }
        return r;
    }
    int Off(int c) { return (ds + (c - 2) * spc) * 512; }
    List<int> Alloc(int n) {
        List<int> r = new List<int>(); for (int c = 2; r.Count < n; c++) { if (c >= ncl + 2) throw new ImgErr("Im Image ist nicht genug Platz frei."); if (Get(c) == 0) r.Add(c); }
        for (int i = 0; i < n; i++) Set(r[i], i + 1 < n ? r[i+1] : 0xFFFF); return r;
    }
    void FreeChain(int c) { foreach (int x in Chain(c)) Set(x, 0); }

    // ---- Transaktion: Änderungen erst im Speicher, bei Fehlern zurück, dann prüfen und schreiben
    Dictionary<int, byte[]> undo;
    void Touch(int o, int n) { if (undo == null) throw new InvalidOperationException("Schreiben ohne Transaktion"); for (int s = o / 512; s <= (o + n - 1) / 512; s++) if (!undo.ContainsKey(s)) { byte[] b = new byte[512]; Array.Copy(d, s * 512, b, 0, 512); undo[s] = b; } }
    void Write(int o, byte[] b) { Touch(o, b.Length); Array.Copy(b, 0, d, o, b.Length); }
    public void Change(Action a) {
        if (ReadOnlyReason != null) throw new ImgErr("Das Image kann nicht geändert werden: " + ReadOnlyReason); if (undo != null) { a(); return; }
        List<string> before = Check(); undo = new Dictionary<int, byte[]>();
        try {
            a(); foreach (string s in Check()) if (!before.Contains(s)) throw new ImgErr("Interne Prüfung fehlgeschlagen, nichts geändert: " + s);
            List<int> l = new List<int>(); foreach (KeyValuePair<int, byte[]> k in undo) for (int i = 0; i < 512; i++) if (d[k.Key * 512 + i] != k.Value[i]) { l.Add(k.Key); break; }
            l.Sort(delegate(int x, int y) { int p = Rank(x), q = Rank(y); return p != q ? p - q : x - y; });    // erst Daten, dann FAT, dann Wurzelverzeichnis
            if (l.Count > 0) Img.Save(l);
        } catch { foreach (KeyValuePair<int, byte[]> k in undo) Array.Copy(k.Value, 0, d, k.Key * 512, 512); throw; }
        finally { undo = null; Count(); }
    }
    int Rank(int s) { return s >= ds ? 0 : s < rs ? 1 : 2; }

    // ---- Verzeichnisse
    IEnumerable<int> Slots(int dir) {
        if (dir == 0) for (int i = 0; i < root; i++) yield return rs * 512 + i * 32;
        else foreach (int c in Chain(dir)) for (int i = 0; i < csz; i += 32) yield return Off(c) + i;
    }
    static readonly Encoding L1 = Encoding.GetEncoding(28591);
    Entry Make(int o, string dir) {
        Entry e = new Entry(); e.Off = o; e.Dir = dir; string n = L1.GetString(d, o, 8).TrimEnd(), x = L1.GetString(d, o + 8, 3).TrimEnd(); e.Name = x == "" ? n : n + "." + x;
        e.Attr = d[o+11]; e.IsDir = (e.Attr & 16) != 0; e.Start = W(d, o + 26); e.Size = e.IsDir ? 0 : BitConverter.ToUInt32(d, o + 28); e.Type = e.IsDir ? "Ordner" : x;
        int t = W(d, o + 22), a = W(d, o + 24); try { e.Time = new DateTime(1980 + (a >> 9), a >> 5 & 15, a & 31, t >> 11, t >> 5 & 63, Math.Min(59, (t & 31) * 2)); } catch (ArgumentOutOfRangeException) { }
        return e;
    }
    List<Entry> Raw(int dir, string path) {
        List<Entry> r = new List<Entry>(); foreach (int o in Slots(dir)) { if (d[o] == 0) break; if (d[o] == 0xE5 || d[o] == '.' || (d[o+11] & 8) != 0) continue; r.Add(Make(o, path)); } return r;
    }
    int Cluster(string dir) {
        int c = 0; foreach (string p in Norm(dir).Split(new[] { '\\' }, StringSplitOptions.RemoveEmptyEntries)) { Entry f = null; foreach (Entry e in Raw(c, "")) if (e.IsDir && e.Name.Equals(p, StringComparison.OrdinalIgnoreCase)) f = e; if (f == null) throw new ImgErr("Ordner nicht gefunden: " + dir); c = f.Start; } return c;
    }
    public override List<Entry> List(string dir) { dir = Norm(dir); return Raw(Cluster(dir), dir); }
    public override byte[] Read(Entry e) {
        byte[] b = new byte[e.Size]; int k = 0; foreach (int c in Chain(e.Start)) { int n = (int)Math.Min(csz, e.Size - k); if (n <= 0) break; Array.Copy(d, Off(c), b, k, n); k += n; }
        if (k < e.Size) throw new ImgErr(e.FullPath + ": Datei ist im Image unvollständig."); return b;
    }

    // ---- Namen nach den Regeln von DOS/64
    public static bool ValidName(string n) {
        int p = n.IndexOf('.'); string a = p < 0 ? n : n.Substring(0, p), x = p < 0 ? "" : n.Substring(p + 1); if (a.Length < 1 || a.Length > 8 || x.Length > 3 || p >= 0 && x == "") return false;
        foreach (char c in a + x) if (!Ok(c)) return false; return true;
    }
    static bool Ok(char c) { return c > 32 && c < 127 && ".:\"<>|,;=+[]*?/\\".IndexOf(c) < 0; }
    /// PC-Name -> 8.3; gleicht bei Kürzung mit ~1, ~2 ... gegen vorhandene Namen ab
    public static string ShortName(string n, ICollection<string> taken) {
        string u = n.ToUpperInvariant(); if (ValidName(u)) return u;
        u = u.Replace("Ä", "AE").Replace("Ö", "OE").Replace("Ü", "UE").Replace("ß", "SS").Replace("ẞ", "SS"); int p = u.LastIndexOf('.'); string a = p > 0 ? u.Substring(0, p) : u, x = p > 0 ? u.Substring(p + 1) : "";
        StringBuilder s = new StringBuilder(), y = new StringBuilder(); foreach (char c in a) if (c != ' ') s.Append(Ok(c) ? c : '_'); foreach (char c in x) if (c != ' ') y.Append(Ok(c) ? c : '_');
        a = s.Length == 0 ? "_" : s.ToString(); x = y.ToString(); if (x.Length > 3) x = x.Substring(0, 3); if (x != "") x = "." + x; string b = (a.Length > 8 ? a.Substring(0, 8) : a) + x;
        for (int i = 1; taken.Contains(b); i++) { string t = "~" + i; b = (a.Length > 8 - t.Length ? a.Substring(0, 8 - t.Length) : a) + t + x; } return b;
    }
    byte[] N83(string n) {
        n = n.ToUpperInvariant(); if (!ValidName(n)) throw new ImgErr("Ungültiger Name: " + n + "\nErlaubt sind 8 Zeichen, Punkt, 3 Zeichen, ohne Leerzeichen und Umlaute."); int p = n.IndexOf('.');
        return Encoding.ASCII.GetBytes(((p < 0 ? n : n.Substring(0, p)).PadRight(8) + (p < 0 ? "" : n.Substring(p + 1)).PadRight(3)));
    }
    int NewSlot(int dir) {
        foreach (int o in Slots(dir)) if (d[o] == 0 || d[o] == 0xE5) return o;
        if (dir == 0) throw new ImgErr("Das Hauptverzeichnis ist voll (" + root + " Einträge)."); List<int> ch = Chain(dir); int c = Alloc(1)[0]; Set(ch[ch.Count-1], c); Write(Off(c), new byte[csz]); return Off(c);
    }
    static byte[] Dirent(byte[] name, int attr, DateTime t, int start, uint size) {
        byte[] e = new byte[32]; name.CopyTo(e, 0); e[11] = (byte)attr; if (t.Year < 1980) t = new DateTime(1980, 1, 1); if (t.Year > 2107) t = new DateTime(2107, 12, 31);
        SW(e, 22, t.Hour << 11 | t.Minute << 5 | t.Second / 2); SW(e, 24, t.Year - 1980 << 9 | t.Month << 5 | t.Day); SW(e, 26, start); BitConverter.GetBytes(size).CopyTo(e, 28); return e;
    }
    Entry In(string dir, string name) { return Find(Norm(dir + "\\" + name)); }

    // ---- Änderungen
    public void Add(string dir, string name, byte[] data, DateTime time) {
        Change(delegate {
            byte[] nm = N83(name); Entry old = In(dir, name); int o;
            if (old != null) { if (old.IsDir) throw new ImgErr(name + " ist im Image ein Ordner."); if (old.Locked) throw new ImgErr(old.FullPath + " ist schreibgeschützt (Attribut R)."); FreeChain(old.Start); o = old.Off; } else o = NewSlot(Cluster(dir));
            List<int> cl = Alloc((data.Length + csz - 1) / csz); for (int i = 0; i < cl.Count; i++) { byte[] b = new byte[csz]; Array.Copy(data, i * csz, b, 0, Math.Min(csz, data.Length - i * csz)); Write(Off(cl[i]), b); }
            Write(o, Dirent(nm, 32, time, cl.Count > 0 ? cl[0] : 0, (uint)data.Length));
        });
    }
    public const int MaxPath = 60;                                   // DOS/64 merkt sich das aktuelle Verzeichnis in 64 Zeichen
    void PathOk(string p) { if (p.Length > MaxPath) throw new ImgErr("Der Pfad ist für DOS/64 zu lang (höchstens " + MaxPath + " Zeichen): " + p); }
    public void MkDir(string path) {
        path = Norm(path).ToUpperInvariant();
        Change(delegate {
            string dir = Parent(path), name = Leaf(path); byte[] nm = N83(name); PathOk(path); if (Find(path) != null) throw new ImgErr(path + " gibt es schon."); int p = Cluster(dir), o = NewSlot(p), c = Alloc(1)[0]; DateTime t = DateTime.Now;
            Write(Off(c), new byte[csz]); Write(Off(c), Dirent(Encoding.ASCII.GetBytes(".          "), 16, t, c, 0)); Write(Off(c) + 32, Dirent(Encoding.ASCII.GetBytes("..         "), 16, t, p, 0)); Write(o, Dirent(nm, 16, t, c, 0));
        });
    }
    /// Löscht Dateien und Ordner samt Inhalt. force: auch schreibgeschützte
    public void Delete(string path, bool force) {
        Change(delegate {
            Entry e = Need(path); if (e.Locked && !force) throw new ImgErr(e.FullPath + " ist schreibgeschützt (Attribut R)."); if (e.IsDir) foreach (Entry x in List(e.FullPath)) Delete(x.FullPath, force);
            FreeChain(e.Start); Write(e.Off, new byte[] { 0xE5 });
        });
    }
    /// Verschieben und Umbenennen. Vorhandene Zieldatei nur mit overwrite ersetzen
    public void Move(string from, string dir, string name, bool overwrite) {
        Change(delegate {
            Entry e = Need(from); dir = Norm(dir).ToUpperInvariant(); byte[] nm = N83(name); string to = Norm(dir + "\\" + name).ToUpperInvariant(); int dst = Cluster(dir); if (to == e.FullPath.ToUpperInvariant()) return;
            if (e.IsDir) { if ((dir + "\\").StartsWith(e.FullPath.ToUpperInvariant() + "\\")) throw new ImgErr("Ein Ordner kann nicht in sich selbst verschoben werden."); Deep(e.FullPath, to); }
            Entry z = Find(to); if (z != null) { if (z.IsDir || e.IsDir || !overwrite) throw new ImgErr(to + " gibt es schon."); Delete(to, false); }
            if (dir == e.Dir.ToUpperInvariant()) { Write(e.Off, nm); return; }
            byte[] b = new byte[32]; Array.Copy(d, e.Off, b, 0, 32); nm.CopyTo(b, 0); int o = NewSlot(dst); Write(o, b); Write(e.Off, new byte[] { 0xE5 });
            if (e.IsDir) { byte[] w = new byte[2]; SW(w, 0, dst); Write(Off(e.Start) + 32 + 26, w); }
        });
    }
    void Deep(string from, string to) { PathOk(to); foreach (Entry x in List(from)) if (x.IsDir) Deep(x.FullPath, to + "\\" + x.Name); }
    public void SetLocked(string path, bool on) { Change(delegate { Entry e = Need(path); Write(e.Off + 11, new byte[] { (byte)(on ? e.Attr | 1 : e.Attr & ~1) }); }); }
    /// Datei oder Ordner vom PC hinzufügen. ask(Ziel): true = ersetzen, false = auslassen
    public int AddFromPc(string src, string dir, Func<string, bool> ask, List<string> renamed) {
        int n = 0;
        Change(delegate {
            HashSet<string> have = new HashSet<string>(StringComparer.OrdinalIgnoreCase); foreach (Entry x in List(dir)) have.Add(x.Name); string pc = Path.GetFileName(src.TrimEnd('\\', '/')), nm = ShortName(pc, have); if (nm != pc.ToUpperInvariant()) renamed.Add(pc + "  →  " + nm);
            Entry old = In(dir, nm); string full = Norm(dir + "\\" + nm);
            if (Directory.Exists(src)) {
                if (old != null && !old.IsDir) throw new ImgErr(full + " ist im Image eine Datei, auf dem PC ein Ordner."); if (old == null) MkDir(full);
                string[] l = Directory.GetFileSystemEntries(src); Array.Sort(l, StringComparer.OrdinalIgnoreCase); foreach (string f in l) n += AddFromPc(f, full, ask, renamed);
            } else {
                if (old != null) { if (old.IsDir) throw new ImgErr(full + " ist im Image ein Ordner."); if (ask != null && !ask(full)) return; }
                if (new FileInfo(src).Length > Total) throw new ImgErr(pc + " ist größer als das ganze Image."); Add(dir, nm, File.ReadAllBytes(src), File.GetLastWriteTime(src)); n++;
            }
        });
        return n;
    }

    public override List<string> Check() {
        List<string> err = new List<string>(); string[] used = new string[ncl + 2]; Walk(0, 0, "", err, used, 0);
        int lost = 0; for (int c = 2; c < ncl + 2; c++) { int v = Get(c); if (v != 0 && v != 0xFFF7 && used[c] == null) lost++; } if (lost > 0) err.Add(LOST + ": " + lost);
        for (int i = 1; i < nf; i++) for (int k = 0; k < spf * 512; k++) if (d[res * 512 + k] != d[(res + i * spf) * 512 + k]) { err.Add("Die FAT-Kopien sind verschieden"); break; }
        return err;
    }
    void Walk(int dir, int parent, string path, List<string> err, string[] used, int depth) {
        if (depth > 32) { err.Add(path + ": Ordner zu tief verschachtelt"); return; }
        List<Entry> l; try { l = Raw(dir, path); } catch (ImgErr x) { err.Add(path + ": " + x.Message); return; }
        HashSet<string> names = new HashSet<string>();
        foreach (Entry e in l) {
            string p = e.FullPath; if (!names.Add(e.Name)) err.Add(p + ": Name doppelt vorhanden"); List<int> ch; try { ch = Chain(e.Start); } catch (ImgErr x) { err.Add(p + ": " + x.Message); continue; }
            bool cross = false; foreach (int c in ch) { if (used[c] != null) { err.Add(p + ": teilt Cluster " + c + " mit " + used[c]); cross = true; break; } used[c] = p; }
            if (e.IsDir) { if (ch.Count == 0) err.Add(p + ": Ordner ohne Daten"); else if (!cross) { if (d[Off(e.Start)+32] == '.' && d[Off(e.Start)+33] == '.' && W(d, Off(e.Start) + 58) != dir) err.Add(p + ": \"..\" zeigt auf den falschen Ordner"); Walk(e.Start, dir, p, err, used, depth + 1); } }
            else if ((e.Size + csz - 1) / csz != ch.Count) err.Add(p + ": Größe " + e.Size + " passt nicht zu " + ch.Count + " Clustern");
        }
    }

    // ---- neue Images
    public bool Bootable { get { int k = BootAt(d); return Encoding.ASCII.GetString(d, 3, 5) == "DOS64" && k > 0 && BW(d, k + 2) + BW(d, k + 6) > 4; } }
    static int BW(byte[] b, int o) { return b[o] << 8 | b[o+1]; }
    static void SB(byte[] b, int o, int v) { b[o] = (byte)(v >> 8); b[o+1] = (byte)v; }
    static int BootAt(byte[] b) { return BW(b, 26) == 0x0C45 && BW(b, 28) == 0x1234 ? 70 : 64; }     // interne Floppy ab Wort 35, sonst ab Wort 32
    // Meldung "NO SYSTEM" für Datenträger ohne System: nosys() aus OS/src/format.c, übersetzt
    const string NOSYS = "0413b40d0412b40c0411b40b0410b40a040fb409040e300930046ffffa18fa19fa1afa1bfa1c4e4f2053595354454d200002";
    /// kind: hd, fd, fd8. sys = startfähiges Image, aus dem das System übernommen wird (oder null)
    public static byte[] Create(string kind, FatFs sys) {
        int n, spc, rt, rsv, f, med, sf, spt, hd, len; bool h = kind == "hd", i5 = kind == "fd";
        if (h) { n = 108416; spc = 4; rt = 512; rsv = 110; f = 2; med = 0xF8; sf = 106; spt = 32; hd = 7; len = DiskImage.HD; }
        else if (i5) { n = 560; spc = 1; rt = 64; rsv = 72; f = 1; med = 0xFD; sf = 3; spt = 16; hd = 2; len = DiskImage.FD; }
        else if (kind == "fd8") { n = 2250; spc = 1; rt = 64; rsv = 72; f = 1; med = 0xE5; sf = 7; spt = 30; hd = 2; len = DiskImage.FD8; }
        else throw new ImgErr("Unbekannter Image-Typ: " + kind + " (möglich: hd, fd, fd8)");
        byte[] b = new byte[len]; b[0] = 0xEB; b[1] = 0xFE; b[2] = 0x90; Encoding.ASCII.GetBytes("DOS64   ", 0, 8, b, 3); SW(b, 11, 512); b[13] = (byte)spc; SW(b, 14, rsv); b[16] = (byte)f; SW(b, 17, rt); if (n < 65536) SW(b, 19, n); else BitConverter.GetBytes(n).CopyTo(b, 32);
        b[21] = (byte)med; SW(b, 22, sf); SW(b, 24, spt); SW(b, 26, hd); b[36] = (byte)(h ? 0x80 : 0); b[38] = 0x29; BitConverter.GetBytes((int)DateTime.Now.Ticks).CopyTo(b, 39); Encoding.ASCII.GetBytes("DOS64      " + (h ? "FAT16   " : "FAT12   "), 0, 19, b, 43); b[510] = 0x55; b[511] = 0xAA;
        if (i5) { SB(b, 26, 0x0C45); SB(b, 28, 0x1234); int q = 0; for (int i = 0; i < 30; i += 2) q += BW(b, i); if (sys != null) for (int i = 30; i < 70; i += 2) SB(b, i, q); }
        int at = i5 ? 70 : 64;
        if (sys != null) {
            if (!sys.Bootable) throw new ImgErr("Die Vorlage enthält kein DOS/64-System."); byte[] s = sys.d; int k = BootAt(s), bl = BW(s, k + 2) + BW(s, k + 6); if ((bl + 2) / 2 > rsv || 256 + bl * 256 > sys.res * 512) throw new ImgErr("Das System der Vorlage ist zu groß.");
            Array.Copy(s, k, b, at, 10); SB(b, at + 8, BW(s, k + 8) + (k == 70 ? 2 : 0) - (i5 ? 2 : 0)); Array.Copy(s, 256, b, 256, bl * 256); if (at == 64) Encoding.ASCII.GetBytes("DOS/64", 0, 6, b, 74);
        } else if (!i5) { SB(b, at, 0x9100); SB(b, at + 2, 1); SB(b, at + 4, 0x9180); SB(b, at + 6, 1); SB(b, at + 8, 0x9100); for (int i = 0; i < NOSYS.Length / 2; i++) b[256+i] = Convert.ToByte(NOSYS.Substring(i * 2, 2), 16); }
        for (int i = 0; i < f; i++) { int o = (rsv + i * sf) * 512; b[o] = (byte)med; b[o+1] = b[o+2] = 0xFF; if (h) b[o+3] = 0xFF; }
        return b;
    }
}

// Originalformat des HP-64000-Betriebssystems, aus 44 Originaldisketten ermittelt.
// Record = 2048 Byte (Diskette) oder 4096 Byte (HP 7945): Vorgänger, Daten, Nachfolger (FFFF = Ende).
// Record 0: Wort 0 = erster Verzeichnisrecord, (Wort 1 + 1) * 256 = Verzeichnisgröße, (Wort 2 + 1) * 256 = Recordgröße; danach folgt der Record der Freiliste.
// Wort 8 (erster Datenrecord) ist nur auf Disketten gesetzt.
// Verzeichniseintrag 32 Byte: Längen, Name, Benutzer, dann ab Wort 8: Typ, erster, letzter Record, Anzahl, geändert (Tag, Minute), benutzt (Tag, Minute)
public class HpFs : FileSys {
    readonly byte[] d; readonly int nrec; readonly List<Entry> all = new List<Entry>(); readonly int R;
    static readonly string[] TY = { "", "system", "source", "reloc", "absolute", "listing", "emul_com", "link_com", "trace", "prom", "data", "asmb_db", "asmb_sym", "link_sym", "comp_sym", "comp_db" };
    static int W(byte[] b, int o) { return b[o] << 8 | b[o+1]; }
    static Entry Parse(byte[] d, int o) {                            // null = kein gültiger Eintrag
        int nw = d[o] >> 5, uw = d[o] >> 3 & 3; if (nw > 4) return null; Entry e = new Entry(); e.Off = o;
        string n = Encoding.ASCII.GetString(d, o + 1, nw * 2 + 1).TrimEnd(), u = Encoding.ASCII.GetString(d, o + 2 + nw * 2, uw * 2).TrimEnd(); foreach (char c in n + u) if (c <= 32 || c >= 127) return null; if (n == "" || n.IndexOf('?') >= 0) return null;
        int t = W(d, o + 16); if ((t & 0x7FFF) >= 32) return null; e.Attr = t; e.Start = W(d, o + 18); e.User = u; e.Type = t < TY.Length ? TY[t] : t.ToString(); e.Name = n + ":" + u + ":" + e.Type; e.Size = W(d, o + 22);
        StringBuilder x = new StringBuilder(); foreach (char c in n + (u == "" ? "" : "_" + u) + "." + e.Type) x.Append(Array.IndexOf(Path.GetInvalidFileNameChars(), c) >= 0 ? '_' : c); e.ExportName = x.ToString();
        if (t != 1) { int day = W(d, o + 24), m = W(d, o + 26); if (m < 1440) e.Time = new DateTime(1976, 1, 1).AddDays(day).AddMinutes(m); }
        else if (2 + nw * 2 + uw * 2 <= 14 && W(d, o + 14) < 0x2020) e.Time = new DateTime(1976, 1, 1).AddDays(W(d, o + 14));      // system: nur der Tag
        return e;
    }
    static bool Range(byte[] d, out int R, out int a, out int b) {
        R = (W(d, 4) + 1) * 256; a = W(d, 0); b = a + ((W(d, 2) + 1) * 256 + R - 1) / R;
        return (R == 2048 || R == 4096) && a > 0 && (long)(b + 1) * R <= d.Length;
    }
    public static bool Looks(byte[] d) {
        int R, a, b, good = 0, bad = 0; if (!Range(d, out R, out a, out b)) return false; for (int o = a * R; o < b * R; o += 32) if (d[o] != 0) { if (Parse(d, o) != null) good++; else bad++; } return good > 0 && bad * 10 <= good;
    }
    public HpFs(DiskImage m) {
        int a, b; Img = m; d = m.Data; Range(d, out R, out a, out b); nrec = d.Length / R; Kind = "HP 64000 Original"; ReadOnlyReason = "Das Originalformat von HP kann nur gelesen werden."; Total = (long)nrec * R;
        for (int o = a * R; o < b * R; o += 32) { if (d[o] == 0) continue; Entry e = Parse(d, o); if (e == null || e.Attr == 0 || e.Attr >= 0x8000) continue; e.Size = e.Size * (R - 4); all.Add(e); }   // Typ 0 = gelöscht, Bit 15 = Gerät
        foreach (Entry e in all) if (e.Attr != 1) try { e.Size = Used(Stream(e)); } catch (ImgErr) { }
        long used = 0; foreach (Entry e in all) used += W(d, e.Off + 22); int f = b * R; Free = W(d, f) == 0xFFFF ? 0 : (long)W(d, f + 4) * R;
    }
    public override List<Entry> List(string dir) { if (Norm(dir) != "") throw new ImgErr("Das HP-Format kennt keine Ordner."); return new List<Entry>(all); }
    byte[] Stream(Entry e) {
        MemoryStream s = new MemoryStream(); int r = e.Start, p = 0xFFFF, n = 0, cnt = W(d, e.Off + 22);
        while (r != 0xFFFF) { if (r == 0 || r >= nrec) throw new ImgErr(e.Name + ": Verkettung zeigt aus dem Image heraus"); if (W(d, r * R) != p) throw new ImgErr(e.Name + ": Verkettung ist unterbrochen (Record " + r + ")"); if (++n > cnt) throw new ImgErr(e.Name + ": mehr Records als im Verzeichnis"); s.Write(d, r * R + 2, R - 4); p = r; r = W(d, r * R + R - 2); }
        if (n != cnt || p != W(d, e.Off + 20)) throw new ImgErr(e.Name + ": Datei ist unvollständig"); return s.ToArray();
    }
    // Sätze: Wort = Länge des vorigen Satzes << 8 | Länge dieses Satzes (in Wörtern), Länge 0 = Ende
    static int Used(byte[] s) { int q = 0, prev = 0; while (q + 2 <= s.Length) { int n = s[q+1]; if (s[q] != prev || q + 2 + n * 2 > s.Length) return s.Length; q += 2 + n * 2; if (n == 0) return q; prev = n; } return s.Length; }
    public static bool IsText(Entry e) { return e.Attr == 2 || e.Attr == 5; }
    public override byte[] Read(Entry e) {
        byte[] s = Stream(e); if (e.Attr == 1) return s; int u = Used(s);
        if (!TextMode || !IsText(e) || s[u-1] != 0) { Array.Resize(ref s, u); return s; }
        MemoryStream o = new MemoryStream(); for (int q = 0; s[q+1] != 0; ) { int n = s[q+1] * 2, k = n; while (k > 0 && (s[q+1+k] == 32 || s[q+1+k] == 0)) k--; o.Write(s, q + 2, k); o.WriteByte(13); o.WriteByte(10); q += 2 + n; } return o.ToArray();
    }
    public override List<string> Check() { List<string> r = new List<string>(); foreach (Entry e in all) try { Stream(e); } catch (ImgErr x) { r.Add(x.Message); } return r; }
}

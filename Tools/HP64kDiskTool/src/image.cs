// Abbild-Container: .hpi/.img (roh), .imd (ImageDisk), .d88, .td0 (TeleDisk, nur lesen) -> lineare Daten
using System; using System.Collections.Generic; using System.IO; using System.Text;

public class ImgErr : Exception { public ImgErr(string s) : base(s) { } }

public class DiskImage {
    public const int FD = 286720, FD8 = 1182720, HD = 55508992;      // 35x2x16x256, 77x2x30x256, HP 7945
    public string Path, Format, ReadOnlyReason, Comment = "";
    public byte[] Data;
    byte[] raw;                                                      // Datei wie gelesen (nur IMD/D88)
    int[] pos;                                                       // D88: Lage jedes 256-Byte-Blocks in der Datei
    class Track { public byte mode, cyl, headflags, size; public byte[] map, cmap, hmap; public byte[] type; public byte[][] data; }
    List<Track> tracks; int imdHeader;
    DateTime stamp; long length; bool backedUp;

    static int W(byte[] b, int o) { return b[o] | b[o+1] << 8; }
    static uint L(byte[] b, int o) { return BitConverter.ToUInt32(b, o); }

    public static DiskImage Open(string path) {
        DiskImage m = new DiskImage(); m.Path = System.IO.Path.GetFullPath(path); byte[] b;
        FileInfo fi = new FileInfo(m.Path); if (!fi.Exists) throw new ImgErr("Datei nicht gefunden: " + path);
        if (fi.Length > 1L << 30) throw new ImgErr("Die Datei ist größer als 1 GB, das ist kein HP-64100A-Image.");
        using (FileStream f = new FileStream(m.Path, FileMode.Open, FileAccess.Read, FileShare.ReadWrite)) { b = new byte[f.Length]; ReadAll(f, b); }
        m.Remember();
        if (b.Length < 512) throw new ImgErr("Die Datei ist zu klein für ein Image.");
        try {
            if (b[0] == 'T' && b[1] == 'D' && b[2] == 0) m.LoadTd0(b);
            else if (b[0] == 't' && b[1] == 'd' && b[2] == 0) throw new ImgErr("Dieses TeleDisk-Image ist mit \"Advanced Compression\" gepackt. Das wird nicht unterstützt.");
            else if (Encoding.ASCII.GetString(b, 0, 4) == "IMD ") m.LoadImd(b);
            else if (b.Length > 688 && L(b, 28) == b.Length && b[0x1A] <= 0x10) m.LoadD88(b);
            else { m.Format = "RAW"; m.Data = b; }
        } catch (IndexOutOfRangeException) { throw new ImgErr("Das Image ist beschädigt oder unvollständig (" + m.Format + ")."); }
        catch (ArgumentException) { throw new ImgErr("Das Image ist beschädigt oder unvollständig (" + m.Format + ")."); }
        if ((fi.Attributes & FileAttributes.ReadOnly) != 0 && m.ReadOnlyReason == null) m.ReadOnlyReason = "Die Datei ist schreibgeschützt.";
        return m;
    }
    static void ReadAll(Stream f, byte[] b) { int k = 0; while (k < b.Length) { int r = f.Read(b, k, b.Length - k); if (r <= 0) throw new ImgErr("Datei unvollständig gelesen."); k += r; } }
    void Remember() { FileInfo f = new FileInfo(Path); stamp = f.LastWriteTimeUtc; length = f.Length; }

    // ---- einzelner Sektor der 5,25-Zoll-Diskette
    static int Lba(int c, int h, int s) { return (c * 2 + h) * 16 + s; }
    static bool Ours(int c, int h, int s, int size) { return c < 35 && h < 2 && s < 16 && size == 256; }
    void Missing(bool[] have, int bad) {
        int n = 0; foreach (bool x in have) if (!x) n++;
        if (n == have.Length) throw new ImgErr("Die Diskette hat nicht das Format des HP 64100A (35 Spuren, 2 Seiten, 16 Sektoren zu 256 Byte).");
        if (n > 0) { ReadOnlyReason = n + " Sektoren fehlen im Image."; }
        if (bad > 0) Comment = (Comment + "\n" + bad + " Sektoren sind als fehlerhaft gekennzeichnet.").Trim();
    }

    void LoadTd0(byte[] d) {
        Format = "TD0"; ReadOnlyReason = "TeleDisk-Images können nur gelesen werden."; Data = new byte[FD]; bool[] have = new bool[1120]; int bad = 0, p = 12;
        if ((d[7] & 0x80) != 0) { int l = W(d, 14); Comment = Encoding.GetEncoding(28591).GetString(d, 22, l).Replace('\0', '\n').Trim('\n', ' '); p = 22 + l; }
        while (d[p] != 255) {
            int n = d[p]; p += 4;
            for (int i = 0; i < n; i++) {
                int c = d[p], h = d[p+1], s = d[p+2], size = 128 << (d[p+3] & 7), fl = d[p+4], crc = d[p+5]; p += 6; byte[] o = new byte[size];
                if ((fl & 0x30) == 0) {
                    int l = W(d, p), e = d[p+2], q = p + 3, end = p + 2 + l, k = 0;
                    if (e == 0) { Array.Copy(d, q, o, 0, size); k = size; }
                    else if (e == 1) { for (int r = W(d, q); r > 0 && k + 1 < size; r--) { o[k++] = d[q+2]; o[k++] = d[q+3]; } }
                    else while (q < end) {
                        if (d[q] == 0) { int r = d[q+1]; Array.Copy(d, q + 2, o, k, r); k += r; q += 2 + r; }
                        else { int r = d[q] * 2; for (int t = d[q+1]; t > 0; t--) { Array.Copy(d, q + 2, o, k, r); k += r; } q += 2 + r; }
                    }
                    p = end; if (k != size || (Crc(o) & 255) != crc) fl |= 2;
                }
                if (!Ours(c, h & 1, s, size)) continue;
                if ((fl & 0x32) != 0) bad++; int a = Lba(c, h & 1, s); if (have[a] && (fl & 0x32) != 0) continue;
                have[a] = true; Array.Copy(o, 0, Data, a * 256, 256);
            }
        }
        Missing(have, bad); ReadOnlyReason = "TeleDisk-Images können nur gelesen werden.";
    }
    static int Crc(byte[] b) { int c = 0; foreach (byte x in b) { c ^= x << 8; for (int i = 0; i < 8; i++) c = (c & 0x8000) != 0 ? (c << 1 ^ 0xA097) & 0xFFFF : c << 1 & 0xFFFF; } return c; }

    void LoadD88(byte[] d) {
        Format = "D88"; raw = d; Data = new byte[FD]; pos = new int[1120]; bool[] have = new bool[1120]; int bad = 0;
        for (int t = 0; t < 164; t++) {
            int o = (int)L(d, 32 + t * 4); if (o == 0 || o >= d.Length) continue; int n = W(d, o + 4);
            for (int i = 0; i < n; i++) {
                int z = W(d, o + 14); if (Ours(d[o], d[o+1], d[o+2], z)) { int a = Lba(d[o], d[o+1], d[o+2]); have[a] = true; pos[a] = o + 16; Array.Copy(d, o + 16, Data, a * 256, 256); if (d[o+8] != 0) bad++; }
                o += 16 + z;
            }
        }
        Missing(have, bad); if (d[0x1A] != 0 && ReadOnlyReason == null) ReadOnlyReason = "Der Schreibschutz ist im D88-Image gesetzt.";
    }

    void LoadImd(byte[] d) {
        Format = "IMD"; raw = d; Data = new byte[FD]; tracks = new List<Track>(); bool[] have = new bool[1120]; int bad = 0, p = Array.IndexOf(d, (byte)0x1A) + 1;
        if (p == 0) throw new ImgErr("Kein gültiges IMD-Image."); imdHeader = p; Comment = Encoding.GetEncoding(28591).GetString(d, 0, p - 1).Trim();
        while (p < d.Length) {
            Track t = new Track(); t.mode = d[p]; t.cyl = d[p+1]; t.headflags = d[p+2]; int n = d[p+3]; t.size = d[p+4]; p += 5; if (t.size > 6) throw new ImgErr("Diese IMD-Variante wird nicht unterstützt."); int z = 128 << t.size;
            t.map = Sub(d, ref p, n); if ((t.headflags & 0x80) != 0) t.cmap = Sub(d, ref p, n); if ((t.headflags & 0x40) != 0) t.hmap = Sub(d, ref p, n);
            t.type = new byte[n]; t.data = new byte[n][];
            for (int i = 0; i < n; i++) {
                int y = t.type[i] = d[p++]; if (y > 8) throw new ImgErr("Das IMD-Image ist beschädigt."); if (y == 0) continue; byte[] s = t.data[i] = new byte[z];
                if ((y & 1) != 0) { Array.Copy(d, p, s, 0, z); p += z; } else { for (int k = 0; k < z; k++) s[k] = d[p]; p++; }
                if (Ours(t.cyl, t.headflags & 1, t.map[i], z)) { int a = Lba(t.cyl, t.headflags & 1, t.map[i]); have[a] = true; if (y >= 5) bad++; Array.Copy(s, 0, Data, a * 256, 256); }
            }
            tracks.Add(t);
        }
        Missing(have, bad);
    }
    static byte[] Sub(byte[] d, ref int p, int n) { byte[] r = new byte[n]; Array.Copy(d, p, r, 0, n); p += n; return r; }

    static void Put(List<byte> o, Track t) {
        o.Add(t.mode); o.Add(t.cyl); o.Add(t.headflags); o.Add((byte)t.map.Length); o.Add(t.size); o.AddRange(t.map); if (t.cmap != null) o.AddRange(t.cmap); if (t.hmap != null) o.AddRange(t.hmap);
        for (int i = 0; i < t.map.Length; i++) {
            if (t.type[i] == 0) { o.Add(0); continue; } byte[] s = t.data[i]; bool same = true; foreach (byte x in s) if (x != s[0]) { same = false; break; }
            int k = (t.type[i] - 1) / 2 * 2 + 1; if (same) { o.Add((byte)(k + 1)); o.Add(s[0]); } else { o.Add((byte)k); o.AddRange(s); }
        }
    }
    byte[] BuildImd() {
        List<byte> o = new List<byte>(raw.Length); for (int i = 0; i < imdHeader; i++) o.Add(raw[i]);
        foreach (Track t in tracks) { for (int i = 0; i < t.map.Length; i++) if (t.type[i] != 0 && Ours(t.cyl, t.headflags & 1, t.map[i], t.data[i].Length)) Array.Copy(Data, Lba(t.cyl, t.headflags & 1, t.map[i]) * 256, t.data[i], 0, 256); Put(o, t); }
        return o.ToArray();
    }

    /// Geänderte 512-Byte-Sektoren zurückschreiben, in der angegebenen Reihenfolge
    public void Save(IList<int> sectors) {
        if (ReadOnlyReason != null) throw new ImgErr(ReadOnlyReason);
        FileInfo f = new FileInfo(Path); if (!f.Exists) throw new ImgErr("Die Image-Datei ist nicht mehr vorhanden.");
        if (f.Length != length || f.LastWriteTimeUtc != stamp) throw new ImgErr("Die Image-Datei wurde inzwischen von einem anderen Programm verändert. Bitte neu öffnen.");
        if (!backedUp) { if (Backup && !File.Exists(Path + ".bak")) { string tmp = Path + ".bak.tmp"; File.Copy(Path, tmp, true); File.Move(tmp, Path + ".bak"); } backedUp = true; }
        if (Format == "IMD") {
            byte[] n = BuildImd(); string tmp = Path + ".tmp"; File.WriteAllBytes(tmp, n); File.Replace(tmp, Path, null); raw = n;
        } else using (FileStream s = new FileStream(Path, FileMode.Open, FileAccess.Write, FileShare.Read)) {
            foreach (int x in sectors)
                if (Format == "RAW") { s.Position = x * 512L; s.Write(Data, x * 512, Math.Min(512, Data.Length - x * 512)); }
                else for (int k = 0; k < 2; k++) { s.Position = pos[x*2+k]; s.Write(Data, x * 512 + k * 256, 256); Array.Copy(Data, x * 512 + k * 256, raw, pos[x*2+k], 256); }
            s.Flush(true);
        }
        Remember();
    }
    public static bool Backup = true;

    /// Inhalt in neuer Datei ablegen; Format nach Endung
    public static void Export(byte[] data, string path) {
        string x = System.IO.Path.GetExtension(path).ToLowerInvariant(); byte[] o = data;
        if (x == ".td0") throw new ImgErr("TeleDisk-Images können nur gelesen werden.");
        if (x == ".imd" || x == ".d88") {
            if (data.Length != FD) throw new ImgErr("IMD und D88 gibt es nur für 5¼\"-Disketten (286720 Byte)."); List<byte> l = new List<byte>();
            if (x == ".imd") {
                l.AddRange(Encoding.ASCII.GetBytes("IMD 1.18: HPITool\r\n\x1a"));
                for (int t = 0; t < 70; t++) { Track k = new Track(); k.mode = 5; k.cyl = (byte)(t >> 1); k.headflags = (byte)(t & 1); k.size = 1; k.map = new byte[16]; k.type = new byte[16]; k.data = new byte[16][]; for (int s = 0; s < 16; s++) { k.map[s] = (byte)s; k.type[s] = 1; k.data[s] = new byte[256]; Array.Copy(data, (t * 16 + s) * 256, k.data[s], 0, 256); } Put(l, k); }
            } else {
                int tl = 16 * 272; byte[] h = new byte[688]; Encoding.ASCII.GetBytes("HPITOOL", 0, 7, h, 0); BitConverter.GetBytes(688 + 70 * tl).CopyTo(h, 28); for (int t = 0; t < 70; t++) BitConverter.GetBytes(688 + t * tl).CopyTo(h, 32 + t * 4); l.AddRange(h);
                for (int t = 0; t < 70; t++) for (int s = 0; s < 16; s++) { byte[] q = new byte[272]; q[0] = (byte)(t >> 1); q[1] = (byte)(t & 1); q[2] = (byte)s; q[3] = 1; q[4] = 16; q[15] = 1; Array.Copy(data, (t * 16 + s) * 256, q, 16, 256); l.AddRange(q); }
            }
            o = l.ToArray();
        }
        File.WriteAllBytes(path, o);
    }
}

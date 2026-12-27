// HCC - C-Compiler fuer DOS/64 auf dem HP 64100A. Kommandozeile, Plattenabbild, serielle Uebertragung
using System; using System.Collections.Generic; using System.Diagnostics; using System.IO; using System.Text; using System.Text.RegularExpressions;

class Volume : IDisposable {                      // FAT12/16-Abbild mit DOS/64 (Datei anlegen oder ersetzen)
    FileStream f; int spc, res, nf, root, spf, rs, ds, ncl, csz; bool f16; byte[] fat;
    public Volume(string path) {
        f = new FileStream(path, FileMode.Open, FileAccess.ReadWrite, FileShare.None); byte[] b = Rd(0, 512); int n16 = W(b, 19); long n = n16 != 0 ? (long)n16 : BitConverter.ToUInt32(b, 32);
        if (b[510] != 0x55 || b[511] != 0xAA || W(b, 11) != 512 || Encoding.ASCII.GetString(b, 3, 5) != "DOS64") { f.Close(); throw new CErr("error: " + path + " is not a raw DOS/64 disk image (.hpi or .img)"); }
        spc = b[13]; res = W(b, 14); nf = b[16]; root = W(b, 17); spf = W(b, 22); rs = res + nf * spf; ds = rs + root / 16; ncl = (int)((n - ds) / spc); f16 = ncl >= 4085; csz = spc * 512; fat = Rd(res * 512, spf * 512);
    }
    public void Dispose() { f.Close(); }
    static int W(byte[] b, int o) { return b[o] | b[o+1] << 8; }
    byte[] Rd(long o, int n) { byte[] b = new byte[n]; f.Position = o; int k = 0; while (k < n) { int r = f.Read(b, k, n - k); if (r <= 0) throw new CErr("error: disk image is too short"); k += r; } return b; }
    void Wr(long o, byte[] b) { f.Position = o; f.Write(b, 0, b.Length); }
    int Get(int c) { if (f16) return W(fat, c * 2); int v = W(fat, c * 3 / 2); v = (c & 1) != 0 ? v >> 4 : v & 0xFFF; return v >= 0xFF0 ? v | 0xF000 : v; }
    void Set(int c, int v) { int o = f16 ? c * 2 : c * 3 / 2; if (!f16) { int x = W(fat, o); v &= 0xFFF; v = (c & 1) != 0 ? x & 15 | v << 4 : x & 0xF000 | v; } fat[o] = (byte)v; fat[o+1] = (byte)(v >> 8); }
    List<int> Chain(int c) { List<int> r = new List<int>(); while (c >= 2 && c < 0xFFF0) { r.Add(c); c = Get(c); if (r.Count > ncl) throw new CErr("error: damaged FAT in the disk image"); } return r; }
    long Off(int c) { return (ds + (long)(c - 2) * spc) * 512; }
    List<int> Alloc(int n) { List<int> r = new List<int>(); for (int c = 2; r.Count < n; c++) { if (c >= ncl + 2) throw new CErr("error: disk image is full"); if (Get(c) == 0) r.Add(c); } for (int i = 0; i < n; i++) Set(r[i], i + 1 < n ? r[i+1] : 0xFFFF); return r; }
    static byte[] N83(string n) { int p = n.IndexOf('.'); string a = p < 0 ? n : n.Substring(0, p), e = p < 0 ? "" : n.Substring(p + 1); return Encoding.ASCII.GetBytes((a.PadRight(8) + e.PadRight(3)).ToUpper()); }
    long Find(int dir, string name, out byte[] ent, bool free) {
        List<KeyValuePair<long, int>> sp = new List<KeyValuePair<long, int>>(); if (dir == 0) sp.Add(new KeyValuePair<long, int>((long)rs * 512, root * 32)); else foreach (int c in Chain(dir)) sp.Add(new KeyValuePair<long, int>(Off(c), csz)); byte[] nm = name == null ? null : N83(name);
        foreach (KeyValuePair<long, int> s in sp) { byte[] b = Rd(s.Key, s.Value); for (int i = 0; i < s.Value; i += 32) { ent = new byte[32]; Array.Copy(b, i, ent, 0, 32); if (free) { if (b[i] == 0 || b[i] == 0xE5) return s.Key + i; continue; } if (b[i] == 0) return -1; if (b[i] == 0xE5 || (b[i+11] & 8) != 0) continue; bool eq = true; for (int k = 0; k < 11; k++) if (b[i+k] != nm[k]) eq = false; if (eq) return s.Key + i; } }
        ent = null; return -1;
    }
    public void Put(string path, byte[] data) {
        string[] p = path.Replace('/', '\\').Split(new[] { '\\' }, StringSplitOptions.RemoveEmptyEntries); int d = 0; byte[] e;
        for (int i = 0; i < p.Length - 1; i++) { if (Find(d, p[i], out e, false) < 0 || (e[11] & 16) == 0) throw new CErr("error: directory " + p[i] + " does not exist in the disk image"); d = W(e, 26); }
        string n = p[p.Length-1]; long o = Find(d, n, out e, false); List<int> old = new List<int>();
        if (o >= 0) { if ((e[11] & 17) != 0) throw new CErr("error: " + path + " is a directory or read-only"); old = Chain(W(e, 26)); foreach (int c in old) Set(c, 0); }
        else { o = Find(d, null, out e, true); if (o < 0) { if (d == 0) throw new CErr("error: root directory is full"); int x = Alloc(1)[0]; List<int> ch = Chain(d); Set(ch[ch.Count-1], x); Wr(Off(x), new byte[csz]); o = Off(x); } }
        List<int> cl = Alloc((data.Length + csz - 1) / csz); for (int i = 0; i < cl.Count; i++) { byte[] b = new byte[csz]; Array.Copy(data, i * csz, b, 0, Math.Min(csz, data.Length - i * csz)); Wr(Off(cl[i]), b); }
        DateTime t = DateTime.Now; e = new byte[32]; Array.Copy(N83(n), e, 11); e[11] = 32; int tm = t.Hour << 11 | t.Minute << 5 | t.Second / 2, dt = t.Year - 1980 << 9 | t.Month << 5 | t.Day; e[22] = (byte)tm; e[23] = (byte)(tm >> 8); e[24] = (byte)dt; e[25] = (byte)(dt >> 8); e[26] = (byte)cl[0]; e[27] = (byte)(cl[0] >> 8); Array.Copy(BitConverter.GetBytes(data.Length), 0, e, 28, 4); Wr(o, e);
        for (int i = 0; i < nf; i++) Wr((res + i * spf) * 512L, fat); f.Flush();
    }
}
static class Prog {
    static readonly HashSet<string> SYS = new HashSet<string>("ASTEROID BASIC DUMP EDIT FORMAT GPIB HWTEST PACMAN RECV SEND SNAKE SYSDISK TERM TETRIS".Split(' ')), CMD = new HashSet<string>("DIR LS CD CHDIR MD MKDIR RD RMDIR TYPE CAT MORE COPY CP DEL ERASE RM REN MV CLS CLEAR VER DATE TIME ECHO MEM DF CHKDSK DRIVES MOUNT ATTRIB PAUSE REM HELP REBOOT".Split(' '));
    const string USAGE = "HCC 1.0 - C compiler for DOS/64 on the HP 64100A\n\nhcc [options] file.c [more.c ...]\n\n  -o NAME.PRG    output file (default: name of the first source file)\n  -I DIR         additional include directory\n  -D NAME[=VAL]  define a macro\n  -map           write a list of all addresses (NAME.MAP)\n  -disk IMAGE    copy the program into \\BIN of a DOS/64 disk image (.hpi, .img)\n  -dir DIR       other directory in the disk image, e.g. -dir \\\n  -send COMx     send the program by XMODEM to RECV on the HP 64100A\n  -baud N        speed for -send (default 9600)\n  -run           start the program in MAME on a copy of the disk image\n  -q             no messages except errors and warnings\n";
    static int Main(string[] a) {
        List<string> src = new List<string>(), dirs = new List<string>(); Dictionary<string, string> def = new Dictionary<string, string>(); string dst = null, disk = null, dir = "\\BIN", com = null; int baud = 9600; bool map = false, run = false, quiet = false;
        try {
            for (int i = 0; i < a.Length; i++) {
                string x = a[i]; if (x[0] != '-') { src.Add(x); continue; } Func<string> next = delegate { if (++i >= a.Length) throw new CErr("error: value missing after " + x); return a[i]; };
                if (x == "-o") dst = next(); else if (x == "-I") dirs.Add(next()); else if (x.StartsWith("-I")) dirs.Add(x.Substring(2)); else if (x == "-D" || x.StartsWith("-D")) { string d = x == "-D" ? next() : x.Substring(2); int q = d.IndexOf('='); def[q < 0 ? d : d.Substring(0, q)] = q < 0 ? "1" : d.Substring(q + 1); }
                else if (x == "-map") map = true; else if (x == "-disk") disk = next(); else if (x == "-dir") dir = next(); else if (x == "-send") com = next(); else if (x == "-baud") { if (!int.TryParse(next(), out baud)) throw new CErr("error: bad value for -baud"); } else if (x == "-run") run = true; else if (x == "-q") quiet = true; else if (x == "-h" || x == "-?" || x == "--help") { Console.Write(USAGE); return 0; } else throw new CErr("error: unknown option " + x + " (hcc -h shows the help)");
            }
            if (src.Count == 0) { Console.Write(USAGE); return 1; }
            string home = AppDomain.CurrentDomain.BaseDirectory, inc = Path.Combine(home, "include"), lib = Path.Combine(home, "lib"); if (!Directory.Exists(inc) || !Directory.Exists(lib)) throw new CErr("error: the directories 'include' and 'lib' must be next to hcc.exe");
            dst = dst ?? Path.ChangeExtension(src[0], ".prg"); string name = Path.GetFileNameWithoutExtension(dst).ToUpper();
            if (!Regex.IsMatch(name, "^[A-Z0-9_-]{1,8}$")) throw new CErr("error: program name '" + name + "' must have 1 to 8 letters or digits, use -o"); if (CMD.Contains(name)) Console.Error.WriteLine("warning: DOS/64 has a built-in command " + name + ", type " + name + ".PRG to start the program");
            foreach (string s in src) if (Path.GetFullPath(s).ToLower() == Path.GetFullPath(dst).ToLower()) throw new CErr("error: output would overwrite the source file");
            Dictionary<string, Sym> G = new Dictionary<string, Sym>(); List<Sym> fu = new List<Sym>(), da = new List<Sym>(); bool fl = false, lo = false; dirs.Add(inc);
            List<string> all = new List<string>(src); string[] lf = Directory.GetFiles(lib, "*.c"); Array.Sort(lf); all.AddRange(lf);
            for (int i = 0; i < all.Count; i++) {
                if (!File.Exists(all[i])) throw new CErr("error: file not found: " + all[i]); bool user = i < src.Count; Pre p = new Pre(); p.dirs = dirs; p.Define("__HP64100__", "1"); p.Define("__DOS64__", "1"); if (user) foreach (KeyValuePair<string, string> d in def) p.Define(d.Key, d.Value);
                List<Tok> t = p.Run(all[i]);
                if (user) foreach (Tok k in t) if (k.k == TK.Str) { string s = Encoding.ASCII.GetString(k.b); if (Regex.IsMatch(s, @"%[-+ #0-9.*]*l?[feEgG]")) fl = true; if (Regex.IsMatch(s, @"%[-+ #0-9.*]*l")) lo = true; }
                new Parser(t, G, fu, da, !user).Unit();
            }
            foreach (string w in Parser.warn) Console.Error.WriteLine(w); Gen g = new Gen(G); g.noFloat = !fl; g.noLong = !lo; int start; ushort[] c = g.Build(out start);
            int[] h = { 0x3634, 0x4458, 0x8010, start, c.Length, g.endAddr, 0, 0 }; byte[] o = new byte[16 + c.Length * 2]; for (int i = 0; i < 8; i++) { o[i*2] = (byte)(h[i] >> 8); o[i*2+1] = (byte)h[i]; } for (int i = 0; i < c.Length; i++) { o[16+i*2] = (byte)(c[i] >> 8); o[17+i*2] = (byte)c[i]; }
            File.WriteAllBytes(dst, o); if (map) File.WriteAllText(Path.ChangeExtension(dst, ".map"), g.map);
            if (!quiet) Console.WriteLine(Path.GetFileName(dst) + ": " + o.Length + " bytes, memory " + (g.endAddr - 0x8010) + " of 14320 words, free for heap and stack " + g.stackFree + " words");
            if (disk != null) { ToDisk(disk, dir, name, o); if (!quiet) Console.WriteLine("copied to " + disk + " as " + dir.TrimEnd('\\', '/') + "\\" + name + ".PRG"); }
            if (com != null) Send(com, baud, o, name); if (run) return Run(home, disk, name, o); return 0;
        } catch (CErr e) { foreach (string w in Parser.warn) Console.Error.WriteLine(w); Console.Error.WriteLine(e.Message); return 1; }
        catch (IOException e) { Console.Error.WriteLine("error: " + e.Message); return 1; } catch (UnauthorizedAccessException e) { Console.Error.WriteLine("error: " + e.Message); return 1; }
    }
    static void ToDisk(string disk, string dir, string name, byte[] o) { if (SYS.Contains(name)) throw new CErr("error: " + name + " is a program of DOS/64, choose another name with -o"); if (!File.Exists(disk)) throw new CErr("error: disk image not found: " + disk); using (Volume v = new Volume(disk)) v.Put(dir.TrimEnd('\\', '/') + "\\" + name + ".PRG", o); }
    static int Crc(byte[] b) { int c = 0; foreach (byte x in b) { c ^= x << 8; for (int i = 0; i < 8; i++) c = (c & 0x8000) != 0 ? (c << 1 ^ 0x1021) & 0xFFFF : c << 1 & 0xFFFF; } return c; }
    static void Send(string com, int baud, byte[] d, string name) {
        Stream s; System.IO.Ports.SerialPort sp = null; System.Net.Sockets.TcpListener l = null;
        if (com.StartsWith("tcp:")) { l = new System.Net.Sockets.TcpListener(System.Net.IPAddress.Loopback, int.Parse(com.Substring(4))); l.Start(); s = l.AcceptTcpClient().GetStream(); s.ReadTimeout = 60000; }     // fuer Tests mit MAME
        else { sp = new System.IO.Ports.SerialPort(com, baud, System.IO.Ports.Parity.None, 8, System.IO.Ports.StopBits.One); sp.DtrEnable = sp.RtsEnable = true; sp.ReadTimeout = 60000; sp.WriteTimeout = 10000; sp.Open(); s = sp.BaseStream; }
        try {
            Console.WriteLine("Type on the HP 64100A:  RECV " + name + ".PRG   (waiting up to 60 s)"); int mode = 0; while (mode != 'C' && mode != 21) mode = s.ReadByte();
            int n = (d.Length + 127) / 128; for (int i = 1; i <= n; i++) {
                byte[] b = new byte[128]; for (int k = 0; k < 128; k++) { int q = (i - 1) * 128 + k; b[k] = q < d.Length ? d[q] : (byte)26; } List<byte> p = new List<byte>(new byte[] { 1, (byte)i, (byte)(255 - (i & 255)) }); p.AddRange(b); if (mode == 'C') { int c = Crc(b); p.Add((byte)(c >> 8)); p.Add((byte)c); } else { int c = 0; foreach (byte x in b) c += x; p.Add((byte)c); }
                for (int t = 0; ; t++) { if (t == 10) throw new CErr("error: transfer failed"); s.Write(p.ToArray(), 0, p.Count); s.Flush(); int r; do r = s.ReadByte(); while (r == 'C'); if (r == 6) break; if (r == 24 || r < 0) throw new CErr("error: transfer cancelled by the HP 64100A"); }
                Console.Write("\r" + i + " of " + n + " blocks");
            }
            s.WriteByte(4); s.Flush(); if (s.ReadByte() != 6) throw new CErr("\nerror: end of transfer not confirmed"); Console.WriteLine(", finished");
        } catch (TimeoutException) { throw new CErr("error: no answer from the HP 64100A"); }
        finally { if (sp != null) sp.Close(); if (l != null) l.Stop(); }
    }
    static int Run(string home, string disk, string name, byte[] o) {
        string os = Path.GetFullPath(Path.Combine(home, "..\\OS")), py = Path.Combine(os, "tools\\run.py"), img = disk ?? Path.Combine(os, "images\\dos64-hd.hpi"), tmp = Path.Combine(Path.GetTempPath(), "hcc-run.hpi"); if (!File.Exists(py) || !File.Exists(img)) throw new CErr("error: -run needs MAME and run.py in " + os);
        File.Copy(img, tmp, true); File.SetAttributes(tmp, FileAttributes.Normal); ToDisk(tmp, "\\BIN", name, o); Console.WriteLine("Starting MAME, " + name + " starts after about 20 seconds. Changes on the disk are not kept.");
        ProcessStartInfo i = new ProcessStartInfo("python", "\"" + py + "\" -w -hd \"" + tmp + "\" \"18:" + name + "\\n\""); i.UseShellExecute = false; try { using (Process p = Process.Start(i)) { p.WaitForExit(); return p.ExitCode; } } catch (System.ComponentModel.Win32Exception) { throw new CErr("error: Python was not found, it is needed for -run"); }
    }
}

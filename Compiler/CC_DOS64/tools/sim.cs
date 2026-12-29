// SIM - fuehrt DOS/64-Programme (.PRG) auf dem PC aus: CPU HP 5061-3011 und die Systemaufrufe, Dateien liegen in einem Windows-Ordner.
// Ersetzt weder MAME noch das echte Geraet (kein Bildspeicher, keine Interrupts, kein HP-IB), ist aber einige hundert Mal schneller.
using System; using System.Collections.Generic; using System.IO; using System.Text;

class Sim {
    static ushort[] M = new ushort[65536]; static ushort[][] bank = { new ushort[0x4000], new ushort[0x4000] }; static int bk = 0;
    static string root = ".", cwd = ""; static string line = ""; static int lp, sw; static long ins, mem, limit = 20000000000L; static byte[] keys = new byte[0]; static int kp;
    static StringBuilder scr = new StringBuilder(); static bool stat; static Stream so = Console.OpenStandardOutput(); static Dictionary<int, long> prof; static Stream redir;
    class F { public string p; public int mode; public byte[] d; public int pos; public MemoryStream w; }
    static F[] fh = new F[5]; static int err;
    static ushort Rd(int a) { mem++; return a >= 0x4000 && a < 0x8000 ? bank[bk][a & 0x3FFF] : M[a]; }
    static void Wr(int a, int v) {
        mem++; if (a >= 0x4000 && a < 0x8000) { bank[bk][a & 0x3FFF] = (ushort)v; return; } if (a >= 0x20 && a < 0x4000) throw new Exception("write to ROM " + a.ToString("X4"));
        if (a >= 0xB800 && a < 0xFE40) throw new Exception("write to system memory " + a.ToString("X4")); M[a] = (ushort)v; if (a >= 4 && a < 8 && M[9] == 10) { if (a == 5) bk = 0; if (a == 6) bk = 1; }
    }
    static string Str(int a) { StringBuilder s = new StringBuilder(); for (int i = 0; i < 400; i++) { int w = Rd(a + i / 2 & 0xFFFF), c = (i & 1) == 0 ? w >> 8 : w & 255; if (c == 0) break; s.Append((char)c); } return s.ToString(); }
    static void PutStr(int a, string s, int pad) { for (int i = 0; i <= s.Length || i < pad; i += 2) Wr(a + i / 2, (i < s.Length ? s[i] : 0) << 8 | (i + 1 < s.Length ? s[i+1] : 0)); }
    static void Out(int c) { if (redir != null) { if (c == 10) redir.WriteByte(13); redir.WriteByte((byte)c); return; } so.WriteByte((byte)c); if (c == 10) so.Flush(); }
    static void Out(string s) { foreach (char c in s) Out(c); }
    static string Map(string p) { p = p.ToUpper(); if (p.Length > 1 && p[1] == ':') p = p.Substring(2); if (p.StartsWith("\\") || p.StartsWith("/")) p = p.Substring(1); else p = Path.Combine(cwd, p); return Path.Combine(root, p.Replace('/', '\\')); }
    static bool Name83(string p) { string n = Path.GetFileName(p); int k = n.IndexOf('.'); return n.Length > 0 && (k < 0 ? n.Length <= 8 : k <= 8 && k > 0 && n.Length - k <= 4); }
    static int Open(string n, int mode) {
        err = 0; int h = Array.IndexOf(fh, null); if (h < 0) { err = 9; return 0xFFFF; } string p = Map(n); if (!Name83(p)) { err = 10; return 0xFFFF; } bool ex = File.Exists(p); if (mode == 0 && !ex) { err = Directory.Exists(Path.GetDirectoryName(p)) ? 1 : 2; return 0xFFFF; }
        foreach (F o in fh) if (o != null && o.p == p && (mode != 0 || o.mode == 2)) { err = 8; return 0xFFFF; }
        F f = new F(); f.p = p; f.mode = mode == 0 ? 1 : 2; if (mode == 0) Retry(delegate { f.d = File.ReadAllBytes(p); }); else { f.w = new MemoryStream(); if (mode == 2 && ex) { byte[] b = File.ReadAllBytes(p); f.w.Write(b, 0, b.Length); } else File.WriteAllBytes(p, new byte[0]); } fh[h] = f; return h;
    }
    static void Close(int h) { F f = fh[h]; fh[h] = null; if (f != null && f.mode == 2) File.WriteAllBytes(f.p, f.w.ToArray()); }
    static int Token(int buf) { while (lp < line.Length && line[lp] == ' ') lp++; int s = lp; while (lp < line.Length && line[lp] != ' ') lp++; string t = line.Substring(s, lp - s); PutStr(buf, t, 0); return t.Length; }
    static readonly string[] EM = { "", "File not found", "Path not found", "Disk full", "Disk I/O error", "Not a DOS/64 disk", "File exists", "Directory not empty", "Access denied", "Too many open files", "Invalid name", "Invalid drive", "Write protected" };
    static int Key() { return kp < keys.Length ? keys[kp++] : 3; }
    static void Retry(Action a) { for (int i = 0; ; i++) try { a(); return; } catch (IOException) { if (i == 50) throw; System.Threading.Thread.Sleep(20); } }        // Virenscanner halten Dateien kurz fest
    static int Sys(int n, int a, int b) {
        int c = M[0xFE40], d = M[0xFE41];
        switch (n) {
            case 0: Out(a & 255); return 0; case 1: Out(Str(a)); return 0; case 2: Out(a.ToString().PadLeft(b)); return 0; case 3: Out(a.ToString("X" + b)); return 0;
            case 4: return Key(); case 5: return kp < keys.Length ? 1 : 0; case 6: case 7: return 0;
            case 8: { StringBuilder s = new StringBuilder(); int k; while ((k = Key()) != 10 && k != 13 && k != 3) s.Append((char)k); PutStr(a, s.ToString(), 0); if (k == 3) M[0xFE47] = 1; return s.Length; }
            case 9: return Open(Str(a), b);
            case 10: { F f = fh[a]; return f.pos < f.d.Length ? f.d[f.pos++] : 0xFFFF; }
            case 11: fh[a].w.WriteByte((byte)b); return 0;
            case 12: Close(a); return 0;
            case 13: { F f = fh[a]; int r = Math.Min(Math.Min(c, 127) * 512, f.d.Length - f.pos); for (int i = 0; i < (r + 511) / 512 * 256; i++) { int q = f.pos + i * 2; Wr(b + i, (q < f.d.Length ? f.d[q] : 0xE5) << 8 | (q + 1 < f.d.Length ? f.d[q+1] : 0xE5)); } f.pos += r; return r; }
            case 14: { F f = fh[a]; for (int i = 0; i < c; i++) { int w = Rd(b + i / 2); f.w.WriteByte((byte)((i & 1) == 0 ? w >> 8 : w)); } return 0; }
            case 15: Out(EM[err] + "\n"); err = 0; return 0; case 16: return Token(a);
            case 19: bk = a == 0 ? 0 : 1; return 0; case 20: return (int)(ins / 8000) & 0xFFFF; case 21: return 0;
            case 22: { string p = Map(Str(a)); if (!File.Exists(p)) { err = 1; return 1; } Retry(delegate { File.Delete(p); }); return 0; }
            case 25: switch (a) { case 1: return 2; case 2: PutStrSys(0xF000, line); return 0xF000; case 3: return err; case 4: { int k = M[0xFE47]; return k; } case 5: PutStrSys(0xF100, "T"); return 0xF100; case 7: return 2; case 14: return sw; case 15: return redir == null ? 0xFFFF : 1; } return 0;
            case 28: ins += a * 8000L; return 0; case 35: return b == 3 ? 3 : 0; case 36: return fh[a].d.Length & 0xFFFF; case 42: if (a == 0) { Directory.CreateDirectory(Map(Str(b))); return 0; } { string[] z = Str(b).Split(' '); File.Copy(Map(z[0]), Map(z[1]), true); return 0; } case 43: return 0;
        }
        throw new Exception("system call " + n + " is not simulated");
    }
    static void PutStrSys(int a, string s) { for (int i = 0; i <= s.Length; i += 2) M[a + i / 2] = (ushort)((i < s.Length ? s[i] : 0) << 8 | (i + 1 < s.Length ? s[i+1] : 0)); }
    static int E, O;
    static int Add(int a, int b) { int r = a + b; if (r > 0xFFFF) E = 1; if (((a ^ r) & (b ^ r) & 0x8000) != 0) O = 1; return r & 0xFFFF; }
    static void Run(int pc) {
        int r0 = M[3] - 1;
        while (true) {
            if (++ins > limit) throw new Exception("instruction limit reached"); int p = pc, w = Rd(p); pc = p + 1 & 0xFFFF; if (prof != null) { long q; prof.TryGetValue(p, out q); prof[p] = q + 1; }
            int op = w >> 11 & 15;
            if (op < 14) {
                int o = w & 0x3FF; if (o >= 512) o -= 1024; int ea = ((w & 0x400) != 0 ? p + o : o) & 0xFFFF; if ((w & 0x8000) != 0) ea = Rd(ea); int v;
                switch (op) {
                    case 0: M[0] = Rd(ea); break; case 1: M[1] = Rd(ea); break; case 2: if (Rd(ea) != M[0]) pc = pc + 1 & 0xFFFF; break; case 3: if (Rd(ea) != M[1]) pc = pc + 1 & 0xFFFF; break;
                    case 4: M[0] = (ushort)Add(M[0], Rd(ea)); break; case 5: M[1] = (ushort)Add(M[1], Rd(ea)); break; case 6: Wr(ea, M[0]); break; case 7: Wr(ea, M[1]); break;
                    case 8: M[3]++; Wr2(M[3], p); if (ea >= 0xE000 && ea < 0xE040) { M[0] = (ushort)Sys(ea - 0xE000, M[0], M[1]); pc = Rd2(M[3]) + 1; M[3]--; } else pc = ea; break;
                    case 9: v = Rd(ea) + 1 & 0xFFFF; Wr(ea, v); if (v == 0) pc = pc + 1 & 0xFFFF; break; case 10: M[0] &= Rd(ea); break; case 11: v = Rd(ea) - 1 & 0xFFFF; Wr(ea, v); if (v == 0) pc = pc + 1 & 0xFFFF; break; case 12: M[0] |= Rd(ea); break; case 13: pc = ea; break;
                }
                continue;
            }
            int s = w & 63; if (s >= 32) s -= 64; int tg = p + s & 0xFFFF; bool B = (w & 0x800) != 0; int rg = B ? 1 : 0; int x = M[rg];
            if (w >= 0x7400 && w < 0x7F40 || (w & 0xF600) == 0xF400 || (w & 0xF600) == 0xF600) {
                bool sk; bool mod = false;
                if ((w & 0x8000) == 0) {
                    switch (w & 0x77C0) { case 0x7400: sk = x != 0; break; case 0x7440: sk = x != 0; M[rg] = (ushort)(x + 1); break; case 0x7500: sk = x == 0; break; case 0x7540: sk = x == 0; M[rg] = (ushort)(x + 1); break; case 0x7600: sk = (x & 1) == 0; break; case 0x7700: sk = (x & 1) != 0; break; default: throw Bad(p, w); }
                } else {
                    switch (w & 0x7F00) { case 0x7400: case 0x7C00: sk = x < 0x8000; break; case 0x7500: case 0x7D00: sk = x >= 0x8000; break; case 0x7600: sk = O == 0; mod = true; break; case 0x7700: sk = O != 0; mod = true; break; case 0x7E00: sk = E == 0; mod = true; break; case 0x7F00: sk = E != 0; mod = true; break; default: throw Bad(p, w); }
                    if ((w & 0x80) != 0) { if (!mod) throw Bad(p, w); int nv = (w & 0x40) != 0 ? 1 : 0; if ((w & 0x800) != 0) E = nv; else O = nv; }
                }
                if (sk) pc = tg; continue;
            }
            if ((w & 0xFF80) == 0xF080) { pc = Rd2(M[3]) + s & 0xFFFF; M[3]--; if (M[3] == r0) return; continue; }
            if ((w & 0xF700) == 0xF100) { int n = (w & 15) + 1; switch (w & 0xF7C0) { case 0xF100: x = (short)x >> Math.Min(n, 15) & 0xFFFF; break; case 0xF140: x >>= n; break; case 0xF180: x = x << n & 0xFFFF; break; default: x = (x >> n | x << 16 - n) & 0xFFFF; break; } M[rg] = (ushort)x; continue; }
            if ((w & 0xF7FF) == 0xF020) { M[rg] = (ushort)Add(~x & 0xFFFF, 1); continue; } if ((w & 0xF7FF) == 0xF060) { M[rg] = (ushort)~x; continue; }
            if (w == 0x7110 || w == 0x7118) continue; throw Bad(p, w);
        }
    }
    static Exception Bad(int p, int w) { return new Exception("illegal instruction " + w.ToString("X4") + " at " + p.ToString("X4")); }
    static void Wr2(int a, int v) { mem++; M[a] = (ushort)v; } static int Rd2(int a) { mem++; return M[a]; }
    static int seed = 1; static string state;         // -seed: Zufallsinhalt des Speichers vor dem Start, -state: Speicher vom vorigen Lauf uebernehmen und ablegen
    static int Main(string[] a) {
        int i = 0; string pf = null, of = null; for (; i < a.Length && a[i][0] == '-'; i++) { if (a[i] == "-root") root = Path.GetFullPath(a[++i]); else if (a[i] == "-cd") cwd = a[++i]; else if (a[i] == "-keys") keys = Encoding.ASCII.GetBytes(a[++i].Replace("\\n", "\n")); else if (a[i] == "-t") stat = true; else if (a[i] == "-limit") limit = long.Parse(a[++i]) * 1000000; else if (a[i] == "-prof") { pf = a[++i]; prof = new Dictionary<int, long>(); } else if (a[i] == "-o") of = a[++i]; else if (a[i] == "-seed") seed = int.Parse(a[++i]); else if (a[i] == "-state") state = a[++i]; else if (a[i] == "-busy") { for (int k = int.Parse(a[++i]); k > 0; k--) { fh[5 - k] = new F(); fh[5 - k].p = ""; } } else { Console.Error.WriteLine("sim [-root DIR] [-cd DIR] [-keys TEXT] [-t] [-limit MILLIONS] [-prof FILE] [-o FILE] [-busy HANDLES] [-seed N] [-state FILE] PROG args"); return 2; } }
        string prog = a[i]; line = string.Join(" ", a, i, a.Length - i); if (line.Length > 78) { Console.Error.WriteLine("sim: command line longer than 78 characters"); return 2; } lp = prog.Length; StringBuilder l = new StringBuilder(line); for (int k = lp; k < l.Length - 1; k++) if (l[k] == '/' && l[k-1] == ' ' && char.IsLetter(l[k+1]) && (k + 2 == l.Length || l[k+2] == ' ' || l[k+2] == '/')) { sw |= 1 << (char.ToUpper(l[k+1]) & 15); l[k] = l[k+1] = ' '; } line = l.ToString();
        string f = Map(prog.IndexOf('.') < 0 ? prog + ".PRG" : prog); if (!File.Exists(f)) f = Path.Combine(root, "BIN", prog + ".PRG"); if (!File.Exists(f)) { Console.Error.WriteLine("sim: " + prog + " not found"); return 2; }
        for (int n = -32; n < 128; n++) M[0x42 + n] = (ushort)n; for (int k = 0; k < 16; k++) M[0xC3 + k] = (ushort)(1 << k); int[] c = { 0xFF,0x1FF,0x3FF,0x7FF,0xFFF,0x1FFF,0x3FFF,0x7FFF,0xC000,0xE000,0xF000,0xF800,0xFC00,0xFE00,0xFF00,0xFF80,0xFFC0,0x2020 }; for (int k = 0; k < c.Length; k++) M[0xDB + k] = (ushort)c[k];
        Random rnd = new Random(seed); for (int k = 0x8000; k < 0xB800; k++) M[k] = (ushort)rnd.Next(65536); for (int k = 0; k < 0x4000; k++) { bank[0][k] = (ushort)rnd.Next(65536); bank[1][k] = (ushort)rnd.Next(65536); }
        if (state != null && File.Exists(state)) { byte[] z = File.ReadAllBytes(state); Buffer.BlockCopy(z, 0, bank[0], 0, 0x8000); Buffer.BlockCopy(z, 0x8000, bank[1], 0, 0x8000); Buffer.BlockCopy(z, 0x10000, M, 0x10000, 0x7000); }
        for (int k = 0; k < 64; k++) M[0xFE00 + k] = (ushort)(0xE000 + k); byte[] b = File.ReadAllBytes(f); if (b.Length > 0x6FC0 || b[0] != 0x36 || b[1] != 0x34 || b[2] != 0x44 || b[3] != 0x58) { Console.Error.WriteLine("sim: not a DOS/64 program"); return 2; }
        for (int k = 0; k < b.Length; k += 2) M[0x8008 + k / 2] = (ushort)(b[k] << 8 | (k + 1 < b.Length ? b[k+1] : 0)); if (M[0x800A] != 0x8010 || M[0x800D] > 0xB800) { Console.Error.WriteLine("sim: bad program header"); return 2; }
        if (of != null) redir = File.Create(of); int rc = 0; M[3] = 0xF800; M[0xF800] = 0xDFFF; M[0xFE47] = 0;
        try { Run(M[0x800B]); } catch (Exception x) { so.Flush(); Console.Error.WriteLine("\nsim: " + x.Message + "  P=" + LastP()); rc = 3; } for (int h = 0; h < 5; h++) Close(h); if (redir != null) redir.Close(); so.Flush();
        if (state != null) { byte[] z = new byte[0x17000]; Buffer.BlockCopy(bank[0], 0, z, 0, 0x8000); Buffer.BlockCopy(bank[1], 0, z, 0x8000, 0x8000); Buffer.BlockCopy(M, 0x10000, z, 0x10000, 0x7000); File.WriteAllBytes(state, z); }
        if (stat) Console.Error.WriteLine("[" + ins + " instructions, about " + (mem * 1.13e-6).ToString("F1", System.Globalization.CultureInfo.InvariantCulture) + " s CPU time on the HP 64100A]");
        if (pf != null) { List<KeyValuePair<int, long>> z = new List<KeyValuePair<int, long>>(prof); z.Sort(delegate(KeyValuePair<int, long> x, KeyValuePair<int, long> y) { return x.Key.CompareTo(y.Key); }); using (StreamWriter w = new StreamWriter(pf)) foreach (KeyValuePair<int, long> q in z) w.WriteLine(q.Key.ToString("X4") + " " + q.Value); } return rc;
    }
    static string LastP() { StringBuilder s = new StringBuilder(); for (int k = M[3]; k > 0xF800 && k > M[3] - 8; k--) s.Append(M[k].ToString("X4") + " "); return "stack " + s + " A=" + M[0].ToString("X4") + " B=" + M[1].ToString("X4"); }
}

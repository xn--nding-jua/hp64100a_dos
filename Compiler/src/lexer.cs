// Zeichenzerlegung und Praeprozessor
using System; using System.Collections.Generic; using System.IO; using System.Text;

class CErr : Exception { public CErr(string m) : base(m) {} }
enum TK { Id, Num, FNum, Str, P, Eof }
class Tok {
    public TK k; public string s; public long v; public string suf = ""; public double f; public byte[] b;
    public string file; public int line; public bool bol, sp; public HashSet<string> hide;
    public Tok Copy() { return (Tok)MemberwiseClone(); }
    public string Pos { get { return file + "(" + line + ")"; } }
    public bool Is(string x) { return (k == TK.P || k == TK.Id) && s == x; }
}
class Lexer {
    static readonly string[] P3 = { "<<=", ">>=", "..." }, P2 = { "->", "++", "--", "<<", ">>", "<=", ">=", "==", "!=", "&&", "||", "+=", "-=", "*=", "/=", "%=", "&=", "|=", "^=", "##" };
    public static void Err(string f, int l, string m) { throw new CErr(f + "(" + l + "): error: " + m); }
    static int Esc(string t, ref int i, string file, int line) {
        char c = t[i++];
        switch (c) {
            case 'n': return 10; case 'r': return 13; case 't': return 9; case 'b': return 8; case 'a': return 7; case 'f': return 12; case 'v': return 11; case 'e': return 27;
            case 'x': { int v = 0, n = 0; while (i < t.Length && Uri.IsHexDigit(t[i])) { v = v * 16 + Convert.ToInt32(t[i].ToString(), 16); i++; n++; } if (n == 0) Err(file, line, "bad \\x escape"); return v & 255; }
        }
        if (c >= '0' && c <= '7') { int v = c - '0'; for (int n = 0; n < 2 && i < t.Length && t[i] >= '0' && t[i] <= '7'; n++) v = v * 8 + t[i++] - '0'; return v & 255; }
        if ("\\'\"?".IndexOf(c) < 0) Err(file, line, "unknown escape \\" + c);
        return c;
    }
    public static List<Tok> Scan(string t, string file) {
        t = t.Replace("\r\n", "\n").Replace('\r', '\n'); if (t.Length > 0 && t[0] == '\uFEFF') t = t.Substring(1);
        List<Tok> r = new List<Tok>(); int i = 0, line = 1; bool bol = true, sp = false;
        while (i < t.Length) {
            char c = t[i];
            if (c == '\\' && i + 1 < t.Length && t[i+1] == '\n') { i += 2; line++; sp = true; continue; }
            if (c == '\n') { i++; line++; bol = true; sp = true; continue; }
            if (c <= ' ') { i++; sp = true; continue; }
            if (c == '/' && i + 1 < t.Length && t[i+1] == '/') { while (i < t.Length && t[i] != '\n') i++; continue; }
            if (c == '/' && i + 1 < t.Length && t[i+1] == '*') { int l0 = line; i += 2; while (i + 1 < t.Length && !(t[i] == '*' && t[i+1] == '/')) { if (t[i] == '\n') line++; i++; } if (i + 1 >= t.Length) Err(file, l0, "unterminated comment"); i += 2; sp = true; continue; }
            Tok k = new Tok(); k.file = file; k.line = line; k.bol = bol; k.sp = sp; bol = false; sp = false; int a = i;
            if (char.IsLetter(c) && c < 128 || c == '_') { while (i < t.Length && (t[i] < 128 && char.IsLetterOrDigit(t[i]) || t[i] == '_')) i++; k.k = TK.Id; k.s = t.Substring(a, i - a); }
            else if (c >= '0' && c <= '9' || c == '.' && i + 1 < t.Length && char.IsDigit(t[i+1])) Number(t, ref i, k);
            else if (c == '"' || c == '\'') {
                i++; List<byte> b = new List<byte>();
                while (true) {
                    if (i >= t.Length || t[i] == '\n') Err(file, line, "missing " + c);
                    char d = t[i++]; if (d == c) break;
                    if (d == '\\') { if (i < t.Length && t[i] == '\n') { i++; line++; continue; } b.Add((byte)Esc(t, ref i, file, line)); }
                    else { if (d > 126) Err(file, line, "character '" + d + "' is not ASCII, the HP 64100A cannot show it"); b.Add((byte)d); }
                }
                k.s = t.Substring(a, i - a); if (c == '"') { k.k = TK.Str; k.b = b.ToArray(); } else { if (b.Count == 0 || b.Count > 2) Err(file, line, "bad character constant"); k.k = TK.Num; k.v = b.Count == 1 ? b[0] : (short)(b[0] << 8 | b[1]); }
            } else {
                k.k = TK.P; string p = null;
                if (i + 3 <= t.Length && Array.IndexOf(P3, t.Substring(i, 3)) >= 0) p = t.Substring(i, 3); else if (i + 2 <= t.Length && Array.IndexOf(P2, t.Substring(i, 2)) >= 0) p = t.Substring(i, 2); else p = c.ToString();
                if (c > 126) Err(file, line, "unexpected character '" + c + "'"); k.s = p; i += p.Length;
            }
            r.Add(k);
        }
        return r;
    }
    static void Number(string t, ref int i, Tok k) {
        int a = i; bool fl = false, hex = t[i] == '0' && i + 1 < t.Length && (t[i+1] | 32) == 'x'; if (hex) i += 2;
        while (i < t.Length) { char c = t[i]; if (!hex && (c == '+' || c == '-') && (t[i-1] | 32) == 'e') { i++; continue; } if (c < 128 && char.IsLetterOrDigit(c) || c == '.') { if (c == '.' || !hex && (c | 32) == 'e') fl = true; i++; } else break; }
        string s = t.Substring(a, i - a); k.s = s; 
        if (fl) { string z = s.TrimEnd('f', 'F', 'l', 'L'); k.k = TK.FNum; if (!double.TryParse(z, System.Globalization.NumberStyles.Float, System.Globalization.CultureInfo.InvariantCulture, out k.f)) Err(k.file, k.line, "bad number " + s); return; }
        string n = s.TrimEnd('u', 'U', 'l', 'L'); k.suf = s.Substring(n.Length).ToLower(); k.k = TK.Num;
        try { k.v = hex ? Convert.ToInt64(n.Substring(2), 16) : n.Length > 1 && n[0] == '0' ? (n.Length > 2 && (n[1] | 32) == 'b' ? Convert.ToInt64(n.Substring(2), 2) : Convert.ToInt64(n, 8)) : long.Parse(n); } catch (Exception) { Err(k.file, k.line, "bad number " + s); }
        if (k.v > 0xFFFFFFFFL || k.v < 0) Err(k.file, k.line, "number too large"); if (hex || n[0] == '0' && n.Length > 1) k.suf += "x";
    }
}
class Macro { public string name; public List<string> pars; public bool va; public List<Tok> body; }
class Pre {
    public Dictionary<string, Macro> mac = new Dictionary<string, Macro>(); public List<string> dirs = new List<string>(); int depth; HashSet<string> once = new HashSet<string>();
    public void Define(string n, string v) { Macro m = new Macro(); m.name = n; m.body = Lexer.Scan(v, "<command>"); mac[n] = m; }
    static void Err(Tok t, string m) { throw new CErr(t.Pos + ": error: " + m); }
    public List<Tok> Run(string path) { List<Tok> o = new List<Tok>(); FileIn(path, Path.GetFileName(path), o); Tok e = new Tok(); e.k = TK.Eof; e.s = "end of file"; e.file = Path.GetFileName(path); e.line = o.Count > 0 ? o[o.Count-1].line : 1; o.Add(e); return o; }
    void FileIn(string path, string name, List<Tok> o) {
        if (++depth > 40) throw new CErr(name + ": error: #include nested too deep");
        List<Tok> t = Lexer.Scan(File.ReadAllText(path, Encoding.Default), name), run = new List<Tok>(); int i = 0;
        List<int> st = new List<int>();                    // je #if: 0 = noch kein Zweig wahr, 1 = aktiv, 2 = erledigt
        while (i < t.Count) {
            Tok h = t[i]; bool on = st.TrueForAll(delegate(int x) { return x == 1; });
            if (!(h.bol && h.k == TK.P && h.s == "#")) { if (on) run.Add(h); i++; continue; }
            int l = i + 1; List<Tok> d = new List<Tok>(); while (l < t.Count && !t[l].bol) d.Add(t[l++]); i = l;
            if (d.Count == 0) continue; string c = d[0].s; bool outer = st.Count == 0 || st.GetRange(0, st.Count - 1).TrueForAll(delegate(int x) { return x == 1; });
            if (c == "if" || c == "ifdef" || c == "ifndef") {
                bool v = false; if (on) { if (c == "if") v = Cond(d, h); else { if (d.Count < 2) Err(h, "name expected"); v = mac.ContainsKey(d[1].s) == (c == "ifdef"); } }
                st.Add(!on ? 2 : v ? 1 : 0); continue;
            }
            if (c == "elif" || c == "else" || c == "endif") {
                if (st.Count == 0) Err(h, "#" + c + " without #if"); int q = st.Count - 1;
                if (c == "endif") st.RemoveAt(q); else if (st[q] == 1) st[q] = 2; else if (st[q] == 0 && outer) { if (c == "else" || Cond(d, h)) st[q] = 1; } continue;
            }
            if (!on) continue; o.AddRange(Expand(run)); run.Clear();
            if (c == "define") {
                if (d.Count < 2 || d[1].k != TK.Id) Err(h, "name expected"); Macro m = new Macro(); m.name = d[1].s; int k = 2;
                if (k < d.Count && d[k].Is("(") && !d[k].sp) { k++; m.pars = new List<string>(); while (k < d.Count && !d[k].Is(")")) { if (d[k].Is("...")) { m.va = true; m.pars.Add("__VA_ARGS__"); } else if (!d[k].Is(",")) m.pars.Add(d[k].s); k++; } if (k >= d.Count) Err(h, "missing )"); k++; }
                m.body = d.GetRange(k, d.Count - k); mac[m.name] = m;
            } else if (c == "undef") { if (d.Count > 1) mac.Remove(d[1].s); }
            else if (c == "include") {
                if (d.Count < 2) Err(h, "file name expected"); List<Tok> e = d[1].k == TK.Str || d[1].Is("<") ? d.GetRange(1, d.Count - 1) : Expand(d.GetRange(1, d.Count - 1)); string f; string p = null;
                if (e[0].k == TK.Str) { f = Encoding.ASCII.GetString(e[0].b).Replace('/', '\\'); string q = Path.Combine(Path.GetDirectoryName(Path.GetFullPath(path)), f); if (File.Exists(q)) p = q; }
                else { f = ""; for (int k = 1; k < e.Count && !e[k].Is(">"); k++) f += e[k].s; }
                if (p == null) foreach (string x in dirs) if (File.Exists(Path.Combine(x, f))) { p = Path.Combine(x, f); break; }
                if (p == null) Err(h, "cannot find include file '" + f + "'"); if (!once.Contains(Path.GetFullPath(p))) FileIn(p, f, o);
            } else if (c == "error") { string m = ""; foreach (Tok x in d.GetRange(1, d.Count - 1)) m += " " + x.s; Err(h, "#error" + m); }
            else if (c == "pragma") { if (d.Count > 1 && d[1].s == "once") once.Add(Path.GetFullPath(path)); }
            else if (c != "line") Err(h, "unknown directive #" + c);
        }
        if (st.Count > 0) throw new CErr(name + ": error: missing #endif"); o.AddRange(Expand(run)); depth--;
    }
    bool Cond(List<Tok> d, Tok h) {
        List<Tok> e = new List<Tok>();
        for (int i = 1; i < d.Count; i++) {
            if (d[i].Is("defined")) { bool p = i + 1 < d.Count && d[i+1].Is("("); int q = i + (p ? 2 : 1); if (q >= d.Count) Err(h, "name expected"); Tok n = new Tok(); n.k = TK.Num; n.v = mac.ContainsKey(d[q].s) ? 1 : 0; n.s = ""; n.file = h.file; n.line = h.line; e.Add(n); i = p ? q + 1 : q; }
            else e.Add(d[i]);
        }
        cx = Expand(e); ci = 0; ch = h; long v = Tern(); if (ci < cx.Count) Err(h, "bad #if expression"); return v != 0;
    }
    List<Tok> cx; int ci; Tok ch;
    bool A(string s) { if (ci < cx.Count && cx[ci].k == TK.P && cx[ci].s == s) { ci++; return true; } return false; }
    long Tern() { long c = Bin(0); if (A("?")) { long a = Tern(); if (!A(":")) Err(ch, "bad #if expression"); long b = Tern(); return c != 0 ? a : b; } return c; }
    static readonly string[][] LV = { new[]{"||"}, new[]{"&&"}, new[]{"|"}, new[]{"^"}, new[]{"&"}, new[]{"==","!="}, new[]{"<",">","<=",">="}, new[]{"<<",">>"}, new[]{"+","-"}, new[]{"*","/","%"} };
    long Bin(int l) {
        if (l == LV.Length) { if (A("!")) return Bin(l) == 0 ? 1 : 0; if (A("-")) return -Bin(l); if (A("~")) return ~Bin(l); if (A("+")) return Bin(l); if (A("(")) { long v = Tern(); if (!A(")")) Err(ch, "bad #if expression"); return v; }
            if (ci >= cx.Count) Err(ch, "bad #if expression"); Tok t = cx[ci++]; if (t.k == TK.Num) return t.v; if (t.k == TK.Id) return 0; Err(ch, "bad #if expression"); }
        long a = Bin(l + 1);
        while (true) {
            string o = null; foreach (string s in LV[l]) if (A(s)) { o = s; break; } if (o == null) return a; long b = Bin(l + 1);
            switch (o) { case "||": a = a != 0 || b != 0 ? 1 : 0; break; case "&&": a = a != 0 && b != 0 ? 1 : 0; break; case "|": a |= b; break; case "^": a ^= b; break; case "&": a &= b; break; case "==": a = a == b ? 1 : 0; break; case "!=": a = a != b ? 1 : 0; break;
                case "<": a = a < b ? 1 : 0; break; case ">": a = a > b ? 1 : 0; break; case "<=": a = a <= b ? 1 : 0; break; case ">=": a = a >= b ? 1 : 0; break; case "<<": a <<= (int)b; break; case ">>": a >>= (int)b; break; case "+": a += b; break; case "-": a -= b; break; case "*": a *= b; break;
                default: if (b == 0) Err(ch, "division by zero in #if"); a = o == "/" ? a / b : a % b; break; }
        }
    }
    public List<Tok> Expand(List<Tok> l) {
        List<Tok> o = new List<Tok>(); Stack<Tok> q = new Stack<Tok>(); for (int i = l.Count - 1; i >= 0; i--) q.Push(l[i]);
        while (q.Count > 0) {
            Tok t = q.Pop(); Macro m;
            if (t.k == TK.Id && t.s == "__LINE__") { t = t.Copy(); t.k = TK.Num; t.v = t.line; o.Add(t); continue; }
            if (t.k == TK.Id && t.s == "__FILE__") { t = t.Copy(); t.k = TK.Str; t.b = Encoding.ASCII.GetBytes(t.file); o.Add(t); continue; }
            if (t.k != TK.Id || !mac.TryGetValue(t.s, out m) || t.hide != null && t.hide.Contains(t.s)) { o.Add(t); continue; }
            HashSet<string> hs = t.hide == null ? new HashSet<string>() : new HashSet<string>(t.hide); hs.Add(m.name); List<Tok> r;
            if (m.pars == null) r = Subst(m, null, t);
            else {
                if (q.Count == 0 || !q.Peek().Is("(")) { o.Add(t); continue; }
                q.Pop(); List<List<Tok>> a = new List<List<Tok>>(); a.Add(new List<Tok>()); int dp = 0;
                while (true) { if (q.Count == 0) Err(t, "unterminated call of macro " + m.name); Tok x = q.Pop(); if (x.Is("(")) dp++; if (x.Is(")") && dp-- == 0) break; if (x.Is(",") && dp == 0 && !(m.va && a.Count == m.pars.Count)) a.Add(new List<Tok>()); else a[a.Count-1].Add(x); }
                if (m.pars.Count == 0 && a.Count == 1 && a[0].Count == 0) a.Clear(); if (m.va && a.Count == m.pars.Count - 1) a.Add(new List<Tok>());
                if (a.Count != m.pars.Count) Err(t, "macro " + m.name + " needs " + m.pars.Count + " argument(s)"); r = Subst(m, a, t);
            }
            for (int i = r.Count - 1; i >= 0; i--) { Tok x = r[i].Copy(); if (x.hide == null) x.hide = hs; else { x.hide = new HashSet<string>(x.hide); x.hide.UnionWith(hs); } x.line = t.line; x.file = t.file; q.Push(x); }
        }
        return o;
    }
    List<Tok> Subst(Macro m, List<List<Tok>> a, Tok at) {
        List<Tok> r = new List<Tok>(); List<Tok> b = m.body;
        for (int i = 0; i < b.Count; i++) {
            int p = m.pars == null || b[i].k != TK.Id ? -1 : m.pars.IndexOf(b[i].s);
            if (b[i].Is("#") && m.pars != null && i + 1 < b.Count && m.pars.IndexOf(b[i+1].s) >= 0) {
                string s = ""; foreach (Tok x in a[m.pars.IndexOf(b[i+1].s)]) s += (s != "" && x.sp ? " " : "") + x.s; Tok n = at.Copy(); n.k = TK.Str; n.b = Encoding.ASCII.GetBytes(s); n.s = "\"" + s + "\""; r.Add(n); i++; continue; }
            if (b[i].Is("##") && r.Count > 0 && i + 1 < b.Count) {
                i++; p = m.pars == null ? -1 : m.pars.IndexOf(b[i].s); List<Tok> rs = p >= 0 ? new List<Tok>(a[p]) : new List<Tok>(new[] { b[i] }); if (rs.Count == 0) continue;
                Tok l = r[r.Count-1]; r.RemoveAt(r.Count - 1); List<Tok> j = Lexer.Scan(l.s + rs[0].s, at.file); if (j.Count != 1) Err(at, "## gives no valid token"); r.Add(j[0]); rs.RemoveAt(0); r.AddRange(rs); continue; }
            if (p >= 0) { if (i + 1 < b.Count && b[i+1].Is("##")) { if (a[p].Count == 0) { i++; if (i + 1 < b.Count) { int p2 = m.pars.IndexOf(b[i+1].s); i++; if (p2 >= 0) r.AddRange(a[p2]); else r.Add(b[i]); } } else r.AddRange(a[p]); } else r.AddRange(Expand(a[p])); }
            else r.Add(b[i]);
        }
        return r;
    }
}

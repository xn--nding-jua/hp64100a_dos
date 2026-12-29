// Typen, Baumknoten, Parser mit Typpruefung
using System; using System.Collections.Generic; using System.Text;

enum K { Void, Char, SChar, Int, UInt, Long, ULong, Float, Ptr, Arr, Struct, Func }
class Member { public string n; public CType t; public int off; }
class CType {
    public K k; public int size; public CType b; public int len; public List<Member> m; public string tag; public List<CType> pars; public bool va, old, done = true;
    CType(K k, int s) { this.k = k; size = s; }
    public static CType Void = new CType(K.Void, 1), Char = new CType(K.Char, 1), SChar = new CType(K.SChar, 1), Int = new CType(K.Int, 2), UInt = new CType(K.UInt, 2), Long = new CType(K.Long, 4), ULong = new CType(K.ULong, 4), Float = new CType(K.Float, 4);
    public static CType Ptr(CType b) { CType t = new CType(K.Ptr, 2); t.b = b; return t; }
    public static CType Arr(CType b, int n) { CType t = new CType(K.Arr, b.size * Math.Max(n, 0)); t.b = b; t.len = n; return t; }
    public static CType Struct(string tag) { CType t = new CType(K.Struct, 0); t.tag = tag; t.done = false; return t; }
    public static CType Func(CType r) { CType t = new CType(K.Func, 1); t.b = r; t.pars = new List<CType>(); return t; }
    public bool IsInt { get { return k >= K.Char && k <= K.ULong; } }
    public bool Arith { get { return k >= K.Char && k <= K.Float; } }
    public bool Wide { get { return k == K.Long || k == K.ULong || k == K.Float; } }
    public bool Byte { get { return k == K.Char || k == K.SChar; } }
    public bool Scalar { get { return Arith || k == K.Ptr; } }
    public bool Uns { get { return k == K.Char || k == K.UInt || k == K.ULong || k == K.Ptr; } }
    public bool Agg { get { return k == K.Arr || k == K.Struct; } }
    public override string ToString() { switch (k) { case K.UInt: return "unsigned int"; case K.ULong: return "unsigned long"; case K.SChar: return "signed char"; case K.Ptr: return b + " *"; case K.Arr: return b + " [" + len + "]"; case K.Struct: return "struct " + tag; case K.Func: return b + " ()"; } return k.ToString().ToLower(); }
    public static bool Same(CType a, CType b) {
        if (a == b) return true; if (a.k != b.k) return false; if (a.k == K.Ptr) return Same(a.b, b.b); if (a.k == K.Arr) return Same(a.b, b.b) && (a.len == b.len || a.len < 0 || b.len < 0); if (a.k == K.Struct) { if (a.tag != b.tag) return false; if (!a.done || !b.done) return true; if (a.size != b.size || a.m.Count != b.m.Count) return false; for (int i = 0; i < a.m.Count; i++) if (a.m[i].n != b.m[i].n || a.m[i].off != b.m[i].off) return false; return true; }   // gleiche Struktur aus zwei Quelldateien
       
        if (a.k == K.Func) { if (!Same(a.b, b.b)) return false; if (a.old || b.old) return true; if (a.pars.Count != b.pars.Count || a.va != b.va) return false; for (int i = 0; i < a.pars.Count; i++) if (!Same(a.pars[i], b.pars[i])) return false; }
        return true;
    }
}
enum SK { Var, Func, Typedef, Const }
class Init { public int off; public CType t; public Node e; }
class Sym {
    public string n; public SK sk; public CType t; public long v; public string pos;
    public bool user /* im Programm definiert */, local, isStatic, defined, taken, param, used, special;
    public List<Init> init;                                    // Daten globaler Variablen
    // Funktionen
    public List<Sym> pars = new List<Sym>(), locs = new List<Sym>(); public Node body; public Sym vaPtr;
    // Codeerzeugung
    public Sym func; public int slot = -1, home = -1; public bool stack, word;     // slot: Wort im Rahmen; stack: Byteabstand home vom Rahmenzeiger; word: char als ganzes Wort
    public int comp, aggN, stk, slots; public bool rec, fptr; public HashSet<Sym> calls; public int baseS, baseA;
    public Lab lab, stub; public bool fcall; public List<Sym> tmp = new List<Sym>();
}
class Node {
    public string op, o; public CType t; public Node a, b, c, d; public long v; public Sym s; public int off; public List<Node> l; public Tok p; public Lab lab;
    public Node(string op, CType t) { this.op = op; this.t = t; }
    public Node(string op, CType t, Node a, Node b) { this.op = op; this.t = t; this.a = a; this.b = b; }
}
class Parser {
    List<Tok> t; int p; public Dictionary<string, Sym> G; List<Dictionary<string, Sym>> sc; List<Dictionary<string, CType>> tags; public List<Sym> funcs, datas; Sym cur; public static List<string> warn = new List<string>(); bool lib;
    Dictionary<string, Lab> labs; List<KeyValuePair<Tok, string>> gotos;
    public Parser(List<Tok> t, Dictionary<string, Sym> g, List<Sym> funcs, List<Sym> datas, bool lib) { this.t = t; G = g; this.funcs = funcs; this.datas = datas; this.lib = lib; sc = new List<Dictionary<string, Sym>>(); tags = new List<Dictionary<string, CType>>(); Push(); }
    void Push() { sc.Add(new Dictionary<string, Sym>()); tags.Add(new Dictionary<string, CType>()); }
    void Pop() { sc.RemoveAt(sc.Count - 1); tags.RemoveAt(tags.Count - 1); }
    Exception E(string m) { return E(t[p], m); }
    static Exception E(Tok k, string m) { return new CErr(k.Pos + ": error: " + m); }
    void W(string m) { if (!lib) warn.Add(t[p].Pos + ": warning: " + m); }
    bool Is(string s) { return t[p].Is(s); }
    bool Acc(string s) { if (t[p].Is(s)) { p++; return true; } return false; }
    void Exp(string s) { if (!Acc(s)) throw E(p > 0 && t[p].bol ? t[p-1] : t[p], "'" + s + "' expected" + (t[p].k == TK.Eof ? "" : " before '" + t[p].s + "'")); }
    Sym Look(string n) { Sym s; for (int i = sc.Count - 1; i >= 0; i--) if (sc[i].TryGetValue(n, out s)) return s; return null; }
    static readonly HashSet<string> KW = new HashSet<string>("auto break case char const continue default do double else enum extern float for goto if inline int long register return short signed sizeof static struct switch typedef union unsigned void volatile while _Bool".Split(' '));
    string Ident() { if (t[p].k != TK.Id || KW.Contains(t[p].s)) throw E("name expected" + (t[p].k == TK.Eof ? "" : " before '" + t[p].s + "'")); return t[p++].s; }

    // ---- Deklarationen
    bool IsType() { return IsType(p); }
    bool IsType(int q) { if (t[q].k != TK.Id) return false; switch (t[q].s) { case "void": case "char": case "short": case "int": case "long": case "float": case "double": case "signed": case "unsigned": case "struct": case "union": case "enum": case "const": case "volatile": case "_Bool": return true; } Sym s = Look(t[q].s); return s != null && s.sk == SK.Typedef; }
    bool IsDecl() { return IsType() || Is("static") || Is("extern") || Is("typedef") || Is("register") || Is("auto") || Is("inline"); }
    CType Spec(out string sto) {
        sto = null; int lng = 0, sh = 0, sg = 0, un = 0; string bas = null; CType r = null; bool any = false;
        while (true) {
            Tok k = t[p]; if (k.k != TK.Id) break;
            if (k.s == "const" || k.s == "volatile" || k.s == "register" || k.s == "auto" || k.s == "inline") { p++; continue; }
            if (k.s == "static" || k.s == "extern" || k.s == "typedef") { if (sto != null) throw E("more than one storage class"); sto = k.s; p++; continue; }
            if (k.s == "long") { lng++; any = true; p++; continue; } if (k.s == "short") { sh++; any = true; p++; continue; } if (k.s == "signed") { sg++; any = true; p++; continue; } if (k.s == "unsigned") { un++; any = true; p++; continue; }
            if (k.s == "void" || k.s == "char" || k.s == "int" || k.s == "float" || k.s == "double" || k.s == "_Bool") { if (bas != null || r != null) throw E("two types in one declaration, missing ';'?"); bas = k.s; any = true; p++; continue; }
            if (k.s == "struct" || k.s == "union") { p++; r = StructSpec(k.s == "union"); any = true; continue; }
            if (k.s == "enum") { p++; EnumSpec(); r = CType.Int; any = true; continue; }
            if (!any) { Sym s = Look(k.s); if (s != null && s.sk == SK.Typedef) { r = s.t; any = true; p++; continue; } }
            break;
        }
        if (!any) throw E("type expected" + (t[p].k == TK.Eof ? "" : " before '" + t[p].s + "'"));
        if (lng > 1) throw E("long long is not supported, long has 32 bits"); if (r != null) return r;
        if (bas == "void") return CType.Void; if (bas == "float" || bas == "double") return CType.Float; if (bas == "char") return sg > 0 ? CType.SChar : CType.Char; if (bas == "_Bool") return CType.UInt;
        return lng > 0 ? (un > 0 ? CType.ULong : CType.Long) : un > 0 ? CType.UInt : CType.Int;
    }
    CType StructSpec(bool uni) {
        string tag = null; if (t[p].k == TK.Id) tag = Ident(); CType s = null;
        if (tag != null) { if (Is("{") || Is(";")) tags[tags.Count-1].TryGetValue(tag, out s); else for (int i = tags.Count - 1; i >= 0 && s == null; i--) tags[i].TryGetValue(tag, out s); }
        if (s == null) { s = CType.Struct(tag ?? "<unnamed>"); if (tag != null) tags[tags.Count-1][tag] = s; }
        if (!Acc("{")) return s; if (s.done) throw E("struct " + tag + " defined twice"); s.m = new List<Member>(); int off = 0, max = 0;
        while (!Acc("}")) {
            string sto; CType b = Spec(out sto); if (sto != null) throw E("storage class not allowed here");
            if (Is(";") && b.k == K.Struct) { if (!uni && (off & 1) != 0) off++; foreach (Member x in b.m) { Member y = new Member(); y.n = x.n; y.t = x.t; y.off = x.off + (uni ? 0 : off); s.m.Add(y); } if (uni) max = Math.Max(max, b.size); else off += b.size; p++; continue; }
            do {
                string n; CType u = Declr(b, out n); if (Is(":")) throw E("bit fields are not supported"); if (n == null) throw E("member name expected"); Complete(u);
                foreach (Member x in s.m) if (x.n == n) throw E("member " + n + " defined twice");
                Member m = new Member(); m.n = n; m.t = u; if (!uni) { if (Align(u) && (off & 1) != 0) off++; m.off = off; off += u.size; } else max = Math.Max(max, u.size); s.m.Add(m);
            } while (Acc(",")); Exp(";");
        }
        s.size = uni ? max : off; if ((s.size & 1) != 0) s.size++; if (s.size == 0) throw E("empty struct"); s.done = true; return s;
    }
    static bool Align(CType u) { while (u.k == K.Arr) u = u.b; return !u.Byte; }
    void Complete(CType u) { CType x = u; while (x.k == K.Arr) { if (x.len < 0) throw E("array size missing"); x = x.b; } if (x.k == K.Void) throw E("variable of type void"); if (!x.done) throw E("struct " + x.tag + " is not defined"); if (x.k == K.Func) throw E("function not allowed here"); }
    void EnumSpec() {
        if (t[p].k == TK.Id) Ident(); if (!Acc("{")) return; long v = 0;
        while (!Acc("}")) { Tok k = t[p]; string n = Ident(); if (Acc("=")) v = ConstE(); Sym s = new Sym(); s.n = n; s.sk = SK.Const; s.t = CType.Int; s.v = v++; if (sc[sc.Count-1].ContainsKey(n)) throw E(k, n + " defined twice"); sc[sc.Count-1][n] = s; if (!Acc(",") && !Is("}")) Exp("}"); }
    }
    List<Sym> lastPars;
    CType Declr(CType b, out string n) {
        while (Acc("*")) { b = CType.Ptr(b); while (Acc("const") || Acc("volatile")) ; } n = null;
        if (Is("(") && !(IsType(p + 1) || t[p+1].Is(")"))) {       // geklammerter Deklarator: erst den Rest dahinter lesen
            int q = ++p, d = 1; while (d > 0) { if (Is("(")) d++; if (Is(")")) d--; if (t[p].k == TK.Eof) throw E("missing )"); p++; }
            CType o = Suffix(b); int e = p; p = q; CType r = Declr(o, out n); Exp(")"); p = e; return r;
        }
        if (t[p].k == TK.Id && !KW.Contains(t[p].s)) n = t[p++].s; return Suffix(b);
    }
    CType Suffix(CType b) {
        if (Acc("[")) { int n = -1; if (!Is("]")) { n = (int)ConstE(); if (n <= 0) throw E("bad array size"); } Exp("]"); CType u = Suffix(b); if (u.k == K.Arr && u.len < 0) throw E("array size missing"); if (u.k != K.Func) Complete(u); if ((long)u.size * n > 60000) throw E("array too large"); return CType.Arr(u, n); }
        if (Acc("(")) {
            CType f = CType.Func(null); List<Sym> ps = new List<Sym>();
            if (Acc(")")) f.old = true;
            else if (Is("void") && t[p+1].Is(")")) p += 2;
            else { while (true) { if (Acc("...")) { f.va = true; break; } string sto, n; CType u = Declr(Spec(out sto), out n); if (u.k == K.Arr) u = CType.Ptr(u.b); if (u.k == K.Func) u = CType.Ptr(u); if (u.k == K.Struct) throw E("struct parameters are not supported, pass a pointer"); if (u.k == K.Void) throw E("parameter of type void"); f.pars.Add(u); Sym s = new Sym(); s.n = n; s.sk = SK.Var; s.t = u; s.local = s.param = true; s.pos = t[p].Pos; ps.Add(s); if (!Acc(",")) break; } Exp(")"); }
            f.b = Suffix(b); if (f.b.k == K.Arr || f.b.k == K.Func) throw E("function cannot return this type"); if (f.b.k == K.Struct) throw E("functions cannot return a struct, return a pointer"); lastPars = ps; return f;
        }
        return b;
    }
    CType TypeName() { string s, n; CType u = Declr(Spec(out s), out n); if (n != null || s != null) throw E("type name expected"); return u; }
    long ConstE() { Node e = Cond(); if (e.op != "num" || !e.t.IsInt) throw E("constant expression expected"); return e.v; }

    public void Unit() { while (t[p].k != TK.Eof) { if (Acc(";")) continue; Declaration(true, null); } }
    void Declaration(bool top, List<Node> code) {
        string sto; CType b = Spec(out sto); if (Acc(";")) return; bool first = true;
        do {
            string n; lastPars = null; Tok at = t[p]; CType u = Declr(b, out n); if (n == null) throw E("name expected"); List<Sym> ps = lastPars; at = t[p-1];
            Dictionary<string, Sym> s0 = sc[sc.Count-1]; Sym old; s0.TryGetValue(n, out old);
            if (sto == "typedef") { if (old != null && !CType.Same(old.t, u)) throw E(n + " defined twice"); Sym y = new Sym(); y.n = n; y.sk = SK.Typedef; y.t = u; s0[n] = y; continue; }
            if (u.k == K.Func) {
                Sym f = Extern(n, u, SK.Func, sto == "static"); s0[n] = f; f.t = f.defined || u.old && !f.t.old ? f.t : u;
                if (Is("{") && first && top) { if (f.defined) throw E("function " + n + " defined twice"); Body(f, u, ps); return; } continue;
            }
            if (sto == "extern" && !Is("=")) { Sym x = Extern(n, u, SK.Var, false); if (x.t.k == K.Arr && x.t.len < 0) x.t = u; s0[n] = x; continue; }
            if (top) {
                Sym g = Extern(n, u, SK.Var, sto == "static"); s0[n] = g; if (g.t.k == K.Arr && g.t.len < 0) g.t = u;
                if (Acc("=")) { if (g.init != null) throw E(n + " defined twice"); g.t = u; g.init = Inits(ref g.t, true); }
                if (!g.defined) { g.defined = true; g.user = !lib; datas.Add(g); } g.pos = t[p].Pos; Complete(g.t);
            } else {
                if (old != null) throw E(n + " defined twice"); Sym v = new Sym(); v.n = n; v.sk = SK.Var; v.t = u; v.pos = t[p].Pos; v.func = cur;
                if (sto == "static") { s0[n] = v; v.defined = v.isStatic = true; if (Acc("=")) v.init = Inits(ref v.t, true); Complete(v.t); datas.Add(v); continue; }
                v.local = true; s0[n] = v; cur.locs.Add(v);
                if (Acc("=")) {
                    if (!u.Agg) code.Add(Stm(Assign(VarN(v), AssignE(), true)));
                    else if (u.k == K.Struct && !Is("{")) code.Add(Stm(Assign(VarN(v), AssignE(), true)));
                    else { List<Init> l = Inits(ref v.t, false); Complete(v.t); LocalInit(v, l, code); }
                }
                Complete(v.t);
            }
            first = false;
        } while (Acc(",")); Exp(";");
    }
    Sym Extern(string n, CType u, SK k, bool st) {
        Sym s; if (st || sc[0].TryGetValue(n, out s) && s.isStatic) { if (sc[0].TryGetValue(n, out s) && s.isStatic) { if (!CType.Same(s.t, u)) throw E("conflicting types for " + n); return s; } s = new Sym(); s.n = n; s.sk = k; s.t = u; s.isStatic = true; s.pos = t[p].Pos; return s; }
        string key = n; if (lib && G.TryGetValue(n, out s) && s.user) key = n + "$lib";      // eigener Name des Programms verdeckt den der Bibliothek
        if (G.TryGetValue(key, out s)) { if (s.sk != k || !CType.Same(s.t, u) && !(u.k == K.Func && u.old)) throw E("conflicting types for " + n + (s.pos != null ? ", see " + s.pos : "")); return s; }
        s = new Sym(); s.n = n; s.sk = k; s.t = u; s.pos = t[p].Pos; G[key] = s; return s;
    }
    void LocalInit(Sym v, List<Init> l, List<Node> code) {
        Sym im = new Sym(); im.n = v.n + "$init"; im.sk = SK.Var; im.t = v.t; im.defined = true; im.init = new List<Init>(); im.isStatic = true; List<Init> dyn = new List<Init>();
        foreach (Init i in l) if (IsConst(i.e)) im.init.Add(i); else dyn.Add(i); datas.Add(im);
        Node s = new Node("scopy", CType.Void, VarN(v), VarN(im)); s.v = (v.t.size + 1) / 2; s.p = t[p]; code.Add(Stm(s));
        foreach (Init i in dyn) { Node x = VarN(v); x.off = i.off; x.t = i.t; Node a = new Node("assign", i.t, x, i.e); a.p = t[p]; code.Add(Stm(a)); }
    }
    static bool IsConst(Node e) { return e.op == "num" || e.op == "fa" || e.op == "sa" && !e.s.local; }
    List<Init> Inits(ref CType u, bool need) { List<Init> l = new List<Init>(); u = InitT(u, 0, l, true); if (need) foreach (Init i in l) if (!IsConst(i.e)) throw E("initializer is not constant"); return l; }
    CType InitT(CType u, int off, List<Init> l, bool top) {
        if (u.k == K.Arr) {
            bool br = false; if (u.b.Byte && (t[p].k == TK.Str || Is("{") && t[p+1].k == TK.Str)) {
                br = Acc("{"); byte[] s = StrTok(); if (br) { Acc(","); Exp("}"); } int n = u.len < 0 ? s.Length + 1 : u.len; if (s.Length > n) throw E("string too long for the array");
                for (int i = 0; i < s.Length; i++) { Init x = new Init(); x.off = off + i; x.t = u.b; x.e = Num(s[i], u.b); l.Add(x); } return CType.Arr(u.b, n); }
            br = Acc("{"); if (!br && top) throw E("'{' expected"); int k = 0, mx = 0;
            while (!Is("}")) { if (br && Acc("[")) { k = (int)ConstE(); Exp("]"); Exp("="); } if (u.len >= 0 && k >= u.len) { if (br) throw E("too many initializers"); break; } InitT(u.b, off + k * u.b.size, l, false); k++; mx = Math.Max(mx, k); if (!br && k >= u.len) break; if (!Acc(",")) break; }
            if (br) Exp("}"); return u.len < 0 ? CType.Arr(u.b, mx) : u;
        }
        if (u.k == K.Struct) {
            if (!u.done) Complete(u); bool br = Acc("{"); if (!br && top) throw E("'{' expected"); int k = 0;
            while (!Is("}")) { if (br && Acc(".")) { string n = Ident(); k = u.m.FindIndex(delegate(Member m) { return m.n == n; }); if (k < 0) throw E("no member " + n); Exp("="); } if (k >= u.m.Count) { if (br) throw E("too many initializers"); break; } InitT(u.m[k].t, off + u.m[k].off, l, false); k++; if (!br && k >= u.m.Count) break; if (!Acc(",")) break; }
            if (br) Exp("}"); return u;
        }
        bool b2 = Acc("{"); Init v = new Init(); v.off = off; v.t = u; v.e = Conv(AssignE(), u, "initializer"); l.Add(v); if (b2) { Acc(","); Exp("}"); } return u;
    }
    byte[] StrTok() { List<byte> b = new List<byte>(); while (t[p].k == TK.Str) b.AddRange(t[p++].b); return b.ToArray(); }

    // ---- Funktionen und Anweisungen
    void Body(Sym f, CType u, List<Sym> ps) {
        f.t = u; u.old = false; f.defined = true; f.user = !lib; f.pos = t[p].Pos; cur = f; f.pars = ps ?? new List<Sym>(); labs = new Dictionary<string, Lab>(); gotos = new List<KeyValuePair<Tok, string>>(); Push();
        foreach (Sym s in f.pars) { if (s.n == null) throw E("parameter name missing"); if (sc[sc.Count-1].ContainsKey(s.n)) throw E("parameter " + s.n + " twice"); s.func = f; sc[sc.Count-1][s.n] = s; }
        if (u.va) { Sym v = new Sym(); v.n = "__va"; v.sk = SK.Var; v.t = CType.Ptr(CType.Char); v.local = v.param = true; v.func = f; f.vaPtr = v; sc[sc.Count-1]["__va"] = v; }
        f.body = Block(false); foreach (KeyValuePair<Tok, string> g in gotos) if (!marked.Contains(labs[g.Value])) throw E(g.Key, "label " + g.Value + " not defined"); Pop(); cur = null; funcs.Add(f);
    }
    HashSet<Lab> marked = new HashSet<Lab>(); int loops, switches; Node sw;
    Node Block(bool scope) { Exp("{"); if (scope) Push(); Node n = new Node("block", null); n.l = new List<Node>(); while (!Acc("}")) { if (t[p].k == TK.Eof) throw E("missing } at end of file"); if (IsDecl() && !(t[p+1].Is(":"))) Declaration(false, n.l); else n.l.Add(Stmt()); } if (scope) Pop(); return n; }
    Node Stm(Node e) { Node n = new Node("expr", null, e, null); n.p = t[Math.Max(p - 1, 0)]; return n; }
    Node Test() { Exp("("); Node e = Expr(); Exp(")"); return Bool(e); }
    Node Bool(Node e) { e = R(e); if (!e.t.Scalar) throw E("value expected as condition"); return e; }
    Node Stmt() {
        Tok at = t[p]; Node n;
        if (Is("{")) return Block(true); if (Acc(";")) { n = new Node("block", null); n.l = new List<Node>(); return n; }
        if (t[p].k == TK.Id && t[p+1].Is(":") && !KW.Contains(t[p].s)) { Lab x = GetLab(Ident()); p++; if (!marked.Add(x)) throw E(at, "label defined twice"); n = new Node("label", null); n.lab = x; n.a = Is("}") ? null : Stmt(); return n; }
        if (Acc("if")) { n = new Node("if", null); n.a = Test(); if (Is(";")) W("empty statement after if"); n.b = Stmt(); if (Acc("else")) n.c = Stmt(); return n; }
        if (Acc("while")) { n = new Node("for", null); n.b = Test(); loops++; n.d = Stmt(); loops--; return n; }
        if (Acc("do")) { n = new Node("do", null); loops++; n.a = Stmt(); loops--; Exp("while"); n.b = Test(); Exp(";"); return n; }
        if (Acc("for")) {
            Exp("("); Push(); Node bl = new Node("block", null); bl.l = new List<Node>(); n = new Node("for", null);
            if (IsDecl()) Declaration(false, bl.l); else if (!Acc(";")) { bl.l.Add(Stm(Expr())); Exp(";"); }
            if (!Is(";")) n.b = Bool(Expr()); Exp(";"); if (!Is(")")) n.c = Expr(); Exp(")"); loops++; n.d = Stmt(); loops--; Pop(); bl.l.Add(n); return bl;
        }
        if (Acc("switch")) { n = new Node("switch", null); Exp("("); n.a = R(Expr()); Exp(")"); if (!n.a.t.IsInt) throw E(at, "switch needs an integer"); if (!n.a.t.Wide) n.a = Cast(n.a, n.a.t.Byte ? CType.Int : n.a.t); n.l = new List<Node>(); Node os = sw; sw = n; switches++; n.b = Stmt(); switches--; sw = os; return n; }
        if (Is("case") || Is("default")) {
            if (sw == null) throw E("case outside of switch"); n = new Node("label", null); n.lab = new Lab(); Node c = new Node("case", null); c.lab = n.lab;
            if (Acc("case")) { c.v = Wrap(ConstE(), sw.a.t); foreach (Node x in sw.l) if (x.o == null && x.v == c.v) throw E("case value twice"); } else { p++; c.o = "default"; foreach (Node x in sw.l) if (x.o != null) throw E("default twice"); }
            sw.l.Add(c); Exp(":"); n.a = Is("}") ? null : Stmt(); return n;
        }
        if (Acc("break")) { if (loops + switches == 0) throw E(at, "break outside of a loop"); Exp(";"); return new Node("break", null); }
        if (Acc("continue")) { if (loops == 0) throw E(at, "continue outside of a loop"); Exp(";"); return new Node("continue", null); }
        if (Acc("goto")) { string l = Ident(); n = new Node("goto", null); n.lab = GetLab(l); gotos.Add(new KeyValuePair<Tok, string>(at, l)); Exp(";"); return n; }
        if (Acc("return")) { n = new Node("return", null); if (!Is(";")) { Node e = R(Expr()); if (cur.t.b.k == K.Void) { if (e.t.k != K.Void) throw E(at, "void function returns a value"); n = Stm(e); Node bl = new Node("block", null); bl.l = new List<Node>(new[] { n, new Node("return", null) }); Exp(";"); return bl; } n.a = Conv(e, cur.t.b, "return value"); } else if (cur.t.b.k != K.Void && !lib) W("return without a value"); Exp(";"); return n; }
        Node q = Expr(); if (q.op == "cmp" && q.o == "==") W("result of '==' is not used, did you mean '='?"); Exp(";"); return Stm(q);
    }
    Lab GetLab(string n) { Lab x; if (!labs.TryGetValue(n, out x)) labs[n] = x = new Lab(); return x; }

    // ---- Ausdruecke
    public static long Wrap(long v, CType t) { switch (t.k) { case K.Char: return v & 255; case K.SChar: return (sbyte)v; case K.Int: return (short)v; case K.UInt: case K.Ptr: return v & 0xFFFF; case K.Long: return (int)v; case K.ULong: return v & 0xFFFFFFFFL; } return v; }
    public static long FBits(double d) { float f = (float)d; if (Math.Abs(f) < 1.17549435e-38f) f = 0; return BitConverter.ToUInt32(BitConverter.GetBytes(f), 0); }
    static double BitsF(long v) { return BitConverter.ToSingle(BitConverter.GetBytes((uint)v), 0); }
    static Node Num(long v, CType t) { Node n = new Node("num", t); n.v = Wrap(v, t); return n; }
    Node At(Node n) { n.p = t[Math.Max(p - 1, 0)]; return n; }
    static Node VarN(Sym s) { Node n = new Node("var", s.t); n.s = s; s.used = true; return n; }
    static bool LV(Node e) { return e.op == "var" || e.op == "deref"; }
    static Node AddrOf(Node e, CType pt) {
        if (e.op == "var") { Node n = new Node("sa", pt); n.s = e.s; n.off = e.off; if (!e.s.t.Agg) e.s.taken = true; return n; }
        if (e.a.t.k == K.Ptr && CType.Same(e.a.t, pt)) return e.a; return Retype(e.a, pt);
    }
    static Node Retype(Node e, CType t) { if (e.op == "num" || e.op == "sa" || e.op == "fa") { Node n = new Node(e.op, t); n.v = e.op == "num" ? Wrap(e.v, t) : 0; n.s = e.s; n.off = e.off; return n; } return new Node("cast", t, e, null); }
    Node Deref(Node e, CType t) { if (e.op == "sa") { Node n = new Node("var", t); n.s = e.s; n.off = e.off; return n; } return At(new Node("deref", t, e, null)); }
    Node R(Node e) { if (e.t.k == K.Arr) return AddrOf(e, CType.Ptr(e.t.b)); return e; }                                  // Feld -> Zeiger
    Node Call(string f, CType rt, params Node[] a) { Sym s; if (!G.TryGetValue(f, out s)) { s = new Sym(); s.n = f; s.sk = SK.Func; s.t = CType.Func(rt); foreach (Node x in a) s.t.pars.Add(x.t); G[f] = s; } Node n = At(new Node("call", rt)); n.s = s; n.l = new List<Node>(a); return n; }
    Node Cast(Node e, CType u) {
        if (e.t == u) return e; if (u.k == K.Void) return new Node("cast", u, e, null);
        if (e.op == "num") {
            if (e.t.k == K.Float) { if (u.k == K.Float) return e; double d = Math.Truncate(BitsF(e.v)); return Num(d > 4294967295.0 || d < -2147483648.0 ? 0 : (long)d, u); }
            if (u.k == K.Float) { Node n = new Node("num", u); n.v = FBits(e.v); return n; } return Num(e.v, u);
        }
        if (u.k == K.Float) return Call(e.t.k == K.ULong || e.t.k == K.UInt || e.t.k == K.Char ? "__uitof" : "__itof", u, Cast(e, e.t.Uns ? CType.ULong : CType.Long));
        if (e.t.k == K.Float) return u == CType.ULong ? Call("__ftoui", u, e) : Cast(Call("__ftoi", CType.Long, e), u);
        if (!e.t.Wide && !u.Wide && !u.Byte && !e.t.Byte) return Retype(e, u);
        return new Node("cast", u, e, null);
    }
    Node Conv(Node e, CType u, string what) {
        e = R(e); if (e.t.k == K.Func) e = FA(e); if (e.t.k == K.Void) throw E("void value used in " + what);
        if (u.k == K.Struct || e.t.k == K.Struct) { if (!CType.Same(u, e.t)) throw E("incompatible types in " + what + ": " + e.t + " -> " + u); return e; }
        if (u.k == K.Ptr) {
            if (e.t.k == K.Ptr) { if (!CType.Same(u.b, e.t.b) && u.b.k != K.Void && e.t.b.k != K.Void && !(u.b.Byte && e.t.b.Byte)) W("different pointer types in " + what + ": " + e.t + " -> " + u); return Retype(e, u); }
            if (e.op == "num" && e.t.IsInt && e.v == 0) return Num(0, u); if (e.t.k == K.Float) throw E("incompatible types in " + what); W("integer converted to pointer in " + what); return Cast(e, u);
        }
        if (e.t.k == K.Ptr) { if (u.k == K.Float) throw E("incompatible types in " + what); W("pointer converted to integer in " + what); } return Cast(e, u);
    }
    Node Prom(Node e) { e = R(e); if (e.t.k == K.Func) e = FA(e); if (e.t.Byte) return Cast(e, CType.Int); return e; }
    static CType Common(CType a, CType b) { if (a.k == K.Float || b.k == K.Float) return CType.Float; if (a.k == K.ULong || b.k == K.ULong) return CType.ULong; if (a.k == K.Long || b.k == K.Long) return CType.Long; if (a.k == K.UInt || b.k == K.UInt) return CType.UInt; return CType.Int; }
    Node Scale(Node i, int size) { i = Cast(i, i.t.Uns ? CType.UInt : CType.Int); return size == 1 ? i : Bin("*", i, Num(size, CType.UInt)); }
    Node PAdd(Node q, Node i, bool sub) {
        if (!q.t.b.done || q.t.b.k == K.Func) throw E("arithmetic on a pointer to an incomplete type"); if (!i.t.IsInt) throw E("integer expected"); Node o = Scale(i, q.t.b.size); if (sub) o = o.op == "num" ? Num(-o.v, CType.UInt) : o;
        if (o.op == "num") { if (o.v == 0) return q; if (q.op == "sa") { Node n = Retype(q, q.t); n.off += (short)o.v; return n; } if (q.op == "num") return Num(q.v + o.v, q.t); if (q.op == "bin" && q.o == "+" && q.b.op == "num") { Node n = new Node("bin", q.t, q.a, Num(q.b.v + o.v, CType.UInt)); n.o = "+"; return At(n); } sub = false; }
        Node r = At(new Node("bin", q.t, q, o)); r.o = sub ? "-" : "+"; return r;
    }
    Node Bin(string o, Node l, Node r) {
        l = Prom(l); r = Prom(r); if (!l.t.Scalar || !r.t.Scalar) throw E("invalid operands of '" + o + "': " + l.t + " and " + r.t);
        bool cmp = o == "==" || o == "!=" || o == "<" || o == ">" || o == "<=" || o == ">=";
        if (l.t.k == K.Ptr || r.t.k == K.Ptr) {
            if (o == "+") return l.t.k == K.Ptr ? PAdd(l, r, false) : PAdd(r, l, false); if (o == "-" && r.t.k != K.Ptr) return PAdd(l, r, true);
            if (o == "-" && l.t.k == K.Ptr) { if (!CType.Same(l.t.b, r.t.b)) throw E("subtraction of different pointer types"); int z = l.t.b.size; Node d = At(new Node("bin", CType.Int, l, r)); d.o = "-"; if (l.op == "sa" && r.op == "sa" && l.s == r.s) d = Num(l.off - r.off, CType.Int); if (z == 1) return d; if (z == 2 && d.op != "num") { Node q = At(new Node("bin", CType.Int, d, Num(1, CType.Int))); q.o = ">>"; return q; } return Bin("/", d, Num(z, CType.Int)); }
            if (!cmp) throw E("invalid operands of '" + o + "'"); if (l.t.k != K.Ptr && l.op != "num" || r.t.k != K.Ptr && r.op != "num") W("comparison of pointer and integer"); l = Retype16(l); r = Retype16(r);
            Node c = At(new Node("cmp", CType.Int, l, r)); c.o = o; return c;
        }
        CType u = o == "<<" || o == ">>" ? l.t : Common(l.t, r.t); if (u.k == K.Float && "%&|^<<>>".Contains(o) && !cmp) throw E("operator '" + o + "' needs integers");
        l = Cast(l, u); r = Cast(r, o == "<<" || o == ">>" ? CType.Int : u);
        if (l.op == "num" && r.op == "num") { Node k = Fold(o, l, r, u, cmp); if (k != null) return k; }
        if (u.k == K.Float) { if (cmp && o[0] == '>') { Node x = l; l = r; r = x; o = o == ">" ? "<" : "<="; } if (cmp) return Bin(o, Call("__fcmp", CType.Int, l, r), Num(0, CType.Int)); return Call(o == "+" ? "__fadd" : o == "-" ? "__fsub" : o == "*" ? "__fmul" : "__fdiv", u, l, r); }
        if (u.Wide && (o == "*" || o == "/" || o == "%")) return Call(o == "*" ? "__lmul" : (u.k == K.ULong ? "__lu" : "__ls") + (o == "/" ? "div" : "mod"), u, l, r);
        if (u.Wide && (o == "<<" || o == ">>")) return Call(o == "<<" ? "__lshl" : u.k == K.ULong ? "__lshr" : "__lsar", u, l, r);
        if (r.op == "num") { if (r.v == 0 && (o == "+" || o == "-" || o == "|" || o == "^" || o == "<<" || o == ">>")) return l; if (r.v == 1 && (o == "*" || o == "/")) return l; }
        if (l.op == "num" && (o == "+" || o == "*" || o == "&" || o == "|" || o == "^")) { Node x = l; l = r; r = x; if (r.v == 0 && (o == "+" || o == "|" || o == "^") || r.v == 1 && o == "*") return l; }
        if (o == "+" && r.op == "num" && l.op == "bin" && l.o == "+" && l.b.op == "num" && !u.Wide) { r = Num(r.v + l.b.v, u); l = l.a; }
        Node n = At(new Node(cmp ? "cmp" : "bin", cmp ? CType.Int : u, l, r)); n.o = o; return n;
    }
    Node Retype16(Node e) { return Cast(e, CType.UInt); }
    Node Fold(string o, Node l, Node r, CType u, bool cmp) {
        if (u.k == K.Float) {
            double x = BitsF(l.v), y = BitsF(r.v); if (cmp) return Num((o == "==" ? x == y : o == "!=" ? x != y : o == "<" ? x < y : o == ">" ? x > y : o == "<=" ? x <= y : x >= y) ? 1 : 0, CType.Int);
            Node n = new Node("num", u); n.v = FBits(o == "+" ? x + y : o == "-" ? x - y : o == "*" ? x * y : x / y); return n; }
        long a = l.v, b = r.v;
        switch (o) {
            case "+": return Num(a + b, u); case "-": return Num(a - b, u); case "*": return Num(unchecked(a * b), u); case "&": return Num(a & b, u); case "|": return Num(a | b, u); case "^": return Num(a ^ b, u);
            case "/": case "%": if (b == 0) throw E("division by zero"); return Num(o == "/" ? a / b : a % b, u); case "<<": return Num(b > 31 || b < 0 ? 0 : a << (int)b, u); case ">>": return Num(a >> (int)Math.Min(b & 255, 40), u);
        }
        return Num((o == "==" ? a == b : o == "!=" ? a != b : o == "<" ? a < b : o == ">" ? a > b : o == "<=" ? a <= b : a >= b) ? 1 : 0, CType.Int);
    }
    Node Expr() { Node e = AssignE(); while (Acc(",")) { Node b = R(AssignE()); e = At(new Node("comma", b.t, e, b)); } return e; }
    Node Assign(Node l, Node r, bool init) {
        if (!LV(l) || l.t.k == K.Arr) throw E("left side of '=' cannot be assigned"); r = Conv(r, l.t, init ? "initializer" : "assignment");
        if (l.t.k == K.Struct) { Node s = At(new Node("scopy", l.t, l, r)); if (!LV(r)) throw E("struct value expected"); s.v = l.t.size / 2; return s; } return At(new Node("assign", l.t, l, r));
    }
    Node AssignE() {
        Node l = Cond(); Tok k = t[p]; if (k.k != TK.P || !k.s.EndsWith("=") || k.s == "==" || k.s == "!=" || k.s == "<=" || k.s == ">=") return l;
        p++; Node r = AssignE(); if (k.s == "=") return Assign(l, r, false);
        return AssignOp(k.s.Substring(0, k.s.Length - 1), l, r, false);
    }
    Node AssignOp(string o, Node l, Node r, bool post) {             // hold: Platzhalter fuer das einmal ausgewertete Ziel
        if (!LV(l) || !l.t.Scalar) throw E("operand cannot be changed"); Node h = new Node("hold", l.t); Node v = Bin(o, h, r); Node n = At(new Node(post ? "postop" : "assignop", l.t, l, Cast(v, l.t))); n.c = h; n.o = o; if (v.op == "bin") n.d = v.b; return n;
    }
    Node Cond() {
        Node c = BinE(0); if (!Acc("?")) return c; c = Bool(c); Node a = Expr(); Exp(":"); Node b = Cond(); a = R(a); b = R(b); if (a.t.k == K.Func) a = FA(a); if (b.t.k == K.Func) b = FA(b); CType u;
        if (a.t.Arith && b.t.Arith) u = Common(a.t, b.t); else if (a.t.k == K.Void && b.t.k == K.Void) u = a.t; else if (a.t.k == K.Ptr) u = b.t.k == K.Ptr && a.t.b.k == K.Void ? b.t : a.t; else if (b.t.k == K.Ptr) u = b.t; else throw E("incompatible types in ?:");
        if (u.k != K.Void) { a = Conv(a, u, "?:"); b = Conv(b, u, "?:"); } if (c.op == "num") return c.v != 0 ? a : b; Node n = At(new Node("cond", u, a, b)); n.c = c; return n;
    }
    static readonly string[][] LVL = { new[]{"||"}, new[]{"&&"}, new[]{"|"}, new[]{"^"}, new[]{"&"}, new[]{"==","!="}, new[]{"<",">","<=",">="}, new[]{"<<",">>"}, new[]{"+","-"}, new[]{"*","/","%"} };
    Node BinE(int l) {
        if (l == LVL.Length) return Unary(); Node a = BinE(l + 1);
        while (t[p].k == TK.P && Array.IndexOf(LVL[l], t[p].s) >= 0) {
            string o = t[p++].s; Node b = BinE(l + 1);
            if (l < 2) { a = Bool(a); b = Bool(b); if (a.op == "num" && (a.v != 0) == (l == 0)) { a = Num(l == 0 ? 1 : 0, CType.Int); continue; } if (a.op == "num" && b.op == "num") { a = Num(b.v != 0 ? 1 : 0, CType.Int); continue; } a = At(new Node(l == 0 ? "lor" : "land", CType.Int, a, b)); } else a = Bin(o, a, b);
        }
        return a;
    }
    Node Unary() {
        Tok k = t[p];
        if (k.k == TK.P) switch (k.s) {
            case "+": p++; return Prom(Unary());
            case "-": { p++; Node e = Prom(Unary()); if (!e.t.Arith) throw E("number expected after '-'"); if (e.op == "num") { if (e.t.k == K.Float) { Node n = new Node("num", e.t); n.v = e.v == 0 ? 0 : e.v ^ 0x80000000L; return n; } return Num(-e.v, e.t); } if (e.t.k == K.Float) return Call("__fneg", e.t, e); return At(new Node("neg", e.t, e, null)); }
            case "~": { p++; Node e = Prom(Unary()); if (!e.t.IsInt) throw E("integer expected after '~'"); if (e.op == "num") return Num(~e.v, e.t); return At(new Node("not", e.t, e, null)); }
            case "!": { p++; Node e = Bool(Unary()); if (e.op == "num") return Num(e.v == 0 ? 1 : 0, CType.Int); return At(new Node("lnot", CType.Int, e, null)); }
            case "&": { p++; Node e = Unary(); if (e.t.k == K.Func) return FA(e); if (!LV(e)) throw E("cannot take the address of this expression"); return AddrOf(e, CType.Ptr(e.t)); }
            case "*": { p++; Node e = R(Unary()); if (e.t.k == K.Func) return e; if (e.t.k != K.Ptr) throw E("'*' needs a pointer"); if (e.t.b.k == K.Func) { Node f = new Node("fval", e.t.b, e, null); return f; } if (e.t.b.k == K.Void || !e.t.b.done) throw E("cannot dereference " + e.t); return Deref(e, e.t.b); }
            case "++": case "--": { p++; Node e = Unary(); return AssignOp(k.s.Substring(1), e, Num(1, CType.Int), false); }
            case "(": if (IsType(p + 1)) { p++; CType u = TypeName(); Exp(")"); if (Is("{")) throw E("compound literals are not supported"); Node e = R(Unary()); if (e.t.k == K.Func) e = FA(e); if (u.k != K.Void && (!u.Scalar || !e.t.Scalar) || u.k == K.Ptr && e.t.k == K.Float || u.k == K.Float && e.t.k == K.Ptr) throw E("invalid cast " + e.t + " -> " + u); return u == e.t && LV(e) ? new Node("cast", u, e, null) : Cast(e, u); } break;
        }
        if (k.Is("sizeof")) { p++; CType u; if (Is("(") && IsType(p + 1)) { p++; u = TypeName(); Exp(")"); } else u = Unary().t; if (u.k == K.Func || u.k == K.Void) throw E("sizeof of " + u); Complete(u); return Num(u.size, CType.UInt); }
        return Post(Prim());
    }
    static Node FA(Node e) { if (e.op == "fval") return e.a; Node n = new Node("fa", CType.Ptr(e.t)); n.s = e.s; e.s.fptr = true; return n; }
    Node Post(Node e) {
        while (true) {
            if (Acc("[")) { Node i = R(Expr()); Exp("]"); e = R(e); if (i.t.k == K.Ptr) { Node x = e; e = i; i = x; } if (e.t.k != K.Ptr) throw E("'[' needs an array or pointer"); if (e.t.b.k == K.Void) throw E("cannot index void *"); Node q = PAdd(e, Prom(i), false); e = Deref(q, e.t.b); }
            else if (Is(".") || Is("->")) {
                bool ar = t[p++].s == "->"; Tok at = t[p]; string n = Ident(); if (ar) { e = R(e); if (e.t.k != K.Ptr) throw E(at, "'->' needs a pointer"); e = Deref(e, e.t.b); } if (e.t.k != K.Struct) throw E(at, "'." + n + "' needs a struct"); if (!e.t.done) throw E(at, "struct " + e.t.tag + " is not defined");
                Member m = e.t.m.Find(delegate(Member x) { return x.n == n; }); if (m == null) throw E(at, "struct " + e.t.tag + " has no member '" + n + "'");
                if (e.op == "var") { Node v = new Node("var", m.t); v.s = e.s; v.off = e.off + m.off; e = v; } else { Node q = Retype(e.a, CType.Ptr(CType.Char)); q = PAdd(q, Num(m.off, CType.Int), false); e = Deref(q.op == "cast" || q.op == "bin" || q.op == "sa" ? q : q, m.t); }
            }
            else if (Is("++") || Is("--")) { string o = t[p++].s.Substring(1); e = AssignOp(o, e, Num(1, CType.Int), true); }
            else if (Acc("(")) e = CallE(e); else return e;
        }
    }
    Node CallE(Node f) {
        Tok at = t[p-1]; CType ft = f.t; Node ptr = null; if (f.op == "fval") { ptr = f.a; } else if (ft.k == K.Ptr && ft.b.k == K.Func) { ptr = f; ft = ft.b; } if (ft.k != K.Func) throw E(at, "this is not a function"); string nm = f.s != null && ptr == null ? f.s.n : "function";
        List<Node> a = new List<Node>(); if (!Acc(")")) { do a.Add(AssignE()); while (Acc(",")); Exp(")"); }
        Node n = At(new Node("call", ft.b)); n.s = ptr == null ? f.s : null; n.a = ptr; n.l = new List<Node>();
        if (!ft.old && (a.Count < ft.pars.Count || a.Count > ft.pars.Count && !ft.va)) throw E(at, nm + " needs " + ft.pars.Count + " argument(s), got " + a.Count);
        if (ft.va && ptr != null) throw E(at, "call of a variadic function through a pointer is not supported");
        for (int i = 0; i < a.Count; i++) if (i < ft.pars.Count) n.l.Add(Conv(a[i], ft.pars[i], "argument " + (i + 1) + " of " + nm)); else { Node x = Prom(a[i]); if (!x.t.Scalar) throw E(at, "argument " + (i + 1) + " cannot be passed"); n.l.Add(x); }
        n.v = ft.pars.Count; if (ft.va) { n.o = "va"; int z = 0; for (int i = ft.pars.Count; i < n.l.Count; i++) z += n.l[i].t.size; if (z > 0) { Sym b = new Sym(); b.n = "$va"; b.sk = SK.Var; b.t = CType.Arr(CType.Int, z / 2); b.local = true; b.func = cur; cur.locs.Add(b); n.b = VarN(b); } if (nm.EndsWith("printf") || nm.EndsWith("scanf")) Format(at, nm, ft, n); }
        return n;
    }
    void Format(Tok at, string nm, CType ft, Node n) {                 // printf-Formate pruefen
        Node f = n.l[ft.pars.Count-1]; if (f.op != "sa" || f.s.init == null || !f.s.n.StartsWith("\"") || nm.EndsWith("scanf") || nm[0] == 'v') return; int k = ft.pars.Count; StringBuilder b = new StringBuilder(); foreach (Init i in f.s.init) b.Append((char)i.e.v); string s = b.ToString();
        for (int i = f.off; i < s.Length; i++) if (s[i] == '%') { i++; bool l = false; while (i < s.Length && "-+ #0123456789.*lh".IndexOf(s[i]) >= 0) { if (s[i] == '*') k++; if (s[i] == 'l') l = true; i++; } if (i >= s.Length || s[i] == '%') continue;
            if (k >= n.l.Count) { Warn(at, nm + ": too few arguments for the format"); return; } CType u = n.l[k++].t; char c = s[i]; bool ok = c == 's' || c == 'p' ? u.k == K.Ptr : "fegFEG".IndexOf(c) >= 0 ? u.k == K.Float : "diuxXoc".IndexOf(c) >= 0 ? u.IsInt && u.Wide == l : false; if (!ok) Warn(at, nm + ": %" + (l ? "l" : "") + c + " does not fit argument of type " + u); }
        if (k < n.l.Count) Warn(at, nm + ": too many arguments for the format");
    }
    void Warn(Tok k, string m) { if (!lib) warn.Add(k.Pos + ": warning: " + m); }
    Node Prim() {
        Tok k = t[p];
        if (k.k == TK.Num) { p++; bool u = k.suf.Contains("u"), l = k.suf.Contains("l"), x = k.suf.Contains("x"); CType y = !u && !l && k.v <= 32767 ? CType.Int : !l && k.v <= 65535 && (u || x) ? CType.UInt : !u && k.v <= 2147483647 ? CType.Long : CType.ULong; return Num(k.v, y); }
        if (k.k == TK.FNum) { p++; Node n = new Node("num", CType.Float); n.v = FBits(k.f); return n; }
        if (k.k == TK.Str) { byte[] b = StrTok(); return VarN(StrSym(b)); }
        if (Acc("(")) { Node e = Expr(); Exp(")"); return e; }
        if (k.k == TK.Id && k.s.StartsWith("__") && t[p+1].Is("(")) { Node q = Builtin(k); if (q != null) return q; }
        string id = Ident(); Sym s = Look(id);
        if (s == null) { if (G.TryGetValue(id, out s) && lib && id.StartsWith("__")) { } else throw E(k, "'" + id + "' is not declared" + (Is("(") ? ", is an #include missing?" : "")); }
        if (s.sk == SK.Const) return Num(s.v, CType.Int); if (s.sk == SK.Typedef) throw E(k, "type name '" + id + "' not expected here"); if (s.sk == SK.Func) { Node n = new Node("fn", s.t); n.s = s; return n; } return VarN(s);
    }
    Dictionary<string, Sym> strs = new Dictionary<string, Sym>();
    Sym StrSym(byte[] b) { string key = Encoding.GetEncoding(28591).GetString(b); Sym s; if (strs.TryGetValue(key, out s)) return s; s = new Sym(); s.n = "\"" + key; s.sk = SK.Var; s.t = CType.Arr(CType.Char, b.Length + 1); s.isStatic = s.defined = true; s.init = new List<Init>(); for (int i = 0; i < b.Length; i++) { Init x = new Init(); x.off = i; x.t = CType.Char; x.e = Num(b[i], CType.Char); s.init.Add(x); } strs[key] = s; datas.Add(s); return s; }
    Node Builtin(Tok k) {                                              // eingebaute Funktionen, benutzt von der Bibliothek
        string n = k.s; if (n != "__syscall" && n != "__in" && n != "__out" && n != "__peek" && n != "__poke" && n != "__bits" && n != "__float" && n != "__exit" && n != "__di" && n != "__ei" && n != "__wcopy" && n != "__wfill") return null; p += 2; List<Node> a = new List<Node>(); if (!Acc(")")) { do a.Add(Prom(AssignE())); while (Acc(",")); Exp(")"); }
        int want = n == "__syscall" ? -1 : n == "__in" || n == "__poke" ? 2 : n == "__out" || n == "__wcopy" || n == "__wfill" ? 3 : n == "__exit" || n == "__di" || n == "__ei" ? 0 : 1; if (want >= 0 && a.Count != want || a.Count == 0 && want < 0) throw E(k, n + ": wrong number of arguments");
        if (n == "__bits") { return new Node("cast", CType.ULong, Cast(a[0], CType.Float), null); } if (n == "__float") return new Node("cast", CType.Float, Cast(a[0], CType.ULong), null);
        Node r = At(new Node("built", n == "__syscall" || n == "__in" || n == "__peek" ? CType.UInt : CType.Void)); r.o = n; r.l = new List<Node>(); foreach (Node x in a) r.l.Add(Cast(x, CType.UInt));
        if ((n == "__in" || n == "__out") && (r.l[0].op != "num" || r.l[1].op != "num" || r.l[0].v > 15 || r.l[1].v > 3)) throw E(k, n + ": address must be constant (0-15) and register 0-3"); if (n == "__syscall" && (r.l[0].op != "num" || r.l[0].v > 63 || r.l.Count > 9)) throw E(k, "__syscall: number must be constant"); return r;
    }
}

// Codeerzeugung: ein Akkumulator (A; 32 Bit in B:A), Variablen liegen fest und ueberlagert, nur rekursive Funktionen sichern auf einen Stapel
using System; using System.Collections.Generic;

class Gen {
    const int ORG = 0x8010, TOP = 0xB800, BP = 0xFF60, BPE = 0xFFF0, RSTK = 160;
    Dictionary<string, Sym> G; List<It> it = new List<It>(); Sym f; Lab epi; List<Sym> tmps; int tn; Dictionary<Node, Opd[]> holds = new Dictionary<Node, Opd[]>(); HashSet<string> rt = new HashSet<string>(); Dictionary<string, Lab> rtl = new Dictionary<string, Lab>(); Dictionary<string, int> rv = new Dictionary<string, int>();
    public bool noFloat, noLong; public string map = ""; public int endAddr, codeWords, stackFree; public bool recursive; Sym AR = new Sym(); int arMax = 1;
    public Gen(Dictionary<string, Sym> g) { G = g; for (int i = 0; i < Rt.Vars.Length; i++) rv[Rt.Vars[i]] = BP + i; for (int i = 0; i < Rt.Src.Length; i += 2) rtl[Rt.Src[i]] = new Lab(Rt.Src[i]); AR.n = "args"; AR.lab = new Lab(); }
    static Exception E(string m) { return new CErr("error: " + m); }
    // ---- Ausgabe
    void Put(It t) { it.Add(t); }
    void W(int w) { It t = new It(); t.k = 'W'; t.w = w; Put(t); }
    void X(string s) { W(Asm.FIX[s]); }
    void Sh(string s, int n) { while (n > 16) { W(Asm.SHIFT[s] | 15); n -= 16; } if (n > 0) W(Asm.SHIFT[s] | n - 1); }
    void L(Lab l) { It t = new It(); t.k = 'L'; t.l = l; Put(t); }
    void J(Lab l) { It t = new It(); t.k = 'J'; t.l = l; Put(t); B(); }
    void J2(Lab l) { It t = new It(); t.k = 'J'; t.l = l; Put(t); }                        // nach CPA/ISZ: es geht dahinter weiter
    void B(int w = 0) { It t = new It(); t.k = 'B'; t.w = w; Put(t); }
    void S(string s, Lab l) { It t = new It(); t.k = 'S'; t.w = Asm.SKIP[s]; t.l = l; Put(t); }
    void C(Lab l) { It t = new It(); t.k = 'C'; t.l = l; Put(t); }
    void R(string n) { rt.Add(n); C(rtl[n]); }
    void D(Func<int> g) { It t = new It(); t.k = 'D'; t.f = g; Put(t); }
    void O(string op, Opd o) {
        int w = Array.IndexOf(Asm.MEM, op); if (w == 0 && it.Count > 0) { It p = it[it.Count-1]; if (p.k == 'M' && p.w == 6 && !p.o.ind && p.o.Same(o)) return; }
        It t = new It(); t.k = 'M'; t.w = w; t.o = o; Put(t);
    }
    Opd T(string n, bool ind = false) { return Opd.M(rv[n], ind); }
    static readonly Opd RA = Opd.M(0), RB = Opd.M(1), IA = Opd.M(0, true), IB = Opd.M(1, true);
    static Opd Lit(long v) { int x = (int)(v & 0xFFFF), a; return Asm.ROMC.TryGetValue(x, out a) ? Opd.M(a) : Opd.L(null, x); }
    Sym Tmp() { if (tn == tmps.Count) { Sym s = new Sym(); s.n = "t" + tn; s.t = CType.Int; s.func = f; s.local = true; s.lab = new Lab(); s.slot = f.slots++; tmps.Add(s); } return tmps[tn++]; }
    Opd Tv() { return Opd.V(Tmp()); }
    // ---- Analyse: Aufrufgraph, erreichbare Daten
    static readonly HashSet<string> RTF = new HashSet<string>("__lmul __ludiv __lumod __lsdiv __lsmod __lshl __lshr __lsar".Split(' '));
    List<Sym> order = new List<Sym>(), data = new List<Sym>(), ptrs = new List<Sym>(); HashSet<Sym> seen = new HashSet<Sym>(); Queue<Sym> todo = new Queue<Sym>();
    void Ref(Sym s) {
        if (s.local || !seen.Add(s)) return;
        if (s.sk == SK.Func) { todo.Enqueue(s); return; }
        if (s.n == "__hlim" || s.n == "__sp") { s.special = true; return; } if (!s.defined) throw E("variable '" + s.n + "' is declared but not defined" + (s.pos != null ? " (" + s.pos + ")" : "")); data.Add(s); s.lab = new Lab(s.n); if (s.init != null) foreach (Init i in s.init) Walk(i.e, null);
    }
    void Walk(Node e, Sym fn) {
        if (e == null) return;
        if (e.op == "call" && e.a == null) { if (noFloat && (e.s.n == "__ffmt" || e.s.n == "__sflt") || noLong && e.s.n == "__lfmt") { e.op = "num"; e.v = 0; e.l = null; return; } if (!RTF.Contains(e.s.n)) { Ref(e.s); fn.calls.Add(e.s); } }
        if (e.op == "call" && e.a != null) fn.fcall = true;
        if (e.op == "fa" || e.op == "fn") { Ref(e.s); if (!ptrs.Contains(e.s)) ptrs.Add(e.s); }
        if ((e.op == "var" || e.op == "sa") && !e.s.local) Ref(e.s);
        Walk(e.a, fn); Walk(e.b, fn); Walk(e.c, fn); if (e.op == "for") Walk(e.d, fn); if (e.l != null) foreach (Node x in e.l) Walk(x, fn);
    }
    // ---- Operanden
    static bool N16(CType t) { return !t.Wide && !t.Byte; }
    static bool Peel(Node e) { return e.op == "cast" && !e.t.Wide && e.t.k != K.Void && !e.a.t.Wide && (!e.t.Byte || e.a.t == e.t) && e.a.t.k != K.Void; }
    Opd Sa(Sym s, int off) { return s.sk == SK.Func ? Opd.L(s.stub, 0) : Opd.L(s.lab, off, true); }
    Opd Simple(Node e) {
        while (Peel(e)) e = e.a; Opd[] h;
        switch (e.op) {
            case "num": return Lit(e.v); case "fa": case "fn": return Sa(e.s, 0); case "sa": return e.s.stack ? null : Sa(e.s, e.off);
            case "hold": return holds.TryGetValue(e, out h) ? h[0] : null;
            case "var": if (e.s.special) return Opd.M(rv[e.s.n == "__hlim" ? "HL" : "SP"]); if (e.s.stack || e.t.Agg || e.t.Byte && !e.s.word || (e.off & 1) != 0) return null; return Opd.V(e.s, (e.off - (e.off & 1)) / 2);
            case "cast": if (!e.t.Wide && !e.t.Byte && e.a.t.Wide) { h = Simple2(e.a); return h == null ? null : h[1]; } return null;
        }
        return null;
    }
    Opd[] Simple2(Node e) {                              // 32 Bit: { hoch, niedrig }
        while (e.op == "cast" && e.t.Wide && e.a.t.Wide) e = e.a; Opd[] h;
        if (e.op == "num") return new[] { Lit(e.v >> 16), Lit(e.v) }; if (e.op == "hold") return holds.TryGetValue(e, out h) ? h : null;
        if (e.op == "var" && !e.s.stack) return new[] { Opd.V(e.s, e.off / 2), Opd.V(e.s, e.off / 2 + 1) }; return null;
    }
    static bool HasCall(Node e) { if (e == null) return false; if (e.op == "call" && (e.a != null || !RTF.Contains(e.s.n)) || e.op == "built" && e.o == "__syscall") return true; if (HasCall(e.a) || HasCall(e.b) || HasCall(e.c)) return true; if (e.l != null) foreach (Node x in e.l) if (HasCall(x)) return true; return false; }
    // ---- Adressen
    static Node Num(long v, CType t) { Node n = new Node("num", t); n.v = v; return n; }
    void AddrW(Node e) {                                 // Wortadresse des Zeigers e nach A
        while (Peel(e)) e = e.a;
        if (e.op == "sa" && (e.off & 1) == 0) { if (e.s.stack) { O("LDA", T("FP")); int k = (e.s.home + e.off) / 2; if (k != 0) O("ADA", Lit(k)); } else O("LDA", Opd.L(e.s.lab, e.off / 2)); return; }
        if (e.op == "bin" && e.o == "+") {
            if (e.b.op == "num" && (e.b.v & 1) == 0) { AddrW(e.a); O("ADA", Lit((short)e.b.v / 2)); return; }
            Node y = e.b; while (Peel(y)) y = y.a;
            if (y.op == "bin" && y.o == "*" && y.b.op == "num" && (y.b.v & 1) == 0) {
                int m = tn; Node i = y.a; if (y.b.v != 2) { i = new Node("bin", CType.UInt, y.a, Num(y.b.v / 2, CType.UInt)); i.o = "*"; } Node x = e.a; while (Peel(x)) x = x.a;
                if (x.op == "sa" && !x.s.stack && (x.off & 1) == 0) { G1(i); O("ADA", Opd.L(x.s.lab, x.off / 2)); }
                else { Opd s = Simple(i); if (s == null) { G1(i); s = Tv(); O("STA", s); } AddrW(e.a); O("ADA", s); } tn = m; return;
            }
        }
        G1(e); Sh("SAR", 1); O("IOR", Lit(0x8000));
    }
    static Node Ptr(Node l) { if (l.op == "deref") return l.a; Node n = new Node("sa", CType.Ptr(l.t)); n.s = l.s; n.off = l.off; return n; }
    void SignX(CType t) { if (t.k == K.SChar) { Sh("SAL", 8); Sh("AAR", 8); } }
    // ---- Ausdruecke
    void G1(Node e) { Ge(e); }
    void Pair(Opd[] p) { O("LDB", p[0]); O("LDA", p[1]); }
    void StPair(Opd[] p) { O("STA", p[1]); O("STB", p[0]); }
    Opd[] Tp() { Sym a = Tmp(), b = Tmp(); return new[] { Opd.V(a), Opd.V(b) }; }
    void Ge(Node e) {
        if (e.t.Wide) { Opd[] p = Simple2(e); if (p != null) { Pair(p); return; } } else if (!e.t.Agg && e.t.k != K.Void) { Opd s = Simple(e); if (s != null) { O("LDA", s); return; } }
        int m = tn;
        switch (e.op) {
            case "num": break;                          // weggelassene Funktion
            case "sa": if (e.s.stack || (e.off & 1) != 0) { if (e.s.stack) { O("LDA", T("FP")); Sh("SAL", 1); O("ADA", Lit(e.s.home + e.off)); } else O("LDA", Sa(e.s, e.off)); } break;
            case "var": case "deref": Load(e); break;
            case "cast": Cast(e); break;
            case "neg": Ge(e.a); if (e.t.Wide) R("__lneg"); else X("TCA"); break;
            case "not": Ge(e.a); X("CMA"); if (e.t.Wide) X("CMB"); break;
            case "bin": if (e.t.Wide) Bin2(e); else Bin(e.o, e.a, e.b, e.t); break;
            case "cmp": case "land": case "lor": case "lnot": { Lab a = new Lab(), b = new Lab(); Cond(e, a, false); O("LDA", Lit(1)); J(b); L(a); O("LDA", Lit(0)); L(b); break; }
            case "cond": { Lab a = new Lab(), b = new Lab(); Cond(e.c, a, false); if (e.t.k == K.Void) Eff(e.a); else Ge(e.a); J(b); L(a); if (e.t.k == K.Void) Eff(e.b); else Ge(e.b); L(b); break; }
            case "comma": Eff(e.a); if (e.b.t.k == K.Void) Eff(e.b); else Ge(e.b); break;
            case "assign": Assign(e, true); break;
            case "assignop": case "postop": AssignOp(e, true); break;
            case "scopy": SCopy(e); break;
            case "call": Call(e); break;
            case "built": Built(e); break;
            default: throw E("internal error: expression " + e.op + " in " + f.n);
        }
        tn = m;
    }
    void Load(Node e) {
        if (e.t.Byte) {
            if (e.op == "var" && !e.s.stack) { O("LDA", Opd.V(e.s, e.off >> 1)); if ((e.off & 1) == 0) Sh("SAR", 8); else O("AND", Lit(255)); }
            else if (e.op == "var") { Node w = Ptr(e); w.off &= ~1; AddrW(w); O("LDA", IA); if ((e.off & 1) == 0) Sh("SAR", 8); else O("AND", Lit(255)); }
            else { Ge(e.a); R("__ldb"); } SignX(e.t); return;
        }
        AddrW(Ptr(e)); if (e.t.Wide) { O("LDB", IA); O("ADA", Lit(1)); } O("LDA", IA);
    }
    void Cast(Node e) {
        if (e.t.k == K.Void) { Eff(e.a); return; } Ge(e.a);
        if (e.t.Wide) { if (e.a.t.Wide) return; X("CLB"); if (!e.a.t.Uns) { Lab p = new Lab(); S("SAP", p); X("CMB"); L(p); } return; }
        if (e.t.k == K.Char && e.a.t.k != K.Char) O("AND", Lit(255)); else if (e.t.k == K.SChar && e.a.t.k != K.SChar) SignX(e.t);
    }
    Opd Two(Node l, Node r, bool comm) {                 // l nach A, r als Operand
        Opd o = Simple(r); if (o != null) { Ge(l); return o; } if (comm && (o = Simple(l)) != null) { Ge(r); return o; }
        Ge(r); o = Tv(); O("STA", o); Ge(l); return o;
    }
    static int Log2(long v) { v &= 0xFFFF; for (int i = 0; i < 16; i++) if (v == 1 << i) return i; return -1; }
    void Bin(string o, Node l, Node r, CType t) {
        Opd m;
        if (o == "+" || o == "&" || o == "|") { m = Two(l, r, true); O(o == "+" ? "ADA" : o == "&" ? "AND" : "IOR", m); return; }
        if (o == "-") {
            if (r.op == "num") { Ge(l); O("ADA", Lit(-r.v)); return; } m = Simple(l); if (m != null) { Ge(r); X("TCA"); O("ADA", m); return; }
            m = Two(l, r, false); O("LDB", m); X("TCB"); O("ADA", RB); return;
        }
        if (o == "^") { m = Two(l, r, true); O("STA", T("T1")); O("AND", m); X("TCA"); O("STA", T("T2")); O("LDA", T("T1")); O("IOR", m); O("ADA", T("T2")); return; }
        if (r.op == "num") {
            int p = Log2(r.v);
            if (o == "<<" || o == ">>") { Ge(l); Sh(o == "<<" ? "SAL" : t.Uns ? "SAR" : "AAR", (int)Math.Min(r.v & 0xFFFF, 16)); return; }
            if (o == "*") {
                if (p >= 0) { Ge(l); Sh("SAL", p); return; }
                int n = 0; for (long v = r.v & 0xFFFF; v != 0; v &= v - 1) n++;
                if (n == 2 || n == 3) { m = Simple(l); if (m == null || m.ind) { Ge(l); m = Tv(); O("STA", m); } else O("LDA", m); int hi = 15; long v = r.v & 0xFFFF; while (v >> hi == 0) hi--; int last = hi; for (int b = hi - 1; b >= 0; b--) if ((v >> b & 1) != 0) { Sh("SAL", last - b); O("ADA", m); last = b; } Sh("SAL", last); return; }
            }
            if (o == "/" && p >= 0) { if (t.Uns) { Ge(l); Sh("SAR", p); return; } if (p > 0 && p < 15) { Ge(l); Lab q = new Lab(); S("SAP", q); O("ADA", Lit((1 << p) - 1)); L(q); Sh("AAR", p); return; } }
            if (o == "%" && p >= 0 && t.Uns) { Ge(l); O("AND", Lit((r.v & 0xFFFF) - 1)); return; }
        }
        m = Two(l, r, o == "*"); O("LDB", m); R(o == "*" ? "__mul" : o == "/" ? (t.Uns ? "__udiv" : "__sdiv") : o == "%" ? (t.Uns ? "__umod" : "__smod") : o == "<<" ? "__shl" : t.Uns ? "__shr" : "__sar");
    }
    void Pre2(Node l, Node r) {                          // l nach L0:L1, r nach B:A
        Opd[] p; if (r.t.Wide) p = Simple2(r); else { Opd s = Simple(r); p = s == null ? null : new[] { null, s }; }
        if (p == null) { Ge(r); if (r.t.Wide) { p = Tp(); StPair(p); } else { p = new[] { null, Tv() }; O("STA", p[1]); } }
        Ge(l); O("STA", T("L1")); O("STB", T("L0")); if (p[0] != null) O("LDB", p[0]); O("LDA", p[1]);
    }
    void Bin2(Node e) { bool comm = e.o != "-"; Node l = e.a, r = e.b; if (comm && Simple2(r) == null && Simple2(l) != null) { Node x = l; l = r; r = x; } Pre2(l, r); R(e.o == "+" ? "__ladd" : e.o == "-" ? "__lsub" : e.o == "&" ? "__land" : e.o == "|" ? "__lor" : "__lxor"); }
    void Eff(Node e) {
        int m = tn;
        if (e.op == "assign") Assign(e, false); else if (e.op == "assignop" || e.op == "postop") AssignOp(e, false); else if (e.op == "comma") { Eff(e.a); Eff(e.b); } else if (e.op == "cast") Eff(e.a);
        else if (e.op == "cond") { Lab a = new Lab(), b = new Lab(); Cond(e.c, a, false); Eff(e.a); J(b); L(a); Eff(e.b); L(b); }
        else if (e.op == "land" || e.op == "lor") { Lab a = new Lab(); Cond(e.a, a, e.op == "lor"); Eff(e.b); L(a); }
        else if (e.op == "num" || e.op == "var" || e.op == "sa" || e.op == "fa" || e.op == "fn") { } else if (e.op == "bin" || e.op == "cmp") { Eff(e.a); Eff(e.b); } else if (e.op == "neg" || e.op == "not" || e.op == "lnot" || e.op == "deref") Eff(e.a); else Ge(e);
        tn = m;
    }
    void StInd2(Opd addr, Opd[] v) { O("LDA", addr); O("STA", T("T0")); O("LDB", v[0]); O("STB", T("T0", true)); O("ISZ", T("T0")); O("LDA", v[1]); O("STA", T("T0", true)); }
    void StByte(Node ptr, Opd v, CType t, bool want) { Opd p = Simple(ptr); if (p != null) O("LDA", p); else Ge(ptr); O("LDB", v); O("STB", T("T2")); R("__stb"); if (want) SignX(t); }
    void Assign(Node e, bool want) {
        Node l = e.a, r = e.b;
        if (l.t.Wide) { Opd[] p = Simple2(l); if (p != null) { Ge(r); StPair(p); return; } p = Simple2(r); if (p == null) { Ge(r); p = Tp(); StPair(p); } AddrW(Ptr(l)); O("STA", T("T0")); O("LDB", p[0]); O("STB", T("T0", true)); O("ISZ", T("T0")); O("LDA", p[1]); O("STA", T("T0", true)); return; }
        Opd m = Simple(l); if (m != null) { Ge(r); O("STA", m); return; }
        Opd v = Simple(r); if (v == null) { Ge(r); v = Tv(); O("STA", v); }
        if (l.t.Byte) { StByte(Ptr(l), v, l.t, want); return; }
        AddrW(Ptr(l)); O("STA", RB); O("LDA", v); O("STA", IB);
    }
    void AssignOp(Node e, bool want) {
        Node l = e.a, h = e.c, b = e.b; bool post = e.op == "postop" && want;
        if (l.t.Wide) {
            Opd[] p = Simple2(l); Opd ta = null; Opd[] old = p; if (p == null) { AddrW(Ptr(l)); ta = Tv(); O("STA", ta); O("LDB", IA); O("ADA", Lit(1)); O("LDA", IA); old = Tp(); StPair(old); } else if (post) { Pair(p); old = Tp(); StPair(old); }
            holds[h] = old; Ge(b); if (ta == null) StPair(p); else { Opd[] n = post ? Tp() : old; StPair(n); StInd2(ta, n); O("LDB", n[0]); } if (post) Pair(old); return;
        }
        if (l.t.Byte && (l.op != "var" || !l.s.word || l.s.stack)) {
            Node pt = Ptr(l); Opd tp = Simple(pt); if (tp == null || l.op == "deref") { Ge(pt); tp = Tv(); O("STA", tp); O("LDA", tp); } else O("LDA", tp); R("__ldb"); SignX(l.t); Opd tv = Tv(); O("STA", tv); holds[h] = new[] { tv }; Ge(b); O("STA", T("T2")); O("LDA", tp); R("__stb"); if (post) O("LDA", tv); else if (want) SignX(l.t); return;
        }
        Opd m = Simple(l); if (m == null) { AddrW(Ptr(l)); Opd ta = Tv(); O("STA", ta); m = Opd.V(ta.s, 0, true); } holds[h] = new[] { m };
        Node x = b; while (Peel(x)) x = x.a; int d = 0; if (!l.t.Byte && x.op == "bin" && x.b.op == "num" && (x.o == "+" || x.o == "-")) { Node y = x.a; while (Peel(y)) y = y.a; if (y == h) d = (short)(x.o == "+" ? x.b.v : -x.b.v); }
        if (post) O("LDA", m); if (d == 1 || d == -1) { O(d > 0 ? "ISZ" : "DSZ", m); X("NOP"); if (want && !post) O("LDA", m); return; }
        Opd o = null; if (post) { o = Tv(); O("STA", o); } Ge(b); O("STA", m); if (post) O("LDA", o);
    }
    void SCopy(Node e) {
        Opd s; AddrW(Ptr(e.b)); s = Tv(); O("STA", s); AddrW(Ptr(e.a)); O("STA", T("T0")); O("LDA", s); O("STA", T("T1")); O("LDA", Lit(e.v)); O("STA", T("T2")); R("__wcopy");
    }
    void Built(Node e) {
        List<Node> a = e.l; int n = a.Count;
        switch (e.o) {
            case "__exit": rt.Add("__exit"); J2(rtl["__exit"]); return; case "__di": X("DIR"); return; case "__ei": X("EIR"); return;
            case "__peek": Ge(a[0]); O("LDA", IA); return;
            case "__poke": { Opd v = Simple(a[1]); if (v == null) { Ge(a[1]); v = Tv(); O("STA", v); } Ge(a[0]); O("STA", RB); O("LDA", v); O("STA", IB); return; }
            case "__in": O("LDB", Lit(a[0].v)); O("STB", Opd.M(9)); O("LDA", Opd.M(4 + (int)a[1].v)); return;
            case "__out": Ge(a[2]); O("LDB", Lit(a[0].v)); O("STB", Opd.M(9)); O("STA", Opd.M(4 + (int)a[1].v)); return;
        }
        Opd[] o = new Opd[n]; int first = e.o == "__syscall" ? 1 : 0;
        for (int i = first; i < n; i++) { o[i] = Simple(a[i]); if (o[i] == null) { Ge(a[i]); if (i == n - 1 && n - first == 1) { o[i] = null; break; } o[i] = Tv(); O("STA", o[i]); } }
        if (e.o == "__syscall") { for (int i = 3; i < n; i++) { O("LDA", o[i]); O("STA", Opd.M(0xFE40 + i - 3)); } if (n > 2) O("LDB", o[2]); if (n > 1 && o[1] != null) O("LDA", o[1]); O("JSM", Opd.M(0xFE00 + (int)a[0].v, true)); return; }
        for (int i = 0; i < 3; i++) { O("LDA", o[i]); O("STA", T("T" + (e.o == "__wfill" ? new[] { 0, 2, 1 }[i] : i))); } R(e.o);
    }
    void Call(Node e) {
        if (e.a == null && RTF.Contains(e.s.n)) { Pre2(e.l[0], e.l[1]); R(e.s.n); return; }
        Sym g = e.s; List<Node> a = new List<Node>(e.l);
        if (e.o == "va") {                               // variable Argumente in den Puffer des Aufrufers
            int off = 0; for (int i = (int)e.v; i < a.Count; i++) { Node d = new Node("var", a[i].t); d.s = e.b.s; d.off = off; off += a[i].t.size; int m = tn; Assign(new Node("assign", a[i].t, d, a[i]), false); tn = m; }
            a.RemoveRange((int)e.v, a.Count - (int)e.v); if (e.b != null) { Node s = new Node("sa", CType.Ptr(CType.Char)); s.s = e.b.s; a.Add(s); } else a.Add(Num(0, CType.UInt));
        }
        List<Opd> dst = new List<Opd>(); List<int> at = new List<int>(); int w = 0; bool ar = g == null || g.rec; List<Sym> ps = g == null ? null : Pars(g);
        if (g != null && ps.Count != a.Count) throw E("function '" + g.n + "' is called with " + a.Count + " argument(s) in '" + f.n + "', but has " + ps.Count);
        for (int i = 0; i < a.Count; i++) { at.Add(w); if (g != null && ps[i].t.Wide != a[i].t.Wide) throw E("argument " + (i + 1) + " of '" + g.n + "' has the wrong size in '" + f.n + "', a prototype is missing"); w += a[i].t.Wide ? 2 : 1; } if (ar) arMax = Math.Max(arMax, w);
        Func<int, int, Opd> dest = delegate(int i, int k) { return ar ? Opd.V(AR, at[i] + k) : Opd.V(ps[i], k); };
        Opd[][] val = new Opd[a.Count][]; List<int> hc = new List<int>(); for (int i = 0; i < a.Count; i++) if (HasCall(a[i])) hc.Add(i);
        Opd fp = null; if (g == null) { fp = Simple(e.a); if (fp == null && (HasCall(e.a) || hc.Count > 0) || hc.Count > 0) { Ge(e.a); fp = Tv(); O("STA", fp); } }
        for (int j = 0; j + 1 < hc.Count; j++) { int i = hc[j]; Ge(a[i]); val[i] = a[i].t.Wide ? Tp() : new[] { null, Tv() }; if (a[i].t.Wide) StPair(val[i]); else O("STA", val[i][1]); }
        List<int> ord = new List<int>(); if (hc.Count > 0) ord.Add(hc[hc.Count-1]); for (int i = 0; i < a.Count; i++) if (!hc.Contains(i)) ord.Add(i); for (int j = 0; j + 1 < hc.Count; j++) ord.Add(hc[j]);
        foreach (int i in ord) { bool wd = a[i].t.Wide; if (val[i] != null) { if (wd) Pair(val[i]); else O("LDA", val[i][1]); } else Ge(a[i]); if (wd) { O("STB", dest(i, 0)); O("STA", dest(i, 1)); } else O("STA", dest(i, 0)); }
        if (g != null) { C(g.lab); return; } if (fp != null) O("LDA", fp); else Ge(e.a); O("STA", T("T0")); O("JSM", T("T0", true));
    }
    static List<Sym> Pars(Sym g) { if (g.vaPtr == null) return g.pars; List<Sym> l = new List<Sym>(g.pars); l.Add(g.vaPtr); return l; }
    // ---- Bedingungen: Sprung nach t, wenn e == sense
    void Cond(Node e, Lab t, bool sense) {
        int m = tn;
        switch (e.op) {
            case "num": if ((e.v != 0) == sense) J(t); return;
            case "lnot": Cond(e.a, t, !sense); return;
            case "land": case "lor": if ((e.op == "land") == sense) { Lab x = new Lab(); Cond(e.a, x, !sense); Cond(e.b, t, sense); L(x); } else { Cond(e.a, t, sense); Cond(e.b, t, sense); } return;
            case "cmp": Cmp(e.o, e.a, e.b, t, sense); tn = m; return;
        }
        Ge(e); if (e.t.Wide) { if (e.t.k == K.Float) Sh("SBL", 1); O("STB", T("T0")); O("IOR", T("T0")); } S(sense ? "RZA" : "SZA", t); tn = m;
    }
    void Cmp(string o, Node a, Node b, Lab t, bool sense) {
        if (o == "==" || o == "!=") {
            bool eq = (o == "==") == sense; if (a.op == "num" && a.v == 0) { Node x = a; a = b; b = x; }
            if (a.t.Wide) { if (b.op == "num" && b.v == 0) { Ge(a); O("STB", T("T0")); O("IOR", T("T0")); S(eq ? "SZA" : "RZA", t); return; } Pre2(a, b); R("__leq"); S(eq ? "RZA" : "SZA", t); return; }
            if (b.op == "num" && b.v == 0) { Ge(a); S(eq ? "SZA" : "RZA", t); return; }
            Opd q = Two(a, b, true); O("CPA", q); if (eq) J2(t); else { Lab x = new Lab(); J2(x); J(t); L(x); } return;
        }
        if (o == ">" || o == "<=") { Node x = a; a = b; b = x; } if (o == ">=" || o == "<=") sense = !sense;         // jetzt a < b
        if (a.t.Wide) { if (!a.t.Uns && b.op == "num" && b.v == 0) { Ge(a); S(sense ? "SBM" : "SBP", t); return; } Pre2(a, b); R(a.t.Uns ? "__ltu" : "__lts"); S(sense ? "RZA" : "SZA", t); return; }
        bool sg = !a.t.Uns && !b.t.Uns; if (sg && b.op == "num" && b.v == 0) { Ge(a); S(sense ? "SAM" : "SAP", t); return; }
        if (!a.t.Uns && b.t.k == K.Ptr) sg = false;
        if (b.op == "num") { Ge(a); X("CMA"); if (sg) O("ADA", Lit(0x8000)); X("CLE"); O("ADA", Lit(sg ? b.v + 0x8000 : b.v)); }
        else if (a.op == "num") { Ge(b); if (sg) O("ADA", Lit(0x8000)); X("CLE"); O("ADA", Lit(sg ? ~(a.v + 0x8000) : ~a.v)); }
        else if (!sg) { Opd q = Two(a, b, false); X("CMA"); X("CLE"); O("ADA", q); }
        else { Opd q = Two(a, b, false); O("LDB", q); X("CMA"); O("ADA", Lit(0x8000)); O("ADB", Lit(0x8000)); X("CLE"); O("ADA", RB); }
        S(sense ? "SES" : "SEC", t);
    }
    // ---- Anweisungen
    void St(Node s, Lab br, Lab co) {
        if (s == null) return; tn = 0;
        switch (s.op) {
            case "block": foreach (Node x in s.l) St(x, br, co); break;
            case "expr": Eff(s.a); break;
            case "if": { if (s.c == null && s.b.op == "break") { Cond(s.a, br, true); break; } if (s.c == null && s.b.op == "continue") { Cond(s.a, co, true); break; } if (s.c == null && s.b.op == "goto") { Cond(s.a, s.b.lab, true); break; }
                Lab l1 = new Lab(); Cond(s.a, l1, false); St(s.b, br, co); if (s.c != null) { Lab l2 = new Lab(); J(l2); L(l1); St(s.c, br, co); L(l2); } else L(l1); break; }
            case "for": { Lab top = new Lab(), nx = new Lab(), en = new Lab(); L(top); if (s.b != null) Cond(s.b, en, false); St(s.d, en, nx); L(nx); tn = 0; if (s.c != null) Eff(s.c); J(top); L(en); break; }
            case "do": { Lab top = new Lab(), nx = new Lab(), en = new Lab(); L(top); St(s.a, en, nx); L(nx); tn = 0; Cond(s.b, top, true); L(en); break; }
            case "switch": {
                Lab en = new Lab(), df = en; bool w = s.a.t.Wide; Opd[] p = null; Ge(s.a); if (w) { p = Tp(); StPair(p); }
                foreach (Node c in s.l) { if (c.o != null) { df = c.lab; continue; } if (!w) { O("CPA", Lit(c.v)); J2(c.lab); } else { Lab y = new Lab(), n = new Lab(); O("LDA", p[1]); O("CPA", Lit(c.v)); J2(y); J2(n); L(y); O("LDA", p[0]); O("CPA", Lit(c.v >> 16)); J2(c.lab); L(n); } }
                J(df); St(s.b, en, co); L(en); break; }
            case "label": L(s.lab); St(s.a, br, co); break;
            case "break": J(br); break; case "continue": J(co); break; case "goto": J(s.lab); break;
            case "return": if (s.a != null) Ge(s.a); if (f.rec) J(epi); else { W(0xF081); B(); } break;
            default: throw E("internal error: statement " + s.op);
        }
    }
    void Words(Sym s) { s.lab = new Lab(s.n); s.slot = f.slots; f.slots += s.t.Wide ? 2 : 1; }
    void Func(Sym g) {
        f = g; tmps = new List<Sym>(); tn = 0; epi = new Lab(); int h = 0; g.tmp = tmps;
        foreach (Sym s in Pars(g)) { s.word = s.t.Byte && !s.taken; if (g.rec && s.taken) { s.stack = true; s.home = h; h += s.t.Wide ? 4 : 2; } else Words(s); }
        foreach (Sym s in g.locs) { s.word = s.t.Byte && !s.taken; bool ag = s.t.Agg; if (g.rec && (ag || s.taken)) { s.stack = true; s.home = h; h += s.t.size + (s.t.size & 1); } else if (ag) { s.lab = new Lab(s.n); s.home = g.aggN; g.aggN += (s.t.size + 1) / 2; } else Words(s); }
        g.stk = h / 2; L(g.lab);
        if (g.rec) { recursive = true; R("__enter"); D(delegate { return g.baseS; }); D(delegate { return g.slots; }); D(delegate { return g.stk; });
            int k = 0; foreach (Sym s in Pars(g)) { for (int i = 0; i < (s.t.Wide ? 2 : 1); i++, k++) { if (s.stack) { O("LDA", T("FP")); if (s.home / 2 + i > 0) O("ADA", Lit(s.home / 2 + i)); O("STA", T("T0")); O("LDA", Opd.V(AR, k)); if (s.t.Byte) Sh("SAL", 8); O("STA", T("T0", true)); } else { O("LDA", Opd.V(AR, k)); O("STA", Opd.V(s, i)); } } } }
        else foreach (Sym s in Pars(g)) if (s.t.Byte && s.taken) { O("LDA", Opd.V(s)); Sh("SAL", 8); O("STA", Opd.V(s)); }
        St(g.body, null, null);
        if (g.rec) { L(epi); R("__leave"); D(delegate { return g.baseS; }); D(delegate { return g.slots; }); D(delegate { return g.stk; }); } else if (it[it.Count-1].k != 'B' ) W(0xF081); B(1);
        if (!g.rec && ptrs.Contains(g)) { int k = 0, n = 0; L(g.stub); foreach (Sym s in Pars(g)) for (int i = 0; i < (s.t.Wide ? 2 : 1); i++, k++, n++) { O("LDA", Opd.V(AR, k)); O("STA", Opd.V(s, i)); } arMax = Math.Max(arMax, n); J(g.lab); B(1); }
    }
    // ---- Laufzeitkern
    void Runtime(string name) {
        string src = Rt.Src[Array.IndexOf(Rt.Src, name) + 1]; Dictionary<string, Lab> l = new Dictionary<string, Lab>(); Func<string, Lab> lab = delegate(string s) { if (s.StartsWith("__")) { if (s == "__ovf") return G["__ovf"].lab; rt.Add(s); return rtl[s]; } Lab x; if (!l.TryGetValue(s, out x)) l[s] = x = new Lab(name + "." + s); return x; };
        L(rtl[name]);
        foreach (string z in src.Split(';')) {
            string s = z.Trim(); int c = s.IndexOf(':'); if (c >= 0) { L(lab(s.Substring(0, c))); s = s.Substring(c + 1).Trim(); } string[] p = s.Split(' '); string op = p[0], a = p.Length > 1 ? p[1] : ""; bool ind = a.EndsWith(",I"); if (ind) a = a.Substring(0, a.Length - 2);
            if (op == "RET") { W(0xF080 | int.Parse(a)); B(); } else if (Asm.FIX.ContainsKey(op)) X(op); else if (Asm.SHIFT.ContainsKey(op)) Sh(op, int.Parse(a)); else if (Asm.SKIP.ContainsKey(op)) S(op, lab(a));
            else if (op == "JMP") J2(lab(a)); else if (op == "JSM") C(lab(a));
            else O(op, a[0] == '=' ? Lit(a.StartsWith("=0x") ? Convert.ToInt32(a.Substring(3), 16) : int.Parse(a.Substring(1))) : Asm.REG.ContainsKey(a) ? Opd.M(Asm.REG[a], ind) : T(a, ind));
        }
        B(1);
    }
    // ---- Gesamtprogramm
    int sccN; Stack<Sym> st = new Stack<Sym>(); Dictionary<Sym, int> ix = new Dictionary<Sym, int>(), lo = new Dictionary<Sym, int>(); List<List<Sym>> comps = new List<List<Sym>>();
    void Scc(Sym v) {
        ix[v] = lo[v] = sccN++; st.Push(v); foreach (Sym w in v.calls) if (!ix.ContainsKey(w)) { Scc(w); lo[v] = Math.Min(lo[v], lo[w]); } else if (st.Contains(w)) lo[v] = Math.Min(lo[v], ix[w]);
        if (lo[v] == ix[v]) { List<Sym> c = new List<Sym>(); Sym w; do { w = st.Pop(); w.comp = comps.Count; c.Add(w); } while (w != v); foreach (Sym x in c) x.rec = c.Count > 1 || v.calls.Contains(v); comps.Add(c); }
    }
    public ushort[] Build(out int start) {
        Sym main; if (!G.TryGetValue("main", out main) || main.sk != SK.Func || !main.defined) throw E("function 'main' is missing"); if (main.pars.Count == 1 || main.pars.Count > 2) throw E("main must be 'int main(void)' or 'int main(int argc, char **argv)'");
        Sym crt = G["__crt0"], fin = G["__crtend"], ovf = G["__ovf"], ac = G["__argc"], av = G["__argv"]; foreach (Sym s in new[] { crt, main, fin, ovf, ac, av }) Ref(s);
        while (todo.Count > 0) { Sym s = todo.Dequeue(); if (!s.defined) throw E("function '" + s.n + "' is not defined" + (s.pos != null ? ", declared at " + s.pos : "")); s.calls = new HashSet<Sym>(); s.lab = new Lab(s.n); s.stub = new Lab(s.n + "$p"); order.Add(s); Walk(s.body, s); }
        foreach (Sym s in order) if (s.fcall) foreach (Sym p in ptrs) s.calls.Add(p); foreach (Sym s in order) if (!ix.ContainsKey(s)) Scc(s);
        foreach (Sym s in ptrs) if (s.rec) s.stub = s.lab; foreach (Sym s in data) s.word = s.t.Byte && !s.taken;
        // Start
        f = crt; Lab zb = new Lab("bss"), rs = new Lab("rstack"), en = new Lab("end"), l1 = new Lab(), l2 = new Lab(), l3 = new Lab(), l4 = new Lab(), l0 = new Lab("start"); L(l0);
        O("LDB", Opd.L(null, BP)); X("CLA"); L(l1); O("STA", IB); O("ADB", Lit(1)); O("CPB", Opd.L(null, BPE)); J2(l2); J(l1); L(l2); O("LDB", Opd.L(zb, 0)); L(l3); O("STA", IB); O("ADB", Lit(1)); O("CPB", Opd.L(en, 0)); J2(l4); J(l3); L(l4);
        O("LDA", Opd.M(3)); O("STA", T("SR")); O("LDA", Opd.L(rs, 0)); O("STA", Opd.M(3)); O("LDA", Lit(TOP)); O("STA", T("SP")); O("STA", T("FP")); O("LDA", Opd.L(en, 0)); O("STA", T("HL"));
        List<It> gi = new List<It>(); int cut = it.Count; C(crt.lab);
        if (main.pars.Count == 2) { for (int i = 0; i < 2; i++) { if (main.pars[i].t.Wide) throw E("wrong parameters of main"); O("LDA", i == 0 ? Opd.V(ac) : Sa(av, 0)); O("STA", main.rec ? Opd.V(AR, i) : Opd.V(main.pars[i])); } arMax = 2; }
        C(main.lab); C(fin.lab); rt.Add("__exit"); J2(rtl["__exit"]); B(1);
        foreach (Sym s in order) Func(s);
        HashSet<string> did = new HashSet<string>(); bool more = true; while (more) { more = false; foreach (string n in new List<string>(rt)) if (did.Add(n)) { Runtime(n); more = true; } }
        // Rahmen verteilen
        int tot = 0; int limit = 0;
        int[] top = new int[comps.Count], atop = new int[comps.Count]; Action layout = delegate { tot = 0; for (int i = 0; i < comps.Count; i++) { int b = 0, a = 0, z = 0; foreach (Sym s in comps[i]) { z += s.slots; foreach (Sym c in s.calls) if (c.comp != i) { b = Math.Max(b, top[c.comp]); a = Math.Max(a, atop[c.comp]); } } if (b < limit && b + z > limit) b = limit; foreach (Sym s in comps[i]) { s.baseS = b; b += s.slots; s.baseA = a; a += s.aggN; } top[i] = b; atop[i] = a; tot = Math.Max(tot, b); } };
        limit = 1 << 20; layout(); int av0 = BPE - BP - Rt.Vars.Length, gw = 0; foreach (Sym s in data) if (Scal(s)) gw += s.t.Wide ? 2 : 1; limit = Math.Min(tot, av0 - Math.Min(gw, 40)); layout();
        int bss = 0, atot = 0; Lab spill = new Lab(); foreach (int a in atop) atot = Math.Max(atot, a);
        AR.lab.bss = bss; bss += arMax; spill.bss = bss; bss += Math.Max(0, tot - limit); int ab = bss; bss += atot; int b0 = BP + Rt.Vars.Length; Asm asm = new Asm();
        foreach (Sym g in order) { int s0 = g.baseS; foreach (List<Sym> l in new[] { Pars(g), g.locs }) foreach (Sym s in l) if (s.slot >= 0) Slot(s, s0, limit, b0, spill); else if (!s.stack) s.lab.bss = ab + g.baseA + s.home; foreach (Sym s in g.tmp) Slot(s, s0, limit, b0, spill); if (g.rec) g.baseS = s0 < limit ? b0 + s0 : -(spill.bss + s0 - limit) - 1; }
        int bpp = b0 + limit; List<Sym> ds = new List<Sym>(data); ds.Sort(delegate(Sym a, Sym b) { return b.v != a.v ? b.v.CompareTo(a.v) : string.CompareOrdinal(a.n, b.n); }); List<It> tail = new List<It>(), save = it;
        foreach (Sym s in ds) {
            int z = (s.t.size + 1) / 2; if (Scal(s) && bpp + z <= BPE) { s.lab.abs = bpp; bpp += z; if (s.init != null) { it = gi; Init i = s.init[0]; Opd v = null; if (i.e.op == "num") { if (s.t.Wide) { O("LDA", Lit(i.e.v >> 16)); O("STA", Opd.V(s)); O("LDA", Lit(i.e.v)); O("STA", Opd.V(s, 1)); } else v = Lit(s.t.Byte && !s.word ? i.e.v << 8 : i.e.v); } else v = Sa(i.e.s, i.e.off); if (v != null) { O("LDA", v); O("STA", Opd.V(s)); } } continue; }
            if (s.init == null) { s.lab.bss = bss; bss += z; continue; }
            it = tail; L(s.lab); if (s.word) { W((int)s.init[0].e.v & 0xFFFF); continue; } int[] w = new int[z]; Node[] rel = new Node[z];
            foreach (Init i in s.init) { int k = i.off / 2; long v = i.e.v; if (i.e.op != "num") { rel[k] = i.e; continue; } rel[k] = null; if (i.t.Byte) w[k] = (i.off & 1) != 0 ? w[k] & 0xFF00 | (int)(v & 255) : w[k] & 255 | (int)(v & 255) << 8; else if (i.t.Wide) { w[k] = (int)(v >> 16 & 0xFFFF); w[k+1] = (int)(v & 0xFFFF); } else w[k] = (int)(v & 0xFFFF); }
            for (int k = 0; k < z; k++) if (rel[k] == null) W(w[k]); else { Opd o = Sa(rel[k].s, rel[k].off); It t = new It(); t.k = 'D'; t.l = o.lab; t.w = o.off; t.o = o.by ? o : null; Put(t); }
        }
        it = save; rs.bss = bss; bss += RSTK; en.bss = bss; zb.bss = 0; it.InsertRange(cut, gi); it.AddRange(tail); B(1); it = Resolve(it); ushort[] res = asm.Assemble(it, ORG);
        foreach (Sym g in order) if (g.rec && g.baseS < 0) g.baseS = asm.end - g.baseS - 1; res = asm.Assemble(it, ORG);
        start = l0.pos; codeWords = res.Length; endAddr = asm.end + bss; stackFree = TOP - endAddr; int bpu = bpp - BP;
        List<KeyValuePair<int, string>> ml = new List<KeyValuePair<int, string>>(); foreach (Sym s in order) ml.Add(new KeyValuePair<int, string>(s.lab.pos, "function " + s.n + (s.rec ? "  (recursive)" : ""))); foreach (Sym s in data) if (s.n[0] != '"') ml.Add(new KeyValuePair<int, string>(asm.Value(s.lab, 0, false), "variable " + s.n)); ml.Sort(delegate(KeyValuePair<int, string> a, KeyValuePair<int, string> b) { return a.Key.CompareTo(b.Key); });
        map = "Word addresses (hex)\r\n"; foreach (KeyValuePair<int, string> p in ml) map += p.Key.ToString("X4") + "  " + p.Value + "\r\n"; map += "\r\nCode and data " + ORG.ToString("X4") + "-" + (asm.end - 1).ToString("X4") + ", variables up to " + (endAddr - 1).ToString("X4") + ", free for heap and stack: " + stackFree + " words, base page " + bpu + " of " + (BPE - BP) + "\r\n";
        if (stackFree < (recursive ? 256 : 0)) throw E("program too large: " + (endAddr - ORG) + " of " + (TOP - ORG - (recursive ? 256 : 0)) + " words"); return res;
    }
    static bool Scal(Sym s) { return !s.t.Agg; }
    static void Slot(Sym s, int b, int limit, int b0, Lab spill) { int i = b + s.slot, z = s.t.Wide ? 2 : 1; if (i + z <= limit) s.lab.abs = b0 + i; else if (i >= limit) s.lab.bss = spill.bss + i - limit; else throw E("internal error: frame"); }
    List<It> Resolve(List<It> l) {                       // Variablen einsetzen
        List<It> r = new List<It>(l.Count);
        foreach (It t in l) {
            if (t.k != 'M' || t.o.k != 2) { r.Add(t); continue; } Opd o = t.o; Lab a = o.s.lab; It n = new It(); n.k = 'M'; n.w = t.w;
            if (a.abs >= 0) { n.o = Opd.M(a.abs + o.off, o.ind); r.Add(n); continue; }
            if (!o.ind) { n.o = Opd.L(a, o.off, false, true); r.Add(n); continue; }
            It p = new It(); p.k = 'M'; p.w = t.w == 0 ? 0 : 1; p.o = Opd.L(a, o.off, false, true); r.Add(p); n.o = t.w == 0 ? IA : IB; r.Add(n);          // ausgelagerter Zeiger
        }
        return r;
    }
}

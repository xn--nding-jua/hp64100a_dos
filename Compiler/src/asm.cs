// Assembler fuer die HP 5061-3011 (Verfahren wie OS/tools/hpc.py: Literalpools, kurze und lange Spruenge)
using System; using System.Collections.Generic;

class Lab { public string n; public int pos = -1, abs = -1, bss = -1; public Lab() {} public Lab(string n) { this.n = n; } public static Lab At(int a) { Lab l = new Lab(); l.abs = a; return l; } }
class Opd {                                       // k: 0 feste Adresse in der Base Page, 1 Literal (Marke+off, by = Byteadresse), 2 Variable (Wort off von s)
    public int k, off; public bool ind, by; public Lab lab; public Sym s;
    public static Opd M(int a, bool ind = false) { Opd o = new Opd(); o.off = a; o.ind = ind; return o; }
    public static Opd L(Lab l, int off, bool by = false, bool ind = false) { Opd o = new Opd(); o.k = 1; o.lab = l; o.off = off; o.by = by; o.ind = ind; return o; }
    public static Opd V(Sym s, int off = 0, bool ind = false) { Opd o = new Opd(); o.k = 2; o.s = s; o.off = off; o.ind = ind; s.v++; return o; }
    public bool Same(Opd o) { return k == o.k && off == o.off && ind == o.ind && by == o.by && lab == o.lab && s == o.s; }
}
class It { public char k; public int w; public Opd o; public Lab l; public Func<int> f; }        // W Wort, M Speicherbefehl, J Sprung, C Aufruf, S Skip, L Marke, D Wert, B Ende ohne Durchlauf
class Asm {
    public static readonly string[] MEM = { "LDA","LDB","CPA","CPB","ADA","ADB","STA","STB","JSM","ISZ","AND","DSZ","IOR","JMP" };
    public static readonly Dictionary<string, int> SKIP = D("RZA:7400 RZB:7C00 RIA:7440 RIB:7C40 SZA:7500 SZB:7D00 SLA:7600 SLB:7E00 RLA:7700 RLB:7F00 SAP:F400 SBP:FC00 SAM:F500 SBM:FD00 SOC:F600 SOS:F700 SEC:FE00 SES:FF00"),
        FIX = D("NOP:0 TCA:F020 TCB:F820 CMA:F060 CMB:F860 CLA:F14F CLB:F94F EIR:7110 DIR:7118 CLE:FE81"), SHIFT = D("AAR:F100 ABR:F900 SAR:F140 SBR:F940 SAL:F180 SBL:F980"), REG = D("A:0 B:1 R:3");
    static Dictionary<string, int> D(string s) { Dictionary<string, int> d = new Dictionary<string, int>(); foreach (string x in s.Split(' ')) { string[] p = x.Split(':'); d[p[0]] = Convert.ToInt32(p[1], 16); } return d; }
    public static readonly Dictionary<int, int> ROMC = Rom();
    static Dictionary<int, int> Rom() {
        Dictionary<int, int> d = new Dictionary<int, int>(); for (int n = -32; n < 128; n++) d[n & 0xFFFF] = 0x42 + n; for (int i = 0; i < 16; i++) if (!d.ContainsKey(1 << i)) d[1 << i] = 0xC3 + i;
        int[] c = { 0xFF,0x1FF,0x3FF,0x7FF,0xFFF,0x1FFF,0x3FFF,0x7FFF,0xC000,0xE000,0xF000,0xF800,0xFC00,0xFE00,0xFF00,0xFF80,0xFFC0,0x2020 }; for (int i = 0; i < c.Length; i++) if (!d.ContainsKey(c[i])) d[c[i]] = 0xDB + i; return d;
    }
    class Ref { public Lab l; public int off; public bool by; public override int GetHashCode() { return (l == null ? 0 : l.GetHashCode() * 31) + off * 2 + (by ? 1 : 0); } public override bool Equals(object o) { Ref r = (Ref)o; return r.l == l && r.off == off && r.by == by; } }
    class Out { public char k; public int a, i; public Ref r; }
    public int end;
    public int Value(Lab l, int off, bool by) { if (l == null) return off & 0xFFFF; int x = l.abs >= 0 ? l.abs : l.bss >= 0 ? end + l.bss : l.pos; if (x < 0) throw new CErr("internal error: undefined label " + l.n); return (by ? x * 2 + off : x + off) & 0xFFFF; }
    static Exception Far(int a, int t) { return new CErr("internal error: address out of range " + a.ToString("X4") + " -> " + t.ToString("X4")); }
    static int Mem(int op, int a, int t, bool ind) { int w = op << 11 | (ind ? 0x8000 : 0); if (t < 0x200 || t >= 0xFE00) return w | t & 0x3FF; int d = t - a; if (d < -512 || d > 511) throw Far(a, t); return w | 0x400 | d & 0x3FF; }
    public ushort[] Assemble(List<It> items, int org) {
        int n = items.Count; bool[] lng = new bool[n], far = new bool[n]; int[] pos = new int[n], lit = new int[n]; List<Out> laid; int addr;
        for (int round = 0; ; round++) {
            if (round > 200) throw new CErr("internal error: layout does not converge"); addr = org; laid = new List<Out>(); List<Ref> pend = new List<Ref>(); List<List<int>> users = new List<List<int>>(); Dictionary<Ref, int> idx = new Dictionary<Ref, int>(), reach = new Dictionary<Ref, int>();
            Action<bool> dump = delegate(bool jump) {
                if (jump) { Out j = new Out(); j.k = 'j'; j.a = addr; j.i = addr + 1 + pend.Count; laid.Add(j); addr++; }
                for (int q = 0; q < pend.Count; q++) { Out o = new Out(); o.k = 'l'; o.a = addr; o.r = pend[q]; laid.Add(o); reach[pend[q]] = addr; foreach (int u in users[q]) lit[u] = addr; addr++; } pend.Clear(); users.Clear(); idx.Clear(); };
            Action<int, Lab, int, bool> need = delegate(int i, Lab l, int off, bool by) { Ref r = new Ref(); r.l = l; r.off = l == null ? off & 0xFFFF : off; r.by = by; int x; if (reach.TryGetValue(r, out x) && addr - x <= 500) { lit[i] = x; return; } if (!idx.TryGetValue(r, out x)) { idx[r] = x = pend.Count; pend.Add(r); users.Add(new List<int>()); } users[x].Add(i); };
            for (int i = 0; i < n; i++) {
                It t = items[i];
                if (pend.Count > 0 && t.k != 'D' && t.k != 'B') { It v = items[i-1]; bool glue = v.k == 'M' && (v.w == 2 || v.w == 3 || v.w == 9 || v.w == 11); if (!glue && addr + pend.Count + 8 - pos[users[0][0]] > 490) dump(true); }
                pos[i] = addr; Out o = new Out(); o.k = 'i'; o.a = addr; o.i = i;
                switch (t.k) {
                    case 'L': t.l.pos = addr; break;
                    case 'B': if (pend.Count > 0 && (addr + pend.Count - pos[users[0][0]] > 250 || i == n - 1 || t.w == 1)) dump(false); break;
                    case 'M': if (t.o.k == 1) need(i, t.o.lab, t.o.off, t.o.by); laid.Add(o); addr++; break;
                    case 'J': case 'C': if (far[i]) need(i, t.l, 0, false); laid.Add(o); addr++; break;
                    case 'S': if (far[i]) need(i, t.l, 0, false); laid.Add(o); addr += lng[i] ? 2 : 1; break;
                    default: laid.Add(o); addr++; break;
                }
            }
            if (pend.Count > 0) dump(false); bool ch = false; end = addr;
            for (int i = 0; i < n; i++) {
                It t = items[i]; if (t.k != 'J' && t.k != 'C' && t.k != 'S') continue; if (t.l.pos < 0) throw new CErr("internal error: undefined label " + t.l.n); int d = t.l.pos - pos[i];
                if (t.k != 'S') { if (!far[i] && (d < -505 || d > 505)) { far[i] = true; ch = true; } }
                else { if (!lng[i] && (d < -32 || d > 31)) { lng[i] = true; ch = true; } if (lng[i] && !far[i] && (d < -505 || d > 505)) { far[i] = true; ch = true; } }
            }
            if (!ch) break;
        }
        ushort[] w = new ushort[addr - org]; 
        foreach (Out o in laid) {
            int a = o.a, r;
            if (o.k == 'l') r = Value(o.r.l, o.r.off, o.r.by); else if (o.k == 'j') r = Mem(13, a, o.i, false);
            else {
                It t = items[o.i];
                switch (t.k) {
                    case 'M': r = t.o.k == 1 ? Mem(t.w, a, lit[o.i], t.o.ind) : Mem(t.w, a, t.o.off, t.o.ind); break;
                    case 'J': case 'C': r = far[o.i] ? Mem(t.k == 'J' ? 13 : 8, a, lit[o.i], true) : Mem(t.k == 'J' ? 13 : 8, a, t.l.pos, false); break;
                    case 'S': if (!lng[o.i]) r = t.w | t.l.pos - a & 63; else { w[a - org] = (ushort)(t.w ^ 0x100 | 2); r = far[o.i] ? Mem(13, a + 1, lit[o.i], true) : Mem(13, a + 1, t.l.pos, false); a++; } break;
                    case 'D': r = t.f != null ? t.f() : Value(t.l, t.w, t.o != null); break;
                    default: r = t.w; break;
                }
            }
            w[a - org] = (ushort)r;
        }
        return w;
    }
}

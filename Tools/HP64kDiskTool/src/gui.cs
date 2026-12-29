// HPITool - Fenster im Stil des 7-Zip-Dateimanagers
using System; using System.Collections.Generic; using System.Diagnostics; using System.Drawing; using System.Drawing.Drawing2D; using System.IO; using System.Runtime.InteropServices; using System.Text; using System.Windows.Forms;
[assembly: System.Reflection.AssemblyTitle("HPITool")] [assembly: System.Reflection.AssemblyVersion("1.0.0.0")]

public class MainForm : Form {
    public FileSys fs; public string dir = "";
    public readonly ListView list = new ListView(); readonly ToolStrip bar = new ToolStrip(); readonly TextBox addr = new TextBox(); readonly Button up = new Button(); readonly Label hint = new Label();
    readonly StatusStrip status = new StatusStrip(); readonly ToolStripStatusLabel s1 = new ToolStripStatusLabel(), s2 = new ToolStripStatusLabel(), s3 = new ToolStripStatusLabel();
    readonly ImageList icons = new ImageList(); readonly MenuStrip menu = new MenuStrip(); readonly ContextMenuStrip ctx = new ContextMenuStrip(); ToolStripMenuItem miBackup, miText, recent;
    readonly List<ToolStripItem> needImage = new List<ToolStripItem>(), needWrite = new List<ToolStripItem>(), needSel = new List<ToolStripItem>(), needOne = new List<ToolStripItem>();
    int sortCol = 0; bool sortDesc; bool dragging; readonly string temp = Path.Combine(Path.GetTempPath(), "HPITool-" + Process.GetCurrentProcess().Id); int tempNo;
    readonly float dpi;
    const string FILTER = "Images des HP 64100A|*.hpi;*.img;*.imd;*.d88;*.td0|Alle Dateien|*.*", SAVEFILTER = "HPDrive/HPDISK (*.hpi)|*.hpi|Rohes Image (*.img)|*.img|ImageDisk (*.imd)|*.imd|D88 für MAME (*.d88)|*.d88";

    public MainForm() {
        using (Graphics g = CreateGraphics()) dpi = g.DpiX / 96f; Font = SystemFonts.MessageBoxFont; Text = "HPITool"; ClientSize = new Size(S(860), S(540)); MinimumSize = new Size(S(560), S(320)); KeyPreview = true; AllowDrop = true; StartPosition = FormStartPosition.WindowsDefaultLocation;
        Bitmap ico = Glyph("app", 32); Icon = Icon.FromHandle(ico.GetHicon()); icons.ColorDepth = ColorDepth.Depth32Bit; icons.ImageSize = new Size(S(16), S(16)); list.SmallImageList = icons;
        BuildMenu(); BuildBar();
        Panel top = new Panel(); top.Dock = DockStyle.Top; top.Height = S(28); up.Image = Glyph("up", S(16)); up.FlatStyle = FlatStyle.Flat; up.FlatAppearance.BorderSize = 0; up.SetBounds(S(2), S(1), S(26), S(25)); up.TabStop = false; up.Click += delegate { Up(); };
        addr.SetBounds(S(32), S(3), top.Width - S(36), S(22)); addr.Anchor = AnchorStyles.Left | AnchorStyles.Right | AnchorStyles.Top; addr.KeyDown += AddrKey; top.Controls.Add(up); top.Controls.Add(addr);
        list.Dock = DockStyle.Fill; list.View = View.Details; list.FullRowSelect = true; list.HideSelection = false; list.LabelEdit = true; list.AllowDrop = true; list.BorderStyle = BorderStyle.None; list.ContextMenuStrip = ctx;
        Columns(false); list.DoubleClick += delegate { OpenSel(); }; list.SelectedIndexChanged += delegate { UpdateState(); }; list.ColumnClick += delegate(object o, ColumnClickEventArgs e) { sortDesc = e.Column == sortCol && !sortDesc; sortCol = e.Column; Fill(null); };
        list.BeforeLabelEdit += delegate(object o, LabelEditEventArgs e) { if (!Writable) e.CancelEdit = true; }; list.AfterLabelEdit += Renamed;
        list.ItemDrag += DragOut; list.DragEnter += Over; list.DragOver += Over; list.DragDrop += Dropped; DragEnter += Over; DragOver += Over; DragDrop += Dropped;
        hint.Dock = DockStyle.Fill; hint.TextAlign = ContentAlignment.MiddleCenter; hint.ForeColor = SystemColors.GrayText; hint.BackColor = SystemColors.Window; hint.Text = "Image hierher ziehen oder mit \"Öffnen\" auswählen\n\n.hpi   .img   .imd   .d88   .td0";
        s1.TextAlign = ContentAlignment.MiddleLeft; s1.Spring = true; s2.BorderSides = s3.BorderSides = ToolStripStatusLabelBorderSides.Left; status.Items.AddRange(new ToolStripItem[] { s1, s2, s3 });
        Panel mid = new Panel(); mid.Dock = DockStyle.Fill; mid.Controls.Add(hint); mid.Controls.Add(list); Controls.Add(mid); Controls.Add(top); Controls.Add(bar); Controls.Add(menu); Controls.Add(status); MainMenuStrip = menu; Refill();
        FormClosed += delegate { try { if (Directory.Exists(temp)) Directory.Delete(temp, true); } catch (IOException) { } catch (UnauthorizedAccessException) { } };
    }
    int S(int x) { return (int)Math.Round(x * dpi); }
    bool Writable { get { return fs is FatFs && fs.ReadOnlyReason == null; } }
    FatFs Fat { get { return (FatFs)fs; } }

    // ---- Menü und Werkzeugleiste
    ToolStripMenuItem Item(ToolStripMenuItem m, string text, Keys k, string keyText, Action a, params List<ToolStripItem>[] need) {
        ToolStripMenuItem i = new ToolStripMenuItem(text); if (k != Keys.None) i.ShortcutKeys = k; if (keyText != null) i.ShortcutKeyDisplayString = keyText; i.Click += delegate { a(); }; if (m != null) m.DropDownItems.Add(i); foreach (List<ToolStripItem> n in need) n.Add(i); return i;
    }
    void BuildMenu() {
        ToolStripMenuItem f = new ToolStripMenuItem("&Datei"), b = new ToolStripMenuItem("&Bearbeiten"), x = new ToolStripMenuItem("E&xtras"), h = new ToolStripMenuItem("&Hilfe"); menu.Items.AddRange(new ToolStripItem[] { f, b, x, h });
        Item(f, "&Neues Image ...", Keys.Control | Keys.N, null, NewImage); Item(f, "Ö&ffnen ...", Keys.Control | Keys.O, null, OpenDialog); recent = new ToolStripMenuItem("&Zuletzt geöffnet"); f.DropDownItems.Add(recent); f.DropDownOpening += delegate { FillRecent(); }; recent.DropDownItems.Add("-");
        Item(f, "&Umwandeln / Kopie speichern ...", Keys.Control | Keys.S, null, Convert_, needImage); f.DropDownItems.Add(new ToolStripSeparator()); Item(f, "&Beenden", Keys.None, "Alt+F4", Close);
        Item(b, "Dateien &hinzufügen ...", Keys.None, "Einfg", AddDialog, needWrite); Item(b, "&Ordner hinzufügen ...", Keys.None, null, AddFolderDialog, needWrite); Item(b, "&Entpacken ...", Keys.F5, null, ExtractDialog, needImage); Item(b, "&Verschieben ...", Keys.F6, null, MoveDialog, needWrite, needSel); Item(b, "&Umbenennen", Keys.F2, null, Rename, needWrite, needOne); Item(b, "&Löschen", Keys.None, "Entf", DeleteSel, needWrite, needSel);
        Item(b, "&Neuer Ordner ...", Keys.F7, null, NewFolder, needWrite); b.DropDownItems.Add(new ToolStripSeparator()); Item(b, "&Alles markieren", Keys.None, "Strg+A", SelectAll, needImage);
        Item(x, "Image &prüfen", Keys.None, null, Check, needImage); Item(x, "&Informationen", Keys.None, "Alt+Eingabe", Info, needImage); x.DropDownItems.Add(new ToolStripSeparator());
        miBackup = Item(x, "Vor der ersten Änderung &Sicherung (.bak) anlegen", Keys.None, null, delegate { DiskImage.Backup = miBackup.Checked; SaveCfg(); }); miBackup.CheckOnClick = true; miBackup.Checked = true; miText = Item(x, "HP-Quelltexte als PC-&Text entpacken", Keys.None, null, delegate { if (fs != null) fs.TextMode = miText.Checked; SaveCfg(); }); miText.CheckOnClick = true; miText.Checked = true;
        Item(h, "&Über HPITool", Keys.None, null, delegate { MessageBox.Show(this, "HPITool 1.0\n\nBearbeitet Images von HP 7945, HP 9895A und 5¼\"-Disketten mit DOS/64 für den HP 64100A.\nLiest Datenträger des originalen HP-64000-Systems.\n\nAnleitung: LIESMICH.md", "HPITool", MessageBoxButtons.OK, MessageBoxIcon.Information); });
        ToolStripMenuItem c;
        c = Item(null, "Ö&ffnen", Keys.None, "Eingabe", OpenSel, needSel); c.Font = new Font(c.Font, FontStyle.Bold); ctx.Items.Add(c); ctx.Items.Add(Item(null, "Be&arbeiten", Keys.None, "F4", EditSel, needWrite, needOne)); ctx.Items.Add(new ToolStripSeparator()); ctx.Items.Add(Item(null, "&Entpacken ...", Keys.None, "F5", ExtractDialog, needSel)); ctx.Items.Add(Item(null, "&Verschieben ...", Keys.None, "F6", MoveDialog, needWrite, needSel));
        ctx.Items.Add(Item(null, "&Umbenennen", Keys.None, "F2", Rename, needWrite, needOne)); ctx.Items.Add(Item(null, "&Löschen", Keys.None, "Entf", DeleteSel, needWrite, needSel)); ctx.Items.Add(new ToolStripSeparator()); ctx.Items.Add(Item(null, "&Schreibschutz umschalten", Keys.None, null, ToggleLock, needWrite, needSel)); ctx.Items.Add(Item(null, "&Neuer Ordner ...", Keys.None, "F7", NewFolder, needWrite));
        ctx.Opening += delegate(object o, System.ComponentModel.CancelEventArgs e) { if (fs == null) e.Cancel = true; else UpdateState(); }; LoadCfg();
    }
    void Btn(string text, string glyph, string tip, Action a, params List<ToolStripItem>[] need) { ToolStripButton b = new ToolStripButton(text, Glyph(glyph, S(32))); b.TextImageRelation = TextImageRelation.ImageAboveText; b.ToolTipText = tip; b.AutoSize = false; b.Size = new Size(S(78), S(56)); b.Click += delegate { a(); }; bar.Items.Add(b); foreach (List<ToolStripItem> n in need) n.Add(b); }
    void BuildBar() {
        bar.GripStyle = ToolStripGripStyle.Hidden; bar.ImageScalingSize = new Size(S(32), S(32)); bar.RenderMode = ToolStripRenderMode.System; bar.Padding = new Padding(S(4), S(2), 0, S(2));
        Btn("Öffnen", "open", "Image öffnen (Strg+O)", OpenDialog); Btn("Neu", "new", "Neues Image anlegen (Strg+N)", NewImage); bar.Items.Add(new ToolStripSeparator());
        Btn("Hinzufügen", "add", "Dateien vom PC hinzufügen (Einfg)", AddDialog, needWrite); Btn("Entpacken", "extract", "Auf den PC kopieren (F5)", ExtractDialog, needImage); Btn("Verschieben", "move", "In einen anderen Ordner verschieben (F6)", MoveDialog, needWrite, needSel); Btn("Löschen", "del", "Löschen (Entf)", DeleteSel, needWrite, needSel); Btn("Neuer Ordner", "folder", "Ordner anlegen (F7)", NewFolder, needWrite); bar.Items.Add(new ToolStripSeparator());
        Btn("Prüfen", "check", "Dateisystem prüfen", Check, needImage); Btn("Info", "info", "Informationen zum Image", Info, needImage);
    }
    static Bitmap Glyph(string k, int n) {
        Bitmap b = new Bitmap(n, n); using (Graphics g = Graphics.FromImage(b)) {
            g.SmoothingMode = SmoothingMode.AntiAlias; g.ScaleTransform(n / 32f, n / 32f); Color green = Color.FromArgb(40, 160, 60), blue = Color.FromArgb(40, 100, 200), red = Color.FromArgb(205, 45, 45), gold = Color.FromArgb(240, 190, 70), grey = Color.FromArgb(90, 95, 105);
            Action<Color, float, PointF[]> line = delegate(Color c, float w, PointF[] p) { using (Pen q = new Pen(c, w)) { q.LineJoin = LineJoin.Round; q.StartCap = q.EndCap = LineCap.Round; g.DrawLines(q, p); } };
            Action<Color, PointF[]> poly = delegate(Color c, PointF[] p) { using (Brush q = new SolidBrush(c)) g.FillPolygon(q, p); }; Action folder = delegate { poly(Color.FromArgb(205, 150, 40), P(3, 7, 12, 7, 15, 10, 29, 10, 29, 26, 3, 26)); poly(gold, P(3, 12, 29, 12, 29, 27, 3, 27)); };
            Action disk = delegate { using (Brush q = new SolidBrush(grey)) g.FillRectangle(q, 4, 8, 24, 17); using (Brush q = new SolidBrush(Color.FromArgb(215, 220, 228))) g.FillRectangle(q, 7, 11, 18, 5); using (Brush q = new SolidBrush(Color.FromArgb(110, 230, 120))) g.FillEllipse(q, 21, 19, 4, 4); };
            if (k == "add") { poly(green, P(12, 4, 20, 4, 20, 12, 28, 12, 28, 20, 20, 20, 20, 28, 12, 28, 12, 20, 4, 20, 4, 12, 12, 12)); }
            else if (k == "extract") { poly(blue, P(4, 12, 28, 12, 28, 20, 4, 20)); }
            else if (k == "move") { poly(blue, P(3, 12, 17, 12, 17, 5, 29, 16, 17, 27, 17, 20, 3, 20)); }
            else if (k == "del") { line(red, 6, P(7, 7, 25, 25)); line(red, 6, P(25, 7, 7, 25)); }
            else if (k == "check") { line(green, 5, P(6, 17, 13, 24, 26, 8)); }
            else if (k == "info") { using (Brush q = new SolidBrush(blue)) g.FillEllipse(q, 4, 4, 24, 24); line(Color.White, 4, P(16, 15, 16, 22)); using (Brush q = new SolidBrush(Color.White)) g.FillEllipse(q, 13.8f, 8, 4.4f, 4.4f); }
            else if (k == "folder") { folder(); line(green, 4, P(23, 17, 23, 29)); line(green, 4, P(17, 23, 29, 23)); } else if (k == "dir") folder(); else if (k == "open") { folder(); poly(blue, P(12, 25, 12, 20, 8, 20, 16, 13, 24, 20, 20, 20, 20, 25)); }
            else if (k == "up") { folder(); poly(green, P(16, 4, 25, 14, 19, 14, 19, 23, 13, 23, 13, 14, 7, 14)); } else if (k == "new") { disk(); line(green, 4, P(24, 1.5f + 1, 24, 13)); line(green, 4, P(18.5f, 7.5f, 29.5f, 7.5f)); } else disk();
        } return b;
    }
    static PointF[] P(params float[] v) { PointF[] p = new PointF[v.Length / 2]; for (int i = 0; i < p.Length; i++) p[i] = new PointF(v[i*2], v[i*2+1]); return p; }

    // ---- Symbole der Dateitypen wie im Explorer
    [StructLayout(LayoutKind.Sequential, CharSet = CharSet.Unicode)] struct SHFI { public IntPtr hIcon; public int iIcon; public uint attr; [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 260)] public string name; [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 80)] public string type; }
    [DllImport("shell32.dll", CharSet = CharSet.Unicode)] static extern IntPtr SHGetFileInfo(string p, uint a, ref SHFI i, int n, uint f); [DllImport("user32.dll")] static extern bool DestroyIcon(IntPtr h); [DllImport("user32.dll")] static extern bool SetProcessDPIAware();
    string IconKey(Entry e) {
        string k = e.IsDir ? "<dir>" : Path.GetExtension(e.Name).ToLowerInvariant(); if (fs is HpFs) k = HpFs.IsText(e) ? ".txt" : ".bin"; if (icons.Images.ContainsKey(k)) return k; if (e.IsDir) { icons.Images.Add(k, Glyph("dir", S(16))); return k; }
        SHFI i = new SHFI(); SHGetFileInfo("x" + k, 0x80, ref i, Marshal.SizeOf(typeof(SHFI)), 0x111); if (i.hIcon != IntPtr.Zero) { using (Icon c = Icon.FromHandle(i.hIcon)) icons.Images.Add(k, c.ToBitmap()); DestroyIcon(i.hIcon); } else icons.Images.Add(k, SystemIcons.WinLogo.ToBitmap()); return k;
    }

    // ---- Anzeige
    void Columns(bool hp) {
        list.Columns.Clear(); list.Columns.Add("Name", S(260)); list.Columns.Add("Größe", S(100), HorizontalAlignment.Right); list.Columns.Add("Geändert", S(140)); list.Columns.Add("Typ", S(100)); list.Columns.Add(hp ? "Benutzer" : "Attribute", S(90)); list.LabelEdit = !hp;
    }
    static int Cmp(Entry a, Entry b, int c) { int r = c == 1 ? a.Size.CompareTo(b.Size) : c == 2 ? Nullable.Compare(a.Time, b.Time) : c == 3 ? string.CompareOrdinal(a.Type, b.Type) : c == 4 ? (a.User + (a.Attr & 1)).CompareTo(b.User + (b.Attr & 1)) : 0; return r != 0 ? r : string.Compare(a.Name, b.Name, StringComparison.OrdinalIgnoreCase); }
    void Fill(string select) {
        list.BeginUpdate(); list.Items.Clear();
        try {
            if (fs != null) {
                List<Entry> l = fs.List(dir); l.Sort(delegate(Entry a, Entry b) { if (a.IsDir != b.IsDir) return a.IsDir ? -1 : 1; int r = Cmp(a, b, sortCol); return sortDesc ? -r : r; });
                foreach (Entry e in l) { string n = fs is HpFs ? e.Name.Substring(0, e.Name.IndexOf(':')) : e.Name; ListViewItem i = new ListViewItem(new[] { n, e.IsDir ? "" : e.Size.ToString("N0"), e.Time.HasValue ? e.Time.Value.ToString(fs is HpFs && e.Attr == 1 ? "dd.MM.yyyy" : "dd.MM.yyyy HH:mm") : "", e.Type, fs is HpFs ? e.User : Attr(e) }, IconKey(e)); i.Tag = e; list.Items.Add(i); if (e.Name == select) { i.Selected = true; i.Focused = true; i.EnsureVisible(); } }
            }
        } finally { list.EndUpdate(); }
        UpdateState();
    }
    static string Attr(Entry e) { return ((e.Attr & 1) != 0 ? "R" : "") + ((e.Attr & 2) != 0 ? "H" : "") + ((e.Attr & 4) != 0 ? "S" : "") + ((e.Attr & 32) != 0 ? "A" : ""); }
    void Refill() { hint.Visible = fs == null; list.Visible = fs != null; Text = fs == null ? "HPITool" : Path.GetFileName(fs.Img.Path) + " - HPITool"; addr.Text = fs == null ? "" : fs.Img.Path + "\\" + dir; Fill(null); }
    void UpdateState() {
        foreach (ToolStripItem i in needImage) i.Enabled = fs != null; HashSet<ToolStripItem> w = new HashSet<ToolStripItem>(needWrite); int n = list.SelectedItems.Count; foreach (ToolStripItem i in needWrite) i.Enabled = Writable;
        foreach (ToolStripItem i in needSel) i.Enabled = n > 0 && (Writable || !w.Contains(i)); foreach (ToolStripItem i in needOne) i.Enabled = n == 1 && (Writable || !w.Contains(i)); up.Enabled = fs != null && dir != ""; addr.Enabled = fs != null;
        if (fs == null) { s1.Text = "Kein Image geöffnet"; s2.Text = s3.Text = ""; return; } long z = 0; foreach (Entry e in Sel()) z += e.Size;
        s1.Text = n > 0 ? n + " von " + list.Items.Count + " markiert, " + z.ToString("N0") + " Byte" : list.Items.Count + " Objekte"; s2.Text = Kb(fs.Free) + " frei"; s3.Text = fs.Kind + ", " + fs.Img.Format + (fs.ReadOnlyReason != null ? "  –  nur lesen" : ""); s3.ToolTipText = fs.ReadOnlyReason ?? ""; status.ShowItemToolTips = true;
    }
    static string Kb(long n) { return n >= 10 << 20 ? (n / 1048576.0).ToString("N1") + " MB" : (n / 1024.0).ToString("N0") + " KB"; }
    public List<Entry> Sel() { List<Entry> r = new List<Entry>(); foreach (ListViewItem i in list.SelectedItems) r.Add((Entry)i.Tag); return r; }
    void Up() { if (fs == null || dir == "") return; string n = FileSys.Leaf(dir); dir = FileSys.Parent(dir); Refill(); Fill(n); }
    void SelectAll() { foreach (ListViewItem i in list.Items) i.Selected = true; }
    void AddrKey(object o, KeyEventArgs e) {
        if (e.KeyCode != Keys.Enter || fs == null) return; e.SuppressKeyPress = true; string t = addr.Text.Trim(), p = fs.Img.Path; if (File.Exists(t) && !t.Equals(p, StringComparison.OrdinalIgnoreCase)) { OpenImage(t); return; }
        if (t.StartsWith(p, StringComparison.OrdinalIgnoreCase)) t = t.Substring(p.Length); Try(delegate { t = FileSys.Norm(t); fs.List(t); dir = t.ToUpperInvariant(); }); Refill();
    }
    protected override bool ProcessCmdKey(ref Message m, Keys k) {
        if (list.Focused && !list.IsDisposed && fs != null && !Editing()) {
            if (k == Keys.Enter) { OpenSel(); return true; } if (k == Keys.Back) { Up(); return true; } if (k == (Keys.Control | Keys.A)) { SelectAll(); return true; } if (k == (Keys.Alt | Keys.Enter)) { Info(); return true; }
            if (Writable) { if (k == Keys.Delete) { DeleteSel(); return true; } if (k == Keys.Insert) { AddDialog(); return true; } if (k == Keys.F4) { EditSel(); return true; } }
        } return base.ProcessCmdKey(ref m, k);
    }
    [DllImport("user32.dll")] static extern IntPtr SendMessage(IntPtr h, int m, IntPtr w, IntPtr l);
    bool Editing() { return SendMessage(list.Handle, 0x1018, IntPtr.Zero, IntPtr.Zero) != IntPtr.Zero; }     // LVM_GETEDITCONTROL

    // ---- Hilfen
    bool Try(Action a) {
        Cursor = Cursors.WaitCursor; try { a(); return true; } catch (OperationCanceledException) { return false; }
        catch (Exception e) { if (!(e is ImgErr || e is IOException || e is UnauthorizedAccessException || e is System.ComponentModel.Win32Exception)) throw; Cursor = Cursors.Default; MessageBox.Show(this, e.Message, "HPITool", MessageBoxButtons.OK, MessageBoxIcon.Warning); return false; }
        finally { Cursor = Cursors.Default; }
    }
    bool Ask(string t) { return MessageBox.Show(this, t, "HPITool", MessageBoxButtons.OKCancel, MessageBoxIcon.Question, MessageBoxDefaultButton.Button2) == DialogResult.OK; }
    // Rückfrage beim Überschreiben: Ja, Ja für alle, Nein, Nein für alle, Abbrechen
    Func<string, bool> Asker() {
        int all = 0; return delegate(string p) {
            if (all != 0) return all > 0; using (Form f = Dlg("Datei ersetzen?", 420, 130)) {
                Label l = new Label(); l.Text = p + "\n\ngibt es schon. Ersetzen?"; l.SetBounds(S(14), S(14), S(392), S(66)); f.Controls.Add(l); int x = S(10); string[] t = { "&Ja", "Ja, a&lle", "&Nein", "Nein, all&e", "Abbrechen" }; int r = 4;
                for (int i = 0; i < 5; i++) { int k = i; Button b = new Button(); b.Text = t[i]; b.SetBounds(x, S(92), S(76), S(26)); x += S(80); b.Click += delegate { r = k; f.DialogResult = DialogResult.OK; }; f.Controls.Add(b); if (i == 4) f.CancelButton = b; }
                f.ShowDialog(this); if (r == 4) throw new OperationCanceledException(); if (r == 1) all = 1; if (r == 3) all = -1; return r < 2;
            }
        };
    }
    Form Dlg(string title, int w, int h) { Form f = new Form(); f.Text = title; f.Font = Font; f.ClientSize = new Size(S(w), S(h)); f.FormBorderStyle = FormBorderStyle.FixedDialog; f.MaximizeBox = f.MinimizeBox = false; f.ShowInTaskbar = false; f.StartPosition = FormStartPosition.CenterParent; return f; }
    void OkCancel(Form f, int w, int h) { Button o = new Button(), c = new Button(); o.Text = "OK"; c.Text = "Abbrechen"; o.DialogResult = DialogResult.OK; c.DialogResult = DialogResult.Cancel; o.SetBounds(S(w - 186), S(h - 36), S(84), S(26)); c.SetBounds(S(w - 96), S(h - 36), S(84), S(26)); f.Controls.Add(o); f.Controls.Add(c); f.AcceptButton = o; f.CancelButton = c; }
    string Prompt(string title, string label, string val) {
        using (Form f = Dlg(title, 380, 110)) { Label l = new Label(); l.Text = label; l.SetBounds(S(12), S(12), S(356), S(20)); TextBox t = new TextBox(); t.Text = val; t.SetBounds(S(12), S(36), S(356), S(24)); f.Controls.Add(l); f.Controls.Add(t); OkCancel(f, 380, 110); return f.ShowDialog(this) == DialogResult.OK ? t.Text.Trim() : null; }
    }
    string ChooseFolder(string title) {
        using (Form f = Dlg(title, 380, 380)) {
            TreeView t = new TreeView(); t.SetBounds(S(12), S(12), S(356), S(318)); t.HideSelection = false; ImageList il = new ImageList(); il.ColorDepth = ColorDepth.Depth32Bit; il.ImageSize = icons.ImageSize; il.Images.Add(Glyph("dir", S(16))); t.ImageList = il; TreeNode r = t.Nodes.Add(Path.GetFileName(fs.Img.Path)); r.Tag = ""; Nodes(r); r.ExpandAll(); t.SelectedNode = r; f.Controls.Add(t); OkCancel(f, 380, 380);
            return f.ShowDialog(this) == DialogResult.OK && t.SelectedNode != null ? (string)t.SelectedNode.Tag : null;
        }
    }
    void Nodes(TreeNode n) { foreach (Entry e in fs.List((string)n.Tag)) if (e.IsDir) { TreeNode c = n.Nodes.Add(e.Name); c.Tag = e.FullPath; Nodes(c); } }

    // ---- Image
    public void OpenImage(string p) {
        FileSys n = null; if (!Try(delegate { n = FileSys.Open(p); })) return; fs = n; fs.TextMode = miText.Checked; dir = ""; icons.Images.Clear(); Columns(fs is HpFs); sortCol = 0; sortDesc = false; Refill(); AddRecent(fs.Img.Path); if (list.CanFocus) list.Focus();
        if (fs is FatFs && fs.ReadOnlyReason != null && fs.Img.Format != "TD0") MessageBox.Show(this, "Das Image wird nur zum Lesen geöffnet:\n" + fs.ReadOnlyReason, "HPITool", MessageBoxButtons.OK, MessageBoxIcon.Warning);
    }
    void OpenDialog() { using (OpenFileDialog d = new OpenFileDialog()) { d.Filter = FILTER; if (d.ShowDialog(this) == DialogResult.OK) OpenImage(d.FileName); } }
    void NewImage() {
        using (Form f = Dlg("Neues Image", 460, 200)) {
            string[] kinds = { "hd", "fd", "fd8" }; ComboBox k = new ComboBox(); k.DropDownStyle = ComboBoxStyle.DropDownList; k.Items.AddRange(new object[] { "Festplatte HP 7945 (55 MB, .hpi)", "5¼\"-Diskette, internes Laufwerk (280 KB, .img .imd .d88)", "8\"-Diskette HP 9895A (1,2 MB, .hpi)" }); k.SelectedIndex = 0; k.SetBounds(S(12), S(14), S(436), S(24));
            CheckBox b = new CheckBox(); b.Text = "Startfähig: DOS/64-System aus diesem Image übernehmen"; b.SetBounds(S(12), S(52), S(436), S(24)); TextBox t = new TextBox(); t.SetBounds(S(30), S(80), S(330), S(24)); t.Enabled = false; Button q = new Button(); q.Text = "Wählen ..."; q.Enabled = false; q.SetBounds(S(366), S(79), S(82), S(26)); if (fs is FatFs && Fat.Bootable) t.Text = fs.Img.Path;
            Label l = new Label(); l.Text = "Übernommen wird nur das System. Programme (Ordner BIN)\ndanach per Hinzufügen kopieren."; l.ForeColor = SystemColors.GrayText; l.SetBounds(S(28), S(110), S(424), S(48));
            b.CheckedChanged += delegate { t.Enabled = q.Enabled = b.Checked; }; q.Click += delegate { using (OpenFileDialog d = new OpenFileDialog()) { d.Filter = FILTER; if (d.ShowDialog(f) == DialogResult.OK) t.Text = d.FileName; } }; f.Controls.AddRange(new Control[] { k, b, t, q, l }); OkCancel(f, 460, 200); if (f.ShowDialog(this) != DialogResult.OK) return;
            using (SaveFileDialog d = new SaveFileDialog()) {
                d.Filter = k.SelectedIndex == 1 ? "Rohes Image (*.img)|*.img|ImageDisk (*.imd)|*.imd|D88 für MAME (*.d88)|*.d88" : "HPDrive/HPDISK (*.hpi)|*.hpi"; if (d.ShowDialog(this) != DialogResult.OK) return; if (Same(d.FileName)) return;
                if (Try(delegate { FatFs s = null; if (b.Checked) { s = FileSys.Open(t.Text) as FatFs; if (s == null) throw new ImgErr("Die Vorlage ist kein DOS/64-Image."); } DiskImage.Export(FatFs.Create(kinds[k.SelectedIndex], s), d.FileName); })) OpenImage(d.FileName);
            }
        }
    }
    bool Same(string p) { if (fs == null || !Path.GetFullPath(p).Equals(fs.Img.Path, StringComparison.OrdinalIgnoreCase)) return false; MessageBox.Show(this, "Das ist das gerade geöffnete Image. Bitte einen anderen Namen wählen.", "HPITool"); return true; }
    void Convert_() { using (SaveFileDialog d = new SaveFileDialog()) { d.Filter = SAVEFILTER; bool f = fs.Img.Data.Length == DiskImage.FD; d.FilterIndex = f ? 2 : 1; d.FileName = Path.GetFileNameWithoutExtension(fs.Img.Path) + (f ? ".img" : "-kopie.hpi"); d.InitialDirectory = Path.GetDirectoryName(fs.Img.Path); if (d.ShowDialog(this) == DialogResult.OK && !Same(d.FileName)) Try(delegate { DiskImage.Export(fs.Img.Data, d.FileName); }); } }
    void Check() { List<string> e = fs.Check(); if (e.Count > 25) { int n = e.Count - 25; e.RemoveRange(25, n); e.Add("... und " + n + " weitere"); } MessageBox.Show(this, e.Count == 0 ? "Das Dateisystem ist in Ordnung." : string.Join("\n", e.ToArray()), "Prüfung", MessageBoxButtons.OK, e.Count == 0 ? MessageBoxIcon.Information : MessageBoxIcon.Warning); }
    void Info() {
        int nf = 0, nd = 0; long z = 0; Try(delegate { Tally("", ref nf, ref nd, ref z); }); MessageBox.Show(this, "Datei:\t\t" + fs.Img.Path + "\nContainer:\t" + (fs.Img.Format == "RAW" ? "roh" : fs.Img.Format) + ", " + fs.Img.Data.Length.ToString("N0") + " Byte Inhalt\nDateisystem:\t" + fs.Kind + "\nStartfähig:\t" + (fs is FatFs ? Fat.Bootable ? "ja, DOS/64" : "nein" : "unbekannt")
            + "\nInhalt:\t\t" + nf + " Dateien, " + nd + " Ordner, " + z.ToString("N0") + " Byte\nFrei:\t\t" + fs.Free.ToString("N0") + " von " + fs.Total.ToString("N0") + " Byte\nSchreiben:\t" + (fs.ReadOnlyReason ?? "möglich") + (fs.Img.Comment != "" ? "\n\n" + fs.Img.Comment : ""), "Informationen", MessageBoxButtons.OK, MessageBoxIcon.Information);
    }
    void Tally(string p, ref int nf, ref int nd, ref long z) { foreach (Entry e in fs.List(p)) if (e.IsDir) { nd++; Tally(e.FullPath, ref nf, ref nd, ref z); } else { nf++; z += e.Size; } }

    // ---- Einstellungen: zuletzt geöffnete Images, Schalter
    static readonly string CFG = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.ApplicationData), "HPITool", "settings.txt"); readonly List<string> last = new List<string>();
    void LoadCfg() { try { if (!File.Exists(CFG)) return; foreach (string s in File.ReadAllLines(CFG)) if (s == "nobak") miBackup.Checked = DiskImage.Backup = false; else if (s == "raw") miText.Checked = false; else if (s != "") last.Add(s); } catch (IOException) { } catch (UnauthorizedAccessException) { } }
    public static bool NoCfg; void SaveCfg() { if (NoCfg) return; try { Directory.CreateDirectory(Path.GetDirectoryName(CFG)); List<string> l = new List<string>(); if (!miBackup.Checked) l.Add("nobak"); if (!miText.Checked) l.Add("raw"); l.AddRange(last); File.WriteAllLines(CFG, l.ToArray()); } catch (IOException) { } catch (UnauthorizedAccessException) { } }
    void AddRecent(string p) { last.RemoveAll(delegate(string s) { return s.Equals(p, StringComparison.OrdinalIgnoreCase); }); last.Insert(0, p); if (last.Count > 10) last.RemoveAt(10); SaveCfg(); }
    void FillRecent() { recent.DropDownItems.Clear(); foreach (string s in last) { string p = s; recent.DropDownItems.Add(p.Replace("&", "&&"), null, delegate { OpenImage(p); }); } recent.Enabled = last.Count > 0; }

    // ---- Dateien
    public void AddFiles(string[] files, string to) {
        List<string> ren = new List<string>(); Func<string, bool> ask = Asker(); int n = 0;
        if (Try(delegate { Fat.Change(delegate { foreach (string f in files) { if (Path.GetFullPath(f).Equals(fs.Img.Path, StringComparison.OrdinalIgnoreCase)) throw new ImgErr("Das Image kann nicht in sich selbst gelegt werden."); n += Fat.AddFromPc(f, to, ask, ren); } }); }) && ren.Count > 0) {
            int m = ren.Count; if (m > 20) { ren.RemoveRange(20, m - 20); ren.Add("..."); } MessageBox.Show(this, "DOS/64 kennt nur Namen mit 8 + 3 Zeichen. Geändert wurden:\n\n" + string.Join("\n", ren.ToArray()), "HPITool", MessageBoxButtons.OK, MessageBoxIcon.Information);
        } Fill(null); if (n > 0) s1.Text = n + " Datei(en) hinzugefügt";
    }
    void AddDialog() { using (OpenFileDialog d = new OpenFileDialog()) { d.Multiselect = true; d.Title = "Dateien hinzufügen"; d.Filter = "Alle Dateien|*.*"; if (d.ShowDialog(this) == DialogResult.OK) AddFiles(d.FileNames, dir); } }
    void AddFolderDialog() { using (FolderBrowserDialog d = new FolderBrowserDialog()) { d.Description = "Ordner samt Inhalt hinzufügen"; if (d.ShowDialog(this) == DialogResult.OK) AddFiles(new[] { d.SelectedPath }, dir); } }
    void ExtractDialog() { using (FolderBrowserDialog d = new FolderBrowserDialog()) { d.Description = list.SelectedItems.Count > 0 ? "Markierte Dateien entpacken nach:" : "Alles in diesem Ordner entpacken nach:"; d.SelectedPath = Path.GetDirectoryName(fs.Img.Path); if (d.ShowDialog(this) == DialogResult.OK) ExtractTo(d.SelectedPath); } }
    public void ExtractTo(string target) { int n = 0; List<Entry> l = Sel(); if (l.Count == 0) l = fs.List(dir); Func<string, bool> ask = Asker(); if (Try(delegate { foreach (Entry e in l) n += fs.Extract(e, target, ask); })) s1.Text = n + " Datei(en) entpackt nach " + target; }
    public void MoveTo(List<Entry> l, string to) { Func<string, bool> ask = Asker(); Try(delegate { Fat.Change(delegate { foreach (Entry e in l) { Entry z = fs.Find(to + "\\" + e.Name); bool over = false; if (z != null && !z.IsDir && !e.IsDir && z.Off != e.Off) { if (!ask(z.FullPath)) continue; over = true; } Fat.Move(e.FullPath, to, e.Name, over); } }); }); Fill(null); }
    void MoveDialog() { List<Entry> l = Sel(); if (l.Count == 0) return; string t = ChooseFolder("Verschieben nach"); if (t != null) MoveTo(l, t); }
    void Rename() { if (list.SelectedItems.Count == 1) list.SelectedItems[0].BeginEdit(); }
    void Renamed(object o, LabelEditEventArgs e) {
        e.CancelEdit = true; if (e.Label == null) return; Entry x = (Entry)list.Items[e.Item].Tag; string n = e.Label.Trim().ToUpperInvariant(); if (n == x.Name) return; BeginInvoke(new Action(delegate { Try(delegate { Fat.Move(x.FullPath, x.Dir, n, false); }); Fill(n); }));
    }
    public void DeleteEntries(List<Entry> l, bool force) { Try(delegate { Fat.Change(delegate { foreach (Entry e in l) Fat.Delete(e.FullPath, force); }); }); Fill(null); }
    bool AnyLocked(IEnumerable<Entry> l) { foreach (Entry e in l) if (e.Locked || e.IsDir && AnyLocked(fs.List(e.FullPath))) return true; return false; }
    void DeleteSel() {
        List<Entry> l = Sel(); if (l.Count == 0) return; bool lk = AnyLocked(l); string w = l.Count == 1 ? (l[0].IsDir ? "Den Ordner " + l[0].FullPath + " samt Inhalt" : l[0].FullPath) : "Die " + l.Count + " markierten Objekte";
        if (Ask(w + " aus dem Image löschen?" + (lk ? "\n\nDarunter sind schreibgeschützte Dateien (Attribut R)." : ""))) DeleteEntries(l, lk);
    }
    void NewFolder() { string n = Prompt("Neuer Ordner", "Name des Ordners (höchstens 8 Zeichen):", "NEU"); if (string.IsNullOrEmpty(n)) return; n = n.ToUpperInvariant(); Try(delegate { if (n.IndexOfAny(new[] { '\\', '/' }) >= 0) throw new ImgErr("Bitte nur einen Namen ohne \\ eingeben."); Fat.MkDir(dir + "\\" + n); }); Fill(n); }
    void ToggleLock() { List<Entry> l = Sel(); Try(delegate { Fat.Change(delegate { foreach (Entry e in l) if (!e.IsDir) Fat.SetLocked(e.FullPath, !e.Locked); }); }); Fill(null); }

    // ---- Ansehen und Bearbeiten über eine Kopie im Temp-Ordner
    string TempDir() { string t = Path.Combine(temp, (++tempNo).ToString()); Directory.CreateDirectory(t); return t; }
    static readonly HashSet<string> TEXT = new HashSet<string>(new[] { "TXT", "BAT", "BAS", "C", "H", "ASM", "INI", "LOG", "MD", "CSV" });
    void OpenSel() {
        List<Entry> l = Sel(); if (l.Count != 1) return; Entry e = l[0]; if (e.IsDir) { dir = e.FullPath; Refill(); if (list.Items.Count > 0) list.Items[0].Focused = true; return; }
        if (TEXT.Contains(e.Type) || fs is HpFs && HpFs.IsText(e) && fs.TextMode) { if (Writable) EditSel(); else Notepad(e, false); return; }
        Try(delegate { byte[] b = fs.Read(e); Hex(e.Name, b); });
    }
    void Hex(string name, byte[] b) {
        StringBuilder s = new StringBuilder(); int n = Math.Min(b.Length, 65536); for (int i = 0; i < n; i += 16) { s.Append(i.ToString("X6")).Append("  "); for (int k = 0; k < 16; k++) s.Append(i + k < n ? b[i+k].ToString("X2") + " " : "   "); s.Append(' '); for (int k = 0; k < 16 && i + k < n; k++) s.Append(b[i+k] >= 32 && b[i+k] < 127 ? (char)b[i+k] : '.'); s.Append("\r\n"); }
        if (n < b.Length) s.Append("... gekürzt, die Datei hat " + b.Length + " Byte"); Form f = new Form(); f.Text = name; f.Icon = Icon; f.ClientSize = new Size(S(640), S(480)); f.StartPosition = FormStartPosition.CenterParent; TextBox t = new TextBox(); t.Multiline = t.ReadOnly = true; t.ScrollBars = ScrollBars.Both; t.WordWrap = false; t.MaxLength = 0; t.Dock = DockStyle.Fill; t.Font = new Font("Consolas", 10); t.BackColor = SystemColors.Window; t.Text = s.ToString(); t.Select(0, 0); f.Controls.Add(t); f.KeyPreview = true; f.KeyDown += delegate(object o, KeyEventArgs k) { if (k.KeyCode == Keys.Escape) f.Close(); }; f.Show(this);
    }
    void EditSel() { List<Entry> l = Sel(); if (l.Count == 1 && !l[0].IsDir) Notepad(l[0], true); }
    void Notepad(Entry e, bool write) {
        Try(delegate {
            string t = TempDir(); fs.Extract(e, t, null); string f = Path.Combine(t, e.ExportName ?? e.Name); FileSys at = fs; byte[] old = File.ReadAllBytes(f); if (!write) File.SetAttributes(f, FileAttributes.Normal);
            Process p = new Process(); p.StartInfo = new ProcessStartInfo("notepad.exe", "\"" + f + "\""); p.StartInfo.UseShellExecute = false; p.EnableRaisingEvents = write; p.SynchronizingObject = this; p.Exited += delegate { EditDone(at, e, f, old); }; p.Start();
        });
    }
    // Der Editor von Windows 11 kann sich in ein schon offenes Fenster einklinken und sofort beenden: deshalb zusätzlich beim Zurückkehren ins Fenster prüfen
    class Open_ { public FileSys fs; public Entry e; public string f; public byte[] old; } readonly List<Open_> edits = new List<Open_>(); bool asking;
    void EditDone(FileSys at, Entry e, string f, byte[] old) { Open_ x = new Open_(); x.fs = at; x.e = e; x.f = f; x.old = old; edits.Add(x); Pending(); }
    protected override void OnActivated(EventArgs a) { base.OnActivated(a); if (edits.Count > 0) BeginInvoke(new Action(Pending)); }
    void Pending() {
        if (asking) return; asking = true; try {
            foreach (Open_ x in new List<Open_>(edits)) {
                byte[] b; try { if (!File.Exists(x.f)) { edits.Remove(x); continue; } b = File.ReadAllBytes(x.f); } catch (IOException) { continue; } if (Eq(b, x.old)) continue; x.old = b;
                if (x.fs != fs) { MessageBox.Show(this, x.e.FullPath + " wurde geändert, aber das Image ist nicht mehr geöffnet. Die geänderte Datei liegt noch hier, bis HPITool beendet wird:\n" + x.f, "HPITool"); continue; }
                if (MessageBox.Show(this, x.e.FullPath + " wurde geändert. Im Image aktualisieren?", "HPITool", MessageBoxButtons.YesNo, MessageBoxIcon.Question) == DialogResult.Yes) { Try(delegate { Fat.Add(x.e.Dir, x.e.Name, b, DateTime.Now); }); Fill(x.e.Name); }
            }
        } finally { asking = false; }
    }
    static bool Eq(byte[] a, byte[] b) { if (a.Length != b.Length) return false; for (int i = 0; i < a.Length; i++) if (a[i] != b[i]) return false; return true; }

    // ---- Drag & Drop
    void DragOut(object o, ItemDragEventArgs a) {
        List<Entry> l = Sel(); if (l.Count == 0) return; List<string> p = new List<string>(); if (!Try(delegate { string t = TempDir(); foreach (Entry e in l) { fs.Extract(e, t, null); p.Add(Path.Combine(t, e.ExportName ?? e.Name)); } })) return;
        DataObject d = new DataObject(DataFormats.FileDrop, p.ToArray()); dragging = true; try { DoDragDrop(d, DragDropEffects.Copy | DragDropEffects.Move); } finally { dragging = false; }
    }
    string Target(DragEventArgs a) { if (fs == null) return null; Point p = list.PointToClient(new Point(a.X, a.Y)); ListViewItem i = list.GetItemAt(p.X, p.Y); return i != null && ((Entry)i.Tag).IsDir ? ((Entry)i.Tag).FullPath : null; }
    void Over(object o, DragEventArgs a) {
        a.Effect = DragDropEffects.None; if (!a.Data.GetDataPresent(DataFormats.FileDrop)) return; if (dragging) { if (Writable && Target(a) != null) a.Effect = DragDropEffects.Move; return; }
        if (Writable || Images((string[])a.Data.GetData(DataFormats.FileDrop))) a.Effect = DragDropEffects.Copy;
    }
    static bool Images(string[] f) { return f != null && f.Length == 1 && File.Exists(f[0]) && ".hpi.img.imd.d88.td0".Contains(Path.GetExtension(f[0]).ToLowerInvariant()) && Path.GetExtension(f[0]) != ""; }
    void Dropped(object o, DragEventArgs a) {
        string[] f = a.Data.GetData(DataFormats.FileDrop) as string[]; if (f == null) return; string t = Target(a); bool inside = dragging;
        BeginInvoke(new Action(delegate { if (inside) { List<Entry> l = Sel(); if (Writable && t != null && !l.Exists(delegate(Entry e) { return e.FullPath == t; })) MoveTo(l, t); } else { Activate(); if (Images(f)) OpenImage(f[0]); else if (Writable) AddFiles(f, t ?? dir); } }));
    }

    [STAThread] static void Main(string[] a) { SetProcessDPIAware(); Application.EnableVisualStyles(); Application.SetCompatibleTextRenderingDefault(false); MainForm f = new MainForm(); if (a.Length > 0) f.Shown += delegate { f.OpenImage(a[0]); }; Application.Run(f); }
}

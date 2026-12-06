# Feature 454 test harness library (extra test phase): the machine-readable dump of the probe seam
# (wParam 10), the barrier (wParam 11), an independent oracle of the disk (FindFirstFileExW) and the
# invariants of a tree checked against it. Dot-sourced after fix_probe_lib.ps1 by tree454_model.ps1,
# tree454_twinid.ps1 and tree454_soak.ps1. Pure ASCII.

if (-not ('T454' -as [type])) {
    Add-Type -TypeDefinition @'
using System;
using System.Collections.Generic;
using System.IO;
using System.Runtime.InteropServices;
using System.Text;
using Microsoft.Win32.SafeHandles;

public static class T454
{
    [StructLayout(LayoutKind.Sequential, CharSet = CharSet.Unicode, Pack = 4)]
    public struct FD
    {
        public uint Attr; public long C, A, W; public uint SizeHigh, SizeLow, Reserved0, Reserved1;
        [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 260)] public string Name;
        [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 14)] public string Alt;
    }
    [DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true)]
    static extern IntPtr FindFirstFileExW(string name, int level, out FD fd, int op, IntPtr filter, int flags);
    [DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true)]
    static extern bool FindNextFileW(IntPtr h, out FD fd);
    [DllImport("kernel32.dll")] static extern bool FindClose(IntPtr h);
    [DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true)]
    public static extern SafeFileHandle CreateFileW(string name, uint access, uint share, IntPtr sa, uint disp, uint flags, IntPtr tmpl);
    [StructLayout(LayoutKind.Sequential, Pack = 4)]
    struct BHFI { public uint Attr; public long C, A, W; public uint Serial, SizeHigh, SizeLow, Links, IdxHigh, IdxLow; }
    [DllImport("kernel32.dll", SetLastError = true)] static extern bool GetFileInformationByHandle(SafeFileHandle h, out BHFI i);
    [DllImport("user32.dll")] public static extern bool PostMessageW(IntPtr h, uint msg, IntPtr w, IntPtr l);

    public const uint HIDDEN = 2, SYSTEM = 4, DIRECTORY = 16, REPARSE = 0x400;
    public const uint TAG_PLACEHOLDER = 0x80000001;

    public static string Lp(string p) { return p.StartsWith(@"\\?\") ? p : (p.StartsWith(@"\\") ? @"\\?\UNC\" + p.Substring(2) : @"\\?\" + p); }

    public static string FromHex(string h)
    {
        var b = new byte[h.Length / 2];
        for (int i = 0; i < b.Length; i++) b[i] = Convert.ToByte(h.Substring(2 * i, 2), 16);
        return Encoding.UTF8.GetString(b);
    }
    public static string ToHex(string s)
    {
        var sb = new StringBuilder();
        foreach (byte x in Encoding.UTF8.GetBytes(s)) sb.Append(x.ToString("X2"));
        return sb.ToString();
    }
    public static string Esc(string s)
    {
        if (s == null) return "<null>";
        var sb = new StringBuilder();
        foreach (char c in s) { if (c >= 32 && c < 127) sb.Append(c); else sb.AppendFormat("\\u{0:X4}", (int)c); }
        return sb.ToString();
    }

    public class Row
    {
        public int Index; public int Depth; public bool Dir; public string Flags; public string Name;
        public bool F { get { return Flags.IndexOf('F') >= 0; } }
        public bool S { get { return Flags.IndexOf('S') >= 0; } }
        public bool E { get { return Flags.IndexOf('E') >= 0; } }
        public bool U { get { return Flags.IndexOf('U') >= 0; } }
        public bool NoExp { get { return Flags.IndexOf('-') >= 0; } }
        public bool Up { get { return Name == ".."; } }
    }
    public class Dump
    {
        public bool Complete; public string Path = ""; public string Root = "";
        public int FocusRow = -1, Sel, Qf, Tab, Tree, Tmpl, Wanted, Tabs, Qsm, Total, Disk;
        public List<Row> Rows = new List<Row>();
        public HashSet<string> E = new HashSet<string>(StringComparer.Ordinal), T = new HashSet<string>(StringComparer.Ordinal),
            U = new HashSet<string>(StringComparer.Ordinal), C = new HashSet<string>(StringComparer.Ordinal), X = new HashSet<string>(StringComparer.Ordinal);
        public string Mem = ""; public int MemCount = -1;
        public int CrtOk = -1; public long CrtCount, CrtBytes; public int Gdi, User, Handles; public long RefreshCount = -1, RefreshMs = -1; public int Side = -1, Active = -1, TimerPending = -1;
        public string[] Raw = new string[0];
        public string Focused { get { foreach (var r in Rows) if (r.F) return r.Name; return "<none>"; } }
        public Row Find(string name) { foreach (var r in Rows) if (r.Name == name) return r; return null; }
        public List<string> Selected() { var l = new List<string>(); foreach (var r in Rows) if (r.S) l.Add(r.Name); return l; }
        public List<string> Roots()
        {
            var l = new List<string>();
            if (Mem.Length < 1) return l;
            foreach (var rec in Mem.Substring(1).Split('|')) { if (rec.Length == 0) continue; l.Add(rec.Split('\x1F')[0]); }
            return l;
        }
        // rows + E flags + focus (and S) as one comparable text
        // the shape without the links the user expanded (FR-015: never restored) and the rows below them
        public static bool UnderAny(string name, ICollection<string> links)
        {
            foreach (var l in links) if (name.StartsWith(l + "\\", StringComparison.Ordinal)) return true;
            return false;
        }
        public bool FocusInLinks(ICollection<string> links) { foreach (var r in Rows) if (r.F) return UnderAny(r.Name, links); return false; }
        public string ShapeEx(bool withSel, bool withU, bool withFocus, ICollection<string> links)
        {
            var sb = new StringBuilder();
            foreach (var r in Rows)
            {
                if (UnderAny(r.Name, links)) continue;
                bool isLink = links.Contains(r.Name);
                sb.Append(Esc(r.Name)); sb.Append(r.E && !isLink ? "[E]" : ""); if (withFocus) sb.Append(r.F ? "[F]" : "");
                if (withSel) sb.Append(r.S ? "[S]" : "");
                if (withU) sb.Append(r.U ? "[U]" : "");
                sb.Append('\n');
            }
            var e = new List<string>();
            foreach (var k in E) if (!links.Contains(k) && !UnderAny(k, links)) e.Add(Esc(k));
            e.Sort(StringComparer.Ordinal);
            sb.Append("E=" + string.Join("|", e.ToArray()));
            return sb.ToString();
        }
        public string Shape(bool withSel, bool withU, bool withFocus)
        {
            var sb = new StringBuilder();
            foreach (var r in Rows)
            {
                sb.Append(Esc(r.Name)); sb.Append(r.E ? "[E]" : ""); if (withFocus) sb.Append(r.F ? "[F]" : "");
                if (withSel) sb.Append(r.S ? "[S]" : "");
                if (withU) sb.Append(r.U ? "[U]" : "");
                sb.Append('\n');
            }
            var e = new List<string>(E); e.Sort(StringComparer.Ordinal);
            for (int i = 0; i < e.Count; i++) e[i] = Esc(e[i]);
            sb.Append("E=" + string.Join("|", e.ToArray()));
            return sb.ToString();
        }
    }

    public static Dump Parse(string[] lines)
    {
        var d = new Dump(); d.Raw = lines;
        foreach (var l in lines)
        {
            var f = l.Split('\t');
            switch (f[0])
            {
                case "H":
                    d.Path = FromHex(f[1]); d.FocusRow = int.Parse(f[2]); d.Sel = int.Parse(f[3]); d.Qf = int.Parse(f[4]);
                    d.Tab = int.Parse(f[5]); d.Tree = int.Parse(f[6]); d.Tmpl = int.Parse(f[7]); d.Wanted = int.Parse(f[8]);
                    d.Tabs = int.Parse(f[9]); d.Qsm = int.Parse(f[10]); d.Total = int.Parse(f[11]); d.Disk = int.Parse(f[12]);
                    d.Root = f.Length > 13 ? FromHex(f[13]) : "";
                    break;
                case "R":
                    d.Rows.Add(new Row { Index = int.Parse(f[1]), Depth = int.Parse(f[2]), Dir = f[3] == "D", Flags = f[4] == "." ? "" : f[4], Name = FromHex(f[5]) });
                    break;
                case "E": d.E.Add(FromHex(f[1])); break;
                case "T": d.T.Add(FromHex(f[1])); break;
                case "U": d.U.Add(FromHex(f[1])); break;
                case "C": d.C.Add(FromHex(f[1])); break;
                case "X": d.X.Add(FromHex(f[1])); break;
                case "M": d.Mem = FromHex(f[1]); d.MemCount = int.Parse(f[2]); break;
                case "Q": d.CrtOk = int.Parse(f[1]); d.CrtCount = long.Parse(f[2]); d.CrtBytes = long.Parse(f[3]); break;
                case "G": d.Gdi = int.Parse(f[1]); d.User = int.Parse(f[2]); d.Handles = int.Parse(f[3]); break;
                case "P": d.RefreshCount = long.Parse(f[1]); d.RefreshMs = long.Parse(f[2]); if (f.Length > 5) { d.Side = int.Parse(f[3]); d.Active = int.Parse(f[4]); d.TimerPending = int.Parse(f[5]); } break;
                case "END": d.Complete = true; break;
            }
        }
        return d;
    }

    // ---- the oracle -------------------------------------------------------------------------
    public class Entry { public string Name; public bool Dir; public uint Attr; public uint Tag; }
    public static List<Entry> ListRaw(string dir, out int err)
    {
        err = 0;
        var l = new List<Entry>();
        string pat = Lp(dir.TrimEnd('\\')) + @"\*";
        FD fd;
        IntPtr h = FindFirstFileExW(pat, 1, out fd, 0, IntPtr.Zero, 0);
        if (h == new IntPtr(-1)) { err = Marshal.GetLastWin32Error(); if (err == 2 || err == 18) { err = 0; return l; } return null; }
        try
        {
            do
            {
                if (fd.Name == "." || fd.Name == "..") continue;
                l.Add(new Entry { Name = fd.Name, Dir = (fd.Attr & DIRECTORY) != 0, Attr = fd.Attr, Tag = fd.Reserved0 });
            } while (FindNextFileW(h, out fd));
            int e = Marshal.GetLastWin32Error();
            if (e != 18) { err = e; return null; }
        }
        finally { FindClose(h); }
        return l;
    }
    public static bool WildMatch(string mask, string name)
    {
        mask = mask.ToUpperInvariant(); name = name.ToUpperInvariant();
        int m = 0, n = 0, starM = -1, starN = 0;
        while (n < name.Length)
        {
            if (m < mask.Length && (mask[m] == '?' || mask[m] == name[n])) { m++; n++; }
            else if (m < mask.Length && mask[m] == '*') { starM = m++; starN = n; }
            else if (starM >= 0) { m = starM + 1; n = ++starN; }
            else return false;
        }
        while (m < mask.Length && mask[m] == '*') m++;
        return m == mask.Length;
    }
    public class Opts
    {
        public bool HideHidden = true; public string[] Masks = new string[0]; public bool CheckListing = true;
        public bool StrictUnreadable = true; public bool NegHidden = false; public bool NegMask = false;
    }
    public static List<Entry> ListVisible(string dir, Opts o, out int err)
    {
        var raw = ListRaw(dir, out err);
        if (raw == null) return null;
        var l = new List<Entry>();
        foreach (var e in raw)
        {
            bool placeholder = (e.Attr & REPARSE) != 0 && e.Tag == TAG_PLACEHOLDER;
            if (o.HideHidden && !o.NegHidden && !placeholder && (e.Attr & (HIDDEN | SYSTEM)) != 0) continue;
            bool masked = false;
            if (!o.NegMask) foreach (var m in o.Masks) if (m.Length > 0 && WildMatch(m, e.Name)) masked = true;
            if (masked) continue;
            l.Add(e);
        }
        return l;
    }

    public static string Parent(string rel) { int p = rel.LastIndexOf('\\'); return p < 0 ? "" : rel.Substring(0, p); }
    static int Bs(string s) { int n = 0; foreach (char c in s) if (c == '\\') n++; return n; }
    static string Join(string root, string rel) { if (rel.Length == 0) return root; return root.TrimEnd('\\') + "\\" + rel; }

    public static bool IsDriveRoot(string p) { return p.Length <= 3 && p.Length >= 2 && p[1] == ':'; }

    // invariants of a dump against the disk; each violation starts with its id
    public static List<string> Check(Dump d, Opts o)
    {
        var v = new List<string>();
        if (!d.Complete) { v.Add("INCOMPLETE: the dump has no END line"); return v; }
        if (d.CrtOk != 1) v.Add("CRT: _CrtCheckMemory failed");
        if (d.MemCount > 10) v.Add("MEMCOUNT: " + d.MemCount + " roots");
        var roots = d.Roots();
        for (int i = 0; i < roots.Count; i++)
            for (int j = i + 1; j < roots.Count; j++)
            {
                if (roots[i] == roots[j]) v.Add("MEMDUP: exact " + Esc(roots[i]));
                else if (string.Equals(roots[i], roots[j], StringComparison.OrdinalIgnoreCase) && SameFile(roots[i], roots[j]) == 1)
                    v.Add("MEMDUP: same folder " + Esc(roots[i]) + " / " + Esc(roots[j]));
            }
        if (d.Tree != 1) return v;
        if (d.Root != d.Path) v.Add("ROOT: CurrentRoot " + Esc(d.Root) + " != path " + Esc(d.Path));
        var names = new HashSet<string>(StringComparer.Ordinal);
        int focus = 0;
        foreach (var r in d.Rows)
        {
            if (!names.Add(r.Name)) v.Add("DUP: row twice " + Esc(r.Name));
            if (r.F) { focus++; if (r.Index != d.FocusRow) v.Add("FOCUSROW: [F] at " + r.Index + ", header " + d.FocusRow); }
            if (!r.Up && r.Depth != Bs(r.Name)) v.Add("DEPTH: " + Esc(r.Name) + " depth " + r.Depth);
            if (r.E && r.U) v.Add("UNR: [U] and [E] " + Esc(r.Name));
            if (r.E && d.C.Contains(r.Name)) v.Add("CYC: cycle link expanded " + Esc(r.Name));
            if (r.E && !r.Dir) v.Add("EFILE: a file [E] " + Esc(r.Name));
        }
        if (d.Rows.Count > 0 && focus != 1) v.Add("FOCUS: " + focus + " focused rows");
        // ".." first (never elsewhere)
        bool wantUp = !IsDriveRoot(d.Path);
        for (int i = 0; i < d.Rows.Count; i++) if (d.Rows[i].Up && i != 0) v.Add("UPDIR: '..' at row " + i);
        if (d.Qf == 0 && wantUp && (d.Rows.Count == 0 || !d.Rows[0].Up)) v.Add("UPDIR: no '..' at row 0");
        // the structure: each nested row's parent is an expanded folder above it, subtrees contiguous,
        // folders before files among the children of one folder
        var stack = new List<string>();
        var sawFile = new Dictionary<string, bool>(StringComparer.Ordinal);
        foreach (var r in d.Rows)
        {
            if (r.Up) continue;
            string p = Parent(r.Name);
            while (stack.Count > 0 && stack[stack.Count - 1] != p) stack.RemoveAt(stack.Count - 1);
            if (p.Length > 0 && (stack.Count == 0 || stack[stack.Count - 1] != p))
                v.Add("STRUCT: " + Esc(r.Name) + " not below its expanded parent (rows not contiguous or parent collapsed)");
            bool f;
            if (sawFile.TryGetValue(p, out f) && f && r.Dir) v.Add("ORDER: folder " + Esc(r.Name) + " after a file of its folder");
            if (!r.Dir) sawFile[p] = true;
            if (r.Dir && (r.E || d.Qf != 0)) stack.Add(r.Name);
        }
        // the selection: one folder, the count
        if (d.Qf == 0)
        {
            var sel = d.Selected();
            if (sel.Count != d.Sel) v.Add("SELCOUNT: " + sel.Count + " [S] rows, header " + d.Sel);
            var folders = new HashSet<string>(StringComparer.Ordinal);
            foreach (var s in sel) { if (s == "..") v.Add("SELUP: '..' selected"); folders.Add(Parent(s)); }
            if (folders.Count > 1) v.Add("SELFOLDERS: selection in " + folders.Count + " folders");
        }
        foreach (var t in d.T) if (d.E.Contains(t)) v.Add("TE: " + Esc(t) + " in Retry and Expanded");
        if (d.Qf == 0)
        {
            var erows = new HashSet<string>(StringComparer.Ordinal);
            foreach (var r in d.Rows) if (r.E) erows.Add(r.Name);
            foreach (var e in d.E) if (!erows.Contains(e)) v.Add("EKEYS: Expanded key " + Esc(e) + " is no [E] row");
        }
        if (d.Qf == 0 && o.CheckListing)
        {
            var children = new Dictionary<string, HashSet<string>>(StringComparer.Ordinal);
            children[""] = new HashSet<string>(StringComparer.Ordinal);
            foreach (var r in d.Rows) if (r.E) children[r.Name] = new HashSet<string>(StringComparer.Ordinal);
            foreach (var r in d.Rows)
            {
                if (r.Up) continue;
                HashSet<string> set;
                if (children.TryGetValue(Parent(r.Name), out set)) set.Add(r.Name);
            }
            foreach (var kv in children)
            {
                int err;
                var list = ListVisible(Join(d.Path, kv.Key), o, out err);
                if (list == null)
                {
                    if (o.StrictUnreadable) v.Add("ELISTFAIL: " + (kv.Key.Length == 0 ? "<root>" : Esc(kv.Key)) + " is [E] but cannot be listed (" + err + ")");
                    continue;
                }
                var want = new HashSet<string>(StringComparer.Ordinal);
                foreach (var e in list) want.Add(kv.Key.Length == 0 ? e.Name : kv.Key + "\\" + e.Name);
                var missing = new List<string>(); var extra = new List<string>();
                foreach (var w in want) if (!kv.Value.Contains(w)) missing.Add(Esc(w));
                foreach (var h in kv.Value) if (!want.Contains(h)) extra.Add(Esc(h));
                if (missing.Count > 0 || extra.Count > 0)
                    v.Add("LIST: " + (kv.Key.Length == 0 ? "<root>" : Esc(kv.Key)) + " missing [" + string.Join(", ", missing.ToArray()) + "] extra [" + string.Join(", ", extra.ToArray()) + "]");
                // a row's kind matches the disk
                foreach (var e in list)
                {
                    var r = d.Find(kv.Key.Length == 0 ? e.Name : kv.Key + "\\" + e.Name);
                    if (r != null && r.Dir != e.Dir) v.Add("KIND: " + Esc(r.Name) + " dir=" + r.Dir + " on disk " + e.Dir);
                }
            }
        }
        return v;
    }

    // 1 = the same file, 0 = different, -1 = cannot be told
    public static int SameFile(string a, string b)
    {
        BHFI x, y;
        if (!Info(a, out x) || !Info(b, out y)) return -1;
        return x.Serial == y.Serial && x.IdxHigh == y.IdxHigh && x.IdxLow == y.IdxLow ? 1 : 0;
    }
    static bool Info(string p, out BHFI i)
    {
        i = new BHFI();
        using (var h = CreateFileW(Lp(p), 0x80, 7, IntPtr.Zero, 3, 0x02000000 | 0x00200000, IntPtr.Zero))
        {
            if (h.IsInvalid) return false;
            return GetFileInformationByHandle(h, out i);
        }
    }
    // the Win32 error of opening 'p' for its attributes (a folder: backup semantics); 0 = it opens
    public static int OpenAttrErr(string p)
    {
        using (var h = CreateFileW(Lp(p), 0x80, 7, IntPtr.Zero, 3, 0x02000000, IntPtr.Zero))
        {
            if (h.IsInvalid) return Marshal.GetLastWin32Error();
            return 0;
        }
    }
    public static int OpenReadErr(string p)
    {
        using (var h = CreateFileW(Lp(p), 0x80000000, 7, IntPtr.Zero, 3, 0, IntPtr.Zero))
        {
            if (h.IsInvalid) return Marshal.GetLastWin32Error();
            return 0;
        }
    }
}
'@
}

$TlIo = $TempRoot + '\tc454io'                 # the seam's files: never inside a tree the probe shows
$TlDump = $TlIo + '\dump.txt'
$TlFocus = $TlIo + '\focus.txt'
$TlRefuse = $TlIo + '\refuse.flag'
$script:TlProbeMsg = [uint32]0
$script:TlBar = 0
function Tl-Init {
    if (-not [IO.Directory]::Exists($TlIo)) { [void][IO.Directory]::CreateDirectory($TlIo) }
    $env:TC_PROBE_TREE_DUMP = $TlDump
    $env:TC_PROBE_FOCUS_FILE = $TlFocus
    $env:TC_PROBE_REFUSE_SUBTREE_WATCH = $TlRefuse
    if (-not ('Tp454b' -as [type])) {
        Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
public static class Tp454b { [DllImport("user32.dll", CharSet = CharSet.Unicode)] public static extern uint RegisterWindowMessageW(string s); }
'@
    }
    $script:TlProbeMsg = [Tp454b]::RegisterWindowMessageW('TandemCommander.TreeProbe454')
}
function Tl-Panel([int]$Id) { return [Drv098f]::GetParent((Get-LeftList $Id)) }
function Tl-Post([int]$Id, [int]$Op, [long]$L) { [void][T454]::PostMessageW((Tl-Panel $Id), $script:TlProbeMsg, [IntPtr]$Op, [IntPtr]$L) }
# G2: an op that acts (a key, a focus, a click, a path change) is POSTED and followed by a barrier: a sent
# one could be handled inside a refresh's cross-thread wait, on a listing being rebuilt - a real key or
# click is posted and never does that. -Sent keeps the old synchronous SendMessage.
function Tl-SendOp([int]$Id, [int]$Op, [long]$L, [int]$Timeout = 30000, [switch]$Sent) { return (Tl-OpWin $Id (Tl-Panel $Id) $Op $L $Timeout -Sent:$Sent) }
function Tl-OpWin([int]$Id, [IntPtr]$Win, [int]$Op, [long]$L, [int]$Timeout = 30000, [switch]$Sent) {
    if ($Sent -or $Op -eq 10 -or $Op -eq 11 -or $Op -eq 0) { return [Drv098f]::Send($Win, $script:TlProbeMsg, $Op, $L, $Timeout) }
    [void][T454]::PostMessageW($Win, $script:TlProbeMsg, [IntPtr]$Op, [IntPtr]$L)
    return (Tl-Barrier $Id ($Timeout / 1000.0))
}
function Tl-PostCmd([int]$Id, [int]$C) { [void][T454]::PostMessageW((Get-Main $Id), 0x0111, [IntPtr]$C, [IntPtr]::Zero) }
# the non-main windows of the process (boxes): their texts; closes them (OK / Yes, else Cancel/Close)
function Tl-Boxes([int]$Id, [switch]$Close) {
    $out = @()
    if (-not (Test-Alive $Id)) { return $out }
    foreach ($h in @(Get-Tops $Id | Where-Object { [Drv098f]::Cls($_) -ne $MainClass })) {
        if (-not [Drv098f]::IsWindow($h)) { continue }
        $out += (WinDesc $h)
        if ($Close) {
            $b = Buttons $h | Where-Object { @(1, 6) -contains [Drv098f]::GetDlgCtrlID($_) } | Select-Object -First 1
            if ($b) { Click $b } else { Close-Win $h }
            Start-Sleep -Milliseconds 300
        }
    }
    return $out
}
# posts a barrier and waits until the panel's thread handled it; FALSE = not within the time
function Tl-Barrier([int]$Id, [double]$Seconds = 30) {
    $script:TlBar++
    $n = $script:TlBar
    try { if ([IO.File]::Exists($TlDump)) { [IO.File]::Delete($TlDump) } } catch { }
    Tl-Post $Id 11 $n
    $sw = [Diagnostics.Stopwatch]::StartNew()
    $tag = "barrier $n"
    while ($sw.Elapsed.TotalSeconds -lt $Seconds) {
        try { if ([IO.File]::Exists($TlDump) -and ([IO.File]::ReadAllText($TlDump)).Contains($tag)) { return $true } } catch { }
        if (-not (Test-Alive $Id)) { return $false }
        if ($sw.ElapsedMilliseconds -lt 200) { Start-Sleep -Milliseconds 5 } else { Start-Sleep -Milliseconds 40 }
    }
    return $false
}
# two barriers: the second one follows what the first step posted
function Tl-Settle([int]$Id, [int]$Rounds = 2) { for ($k = 0; $k -lt $Rounds; $k++) { if (-not (Tl-Barrier $Id)) { return $false } }; return $true }
# G2: the dump is POSTED and waited for (its END line). A sent op 10 was also handled inside a refresh
# (while the panel's thread waited in a cross-thread SendMessage of RefreshDirectory, sent messages are
# delivered): the dump then showed the listing being rebuilt - 0 rows - and a caller that looked a row up
# in it skipped its step (a harness defect seen by the churn test). A posted message waits for the loop.
function Tl-DumpWin([IntPtr]$Win) {
    try { if ([IO.File]::Exists($TlDump)) { [IO.File]::Delete($TlDump) } } catch { }
    [void][T454]::PostMessageW($Win, $script:TlProbeMsg, [IntPtr]10, [IntPtr]::Zero)
    $lines = @()
    $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($sw.Elapsed.TotalSeconds -lt 60) {
        try {
            if ([IO.File]::Exists($TlDump)) {
                $text = [IO.File]::ReadAllText($TlDump, $Utf8)
                if ($text.EndsWith("END`r`n")) { $lines = $text.Substring(0, $text.Length - 2).Split([string[]]@("`r`n"), [StringSplitOptions]::None); break }
            }
        }
        catch { }
        if ($sw.ElapsedMilliseconds -lt 200) { Start-Sleep -Milliseconds 5 } else { Start-Sleep -Milliseconds 30 }
    }
    return [T454]::Parse([string[]]$lines)
}
function Tl-Dump([int]$Id) { return (Tl-DumpWin (Tl-Panel $Id)) }
# names and paths are compared by their code points (PowerShell's -eq/-ceq are culture-aware: a composed
# and a decomposed e-acute compare equal there)
function SEq([string]$a, [string]$b) { return [string]::Equals($a, $b, [StringComparison]::Ordinal) }
function PEq([string]$a, [string]$b) { return [string]::Equals($a, $b, [StringComparison]::OrdinalIgnoreCase) }
function Tl-RowOf($d, [string]$name) { $r = $d.Find($name); if ($r) { return $r.Index }; return -1 }
function Tl-FocusRow([int]$Id, $d, [string]$name) {
    $r = Tl-RowOf $d $name
    if ($r -lt 0) { return $false }
    [void](Tl-SendOp $Id 2 $r)
    return $true
}
function Tl-WriteFocus([string]$text) { [IO.File]::WriteAllText($TlFocus, $text, (New-Object Text.UTF8Encoding($false))) }
# a key as the user's keyboard gives it: POSTED (down and up) and followed by a barrier - a sent key is
# handled inside a nested wait of a refresh running then and acts on a listing being rebuilt (G2's reason for
# posting the other ops; the model walk of review 48's build met it with the keys)
function Tl-PostKeys([int]$Id, [int]$Vk) {
    $l = Get-LeftList $Id
    [void][T454]::PostMessageW($l, 0x0100, [IntPtr]$Vk, [IntPtr]1)
    [void][T454]::PostMessageW($l, 0x0101, [IntPtr]$Vk, [IntPtr]0xC0000001)
    return (Tl-Barrier $Id 30)
}
function Tl-Keys([int]$Id, [int]$Vk) { $l = Get-LeftList $Id; [void][Drv098f]::Send($l, 0x0100, $Vk, 1, 15000); [void][Drv098f]::Send($l, 0x0101, $Vk, 0xC0000001, 15000) }
function Tl-SeamKey([int]$Id, [int]$Vk, [int]$Mods) { [void](Tl-SendOp $Id 1 ($Vk -bor ($Mods -shl 16)) 60000) }
function Tl-Type([int]$Id, [string]$s) { $l = Get-LeftList $Id; foreach ($c in $s.ToCharArray()) { [void][Drv098f]::Send($l, 0x0102, [int]$c, 1, 15000) } }
function Tl-Deny([string]$p, [string]$Right = 'RD') { & cmd.exe /c "icacls `"$p`" /deny *S-1-1-0:($Right) >nul 2>&1" }
function Tl-Allow([string]$p) { & cmd.exe /c "icacls `"$p`" /remove:d *S-1-1-0 >nul 2>&1" }

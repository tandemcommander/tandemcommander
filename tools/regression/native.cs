// Native helpers of the long-path / Unicode regression suite (feature 523).
// Loaded by lib.ps1 and make_testdata.ps1 through Add-Type (Windows PowerShell 5.1: C# 5, no newer syntax).
// Windows are driven by messages only; files are reached through \\?\ paths so that every name and length
// the generator makes can be read back exactly (UTF-16 units, also unpaired surrogates).
using System;
using System.Collections.Generic;
using System.ComponentModel;
using System.Drawing;
using System.Drawing.Imaging;
using System.Runtime.InteropServices;
using System.Security.Cryptography;
using System.Text;
using Microsoft.Win32.SafeHandles;

namespace Tc523
{
    [StructLayout(LayoutKind.Sequential, CharSet = CharSet.Unicode)]
    public struct WIN32_FIND_DATAW
    {
        public uint dwFileAttributes;
        public uint ftCreationLow; public uint ftCreationHigh;
        public uint ftAccessLow; public uint ftAccessHigh;
        public uint ftWriteLow; public uint ftWriteHigh;
        public uint nFileSizeHigh; public uint nFileSizeLow;
        public uint dwReserved0; public uint dwReserved1;
        [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 260)] public string cFileName;
        [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 14)] public string cAlternateFileName;
    }

    public class TreeItem
    {
        public string Rel;      // relative to the root, '\' separated
        public bool Dir;
        public long Size;
        public int FullLen;     // UTF-16 units of the full path (without \\?\)
    }

    public static class LP
    {
        [DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true)] static extern bool CreateDirectoryW(string p, IntPtr sa);
        [DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true)] static extern SafeFileHandle CreateFileW(string p, uint access, uint share, IntPtr sa, uint disp, uint flags, IntPtr tmpl);
        [DllImport("kernel32.dll", SetLastError = true)] static extern bool WriteFile(SafeFileHandle h, byte[] b, uint n, out uint w, IntPtr ov);
        [DllImport("kernel32.dll", SetLastError = true)] static extern bool ReadFile(SafeFileHandle h, byte[] b, uint n, out uint r, IntPtr ov);
        [DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true)] static extern uint GetFileAttributesW(string p);
        [DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true)] static extern bool SetFileAttributesW(string p, uint a);
        [DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true)] static extern bool DeleteFileW(string p);
        [DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true)] static extern bool RemoveDirectoryW(string p);
        [DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true)] static extern IntPtr FindFirstFileW(string p, out WIN32_FIND_DATAW d);
        [DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true)] static extern bool FindNextFileW(IntPtr h, out WIN32_FIND_DATAW d);
        [DllImport("kernel32.dll")] static extern bool FindClose(IntPtr h);

        public static string Ext(string p)
        {
            if (p.StartsWith(@"\\?\")) return p;
            if (p.StartsWith(@"\\")) return @"\\?\UNC\" + p.Substring(2);
            return @"\\?\" + p;
        }
        static Win32Exception Err(string op, string p)
        {
            int e = Marshal.GetLastWin32Error();
            return new Win32Exception(e, op + " failed (Win32 " + e + "): " + Esc(p));
        }
        // ASCII form of a text: non-ASCII and control characters as \uXXXX (also unpaired surrogates)
        public static string Esc(string s)
        {
            if (s == null) return "<null>";
            var sb = new StringBuilder(s.Length);
            foreach (char c in s) { if (c >= 32 && c < 127 && c != '\\') sb.Append(c); else if (c == '\\') sb.Append('\\'); else sb.AppendFormat("\\u{0:X4}", (int)c); }
            return sb.ToString();
        }
        public static string Hex(string s)
        {
            var sb = new StringBuilder(s.Length * 4);
            foreach (char c in s) sb.AppendFormat("{0:X4}", (int)c);
            return sb.ToString();
        }
        public static string FromHex(string h)
        {
            var sb = new StringBuilder(h.Length / 4);
            for (int i = 0; i + 3 < h.Length; i += 4) sb.Append((char)Convert.ToInt32(h.Substring(i, 4), 16));
            return sb.ToString();
        }
        // -1 missing, 0 file, 1 directory
        public static int Kind(string p)
        {
            uint a = GetFileAttributesW(Ext(p));
            if (a == 0xFFFFFFFF) return -1;
            return ((a & 0x10) != 0) ? 1 : 0;
        }
        public static bool Exists(string p) { return Kind(p) != -1; }
        public static bool IsDir(string p) { return Kind(p) == 1; }
        public static void MkDir(string p)
        {
            if (!CreateDirectoryW(Ext(p), IntPtr.Zero))
            {
                int e = Marshal.GetLastWin32Error();
                if (e == 183 && Kind(p) == 1) return;
                throw new Win32Exception(e, "CreateDirectoryW failed (Win32 " + e + "): " + Esc(p));
            }
        }
        public static void MkDirs(string p)
        {
            p = p.TrimEnd('\\');
            if (Kind(p) == 1) return;
            int cut = p.LastIndexOf('\\');
            if (cut > 2) MkDirs(p.Substring(0, cut));
            MkDir(p);
        }
        public static void WriteBytes(string p, byte[] data)
        {
            using (SafeFileHandle h = CreateFileW(Ext(p), 0x40000000, 0, IntPtr.Zero, 2, 0x80, IntPtr.Zero))
            {
                if (h.IsInvalid) throw Err("CreateFileW(write)", p);
                uint w;
                if (data.Length > 0 && (!WriteFile(h, data, (uint)data.Length, out w, IntPtr.Zero) || w != (uint)data.Length)) throw Err("WriteFile", p);
            }
        }
        public static void WriteText(string p, string text) { WriteBytes(p, new UTF8Encoding(false).GetBytes(text)); }
        public static byte[] ReadBytes(string p)
        {
            using (SafeFileHandle h = CreateFileW(Ext(p), 0x80000000, 7, IntPtr.Zero, 3, 0x80, IntPtr.Zero))
            {
                if (h.IsInvalid) throw Err("CreateFileW(read)", p);
                var ms = new System.IO.MemoryStream();
                var buf = new byte[65536]; uint n;
                while (true)
                {
                    if (!ReadFile(h, buf, (uint)buf.Length, out n, IntPtr.Zero)) throw Err("ReadFile", p);
                    if (n == 0) break;
                    ms.Write(buf, 0, (int)n);
                }
                return ms.ToArray();
            }
        }
        public static string Sha256(string p)
        {
            using (var sha = SHA256.Create()) return HexBytes(sha.ComputeHash(ReadBytes(p)));
        }
        public static string Sha256Bytes(byte[] b)
        {
            using (var sha = SHA256.Create()) return HexBytes(sha.ComputeHash(b));
        }
        static string HexBytes(byte[] b)
        {
            var sb = new StringBuilder(b.Length * 2);
            foreach (byte x in b) sb.Append(x.ToString("X2"));
            return sb.ToString();
        }
        // immediate children: names only
        public static List<string> Names(string dir)
        {
            var res = new List<string>();
            WIN32_FIND_DATAW fd;
            IntPtr h = FindFirstFileW(Ext(dir.TrimEnd('\\')) + "\\*", out fd);
            if (h == new IntPtr(-1)) return res;
            try
            {
                do { if (fd.cFileName != "." && fd.cFileName != "..") res.Add(fd.cFileName); } while (FindNextFileW(h, out fd));
            }
            finally { FindClose(h); }
            res.Sort(StringComparer.Ordinal);
            return res;
        }
        // whole tree under root (root itself excluded); reparse points are listed, not entered. A folder that
        // cannot be read is an item with Size = -error (withErrors) or an exception - never an empty folder:
        // a delete or move row would otherwise count a folder it cannot read as deleted (review of 523)
        public static List<TreeItem> Tree(string root, bool withErrors)
        {
            var res = new List<TreeItem>();
            root = root.TrimEnd('\\');
            var st = new Stack<string>(); st.Push("");
            while (st.Count > 0)
            {
                string rel = st.Pop();
                string dir = rel.Length == 0 ? root : root + "\\" + rel;
                WIN32_FIND_DATAW fd;
                IntPtr h = FindFirstFileW(Ext(dir) + "\\*", out fd);
                if (h == new IntPtr(-1))
                {
                    if (!withErrors) throw Err("FindFirstFileW", dir);
                    res.Add(new TreeItem { Rel = rel, Dir = true, Size = -Marshal.GetLastWin32Error(), FullLen = dir.Length });
                    continue;
                }
                try
                {
                    do
                    {
                        string n = fd.cFileName;
                        if (n == "." || n == "..") continue;
                        string r = rel.Length == 0 ? n : rel + "\\" + n;
                        bool isDir = (fd.dwFileAttributes & 0x10) != 0;
                        res.Add(new TreeItem { Rel = r, Dir = isDir, Size = isDir ? 0 : (((long)fd.nFileSizeHigh << 32) | fd.nFileSizeLow), FullLen = root.Length + 1 + r.Length });
                        if (isDir && (fd.dwFileAttributes & 0x400) == 0) st.Push(r);
                    } while (FindNextFileW(h, out fd));
                    int le = Marshal.GetLastWin32Error();
                    if (le != 18) // ERROR_NO_MORE_FILES: the listing ended; anything else cut it short
                    {
                        if (!withErrors) throw new Win32Exception(le, "FindNextFileW failed (Win32 " + le + "): " + Esc(dir));
                        res.Add(new TreeItem { Rel = rel, Dir = true, Size = -le, FullLen = dir.Length });
                    }
                }
                finally { FindClose(h); }
            }
            return res;
        }
        public static int CountItems(string root) { return Kind(root) == 1 ? Tree(root, false).Count : -1; }
        public static void CopyTree(string src, string dst)
        {
            int k = Kind(src);
            if (k == -1) throw new Exception("CopyTree: source missing: " + Esc(src));
            if (k == 0) { int cut = dst.LastIndexOf('\\'); if (cut > 2) MkDirs(dst.Substring(0, cut)); WriteBytes(dst, ReadBytes(src)); return; }
            MkDirs(dst);
            foreach (var it in Tree(src, false))
            {
                if (it.Dir) MkDirs(dst + "\\" + it.Rel);
                else WriteBytes(dst + "\\" + it.Rel, ReadBytes(src + "\\" + it.Rel));
            }
        }
        public static void RemoveTree(string p)
        {
            p = p.TrimEnd('\\');
            int k = Kind(p);
            if (k == -1) return;
            if (k == 0) { SetFileAttributesW(Ext(p), 0x80); if (!DeleteFileW(Ext(p))) throw Err("DeleteFileW", p); return; }
            WIN32_FIND_DATAW fd;
            IntPtr h = FindFirstFileW(Ext(p) + "\\*", out fd);
            if (h != new IntPtr(-1))
            {
                try
                {
                    do
                    {
                        string n = fd.cFileName;
                        if (n == "." || n == "..") continue;
                        string c = p + "\\" + n;
                        if ((fd.dwFileAttributes & 0x10) != 0)
                        {
                            if ((fd.dwFileAttributes & 0x400) != 0) { if (!RemoveDirectoryW(Ext(c))) throw Err("RemoveDirectoryW(reparse)", c); }
                            else RemoveTree(c);
                        }
                        else { SetFileAttributesW(Ext(c), 0x80); if (!DeleteFileW(Ext(c))) throw Err("DeleteFileW", c); }
                    } while (FindNextFileW(h, out fd));
                }
                finally { FindClose(h); }
            }
            SetFileAttributesW(Ext(p), 0x10);
            if (!RemoveDirectoryW(Ext(p))) throw Err("RemoveDirectoryW", p);
        }
    }

    // the sandbox's own clipboard (redirection off): CF_HDROP read with each name's real length - the .NET
    // Clipboard.GetFileDropList reads into MAX_PATH buffers and cuts longer names
    public static class Clip
    {
        [DllImport("user32.dll", SetLastError = true)] static extern bool OpenClipboard(IntPtr owner);
        [DllImport("user32.dll")] static extern bool CloseClipboard();
        [DllImport("user32.dll")] static extern bool EmptyClipboard();
        [DllImport("user32.dll")] static extern IntPtr GetClipboardData(uint fmt);
        [DllImport("user32.dll")] static extern bool IsClipboardFormatAvailable(uint fmt);
        [DllImport("shell32.dll", CharSet = CharSet.Unicode)] static extern uint DragQueryFileW(IntPtr h, uint i, StringBuilder s, uint n);
        [DllImport("kernel32.dll")] static extern IntPtr GlobalLock(IntPtr h);
        [DllImport("kernel32.dll")] static extern bool GlobalUnlock(IntPtr h);
        static bool Open()
        {
            for (int i = 0; i < 50; i++) { if (OpenClipboard(IntPtr.Zero)) return true; System.Threading.Thread.Sleep(50); }
            return false;
        }
        public static bool Clear() { if (!Open()) return false; try { return EmptyClipboard(); } finally { CloseClipboard(); } }
        // null when the clipboard holds no CF_HDROP
        public static List<string> Files()
        {
            if (!Open()) return null;
            try
            {
                if (!IsClipboardFormatAvailable(15)) return null;
                IntPtr h = GetClipboardData(15); if (h == IntPtr.Zero) return null;
                var res = new List<string>();
                uint n = DragQueryFileW(h, 0xFFFFFFFF, null, 0);
                for (uint i = 0; i < n; i++)
                {
                    uint len = DragQueryFileW(h, i, null, 0);
                    var sb = new StringBuilder((int)len + 1);
                    DragQueryFileW(h, i, sb, len + 1);
                    res.Add(sb.ToString());
                }
                return res;
            }
            finally { CloseClipboard(); }
        }
        public static string Text()
        {
            if (!Open()) return null;
            try
            {
                IntPtr h = GetClipboardData(13); if (h == IntPtr.Zero) return null;
                IntPtr p = GlobalLock(h); if (p == IntPtr.Zero) return null;
                try { return Marshal.PtrToStringUni(p); } finally { GlobalUnlock(h); }
            }
            finally { CloseClipboard(); }
        }
        public static string Formats()
        {
            if (!Open()) return "<cannot open>";
            try
            {
                var sb = new StringBuilder(); uint f = 0;
                while ((f = EnumClipboardFormats(f)) != 0) { if (sb.Length > 0) sb.Append(','); sb.Append(f); }
                return sb.ToString();
            }
            finally { CloseClipboard(); }
        }
        [DllImport("user32.dll")] static extern uint EnumClipboardFormats(uint f);
    }

    // A minimal ZIP reader for the pack check: .NET's ZipArchive decodes an entry name that is not valid
    // UTF-8 with U+FFFD, so a WTF-8 name (an unpaired surrogate, feature 066) could never be compared with
    // the disk. Reads the central directory, decodes names as WTF-8 (flag bit 11 or the Info-ZIP Unicode
    // Path field 0x7075) or in the OEM code page, and writes stored / deflated entries through \\?\ paths.
    public static class Zip
    {
        static int U16(byte[] b, long o) { return b[o] | (b[o + 1] << 8); }
        static long U32(byte[] b, long o) { return (long)(uint)(b[o] | (b[o + 1] << 8) | (b[o + 2] << 16) | (b[o + 3] << 24)); }

        // WTF-8: UTF-8 that also carries the surrogate code points U+D800-U+DFFF as three bytes
        public static string Wtf8(byte[] b, int off, int len)
        {
            var sb = new StringBuilder(len);
            int i = off, end = off + len;
            while (i < end)
            {
                int c = b[i];
                if (c < 0x80) { sb.Append((char)c); i++; continue; }
                int n = c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : c >= 0xC0 ? 1 : -1;
                if (n < 0) throw new InvalidDataException("bad WTF-8 lead byte at " + (i - off));
                int cp = c & (n == 1 ? 0x1F : n == 2 ? 0x0F : 0x07);
                for (int k = 1; k <= n; k++)
                {
                    if (i + k >= end || (b[i + k] & 0xC0) != 0x80) throw new InvalidDataException("bad WTF-8 continuation at " + (i - off));
                    cp = (cp << 6) | (b[i + k] & 0x3F);
                }
                i += n + 1;
                if (cp >= 0x10000) { cp -= 0x10000; sb.Append((char)(0xD800 + (cp >> 10))); sb.Append((char)(0xDC00 + (cp & 0x3FF))); }
                else sb.Append((char)cp);
            }
            return sb.ToString();
        }

        public class Entry { public string Name; public int Method; public long CSize, USize, Local, Crc; public bool Encrypted; }

        static uint[] crcTable;
        public static uint Crc32(byte[] b)
        {
            if (crcTable == null)
            {
                var t = new uint[256];
                for (uint n = 0; n < 256; n++) { uint c = n; for (int k = 0; k < 8; k++) c = (c & 1) != 0 ? 0xEDB88320u ^ (c >> 1) : c >> 1; t[n] = c; }
                crcTable = t;
            }
            uint crc = 0xFFFFFFFFu;
            foreach (byte x in b) crc = crcTable[(crc ^ x) & 0xFF] ^ (crc >> 8);
            return crc ^ 0xFFFFFFFFu;
        }

        public static List<Entry> Entries(byte[] z)
        {
            long eocd = -1;
            for (long p = z.Length - 22; p >= 0 && p >= z.Length - 22 - 65535; p--)
                if (U32(z, p) == 0x06054b50) { eocd = p; break; }
            if (eocd < 0) throw new InvalidDataException("no end of central directory");
            int count = U16(z, eocd + 10);
            long cd = U32(z, eocd + 16);
            if (count == 0xFFFF || cd == 0xFFFFFFFFL) throw new InvalidDataException("ZIP64 archives are not read by this check");
            var list = new List<Entry>();
            long q = cd;
            Encoding oem = Encoding.GetEncoding((int)Sys.GetOEMCP());
            for (int e = 0; e < count; e++)
            {
                if (U32(z, q) != 0x02014b50) throw new InvalidDataException("bad central directory entry " + e);
                int flags = U16(z, q + 8), method = U16(z, q + 10);
                long crc = U32(z, q + 16), cs = U32(z, q + 20), us = U32(z, q + 24);
                int nl = U16(z, q + 28), xl = U16(z, q + 30), cl = U16(z, q + 32);
                long local = U32(z, q + 42);
                string name = null;
                long x = q + 46 + nl, xend = x + xl;
                while (x + 4 <= xend)
                {
                    int id = U16(z, x), sz = U16(z, x + 2);
                    if (id == 0x7075 && sz > 5) name = Wtf8(z, (int)(x + 9), sz - 5);
                    x += 4 + sz;
                }
                if (name == null) name = (flags & 0x800) != 0 ? Wtf8(z, (int)(q + 46), nl) : oem.GetString(z, (int)(q + 46), nl);
                list.Add(new Entry { Name = name, Method = method, CSize = cs, USize = us, Local = local, Crc = crc, Encrypted = (flags & 1) != 0 });
                q += 46 + nl + xl + cl;
            }
            return list;
        }

        // the entry's bytes; its stored CRC-32 must match (a reader that checks it would refuse the archive)
        public static byte[] Data(byte[] z, Entry en)
        {
            byte[] d = RawData(z, en);
            if (Crc32(d) != (uint)en.Crc) throw new InvalidDataException("CRC-32 of " + en.Name);
            return d;
        }
        static byte[] RawData(byte[] z, Entry en)
        {
            if (en.Encrypted) throw new InvalidDataException("encrypted entry " + en.Name);
            if (U32(z, en.Local) != 0x04034b50) throw new InvalidDataException("bad local header of " + en.Name);
            long start = en.Local + 30 + U16(z, en.Local + 26) + U16(z, en.Local + 28);
            if (en.Method == 0) { var o = new byte[en.USize]; Array.Copy(z, start, o, 0, en.USize); return o; }
            if (en.Method != 8) throw new InvalidDataException("method " + en.Method + " of " + en.Name);
            using (var ms = new System.IO.MemoryStream(z, (int)start, (int)en.CSize))
            using (var ds = new System.IO.Compression.DeflateStream(ms, System.IO.Compression.CompressionMode.Decompress))
            using (var o = new System.IO.MemoryStream())
            {
                ds.CopyTo(o);
                if (o.Length != en.USize) throw new InvalidDataException("size of " + en.Name);
                return o.ToArray();
            }
        }

        // extracts every entry under 'dest' (folders and files), names as the archive holds them; returns the count
        public static int Extract(string zip, string dest)
        {
            byte[] z = LP.ReadBytes(zip);
            int n = 0;
            foreach (var en in Entries(z))
            {
                string rel = en.Name.Replace('/', '\\');
                if (rel.StartsWith("\\") || rel.Contains(":") || ("\\" + rel + "\\").Contains("\\..\\")) throw new InvalidDataException("unsafe entry name " + LP.Esc(rel));
                if (rel.EndsWith("\\")) { LP.MkDirs(dest + "\\" + rel.TrimEnd('\\')); n++; continue; }
                string full = dest + "\\" + rel;
                LP.MkDirs(full.Substring(0, full.LastIndexOf('\\')));
                LP.WriteBytes(full, Data(z, en));
                n++;
            }
            return n;
        }
    }

    public class InvalidDataException : Exception { public InvalidDataException(string m) : base(m) { } }

    public static class Sys
    {
        [DllImport("kernel32.dll")] public static extern uint GetACP();
        [DllImport("kernel32.dll")] public static extern uint GetOEMCP();
        [DllImport("ntdll.dll")] static extern byte RtlAreLongPathsEnabled();
        public static bool LongPaths() { try { return RtlAreLongPathsEnabled() != 0; } catch { return false; } }
    }

    public static class Win
    {
        public delegate bool EnumProc(IntPtr h, IntPtr l);
        [StructLayout(LayoutKind.Sequential)] public struct RECT { public int Left, Top, Right, Bottom; }
        [DllImport("user32.dll")] static extern bool EnumWindows(EnumProc cb, IntPtr l);
        [DllImport("user32.dll")] static extern bool EnumChildWindows(IntPtr p, EnumProc cb, IntPtr l);
        [DllImport("user32.dll")] static extern uint GetWindowThreadProcessId(IntPtr h, out uint pid);
        [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern int GetClassNameW(IntPtr h, StringBuilder s, int n);
        [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern int InternalGetWindowText(IntPtr h, StringBuilder s, int n);
        [DllImport("user32.dll")] public static extern bool IsWindowVisible(IntPtr h);
        [DllImport("user32.dll")] public static extern bool IsWindowEnabled(IntPtr h);
        [DllImport("user32.dll")] public static extern bool IsWindow(IntPtr h);
        [DllImport("user32.dll")] public static extern bool IsHungAppWindow(IntPtr h);
        [DllImport("user32.dll")] public static extern int GetDlgCtrlID(IntPtr h);
        [DllImport("user32.dll")] public static extern IntPtr GetDlgItem(IntPtr h, int id);
        [DllImport("user32.dll")] public static extern IntPtr GetParent(IntPtr h);
        [DllImport("user32.dll")] public static extern IntPtr GetWindow(IntPtr h, uint cmd);
        [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr h, out RECT r);
        [DllImport("user32.dll")] public static extern bool MoveWindow(IntPtr h, int x, int y, int w, int hh, bool repaint);
        [DllImport("user32.dll")] public static extern bool ShowWindow(IntPtr h, int cmd);
        [DllImport("user32.dll")] static extern bool PostMessageW(IntPtr h, uint msg, IntPtr w, IntPtr l);
        [DllImport("user32.dll", SetLastError = true)] static extern IntPtr SendMessageTimeoutW(IntPtr h, uint msg, IntPtr w, IntPtr l, uint flags, uint timeout, out IntPtr res);
        [DllImport("user32.dll", CharSet = CharSet.Unicode, EntryPoint = "SendMessageTimeoutW")] static extern IntPtr SendStr(IntPtr h, uint msg, IntPtr w, string l, uint flags, uint timeout, out IntPtr res);
        [DllImport("user32.dll", CharSet = CharSet.Unicode, EntryPoint = "SendMessageTimeoutW")] static extern IntPtr SendBuf(IntPtr h, uint msg, IntPtr w, [Out] char[] l, uint flags, uint timeout, out IntPtr res);
        [DllImport("user32.dll")] static extern bool PrintWindow(IntPtr h, IntPtr hdc, uint flags);
        [DllImport("kernel32.dll", SetLastError = true)] static extern IntPtr OpenProcess(uint access, bool inherit, uint pid);
        [DllImport("kernel32.dll", SetLastError = true)] static extern IntPtr VirtualAllocEx(IntPtr p, IntPtr addr, UIntPtr size, uint type, uint protect);
        [DllImport("kernel32.dll", SetLastError = true)] static extern bool VirtualFreeEx(IntPtr p, IntPtr addr, UIntPtr size, uint type);
        [DllImport("kernel32.dll", SetLastError = true)] static extern bool WriteProcessMemory(IntPtr p, IntPtr addr, byte[] b, UIntPtr n, out UIntPtr w);
        [DllImport("kernel32.dll", SetLastError = true)] static extern bool ReadProcessMemory(IntPtr p, IntPtr addr, byte[] b, UIntPtr n, out UIntPtr r);
        [DllImport("kernel32.dll")] static extern bool CloseHandle(IntPtr h);

        public static uint Pid(IntPtr h) { uint p; GetWindowThreadProcessId(h, out p); return p; }
        // the title the window manager keeps, read without a message: WM_GETTEXT to a code-page window goes
        // through the code page (a Chinese name read back as '???' although the title shows it, feature 100)
        public static string Title(IntPtr h) { var s = new StringBuilder(32768); InternalGetWindowText(h, s, 32768); return s.ToString(); }
        public static string Cls(IntPtr h) { var s = new StringBuilder(256); GetClassNameW(h, s, 256); return s.ToString(); }
        // visible top-level windows of a process
        public static List<IntPtr> Top(uint pid)
        {
            var l = new List<IntPtr>();
            EnumWindows(delegate (IntPtr h, IntPtr p) { uint q; GetWindowThreadProcessId(h, out q); if (q == pid && IsWindowVisible(h)) l.Add(h); return true; }, IntPtr.Zero);
            return l;
        }
        // every top-level window of a process, also hidden ones (diagnostics of a program that does not end)
        public static List<IntPtr> TopAll(uint pid)
        {
            var l = new List<IntPtr>();
            EnumWindows(delegate (IntPtr h, IntPtr p) { uint q; GetWindowThreadProcessId(h, out q); if (q == pid) l.Add(h); return true; }, IntPtr.Zero);
            return l;
        }
        public static List<IntPtr> Kids(IntPtr parent)
        {
            var l = new List<IntPtr>();
            EnumChildWindows(parent, delegate (IntPtr h, IntPtr p) { l.Add(h); return true; }, IntPtr.Zero);
            return l;
        }
        public static IntPtr Owner(IntPtr h) { return GetWindow(h, 4); }
        public static bool Post(IntPtr h, uint msg, long w, long l) { return PostMessageW(h, msg, (IntPtr)w, (IntPtr)l); }
        // true when the window answered within the timeout
        public static bool Send(IntPtr h, uint msg, long w, long l, uint timeout)
        {
            IntPtr res;
            return SendMessageTimeoutW(h, msg, (IntPtr)w, (IntPtr)l, 2 /*SMTO_ABORTIFHUNG*/, timeout, out res) != IntPtr.Zero;
        }
        public static long SendR(IntPtr h, uint msg, long w, long l, uint timeout)
        {
            IntPtr res;
            if (SendMessageTimeoutW(h, msg, (IntPtr)w, (IntPtr)l, 2, timeout, out res) == IntPtr.Zero) return -1;
            return res.ToInt64();
        }
        public static bool SetText(IntPtr h, string s, uint timeout) { IntPtr res; return SendStr(h, 0x000C, IntPtr.Zero, s, 2, timeout, out res) != IntPtr.Zero; }
        public static string Text(IntPtr h) { return Text(h, 5000); }
        public static string Text(IntPtr h, uint timeout)
        {
            IntPtr res; var buf = new char[70000];
            if (SendBuf(h, 0x000D, (IntPtr)buf.Length, buf, 2, timeout, out res) == IntPtr.Zero) return "";
            int n = (int)res.ToInt64(); if (n < 0) n = 0; if (n > buf.Length) n = buf.Length;
            return new string(buf, 0, n);
        }
        public static bool Capture(IntPtr h, string file)
        {
            RECT r; if (!GetWindowRect(h, out r)) return false;
            int w = r.Right - r.Left, hh = r.Bottom - r.Top; if (w <= 0 || hh <= 0) return false;
            using (var bmp = new Bitmap(w, hh))
            {
                using (var g = Graphics.FromImage(bmp))
                {
                    IntPtr dc = g.GetHdc();
                    bool ok = PrintWindow(h, dc, 2 /*PW_RENDERFULLCONTENT*/);
                    g.ReleaseHdc(dc);
                    if (!ok) return false;
                }
                bmp.Save(file, ImageFormat.Png);
            }
            return true;
        }
        // list-view of another (64-bit) process: count and the texts of the first `cols` columns, tab separated
        public static int LvCount(IntPtr lv) { return (int)SendR(lv, 0x1004 /*LVM_GETITEMCOUNT*/, 0, 0, 10000); }
        public static List<string> LvItems(IntPtr lv, int cols, int max)
        {
            var res = new List<string>();
            int n = LvCount(lv); if (n <= 0) return res; if (n > max) n = max;
            IntPtr proc = OpenProcess(0x0008 | 0x0010 | 0x0020 | 0x0400, false, Pid(lv)); // VM_OPERATION|VM_READ|VM_WRITE|QUERY_INFORMATION
            if (proc == IntPtr.Zero) return res;
            const int TextChars = 32768; const int ItemSize = 96;
            IntPtr mem = VirtualAllocEx(proc, IntPtr.Zero, (UIntPtr)(ItemSize + TextChars * 2), 0x3000, 0x04);
            try
            {
                if (mem == IntPtr.Zero) return res;
                IntPtr text = new IntPtr(mem.ToInt64() + ItemSize);
                for (int i = 0; i < n; i++)
                {
                    var sb = new StringBuilder();
                    for (int c = 0; c < cols; c++)
                    {
                        var item = new byte[ItemSize];
                        BitConverter.GetBytes(c).CopyTo(item, 8);                  // iSubItem
                        BitConverter.GetBytes(text.ToInt64()).CopyTo(item, 24);   // pszText (x64 layout)
                        BitConverter.GetBytes(TextChars).CopyTo(item, 32);        // cchTextMax
                        UIntPtr w; WriteProcessMemory(proc, mem, item, (UIntPtr)ItemSize, out w);
                        long len = SendR(lv, 0x1073 /*LVM_GETITEMTEXTW*/, i, mem.ToInt64(), 10000);
                        string s = "";
                        if (len > 0)
                        {
                            if (len > TextChars - 1) len = TextChars - 1;
                            var b = new byte[len * 2]; UIntPtr r;
                            if (ReadProcessMemory(proc, text, b, (UIntPtr)b.Length, out r)) s = Encoding.Unicode.GetString(b);
                        }
                        if (c > 0) sb.Append('\t');
                        sb.Append(s);
                    }
                    res.Add(sb.ToString());
                }
            }
            finally { if (mem != IntPtr.Zero) VirtualFreeEx(proc, mem, UIntPtr.Zero, 0x8000); CloseHandle(proc); }
            return res;
        }
    }
}

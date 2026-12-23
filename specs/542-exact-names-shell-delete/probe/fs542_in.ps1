# Feature 542, a measurement inside Windows Sandbox: what file systems do with a name ending with a dot or a space
# given as an exact path (\\?\): FAT32, exFAT, NTFS, a share on NTFS (SMB). Runs whole in -Setup (as System).
param([switch]$Setup, [switch]$Heap, [string]$Label = '')
$ErrorActionPreference = 'Continue'
if (-not (Test-Path 'C:\map\out')) { 'NOT RUN: inside Windows Sandbox only'; exit 3 }
$out = 'C:\map\out\fs542.txt'
& {
Add-Type -TypeDefinition @'
using System; using System.Runtime.InteropServices; using System.Text; using Microsoft.Win32.SafeHandles;
public class F {
 [DllImport("kernel32",CharSet=CharSet.Unicode,SetLastError=true)] static extern SafeFileHandle CreateFileW(string n,uint a,uint s,IntPtr p,uint c,uint f,IntPtr t);
 [DllImport("kernel32",SetLastError=true)] static extern bool WriteFile(SafeFileHandle h,byte[] b,int n,out int w,IntPtr o);
 [DllImport("kernel32",SetLastError=true)] static extern bool ReadFile(SafeFileHandle h,byte[] b,int n,out int r,IntPtr o);
 [DllImport("kernel32",CharSet=CharSet.Unicode,SetLastError=true)] static extern bool DeleteFileW(string n);
 [DllImport("kernel32",CharSet=CharSet.Unicode,SetLastError=true)] static extern bool CreateDirectoryW(string n,IntPtr p);
 [DllImport("kernel32",CharSet=CharSet.Unicode,SetLastError=true)] static extern bool MoveFileW(string a,string b);
 [StructLayout(LayoutKind.Sequential,CharSet=CharSet.Unicode)] struct D { public uint at; public long a,b,c; public uint sh,sl,r0,r1; [MarshalAs(UnmanagedType.ByValTStr,SizeConst=260)] public string n; [MarshalAs(UnmanagedType.ByValTStr,SizeConst=14)] public string s; }
 [DllImport("kernel32",CharSet=CharSet.Unicode,SetLastError=true)] static extern IntPtr FindFirstFileW(string n,out D d);
 [DllImport("kernel32",CharSet=CharSet.Unicode,SetLastError=true)] static extern bool FindNextFileW(IntPtr h,out D d);
 [DllImport("kernel32")] static extern bool FindClose(IntPtr h);
 static string E(){ return "err "+Marshal.GetLastWin32Error(); }
 public static string W(string p,string t,uint disp){ using(var h=CreateFileW(p,0x40000000,3,IntPtr.Zero,disp,0,IntPtr.Zero)){ if(h.IsInvalid) return E(); int w; var b=Encoding.ASCII.GetBytes(t); WriteFile(h,b,b.Length,out w,IntPtr.Zero); return "ok"; } }
 public static string R(string p){ using(var h=CreateFileW(p,0x80000000,3,IntPtr.Zero,3,0,IntPtr.Zero)){ if(h.IsInvalid) return E(); var b=new byte[99]; int r; ReadFile(h,b,99,out r,IntPtr.Zero); return "'"+Encoding.ASCII.GetString(b,0,r)+"'"; } }
 public static string Del(string p){ return DeleteFileW(p)?"ok":E(); }
 public static string Dir(string p){ return CreateDirectoryW(p,IntPtr.Zero)?"ok":E(); }
 public static string Mv(string a,string b){ return MoveFileW(a,b)?"ok":E(); }
 public static string F1(string p){ D d; var h=FindFirstFileW(p,out d); if(h==(IntPtr)(-1)) return E(); FindClose(h); return "["+d.n+"]"; }
 public static string Ls(string p){ D d; var h=FindFirstFileW(p+"\\*",out d); if(h==(IntPtr)(-1)) return E(); var s=""; do { if(d.n!="."&&d.n!="..") s+="["+d.n+"]"; } while(FindNextFileW(h,out d)); FindClose(h); return s; }
}
'@
foreach ($d in @(@('fat', 'fat32', 'V'), @('exf', 'exfat', 'W'))) {
    $f = "C:\$($d[0]).vhd"
    Set-Content -LiteralPath C:\dp.txt -Value @("create vdisk file=$f maximum=300 type=expandable", "select vdisk file=$f", 'attach vdisk', 'create partition primary', "format fs=$($d[1]) quick", "assign letter=$($d[2])") -Encoding ASCII
    & diskpart.exe /s C:\dp.txt | Out-Null
}
[void][IO.Directory]::CreateDirectory('C:\shr'); & net.exe share shr=C:\shr /grant:Everyone,FULL | Out-Null
$places = [ordered]@{ FAT32 = '\\?\V:\t'; EXFAT = '\\?\W:\t'; NTFS = '\\?\C:\nt'; SMB = '\\?\UNC\localhost\shr\t' }
foreach ($k in $places.Keys) {
    $p = $places[$k]; "== $k dir $([F]::Dir($p))"
    foreach ($pair in @(@('dot', 'dot.'), @('gap', 'gap '))) {
        $a = $pair[0]; $b = $pair[1]
        "[$b] create-new, no twin: $([F]::W("$p\$b", 'first', 1)); find [$b]: $([F]::F1("$p\$b")); list $([F]::Ls($p))"
        "   delete [$b]: $([F]::Del("$p\$b")); list $([F]::Ls($p))"
        "   twin [$a] made: $([F]::W("$p\$a", 'twin', 1)); find [$b]: $([F]::F1("$p\$b")); read [$b]: $([F]::R("$p\$b")); create-new [$b]: $([F]::W("$p\$b", 'mine', 1)); create-always [$b]: $([F]::W("$p\$b", 'mine', 2)); [$a] now $([F]::R("$p\$a")); list $([F]::Ls($p))"
        "   move x -> [$b]: $([F]::W("$p\x", 'x', 1)) $([F]::Mv("$p\x", "$p\$b")); list $([F]::Ls($p))"
        "   delete [$b]: $([F]::Del("$p\$b")); [$a] now $([F]::R("$p\$a")); list $([F]::Ls($p))"
        "   dir [d$b]: $([F]::Dir("$p\d$b")); find $([F]::F1("$p\d$b")); list $([F]::Ls($p))"
    }
}
} | Out-File -LiteralPath $out -Encoding utf8 -Width 4000
exit 0

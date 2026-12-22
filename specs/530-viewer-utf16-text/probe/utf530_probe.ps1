<#
.SYNOPSIS
    Feature 530: UTF-16 and UTF-8 text in the internal viewer (shown as text, find, selection, wrap),
    in Find Files ("Containing") and letters outside the code page in the DB Viewer's Find.

.DESCRIPTION
    Three kinds of rows; every row runs its own instance of the program.
      V-*   the internal viewer (Alt+F3, CM_ALTVIEW 753) on one file. Steps: the window title names the
            encoding; Select All + Find pre-fills the Find field from the selection (what the viewer
            really selected and how it decodes it); Find / F3 / Shift+F3, then the pre-filled field shows
            what was found. "Auto-Copy Selection" is off: the clipboard is never touched.
      P-*   two files with the same text in two encodings: the client areas (PrintWindow) must be equal
            pixel for pixel (wrap off / on, after End, after Select All).
      F-*   Find Files over one folder that holds the same text in every encoding; the names in the result
            list are read and compared with the expected ones.
      D-*   DB Viewer (F3 on a .csv): Find, then Find Next until "not found"; the number of hits is
            compared with the expected one.
    MUST run through tools\run_on_hidden_desktop.ps1. Registry exported, restored and verified.
    Not driven here (clipboard, mouse drag, real keyboard): owed to a person.
#>
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$Exe,
    [string]$Label,
    [string]$OutFile,
    [string[]]$Only,
    [string]$Lib,
    [string]$PicDir
)
$ErrorActionPreference = 'Stop'
$Exe = (Resolve-Path -LiteralPath $Exe).Path
if (-not $Lib) { $Lib = Join-Path $PSScriptRoot '..\..\098-long-path-overruns\probe\fix_probe_lib.ps1' }
if ($Only) { $Only = @($Only | ForEach-Object { $_ -split ',' } | ForEach-Object { $_.Trim() }) }
function Want([string]$n) { return (-not $Only) -or (@($Only | Where-Object { $n -like $_ }).Count -gt 0) }
function Foreign { return @(Get-Process tandemcommander -ErrorAction SilentlyContinue | Where-Object { $_.Path -ine $Exe }) }
$others = Foreign
if ($others.Count) { Write-Output ('NOT RUN: another tandemcommander.exe is running: ' + (($others | ForEach-Object { $_.Path }) -join '; ')); exit 3 }

. $Lib
Add-Type -AssemblyName System.Drawing
if (-not ('Pr530' -as [type])) {
    Add-Type -ReferencedAssemblies System.Drawing -TypeDefinition @'
using System;
using System.Drawing;
using System.Drawing.Imaging;
using System.Runtime.InteropServices;
public static class Pr530
{
    [StructLayout(LayoutKind.Sequential)] public struct RECT { public int L, T, R, B; }
    [DllImport("user32.dll")] static extern bool GetClientRect(IntPtr h, out RECT r);
    [DllImport("user32.dll")] static extern bool PrintWindow(IntPtr h, IntPtr dc, uint f);
    [DllImport("user32.dll")] static extern IntPtr SendMessageTimeoutW(IntPtr h, uint m, IntPtr w, IntPtr l, uint f, uint t, out IntPtr r);
    [DllImport("user32.dll")] static extern uint GetWindowThreadProcessId(IntPtr h, out uint pid);
    [DllImport("kernel32.dll")] static extern IntPtr OpenProcess(uint a, bool i, uint pid);
    [DllImport("kernel32.dll")] static extern bool CloseHandle(IntPtr h);
    [DllImport("kernel32.dll")] static extern IntPtr VirtualAllocEx(IntPtr p, IntPtr a, IntPtr n, uint t, uint pr);
    [DllImport("kernel32.dll")] static extern bool VirtualFreeEx(IntPtr p, IntPtr a, IntPtr n, uint t);
    [DllImport("kernel32.dll")] static extern bool WriteProcessMemory(IntPtr p, IntPtr a, byte[] b, IntPtr n, out IntPtr w);
    [DllImport("kernel32.dll")] static extern bool ReadProcessMemory(IntPtr p, IntPtr a, byte[] b, IntPtr n, out IntPtr w);
    [DllImport("user32.dll")] public static extern bool SetWindowPos(IntPtr h, IntPtr a, int x, int y, int cx, int cy, uint f);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern IntPtr SendMessageW(IntPtr h, uint m, IntPtr w, System.Text.StringBuilder l);
    public static string ComboItem(IntPtr h, int i) { var b = new System.Text.StringBuilder(1000); return SendMessageW(h, 0x148, (IntPtr)i, b).ToInt64() < 0 ? null : b.ToString(); }
    public static Bitmap Shot(IntPtr h)
    {
        RECT r; GetClientRect(h, out r);
        var b = new Bitmap(Math.Max(1, r.R), Math.Max(1, r.B), PixelFormat.Format32bppRgb);
        using (var g = Graphics.FromImage(b)) { IntPtr dc = g.GetHdc(); PrintWindow(h, dc, 3); g.ReleaseHdc(dc); }
        return b;
    }
    // number of different pixels (-1: another size); 'ink' = pixels that differ from the first one
    public static int Diff(Bitmap a, Bitmap b, out int ink)
    {
        ink = 0;
        if (a.Width != b.Width || a.Height != b.Height) return -1;
        var ra = a.LockBits(new Rectangle(0, 0, a.Width, a.Height), ImageLockMode.ReadOnly, PixelFormat.Format32bppRgb);
        var rb = b.LockBits(new Rectangle(0, 0, b.Width, b.Height), ImageLockMode.ReadOnly, PixelFormat.Format32bppRgb);
        int n = a.Width * a.Height; var pa = new int[n]; var pb = new int[n];
        Marshal.Copy(ra.Scan0, pa, 0, n); Marshal.Copy(rb.Scan0, pb, 0, n);
        a.UnlockBits(ra); b.UnlockBits(rb);
        int d = 0;
        for (int i = 0; i < n; i++) { if ((pa[i] & 0xFFFFFF) != (pb[i] & 0xFFFFFF)) d++; if ((pa[i] & 0xFFFFFF) != (pa[n - 1] & 0xFFFFFF)) ink++; }
        return d;
    }
    public static string[] Items(IntPtr lv)
    {
        IntPtr res; SendMessageTimeoutW(lv, 0x1004, IntPtr.Zero, IntPtr.Zero, 0, 5000, out res);
        int n = (int)res.ToInt64(); var o = new string[n]; uint pid; GetWindowThreadProcessId(lv, out pid);
        IntPtr p = OpenProcess(0x0438, false, pid);
        IntPtr mem = VirtualAllocEx(p, IntPtr.Zero, (IntPtr)4096, 0x3000, 4);
        for (int i = 0; i < n; i++)
        {
            var it = new byte[88];                                   // LVITEMW x64
            BitConverter.GetBytes(1).CopyTo(it, 0); BitConverter.GetBytes(i).CopyTo(it, 4);
            BitConverter.GetBytes(mem.ToInt64() + 256).CopyTo(it, 24); BitConverter.GetBytes(1000).CopyTo(it, 32);
            IntPtr w; WriteProcessMemory(p, mem, it, (IntPtr)it.Length, out w);
            SendMessageTimeoutW(lv, 0x1073, (IntPtr)i, mem, 0, 5000, out res);   // LVM_GETITEMTEXTW
            var t = new byte[2000]; ReadProcessMemory(p, (IntPtr)(mem.ToInt64() + 256), t, (IntPtr)t.Length, out w);
            string s = System.Text.Encoding.Unicode.GetString(t); int z = s.IndexOf('\0'); o[i] = z >= 0 ? s.Substring(0, z) : s;
        }
        VirtualFreeEx(p, mem, IntPtr.Zero, 0x8000); CloseHandle(p);
        return o;
    }
}
'@
}
$Root = $TempRoot + '\tcutf530'
$StartDir = $Root + '\start'
$ViewerClass = "Salamander's Viewer Window"

# ---- texts (the script is pure ASCII) --------------------------------------------------
function U([string]$s) { return [regex]::Replace($s, '\{([0-9A-F]+)\}', { param($m) [char]::ConvertFromUtf32([Convert]::ToInt32($m.Groups[1].Value, 16)) }) }
$RuLow = U '{43F}{440}{438}{432}{435}{442}'            # privet
$RuUp = U '{41F}{420}{418}{412}{415}{422}'
$Smile = U '{1F600}'
$Kun = U 'p{159}{ED}li{161} {17E}lu{165}ou{10D}k{FD}'  # in 1250
$KunUp = U 'P{158}{CD}LI{160}'
$Cjk = U '{4E2D}{6587}{5B57}'
$Line1 = 'Hello ' + $RuLow + ' world'
$Mixed = "abc $RuLow $Cjk`r`n`tTab $Kun`r`nlast line $Smile end`r`n"
function Enc([string]$name, [string]$text, [switch]$NoBom) {
    switch ($name) {
        'le' { $e = New-Object Text.UnicodeEncoding($false, $true) }
        'be' { $e = New-Object Text.UnicodeEncoding($true, $true) }
        'u8' { $e = New-Object Text.UTF8Encoding($true) }
        'acp' { return , [Text.Encoding]::GetEncoding([int][Drv098f]::GetACP()).GetBytes($text) }
    }
    if ($NoBom) { return , $e.GetBytes($text) }
    return , [byte[]]($e.GetPreamble() + $e.GetBytes($text))
}

# ---- dialog helpers (446's) ------------------------------------------------------------
function Find-Btn([IntPtr]$Dlg, [int]$CtlId) { return (@([Drv098f]::Kids($Dlg) | Where-Object { [Drv098f]::Cls($_) -eq 'Button' -and [Drv098f]::GetDlgCtrlID($_) -eq $CtlId }) | Select-Object -First 1) }
function Get-Check([IntPtr]$Btn) {
    $res = [IntPtr]::Zero
    [void][Drv098f]::SendMessageTimeoutW($Btn, 0x00F0, [IntPtr]::Zero, [IntPtr]::Zero, 0, 5000, [ref]$res)
    return ($res.ToInt64() -eq 1)
}
function Set-Check([IntPtr]$Dlg, [int]$CtlId, [bool]$On) {
    $b = Find-Btn $Dlg $CtlId
    if (-not $b) { throw "check box $CtlId not found" }
    if (-not [Drv098f]::IsWindowEnabled($b)) { if ((Get-Check $b) -ne $On) { throw "check box $CtlId disabled and not $On" }; return }
    if ((Get-Check $b) -ne $On) { Click $b; Start-Sleep -Milliseconds 350 }
    if ((Get-Check $b) -ne $On) { throw "check box $CtlId did not change" }
}
function Set-Field([IntPtr]$Dlg, [int]$CtlId, [string]$T) {
    $f = Find-Ctl $Dlg $CtlId
    if ($f -eq [IntPtr]::Zero) { throw "field $CtlId not found" }
    [void][Drv098f]::SetText($f, $T, 5000)
}
function Get-Field([IntPtr]$Dlg, [int]$CtlId) {
    $f = Find-Ctl $Dlg $CtlId
    if ($f -eq [IntPtr]::Zero) { return '<no field>' }
    return [Drv098f]::GetText($f, 5000)
}
function BoxText([IntPtr]$H) {
    $st = @([Drv098f]::Kids($H) | Where-Object { [Drv098f]::GetDlgCtrlID($_) -eq 2477 }) | Select-Object -First 1
    if ($st) { return ([Drv098f]::GetText($st, 5000) -replace '\s+', ' ') }
    return (WinDesc $H)
}
# answers the boxes over $Keep; returns their texts
function Serve-Box([int]$Id, $Keep = @(), [double]$Seconds = 15) {
    $msgs = @(); $idleSince = $null; $seen = @{}
    $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($sw.Elapsed.TotalSeconds -lt $Seconds -and (Test-Alive $Id)) {
        $wins = @(Get-Tops $Id | Where-Object { [Drv098f]::Cls($_) -ne $MainClass -and $Keep -notcontains $_ -and [Drv098f]::IsWindowVisible($_) })
        if (-not $wins.Count) {
            if ($null -eq $idleSince) { $idleSince = $sw.Elapsed.TotalSeconds }
            if ($sw.Elapsed.TotalSeconds - $idleSince -gt 1.2) { break }
            Start-Sleep -Milliseconds 100; continue
        }
        $idleSince = $null
        foreach ($h in $wins) {
            if (-not [Drv098f]::IsWindow($h) -or -not [Drv098f]::IsWindowEnabled($h)) { continue }
            $d = WinDesc $h
            if ($d -match $FatalRx) { $script:RowFatal = $d; return , @($msgs + $d) }
            $key = $h.ToInt64()
            if (-not $seen.ContainsKey($key)) { $seen[$key] = $sw.Elapsed.TotalSeconds; continue }
            if ($sw.Elapsed.TotalSeconds - [double]$seen[$key] -lt 0.4) { continue }
            $seen.Remove($key)
            $msgs += (BoxText $h)
            $btn = Buttons $h; $pick = $null
            foreach ($w in @(6, 1)) { if (-not $pick) { $pick = $btn | Where-Object { [Drv098f]::GetDlgCtrlID($_) -eq $w } | Select-Object -First 1 } }
            if ($pick) { Click $pick } else { Close-Win $h }
            Start-Sleep -Milliseconds 400
        }
        Start-Sleep -Milliseconds 120
    }
    return , $msgs
}
function Run-Row([string]$Case, [scriptblock]$Body) {
    if (-not (Want $Case)) { return }
    if ((Foreign).Count) { Row $Case 'RUN' 'NOT DRIVEN' 'the maintainer''s own instance runs now'; return }
    & cmd.exe /c "reg delete `"$RegKey`" /f >nul 2>&1"
    if ($existed) { & cmd.exe /c "reg import `"$backup`" >nul 2>&1" }
    Set-Config
    $v = "$RegKey\Settings\Viewer"
    & reg.exe add $v /v 'Auto-Copy Selection' /t REG_DWORD /d 0 /f | Out-Null      # never touch the clipboard
    & reg.exe add $v /v 'Viewer Use Custom Font' /t REG_DWORD /d 1 /f | Out-Null
    & reg.exe add $v /v 'Viewer Font' /t REG_SZ /d 'Consolas,-13,400,0,238,0,0,0,1' /f | Out-Null
    & reg.exe add $v /v 'Wrap Text' /t REG_DWORD /d ([int][bool]$script:Wrap) /f | Out-Null
    $before = Reports; $script:RowId = 0; $script:RowFatal = $null
    try { & $Body }
    catch {
        Row $Case 'ERROR' 'FAIL' ($_.Exception.Message + ' @ ' + (($_.ScriptStackTrace -split "`n")[0]))
        if ($script:RowId -and (Test-Alive $script:RowId)) { foreach ($h in @(Get-Tops $script:RowId | Where-Object { [Drv098f]::Cls($_) -ne $MainClass })) { Close-Win $h } }
    }
    finally { if ($script:RowId) { End-Row $Case $script:RowId $script:RowFatal $before } }
}

# ---- the viewer --------------------------------------------------------------------------
function Open-View([int]$Id, [string]$FileName) {
    Key $Id 0x24; Key $Id 0x28; Start-Sleep -Milliseconds 300
    $view = Open-ByCmd $Id 753 15
    if ($view -eq [IntPtr]::Zero) { throw 'Alt+F3 (753) opened no window' }
    Start-Sleep -Milliseconds 800
    if ([Drv098f]::Cls($view) -ne $ViewerClass) { throw ("not the internal viewer: " + (WinDesc $view)) }
    return $view
}
function Cmd([IntPtr]$V, [int]$C) { [void][Drv098f]::PostMessageW($V, 0x0111, [IntPtr]$C, [IntPtr]::Zero); Start-Sleep -Milliseconds 350 }
function Open-Find([int]$Id, [IntPtr]$View) {
    $known = Get-Tops $Id
    [void][Drv098f]::PostMessageW($View, 0x0111, [IntPtr]6063, [IntPtr]::Zero)
    $dlg = Wait-NewWin $Id $known 10
    if ($dlg -eq [IntPtr]::Zero) { throw 'CM_FINDSET opened no window' }
    Start-Sleep -Milliseconds 300
    return $dlg
}
function Seed([int]$Id, [IntPtr]$View) { $d = Open-Find $Id $View; $t = Get-Field $d 6125; Close-Win $d; Start-Sleep -Milliseconds 300; return $t }
$NotFoundRx = 'Cannot find|not found'
# $Steps: hashtables with S = title | cmd | seed | find | next | prev
function View-Row([string]$Case, [byte[]]$Bytes, $Steps) {
    Run-Row $Case {
        $d = "$Root\$Case"; NewDir $d; [IO.File]::WriteAllBytes($LP + "$d\t.txt", $Bytes)
        $id = Start-Tc $d; $script:RowId = $id
        $view = Open-View $id 't.txt'
        $ok = $true; $facts = @()
        foreach ($st in $Steps) {
            switch ($st.S) {
                'title' { $t = [Drv098f]::Txt($view); $k = $t -match $st.Want; $facts += ("title '{0}' (wanted /{1}/){2}" -f (Tail $t 40), $st.Want, $(if ($k) { '' } else { ' BAD' })) }
                'cmd' { foreach ($c in @($st.Ids)) { Cmd $view $c }; $m = Serve-Box $id @($view) 6; $k = -not $m.Count; if (-not $k) { $facts += ('cmd asked: ' + (Esc ($m -join ' || ')) + ' BAD') } }
                { $_ -eq 'dbl' -or $_ -eq 'drag' } {               # posted mouse messages at the character cells X,Y (to X2,Y2)
                    $w = 7; $h = 15                                  # Consolas 13 px, set by Run-Row
                    $at = { param($cx, $cy) [IntPtr]([int](3 + ($cx + 0.2) * $w) + ([int](($cy + 0.5) * $h) -shl 16)) }
                    if ($st.S -eq 'dbl') { [void][Drv098f]::PostMessageW($view, 0x0203, [IntPtr]1, (& $at $st.X $st.Y)) }
                    else {
                        [void][Drv098f]::PostMessageW($view, 0x0201, [IntPtr]1, (& $at $st.X $st.Y)); Start-Sleep -Milliseconds 100
                        [void][Drv098f]::PostMessageW($view, 0x0200, [IntPtr]1, (& $at $st.X2 $st.Y2)); Start-Sleep -Milliseconds 100
                        [void][Drv098f]::PostMessageW($view, 0x0202, [IntPtr]0, (& $at $st.X2 $st.Y2))
                    }
                    Start-Sleep -Milliseconds 400; $k = $true
                }
                'seed' { $t = Seed $id $view; $k = $t -ceq $st.Want; $facts += ("selection '{0}'{1}" -f (Esc $t), $(if ($k) { '' } else { " BAD, wanted '" + (Esc $st.Want) + "'" })) }
                default {
                    if ($st.S -eq 'find') {
                        $dlg = Open-Find $id $view
                        Set-Check $dlg 6124 $false
                        Set-Check $dlg 6127 ([bool]$st.Hex)
                        Set-Check $dlg 6124 ([bool]$st.Regexp)
                        Set-Check $dlg 6122 ([bool]$st.Whole)
                        Set-Check $dlg 6123 ([bool]$st.Case)
                        Set-Field $dlg 6125 $st.Text
                        Click-Ok $dlg; Start-Sleep -Milliseconds 500
                        $m = Serve-Box $id @($dlg, $view) 12
                        if ([Drv098f]::IsWindow($dlg) -and [Drv098f]::IsWindowVisible($dlg)) { Close-Win $dlg; Start-Sleep -Milliseconds 300 }
                        $what = "find '" + (Esc $st.Text) + "'"
                    }
                    else {
                        Cmd $view $(if ($st.S -eq 'next') { 6064 } else { 6065 })
                        $m = Serve-Box $id @($view) 12
                        $what = $st.S
                    }
                    if ($null -eq $st.Want) { $k = ($m.Count -gt 0) -and (($m -join ' ') -match $NotFoundRx); $facts += ("{0}: {1}{2}" -f $what, $(if ($m.Count) { "box '" + (Esc ($m -join ' || ')) + "'" } else { 'no box' }), $(if ($k) { '' } else { ' BAD, wanted not found' })) }
                    else {
                        $t = Seed $id $view
                        $k = (-not $m.Count) -and ($t -ceq $st.Want)
                        $facts += ("{0}: {1}selected '{2}'{3}" -f $what, $(if ($m.Count) { "box '" + (Esc ($m -join ' || ')) + "', " } else { '' }), (Esc $t), $(if ($k) { '' } else { " BAD, wanted '" + (Esc $st.Want) + "'" }))
                    }
                }
            }
            $ok = $ok -and $k
            if ($script:RowFatal) { break }
        }
        if (-not $script:RowFatal) { $script:RowFatal = Fatal-Win $id }
        Row $Case 'RUN' (V ($ok -and -not $script:RowFatal)) ($facts -join '; ')
        if ([Drv098f]::IsWindow($view)) { [void][Drv098f]::PostMessageW($view, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero); Start-Sleep -Milliseconds 500 }
        [void](Serve-Box $id @() 5)
    }
}
# the same text in two encodings: equal pictures. $CmdsA / $CmdsB: commands sent before the picture
function Pic-Row([string]$Case, [byte[]]$A, [byte[]]$B, [int[]]$Cmds = @(), [int]$Width = 620, [int[]]$FirstA = @(), [switch]$Wrapped) {
    $script:Wrap = [bool]$Wrapped
    Run-Row $Case {
        $shots = @(); $n = 0; $msgs = @()
        foreach ($bytes in @($A, $B)) {
            $n++; $d = "$Root\$Case-$n"; NewDir $d; [IO.File]::WriteAllBytes($LP + "$d\t.txt", $bytes)
            $id = Start-Tc $d; $script:RowId = $id
            $view = Open-View $id 't.txt'
            [void][Pr530]::SetWindowPos($view, [IntPtr]::Zero, 40, 40, $Width, 420, 0x14)
            Start-Sleep -Milliseconds 500
            if ($n -eq 1) { foreach ($c in $FirstA) { Cmd $view $c } }
            foreach ($c in $Cmds) { Cmd $view $c }
            $msgs += (Serve-Box $id @($view) 6)
            $s = [Pr530]::Shot($view); $shots += $s
            if ($PicDir) { $s.Save((Join-Path $PicDir "$Case-$n.png")) }
            [void][Drv098f]::PostMessageW($view, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero); Start-Sleep -Milliseconds 600
            if ($n -eq 1) { Stop-Tc $id; $script:RowId = 0 }
        }
        $ink = 0; $diff = [Pr530]::Diff($shots[0], $shots[1], [ref]$ink)
        Row $Case 'RUN' (V ($diff -eq 0 -and $ink -gt 300 -and -not $msgs.Count)) ("client {0}x{1}: {2} different pixels, {3} inked{4}" -f $shots[0].Width, $shots[0].Height, $diff, $ink, $(if ($msgs.Count) { '; asked: ' + (Esc ($msgs -join ' || ')) } else { '' }))
        foreach ($s in $shots) { $s.Dispose() }
    }
    $script:Wrap = $false
}

# ---- Find Files --------------------------------------------------------------------------
$FindDir = $Root + '\find'
function Make-FindDir {
    NewDir $FindDir
    $t = "first line`r`nxx $Line1 yy`r`n$Smile $Kun`r`nlast`r`n"
    foreach ($e in 'le', 'be', 'u8') {
        [IO.File]::WriteAllBytes($LP + "$FindDir\$e.txt", (Enc $e $t))
        [IO.File]::WriteAllBytes($LP + "$FindDir\$e-nobom.txt", (Enc $e $t -NoBom))
    }
    [IO.File]::WriteAllBytes($LP + "$FindDir\acp.txt", (Enc 'acp' ("first line`r`nxx Hello world`r`n$Kun`r`n")))
    [IO.File]::WriteAllBytes($LP + "$FindDir\none.txt", (Enc 'u8' "nothing here`r`n" -NoBom))
    # a UTF-8 text whose letters begin only after the sample of the detection
    [IO.File]::WriteAllBytes($LP + "$FindDir\u8late.txt", (Enc 'u8' (((('x' * 60) + "`r`n") * 400) + $t) -NoBom))
    # UTF-16 text inside a binary file
    [IO.File]::WriteAllBytes($LP + "$FindDir\bin.txt", [byte[]](@(1, 0, 0, 0, 2, 3, 0, 0) + (Enc 'le' $Line1 -NoBom) + @(0, 0, 0, 0)))
}
$AllU = @('be-nobom.txt', 'be.txt', 'bin.txt', 'le-nobom.txt', 'le.txt', 'u8-nobom.txt', 'u8.txt', 'u8late.txt')
$AllT = @($AllU | Where-Object { $_ -ne 'bin.txt' })          # the files with the whole text
function Grep-Row([string]$Case, $Searches, [string]$Dir = $FindDir) {
    Run-Row $Case {
        $id = Start-Tc $Dir; $script:RowId = $id
        $dlg = Open-ByCmd $id 741 15
        if ($dlg -eq [IntPtr]::Zero) { throw 'Find (741) opened no window' }
        Start-Sleep -Milliseconds 600
        Set-Field $dlg 2501 $Dir; Set-Field $dlg 2505 '*.txt'; Set-Check $dlg 2508 $true
        $lv = @([Drv098f]::Kids($dlg) | Where-Object { [Drv098f]::Cls($_) -eq 'SysListView32' }) | Select-Object -First 1
        $n = 0
        foreach ($s in $Searches) {
            $n++
            Set-Check $dlg 2513 $false; Set-Check $dlg 2516 $false
            if ($s.Hex) { Set-Check $dlg 2516 $true }
            if ($s.Regexp) { Set-Check $dlg 2513 $true }
            Set-Check $dlg 2514 ([bool]$s.Whole); Set-Check $dlg 2515 ([bool]$s.Case)
            Set-Field $dlg 2504 $s.Text
            $idle = [Drv098f]::GetText((Find-Btn $dlg 1), 5000)
            Click (Find-Btn $dlg 1); Start-Sleep -Milliseconds 900
            $sw = [Diagnostics.Stopwatch]::StartNew(); $hung = ''
            while ([Drv098f]::GetText((Find-Btn $dlg 1), 5000) -ne $idle) { if ($sw.Elapsed.TotalSeconds -gt 15) { $hung = '; NOT FINISHED in 15 s'; break }; Start-Sleep -Milliseconds 200 }
            $m = Serve-Box $id @($dlg) 15; Start-Sleep -Milliseconds 300
            $got = @([Pr530]::Items($lv) | Sort-Object); $want = @($s.Want | Sort-Object)
            $ok = (($got -join ',') -ceq ($want -join ',')) -and -not $m.Count -and -not $hung
            Row $Case ("" + $n) (V $ok) ("'{0}'{1}{2}{3}{4}: found [{5}]{6}{7}" -f (Esc $s.Text), $(if ($s.Regexp) { ' regexp' }), $(if ($s.Whole) { ' whole' }), $(if ($s.Case) { ' case' }), $(if ($s.Hex) { ' hex' }), ($got -join ' '), $(if ($ok) { '' } else { ', wanted [' + ($want -join ' ') + ']' + $hung }), $(if ($m.Count) { '; asked: ' + (Esc ($m -join ' || ')) } else { '' }))
            if ($script:RowFatal -or $hung) { break }
        }
        if (-not $script:RowFatal) { $script:RowFatal = Fatal-Win $id }
        if ($hung) { Click (Find-Btn $dlg 1); Start-Sleep -Milliseconds 800 }      # Stop
        Close-Win $dlg; Start-Sleep -Milliseconds 400
        [void](Serve-Box $id @() 5)
    }
}

# ---- DB Viewer ---------------------------------------------------------------------------
function Db-Row([string]$Case, [byte[]]$Bytes, $Searches) {
    Run-Row $Case {
        $d = "$Root\$Case"; NewDir $d; [IO.File]::WriteAllBytes($LP + "$d\t.csv", $Bytes)
        $id = Start-Tc $d; $script:RowId = $id
        $n = 0
        foreach ($s in $Searches) {
            $n++
            Key $id 0x24; Key $id 0x28; Start-Sleep -Milliseconds 200
            $view = Open-ByCmd $id 742 15                       # a fresh window: the search starts at the first cell
            if ($view -eq [IntPtr]::Zero -or [Drv098f]::Cls($view) -notlike 'DBVIEWER*') { throw ('F3 opened no DB Viewer: ' + (WinDesc $view)) }
            Start-Sleep -Milliseconds 700
            $known = Get-Tops $id
            [void][Drv098f]::PostMessageW($view, 0x0111, [IntPtr]10007, [IntPtr]::Zero)
            $dlg = Wait-NewWin $id $known 10
            if ($dlg -eq [IntPtr]::Zero) { throw 'CM_FIND opened no window' }
            Set-Check $dlg 12306 ([bool]$s.Regexp); Set-Check $dlg 12304 ([bool]$s.Whole); Set-Check $dlg 12305 ([bool]$s.Case)
            Set-Field $dlg 12301 $s.Text
            $held = Get-Field $dlg 12301
            if ($s.Hist) {                                      # an entry the previous search left in the list
                $combo = @([Drv098f]::Kids($dlg) | Where-Object { [Drv098f]::GetDlgCtrlID($_) -eq 12301 }) | Select-Object -First 1
                $h = [Pr530]::ComboItem($combo, 0); if ($h -cne $s.Hist) { $held = "history '" + $h + "'" }
            }
            Click-Ok $dlg
            $hits = 0; $box = ''
            while ($hits -lt 20) {
                Start-Sleep -Milliseconds 300
                $m = Serve-Box $id @($view) 10
                if ($m.Count) { $box = $m -join ' || '; break }
                $hits++
                [void][Drv098f]::PostMessageW($view, 0x0111, [IntPtr]10008, [IntPtr]::Zero)    # CM_FIND_NEXT
            }
            $ok = ($hits -eq $s.Hits) -and ($held -ceq $s.Text) -and ($box -match $NotFoundRx) -and $box.Contains($s.Text)
            Row $Case ("" + $n) (V $ok) ("'{0}'{1}{2}{3}: {4} hits (wanted {5}), then '{6}'" -f (Esc $s.Text), $(if ($s.Regexp) { ' regexp' }), $(if ($s.Whole) { ' whole' }), $(if ($s.Case) { ' case' }), $hits, $s.Hits, (Esc $box))
            [void][Drv098f]::PostMessageW($view, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero); Start-Sleep -Milliseconds 600
            if ($script:RowFatal) { break }
        }
        if (-not $script:RowFatal) { $script:RowFatal = Fatal-Win $id }
        [void](Serve-Box $id @() 5)
    }
}

# an entry the program wrote (the registry holds Unicode) is offered as it was typed
function DbHist-Row([string]$Case, [string]$Entry) {
    Run-Row $Case {
        [Microsoft.Win32.Registry]::SetValue(($RegKey -replace '^HKCU', 'HKEY_CURRENT_USER') + '\Settings\Plugins Configuration\DBVIEWER\Find History', '1', $Entry)
        $d = "$Root\$Case"; NewDir $d; [IO.File]::WriteAllBytes($LP + "$d\t.csv", (Enc 'u8' "a,b`r`n1,2`r`n"))
        $id = Start-Tc $d; $script:RowId = $id
        Key $id 0x24; Key $id 0x28; Start-Sleep -Milliseconds 200
        $view = Open-ByCmd $id 742 15; Start-Sleep -Milliseconds 700
        $known = Get-Tops $id
        [void][Drv098f]::PostMessageW($view, 0x0111, [IntPtr]10007, [IntPtr]::Zero)
        $dlg = Wait-NewWin $id $known 10; Start-Sleep -Milliseconds 300
        $combo = @([Drv098f]::Kids($dlg) | Where-Object { [Drv098f]::GetDlgCtrlID($_) -eq 12301 }) | Select-Object -First 1
        $h = [Pr530]::ComboItem($combo, 0)
        Row $Case 'RUN' (V ($h -ceq $Entry)) ("history entry '{0}' (wanted '{1}')" -f (Esc $h), (Esc $Entry))
        Close-Win $dlg; Start-Sleep -Milliseconds 300
        [void][Drv098f]::PostMessageW($view, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero); Start-Sleep -Milliseconds 600
        [void](Serve-Box $id @() 5)
    }
}
# time to open a large file, to go to its end, and to answer after that (the thread of the viewer)
function Big-Row([string]$Case, [byte[]]$Mark, [byte[]]$Block, [int]$Times, [int]$LimitMs) {
    Run-Row $Case {
        $d = "$Root\$Case"; NewDir $d
        $f = [IO.File]::Create($LP + "$d\t.txt"); $f.Write($Mark, 0, $Mark.Length)
        foreach ($i in 1..$Times) { $f.Write($Block, 0, $Block.Length) }; $size = $f.Length; $f.Close()
        $id = Start-Tc $d; $script:RowId = $id
        Key $id 0x24; Key $id 0x28; Start-Sleep -Milliseconds 300
        $sw = [Diagnostics.Stopwatch]::StartNew()
        $view = Open-ByCmd $id 753 30
        $r = [IntPtr]::Zero; [void][Drv098f]::SendMessageTimeoutW($view, 0, [IntPtr]::Zero, [IntPtr]::Zero, 0, 30000, [ref]$r)
        $open = $sw.ElapsedMilliseconds; $sw.Restart()
        [void][Drv098f]::PostMessageW($view, 0x0111, [IntPtr]6057, [IntPtr]::Zero)
        [void][Drv098f]::SendMessageTimeoutW($view, 0, [IntPtr]::Zero, [IntPtr]::Zero, 0, 30000, [ref]$r)
        $end = $sw.ElapsedMilliseconds
        Row $Case 'RUN' (V ($open -lt $LimitMs -and $end -lt $LimitMs)) ("{0:N0} MB: open {1} ms, to the end {2} ms; title '{3}'" -f ($size / 1MB), $open, $end, (Tail ([Drv098f]::Txt($view)) 30))
        [void][Drv098f]::PostMessageW($view, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero); Start-Sleep -Milliseconds 500
    }
}

# ---- main --------------------------------------------------------------------------------
$backup = Join-Path $env:TEMP 'tcutf530_backup.reg'
$script:Wrap = $false
$existed = Backup-Reg $backup
$restored = $false; $nf = 0
try {
    if ([IO.Directory]::Exists($LP + $Root)) { [IO.Directory]::Delete($LP + $Root, $true) }
    NewDir $StartDir; WriteFile "$StartDir\a.txt" 'A'
    Make-FindDir
    Out ("utf530_probe {0}" -f $Label)
    Out ("Program : {0}" -f $Exe)
    Out ("Date    : {0}; ACP {1}; registry key existed {2}" -f (Get-Date -Format 'yyyy-MM-dd HH:mm'), [Drv098f]::GetACP(), $existed)
    Out ''
    . (Join-Path $PSScriptRoot 'utf530_rows.ps1')
}
catch { Out ('PROBE ERROR: ' + $_.Exception.Message + ' @ ' + $_.ScriptStackTrace); $script:Err = $true }
finally {
    foreach ($p in @($Started)) { if (Test-Alive $p) { Stop-Process -Id $p -Force } }
    Start-Sleep -Milliseconds 600
    while ((Foreign).Count) { Out 'Registry: waiting, another instance runs'; Start-Sleep -Seconds 20 }
    $restored = Restore-Reg $backup $existed
    if ($restored -and (Test-Path -LiteralPath $backup)) { Remove-Item -LiteralPath $backup -Force }
    try { if ([IO.Directory]::Exists($LP + $Root)) { [IO.Directory]::Delete($LP + $Root, $true) } } catch { Out ("Fixture: could not delete $Root : " + $_.Exception.Message) }
    $np = @($script:Rows | Where-Object { $_.Verdict -eq 'PASS' }).Count
    $nf = @($script:Rows | Where-Object { $_.Verdict -eq 'FAIL' }).Count
    $nn = @($script:Rows | Where-Object { $_.Verdict -eq 'NOT DRIVEN' }).Count
    Out ''
    Out ("Rows: PASS {0}, FAIL {1}, NOT DRIVEN {2}. Left running: {3}; registry restored+identical: {4}" -f $np, $nf, $nn, @($Started | Where-Object { Test-Alive $_ }).Count, $restored)
    if ($OutFile) { [IO.File]::WriteAllLines($OutFile, [string[]]$script:Lines, (New-Object Text.UTF8Encoding($true))) }
}
exit $nf

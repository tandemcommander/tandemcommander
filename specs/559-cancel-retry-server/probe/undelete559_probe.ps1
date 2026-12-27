<#
.SYNOPSIS
    Feature 559 probe: Undelete restores a large file, a write in its middle fails and the user presses Retry.

.DESCRIPTION
    Runs on a hidden desktop (tools\run_on_hidden_desktop.ps1). bigimage.py makes an exFAT disk image (a file) with one deleted file whose bytes say their
    position; the program opens it as "del:<image>\{All Deleted Files}" and copies it (F5) to a folder. As soon as the target file exists the probe locks one
    byte in its second half: the write that comes to it fails. The message is answered with Retry after the lock is gone.
      RETRY   PASS = that message came and the file ends whole: the same SHA-256
      CANCEL  the same, the first Retry while the byte is still locked (the message comes again), then Cancel: the program goes on
      LIFE    the program ends by itself, no crash report
#>
param([Parameter(Mandatory = $true)][string]$Exe, [string]$Label = '', [int]$Megabytes = 384)
$ErrorActionPreference = 'Stop'
$Exe = (Resolve-Path -LiteralPath $Exe).Path; $Only = $null; $ExFat = ''
if (@(Get-Process tandemcommander -ErrorAction SilentlyContinue).Count) { Write-Output 'REFUSED: tandemcommander.exe already runs'; exit 99 }
. (Join-Path $PSScriptRoot '..\..\098-long-path-overruns\probe\fix_probe_lib.ps1')
$t557 = [IO.File]::ReadAllText((Join-Path $PSScriptRoot '..\..\557-mark-without-freeze\probe\mark557_probe.ps1'))
Add-Type -TypeDefinition ([regex]::Match($t557, "(?s)Add-Type -TypeDefinition @'\r?\n(.*?)\r?\n'@").Groups[1].Value)
$from = $t557.IndexOf('$Root = $TempRoot'); $to = $t557.IndexOf('$backup = Join-Path')
. ([scriptblock]::Create($t557.Substring($from, $to - $from).Replace("'\tc557p'", "'\tc559\u'")))
Add-Type -TypeDefinition @'
using System;
using System.IO;
using System.Runtime.InteropServices;
using System.Threading;
public static class Lock559
{
    [DllImport("kernel32.dll", CharSet = CharSet.Unicode)] static extern IntPtr CreateFileW(string n, uint a, uint s, IntPtr p, uint d, uint f, IntPtr t);
    [DllImport("kernel32.dll")] static extern bool LockFile(IntPtr h, uint lo, uint hi, uint nlo, uint nhi);
    [DllImport("kernel32.dll")] static extern bool CloseHandle(IntPtr h);
    static IntPtr held = new IntPtr(-1);
    public static volatile bool Locked;
    public static void Start(string name, long at)
    {
        Locked = false;
        Thread t = new Thread(delegate() {
            for (DateTime end = DateTime.Now.AddSeconds(60); DateTime.Now < end; )
            {
                IntPtr h = CreateFileW(name, 0x80000000, 7, IntPtr.Zero, 3, 0, IntPtr.Zero);
                if (h.ToInt64() == -1) continue;
                held = h; Locked = LockFile(h, (uint)at, (uint)(at >> 32), 1, 0); return;
            }
        });
        t.IsBackground = true; t.Start();
    }
    public static void End() { if (held.ToInt64() != -1) CloseHandle(held); held = new IntPtr(-1); }
}
'@
function Size([string]$f) { $i = New-Object IO.FileInfo $f; if ($i.Exists) { return $i.Length } else { return 0 } }
# copies the file; the first message with Retry gets the buttons of $press, one after another ("free" = the lock is taken away before the button)
function Restore559([string]$c, [string[]]$press) {
    $o = "$Root\$c"; NewDir $o; $f = "$o\big.bin"; $script:Retries = 0; $said = @(); $n = 0; $quiet = $null; $seen = @{}
    Post-Cmd (Get-Main $id) 842; Start-Sleep -Milliseconds 1500
    $dlg = Open-ByCmd $id 727 15; if ($dlg -eq [IntPtr]::Zero) { throw 'Copy (727) opened no window' }
    [void][Drv098f]::SetText((Find-Ctl $dlg 210), "$o\", 5000); [Lock559]::Start($f, [long]$Megabytes * 786432 + 12345); Click-Ok $dlg; $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($sw.Elapsed.TotalSeconds -lt 90) {
        $w = @(Get-Tops $id | Where-Object { [Drv098f]::Cls($_) -ne $MainClass })
        if (-not $w.Count) { if ($null -eq $quiet) { $quiet = $sw.Elapsed.TotalSeconds } elseif ($sw.Elapsed.TotalSeconds - $quiet -gt 2) { break }; Start-Sleep -Milliseconds 20; continue }
        $quiet = $null
        foreach ($h in $w) {
            $b = Buttons $h; $r = @($b | Where-Object { [Drv098f]::Txt($_) -match 'Retry' })[0]; $y = @($b | Where-Object { @(1, 6) -contains [Drv098f]::GetDlgCtrlID($_) })[0]
            if (-not $r -and -not $y -or -not [Drv098f]::IsWindowEnabled($h)) { continue }
            if (-not $seen[$h.ToInt64()]) { $seen[$h.ToInt64()] = $sw.ElapsedMilliseconds; continue }; if ($sw.ElapsedMilliseconds - $seen[$h.ToInt64()] -lt 400) { continue }
            $said += (FullText $h)
            if ($r) {
                $script:Retries++; if ($script:Retries -eq 1) { $script:At = Size $f }; $k = $press[[Math]::Min($n, $press.Count - 1)]; $n++; if ($k -like 'free*') { [Lock559]::End(); $k = $k.Substring(5) }
                if ($k -eq 'retry') { Click $r } else { Click (@($b | Where-Object { [Drv098f]::GetDlgCtrlID($_) -eq 2 })[0]) }
            }
            else { Click $y }
            [void]$seen.Remove($h.ToInt64()); Start-Sleep -Milliseconds 400
        }
        Start-Sleep -Milliseconds 20
    }
    [Lock559]::End(); $script:Said = $said -join ' || '; $script:Sec = [int]$sw.Elapsed.TotalSeconds; return $f
}

$backup = Join-Path $env:TEMP 'tc559\u_backup.reg'
$existed = Backup-Reg $backup
$restored = $false; $id = 0; $before = Reports; $t = [Diagnostics.Stopwatch]::StartNew()
try {
    Drop $Root; NewDir $StartDir; Set-Config
    Out ('undelete559_probe {0}: {1}, {2} MB' -f $Label, $Exe, $Megabytes)
    $sha = '' + (& python (Join-Path $PSScriptRoot 'bigimage.py') "$Root\big.ima" $Megabytes)
    $id = Start-Tc $StartDir
    [void](Do-ChangeDir $id ("del:$Root\big.ima\{All Deleted Files}")); [void](Serve $id 60 @(1, 6)); $loc = Get-Loc $id
    if ($loc -notlike '*{All Deleted Files}') { throw "the image is not open: $loc" }
    $f = Restore559 'RETRY' @('free retry'); $got = $(if ([IO.File]::Exists($f)) { (Get-FileHash -LiteralPath $f -Algorithm SHA256).Hash } else { 'no file' }); $zeros = '-'
    if ($got -ne $sha -and [IO.File]::Exists($f)) { $s = [IO.File]::OpenRead($f); $x = New-Object byte[] 4096; [void]$s.Read($x, 0, 4096); $s.Close(); $zeros = -not @($x | Where-Object { $_ }).Count }
    Row 'RETRY' 'RUN' (V ($Retries -eq 1 -and $got -eq $sha)) "the message with Retry $Retries times; size $(Size $f), the same content $($got -eq $sha), begins with zeros $zeros; $Sec s; messages: $(Say $Said)"
    $f = Restore559 'CANCEL' @('retry', 'free cancel'); $on = [Drv098f]::Send((Get-Main $id), 0, 0, 0, 5000) -and [Drv098f]::IsWindowEnabled((Get-Main $id))
    Row 'CANCEL' 'RUN' (V ($Retries -eq 2 -and $on)) "the message with Retry $Retries times; the main window can be used $on; the file is there $([IO.File]::Exists($f)), size $(Size $f); $Sec s; messages: $(Say $Said)"
    [void](Do-ChangeDir $id $StartDir)
}
catch { Row 'PROBE' 'ERROR' 'FAIL' ($_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
finally {
    [Lock559]::End()
    if ($id) { End-Row 'LIFE' $id (Fatal-Win $id) $before }
    foreach ($p in @($Started)) { if (Test-Alive $p) { Stop-Process -Id $p -Force } }
    Start-Sleep -Milliseconds 300
    $restored = Restore-Reg $backup $existed
    if ($restored -and (Test-Path -LiteralPath $backup)) { Remove-Item -LiteralPath $backup -Force }
    Drop $Root
    $np = @($script:Rows | Where-Object { $_.Verdict -eq 'PASS' }).Count; $nf = @($script:Rows | Where-Object { $_.Verdict -eq 'FAIL' }).Count
    Out ('Rows: PASS {0}, FAIL {1}; {2:N0} s; fixture removed: {3}; registry restored+identical: {4}' -f $np, $nf, $t.Elapsed.TotalSeconds, (-not [IO.Directory]::Exists($Root)), $restored)
}
exit $nf

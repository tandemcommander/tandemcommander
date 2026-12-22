<#
.SYNOPSIS
    Feature 530: time of a Find Files content search over ASCII files (many small ones and a few large
    ones), per kind of searched text. Release build; warm cache; the lowest of N runs counts.
    MUST run through tools\run_on_hidden_desktop.ps1. Registry exported, restored and verified.
#>
[CmdletBinding()]
param([Parameter(Mandatory = $true)][string]$Exe, [string]$Label, [string]$Lib, [int]$Runs = 5, [string]$Fixture)
$ErrorActionPreference = 'Stop'
$Exe = (Resolve-Path -LiteralPath $Exe).Path
if (-not $Lib) { $Lib = Join-Path $PSScriptRoot '..\..\098-long-path-overruns\probe\fix_probe_lib.ps1' }
if (@(Get-Process tandemcommander -ErrorAction SilentlyContinue).Count) { 'NOT RUN: tandemcommander.exe is running'; exit 3 }
. $Lib
$Root = $TempRoot + '\tcspeed530'; $StartDir = $Root + '\start'
if (-not $Fixture) { $Fixture = $Root + '\data' }
NewDir $StartDir; WriteFile "$StartDir\a.txt" 'A'
if (-not [IO.Directory]::Exists($Fixture)) {          # kept between the runs of the two builds
    $r = New-Object Random 530
    $words = 'alpha beta gamma delta int return void static const char buffer length Offset Window Handle size Name Path index count Value error result flags'.Split(' ')
    $sb = New-Object Text.StringBuilder
    while ($sb.Length -lt 400000) { [void]$sb.Append($words[$r.Next($words.Length)]); if ($r.Next(9) -eq 0) { [void]$sb.Append("`r`n") } else { [void]$sb.Append(' ') } }
    $all = [Text.Encoding]::ASCII.GetBytes($sb.ToString())
    foreach ($k in 0..39) { NewDir "$Fixture\small\$k" ; foreach ($i in 0..249) { $n = 2000 + $r.Next(20000); $o = $r.Next($all.Length - $n); $b = New-Object byte[] $n; [Array]::Copy($all, $o, $b, 0, $n); [IO.File]::WriteAllBytes("$Fixture\small\$k\f$i.txt", $b) } }
    NewDir "$Fixture\large"
    foreach ($i in 0..3) { $f = [IO.File]::Create("$Fixture\large\l$i.txt"); foreach ($j in 1..250) { $f.Write($all, 0, $all.Length) }; $f.Close() }
}
function Btn([IntPtr]$D, [int]$C) { return (@([Drv098f]::Kids($D) | Where-Object { [Drv098f]::Cls($_) -eq 'Button' -and [Drv098f]::GetDlgCtrlID($_) -eq $C }) | Select-Object -First 1) }
function Chk([IntPtr]$D, [int]$C, [bool]$On) { $b = Btn $D $C; $x = [IntPtr]::Zero; [void][Drv098f]::SendMessageTimeoutW($b, 0xF0, 0, 0, 0, 5000, [ref]$x); if (($x.ToInt64() -eq 1) -ne $On) { Click $b; Start-Sleep -Milliseconds 300 } }
$backup = Join-Path $env:TEMP 'tcspeed530_backup.reg'
$existed = Backup-Reg $backup
try {
    Set-Config
    Out ("speed530 {0}: {1}; {2} runs each, the lowest and the median" -f $Label, $Exe, $Runs)
    $id = Start-Tc $StartDir
    $dlg = Open-ByCmd $id 741 15; Start-Sleep -Milliseconds 500
    [void][Drv098f]::SetText((Find-Ctl $dlg 2505), '*.txt', 5000); Chk $dlg 2508 $true
    $acute = [string][char]0xE9; $zhe = [string][char]0x436
    foreach ($set in 'small', 'large') {
        [void][Drv098f]::SetText((Find-Ctl $dlg 2501), "$Fixture\$set", 5000)
        foreach ($t in @(@{ N = 'ascii'; T = 'needleless' }, @{ N = 'ascii case'; T = 'needleless'; C = $true }, @{ N = 'ascii whole'; T = 'needleless'; W = $true },
                         @{ N = 'e-acute'; T = "needl$acute" }, @{ N = 'cyrillic'; T = "need$zhe" }, @{ N = 'regexp'; T = 'need[lk]e+less'; R = $true })) {
            if ($set -eq 'large' -and $t.R) { $nr = 2 } else { $nr = $Runs }
            Chk $dlg 2513 ([bool]$t.R); Chk $dlg 2515 ([bool]$t.C); Chk $dlg 2514 ([bool]$t.W)
            [void][Drv098f]::SetText((Find-Ctl $dlg 2504), $t.T, 5000)
            $times = @()
            foreach ($i in 0..$nr) {
                $cpu0 = (Get-Process -Id $id).TotalProcessorTime.TotalMilliseconds
                $sw = [Diagnostics.Stopwatch]::StartNew()
                [void][Drv098f]::Send((Btn $dlg 1), 0xF5, 0, 0, 5000)
                while ($sw.Elapsed.TotalSeconds -lt 2 -and [Drv098f]::Txt((Btn $dlg 1)) -notmatch 'Sto&?p') { [Threading.Thread]::Sleep(1) }
                if ($sw.Elapsed.TotalSeconds -ge 2) { throw 'the search was not seen running' }
                do { [Threading.Thread]::Sleep(3) } while ($sw.Elapsed.TotalSeconds -lt 60 -and [Drv098f]::Txt((Btn $dlg 1)) -match 'Sto&?p')
                $ms = $sw.Elapsed.TotalMilliseconds
                if ($i) { $times += $ms }
                if ($i -eq 0) { $capt = [Drv098f]::Txt((Btn $dlg 1)) }
                Start-Sleep -Milliseconds 80
            }
            $s = @($times | Sort-Object)
            Out ("{0,-6} {1,-12} min {2,7:N0} ms   median {3,7:N0} ms   (button '{4}')" -f $set, $t.N, $s[0], $s[[int][Math]::Floor($s.Count / 2)], $capt)
        }
    }
    Close-Win $dlg; Stop-Tc $id
}
catch { Out ('ERROR ' + $_.Exception.Message + $_.ScriptStackTrace) }
finally {
    foreach ($p in @($Started)) { if (Test-Alive $p) { Stop-Process -Id $p -Force } }
    Start-Sleep -Milliseconds 500
    if (Restore-Reg $backup $existed) { Remove-Item -LiteralPath $backup -Force }
}

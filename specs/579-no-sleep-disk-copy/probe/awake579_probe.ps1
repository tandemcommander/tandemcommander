<#
.SYNOPSIS
    Feature 579 probe: the computer does not fall asleep by itself while an operation of the progress dialog works, and may while it only waits.

.DESCRIPTION
    Reads what every progress dialog asks of Windows and what Windows answers: the lines of the file TC_PROBE_KEEP_AWAKE names (debug builds:
    time, window, on | off, ok | refused). One program does all rows, one after another. A speed limit keeps a copy of a few hundred KB working for
    some seconds. Every row also says what is on the disk at the end.
      copy       30 files: on at the start, off at the end, nothing in between (not for every file)
      move       of 3 files on one disk, delete (not to the Recycle Bin), attrs (Change Attributes): on, off
      question   over an existing file: off while the question waits, on after Yes, off at the end
      error      a source that is locked: off while the error waits, on after Skip, off at the end
      pause      Pause: off; Resume: on
      menu       the menu of the Pause button, left open: off; closed: on
      cancelno   Cancel, its question waits: off; No: on, the copy is finished
      cancel     Cancel, Yes: off and never on again
      outside    cancelled from outside (the program exits): off
      queue      a second copy waits in the queue: nothing for it until the first one has ended, then on
      two        two copies at once: the pause of one and the end of the other do not touch each other
      minimize   Minimize stops the worker for a moment: off, and on again by itself
      requeue    the queue starts an operation while its menu is open, and the menu sends it back to the queue: off until its turn comes again
      wake       the message of Windows after a sleep: the request is made again
    A real sleep is never driven. MUST run through tools\run_on_hidden_desktop.ps1. Registry exported, restored and verified.
    Exit code = number of FAIL rows.

.EXAMPLE
    powershell -File tools\run_on_hidden_desktop.ps1 -Log <log> -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File specs\579-no-sleep-disk-copy\probe\awake579_probe.ps1 -Exe <...>\tandemcommander.exe"
#>
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$Exe,
    [string[]]$Only
)
$ErrorActionPreference = 'Stop'
$Exe = (Resolve-Path -LiteralPath $Exe).Path
if ($Only) { $Only = @($Only | ForEach-Object { $_ -split ',' } | ForEach-Object { $_.Trim() }) }
$others = @(Get-Process tandemcommander, tc_before579 -ErrorAction SilentlyContinue)
if ($others.Count) { Write-Output ('NOT RUN: the program already runs: ' + (($others | ForEach-Object { $_.Path }) -join '; ')); exit 3 }

. (Join-Path $PSScriptRoot '..\..\098-long-path-overruns\probe\fix_probe_lib.ps1')
$Root = $TempRoot + '\tc579\probe'
$StartDir = $Root + '\start'
$Log = $Root + '\awake.txt'
$Conf = "$RegKey\Settings\Configuration"

# ---- what the program asked for
# the lines since the row began: @{ T; Wnd; On; Ok }
function Lines {
    if (-not [IO.File]::Exists($Log)) { return @() }
    $fs = New-Object IO.FileStream($Log, [IO.FileMode]::Open, [IO.FileAccess]::Read, [IO.FileShare]::ReadWrite)
    try { $text = (New-Object IO.StreamReader($fs)).ReadToEnd() } finally { $fs.Dispose() }
    $all = @($text -split "`n" | Where-Object { $_ } | ForEach-Object { $f = $_ -split "`t"; [pscustomobject]@{ T = [long]$f[0]; Wnd = [Convert]::ToInt64($f[1], 16); On = $f[2]; Ok = $f[3] } })
    return @($all | Select-Object -Skip $script:Skip)
}
function Seq([long]$Wnd = 0) { return ((@(Lines | Where-Object { -not $Wnd -or $_.Wnd -eq $Wnd } | ForEach-Object { $_.On }) -join ' ')) }
function Wait-For([scriptblock]$What, [double]$Seconds = 15) {
    $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($sw.Elapsed.TotalSeconds -lt $Seconds) { $r = & $What; if ($r) { return $r }; Start-Sleep -Milliseconds 40 }
    return $null
}
# the sequence of a window is $Want, and stays so for a moment
function Is-Seq([long]$Wnd, [string]$Want, [double]$Seconds = 5) {
    [void](Wait-For { (Seq $Wnd) -ceq $Want } $Seconds)
    Start-Sleep -Milliseconds 400
    $got = Seq $Wnd
    [void]$script:Facts.Add("'$got'")
    if ($got -cne $Want) { throw "expected '$Want', got '$got'" }   # the row ends here
}
function Must([bool]$Ok, [string]$What) { if (-not $Ok) { [void]$script:Bad.Add($What) } }

# ---- windows
function Id-In([IntPtr]$H, [int]$Ctl) { return (@([Drv098f]::Kids($H) | Where-Object { [Drv098f]::GetDlgCtrlID($_) -eq $Ctl }) | Select-Object -First 1) }
function Progresses { return @(Get-Tops $script:Id | Where-Object { [Drv098f]::Cls($_) -eq '#32770' -and (Id-In $_ 158) }) }
function Boxes { return @(Get-Tops $script:Id | Where-Object { [Drv098f]::Cls($_) -eq '#32770' -and -not (Id-In $_ 158) }) }
function New-Progress($Known) {
    $h = Wait-For { Progresses | Where-Object { $Known -notcontains $_ } | Select-Object -First 1 } 10
    if (-not $h) { throw 'no progress window' }
    return $h
}
function Wait-End([IntPtr]$H, [double]$Seconds = 30) { Must ([bool](Wait-For { -not [Drv098f]::IsWindow($H) } $Seconds)) 'the progress window stays' }
function Answer([int[]]$Ids) {
    $b = Wait-For { $w = Boxes | Where-Object { [Drv098f]::IsWindowEnabled($_) } | Select-Object -First 1; if ($w) { $w } } 10
    if (-not $b) { throw 'no question' }
    foreach ($i in $Ids) { $c = Id-In $b $i; if ($c) { Click $c; [void](Wait-For { -not [Drv098f]::IsWindow($b) } 5); return } }
    throw ('no such button in ' + (WinDesc $b))
}

# ---- operations
function Files([string]$Dir, [int]$Count, [int]$KB) {
    NewDir $Dir
    $data = New-Object byte[] ($KB * 1024); (New-Object Random(579)).NextBytes($data)
    for ($i = 1; $i -le $Count; $i++) { [IO.File]::WriteAllBytes(('{0}\f{1:00}.bin' -f $Dir, $i), $data) }
}
function Same([string]$A, [string]$B) {
    $a1 = @([IO.Directory]::GetFiles($A) | Sort-Object); if (-not [IO.Directory]::Exists($B)) { return $false }
    foreach ($f in $a1) { $g = $B + '\' + [IO.Path]::GetFileName($f); if (-not [IO.File]::Exists($g) -or (Get-Item -LiteralPath $g).Length -ne (Get-Item -LiteralPath $f).Length) { return $false } }
    return $true
}
# selects everything in $Dir and opens the window of the command
function Open-On([string]$Dir, [int]$C) {
    [void](Do-ChangeDir $script:Id $Dir)
    Post-Cmd (Get-Main $script:Id) 842
    Start-Sleep -Milliseconds 300
    $d = Open-ByCmd $script:Id $C 10
    if ($d -eq [IntPtr]::Zero) { throw "command $C opened no window" }
    return $d
}
# F5 / F6 from $From to $To; $KBs = speed limit (0 = none). Returns the progress window ($NoWait: a quick one may be gone already)
function Start-Copy([string]$From, [string]$To, [int]$KBs = 0, [int]$C = 727, [switch]$Queue, [switch]$NoWait) {
    NewDir $To; $known = @(Progresses)
    $d = Open-On $From $C
    [void][Drv098f]::SetText((Find-Ctl $d 210), ($To + '\'), 5000)
    $lim = Id-In $d 225
    $isOn = $false; $res = [IntPtr]::Zero
    [void][Drv098f]::SendMessageTimeoutW($lim, 0x00F0, [IntPtr]::Zero, [IntPtr]::Zero, 0, 5000, [ref]$res); $isOn = $res -ne [IntPtr]::Zero
    if ($isOn -ne ($KBs -gt 0)) { [void][Drv098f]::Send($lim, 0x00F5, 0, 0, 5000) }
    if ($KBs) {
        [void][Drv098f]::Send((Id-In $d 227), 0x014E, 1, 0, 5000)   # KB/s
        [void][Drv098f]::SetText((Id-In $d 226), [string]$KBs, 5000)
    }
    $idle = Id-In $d 222
    [void][Drv098f]::Send($idle, 0x00F1, $(if ($Queue) { 1 } else { 0 }), 0, 5000)
    Click-Ok $d
    if ($NoWait) { return [IntPtr]::Zero }
    return (New-Progress $known)
}
# a quick operation of its own: the log tells when it has ended
function Quick-End { [void](Wait-For { (Seq) -match 'off$' } 10); [void](Wait-For { -not (Progresses).Count } 10) }

$Cases = [ordered]@{
    copy     = { param($d) Files "$d\src" 30 20; $p = Start-Copy "$d\src" "$d\tgt" 200; Is-Seq $p 'on' 2; Wait-End $p; Is-Seq $p 'on off'; Must (Same "$d\src" "$d\tgt") 'not copied' }
    move     = { param($d) Files "$d\src" 3 20; [void](Start-Copy "$d\src" "$d\tgt" -C 728 -NoWait); Quick-End; Is-Seq 0 'on off'; Must ([IO.File]::Exists("$d\tgt\f03.bin") -and -not [IO.File]::Exists("$d\src\f01.bin")) 'not moved' }
    delete   = { param($d) Files "$d\src" 3 20; $w = Open-On "$d\src" 729; Answer 6, 1; Quick-End; Is-Seq 0 'on off'; Must (-not [IO.Directory]::GetFiles("$d\src").Count) 'not deleted' }
    attrs    = { param($d) Files "$d\src" 3 20; $w = Open-On "$d\src" 748; [void][Drv098f]::Send((Id-In $w 243), 0x00F1, 1, 0, 5000); Click-Ok $w; Quick-End; Is-Seq 0 'on off'; Must ([bool]([IO.File]::GetAttributes("$d\src\f02.bin") -band 2)) 'not hidden' }
    question = { param($d) Files "$d\src" 1 400; Files "$d\tgt" 1 1; $p = Start-Copy "$d\src" "$d\tgt" 200; [void](Wait-For { (Boxes).Count } 10); Is-Seq $p 'on off'; Answer 6; Is-Seq $p 'on off on' 1; Wait-End $p; Is-Seq $p 'on off on off'; Must (Same "$d\src" "$d\tgt") 'not replaced' }
    error    = { param($d) Files "$d\src" 2 300; $f = New-Object IO.FileStream("$d\src\f01.bin", [IO.FileMode]::Open, [IO.FileAccess]::ReadWrite, [IO.FileShare]::None)
        try { $p = Start-Copy "$d\src" "$d\tgt" 200; [void](Wait-For { (Boxes).Count } 10); Is-Seq $p 'on off'; Answer 173, 174, 5; Is-Seq $p 'on off on' 1; Wait-End $p; Is-Seq $p 'on off on off' } finally { $f.Dispose() }
        Must ([IO.File]::Exists("$d\tgt\f02.bin")) 'the second file is missing' }
    pause    = { param($d) Files "$d\src" 1 600; $p = Start-Copy "$d\src" "$d\tgt" 200; Is-Seq $p 'on' 1; Click (Id-In $p 158); Is-Seq $p 'on off'; Click (Id-In $p 158); Is-Seq $p 'on off on' 1; Wait-End $p; Is-Seq $p 'on off on off'; Must (Same "$d\src" "$d\tgt") 'not copied' }
    menu     = { param($d) Files "$d\src" 1 900; $p = Start-Copy "$d\src" "$d\tgt" 200; Is-Seq $p 'on' 1; Start-Sleep -Milliseconds 1200; $n = Get-Tops $script:Id   # (a change of the active window closes a menu)
        [void][Drv098f]::PostMessageW($p, 0x8000 + 245, [IntPtr]158, [IntPtr]1)
        $m = Wait-For { Get-Tops $script:Id | Where-Object { $n -notcontains $_ } | Select-Object -First 1 } 5; Must ([bool]$m) 'no menu'; Is-Seq $p 'on off'
        [void][Drv098f]::PostMessageW($p, 0x0100, [IntPtr]0x1B, [IntPtr]1)   # Esc, once: a second one would ask about Cancel
        Is-Seq $p 'on off on' 1; Wait-End $p; Is-Seq $p 'on off on off'; Must (Same "$d\src" "$d\tgt") 'not copied' }
    cancelno = { param($d) Files "$d\src" 1 600; $p = Start-Copy "$d\src" "$d\tgt" 200; Is-Seq $p 'on' 1; Post-Cmd $p 2; [void](Wait-For { (Boxes).Count } 5); Is-Seq $p 'on off'; Answer 7; Is-Seq $p 'on off on' 1; Wait-End $p; Is-Seq $p 'on off on off'; Must (Same "$d\src" "$d\tgt") 'not copied' }
    cancel   = { param($d) Files "$d\src" 1 2000; $p = Start-Copy "$d\src" "$d\tgt" 200; Is-Seq $p 'on' 1; Post-Cmd $p 2; [void](Wait-For { (Boxes).Count } 5); Is-Seq $p 'on off'; Answer 6; Wait-End $p; Is-Seq $p 'on off'; Must (-not [IO.File]::Exists("$d\tgt\f01.bin")) 'a part is left' }
    outside  = { param($d) Files "$d\src" 1 2000; $p = Start-Copy "$d\src" "$d\tgt" 200; Is-Seq $p 'on' 1; [void][Drv098f]::PostMessageW($p, 0x8000 + 136, [IntPtr]::Zero, [IntPtr]::Zero); Wait-End $p; Is-Seq $p 'on off' }
    queue    = { param($d) Files "$d\a" 1 1000; Files "$d\b" 1 300; $p = Start-Copy "$d\a" "$d\tgt" 200; $q = Start-Copy "$d\b" "$d\tgt2" 200 -Queue; Is-Seq $q '' 1; Is-Seq $p 'on' 1; Wait-End $p
        Is-Seq $q 'on' 2; Is-Seq $p 'on off'; Wait-End $q; Is-Seq $q 'on off'; Must ((Same "$d\a" "$d\tgt") -and (Same "$d\b" "$d\tgt2")) 'not copied' }
    two      = { param($d) Files "$d\a" 1 1200; Files "$d\b" 1 400; $p = Start-Copy "$d\a" "$d\tgt" 200; $q = Start-Copy "$d\b" "$d\tgt2" 200; Is-Seq $q 'on' 1; Click (Id-In $q 158); Is-Seq $q 'on off'; Is-Seq $p 'on' 1
        Click (Id-In $q 158); Wait-End $q; Is-Seq $q 'on off on off'; Is-Seq $p 'on' 1; Wait-End $p; Is-Seq $p 'on off'; Must ((Same "$d\a" "$d\tgt") -and (Same "$d\b" "$d\tgt2")) 'not copied' }
    minimize = { param($d) Files "$d\src" 1 600; $p = Start-Copy "$d\src" "$d\tgt" 200; Is-Seq $p 'on' 1; Post-Cmd $p 157; Is-Seq $p 'on off on' 2; Wait-End $p; Is-Seq $p 'on off on off'; Must (Same "$d\src" "$d\tgt") 'not copied' }
    requeue  = { param($d) Files "$d\a" 1 2200; Files "$d\b" 1 500; Files "$d\c" 1 400
        $p = Start-Copy "$d\a" "$d\tgt" 200; $q = Start-Copy "$d\b" "$d\tgt2" 200 -Queue; $r = Start-Copy "$d\c" "$d\tgt3" 200 -Queue
        [void][Drv098f]::PostMessageW($q, 0x0112, [IntPtr]0xF120, [IntPtr]::Zero); Start-Sleep -Milliseconds 700   # restored
        [void][Drv098f]::PostMessageW($q, 0x8000 + 245, [IntPtr]158, [IntPtr]1); Start-Sleep -Milliseconds 300
        Must ([Drv098f]::IsWindow($p)) 'the first copy ended too soon'; Wait-End $p; Is-Seq $q 'on' 3
        foreach ($k in 0x28, 0x28, 0x0D) { [void][Drv098f]::PostMessageW($q, 0x0100, [IntPtr]$k, [IntPtr]1); Start-Sleep -Milliseconds 100 }   # its third item
        Is-Seq $q 'on off' 3; Is-Seq $r 'on' 2; Wait-End $r; Is-Seq $q 'on off on' 2; Wait-End $q; Is-Seq $q 'on off on off'
        Must ((Same "$d\b" "$d\tgt2") -and (Same "$d\c" "$d\tgt3")) 'not copied' }
    wake     = { param($d) Files "$d\src" 1 600; $p = Start-Copy "$d\src" "$d\tgt" 200; Is-Seq $p 'on' 1; [void][Drv098f]::PostMessageW($p, 0x0218, [IntPtr]0x12, [IntPtr]::Zero); Is-Seq $p 'on on' 1; Wait-End $p; Is-Seq $p 'on on off' }
}

$code = 99; $existed = $false; $script:Id = 0
$backup = $TempRoot + '\tc579_backup.reg'
if (Test-Path -LiteralPath $backup) { Write-Output "NOT RUN: $backup is left from an interrupted run - restore the registry first"; exit 3 }
NewDir $StartDir
try {
    $existed = Backup-Reg $backup
    Set-Config
    & reg.exe add $Conf /v 'Use Recycle Bin' /t REG_DWORD /d 0 /f | Out-Null
    & reg.exe add "$Conf\Confirmation" /v 'File Overwrite' /t REG_DWORD /d 1 /f | Out-Null
    $before = Reports
    $env:TC_PROBE_KEEP_AWAKE = $Log
    $script:Id = Start-Tc $StartDir
    foreach ($name in $Cases.Keys) {
        if ($Only -and $Only -notcontains $name) { continue }
        $script:Skip = 0; $script:Skip = @(Lines).Count
        $script:Facts = New-Object System.Collections.ArrayList; $script:Bad = New-Object System.Collections.ArrayList
        $d = "$Root\$name"; NewDir $d
        try {
            & $Cases[$name] $d
            Must (-not @(Lines | Where-Object { $_.Ok -cne 'ok' }).Count) 'Windows refused a request'
        }
        catch { [void]$script:Bad.Add($_.Exception.Message + ' @ ' + $_.InvocationInfo.ScriptLineNumber) }
        Row $name 'RUN' (V (-not $script:Bad.Count)) (($script:Facts -join ', ') + $(if ($script:Bad.Count) { ' - ' + ($script:Bad -join '; ') }))
        foreach ($p in (Progresses)) { [void][Drv098f]::PostMessageW($p, 0x8000 + 136, [IntPtr]::Zero, [IntPtr]::Zero) }   # what a failed row left
        foreach ($b in (Boxes)) { Close-Win $b }
        [void](Wait-For { -not (Progresses).Count } 10)
        if (-not (Test-Alive $script:Id)) { throw 'the program has ended' }
    }
    End-Row 'end' $script:Id (Fatal-Win $script:Id) $before
}
catch { Row 'probe' 'ERROR' 'FAIL' ($_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
finally {
    if ($script:Id) { Kill-Mine $script:Id }
    if (Restore-Reg $backup $existed) { Remove-Item -LiteralPath $backup -Force -ErrorAction SilentlyContinue } else { Row 'registry' 'END' 'FAIL' "see $backup" }
    try { [IO.Directory]::Delete($Root, $true) } catch { Out ('left: ' + $Root + ' - ' + $_.Exception.Message) }
    try { [IO.Directory]::Delete($TempRoot + '\tc579') } catch { }
}
$fail = @($script:Rows | Where-Object { $_.Verdict -eq 'FAIL' }).Count
Out ("ROWS: {0}, FAIL: {1}" -f $script:Rows.Count, $fail)
exit $fail

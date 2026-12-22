<#
Feature 526 probe, INSIDE Windows Sandbox (started by cp526_sbx.ps1). -Setup (as System): a FAT32 volume V:
(a target without alternate streams) and the shared folder. -Label <x>: the rows with the build C:\map\b_<x>:
  STREAM       copy of a file with streams named in Czech, Chinese and an emoji to FAT32: the "Streams" field
               of the question holds the names as they are
  STREAM-MANY  200 streams with 40-letter Chinese names: the field holds every name
  STREAM-ZONE  only Zone.Identifier: no question, the file is copied
  SHARE        "copy UNC name" of a file in a folder with a Chinese name shared under a Chinese name
  COMSPEC      COMSPEC = cmd.exe in a folder with Czech and Chinese letters: a typed command runs
  COMSPEC-A    control: the same with an ASCII folder with a space
  COMSPEC-NONE no COMSPEC: a message that it was not found (before 526: 'The parameter is incorrect')
  COMSPEC-LONG COMSPEC of 9000 letters: refused with a message
  LIMIT        the text limit of the command line = 8191 - units of COMSPEC - 6
  PACK-DIR     a custom packer with a console code-page list (cmd.exe copies the list to the "archive"):
               readme.txt packed from a folder with a Chinese name is in the list
  PACK-NAME    the same packer, a file with a Chinese name: refused with a message, no archive
  PACK-EMPTY   readme.txt and an empty folder with a Chinese name selected: readme.txt is in the list
  PACK-ANSI    a packer with "Need list of files in ANSI charset": the name in the Windows code page
  POLICY       DisallowRun = cmd.exe, COMSPEC in a folder with a space: the command is refused
#>
param([switch]$Setup, [string]$Label = '', [string]$Only = '')
$ErrorActionPreference = 'Continue'
if (-not (Test-Path 'C:\map\out')) { Write-Output 'NOT RUN: inside Windows Sandbox only'; exit 3 }
function U([string]$s) { return [regex]::Replace($s, '\\u([0-9a-fA-F]{4})', { param($m) [string][char][Convert]::ToInt32($m.Groups[1].Value, 16) }) }
$ShareName = U 'sd\u00edlen\u00ed_\u4e2d\u6587'
$ShareDir = 'C:\P\' + (U '\u5206\u4eab')
if ($Setup) {
    [void][IO.Directory]::CreateDirectory($ShareDir)
    [IO.File]::WriteAllText("$ShareDir\f.txt", 'x')
    & icacls.exe C:\P /grant 'Everyone:(OI)(CI)F' /T | Out-Null
    Set-Content -LiteralPath C:\dp.txt -Value @('create vdisk file=C:\fat.vhd maximum=300 type=expandable', 'select vdisk file=C:\fat.vhd', 'attach vdisk', 'create partition primary', 'format fs=fat32 quick', 'assign letter=V') -Encoding ASCII
    & diskpart.exe /s C:\dp.txt | Out-String | Write-Output
    try { New-SmbShare -Name $ShareName -Path $ShareDir -FullAccess Everyone -ErrorAction Stop | Out-Null; 'share made' } catch { 'share: ' + $_.Exception.Message }
    'V: ' + (Test-Path V:\)
    exit 0
}
$StateOut = "C:\map\out\$Label"; $StateName = $Label
[void][IO.Directory]::CreateDirectory($StateOut)
$Build = "C:\map\b_$Label"
$Dst = "C:\TC_$Label"; & robocopy $Build $Dst /E /NFL /NDL /NJH /NJS /NP | Out-Null
$Exe = "$Dst\tandemcommander.exe"
# the library compiles native.cs from its own folder
New-Item -ItemType Directory -Force C:\lib | Out-Null; Copy-Item C:\map\regression\* C:\lib -Force
. C:\lib\lib.ps1
$res = "C:\map\out\results_$Label.txt"; Remove-Item -LiteralPath $res -Force -ErrorAction SilentlyContinue
function Out-Row([bool]$ok, [string]$id, [string]$t) { [IO.File]::AppendAllText($res, ('{0} {1}: {2}' -f $(if ($ok) { 'PASS' } else { 'FAIL' }), $id, (Esc $t)) + "`r`n") }
function Out-Info([string]$id, [string]$t) { [IO.File]::AppendAllText($res, ('INFO {0}: {1}' -f $id, (Esc $t)) + "`r`n") }
function Want([string]$id) { return (-not $Only) -or (@($Only -split ';' | Where-Object { $id -like "$_*" }).Count -gt 0) }

# a fresh configuration, kept for every start (lib.ps1 Restore-Config)
& cmd.exe /c 'reg delete "HKCU\Software\Tandem Commander" /f >nul 2>&1'
$p = Start-Process -FilePath $Exe -ArgumentList @('-l', 'C:\', '-r', 'C:\') -PassThru
$sw = [Diagnostics.Stopwatch]::StartNew()
while ($sw.Elapsed.TotalSeconds -lt 12 -and -not $p.HasExited) { foreach ($h in [Tc523.Win]::Top([uint32]$p.Id)) { if ([Tc523.Win]::Cls($h) -eq '#32770') { [void][Tc523.Win]::Post($h, 0x0111, 1, 0) } }; Start-Sleep -Milliseconds 400 }
[void]$p.CloseMainWindow(); [void]$p.WaitForExit(20000); if (-not $p.HasExited) { $p.Kill() }
$k = 'HKCU\Software\Tandem Commander\Settings\Configuration'
& reg.exe add $k /v 'Language' /t REG_SZ /d 'english.slg' /f | Out-Null
& reg.exe add $k /v 'Command Line' /t REG_DWORD /d 1 /f | Out-Null
& reg.exe add $k /v 'Close Shell Window' /t REG_DWORD /d 1 /f | Out-Null
# with "Reload Environment Variables" on (the default) the program takes COMSPEC of the system again at its start
& reg.exe add $k /v 'Reload Environment Variables' /t REG_DWORD /d 0 /f | Out-Null
& reg.exe add "$k\Confirmation" /v 'Close Salamander' /t REG_DWORD /d 0 /f | Out-Null
# two custom packers: cmd.exe copies the list file to the archive name
$pk0 = 'HKCU\Software\Tandem Commander\Settings\Packers & Unpackers\Custom Packers'
Get-ChildItem -LiteralPath "Registry::$($pk0 -replace '^HKCU', 'HKEY_CURRENT_USER')" -ErrorAction SilentlyContinue | Remove-Item -Recurse -Force
foreach ($i in 1, 2) {
    $q = "HKCU:\$($pk0.Substring(5))\$i"
    [void](New-Item -Path $q -Force)
    foreach ($v in @(@('Title', "Probe$i"), @('Ext', 'lst'), @('Copy Command', 'C:\Windows\System32\cmd.exe'), @('Copy Arguments', '/c copy /b "$(ListFullName)" "$(ArchiveFullName)"'))) { [void](New-ItemProperty -Path $q -Name $v[0] -Value $v[1] -PropertyType String -Force) }
    foreach ($v in @(@('Type', 0), @('Support Long Names', 1), @('Need ANSI List', ($i - 1)), @('Support Move', 0))) { [void](New-ItemProperty -Path $q -Name $v[0] -Value $v[1] -PropertyType DWord -Force) }
}
[void](New-ItemProperty -Path "HKCU:\$($pk0.Substring(5))" -Name 'Preffered' -Value 0 -PropertyType DWord -Force)
& cmd.exe /c "reg export `"HKCU\Software\Tandem Commander`" `"$env:TEMP\tc523_config.reg`" /y >nul 2>&1"

function Fresh([string]$d) { if ([Tc523.LP]::Exists($d)) { [Tc523.LP]::RemoveTree($d) }; [Tc523.LP]::MkDirs($d) }
function Finish($app, $r, [string]$id) { End-Row $app $r $null; if ($r.Crash.Count -or @($r.Reasons | Where-Object { $_ -like 'crash*' }).Count) { Out-Row $false "$id-LIFE" (($r.Reasons + $r.Crash) -join '; ') } }

# copies s.txt (its streams made by $names) to V:\ and returns the "Streams" text of the question
function Stream-Row([string]$id, [string[]]$names, [scriptblock]$check) {
    if (-not (Want $id)) { return }
    $r = New-Row $id 'copy' ''; $src = 'C:\P\src'; Fresh $src; Remove-Item V:\* -Force -Recurse -ErrorAction SilentlyContinue
    [IO.File]::WriteAllText("$src\s.txt", 'data')
    foreach ($n in $names) { [Tc523.LP]::WriteText("$src\s.txt:$n", 'st') }
    $app = Start-Tc $r $src 'V:\'
    Focus-First $app
    $known = @(Get-Tops $app); Cmd $app $CM.COPY
    $d = Wait-NewWin $app $known 15
    [void][Tc523.Win]::Post($d, 0x0111, 1, 0)
    $script:q = [IntPtr]::Zero; $script:e = [IntPtr]::Zero
    [void](Wait-Until { foreach ($h in (Get-Others $app)) { foreach ($c in [Tc523.Win]::Kids($h)) { if ([Tc523.Win]::GetDlgCtrlID($c) -eq 2772) { $script:q = $h; $script:e = $c; return $true } } }; return (Test-Path 'V:\s.txt') } 15 200)
    $text = $null
    if ($script:q -ne [IntPtr]::Zero) { Start-Sleep -Milliseconds 400; $text = [Tc523.Win]::Text($script:e); [void](Shot "$Label`_$id" $script:q); [void][Tc523.Win]::Post($script:q, 0x0111, 6, 0) }
    Start-Sleep -Milliseconds 1500
    & $check $text (Test-Path 'V:\s.txt')
    Finish $app $r $id
}
$sn = @((U 'pozn\u00e1mka'), (U '\u4e2d\u6587'), (U 'smile\uD83D\uDE00'))
Stream-Row 'STREAM' $sn { param($t, $copied) $miss = @($sn | Where-Object { "$t".IndexOf($_, [StringComparison]::Ordinal) -lt 0 }); Out-Row ($null -ne $t -and $miss.Count -eq 0 -and $copied) 'STREAM' "field '$t'; copied $copied" }
$many = @(1..200 | ForEach-Object { (U '\u4e2d') * 40 + ('{0:d3}' -f $_) })
Stream-Row 'STREAM-MANY' $many { param($t, $copied) $miss = @($many | Where-Object { "$t".IndexOf($_, [StringComparison]::Ordinal) -lt 0 }); Out-Row ($null -ne $t -and $miss.Count -eq 0 -and $copied) 'STREAM-MANY' "length $("$t".Length); names missing $($miss.Count) of 200; copied $copied; end '$("$t".Substring([Math]::Max(0, "$t".Length - 20)))'" }
Stream-Row 'STREAM-ZONE' @('Zone.Identifier') { param($t, $copied) Out-Row ($null -eq $t -and $copied) 'STREAM-ZONE' "question $($null -ne $t); copied $copied" }

if (Want 'SHARE') {
    $r = New-Row 'SHARE' 'copy UNC' ''
    $app = Start-Tc $r $ShareDir
    Focus-First $app; Clear-Clip; Cmd $app 712; [void](Sync $app); Start-Sleep -Milliseconds 800
    $t = Clip-Text; $want = '\\' + $env:COMPUTERNAME + '\' + $ShareName + '\f.txt'
    Out-Row ($t -eq $want) 'SHARE' "clipboard '$t'; wanted '$want'"
    Serve $app $r 5 1
    Finish $app $r 'SHARE'
}

# packs the only file of $dir with packer number $packer (0, 1) to C:\P\out\a.lst
function Pack-Row([string]$id, [string]$dir, [string]$file, [int]$packer, [scriptblock]$check, [string]$empty = '') {
    if (-not (Want $id)) { return }
    $r = New-Row $id 'pack' ''; Fresh $dir; Fresh 'C:\P\out'
    [Tc523.LP]::WriteText("$dir\$file", 'x'); if ($empty) { [Tc523.LP]::MkDirs("$dir\$empty") }
    $app = Start-Tc $r $dir 'C:\P\out'
    Focus-First $app; if ($empty) { Cmd $app $CM.SELECTALL; [void](Sync $app); Start-Sleep -Milliseconds 300 }
    $known = @(Get-Tops $app); Cmd $app $CM.PACK
    $d = Wait-NewWin $app $known 15
    $path = [IntPtr]::Zero; $combo = [IntPtr]::Zero
    foreach ($c in [Tc523.Win]::Kids($d)) { if ([Tc523.Win]::Cls($c) -eq 'Edit' -and $path -eq [IntPtr]::Zero) { $path = $c }; if ([Tc523.Win]::GetDlgCtrlID($c) -eq 511 -and [Tc523.Win]::Cls($c) -eq 'ComboBox') { $combo = $c } }
    [void][Tc523.Win]::SendR($combo, 0x014E, $packer, 0, 5000)
    [void][Tc523.Win]::Post($d, 0x0111, ((1 -shl 16) -bor 511), $combo.ToInt64())
    Start-Sleep -Milliseconds 500
    $sel = [Tc523.Win]::SendR($combo, 0x0147, 0, 0, 5000)
    [void][Tc523.Win]::SetText($path, 'C:\P\out\a.lst', 5000)
    [void](Shot "$Label`_$id`_dlg" $d)
    [void][Tc523.Win]::Post($d, 0x0111, 1, 0)
    [void](Wait-Until { (Test-Path 'C:\P\out\a.lst') -or @(Get-Others $app | Where-Object { $_ -ne $d }).Count } 15 200)
    Start-Sleep -Milliseconds 1200
    $msg = @(Get-Others $app | ForEach-Object { Describe $_ }) -join ' || '
    foreach ($h in @(Get-Others $app)) { [void](Shot "$Label`_$id" $h) }
    $hex = if (Test-Path 'C:\P\out\a.lst') { ([IO.File]::ReadAllBytes('C:\P\out\a.lst') | ForEach-Object { '{0:X2}' -f $_ }) -join ' ' } else { $null }
    & $check $hex $msg $sel
    Serve $app $r 10 1
    Finish $app $r $id
}
function Hex([string]$t, [int]$cp) { return ([Text.Encoding]::GetEncoding($cp).GetBytes($t) | ForEach-Object { '{0:X2}' -f $_ }) -join ' ' }
$cnd = 'C:\P\' + (U '\u4e2d\u6587'); $acp = [Globalization.CultureInfo]::CurrentCulture.TextInfo.ANSICodePage
$fr = U '\u00e9t\u00e9.txt' # in every western and central European code page
Pack-Row 'PACK-DIR' $cnd 'readme.txt' 0 { param($h, $m, $s) Out-Row ("$h".StartsWith((Hex 'readme.txt' 437))) 'PACK-DIR' "packer $s; list '$h'; windows '$m'" }
Pack-Row 'PACK-NAME' 'C:\P\pn' (U '\u4e2d.txt') 0 { param($h, $m, $s) Out-Row ($null -eq $h -and $m -ne '') 'PACK-NAME' "packer $s; list '$h'; windows '$m'" }
Pack-Row 'PACK-EMPTY' 'C:\P\pe' 'readme.txt' 0 { param($h, $m, $s) Out-Row ("$h".StartsWith((Hex 'readme.txt' 437))) 'PACK-EMPTY' "packer $s; list '$h'; windows '$m'" } (U '\u4e2d')
Pack-Row 'PACK-ANSI' 'C:\P\pa' $fr 1 { param($h, $m, $s) Out-Row ("$h".StartsWith((Hex $fr $acp))) 'PACK-ANSI' "packer $s; code page $acp; list '$h'; windows '$m'" }

function Edit-Line($app) {
    $m = Get-Main $app
    $cb = @([Tc523.Win]::Kids($m) | Where-Object { [Tc523.Win]::GetDlgCtrlID($_) -eq 955 -and [Tc523.Win]::Cls($_) -eq 'ComboBox' })[0]
    return @([Tc523.Win]::Kids($cb) | Where-Object { [Tc523.Win]::Cls($_) -eq 'Edit' })[0]
}
# starts the program with COMSPEC = $spec ($null: none), types a command that makes C:\P\out\flag.txt
function Comspec-Row([string]$id, [string]$spec, [bool]$unset, [scriptblock]$check) {
    if (-not (Want $id)) { return }
    $r = New-Row $id 'command line' ''; Fresh 'C:\P\out'; Fresh 'C:\P\w'
    $old = $env:ComSpec
    # .NET's own SetEnvironmentVariable refuses a value over 32767 only; the program inherits it
    [Environment]::SetEnvironmentVariable('ComSpec', $(if ($unset) { $null } else { $spec }))
    try { $app = Start-Tc $r 'C:\P\w' } finally { [Environment]::SetEnvironmentVariable('ComSpec', $old) }
    $e = Edit-Line $app
    $limit = [Tc523.Win]::SendR($e, 0x00D5, 0, 0, 5000)
    [void][Tc523.Win]::SetText($e, 'copy nul "C:\P\out\flag.txt" & ping -n 4 127.0.0.1 >nul', 5000)
    [void][Tc523.Win]::Post($e, 0x0102, 13, 0)
    [void](Wait-Until { (Test-Path 'C:\P\out\flag.txt') -or @(Get-Others $app).Count } 10 200)
    # the shell that really runs (ping keeps it for 3 s)
    $script:shell = @(Get-Process cmd -ErrorAction SilentlyContinue | ForEach-Object { $_.Path }) -join ' ; '
    Start-Sleep -Milliseconds 700
    $msg = @(Get-Others $app | ForEach-Object { Describe $_ }) -join ' || '
    foreach ($h in @(Get-Others $app)) { [void](Shot "$Label`_$id" $h) }
    & $check (Test-Path 'C:\P\out\flag.txt') $msg $limit
    Serve $app $r 10 1
    Finish $app $r $id
}
$cz = 'C:\P\' + (U '\u0161el\u00ed\u010dek \u4e2d\u6587'); $as = 'C:\P\my shell'
foreach ($d in @($cz, $as)) { [Tc523.LP]::MkDirs($d); Copy-Item C:\Windows\System32\cmd.exe "$d\cmd.exe" -Force; foreach ($m in @(Get-ChildItem C:\Windows\System32 -Directory | Where-Object { Test-Path "$($_.FullName)\cmd.exe.mui" })) { New-Item -ItemType Directory -Force "$d\$($m.Name)" | Out-Null; Copy-Item "$($m.FullName)\cmd.exe.mui" "$d\$($m.Name)" -Force } }
Comspec-Row 'COMSPEC' "$cz\cmd.exe" $false { param($f, $m, $l) Out-Row ($f -and $script:shell -eq "$cz\cmd.exe") 'COMSPEC' "flag file $f; shell '$($script:shell)'; windows '$m'"; Out-Row ($l -eq (8191 - ("$cz\cmd.exe".Length + 2) - 6)) 'LIMIT' "limit $l, wanted $(8191 - ("$cz\cmd.exe".Length + 2) - 6)" }
Comspec-Row 'COMSPEC-A' "$as\cmd.exe" $false { param($f, $m, $l)  Out-Row ($f -and $script:shell -eq "$as\cmd.exe") 'COMSPEC-A' "flag file $f; shell '$($script:shell)'; windows '$m'; limit $l" }
Comspec-Row 'COMSPEC-NONE' '' $true { param($f, $m, $l) Out-Row ((-not $f) -and $m -like '*COMSPEC*') 'COMSPEC-NONE' "flag file $f; shell '$($script:shell)'; windows '$m'; limit $l" }
Comspec-Row 'COMSPEC-LONG' ('C:\' + 'x' * 9000 + '\cmd.exe') $false { param($f, $m, $l) Out-Row ((-not $f) -and $m -ne '') 'COMSPEC-LONG' "flag file $f; shell '$($script:shell)'; windows '$m'; limit $l" }
if (Want 'POLICY') {
    $pk = 'HKCU\Software\Microsoft\Windows\CurrentVersion\Policies\Explorer'
    & reg.exe add $pk /v DisallowRun /t REG_DWORD /d 1 /f | Out-Null
    & reg.exe add "$pk\DisallowRun" /v 1 /t REG_SZ /d cmd.exe /f | Out-Null
    Comspec-Row 'POLICY' "$as\cmd.exe" $false { param($f, $m, $l) Out-Row ((-not $f) -and $m -ne '') 'POLICY' "flag file $f; windows '$m'" }
    & reg.exe delete $pk /f | Out-Null
}
Set-Content -LiteralPath "C:\map\out\DONE_$Label" -Value 'DONE'

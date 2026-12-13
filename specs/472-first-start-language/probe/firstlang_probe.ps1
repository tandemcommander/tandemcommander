<#
.SYNOPSIS
    First start without a language module for the Windows UI language: never a blocking language
    selector - the program starts in English (or the closest shipped language) by itself.

.DESCRIPTION
    Every row starts the program on a fresh profile (the whole HKCU\Software\Tandem Commander key
    deleted after the backup) and watches its top-level windows until the main window is visible.
    The language selector (IDD_SLGSELECTOR: a window with the controls 1031 SysListView32 and 1038)
    counts as a failure; when it appears the probe presses its Exit button (the program ends there).
    Other windows before or after the main window (a missing-module box, the offer to import Open
    Salamander's settings) are answered "Not now" / OK. The language module the process loaded is
    read from its module list (<exe folder>\lang\*.slg).
      COPY    a copy of the program without the module of this machine's UI language (no seam):
              PASS = no selector, english.slg loaded
      PL      seam TC_PROBE_UI_LANGUAGE=0415 (Polish, not shipped): english.slg
      PTBR    seam 0416 (Portuguese - Brazil, not shipped): english.slg
      DEAT    seam 0C07 (German - Austria): german.slg (primary language match)
      CS      seam 0405 (Czech): czech.slg (exact match, control)
      KEPT    seam 0415, the configuration names german.slg: german.slg (a stored choice wins)
      STALE   seam 0415, the configuration names a module that is not there: the "not found" box,
              then english.slg without the selector
    The seam (Debug builds only) replaces GetUserDefaultUILanguage() in the start-up language choice.
    MUST run through tools\run_on_hidden_desktop.ps1. Registry exported, restored and verified.
    Exit code = number of FAIL rows.
#>
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$Exe,
    [string]$Label,
    [string]$OutFile,
    [string]$Repo,
    [string]$LangDir,   # the language modules (*.slg) to copy with the program; default: its own lang folder
    [string[]]$Only
)
$ErrorActionPreference = 'Stop'
$Exe = (Resolve-Path -LiteralPath $Exe).Path
if ($LangDir) { $LangDir = (Resolve-Path -LiteralPath $LangDir).Path }
if (-not $Repo) { $Repo = (Resolve-Path (Join-Path $PSScriptRoot '..\..\..')).Path }
if ($Only) { $Only = @($Only | ForEach-Object { $_ -split ',' } | ForEach-Object { $_.Trim() } | Where-Object { $_ }) }
function Want([string]$n) { return (-not $Only) -or (@($Only | Where-Object { $n -like ($_ + '*') }).Count -gt 0) }
# the portable edition (a build folder ending "_portable") keeps its configuration in its own
# settings\tandemcommander.reg: the probe then runs copies of it under %TEMP% and never writes the
# user's registry (an installed copy may run meanwhile); it only checks that HKCU stayed the same
$Portable = (Split-Path -Leaf (Split-Path -Parent $Exe)) -like '*_portable'
if (-not $Portable) {
    $others = @(Get-Process tandemcommander -ErrorAction SilentlyContinue)
    if ($others.Count) { Write-Output 'REFUSED: tandemcommander.exe already runs (the installed edition shares the registry key; use the portable build)'; exit 99 }
}

. (Join-Path $Repo 'specs\098-long-path-overruns\probe\fix_probe_lib.ps1')
$Root = $TempRoot + '\tcfirstlang'
$StartDir = $Root + '\start'
$CopyDir = $Root + '\copy'
$RunDir = $Root + '\run'
$CfgKey = $RegKey + '\Settings'
$script:CurExe = $Exe

function Copy-Program([string]$To, [string]$LeaveOut) {
    $src = Split-Path -Parent $Exe
    NewDir $To
    Get-ChildItem -LiteralPath $src -File | Where-Object { $_.Extension -in '.exe', '.dll', '.pdb' } | ForEach-Object { Copy-Item -LiteralPath $_.FullName -Destination $To }
    foreach ($sub in 'convert', 'iconsets', 'lang', 'toolbars', 'utils') { if (Test-Path -LiteralPath (Join-Path $src $sub)) { Copy-Item -LiteralPath (Join-Path $src $sub) -Destination $To -Recurse } }
    if ($LangDir) { NewDir (Join-Path $To 'lang'); Get-ChildItem -LiteralPath $LangDir -Filter '*.slg' | ForEach-Object { Copy-Item -LiteralPath $_.FullName -Destination (Join-Path $To 'lang') -Force } }
    if ($LeaveOut) { Remove-Item -LiteralPath (Join-Path $To ('lang\' + $LeaveOut)) -Force -ErrorAction SilentlyContinue }
    Out ("  copy {0}: lang = {1}" -f $To, ((Get-ChildItem -LiteralPath (Join-Path $To 'lang') -Filter '*.slg' | ForEach-Object { $_.Name }) -join ', '))
    return (Join-Path $To 'tandemcommander.exe')
}
function Fresh-Profile([string]$ExePath, [string]$CfgLang) {
    if ($Portable) {
        $sd = Join-Path (Split-Path -Parent $ExePath) 'settings'
        if (Test-Path -LiteralPath $sd) { Remove-Item -LiteralPath $sd -Recurse -Force }
        if ($CfgLang) {
            NewDir $sd
            $reg = "Windows Registry Editor Version 5.00`r`n`r`n[HKEY_CURRENT_USER\Software\Tandem Commander\Settings\Version]`r`n`"Configuration`"=dword:0000006a`r`n`r`n[HKEY_CURRENT_USER\Software\Tandem Commander\Settings\Configuration]`r`n`"Language`"=`"$CfgLang`"`r`n`r`n"
            [IO.File]::WriteAllText((Join-Path $sd 'tandemcommander.reg'), $reg, (New-Object Text.UnicodeEncoding($false, $true)))
        }
        return
    }
    & cmd.exe /c "reg delete `"$RegKey`" /f >nul 2>&1"
    if ($CfgLang) {
        & reg.exe add "$CfgKey\Version" /v 'Configuration' /t REG_DWORD /d 106 /f | Out-Null
        & reg.exe add "$CfgKey\Configuration" /v 'Language' /t REG_SZ /d $CfgLang /f | Out-Null
    }
}
function Hkcu-Hash {
    $f = Join-Path $env:TEMP 'tcfirstlang_hkcu.reg'
    & cmd.exe /c "reg export `"$RegKey`" `"$f`" /y >nul 2>&1"
    if ($LASTEXITCODE -ne 0) { return 'absent' }
    $h = (Get-FileHash -LiteralPath $f).Hash; Remove-Item -LiteralPath $f -Force; return $h
}
function Is-Selector([IntPtr]$H) {
    $ids = @([Drv098f]::Kids($H) | ForEach-Object { [Drv098f]::GetDlgCtrlID($_) })
    return ($ids -contains 1031) -and ($ids -contains 1038)
}
function Loaded-Slg([int]$Id, [string]$ExePath) {
    $langDir = (Join-Path (Split-Path -Parent $ExePath) 'lang') + '\'
    try {
        $m = @((Get-Process -Id $Id).Modules | Where-Object { $_.FileName -like ($langDir + '*.slg') } | ForEach-Object { [IO.Path]::GetFileName($_.FileName) })
        return ($m -join ',')
    }
    catch { return ('modules unreadable: ' + $_.Exception.Message) }
}
# answers one window that is not the selector: "Not now" / No (7), else OK (1), else closes it
function Answer([IntPtr]$H, $Msgs) {
    $btn = Buttons $H
    if (-not $btn.Count) { return $false }   # splash, progress
    [void]$Msgs.Add((WinDesc $H))
    $pick = $btn | Where-Object { [Drv098f]::GetDlgCtrlID($_) -eq 7 } | Select-Object -First 1
    if (-not $pick) { $pick = $btn | Where-Object { [Drv098f]::GetDlgCtrlID($_) -eq 1 } | Select-Object -First 1 }
    if ($pick) { Click $pick } else { Close-Win $H }
    Start-Sleep -Milliseconds 600
    return $true
}

function Run-Row([string]$Case, [string]$ExePath, [string]$Seam, [string]$CfgLang, [string]$Expect, [bool]$ExpectBox = $false) {
    if (-not (Want $Case)) { return }
    $id = 0
    try {
        Fresh-Profile $ExePath $CfgLang
        if ($Seam) { $env:TC_PROBE_UI_LANGUAGE = $Seam } else { Remove-Item Env:TC_PROBE_UI_LANGUAGE -ErrorAction SilentlyContinue }
        $p = Start-Process -FilePath $ExePath -ArgumentList @('-t', 'TFL', '-l', ('"{0}"' -f $StartDir), '-r', ('"{0}"' -f $StartDir), '-p', '1') -PassThru
        [void]$Started.Add($p.Id); [void]$p.Handle; $script:Procs[$p.Id] = $p; $id = $p.Id
        $msgs = New-Object System.Collections.ArrayList
        $selector = $false; $exited = $false; $mainUp = $false; $seen = @{}
        $sw = [Diagnostics.Stopwatch]::StartNew()
        while ($sw.Elapsed.TotalSeconds -lt 60) {
            if (-not (Test-Alive $id)) { $exited = $true; break }
            $main = Get-Main $id
            if ($main -ne [IntPtr]::Zero -and [Drv098f]::IsWindowVisible($main)) { $mainUp = $true; break }
            foreach ($h in @(Get-Tops $id | Where-Object { [Drv098f]::Cls($_) -ne $MainClass })) {
                if (-not [Drv098f]::IsWindow($h) -or -not [Drv098f]::IsWindowVisible($h)) { continue }
                $k = $h.ToInt64()
                if (-not $seen.ContainsKey($k)) { $seen[$k] = $sw.Elapsed.TotalSeconds; continue }
                if ($sw.Elapsed.TotalSeconds - [double]$seen[$k] -lt 0.8) { continue }
                if (Is-Selector $h) {
                    $selector = $true
                    [void]$msgs.Add('LANGUAGE SELECTOR: ' + (WinDesc $h))
                    $c = Find-Ctl $h 2
                    if ($c -ne [IntPtr]::Zero) { Click $c } else { Close-Win $h }   # its Cancel is "Exit"
                    Start-Sleep -Milliseconds 1500
                }
                else { [void](Answer $h $msgs); $seen.Remove($k) }
            }
            Start-Sleep -Milliseconds 150
        }
        $slg = ''
        if ($mainUp) {
            try { [void]$p.WaitForInputIdle(30000) } catch { }
            # windows after the main window (the import offer of 245): Not now
            $sw2 = [Diagnostics.Stopwatch]::StartNew(); $quiet = $null
            while ($sw2.Elapsed.TotalSeconds -lt 15 -and (Test-Alive $id)) {
                $w = @(Get-Tops $id | Where-Object { [Drv098f]::Cls($_) -ne $MainClass -and [Drv098f]::IsWindowVisible($_) -and (Buttons $_).Count })
                if (-not $w.Count) { if ($null -eq $quiet) { $quiet = $sw2.Elapsed.TotalSeconds }; if ($sw2.Elapsed.TotalSeconds - $quiet -gt 3) { break }; Start-Sleep -Milliseconds 200; continue }
                $quiet = $null
                foreach ($h in $w) { if (Is-Selector $h) { $selector = $true; [void]$msgs.Add('LANGUAGE SELECTOR (after main)'); Close-Win $h } else { [void](Answer $h $msgs) } }
            }
            $slg = Loaded-Slg $id $ExePath
        }
        $boxOk = (-not $ExpectBox) -or (@($msgs | Where-Object { $_ -match 'not found or is not valid language file' }).Count -gt 0)
        $ok = (-not $selector) -and $mainUp -and ($slg -ieq $Expect) -and $boxOk
        $m = if ($msgs.Count) { ($msgs | ForEach-Object { Tail $_ 110 }) -join ' || ' } else { 'no window' }
        Row $Case 'RUN' (V $ok) ("seam {0}; cfg '{1}'; selector {2}; exited {3}; main shown {4}; loaded '{5}' (expected {6}); windows: {7}" -f $(if ($Seam) { $Seam } else { '-' }), $CfgLang, $selector, $exited, $mainUp, $slg, $Expect, $m)
    }
    catch { Row $Case 'ERROR' 'FAIL' ($_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
    finally {
        if ($id -and (Test-Alive $id)) { Stop-Process -Id $id -Force; Start-Sleep -Milliseconds 800 }
        Remove-Item Env:TC_PROBE_UI_LANGUAGE -ErrorAction SilentlyContinue
    }
}

# the module of this machine's UI language (and its primary language) is left out of the copy
$UiIso = (Get-UICulture).TwoLetterISOLanguageName
$IsoToSlg = @{ cs = 'czech.slg'; de = 'german.slg'; fr = 'french.slg'; nl = 'dutch.slg'; es = 'spanish.slg'; hu = 'hungarian.slg'; ro = 'romanian.slg'; sk = 'slovak.slg' }

$backup = Join-Path $env:TEMP 'tcfirstlang_backup.reg'
$existed = $false; $hkcu0 = ''
if ($Portable) { $hkcu0 = Hkcu-Hash } else { $existed = Backup-Reg $backup }
$restored = $false; $nf = 0
try {
    if ([IO.Directory]::Exists($LP + $Root)) { [IO.Directory]::Delete($LP + $Root, $true) }
    NewDir $StartDir
    Out ("firstlang_probe {0}" -f $Label)
    Out ("Program : {0} ({1})" -f $Exe, $(if ($Portable) { 'portable edition: copies under ' + $Root + ', HKCU only compared' } else { 'installed edition: HKCU backed up and restored' }))
    Out ("Date    : {0}; registry key existed {1}; Windows UI language {2} ({3})" -f (Get-Date -Format 'yyyy-MM-dd HH:mm'), $(if ($Portable) { '(not touched)' } else { $existed }), (Get-UICulture).Name, (Get-UICulture).LCID)
    Out ''
    $main = $Exe
    if ($Portable) { $main = Copy-Program $RunDir '' }
    if (Want 'COPY') {
        if ($UiIso -eq 'en') { Row 'COPY' 'RUN' 'NOT DRIVEN' 'the Windows UI language is English - English cannot be left out of the copy' }
        else {
            $gone = $IsoToSlg[$UiIso]
            $copyExe = Copy-Program $CopyDir $gone
            Out ("COPY: {0} without {1}" -f $CopyDir, $(if ($gone) { $gone } else { '(no shipped module for ' + $UiIso + ')' }))
            Run-Row 'COPY' $copyExe '' '' 'english.slg'
        }
    }
    Run-Row 'PL' $main '0415' '' 'english.slg'
    Run-Row 'PTBR' $main '0416' '' 'english.slg'
    Run-Row 'DEAT' $main '0C07' '' 'german.slg'
    Run-Row 'CS' $main '0405' '' 'czech.slg'
    Run-Row 'KEPT' $main '0415' 'german.slg' 'german.slg'
    Run-Row 'STALE' $main '0415' 'missing-tcfl.slg' 'english.slg' $true
}
catch { Out ('PROBE ERROR: ' + $_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
finally {
    foreach ($p in @($Started)) { if (Test-Alive $p) { Stop-Process -Id $p -Force } }
    Start-Sleep -Milliseconds 800
    if ($Portable) {
        Start-Sleep -Milliseconds 1500
        $hkcu1 = Hkcu-Hash
        $restored = $hkcu0 -eq $hkcu1
        Out ("Registry: HKCU\Software\Tandem Commander not written by the probe: identical={0} (SHA-256 before {1} / after {2}; an installed copy running meanwhile may change it itself)" -f $restored, $hkcu0, $hkcu1)
    }
    else {
        $restored = Restore-Reg $backup $existed
        if ($restored -and (Test-Path -LiteralPath $backup)) { Remove-Item -LiteralPath $backup -Force }
    }
    try { if ([IO.Directory]::Exists($LP + $Root)) { [IO.Directory]::Delete($LP + $Root, $true) } } catch { Out ('Fixture: ' + $_.Exception.Message) }
    $np = @($script:Rows | Where-Object { $_.Verdict -eq 'PASS' }).Count
    $nf = @($script:Rows | Where-Object { $_.Verdict -eq 'FAIL' }).Count
    $nn = @($script:Rows | Where-Object { $_.Verdict -eq 'NOT DRIVEN' }).Count
    Out ''
    Out ("Rows: PASS {0}, FAIL {1}, NOT DRIVEN {2}. Left running: {3}; fixture removed: {4}; registry restored+identical: {5}" -f $np, $nf, $nn, @($Started | Where-Object { Test-Alive $_ }).Count, (-not [IO.Directory]::Exists($LP + $Root)), $restored)
    if ($OutFile) { [IO.File]::WriteAllLines($OutFile, [string[]]$script:Lines, (New-Object Text.ASCIIEncoding)) }
}
exit $nf

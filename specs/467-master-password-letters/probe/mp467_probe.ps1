<#
.SYNOPSIS
    Feature 467 probe: a new Master Password with a letter the system code page cannot keep is
    refused; letters the code page keeps, and a Master Password an earlier version stored, still work.

.DESCRIPTION
    Runs the given tandemcommander.exe, or (-Acp UTF-8) a copy of it whose manifest sets the
    process ANSI code page (activeCodePage, the same as Windows' "Beta: Use Unicode UTF-8").
    Every row (Configuration > Security, no Master Password at the start): the box "Use master
    password" ticked, the new password and its confirmation typed (wide WM_SETTEXT), OK, every
    question answered Yes / OK, Configuration OK. Then by the row's expectation:
      set      the password was set ("successfully changed"); the box cleared, $RemoveWith (default
               the same text) typed into the removal's "current password" field, OK - PASS when the
               removal was accepted (or, -RemoveRefused, refused as a wrong password).
      notkept  PASS when the dialog stayed open with the message "cannot be kept" and nothing was set.
      okoff    (a confirmation that differs) PASS when OK stayed disabled.
    Rows under the plain program run when the probe's ACP is not UTF-8 (1250 on the maintainer's
    machine); rows -Acp only under the UTF-8 copy.
    MUST run through tools\run_on_hidden_desktop.ps1. Registry exported, restored and verified.
    Exit code = number of FAIL rows.
#>
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$Exe,
    [string]$Acp,
    [string]$Label,
    [string]$OutFile,
    [string[]]$Only,
    [string]$Lib,
    [string]$Mt = 'C:\Program Files (x86)\Windows Kits\10\bin\10.0.26100.0\x64\mt.exe'
)
$ErrorActionPreference = 'Stop'
$Exe = (Resolve-Path -LiteralPath $Exe).Path
if (-not $Lib) { $Lib = Join-Path $PSScriptRoot '..\..\098-long-path-overruns\probe\fix_probe_lib.ps1' }
if ($Only) { $Only = @($Only | ForEach-Object { $_ -split ',' } | ForEach-Object { $_.Trim() } | Where-Object { $_ }) }
function Want([string]$n) { return (-not $Only) -or (@($Only | Where-Object { $n -like ($_ + '*') }).Count -gt 0) }
$others = @(Get-Process tandemcommander, tcmp467_* -ErrorAction SilentlyContinue)
if ($others.Count) { Write-Output ('REFUSED: the program already runs: ' + (($others | ForEach-Object { $_.Path }) -join '; ')); exit 99 }

. $Lib
$Root = $TempRoot + '\tcmp467'
$StartDir = $Root + '\start'
$Key01 = 'HKCU:\Software\Tandem Commander\Settings'
$WmUserConfiguration = 0x8000 + 115
$PageSecurity = 18

# --- the code-page copy ----------------------------------------------------------------------
$Copy = $null
function Make-Copy([string]$Plain, [string]$Code) {
    $dir = Split-Path -Parent $Plain
    $dst = Join-Path $dir ('tcmp467_' + ($Code -replace '[^A-Za-z0-9]', '') + '.exe')
    $orig = Join-Path $Root 'manifest_orig.xml'
    $man = Join-Path $Root 'manifest_acp.xml'
    & $Mt -nologo ('-inputresource:' + $Plain + ';#1') ('-out:' + $orig) | Out-Null
    if (-not (Test-Path -LiteralPath $orig)) { throw 'mt could not read the manifest' }
    $x = [IO.File]::ReadAllText($orig)
    $block = '<asmv3:windowsSettings xmlns="http://schemas.microsoft.com/SMI/2019/WindowsSettings"><activeCodePage>' + $Code + '</activeCodePage></asmv3:windowsSettings>'
    if ($x -match '</asmv3:application>') { $x = $x -replace '</asmv3:application>', ($block + '</asmv3:application>') }
    else { $x = $x -replace '</assembly>', ('<asmv3:application xmlns:asmv3="urn:schemas-microsoft-com:asm.v3">' + $block + '</asmv3:application></assembly>') }
    [IO.File]::WriteAllText($man, $x, (New-Object Text.UTF8Encoding $false))
    Copy-Item -LiteralPath $Plain -Destination $dst -Force
    for ($t = 0; $t -lt 3; $t++) {
        & $Mt -nologo -manifest $man ('-outputresource:' + $dst + ';#1') | Out-Null
        if ($LASTEXITCODE -eq 0) { break }
        Start-Sleep -Milliseconds 800
    }
    if ($LASTEXITCODE -ne 0) { throw "mt could not write the manifest of $dst" }
    $chk = Join-Path $Root 'manifest_check.xml'
    & $Mt -nologo ('-inputresource:' + $dst + ';#1') ('-out:' + $chk) | Out-Null
    if (-not (([IO.File]::ReadAllText($chk)) -match ('<activeCodePage>' + [regex]::Escape($Code) + '</activeCodePage>'))) { throw "the manifest of $dst lacks activeCodePage" }
    return $dst
}

function Reg-Set([string]$sub, [string]$name, $value, [string]$type) {
    $k = $Key01 + $(if ($sub) { '\' + $sub } else { '' })
    if (-not (Test-Path $k)) { [void](New-Item -Path $k -Force) }
    Set-ItemProperty -Path $k -Name $name -Value $value -Type $type
}
function Reg-Get([string]$sub, [string]$name) {
    $k = $Key01 + '\' + $sub
    if (-not (Test-Path $k)) { return $null }
    $p = Get-ItemProperty -Path $k -Name $name -ErrorAction SilentlyContinue
    if ($null -eq $p) { return $null }
    return $p.$name
}
function No-MasterPassword {
    $k = $Key01 + '\Password Manager'
    if (Test-Path $k) { Remove-Item -Path $k -Recurse -Force }
}
function Open-Config([int]$Id) {
    $known = Get-Tops $Id
    [void][Drv098f]::PostMessageW((Get-Main $Id), $WmUserConfiguration, [IntPtr]0, [IntPtr]0)
    return (Wait-NewWin $Id $known 15)
}
function Find-Any([IntPtr]$Dlg, [int]$CtlId, [string]$Cls) {
    return (@([Drv098f]::Kids($Dlg) | Where-Object { [Drv098f]::GetDlgCtrlID($_) -eq $CtlId -and [Drv098f]::Cls($_) -eq $Cls -and [Drv098f]::IsWindowVisible($_) }) | Select-Object -First 1)
}
# a password field (ES_PASSWORD) answers no WM_GETTEXT of another process: -NoCheck
function Set-Field([IntPtr]$Dlg, [int]$CtlId, [string]$Text, [switch]$NoCheck) {
    $f = Find-Any $Dlg $CtlId 'Edit'
    if (-not $f) { throw ("field $CtlId not found in [{0}] kids: {1}" -f [Drv098f]::Txt($Dlg), ((@([Drv098f]::Kids($Dlg)) | ForEach-Object { '{0}#{1}{2}' -f [Drv098f]::Cls($_), [Drv098f]::GetDlgCtrlID($_), $(if ([Drv098f]::IsWindowVisible($_)) { '' } else { '(h)' }) }) -join ' ')) }
    [void][Drv098f]::SetText($f, $Text, 5000)
    if ($NoCheck) { return }
    $held = [Drv098f]::GetText($f, 5000)
    if ($held -cne $Text) { throw ("field $CtlId did not take the text ({0} of {1} units)" -f $held.Length, $Text.Length) }
}
function Short([string]$s) {
    $s = $s -replace '\[Button id=\d+\] [^|]*(\||$)', ''
    $s = $s -replace '\[Static id=-?\d+\] ', ''
    if ($s.Length -gt 160) { $s = $s.Substring(0, 160) + '...' }
    return $s.Trim()
}
# answers every window except $Keep with Yes / OK; until idle
function Serve-Keep([int]$Id, $Keep = @(), [double]$Seconds = 30) {
    $r = [pscustomobject]@{ Messages = New-Object System.Collections.ArrayList; Fatal = $null; TimedOut = $false }
    $seen = @{}; $idleSince = $null
    $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($true) {
        if ($sw.Elapsed.TotalSeconds -gt $Seconds) { $r.TimedOut = $true; break }
        if (-not (Test-Alive $Id)) { break }
        $wins = @(Get-Tops $Id | Where-Object { [Drv098f]::Cls($_) -ne $MainClass -and $Keep -notcontains $_ })
        if (-not $wins.Count) {
            if ($null -eq $idleSince) { $idleSince = $sw.Elapsed.TotalSeconds }
            if ($sw.Elapsed.TotalSeconds - $idleSince -gt 2.0) { break }
            Start-Sleep -Milliseconds 100; continue
        }
        $idleSince = $null
        foreach ($h in $wins) {
            if (-not [Drv098f]::IsWindow($h)) { continue }
            $d = WinDesc $h
            if ($d -match $FatalRx) { $r.Fatal = $d; return $r }
            if (-not [Drv098f]::IsWindowEnabled($h)) { continue }
            $key = $h.ToInt64()
            if (-not $seen.ContainsKey($key)) { $seen[$key] = $sw.Elapsed.TotalSeconds; continue }
            if ($sw.Elapsed.TotalSeconds - [double]$seen[$key] -lt 0.6) { continue }
            $seen.Remove($key)
            [void]$r.Messages.Add((Short $d))
            $btn = Buttons $h; $pick = $null
            foreach ($want in @(6, 1)) { if (-not $pick) { $pick = $btn | Where-Object { [Drv098f]::GetDlgCtrlID($_) -eq $want } | Select-Object -First 1 } }
            if ($pick) { Click $pick } else { Close-Win $h }
            Start-Sleep -Milliseconds 500
        }
        Start-Sleep -Milliseconds 150
    }
    return $r
}
function Shown($r) { if ($r.Messages.Count) { return ($r.Messages -join ' || ') } else { return 'nothing' } }
function Cfg-Ok([IntPtr]$Cfg) {
    $ok = Buttons $Cfg | Where-Object { [Drv098f]::GetDlgCtrlID($_) -eq 5 -and [Drv098f]::GetParent($_) -eq $Cfg } | Select-Object -First 1
    if ($ok) { Click $ok } else { Click-Ok $Cfg }
}
# the Security page: opens Configuration and clicks "Use master password"; returns @{ Cfg; Dlg }
function Click-UseMaster([int]$Id) {
    $cfg = Open-Config $Id
    if ($cfg -eq [IntPtr]::Zero) { throw 'Configuration opened no window' }
    $box = Find-Any $cfg 1066 'Button'
    if (-not $box) { Close-Win $cfg; throw 'the Security page (check box 1066) is not the page shown' }
    $known = Get-Tops $Id
    Click $box
    $dlg = Wait-NewWin $Id $known 10
    if ($dlg -eq [IntPtr]::Zero) { throw 'clicking "Use master password" opened no dialog' }
    return [pscustomobject]@{ Cfg = $cfg; Dlg = $dlg }
}
function Run-Row([string]$Case, [scriptblock]$Body) {
    if (-not (Want $Case)) { return }
    $before = Reports; $script:RowId = 0; $script:RowFatal = $null
    try { & $Body }
    catch { Row $Case 'ERROR' 'FAIL' $_.Exception.Message }
    finally { if ($script:RowId) { End-Row $Case $script:RowId $script:RowFatal $before } }
}

# --- master password rows ----------------------------------------------------------------------
function Mp-Row([string]$Case, [string]$Pwd, [string]$Expect, [string]$RemoveWith, [string]$Retype, [switch]$RemoveRefused) {
    Run-Row $Case {
        No-MasterPassword
        Reg-Set 'Configuration' 'Last Focused Page' $PageSecurity DWord
        $id = Start-Tc $StartDir; $script:RowId = $id
        # 1. set it
        $s = Click-UseMaster $id
        Set-Field $s.Dlg 1075 $Pwd -NoCheck
        Set-Field $s.Dlg 1076 $(if ($Retype) { $Retype } else { $Pwd }) -NoCheck
        Start-Sleep -Milliseconds 300
        $okBtn = Buttons $s.Dlg | Where-Object { [Drv098f]::GetDlgCtrlID($_) -eq 1 } | Select-Object -First 1
        $okEnabled = [bool]($okBtn -and [Drv098f]::IsWindowEnabled($okBtn))
        if ($Expect -eq 'okoff') {
            # a posted IDOK would bypass the disabled button: the dialog is cancelled
            Row $Case 'RUN' (V (-not $okEnabled)) ("new '{0}', retyped as '{1}': OK enabled {2}" -f (Esc $Pwd), (Esc $Retype), $okEnabled)
            Close-Win $s.Dlg; Start-Sleep -Milliseconds 400; [void](Serve-Keep $id @($s.Cfg) 10)
            Close-Win $s.Cfg; Start-Sleep -Milliseconds 400; [void](Serve-Keep $id @() 10)
            return
        }
        Click-Ok $s.Dlg; Start-Sleep -Milliseconds 700
        $r1 = Serve-Keep $id @($s.Cfg, $s.Dlg)
        if ($r1.Fatal) { $script:RowFatal = $r1.Fatal; Row $Case 'SET' 'FAIL' ('fatal: ' + $r1.Fatal); return }
        $stayed = [Drv098f]::IsWindow($s.Dlg) -and [Drv098f]::IsWindowVisible($s.Dlg)
        if ($stayed) { Close-Win $s.Dlg; Start-Sleep -Milliseconds 400; [void](Serve-Keep $id @($s.Cfg) 10) }
        Cfg-Ok $s.Cfg; Start-Sleep -Milliseconds 700
        $r1b = Serve-Keep $id @()
        if ($r1b.Fatal) { $script:RowFatal = $r1b.Fatal; Row $Case 'SET' 'FAIL' ('fatal: ' + $r1b.Fatal); return }
        $set = ((Shown $r1) -match 'successfully changed') -or ((Shown $r1b) -match 'successfully changed')
        $notKept = $stayed -and ((Shown $r1) -match 'cannot be kept') -and -not $set
        Row $Case 'SET' 'INFO' ("typed {0} units / {1} UTF-8 bytes; OK enabled {2}; dialog stayed {3}; asked: {4} | then: {5}" -f $Pwd.Length, (U8Len $Pwd), $okEnabled, $stayed, (Shown $r1), (Shown $r1b))
        if ($Expect -eq 'notkept') {
            Row $Case 'RUN' (V $notKept) ("refused with 'cannot be kept' and nothing set: {0} (set {1})" -f $notKept, $set)
            return
        }
        if (-not $set) { Row $Case 'RUN' 'FAIL' 'expected to be set, but it was not'; return }
        # 2. remove it
        $with = $(if ($RemoveWith) { $RemoveWith } else { $Pwd })
        $s2 = Click-UseMaster $id
        Set-Field $s2.Dlg 1083 $with -NoCheck
        Click-Ok $s2.Dlg; Start-Sleep -Milliseconds 700
        $r2 = Serve-Keep $id @($s2.Cfg, $s2.Dlg)
        if ($r2.Fatal) { $script:RowFatal = $r2.Fatal; Row $Case 'RUN' 'FAIL' ('fatal: ' + $r2.Fatal); return }
        $stayed2 = [Drv098f]::IsWindow($s2.Dlg) -and [Drv098f]::IsWindowVisible($s2.Dlg)
        if ($stayed2) { Close-Win $s2.Dlg; Start-Sleep -Milliseconds 400; [void](Serve-Keep $id @($s2.Cfg) 10) }
        Cfg-Ok $s2.Cfg; Start-Sleep -Milliseconds 700
        $r2b = Serve-Keep $id @()
        $script:RowFatal = $r2b.Fatal
        $wrong = (Shown $r2) -match 'did not enter the correct'
        $accepted = (-not $stayed2) -and (-not $wrong) -and ((Shown $r2) -match 'deleted your Master Password')
        $ok = $(if ($RemoveRefused) { $wrong -and -not $accepted } else { $accepted })
        Row $Case 'RUN' (V ($ok -and -not $r2b.Fatal)) ("removal with '{0}': accepted {1}, wrong-password message {2} (expected {3}); asked: {4} | then: {5}" -f (Esc $with), $accepted, $wrong, $(if ($RemoveRefused) { 'refused' } else { 'accepted' }), (Shown $r2), (Shown $r2b))
    }
}
$Cyr = (-join ([char[]](0x041F, 0x0430, 0x0440, 0x043E, 0x043B, 0x044C))) + '1'      # "Parol" in Cyrillic + 1
$Cyr2 = (-join ([char[]](0x041F, 0x0430, 0x0440, 0x0435, 0x043B, 0x044C))) + '1'     # one letter differs
$BestFit = 'Heslo-' + [char]0x0101 + '1'                                              # a-macron: 'a' by best fit in 1250
$Cz = 'P' + [char]0x0159 + [char]0x00ED + 'li' + [char]0x0161 + '-' + [char]0x017E + 'lu' + [char]0x0165 + 'ou' + [char]0x010D + 'k' + [char]0x00FD + '1'

$backup = Join-Path $env:TEMP 'tcmp467_backup.reg'
$existed = Backup-Reg $backup
$restored = $false; $nf = 0
try {
    if ([IO.Directory]::Exists($LP + $Root)) { [IO.Directory]::Delete($LP + $Root, $true) }
    NewDir $StartDir
    Set-Config
    if ($Acp) { $Exe = Make-Copy $Exe $Acp; $Copy = $Exe }
    Out ("mp467_probe (new Master Password letters) {0}" -f $Label)
    Out ("Program : {0}{1}" -f $Exe, $(if ($Acp) { ' (activeCodePage ' + $Acp + ')' } else { '' }))
    $acpNow = [Drv098f]::GetACP()
    Out ("Date    : {0}; registry key existed {1}; probe ACP {2}" -f (Get-Date -Format 'yyyy-MM-dd HH:mm'), $existed, $acpNow)
    Out ''
    Mp-Row 'mp-ascii' 'Probe!Pass1234' 'set'
    Mp-Row 'mp-case' 'Probe!Pass1234' 'okoff' -Retype 'probe!pass1234'
    if ($Acp) {
        # UTF-8: every letter is kept; question marks are not the Cyrillic password
        Mp-Row 'mp-cyr-utf8' $Cyr 'set'
        Mp-Row 'mp-cyr-q-utf8' $Cyr 'set' -RemoveWith '??????1' -RemoveRefused
        Mp-Row 'mp-retype-cyr-utf8' $Cyr 'okoff' -Retype $Cyr2
    }
    elseif ($acpNow -ne 65001) {
        Mp-Row 'mp-cz' $Cz 'set'
        Mp-Row 'mp-cyr' $Cyr 'notkept'
        Mp-Row 'mp-bestfit' $BestFit 'notkept'
        Mp-Row 'mp-retype-cyr' $Cyr 'okoff' -Retype $Cyr2
        # the bytes an earlier version stored for the Cyrillic password are '??????1': such a Master
        # Password still opens with the Cyrillic text typed
        Mp-Row 'mp-old-cyr' '??????1' 'set' -RemoveWith $Cyr
    }
}
catch { Out ('PROBE ERROR: ' + $_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
finally {
    foreach ($p in @($Started)) { if (Test-Alive $p) { Stop-Process -Id $p -Force } }
    Start-Sleep -Milliseconds 600
    $restored = Restore-Reg $backup $existed
    if ($restored -and (Test-Path -LiteralPath $backup)) { Remove-Item -LiteralPath $backup -Force }
    if ($Copy -and (Test-Path -LiteralPath $Copy)) { try { Remove-Item -LiteralPath $Copy -Force } catch { Out ('Copy: ' + $_.Exception.Message) } }
    try { if ([IO.Directory]::Exists($LP + $Root)) { [IO.Directory]::Delete($LP + $Root, $true) } } catch { Out ('Fixture: ' + $_.Exception.Message) }
    $np = @($script:Rows | Where-Object { $_.Verdict -eq 'PASS' }).Count
    $nf = @($script:Rows | Where-Object { $_.Verdict -eq 'FAIL' }).Count
    $nn = @($script:Rows | Where-Object { $_.Verdict -eq 'NOT DRIVEN' }).Count
    Out ''
    Out ("Rows: PASS {0}, FAIL {1}, NOT DRIVEN {2}. Left running: {3}; fixture removed: {4}; registry restored+identical: {5}" -f $np, $nf, $nn, @($Started | Where-Object { Test-Alive $_ }).Count, (-not [IO.Directory]::Exists($LP + $Root)), $restored)
    if ($OutFile) { [IO.File]::WriteAllLines($OutFile, [string[]]$script:Lines, (New-Object Text.UTF8Encoding $false)) }
}
exit $nf

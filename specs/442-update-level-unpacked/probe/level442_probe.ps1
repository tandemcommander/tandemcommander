<#
.SYNOPSIS
    Feature 442 - Configuration > General: the "When a new version is found" list in a copy that was
    not installed by the installer (backlog item update-level-offered-in-unpacked-copy).
    Rows:
      U1-U4  an unpacked copy (the build tree, no uninstall entry names its folder): the list and its
             label are disabled whatever the check box, the stored level is shown and never rewritten
      I1-I3  the same build made "installed" with the Debug seam TC_UPDATE_PROBE_UNINSTALL: the list
             follows the check box and a choice is stored (the behaviour of feature 420 kept)
    Every row prints PASS / FAIL / NOT DRIVEN.
    MUST run through tools\run_on_hidden_desktop.ps1. Backs up the product's registry key and
    restores it (verified by SHA-256); creates and removes a fake uninstall entry under
    HKCU\Software\TC442Probe. No update check runs (the last attempt is set to now, the check
    address points to a closed loopback port).
.PARAMETER Exe   tandemcommander.exe of a Debug build
.PARAMETER Repo  the repository root (default: three folders above this script)
#>
param(
    [Parameter(Mandatory = $true)][string]$Exe,
    [string]$Repo = '',
    [string]$Result = ''
)
$ErrorActionPreference = 'Stop'
$Exe = (Resolve-Path -LiteralPath $Exe).Path
if (-not $Repo) { $Repo = Join-Path $PSScriptRoot '..\..\..' }
. (Join-Path $Repo 'specs\098-long-path-overruns\probe\fix_probe_lib.ps1')
if (-not $Result) { $Result = Join-Path $PSScriptRoot 'level442_result.txt' }
if (Get-Process -Name tandemcommander -ErrorAction SilentlyContinue) { Write-Host 'NOT RUN: a tandemcommander.exe is running (the registry key is shared with it)'; exit 99 }

if (-not ('P442' -as [type])) {
    Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
public static class P442
{
    [DllImport("user32.dll", SetLastError = true)] static extern IntPtr SendMessageTimeoutW(IntPtr h, uint msg, IntPtr w, IntPtr l, uint flags, uint timeout, out IntPtr result);
    // the result of a sent message; long.MinValue when it was not answered in time
    public static long SendR(IntPtr h, uint msg, long w, long l, uint timeout)
    {
        IntPtr res;
        if (SendMessageTimeoutW(h, msg, (IntPtr)w, (IntPtr)l, 2, timeout, out res) == IntPtr.Zero) return long.MinValue;
        return res.ToInt64();
    }
}
'@
}

$Z = [IntPtr]::Zero
$Fx = $TempRoot + '\tc442'
$PanelDir = $Fx + '\panel'
$UcKey = 'HKCU\Software\Tandem Commander\Settings\Update Check'
$CfgKey = 'HKCU\Software\Tandem Commander\Settings\Configuration'
$ProbeKeyRel = 'Software\TC442Probe\Uninstall'
$IdCheck = 6255; $IdLabel = 6297; $IdList = 6298

function T([string]$Case, [string]$Step, [bool]$Ok, [string]$Facts) { Row $Case $Step (V $Ok) $Facts }
function Uc-Set([string]$Name, $Value, [string]$Type = 'DWord') {
    $t = @{ DWord = 'REG_DWORD'; QWord = 'REG_QWORD' }[$Type]
    & reg.exe add $UcKey /v $Name /t $t /d $Value /f | Out-Null
}
function Uc-Get([string]$Name) {
    $p = Get-ItemProperty -LiteralPath ('Registry::' + $UcKey) -Name $Name -ErrorAction SilentlyContinue
    if ($null -eq $p) { return $null }; return $p.$Name
}
function Reset-State([int]$Level, [int]$Check = 1) {
    & cmd.exe /c "reg delete `"$UcKey`" /f >nul 2>&1"
    Uc-Set 'Check At Startup' $Check
    Uc-Set 'Update Level' $Level
    # no check is due: the last attempt is now and it was answered
    Uc-Set 'Last Attempt' ([DateTime]::UtcNow.ToFileTimeUtc()) 'QWord'; Uc-Set 'Last Attempt Answered' 1
    & cmd.exe /c "reg add `"$CfgKey`" /v `"Last Focused Page`" /t REG_DWORD /d 0 /f >nul 2>&1"
}
function Set-Env([bool]$Installed) {
    $env:TC_UPDATECHECK_URL = 'http://127.0.0.1:9/latest/none'
    if ($Installed) { $env:TC_UPDATE_PROBE_UNINSTALL = 'CURRENTUSER:' + $ProbeKeyRel } else { Remove-Item Env:\TC_UPDATE_PROBE_UNINSTALL -ErrorAction SilentlyContinue }
}
function Start-442 {
    $a = @('-t', 'T442', '-l', ('"{0}"' -f $PanelDir), '-r', ('"{0}"' -f $PanelDir))
    $p = Start-Process -FilePath $Exe -ArgumentList $a -PassThru
    [void]$Started.Add($p.Id); [void]$p.Handle; $script:Procs[$p.Id] = $p
    $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($sw.Elapsed.TotalSeconds -lt 60 -and (Test-Alive $p.Id) -and (Get-Main $p.Id) -eq $Z) { Start-Sleep -Milliseconds 100 }
    if ((Get-Main $p.Id) -eq $Z) { throw 'the program did not show its main window' }
    Start-Sleep -Seconds 1
    return $p.Id
}
function Quit([int]$Id) {
    if (-not (Test-Alive $Id)) { return }
    [void][Drv098f]::PostMessageW((Get-Main $Id), 0x0010, $Z, $Z)
    $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($sw.Elapsed.TotalSeconds -lt 25 -and (Test-Alive $Id)) { Start-Sleep -Milliseconds 50 }
    if (Test-Alive $Id) { Kill-Mine $Id }
}
function Ctl([IntPtr]$Dlg, [int]$CtlId) { foreach ($k in [Drv098f]::Kids($Dlg)) { if ([Drv098f]::GetDlgCtrlID($k) -eq $CtlId) { return $k } }; return $Z }
function Gone([IntPtr]$H, [double]$Seconds = 5) { $sw = [Diagnostics.Stopwatch]::StartNew(); while ($sw.Elapsed.TotalSeconds -lt $Seconds) { if (-not [Drv098f]::IsWindow($H)) { return $true }; Start-Sleep -Milliseconds 100 }; return $false }
function Press-Ok([IntPtr]$Cfg) {
    $ok = Buttons $Cfg | Where-Object { [Drv098f]::Txt($_) -eq 'OK' -and [Drv098f]::GetParent($_) -eq $Cfg } | Select-Object -First 1
    Click $ok; [void](Gone $Cfg 5); Start-Sleep -Milliseconds 500
}
function Open-Cfg([int]$Id) {
    $cfg = Open-ByCmd $Id 686 10
    if ($cfg -eq $Z) { throw 'the Configuration dialog did not open' }
    Start-Sleep -Milliseconds 300
    return $cfg
}
function State([IntPtr]$Cfg) {
    $list = Ctl $Cfg $IdList; $label = Ctl $Cfg $IdLabel; $box = Ctl $Cfg $IdCheck
    if ($list -eq $Z) { throw 'no list 6298 in the Configuration dialog' }
    return [pscustomobject]@{
        List = $list; Box = $box
        ListOn = [Drv098f]::IsWindowEnabled($list); LabelOn = [Drv098f]::IsWindowEnabled($label)
        Visible = [Drv098f]::IsWindowVisible($list)
        Sel = [P442]::SendR($list, 0x0147, 0, 0, 3000)    # CB_GETCURSEL
        Count = [P442]::SendR($list, 0x0146, 0, 0, 3000)  # CB_GETCOUNT
        Checked = [P442]::SendR($box, 0x00F0, 0, 0, 3000) # BM_GETCHECK
    }
}
function Desc($s) { return ('check {0}, list enabled {1} (visible {2}), label enabled {3}, selected {4} of {5}' -f $s.Checked, $s.ListOn, $s.Visible, $s.LabelOn, $s.Sel, $s.Count) }

$Groups = [ordered]@{}

# U: an unpacked copy (no uninstall entry names the build's folder)
$Groups['U'] = {
    Reset-State 2; Set-Env $false
    $id = Start-442
    $cfg = Open-Cfg $id
    $s = State $cfg
    T 'U1' 'disabled' ($s.Checked -eq 1 -and -not $s.ListOn -and -not $s.LabelOn -and $s.Visible -and $s.Sel -eq 2 -and $s.Count -eq 3) ('check on, stored level 2: ' + (Desc $s))
    Click $s.Box; Start-Sleep -Milliseconds 400; $s1 = State $cfg
    Click $s.Box; Start-Sleep -Milliseconds 400; $s2 = State $cfg
    T 'U2' 'toggle' ($s1.Checked -eq 0 -and $s2.Checked -eq 1 -and -not $s1.ListOn -and -not $s2.ListOn -and -not $s1.LabelOn -and -not $s2.LabelOn) ('box cleared: ' + (Desc $s1) + ' | box set again: ' + (Desc $s2))
    Press-Ok $cfg
    T 'U3' 'kept' ((Uc-Get 'Update Level') -eq 2 -and (Uc-Get 'Check At Startup') -eq 1) ('after OK: Update Level {0}, Check At Startup {1}' -f (Uc-Get 'Update Level'), (Uc-Get 'Check At Startup'))
    Quit $id
    # the check box off: the list stays disabled, as before
    Reset-State 1 0; Set-Env $false
    $id = Start-442
    $cfg = Open-Cfg $id; $s = State $cfg
    T 'U4' 'checkoff' ($s.Checked -eq 0 -and -not $s.ListOn -and -not $s.LabelOn -and $s.Sel -eq 1) ('check off, stored level 1: ' + (Desc $s))
    Close-Win $cfg; [void](Gone $cfg 5)
    Quit $id
}

# I: the same build made "installed" (Debug seam) - the behaviour of feature 420 kept
$Groups['I'] = {
    Reset-State 1; Set-Env $true
    $id = Start-442
    $cfg = Open-Cfg $id
    $s = State $cfg
    T 'I1' 'enabled' ($s.Checked -eq 1 -and $s.ListOn -and $s.LabelOn -and $s.Sel -eq 1 -and $s.Count -eq 3) ('installed, check on, stored level 1: ' + (Desc $s))
    Click $s.Box; Start-Sleep -Milliseconds 400; $s1 = State $cfg
    Click $s.Box; Start-Sleep -Milliseconds 400; $s2 = State $cfg
    T 'I2' 'follows' ($s1.Checked -eq 0 -and -not $s1.ListOn -and -not $s1.LabelOn -and $s2.Checked -eq 1 -and $s2.ListOn -and $s2.LabelOn) ('box cleared: ' + (Desc $s1) + ' | box set again: ' + (Desc $s2))
    [void][P442]::SendR($s.List, 0x014E, 2, 0, 3000)   # CB_SETCURSEL 2
    Press-Ok $cfg
    T 'I3' 'store' ((Uc-Get 'Update Level') -eq 2) ('installed, third item chosen and OK: Update Level ' + (Uc-Get 'Update Level'))
    Quit $id
}

# ---- run ------------------------------------------------------------------------------------
$regFile = Join-Path $TempRoot 'tc442_backup.reg'
$existed = Backup-Reg $regFile
Out ('Feature 442 probe, {0}, exe {1}, registry backup {2}' -f (Get-Date -Format s), $Exe, $regFile)
$restoredOk = $false
try {
    [void][IO.Directory]::CreateDirectory($PanelDir)
    & reg.exe add ('HKCU\' + $ProbeKeyRel) /v InstallLocation /t REG_SZ /d ((Split-Path $Exe) + '\') /f | Out-Null
    foreach ($g in $Groups.Keys) {
        Out ('--- group ' + $g)
        try { & $Groups[$g] }
        catch { Row $g 'ERROR' 'FAIL' ($_.Exception.Message + ' @ ' + $_.InvocationInfo.ScriptLineNumber) }
        foreach ($i in @($Started)) { if (Test-Alive $i) { Kill-Mine $i } }
    }
}
finally {
    foreach ($i in @($Started)) { if (Test-Alive $i) { Kill-Mine $i } }
    & cmd.exe /c "reg delete HKCU\Software\TC442Probe /f >nul 2>&1"
    $restoredOk = Restore-Reg $regFile $existed
    foreach ($n in @('TC_UPDATECHECK_URL', 'TC_UPDATE_PROBE_UNINSTALL')) { Remove-Item ('Env:\' + $n) -ErrorAction SilentlyContinue }
    if (Test-Path -LiteralPath $Fx) { Remove-Item -LiteralPath $Fx -Recurse -Force -ErrorAction SilentlyContinue }
}
$pass = @($script:Rows | Where-Object { $_.Verdict -eq 'PASS' }).Count
$fail = @($script:Rows | Where-Object { $_.Verdict -eq 'FAIL' }).Count
$nd = @($script:Rows | Where-Object { $_.Verdict -eq 'NOT DRIVEN' }).Count
Out ('TOTAL: {0} PASS, {1} FAIL, {2} NOT DRIVEN; registry restored: {3}' -f $pass, $fail, $nd, $restoredOk)
$script:Lines | Set-Content -LiteralPath $Result -Encoding UTF8
exit $fail

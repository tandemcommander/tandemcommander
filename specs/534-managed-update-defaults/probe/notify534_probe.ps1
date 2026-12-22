<#
.SYNOPSIS
    Feature 534 - a managed installation only notifies. Debug build, hidden desktop.
    The helpers are those of 422's probe; 420's fixture server; no installer is ever started
    (seam TC_UPDATE_PROBE_RUNLOG). The kind of installation comes from TC_UPDATE_PROBE_UNINSTALL, the user and
    the host from TC_UPDATE_PROBE_HOST ("<administrator><multi-session host>").
    Groups: C controls (an administrator, the user's own installation: download and offer as before),
    N a standard user of an all-users installation, M a multi-session host, S a plan made before,
    B the About box, T --updatetest.
.PARAMETER Exe   tandemcommander.exe of a Debug build with the feature
.PARAMETER Only  groups to run (default all), e.g. -Only C,N
.PARAMETER Captures  an existing folder: client-area captures (PrintWindow) of the notification and the About box go there
#>
param(
    [Parameter(Mandatory = $true)][string]$Exe,
    [string[]]$Only = @(),
    [string]$Result = '',
    [string]$Captures = ''
)
$ErrorActionPreference = 'Stop'
$Exe = (Resolve-Path -LiteralPath $Exe).Path
. (Join-Path $PSScriptRoot '..\..\098-long-path-overruns\probe\fix_probe_lib.ps1')
. (Join-Path $PSScriptRoot '..\..\416-fluent-icon-set\probe\capture416_lib.ps1')
function Shot([IntPtr]$H, [string]$Name) {
    if (-not $Captures -or $H -eq [IntPtr]::Zero) { return }
    $b = [Cap416]::Capture($H, $true); Save-Png $b (Join-Path $Captures ($Name + '.png')); $b.Dispose()
}
if (-not $Result) { $Result = Join-Path $PSScriptRoot 'notify534_result.txt' }
if ($Only.Count -eq 1 -and $Only[0] -match ',') { $Only = @($Only[0] -split ',') }
if (Get-Process -Name tandemcommander -ErrorAction SilentlyContinue) { Write-Host 'NOT RUN: a tandemcommander.exe is running (the registry key is shared with it)'; exit 99 }

if (-not ('P534' -as [type])) {
    Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
public static class P534
{
    public delegate bool EnumProc(IntPtr h, IntPtr l);
    [DllImport("user32.dll")] static extern bool EnumWindows(EnumProc cb, IntPtr l);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern IntPtr GetPropW(IntPtr h, string name);
    [DllImport("user32.dll")] static extern uint GetWindowThreadProcessId(IntPtr h, out uint pid);
    [DllImport("user32.dll")] static extern bool IsWindowVisible(IntPtr h);
    [DllImport("user32.dll", SetLastError = true)] static extern IntPtr SendMessageTimeoutW(IntPtr h, uint msg, IntPtr w, IntPtr l, uint flags, uint timeout, out IntPtr result);
    public static long SendR(IntPtr h, uint msg, long w, long l, uint timeout)
    {
        IntPtr res;
        if (SendMessageTimeoutW(h, msg, (IntPtr)w, (IntPtr)l, 2, timeout, out res) == IntPtr.Zero) return long.MinValue;
        return res.ToInt64();
    }
    public static IntPtr Notice(uint pid)
    {
        IntPtr found = IntPtr.Zero;
        EnumWindows(delegate(IntPtr h, IntPtr l) {
            uint p; GetWindowThreadProcessId(h, out p);
            if (p == pid && IsWindowVisible(h) && GetPropW(h, "TandemCommander.UpdateNotice") != IntPtr.Zero) { found = h; return false; }
            return true; }, IntPtr.Zero);
        return found;
    }
    // any notification window of the process, also one that is not visible
    public static IntPtr AnyNotice(uint pid)
    {
        IntPtr found = IntPtr.Zero;
        EnumWindows(delegate(IntPtr h, IntPtr l) {
            uint p; GetWindowThreadProcessId(h, out p);
            if (p == pid && GetPropW(h, "TandemCommander.UpdateNotice") != IntPtr.Zero) { found = h; return false; }
            return true; }, IntPtr.Zero);
        return found;
    }
}
'@
}

$Z = [IntPtr]::Zero
$Port = 8534
$Fx = $TempRoot + '\tc534'
$SrvLog = $Fx + '\requests.log'
$RunLog = $Fx + '\runlog.txt'
$OpenLog = $Fx + '\openlog.txt'
$SilentLog = $Fx + '\silentlog.txt'
$PanelDir = $Fx + '\panel'
$Upd = Join-Path $env:LOCALAPPDATA 'Tandem Commander\Updates'
$UcKey = 'HKCU\Software\Tandem Commander\Settings\Update Check'
$ProbeKeyRel = 'Software\TC534Probe\Uninstall'
$Srv420 = (Resolve-Path (Join-Path $PSScriptRoot '..\..\420-auto-update-install\probe\updserver420.py')).Path
$Good = (Resolve-Path (Join-Path $PSScriptRoot '..\..\..\setup\output\tandemcommander-0.2.0-x64-setup.exe')).Path
$Older = (Resolve-Path (Join-Path $PSScriptRoot '..\..\..\setup\output\tandemcommander-0.1.9-x64-setup.exe')).Path
$Foreign = 'C:\Program Files\Inno Setup 7\ISCC.exe'
$Unsigned = 'C:\Program Files\7-Zip\7z.exe'
$InstallerName = 'tandemcommander-0.2.0-x64-setup.exe'
$IdleBusy = '600000000' # the seam value that stands for "the user is working"

# control ids (src/lang/lang.rh)
$ID_OK = 1; $ID_CANCEL = 2; $ID_INSTALLEXIT = 6296; $ID_SKIP = 6250; $ID_ATSTARTUP = 6249; $ID_HINT = 6248
$ID_LEVELLABEL = 6299; $ID_LEVEL = 6300; $ID_DLI = 6301
$CM_HELP_ABOUT = 2216; $CM_HELP_CHECKVERSION = 2217

function T([string]$Case, [string]$Step, [bool]$Ok, [string]$Facts) { Row $Case $Step (V $Ok) $Facts }
function ND([string]$Case, [string]$Step, [string]$Facts) { Row $Case $Step 'NOT DRIVEN' $Facts }

# ---- fixture server (420's) ---------------------------------------------------------------
$script:Srv = $null
function Http-Get([string]$Path) {
    $wc = New-Object Net.WebClient; $wc.Proxy = $null
    try { [void]$wc.DownloadString("http://127.0.0.1:$Port$Path"); return $true } catch { return $false } finally { $wc.Dispose() }
}
function Start-Server {
    Remove-Item -LiteralPath $SrvLog -Force -ErrorAction SilentlyContinue
    $a = @(('"{0}"' -f $Srv420), '--port', $Port, '--log', ('"{0}"' -f $SrvLog),
        '--good', ('"{0}"' -f $Good), '--older', ('"{0}"' -f $Older), '--foreign', ('"{0}"' -f $Foreign), '--unsigned', ('"{0}"' -f $Unsigned))
    $script:Srv = Start-Process -FilePath python -ArgumentList $a -PassThru -WindowStyle Hidden
    $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($sw.Elapsed.TotalSeconds -lt 15) { if (Http-Get '/latest/rel-good') { return }; Start-Sleep -Milliseconds 200 }
    throw 'the fixture server did not start'
}
function Stop-Server { if ($script:Srv -and -not $script:Srv.HasExited) { [void](Http-Get '/stop'); Start-Sleep -Milliseconds 400; if (-not $script:Srv.HasExited) { Stop-Process -Id $script:Srv.Id -Force } } }
function Reqs([string]$Like) {
    $o = @()
    if (Test-Path -LiteralPath $SrvLog) { foreach ($line in @(Get-Content -LiteralPath $SrvLog)) { if ($line) { $j = $line | ConvertFrom-Json; if ($j.path -like $Like) { $o += $j } } } }
    return , $o
}
function AssetReqs { return (Reqs '/repos/*').Count }

# ---- registry and files ----------------------------------------------------------------------
function Uc-Set([string]$Name, $Value, [string]$Type = 'DWord') {
    $t = @{ DWord = 'REG_DWORD'; QWord = 'REG_QWORD'; String = 'REG_SZ' }[$Type]
    & reg.exe add $UcKey /v $Name /t $t /d $Value /f | Out-Null
}
function Uc-Get([string]$Name) {
    $p = Get-ItemProperty -LiteralPath ('Registry::' + $UcKey) -Name $Name -ErrorAction SilentlyContinue
    if ($null -eq $p) { return $null }; return $p.$Name
}
function Uc-Del([string]$Name) { & cmd.exe /c "reg delete `"$UcKey`" /v `"$Name`" /f >nul 2>&1" }
function Arm {
    $v = Uc-Get 'Install Version'
    if ($null -eq $v) { return $null }
    return [pscustomobject]@{ Version = $v; Source = (Uc-Get 'Install Source'); Test = (Uc-Get 'Install Test'); Launches = (Uc-Get 'Install Launches'); Confirmed = (Uc-Get 'Install Confirmed') }
}
function ArmStr($a) { if ($null -eq $a) { return 'no arm' }; return ('arm {0} source {1} test {2} launches {3} confirmed {4}' -f $a.Version, $a.Source, $a.Test, $a.Launches, $a.Confirmed) }
function UpdFiles { if (Test-Path -LiteralPath $Upd) { return , @(Get-ChildItem -LiteralPath $Upd -File | ForEach-Object { $_.Name }) }; return , @() }
function FilesStr { $f = UpdFiles; if ($f.Count) { return ($f -join ', ') }; return 'no files' }
function Runs { if (Test-Path -LiteralPath $RunLog) { return , @(Get-Content -LiteralPath $RunLog | Where-Object { $_ }) }; return , @() }
function RunsStr { $r = Runs; if (-not $r.Count) { return 'nothing started' }; return (($r | ForEach-Object { Esc $_ }) -join ' || ') }
function Reset-State([int]$Level = -1) {
    foreach ($n in @('Last Attempt', 'Last Attempt Answered', 'Last Success', 'Latest Version', 'Latest Published', 'Skipped Version', 'Update Level',
            'Install Version', 'Install Digest', 'Install Source', 'Install Test', 'Install Launches', 'Install Confirmed', 'Download Refused')) { Uc-Del $n }
    Uc-Set 'Check At Startup' 1
    if ($Level -ge 0) { Uc-Set 'Update Level' $Level }
    if (Test-Path -LiteralPath $Upd) { Remove-Item -LiteralPath $Upd -Recurse -Force }
    Remove-Item -LiteralPath $RunLog, $OpenLog, $SilentLog -Force -ErrorAction SilentlyContinue
}
function SilentStr { if (Test-Path -LiteralPath $SilentLog) { $l = @(Get-Content -LiteralPath $SilentLog | Where-Object { $_ }); if ($l.Count) { return ('{0} decisions, last: {1}' -f $l.Count, $l[-1]) } }; return 'no decision logged' }
function NoCheck { Uc-Set 'Last Attempt' ([DateTime]::UtcNow.ToFileTimeUtc()) 'QWord'; Uc-Set 'Last Attempt Answered' 1 }
$NowLike = 'now|"*\Tandem Commander\Updates\tandemcommander-0.2.0-x64-setup.exe" /SP- /SILENT /SUPPRESSMSGBOXES /NORESTART /CLOSEAPPLICATIONS /RESTARTAPPLICATIONS /CURRENTUSER /LOG="*\setup-0.2.0.log"'
$ExitLike = 'exit|"*\Tandem Commander\Updates\tandemcommander-0.2.0-x64-setup.exe" /SP- /VERYSILENT /SUPPRESSMSGBOXES /NORESTART /CLOSEAPPLICATIONS /NORESTARTAPPLICATIONS /CURRENTUSER /LOG="*\setup-0.2.0.log"'

# ---- the program -----------------------------------------------------------------------------
function Set-Env([string]$Fixture = 'rel-good', [string]$Pretend = '0.1.9', [bool]$Eligible = $true, [bool]$Metered = $false,
    [string]$Idle = '0', [bool]$LaunchFail = $false) {
    $env:TC_UPDATECHECK_URL = "http://127.0.0.1:$Port/latest/$Fixture"
    if ($Pretend) { $env:TC_UPDATECHECK_PRETEND_VERSION = $Pretend } else { Remove-Item Env:\TC_UPDATECHECK_PRETEND_VERSION -ErrorAction SilentlyContinue }
    if ($Eligible) { $env:TC_UPDATE_PROBE_UNINSTALL = 'CURRENTUSER:' + $ProbeKeyRel } else { Remove-Item Env:\TC_UPDATE_PROBE_UNINSTALL -ErrorAction SilentlyContinue }
    if ($Metered) { $env:TC_UPDATE_PROBE_METERED = '1' } else { Remove-Item Env:\TC_UPDATE_PROBE_METERED -ErrorAction SilentlyContinue }
    if ($LaunchFail) { $env:TC_UPDATE_PROBE_LAUNCHFAIL = '1' } else { Remove-Item Env:\TC_UPDATE_PROBE_LAUNCHFAIL -ErrorAction SilentlyContinue }
    $env:TC_UPDATE_PROBE_IDLE_MS = $Idle
    $env:TC_UPDATE_PROBE_SILENTLOG = $SilentLog
    $env:TC_UPDATE_PROBE_RUNLOG = $RunLog
    $env:TC_UPDATECHECK_OPENLOG = $OpenLog
}
function Start-421([string[]]$Extra = @(), [string]$Right = '') {
    if (-not $Right) { $Right = $PanelDir }
    $a = @('-t', 'T421', '-l', ('"{0}"' -f $PanelDir), '-r', ('"{0}"' -f $Right)) + $Extra
    $p = Start-Process -FilePath $Exe -ArgumentList $a -PassThru
    [void]$Started.Add($p.Id); [void]$p.Handle; $script:Procs[$p.Id] = $p
    $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($sw.Elapsed.TotalSeconds -lt 60 -and (Test-Alive $p.Id) -and (Get-Main $p.Id) -eq $Z) { Start-Sleep -Milliseconds 100 }
    if ((Get-Main $p.Id) -eq $Z) { throw 'the program did not show its main window' }
    return $p.Id
}
function Quit([int]$Id) {
    if (-not (Test-Alive $Id)) { return 0 }
    $sw = [Diagnostics.Stopwatch]::StartNew()
    [void][Drv098f]::PostMessageW((Get-Main $Id), 0x0010, $Z, $Z)
    while ($sw.Elapsed.TotalSeconds -lt 25 -and (Test-Alive $Id)) { Start-Sleep -Milliseconds 50 }
    if (Test-Alive $Id) { Kill-Mine $Id; return -1 }
    return [math]::Round($sw.Elapsed.TotalSeconds, 2)
}
function Wait-Notice([int]$Id, [double]$Seconds = 30) {
    $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($sw.Elapsed.TotalSeconds -lt $Seconds -and (Test-Alive $Id)) { $h = [P534]::Notice([uint32]$Id); if ($h -ne $Z) { Start-Sleep -Milliseconds 300; return [P534]::Notice([uint32]$Id) }; Start-Sleep -Milliseconds 150 }
    return $Z
}
function Wait-Form([int]$Id, [string]$Form, [double]$Seconds = 40) {
    $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($sw.Elapsed.TotalSeconds -lt $Seconds -and (Test-Alive $Id)) { $h = [P534]::Notice([uint32]$Id); if ($h -ne $Z -and (Form $h) -eq $Form) { return $h }; Start-Sleep -Milliseconds 200 }
    return [P534]::Notice([uint32]$Id)
}
function Ctl([IntPtr]$Dlg, [int]$CtlId) { foreach ($k in [Drv098f]::Kids($Dlg)) { if ([Drv098f]::GetDlgCtrlID($k) -eq $CtlId) { return $k } }; return $Z }
function CtlText([IntPtr]$Dlg, [int]$CtlId) { $c = Ctl $Dlg $CtlId; if ($c -eq $Z) { return '<none>' }; return [Drv098f]::Txt($c) }
function Vis([IntPtr]$Dlg, [int]$CtlId) { $c = Ctl $Dlg $CtlId; return ($c -ne $Z -and [Drv098f]::IsWindowVisible($c)) }
function Ena([IntPtr]$Dlg, [int]$CtlId) { $c = Ctl $Dlg $CtlId; return ($c -ne $Z -and [Drv098f]::IsWindowEnabled($c)) }
# classic / classic-dli (Download & Install shown) / offer / offer-noexit / none
function Form([IntPtr]$H) {
    if ($H -eq $Z) { return 'none' }
    $ok = CtlText $H $ID_OK
    if ($ok -eq '&Download') { if (Vis $H $ID_DLI) { return 'classic-dli' }; return 'classic' }
    if ($ok -eq 'Install &Now') { return 'offer' } # feature 422: no Install When I Close any more
    return ('other(' + $ok + ')')
}
function DefId([IntPtr]$H) { $r = [P534]::SendR($H, 0x0400, 0, 0, 3000); if ($r -eq [long]::MinValue) { return -1 }; return [int]($r -band 0xFFFF) }
function LevelSel([IntPtr]$H) { $c = Ctl $H $ID_LEVEL; if ($c -eq $Z) { return -2 }; return [int][P534]::SendR($c, 0x0147, 0, 0, 3000) }
function LevelCount([IntPtr]$H) { $c = Ctl $H $ID_LEVEL; if ($c -eq $Z) { return -2 }; return [int][P534]::SendR($c, 0x0146, 0, 0, 3000) }
# chooses a level as the user does: the selection, then CBN_SELCHANGE to the dialog
function Choose-Level([IntPtr]$H, [int]$Level) {
    $c = Ctl $H $ID_LEVEL
    [void][P534]::SendR($c, 0x014E, $Level, 0, 3000)
    $w = ($ID_LEVEL -band 0xFFFF) -bor (1 -shl 16)
    [void][Drv098f]::PostMessageW($H, 0x0111, [IntPtr]$w, $c)
}
function Press([IntPtr]$Dlg, [int]$CtlId) { $c = Ctl $Dlg $CtlId; if ($c -ne $Z) { Click $c } }
function Gone([IntPtr]$H, [double]$Seconds = 5) { $sw = [Diagnostics.Stopwatch]::StartNew(); while ($sw.Elapsed.TotalSeconds -lt $Seconds) { if (-not [Drv098f]::IsWindow($H)) { return $true }; Start-Sleep -Milliseconds 100 }; return $false }
function Wait-Run([int]$Count, [double]$Seconds = 15) { $sw = [Diagnostics.Stopwatch]::StartNew(); while ($sw.Elapsed.TotalSeconds -lt $Seconds) { if ((Runs).Count -ge $Count) { return $true }; Start-Sleep -Milliseconds 150 }; return $false }
function Wait-Arm([double]$Seconds = 40) { $sw = [Diagnostics.Stopwatch]::StartNew(); while ($sw.Elapsed.TotalSeconds -lt $Seconds) { $a = Arm; if ($null -ne $a) { return $a }; Start-Sleep -Milliseconds 200 }; return $null }
# the visible message boxes of the process (#32770 that is not the notification)
function MsgBoxes([int]$Id) {
    $n = [P534]::AnyNotice([uint32]$Id)
    return @(Get-Tops $Id | Where-Object { [Drv098f]::Cls($_) -eq '#32770' -and $_ -ne $n -and [Drv098f]::IsWindowVisible($_) })
}
function Wait-MsgBox([int]$Id, [double]$Seconds = 20) { $sw = [Diagnostics.Stopwatch]::StartNew(); while ($sw.Elapsed.TotalSeconds -lt $Seconds) { $m = MsgBoxes $Id; if ($m.Count) { return $m[0] }; Start-Sleep -Milliseconds 150 }; return $Z }
# watches for a notification window during 'Seconds'; TRUE when one ever appeared
function Notice-Seen([int]$Id, [double]$Seconds) { $sw = [Diagnostics.Stopwatch]::StartNew(); while ($sw.Elapsed.TotalSeconds -lt $Seconds) { if ([P534]::AnyNotice([uint32]$Id) -ne $Z) { return $true }; Start-Sleep -Milliseconds 100 }; return $false }

$Groups = [ordered]@{}
$Digest = (Get-FileHash -LiteralPath $Good -Algorithm SHA256).Hash.ToLowerInvariant()
$Notes = 'https://github.com/tandemcommander/tandemcommander/releases/tag/v0.2.0'

# $Kind: ALLUSERS / CURRENTUSER; $HostFacts: "<administrator><multi-session host>"
function Set-Managed([string]$Kind, [string]$HostFacts, [string]$Pretend = '0.1.9') {
    Set-Env -Pretend $Pretend
    $env:TC_UPDATE_PROBE_UNINSTALL = $Kind + ':' + $ProbeKeyRel
    $env:TC_UPDATE_PROBE_HOST = $HostFacts
}
function Opened { if (Test-Path -LiteralPath $OpenLog) { return ((Get-Content -LiteralPath $OpenLog) -join ' ') }; return '' }

# an ordinary installation: downloaded and offered
function Check-Offer([string]$Case, [string]$Kind, [string]$HostFacts) {
    Reset-State 1; Set-Managed $Kind $HostFacts; $before = AssetReqs
    $id = Start-421; $h = Wait-Form $id 'offer' 20
    T $Case 'offer' ((Form $h) -eq 'offer' -and (AssetReqs) -gt $before -and (Ena $h $ID_LEVEL) -and (UpdFiles) -contains $InstallerName) ('{0} {1}: form {2}, asset requests {3}, level enabled {4}, {5}' -f $Kind, $HostFacts, (Form $h), ((AssetReqs) - $before), (Ena $h $ID_LEVEL), (FilesStr))
    Kill-Mine $id
}
function Check-Notify([string]$Case, [string]$Kind, [string]$HostFacts, [int]$Level, [string[]]$Extra = @(), [string]$Pretend = '0.1.9') {
    Reset-State $Level; Set-Managed $Kind $HostFacts $Pretend; $before = AssetReqs
    $id = Start-421 $Extra; $h = Wait-Notice $id 20; Start-Sleep -Seconds 2
    $hint = CtlText $h $ID_HINT
    Shot $h ($Case + '_notice')
    T $Case 'window' ($h -ne $Z -and -not (Vis $h $ID_OK) -and -not (Vis $h $ID_DLI) -and (Vis $h $ID_CANCEL) -and (Vis $h $ID_SKIP) -and (DefId $h) -eq $ID_CANCEL -and $hint -like 'Tandem Commander does not update itself on this computer.*administrator.') ('{0} {1} level {2}: Download {3}, Download & Install {4}, default {5}, hint "{6}"' -f $Kind, $HostFacts, $Level, (Vis $h $ID_OK), (Vis $h $ID_DLI), (DefId $h), (Esc $hint))
    T $Case 'level' (-not (Ena $h $ID_LEVEL) -and (LevelSel $h) -eq $Level -and (Uc-Get 'Update Level') -eq $Level) ('level enabled {0}, selected {1}, stored {2}' -f (Ena $h $ID_LEVEL), (LevelSel $h), (Uc-Get 'Update Level'))
    # the hidden buttons' commands do nothing
    foreach ($c in $ID_OK, $ID_DLI) { [void][Drv098f]::PostMessageW($h, 0x0111, [IntPtr]$c, $Z) }
    Start-Sleep -Milliseconds 700
    T $Case 'nothing' ((AssetReqs) -eq $before -and (UpdFiles).Count -eq 0 -and (Runs).Count -eq 0 -and $null -eq (Arm) -and (Opened) -eq '' -and [Drv098f]::IsWindow($h)) ('asset requests {0}, {1}, {2}, {3}, opened "{4}"' -f ((AssetReqs) - $before), (FilesStr), (RunsStr), (ArmStr (Arm)), (Opened))
    Kill-Mine $id
}

$Groups['C'] = { Check-Offer 'C1' 'ALLUSERS' '10'; Check-Offer 'C2' 'CURRENTUSER' '00' }
$Groups['N'] = { foreach ($lv in 0, 1, 2) { Check-Notify ('N' + $lv) 'ALLUSERS' '00' $lv } }
$Groups['M'] = { Check-Notify 'M1' 'ALLUSERS' '11' 1; Check-Notify 'M2' 'CURRENTUSER' '01' 2 }
$Groups['T'] = { Check-Notify 'T1' 'ALLUSERS' '00' 1 @('--updatetest') '' }

# a plan the user confirmed before, its installer in the updates folder
$Groups['S'] = {
    function Plan { Reset-State 1; NoCheck
        [void][IO.Directory]::CreateDirectory($Upd); Copy-Item -LiteralPath $Good -Destination (Join-Path $Upd $InstallerName)
        Uc-Set 'Install Version' '0.2.0' 'String'; Uc-Set 'Install Digest' $Digest 'String'
        foreach ($p in @(('Install Source', 1), ('Install Test', 0), ('Install Launches', 0), ('Install Confirmed', 0))) { Uc-Set $p[0] $p[1] } }
    Plan; Set-Managed 'ALLUSERS' '10'
    $id = Start-421; $got = Wait-Run 1 15
    T 'S0' 'control' $got ('an administrator: the plan is completed at the start: ' + (RunsStr))
    Kill-Mine $id
    Plan; Set-Managed 'ALLUSERS' '00'
    $id = Start-421; Start-Sleep -Seconds 5
    T 'S1' 'inert' ((Runs).Count -eq 0 -and $null -ne (Arm) -and (UpdFiles) -contains $InstallerName -and [P534]::AnyNotice([uint32]$id) -eq $Z) ('a standard user: {0}; {1}; {2}' -f (RunsStr), (ArmStr (Arm)), (FilesStr))
    Kill-Mine $id
    Plan; Set-Managed 'ALLUSERS' '00' '0.2.0'
    $id = Start-421; Start-Sleep -Seconds 4
    T 'S2' 'reached' ((Runs).Count -eq 0 -and $null -eq (Arm) -and (UpdFiles).Count -eq 0) ('the version was reached: {0}; {1}; {2}' -f (RunsStr), (ArmStr (Arm)), (FilesStr))
    Kill-Mine $id
}

$Groups['B'] = {
    # the link's text is drawn by the program's own control and cannot be read from outside; the opened address decides
    foreach ($c in @(@('B1', '00', $Notes), @('B0', '10', 'https://github.com/tandemcommander/tandemcommander/releases/download/v0.2.0/tandemcommander-0.2.0-x64-setup.exe'))) {
        Reset-State 1; NoCheck; Uc-Set 'Latest Version' '0.2.0' 'String'; Set-Managed 'ALLUSERS' $c[1]
        $id = Start-421; Start-Sleep -Seconds 1
        $known = Get-Tops $id; Post-Cmd (Get-Main $id) $CM_HELP_ABOUT; $about = Wait-NewWin $id $known 10
        Shot $about ($c[0] + '_about')
        [void][Drv098f]::PostMessageW($about, 0x0111, [IntPtr]6257, $Z); Start-Sleep -Seconds 1
        T $c[0] 'about' ((Opened).TrimEnd().EndsWith($c[2])) ('host {0}: the link opened "{1}"' -f $c[1], (Opened))
        Kill-Mine $id
    }
}

# ---- run --------------------------------------------------------------------------------------
if ((Test-Path -LiteralPath $Upd) -and @(Get-ChildItem -LiteralPath $Upd -Force).Count -gt 0) { Write-Host "NOT RUN: $Upd is not empty"; exit 98 }
$updParentExisted = Test-Path -LiteralPath (Split-Path $Upd)
$regFile = Join-Path $TempRoot 'tc534_backup.reg'
$existed = Backup-Reg $regFile
Out ('Feature 534 probe, {0}, exe {1}, registry backup {2}' -f (Get-Date -Format s), $Exe, $regFile)
$restoredOk = $false
try {
    [void][IO.Directory]::CreateDirectory($PanelDir)
    & reg.exe add ('HKCU\' + $ProbeKeyRel) /v InstallLocation /t REG_SZ /d ((Split-Path $Exe) + '\') /f | Out-Null
    Start-Server
    foreach ($g in $Groups.Keys) {
        if ($Only.Count -and -not ($Only | Where-Object { $g -like $_ })) { continue }
        Out ('--- group ' + $g)
        try { & $Groups[$g] }
        catch { Row $g 'ERROR' 'FAIL' ($_.Exception.Message + ' @ ' + $_.InvocationInfo.ScriptLineNumber) }
        foreach ($i in @($Started)) { if (Test-Alive $i) { Kill-Mine $i } }
        Start-Sleep -Milliseconds 500
    }
}
finally {
    foreach ($i in @($Started)) { if (Test-Alive $i) { Kill-Mine $i } }
    Stop-Server
    & cmd.exe /c "reg delete HKCU\Software\TC534Probe /f >nul 2>&1"
    if (Test-Path -LiteralPath $Upd) { Remove-Item -LiteralPath $Upd -Recurse -Force }
    if (-not $updParentExisted -and (Test-Path -LiteralPath (Split-Path $Upd))) { Remove-Item -LiteralPath (Split-Path $Upd) -Recurse -Force }
    $restoredOk = Restore-Reg $regFile $existed
    foreach ($n in @('TC_UPDATECHECK_URL', 'TC_UPDATECHECK_PRETEND_VERSION', 'TC_UPDATE_PROBE_UNINSTALL', 'TC_UPDATE_PROBE_METERED', 'TC_UPDATE_PROBE_RUNLOG', 'TC_UPDATECHECK_OPENLOG', 'TC_UPDATE_PROBE_LAUNCHFAIL', 'TC_UPDATE_PROBE_IDLE_MS', 'TC_UPDATE_PROBE_HOST')) { Remove-Item ('Env:\' + $n) -ErrorAction SilentlyContinue }
}
$pass = @($script:Rows | Where-Object { $_.Verdict -eq 'PASS' }).Count
$fail = @($script:Rows | Where-Object { $_.Verdict -eq 'FAIL' }).Count
$nd = @($script:Rows | Where-Object { $_.Verdict -eq 'NOT DRIVEN' }).Count
Out ('TOTAL: {0} PASS, {1} FAIL, {2} NOT DRIVEN; registry restored: {3}' -f $pass, $fail, $nd, $restoredOk)
$script:Lines | Set-Content -LiteralPath $Result -Encoding UTF8
exit $fail

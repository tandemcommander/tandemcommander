<#
.SYNOPSIS
    Feature 447 - the installer without the licence, disclaimer and Ready pages; unattended
    installation. Runs on the hidden desktop (tools\run_on_hidden_desktop.ps1), per user only,
    never elevated.

.DESCRIPTION
    Generates a probe installer "TC447 Probe" from setup\tandemcommander.iss: only the identity
    (AppId, MyAppName, MyAppExeName) and the payload ([Files] -> one text file; [Icons] and [Run]
    dropped) are replaced, plus OutputDir / OutputBaseFilename / SetupIconFile; every other line of
    [Setup], and [Languages], [Tasks], [CustomMessages] and [Code] are copied verbatim (read back and
    compared section by section after generation).
    So the wizard pages, the captions and the install-mode logic are the real script's.

    Cases (rows in the result file):
      S0  /VERYSILENT /NORESTART /LANG=english, no /SUPPRESSMSGBOXES, no installation present:
          the install-mode question must appear (negative control for the documented rule
          "/SUPPRESSMSGBOXES is required"); the probe closes it (= Cancel) -> non-zero exit code.
      S1  /VERYSILENT /SUPPRESSMSGBOXES /NORESTART /CURRENTUSER: fresh per-user install - no
          window, exit 0, uninstall key in HKCU only, folder under %LOCALAPPDATA%\Programs.
      S2  /VERYSILENT /SUPPRESSMSGBOXES /NORESTART (no switch) over S1: update in the per-user
          mode (previous-installation lookup), no window, no elevation, exit 0.
      U1  silent uninstall of the probe -> key and folder gone.
      I1  interactive fresh install, /LANG=english /CURRENTUSER, page by page: page titles, the
          Next caption and its enabled state; no License / Disclaimer / Ready page; the page
          before Installing has the language's ButtonInstall caption.
      I2  interactive update over I1, /LANG=czech, no switch: the same checks in Czech.
      U2  silent uninstall.
      R   (unless -SkipReal) the REAL script compiled into the work folder, installed
          /VERYSILENT /SUPPRESSMSGBOXES /NORESTART /CURRENTUSER /DIR=<work>\realinst on this
          machine that has the product per machine: the switch wins (a separate per-user copy),
          exit 0, the licence texts of feature 441 are installed; then uninstalled silently.
      N*  NOT DRIVEN rows: steps that need elevation (UAC on the maintainer's desktop).

    With -Before the walk also accepts a licence page and ticks a disclaimer checkbox (to record
    the 0.4.0 baseline); without it such pages are FAILs.

.PARAMETER Iss     the installer script (default: setup\tandemcommander.iss)
.PARAMETER Result  the result file (default: probe\result.txt, or result_before.txt with -Before)
.PARAMETER Before  baseline run on the unchanged script
.PARAMETER SkipReal  skip case R
#>
param([string]$Iss = '', [string]$Result = '', [switch]$Before, [switch]$SkipReal)
$ErrorActionPreference = 'Stop'

$Root = (Resolve-Path (Join-Path $PSScriptRoot '..\..\..')).Path
if (-not $Iss) { $Iss = Join-Path $Root 'setup\tandemcommander.iss' }
$Iss = (Resolve-Path -LiteralPath $Iss).Path
if (-not $Result) { $Result = Join-Path $PSScriptRoot ($(if ($Before) { 'result_before.txt' } else { 'result.txt' })) }

$Iscc = Join-Path $env:ProgramFiles 'Inno Setup 7\ISCC.exe'
if (-not (Test-Path -LiteralPath $Iscc)) { $Iscc = Join-Path ${env:ProgramFiles(x86)} 'Inno Setup 6\ISCC.exe' }
if (-not (Test-Path -LiteralPath $Iscc)) { Write-Host 'NOT RUN: ISCC.exe not found'; exit 99 }
$IsDir = Split-Path -Parent $Iscc

$Work = Join-Path ([IO.Path]::GetFullPath($env:TEMP)) 'tc447probe'
$ProbeGuid = '{7A1D4F0E-447B-4C5A-9E21-3C0FFEE44700}'
$ProbeName = 'TC447 Probe'
$RealGuid = '{35C0B0DC-DB73-429C-AAA8-FBC41C937F66}'
$UninstRel = 'Software\Microsoft\Windows\CurrentVersion\Uninstall\'
$Utf8 = New-Object System.Text.UTF8Encoding($false)

$script:Lines = New-Object System.Collections.Generic.List[string]
$script:Fails = 0
function Out([string]$s) { Write-Host $s; [void]$script:Lines.Add($s) }
function Row([string]$Case, [string]$Verdict, [string]$Facts) {
    if ($Verdict -eq 'FAIL') { $script:Fails++ }
    Out ('{0,-4} {1,-10} {2}' -f $Case, $Verdict, $Facts)
}
function V([bool]$ok) { if ($ok) { 'PASS' } else { 'FAIL' } }
function Save { [IO.File]::WriteAllLines($Result, $script:Lines, $Utf8) }

Add-Type -TypeDefinition @'
using System;
using System.Collections.Generic;
using System.Runtime.InteropServices;
using System.Text;
public static class W447
{
    public delegate bool EnumProc(IntPtr h, IntPtr l);
    [StructLayout(LayoutKind.Sequential)] public struct RECT { public int Left, Top, Right, Bottom; }
    [DllImport("user32.dll")] public static extern bool EnumWindows(EnumProc cb, IntPtr l);
    [DllImport("user32.dll")] public static extern bool EnumChildWindows(IntPtr p, EnumProc cb, IntPtr l);
    [DllImport("user32.dll")] public static extern uint GetWindowThreadProcessId(IntPtr h, out uint pid);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] public static extern int GetClassNameW(IntPtr h, StringBuilder s, int n);
    [DllImport("user32.dll")] public static extern bool IsWindowVisible(IntPtr h);
    [DllImport("user32.dll")] public static extern bool IsWindowEnabled(IntPtr h);
    [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr h, out RECT r);
    [DllImport("user32.dll")] public static extern bool PostMessageW(IntPtr h, uint m, IntPtr w, IntPtr l);
    [DllImport("user32.dll", CharSet = CharSet.Unicode, EntryPoint = "SendMessageTimeoutW")]
    public static extern IntPtr SendText(IntPtr h, uint m, IntPtr w, StringBuilder l, uint f, uint t, out IntPtr r);
    public static List<IntPtr> Tops(HashSet<uint> pids) {
        var l = new List<IntPtr>();
        EnumWindows((h, x) => { uint p; GetWindowThreadProcessId(h, out p); if (pids.Contains(p) && IsWindowVisible(h)) l.Add(h); return true; }, IntPtr.Zero);
        return l;
    }
    public static List<IntPtr> Kids(IntPtr parent) {
        var l = new List<IntPtr>();
        EnumChildWindows(parent, (h, x) => { l.Add(h); return true; }, IntPtr.Zero);
        return l;
    }
    public static string Cls(IntPtr h) { var s = new StringBuilder(256); GetClassNameW(h, s, 256); return s.ToString(); }
    public static string Txt(IntPtr h) {   // WM_GETTEXT with a timeout: never hangs on a busy window
        var s = new StringBuilder(2048); IntPtr r;
        SendText(h, 0x000D, (IntPtr)2048, s, 2, 2000, out r);
        return s.ToString();
    }
    public static int Left(IntPtr h) { RECT r; GetWindowRect(h, out r); return r.Left; }
    public static int Top(IntPtr h) { RECT r; GetWindowRect(h, out r); return r.Top; }
}
'@

# ---------------------------------------------------------------------------------------------
# messages of the Inno Setup language files (UTF-8)
function Isl([string]$Lang) {
    $f = if ($Lang -eq 'english') { Join-Path $IsDir 'Default.isl' } else { Join-Path $IsDir ('Languages\' + (Get-Culture).TextInfo.ToTitleCase($Lang) + '.isl') }
    $m = @{}
    foreach ($l in [IO.File]::ReadAllLines($f, [Text.Encoding]::UTF8)) {
        if ($l -match '^([A-Za-z0-9]+)=(.*)$') { $m[$Matches[1]] = $Matches[2] }
    }
    return $m
}
# a button caption as shown: the wizard draws "&Next >" / "< &Back" without the arrows
function Cap([string]$s) { return $s.Replace(' >', '').Replace('< ', '').Trim() }
$Msg = @{ english = (Isl 'english'); czech = (Isl 'czech') }

# ---------------------------------------------------------------------------------------------
# the probe script
function Get-Sections([string[]]$lines) {
    $secs = New-Object System.Collections.Generic.List[object]
    $cur = [pscustomobject]@{ Name = ''; Lines = (New-Object System.Collections.Generic.List[string]) }
    foreach ($l in $lines) {
        if ($l -match '^\[([A-Za-z]+)\]\s*$') {
            $secs.Add($cur)
            $cur = [pscustomobject]@{ Name = $Matches[1]; Lines = (New-Object System.Collections.Generic.List[string]) }
        }
        $cur.Lines.Add($l)
    }
    $secs.Add($cur)
    return $secs
}

function Make-ProbeIss {
    $src = [IO.File]::ReadAllText($Iss, [Text.Encoding]::UTF8) -split "`r?`n"
    $payloadDir = Join-Path $Work 'payload'
    [void](New-Item -ItemType Directory -Force -Path $payloadDir)
    [IO.File]::WriteAllText((Join-Path $payloadDir 'payload.txt'), "feature 447 probe payload`r`n", $Utf8)
    $out = New-Object System.Collections.Generic.List[string]
    $replaced = @{}
    $verbatim = 0
    foreach ($s in (Get-Sections $src)) {
        switch ($s.Name) {
            '' {
                foreach ($l in $s.Lines) {
                    if ($l -match '^#define\s+MyAppName\s') { $out.Add('#define MyAppName "' + $ProbeName + '"'); $replaced['MyAppName'] = 1 }
                    elseif ($l -match '^#define\s+MyAppExeName\s') { $out.Add('#define MyAppExeName "payload.txt"'); $replaced['MyAppExeName'] = 1 }
                    else { $out.Add($l); $verbatim++ }
                }
            }
            'Setup' {
                foreach ($l in $s.Lines) {
                    if ($l -match '^AppId=') { $out.Add('AppId={' + $ProbeGuid); $replaced['AppId'] = 1 }
                    elseif ($l -match '^SetupIconFile=') { $out.Add('SetupIconFile=' + (Join-Path (Split-Path -Parent $Iss) 'setup.ico')); $replaced['SetupIconFile'] = 1 }
                    elseif ($l -match '^OutputDir=') { $out.Add('OutputDir=' + $Work); $replaced['OutputDir'] = 1 }
                    elseif ($l -match '^OutputBaseFilename=') { $out.Add('OutputBaseFilename=tc447probe-setup'); $replaced['OutputBaseFilename'] = 1 }
                    elseif ($l -match '^LicenseFile=(.+)$') { $out.Add('LicenseFile=' + (Join-Path (Split-Path -Parent $Iss) $Matches[1])); $replaced['LicenseFile'] = 1 }
                    else { $out.Add($l); $verbatim++ }
                }
            }
            'Files' {
                $out.Add('[Files]')
                $out.Add('Source: "' + (Join-Path $payloadDir 'payload.txt') + '"; DestDir: "{app}"; Flags: ignoreversion')
                $replaced['Files'] = 1
            }
            'Icons' { $replaced['Icons'] = 1 }
            'Run' { $replaced['Run'] = 1 }
            default { foreach ($l in $s.Lines) { $out.Add($l); $verbatim++ } }
        }
    }
    foreach ($k in 'MyAppName', 'MyAppExeName', 'AppId', 'SetupIconFile', 'OutputDir', 'OutputBaseFilename', 'Files') {
        if (-not $replaced.ContainsKey($k)) { throw "probe generation: '$k' not found in $Iss" }
    }
    $p = Join-Path $Work 'tc447probe.iss'
    [IO.File]::WriteAllLines($p, $out, (New-Object System.Text.UTF8Encoding($true)))
    # read back: every section other than [Files] / [Icons] / [Run] equals the real script's, the
    # [Setup] lines and the preprocessor lines except the replaced ones line by line
    $gen = @{}
    foreach ($s in (Get-Sections ([IO.File]::ReadAllText($p, [Text.Encoding]::UTF8) -split "`r?`n"))) { $gen[$s.Name] = $s.Lines }
    $skip = '^(AppId|SetupIconFile|OutputDir|OutputBaseFilename|LicenseFile)=|^#define\s+(MyAppName|MyAppExeName)\s'
    foreach ($s in (Get-Sections $src)) {
        if (@('Files', 'Icons', 'Run') -contains $s.Name) { continue }
        $a = (@($s.Lines | Where-Object { $_ -notmatch $skip }) -join "`n").TrimEnd("`n")
        $b = (@($gen[$s.Name] | Where-Object { $_ -notmatch $skip }) -join "`n").TrimEnd("`n")
        if ($a -ne $b) { throw "probe generation: section [$($s.Name)] differs from $Iss" }
    }
    $names = (Get-Sections $src | ForEach-Object { $_.Name } | Where-Object { $_ }) -join ','
    return [pscustomobject]@{ Path = $p; Verbatim = $verbatim; Sections = $names; Replaced = (($replaced.Keys | Sort-Object) -join ',') }
}

# ---------------------------------------------------------------------------------------------
function Pids([string]$Pattern) {
    $h = New-Object 'System.Collections.Generic.HashSet[uint32]'
    foreach ($p in @(Get-Process -ErrorAction SilentlyContinue | Where-Object { $_.ProcessName -like $Pattern })) { [void]$h.Add([uint32]$p.Id) }
    return , $h
}
# windows of the system that live in any GUI process and say nothing about the installer
$Ignored = @('UAC_InputIndicatorOverlayWnd', 'IME', 'MSCTFIME UI', 'TApplication')
function Shown([string]$Pattern) { return @([W447]::Tops((Pids $Pattern)) | Where-Object { $Ignored -notcontains [W447]::Cls($_) }) }
# a run ends with no process of its own left: anything still running is killed and reported
function Reap([string]$Pattern) {
    $left = @(Get-Process -ErrorAction SilentlyContinue | Where-Object { $_.ProcessName -like $Pattern })
    foreach ($p in $left) { try { $p.Kill() } catch { } }
    return $left.Count
}
function WinDesc([IntPtr]$h) {
    $kids = @([W447]::Kids($h) | Where-Object { [W447]::IsWindowVisible($_) } | ForEach-Object { [W447]::Txt($_) } | Where-Object { $_ })
    return ("[{0} '{1}'] {2}" -f [W447]::Cls($h), [W447]::Txt($h), (($kids | Select-Object -First 8) -join ' | '))
}

# Runs a setup or uninstaller and watches its windows. Every visible window of a matching process
# is recorded and closed (WM_CLOSE) so that nothing waits forever on the hidden desktop.
function Run-Watched([string]$Exe, [string]$ArgLine, [string]$Pattern, [double]$Seconds = 240) {
    $p = Start-Process -FilePath $Exe -ArgumentList $ArgLine -PassThru
    $null = $p.Handle
    $seen = New-Object System.Collections.Generic.List[string]
    $sw = [Diagnostics.Stopwatch]::StartNew()
    while (-not $p.HasExited -and $sw.Elapsed.TotalSeconds -lt $Seconds) {
        foreach ($w in (Shown $Pattern)) {
            $d = WinDesc $w
            # a progress window of /SILENT would be legitimate; /VERYSILENT shows none
            if (-not $seen.Contains($d)) { $seen.Add($d) }
            [void][W447]::PostMessageW($w, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero)
        }
        Start-Sleep -Milliseconds 300
    }
    $secs = [math]::Round($sw.Elapsed.TotalSeconds, 1)
    if (-not $p.HasExited) { try { $p.Kill() } catch { }; [void](Reap $Pattern); return [pscustomobject]@{ Exit = 'timeout'; Windows = $seen; Seconds = $secs; Left = 0 } }
    $p.WaitForExit()
    # the loader's child (the .tmp process) may still be ending
    $sw2 = [Diagnostics.Stopwatch]::StartNew()
    while ((Pids $Pattern).Count -gt 0 -and $sw2.Elapsed.TotalSeconds -lt 30) { Start-Sleep -Milliseconds 200 }
    $left = Reap $Pattern
    if ($left) { $seen.Add("<$left process(es) still running 30 s after the setup ended - killed>") }
    return [pscustomobject]@{ Exit = $p.ExitCode; Windows = $seen; Seconds = $secs; Left = $left }
}

function Key([string]$Hive, [string]$Guid) { return ($Hive + ':\' + $UninstRel + $Guid + '_is1') }
function KeyState([string]$Guid) {
    $cu = Test-Path -LiteralPath (Key 'HKCU' $Guid); $lm = Test-Path -LiteralPath (Key 'HKLM' $Guid)
    $loc = ''
    if ($cu) { $loc = (Get-ItemProperty -LiteralPath (Key 'HKCU' $Guid)).InstallLocation }
    return [pscustomobject]@{ CU = $cu; LM = $lm; Loc = $loc }
}
function Uninstall-Probe([string]$Case, [string]$Guid) {
    $k = KeyState $Guid
    if (-not $k.CU) { if ($Case) { Row $Case 'FAIL' 'no per-user installation to uninstall' }; return }
    $unins = Join-Path $k.Loc 'unins000.exe'
    $r = Run-Watched $unins '/VERYSILENT /SUPPRESSMSGBOXES /NORESTART' 'unins000*' 120
    # unins000.exe hands over to a copy of itself in %TEMP% (_iu*.tmp) and returns at once, so its
    # exit code says little: the copy is watched for windows (closed and recorded, like a setup's)
    # until the key and the folder are gone or it ended
    $seen = New-Object System.Collections.Generic.List[string]
    foreach ($w in $r.Windows) { $seen.Add($w) }
    $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($sw.Elapsed.TotalSeconds -lt 120) {
        foreach ($w in (Shown '_iu*')) {
            $d = WinDesc $w
            if (-not $seen.Contains($d)) { $seen.Add($d) }
            [void][W447]::PostMessageW($w, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero)
        }
        $done = -not (Test-Path -LiteralPath (Key 'HKCU' $Guid)) -and -not (Test-Path -LiteralPath $k.Loc)
        if ($done -and (Pids '_iu*').Count -eq 0) { break }
        Start-Sleep -Milliseconds 300
    }
    $k2 = KeyState $Guid
    if ($Case) {
        Row $Case (V ($r.Exit -eq 0 -and $seen.Count -eq 0 -and -not $k2.CU -and -not (Test-Path -LiteralPath $k.Loc))) ("silent uninstall: unins000 exit {0}; windows of unins000 and its _iu copy: {1}; HKCU key after: {2}; folder after: {3}" -f $r.Exit, $(if ($seen.Count) { $seen -join ' || ' } else { 'none' }), $k2.CU, (Test-Path -LiteralPath $k.Loc))
    }
}

function LogTail([string]$f) {
    if (-not (Test-Path -LiteralPath $f)) { return '<no log>' }
    $t = [IO.File]::ReadAllText($f)
    $ok = $t.Contains('Installation process succeeded')
    $mode = ''
    if ($t -match '(?m)^.*Administrative install mode: (\w+)') { $mode = 'admin mode: ' + $Matches[1] }
    if ($t -match '(?m)^.*User privileges: (\w+)') { $mode += '; user privileges: ' + $Matches[1] }
    return [pscustomobject]@{ Ok = $ok; Mode = $mode }
}

# ---------------------------------------------------------------------------------------------
# the wizard walk (interactive runs)
function Find-Wizard([string]$Pattern) {
    foreach ($w in [W447]::Tops((Pids $Pattern))) { if ([W447]::Cls($w) -eq 'TWizardForm') { return $w } }
    return [IntPtr]::Zero
}
function Wizard-State([IntPtr]$w, $m) {
    $vis = @([W447]::Kids($w) | Where-Object { [W447]::IsWindowVisible($_) })
    $texts = @($vis | ForEach-Object { [W447]::Txt($_) } | Where-Object { $_ })
    # Back / Next / Cancel are the bottom row of buttons (a page's own buttons, e.g. Browse, are higher)
    $all = @($vis | Where-Object { [W447]::Cls($_) -eq 'TNewButton' })
    $bottom = 0
    foreach ($b in $all) { if ([W447]::Top($b) -gt $bottom) { $bottom = [W447]::Top($b) } }
    $buttons = @($all | Where-Object { [W447]::Top($_) -ge $bottom - 4 } | Sort-Object { [W447]::Left($_) })
    # Next is the bottom-row button with the language's Next / Install / Finish caption (Back and
    # Cancel are hidden on the finished page, so the position alone does not tell)
    $caps = @((Cap $m['ButtonNext']), (Cap $m['ButtonInstall']), (Cap $m['ButtonFinish']))
    $next = [IntPtr]::Zero
    foreach ($b in $buttons) { if ($caps -contains (Cap ([W447]::Txt($b)))) { $next = $b } }
    if ($next -eq [IntPtr]::Zero -and $buttons.Count -ge 2) { $next = $buttons[$buttons.Count - 2] }
    $page = '?'
    $finishedPrefix = ($m['FinishedHeadingLabel'] -split '\[name\]')[0]
    foreach ($k in 'WizardLicense', 'WizardSelectDir', 'WizardSelectTasks', 'WizardReady', 'WizardPreparing', 'WizardInstalling', 'WizardInfoBefore') {
        if ($texts -contains $m[$k]) { $page = $k; break }
    }
    if ($page -eq '?' -and ($texts | Where-Object { $_.StartsWith($finishedPrefix) })) { $page = 'Finished' }
    if ($page -eq '?') { $page = 'other: ' + (($texts | Select-Object -First 3) -join ' / ') }
    $radio = @($vis | Where-Object { [W447]::Cls($_) -eq 'TNewRadioButton' })
    $check = @($vis | Where-Object { [W447]::Cls($_) -eq 'TNewCheckBox' })
    return [pscustomobject]@{
        Page = $page; Next = $next
        NextText = $(if ($next -ne [IntPtr]::Zero) { [W447]::Txt($next) } else { '' })
        NextEnabled = $(if ($next -ne [IntPtr]::Zero) { [W447]::IsWindowEnabled($next) } else { $false })
        Radio = $radio; Check = $check; Texts = $texts
    }
}
function Click([IntPtr]$b) { [void][W447]::PostMessageW($b, 0x00F5, [IntPtr]::Zero, [IntPtr]::Zero) }

function Walk([string]$Case, [string]$Exe, [string]$ArgLine, [string]$Lang, [string]$Pattern) {
    $m = $Msg[$Lang]
    $p = Start-Process -FilePath $Exe -ArgumentList $ArgLine -PassThru
    $null = $p.Handle
    $trail = New-Object System.Collections.Generic.List[object]
    $sw = [Diagnostics.Stopwatch]::StartNew()
    $last = ''
    $stuck = [Diagnostics.Stopwatch]::StartNew()
    $other = New-Object System.Collections.Generic.List[string]
    while (-not $p.HasExited -and $sw.Elapsed.TotalSeconds -lt 240) {
        $w = Find-Wizard $Pattern
        if ($w -eq [IntPtr]::Zero) {
            foreach ($t in (Shown $Pattern)) { $d = WinDesc $t; if (-not $other.Contains($d)) { $other.Add($d) } }
            Start-Sleep -Milliseconds 300; continue
        }
        Start-Sleep -Milliseconds 400   # let the page settle
        $s = Wizard-State $w $m
        $key = $s.Page + '|' + $s.NextText + '|' + $s.NextEnabled
        if ($key -ne $last) {
            $trail.Add($s); $last = $key; $stuck.Restart()
            if ($s.Page -eq 'WizardInstalling' -or $s.Page -eq 'WizardPreparing') { continue }
            if ($s.Page -eq 'WizardLicense' -and $Before -and $s.Radio.Count -ge 1 -and -not $s.NextEnabled) { Click $s.Radio[0]; Start-Sleep -Milliseconds 300; $last = '' ; continue }
            if ($s.Page -like 'other*' -and $Before -and $s.Check.Count -ge 1 -and -not $s.NextEnabled) { Click $s.Check[0]; Start-Sleep -Milliseconds 300; $last = ''; continue }
            if ($s.NextEnabled) { Click $s.Next }
        }
        elseif ($stuck.Elapsed.TotalSeconds -gt 20 -and $s.Page -ne 'WizardInstalling') {
            break
        }
    }
    $exit = 'killed (stuck)'
    if ($p.HasExited) { $p.WaitForExit(); $exit = $p.ExitCode }
    else { try { $p.Kill() } catch { } }
    $sw2 = [Diagnostics.Stopwatch]::StartNew()
    while ((Pids $Pattern).Count -gt 0 -and $sw2.Elapsed.TotalSeconds -lt 30) { Start-Sleep -Milliseconds 200 }
    $left = Reap $Pattern
    if ($left) { $other.Add("<$left process(es) still running after the walk - killed>") }
    return [pscustomobject]@{ Exit = $exit; Trail = $trail; Other = $other }
}

function Judge-Walk([string]$Case, $r, [string]$Lang, [bool]$Fresh) {
    $m = $Msg[$Lang]
    $pages = @($r.Trail | ForEach-Object { $_.Page })
    $desc = @($r.Trail | ForEach-Object { "{0} [{1}{2}]" -f $_.Page, $_.NextText, $(if ($_.NextEnabled) { '' } else { ', disabled' }) }) -join ' -> '
    Row $Case 'INFO' ("pages: " + $desc)
    if ($r.Other.Count) { Row $Case 'INFO' ("other windows: " + ($r.Other -join ' || ')) }
    Row $Case (V ($r.Exit -eq 0)) ("setup exit code {0}" -f $r.Exit)
    $bad = @($pages | Where-Object { $_ -eq 'WizardLicense' -or $_ -eq 'WizardReady' -or $_ -like 'other*' })
    if ($Before) {
        Row $Case 'INFO' ("baseline: licence page {0}, Ready page {1}, other (disclaimer) pages {2}" -f ($pages -contains 'WizardLicense'), ($pages -contains 'WizardReady'), @($pages | Where-Object { $_ -like 'other*' }).Count)
        return
    }
    Row $Case (V ($bad.Count -eq 0)) ("no License / Ready / custom (disclaimer) page: found " + $(if ($bad.Count) { $bad -join ', ' } else { 'none' }))
    # the Installing (and Preparing) page of a one-file payload passes faster than the probe looks,
    # so the last pre-installation page is the one before the first Installing or Finished state
    $iEnd = -1
    for ($i = 0; $i -lt $pages.Count; $i++) { if ($pages[$i] -eq 'WizardInstalling' -or $pages[$i] -eq 'WizardPreparing' -or $pages[$i] -eq 'Finished') { $iEnd = $i; break } }
    $prev = if ($iEnd -gt 0) { $r.Trail[$iEnd - 1] } else { $null }
    $okInstall = $prev -ne $null -and $prev.Page -eq 'WizardSelectTasks' -and (Cap $prev.NextText) -eq (Cap $m['ButtonInstall']) -and $prev.NextEnabled
    Row $Case (V $okInstall) ("last page before the installation: {0}, Next caption '{1}' (expected '{2}' = ButtonInstall of {3})" -f $(if ($prev) { $prev.Page } else { '<none>' }), $(if ($prev) { $prev.NextText } else { '' }), $m['ButtonInstall'], $Lang)
    $want = if ($Fresh) { @('WizardSelectDir', 'WizardSelectTasks', 'Finished') } else { @('WizardSelectTasks', 'Finished') }
    $got = @($pages | Where-Object { $_ -ne 'WizardPreparing' -and $_ -ne 'WizardInstalling' })
    Row $Case (V ((@($got) -join ',') -eq (@($want) -join ','))) ("page sequence {0} (expected {1})" -f (@($got) -join ','), (@($want) -join ','))
    $dir = @($r.Trail | Where-Object { $_.Page -eq 'WizardSelectDir' })
    if ($dir.Count) { Row $Case (V ((Cap $dir[0].NextText) -eq (Cap $m['ButtonNext'])))("folder page Next caption '{0}' (expected '{1}')" -f $dir[0].NextText, $m['ButtonNext']) }
    $fin = @($r.Trail | Where-Object { $_.Page -eq 'Finished' })
    Row $Case (V ($fin.Count -eq 1 -and (Cap $fin[0].NextText) -eq (Cap $m['ButtonFinish']))) ("finished page button '{0}' (expected '{1}')" -f $(if ($fin.Count) { $fin[0].NextText } else { '<no finished page>' }), $m['ButtonFinish'])
}

# =============================================================================================
Out ("Feature 447 installer probe - {0} - {1}" -f (Get-Date -Format 'yyyy-MM-dd HH:mm'), $(if ($Before) { 'BASELINE (unchanged script)' } else { 'changed script' }))
Out ("script: {0}" -f $Iss)
Out ("compiler: {0}" -f $Iscc)
$elev = ([Security.Principal.WindowsPrincipal][Security.Principal.WindowsIdentity]::GetCurrent()).IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)
Out ("elevated: {0}; desktop: hidden (run_on_hidden_desktop.ps1)" -f $elev)
if ($elev) { Out 'NOT RUN: this probe must run without elevation (per-user cases)'; Save; exit 99 }

$n = (Reap 'tc447probe-setup*') + (Reap 'tc447real-setup*')
if ($n) { Out "note: killed $n setup process(es) of this probe left by an earlier run" }
Start-Sleep -Milliseconds 500
if (Test-Path -LiteralPath $Work) { Remove-Item -LiteralPath $Work -Recurse -Force }
[void](New-Item -ItemType Directory -Force -Path $Work)

# leftovers of an interrupted run of THIS probe (own AppId only)
if ((KeyState $ProbeGuid).CU) { Out 'note: removing a probe installation left by an earlier run'; Uninstall-Probe '' $ProbeGuid }
if ((KeyState $ProbeGuid).LM) { Out 'NOT RUN: a per-machine probe installation exists (HKLM); remove it by hand'; Save; exit 99 }

$gen = Make-ProbeIss
Row 'G' 'INFO' ("probe script generated: sections {0}; replaced {1}; {2} lines copied verbatim" -f $gen.Sections, $gen.Replaced, $gen.Verbatim)
$c = & $Iscc /Q $gen.Path 2>&1
$probeExe = Join-Path $Work 'tc447probe-setup.exe'
Row 'G' (V ($LASTEXITCODE -eq 0 -and (Test-Path -LiteralPath $probeExe))) ("ISCC exit {0}: {1}" -f $LASTEXITCODE, (($c | Select-Object -Last 2) -join ' '))
if (-not (Test-Path -LiteralPath $probeExe)) { Save; exit 1 }
$Pat = 'tc447probe-setup*'

# ---- S0: no /SUPPRESSMSGBOXES -> the install-mode question
$log = Join-Path $Work 's0.log'
$r = Run-Watched $probeExe ('/VERYSILENT /NORESTART /LANG=english /LOG="' + $log + '"') $Pat 60
$titles = @($Msg.english['PrivilegesRequiredOverrideTitle'], $Msg.czech['PrivilegesRequiredOverrideTitle'])
$asked = @($r.Windows | Where-Object { $d = $_; @($titles | Where-Object { $d.Contains("'" + $_ + "'") }).Count -gt 0 }).Count -gt 0
Row 'S0' (V ($asked -and $r.Exit -ne 0 -and -not (KeyState $ProbeGuid).CU)) ("/VERYSILENT without /SUPPRESSMSGBOXES, nothing installed: install-mode question shown {0}; closed by the probe -> exit {1}; installed {2}; windows: {3}" -f $asked, $r.Exit, (KeyState $ProbeGuid).CU, ($r.Windows -join ' || '))

# ---- S1: fresh per-user unattended
$log = Join-Path $Work 's1.log'
$r = Run-Watched $probeExe ('/VERYSILENT /SUPPRESSMSGBOXES /NORESTART /CURRENTUSER /LOG="' + $log + '"') $Pat 180
$k = KeyState $ProbeGuid
$lt = LogTail $log
$expDir = Join-Path $env:LOCALAPPDATA ('Programs\' + $ProbeName)
Row 'S1' (V ($r.Exit -eq 0 -and $r.Windows.Count -eq 0 -and $k.CU -and -not $k.LM -and $k.Loc.TrimEnd('\') -eq $expDir -and $lt.Ok)) ("/VERYSILENT /SUPPRESSMSGBOXES /NORESTART /CURRENTUSER: exit {0} in {1} s; windows {2}; HKCU {3}, HKLM {4}; folder '{5}'; log succeeded {6}; {7}" -f $r.Exit, $r.Seconds, $r.Windows.Count, $k.CU, $k.LM, $k.Loc, $lt.Ok, $lt.Mode)

# ---- S2: update without a switch
$log = Join-Path $Work 's2.log'
$r = Run-Watched $probeExe ('/VERYSILENT /SUPPRESSMSGBOXES /NORESTART /LOG="' + $log + '"') $Pat 180
$k2 = KeyState $ProbeGuid
$lt = LogTail $log
Row 'S2' (V ($r.Exit -eq 0 -and $r.Windows.Count -eq 0 -and $k2.CU -and -not $k2.LM -and $k2.Loc -eq $k.Loc -and $lt.Ok -and $lt.Mode -match 'admin mode: No')) ("update, no switch: exit {0} in {1} s; windows {2}; HKCU {3}, HKLM {4}; same folder {5}; log succeeded {6}; {7}" -f $r.Exit, $r.Seconds, $r.Windows.Count, $k2.CU, $k2.LM, ($k2.Loc -eq $k.Loc), $lt.Ok, $lt.Mode)

Uninstall-Probe 'U1' $ProbeGuid
Save

# ---- I1: interactive fresh install, English
$r = Walk 'I1' $probeExe '/LANG=english /CURRENTUSER' 'english' $Pat
Judge-Walk 'I1' $r 'english' $true
$k = KeyState $ProbeGuid
Row 'I1' (V ($k.CU -and -not $k.LM)) ("installed per user: HKCU {0}, HKLM {1}" -f $k.CU, $k.LM)
Save

# ---- I2: interactive update, Czech, no switch
if ($k.CU) {
    $r = Walk 'I2' $probeExe '/LANG=czech' 'czech' $Pat
    Judge-Walk 'I2' $r 'czech' $false
    Uninstall-Probe 'U2' $ProbeGuid
}
else { Row 'I2' 'FAIL' 'not run: I1 left no installation' }
Save

# ---- R: the real script, per user, into the work folder
if (-not $SkipReal -and -not $Before) {
    $realOut = Join-Path $Work 'real'
    $c = & $Iscc /Q ('/O' + $realOut) '/Ftc447real-setup' $Iss 2>&1
    $realExe = Join-Path $realOut 'tc447real-setup.exe'
    Row 'R' (V ($LASTEXITCODE -eq 0 -and (Test-Path -LiteralPath $realExe))) ("real script compiled (unsigned, into the work folder): ISCC exit {0}: {1}" -f $LASTEXITCODE, (($c | Select-Object -Last 2) -join ' '))
    $realBefore = KeyState $RealGuid
    if (-not (Test-Path -LiteralPath $realExe)) { }
    elseif ($realBefore.CU) { Row 'R' 'NOT DRIVEN' 'a per-user Tandem Commander is installed on this machine - not touched' }
    else {
        $inst = Join-Path $Work 'realinst'
        $log = Join-Path $Work 'r.log'
        $r = Run-Watched $realExe ('/VERYSILENT /SUPPRESSMSGBOXES /NORESTART /CURRENTUSER /DIR="' + $inst + '" /LOG="' + $log + '"') 'tc447real-setup*' 300
        $k = KeyState $RealGuid
        $lt = LogTail $log
        Row 'R' (V ($r.Exit -eq 0 -and $r.Windows.Count -eq 0 -and $k.CU -and $k.Loc.TrimEnd('\') -eq $inst -and $lt.Ok)) ("per-user install of the real installer over a per-machine 0.4.0 (HKLM before {0}): exit {1} in {2} s; windows {3}; HKCU {4} -> '{5}'; log succeeded {6}; {7}" -f $realBefore.LM, $r.Exit, $r.Seconds, $r.Windows.Count, $k.CU, $k.Loc, $lt.Ok, $lt.Mode)
        Row 'R' (V ((KeyState $RealGuid).LM -eq $realBefore.LM)) ("the per-machine installation is untouched: HKLM key before {0}, after {1}" -f $realBefore.LM, (KeyState $RealGuid).LM)
        $need = @('LICENSE.txt', 'doc\third_party.txt', 'doc\license\license_lgpl21.txt', 'doc\license\7zip_license.txt', 'tandemcommander.exe')
        foreach ($f in (Get-ChildItem -LiteralPath (Join-Path $Root 'doc\license') -Filter '*.txt')) { $need += ('doc\license\' + $f.Name) }
        $missing = @($need | Where-Object { -not (Test-Path -LiteralPath (Join-Path $inst $_)) })
        Row 'R' (V ($missing.Count -eq 0)) ("licence texts installed ({0} files checked): missing {1}" -f $need.Count, $(if ($missing.Count) { $missing -join ', ' } else { 'none' }))
        $same = (Get-FileHash -LiteralPath (Join-Path $Root 'doc\license\license_gpl3.txt')).Hash -eq (Get-FileHash -LiteralPath (Join-Path $inst 'LICENSE.txt')).Hash
        Row 'R' (V $same) ("installed LICENSE.txt is the GPL version 3 text (doc\license\license_gpl3.txt): {0}" -f $same)
        Uninstall-Probe 'R' $RealGuid
    }
}

# ---- steps owed to a person
Row 'N1' 'NOT DRIVEN' 'elevated: /VERYSILENT /SUPPRESSMSGBOXES /NORESTART (no switch) on a machine without the program -> per machine, exit 0 (winget pre-submission check) - needs an elevated shell'
Row 'N2' 'NOT DRIVEN' 'elevated: the same over 0.4.0 per machine -> updated in place - needs an elevated shell'
Row 'N3' 'NOT DRIVEN' 'normal shell, no switch, fresh machine -> UAC prompt (documented) - a prompt on a real desktop'
Row 'N4' 'NOT DRIVEN' 'interactive install on a real desktop in a third language: the tasks page reads Install - a person'

Out ''
Out ("RESULT: {0} FAIL" -f $script:Fails)
Save
if ($script:Fails) { exit 1 } else { exit 0 }

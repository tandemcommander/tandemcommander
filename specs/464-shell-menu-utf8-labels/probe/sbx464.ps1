<#
Probe of feature 464 (GitHub #40) in Windows Sandbox, run on the HOST. Release builds only (the
sandbox has no debug runtime).

States of the sandbox's system code page (registry HKLM\...\Nls\CodePage ACP / OEMCP / MACCP):
  F   the fresh sandbox (another boot code page), 1250 written, not restarted - fix and base
  R   1250 after an in-sandbox restart                - base and fix
  M1  switched to 65001 while the program runs      - fix (same process as R)
  M2  switched to 65001, program started again, no Windows restart - fix and base
  U   65001 after an in-sandbox restart             - fix and base
  M3  switched back to 1250, not restarted          - fix and base
  L   1252 after an in-sandbox restart (optional)   - fix and base
Each run is probe464.ps1 -Variants plain-cz (main window, panel context menu, folder menu, main-menu
popups, the About box and the plug-ins' About boxes). Oracles: the fix's captures in every state equal
its R captures (EQ rows); the base's U / M2 captures do not (negative control: NE rows); every About
row of the fix passes.

The sandbox is started with "wsb start", the builds, the repository (probe libraries) and the output
folder are shared (output writable), the user session is opened by "wsb connect" on a hidden desktop.
The sandbox is stopped at the end.
#>
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$Fix,
    [Parameter(Mandatory = $true)][string]$Base,
    [Parameter(Mandatory = $true)][string]$Out,
    [string]$Repo = 'D:\Projects\tandemcommander',
    [switch]$With1252,
    [switch]$KeepSandbox
)
$ErrorActionPreference = 'Stop'
$Fix = (Resolve-Path -LiteralPath $Fix).Path
$Base = (Resolve-Path -LiteralPath $Base).Path
[void][IO.Directory]::CreateDirectory($Out)
$Out = (Resolve-Path -LiteralPath $Out).Path
$Log = Join-Path $Out 'host.log'
$script:Pass = 0; $script:Fail = 0
function Say([string]$s) { $l = ('{0} {1}' -f (Get-Date -Format 'HH:mm:ss'), $s); Write-Host $l; Add-Content -LiteralPath $Log -Value $l -Encoding UTF8 }
function Add-Row([string]$Case, [bool]$Ok, [string]$Facts) {
    if ($Ok) { $script:Pass++ } else { $script:Fail++ }
    Say ("ROW {0} {1} {2}" -f $Case, $(if ($Ok) { 'PASS' } else { 'FAIL' }), $Facts)
}
# wsb writes its failures (expected while the sandbox starts) to stderr: never terminating here
function Wsb([string[]]$A) { $ErrorActionPreference = 'Continue'; $r = & wsb.exe @A 2>&1; return ($r | ForEach-Object { "$_" } | Out-String).Trim() }
function Exec-System([string]$Cmd) { return (Wsb @('exec', '--id', $script:Id, '-r', 'System', '-c', $Cmd)) }
function Exec-User([string]$Cmd) { return (Wsb @('exec', '--id', $script:Id, '-r', 'ExistingLogin', '-c', $Cmd)) }
function Connect {
    $l = Join-Path $Out ('connect_' + (Get-Date -Format 'HHmmss') + '.log')
    # one argument string: Start-Process joins an array without quoting, and "-CommandLine wsb connect
    # --id <id>" would reach the script as "wsb" alone
    $al = '-NoProfile -ExecutionPolicy Bypass -File "{0}" -Log "{1}" -WaitSeconds 20000 -CommandLine "wsb connect --id {2}"' -f (Join-Path $Repo 'tools\run_on_hidden_desktop.ps1'), $l, $script:Id
    Start-Process -WindowStyle Hidden -FilePath 'powershell.exe' -ArgumentList $al | Out-Null
}
function Wait-Ready([int]$Seconds = 600) {
    $sw = [Diagnostics.Stopwatch]::StartNew(); $connected = $false
    while ($sw.Elapsed.TotalSeconds -lt $Seconds) {
        $r = Exec-System 'cmd /c echo sys > C:\out\ping_sys.txt'
        if (Test-Path -LiteralPath (Join-Path $Out 'ping_sys.txt')) {
            Remove-Item -LiteralPath (Join-Path $Out 'ping_sys.txt') -Force
            if (-not $connected) { Connect; $connected = $true; Start-Sleep -Seconds 15 }
            $r = Exec-User 'cmd /c echo usr > C:\out\ping_usr.txt'
            if (Test-Path -LiteralPath (Join-Path $Out 'ping_usr.txt')) { Remove-Item -LiteralPath (Join-Path $Out 'ping_usr.txt') -Force; Say 'sandbox ready'; return }
            if ($sw.Elapsed.TotalSeconds -gt 120 -and ($sw.Elapsed.TotalSeconds % 120) -lt 6) { Connect }
        }
        Start-Sleep -Seconds 5
    }
    throw 'the sandbox did not become ready'
}
function Set-Acp([string]$Cp) {
    foreach ($v in @('ACP', 'OEMCP', 'MACCP')) {
        $c = $(if ($v -eq 'OEMCP' -and $Cp -ne '65001') { $(if ($Cp -eq '1250') { '852' } else { '850' }) } elseif ($v -eq 'MACCP' -and $Cp -ne '65001') { $(if ($Cp -eq '1250') { '10029' } else { '10000' }) } else { $Cp })
        [void](Exec-System ('cmd /c reg add HKLM\SYSTEM\CurrentControlSet\Control\Nls\CodePage /v ' + $v + ' /t REG_SZ /d ' + $c + ' /f'))
    }
    [void](Exec-System 'cmd /c reg query HKLM\SYSTEM\CurrentControlSet\Control\Nls\CodePage > C:\out\acp_now.txt')
    Say ('code page set to ' + $Cp + ': ' + ((Get-Content -LiteralPath (Join-Path $Out 'acp_now.txt') -ErrorAction SilentlyContinue | Select-String 'ACP|OEMCP|MACCP') -join '; '))
}
function Restart-Sandbox {
    Say 'restarting the sandbox'
    [void](Exec-System 'shutdown /r /t 2')
    Start-Sleep -Seconds 30
    Wait-Ready 900
}
function Probe([string]$Build, [string]$Tag) {
    Say ('probe ' + $Tag)
    $r = Exec-User ('powershell -NoProfile -ExecutionPolicy Bypass -File C:\repo\specs\464-shell-menu-utf8-labels\probe\sbx464_in.ps1 -Build ' + $Build + ' -Tag ' + $Tag)
    $res = Join-Path $Out ($Tag + '\result.txt')
    if (Test-Path -LiteralPath $res) { foreach ($l in (Get-Content -LiteralPath $res -Encoding UTF8 | Where-Object { $_ -match '^ROW|SUMMARY|code page|probe464' })) { Say ('  [' + $Tag + '] ' + $l) } }
    else { Add-Row ($Tag + '.run') $false ('no result: ' + $r) }
}
if (-not ('Cmp464' -as [type])) {
    Add-Type -AssemblyName System.Drawing
    Add-Type -ReferencedAssemblies System.Drawing -TypeDefinition @'
using System; using System.IO; using System.Drawing; using System.Drawing.Imaging; using System.Runtime.InteropServices;
public static class Cmp464
{
    public static long Diff(string a, string b)
    {
        if (!File.Exists(a) || !File.Exists(b)) return -1;
        using (var x = new Bitmap(a)) using (var y = new Bitmap(b))
        {
            if (x.Width != y.Width || x.Height != y.Height) return -2;
            var r = new Rectangle(0, 0, x.Width, x.Height);
            var dx = x.LockBits(r, ImageLockMode.ReadOnly, PixelFormat.Format32bppArgb);
            var dy = y.LockBits(r, ImageLockMode.ReadOnly, PixelFormat.Format32bppArgb);
            int n = x.Width * x.Height; int[] px = new int[n], py = new int[n];
            Marshal.Copy(dx.Scan0, px, 0, n); Marshal.Copy(dy.Scan0, py, 0, n);
            x.UnlockBits(dx); y.UnlockBits(dy);
            long d = 0; for (int i = 0; i < n; i++) if (Far(px[i], py[i])) d++; return d;
        }
    }
    // a pixel differs when a channel differs by more than 6: the selection colour moves by a few units
    // after a restart of the sandbox (measured: 0,120,212 -> 0,120,215); text differs by far more
    public static bool Far(int p, int q)
    {
        for (int sh = 0; sh < 24; sh += 8) if (Math.Abs(((p >> sh) & 255) - ((q >> sh) & 255)) > 6) return true;
        return false;
    }
    public static long DiffIn(string a, string b, int[] rects)
    {
        if (!File.Exists(a) || !File.Exists(b)) return -1;
        using (var x = new Bitmap(a)) using (var y = new Bitmap(b))
        {
            if (x.Width != y.Width || x.Height != y.Height) return -2;
            long d = 0;
            for (int k = 0; k + 3 < rects.Length; k += 4)
                for (int j = Math.Max(0, rects[k + 1]); j < Math.Min(x.Height, rects[k + 1] + rects[k + 3]); j++)
                    for (int i = Math.Max(0, rects[k]); i < Math.Min(x.Width, rects[k] + rects[k + 2]); i++)
                        if (Far(x.GetPixel(i, j).ToArgb(), y.GetPixel(i, j).ToArgb())) d++;
            return d;
        }
    }
}
'@
}
$Surfaces = @('main', 'ctx', 'dirmenu', 'menu1', 'menu2', 'menu3', 'menu4', 'menu5', 'menu6', 'menu7', 'menu8')
function Shot([string]$Tag, [string]$Name, [string]$S) { return (Join-Path $Out ($Tag + '\shots\' + $Name + '_' + $S + '.png')) }
function Compare-State([string]$RefTag, [string]$RefName, [string]$Tag, [string]$Name, [bool]$ExpectEqual, [string]$Case) {
    $diffs = @()
    foreach ($s in $Surfaces) {
        $a = Shot $RefTag $RefName $s; $b = Shot $Tag $Name $s
        if (-not (Test-Path -LiteralPath $a) -and -not (Test-Path -LiteralPath $b)) { continue }
        $rf = $a -replace '\.png$', '.regions.txt'
        if ($s -eq 'main' -and (Test-Path -LiteralPath $rf)) {
            # the menu bar and the file lists only (probe464 wrote their rectangles): the free space differs
            $rg = [int[]]((Get-Content -LiteralPath $rf -Raw).Trim().Split(','))
            $d = [Cmp464]::DiffIn($a, $b, $rg)
        }
        else { $d = [Cmp464]::Diff($a, $b) }
        $diffs += ('{0}={1}' -f $s, $d)
        if ($ExpectEqual) { Add-Row ('{0}.eq.{1}' -f $Case, $s) ($d -eq 0) ('diff=' + $d) }
    }
    if (-not $ExpectEqual) {
        $menuDiff = @($diffs | Where-Object { $_ -match '^(ctx|dirmenu|menu\d)=' -and $_ -notmatch '=0$' })
        Add-Row ($Case + '.differs') ($menuDiff.Count -gt 0) ($diffs -join ' ')
    }
}

$script:Id = $null
try {
    Say ("sbx464 fix={0} base={1}" -f $Fix, $Base)
    $j = Wsb @('start', '--raw')
    $script:Id = ($j | ConvertFrom-Json).Id
    Say ('sandbox ' + $script:Id)
    # the shares are refused while the sandbox still starts: repeated until the output folder answers
    $sw = [Diagnostics.Stopwatch]::StartNew(); $shared = $false
    while (-not $shared -and $sw.Elapsed.TotalSeconds -lt 300) {
        Start-Sleep -Seconds 10
        $r = Wsb @('share', '--id', $script:Id, '-f', $Out, '-s', 'C:\out', '-w')
        [void](Exec-System 'cmd /c echo sys > C:\out\ping_share.txt')
        $shared = Test-Path -LiteralPath (Join-Path $Out 'ping_share.txt')
        if (-not $shared) { Say ('share not ready: ' + $r) }
    }
    if (-not $shared) { throw 'the output folder could not be shared' }
    Remove-Item -LiteralPath (Join-Path $Out 'ping_share.txt') -Force
    foreach ($sh in @(@($Fix, 'C:\tc\fix'), @($Base, 'C:\tc\base'), @($Repo, 'C:\repo'))) {
        $r = Wsb @('share', '--id', $script:Id, '-f', $sh[0], '-s', $sh[1])
        if ($r) { Say ('share ' + $sh[1] + ': ' + $r) }
    }
    Wait-Ready 600
    # the fresh sandbox's own state first (F: its boot code page, then 1250 written, not restarted - the
    # "switched, not restarted" state of a user), then a true R state: 1250 and a restart
    Set-Acp '1250'
    Probe 'C:\tc\fix' 'fix-F'
    Probe 'C:\tc\base' 'base-F'
    Restart-Sandbox
    # R
    Probe 'C:\tc\base' 'base-R'
    # R -> M1 -> M2 of the fix: the probe waits after the R captures; the code page is switched meanwhile
    $ready = Join-Path $Out 'ready_m1.txt'; $go = Join-Path $Out 'go_m1.txt'
    Remove-Item -LiteralPath $ready, $go -Force -ErrorAction SilentlyContinue
    $job = Start-Job -ScriptBlock { param($id) & wsb.exe exec --id $id -r ExistingLogin -c 'powershell -NoProfile -ExecutionPolicy Bypass -File C:\repo\specs\464-shell-menu-utf8-labels\probe\sbx464_in.ps1 -Build C:\tc\fix -Tag fix-R -WaitFile C:\out\go_m1.txt -ReadyFile C:\out\ready_m1.txt' 2>&1 } -ArgumentList $script:Id
    $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($sw.Elapsed.TotalSeconds -lt 900 -and -not (Test-Path -LiteralPath $ready)) { Start-Sleep -Seconds 2 }
    Say ('fix R captured: ' + (Test-Path -LiteralPath $ready))
    Set-Acp '65001'
    Start-Sleep -Seconds 3
    [IO.File]::WriteAllText($go, 'go')
    [void](Wait-Job $job -Timeout 1200); Receive-Job $job | Out-Null; Remove-Job $job -Force
    $res = Join-Path $Out 'fix-R\result.txt'
    if (Test-Path -LiteralPath $res) { foreach ($l in (Get-Content -LiteralPath $res -Encoding UTF8 | Where-Object { $_ -match '^ROW|SUMMARY' })) { Say ('  [fix-R] ' + $l) } }
    # M2 of the base (registry 65001, no restart)
    Probe 'C:\tc\base' 'base-M2'
    # U
    Restart-Sandbox
    Probe 'C:\tc\fix' 'fix-U'
    Probe 'C:\tc\base' 'base-U'
    # M3
    Set-Acp '1250'
    Probe 'C:\tc\fix' 'fix-M3'
    Probe 'C:\tc\base' 'base-M3'
    if ($With1252) {
        Set-Acp '1252'
        Restart-Sandbox
        Probe 'C:\tc\fix' 'fix-L'
        Probe 'C:\tc\base' 'base-L'
    }
    # oracles
    Compare-State 'fix-R' 'plain-cz' 'fix-R' 'plain-cz-m1' $true 'fix.M1'
    Compare-State 'fix-R' 'plain-cz' 'fix-R' 'plain-cz-m2' $true 'fix.M2'
    Compare-State 'fix-R' 'plain-cz' 'fix-U' 'plain-cz' $true 'fix.U'
    Compare-State 'fix-R' 'plain-cz' 'fix-M3' 'plain-cz' $true 'fix.M3'
    Compare-State 'base-R' 'plain-cz' 'fix-R' 'plain-cz' $true 'fix.R-equals-base.R'
    Compare-State 'base-R' 'plain-cz' 'base-M2' 'plain-cz' $false 'base.M2-negative'
    Compare-State 'base-R' 'plain-cz' 'base-U' 'plain-cz' $false 'base.U-negative'
    Compare-State 'fix-R' 'plain-cz' 'fix-F' 'plain-cz' $true 'fix.F'
    Compare-State 'base-R' 'plain-cz' 'base-F' 'plain-cz' $false 'base.F-negative'
    if ($With1252) { Compare-State 'base-L' 'plain-cz' 'fix-L' 'plain-cz' $false 'fix.L-vs-base.L' }
    # M3 (switched back, not restarted) is reported, not required: 0.5.0 fails there alike and Windows
    # asks for the restart (see fix-log, diag_*.txt)
    foreach ($t in @('fix-M3', 'base-M3')) {
        $res = Join-Path $Out ($t + '\result.txt')
        $rows = @(Get-Content -LiteralPath $res -Encoding UTF8 -ErrorAction SilentlyContinue | Where-Object { $_ -match '^ROW ' })
        Say ('INFO {0}: {1}' -f $t, (($rows | ForEach-Object { ($_ -split ' text:')[0] }) -join '; '))
    }
    foreach ($t in @('fix-F', 'fix-R', 'fix-U') + $(if ($With1252) { @('fix-L') } else { @() })) {
        $res = Join-Path $Out ($t + '\result.txt')
        $rows = @(Get-Content -LiteralPath $res -Encoding UTF8 -ErrorAction SilentlyContinue | Where-Object { $_ -match '^ROW ' })
        $bad = @($rows | Where-Object { $_ -match ' FAIL ' })
        Add-Row ($t + '.about-rows') ($rows.Count -gt 0 -and $bad.Count -eq 0) ('{0} rows, {1} failed' -f $rows.Count, $bad.Count)
    }
}
catch { Add-Row 'sbx464' $false ('ERROR: ' + $_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
finally {
    if ($script:Id -and -not $KeepSandbox) { [void](Wsb @('stop', '--id', $script:Id)); Say 'sandbox stopped' }
    Say ("SUMMARY pass={0} fail={1}" -f $script:Pass, $script:Fail)
}

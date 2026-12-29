<#
.SYNOPSIS
    Feature 570: the windows of the Git Client, whose dialogs no resource holds, at several text sizes of Windows.
.DESCRIPTION
    The portable edition on the hidden desktop, a Debug build: TC_PROBE_TEXT_SIZE gives the text size, TC_PROBE_WORK_AREA a smaller screen.
    For every run (language : percent : work area [: Dark]) the Git window, its forms and the window of a failed operation are opened in a small
    repository made for the probe; each must lie within the work area, every control within its form, no two buttons one over the other, and the
    names of the pages must need no arrows. -Pictures: the runs that are pictured.
.EXAMPLE
    powershell -File tools\run_on_hidden_desktop.ps1 -Log %TEMP%\tc570\git.txt -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File specs\570-segoe-ui-text-size\probe\git570.ps1 -Exe <...>_portable\tandemcommander.exe -OutDir %TEMP%\tc570\git -Data %TEMP%\tc570\gitdata"
#>
param([Parameter(Mandatory = $true)][string]$Exe, [Parameter(Mandatory = $true)][string]$OutDir, [Parameter(Mandatory = $true)][string]$Data,
      [string]$Runs = 'english:100:1920x1040,english:150:1366x728,german:150:1366x728,czech:150:1366x728:Dark,spanish:150:1366x728,french:150:1366x728,dutch:150:1366x728,hungarian:150:1366x728,romanian:150:1366x728,russian:150:1366x728,slovak:150:1366x728,ukrainian:150:1366x728,chinesesimplified:150:1366x728,german:150:1920x1040,german:125:1366x728',
      [string]$Pictures = 'english:100,english:150,german:150,czech:150', [string]$Only = '')
$Repo = (Resolve-Path (Join-Path $PSScriptRoot '..\..\..')).Path; $ShotDir = $OutDir
. (Join-Path $PSScriptRoot '..\..\550-dark-calmer-panel\probe\lib550.ps1')
. (Join-Path $Repo 'specs\449-git-client-plugin\probe\gc_probe_lib.ps1')
$Data = [IO.Path]::GetFullPath($Data); $StartDir = "$Data\other"
if (Test-Path -LiteralPath $Data) { Write-Output 'NOT RUN: -Data must be a new folder'; exit 3 }
$script:passes = 0; $script:fails = 0
function Check([string]$Name, [bool]$Ok, [string]$Facts) { if ($Ok) { $script:passes++ } else { $script:fails++ }; Out ('{0}  {1}: {2}' -f $(if ($Ok) { 'PASS' } else { 'FAIL' }), $Name, $Facts) }
function Rect-Of([IntPtr]$H) { $r = New-Object Drv098f+RECT; [void][Drv098f]::GetWindowRect($H, [ref]$r); return $r }
function Over($a, $b) { return $a.Left -lt $b.Right -and $b.Left -lt $a.Right -and $a.Top -lt $b.Bottom -and $b.Top -lt $a.Bottom }
# what is wrong with a window of the Git Client (nothing = '')
function Faults([IntPtr]$H, [int]$W, [int]$HH) {
    $o = Rect-Of $H; $bad = @(); $buttons = @()
    if (($o.Right - $o.Left) -gt $W -or ($o.Bottom - $o.Top) -gt $HH) { $bad += "larger than $W x $HH" }
    foreach ($c in [Drv098f]::Kids($H)) {
        if (-not [Drv098f]::IsWindowVisible($c)) { continue }
        $r = Rect-Of $c; $cls = [Drv098f]::Cls($c)
        if ($cls -eq 'msctls_updown32') { $bad += 'arrows at the names of the pages' }
        if ($cls -eq 'SysTabControl32') { continue }
        if ($r.Left -lt $o.Left -or $r.Right -gt $o.Right -or $r.Top -lt $o.Top -or $r.Bottom -gt $o.Bottom) { $bad += "$cls $([Drv098f]::GetDlgCtrlID($c)) outside" }
        if ($cls -eq 'Button') { foreach ($b in $buttons) { if (Over $r $b) { $bad += "buttons over each other at $($r.Left - $o.Left),$($r.Top - $o.Top)" } }; $buttons += $r }
    }
    return ($bad -join '; ')
}
$Forms = 'CM_OPTIONS', 'CM_REPOSETTINGS', 'CM_FETCH', 'CM_PULL', 'CM_PUSH', 'CM_BRANCH', 'CM_MERGE', 'CM_REBASE', 'CM_TAG', 'CM_STASH', 'CM_RESET', 'CM_COMMANDLOG' | Where-Object { -not $Only -or $Only.Split(',') -contains $_ }
function Git([string[]]$a) { $ErrorActionPreference = 'Continue'; & git.exe @a *> $null; if ($LASTEXITCODE) { throw "git $($a -join ' ')" } }
try {
    [void][IO.Directory]::CreateDirectory("$Data\other"); [void][IO.Directory]::CreateDirectory("$Data\work\Folder")
    $env:GIT_CONFIG_NOSYSTEM = '1'; $env:GIT_CONFIG_GLOBAL = "$Data\global.cfg"
    [IO.File]::WriteAllText($env:GIT_CONFIG_GLOBAL, "[user]`n`tname = Jan Probe`n`temail = probe@example.com`n[init]`n`tdefaultBranch = main`n")
    $w = "$Data\work"
    Git @('init', $w)
    foreach ($n in 'Letter.txt', 'Report.txt', 'Folder\Table.txt') { [IO.File]::WriteAllText("$w\$n", "one`ntwo`n"); Git @('-C', $w, 'add', '-A'); Git @('-C', $w, 'commit', '-m', "Add $($n.Replace('\', '/')) - glyphs jgpqy") }
    Git @('-C', $w, 'tag', 'v1.0'); Git @('-C', $w, 'branch', 'feature/larger-text'); Git @('-C', $w, 'remote', 'add', 'origin', "$Data/no-such-remote.git")
    [IO.File]::WriteAllText("$w\Letter.txt", "one`ntwo`nthree`n")
    $env:TC_PROBE_TEXT_SIZE = ''; $env:TC_PROBE_WORK_AREA = ''
    Make-Master
    foreach ($run in $Runs.Split(',')) {
        $lang, $percent, $area, $dark = $run.Split(':'); $aw, $ah = $area.Split('x'); $n = "${lang}_${percent}_$area"
        $shoot = $Pictures.Split(',') -contains "${lang}:$percent"
        $env:TC_PROBE_TEXT_SIZE = $percent; $env:TC_PROBE_WORK_AREA = $area; $sizes = @()
        $Id = Start-With @{ 'Theme Mode' = ('dword:0000000' + [int][bool]$dark); 'Language' = "`"$lang.slg`"" } $w
        try {
            $known = Get-Tops $Id
            $e = Open-GitFromPanel $Id (Get-LeftList $Id); $g = Wait-NewWin $Id $known 20
            for ($i = 0; $i -lt 100 -and (Get-GitFrame $Id) -eq [IntPtr]::Zero; $i++) { Start-Sleep -Milliseconds 100 }
            $g = Get-GitFrame $Id
            if ($g -eq [IntPtr]::Zero) { Check $run $false "the Git window did not open ($e)"; continue }
            [void][P550]::SetWindowPos($g, [IntPtr]::Zero, 0, 0, [Math]::Min(1366, [int]$aw), [Math]::Min(728, [int]$ah), 0x0014); Pump $g; Start-Sleep -Milliseconds 1500
            if ($shoot) { foreach ($v in 'CM_FILESTATUS', 'CM_HISTORY') { Post-Cmd $g (Cid $v); Start-Sleep -Milliseconds 1200; Shoot $g "${n}_$v" 'Window' } }
            foreach ($f in $Forms) {
                $known = Get-Tops $Id; Post-Cmd $g (Cid $f); $d = Wait-NewWin $Id $known 8
                if ($d -eq [IntPtr]::Zero) { Check "$run, $f" $false 'did not open'; continue }
                Pump $d; Start-Sleep -Milliseconds $(if ($shoot) { 1200 } else { 250 }) # (the first dialog paints late: a debug build)
                $r = Rect-Of $d; $sizes += "$($f.Substring(3).ToLower()) $($r.Right - $r.Left)x$($r.Bottom - $r.Top)"
                $bad = Faults $d ([int]$aw) ([int]$ah); if ($bad) { Check "$run, $f" $false "$($sizes[-1]): $bad" }
                if ($shoot) { Shoot $d "${n}_$f" 'Window' }
                if ($f -eq 'CM_FETCH') {
                    # the remote does not exist: the operation fails and its window stays
                    $known = Get-Tops $Id; Post-Cmd $d 1; $p = [IntPtr]::Zero
                    for ($i = 0; $i -lt 100 -and $p -eq [IntPtr]::Zero; $i++) { Start-Sleep -Milliseconds 100; $p = [IntPtr][Tc449]::Prop($g, 'TcGit.ProgressHwnd') }
                    Start-Sleep -Milliseconds 2500
                    if ($p -eq [IntPtr]::Zero -or -not [Drv098f]::IsWindowVisible($p)) { Check "$run, progress" $false 'no window of the operation'; continue }
                    Post-Cmd $p 4540; Start-Sleep -Milliseconds 500 # the output shown or hidden: the other of the two too
                    foreach ($k in 1, 2) {
                        $r = Rect-Of $p; $sizes += "progress $($r.Right - $r.Left)x$($r.Bottom - $r.Top)"
                        $bad = Faults $p ([int]$aw) ([int]$ah); if ($bad) { Check "$run, progress" $false "$($sizes[-1]): $bad" }
                        if ($shoot) { Shoot $p "${n}_progress$k" 'Window' }
                        if ($k -eq 1) { Post-Cmd $p 4540; Start-Sleep -Milliseconds 500 }
                    }
                    Post-Cmd $p 4545; Start-Sleep -Milliseconds 500
                }
                else { Post-Cmd $d 2; Start-Sleep -Milliseconds 300; if ([Drv098f]::IsWindow($d)) { Close-Win $d } }
            }
            $x = Fatal-Win $Id; Check $run ((Test-Alive $Id) -and -not $x) ("$x" + ($sizes -join ', '))
            [void][Drv098f]::PostMessageW($g, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero); Start-Sleep -Milliseconds 700
        }
        finally { Stop-P $Id }
    }
}
catch { $script:fails++; Out ('FAIL  the probe itself: ' + $_ + ' ' + $_.ScriptStackTrace) }
finally { $env:TC_PROBE_TEXT_SIZE = ''; $env:TC_PROBE_WORK_AREA = ''; Remove-Item -LiteralPath $Data -Recurse -Force -ErrorAction SilentlyContinue }
Out ("== {0} PASS / {1} FAIL" -f $script:passes, $script:fails)
exit [int]($script:fails -gt 0)

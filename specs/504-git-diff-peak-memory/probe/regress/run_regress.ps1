<#
.SYNOPSIS
    Feature 504: the regression probes of the Git Client area (plan.md) against one program build, one after
    another on the hidden desktop. Every Git run's command log and every failed run's message go through the
    changed code, so every probe of the area that drives Git runs is run.

.PARAMETER Exe     the program (the working build, or a copy with another plug-in)
.PARAMETER Label   suffix of the result files (after, before, ...)
.PARAMETER Only    comma-separated subset of the probe names below
.PARAMETER PortableExe  the portable edition (458 row G3-R2-2)

    Results: specs\504-git-diff-peak-memory\probe\regress\result_<probe>_<Label>.txt; screenshots under
    %TEMP%\tc504_regress. Probes that write a result file into their own folder (461, 503) are moved here.
#>
param(
    [Parameter(Mandatory = $true)][string]$Exe,
    [string]$Label = 'after',
    [string]$Only = '',
    [string]$PortableExe = ''
)
$Repo = (Resolve-Path (Join-Path $PSScriptRoot '..\..\..\..')).Path
Set-Location $Repo
$Out = $PSScriptRoot
$Shots = Join-Path $env:TEMP 'tc504_regress'
$Exe = (Resolve-Path -LiteralPath $Exe).Path
$probes = [ordered]@{
    'i1'        = @{ F = 'specs\449-git-client-plugin\probe\probe_i1.ps1'; A = '' }
    'i2'        = @{ F = 'specs\449-git-client-plugin\probe\probe_i2.ps1'; A = '' }
    'i3'        = @{ F = 'specs\449-git-client-plugin\probe\probe_i3.ps1'; A = '' }
    'i4'        = @{ F = 'specs\449-git-client-plugin\probe\probe_i4.ps1'; A = '' }
    '451'       = @{ F = 'specs\451-git-operation-progress\probe\probe451.ps1'; A = '' }
    '452'       = @{ F = 'specs\452-git-client-new-tab-panel\probe\probe452.ps1'; A = '' }
    '459'       = @{ F = 'specs\459-git-window-always-tab\probe\probe459.ps1'; A = '' }
    '460'       = @{ F = 'specs\460-git-sidebar-expand-state\probe\probe460.ps1'; A = '' }
    '462'       = @{ F = 'specs\462-git-tab-order-drag\probe\probe462.ps1'; A = '' }
    '463'       = @{ F = 'specs\463-git-tab-drag-live\probe\probe463.ps1'; A = '' }
    '455a'      = @{ F = 'specs\455-git-client-audit\probe\probe455_a.ps1'; A = '' }
    '455b'      = @{ F = 'specs\455-git-client-audit\probe\probe455_b.ps1'; A = '' }
    '455c'      = @{ F = 'specs\455-git-client-audit\probe\probe455_c.ps1'; A = '' }
    '455d'      = @{ F = 'specs\455-git-client-audit\probe\probe455_d.ps1'; A = '' }
    '455e'      = @{ F = 'specs\455-git-client-audit\probe\probe455_e.ps1'; A = '' }
    '455f'      = @{ F = 'specs\455-git-client-audit\probe\probe455_f.ps1'; A = '' }
    '457signin' = @{ F = 'specs\457-git-sign-in-credentials\probe\signin.ps1'; A = '' }
    '457flicker'= @{ F = 'specs\457-git-sign-in-credentials\probe\flicker.ps1'; A = '' }
    '458'       = @{ F = 'specs\458-git-credential-security-audit\probe\probe458\probe458.ps1'; A = '-MaxMinutes 75'; Wait = 4800 }
    '461'       = @{ F = 'specs\461-git-progress-autoclose\probe\probe461.ps1'; A = "-Tag _504$Label"; NoShot = $true }
    '483'       = @{ F = 'specs\483-git-hook-name-case\probe\probe483.ps1'; A = '' }
    '503'       = @{ F = 'specs\503-git-ui-smooth\probe\probe503.ps1'; A = "-Runs 1 -Tag _504$Label -RepoRoot $Repo"; NoShot = $true }
}
$want = @($Only -split ',' | Where-Object { $_ })
foreach ($k in $probes.Keys) {
    if ($want.Count -and $want -notcontains $k) { continue }
    $p = $probes[$k]
    $args2 = "-Exe $Exe"
    if (-not $p.NoShot) { $args2 += " -ShotDir $Shots\$k" }
    if ($p.A) { $args2 += ' ' + $p.A }
    if ($k -eq '458' -and $PortableExe) { $args2 += " -PortableExe $PortableExe" }
    $log = Join-Path $Out ("result_{0}_{1}.txt" -f $k, $Label)
    $wait = if ($p.Wait) { $p.Wait } else { 1800 }
    $sw = [Diagnostics.Stopwatch]::StartNew()
    $before = @(git status --porcelain --untracked-files=all -- specs | ForEach-Object { $_ })
    & powershell -NoProfile -ExecutionPolicy Bypass -File tools\run_on_hidden_desktop.ps1 -WaitSeconds $wait -Log $log -CommandLine ("powershell -NoProfile -ExecutionPolicy Bypass -File {0}\{1} {2}" -f $Repo, $p.F, $args2) | Out-Null
    # result files a probe wrote into its own folder: moved here (the other features' folders stay as they are)
    $after = @(git status --porcelain --untracked-files=all -- specs | ForEach-Object { $_ })
    foreach ($line in $after) {
        if ($before -contains $line -or $line -notmatch '^\?\? (.+)$') { continue }
        $f = $matches[1]
        if ($f -like 'specs/504-*') { continue }
        $dest = Join-Path $Out ("{0}_{1}" -f $k, (Split-Path $f -Leaf))
        if ($f -notmatch '\.txt$') { [void][IO.Directory]::CreateDirectory("$Shots\$k"); $dest = Join-Path "$Shots\$k" (Split-Path $f -Leaf) } # (pictures stay outside the tree)
        Move-Item -LiteralPath (Join-Path $Repo $f) -Destination $dest -Force
    }
    $fails = @(Get-Content -LiteralPath $log -ErrorAction SilentlyContinue | Where-Object { $_ -match '^FAIL rows: (\d+)' } | ForEach-Object { $matches[1] })
    "{0,-11} {1,5:N0} s  FAIL rows: {2}" -f $k, $sw.Elapsed.TotalSeconds, ($fails -join ',')
}

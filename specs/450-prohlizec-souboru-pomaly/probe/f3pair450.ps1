<#
.SYNOPSIS
    Feature 450, FR-004 / SC-005: an older instance (the build before the change) and this build
    use the engine at the same time, in one engine data folder.

.DESCRIPTION
    Run through runpair450.cmd on the hidden desktop. -Order old-first: the before build starts,
    views a.txt (its engine and keeper start), then the fixed build views b.txt and c.md, then
    the before build views a.txt again. -Order new-first: the same with the roles swapped.
    PASS = every view opens a viewer window and no message box (engine unavailable) appears in
    either instance. The F3 times go to f3events.json; netlog450.py prints F3 -> content for
    every view (informational: an older instance whose keeper is armed turns SmartScreen on for
    the whole data folder while it runs - a limit of this feature, not a failure).
    The registry is handled as in f3probe450.ps1 (export, import, compare).
#>
param(
    [Parameter(Mandatory = $true)][string]$OldExe,
    [Parameter(Mandatory = $true)][string]$NewExe,
    [Parameter(Mandatory = $true)][string]$Work,
    [ValidateSet('old-first', 'new-first')][string]$Order = 'old-first'
)
$ErrorActionPreference = 'Stop'
$Exe = $OldExe
. (Join-Path $PSScriptRoot 'f3common450.ps1')

Write-Host "pair probe 450: order $Order"
Write-Host "  old: $OldExe"
Write-Host "  new: $NewExe"
New-Item -ItemType Directory -Force $Work | Out-Null
New-Fixtures
$regBackup = Join-Path $Work 'reg_before.reg'
$hashBefore = Get-RegHash $regBackup
$first = if ($Order -eq 'old-first') { $OldExe } else { $NewExe }
$second = if ($Order -eq 'old-first') { $NewExe } else { $OldExe }
$firstName = if ($Order -eq 'old-first') { 'old' } else { 'new' }
$secondName = if ($Order -eq 'old-first') { 'new' } else { 'old' }
$pa = 0; $pb = 0
try {
    $pa = Start-App $first 'PAIR450A'
    [void](Invoke-View $pa 'a.txt' "$firstName-1-a.txt")
    Start-Sleep -Seconds 4
    Test-NoDialog $pa "$firstName first view"
    [void](Show-Engine $pa "$firstName")
    Close-Viewers $pa
    Start-Sleep -Seconds 2

    $pb = Start-App $second 'PAIR450B'
    [void](Invoke-View $pb 'b.txt' "$secondName-1-b.txt")
    Start-Sleep -Seconds 4
    Test-NoDialog $pb "$secondName first view"
    $e = Show-Engine $pb "$secondName (own engine processes; 0 = it uses the shared tree)"
    Close-Viewers $pb
    Start-Sleep -Seconds 2
    [void](Invoke-View $pb 'c.md' "$secondName-2-c.md")
    Start-Sleep -Seconds 4
    Test-NoDialog $pb "$secondName Markdown view"
    Close-Viewers $pb
    Start-Sleep -Seconds 2

    [void](Invoke-View $pa 'a.txt' "$firstName-2-a.txt")
    Start-Sleep -Seconds 4
    Test-NoDialog $pa "$firstName view after the other instance"
    Close-Viewers $pa
}
catch {
    Write-Check 'probe ran' $false $_.Exception.Message
}
finally {
    if ($pb) { Stop-App $pb }
    if ($pa) { Stop-App $pa }
    Start-Sleep -Seconds 2
    $ErrorActionPreference = 'Continue'
    & reg.exe import $regBackup 2>&1 | Out-Null
    $ErrorActionPreference = 'Stop'
    $regAfter = Join-Path $Work 'reg_after.reg'
    $hashAfter = Get-RegHash $regAfter
    if ($hashAfter -eq $hashBefore) { Write-Check 'registry restored' $true '' }
    else {
        $diff = @(Compare-Object (Get-Content -LiteralPath $regBackup) (Get-Content -LiteralPath $regAfter) |
            ForEach-Object { '{0} {1}' -f $_.SideIndicator, $_.InputObject })
        $ours = @($diff | Where-Object { $_ -match 'tc450|KeepReady' -and $_ -like '=>*' })
        foreach ($d in $diff) { Write-Host "  registry after restore: $d" }
        Write-Check 'registry restored' ($ours.Count -eq 0) ("{0} line(s) differ, {1} of the probe" -f $diff.Count, $ours.Count)
    }
    $json = ConvertTo-Json -InputObject @($script:Events) -Depth 3
    [IO.File]::WriteAllText((Join-Path $Work 'f3events.json'), $json, (New-Object System.Text.UTF8Encoding($false)))
}
Write-Host ("PROBE: {0}" -f ($(if ($script:Failed) { 'FAIL' } else { 'PASS' })))
if ($script:Failed) { exit 1 }
exit 0

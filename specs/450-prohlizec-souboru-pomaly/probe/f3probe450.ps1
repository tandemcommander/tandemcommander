<#
.SYNOPSIS
    Feature 450 (GitHub #38): F3 on small files in the Code Viewer and the Markdown Viewer,
    recording the moment of every F3 for netlog450.py, checking dialogs, the keeper's warmth
    and its re-arm after the engine dies.

.DESCRIPTION
    Run it through run450.cmd (it sets the engine data folder, the net-log and the slowed
    lookup of the made-up hosts) on the hidden desktop (tools\run_on_hidden_desktop.ps1).

    Scenarios:
      keeper    views a.txt, b.txt, a.txt, c.md, b.txt (5 views; both keepers at their
                default, on); 60 s after the last viewer closes the engine must still run
      nokeeper  the same with KeepReady=0 for CODEVIEW and MDVIEW (restored afterwards)
      burst     10 quick views (a.txt / b.txt alternating) right after the start
      rearm     a view, the engine's browser process killed, then b.txt and c.md: both must
                show without a dialog, and the engine must run again after they close

    The product's registry key (HKCU\Software\Tandem Commander) is shared with the user's own
    instance. The probe instance writes into it while it runs (measured: panel paths,
    the plugins.ver stamp, a plug-in menu name) - so the key is exported before the start and
    imported after the end (also on an error), then exported again and compared by hash. The
    probe instance is ended with Stop-Process (a normal close would save more); the KeepReady
    values of the nokeeper scenario come back with the import. A running instance of the user
    keeps its own configuration in memory and is not affected; the only thing that could be
    lost is a configuration it saved during the run of a few minutes (the run is short; the
    hash check names the files when anything differs).

    Output: one line per step, "CHECK <name>: PASS|FAIL ...", and at the end
    "PROBE: PASS|FAIL". F3 times (Unix ms, taken just before CM_VIEW is posted) go to
    <Work>\f3events.json.
#>
param(
    [Parameter(Mandatory = $true)][string]$Exe,
    [Parameter(Mandatory = $true)][string]$Work,
    [ValidateSet('keeper', 'nokeeper', 'burst', 'rearm')][string]$Scenario = 'keeper'
)
$ErrorActionPreference = 'Stop'

. (Join-Path $PSScriptRoot 'f3common450.ps1')

# --- start ---
Write-Host "F3 probe 450: $Exe, scenario $Scenario"
Write-Host "  WEBVIEW2_USER_DATA_FOLDER=$env:WEBVIEW2_USER_DATA_FOLDER"
New-Item -ItemType Directory -Force $Work | Out-Null
New-Fixtures
$regBackup = Join-Path $Work 'reg_before.reg'
$hashBefore = Get-RegHash $regBackup
$keepReadyBefore = Get-KeepReady
Write-Host ("  KeepReady before: CODEVIEW={0} MDVIEW={1}" -f $keepReadyBefore['CODEVIEW'], $keepReadyBefore['MDVIEW'])
$procId = 0
try {
    if ($Scenario -eq 'nokeeper') { Set-KeepReady @{ CODEVIEW = 0; MDVIEW = 0 } }
    $procId = Start-App
    Write-Host "  app pid $procId"
    switch ($Scenario) {
        { $_ -in 'keeper', 'nokeeper' } {
            $n = 0
            foreach ($f in 'a.txt', 'b.txt', 'a.txt', 'c.md', 'b.txt') {
                $n++
                [void](Invoke-View $procId $f ("view{0}-{1}" -f $n, $f))
                Start-Sleep -Seconds 3
                Test-NoDialog $procId "view $n"
                [void](Show-Engine $procId "view $n open")
                Close-Viewers $procId
                Start-Sleep -Seconds 2
                if ($Scenario -eq 'nokeeper') { Save-NetlogIfEngineGone $procId $n }
            }
            if ($Scenario -eq 'keeper') {
                Start-Sleep -Seconds 60
                $p = Show-Engine $procId '60 s after the last close'
                Write-Check 'keeper keeps the engine warm' ($p.Count -gt 0) ''
            }
            else {
                [void](Show-Engine $procId 'after the last close (no keeper)')
            }
        }
        'burst' {
            for ($n = 1; $n -le 10; $n++) {
                $f = if ($n % 2) { 'a.txt' } else { 'b.txt' }
                [void](Invoke-View $procId $f ("burst{0}-{1}" -f $n, $f))
                Start-Sleep -Milliseconds 1200
                Test-NoDialog $procId "burst $n"
                Close-Viewers $procId
                Start-Sleep -Milliseconds 200
            }
        }
        'rearm' {
            [void](Invoke-View $procId 'a.txt' 'rearm0-a.txt')
            Start-Sleep -Seconds 3
            Close-Viewers $procId
            Start-Sleep -Seconds 2
            $p = Show-Engine $procId 'before the kill'
            $browser = @($p | Where-Object { $_.CommandLine -notmatch '--type=' })
            Write-Check 'engine warm before the kill' ($browser.Count -gt 0) ''
            foreach ($b in $browser) { Stop-Process -Id $b.ProcessId -Force -ErrorAction SilentlyContinue }
            Start-Sleep -Seconds 4
            [void](Show-Engine $procId 'after the kill')
            # the net-log of the killed engine is overwritten by the next one: record only the views after it
            $script:Events.Clear()
            [void](Invoke-View $procId 'b.txt' 'rearm1-b.txt')
            Start-Sleep -Seconds 3
            Test-NoDialog $procId 'rearm 1'
            Close-Viewers $procId
            Start-Sleep -Seconds 2
            [void](Invoke-View $procId 'c.md' 'rearm2-c.md')
            Start-Sleep -Seconds 3
            Test-NoDialog $procId 'rearm 2'
            Close-Viewers $procId
            Start-Sleep -Seconds 5
            $p = Show-Engine $procId 'after the views (keeper re-armed?)'
            Write-Check 'engine running again after the views' ($p.Count -gt 0) ''
        }
    }
}
catch {
    Write-Check 'probe ran' $false $_.Exception.Message
}
finally {
    if ($procId) { Stop-App $procId }
    Start-Sleep -Seconds 2
    # reg import reports its success on stderr: with 'Stop' PowerShell 5.1 would turn that into a
    # terminating error and skip the rest of this block
    $ErrorActionPreference = 'Continue'
    & reg.exe import $regBackup 2>&1 | Out-Null
    $ErrorActionPreference = 'Stop'
    if ($Scenario -eq 'nokeeper') { Set-KeepReady $keepReadyBefore }  # in case the import failed
    $regAfter = Join-Path $Work 'reg_after.reg'
    $hashAfter = Get-RegHash $regAfter
    if ($hashAfter -eq $hashBefore) { Write-Check 'registry restored' $true '' }
    else {
        # what is left: lines of the probe (its fixture folder, its KeepReady) fail the check;
        # other lines were written by the user's own instance meanwhile and are only listed
        $diff = @(Compare-Object (Get-Content -LiteralPath $regBackup) (Get-Content -LiteralPath $regAfter) |
            ForEach-Object { '{0} {1}' -f $_.SideIndicator, $_.InputObject })
        $ours = @($diff | Where-Object { $_ -match 'tc450|KeepReady' -and $_ -like '=>*' })
        foreach ($d in $diff) { Write-Host "  registry after restore: $d" }
        Write-Check 'registry restored' ($ours.Count -eq 0) ("{0} line(s) differ, {1} of the probe" -f $diff.Count, $ours.Count)
    }
    $json = ConvertTo-Json -InputObject @($script:Events) -Depth 3
    [IO.File]::WriteAllText($EventsFile, $json, (New-Object System.Text.UTF8Encoding($false)))
}
Write-Host ("PROBE: {0}" -f ($(if ($script:Failed) { 'FAIL' } else { 'PASS' })))
if ($script:Failed) { exit 1 }
exit 0

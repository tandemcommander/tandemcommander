<#
  Ad-hoc probe: does the Git Client's progress window keep repainting after a failed pull?
  A local HTTP remote answers 401 (no credential helper, as with wincred and no stored password).
  After the failure view appears, every WinEvent of the process is counted for some seconds,
  and the window's controls are sampled. Runs only through tools\run_on_hidden_desktop.ps1.
#>
param([Parameter(Mandatory = $true)][string]$Exe, [string]$ShotDir, [int]$Seconds = 8)

# SHA-256 of a file (no Get-FileHash: Windows PowerShell started from PowerShell 7 may not load
# its utility module - the 457 re-run after the review fixes)
function Get-Sha256([string]$Path) {
    $sha = [System.Security.Cryptography.SHA256]::Create()
    try { $b = [System.IO.File]::ReadAllBytes($Path); return [System.BitConverter]::ToString($sha.ComputeHash($b)) } finally { $sha.Dispose() }
}
# (the registry restore of fix_probe_lib.ps1 calls Get-FileHash: a stand-in when it is missing)
if (-not (Get-Command Get-FileHash -ErrorAction SilentlyContinue)) {
    function global:Get-FileHash([string]$LiteralPath) { [pscustomobject]@{ Hash = (Get-Sha256 $LiteralPath) } }
}
$ErrorActionPreference = 'Stop'
$Exe = (Resolve-Path -LiteralPath $Exe).Path
if (@(Get-Process tandemcommander -ErrorAction SilentlyContinue).Count) { Write-Output 'REFUSED: tandemcommander.exe already runs'; exit 99 }
$Repo = (Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '..\..\..')).Path # (the repository of this probe)
. (Join-Path $Repo 'specs\098-long-path-overruns\probe\fix_probe_lib.ps1')
if (-not $ShotDir) { $ShotDir = Join-Path $PSScriptRoot 'shots' }
[void][IO.Directory]::CreateDirectory($ShotDir)
. (Join-Path $Repo 'specs\449-git-client-plugin\probe\gc_probe_lib.ps1')
. (Join-Path $PSScriptRoot 'wev.ps1')
$PwId = @{ Heading = 4510; Sub = 4511; Phase = 4512; Bar = 4513; Detail = 4514; Elapsed = 4515; Note = 4516; Output = 4517; BtnClose = 4545 }

$FxRoot = $TempRoot + '\tcflk'
$Work = $FxRoot + '\work'
$GlobalCfg = $FxRoot + '\global.gitconfig'
$Port = 18451
$Enc = New-Object Text.UTF8Encoding($false)
function G([string]$Dir, [string[]]$a) {
    $ErrorActionPreference = 'Continue'
    $out = & git.exe -C $Dir @a 2>&1
    if ($LASTEXITCODE -ne 0) { throw ("git " + ($a -join ' ') + " failed: " + ($out -join ' ')) }
}
function Wait-Until([scriptblock]$Cond, [double]$S = 10) { $sw = [Diagnostics.Stopwatch]::StartNew(); while ($sw.Elapsed.TotalSeconds -lt $S) { if (& $Cond) { return $true }; Start-Sleep -Milliseconds 100 }; return [bool](& $Cond) }
function Busy([IntPtr]$F) { return [Tc449]::Prop($F, 'TcGit.Busy') -ne 0 }
function PwHwnd([IntPtr]$F) { return [IntPtr][Tc449]::Prop($F, 'TcGit.ProgressHwnd') }
function PwText([IntPtr]$W, [int]$CtlId) { $c = Kid $W $CtlId; if ($c -eq [IntPtr]::Zero) { return '' }; return [Drv098f]::GetText($c, 3000) }
function Press([IntPtr]$W, [int]$B) { Post-Cmd $W $B; [void](Wait-Until { -not [Drv098f]::IsWindow($W) } 5) }
function Guard([IntPtr]$F) { $t = [Drv098f]::Txt($F); if ($t -notlike 'work *') { throw "SAFETY: active tab '$t'" } }

$server = $null
$regFile = Join-Path $env:TEMP ('tcflk_reg_' + [Guid]::NewGuid().ToString('N') + '.reg')
$existed = Backup-Reg $regFile
$oldGlobal = $env:GIT_CONFIG_GLOBAL
# the maintainer's case: Tandem Commander started from the Start menu has no askpass of Git for Windows' shell
$oldAsk = @{ GIT_ASKPASS = $env:GIT_ASKPASS; SSH_ASKPASS = $env:SSH_ASKPASS; TC_GITCLIENT_ASKPASS = $env:TC_GITCLIENT_ASKPASS }
foreach ($k in @($oldAsk.Keys)) { [Environment]::SetEnvironmentVariable($k, $null, 'Process') }
try {
    if (Test-Path -LiteralPath $FxRoot) { Remove-Item -LiteralPath $FxRoot -Recurse -Force }
    [void][IO.Directory]::CreateDirectory($FxRoot)
    [IO.File]::WriteAllText($GlobalCfg, "[user]`n`tname = Fixture User`n`temail = fixture@example.invalid`n[init]`n`tdefaultBranch = main`n[pull]`n`trebase = false`n", $Enc)
    $env:GIT_CONFIG_GLOBAL = $GlobalCfg
    $env:GIT_CONFIG_NOSYSTEM = '1'
    $py = (Get-Command python.exe | Where-Object { $_.Source -notlike '*WindowsApps*' } | Select-Object -First 1).Source
    $server = Start-Process -FilePath $py -ArgumentList @('-I', (Join-Path $PSScriptRoot 'auth401.py'), $Port) -PassThru -WindowStyle Hidden
    Start-Sleep -Milliseconds 800
    G $FxRoot @('init', '-q', $Work)
    [IO.File]::WriteAllText("$Work\a.txt", "a`n", $Enc)
    G $Work @('add', '-A'); G $Work @('commit', '-q', '-m', 'one')
    G $Work @('remote', 'add', 'origin', "http://probeuser@127.0.0.1:$Port/x.git")
    G $Work @('update-ref', 'refs/remotes/origin/main', 'HEAD')
    G $Work @('config', 'branch.main.remote', 'origin'); G $Work @('config', 'branch.main.merge', 'refs/heads/main')
    $ErrorActionPreference = 'Continue'; $plain = (& git.exe -C $Work -c core.askPass= fetch origin 2>&1 | ForEach-Object { "$_" }) -join ' | '; $ErrorActionPreference = 'Stop'
    Out ("plain git fetch says: " + $plain)

    Set-Config
    Set-GcProbeEnv # feature 466 (review 3): the tester's saved Git Client tabs set aside
    $StartDir = $Work
    $id = Start-Tc $Work
    Start-Sleep -Milliseconds 1200
    [void](Open-GitFromPanel $id (Get-LeftList $id))
    $frame = [IntPtr]::Zero
    $tsw = [Diagnostics.Stopwatch]::StartNew()
    while ($tsw.Elapsed.TotalSeconds -lt 15) {
        foreach ($h in @(Get-Tops $id)) { if ((Find-Btn $h 'Trust and Open') -ne [IntPtr]::Zero) { Press $h 100 } }
        $frame = Get-GitFrame $id
        if ($frame -ne [IntPtr]::Zero) { break }
        Start-Sleep -Milliseconds 200
    }
    if ($frame -eq [IntPtr]::Zero) { throw 'no Git window' }
    [void][Tc449]::ShowWindow($frame, 9); [Tc449]::Size($frame, 1280, 800)
    [void](Wait-Until { [Tc449]::Prop($frame, 'TcGit.HistoryRows') -gt 0 } 15)
    Start-Sleep -Milliseconds 300; [void](Wait-Until { -not (Busy $frame) } 30); Start-Sleep -Milliseconds 2000
    Guard $frame
    $known = Get-Tops $id
    Post-Cmd $frame (Cid 'CM_PULL')
    $w = Wait-NewWin $id $known 6
    if ($w -ne [IntPtr]::Zero) { Out ("pull form: " + (WinDesc $w)); Press $w 1 }
    # 457 (US2): a running operation still shows its time (the window paints what changes)
    $live = @()
    if (Wait-Until { (PwHwnd $frame) -ne [IntPtr]::Zero } 6) {
        $pw0 = PwHwnd $frame
        $live += (PwText $pw0 $PwId.Elapsed); Start-Sleep -Milliseconds 1100; $live += (PwText $pw0 $PwId.Elapsed)
        $mk = Kid $pw0 $PwId.Elapsed; $kept = $false
        if ($mk -ne [IntPtr]::Zero) { [void][PxMark]::Mark($mk, 2, 2); Start-Sleep -Milliseconds 1200; $kept = [PxMark]::Read($mk, 2, 2) -eq [PxMark]::Magenta }
        Out ("running: elapsed '{0}' then '{1}' (changed={2}); a marker in the elapsed text repainted within 1.2 s={3}" -f $live[0], $live[1], ($live[0] -ne $live[1]), (-not $kept))
    } else { Out 'running: the progress window did not show within 6 s' }
    # 457: Git asks through the Git window now - the question is cancelled to reach the failure view
    $asked = $null
    [void](Wait-Until {
        foreach ($t in @(Get-Tops $id)) { if ([Drv098f]::Txt($t) -like 'Sign in to*') { $script:asked = WinDesc $t; Post-Cmd $t 2; Start-Sleep -Milliseconds 300 } }
        $h = PwHwnd $frame; $h -ne [IntPtr]::Zero -and (PwText $h $PwId.Heading) -like '*fail*' } 30)
    Out ("sign-in question: " + $(if ($asked) { $asked } else { 'none' }))
    $pw = PwHwnd $frame
    if ($pw -eq [IntPtr]::Zero) { throw ('no failure view; windows: ' + ((@(Get-Tops $id | ForEach-Object { WinDesc $_ })) -join ' || ')) }
    Start-Sleep -Milliseconds 1500
    Out ("heading: " + (PwText $pw $PwId.Heading))
    Out ("note: " + (PwText $pw $PwId.Note))
    Out ("output: " + ((PwText $pw $PwId.Output) -replace "`r?`n", ' | '))
    Out ("shot: " + (Snap $pw 'pw_failed'))
    Start-Sleep -Milliseconds 6000 # past the 6 s of the fast timer: the 1 s ticks
    Out ("progress window style " + [PxMark]::Style($pw))
    # pixel markers: a block painted into a control from outside survives until the control paints again
    $targets = [ordered]@{ 'pw output edit' = (Kid $pw $PwId.Output); 'pw note static' = (Kid $pw $PwId.Note); 'pw heading static' = (Kid $pw $PwId.Heading); 'pw Close button' = (Kid $pw $PwId.BtnClose) }
    $fk = @([Drv098f]::Kids($frame) | Where-Object { [Drv098f]::IsWindowVisible($_) -and [Drv098f]::Cls($_) -ne 'ScrollBar' } | Select-Object -Last 1)
    if ($fk.Count) { $targets['CONTROL: a Git window child ' + [Drv098f]::Cls($fk[0])] = $fk[0] }
    foreach ($k in $targets.Keys) {
        $h = $targets[$k]
        if ($h -eq [IntPtr]::Zero) { Out ("{0}: not found" -f $k); continue }
        $p0 = [PxMark]::Mark($h, 4, 4)
        $sw = [Diagnostics.Stopwatch]::StartNew(); $gone = -1
        while ($sw.ElapsedMilliseconds -lt 3500) { if ([PxMark]::Read($h, 4, 4) -ne [PxMark]::Magenta) { $gone = $sw.ElapsedMilliseconds; break }; Start-Sleep -Milliseconds 20 }
        Out ("{0}: marker read back 0x{1:X6} (magenta={2}); repainted after {3}" -f $k, $p0, ($p0 -eq [PxMark]::Magenta), $(if ($gone -lt 0) { 'NO repaint in 3.5 s' } else { "$gone ms" }))
    }
    # repeated: how often the output edit repaints (10 s)
    $h = Kid $pw $PwId.Output; $hits = 0; $sw = [Diagnostics.Stopwatch]::StartNew(); $times = @()
    [void][PxMark]::Mark($h, 4, 4)
    while ($sw.ElapsedMilliseconds -lt 10000) { if ([PxMark]::Read($h, 4, 4) -ne [PxMark]::Magenta) { $hits++; $times += $sw.ElapsedMilliseconds; [void][PxMark]::Mark($h, 4, 4) }; Start-Sleep -Milliseconds 10 }
    Out ("output edit repaints in 10 s: {0} (at {1})" -f $hits, ($times -join ', '))
    # phase A: the first seconds after the end (fast timer) are gone; count now
    Out ("--- events over {0} s, pointer away ---" -f $Seconds)
    [WEv]::Reset(); [WEv]::Run([uint32]$id, $Seconds * 1000)
    foreach ($l in [WEv]::Report(30)) { Out $l }
    # phase B: the pointer over the window (hover: the 100 ms timer)
    $r = New-Object Drv098f+RECT; [void][Drv098f]::GetWindowRect($pw, [ref]$r)
    [void][WEv]::SetCursorPos([int](($r.Left + $r.Right) / 2), [int](($r.Top + $r.Bottom) / 2))
    Out ("--- events over {0} s, pointer over the window (cursor set: {1}) ---" -f $Seconds, [WEv]::CursorText())
    [WEv]::Reset(); [WEv]::Run([uint32]$id, $Seconds * 1000)
    foreach ($l in [WEv]::Report(30)) { Out $l }
    [void][WEv]::SetCursorPos(0, 0)
    [void][Drv098f]::PostMessageW($frame, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero)
    Start-Sleep -Milliseconds 800
    [void][Drv098f]::PostMessageW((Get-Main $id), 0x0010, [IntPtr]::Zero, [IntPtr]::Zero)
    [void](Wait-Until { -not (Test-Alive $id) } 15)
    # (a program that does not end - a debug assertion, a run-time check - is a failure, not only a line)
    if (Test-Alive $id) { Out ('EXIT FAIL - STILL RUNNING: ' + ((@(Get-Tops $id | ForEach-Object { WinDesc $_ })) -join ' || ')) }
    else { Out 'exit: the program ended' }
}
catch { Out ("PROBE ERROR: " + $_.Exception.Message + ' @ ' + $_.InvocationInfo.PositionMessage) }
finally {
    $env:GIT_CONFIG_GLOBAL = $oldGlobal
    foreach ($k in @($oldAsk.Keys)) { [Environment]::SetEnvironmentVariable($k, $oldAsk[$k], 'Process') }
    $env:GIT_CONFIG_NOSYSTEM = $null
    foreach ($p in $Started) { if (Test-Alive $p) { Kill-Mine $p } }
    if ($server) { Stop-Process -Id $server.Id -Force -ErrorAction SilentlyContinue }
    # feature 466 (review 3): the backup is deleted only after a restore checked identical
    if (Restore-Reg $regFile $existed) { Remove-Item -LiteralPath $regFile -Force -ErrorAction SilentlyContinue }
    else { Out "Registry: NOT restored identical - the backup is kept: $regFile" }
}

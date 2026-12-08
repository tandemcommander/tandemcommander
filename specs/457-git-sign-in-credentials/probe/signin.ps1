<#
.SYNOPSIS
    Feature 457 probe: the Git Client's sign-in questions, its store, the Sign-In dialog and the
    Passwords page, driven by window messages on the hidden desktop.

.DESCRIPTION
    Runs only through tools\run_on_hidden_desktop.ps1, with no tandemcommander.exe running.
    A local smart-HTTP server (gitsrv.py, Basic authentication, the password read from a file)
    serves a bare repository; the work repository's origin is http://probeuser@127.0.0.1:<port>.
    The probe clears GIT_ASKPASS / SSH_ASKPASS (Tandem Commander started from the Start menu has
    neither), sets GIT_CONFIG_GLOBAL to a fixture file and GIT_CONFIG_NOSYSTEM=1, backs up and
    restores HKCU\Software\Tandem Commander, and moves the user's
    %LOCALAPPDATA%\Tandem Commander\Git Client\credentials.dat aside for the run (restored at the
    end, byte-compared). No test secret is ever written to the result. Pure ASCII.

    Rows (quickstart.md): Q2 background, Q3 prompt, Q4 cancel, Q5 remember, Q6 refused,
    Q7 helpers (5 configurations), Q8 enter / remove through Git's helper, Q9 a foreign client
    on the channel, Q10 an unreadable store (with a readable-store control), Q11 an entry with a
    path deleted on the Passwords page, Q12 a newer copy left beside the store, Q13 an unreadable store with a newer copy; END fails when the program does not end. Q2 also saves
    a shot of the Git window's band (q2_band.png).
#>
param([Parameter(Mandatory = $true)][string]$Exe, [string]$ShotDir, [switch]$SkipBackground)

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
$Repo = (Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '..\..\..')).Path
. (Join-Path $Repo 'specs\098-long-path-overruns\probe\fix_probe_lib.ps1')
if (-not $ShotDir) { $ShotDir = Join-Path $PSScriptRoot 'shots' }
[void][IO.Directory]::CreateDirectory($ShotDir)
. (Join-Path $Repo 'specs\449-git-client-plugin\probe\gc_probe_lib.ps1')
Add-Type -AssemblyName System.Security

$PwId = @{ Heading = 4510; Note = 4516; Output = 4517; BtnClose = 4545; BtnSignIn = 4546 }
$Askpass = Join-Path (Split-Path $Exe) 'plugins\gitclient\tcgitaskpass.exe'
$FxRoot = $TempRoot + '\tcsi457'
$Bare = $FxRoot + '\srv\x.git'
$Work = $FxRoot + '\work'
$Other = $FxRoot + '\other'
$GlobalCfg = $FxRoot + '\global.gitconfig'
$PwFile = $FxRoot + '\pw.txt'
$SrvLog = $FxRoot + '\srv.log'
$HelperFile = $FxRoot + '\gitstore.txt'
$Port = 18457
$Url = "http://probeuser@127.0.0.1:$Port/x.git"
$Enc = New-Object Text.UTF8Encoding($false)
$StoreDir = Join-Path $env:LOCALAPPDATA 'Tandem Commander\Git Client'
$StoreFile = Join-Path $StoreDir 'credentials.dat'
$StoreAside = Join-Path $FxRoot 'credentials.dat.user'
# test secrets: random per run, never printed
$Pw1 = 'pw1-' + [Guid]::NewGuid().ToString('N').Substring(0, 12)
$Pw2 = 'pw2-' + [Guid]::NewGuid().ToString('N').Substring(0, 12)
$Py = (Get-Command python.exe | Where-Object { $_.Source -notlike '*WindowsApps*' } | Select-Object -First 1).Source

function G([string]$Dir, [string[]]$a) {
    $ErrorActionPreference = 'Continue'
    $out = & git.exe -C $Dir @a 2>&1
    if ($LASTEXITCODE -ne 0) { throw ("git " + ($a -join ' ') + " failed: " + ($out -join ' ')) }
    return (($out | ForEach-Object { "$_" }) -join "`n")
}
function GQ([string]$Dir, [string[]]$a) { $ErrorActionPreference = 'Continue'; $o = & git.exe -C $Dir @a 2>$null; return (($o | ForEach-Object { "$_" }) -join "`n").Trim() }
function Wait-Until([scriptblock]$Cond, [double]$S = 10) { $sw = [Diagnostics.Stopwatch]::StartNew(); while ($sw.Elapsed.TotalSeconds -lt $S) { if (& $Cond) { return $true }; Start-Sleep -Milliseconds 100 }; return [bool](& $Cond) }
function Find-Btn([IntPtr]$W, [string]$Like) { foreach ($c in [Drv098f]::Kids($W)) { if ([Drv098f]::Cls($c) -eq 'Button' -and ([Drv098f]::Txt($c) -replace '&', '') -like $Like) { return $c } }; return [IntPtr]::Zero }
function Busy([IntPtr]$F) { return [Tc449]::Prop($F, 'TcGit.Busy') -ne 0 }
function Idle([IntPtr]$F, [double]$S = 30) { Start-Sleep -Milliseconds 300; [void](Wait-Until { -not (Busy $F) } $S); Start-Sleep -Milliseconds 400 }
function PwHwnd([IntPtr]$F) { return [IntPtr][Tc449]::Prop($F, 'TcGit.ProgressHwnd') }
function PwText([IntPtr]$W, [int]$CtlId) { $c = Kid $W $CtlId; if ($c -eq [IntPtr]::Zero) { return '' }; return [Drv098f]::GetText($c, 3000) }
function Press([IntPtr]$W, [int]$B) { Post-Cmd $W $B; [void](Wait-Until { -not [Drv098f]::IsWindow($W) } 5) }
function Edits([IntPtr]$W) { return @([Drv098f]::Kids($W) | Where-Object { [Drv098f]::Cls($_) -eq 'Edit' -and [Drv098f]::IsWindowVisible($_) }) }
function AllText([IntPtr]$W) { return ((@([Drv098f]::Kids($W) | ForEach-Object { [Drv098f]::Txt($_) }) -join ' | ')) }
function Check([IntPtr]$W) { foreach ($c in [Drv098f]::Kids($W)) { if ([Drv098f]::Cls($c) -eq 'Button' -and [Drv098f]::Txt($c) -like '*Remember*') { [void][Drv098f]::Send($c, 0x00F1, 1, 0, 5000) } } } # BM_SETCHECK of the Remember box (its id moves with the warning lines)
function Secretless([string]$s) { return ($s -replace [regex]::Escape($Pw1), '<PW1>' -replace [regex]::Escape($Pw2), '<PW2>') }
function SignInWins([int]$Id) { return @(Get-Tops $Id | Where-Object { [Drv098f]::IsWindowVisible($_) -and [Drv098f]::Txt($_) -like 'Sign in to*' }) }
function Wait-SignIn([int]$Id, [double]$S = 20) { $script:SiW = [IntPtr]::Zero; [void](Wait-Until { $x = @(SignInWins $Id); if ($x.Count) { $script:SiW = $x[0]; return $true }; return $false } $S); return $script:SiW }

# ---- the server ------------------------------------------------------------------------------------
$script:Srv = $null
function Start-Srv([string]$Pw) {
    Stop-Srv
    [IO.File]::WriteAllText($PwFile, $Pw, $Enc)
    $script:Srv = Start-Process -FilePath $Py -ArgumentList @('-I', (Join-Path $PSScriptRoot 'gitsrv.py'), $Port, ($FxRoot + '\srv'), 'probeuser', $PwFile, '--log', $SrvLog) -PassThru -WindowStyle Hidden
    [void](Wait-Until { try { $c = New-Object Net.Sockets.TcpClient('127.0.0.1', $Port); $c.Close(); $true } catch { $false } } 10)
}
function Stop-Srv { if ($script:Srv) { Stop-Process -Id $script:Srv.Id -Force -ErrorAction SilentlyContinue; $script:Srv = $null; Start-Sleep -Milliseconds 300 } }
function SrvLines { if (-not (Test-Path -LiteralPath $SrvLog)) { return @() }; $fs = [IO.File]::Open($SrvLog, 'Open', 'Read', 'ReadWrite'); try { return @((New-Object IO.StreamReader($fs)).ReadToEnd() -split "`r?`n" | Where-Object { $_ }) } finally { $fs.Close() } }
function SrvCount([string]$Kind) { return @(SrvLines | Where-Object { $_ -match " $Kind" }).Count }

# ---- the store -------------------------------------------------------------------------------------
function Store-Read {
    if (-not (Test-Path -LiteralPath $StoreFile)) { return $null }
    $b = [IO.File]::ReadAllBytes($StoreFile)
    $hdr = [Text.Encoding]::ASCII.GetBytes("TCGITCRED 1`r`n")
    if ($b.Length -lt $hdr.Length) { return 'BAD' }
    $ent = [Text.Encoding]::Unicode.GetBytes('Tandem Commander Git Client credentials 1')
    try { $p = [Security.Cryptography.ProtectedData]::Unprotect($b[$hdr.Length..($b.Length - 1)], $ent, 'CurrentUser') } catch { return 'BAD' }
    return $Enc.GetString($p)
}
# a short description of the store's records without any secret: host user refused=<n> secret=<PW1|PW2|other>
function Store-Desc {
    $t = Store-Read
    if ($null -eq $t) { return 'no file' }
    if ($t -eq 'BAD') { return 'unreadable' }
    $recs = @(); $cur = $null
    foreach ($l in ($t -split "`n")) {
        if ($l -like 'protocol=*') { if ($cur) { $recs += $cur }; $cur = @{ P = $l.Substring(9) } }
        elseif ($cur -and $l -match '^(host|username|secret|refused)=(.*)$') { $cur[$matches[1]] = $matches[2] }
    }
    if ($cur) { $recs += $cur }
    $d = @($recs | ForEach-Object { $s = if ($_.secret -eq $Pw1) { 'PW1' } elseif ($_.secret -eq $Pw2) { 'PW2' } else { 'other' }; "{0}://{1} {2} refused={3} secret={4}" -f $_.P, $_.host, $_.username, $_.refused, $s })
    return ("{0} record(s): {1}" -f $recs.Count, ($d -join '; '))
}
function Store-HasPlain {
    if (-not (Test-Path -LiteralPath $StoreFile)) { return $false }
    $b = [IO.File]::ReadAllBytes($StoreFile)
    $a = [Text.Encoding]::GetEncoding(28591).GetString($b)
    foreach ($pw in @($Pw1, $Pw2)) { if ($a.Contains($pw) -or $a.Contains(($pw.ToCharArray() -join "`0"))) { return $true } }
    return $false
}

# ---- the program -----------------------------------------------------------------------------------
function Set-GcOpt([hashtable]$Dw) {
    $k = "$RegKey\Settings\Plugins Configuration\GITCLIENT\Options"
    & reg.exe add $k /f | Out-Null
    foreach ($n in $Dw.Keys) { & reg.exe add $k /v $n /t REG_DWORD /d $Dw[$n] /f | Out-Null }
    & cmd.exe /c "reg delete `"$RegKey\Settings\Plugins Configuration\GITCLIENT`" /v OpenTabs /f >nul 2>&1"
}
function Open-Program([string]$Dir) {
    $script:StartDir = $Dir
    $id = Start-Tc $Dir
    Start-Sleep -Milliseconds 1200
    [void](Open-GitFromPanel $id (Get-LeftList $id))
    $frame = [IntPtr]::Zero
    $tsw = [Diagnostics.Stopwatch]::StartNew()
    while ($tsw.Elapsed.TotalSeconds -lt 20) {
        foreach ($h in @(Get-Tops $id)) { if ((Find-Btn $h 'Trust and Open') -ne [IntPtr]::Zero) { Press $h 100 } }
        $frame = Get-GitFrame $id
        if ($frame -ne [IntPtr]::Zero -and ([Drv098f]::Txt($frame) -like ((Split-Path $Dir -Leaf) + ' *'))) { break }
        Start-Sleep -Milliseconds 200
    }
    if ($frame -eq [IntPtr]::Zero) { throw 'no Git window' }
    [void][Tc449]::ShowWindow($frame, 9); [Tc449]::Size($frame, 1280, 800)
    [void](Wait-Until { [Tc449]::Prop($frame, 'TcGit.HistoryRows') -gt 0 } 15)
    Idle $frame; Start-Sleep -Milliseconds 1000
    return @($id, $frame)
}
function Close-Program([int]$Id) {
    $f = Get-GitFrame $Id
    if ($f -ne [IntPtr]::Zero) { [void][Drv098f]::PostMessageW($f, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero); [void](Wait-Until { -not [Drv098f]::IsWindow($f) } 10) }
    [void][Drv098f]::PostMessageW((Get-Main $Id), 0x0010, [IntPtr]::Zero, [IntPtr]::Zero)
    [void](Wait-Until { -not (Test-Alive $Id) } 20)
    # (a program that does not end - a debug assertion, a run-time check, a question left open - is a
    # failure of the run, not only a line: the review fixes of 457 met a /RTCc dialog here)
    if (Test-Alive $Id) { Row 'END' 'exit' 'FAIL' ('STILL RUNNING: ' + ((@(Get-Tops $Id | ForEach-Object { WinDesc $_ })) -join ' || ')); Kill-Mine $Id }
}
# a pull: the form answered; returns once the sign-in question is up or the run ended
function Start-Pull([int]$Id, [IntPtr]$Frame) {
    $known = Get-Tops $Id
    Post-Cmd $Frame (Cid 'CM_PULL')
    $w = Wait-NewWin $Id $known 6
    if ($w -ne [IntPtr]::Zero -and [Drv098f]::Txt($w) -eq 'Pull') { Press $w 1 }
}
function Run-Ended([IntPtr]$Frame) { return -not (Busy $Frame) }
function Failure-View([IntPtr]$Frame) {
    $pw = PwHwnd $Frame
    if ($pw -eq [IntPtr]::Zero) { return $null }
    $btn = Kid $pw $PwId.BtnSignIn
    return [pscustomobject]@{ Hwnd = $pw; Heading = (PwText $pw $PwId.Heading); Note = (PwText $pw $PwId.Note); Output = (PwText $pw $PwId.Output); SignIn = ($btn -ne [IntPtr]::Zero) }
}
function Close-Failure([IntPtr]$Frame) { $pw = PwHwnd $Frame; if ($pw -ne [IntPtr]::Zero) { Press $pw $PwId.BtnClose; Start-Sleep -Milliseconds 300 } }
function Internal-Hits([string]$s) { return ([regex]::Matches($s, 'tcgitaskpass|TandemGitClient-no-ssh-prompts|TC_GITCLIENT_ASKPASS')).Count }
function Behind { return ((GQ $Work @('rev-parse', 'refs/remotes/origin/main')) -ne (GQ $Bare @('rev-parse', 'main'))) }
function New-Upstream([string]$Msg) {
    [IO.File]::WriteAllText("$Other\a.txt", ([Guid]::NewGuid().ToString() + "`n"), $Enc)
    [void](G $Other @('commit', '-qam', $Msg)); [void](G $Other @('push', '-q', 'origin', 'main'))
}
# the command log: every entry's command line and its output (each row selected in turn)
function Read-LogAll([int]$Id, [IntPtr]$Frame) {
    $known = Get-Tops $Id
    Post-Cmd $Frame (Cid 'CM_COMMANDLOG')
    $lw = Wait-NewWin $Id $known 6
    if ($lw -eq [IntPtr]::Zero) { return [pscustomobject]@{ Count = -1; Text = '' } }
    Start-Sleep -Milliseconds 500
    $lb = [IntPtr]::Zero; foreach ($c in [Drv098f]::Kids($lw)) { if ([Drv098f]::Cls($c) -eq 'ListBox') { $lb = $c; break } }
    $items = @(); if ($lb -ne [IntPtr]::Zero) { $items = @([Tc449]::ListItems($lb) | ForEach-Object { $_ }) }
    $ed = @(Edits $lw | Where-Object { $_ -ne $lb })
    $text = ($items -join "`n")
    $lbId = [Drv098f]::GetDlgCtrlID($lb)
    for ($i = 0; $i -lt $items.Count; $i++) {
        [void][Drv098f]::Send($lb, 0x0186, $i, 0, 5000) # LB_SETCURSEL
        [void][Drv098f]::Send($lw, 0x0111, ((1 -shl 16) -bor $lbId), $lb.ToInt64(), 5000) # WM_COMMAND LBN_SELCHANGE
        foreach ($e in $ed) { $text += "`n" + [Drv098f]::GetText($e, 3000) }
    }
    Press $lw 1
    return [pscustomobject]@{ Count = $items.Count; Text = $text }
}
# the Sign-In dialog of the active tab: its details text; the window stays open when $Keep
# the Passwords page of the Options window shown (TCM_SETCURFOCUS selects a tab and notifies the
# form, as a click does), then its buttons measured (UX review of 457 M1: a line of the Repository
# Settings form overwrote the page buttons, and the page's buttons once sat in the bottom row): every
# page button inside the window, none overlapping another visible control (a frame around it aside)
function Kid-ById([IntPtr]$W, [int]$CtlId) { foreach ($c in [Drv098f]::Kids($W)) { if ([Drv098f]::GetDlgCtrlID($c) -eq $CtlId -and [Drv098f]::Cls($c) -eq 'Button') { return $c } }; return [IntPtr]::Zero }
function Show-PasswordsPage([IntPtr]$W) {
    $b = Kid-ById $W 110
    if ($b -eq [IntPtr]::Zero) { return $false }
    $tab = @([Drv098f]::Kids($W) | Where-Object { [Drv098f]::Cls($_) -eq 'SysTabControl32' })
    if (-not $tab.Count) { return [Drv098f]::IsWindowVisible($b) }
    for ($i = 0; $i -lt 8 -and -not [Drv098f]::IsWindowVisible($b); $i++) { [void][Drv098f]::Send($tab[0], 0x1330, $i, 0, 3000); Start-Sleep -Milliseconds 200 } # TCM_SETCURFOCUS
    return [Drv098f]::IsWindowVisible($b)
}
function Page-ButtonLayout([IntPtr]$W) {
    $wr = New-Object Drv098f+RECT; [void][Drv098f]::GetWindowRect($W, [ref]$wr)
    $bad = @(); $seen = @()
    foreach ($id in 110..114) {
        $b = Kid-ById $W $id
        if ($b -eq [IntPtr]::Zero) { continue }
        $seen += $id
        if (-not [Drv098f]::IsWindowVisible($b)) { $bad += "$id hidden"; continue }
        $r = New-Object Drv098f+RECT; [void][Drv098f]::GetWindowRect($b, [ref]$r)
        if ($r.Left -lt $wr.Left -or $r.Top -lt $wr.Top -or $r.Right -gt $wr.Right -or $r.Bottom -gt $wr.Bottom) { $bad += "$id outside" }
        foreach ($c in [Drv098f]::Kids($W)) {
            if ($c -eq $b -or -not [Drv098f]::IsWindowVisible($c) -or [Drv098f]::Cls($c) -eq 'SysTabControl32') { continue }
            $o = New-Object Drv098f+RECT; [void][Drv098f]::GetWindowRect($c, [ref]$o)
            $inside = $o.Left -le $r.Left -and $o.Top -le $r.Top -and $o.Right -ge $r.Right -and $o.Bottom -ge $r.Bottom
            if (-not $inside -and $o.Left -lt $r.Right -and $r.Left -lt $o.Right -and $o.Top -lt $r.Bottom -and $r.Top -lt $o.Bottom) { $bad += ("{0} overlaps id {1} '{2}'" -f $id, [Drv098f]::GetDlgCtrlID($c), ([Drv098f]::Txt($c) -replace '&', '')) }
        }
    }
    return [pscustomobject]@{ Ids = $seen; Bad = $bad }
}

function Open-SignInDialog([int]$Id, [IntPtr]$Frame) {
    $known = Get-Tops $Id
    Post-Cmd $Frame (Cid 'CM_SIGNIN')
    $w = Wait-NewWin $Id $known 10
    if ($w -eq [IntPtr]::Zero) { return $null }
    Start-Sleep -Milliseconds 600
    $e = @(Edits $w)
    $details = if ($e.Count) { [Drv098f]::GetText($e[0], 3000) } else { '' }
    return [pscustomobject]@{ Hwnd = $w; Details = $details }
}

$regFile = Join-Path $env:TEMP ('tcsi457_reg_' + [Guid]::NewGuid().ToString('N') + '.reg')
$existed = Backup-Reg $regFile
$oldEnv = @{}
foreach ($k in @('GIT_ASKPASS', 'SSH_ASKPASS', 'TC_GITCLIENT_ASKPASS', 'GIT_CONFIG_GLOBAL', 'GIT_CONFIG_NOSYSTEM', 'GCM_INTERACTIVE')) { $oldEnv[$k] = [Environment]::GetEnvironmentVariable($k, 'Process') }
$storeExisted = Test-Path -LiteralPath $StoreFile
$storeHash = $null
try {
    if (Test-Path -LiteralPath $FxRoot) { cmd.exe /c "rmdir /s /q `"$FxRoot`"" | Out-Null }
    [void][IO.Directory]::CreateDirectory($FxRoot + '\srv')
    if ($storeExisted) { $storeHash = (Get-Sha256 $StoreFile); Move-Item -LiteralPath $StoreFile -Destination $StoreAside }
    Out ("user store: existed={0} (moved aside for the run)" -f $storeExisted)
    foreach ($k in @('GIT_ASKPASS', 'SSH_ASKPASS', 'TC_GITCLIENT_ASKPASS', 'GCM_INTERACTIVE')) { [Environment]::SetEnvironmentVariable($k, $null, 'Process') }
    [IO.File]::WriteAllText($GlobalCfg, "[user]`n`tname = Fixture User`n`temail = fixture@example.invalid`n[init]`n`tdefaultBranch = main`n[pull]`n`trebase = false`n[protocol `"file`"]`n`tallow = always`n", $Enc)
    $env:GIT_CONFIG_GLOBAL = $GlobalCfg
    $env:GIT_CONFIG_NOSYSTEM = '1'
    # fixture: bare (served), work (origin = the server), other (pushes upstream commits by file)
    [void](G $FxRoot @('init', '-q', '--bare', $Bare))
    [void](G $FxRoot @('init', '-q', $Work))
    [IO.File]::WriteAllText("$Work\a.txt", "a`n", $Enc)
    [void](G $Work @('add', '-A')); [void](G $Work @('commit', '-q', '-m', 'one'))
    [void](G $Work @('push', '-q', $Bare, 'main'))
    [void](G $Work @('remote', 'add', 'origin', $Url))
    [void](G $Work @('update-ref', 'refs/remotes/origin/main', 'HEAD'))
    [void](G $Work @('config', 'branch.main.remote', 'origin')); [void](G $Work @('config', 'branch.main.merge', 'refs/heads/main'))
    [void](G $FxRoot @('clone', '-q', $Bare, $Other))
    Start-Srv $Pw1
    Out ("server: port {0}, askpass program present={1}" -f $Port, (Test-Path -LiteralPath $Askpass))
    Set-Config

    # ======== Q2: a background fetch never asks ========================================================
    if ($SkipBackground) { Row 'Q2' 'background' 'NOT DRIVEN' '-SkipBackground' }
    else {
        Set-GcOpt @{ RestoreTabs = 0; BackgroundFetch = 1; BackgroundFetchMinutes = 1; ConfirmHarmless = 0; CredentialMode = 0 }
        New-Upstream 'bg'
        $d0 = SrvCount 'denied'
        $r = Open-Program $Work; $id = $r[0]; $frame = $r[1]
        $sawDialog = $false
        [void](Wait-Until { if (@(SignInWins $id).Count) { $script:sawDialog = $true }; (SrvCount 'denied') -gt $d0 } 90)
        $denied = (SrvCount 'denied') - $d0
        $sw = [Diagnostics.Stopwatch]::StartNew(); while ($sw.Elapsed.TotalSeconds -lt 8) { if (@(SignInWins $id).Count) { $sawDialog = $true }; Start-Sleep -Milliseconds 200 }
        # (review 457 #10: the band names the background fetch's sign-in failure - read on the shot)
        Out ("Q2 band: " + (Snap $frame 'q2_band'))
        $log = Read-LogAll $id $frame
        $hits = Internal-Hits $log.Text
        $bgSeen = $log.Text -match 'fetch --all --quiet'
        Row 'Q2' 'background' (V ($denied -gt 0 -and -not $sawDialog -and $hits -eq 0 -and $bgSeen)) ("server denied {0} request(s) of the background fetch; dialog={1}; command log {2} entries (the background fetch in it={3}), internal-program lines in commands and outputs {4}; still behind={5}" -f $denied, $sawDialog, $log.Count, $bgSeen, $hits, (Behind))
        Close-Program $id
    }

    # ======== program run 2: Git's own setup, no helper ================================================
    Set-GcOpt @{ RestoreTabs = 0; BackgroundFetch = 0; ConfirmHarmless = 0; CredentialMode = 0 }
    $r = Open-Program $Work; $id = $r[0]; $frame = $r[1]

    # ---- Q4: cancel -------------------------------------------------------------------------------------
    New-Upstream 'q4'
    Start-Pull $id $frame
    $w = Wait-SignIn $id 20
    $desc = if ($w -ne [IntPtr]::Zero) { WinDesc $w } else { '<no dialog>' }
    $sw = [Diagnostics.Stopwatch]::StartNew()
    if ($w -ne [IntPtr]::Zero) { Press $w 2 }
    [void](Wait-Until { $fv = Failure-View $frame; $fv -and $fv.Note -like '*cancelled*' } 10)
    $ms = $sw.ElapsedMilliseconds
    $fv = Failure-View $frame
    $ok = $w -ne [IntPtr]::Zero -and $fv -and $fv.Note -eq 'The sign-in was cancelled.' -and $ms -lt 2000 -and (Internal-Hits ($fv.Note + $fv.Output)) -eq 0
    Row 'Q4' 'cancel' (V $ok) ("dialog: {0}; note '{1}' after {2} ms; internal lines {3}" -f (Tail $desc 260), $(if ($fv) { $fv.Note } else { '-' }), $ms, $(if ($fv) { Internal-Hits ($fv.Note + $fv.Output) } else { '-' }))
    Close-Failure $frame; Idle $frame

    # ---- Q3: the question answered ---------------------------------------------------------------------
    $d0 = SrvCount 'denied'; $o0 = SrvCount 'ok'
    Start-Pull $id $frame
    $w = Wait-SignIn $id 20
    $desc = ''; $named = $false
    if ($w -ne [IntPtr]::Zero) {
        $desc = WinDesc $w
        $named = $desc -like '*probeuser*' -and $desc -like '*127.0.0.1:18457*'
        $e = @(Edits $w); if ($e.Count) { [void][Drv098f]::SetText($e[$e.Count - 1], $Pw1, 5000) }
        Press $w 1
    }
    Idle $frame 30
    $fv = Failure-View $frame
    $okRun = -not (Behind)
    Row 'Q3' 'prompt' (V ($named -and $okRun -and ((SrvCount 'denied') - $d0) -ge 1 -and ((SrvCount 'ok') - $o0) -ge 1)) ("dialog names host and user={0} ({1}); pulled={2}; server: denied +{3}, ok +{4}; failure view: {5}" -f $named, (Tail $desc 200), $okRun, ((SrvCount 'denied') - $d0), ((SrvCount 'ok') - $o0), $(if ($fv) { $fv.Heading } else { 'none' }))
    Out ("store after Q3 (not remembered): " + (Store-Desc))
    Close-Failure $frame

    # ---- Q5: remember ----------------------------------------------------------------------------------
    New-Upstream 'q5'
    Start-Pull $id $frame
    $w = Wait-SignIn $id 20
    if ($w -ne [IntPtr]::Zero) { $e = @(Edits $w); if ($e.Count) { [void][Drv098f]::SetText($e[$e.Count - 1], $Pw1, 5000) }; Check $w; Press $w 1 }
    Idle $frame 30
    $after1 = Store-Desc; $plain = Store-HasPlain
    New-Upstream 'q5b'
    $d0 = SrvCount 'denied'
    Start-Pull $id $frame
    $w2 = Wait-SignIn $id 8
    if ($w2 -ne [IntPtr]::Zero) { Press $w2 2 }
    Idle $frame 30
    $asked2 = $w2 -ne [IntPtr]::Zero
    Row 'Q5' 'remember' (V ($w -ne [IntPtr]::Zero -and $after1 -like '1 record(s): http://127.0.0.1:18457 probeuser refused=0 secret=PW1' -and -not $plain -and -not $asked2 -and -not (Behind))) ("store: {0}; test secret readable in the file (UTF-8/UTF-16)={1}; next pull asked={2}, pulled={3}" -f $after1, $plain, $asked2, (-not (Behind)))
    Close-Failure $frame

    # ---- Q9: a foreign client on the channel (outside the job, a wrong token) ---------------------------
    $pipes = @([IO.Directory]::GetFiles('\\.\pipe\') | Where-Object { $_ -like ("*TandemGitClient-{0}-*" -f $id) })
    if (-not $pipes.Count -or -not (Test-Path -LiteralPath $Askpass)) { Row 'Q9' 'foreign' 'FAIL' ("no channel pipe of pid {0} ({1} pipes) or no askpass program" -f $id, $pipes.Count) }
    else {
        $bad = -join (1..64 | ForEach-Object { '0123456789abcdef'[(Get-Random -Maximum 16)] })
        $known = Get-Tops $id
        $env:TC_GITCLIENT_ASKPASS = $pipes[0] + '|' + $bad
        $psi = New-Object Diagnostics.ProcessStartInfo($Askpass, '"Password for ''http://probeuser@127.0.0.1:18457'': "'); $psi.UseShellExecute = $false; $psi.RedirectStandardOutput = $true
        $p = [Diagnostics.Process]::Start($psi); $out1 = $p.StandardOutput.ReadToEnd(); [void]$p.WaitForExit(15000); $c1 = $p.ExitCode
        $psi = New-Object Diagnostics.ProcessStartInfo($Askpass, 'credential get'); $psi.UseShellExecute = $false; $psi.RedirectStandardOutput = $true; $psi.RedirectStandardInput = $true
        $p = [Diagnostics.Process]::Start($psi); $p.StandardInput.Write("protocol=http`nhost=127.0.0.1:18457`nusername=probeuser`n`n"); $p.StandardInput.Close()
        $out2 = $p.StandardOutput.ReadToEnd(); [void]$p.WaitForExit(15000); $c2 = $p.ExitCode
        $env:TC_GITCLIENT_ASKPASS = $null
        $sw = [Diagnostics.Stopwatch]::StartNew(); $dlg = 0
        while ($sw.Elapsed.TotalSeconds -lt 3) { $dlg = @(Get-Tops $id | Where-Object { $known -notcontains $_ -and [Drv098f]::IsWindowVisible($_) }).Count; if ($dlg) { break }; Start-Sleep -Milliseconds 200 }
        $leak = $out2.Contains($Pw1) -or $out1.Contains($Pw1)
        Row 'Q9' 'foreign' (V ($out1.Length -eq 0 -and $c1 -ne 0 -and -not $leak -and $out2 -notmatch 'password=' -and $dlg -eq 0)) ("askpass mode: exit {0}, output {1} bytes; helper get: exit {2}, output {3} bytes, a password in it={4}; new windows {5}" -f $c1, $out1.Length, $c2, $out2.Length, $leak, $dlg)
    }

    # ---- Q6: the server's password changed --------------------------------------------------------------
    Start-Srv $Pw2
    New-Upstream 'q6'
    Start-Pull $id $frame
    $w = Wait-SignIn $id 8
    $askedFirst = $w -ne [IntPtr]::Zero
    if ($askedFirst) { Press $w 2 }
    Idle $frame 30
    $fv = Failure-View $frame
    $afterRef = Store-Desc
    $failText = if ($fv) { $fv.Note } else { '-' }
    Close-Failure $frame
    Start-Pull $id $frame
    $w = Wait-SignIn $id 20
    $warn = ''
    if ($w -ne [IntPtr]::Zero) { $warn = AllText $w; $e = @(Edits $w); if ($e.Count) { [void][Drv098f]::SetText($e[$e.Count - 1], $Pw2, 5000) }; Check $w; Press $w 1 }
    Idle $frame 30
    $afterNew = Store-Desc
    $ok = -not $askedFirst -and $failText -like '*refused*' -and $fv.SignIn -and $afterRef -like '*refused=1 secret=PW1' -and $warn -like '*refused*' -and $afterNew -like '1 record(s):*refused=0 secret=PW2' -and -not (Behind)
    Row 'Q6' 'refused' (V $ok) ("stored password tried first, asked={0}; failure note '{1}', Sign In button={2}; store then: {3}; next question warns={4}; store after: {5}; pulled={6}" -f $askedFirst, (Tail $failText 200), $(if ($fv) { $fv.SignIn } else { '-' }), $afterRef, ($warn -like '*refused*'), $afterNew, (-not (Behind)))
    Close-Failure $frame

    # ---- Q7: what the Sign-In dialog says about Git's helpers --------------------------------------------
    $cases = [ordered]@{
        'none'          = { }
        'global wincred' = { [void](G $Work @('config', '--global', 'credential.helper', 'wincred')) }
        'local store'   = { [void](G $Work @('config', '--local', 'credential.helper', ('store --file ' + ($HelperFile -replace '\\', '/')))) }
        'global manager' = { [void](G $Work @('config', '--global', 'credential.helper', 'manager')) }
    }
    $q7 = 0; $q7n = 0
    foreach ($name in $cases.Keys) {
        & cmd.exe /c "git config --global --unset-all credential.helper >nul 2>&1"
        & cmd.exe /c "git -C `"$Work`" config --local --unset-all credential.helper >nul 2>&1"
        & $cases[$name]
        $d = Open-SignInDialog $id $frame
        $q7n++
        if ($null -eq $d) { Row 'Q7' $name 'FAIL' 'no Sign-In dialog'; continue }
        $t = $d.Details -replace "`r?`n", ' / '
        $want = switch ($name) { 'none' { 'keeps no passwords' } 'global wincred' { 'Windows Credential Manager (wincred) - from your configuration' } 'local store' { 'plain-text file*gitstore.txt*this repository*' } 'global manager' { 'Git Credential Manager - from your configuration' } }
        $pass = $t -like "*$want*"
        if ($pass) { $q7++ }
        Row 'Q7' $name (V $pass) (Tail (Secretless $t) 400)
        Press $d.Hwnd 1
    }
    & cmd.exe /c "git config --global --unset-all credential.helper >nul 2>&1"
    & cmd.exe /c "git -C `"$Work`" config --local --unset-all credential.helper >nul 2>&1"

    # ---- Q8: Enter Password / Remove through Git's helper (store --file) -----------------------------------
    [void](G $Work @('config', '--local', 'credential.helper', ('store --file ' + ($HelperFile -replace '\\', '/'))))
    $d = Open-SignInDialog $id $frame
    if ($null -eq $d) { Row 'Q8' 'enter' 'FAIL' 'no Sign-In dialog' }
    else {
        $known = Get-Tops $id
        Post-Cmd $d.Hwnd 101
        $e = Wait-NewWin $id $known 8
        $edesc = if ($e -ne [IntPtr]::Zero) { WinDesc $e } else { '<none>' }
        if ($e -ne [IntPtr]::Zero) { $ed = @(Edits $e); if ($ed.Count -ge 2) { [void][Drv098f]::SetText($ed[1], $Pw2, 5000) }; Press $e 1 }
        Start-Sleep -Milliseconds 2500
        $file1 = if (Test-Path -LiteralPath $HelperFile) { [IO.File]::ReadAllText($HelperFile) } else { '' }
        $has = $file1.Contains("http://probeuser:$Pw2@127.0.0.1%3a18457")
        $det = [Drv098f]::GetText((@(Edits $d.Hwnd))[0], 3000) -replace "`r?`n", ' / '
        Row 'Q8' 'enter' (V $has) ("form: {0}; helper file holds the entry={1}; details now: {2}" -f (Tail $edesc 200), $has, (Tail (Secretless $det) 300))
        $known = Get-Tops $id
        Post-Cmd $d.Hwnd 102
        $c = Wait-NewWin $id $known 8
        $cdesc = if ($c -ne [IntPtr]::Zero) { WinDesc $c } else { '<none>' }
        if ($c -ne [IntPtr]::Zero) { Press $c 1 }
        Start-Sleep -Milliseconds 2500
        $file2 = if (Test-Path -LiteralPath $HelperFile) { [IO.File]::ReadAllText($HelperFile) } else { '' }
        Row 'Q8' 'remove' (V (-not $file2.Contains($Pw2) -and $c -ne [IntPtr]::Zero)) ("confirmation: {0}; helper file after: {1} bytes, entry left={2}" -f (Tail $cdesc 200), $file2.Length, $file2.Contains($Pw2))
        Press $d.Hwnd 1
    }
    & cmd.exe /c "git -C `"$Work`" config --local --unset-all credential.helper >nul 2>&1"
    $log = Read-LogAll $id $frame
    $logText = $log.Text
    $credRuns = ([regex]::Matches($logText, 'credential (approve|reject|fill)')).Count
    Row 'LOG' 'command log' (V ($log.Count -gt 5 -and (Internal-Hits $logText) -eq 0 -and -not $logText.Contains($Pw1) -and -not $logText.Contains($Pw2))) ("{0} entries, commands and outputs read; internal-program lines {1}; a test secret in it={2}; credential command mentions: {3}" -f $log.Count, (Internal-Hits $logText), ($logText.Contains($Pw1) -or $logText.Contains($Pw2)), $credRuns)
    Close-Program $id

    # ======== program run 3: the store mode, then an unreadable store ===================================
    Set-GcOpt @{ RestoreTabs = 0; BackgroundFetch = 0; ConfirmHarmless = 0; CredentialMode = 1 }
    [void](G $Work @('config', '--global', 'credential.helper', 'wincred'))
    $r = Open-Program $Work; $id = $r[0]; $frame = $r[1]
    $d = Open-SignInDialog $id $frame
    if ($null -eq $d) { Row 'Q7' 'store mode' 'FAIL' 'no Sign-In dialog' }
    else {
        $t = $d.Details -replace "`r?`n", ' / '
        $pass = $t -like "*the Git Client's store - added by the Git Client*" -and $t -like '*Stored for*yes - the Git Client*' -and $t -notlike '*Windows Credential Manager*'
        Row 'Q7' 'store mode' (V $pass) (Tail (Secretless $t) 400)
        if ($pass) { $q7++ }; $q7n++
        Press $d.Hwnd 1
    }
    Out ("Q7 summary: {0} of {1} configurations described" -f $q7, $q7n)
    # a pull in the store mode uses the stored password (wincred of the global configuration is not used)
    New-Upstream 'q7s'
    Start-Pull $id $frame
    $w = Wait-SignIn $id 8
    if ($w -ne [IntPtr]::Zero) { Press $w 2 }
    Idle $frame 30
    Row 'Q7' 'store mode pull' (V ($w -eq [IntPtr]::Zero -and -not (Behind))) ("asked={0}; pulled={1}" -f ($w -ne [IntPtr]::Zero), (-not (Behind)))
    Close-Failure $frame
    & cmd.exe /c "git config --global --unset-all credential.helper >nul 2>&1"

    # ---- Q11: an entry with a path (credential.useHttpPath) is deleted on the Passwords page -------------
    # (review 457 #3: the page dropped the path - Delete said OK and the entry stayed). Two entries of
    # the same server and user, one with path=x.git; a last use far above 2^32 (the page's date of it
    # once failed a run-time check of the debug build)
    $hostQ11 = "127.0.0.1:$Port"
    $plain = "version=1`n`nprotocol=http`nhost=$hostQ11`npath=x.git`nusername=probeuser`nsecret=$Pw1`ncreated=133800000000000000`nlastused=133800000000000000`nrefused=0`n" +
             "`nprotocol=http`nhost=$hostQ11`nusername=probeuser`nsecret=$Pw2`ncreated=133800000000000000`nlastused=133800000000000000`nrefused=0`n"
    $ent = [Text.Encoding]::Unicode.GetBytes('Tandem Commander Git Client credentials 1')
    $blob = [Security.Cryptography.ProtectedData]::Protect($Enc.GetBytes($plain), $ent, 'CurrentUser')
    [IO.File]::WriteAllBytes($StoreFile, [byte[]]([Text.Encoding]::ASCII.GetBytes("TCGITCRED 1`r`n") + $blob))
    $known = Get-Tops $id
    Post-Cmd $frame (Cid 'CM_OPTIONS')
    $o1 = Wait-NewWin $id $known 8
    if ($o1 -eq [IntPtr]::Zero) { Row 'Q11' 'path entry' 'FAIL' 'no Options window' }
    else {
        Start-Sleep -Milliseconds 600
        $lb = [IntPtr]::Zero; $items = @()
        foreach ($c in [Drv098f]::Kids($o1)) {
            if ([Drv098f]::Cls($c) -ne 'ListBox') { continue }
            $it = @([Tc449]::ListItems($c) | ForEach-Object { $_ })
            if (($it -join "`n") -like "*$hostQ11*") { $lb = $c; $items = $it; break }
        }
        $shown = Show-PasswordsPage $o1
        $lay = Page-ButtonLayout $o1
        Row 'LAYOUT' 'Passwords page buttons' (V ($shown -and ($lay.Ids -join ',') -eq '110,111,112,113' -and $lay.Bad.Count -eq 0)) ("page shown={0}; buttons {1} (Start a New Store only for an unreadable store); problems: {2}" -f $shown, ($lay.Ids -join ','), ($(if ($lay.Bad.Count) { $lay.Bad -join '; ' } else { 'none' })))
        $pathRow = -1
        for ($i = 0; $i -lt $items.Count; $i++) { if ($items[$i] -like '*/x.git*') { $pathRow = $i } }
        if ($pathRow -ge 0) {
            [void][Drv098f]::Send($lb, 0x0186, $pathRow, 0, 5000) # LB_SETCURSEL
            Post-Cmd $o1 112                                    # Delete
            Start-Sleep -Milliseconds 400
        }
        Press $o1 1
        Start-Sleep -Milliseconds 800
        $after = Store-Read
        $gone = ($after -is [string]) -and $after -ne 'BAD' -and -not ($after -like '*path=x.git*') -and ($after -like "*secret=$Pw2*") -and -not ($after -like "*secret=$Pw1*")
        Row 'Q11' 'path entry' (V ($pathRow -ge 0 -and $items.Count -eq 2 -and $gone)) ("page rows {0} (the path shown: {1}); after Delete + OK: the path entry gone and the other kept={2}; store now: {3}" -f $items.Count, ($pathRow -ge 0), $gone, (Store-Desc))
    }

    # ---- Q12: a newer copy left beside the store (refute-first round 3, S1) ---------------------------------
    # a write that ended between writing its copy and replacing the store: the copy (newer than the
    # store) becomes the store at the next use - before, it was kept by the next write and deleted by
    # the one after it, its records never in the store
    function Write-StoreFile([string]$File, [string]$Plain) {
        $ent = [Text.Encoding]::Unicode.GetBytes('Tandem Commander Git Client credentials 1')
        $blob = [Security.Cryptography.ProtectedData]::Protect($Enc.GetBytes($Plain), $ent, 'CurrentUser')
        [IO.File]::WriteAllBytes($File, [byte[]]([Text.Encoding]::ASCII.GetBytes("TCGITCRED 1`r`n") + $blob))
    }
    $hostQ12 = "127.0.0.1:$Port"
    Write-StoreFile $StoreFile ("version=1`n`nprotocol=http`nhost=$hostQ12`nusername=olduser`nsecret=$Pw1`ncreated=133800000000000000`nlastused=133800000000000000`nrefused=0`n")
    [IO.File]::SetLastWriteTimeUtc($StoreFile, [DateTime]::UtcNow.AddMinutes(-10))
    $copy = $StoreFile + '.new-00112233aabbccdd'
    Write-StoreFile $copy ("version=1`n`nprotocol=http`nhost=$hostQ12`nusername=newuser`nsecret=$Pw2`ncreated=133800000000000000`nlastused=133800000000000000`nrefused=0`n")
    [IO.File]::SetLastWriteTimeUtc($copy, [DateTime]::UtcNow.AddMinutes(-5))
    $known = Get-Tops $id
    Post-Cmd $frame (Cid 'CM_OPTIONS')
    $o2 = Wait-NewWin $id $known 8
    if ($o2 -eq [IntPtr]::Zero) { Row 'Q12' 'newer copy' 'FAIL' 'no Options window' }
    else {
        Start-Sleep -Milliseconds 600
        $q12Items = @()
        foreach ($c in [Drv098f]::Kids($o2)) { if ([Drv098f]::Cls($c) -eq 'ListBox') { $it = @([Tc449]::ListItems($c) | ForEach-Object { $_ }); if (($it -join "`n") -like "*$hostQ12*") { $q12Items = $it } } }
        $pageNew = ($q12Items -join "`n") -like '*newuser*' -and -not (($q12Items -join "`n") -like '*olduser*')
        $storeNow = Store-Desc
        $copyGone = -not (Test-Path -LiteralPath $copy)
        Press $o2 2
        Start-Sleep -Milliseconds 400
        Row 'Q12' 'newer copy' (V ($pageNew -and $copyGone -and $storeNow -like '*newuser*secret=PW2*' -and $storeNow -like '1 record*')) ("page shows the copy's entry only={0} ({1}); the copy became the store={2}; store now: {3}" -f $pageNew, ($q12Items -join ' / '), $copyGone, $storeNow)
    }
    Get-ChildItem -LiteralPath $StoreDir -Filter 'credentials.dat.new-*' -ErrorAction SilentlyContinue | Remove-Item -Force

    # ---- Q10: an unreadable store -------------------------------------------------------------------------
    # negative control first (review fixes of 457: the old check matched the page's DPAPI text, which
    # said "cannot be read" whatever the store held): with a readable store the report is absent
    $unreadableText = '*The store file cannot be opened*'
    $known = Get-Tops $id
    Post-Cmd $frame (Cid 'CM_OPTIONS')
    $o0 = Wait-NewWin $id $known 8
    $controlClean = $false
    if ($o0 -ne [IntPtr]::Zero) {
        Start-Sleep -Milliseconds 600
        $controlClean = -not ((AllText $o0) -like $unreadableText)
        Press $o0 2
        Start-Sleep -Milliseconds 400
    }
    $junk = [byte[]](1..200 | ForEach-Object { Get-Random -Maximum 256 })
    [IO.File]::WriteAllBytes($StoreFile, [byte[]]([Text.Encoding]::ASCII.GetBytes("TCGITCRED 1`r`n") + $junk))
    $h0 = (Get-Sha256 $StoreFile)
    $known = Get-Tops $id
    Post-Cmd $frame (Cid 'CM_OPTIONS')
    $o = Wait-NewWin $id $known 8
    if ($o -eq [IntPtr]::Zero) { Row 'Q10' 'unreadable' 'FAIL' 'no Options window' }
    else {
        Start-Sleep -Milliseconds 600
        $all = AllText $o
        $reports = $all -like $unreadableText
        $shown = Show-PasswordsPage $o
        $lay = Page-ButtonLayout $o
        Row 'LAYOUT' 'unreadable store buttons' (V ($shown -and ($lay.Ids -join ',') -eq '110,111,112,113,114' -and $lay.Bad.Count -eq 0)) ("page shown={0}; buttons {1}; problems: {2}" -f $shown, ($lay.Ids -join ','), ($(if ($lay.Bad.Count) { $lay.Bad -join '; ' } else { 'none' })))
        $h1 = (Get-Sha256 $StoreFile)
        $known2 = Get-Tops $id
        Post-Cmd $o 114
        $c = Wait-NewWin $id $known2 6
        $cdesc = if ($c -ne [IntPtr]::Zero) { WinDesc $c } else { '<none>' }
        if ($c -ne [IntPtr]::Zero) { Press $c 1 }
        Start-Sleep -Milliseconds 400
        Press $o 1
        Start-Sleep -Milliseconds 1000
        $aside = @(Get-ChildItem -LiteralPath $StoreDir -Filter 'credentials.dat.unreadable-*' -ErrorAction SilentlyContinue)
        $asideSame = $aside.Count -eq 1 -and (Get-Sha256 $aside[0].FullName) -eq $h0
        Row 'Q10' 'unreadable' (V ($controlClean -and $reports -and $h1 -eq $h0 -and $asideSame)) ("readable store: no report={5}; the page reports it={0}; file unchanged while open={1}; Start a new store asked: {2}; set aside with the same bytes={3}; store now: {4}" -f $reports, ($h1 -eq $h0), (Tail $cdesc 160), $asideSame, (Store-Desc), $controlClean)
        foreach ($a in $aside) { Remove-Item -LiteralPath $a.FullName -Force }
    }

    # ---- Q13: an unreadable store with a newer readable copy beside it (refute-first round 5, N2) ----
    # the store is never replaced while it does not read (it is kept as it is, PRIVACY.md); Start a
    # New Store sets it aside and the copy's entries become the store
    $junk = [byte[]](1..200 | ForEach-Object { Get-Random -Maximum 256 })
    [IO.File]::WriteAllBytes($StoreFile, [byte[]]([Text.Encoding]::ASCII.GetBytes("TCGITCRED 1`r`n") + $junk))
    [IO.File]::SetLastWriteTimeUtc($StoreFile, [DateTime]::UtcNow.AddMinutes(-10))
    $h13 = (Get-Sha256 $StoreFile)
    $copy13 = $StoreFile + '.new-0011223344556677'
    Write-StoreFile $copy13 ("version=1`n`nprotocol=http`nhost=127.0.0.1:$Port`nusername=copyuser`nsecret=$Pw2`ncreated=133800000000000000`nlastused=133800000000000000`nrefused=0`n")
    [IO.File]::SetLastWriteTimeUtc($copy13, [DateTime]::UtcNow.AddMinutes(-5))
    $known = Get-Tops $id
    Post-Cmd $frame (Cid 'CM_OPTIONS')
    $o3 = Wait-NewWin $id $known 8
    if ($o3 -eq [IntPtr]::Zero) { Row 'Q13' 'unreadable + copy' 'FAIL' 'no Options window' }
    else {
        Start-Sleep -Milliseconds 600
        $rep13 = (AllText $o3) -like $unreadableText
        $kept13 = (Test-Path -LiteralPath $StoreFile) -and (Get-Sha256 $StoreFile) -eq $h13 -and (Test-Path -LiteralPath $copy13)
        [void](Show-PasswordsPage $o3)
        $known2 = Get-Tops $id
        Post-Cmd $o3 114
        $c13 = Wait-NewWin $id $known2 6
        if ($c13 -ne [IntPtr]::Zero) { Press $c13 1 }
        Start-Sleep -Milliseconds 600
        # (Start a New Store is done at OK - Cancel leaves the file as it is - so the page lists
        # nothing until then; the copy's entries become the store at OK)
        $q13Listed = $false
        foreach ($c in [Drv098f]::Kids($o3)) { if ([Drv098f]::Cls($c) -eq 'ListBox') { $it = @([Tc449]::ListItems($c) | ForEach-Object { $_ }); if (($it -join "`n") -like "*copyuser*") { $q13Listed = $true } } }
        $kept13b = (Get-Sha256 $StoreFile) -eq $h13
        Press $o3 1
        Start-Sleep -Milliseconds 1000
        $aside13 = @(Get-ChildItem -LiteralPath $StoreDir -Filter 'credentials.dat.unreadable-*' -ErrorAction SilentlyContinue)
        $asideOk = $aside13.Count -eq 1 -and (Get-Sha256 $aside13[0].FullName) -eq $h13
        $store13 = Store-Desc
        Row 'Q13' 'unreadable + copy' (V ($rep13 -and $kept13 -and $c13 -ne [IntPtr]::Zero -and -not $q13Listed -and $kept13b -and $asideOk -and $store13 -like '1 record*copyuser*secret=PW2*' -and -not (Test-Path -LiteralPath $copy13))) ("the page reports the unreadable store={0}; store and copy kept while open={1}; after Start a New Store, before OK: nothing listed and the file unchanged={2}; set aside with the same bytes={3}; store now: {4}; copy gone={5}" -f $rep13, $kept13, ((-not $q13Listed) -and $kept13b), $asideOk, $store13, (-not (Test-Path -LiteralPath $copy13)))
        foreach ($a in $aside13) { Remove-Item -LiteralPath $a.FullName -Force }
    }
    Get-ChildItem -LiteralPath $StoreDir -Filter 'credentials.dat.new-*' -ErrorAction SilentlyContinue | Remove-Item -Force
    Close-Program $id
}
catch { Out ("PROBE ERROR: " + (Secretless $_.Exception.Message) + ' @ ' + $_.InvocationInfo.PositionMessage) }
finally {
    foreach ($p in $Started) { if (Test-Alive $p) { Kill-Mine $p } }
    Stop-Srv
    foreach ($k in $oldEnv.Keys) { [Environment]::SetEnvironmentVariable($k, $oldEnv[$k], 'Process') }
    # the user's store back, byte for byte
    if (Test-Path -LiteralPath $StoreFile) { Remove-Item -LiteralPath $StoreFile -Force }
    Get-ChildItem -LiteralPath $StoreDir -Filter 'credentials.dat.unreadable-*' -ErrorAction SilentlyContinue | Where-Object { $_.LastWriteTime -gt (Get-Date).AddHours(-2) } | Remove-Item -Force
    if ($storeExisted) { Move-Item -LiteralPath $StoreAside -Destination $StoreFile; Out ("user store: restored, identical={0}" -f ((Get-Sha256 $StoreFile) -eq $storeHash)) }
    else { Out ("user store: none before, none after={0}" -f (-not (Test-Path -LiteralPath $StoreFile))) }
    [void](Restore-Reg $regFile $existed)
    Remove-Item -LiteralPath $regFile -Force -ErrorAction SilentlyContinue
    $f = @($script:Rows | Where-Object { $_.Verdict -eq 'FAIL' }).Count
    Out ("ROWS: {0}, FAIL {1}" -f $script:Rows.Count, $f)
}

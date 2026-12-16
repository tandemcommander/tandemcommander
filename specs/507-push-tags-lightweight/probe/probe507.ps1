<#
.SYNOPSIS
    Feature 507 probe: the Git Client's Push with the tags option pushes every tag of the branch the
    remote does not have (lightweight and annotated), names them, and reports a tag the remote refuses.

.DESCRIPTION
    MUST run through tools\run_on_hidden_desktop.ps1 (fix_probe_lib.ps1 refuses the user's desktop).
    Fixture C:\tc507_probe (plain git, no network): a bare remote 'remote.git', the window's clone
    'work', a colleague's clone 'other'. GIT_CONFIG_GLOBAL = a fixture file, GIT_CONFIG_NOSYSTEM=1.
    The program's registry key is backed up first and restored at the end (export hashes compared);
    the saved tabs and the Git path are set aside (Set-GcProbeEnv, 466). A tandemcommander.exe that
    this probe did not start is watched for during the whole run: when one appears the probe stops at
    once and leaves the key alone (the backup file is named in the result).

    Rows (quickstart.md):
      T5 the checkbox's text and default
      T1 up-to-date branch: a lightweight and an annotated tag pushed, a tag of another branch not,
         the window stays and names them
      T2 a new commit with a lightweight tag: branch and tag pushed
      T3 the remote has 'clash' elsewhere: the push fails naming it, 'clash' unchanged on the
         remote, the other new tag pushed and named, no Pull / Force Push question
      T4 every tag already there: a clean success closes its window
      T6 force push (option on) with the box: the branch replaced under its lease, a new lightweight
         tag pushed
    Pure ASCII. Exit code = FAIL rows.
#>
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$Exe,
    [string]$Tag = ''
)
$ErrorActionPreference = 'Stop'
$Exe = (Resolve-Path -LiteralPath $Exe).Path
$ExeDir = Split-Path -Parent $Exe
function Foreign-Tc {
    # a tandemcommander.exe this probe did not start (the maintainer's own copy)
    return @(Get-Process tandemcommander -ErrorAction SilentlyContinue | Where-Object { $Started -notcontains $_.Id })
}
if (@(Get-Process tandemcommander -ErrorAction SilentlyContinue).Count) { Write-Output 'REFUSED: tandemcommander.exe already runs (the probe shares its registry key)'; exit 99 }
$Repo = (Resolve-Path (Join-Path $PSScriptRoot '..\..\..')).Path
$Scr = 'C:\tc507_probe'
[void][IO.Directory]::CreateDirectory($Scr)
. (Join-Path $Repo 'specs\098-long-path-overruns\probe\fix_probe_lib.ps1')
$ShotDir = Join-Path $Scr 'shots'
[void][IO.Directory]::CreateDirectory($ShotDir)
. (Join-Path $Repo 'specs\449-git-client-plugin\probe\gc_probe_lib.ps1')
$script:ReportsAtStart = @(Reports)
$ResultFile = Join-Path $PSScriptRoot ('result_' + (Get-Date -Format 'yyyy-MM-dd') + $Tag + '.txt')
function Log([string]$s) { Out $s; Add-Content -LiteralPath $ResultFile -Value $s -Encoding ASCII }
Set-Content -LiteralPath $ResultFile -Value ("probe507 started " + (Get-Date -Format s) + "; exe " + $Exe + "; desktop " + [DeskLib098]::Name()) -Encoding ASCII
$script:Table = New-Object System.Collections.ArrayList
function Rec([string]$Row, [string]$Run, [string]$Verdict, [string]$Facts) {
    Log ('ROW {0,-5} {1,-34} {2,-10} {3}' -f $Row, $Run, $Verdict, $Facts)
    [void]$script:Table.Add([pscustomobject]@{ Row = $Row; Run = $Run; Verdict = $Verdict; Facts = $Facts })
}

if (-not ('P507' -as [type])) {
    Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
public static class P507
{
    [DllImport("user32.dll", SetLastError = true)] static extern IntPtr SendMessageTimeoutW(IntPtr h, uint msg, IntPtr w, IntPtr l, uint flags, uint timeout, out IntPtr result);
    // BM_GETCHECK: 1 checked, 0 not, -1 no answer
    public static long Check(IntPtr b) { IntPtr r; if (SendMessageTimeoutW(b, 0x00F0, IntPtr.Zero, IntPtr.Zero, 0, 3000, out r) == IntPtr.Zero) return -1; return r.ToInt64(); }
}
'@
}

$PwId = @{ Heading = 4510; Sub = 4511; Note = 4516; Output = 4517; BtnClose = 4545 }

# ---- fixture -----------------------------------------------------------------------------------
$FxRoot = $Scr + '\fx'
$Remote = $FxRoot + '\remote.git'
$Work = $FxRoot + '\work'
$Other = $FxRoot + '\other'
$GlobalCfg = $FxRoot + '\global.gitconfig'
$Enc = New-Object Text.UTF8Encoding($false)
function G([string]$Dir, [string[]]$a) {
    $ErrorActionPreference = 'Continue'
    $out = & git.exe -C $Dir @a 2>&1
    if ($LASTEXITCODE -ne 0) { throw ("git " + ($a -join ' ') + " in $Dir failed: " + ($out -join ' ')) }
    return (($out | ForEach-Object { "$_" }) -join "`n")
}
function Rev([string]$Dir, [string]$Ref) { $ErrorActionPreference = 'Continue'; $o = & git.exe -C $Dir rev-parse --verify --quiet $Ref 2>$null; if ($LASTEXITCODE -ne 0) { return '' }; return "$o".Trim() }
# the remote's tags as "name=object" (the tag's own object, not peeled)
function RemoteTags { $ErrorActionPreference = 'Continue'; $o = & git.exe -C $Remote for-each-ref '--format=%(refname:strip=2)=%(objectname)' refs/tags 2>$null; return @($o | ForEach-Object { "$_".Trim() } | Where-Object { $_ }) }
function RemoteHas([string]$T) { return [bool](Rev $Remote "refs/tags/$T") }
$script:Seq = 0
function Commit-In([string]$Dir, [string]$What) {
    $script:Seq++
    [IO.File]::WriteAllText("$Dir\file_$($script:Seq).txt", "$What`n", $Enc)
    G $Dir @('add', '-A') | Out-Null
    G $Dir @('commit', '-q', '-m', $What) | Out-Null
}
function Make-Fixture {
    if (Test-Path -LiteralPath $FxRoot) { Remove-Item -LiteralPath $FxRoot -Recurse -Force }
    [void][IO.Directory]::CreateDirectory($FxRoot)
    $cfg = "[user]`n`tname = Fixture User`n`temail = fixture@example.invalid`n[init]`n`tdefaultBranch = main`n[advice]`n`tdetachedHead = false`n`tnestedTag = false`n"
    [IO.File]::WriteAllText($GlobalCfg, $cfg, $Enc)
    G $FxRoot @('init', '-q', '--bare', $Remote) | Out-Null
    G $FxRoot @('clone', '-q', $Remote, $Work) | Out-Null
    Commit-In $Work 'first'
    Commit-In $Work 'second'
    G $Work @('push', '-q', '-u', 'origin', 'main') | Out-Null
    # a branch of its own with a tag that must never be pushed with main
    G $Work @('branch', 'side') | Out-Null
    G $Work @('checkout', '-q', 'side') | Out-Null
    Commit-In $Work 'side work'
    G $Work @('tag', 'side1') | Out-Null
    G $Work @('checkout', '-q', 'main') | Out-Null
    G $FxRoot @('clone', '-q', $Remote, $Other) | Out-Null
}

# ---- window helpers ----------------------------------------------------------------------------
function Check-Foreign { $f = @(Foreign-Tc); if ($f.Count) { $script:ForeignSeen = $true; throw ('FOREIGN: a tandemcommander.exe this probe did not start runs (pid ' + (($f | ForEach-Object { $_.Id }) -join ',') + ') - stopped, the key is left alone') } }
function Wait-Until([scriptblock]$Cond, [double]$Seconds = 10) {
    $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($sw.Elapsed.TotalSeconds -lt $Seconds) { if (& $Cond) { return $true }; Check-Foreign; Start-Sleep -Milliseconds 100 }
    return [bool](& $Cond)
}
function Busy([IntPtr]$Frame) { return [Tc449]::Prop($Frame, 'TcGit.Busy') -ne 0 }
function Idle([IntPtr]$Frame, [int]$Seconds = 40) { Start-Sleep -Milliseconds 300; [void](Wait-Until { -not (Busy $Frame) } $Seconds); Start-Sleep -Milliseconds 300 }
function GuardWork([IntPtr]$Frame) { $t = [Drv098f]::Txt($Frame); if ($t -notlike 'work *') { throw ("SAFETY: expected the work tab, active '" + $t + "'") } }
function Repo-Cmd([IntPtr]$Frame, [string]$Cmd) { GuardWork $Frame; Post-Cmd $Frame (Cid $Cmd) }
function Refresh-Wait([IntPtr]$Frame) { Repo-Cmd $Frame 'CM_REFRESH'; Idle $Frame; Start-Sleep -Milliseconds 300 }
function Open-Form([IntPtr]$Frame, [string]$Cmd, [int]$Seconds = 6) { GuardWork $Frame; $known = Get-Tops $script:id; Post-Cmd $Frame (Cid $Cmd); return (Wait-NewWin $script:id $known $Seconds) }
function Find-Button([IntPtr]$W, [string]$Like) {
    foreach ($c in [Drv098f]::Kids($W)) { if ([Drv098f]::Cls($c) -eq 'Button' -and ([Drv098f]::Txt($c) -replace '&', '') -like $Like) { return $c } }
    return [IntPtr]::Zero
}
function PwHwnd([IntPtr]$Frame) { return [IntPtr][Tc449]::Prop($Frame, 'TcGit.ProgressHwnd') }
function KidAny([IntPtr]$Parent, [int]$CtlId) { foreach ($c in [Drv098f]::Kids($Parent)) { if ([Drv098f]::GetDlgCtrlID($c) -eq $CtlId) { return $c } }; return [IntPtr]::Zero }
function PwTextAny([IntPtr]$W, [int]$CtlId) { $c = KidAny $W $CtlId; if ($c -eq [IntPtr]::Zero) { return '' }; return [Drv098f]::GetText($c, 3000) }
function PwVis([IntPtr]$W) { return ($W -ne [IntPtr]::Zero -and [Drv098f]::IsWindow($W) -and [Drv098f]::IsWindowVisible($W)) }
function Close-Pw([IntPtr]$W) { if (PwVis $W) { $c = KidAny $W $PwId.BtnClose; if ($c -ne [IntPtr]::Zero) { Click $c }; [void](Wait-Until { -not (PwVis $W) } 3) } }
# the windows of the program besides the main and the Git window (boxes, forms, questions)
function Others { return @(Get-Tops $script:id | Where-Object { $c = [Drv098f]::Cls($_); $c -ne $MainClass -and $c -ne $GitFrameClass -and [Tc449]::Prop($_, 'TcGit.Progress') -eq 0 -and [Drv098f]::IsWindowVisible($_) }) }
function Clean-Up {
    $l = PwHwnd $frame; if ($l -ne [IntPtr]::Zero) { Close-Pw $l }
    foreach ($h in @(Others)) { Log ('   leftover window closed: ' + (Tail (WinDesc $h) 300)); Post-Cmd $h 2; Start-Sleep -Milliseconds 300 }
    Idle $frame
}

# opens Push, reads the tags checkbox, checks it (and Force when asked), presses Push; returns a
# record of what it saw. The run is waited for; a force push's question is answered Force Push.
function Push-WithTags([bool]$Force = $false) {
    $r = [ordered]@{ Opened = $false; Text = ''; Default = -9; Checked = -9; ForceAsked = $false }
    $w = Open-Form $frame 'CM_PUSH'
    if ($w -eq [IntPtr]::Zero) { return $r }
    $r.Opened = $true
    $cb = Find-Button $w '*tags*'
    if ($cb -eq [IntPtr]::Zero) { Log ('   no tags checkbox: ' + (WinDesc $w)); Post-Cmd $w 2; return $r }
    $r.Text = [Drv098f]::Txt($cb)
    $r.Default = [P507]::Check($cb)
    Click $cb; Start-Sleep -Milliseconds 300
    $r.Checked = [P507]::Check($cb)
    if ($Force) {
        $fb = Find-Button $w '*Force push*'
        if ($fb -ne [IntPtr]::Zero) { Click $fb; Start-Sleep -Milliseconds 300 }
    }
    $known = Get-Tops $script:id
    Post-Cmd $w 1
    if ($Force) {
        $q = Wait-NewWin $script:id $known 8
        if ($q -ne [IntPtr]::Zero) {
            $b = Find-Button $q 'Force Push'
            if ($b -ne [IntPtr]::Zero) { $r.ForceAsked = $true; Click $b }
            else { Log ('   force question without its button: ' + (WinDesc $q)) }
        }
    }
    Idle $frame 60
    Start-Sleep -Milliseconds 1500
    return $r
}
function Pw-State {
    $pw = PwHwnd $frame
    return [ordered]@{ Vis = (PwVis $pw); Heading = (PwTextAny $pw $PwId.Heading); Note = (PwTextAny $pw $PwId.Note); Out = (PwTextAny $pw $PwId.Output) }
}

# ---- session -----------------------------------------------------------------------------------
$GcKey = "$RegKey\Settings\Plugins Configuration\GITCLIENT"
function Start-Session {
    Set-Config
    Set-GcProbeEnv
    foreach ($k in @{ AutoCloseProgress = 1; BackgroundFetch = 0; AllowForcePush = 1; QuickSync = 0 }.GetEnumerator()) { & reg.exe add "$GcKey\Options" /v $k.Key /t REG_DWORD /d $k.Value /f | Out-Null }
    $script:StartDir = $Work
    $script:id = Start-Tc $Work
    Start-Sleep -Milliseconds 1200
    $ke = Open-GitFromPanel $script:id (Get-LeftList $script:id)
    $trusted = 0
    $script:frame = [IntPtr]::Zero
    $tsw = [Diagnostics.Stopwatch]::StartNew()
    while ($tsw.Elapsed.TotalSeconds -lt 15) {
        foreach ($h in @(Get-Tops $script:id)) { if ((Find-Button $h 'Trust and Open') -ne [IntPtr]::Zero) { $trusted++; Post-Cmd $h 100; Start-Sleep -Milliseconds 500 } }
        $script:frame = Get-GitFrame $script:id
        if ($script:frame -ne [IntPtr]::Zero -and [Tc449]::Prop($script:frame, 'TcGit.HistoryRows') -gt 0) { break }
        Start-Sleep -Milliseconds 200
    }
    if ($script:frame -eq [IntPtr]::Zero) { throw "no Git window (key '$ke')" }
    [void][Tc449]::ShowWindow($script:frame, 9); [Tc449]::Size($script:frame, 1280, 800)
    Idle $script:frame
    GuardWork $script:frame
    Log ("SESSION: pid {0}; Git window '{1}'; trust answered {2}" -f $script:id, (Esc ([Drv098f]::Txt($script:frame))), $trusted)
}
function End-Session {
    if (-not $script:id -or -not (Test-Alive $script:id)) { return }
    [void][Drv098f]::PostMessageW($script:frame, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero)
    [void](Wait-Until { -not [Drv098f]::IsWindow($script:frame) } 10)
    [void][Drv098f]::PostMessageW((Get-Main $script:id), 0x0010, [IntPtr]::Zero, [IntPtr]::Zero)
    [void](Wait-Until { -not (Test-Alive $script:id) } 20)
    $alive = Test-Alive $script:id
    if ($alive) { Log ('   still running at exit: ' + (Tail ((@(Get-Tops $script:id | ForEach-Object { WinDesc $_ })) -join ' || ') 400)); Kill-Mine $script:id }
    Rec 'EXIT' 'program ends cleanly' (V ((-not $alive) -and (ExitCodeOf $script:id) -eq '0x00000000')) ("exit code {0}" -f (ExitCodeOf $script:id))
}

# ---- rows --------------------------------------------------------------------------------------
function Row-T1-T5 {
    G $Work @('tag', 'lw1') | Out-Null
    G $Work @('tag', '-a', 'an1', '-m', 'annotated one') | Out-Null
    Refresh-Wait $frame
    $p = Push-WithTags
    $s = Pw-State
    $want = 'Also push this branch''s t&ags the remote does not have'
    Rec 'T5' 'checkbox text and default' (V ($p.Text -ceq $want -and $p.Default -eq 0 -and $p.Checked -eq 1)) ("text '{0}'; default {1}; after click {2}" -f (Esc $p.Text), $p.Default, $p.Checked)
    $tags = RemoteTags
    $ok = $p.Opened -and (RemoteHas 'lw1') -and (RemoteHas 'an1') -and -not (RemoteHas 'side1') -and $s.Vis -and $s.Note -like '*lw1*' -and $s.Note -like '*an1*'
    Rec 'T1' 'up to date: lightweight + annotated' (V $ok) ("remote tags [{0}]; window kept {1}; heading '{2}'; note '{3}'; output '{4}'" -f ($tags -join ' '), $s.Vis, (Esc $s.Heading), (Esc $s.Note), (Tail ($s.Out -replace "`r`n", ' | ') 300))
    Clean-Up
}
function Row-T2 {
    Commit-In $Work 'T2 new commit'
    G $Work @('tag', 'lw2') | Out-Null
    Refresh-Wait $frame
    $p = Push-WithTags
    $s = Pw-State
    $ok = $p.Opened -and (Rev $Remote 'main') -eq (Rev $Work 'main') -and (RemoteHas 'lw2') -and -not (RemoteHas 'side1') -and $s.Note -like '*lw2*'
    Rec 'T2' 'new commit + lightweight tag' (V $ok) ("remote main = local {0}; remote tags [{1}]; window kept {2}; note '{3}'" -f ((Rev $Remote 'main') -eq (Rev $Work 'main')), ((RemoteTags) -join ' '), $s.Vis, (Esc $s.Note))
    Clean-Up
}
function Row-T3 {
    $old = Rev $Work 'main~1'
    G $Remote @('tag', 'clash', $old) | Out-Null
    $remoteClash = Rev $Remote 'refs/tags/clash'
    G $Work @('tag', 'clash') | Out-Null
    G $Work @('tag', 'lw3') | Out-Null
    Refresh-Wait $frame
    $before = @(Others)
    $p = Push-WithTags
    Start-Sleep -Milliseconds 800
    $s = Pw-State
    $question = @(Others | Where-Object { $before -notcontains $_ } | Where-Object { (Find-Button $_ 'Pull') -ne [IntPtr]::Zero -or (Find-Button $_ 'Force Push') -ne [IntPtr]::Zero })
    $ok = $p.Opened -and $s.Vis -and $s.Heading -like '*failed*' -and $s.Note -like '*clash*' -and $s.Note -like '*Tags pushed to the remote: lw3.*' -and (Rev $Remote 'refs/tags/clash') -eq $remoteClash -and (RemoteHas 'lw3') -and $question.Count -eq 0
    Rec 'T3' 'name clash reported' (V $ok) ("heading '{0}'; note '{1}'; remote clash unchanged {2}; lw3 on remote {3}; question windows {4}; output '{5}'" -f (Esc $s.Heading), (Esc $s.Note), ((Rev $Remote 'refs/tags/clash') -eq $remoteClash), (RemoteHas 'lw3'), $question.Count, (Tail ($s.Out -replace "`r`n", ' | ') 300))
    Clean-Up
    G $Work @('tag', '-d', 'clash') | Out-Null
    Refresh-Wait $frame
}
function Row-T4 {
    $p = Push-WithTags
    Start-Sleep -Milliseconds 500
    $s = Pw-State
    $ok = $p.Opened -and -not $s.Vis -and @(Others).Count -eq 0
    Rec 'T4' 'all tags there: clean success' (V $ok) ("window visible {0}; heading '{1}'; note '{2}'; other windows {3}" -f $s.Vis, (Esc $s.Heading), (Esc $s.Note), @(Others).Count)
    Clean-Up
}
function Row-T6 {
    # 'main' is protected by default (no force push): a branch 'feat' of its own. The colleague
    # pushes to it; the window's clone fetches (the lease's ref), then makes its own commit.
    G $Work @('checkout', '-q', '-b', 'feat') | Out-Null
    Commit-In $Work 'T6 feat start'
    G $Work @('push', '-q', '-u', 'origin', 'feat') | Out-Null
    G $Other @('fetch', '-q', 'origin') | Out-Null
    G $Other @('checkout', '-q', '-B', 'feat', 'origin/feat') | Out-Null
    Commit-In $Other 'T6 colleague'
    G $Other @('push', '-q', 'origin', 'feat') | Out-Null
    G $Work @('fetch', '-q', 'origin') | Out-Null
    Commit-In $Work 'T6 local, replaces the colleague''s'
    G $Work @('tag', 'lw6') | Out-Null
    Refresh-Wait $frame
    $p = Push-WithTags $true
    $s = Pw-State
    $ok = $p.Opened -and $p.ForceAsked -and (Rev $Remote 'feat') -eq (Rev $Work 'feat') -and (RemoteHas 'lw6') -and $s.Note -like '*lw6*'
    Rec 'T6' 'force push with tags' (V $ok) ("asked {0}; remote feat = local {1}; lw6 on remote {2}; heading '{3}'; note '{4}'" -f $p.ForceAsked, ((Rev $Remote 'feat') -eq (Rev $Work 'feat')), (RemoteHas 'lw6'), (Esc $s.Heading), (Esc $s.Note))
    Clean-Up
}

# ---- run ---------------------------------------------------------------------------------------
$fails = 0
$script:ForeignSeen = $false
$regFile = Join-Path $Scr ('reg_backup_' + [Guid]::NewGuid().ToString('N') + '.reg')
$existed = Backup-Reg $regFile
$hashBefore = (Get-FileHash -LiteralPath $regFile).Hash
Log ("Registry backup {0}; reg export SHA-256 before {1}" -f $regFile, $hashBefore)
$oldGlobal = $env:GIT_CONFIG_GLOBAL
$script:id = 0
try {
    $env:GIT_CONFIG_GLOBAL = $GlobalCfg
    $env:GIT_CONFIG_NOSYSTEM = '1'
    Make-Fixture
    Log ("Fixture {0}; git {1}" -f $FxRoot, (& git.exe --version))
    Start-Session
    Row-T1-T5
    Row-T2
    Row-T3
    Row-T4
    Row-T6
    End-Session
}
catch {
    Log ("PROBE ERROR: " + $_.Exception.Message + ' @ ' + $_.InvocationInfo.PositionMessage)
    $fails++
}
finally {
    foreach ($p in $Started) {
        try { if (Test-Alive $p) { Kill-Mine $p; Log "   stopped the program $p" } } catch { Log ('   COULD NOT STOP the program ' + $p) }
    }
    $env:GIT_CONFIG_GLOBAL = $oldGlobal
    $env:GIT_CONFIG_NOSYSTEM = $null
    if (@(Foreign-Tc).Count) {
        Log ("REGISTRY NOT RESTORED: a tandemcommander.exe this probe did not start runs - restore $regFile when it has ended (reg delete `"$RegKey`" /f, then reg import)")
        $fails++
    }
    else {
        $ok = $false
        for ($try = 1; $try -le 3 -and -not $ok; $try++) { try { $ok = Restore-Reg $regFile $existed } catch { Log ("   registry restore attempt $try failed: " + $_.Exception.Message); Start-Sleep -Seconds 2 } }
        if (-not $ok) { Log ("REGISTRY NOT RESTORED - restore by hand: reg delete `"$RegKey`" /f, then reg import `"$regFile`"") }
        foreach ($l in $script:Lines) { if ($l -like 'Registry:*') { Add-Content -LiteralPath $ResultFile -Value $l -Encoding ASCII } }
        $after = Join-Path $Scr 'reg_after_restore.reg'
        & cmd.exe /c "reg export `"$RegKey`" `"$after`" /y >nul 2>&1"
        $hashAfter = (Get-FileHash -LiteralPath $after).Hash
        Log ("REGISTRY: export before {0}; export after restore {1}; identical {2}" -f $hashBefore, $hashAfter, ($hashBefore -eq $hashAfter))
        if ($hashBefore -ne $hashAfter) { $fails++ }
    }
}
$newReports = @(Reports | Where-Object { $script:ReportsAtStart -notcontains $_ })
Rec 'BUGRPT' 'bug reports during the run' (V ($newReports.Count -eq 0)) ("{0} {1}" -f $newReports.Count, ($newReports -join ', '))
Log ''
Log 'SUMMARY'
$p = @($script:Table | Where-Object { $_.Verdict -eq 'PASS' }).Count; $f = @($script:Table | Where-Object { $_.Verdict -eq 'FAIL' }).Count; $nd = @($script:Table | Where-Object { $_.Verdict -eq 'NOT DRIVEN' }).Count
Log ('PASS {0}  FAIL {1}  NOT DRIVEN {2}' -f $p, $f, $nd)
$failRows = $f + $fails
Log ("FAIL rows: {0}" -f $failRows)
exit $failRows

<#
    agentC: when does the Git Client's Pull progress window close by itself after the end?
    Adapted from specs\451-git-operation-progress\probe\probe451.ps1 (read-only reuse of its libs).
    MUST run through tools\run_on_hidden_desktop.ps1. Pure ASCII.
    Every run: the time the window appeared, the end (heading leaves '...'), whether / when the
    window went (hidden or destroyed) or that it still showed after -ObserveS seconds, its texts.
#>
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$Exe,
    [int]$Runs = 3,
    [double]$ObserveS = 12,
    [string]$Only = ''
)
$ErrorActionPreference = 'Stop'
$Exe = (Resolve-Path -LiteralPath $Exe).Path
$Repo = 'D:\Projects\tandemcommander'
$Scr = 'C:\Users\pavel\AppData\Local\Temp\claude\s\485578882131\scratchpad\agentC'
. (Join-Path $Repo 'specs\098-long-path-overruns\probe\fix_probe_lib.ps1')
$ShotDir = Join-Path $Scr 'shots'
[void][IO.Directory]::CreateDirectory($ShotDir)
. (Join-Path $Repo 'specs\449-git-client-plugin\probe\gc_probe_lib.ps1')
$script:ReportsAtStart = @(Reports)
$RawFile = Join-Path $Scr 'raw_results.txt'
function Log([string]$s) { Out $s; Add-Content -LiteralPath $RawFile -Value $s -Encoding ASCII }
Set-Content -LiteralPath $RawFile -Value ("agentC pull auto-close probe, started " + (Get-Date -Format s) + "; exe " + $Exe) -Encoding ASCII

if (-not ('CurAC' -as [type])) {
    Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
public static class CurAC
{
    [StructLayout(LayoutKind.Sequential)] public struct POINT { public int X, Y; }
    [StructLayout(LayoutKind.Sequential)] public struct RECT { public int Left, Top, Right, Bottom; }
    [DllImport("user32.dll", SetLastError = true)] static extern bool GetCursorPos(out POINT p);
    [DllImport("user32.dll", SetLastError = true)] static extern bool SetCursorPos(int x, int y);
    [DllImport("user32.dll")] static extern bool GetWindowRect(IntPtr h, out RECT r);
    [DllImport("user32.dll")] public static extern IntPtr GetForegroundWindow();
    public static string Get() { POINT p; bool ok = GetCursorPos(out p); int e = Marshal.GetLastWin32Error(); return ok ? (p.X + "," + p.Y) : ("failed " + e); }
    public static string Set(int x, int y) { bool ok = SetCursorPos(x, y); int e = Marshal.GetLastWin32Error(); return ok ? "ok" : ("failed " + e); }
    public static string Center(IntPtr h) { RECT r; if (!GetWindowRect(h, out r)) return ""; return ((r.Left + r.Right) / 2) + "," + ((r.Top + r.Bottom) / 2); }
    [StructLayout(LayoutKind.Sequential)] public struct GUITHREADINFO { public int cbSize, flags; public IntPtr hwndActive, hwndFocus, hwndCapture, hwndMenuOwner, hwndMoveSize, hwndCaret; public RECT rcCaret; }
    [DllImport("user32.dll")] static extern bool GetGUIThreadInfo(uint tid, ref GUITHREADINFO gi);
    [DllImport("user32.dll")] static extern uint GetWindowThreadProcessId(IntPtr h, out uint pid);
    public static string Active(IntPtr anyWnd, IntPtr pw) { uint pid; uint tid = GetWindowThreadProcessId(anyWnd, out pid); var gi = new GUITHREADINFO(); gi.cbSize = Marshal.SizeOf(gi); if (!GetGUIThreadInfo(tid, ref gi)) return "GetGUIThreadInfo failed"; return "active " + (gi.hwndActive == pw ? "PROGRESS" : gi.hwndActive.ToString()) + " focus " + gi.hwndFocus; }
    public static string Rect(IntPtr h) { RECT r; if (!GetWindowRect(h, out r)) return ""; return r.Left + "," + r.Top + "-" + r.Right + "," + r.Bottom; }
}
'@
}

$PwId = @{ Heading = 4510; Sub = 4511; Phase = 4512; Bar = 4513; Detail = 4514; Elapsed = 4515; Note = 4516; Output = 4517; Step0 = 4520
    BtnOutput = 4540; BtnCopy = 4541; BtnGoto = 4542; BtnBg = 4543; BtnCancel = 4544; BtnClose = 4545
}

# ---- fixture -----------------------------------------------------------------------------------
$FxRoot = $Scr + '\fx'
$Remote = $FxRoot + '\remote.git'
$Work = $FxRoot + '\work'
$Other = $FxRoot + '\other'
$GlobalCfg = $FxRoot + '\global.gitconfig'
$Ctl = $FxRoot + '\slow.ctl'
$Enc = New-Object Text.UTF8Encoding($false)
function G([string]$Dir, [string[]]$a) {
    $ErrorActionPreference = 'Continue'
    $out = & git.exe -C $Dir @a 2>&1
    if ($LASTEXITCODE -ne 0) { throw ("git " + ($a -join ' ') + " in $Dir failed: " + ($out -join ' ')) }
    return (($out | ForEach-Object { "$_" }) -join "`n")
}
function Rev([string]$Dir, [string]$Ref) { $ErrorActionPreference = 'Continue'; $o = & git.exe -C $Dir rev-parse --verify --quiet $Ref 2>$null; if ($LASTEXITCODE -ne 0) { return '' }; return "$o".Trim() }
$script:Seq = 0
function Commit-In([string]$Dir, [string]$What) {
    $script:Seq++
    [IO.File]::WriteAllText("$Dir\file_$($script:Seq).txt", "$What`n", $Enc)
    G $Dir @('add', '-A') | Out-Null
    G $Dir @('commit', '-q', '-m', $What) | Out-Null
}
# the colleague: changes three tracked files and adds one, pushes
function Other-Push([string]$What) {
    G $Other @('fetch', '-q', 'origin') | Out-Null
    G $Other @('checkout', '-q', '-B', 'main', 'origin/main') | Out-Null
    foreach ($i in 1..3) { $k = (($script:Seq * 3 + $i) % 250) + 1; [IO.File]::AppendAllText(("{0}\data_{1:D3}.txt" -f $Other, $k), "`n$What`n", $Enc) }
    Commit-In $Other $What
    G $Other @('push', '-q', 'origin', 'main') | Out-Null
}
function Slow([int]$DelayMs, [int]$Rate = 30000, [string]$Extra = '') { [IO.File]::WriteAllText($Ctl, ("$DelayMs $Rate $Extra").Trim(), (New-Object Text.ASCIIEncoding)) }
function Make-Fixture {
    if (Test-Path -LiteralPath $FxRoot) { Remove-Item -LiteralPath $FxRoot -Recurse -Force }
    [void][IO.Directory]::CreateDirectory($FxRoot)
    $py = if (Test-Path 'C:\Python315\python.exe') { 'C:\Python315\python.exe' } else { (Get-Command python.exe | Where-Object { $_.Source -notlike '*WindowsApps*' } | Select-Object -First 1).Source }
    $relay = (Join-Path $Scr 'slow_transport.py') -replace '\\', '/'
    $script:SlowUrl = 'ext::' + (($py -replace '\\', '/') -replace ' ', '% ') + ' ' + ($relay -replace ' ', '% ') + ' %S ' + (($Remote -replace '\\', '/') -replace ' ', '% ')
    $cfg = "[user]`n`tname = Fixture User`n`temail = fixture@example.invalid`n[init]`n`tdefaultBranch = main`n[protocol `"ext`"]`n`tallow = always`n[advice]`n`tdetachedHead = false`n"
    [IO.File]::WriteAllText($GlobalCfg, $cfg, $Enc)
    Slow 0 10000000
    G $FxRoot @('init', '-q', '--bare', $Remote) | Out-Null
    G $FxRoot @('clone', '-q', $Remote, $Work) | Out-Null
    $rnd = New-Object Random 451
    foreach ($c in 1..3) {
        foreach ($i in 1..250) {
            $b = New-Object byte[] 2048; $rnd.NextBytes($b)
            [IO.File]::WriteAllText(("{0}\data_{1:D3}.txt" -f $Work, $i), [Convert]::ToBase64String($b), $Enc)
        }
        G $Work @('add', '-A') | Out-Null
        G $Work @('commit', '-q', '-m', "Data $c") | Out-Null
    }
    G $Work @('push', '-q', '-u', 'origin', 'main') | Out-Null
    G $FxRoot @('clone', '-q', $Remote, $Other) | Out-Null
    G $Work @('remote', 'set-url', 'origin', $script:SlowUrl) | Out-Null
    G $Work @('fetch', '-q', 'origin') | Out-Null
}
function Wait-Until([scriptblock]$Cond, [double]$Seconds = 10) {
    $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($sw.Elapsed.TotalSeconds -lt $Seconds) { if (& $Cond) { return $true }; Start-Sleep -Milliseconds 100 }
    return [bool](& $Cond)
}
function Busy([IntPtr]$Frame) { return [Tc449]::Prop($Frame, 'TcGit.Busy') -ne 0 }
function Idle([IntPtr]$Frame, [int]$Seconds = 40) { Start-Sleep -Milliseconds 300; [void](Wait-Until { -not (Busy $Frame) } $Seconds); Start-Sleep -Milliseconds 400 }
function Refresh-Wait([IntPtr]$Frame) { Repo-Cmd $Frame 'CM_REFRESH'; Idle $Frame; Start-Sleep -Milliseconds 400 }
$FixtureTabs = @('work', 'other')
function Guard([IntPtr]$Frame) {
    $t = [Drv098f]::Txt($Frame)
    foreach ($n in $FixtureTabs) { if ($t -like ($n + ' *')) { return } }
    throw ("SAFETY: the active tab is not a fixture repository ('" + $t + "') - the probe stops")
}
function GuardWork([IntPtr]$Frame) { $t = [Drv098f]::Txt($Frame); if ($t -notlike 'work *') { throw ("SAFETY: expected the work tab, active '" + $t + "'") } }
function Repo-Cmd([IntPtr]$Frame, [string]$Cmd) { Guard $Frame; Post-Cmd $Frame (Cid $Cmd) }
function Open-Form([int]$Id, [IntPtr]$Frame, [string]$Cmd, [int]$Seconds = 6) { Guard $Frame; $known = Get-Tops $Id; Post-Cmd $Frame (Cid $Cmd); return (Wait-NewWin $Id $known $Seconds) }
function Press([IntPtr]$W, [int]$Button) { Post-Cmd $W $Button; [void](Wait-Until { -not [Drv098f]::IsWindow($W) } 5) }
function Find-Button([IntPtr]$W, [string]$Like) {
    foreach ($c in [Drv098f]::Kids($W)) { if ([Drv098f]::Cls($c) -eq 'Button' -and ([Drv098f]::Txt($c) -replace '&', '') -like $Like) { return $c } }
    return [IntPtr]::Zero
}
function PwHwnd([IntPtr]$Frame) { return [IntPtr][Tc449]::Prop($Frame, 'TcGit.ProgressHwnd') }
function Strip([IntPtr]$Frame) { return [int][Tc449]::Prop($Frame, 'TcGit.StripKind') }
function Taskbar([IntPtr]$Frame) { return [int][Tc449]::Prop($Frame, 'TcGit.TaskbarState') }
# any child with the id, visible or not
function KidAny([IntPtr]$Parent, [int]$CtlId) { foreach ($c in [Drv098f]::Kids($Parent)) { if ([Drv098f]::GetDlgCtrlID($c) -eq $CtlId) { return $c } }; return [IntPtr]::Zero }
function PwText([IntPtr]$W, [int]$CtlId) { $c = Kid $W $CtlId; if ($c -eq [IntPtr]::Zero) { return '' }; return [Drv098f]::GetText($c, 3000) }
function PwTextAny([IntPtr]$W, [int]$CtlId) { $c = KidAny $W $CtlId; if ($c -eq [IntPtr]::Zero) { return '' }; return [Drv098f]::GetText($c, 3000) }
function PwEnabled([IntPtr]$W, [int]$CtlId) { $c = Kid $W $CtlId; return ($c -ne [IntPtr]::Zero -and [Drv098f]::IsWindowEnabled($c)) }
function PwClick([IntPtr]$W, [int]$CtlId) { $c = Kid $W $CtlId; if ($c -eq [IntPtr]::Zero) { return $false }; Click $c; return $true }
function PwSteps([IntPtr]$W) { $r = @(); foreach ($i in 0..7) { $t = PwText $W ($PwId.Step0 + $i); if ($t) { $r += $t } }; return $r }
function PwButtons([IntPtr]$W) { return ((@([Drv098f]::Kids($W) | Where-Object { [Drv098f]::Cls($_) -eq 'Button' -and [Drv098f]::IsWindowVisible($_) } | ForEach-Object { ([Drv098f]::Txt($_) -replace '&', '') + $(if ([Drv098f]::IsWindowEnabled($_)) { '' } else { '(off)' }) })) -join ',') }
function PwFull([IntPtr]$W) {
    if ($W -eq [IntPtr]::Zero -or -not [Drv098f]::IsWindow($W)) { return '<no window>' }
    $outCtl = KidAny $W $PwId.Output
    $outVis = $outCtl -ne [IntPtr]::Zero -and [Drv098f]::IsWindowVisible($outCtl)
    return ("title '{0}'; heading '{1}'; sub '{2}'; phase '{3}'; detail '{4}'; elapsed '{5}'; note '{6}'; steps [{7}]; buttons [{8}]; output shown {9}; output '{10}'" -f [Drv098f]::Txt($W), (PwTextAny $W $PwId.Heading), (PwText $W $PwId.Sub), (PwText $W $PwId.Phase), (PwText $W $PwId.Detail), (PwText $W $PwId.Elapsed), (PwTextAny $W $PwId.Note), ((PwSteps $W) -join ' / '), (PwButtons $W), $outVis, (Esc ((PwTextAny $W $PwId.Output) -replace "`r`n", ' | ')))
}
function Close-Pw([IntPtr]$W) { if ($W -ne [IntPtr]::Zero -and [Drv098f]::IsWindow($W) -and [Drv098f]::IsWindowVisible($W)) { [void](PwClick $W $PwId.BtnClose); [void](Wait-Until { -not ([Drv098f]::IsWindow($W) -and [Drv098f]::IsWindowVisible($W)) } 3) } }

# ---- one measured pull -------------------------------------------------------------------------
# $Opt: Question = 1 (Merge) / 100 (Rebase); OnAppear / AtEnd / AtEndPlus = scriptblocks ($pw $frame);
# EndPlusMs = when AtEndPlus runs; CancelAfterMs
$script:Results = New-Object System.Collections.ArrayList
function Measure-Pull([string]$Sc, [int]$RunNo, [hashtable]$Opt) {
    GuardWork $frame
    $known = @(Get-Tops $id)
    $t0 = [Diagnostics.Stopwatch]::StartNew()
    $w = Open-Form $id $frame 'CM_PULL'
    if ($w -eq [IntPtr]::Zero) { Log ("{0} #{1}: NO PULL DIALOG" -f $Sc, $RunNo); return }
    $dlgDesc = WinDesc $w
    $btn = KidAny $w 1
    if ($Opt.PreOk) { $pre = & $Opt.PreOk $w }
    $geom = ('frame {0} centre {1}; Pull dialog {2}; its Pull button {3} centre {4}' -f [CurAC]::Rect($frame), [CurAC]::Center($frame), [CurAC]::Rect($w), [CurAC]::Rect($btn), [CurAC]::Center($btn))
    Press $w 1
    $tOk = $t0.Elapsed.TotalSeconds
    $known += $w
    $pw = [IntPtr]::Zero; $tAppear = -1; $tEnd = -1; $tGone = -1; $goneHow = ''; $endDesc = ''; $endDesc2 = ''; $lastDesc = ''; $questions = @(); $events = @()
    $heads = New-Object Collections.Generic.List[string]
    $tReshow = -1; $tGone2 = -1; $lastVis = $false; $didAppear = $false; $didEnd = $false; $didPlus = $false; $didCancel = $false
    $busyEndAt = -1
    while ($t0.Elapsed.TotalSeconds -lt 90) {
        $now = $t0.Elapsed.TotalSeconds
        # a question box (Merge / Rebase / Cancel) or any other new window
        foreach ($h in @(Get-Tops $id)) {
            if ($known -contains $h -or $h -eq $pw -or -not [Drv098f]::IsWindowVisible($h)) { continue }
            if ([Tc449]::Prop($h, 'TcGit.Progress') -ne 0 -or [Drv098f]::Cls($h) -eq 'TandemGitClientFrame') { $known += $h; continue }
            $known += $h
            $qd = WinDesc $h
            $questions += ('{0:N2}s {1}' -f $now, (Tail $qd 400))
            if ($Opt.ContainsKey('Question') -and (Find-Button $h 'Merge') -ne [IntPtr]::Zero) { Post-Cmd $h $Opt.Question; $events += ('{0:N2}s answered {1}' -f $now, $Opt.Question) }
            elseif ((Find-Button $h 'OK') -ne [IntPtr]::Zero) { $events += ('{0:N2}s an OK box left open' -f $now) }
        }
        $h = PwHwnd $frame
        if ($pw -eq [IntPtr]::Zero -and $h -ne [IntPtr]::Zero) { $pw = $h; $tAppear = $now }
        elseif ($h -ne [IntPtr]::Zero -and $h -ne $pw) { $events += ('{0:N2}s another window {1} replaces {2} (old exists {3})' -f $now, $h, $pw, [Drv098f]::IsWindow($pw)); $pw = $h }
        if ($pw -ne [IntPtr]::Zero -and -not $didAppear) {
            $didAppear = $true
            $events += ('{0:N2}s window at {1}; cursor {2}; {3}' -f $now, [CurAC]::Rect($pw), [CurAC]::Get(), [CurAC]::Active($frame, $pw))
            if ($Opt.OnAppear) { $events += ('{0:N2}s OnAppear: {1}' -f $now, (& $Opt.OnAppear $pw)) }
        }
        if ($Opt.CancelAfterMs -and $pw -ne [IntPtr]::Zero -and -not $didCancel -and ($now - $tAppear) * 1000 -ge $Opt.CancelAfterMs) {
            $didCancel = $true; $events += ('{0:N2}s Cancel clicked {1}' -f $now, (PwClick $pw $PwId.BtnCancel))
        }
        $vis = $pw -ne [IntPtr]::Zero -and [Drv098f]::IsWindow($pw) -and [Drv098f]::IsWindowVisible($pw)
        if ($pw -ne [IntPtr]::Zero -and $vis -ne $lastVis) { $events += ('{0:N2}s visible={1} exists={2}' -f $now, $vis, [Drv098f]::IsWindow($pw)); $lastVis = $vis }
        if ($pw -ne [IntPtr]::Zero -and [Drv098f]::IsWindow($pw)) {
            $hd = PwTextAny $pw $PwId.Heading
            if ($hd -and ($heads.Count -eq 0 -or $heads[$heads.Count - 1] -ne $hd)) { $heads.Add($hd) }
            if (-not $didEnd -and $hd -and $hd -notlike '*...') {
                $didEnd = $true; $tEnd = $now
                if ($Opt.AtEnd) { $events += ('{0:N2}s AtEnd: {1}' -f $now, (& $Opt.AtEnd $pw)) }
            }
        }
        if ($busyEndAt -lt 0 -and $now -gt $tOk + 0.5 -and -not (Busy $frame)) { $busyEndAt = $now }
        if (-not $didEnd -and $pw -eq [IntPtr]::Zero -and $busyEndAt -ge 0 -and $now - $busyEndAt -gt 3) { $didEnd = $true; $tEnd = $busyEndAt }
        if ($didEnd) {
            if (-not $endDesc -and $now - $tEnd -ge 0.3) { $endDesc = PwFull $pw; $events += ('{0:N2}s strip {1} taskbar {2} cursor {3}; {4}; rect {5}' -f $now, (Strip $frame), (Taskbar $frame), [CurAC]::Get(), [CurAC]::Active($frame, $pw), [CurAC]::Rect($pw)) }
            if (-not $endDesc2 -and $now - $tEnd -ge 4) { $endDesc2 = PwFull $pw }
            if ($Opt.AtEndPlus -and -not $didPlus -and ($now - $tEnd) * 1000 -ge $Opt.EndPlusMs) { $didPlus = $true; $events += ('{0:N2}s AtEndPlus: {1}' -f $now, (& $Opt.AtEndPlus $pw)); Start-Sleep -Milliseconds 300; $events += ('{0:N2}s after AtEndPlus: {1}' -f $t0.Elapsed.TotalSeconds, [CurAC]::Active($frame, $pw)) }
            if ($pw -ne [IntPtr]::Zero -and $tGone -lt 0 -and -not $vis) {
                $tGone = $now; $goneHow = if ([Drv098f]::IsWindow($pw)) { 'hidden' } else { 'destroyed' }
                $events += ('{0:N2}s window gone ({1}); active tab {2}; PwHwnd {3}' -f $now, $goneHow, [Drv098f]::Txt($frame), (PwHwnd $frame))
            }
            if ($tGone -ge 0 -and -not $Opt.AtEndPlus -and $now - $tGone -ge 2.5) { break }
            if ($didPlus) {
                if ($vis -and $tReshow -lt 0) { $tReshow = $now }
                if ($tReshow -ge 0 -and -not $vis -and $tGone2 -lt 0) { $tGone2 = $now }
            }
            if ($pw -ne [IntPtr]::Zero -and $tGone -ge 0 -and $vis) { $events += ('{0:N2}s window visible again' -f $now); $tGone = -1 }
            $limit = $ObserveS; if ($Opt.AtEndPlus) { $limit = [Math]::Max($limit, $Opt.EndPlusMs / 1000 + $ObserveS) }
            if ($now - $tEnd -ge $limit) { break }
            if ($pw -eq [IntPtr]::Zero -and $now - $tEnd -ge 3) { break }
        }
        Start-Sleep -Milliseconds 50
    }
    $lastDesc = PwFull $pw
    $outcome = if ($pw -eq [IntPtr]::Zero) { 'NO WINDOW' } elseif ($tGone -ge 0) { ('CLOSED {0} ms after end ({1})' -f [int](($tGone - $tEnd) * 1000), $goneHow) } else { ('STAYED >= {0:N1} s after end' -f ($t0.Elapsed.TotalSeconds - $tEnd)) }
    if ($Opt.AtEndPlus) { $outcome += $(if ($tReshow -lt 0) { '; after AtEndPlus: never shown again' } elseif ($tGone2 -lt 0) { ('; after AtEndPlus: shown again, STILL SHOWN {0:N1} s later' -f ($t0.Elapsed.TotalSeconds - $tReshow)) } else { ('; after AtEndPlus: shown again, closed {0} ms later' -f [int](($tGone2 - $tReshow) * 1000)) }) }
    $line = ('RESULT {0,-14} run {1}: {2}; appeared {3:N2}s after OK; end {4:N2}s; headings [{5}]' -f $Sc, $RunNo, $outcome, ($tAppear - $tOk), ($tEnd - $tOk), ($heads -join ' > '))
    Log $line
    Log ('   end+0.3s: ' + $endDesc)
    if ($endDesc2) { Log ('   end+4s:   ' + $endDesc2) }
    Log ('   final:    ' + $lastDesc)
    if ($questions.Count) { Log ('   other windows: ' + ($questions -join ' || ')) }
    Log ('   events: ' + ($events -join ' ; '))
    Log ('   geometry: ' + $geom + $(if ($Opt.PreOk) { '; PreOk: ' + $pre } else { '' }))
    [void]$script:Results.Add([pscustomobject]@{ Sc = $Sc; Run = $RunNo; Outcome = $outcome })
    # the run's output text (after the measurement): the window still shown, or brought back by
    # View > Operation Progress; Show Output, read, Close
    Back-To-Work
    $ow = if ($pw -ne [IntPtr]::Zero -and [Drv098f]::IsWindow($pw) -and [Drv098f]::IsWindowVisible($pw)) { $pw } else { [IntPtr]::Zero }
    $how = 'still shown'
    if ($ow -eq [IntPtr]::Zero) { Repo-Cmd $frame 'CM_PROGRESS_SHOW'; [void](Wait-Until { (PwHwnd $frame) -ne [IntPtr]::Zero } 3); $ow = PwHwnd $frame; $how = 'reopened by View > Operation Progress' }
    if ($ow -ne [IntPtr]::Zero) {
        $hd = PwText $ow $PwId.Heading
        if (-not [Drv098f]::IsWindowVisible((KidAny $ow $PwId.Output))) { [void](PwClick $ow $PwId.BtnOutput); Start-Sleep -Milliseconds 500 }
        Log ("   output ({0}; heading '{1}'): '{2}'" -f $how, $hd, (Esc ((PwTextAny $ow $PwId.Output) -replace "`r`n", ' | ')))
    }
    else { Log '   output: no window to read it from (View > Operation Progress showed none)' }
    # leave a clean state: close a window left open, answer leftovers, wait idle
    if ($ow -ne [IntPtr]::Zero) { Close-Pw $ow }
    if ($pw -ne [IntPtr]::Zero -and [Drv098f]::IsWindow($pw) -and [Drv098f]::IsWindowVisible($pw)) { Close-Pw $pw }
    Idle $frame
    $left = PwHwnd $frame; if ($left -ne [IntPtr]::Zero) { Close-Pw $left }
}
function Back-To-Work {
    for ($i = 0; $i -lt 3 -and ([Drv098f]::Txt($frame)) -notlike 'work *'; $i++) { Post-Cmd $frame (Cid 'CM_NEXTTAB'); Start-Sleep -Milliseconds 600 }
    GuardWork $frame
}
function Want([string]$Sc) { return (-not $Only) -or (($Only -split ',') -contains $Sc) }

# ---- run ---------------------------------------------------------------------------------------
$fails = 0
$regFile = Join-Path $Scr ('reg_backup_probe_' + [Guid]::NewGuid().ToString('N') + '.reg')
$existed = Backup-Reg $regFile
Log ("Registry backup: {0}; SHA-256 {1}" -f $regFile, (Get-FileHash -LiteralPath $regFile).Hash)
$oldGlobal = $env:GIT_CONFIG_GLOBAL
try {
    $env:GIT_CONFIG_GLOBAL = $GlobalCfg
    $env:GIT_CONFIG_NOSYSTEM = '1'
    $env:TC451_SLOW_CTL = $Ctl
    $env:TC451_SLOW_LOG = $FxRoot + '\slow.log'
    Make-Fixture
    Log ("Fixture: {0}; slow URL {1}" -f $FxRoot, $script:SlowUrl)
    Log ("Probe desktop: {0}; cursor get {1}; foreground {2}" -f [DeskLib098]::Name(), [CurAC]::Get(), [CurAC]::GetForegroundWindow())

    Set-Config
    # the Git Client's saved tabs: ONLY the fixture's 'other' (the user's own tabs never open)
    $gk = "$RegKey\Settings\Plugins Configuration\GITCLIENT"
    $hex = -join ([Text.Encoding]::UTF8.GetBytes($Other + "`n") | ForEach-Object { $_.ToString('X2') })
    & reg.exe add $gk /v 'OpenTabs' /t REG_BINARY /d $hex /f | Out-Null
    $StartDir = $Work
    $id = Start-Tc $Work
    Log ("started pid {0}" -f $id)
    Start-Sleep -Milliseconds 1200
    $ke = Open-GitFromPanel $id (Get-LeftList $id)
    $trusted = @()
    $tsw = [Diagnostics.Stopwatch]::StartNew()
    while ($tsw.Elapsed.TotalSeconds -lt 12) {
        foreach ($h in @(Get-Tops $id)) {
            if ($trusted -contains $h) { continue }
            if ((Find-Button $h 'Trust and Open') -ne [IntPtr]::Zero) { $trusted += $h; Press $h 100 }
        }
        $gf = Get-GitFrame $id
        if ($gf -ne [IntPtr]::Zero -and [int][Tc449]::Prop($gf, 'TcGit.Tabs') -ge 2) { break }
        Start-Sleep -Milliseconds 200
    }
    $frame = [IntPtr]::Zero
    [void](Wait-Until { $script:frame = Get-GitFrame $id; $script:frame -ne [IntPtr]::Zero } 15)
    if ($frame -eq [IntPtr]::Zero) { throw "no Git window (key '$ke')" }
    [void](Wait-Until { [Tc449]::Prop($frame, 'TcGit.HistoryRows') -gt 0 } 15)
    [void][Tc449]::ShowWindow($frame, 9); [Tc449]::Size($frame, 1280, 800)
    Idle $frame
    [void](Wait-Until { [int][Tc449]::Prop($frame, 'TcGit.Tabs') -ge 2 } 10)
    Start-Sleep -Milliseconds 800
    Log ("Git window: '{0}'; tabs {1}; trust answered {2}; key '{3}'" -f [Drv098f]::Txt($frame), [Tc449]::Prop($frame, 'TcGit.Tabs'), $trusted.Count, $ke)
    Back-To-Work

    # S0: warm-up (not counted): a pull that brings one commit fast
    Other-Push 'warmup'; Slow 0 10000000
    $w = Open-Form $id $frame 'CM_PULL'; if ($w -ne [IntPtr]::Zero) { Log ('Pull dialog: ' + (Tail (WinDesc $w) 600)); Press $w 1 }
    Idle $frame; Start-Sleep -Milliseconds 2500
    $l = PwHwnd $frame; if ($l -ne [IntPtr]::Zero) { Close-Pw $l }
    Log ("warm-up pulled: {0}" -f ((Rev $Work 'HEAD') -eq (Rev $Remote 'main')))

    # S1: fast-forward with changed files, slow
    if (Want 'S1') { foreach ($n in 1..$Runs) { Other-Push "S1 run $n"; Refresh-Wait $frame; Slow 3000 30000; Measure-Pull 'S1-ff' $n @{} } }
    # S2: already up to date, slow
    if (Want 'S2') { foreach ($n in 1..$Runs) { Refresh-Wait $frame; Slow 3000 30000; Measure-Pull 'S2-uptodate' $n @{} } }
    # S3a: diverged, Merge at the question
    if (Want 'S3a') {
        foreach ($n in 1..$Runs) {
            Other-Push "S3a remote $n"; Commit-In $Work "S3a local $n"; Refresh-Wait $frame; Slow 3000 30000
            Measure-Pull 'S3a-merge' $n @{ Question = 1 }
            Log ('   HEAD parents: ' + (G $Work @('log', '-1', '--format=%P %s')))
            Slow 0 10000000; G $Work @('push', '-q', 'origin', 'main') | Out-Null; Refresh-Wait $frame
        }
    }
    # S3b: diverged, pull.rebase=true in the repository
    if (Want 'S3b') {
        G $Work @('config', 'pull.rebase', 'true') | Out-Null
        foreach ($n in 1..$Runs) {
            Other-Push "S3b remote $n"; Commit-In $Work "S3b local $n"; Refresh-Wait $frame; Slow 3000 30000
            Measure-Pull 'S3b-rebase' $n @{ Question = 100 }
            Log ('   HEAD: ' + (G $Work @('log', '-2', '--format=%h %P %s')) -replace "`n", ' / ')
            Slow 0 10000000; G $Work @('push', '-q', 'origin', 'main') | Out-Null; Refresh-Wait $frame
        }
        G $Work @('config', '--unset', 'pull.rebase') | Out-Null
    }
    # S4a: the transport prints a warning and a hint on stderr
    if (Want 'S4a') { foreach ($n in 1..$Runs) { Other-Push "S4a run $n"; Refresh-Wait $frame; Slow 3000 30000 'warn'; Measure-Pull 'S4a-warn' $n @{} } }
    # S4b: a post-merge hook prints on stderr
    if (Want 'S4b') {
        $hook = "$Work\.git\hooks\post-merge"
        [IO.File]::WriteAllText($hook, "#!/bin/sh`necho 'warning: fixture post-merge hook says hello' >&2`nexit 0`n", $Enc)
        foreach ($n in 1..$Runs) { Other-Push "S4b run $n"; Refresh-Wait $frame; Slow 3000 30000; Measure-Pull 'S4b-hookmsg' $n @{} }
        Remove-Item -LiteralPath $hook -Force
    }
    # S4c: Git's auto gc prints "Auto packing the repository..." (gc.auto=1 in the repository)
    if (Want 'S4c') {
        G $Work @('config', 'gc.auto', '1') | Out-Null; G $Work @('config', 'gc.autoPackLimit', '1') | Out-Null; G $Work @('config', 'fetch.unpackLimit', '1') | Out-Null; G $Work @('config', 'gc.autoDetach', 'false') | Out-Null
        foreach ($n in 1..$Runs) { Other-Push "S4c run $n"; Refresh-Wait $frame; Slow 3000 30000; Measure-Pull 'S4c-autogc' $n @{} }
        G $Work @('config', '--unset', 'gc.auto') | Out-Null
    }
    # S4d: the colleague also pushes a new branch and a new tag (" * [new branch]", " * [new tag]")
    if (Want 'S4d') {
        foreach ($n in 1..$Runs) {
            Other-Push "S4d run $n"
            G $Other @('push', '-q', 'origin', "HEAD:refs/heads/feature_$n") | Out-Null
            G $Other @('tag', "v0.$n") | Out-Null; G $Other @('push', '-q', 'origin', "v0.$n") | Out-Null
            Refresh-Wait $frame; Slow 3000 30000; Measure-Pull 'S4d-newbranch' $n @{}
        }
    }
    # S4e: a branch of the remote force-pushed (" + ... (forced update)")
    if (Want 'S4e') {
        foreach ($n in 1..$Runs) {
            Other-Push "S4e run $n"
            G $Other @('push', '-q', '-f', 'origin', "HEAD~1:refs/heads/feature_1") | Out-Null
            G $Other @('push', '-q', '-f', 'origin', "HEAD:refs/heads/feature_1") | Out-Null
            Refresh-Wait $frame; Slow 0 10000000; G $Work @('fetch', '-q', 'origin') | Out-Null
            G $Other @('push', '-q', '-f', 'origin', "HEAD~2:refs/heads/feature_1") | Out-Null
            Other-Push "S4e run $n b"
            Refresh-Wait $frame; Slow 3000 30000; Measure-Pull 'S4e-forced' $n @{}
        }
    }
    # S9: a pull with Stash (a local change; 4 steps - a taller window)
    if (Want 'S9') {
        foreach ($n in 1..$Runs) {
            Other-Push "S9 run $n"; [IO.File]::AppendAllText("$Work\data_250.txt", "`nlocal change $n`n", $Enc); Refresh-Wait $frame; Slow 3000 30000
            Measure-Pull 'S9-stash' $n @{ PreOk = { param($w) $b = Find-Button $w '*stash*'; if ($b -ne [IntPtr]::Zero) { [void][Drv098f]::Send($b, 0x00F5, 0, 0, 5000); "stash box clicked" } else { 'no stash box' } } }
            G $Work @('checkout', '--', 'data_250.txt') | Out-Null; Log ('   stash list: ' + (G $Work @('stash', 'list')))
        }
    }
    # S5: the pointer over the window at the end (SetCursorPos on the hidden desktop)
    if (Want 'S5') {
        foreach ($n in 1..$Runs) {
            Other-Push "S5 run $n"; Refresh-Wait $frame; Slow 3000 30000
            Measure-Pull 'S5-hover' $n @{ OnAppear = { param($pw) $c = [CurAC]::Center($pw) -split ','; $r = [CurAC]::Set([int]$c[0], [int]$c[1]); "SetCursorPos($($c -join ',')) $r; GetCursorPos $([CurAC]::Get())" } }
        }
    }
    # S6a: the run's tab not active from the window's appearance; back 3 s after the end
    if (Want 'S6a') {
        foreach ($n in 1..$Runs) {
            Other-Push "S6a run $n"; Refresh-Wait $frame; Slow 3000 30000
            Measure-Pull 'S6a-tab+3s' $n @{ OnAppear = { param($pw) Post-Cmd $frame (Cid 'CM_PREVTAB'); Start-Sleep -Milliseconds 400; "tab now '$([Drv098f]::Txt($frame))'; window visible $([Drv098f]::IsWindowVisible($pw))" }
                EndPlusMs = 3000; AtEndPlus = { param($pw) Post-Cmd $frame (Cid 'CM_NEXTTAB'); Start-Sleep -Milliseconds 300; "tab now '$([Drv098f]::Txt($frame))'; window visible $([Drv098f]::IsWindowVisible($pw)); exists $([Drv098f]::IsWindow($pw))" } }
            Back-To-Work
        }
    }
    # S6b: the same, back 10 s after the end
    if (Want 'S6b') {
        foreach ($n in 1..$Runs) {
            Other-Push "S6b run $n"; Refresh-Wait $frame; Slow 3000 30000
            Measure-Pull 'S6b-tab+10s' $n @{ OnAppear = { param($pw) Post-Cmd $frame (Cid 'CM_PREVTAB'); Start-Sleep -Milliseconds 400; "tab now '$([Drv098f]::Txt($frame))'; window visible $([Drv098f]::IsWindowVisible($pw))" }
                EndPlusMs = 10000; AtEndPlus = { param($pw) Post-Cmd $frame (Cid 'CM_NEXTTAB'); Start-Sleep -Milliseconds 300; "tab now '$([Drv098f]::Txt($frame))'; window visible $([Drv098f]::IsWindowVisible($pw)); exists $([Drv098f]::IsWindow($pw))" } }
            Back-To-Work
        }
    }
    # S6c: the Git window minimised from the window's appearance, restored 3 s after the end
    if (Want 'S6c') {
        foreach ($n in 1..$Runs) {
            Other-Push "S6c run $n"; Refresh-Wait $frame; Slow 3000 30000
            Measure-Pull 'S6c-minimised' $n @{ OnAppear = { param($pw) [void][Tc449]::ShowWindow($frame, 6); Start-Sleep -Milliseconds 400; "minimised; window visible $([Drv098f]::IsWindowVisible($pw))" }
                EndPlusMs = 3000; AtEndPlus = { param($pw) [void][Tc449]::ShowWindow($frame, 9); Start-Sleep -Milliseconds 300; "restored; window visible $([Drv098f]::IsWindowVisible($pw)); exists $([Drv098f]::IsWindow($pw))" } }
            [void][Tc449]::ShowWindow($frame, 9)
        }
    }
    # S6d: the run's tab left 0 s after the window appeared and made active again 1 s later (before the end)
    if (Want 'S6d') {
        foreach ($n in 1..$Runs) {
            Other-Push "S6d run $n"; Refresh-Wait $frame; Slow 3000 30000
            Measure-Pull 'S6d-tabback' $n @{ OnAppear = { param($pw) Post-Cmd $frame (Cid 'CM_PREVTAB'); Start-Sleep -Milliseconds 1000; $a = [Drv098f]::IsWindowVisible($pw); Post-Cmd $frame (Cid 'CM_NEXTTAB'); Start-Sleep -Milliseconds 300; "away: visible $a; back: tab '$([Drv098f]::Txt($frame))' visible $([Drv098f]::IsWindowVisible($pw))" } }
            Back-To-Work
        }
    }
    # S8a: a WM_ACTIVATE posted to the window while it runs (as a click on it would activate it)
    if (Want 'S8a') { foreach ($n in 1..$Runs) { Other-Push "S8a run $n"; Refresh-Wait $frame; Slow 3000 30000; Measure-Pull 'S8a-activate' $n @{ OnAppear = { param($pw) [void][Drv098f]::PostMessageW($pw, 0x0006, [IntPtr]1, [IntPtr]::Zero); 'WM_ACTIVATE(WA_ACTIVE) posted' } } } }
    # S8b: Show Output clicked while it runs
    if (Want 'S8b') { foreach ($n in 1..$Runs) { Other-Push "S8b run $n"; Refresh-Wait $frame; Slow 3000 30000; Measure-Pull 'S8b-showout' $n @{ OnAppear = { param($pw) "Show Output clicked $(PwClick $pw $PwId.BtnOutput)" } } } }
    # S8c: a WM_ACTIVATE posted 0.5 s after the end (during the countdown)
    if (Want 'S8c') { foreach ($n in 1..$Runs) { Other-Push "S8c run $n"; Refresh-Wait $frame; Slow 3000 30000; Measure-Pull 'S8c-actEnd' $n @{ EndPlusMs = 500; AtEndPlus = { param($pw) [void][Drv098f]::PostMessageW($pw, 0x0006, [IntPtr]1, [IntPtr]::Zero); 'WM_ACTIVATE(WA_ACTIVE) posted' } } } }
    # S7a: failed pull (the remote repository gone)
    if (Want 'S7a') {
        foreach ($n in 1..$Runs) {
            Other-Push "S7a run $n"; Refresh-Wait $frame; Slow 3000 30000
            Rename-Item -LiteralPath $Remote -NewName 'remote.git.off'
            try { Measure-Pull 'S7a-failed' $n @{} } finally { Rename-Item -LiteralPath ($FxRoot + '\remote.git.off') -NewName 'remote.git' }
            foreach ($h in @(Get-Tops $id)) { if ([Drv098f]::IsWindowVisible($h) -and [Drv098f]::Cls($h) -eq '#32770' -and [Tc449]::Prop($h, 'TcGit.Progress') -eq 0) { Log ('   leftover box: ' + (Tail (WinDesc $h) 300)); Post-Cmd $h 2 } }
        }
        Slow 0 10000000; Refresh-Wait $frame
    }
    # S7b: cancelled pull (Cancel 800 ms after the window appeared, the server waits 10 s)
    if (Want 'S7b') { foreach ($n in 1..$Runs) { Other-Push "S7b run $n"; Refresh-Wait $frame; Slow 10000 30000; Measure-Pull 'S7b-cancelled' $n @{ CancelAfterMs = 800 } } }
    Slow 0 10000000

    Log ''
    Log 'SUMMARY'
    foreach ($r in $script:Results) { Log ('{0,-14} run {1}: {2}' -f $r.Sc, $r.Run, $r.Outcome) }

    # exit
    [void][Drv098f]::PostMessageW($frame, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero)
    [void](Wait-Until { -not [Drv098f]::IsWindow($frame) } 10)
    [void][Drv098f]::PostMessageW((Get-Main $id), 0x0010, [IntPtr]::Zero, [IntPtr]::Zero)
    [void](Wait-Until { -not (Test-Alive $id) } 20)
    Stop-Tc $id
    Log ("program exit code {0}" -f (ExitCodeOf $id))
}
catch {
    Log ("PROBE ERROR: " + $_.Exception.Message + ' @ ' + $_.InvocationInfo.PositionMessage)
    $fails++
}
finally {
    $env:GIT_CONFIG_GLOBAL = $oldGlobal
    $env:GIT_CONFIG_NOSYSTEM = $null
    $env:TC451_SLOW_CTL = $null
    $env:TC451_SLOW_LOG = $null
    foreach ($p in $Started) { if (Test-Alive $p) { Kill-Mine $p } }
    # what changed in the key during the run (before the restore)
    $pre = Join-Path $Scr 'reg_before_restore.reg'
    & cmd.exe /c "reg export `"$RegKey`" `"$pre`" /y >nul 2>&1"
    $ok = Restore-Reg $regFile $existed
    Log ("Registry restore ok: {0}; hash now {1}" -f $ok, (Get-FileHash -LiteralPath $regFile).Hash)
    foreach ($l in $script:Lines) { if ($l -like 'Registry:*') { Add-Content -LiteralPath $RawFile -Value $l -Encoding ASCII } }
}
$newReports = @(Reports | Where-Object { $script:ReportsAtStart -notcontains $_ })
Log ("bug reports during the run: {0} {1}" -f $newReports.Count, ($newReports -join ', '))
exit $fails

<#
.SYNOPSIS
    Backlog item heap-corruption-after-f3-on-a-32-000-character-path: F3 (and Copy Full Name) on a
    file whose full path has 1,000 / 10,000 / 32,000 characters - the program must stay alive, show
    no fatal window and end cleanly.

.DESCRIPTION
    Fixture under %TEMP%\tchc: a chain of 100-character folders so that the file's full path has
    exactly L characters (file name 50 characters, as the test of 2026-12-20). The file holds the
    same text as that test (a line "relpath=..." about L characters long) or, for the rows with
    suffix "s", one short line. The left panel starts in the chain's base (-l refuses a path over
    MAX_PATH) and goes down with Home, Down, Enter per level (as the test of 2026-12-20); the
    location is checked through Change Directory. Home + Down focuses the file, then (rows with
    suffix "c", only with -Clipboard) command 709 (copy full name), then command 742 (F3). The probe
    waits Wait seconds after the viewer window appears and records its class, the length of its
    title, fatal windows, whether the process lived, and the exit code.
    MUST run through tools\run_on_hidden_desktop.ps1 (or inside Windows Sandbox with
    TC_PROBE_ALLOW_VISIBLE_DESKTOP=1). Registry exported, restored and verified.
    The hidden desktop shares the clipboard of the user's window station: command 709 replaces the
    user's clipboard - the "c" rows run only with -Clipboard (in Windows Sandbox, or when the
    caller saves and restores the clipboard), else they are NOT DRIVEN.
    -KeepReports <dir>: the program's bug reports of the rows are copied there before they are removed.
    Feature 515 rows (.602: in the default text-mode masks, claimed by no plug-in viewer - the
    internal viewer in text mode, which asks about a line over 10,000 characters):
      I - F3, the long-line question answered No;
      Q - the question open, WM_CLOSE to the viewer (the item's test driver did this);
      X - the question open, WM_CLOSE to the main window (the program's exit);
      D / M - the Find dialog / the context menu open, WM_CLOSE to the viewer;
      S / E / P - no loop: WM_SYSCOMMAND SC_CLOSE, the Exit command, WM_CLOSE.
      K / Y / Z - the Find "Cannot find the string" box (only OK) open: WM_CLOSE to the viewer (the box
          waits for the person), to the main window (the exit ends it), the same for a ZIP member
          viewed from the disk cache (no copy left in TEMP) - review 3.
    A row that fails starts the next one from the registry backup again (a crash corrupts the
    configuration).
    Exit code = number of FAIL rows.
#>
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$Exe,
    [Parameter(Mandatory = $true)][string]$Repo,
    [string]$Label,
    [string]$OutFile,
    [string[]]$Only,
    [int]$Repeat = 1,
    [int]$Wait = 8,
    [switch]$KeepFixture,
    [switch]$Clipboard,
    [string]$KeepReports
)
$ErrorActionPreference = 'Stop'
$Exe = (Resolve-Path -LiteralPath $Exe).Path
if ($Only) { $Only = @($Only | ForEach-Object { $_ -split ',' } | ForEach-Object { $_.Trim() } | Where-Object { $_ }) }
function Want([string]$n) { return (-not $Only) -or (@($Only | Where-Object { $n -eq $_ }).Count -gt 0) }
$exeName = [IO.Path]::GetFileNameWithoutExtension($Exe)
$others = @(Get-Process $exeName -ErrorAction SilentlyContinue)
if ($others.Count) { Write-Output ('REFUSED: {0}.exe already runs' -f $exeName); exit 99 }
# a normal-edition copy of the maintainer shares the registry key: never run (or restore) while one runs;
# a portable copy (private hive) and copies of the build tree are no conflict
function Foreign {
    return @(Get-CimInstance Win32_Process -Filter "Name='tandemcommander.exe'" | Where-Object {
            $_.ExecutablePath -and -not $_.ExecutablePath.StartsWith((Split-Path $Exe), [StringComparison]::OrdinalIgnoreCase) -and
            -not (Test-Path -LiteralPath (Join-Path (Split-Path $_.ExecutablePath) 'README-portable.txt')) })
}
if ((Foreign).Count) { Write-Output 'REFUSED: a normal-edition Tandem Commander of the user runs'; exit 98 }
$script:Abort = $false

. (Join-Path $Repo 'specs\098-long-path-overruns\probe\fix_probe_lib.ps1')
$Root = $TempRoot + '\tchc'
$StartDir = $Root + '\start'
if ($KeepReports) {
    New-Item -ItemType Directory -Force $KeepReports | Out-Null
    # the library's Take-Reports with a copy of every new report kept first
    $libTake = ${function:Take-Reports}
    ${function:Take-Reports} = {
        param($Before)
        foreach ($n in @((Reports) | Where-Object { $Before -notcontains $_ })) { Copy-Item -LiteralPath (Join-Path $ReportDir $n) -Destination $KeepReports -Force -ErrorAction SilentlyContinue }
        & $libTake $Before
    }
}

function Make-Chain([string]$Base, [int]$DirLen) {
    $cur = $Base; $i = 0
    while ($DirLen - $cur.Length - 1 -gt 100) {
        $i++; $cur = $cur + '\' + (('{0:D4}' -f $i) + ('abcdefghij' * 10)).Substring(0, 100)
    }
    $rest = $DirLen - $cur.Length - 1
    if ($rest -gt 0) { $i++; $cur = $cur + '\' + (('{0:D4}' -f $i) + ('abcdefghij' * 10)).Substring(0, $rest) }
    NewDir $cur
    return $cur
}

function Make-Fixture([int]$L, [string]$Kind, [string]$Ext) {
    $base = $Root + '\L' + $L + $Kind + $Ext.TrimStart('.')
    $dir = Make-Chain $base ($L - 51)
    $leaf = ('F' + $L + '_' + ('abcdefghij' * 6)).Substring(0, 50 - $Ext.Length) + $Ext
    $file = $dir + '\' + $leaf
    if ($Kind -eq 's') { $text = "short text`r`n" }
    elseif ($Kind -eq 'w') { $text = "first line`r`n" + ('x' * 12000) + "`r`nlast line`r`n" }   # one line of 12,000 characters
    else {
        # the text of the test of 2026-12-20: a line "relpath=..." about L characters long
        $rel = $file.Substring($Root.Length + 1)
        $mark = 'MARKER-' + [char]0x017D + 'LU' + [char]0x0164 + 'OU' + [char]0x010C + 'K' + [char]0x00DD + '-' + [char]0x65E5 + [char]0x672C + [char]0x8A9E + '-' + [char]0xD83D + [char]0xDE00
        $text = "OSALTEST v1`r`nid=E0001`r`ncategory=longpath`r`nrelpath=$rel`r`npathlen=$($file.Length)`r`nmarker=$mark`r`nNEEDLE_ASCII_42`r`n"
    }
    [IO.File]::WriteAllBytes($LP + $file, $Utf8.GetBytes($text))
    return [pscustomobject]@{ Dir = $dir; File = $file; Base = $base; Levels = ($dir.Substring($base.Length).Split('\').Count - 1) }
}

$ViewerClass = "Salamander's Viewer Window"
$QuestionRx = 'more than 10000 characters'
function Find-Question([int]$Id) { foreach ($h in (Get-Tops $Id)) { if ([Drv098f]::Cls($h) -eq '#32770' -and (WinDesc $h) -match $QuestionRx) { return $h } }; return [IntPtr]::Zero }
function Find-Viewer([int]$Id) { foreach ($h in (Get-Tops $Id)) { if ([Drv098f]::Cls($h) -eq $ViewerClass) { return $h } }; return [IntPtr]::Zero }
function Click-Id([IntPtr]$Dlg, [int]$CtlId) { $b = Buttons $Dlg | Where-Object { [Drv098f]::GetDlgCtrlID($_) -eq $CtlId } | Select-Object -First 1; if ($b) { Click $b; return $true }; return $false }

# starts the program in the chain's base and goes down to the deepest folder; returns the pid or 0
function Start-InChain([string]$Case, $Fx) {
    # -l refuses a path over MAX_PATH: start in the chain's base and go down with Enter (as the test of 2026-12-20)
    $al = @('-t', 'THC', '-l', ('"{0}"' -f $Fx.Base), '-r', ('"{0}"' -f $StartDir), '-p', '1')
    $p = Start-Process -FilePath $Exe -ArgumentList $al -PassThru
    [void]$Started.Add($p.Id); [void]$p.Handle; $script:Procs[$p.Id] = $p; $id = $p.Id
    $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($sw.Elapsed.TotalSeconds -lt 60 -and (Test-Alive $id) -and (Get-Main $id) -eq [IntPtr]::Zero) { Start-Sleep -Milliseconds 100 }
    if ((Get-Main $id) -eq [IntPtr]::Zero) {
        $w = @(Get-Tops $id | ForEach-Object { WinDesc $_ }) -join ' || '
        Row $Case 'START' 'FAIL' ('no main window; windows: ' + $w); return @($id, $false)
    }
    try { [void]$p.WaitForInputIdle(30000) } catch { }
    Start-Sleep -Milliseconds 1500
    for ($lv = 0; $lv -lt $Fx.Levels -and (Test-Alive $id); $lv++) {
        Key $id 0x24; Key $id 0x28; Key $id 0x0D
        if ($lv % 50 -eq 49) { $f = Fatal-Win $id; if ($f) { Row $Case 'DIVE' 'FAIL' ('at level ' + ($lv + 1) + ': ' + $f); return @($id, $false) } }
    }
    $loc = Get-Loc $id
    if ($loc -cne $Fx.Dir) { Row $Case 'PANEL' 'NOT DRIVEN' ('the panel is not in the deepest folder: ' + (Tail $loc 60) + ' (length ' + $loc.Length + ')'); return @($id, $false) }
    Key $id 0x24; Key $id 0x28
    Start-Sleep -Milliseconds 300
    return @($id, $true)
}

# V rows: F3 (after 709 with -Clipboard for "c" rows); the question, if any, answered No; the viewer closed
function Run-View([string]$Case, $Fx, [bool]$Clip) {
    if ($Clip -and -not $Clipboard) { Row $Case 'F3' 'NOT DRIVEN' 'command 709 would replace the user''s clipboard (run with -Clipboard in Windows Sandbox)'; return }
    $id = 0; $before = Reports; $fatal = $null
    try {
        $r = Start-InChain $Case $Fx; $id = $r[0]; if (-not $r[1]) { return }
        $clipNote = ''
        if ($Clip) {
            try { Set-Clipboard -Value 'tchc-empty' } catch { }
            Post-Cmd (Get-Main $id) 709; Start-Sleep -Milliseconds 800; $fatal = Fatal-Win $id
            # review 2 of 515: the clipboard must hold the whole name, not only "no crash"
            $cb = $null; try { $cb = Get-Clipboard -Raw } catch { }
            if ($null -ne $cb) { $cb = $cb.TrimEnd("`r", "`n") }
            $clipOk = ($null -ne $cb) -and ($cb -ceq $Fx.File)
            $clipNote = ("; clipboard {0} chars, the whole name {1}" -f $(if ($null -eq $cb) { -1 } else { $cb.Length }), $clipOk)
            if (-not $clipOk) { Row $Case 'CLIP' 'FAIL' ("Copy Full Name: expected {0} chars, got {1}" -f $Fx.File.Length, $(if ($null -eq $cb) { 'nothing' } else { '' + $cb.Length + ' chars: ' + (Tail $cb 60) })) }
        }
        $known = Get-Tops $id
        Post-Cmd (Get-Main $id) 742
        $w = Wait-NewWin $id $known 15
        $sw = [Diagnostics.Stopwatch]::StartNew()
        while ($sw.Elapsed.TotalSeconds -lt $Wait -and (Test-Alive $id) -and -not $fatal) { $fatal = Fatal-Win $id; Start-Sleep -Milliseconds 200 }
        $q = Find-Question $id; $asked = $q -ne [IntPtr]::Zero
        if ($asked) { [void](Click-Id $q 7); Start-Sleep -Milliseconds 1500 }   # No: text mode
        $v = Find-Viewer $id
        $alive = Test-Alive $id
        if (-not $fatal) { $fatal = Fatal-Win $id }
        $tl = -1; if ($v -ne [IntPtr]::Zero) { $tl = ([Drv098f]::Txt($v)).Length }
        $cls = '-'; if ($w -ne [IntPtr]::Zero -and [Drv098f]::IsWindow($w)) { $cls = [Drv098f]::Cls($w) }
        Row $Case 'F3' (V ($alive -and -not $fatal -and ($v -ne [IntPtr]::Zero -or $cls -ne '-'))) ("first window '{0}'; internal viewer {1} (title {2} chars); long-line question {3}; alive {4}{5}{6}" -f $cls, ($v -ne [IntPtr]::Zero), $tl, $asked, $alive, $clipNote, $(if ($fatal) { '; FATAL: ' + $fatal } else { '' }))
        foreach ($h in @(Get-Tops $id | Where-Object { [Drv098f]::Cls($_) -ne $MainClass -and [Drv098f]::Cls($_) -ne '#32770' })) { [void][Drv098f]::PostMessageW($h, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero) }
        Start-Sleep -Milliseconds 1500
        if (-not $fatal) { $fatal = Fatal-Win $id }
        End-Row $Case $id $fatal $before; $id = 0
    }
    catch { Row $Case 'ERROR' 'FAIL' ($_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
    finally { if ($id) { End-Row $Case $id $fatal $before } }
}

# Q rows: F3, the long-line question open, then WM_CLOSE to the viewer window (the item's driver did this);
# PASS = no crash, the viewer and the question gone within 3 s, the main window answers, F3 works again, exit 0
# X rows: F3, the question open, then WM_CLOSE to the main window; PASS = exit code 0 within 30 s, no crash
# report, and the next start loads the configuration (no "configuration ... corrupted" box)
function Run-Close([string]$Case, $Fx, [string]$Target) {
    $id = 0; $before = Reports; $fatal = $null
    try {
        $r = Start-InChain $Case $Fx; $id = $r[0]; if (-not $r[1]) { return }
        Post-Cmd (Get-Main $id) 742
        $q = [IntPtr]::Zero; $sw = [Diagnostics.Stopwatch]::StartNew()
        while ($sw.Elapsed.TotalSeconds -lt 20 -and (Test-Alive $id) -and $q -eq [IntPtr]::Zero) { $q = Find-Question $id; Start-Sleep -Milliseconds 200 }
        $v = Find-Viewer $id
        if ($q -eq [IntPtr]::Zero -or $v -eq [IntPtr]::Zero) { Row $Case 'QUESTION' 'NOT DRIVEN' ("the long-line question did not appear (viewer window {0}); windows: {1}" -f ($v -ne [IntPtr]::Zero), ((@(Get-Tops $id | ForEach-Object { WinDesc $_ })) -join ' || ')); End-Row $Case $id $null $before; $id = 0; return }
        Start-Sleep -Milliseconds 500
        if ($Target -eq 'viewer') {
            [void][Drv098f]::PostMessageW($v, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero)
            $sw = [Diagnostics.Stopwatch]::StartNew()
            while ($sw.Elapsed.TotalSeconds -lt 3 -and (Test-Alive $id) -and ([Drv098f]::IsWindow($v) -or [Drv098f]::IsWindow($q))) { $fatal = Fatal-Win $id; if ($fatal) { break }; Start-Sleep -Milliseconds 100 }
            $gone = -not [Drv098f]::IsWindow($v) -and -not [Drv098f]::IsWindow($q); $secs = $sw.Elapsed.TotalSeconds
            Start-Sleep -Milliseconds 1500
            if (-not $fatal) { $fatal = Fatal-Win $id }
            $alive = Test-Alive $id
            $resp = $alive -and [Drv098f]::Send((Get-Main $id), 0, 0, 0, 10000)
            $again = $false
            if ($resp -and -not $fatal) {
                $known = Get-Tops $id; Post-Cmd (Get-Main $id) 742
                $w2 = Wait-NewWin $id $known 15; $again = $w2 -ne [IntPtr]::Zero
                Start-Sleep -Milliseconds 1500
                $q2 = Find-Question $id; if ($q2 -ne [IntPtr]::Zero) { [void](Click-Id $q2 7); Start-Sleep -Milliseconds 1500 }
                $v2 = Find-Viewer $id; if ($v2 -ne [IntPtr]::Zero) { [void][Drv098f]::PostMessageW($v2, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero); Start-Sleep -Milliseconds 1500 }
                if (-not $fatal) { $fatal = Fatal-Win $id }
            }
            Row $Case 'CLOSEVIEW' (V ($alive -and -not $fatal -and $gone -and $resp -and $again)) ("viewer and question gone {0} (after {1:N1} s); alive {2}; main answers {3}; F3 again {4}{5}" -f $gone, $secs, $alive, $resp, $again, $(if ($fatal) { '; FATAL: ' + $fatal } else { '' }))
            End-Row $Case $id $fatal $before; $id = 0
        }
        else {
            [void][Drv098f]::PostMessageW((Get-Main $id), 0x0010, [IntPtr]::Zero, [IntPtr]::Zero)
            $sw = [Diagnostics.Stopwatch]::StartNew(); $extra = @()
            while ($sw.Elapsed.TotalSeconds -lt 30 -and (Test-Alive $id)) {
                $f = Fatal-Win $id; if ($f) { $fatal = $f; break }
                Start-Sleep -Milliseconds 200
            }
            $alive = Test-Alive $id
            $ec = '-'; if ($alive) { Kill-Mine $id; $ec = 'still running after 30 s - ended by the probe' } else { $ec = ExitCodeOf $id }
            $id = 0
            Start-Sleep -Milliseconds 400
            $rep = @(Take-Reports $before)
            # the next start: the configuration must load
            $al = @('-t', 'THC', '-l', ('"{0}"' -f $StartDir), '-r', ('"{0}"' -f $StartDir), '-p', '1')
            $p = Start-Process -FilePath $Exe -ArgumentList $al -PassThru
            [void]$Started.Add($p.Id); [void]$p.Handle; $script:Procs[$p.Id] = $p; $id2 = $p.Id
            $sw = [Diagnostics.Stopwatch]::StartNew()
            while ($sw.Elapsed.TotalSeconds -lt 30 -and (Test-Alive $id2) -and (Get-Main $id2) -eq [IntPtr]::Zero) { Start-Sleep -Milliseconds 100 }
            $restart = (Get-Main $id2) -ne [IntPtr]::Zero
            $boxes = @(Get-Tops $id2 | Where-Object { [Drv098f]::Cls($_) -eq '#32770' } | ForEach-Object { WinDesc $_ })
            Kill-Mine $id2
            $ok = (-not $fatal) -and ($ec -eq '0x00000000') -and ($rep.Count -eq 0) -and $restart -and ($boxes.Count -eq 0)
            Row $Case 'EXIT' (V $ok) ("exit {0}; new reports {1}{2}; next start: main window {3}, boxes {4}{5}" -f $ec, $rep.Count, $(if ($rep.Count) { ' [' + ($rep -join ' ;; ') + ']' } else { '' }), $restart, $(if ($boxes.Count) { $boxes -join ' || ' } else { 'none' }), $(if ($fatal) { '; FATAL: ' + $fatal } else { '' }))
        }
    }
    catch { Row $Case 'ERROR' 'FAIL' ($_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
    finally { if ($id) { End-Row $Case $id $fatal $before } }
}

# feature 515, more of the viewer's own loops - F3 on a short file, then:
#   find   - the Find dialog open (command CM_FINDSET), WM_CLOSE to the viewer
#   menu   - the context menu open (WM_RBUTTONDOWN), WM_CLOSE to the viewer
#   syscmd - no loop, WM_SYSCOMMAND SC_CLOSE (Alt+F4, the X button: DefWindowProc sends WM_CLOSE from inside it)
#   exit   - no loop, the viewer's Exit command (CM_EXIT)
#   plain  - no loop, WM_CLOSE (closes at once, as before)
# PASS = the viewer and the loop's window gone within 3 s, alive, main window answers, F3 works again, exit 0
function Run-Loop([string]$Case, $Fx, [string]$Kind) {
    $id = 0; $before = Reports; $fatal = $null
    try {
        $r = Start-InChain $Case $Fx; $id = $r[0]; if (-not $r[1]) { return }
        Post-Cmd (Get-Main $id) 742
        $v = [IntPtr]::Zero; $sw = [Diagnostics.Stopwatch]::StartNew()
        while ($sw.Elapsed.TotalSeconds -lt 15 -and (Test-Alive $id) -and $v -eq [IntPtr]::Zero) { $v = Find-Viewer $id; Start-Sleep -Milliseconds 200 }
        if ($v -eq [IntPtr]::Zero) { Row $Case 'VIEWER' 'NOT DRIVEN' ('no internal viewer; windows: ' + ((@(Get-Tops $id | ForEach-Object { WinDesc $_ })) -join ' || ')); End-Row $Case $id $null $before; $id = 0; return }
        Start-Sleep -Milliseconds 1500
        $lw = [IntPtr]::Zero; $loop = 'none'
        if ($Kind -eq 'find' -or $Kind -eq 'menu') {
            $known = Get-Tops $id
            if ($Kind -eq 'find') { Post-Cmd $v 6063 }
            else { [void][Drv098f]::PostMessageW($v, 0x0204, [IntPtr]2, [IntPtr](50 + 65536 * 50)) }
            $lw = Wait-NewWin $id $known 10
            if ($lw -eq [IntPtr]::Zero) { Row $Case 'LOOP' 'NOT DRIVEN' ("the {0} did not open" -f $Kind); End-Row $Case $id $null $before; $id = 0; return }
            $loop = [Drv098f]::Cls($lw)
            Start-Sleep -Milliseconds 700
        }
        switch ($Kind) {
            'syscmd' { [void][Drv098f]::PostMessageW($v, 0x0112, [IntPtr]0xF060, [IntPtr]::Zero) }
            'exit' { Post-Cmd $v 734 }   # CM_EXIT of the core (resource.rh2; 6051 is the plug-ins' value)
            default { [void][Drv098f]::PostMessageW($v, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero) }
        }
        $sw = [Diagnostics.Stopwatch]::StartNew()
        while ($sw.Elapsed.TotalSeconds -lt 3 -and (Test-Alive $id) -and ([Drv098f]::IsWindow($v) -or ($lw -ne [IntPtr]::Zero -and [Drv098f]::IsWindow($lw)))) { $fatal = Fatal-Win $id; if ($fatal) { break }; Start-Sleep -Milliseconds 100 }
        $gone = -not [Drv098f]::IsWindow($v) -and -not ($lw -ne [IntPtr]::Zero -and [Drv098f]::IsWindow($lw)); $secs = $sw.Elapsed.TotalSeconds
        Start-Sleep -Milliseconds 1500
        if (-not $fatal) { $fatal = Fatal-Win $id }
        $alive = Test-Alive $id
        $resp = $alive -and [Drv098f]::Send((Get-Main $id), 0, 0, 0, 10000)
        $again = $false
        if ($resp -and -not $fatal) {
            $known = Get-Tops $id; Post-Cmd (Get-Main $id) 742
            $w2 = Wait-NewWin $id $known 15; $again = $w2 -ne [IntPtr]::Zero
            Start-Sleep -Milliseconds 1500
            $v2 = Find-Viewer $id; if ($v2 -ne [IntPtr]::Zero) { [void][Drv098f]::PostMessageW($v2, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero); Start-Sleep -Milliseconds 1500 }
            if (-not $fatal) { $fatal = Fatal-Win $id }
        }
        Row $Case 'CLOSE' (V ($alive -and -not $fatal -and $gone -and $resp -and $again)) ("loop window '{0}'; viewer and loop gone {1} (after {2:N1} s); alive {3}; main answers {4}; F3 again {5}{6}" -f $loop, $gone, $secs, $alive, $resp, $again, $(if ($fatal) { '; FATAL: ' + $fatal } else { '' }))
        End-Row $Case $id $fatal $before; $id = 0
    }
    catch { Row $Case 'ERROR' 'FAIL' ($_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
    finally { if ($id) { End-Row $Case $id $fatal $before } }
}

# review 3 of 515 (rows written by the reviewer): the viewer's Find "Cannot find the string" box - only OK -
# open, then
#   okviewer  (K) - WM_CLOSE to the viewer: the box stays for the person (it may say where the only copy of
#                   the data is), the viewer stays; after OK the viewer closes;
#   okprogram (Y) - WM_CLOSE to the main window: the program's exit ends the box too, exit code 0, no report;
#   okzip     (Z) - the same for a member of a ZIP archive viewed from the disk cache: no copy left in TEMP.
function Open-OkBox([int]$Id, [IntPtr]$V) {
    $known = Get-Tops $Id
    Post-Cmd $V 6063
    $dlg = Wait-NewWin $Id $known 10
    if ($dlg -eq [IntPtr]::Zero) { return @([IntPtr]::Zero, 'no find dialog') }
    Start-Sleep -Milliseconds 500
    $combo = [Drv098f]::Kids($dlg) | Where-Object { [Drv098f]::Cls($_) -eq 'ComboBox' } | Select-Object -First 1
    if (-not $combo) { return @([IntPtr]::Zero, 'no combo') }
    [void][Drv098f]::SetText($combo, 'zzqNOTINFILEqzz', 5000)
    $known = Get-Tops $Id
    [void](Click-Id $dlg 1)
    $box = [IntPtr]::Zero; $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($sw.Elapsed.TotalSeconds -lt 10 -and $box -eq [IntPtr]::Zero) {
        foreach ($h in (Get-Tops $Id)) { if ([Drv098f]::Cls($h) -eq '#32770' -and -not ($known -contains $h) -and [Drv098f]::IsWindowVisible($h)) { $box = $h } }
        Start-Sleep -Milliseconds 200
    }
    return @($box, $(if ($box -ne [IntPtr]::Zero) { WinDesc $box } else { 'no box; windows: ' + ((@(Get-Tops $Id | ForEach-Object { WinDesc $_ })) -join ' || ') }))
}
function Exit-AndRestart([string]$Case, [int]$Id, $Before, [string]$Step, [string]$Extra) {
    [void][Drv098f]::PostMessageW((Get-Main $Id), 0x0010, [IntPtr]::Zero, [IntPtr]::Zero)
    $sw = [Diagnostics.Stopwatch]::StartNew(); $fatal = $null
    while ($sw.Elapsed.TotalSeconds -lt 30 -and (Test-Alive $Id)) { $f = Fatal-Win $Id; if ($f) { $fatal = $f; break }; Start-Sleep -Milliseconds 100 }
    $secs = $sw.Elapsed.TotalSeconds
    $ec = '-'; if (Test-Alive $Id) { Kill-Mine $Id; $ec = 'still running after 30 s - ended by the probe' } else { $ec = ExitCodeOf $Id }
    Start-Sleep -Milliseconds 400
    $rep = @(Take-Reports $Before)
    $al = @('-t', 'THC', '-l', ('"{0}"' -f $StartDir), '-r', ('"{0}"' -f $StartDir), '-p', '1')
    $p = Start-Process -FilePath $Exe -ArgumentList $al -PassThru
    [void]$Started.Add($p.Id); [void]$p.Handle; $script:Procs[$p.Id] = $p; $id2 = $p.Id
    $sw2 = [Diagnostics.Stopwatch]::StartNew()
    while ($sw2.Elapsed.TotalSeconds -lt 30 -and (Test-Alive $id2) -and (Get-Main $id2) -eq [IntPtr]::Zero) { Start-Sleep -Milliseconds 100 }
    $restart = (Get-Main $id2) -ne [IntPtr]::Zero
    Start-Sleep -Milliseconds 1500
    $boxes = @(Get-Tops $id2 | Where-Object { [Drv098f]::Cls($_) -eq '#32770' } | ForEach-Object { WinDesc $_ })
    Kill-Mine $id2
    $ok = (-not $fatal) -and ($ec -eq '0x00000000') -and ($rep.Count -eq 0) -and $restart -and ($boxes.Count -eq 0)
    return @($ok, ("exit {0} after {1:N1} s; new reports {2}{3}; next start: main window {4}, boxes {5}{6}{7}" -f $ec, $secs, $rep.Count, $(if ($rep.Count) { ' [' + ($rep -join ' ;; ') + ']' } else { '' }), $restart, $(if ($boxes.Count) { $boxes -join ' || ' } else { 'none' }), $Extra, $(if ($fatal) { '; FATAL: ' + $fatal } else { '' })))
}
function Run-OkBox([string]$Case, $Fx, [string]$Kind) {
    $id = 0; $before = Reports; $fatal = $null
    try {
        $r = Start-InChain $Case $Fx; $id = $r[0]; if (-not $r[1]) { return }
        Post-Cmd (Get-Main $id) 742
        $v = [IntPtr]::Zero; $sw = [Diagnostics.Stopwatch]::StartNew()
        while ($sw.Elapsed.TotalSeconds -lt 15 -and (Test-Alive $id) -and $v -eq [IntPtr]::Zero) { $v = Find-Viewer $id; Start-Sleep -Milliseconds 200 }
        if ($v -eq [IntPtr]::Zero) { Row $Case 'VIEWER' 'NOT DRIVEN' 'no internal viewer'; End-Row $Case $id $null $before; $id = 0; return }
        Start-Sleep -Milliseconds 1500
        $ob = Open-OkBox $id $v; $box = $ob[0]
        if ($box -eq [IntPtr]::Zero) { Row $Case 'OKBOX' 'NOT DRIVEN' $ob[1]; End-Row $Case $id $null $before; $id = 0; return }
        Out ("{0} box: {1}; buttons {2}" -f $Case, (Tail $ob[1] 90), (@(Buttons $box | ForEach-Object { [Drv098f]::GetDlgCtrlID($_) }) -join ','))
        Start-Sleep -Milliseconds 500
        if ($Kind -eq 'okviewer') {
            [void][Drv098f]::PostMessageW($v, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero)
            Start-Sleep -Milliseconds 2000
            $fatal = Fatal-Win $id
            $boxStays = [Drv098f]::IsWindow($box); $viewStays = [Drv098f]::IsWindow($v)
            [void](Click-Id $box 1)
            $sw = [Diagnostics.Stopwatch]::StartNew()
            while ($sw.Elapsed.TotalSeconds -lt 3 -and [Drv098f]::IsWindow($v)) { Start-Sleep -Milliseconds 100 }
            $gone = -not [Drv098f]::IsWindow($v); $secs = $sw.Elapsed.TotalSeconds
            Start-Sleep -Milliseconds 1000
            if (-not $fatal) { $fatal = Fatal-Win $id }
            $alive = Test-Alive $id
            Row $Case 'OKCLOSE' (V ($alive -and -not $fatal -and $boxStays -and $viewStays -and $gone)) ("after WM_CLOSE 2 s: box stays {0}, viewer stays {1}; after OK: viewer gone {2} ({3:N1} s); alive {4}{5}" -f $boxStays, $viewStays, $gone, $secs, $alive, $(if ($fatal) { '; FATAL: ' + $fatal } else { '' }))
            End-Row $Case $id $fatal $before; $id = 0
        }
        else {
            $x = Exit-AndRestart $Case $id $before 'OKEXIT' ''; $id = 0
            Row $Case 'OKEXIT' (V $x[0]) $x[1]
        }
    }
    catch { Row $Case 'ERROR' 'FAIL' ($_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
    finally { if ($id) { End-Row $Case $id $fatal $before } }
}
function Run-OkZip([string]$Case) {
    $id = 0; $before = Reports; $fatal = $null
    try {
        $zd = $Root + '\zipcase'; NewDir $zd
        $src = $Root + '\zipsrc'; NewDir $src
        [IO.File]::WriteAllText($src + '\zzrv3member.602', "short text`r`n")
        Add-Type -AssemblyName System.IO.Compression.FileSystem
        if (Test-Path ($zd + '\test.zip')) { Remove-Item ($zd + '\test.zip') }
        [IO.Compression.ZipFile]::CreateFromDirectory($src, $zd + '\test.zip')
        $t0 = Get-Date
        $Fx = [pscustomobject]@{ Dir = $zd; File = $zd + '\test.zip'; Base = $zd; Levels = 0 }
        $r = Start-InChain $Case $Fx; $id = $r[0]; if (-not $r[1]) { return }
        Key $id 0x0D; Start-Sleep -Milliseconds 800
        Key $id 0x24; Key $id 0x28; Start-Sleep -Milliseconds 300
        Post-Cmd (Get-Main $id) 742
        $v = [IntPtr]::Zero; $sw = [Diagnostics.Stopwatch]::StartNew()
        while ($sw.Elapsed.TotalSeconds -lt 15 -and (Test-Alive $id) -and $v -eq [IntPtr]::Zero) { $v = Find-Viewer $id; Start-Sleep -Milliseconds 200 }
        if ($v -eq [IntPtr]::Zero) { Row $Case 'VIEWER' 'NOT DRIVEN' ('no internal viewer; windows: ' + ((@(Get-Tops $id | ForEach-Object { WinDesc $_ })) -join ' || ')); End-Row $Case $id $null $before; $id = 0; return }
        Start-Sleep -Milliseconds 1500
        $copies0 = @(Get-ChildItem -LiteralPath $env:TEMP -Directory -ErrorAction SilentlyContinue | Where-Object { $_.LastWriteTime -ge $t0.AddSeconds(-2) -and $_.FullName -notlike ($Root + '*') } | ForEach-Object { Get-ChildItem -LiteralPath $_.FullName -Recurse -Filter 'zzrv3member.602' -ErrorAction SilentlyContinue } | ForEach-Object { $_.FullName })
        if ($copies0.Count -eq 0) { Row $Case 'CACHE' 'NOT DRIVEN' 'no disk-cache copy of the member found in TEMP'; End-Row $Case $id $null $before; $id = 0; return }
        $ob = Open-OkBox $id $v; $box = $ob[0]
        if ($box -eq [IntPtr]::Zero) { Row $Case 'OKBOX' 'NOT DRIVEN' $ob[1]; End-Row $Case $id $null $before; $id = 0; return }
        Start-Sleep -Milliseconds 500
        $x = Exit-AndRestart $Case $id $before 'ZIPEXIT' ''; $id = 0
        Start-Sleep -Milliseconds 1500
        $left = @($copies0 | Where-Object { Test-Path -LiteralPath $_ })
        Row $Case 'ZIPEXIT' (V ($x[0] -and $left.Count -eq 0)) ("{0}; disk-cache copies left in TEMP after the exit: {1}" -f $x[1], $left.Count)
        foreach ($f in $left) { Remove-Item -LiteralPath $f -Force -ErrorAction SilentlyContinue; $d = Split-Path $f; if ((Test-Path -LiteralPath $d) -and -not @(Get-ChildItem -LiteralPath $d -Force).Count) { Remove-Item -LiteralPath $d -Force -ErrorAction SilentlyContinue } }
    }
    catch { Row $Case 'ERROR' 'FAIL' ($_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
    finally { if ($id) { End-Row $Case $id $fatal $before } }
}

$backup = Join-Path $env:TEMP 'tchc_backup.reg'
$existed = Backup-Reg $backup
$restored = $false; $nf = 0; $script:FailsSeen = 0
try {
    if ([IO.Directory]::Exists($LP + $Root)) { [IO.Directory]::Delete($LP + $Root, $true) }
    NewDir $StartDir
    Set-Config
    $lpe = (Get-ItemProperty HKLM:\SYSTEM\CurrentControlSet\Control\FileSystem).LongPathsEnabled
    Out ("hcf3_probe {0}" -f $Label)
    Out ("Program : {0}" -f $Exe)
    Out ("Date    : {0}; registry key existed {1}; ACP {2}; LongPathsEnabled {3}; repeat {4}; wait {5} s" -f (Get-Date -Format 'yyyy-MM-dd HH:mm'), $existed, [Drv098f]::GetACP(), $lpe, $Repeat, $Wait)
    Out ''
    # name, path length, text kind (t = the test's text, s = short, w = a 12,000-character line), extension, action
    # (.602 is claimed by no plug-in viewer and is in the default text-mode masks like .txt: F3 opens the internal viewer in text mode, which asks about a line over 10,000 characters, also where .txt opens Code Viewer)
    $cases = @(
        @('L1000', 1000, 't', '.txt', 'view'), @('L10000', 10000, 't', '.txt', 'view'), @('L32000', 32000, 't', '.txt', 'view'),
        @('L32000s', 32000, 's', '.txt', 'view'), @('L1000c', 1000, 't', '.txt', 'clip'), @('L10000c', 10000, 't', '.txt', 'clip'),
        @('L32000c', 32000, 't', '.txt', 'clip'),
        @('I32000', 32000, 't', '.602', 'view'),
        @('Q1000', 1000, 'w', '.602', 'viewer'), @('Q32000', 32000, 't', '.602', 'viewer'),
        @('X1000', 1000, 'w', '.602', 'program'), @('X32000', 32000, 't', '.602', 'program'),
        @('D1000', 1000, 's', '.602', 'find'), @('M1000', 1000, 's', '.602', 'menu'), @('S1000', 1000, 's', '.602', 'syscmd'),
        @('E1000', 1000, 's', '.602', 'exit'), @('P1000', 1000, 's', '.602', 'plain'),
        @('K1000', 1000, 's', '.602', 'okviewer'), @('Y1000', 1000, 's', '.602', 'okprogram'), @('Z1000', 1000, 's', '.602', 'okzip'))
    $fx = @{}
    foreach ($c in $cases) {
        if (-not (Want $c[0])) { continue }
        $k = '' + $c[1] + $c[2] + $c[3]
        if (-not $fx.ContainsKey($k)) { $fx[$k] = Make-Fixture $c[1] $c[2] $c[3]; Out ("Fixture {0}: folder {1} chars, file {2} chars" -f $k, $fx[$k].Dir.Length, $fx[$k].File.Length) }
        for ($n = 1; $n -le $Repeat; $n++) {
            if ((Foreign).Count) { $script:Abort = $true; Out 'ABORTED: a normal-edition Tandem Commander of the user started - the registry is NOT restored'; break }
            $nm = $c[0] + $(if ($Repeat -gt 1) { '#' + $n } else { '' })
            # a row that failed may have left the configuration corrupted (the crash of the item does):
            # the next row starts from the backup again, so that one crash does not fail every later row
            $failsNow = @($script:Rows | Where-Object { $_.Verdict -eq 'FAIL' }).Count
            if ($failsNow -gt $script:FailsSeen) { $script:FailsSeen = $failsNow; [void](Restore-Reg $backup $existed); Set-Config }
            if ($c[4] -eq 'view' -or $c[4] -eq 'clip') { Run-View $nm $fx[$k] ($c[4] -eq 'clip') }
            elseif ($c[4] -eq 'viewer' -or $c[4] -eq 'program') { Run-Close $nm $fx[$k] $c[4] }
            elseif ($c[4] -eq 'okviewer' -or $c[4] -eq 'okprogram') { Run-OkBox $nm $fx[$k] $c[4] }
            elseif ($c[4] -eq 'okzip') { Run-OkZip $nm }
            else { Run-Loop $nm $fx[$k] $c[4] }
        }
        if ($script:Abort) { break }
    }
}
catch { Out ('PROBE ERROR: ' + $_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
finally {
    foreach ($p in @($Started)) { if (Test-Alive $p) { Stop-Process -Id $p -Force } }
    Start-Sleep -Milliseconds 600
    if ($script:Abort -or (Foreign).Count) { Out ("Registry: NOT restored (a user's copy runs) - restore from {0} when it ends" -f $backup) }
    else { $restored = Restore-Reg $backup $existed }
    if ($restored -and (Test-Path -LiteralPath $backup)) { Remove-Item -LiteralPath $backup -Force }
    if (-not $KeepFixture) { try { if ([IO.Directory]::Exists($LP + $Root)) { [IO.Directory]::Delete($LP + $Root, $true) } } catch { Out ('Fixture: ' + $_.Exception.Message) } }
    $np = @($script:Rows | Where-Object { $_.Verdict -eq 'PASS' }).Count
    $nf = @($script:Rows | Where-Object { $_.Verdict -eq 'FAIL' }).Count
    $nn = @($script:Rows | Where-Object { $_.Verdict -eq 'NOT DRIVEN' }).Count
    Out ''
    Out ("Rows: PASS {0}, FAIL {1}, NOT DRIVEN {2}. Left running: {3}; fixture removed: {4}; registry restored+identical: {5}" -f $np, $nf, $nn, @($Started | Where-Object { Test-Alive $_ }).Count, (-not [IO.Directory]::Exists($LP + $Root)), $restored)
    if ($OutFile) { [IO.File]::WriteAllLines($OutFile, [string[]]$script:Lines, (New-Object Text.ASCIIEncoding)) }
}
exit $nf

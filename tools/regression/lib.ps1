# Library of the long-path / Unicode regression suite (feature 523), dot-sourced by suite.ps1 INSIDE
# Windows Sandbox. Drives the program by window messages only (posted WM_COMMAND, sent WM_KEYDOWN to the
# panel list, wide WM_SETTEXT into dialog fields), reads results from the disk, and decides every row by
# specs/523-regression-suite/contracts/results.md: a crash (process ended, unresponsive, crash window,
# exit code, bug report, WER dump, Application-log event) always fails the row, also when it happens
# while the suite closes the program.
# Needs before dot-sourcing: $Exe (the program), $StateOut (output folder of the state), $StateName.

$ErrorActionPreference = 'Continue'
# never on the maintainer's machine: the sandbox's user is WDAGUtilityAccount
if ($env:USERNAME -ne 'WDAGUtilityAccount') {
    [Console]::Out.WriteLine('NOT RUN: the regression suite runs only inside Windows Sandbox (tools\regression\run-regression.ps1)')
    [Environment]::Exit(3)
}
Add-Type -AssemblyName System.Windows.Forms, System.Drawing
if (-not ('Tc523.Win' -as [type])) { Add-Type -Path (Join-Path $PSScriptRoot 'native.cs') -ReferencedAssemblies System.Drawing }

. (Join-Path $PSScriptRoot '..\probe_capture.ps1') # the only way a picture is taken (feature 543)

$MainClass = 'TandemCommanderMainWindowVer01'
$ListClass = 'SalamanderItemsBox'
$ViewerClass = "Salamander's Viewer Window"
$RegKey = 'HKCU\Software\Tandem Commander'
$ReportDir = Join-Path $env:LOCALAPPDATA 'Tandem Commander'
$DumpDir = 'C:\dumps'
$IgnoreClasses = 'tooltips|IME|MSCTFIME|SysShadow|ToolTip|^Shell_|GDI\+|OleMainThread|SalamanderSaveBits|UAC_InputIndicator'
$FatalRx = 'Run-Time Check|Debug Error|Assertion|Runtime Library|Stack around|bug report|problem has occurred|abnormal|has stopped|Unhandled exception|buffer overrun|Buffer is too small|heap corruption'
$CM = @{ COPY = 727; MOVE = 728; DELETE = 729; CREATEDIR = 730; EXIT = 734; COMPARE = 737; OCCUPIED = 739; REFRESH = 740; FIND = 741; VIEW = 742; RENAME = 754;
    CLIPCOPY = 773; SELECTALL = 842; UNSELECTALL = 844; PACK = 850; UNPACK = 851; CHANGEDIR = 862; LEFT_CHANGEDIR = 863; RIGHT_CHANGEDIR = 864; CLIPFULLNAME = 709; CLIPNAME = 710; CLIPFULLPATH = 711 }
# Buttons. The program speaks English (the suite sets english.slg); the shell's own windows (Recycle Bin, in
# dllhost.exe) speak the language of Windows - the sandbox has the host's. English and Czech are recognised;
# a window with buttons of another language is closed (WM_CLOSE, recorded in the row).
$ProgressRx = '^(Cancel|Stop|Pause|Resume|More details|Fewer details|Zru\u0161it|Zastavit|Pozastavit|Pokra\u010dovat|Dal\u0161\u00ed podrobnosti|M\u00e9n\u011b podrobnost\u00ed)$'
$PauseRx = '^(Pause|Resume|Pozastavit)$'
# an error is skipped (Skip all first), a question is answered Yes (Yes to all first) - e.g. the worker's
# "directory is not empty, delete it?" offers Yes / All / Skip / Skip all
$AnswerRx = @('^(Skip all|P\u0159esko\u010dit v\u0161e)$', '^(Skip|P\u0159esko\u010dit)$', '^(Yes to all|Ano pro v\u0161echny)$', '^All$', '^(Yes|Ano)$',
    '^Overwrite all$', '^Overwrite$', '^(Ignore|Ignorovat)$', '^OK$', '^(Close|Zav\u0159\u00edt)$', '^(Continue|Pokra\u010dovat)$')
$AnswerYesFirstRx = @('^(Yes to all|Ano pro v\u0161echny)$', '^All$', '^(Yes|Ano)$', '^Overwrite all$', '^Overwrite$',
    '^(Skip all|P\u0159esko\u010dit v\u0161e)$', '^(Skip|P\u0159esko\u010dit)$', '^(Ignore|Ignorovat)$', '^OK$', '^(Close|Zav\u0159\u00edt)$', '^(Continue|Pokra\u010dovat)$')
$YesRx = '^(Yes|Ano|OK)$'
$VK = @{ HOME = 0x24; END = 0x23; DOWN = 0x28; UP = 0x26; RETURN = 0x0D; BACK = 0x08; TAB = 0x09 }

function Esc([string]$s) { return [Tc523.LP]::Esc($s) }
function Log([string]$m) {
    $line = '{0:HH:mm:ss.fff} {1}' -f (Get-Date), $m
    [IO.File]::AppendAllText((Join-Path $StateOut 'suite.log'), $line + "`r`n", (New-Object Text.UTF8Encoding($false)))
}
function Shot([string]$name, [IntPtr]$h) {
    $name = ($name -replace '[^A-Za-z0-9_.-]', '_'); if ($name.Length -gt 100) { $name = $name.Substring(0, 100) }
    $dir = Join-Path $StateOut 'shots'; [void][IO.Directory]::CreateDirectory($dir)
    $p = Join-Path $dir "$name.png"
    try { if (Save-ProbeCapture -Hwnd $h -Path $p) { return $p } } catch {}
    return ''
}
function Wait-Until([scriptblock]$cond, [double]$sec = 10, [int]$pollMs = 200) {
    $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($sw.Elapsed.TotalSeconds -lt $sec) { try { if (& $cond) { return $true } } catch {}; Start-Sleep -Milliseconds $pollMs }
    return $false
}

# ---------------- windows of the program
function Alive($app) { return (-not $app.P.HasExited) }
# the program's visible top-level windows, and those of the system's COM surrogates (dllhost.exe): since
# feature 518 a delete to the Recycle Bin runs in the surrogate, so the shell's questions and progress
# windows of that operation belong to dllhost, not to the program
function Get-Tops($app) {
    if ($app.P.HasExited) { return @() }
    $ids = @([uint32]$app.Id) + @(Get-Process -Name dllhost -ErrorAction SilentlyContinue | ForEach-Object { [uint32]$_.Id })
    return @($ids | ForEach-Object { [Tc523.Win]::Top($_) } | Where-Object { [Tc523.Win]::Cls($_) -notmatch $IgnoreClasses })
}
function Get-Main($app) { foreach ($h in [Tc523.Win]::Top([uint32]$app.Id)) { if ([Tc523.Win]::Cls($h) -eq $MainClass) { return $h } }; return [IntPtr]::Zero }
function Get-Others($app) { return @(Get-Tops $app | Where-Object { [Tc523.Win]::Cls($_) -ne $MainClass }) }
function Kids-Text([IntPtr]$h) {
    $parts = @()
    foreach ($c in [Tc523.Win]::Kids($h)) {
        if (-not [Tc523.Win]::IsWindowVisible($c)) { continue }
        $t = [Tc523.Win]::Text($c, 2000)
        if ($t) { $parts += ('[{0} {1}] {2}' -f [Tc523.Win]::Cls($c), [Tc523.Win]::GetDlgCtrlID($c), (Esc ($t -replace '\s+', ' '))) }
    }
    $r = $parts -join ' | '; if ($r.Length -gt 900) { $r = $r.Substring(0, 450) + ' ... ' + $r.Substring($r.Length - 400) }
    return $r
}
# the shell's own windows (Recycle Bin questions and progress in dllhost.exe, feature 518) draw their texts and
# buttons in a DirectUIHWND - no child windows; they are read and pressed through UI Automation
Add-Type -AssemblyName UIAutomationClient, UIAutomationTypes
function Has-DirectUI([IntPtr]$h) { return (@([Tc523.Win]::Kids($h) | Where-Object { [Tc523.Win]::Cls($_) -eq 'DirectUIHWND' }).Count -gt 0) }
function Uia-Elements([IntPtr]$h, $type) {
    try {
        $ae = [Windows.Automation.AutomationElement]::FromHandle($h)
        $c = New-Object Windows.Automation.PropertyCondition([Windows.Automation.AutomationElement]::ControlTypeProperty, $type)
        return @($ae.FindAll([Windows.Automation.TreeScope]::Descendants, $c) | Where-Object { -not $_.Current.IsOffscreen })
    }
    catch { return @() }
}
function Uia-Buttons([IntPtr]$h) { return @(Uia-Elements $h ([Windows.Automation.ControlType]::Button) | Where-Object { $_.Current.IsEnabled -and $_.Current.Name }) }
function Uia-Texts([IntPtr]$h) {
    $t = @(Uia-Elements $h ([Windows.Automation.ControlType]::Text) | ForEach-Object { $_.Current.Name } | Where-Object { $_ })
    $b = @(Uia-Buttons $h | ForEach-Object { '<' + $_.Current.Name + '>' })
    return ((@($t) + @($b)) -join ' | ')
}
function Describe([IntPtr]$h) {
    $t = [Tc523.Win]::Text($h, 2000); if ($t.Length -gt 120) { $t = '...' + $t.Substring($t.Length - 120) }
    $k = Kids-Text $h
    if (Has-DirectUI $h) { $u = Uia-Texts $h; if ($u.Length -gt 600) { $u = $u.Substring(0, 600) + ' ...' }; $k = ($k + ' | [uia] ' + (Esc ($u -replace '\s+', ' '))) }
    return ("[{0} '{1}'] {2}" -f [Tc523.Win]::Cls($h), (Esc $t), $k)
}
function Buttons([IntPtr]$h) { return @([Tc523.Win]::Kids($h) | Where-Object { [Tc523.Win]::Cls($_) -eq 'Button' -and [Tc523.Win]::IsWindowVisible($_) -and [Tc523.Win]::IsWindowEnabled($_) }) }
function Btn-Text([IntPtr]$b) { return ([Tc523.Win]::Text($b, 2000) -replace '&', '') }
# the texts of every button a window offers: its Button children, else the DirectUI buttons
function Button-Texts([IntPtr]$h) {
    $w = @(Buttons $h | ForEach-Object { Btn-Text $_ })
    if ($w.Count -eq 0 -and (Has-DirectUI $h)) { $w = @(Uia-Buttons $h | ForEach-Object { $_.Current.Name -replace '&', '' }) }
    return $w
}
function Click([IntPtr]$b) { [void][Tc523.Win]::Post($b, 0x00F5, 0, 0) }   # BM_CLICK
function Click-Rx([IntPtr]$h, [string]$rx) {
    foreach ($b in (Buttons $h)) { if ((Btn-Text $b) -match $rx) { Log ("CLICK '{0}' in {1}" -f (Btn-Text $b), [Tc523.Win]::Cls($h)); Click $b; return $true } }
    if (Has-DirectUI $h) {
        foreach ($e in (Uia-Buttons $h)) {
            $n = $e.Current.Name -replace '&', ''
            if ($n -match $rx) {
                Log ("CLICK (uia) '{0}' in {1}" -f $n, [Tc523.Win]::Cls($h))
                try { $e.GetCurrentPattern([Windows.Automation.InvokePattern]::Pattern).Invoke(); return $true } catch { Log ('uia invoke failed: ' + $_.Exception.Message) }
            }
        }
    }
    return $false
}
function Field([IntPtr]$dlg, [int]$id) {
    $c = @([Tc523.Win]::Kids($dlg) | Where-Object { [Tc523.Win]::GetDlgCtrlID($_) -eq $id -and ([Tc523.Win]::Cls($_) -match '^(ComboBox|Edit)$') })
    $v = @($c | Where-Object { [Tc523.Win]::IsWindowVisible($_) }); if ($v.Count) { return $v[0] }; if ($c.Count) { return $c[0] }
    return [IntPtr]::Zero
}
function Set-Field([IntPtr]$dlg, [int]$id, [string]$text) {
    $f = Field $dlg $id
    if ($f -eq [IntPtr]::Zero) { return $false }
    [void][Tc523.Win]::SetText($f, $text, 5000)
    $back = [Tc523.Win]::Text($f, 5000)
    if ($back -cne $text) { Log ("SETTEXT mismatch id={0}: wanted '{1}' got '{2}'" -f $id, (Esc $text), (Esc $back)) }
    return ($back -ceq $text)
}
function Wait-NewWin($app, $known, [double]$sec = 10) {
    $script:__nw = [IntPtr]::Zero
    [void](Wait-Until { foreach ($h in (Get-Tops $app)) { if ($known -notcontains $h) { $script:__nw = $h; return $true } }; return (-not (Alive $app)) } $sec 100)
    if ($script:__nw -ne [IntPtr]::Zero) { Start-Sleep -Milliseconds 400 }
    return $script:__nw
}
function Fatal-Win($app) {
    foreach ($h in (Get-Others $app)) { $d = Describe $h; if ($d -match $FatalRx) { return $d } }
    return $null
}

# ---------------- input
function Left-List($app) {
    $m = Get-Main $app; if ($m -eq [IntPtr]::Zero) { return [IntPtr]::Zero }
    $lists = @([Tc523.Win]::Kids($m) | Where-Object { [Tc523.Win]::Cls($_) -eq $ListClass -and [Tc523.Win]::IsWindowVisible($_) })
    if ($lists.Count -eq 0) { return [IntPtr]::Zero }
    return ($lists | Sort-Object { $r = New-Object Tc523.Win+RECT; [void][Tc523.Win]::GetWindowRect($_, [ref]$r); $r.Left } | Select-Object -First 1)
}
function Key($app, [int]$vk) {   # synchronous: returns when the key was handled (or after 30 s)
    $l = Left-List $app; if ($l -eq [IntPtr]::Zero) { return }
    [void][Tc523.Win]::Send($l, 0x0100, $vk, 1, 30000)
    [void][Tc523.Win]::Send($l, 0x0101, $vk, 0xC0000001, 30000)
}
function Cmd($app, [int]$id) { Log "CMD $id"; [void][Tc523.Win]::Post((Get-Main $app), 0x0111, $id, 0) }
function Sync($app) { return [Tc523.Win]::Send((Get-Main $app), 0, 0, 0, 30000) }   # WM_NULL: the main thread is back in its loop

# ---------------- configuration and evidence
function Reports { return @(Get-ChildItem -LiteralPath $ReportDir -Filter 'TC*.TXT' -ErrorAction SilentlyContinue | ForEach-Object { $_.Name }) }
function Dumps { return @(Get-ChildItem -LiteralPath $DumpDir -File -ErrorAction SilentlyContinue | ForEach-Object { $_.Name }) }
function Crash-Events([datetime]$since) {
    return @(Get-WinEvent -FilterHashtable @{ LogName = 'Application'; StartTime = $since.AddSeconds(-1) } -ErrorAction SilentlyContinue |
        Where-Object { $_.ProviderName -in 'Application Error', 'Application Hang', 'Windows Error Reporting' -and $_.Message -match 'tandemcommander\.exe' } |
        ForEach-Object { '{0:HH:mm:ss} [{1} {2}] {3}' -f $_.TimeCreated, $_.ProviderName, $_.Id, ((($_.Message -split "`n") | Select-Object -First 6 | ForEach-Object { $_.Trim() }) -join ' | ') })
}
# the configuration kept after the warm-up start is imported before every row; $script:ConfigDword holds values
# a row sets on top of it ('Configuration' subkey name -> DWORD), e.g. 'Use Recycle Bin' = 0 for a permanent delete
$script:ConfigDword = @{}
function Restore-Config {
    $f = Join-Path $env:TEMP 'tc523_config.reg'
    if (-not (Test-Path -LiteralPath $f)) { return }
    & cmd.exe /c "reg delete `"$RegKey`" /f >nul 2>&1"
    & cmd.exe /c "reg import `"$f`" >nul 2>&1"
    foreach ($k in $script:ConfigDword.Keys) { & cmd.exe /c "reg add `"$RegKey\Settings\Configuration`" /v `"$k`" /t REG_DWORD /d $($script:ConfigDword[$k]) /f >nul 2>&1" }
}

# ---------------- rows
function New-Row([string]$test, [string]$op, [string]$data) {
    return [ordered]@{ State = $StateName; Test = $test; Op = $op; Data = $data; Verdict = ''; Reasons = @(); Crash = @(); Exit = ''; Disk = ''; Dialogs = @(); Notes = @(); Sec = 0; Known = ''; T0 = (Get-Date) }
}
function Fail($r, [string]$reason) { $r.Reasons += $reason; Log "REASON $($r.Test): $reason" }

# starts the program with the left panel in $left and the right one in $right (both short, -l refuses > MAX_PATH)
function Start-Tc($r, [string]$left, [string]$right = 'C:\') {
    Restore-Config
    $r.ReportsBefore = @(Reports); $r.DumpsBefore = @(Dumps)
    $al = @('-l', ('"{0}"' -f $left.TrimEnd('\')), '-r', ('"{0}"' -f $right), '-p', '1')
    if ($left.Length -eq 3) { $al[1] = $left }
    if ($right.Length -eq 3) { $al[3] = $right }
    $p = Start-Process -FilePath $Exe -ArgumentList $al -PassThru
    [void]$p.Handle
    $app = @{ P = $p; Id = $p.Id; Row = $r }
    $ok = Wait-Until { (Get-Main $app) -ne [IntPtr]::Zero -or $p.HasExited } 60 200
    if (-not $ok -or $p.HasExited) { Fail $r 'not started: no main window'; return $app }
    try { [void]$p.WaitForInputIdle(30000) } catch {}
    [void](Sync $app)
    # a box shown at the start (plug-in warning, ...) is recorded and answered
    for ($i = 0; $i -lt 3; $i++) {
        $o = @(Get-Others $app); if ($o.Count -eq 0) { break }
        $d = Describe $o[0]; $r.Dialogs += ('at start: ' + $d); [void](Shot "$StateName`_$($r.Test)_start$i" $o[0])
        if (-not (Click-Rx $o[0] '^(OK|Close|Yes)$')) { [void][Tc523.Win]::Post($o[0], 0x0111, 1, 0) }
        Start-Sleep -Milliseconds 800
    }
    $m = Get-Main $app; [void][Tc523.Win]::ShowWindow($m, 1); [void][Tc523.Win]::MoveWindow($m, 0, 0, 1400, 900, $true)
    Start-Sleep -Milliseconds 800
    Serve $app $r 20 1   # a box the listing shows a moment later (e.g. names that differ only in normalisation)
    return $app
}

# serves the program's windows until it is quiet for $quietSec: records every window, answers questions with
# Yes (to all), errors with Skip (all) / OK; progress windows (only a Cancel button) are waited for
function Serve($app, $r, [double]$maxSec = 60, [double]$quietSec = 2, [IntPtr[]]$ignore = @()) {
    $sw = [Diagnostics.Stopwatch]::StartNew(); $quiet = $null; $seen = @{}; $answered = 0
    while ($true) {
        if ($sw.Elapsed.TotalSeconds -gt $maxSec) {
            Fail $r ("timeout: still busy after {0} s" -f $maxSec)
            $i = 0; foreach ($h in @(Get-Others $app)) { $i++; $r.Notes += ('open at the timeout: ' + (Describe $h)); [void](Shot "$StateName`_$($r.Test)_timeout$i" $h) }
            return
        }
        if (-not (Alive $app)) { return }
        $wins = @(Get-Others $app | Where-Object { $ignore -notcontains $_ })
        if ($wins.Count -eq 0) {
            $m = Get-Main $app
            $busy = ($m -ne [IntPtr]::Zero) -and -not [Tc523.Win]::IsWindowEnabled($m)
            if ($busy) { $quiet = $null; Start-Sleep -Milliseconds 300; continue }
            if ($null -eq $quiet) { $quiet = $sw.Elapsed.TotalSeconds }
            if ($sw.Elapsed.TotalSeconds - $quiet -ge $quietSec) { return }
            Start-Sleep -Milliseconds 200; continue
        }
        $quiet = $null
        foreach ($h in $wins) {
            if (-not [Tc523.Win]::IsWindow($h)) { continue }
            $d = Describe $h
            if ($d -match $FatalRx) { $r.Crash += ('crash window: ' + $d); Fail $r 'crash: window'; [void](Shot "$StateName`_$($r.Test)_fatal" $h); return }
            if (-not [Tc523.Win]::IsWindowEnabled($h)) { continue }
            $texts = @(Button-Texts $h)
            # the shell's operation window shows progress and questions in the same window: progress while no
            # button is one of the answers (its Pause / Cancel / More details texts vary by Windows version)
            $shellOp = [Tc523.Win]::Cls($h) -eq 'OperationStatusWindow'
            if ($shellOp -and @($texts | Where-Object { $t = $_; @($AnswerRx | Where-Object { $t -match $_ }).Count -gt 0 }).Count -eq 0) { Start-Sleep -Milliseconds 300; continue }
            if ($texts.Count -eq 0 -or @($texts | Where-Object { $_ -notmatch $ProgressRx }).Count -eq 0 -or @($texts -match $PauseRx).Count -gt 0) { Start-Sleep -Milliseconds 300; continue }   # progress
            $key = $h.ToInt64().ToString() + '|' + $d
            if (-not $seen.ContainsKey($key)) { $seen[$key] = $sw.Elapsed.TotalSeconds; continue }   # let it settle once
            if ($sw.Elapsed.TotalSeconds - [double]$seen[$key] -lt 0.5) { continue }
            $seen.Remove($key)
            $answered++
            if ($answered -le 40) { $r.Dialogs += $d; [void](Shot ("$StateName`_$($r.Test)_d$answered") $h); Log "DIALOG $($r.Test): $d" }
            if ($answered -gt 400) { Fail $r 'dialog loop: more than 400 windows answered'; return }
            $done = $false
            $order = $(if ([Tc523.Win]::Title($h) -match 'Error|Chyba') { $AnswerRx } else { $AnswerYesFirstRx })
            foreach ($rx in $order) {
                if (Click-Rx $h $rx) { $done = $true; break }
            }
            if (-not $done) { [void][Tc523.Win]::Post($h, 0x0010, 0, 0); Log "WM_CLOSE to an unknown window: $d" }
            Start-Sleep -Milliseconds 400
        }
        Start-Sleep -Milliseconds 200
    }
}

# opens the dialog of a command, lets $fill set it, confirms with OK and serves the operation
function Do-Op($app, $r, [int]$cmdId, [scriptblock]$fill = $null, [double]$maxSec = 600) {
    $known = @(Get-Tops $app)
    Cmd $app $cmdId
    $d = Wait-NewWin $app $known 15
    if ($d -eq [IntPtr]::Zero) { if (Alive $app) { $r.Notes += "command $cmdId opened no window" }; Serve $app $r $maxSec; return $false }
    $r.Dialogs += ('dialog: ' + (Describe $d))
    if ($fill) { $ok = & $fill $d; if ($ok -eq $false) { $r.Notes += 'the dialog field did not take the text'; } }
    if ([Tc523.Win]::IsWindow($d)) { [void][Tc523.Win]::Post($d, 0x0111, 1, 0) }
    Start-Sleep -Milliseconds 600
    Serve $app $r $maxSec
    return $true
}

# the active panel's location: the Change Directory field as the dialog opens, then Cancel
function Get-Loc($app) {
    if (-not (Alive $app)) { return '<gone>' }
    $known = @(Get-Tops $app); Cmd $app $CM.CHANGEDIR
    $d = Wait-NewWin $app $known 10
    if ($d -eq [IntPtr]::Zero) { return '<no dialog>' }
    $f = Field $d 210; $t = '<no field>'; if ($f -ne [IntPtr]::Zero) { $t = [Tc523.Win]::Text($f, 5000) }
    [void][Tc523.Win]::Post($d, 0x0111, 2, 0)
    [void](Wait-Until { -not [Tc523.Win]::IsWindow($d) -or -not [Tc523.Win]::IsWindowVisible($d) } 5 100)
    return $t
}
function Set-Loc($app, $r, [string]$path, [int]$cmdId = 862) {
    $known = @(Get-Tops $app); Cmd $app $cmdId
    $d = Wait-NewWin $app $known 10
    if ($d -eq [IntPtr]::Zero) { $r.Notes += 'Change Directory opened no window'; return $false }
    $ok = Set-Field $d 210 $path
    [void][Tc523.Win]::Post($d, 0x0111, 1, 0)
    Start-Sleep -Milliseconds 800
    Serve $app $r 60 1.5
    return $ok
}
# focuses the first item after '..' (Home, Down)
function Focus-First($app) { Key $app $VK.HOME; Key $app $VK.DOWN; Start-Sleep -Milliseconds 200 }
# walks down a chain of single sub-folders with Enter, from $start (where the panel is) to $stopAt or the deepest
function Dive($app, $r, [string]$start, [string]$stopAt = '') {
    $cur = $start; $lvl = 0
    while ($true) {
        if ($stopAt -and $cur -ceq $stopAt) { break }
        $sub = @([Tc523.LP]::Names($cur) | Where-Object { [Tc523.LP]::IsDir("$cur\$_") })
        if ($sub.Count -ne 1) { break }
        Focus-First $app; Key $app $VK.RETURN; $lvl++
        [void](Sync $app)
        $o = @(Get-Others $app)
        if ($o.Count) { Serve $app $r 20 1 }
        $exp = "$cur\$($sub[0])"
        if (-not (Alive $app)) { return $cur }
        if ($lvl % 25 -eq 0 -or $o.Count) {
            $loc = Get-Loc $app
            if ($loc.TrimEnd('\') -cne $exp) { $r.Notes += ("walk: level {0} shows '{1}' (length {2}), expected length {3}" -f $lvl, (Esc ($loc.Substring(0, [Math]::Min(80, $loc.Length)))), $loc.Length, $exp.Length); return $cur }
        }
        $cur = $exp
    }
    $loc = Get-Loc $app
    if ($loc.TrimEnd('\') -cne $cur) { $r.Notes += ("walk: ended at '{0}' (length {1}), expected length {2}" -f (Esc ($loc.Substring(0, [Math]::Min(80, $loc.Length)))), $loc.Length, $cur.Length); return '<lost>' }
    return $cur
}
function Clip-Files { $l = [Tc523.Clip]::Files(); if ($null -eq $l) { $script:ClipFormats = [Tc523.Clip]::Formats(); return @() }; return @($l) }
function Clip-Text { $t = [Tc523.Clip]::Text(); if ($null -eq $t) { return '' }; return $t }
function Clear-Clip { [void][Tc523.Clip]::Clear() }
# select all in the active panel and copy to the clipboard (CF_HDROP): the full names the program holds
function Panel-Files($app) { Clear-Clip; Cmd $app $CM.SELECTALL; [void](Sync $app); Cmd $app $CM.CLIPCOPY; [void](Sync $app); Start-Sleep -Milliseconds 600; return @(Clip-Files) }
function Selected-Files($app) { Clear-Clip; Cmd $app $CM.CLIPCOPY; [void](Sync $app); Start-Sleep -Milliseconds 600; return @(Clip-Files) }

# ends the row: checks the program, closes it (WM_CLOSE to the main window, exit boxes answered), then reads the
# crash evidence; never decides before the program has ended
function End-Row($app, $r, $known) {
    $t0 = $r.T0
    if ($app -and $app.P) {
        if (-not (Alive $app)) { Fail $r ('crash: process ended (exit 0x{0:X8})' -f $app.P.ExitCode); $r.Exit = 'ended before the close' }
        else {
            $f = Fatal-Win $app
            if ($f) { $r.Crash += ('crash window: ' + $f); Fail $r 'crash: window' }
            $m = Get-Main $app
            if (-not $f -and -not [Tc523.Win]::Send($m, 0, 0, 0, 10000)) { Fail $r 'crash: unresponsive (WM_NULL 10 s)' }
            foreach ($h in (Get-Others $app)) { $d = Describe $h; if ($d -notmatch $FatalRx) { $r.Notes += ('open at the end: ' + $d); [void](Shot "$StateName`_$($r.Test)_open" $h); [void][Tc523.Win]::Post($h, 0x0010, 0, 0) } }
            Start-Sleep -Milliseconds 500
            # the program must still run when the suite asks it to close: an end before that is never "closed"
            $ended = -not (Alive $app)
            if (-not $ended -and -not [Tc523.Win]::Post((Get-Main $app), 0x0010, 0, 0)) { Start-Sleep -Milliseconds 300; $ended = -not (Alive $app) }
            if ($ended) { Fail $r ('crash: process ended before the close (exit 0x{0:X8})' -f $app.P.ExitCode); $r.Exit = 'ended before the close' }
            $sw = [Diagnostics.Stopwatch]::StartNew()
            while (-not $ended -and $sw.Elapsed.TotalSeconds -lt 30 -and (Alive $app)) {
                foreach ($h in @(Get-Others $app)) {
                    $d = Describe $h
                    if ($d -match $FatalRx) { $r.Crash += ('crash window at the exit: ' + $d); Fail $r 'crash: window at the exit'; [void](Shot "$StateName`_$($r.Test)_exitfatal" $h); $sw = $null; break }
                    if ([Tc523.Win]::IsWindowEnabled($h) -and @(Button-Texts $h).Count -gt 0) { $r.Notes += ('at the exit: ' + $d); if (-not (Click-Rx $h $YesRx)) { [void][Tc523.Win]::Post($h, 0x0111, 1, 0) } }
                }
                if ($null -eq $sw) { break }
                Start-Sleep -Milliseconds 300
            }
            if (Alive $app) {
                Fail $r 'crash: exit - the program did not end within 30 s of the close'
                # what it waited for: every top-level window of the program and of the surrogates, also hidden ones
                $ids = @([uint32]$app.Id) + @(Get-Process -Name dllhost -ErrorAction SilentlyContinue | ForEach-Object { [uint32]$_.Id })
                foreach ($id in $ids) { foreach ($h in [Tc523.Win]::TopAll($id)) { $r.Notes += ('window at the kill (pid {0}, visible {1}): {2}' -f $id, [Tc523.Win]::IsWindowVisible($h), (Describe $h)) } }
                $r.Notes = @($r.Notes | Select-Object -First 60)
                try { $app.P.Kill() } catch {}; $r.Exit = 'killed'
            }
            elseif (-not $ended) {
                [void]$app.P.WaitForExit(5000)
                $r.Exit = ('0x{0:X8}' -f $app.P.ExitCode)
                if ($app.P.ExitCode -ne 0) { Fail $r ('crash: exit code ' + $r.Exit) }
            }
        }
    }
    Start-Sleep -Seconds 3   # WER writes its event and dump after the process ended
    foreach ($n in @(Reports | Where-Object { $r.ReportsBefore -notcontains $_ })) {
        $p = Join-Path $ReportDir $n
        $lines = @(Get-Content -LiteralPath $p -TotalCount 40 -ErrorAction SilentlyContinue | Where-Object { $_ -match 'Error Number|Description|Exception|::' } | Select-Object -First 8 | ForEach-Object { $_.Trim() })
        $r.Crash += ("bug report $n : " + ($lines -join ' / ')); Fail $r "crash: report $n"
        $kd = Join-Path $StateOut 'reports'; [void][IO.Directory]::CreateDirectory($kd); Move-Item -LiteralPath $p -Destination $kd -Force -ErrorAction SilentlyContinue
    }
    foreach ($n in @(Dumps | Where-Object { $r.DumpsBefore -notcontains $_ })) { $r.Crash += "dump $n"; Fail $r "crash: dump $n" }
    foreach ($e in @(Crash-Events $t0)) { $r.Crash += $e; Fail $r 'crash: event in the Application log' }
    Get-Process -ErrorAction SilentlyContinue | Where-Object { $_.Path -eq $Exe } | ForEach-Object { Log "leftover process $($_.Id) killed"; try { $_.Kill() } catch {} }
}

$script:Known = @()
$kf = Join-Path $PSScriptRoot 'known-failures.json'
if (Test-Path -LiteralPath $kf) { try { $script:Known = @((Get-Content -LiteralPath $kf -Raw -Encoding UTF8 | ConvertFrom-Json)) } catch { $script:Known = @() } }
# verdict by contracts/results.md and saves the row
function Save-Row($r) {
    $r.Reasons = @($r.Reasons | Select-Object -Unique)
    if ($r.Reasons.Count -eq 0) { $r.Verdict = 'PASS' }
    else {
        $r.Verdict = 'FAIL'
        $crash = @($r.Reasons | Where-Object { $_ -like 'crash:*' })
        if ($crash.Count -eq 0) {
            foreach ($k in $script:Known) {
                if ($k.test -ne $r.Test) { continue }
                if (@($k.states) -notcontains '*' -and @($k.states) -notcontains $StateName) { continue }
                if (@($r.Reasons | Where-Object { $_ -notmatch $k.match }).Count -eq 0) { $r.Verdict = 'KNOWN'; $r.Known = $k.slug; break }
            }
        }
    }
    $r.Sec = [int]((Get-Date) - $r.T0).TotalSeconds
    $o = [ordered]@{}; foreach ($k in $r.Keys) { if ($k -notin 'T0', 'ReportsBefore', 'DumpsBefore') { $o[$k] = $r[$k] } }
    $json = ($o | ConvertTo-Json -Depth 4 -Compress)
    $json = [regex]::Replace($json, '[^\x20-\x7e]', { param($m) '\u{0:x4}' -f [int][char]$m.Value })
    [IO.File]::AppendAllText((Join-Path $StateOut 'results.jsonl'), $json + "`r`n", (New-Object Text.UTF8Encoding($false)))
    Log ("ROW {0} {1} {2} | {3}" -f $r.Test, $r.Verdict, $r.Disk, ($r.Reasons -join '; '))
}
# verifies a tree against the generator's manifest; adds 'disk:' reasons
function Verify-Disk($r, [string]$root, [string]$only, [string]$manifest = 'C:\T\_manifest.csv') {
    $vd = Join-Path $StateOut 'verify'; [void][IO.Directory]::CreateDirectory($vd)
    $a = @{ Verify = $true; Root = $root; Manifest = $manifest; ReportCsv = (Join-Path $vd "$($r.Test).csv") }
    if ($only) { $a.Only = $only }
    try { $v = & (Join-Path $PSScriptRoot 'make_testdata.ps1') @a } catch { Fail $r ('disk: verification failed: ' + $_.Exception.Message); return $false }
    $r.Disk = $v.Summary
    if (-not $v.Ok) {
        # up to six differing items are named in the reason itself, so a KNOWN entry can match exactly them
        $why = 'disk: ' + $v.Summary
        if ($v.Bad.Count -le 6) { $why += ' [' + ((@($v.Bad) | ForEach-Object { $_.Trim() }) -join '; ') + ']' }
        Fail $r $why; $r.Notes += @($v.Bad | Select-Object -First 40)
    }
    return $v.Ok
}

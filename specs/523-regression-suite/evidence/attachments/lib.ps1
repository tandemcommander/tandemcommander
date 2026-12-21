# Common in-sandbox helpers (agent A5). Dot-source in Windows PowerShell 5.1 running in the user session (ExistingLogin).
# NOTE: host workstation may be locked -> SendInput is denied (ERROR_ACCESS_DENIED) and screen BitBlt fails.
# Therefore all automation is message based (WM_COMMAND / WM_SETTEXT / posted WM_KEYDOWN) and screenshots use PrintWindow.
$ErrorActionPreference = 'Continue'
Add-Type -AssemblyName System.Windows.Forms, System.Drawing, UIAutomationClient, UIAutomationTypes
if (-not ('LP' -as [type])) { Add-Type -Path C:\tools\sandbox\SbxNative.cs -ReferencedAssemblies System.Drawing }
if (-not $global:OUT) { $global:OUT = 'C:\work\out' }

function Init-Out([string]$dir) {
    $global:OUT = $dir
    New-Item -ItemType Directory -Force "$dir\screens" | Out-Null
}
function Log([string]$m) {
    $line = '{0:HH:mm:ss.fff} {1}' -f (Get-Date), $m
    [IO.File]::AppendAllText("$OUT\log.txt", $line + "`r`n", [Text.Encoding]::UTF8)
}
function Esc([string]$s) { [LP]::Escape($s) }

# ---------------- screenshots (PrintWindow)
function Shot([string]$name, [IntPtr]$hwnd) {
    $name = ($name -replace '[<>:"/\\|?*\x00-\x1f]', '_'); if ($name.Length -gt 120) { $name = $name.Substring(0, 120) }
    $p = "$OUT\screens\$name.png"
    try { if ($hwnd -ne [IntPtr]::Zero -and [Win]::Capture($hwnd, $p)) { Log "SHOT $name"; return $true } } catch { Log "SHOT $name window capture failed: $($_.Exception.InnerException.Message)" }
    try {
        $b = [System.Windows.Forms.Screen]::PrimaryScreen.Bounds
        $bmp = New-Object System.Drawing.Bitmap $b.Width, $b.Height
        $g = [System.Drawing.Graphics]::FromImage($bmp); $g.CopyFromScreen($b.Location, [System.Drawing.Point]::Empty, $b.Size); $g.Dispose()
        $bmp.Save($p, [System.Drawing.Imaging.ImageFormat]::Png); $bmp.Dispose(); Log "SHOT(screen) $name"; return $true
    } catch { Log "SHOT $name FAILED: $_"; return $false }
}
function ShotApp([string]$name, $app) {
    if (-not $app -or $app.P.HasExited) { Log "SHOTAPP ${name}: process exited"; return }
    [void](Shot $name $app.Main)
    $i = 0
    foreach ($d in Get-Dialogs $app) { $i++; [void](Shot "${name}_w$i" $d) }
}

# ---------------- windows
function Get-ProcWindows([int]$procId) { @([Win]::Top($true) | Where-Object { [Win]::Pid($_) -eq $procId }) }
function Describe-Window([IntPtr]$h, [switch]$Uia) {
    $sb = New-Object Text.StringBuilder
    [void]$sb.AppendLine("WINDOW hwnd=$h class=$([Win]::Class($h)) unicodeWnd=$([Win]::IsWindowUnicode($h)) title='$([Win]::Text($h))' esc='$(Esc ([Win]::Text($h)))'")
    foreach ($c in [Win]::Children($h)) {
        if (-not [Win]::IsWindowVisible($c)) { continue }
        $cls = [Win]::Class($c); $t = [Win]::Text($c)
        if ($t -or $cls -match 'Edit|Combo|Static|Button|progress|ListView') { [void]$sb.AppendLine("  [$cls id=$([Win]::GetDlgCtrlID($c))] '$t'" + $(if ($t -match '[^\x20-\x7e]') { "  esc='$(Esc $t)'" } else { '' })) }
    }
    if ($Uia) { [void]$sb.Append((Uia-Names $h 300)) }
    $sb.ToString()
}
function Uia-Names([IntPtr]$h, [int]$max = 300) {
    $sb = New-Object Text.StringBuilder
    try {
        $el = [System.Windows.Automation.AutomationElement]::FromHandle($h)
        $all = $el.FindAll([System.Windows.Automation.TreeScope]::Descendants, [System.Windows.Automation.Condition]::TrueCondition)
        $i = 0
        foreach ($e in $all) { $n = $e.Current.Name; if ($n) { [void]$sb.AppendLine("  uia[$($e.Current.ControlType.ProgrammaticName)] '$n'" + $(if ($n -match '[^\x20-\x7e]') { "  esc='$(Esc $n)'" } else { '' })); $i++; if ($i -ge $max) { break } } }
    } catch { [void]$sb.AppendLine("  uia failed: $_") }
    $sb.ToString()
}
# UIA: invoke first button (or toggle checkbox) whose Name matches regex; works for DirectUI dialogs without real input
function Uia-Invoke([IntPtr]$h, [string]$rx, [switch]$Toggle) {
    try {
        $el = [System.Windows.Automation.AutomationElement]::FromHandle($h)
        $ct = if ($Toggle) { [System.Windows.Automation.ControlType]::CheckBox } else { [System.Windows.Automation.ControlType]::Button }
        $cond = New-Object System.Windows.Automation.PropertyCondition([System.Windows.Automation.AutomationElement]::ControlTypeProperty, $ct)
        foreach ($e in $el.FindAll([System.Windows.Automation.TreeScope]::Descendants, $cond)) {
            if ($e.Current.Name -match $rx) {
                if ($Toggle) { $tp = $e.GetCurrentPattern([System.Windows.Automation.TogglePattern]::Pattern); if ($tp.Current.ToggleState -ne 'On') { $tp.Toggle() } }
                else { $ip = $e.GetCurrentPattern([System.Windows.Automation.InvokePattern]::Pattern); $ip.Invoke() }
                Log "UIA-INVOKE '$(Esc $e.Current.Name)'"; return $true
            }
        }
    } catch { Log "UIA-INVOKE failed: $_" }
    $false
}
function Get-Owner([IntPtr]$h) { [Win]::GetWindow($h, 4) }
function Get-MainWindow([int]$procId, [string]$classRegex = '') {
    $best = [IntPtr]::Zero; $area = 0
    foreach ($h in Get-ProcWindows $procId) {
        if ((Get-Owner $h) -ne [IntPtr]::Zero) { continue }
        $cls = [Win]::Class($h)
        if ($classRegex -and $cls -notmatch $classRegex) { continue }
        if (-not $classRegex -and ($cls -eq '#32770' -or $cls -match 'SalamanderSaveBits|tooltips|IME')) { continue }
        $r = New-Object Win+RECT; [void][Win]::GetWindowRect($h, [ref]$r)
        $a = ($r.Right - $r.Left) * ($r.Bottom - $r.Top)
        if ($a -gt $area) { $area = $a; $best = $h }
    }
    $best
}
function Get-Dialogs($app) { @(Get-ProcWindows $app.P.Id | Where-Object { $_ -ne $app.Main -and ([Win]::Class($_) -notmatch 'tooltips|IME|MSCTFIME|SysShadow|ToolTip|^Shell_|GDI\+|OleMainThread|SalamanderSaveBits') }) }
function Wait-Until([scriptblock]$cond, [double]$timeoutSec = 10, [int]$pollMs = 200) {
    $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($sw.Elapsed.TotalSeconds -lt $timeoutSec) { try { if (& $cond) { return $true } } catch {}; Start-Sleep -Milliseconds $pollMs }
    return $false
}
function Wait-NewWindow($app, [IntPtr[]]$known, [double]$timeoutSec = 8) {
    $script:__nw = [IntPtr]::Zero
    [void](Wait-Until { foreach ($d in Get-Dialogs $app) { if ($known -notcontains $d) { $script:__nw = $d; return $true } }; $false } $timeoutSec 150)
    $script:__nw
}
function Is-Responsive($app) { (-not $app.P.HasExited) -and (-not [Win]::IsHungAppWindow($app.Main)) }

# ---------------- message based input
function Cmd($app, [int]$id) { Log "CMD $id"; [void][Win]::Post($app.Main, 0x0111, $id, 0) }
function Key([IntPtr]$h, [int]$vk, [int]$sleepMs = 150) { [Win]::Key($h, $vk); Start-Sleep -Milliseconds $sleepMs }
function Find-Child([IntPtr]$dlg, [string]$classRegex, [string]$textRegex = '', [int]$id = -1) {
    foreach ($c in [Win]::Children($dlg)) {
        if (-not [Win]::IsWindowVisible($c)) { continue }
        if ($classRegex -and ([Win]::Class($c) -notmatch $classRegex)) { continue }
        if ($id -ge 0 -and [Win]::GetDlgCtrlID($c) -ne $id) { continue }
        if ($textRegex -and ([Win]::Text($c) -notmatch $textRegex)) { continue }
        return $c
    }
    [IntPtr]::Zero
}
function Click-Button([IntPtr]$dlg, [string]$textRegex, [switch]$Bm) {
    $b = Find-Child $dlg 'Button' $textRegex
    if ($b -eq [IntPtr]::Zero) { return $false }
    Log "CLICK '$([Win]::Text($b))' id=$([Win]::GetDlgCtrlID($b))"
    if ($Bm) { [Win]::ClickBm($b) } else { [Win]::ClickDlg($b) }
    return $true
}
function Click-Id([IntPtr]$dlg, [int]$id) { Log "CLICKID $id"; [void][Win]::Post($dlg, 0x0111, $id, 0) }
function Set-Text([IntPtr]$h, [string]$t) {
    $ok = [Win]::SetText($h, $t)
    $back = [Win]::Text($h)
    $same = ($back -ceq $t)
    Log "SETTEXT ok=$ok roundtrip=$same esc='$(Esc $t)' back='$(Esc $back)'"
    $same
}
function Set-Clip([string]$t) { for ($i = 0; $i -lt 10; $i++) { try { [System.Windows.Forms.Clipboard]::SetText($t); return } catch { Start-Sleep -Milliseconds 200 } }; Log 'Set-Clip FAILED' }
function Get-Clip() { for ($i = 0; $i -lt 10; $i++) { try { return [System.Windows.Forms.Clipboard]::GetText() } catch { Start-Sleep -Milliseconds 200 } } ; '<clip-error>' }
function Clear-Clip() { for ($i = 0; $i -lt 10; $i++) { try { [System.Windows.Forms.Clipboard]::Clear(); return } catch { Start-Sleep -Milliseconds 200 } } }

# ---------------- app lifecycle
function Start-App([string]$exe, [string]$argLine = '', [double]$timeoutSec = 40, [string]$mainClass = '') {
    $t0 = Get-Date
    $psi = New-Object Diagnostics.ProcessStartInfo $exe
    $psi.Arguments = $argLine; $psi.UseShellExecute = $false; $psi.WorkingDirectory = Split-Path $exe
    $p = [Diagnostics.Process]::Start($psi)
    Log "START $exe args='$(Esc $argLine)' pid=$($p.Id)"
    $app = @{ P = $p; Main = [IntPtr]::Zero; StartMs = -1; Exe = $exe }
    [void](Wait-Until { $m = Get-MainWindow $p.Id $mainClass; if ($m -ne [IntPtr]::Zero) { $app.Main = $m; $true } else { $p.HasExited } } $timeoutSec 100)
    try { [void]$p.WaitForInputIdle(10000) } catch {}
    $app.StartMs = [int]((Get-Date) - $t0).TotalMilliseconds
    if ($app.Main -ne [IntPtr]::Zero) { Log "MAIN hwnd=$($app.Main) class=$([Win]::Class($app.Main)) title='$(Esc ([Win]::RawTitle($app.Main)))' wmgettext='$(Esc ([Win]::Text($app.Main)))' startMs=$($app.StartMs)" }
    else { Log "MAIN window not found (exited=$($p.HasExited))" }
    $app
}
function Place-Main($app, [int]$w = 1400, [int]$h = 860) { if ($app.Main -ne [IntPtr]::Zero) { [void][Win]::ShowWindow($app.Main, 1); [void][Win]::MoveWindow($app.Main, 10, 10, $w, $h, $true) } }
function Stop-App($app, [double]$timeoutSec = 15) {
    if (-not $app -or $app.P.HasExited) { return 'already-exited' }
    foreach ($d in Get-Dialogs $app) { Log ("DIALOG-AT-CLOSE: " + (Describe-Window $d)) }
    # close modeless/modal windows first
    foreach ($d in Get-Dialogs $app) { [Win]::Close($d) }
    Start-Sleep -Milliseconds 500
    [Win]::Close($app.Main)
    if (Wait-Until { $app.P.HasExited } $timeoutSec) { Log "STOP graceful exit=$($app.P.ExitCode)"; return 'graceful' }
    foreach ($d in Get-Dialogs $app) { Log ("DIALOG-AT-CLOSE2: " + (Describe-Window $d)); [void](Shot "close_stuck_$(Get-Date -Format HHmmss)" $d) }
    try { $app.P.Kill() } catch {}
    Log 'STOP killed'
    'killed'
}
function Get-CrashEvents([datetime]$since) {
    @(Get-WinEvent -FilterHashtable @{ LogName = 'Application'; StartTime = $since } -ErrorAction SilentlyContinue |
        Where-Object { $_.ProviderName -in 'Application Error', 'Application Hang', 'Windows Error Reporting', '.NET Runtime' } |
        ForEach-Object { "$($_.TimeCreated.ToString('HH:mm:ss')) [$($_.ProviderName) $($_.Id)] " + (($_.Message -split "`n" | Select-Object -First 14) -join ' | ') })
}

function Handle-StartupDialogs($app, [string]$tag) {
    # dialogs shown before/instead of the main window (first-run wizards, profile pickers, plugin warnings ...)
    $sdl = @(); $n = 0; $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($sw.Elapsed.TotalSeconds -lt 120 -and -not $app.P.HasExited) {
        $ws = @(Get-ProcWindows $app.P.Id | Where-Object { [Win]::Class($_) -notmatch 'tooltips|IME|ToolTip|SalamanderSaveBits|MSCTFIME' -and [Win]::IsWindowEnabled($_) })
        $dl = @($ws | Where-Object { [Win]::Class($_) -eq '#32770' -or (Get-Owner $_) -ne [IntPtr]::Zero })
        if ($dl.Count -eq 0) {
            $m = Get-MainWindow $app.P.Id
            if ($m -ne [IntPtr]::Zero -and [Win]::IsWindowEnabled($m)) { $app.Main = $m; Start-Sleep 2; if (@(Get-ProcWindows $app.P.Id | Where-Object { [Win]::Class($_) -eq '#32770' }).Count -eq 0) { break } else { continue } }
            Start-Sleep -Milliseconds 500; continue
        }
        $n++
        $w = $dl[0]
        [void](Shot "${tag}_startdlg_$n" $w)
        $d = Describe-Window $w -Uia; Log "STARTUP DIALOG $n : $d"; $sdl += $d
        # "do not show again for other plugins" checkbox (Salamander plugin warnings) -> tick, like a user would
        $cb = [Win]::GetDlgItem($w, 2478)
        if ($cb -ne [IntPtr]::Zero -and [Win]::Send($cb, 0x00F0, 0, 0) -ne 1) { [Win]::ClickBm($cb); Start-Sleep -Milliseconds 300; Log 'ticked 2478 (nezobrazovat pro ostatni pluginy)' }
        $ok = $false
        foreach ($rx in '(Ulo.it a spustit|Save and (Start|Run)|Spustit|Start|Pokra.ovat|Continue)', '^&?OK$', '^&?(Ano|Yes)$', '^&?(Zav.(i|ř)t|Close)$') { if (Click-Button $w $rx) { $ok = $true; break } }
        if (-not $ok) { Click-Id $w 1 }
        Start-Sleep -Milliseconds 800
    }
    $m = Get-MainWindow $app.P.Id; if ($m -ne [IntPtr]::Zero) { $app.Main = $m }
    $sdl
}

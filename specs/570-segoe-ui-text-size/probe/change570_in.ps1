# Feature 570, INSIDE Windows Sandbox (started by sbx570.ps1 with -Builds new=<..._portable folder>): the text size is changed in the
# Settings app of Windows while the program runs with Configuration and a viewer open.
param([switch]$Setup, [string]$Label = 'new', [string]$Only = '')
if ($Setup) { 'ok'; exit 0 }
$out = 'C:\map\out'; $rows = New-Object Collections.ArrayList
. "$out\probe_capture.ps1"
Add-Type -AssemblyName UIAutomationClient, UIAutomationTypes
Add-Type -TypeDefinition @'
using System; using System.Collections.Generic; using System.Runtime.InteropServices; using System.Text;
public static class U {
  public delegate bool E(IntPtr h, IntPtr l);
  [StructLayout(LayoutKind.Sequential)] public struct RECT { public int l, t, r, b; }
  [DllImport("user32.dll")] static extern bool EnumWindows(E c, IntPtr l);
  [DllImport("user32.dll")] static extern bool EnumChildWindows(IntPtr p, E c, IntPtr l);
  [DllImport("user32.dll")] static extern uint GetWindowThreadProcessId(IntPtr h, out uint p);
  [DllImport("user32.dll")] static extern bool IsWindowVisible(IntPtr h);
  [DllImport("user32.dll")] static extern bool GetWindowRect(IntPtr h, out RECT r);
  [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern int GetClassNameW(IntPtr h, StringBuilder s, int n);
  [DllImport("user32.dll")] public static extern bool PostMessageW(IntPtr h, uint m, IntPtr w, IntPtr l);
  [DllImport("user32.dll")] static extern IntPtr SendMessageTimeoutW(IntPtr h, uint m, IntPtr w, IntPtr l, uint f, uint ms, out IntPtr r);
  public static string Cls(IntPtr h) { var s = new StringBuilder(200); GetClassNameW(h, s, 200); return s.ToString(); }
  public static List<IntPtr> Tops(uint pid) { var o = new List<IntPtr>(); EnumWindows((h, l) => { uint p; GetWindowThreadProcessId(h, out p); if (p == pid && IsWindowVisible(h)) o.Add(h); return true; }, IntPtr.Zero); return o; }
  public static List<IntPtr> Kids(IntPtr w) { var o = new List<IntPtr>(); EnumChildWindows(w, (h, l) => { if (IsWindowVisible(h)) o.Add(h); return true; }, IntPtr.Zero); return o; }
  public static string Size(IntPtr h) { RECT r; GetWindowRect(h, out r); return (r.r - r.l) + "x" + (r.b - r.t); }
  public static int Ask(IntPtr h, uint m, int w) { IntPtr r; SendMessageTimeoutW(h, m, (IntPtr)w, IntPtr.Zero, 2, 10000, out r); return (int)r; }
  // the rebar while something happens: rows, height of the window, height it needs - one line for every change
  static System.Threading.Thread w; static volatile bool stop; static StringBuilder log;
  public static void Watch(IntPtr reb, IntPtr main) { stop = false; log = new StringBuilder(); w = new System.Threading.Thread(() => { string last = ""; var t = System.Diagnostics.Stopwatch.StartNew();
    while (!stop) { string s = "rows " + Ask(reb, 0x040D, 0) + " window " + Size(reb) + " needs " + Ask(reb, 0x041B, 0) + " main " + Size(main); if (s != last) { log.AppendLine(t.ElapsedMilliseconds + " ms: " + s); last = s; } System.Threading.Thread.Sleep(3); } }); w.Start(); }
  public static string Watched() { stop = true; w.Join(); return log.ToString(); }
  public static bool Ping(IntPtr h) { IntPtr r; return SendMessageTimeoutW(h, 0, IntPtr.Zero, IntPtr.Zero, 2, 10000, out r) != IntPtr.Zero; }
}
'@
function Row([bool]$Ok, [string]$S) { [void]$rows.Add($(if ($Ok) { 'PASS ' } else { 'FAIL ' }) + $S); [IO.File]::WriteAllLines("$out\results_$Label.txt", [string[]]$rows) }
function Note([string]$S) { [void]$rows.Add('     ' + $S); [IO.File]::WriteAllLines("$out\results_$Label.txt", [string[]]$rows) }
function Tops { @([U]::Tops([uint32]$script:P.Id) | Where-Object { [U]::Cls($_) -notmatch 'UAC|tooltip' }) }
function Main { @(Tops | Where-Object { [U]::Cls($_) -eq 'TandemCommanderMainWindowVer01' })[0] }
function Bars { $m = Main; $r = foreach ($c in 'ReBarWindow32', 'SalamanderItemsBox') { ([U]::Size(@([U]::Kids($m) | Where-Object { [U]::Cls($_) -eq $c })[0]) -split 'x')[1] }; [int]$r[0], [int]$r[1] }
function Open([int]$Cmd) {
    $known = Tops; [void][U]::PostMessageW((Main), 0x0111, [IntPtr]$Cmd, [IntPtr]::Zero)
    for ($i = 0; $i -lt 60; $i++) { Start-Sleep -Milliseconds 200; $n = @(Tops | Where-Object { $known -notcontains $_ }); if ($n.Count) { Start-Sleep -Milliseconds 2500; return $n[0] } }
    throw "command $Cmd opened nothing"
}
function Cancel([IntPtr]$H) { [void][U]::PostMessageW($H, 0x0111, [IntPtr]2, [IntPtr]::Zero); Start-Sleep -Milliseconds 900 }
function Shots([string]$N) { $i = 0; foreach ($h in Tops) { $i++; [void](Save-ProbeCapture -Hwnd $h -Path "$out\${N}_$i.png" -Mode 'Window') } }
$tc = [Windows.Automation.TreeScope]::Descendants; $AE = [Windows.Automation.AutomationElement]
function Text-Size([int]$V) {
    $root = $AE::RootElement; $s = $null
    for ($i = 0; $i -lt 15 -and -not $s; $i++) {
        $s = @($root.FindAll($tc, (New-Object Windows.Automation.PropertyCondition($AE::AutomationIdProperty, 'SystemSettings_EaseOfAccess_Experience_TextScalingDesktop_Slider'))))[0]
        if (-not $s) { if ($i % 5 -eq 0) { Start-Process 'ms-settings:easeofaccess-display' }; Start-Sleep 3 }
    }
    if (-not $s) { throw 'no slider of the text size' }
    $s.GetCurrentPattern([Windows.Automation.RangeValuePattern]::Pattern).SetValue($V); Start-Sleep 1
    $b = $root.FindFirst($tc, (New-Object Windows.Automation.PropertyCondition($AE::AutomationIdProperty, 'SystemSettings_EaseOfAccess_Experience_TextScalingDesktop_ButtonRemove')))
    $b.GetCurrentPattern([Windows.Automation.InvokePattern]::Pattern).Invoke()
    for ($i = 0; $i -lt 30; $i++) { Start-Sleep 1; if ((Get-ItemProperty 'HKCU:\Software\Microsoft\Accessibility' -ErrorAction SilentlyContinue).TextScaleFactor -eq $V) { break } }
    Start-Sleep 5
}
try {
    $t = "$env:TEMP\tc570"; robocopy "C:\map\b_$Label" "$t\p" /MIR /NFL /NDL /NJH /NJS | Out-Null
    [void][IO.Directory]::CreateDirectory("$t\left\Folder"); [IO.File]::WriteAllText("$t\left\Letter.txt", "one`r`ntwo"); [IO.File]::WriteAllText("$t\left\Notes.md", "# Heading`r`n`r`ntext")
    [void][IO.Directory]::CreateDirectory("$t\p\settings")
    $k = 'HKEY_CURRENT_USER\Software\Tandem Commander\Settings'
    [IO.File]::WriteAllText("$t\p\settings\tandemcommander.reg", "Windows Registry Editor Version 5.00`r`n`r`n[$k]`r`n`r`n[$k\Configuration]`r`n`"Language`"=`"english.slg`"`r`n`r`n[$k\Configuration\Confirmation]`r`n`"Close Salamander`"=dword:00000000`r`n`r`n[$k\Version]`r`n`"Configuration`"=dword:0000006a`r`n`r`n", (New-Object Text.UnicodeEncoding($false, $true)))
    $script:P = Start-Process "$t\p\tandemcommander.exe" -ArgumentList '-l', "`"$t\left`"", '-r', "`"$t\left`"", '-p', '1' -PassThru
    for ($i = 0; $i -lt 100 -and -not (Main); $i++) { Start-Sleep -Milliseconds 300 }
    Start-Sleep 6
    foreach ($h in @(Tops | Where-Object { [U]::Cls($_) -eq '#32770' })) { Note ('closed at the start: ' + [U]::Size($h)); Cancel $h }
    $rebar = @([U]::Kids((Main)) | Where-Object { [U]::Cls($_) -eq 'ReBarWindow32' })[0]
    if ($Only -eq 'rebar') {
        foreach ($v in 150, 100) { [U]::Watch($rebar, (Main)); Text-Size $v; Note "to $v %"; foreach ($l in [U]::Watched().Split("`n")) { Note $l.Trim() }; Shots "rebar$v" }; Copy-Item "$t\p\*.log" $out
        throw 'only the rebar was watched'
    }
    $list = @([U]::Kids((Main)) | Where-Object { [U]::Cls($_) -eq 'SalamanderItemsBox' })[0]
    $b100 = Bars; $d = Open 686; $c100 = [U]::Size($d); Cancel $d; $d = Open 730; $m100 = [U]::Size($d); Cancel $d
    Note "100 %: bars $b100, Configuration $c100, Create Directory $m100"; Shots 'at100'
    foreach ($vk in 0x23, 0x72) { [void][U]::PostMessageW($list, 0x0100, [IntPtr]$vk, [IntPtr]1); [void][U]::PostMessageW($list, 0x0101, [IntPtr]$vk, [IntPtr]0xC0000001L); Start-Sleep 1 }
    Start-Sleep 5; Note ('windows after F3 on the last file: ' + ((Tops | ForEach-Object { [U]::Cls($_) }) -join ', '))
    $d = Open 686; Shots 'before'
    Text-Size 150
    $b = Bars
    Row ($b[0] -gt 1.2 * $b100[0]) "100 -> 150 % while running, Configuration open: bars $b100 -> $b"
    Row ((Tops) -contains $d -and [U]::Ping($d) -and [U]::Size($d) -eq $c100) "the open Configuration lives and keeps its size: $([U]::Size($d))"
    Shots 'after150'; Cancel $d
    # the size of the window chosen by the user stays, a larger smallest size of a large text is not kept
    $d = Open 686; $c150 = [U]::Size($d); Shots 'config150'; Cancel $d; $d = Open 730; $m150 = [U]::Size($d); Cancel $d
    Row ([int]($m150 -split 'x')[1] -gt 1.2 * ($m100 -split 'x')[1] -and [int]($c150 -split 'x')[1] -gt ($c100 -split 'x')[1]) "opened next: Configuration $c100 -> $c150, Create Directory $m100 -> $m150"
    Text-Size 225
    $b225 = Bars; $d = Open 730; $m225 = [U]::Size($d); Shots 'at225'; Cancel $d
    # the title bar is drawn by Windows and grows further: only the width is compared
    Row (($m225 -split 'x')[0] -eq ($m150 -split 'x')[0] -and $b225[0] -eq $b[0]) "225 % counts as 150 %: bars $b -> $b225, Create Directory $m150 -> $m225"
    Text-Size 100
    $e = Bars; $d = Open 686; $c = [U]::Size($d); Shots 'back100'; Cancel $d; $d = Open 730; $m = [U]::Size($d); Cancel $d
    Row ($e[0] -eq $b100[0] -and $m -eq $m100 -and $c -eq $c100) "back at 100 %: bars $e, Configuration $c, Create Directory $m"
    Row (-not $script:P.HasExited -and [U]::Ping((Main))) 'the program lives'
}
catch { Row $false "the probe itself: $_ $($_.ScriptStackTrace)" }
[IO.File]::WriteAllText("$out\DONE_$Label", 'x')

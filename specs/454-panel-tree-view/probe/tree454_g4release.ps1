# Feature 454 test phase G4, B8: the Release build against the Debug build, seam-free.
#
# The Release build has no probe seam, so both builds are driven the same way: commands posted to the main
# window and keys SENT to the left list box (WM_KEYDOWN / WM_KEYUP; returns when handled), the result read
# from the Tree State the program stores at its exit. The Debug run also dumps through the seam, to show
# what the key sequence did (the oracle for the Release run's identical stored value).
#
#   S   smoke: Detailed -> Alt+1 (CM_LEFTMODE_1 posted) -> Home, Right, Down, Right -> exit. Stored: View
#       Type 2 + Tree 1 and a Tree State; Release and Debug store the same value.
#   T   timing (like R70): root big70 with 40 folders of 1,000 files, all expanded from a stored Tree State
#       (about 40,000 rows) and d20 focused: the start until idle; Left on d20 (1,000 rows out) and Right
#       (1,000 rows read back), 3 times; End (the folder 'last') then Right (20 rows) / Left, 3 times;
#       a last Right on 'last' and the exit: stored expansion = d01..d40 + last.
#   NEG the comparison finds a difference between two different stored values; a key sequence with a
#       missing step gives another Tree State.
#
# MUST run through tools\run_on_hidden_desktop.ps1. Registry backed up and restored + verified. ASCII.
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$Exe,          # Release build
    [Parameter(Mandatory = $true)][string]$DebugExe,
    [Parameter(Mandatory = $true)][string]$Repo,
    [string]$OutDir = '',
    [string]$Only = 'S,T,NEG'
)
$ErrorActionPreference = 'Stop'
if (@(Get-Process tandemcommander -ErrorAction SilentlyContinue).Count) { Write-Output 'REFUSED: tandemcommander.exe already runs'; exit 99 }
$RelExe = $Exe
$MyOut = $OutDir
. (Join-Path $Repo 'specs\098-long-path-overruns\probe\fix_probe_lib.ps1')
. (Join-Path $Repo 'specs\454-panel-tree-view\probe\tree454_lib.ps1')
$OutDir = $MyOut
if (-not $OutDir) { $OutDir = Join-Path $env:TEMP 'tc454g4r_out' }
if (-not [IO.Directory]::Exists($OutDir)) { [void][IO.Directory]::CreateDirectory($OutDir) }

$Base = $TempRoot + '\tc454g4r'
$Root = $Base + '\root'
$Big = $Root + '\big70'
$StartDir = $Base + '\right'
$CfgKey = "$RegKey\Settings\Configuration"
$SubLeft = 'Software\Tandem Commander\Settings\Left Panel'
$US = [string][char]0x1F
$CM_LEFTMODE_1 = 2980
$VK_RIGHT = 0x27; $VK_LEFT = 0x25; $VK_DOWN = 0x28; $VK_HOME = 0x24; $VK_END = 0x23
$Results = New-Object System.Collections.ArrayList
$swAll = [Diagnostics.Stopwatch]::StartNew()

function Rec([string]$Case, [string]$Verdict, [string]$Facts, [double]$Sec = -1) {
    if ($Sec -ge 0) { $Facts = ("{0} [{1:N1} s]" -f $Facts, $Sec) }
    Row $Case '' $Verdict $Facts
    [void]$Results.Add([pscustomobject]@{ Case = $Case; Verdict = $Verdict; Sec = $Sec })
}
function Reset-Reg {
    & cmd.exe /c "reg delete `"$RegKey`" /f >nul 2>&1"
    if ($existed) { & cmd.exe /c "reg import `"$backup`" >nul 2>&1" }
    & cmd.exe /c "reg query `"$RegKey\Settings\Configuration`" >nul 2>&1 || (reg query `"$RegKey\0.1\Configuration`" >nul 2>&1 && reg copy `"$RegKey\0.1`" `"$RegKey\Settings`" /s /f >nul 2>&1)"
    Set-Config
    foreach ($v in @(@('Use Recycle Bin', 0), @('Tree Remember Expansion', 1), @('Panel Tabs', 1), @('Hide Hidden and System Files and Directories', 1),
            @('Save History', 1), @('Save Configuration On Exit', 1), @('Check For New Version', 0), @('Tree Show Excluded', 0))) { & reg.exe add "$CfgKey" /v $v[0] /t REG_DWORD /d $v[1] /f | Out-Null }
    & cmd.exe /c "reg add `"$CfgKey`" /v `"Tree Exclude Masks`" /t REG_SZ /d `"`" /f >nul 2>&1 <nul"
    & cmd.exe /c "reg delete `"$RegKey\Settings\Left Panel`" /f >nul 2>&1"
    & cmd.exe /c "reg delete `"$RegKey\Settings\Right Panel`" /f >nul 2>&1"
}
function SetV([string]$sub, [string]$name, $value, [string]$kind) {
    $k = [Microsoft.Win32.Registry]::CurrentUser.CreateSubKey($sub)
    try { $k.SetValue($name, $value, [Microsoft.Win32.RegistryValueKind]$kind) } finally { $k.Close() }
}
function GetV([string]$sub, [string]$name) {
    $k = [Microsoft.Win32.Registry]::CurrentUser.OpenSubKey($sub)
    if ($null -eq $k) { return $null }
    try { if (@($k.GetValueNames()) -notcontains $name) { return $null }; return $k.GetValue($name) } finally { $k.Close() }
}
function Start-X([string]$exe, [string]$left, [System.Collections.ArrayList]$Boxes) {
    $a = @('-t', 'T454R', '-l', ('"{0}"' -f $left), '-r', ('"{0}"' -f $StartDir), '-p', '1')
    $swS = [Diagnostics.Stopwatch]::StartNew()
    $p = Start-Process -FilePath $exe -ArgumentList $a -PassThru
    [void]$Started.Add($p.Id); [void]$p.Handle; $script:Procs[$p.Id] = $p
    while ($swS.Elapsed.TotalSeconds -lt 120 -and (Test-Alive $p.Id) -and (Get-Main $p.Id) -eq [IntPtr]::Zero) {
        foreach ($h in @(Get-Tops $p.Id)) {
            if ([Drv098f]::Cls($h) -eq $MainClass -or -not [Drv098f]::IsWindowVisible($h)) { continue }
            $t = WinDesc $h
            if ($t -match "^\[#32770 ''\]\s*$") { continue }
            [void]$Boxes.Add('before the main window: ' + $t)
            $b = Buttons $h | Where-Object { @(1, 6) -contains [Drv098f]::GetDlgCtrlID($_) } | Select-Object -First 1
            if ($b) { Click $b } else { Close-Win $h }
            Start-Sleep -Milliseconds 300
        }
        Start-Sleep -Milliseconds 20
    }
    if ((Get-Main $p.Id) -eq [IntPtr]::Zero) { throw "the program did not show its main window ($exe)" }
    try { [void]$p.WaitForInputIdle(120000) } catch { }
    [void][Drv098f]::Send((Get-Main $p.Id), 0, 0, 0, 120000)
    $script:StartMs = $swS.ElapsedMilliseconds
    Start-Sleep -Milliseconds 2000
    foreach ($h in @(Get-Tops $p.Id | Where-Object { [Drv098f]::Cls($_) -ne $MainClass -and [Drv098f]::IsWindowVisible($_) })) {
        $t = WinDesc $h
        if ($t -match "^\[#32770 ''\]\s*$") { continue }
        [void]$Boxes.Add($t)
        $b = Buttons $h | Where-Object { @(1, 6) -contains [Drv098f]::GetDlgCtrlID($_) } | Select-Object -First 1
        if ($b) { Click $b } else { Close-Win $h }
        Start-Sleep -Milliseconds 300
    }
    return $p.Id
}
function Stop-X([int]$Id) {
    if (-not (Test-Alive $Id)) { return 'gone before the exit (' + (ExitCodeOf $Id) + ')' }
    [void][Drv098f]::PostMessageW((Get-Main $Id), 0x0010, [IntPtr]::Zero, [IntPtr]::Zero)
    $sw = [Diagnostics.Stopwatch]::StartNew()
    $extra = @()
    while ($sw.Elapsed.TotalSeconds -lt 60 -and (Test-Alive $Id)) {
        foreach ($h in @(Get-Tops $Id | Where-Object { [Drv098f]::Cls($_) -eq '#32770' -and [Drv098f]::IsWindowVisible($_) })) {
            $t = WinDesc $h; if ($t -match "^\[#32770 ''\]\s*$") { continue }
            $extra += $t; $b = Buttons $h | Where-Object { @(1, 6) -contains [Drv098f]::GetDlgCtrlID($_) } | Select-Object -First 1; if ($b) { Click $b }
        }
        Start-Sleep -Milliseconds 200
    }
    if (Test-Alive $Id) { Kill-Mine $Id; return 'did not exit in 60 s' }
    $ec = ExitCodeOf $Id
    if ($extra.Count) { return "exit $ec; at exit: " + ($extra -join ' || ') }
    if ($ec -ne '0x00000000') { return "exit $ec" }
    return ''
}
# a key sent to the left list box: returns its handling time in ms
function KeyMs([int]$Id, [int]$Vk) {
    $l = Get-LeftList $Id
    $sw = [Diagnostics.Stopwatch]::StartNew()
    [void][Drv098f]::Send($l, 0x0100, $Vk, 1, 120000); [void][Drv098f]::Send($l, 0x0101, $Vk, 0xC0000001, 120000)
    [void][Drv098f]::Send((Get-Main $Id), 0, 0, 0, 120000)
    return $sw.ElapsedMilliseconds
}
function Show-State([string]$s) { if ($null -eq $s) { return '<none>' }; return ($s -replace [char]0x1F, '^').Replace($Root, '<root>') }
function Median([long[]]$v) { $s = @($v | Sort-Object); return $s[[int][Math]::Floor($s.Count / 2)] }
function Make-Fixture {
    if ([IO.Directory]::Exists($LP + $Base)) { [IO.Directory]::Delete($LP + $Base, $true) }
    foreach ($x in @('a\b', 'a2\c', 'z')) { NewDir ($Root + '\' + $x) }
    WriteFile ($Root + '\a\b\x.txt') 'x'; WriteFile ($Root + '\top.txt') 't'
    NewDir ($StartDir)
    foreach ($k in 1..40) { $d = $Big + ("\d{0:D2}" -f $k); NewDir $d; foreach ($j in 1..1000) { [IO.File]::WriteAllBytes($LP + $d + ("\f{0:D4}.txt" -f $j), [byte[]]@()) } }
    NewDir ($Big + '\last'); foreach ($j in 1..20) { WriteFile ($Big + ("\last\s{0:D2}.txt" -f $j)) 'x' }
}
# S: the smoke run of one build; returns the stored values
function Run-Smoke([string]$exe, [bool]$dbg) {
    Reset-Reg
    $bx = New-Object System.Collections.ArrayList
    $id = Start-X $exe $Root $bx
    $keysMs = @()
    Tl-PostCmd $id $CM_LEFTMODE_1
    [void][Drv098f]::Send((Get-Main $id), 0, 0, 0, 30000); Start-Sleep -Milliseconds 800
    foreach ($k in @($VK_HOME, $VK_RIGHT, $VK_DOWN, $VK_RIGHT)) { $keysMs += (KeyMs $id $k); Start-Sleep -Milliseconds 300 }
    $dump = ''
    if ($dbg) { $d = Tl-Dump $id; $dump = "dump: tree {0} rows {1} E[{2}] focus {3}" -f $d.Tree, $d.Rows.Count, ((@($d.E) | Sort-Object) -join ','), $d.Focused }
    $e = Stop-X $id
    return [pscustomobject]@{ View = (GetV $SubLeft 'View Type'); Tree = (GetV $SubLeft 'Tree'); State = (GetV $SubLeft 'Tree State'); Exit = $e; Boxes = $bx; Dump = $dump; Keys = ($keysMs -join '/'); Start = $script:StartMs }
}
# T: the timing run of one build
function Run-Timing([string]$exe, [bool]$dbg) {
    Reset-Reg
    $exp = @(1..40 | ForEach-Object { "d{0:D2}" -f $_ })
    SetV $SubLeft 'Path' $Big 'String'; SetV $SubLeft 'View Type' 2 'DWord'; SetV $SubLeft 'Tree' 1 'DWord'
    SetV $SubLeft 'Tree State' ('1|' + $Big + $US + 'd20' + $US + ($exp -join $US)) 'String'
    $bx = New-Object System.Collections.ArrayList
    $id = Start-X $exe $Big $bx
    $startMs = $script:StartMs
    $notes = @()
    if ($dbg) { $d = Tl-Dump $id; $notes += ("after the start: rows {0} E {1} focus {2}" -f $d.Rows.Count, @($d.E).Count, $d.Focused) }
    $colD = @(); $expD = @(); $expL = @(); $colL = @()
    foreach ($k in 1..3) {
        $colD += (KeyMs $id $VK_LEFT)
        if ($dbg -and $k -eq 1) { $d = Tl-Dump $id; $notes += ("Left: rows {0} focus {1} d20 expanded {2}" -f $d.Rows.Count, $d.Focused, (@($d.E) -contains 'd20')) }
        $expD += (KeyMs $id $VK_RIGHT)
        if ($dbg -and $k -eq 1) { $d = Tl-Dump $id; $notes += ("Right: rows {0} focus {1} d20 expanded {2}" -f $d.Rows.Count, $d.Focused, (@($d.E) -contains 'd20')) }
    }
    [void](KeyMs $id $VK_END)
    if ($dbg) { $d = Tl-Dump $id; $notes += ("End: focus {0}" -f $d.Focused) }
    foreach ($k in 1..3) {
        $expL += (KeyMs $id $VK_RIGHT)
        if ($dbg -and $k -eq 1) { $d = Tl-Dump $id; $notes += ("Right on last: rows {0} focus {1}" -f $d.Rows.Count, $d.Focused) }
        $colL += (KeyMs $id $VK_LEFT)
    }
    [void](KeyMs $id $VK_RIGHT)
    $e = Stop-X $id
    $st = GetV $SubLeft 'Tree State'
    return [pscustomobject]@{ StartMs = $startMs; ColD = $colD; ExpD = $expD; ExpL = $expL; ColL = $colL; State = $st; Exit = $e; Boxes = $bx; Notes = $notes }
}
function Exp-Of([string]$state) {
    if (-not $state) { return @() }
    $recs = $state.Split('|')
    if ($recs.Count -lt 2) { return @() }
    $f = $recs[1].Split([char]0x1F)
    return @($f | Select-Object -Skip 2 | Sort-Object)
}

$backup = Join-Path $env:TEMP 'tc454g4r_reg_backup.reg'
$existed = Backup-Reg $backup
Tl-Init
if ([IO.File]::Exists($TlRefuse)) { [IO.File]::Delete($TlRefuse) }
$want = { param($c) (($Only -split ',') -contains $c) }
try {
    Out ("Feature 454 G4 B8 (Release vs Debug); release {0} ({1}); debug {2}; {3}" -f $RelExe, (Get-Item $RelExe).LastWriteTime.ToString('s'), $DebugExe, (Get-Date -Format s))
    $sw = [Diagnostics.Stopwatch]::StartNew()
    Make-Fixture
    Out ("fixture: {0:N1} s" -f $sw.Elapsed.TotalSeconds)
    $before = Reports

    if (& $want 'S') {
        $sw = [Diagnostics.Stopwatch]::StartNew()
        $r = Run-Smoke $RelExe $false
        $g = Run-Smoke $DebugExe $true
        $same = [string]::Equals([string]$r.State, [string]$g.State, [StringComparison]::Ordinal)
        $ok = $r.View -eq 2 -and $r.Tree -eq 1 -and $r.State -and $same -and -not $r.Exit -and -not $g.Exit -and $r.Boxes.Count -eq 0 -and $g.Boxes.Count -eq 0
        Rec 'B8.S' (V $ok) ("release: view {0} tree {1} state '{2}' start {3} ms keys {4} ms exit '{5}' boxes {6}; debug: view {7} tree {8} state '{9}' start {10} ms keys {11} ms exit '{12}' boxes {13}; {14}; same stored state {15}" -f `
                $r.View, $r.Tree, (Show-State $r.State), $r.Start, $r.Keys, $r.Exit, $r.Boxes.Count, $g.View, $g.Tree, (Show-State $g.State), $g.Start, $g.Keys, $g.Exit, $g.Boxes.Count, $g.Dump, $same) $sw.Elapsed.TotalSeconds
        $smokeR = $r.State
    }
    if (& $want 'T') {
        $want40 = (@(1..40 | ForEach-Object { "d{0:D2}" -f $_ }) + @('last') | Sort-Object) -join ','
        foreach ($b in @(@('release', $RelExe, $false), @('debug', $DebugExe, $true))) {
            $sw = [Diagnostics.Stopwatch]::StartNew()
            $t = Run-Timing $b[1] $b[2]
            $e = (Exp-Of $t.State) -join ','
            $ok = $e -eq $want40 -and -not $t.Exit -and $t.Boxes.Count -eq 0
            Rec ('B8.T.' + $b[0]) (V $ok) ("start to idle {0} ms; d20 collapse {1} ms (median {2}); expand {3} ms (median {4}); 'last' expand {5} ms (median {6}); collapse {7} ms (median {8}); stored expansion ok {9}; exit '{10}'; boxes {11}; {12}" -f `
                    $t.StartMs, ($t.ColD -join '/'), (Median $t.ColD), ($t.ExpD -join '/'), (Median $t.ExpD), ($t.ExpL -join '/'), (Median $t.ExpL), ($t.ColL -join '/'), (Median $t.ColL), ($e -eq $want40), $t.Exit, $(if ($t.Boxes.Count) { $t.Boxes -join ' || ' } else { 'none' }), ($t.Notes -join '; ')) $sw.Elapsed.TotalSeconds
            if (-not ($e -eq $want40)) { Out ('    stored: ' + (Show-State $t.State)) }
        }
    }
    if (& $want 'NEG') {
        # a missing step (no Down before the second Right) must give another stored state
        Reset-Reg
        $bx = New-Object System.Collections.ArrayList
        $id = Start-X $RelExe $Root $bx
        Tl-PostCmd $id $CM_LEFTMODE_1
        [void][Drv098f]::Send((Get-Main $id), 0, 0, 0, 30000); Start-Sleep -Milliseconds 800
        foreach ($k in @($VK_HOME, $VK_RIGHT)) { [void](KeyMs $id $k); Start-Sleep -Milliseconds 300 }
        $null = Stop-X $id
        $neg = GetV $SubLeft 'Tree State'
        $differs = -not [string]::Equals([string]$neg, [string]$smokeR, [StringComparison]::Ordinal)
        $e1 = (Exp-Of ('1|' + $Big + $US + 'x' + $US + 'd01')) -join ','
        Rec 'B8.NEG' (V ($differs -and $e1 -eq 'd01')) ("without the second step: '{0}' differs from the smoke's: {1}; Exp-Of parses a record: '{2}'" -f (Show-State $neg), $differs, $e1)
    }
    $news = Take-Reports $before
    if ($news) { Rec 'B8.REPORTS' 'FAIL' $news }
}
catch {
    Out ('PROBE ERROR: ' + $_.Exception.Message + ' @ ' + $_.ScriptStackTrace)
    [void]$Results.Add([pscustomobject]@{ Case = 'ERROR'; Verdict = 'FAIL'; Sec = 0 })
}
finally {
    foreach ($p in @($Started)) { if (Test-Alive $p) { Kill-Mine $p } }
    $regOk = Restore-Reg $backup $existed
    Remove-Item -LiteralPath $backup -Force -ErrorAction SilentlyContinue
    $clean = $true
    try { if ([IO.Directory]::Exists($LP + $Base)) { [IO.Directory]::Delete($LP + $Base, $true) } } catch { $clean = $false; Out ('cleanup: ' + $_.Exception.Message) }
    $pass = @($Results | Where-Object { $_.Verdict -eq 'PASS' }).Count
    $fail = $Results.Count - $pass
    Out ("SUMMARY: G4 B8 {0} PASS, {1} not PASS, {2:N1} min; registry restored+identical: {3}; fixture removed: {4}" -f $pass, $fail, $swAll.Elapsed.TotalMinutes, $regOk, $clean)
    [IO.File]::WriteAllLines((Join-Path $OutDir 'out_g4release.txt'), [string[]]$script:Lines)
}

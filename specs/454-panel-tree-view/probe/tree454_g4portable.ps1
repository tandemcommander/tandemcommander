# Feature 454 test phase G4, B7: the portable edition's Tree State follows the folder when it moves.
#
#   P1  a COPY of the portable tree (never the build output itself) in Work\A\TC: the left panel's tab 0
#       in Tree rooted at TC\data (inside the portable folder), x and x\y expanded, x\y\z focused; tab 1
#       in Tree rooted OUTSIDE the folder (o1 expanded) -> exit. settings\tandemcommander.reg: tab 0's
#       Path and Tree State name the root as $(PortableDir)\data (no absolute copy of the folder), tab 1's
#       Tree State keeps the outside root absolute.
#   P2  the whole folder MOVED to Work\B\deeper\TC2 (another path, another name) -> start without paths:
#       root TC2\data, x and x\y expanded, x\y\z focused; tab 1 still at the outside root with o1 expanded.
#   P3  the same folder reached through another DRIVE LETTER (subst X: Work\B\deeper, removed afterwards)
#       -> X:\TC2\tandemcommander.exe: root X:\TC2\data with the same expansion; the file still says
#       $(PortableDir) after the exit.
#   P4  HKCU\Software\Tandem Commander is not written by the portable edition (compared before restore).
#   NEG the checks fail on wrong input: a Tree State with the absolute old folder is "not relativized";
#       a dump compared with the OLD location is "not followed".
#
# MUST run through tools\run_on_hidden_desktop.ps1 (Debug portable build: the probe seam). Registry backed
# up and restored + verified. ASCII.
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$PortSrc,     # the built Debug_x64_portable folder (read only)
    [Parameter(Mandatory = $true)][string]$Repo,
    [Parameter(Mandatory = $true)][string]$Work,        # scratch folder for the copies (emptied first)
    [string]$OutDir = ''
)
$ErrorActionPreference = 'Stop'
if (@(Get-Process tandemcommander -ErrorAction SilentlyContinue).Count) { Write-Output 'REFUSED: tandemcommander.exe already runs'; exit 99 }
$Exe = Join-Path $Work 'A\TC\tandemcommander.exe'
$MyOut = $OutDir
. (Join-Path $Repo 'specs\098-long-path-overruns\probe\fix_probe_lib.ps1')
. (Join-Path $Repo 'specs\454-panel-tree-view\probe\tree454_lib.ps1')
$OutDir = $MyOut
if (-not $OutDir) { $OutDir = Join-Path $env:TEMP 'tc454g4p_out' }
if (-not [IO.Directory]::Exists($OutDir)) { [void][IO.Directory]::CreateDirectory($OutDir) }

$DirA = Join-Path $Work 'A\TC'
$DirB = Join-Path $Work 'B\deeper\TC2'
$Outside = $TempRoot + '\tc454g4p_out'
$CM_LEFTMODE_1 = 2980; $CM_LEFT_NEWTAB = 2861; $CM_LEFT_NEXTTAB = 2867; $CM_LEFT_PREVTAB = 2870
$VK_RIGHT = 0x27
$Results = New-Object System.Collections.ArrayList
$swAll = [Diagnostics.Stopwatch]::StartNew()
$script:Subst = $null

function Rec([string]$Case, [string]$Verdict, [string]$Facts, [double]$Sec = -1) {
    if ($Sec -ge 0) { $Facts = ("{0} [{1:N1} s]" -f $Facts, $Sec) }
    Row $Case '' $Verdict $Facts
    [void]$Results.Add([pscustomobject]@{ Case = $Case; Verdict = $Verdict; Sec = $Sec })
}
function Start-P([string]$exe, [string[]]$a, [System.Collections.ArrayList]$Boxes) {
    $p = Start-Process -FilePath $exe -ArgumentList $a -PassThru
    [void]$Started.Add($p.Id); [void]$p.Handle; $script:Procs[$p.Id] = $p
    $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($sw.Elapsed.TotalSeconds -lt 60 -and (Test-Alive $p.Id) -and (Get-Main $p.Id) -eq [IntPtr]::Zero) {
        foreach ($h in @(Get-Tops $p.Id)) {
            if ([Drv098f]::Cls($h) -eq $MainClass -or -not [Drv098f]::IsWindowVisible($h)) { continue }
            $t = WinDesc $h
            if ($t -match "^\[#32770 ''\]\s*$") { continue }
            Start-Sleep -Milliseconds 300
            [void]$Boxes.Add('before the main window: ' + $t)
            $b = Buttons $h | Where-Object { @(1, 6) -contains [Drv098f]::GetDlgCtrlID($_) } | Select-Object -First 1
            if ($b) { Click $b } else { Close-Win $h }
            Start-Sleep -Milliseconds 400
        }
        Start-Sleep -Milliseconds 100
    }
    if ((Get-Main $p.Id) -eq [IntPtr]::Zero) { throw "the program did not show its main window ($exe); boxes: $($Boxes -join ' || ')" }
    try { [void]$p.WaitForInputIdle(30000) } catch { }
    [void][Drv098f]::Send((Get-Main $p.Id), 0, 0, 0, 20000)
    Start-Sleep -Milliseconds 2500
    foreach ($h in @(Get-Tops $p.Id | Where-Object { [Drv098f]::Cls($_) -ne $MainClass -and [Drv098f]::IsWindowVisible($_) })) {
        $t = WinDesc $h
        if ($t -match "^\[#32770 ''\]\s*$") { continue }
        [void]$Boxes.Add($t)
        $b = Buttons $h | Where-Object { @(1, 6) -contains [Drv098f]::GetDlgCtrlID($_) } | Select-Object -First 1
        if ($b) { Click $b } else { Close-Win $h }
        Start-Sleep -Milliseconds 400
    }
    return $p.Id
}
function Stop-P([int]$Id) {
    if (-not (Test-Alive $Id)) { return 'gone before the exit (' + (ExitCodeOf $Id) + ')' }
    [void][Drv098f]::PostMessageW((Get-Main $Id), 0x0010, [IntPtr]::Zero, [IntPtr]::Zero)
    $sw = [Diagnostics.Stopwatch]::StartNew()
    $extra = @()
    while ($sw.Elapsed.TotalSeconds -lt 30 -and (Test-Alive $Id)) {
        foreach ($h in @(Get-Tops $Id | Where-Object { [Drv098f]::Cls($_) -eq '#32770' -and [Drv098f]::IsWindowVisible($_) })) {
            $t = WinDesc $h; if ($t -match "^\[#32770 ''\]\s*$") { continue }
            $extra += $t; $b = Buttons $h | Where-Object { @(1, 6) -contains [Drv098f]::GetDlgCtrlID($_) } | Select-Object -First 1; if ($b) { Click $b }
        }
        Start-Sleep -Milliseconds 200
    }
    if (Test-Alive $Id) { Kill-Mine $Id; return 'did not exit in 30 s' }
    $ec = ExitCodeOf $Id
    if ($extra.Count) { return "exit $ec; at exit: " + ($extra -join ' || ') }
    if ($ec -ne '0x00000000') { return "exit $ec" }
    return ''
}
function Expand([int]$Id, [string]$name) {
    $d = Tl-Dump $Id; $r = $d.Find($name); if (-not $r) { return $false }
    if (-not $r.E) { [void](Tl-SendOp $Id 2 $r.Index); Tl-SeamKey $Id $VK_RIGHT 0; $null = Tl-Settle $Id 2 }
    return $true
}
function Tab-Of([int]$Id, [int]$want) {
    for ($k = 0; $k -lt 6; $k++) { $d = Tl-Dump $Id; if ($d.Tab -eq $want) { return $d }; Tl-PostCmd $Id $CM_LEFT_NEXTTAB; $null = Tl-Settle $Id 3 }
    return (Tl-Dump $Id)
}
function Es([string[]]$e) { return ((@($e) | Sort-Object) -join ',') }
# the values of the settings file (UTF-16 .reg text): "key|name" -> raw text after '=' (0x1F shown as '^')
function Read-Settings([string]$dir) {
    $f = Join-Path $dir 'settings\tandemcommander.reg'
    $h = [ordered]@{}
    if (-not [IO.File]::Exists($f)) { return $h }
    $key = ''
    foreach ($line in [IO.File]::ReadAllLines($f)) {
        if ($line.StartsWith('[')) { $key = $line.Trim('[', ']'); continue }
        if ($line -match '^"((?:[^"\\]|\\.)*)"=(.*)$') { $h[$key + '|' + $Matches[1]] = ($Matches[2] -replace [char]0x1F, '^') }
    }
    return $h
}
function Pick([System.Collections.Specialized.OrderedDictionary]$s, [string]$keyTail, [string]$name) {
    foreach ($k in $s.Keys) { $p = $k.Split('|'); if ($p[1] -eq $name -and $p[0].EndsWith($keyTail, [StringComparison]::OrdinalIgnoreCase)) { return $s[$k] } }
    return $null
}
# the stored values of tab 0 (Left Panel) and tab 1 (Left Panel\Tabs\1 or the like); checks of the file
function Check-File($s, [string]$dirNow) {
    $bad = @()
    $esc = { param($t) $t.Replace('\', '\\') }
    $path0 = Pick $s 'Left Panel' 'Path'; $ts0 = Pick $s 'Left Panel' 'Tree State'
    $ts1 = $null
    foreach ($k in $s.Keys) { $p = $k.Split('|'); if ($p[1] -eq 'Tree State' -and $p[0] -match 'Left Panel\\Tabs\\') { $v = $s[$k]; if ($v -and $v.Contains('tc454g4p_out')) { $ts1 = $v } } }
    if (-not $ts0) { $bad += 'no Tree State for the left panel' }
    elseif (-not $ts0.Contains('$(PortableDir)\\data')) { $bad += 'Tree State not relativized: ' + (Tail $ts0 90) }
    if ($ts0 -and $ts0.IndexOf((& $esc $dirNow), [StringComparison]::OrdinalIgnoreCase) -ge 0) { $bad += 'Tree State holds the absolute folder' }
    if ($path0 -and -not $path0.Contains('$(PortableDir)')) { $bad += 'Path not relativized: ' + $path0 }
    if (-not $ts1) { $bad += 'no Tree State with the outside root (tab 1)' }
    elseif (-not $ts1.Contains((& $esc $Outside))) { $bad += 'outside root not absolute: ' + (Tail $ts1 90) }
    elseif ($ts1.Contains('$(PortableDir)')) { $bad += 'outside root relativized: ' + (Tail $ts1 90) }
    $all = ($s.Values | ForEach-Object { [string]$_ }) -join "`n"
    $absHits = @($s.Keys | Where-Object { ([string]$s[$_]).IndexOf((& $esc $dirNow), [StringComparison]::OrdinalIgnoreCase) -ge 0 })
    return [pscustomobject]@{ Bad = $bad; Ts0 = $ts0; Ts1 = $ts1; Path0 = $path0; AbsHits = $absHits }
}
# the expected state after a start without paths, the folder at $dir
function Check-State([int]$Id, [string]$dir) {
    $bad = @()
    $d0 = Tab-Of $Id 0
    if ($d0.Tree -ne 1) { $bad += "tab 0 not in Tree ($($d0.Tree))" }
    if (-not (PEq $d0.Path ($dir + '\data'))) { $bad += 'tab 0 path ' + $d0.Path }
    if ((Es $d0.E) -ne 'x,x\y') { $bad += 'tab 0 expanded [' + (Es $d0.E) + ']' }
    if ($d0.Focused -ne 'x\y\z') { $bad += 'tab 0 focus ' + $d0.Focused }
    $d1 = Tab-Of $Id 1
    if ($d1.Tree -ne 1) { $bad += "tab 1 not in Tree ($($d1.Tree))" }
    if (-not (PEq $d1.Path $Outside)) { $bad += 'tab 1 path ' + $d1.Path }
    if ((Es $d1.E) -ne 'o1') { $bad += 'tab 1 expanded [' + (Es $d1.E) + ']' }
    $null = Tab-Of $Id 0
    $facts = "tab0 {0} E[{1}] focus {2}; tab1 {3} E[{4}]" -f (Tail $d0.Path 40), (Es $d0.E), $d0.Focused, (Tail $d1.Path 30), (Es $d1.E)
    return [pscustomobject]@{ Bad = $bad; Facts = $facts }
}
function Copy-Tree([string]$src, [string]$dst) {
    & robocopy.exe $src $dst /E /NFL /NDL /NJH /NJS /NP /XD Intermediate saltests settings /XF *.pdb *.ilk *.lib *.exp | Out-Null
    if ($LASTEXITCODE -ge 8) { throw "robocopy failed ($LASTEXITCODE)" }
}
function Free-Letter {
    $used = @([IO.DriveInfo]::GetDrives() | ForEach-Object { $_.Name.Substring(0, 1).ToUpperInvariant() })
    foreach ($c in @('X', 'W', 'V', 'U', 'T', 'S', 'R', 'Q')) { if ($used -notcontains $c) { return $c } }
    throw 'no free drive letter'
}

$backup = Join-Path $env:TEMP 'tc454g4p_reg_backup.reg'
$existed = Backup-Reg $backup
$hashBefore = (Get-FileHash -LiteralPath $backup).Hash
Tl-Init
if ([IO.File]::Exists($TlRefuse)) { [IO.File]::Delete($TlRefuse) }
try {
    Out ("Feature 454 G4 B7 (portable edition moves); source {0}; work {1}; {2}" -f $PortSrc, $Work, (Get-Date -Format s))
    if ([IO.Directory]::Exists($LP + $Work)) { [IO.Directory]::Delete($LP + $Work, $true) }
    Copy-Tree $PortSrc $DirA
    foreach ($x in @('data\x\y\z', 'data\w')) { NewDir ($DirA + '\' + $x) }
    WriteFile ($DirA + '\data\x\f.txt') 'f'
    if ([IO.Directory]::Exists($LP + $Outside)) { [IO.Directory]::Delete($LP + $Outside, $true) }
    NewDir ($Outside + '\o1\o2'); NewDir ($Outside + '\o3')
    $before = Reports

    # ---- P1: set up and exit
    $sw = [Diagnostics.Stopwatch]::StartNew()
    $bx = New-Object System.Collections.ArrayList
    $id = Start-P $Exe @('-t', 'T454P', '-l', ('"{0}"' -f ($DirA + '\data')), '-r', ('"{0}"' -f $Outside)) $bx
    Tl-PostCmd $id $CM_LEFTMODE_1; $null = Tl-Settle $id 3
    [void](Expand $id 'x'); [void](Expand $id 'x\y')
    $d = Tl-Dump $id; [void](Tl-FocusRow $id $d 'x\y\z'); $null = Tl-Settle $id 1
    Tl-PostCmd $id $CM_LEFT_NEWTAB; $null = Tl-Settle $id 3
    Tl-WriteFocus ($Outside + '|'); Tl-Post $id 7 0; $null = Tl-Settle $id 3
    $d = Tl-Dump $id; if ($d.Tree -ne 1) { Tl-PostCmd $id $CM_LEFTMODE_1; $null = Tl-Settle $id 3 }
    [void](Expand $id 'o1')
    $st = Check-State $id $DirA
    $e1 = Stop-P $id
    $s1 = Read-Settings $DirA
    $c1 = Check-File $s1 $DirA
    $ok = $st.Bad.Count -eq 0 -and $c1.Bad.Count -eq 0 -and -not $e1
    Rec 'B7.P1' (V $ok) ("set up: {0}; exit '{1}'; boxes {2}; file: Path {3}; Tree State tab0 {4}; tab1 {5}; values with the absolute folder: [{6}]; problems [{7}]" -f $st.Facts, $e1, $(if ($bx.Count) { $bx -join ' || ' } else { 'none' }), $c1.Path0, (Tail $c1.Ts0 80), (Tail $c1.Ts1 60), ($c1.AbsHits -join '; '), (@($st.Bad) + @($c1.Bad) -join '; ')) $sw.Elapsed.TotalSeconds

    # ---- P2: move the folder (other path and name)
    $sw = [Diagnostics.Stopwatch]::StartNew()
    [void][IO.Directory]::CreateDirectory((Split-Path $DirB))
    [IO.Directory]::Move($DirA, $DirB)
    $Exe = Join-Path $DirB 'tandemcommander.exe'
    $bx = New-Object System.Collections.ArrayList
    $id = Start-P $Exe @('-t', 'T454P') $bx
    $st = Check-State $id $DirB
    $stOld = Check-State $id $DirA      # NEG: the old location must not match
    $e2 = Stop-P $id
    $s2 = Read-Settings $DirB
    $c2 = Check-File $s2 $DirB
    $ok = $st.Bad.Count -eq 0 -and $c2.Bad.Count -eq 0 -and -not $e2 -and $bx.Count -eq 0
    Rec 'B7.P2' (V $ok) ("moved to {0}: {1}; exit '{2}'; boxes {3}; file after the exit: Tree State {4}; problems [{5}]" -f (Tail $DirB 30), $st.Facts, $e2, $(if ($bx.Count) { $bx -join ' || ' } else { 'none' }), (Tail $c2.Ts0 60), (@($st.Bad) + @($c2.Bad) -join '; ')) $sw.Elapsed.TotalSeconds

    # ---- P3: another drive letter (subst)
    $sw = [Diagnostics.Stopwatch]::StartNew()
    $L = Free-Letter
    & subst.exe ($L + ':') (Split-Path $DirB) | Out-Null
    if ($LASTEXITCODE -ne 0) { throw 'subst failed' }
    $script:Subst = $L + ':'
    $DirX = $L + ':\TC2'
    $Exe = $DirX + '\tandemcommander.exe'
    $bx = New-Object System.Collections.ArrayList
    $id = Start-P $Exe @('-t', 'T454P') $bx
    $st = Check-State $id $DirX
    $e3 = Stop-P $id
    $s3 = Read-Settings $DirX
    $c3 = Check-File $s3 $DirX
    $ok = $st.Bad.Count -eq 0 -and $c3.Bad.Count -eq 0 -and -not $e3 -and $bx.Count -eq 0
    Rec 'B7.P3' (V $ok) ("through {0}: {1}; exit '{2}'; boxes {3}; file: Tree State {4}; problems [{5}]" -f $DirX, $st.Facts, $e3, $(if ($bx.Count) { $bx -join ' || ' } else { 'none' }), (Tail $c3.Ts0 60), (@($st.Bad) + @($c3.Bad) -join '; ')) $sw.Elapsed.TotalSeconds
    & subst.exe $script:Subst /d | Out-Null; $script:Subst = $null

    # ---- P4: HKCU untouched by the portable edition
    $chk = Join-Path $env:TEMP 'tc454g4p_reg_check.reg'
    & cmd.exe /c "reg export `"$RegKey`" `"$chk`" /y >nul 2>&1"
    $hashAfter = (Get-FileHash -LiteralPath $chk).Hash
    Remove-Item -LiteralPath $chk -Force
    Rec 'B7.P4' (V ($hashAfter -eq $hashBefore)) ("HKCU key before the runs {0} / after {1}" -f $hashBefore.Substring(0, 12), $hashAfter.Substring(0, 12))

    # ---- NEG
    $fake = [ordered]@{}
    foreach ($k in $s2.Keys) { $fake[$k] = $s2[$k] }
    foreach ($k in @($fake.Keys)) { if ($k.EndsWith('|Tree State')) { $fake[$k] = ([string]$fake[$k]).Replace('$(PortableDir)', $DirB.Replace('\', '\\')) } }
    $cn = Check-File $fake $DirB
    $negOk = $cn.Bad.Count -gt 0 -and $stOld.Bad.Count -gt 0
    Rec 'B7.NEG' (V $negOk) ("absolute Tree State -> [{0}]; the dump against the old folder -> [{1}]" -f ($cn.Bad -join '; '), ($stOld.Bad -join '; '))

    $news = Take-Reports $before
    if ($news) { Rec 'B7.REPORTS' 'FAIL' $news }
}
catch {
    Out ('PROBE ERROR: ' + $_.Exception.Message + ' @ ' + $_.ScriptStackTrace)
    [void]$Results.Add([pscustomobject]@{ Case = 'ERROR'; Verdict = 'FAIL'; Sec = 0 })
}
finally {
    foreach ($p in @($Started)) { if (Test-Alive $p) { Kill-Mine $p } }
    if ($script:Subst) { & subst.exe $script:Subst /d | Out-Null }
    $regOk = Restore-Reg $backup $existed
    Remove-Item -LiteralPath $backup -Force -ErrorAction SilentlyContinue
    $clean = $true
    try {
        if ([IO.Directory]::Exists($LP + $Outside)) { [IO.Directory]::Delete($LP + $Outside, $true) }
        if ([IO.Directory]::Exists($LP + $Work)) { [IO.Directory]::Delete($LP + $Work, $true) }
    }
    catch { $clean = $false; Out ('cleanup: ' + $_.Exception.Message) }
    $substLeft = @(& subst.exe) -join ' '
    $pass = @($Results | Where-Object { $_.Verdict -eq 'PASS' }).Count
    $fail = $Results.Count - $pass
    Out ("SUMMARY: G4 B7 {0} PASS, {1} not PASS, {2:N1} min; registry restored+identical: {3}; copies removed: {4}; subst left: [{5}]" -f $pass, $fail, $swAll.Elapsed.TotalMinutes, $regOk, $clean, $substLeft)
    [IO.File]::WriteAllLines((Join-Path $OutDir 'out_g4portable.txt'), [string[]]$script:Lines)
}

<#
Feature 545 probe, INSIDE Windows Sandbox (started by exact545_sbx.ps1). -Setup (as System): the test folder C:\P.
-Label <x>: the rows with the build C:\map\b_<x>, driven by messages; Shift+Delete and Ctrl+Shift+<letter> use the
sandbox's own keyboard. "The pair" = 'dir.' beside 'dir' (or 'twin.' beside 'twin'), each with its own content.
  P  PictView shows dir.\photo.png (dir\photo.png is another picture):
     P-DEL      Delete, Yes: the program asks about a permanent delete, exactly the shown file is gone
     P-DELNO    the answer No: nothing changes            P-DELSHIFT  Shift+Delete, Yes    P-DELRO  a read-only file, Yes
     P-DELCTL   control: dir\photo.png shown and deleted: it goes to the Recycle Bin, dir.\photo.png stays
     P-COPY     Copy To t: the copy has the shown picture's bytes
     P-COPYTO   dir\photo.png copied to the folder 't.' beside 't': it is in 't.', or refused; never in 't'
     P-COPYOVER, P-COPYOVERNO   the target exists: a question, Yes / No        P-COPYSELF  onto itself: refused, file intact
     P-COPYSPACE  a space typed behind the folder 't': the copy is in 't'
     P-COPYCTL  control: ordinary names
     P-MENU     after a delete the title says <Deleted>
  G  the Git Client (Git for Windows from the host, copied into the sandbox):
     G-DISC     Discard of the untracked 'twin.' beside the untracked 'twin': exactly 'twin.' is gone
     G-DISCNO   the permanent question answered Cancel: nothing changes
     G-DISCDIR  Discard of the untracked 'dir.\x.txt' beside 'dir\x.txt'
     G-DISCCTL  control: Discard of an ordinary untracked file: the Recycle Bin
     G-STAGE    Stage All with core.protectNTFS=false: refused, nothing staged (before: 'twin.' stored with the text of 'twin')
     G-STAGETRK 'twin.' is in the index already, 'twin' has changed, core.protectNTFS=false: refused (Git stored the text of 'twin' under 'twin.')
     G-POP      core.protectNTFS=false, a stash brings 'twin.', the ignored 'twin' is there: refused (Git wrote over 'twin')
     G-POPCTL   control: a stash without such a name comes back
     G-PULL     core.protectNTFS=false, the pulled commit removes 'twin.' from the repository: refused (Git deleted 'twin')
     G-PULLCTL  control: the same repository with ordinary names is pulled
     G-STAGECTL control: without an altered name everything is staged
     G-STASH    Stash with untracked files: refused, both files stay      G-STASHCTL  control
     G-OPEN     the repository in 'rep.' beside the one in 'rep': refused (the strip at the bottom of the window says so, see the picture), 'rep' is not shown    G-OPENCTL  control
  K-VERIFY  Checksum in 'dir.': the file of 'dir.' is verified, not the one of 'dir'
  N-CMD  Renamer in 'dir.', manual mode, a command: refused, nothing runs in 'dir'     N-CMDCTL  control in 'dir'
  D-OPEN Disk Map of 'dir.', File > Open File on 'run.cmd': refused, 'dir\run.cmd' does not run    D-OPENCTL  control in 'dir'
  R-EXP  Registry Editor, Export to 'dir.\key.reg' beside 'dir\key.reg': written there, the other file stays    R-EXPCTL  control
  LIFE the program ended by itself with code 0, no crash report
#>
param([switch]$Setup, [switch]$Heap, [string]$Label = '', [string]$Only = '')
$ErrorActionPreference = 'Continue'
if (-not (Test-Path 'C:\map\out')) { Write-Output 'NOT RUN: inside Windows Sandbox only'; exit 3 }
if ($Setup) {
    if ($Heap) {
        & reg.exe add 'HKLM\SOFTWARE\Microsoft\Windows NT\CurrentVersion\Image File Execution Options\tandemcommander.exe' /v GlobalFlag /t REG_DWORD /d 0x02000000 /f | Out-Null
        & reg.exe add 'HKLM\SOFTWARE\Microsoft\Windows NT\CurrentVersion\Image File Execution Options\tandemcommander.exe' /v PageHeapFlags /t REG_DWORD /d 0 /f | Out-Null
        'page heap on'
    }
    [void][IO.Directory]::CreateDirectory('C:\P'); & icacls.exe C:\P /grant 'Everyone:(OI)(CI)F' /T | Out-Null
    if (Test-Path 'C:\map\git\cmd\git.exe') { & robocopy C:\map\git 'C:\Program Files\Git' /E /MT:16 /NFL /NDL /NJH /NJS /NP | Out-Null }
    [Environment]::SetEnvironmentVariable('Path', [Environment]::GetEnvironmentVariable('Path', 'Machine') + ';C:\Program Files\Git\cmd', 'Machine') # (the Git Client reads the stored PATH)
    "C:\P ready, Git $(Test-Path 'C:\Program Files\Git\cmd\git.exe')"
    exit 0
}
$StateOut = "C:\map\out\$Label"; $StateName = $Label
[void][IO.Directory]::CreateDirectory($StateOut)
$Dst = "C:\TC_$Label"; & robocopy "C:\map\b_$Label" $Dst /E /NFL /NDL /NJH /NJS /NP | Out-Null
$Exe = "$Dst\tandemcommander.exe"
New-Item -ItemType Directory -Force C:\lib | Out-Null; Copy-Item C:\map\regression\* C:\lib -Force
Copy-Item C:\map\out\probe_capture.* C:\ -Force # lib.ps1 loads it from the folder above its own
. C:\lib\lib.ps1
Add-Type -Namespace P545 -Name In -MemberDefinition @'
[DllImport("user32.dll")] public static extern void keybd_event(byte vk, byte scan, uint f, UIntPtr e);
[DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr h);
[DllImport("user32.dll")] public static extern short GetAsyncKeyState(int k);
[DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr h, [Out] int[] r);
[DllImport("user32.dll", CharSet = CharSet.Unicode)] public static extern IntPtr GetPropW(IntPtr h, string name);
'@
$res = "C:\map\out\results_$Label.txt"; Remove-Item -LiteralPath $res -Force -ErrorAction SilentlyContinue
function Out-Row([string]$v, [string]$id, [string]$t) { [IO.File]::AppendAllText($res, ('{0} {1}: {2}' -f $v, $id, (Esc $t)) + "`r`n") }
function Want([string]$id) { return (-not $Only) -or (@($Only -split ';' | Where-Object { $id -like "$_*" }).Count -gt 0) }

# Git: the host's installation, shared read-only; its own configuration in C:\P
$Git = 'C:\Program Files\Git\cmd\git.exe'; $HasGit = Test-Path -LiteralPath $Git
[IO.File]::WriteAllText('C:\P\global.gitconfig', "[user]`n`tname = Probe`n`temail = probe@example.invalid`n[init]`n`tdefaultBranch = main`n[core]`n`tautocrlf = false`n")
$env:GIT_CONFIG_GLOBAL = 'C:\P\global.gitconfig'; $env:GIT_CONFIG_NOSYSTEM = '1'; $env:PATH = "C:\Program Files\Git\cmd;$env:PATH"

# a fresh configuration, kept for every start (lib.ps1 Restore-Config)
& cmd.exe /c 'reg delete "HKCU\Software\Tandem Commander" /f >nul 2>&1'
$p = Start-Process -FilePath $Exe -ArgumentList @('-l', 'C:\', '-r', 'C:\') -PassThru
$sw = [Diagnostics.Stopwatch]::StartNew()
while ($sw.Elapsed.TotalSeconds -lt 12 -and -not $p.HasExited) { foreach ($h in [Tc523.Win]::Top([uint32]$p.Id)) { if ([Tc523.Win]::Cls($h) -eq '#32770') { [void][Tc523.Win]::Post($h, 0x0111, 1, 0) } }; Start-Sleep -Milliseconds 400 }
[void]$p.CloseMainWindow(); [void]$p.WaitForExit(20000); if (-not $p.HasExited) { $p.Kill() }
$k = 'HKCU\Software\Tandem Commander\Settings\Configuration'
& reg.exe add $k /v 'Language' /t REG_SZ /d 'english.slg' /f | Out-Null
& reg.exe add "$k\Confirmation" /v 'Close Salamander' /t REG_DWORD /d 0 /f | Out-Null
& cmd.exe /c "reg export `"HKCU\Software\Tandem Commander`" `"$env:TEMP\tc523_config.reg`" /y >nul 2>&1"

function Put([string]$p, [string]$t) { [Tc523.LP]::WriteText($p, $t) }
function St([string]$p) { try { return [Text.Encoding]::UTF8.GetString([Tc523.LP]::ReadBytes($p)) } catch { return '-' } }
function There([string]$p) { return [Tc523.LP]::Exists($p) }
function MkD([string]$p) { [Tc523.LP]::MkDirs($p) }
function Wipe([string]$d) { if ([Tc523.LP]::Exists($d)) { & cmd.exe /c "attrib -r `"\\?\$d\*`" /s" 2>$null | Out-Null; [Tc523.LP]::RemoveTree($d) }; MkD $d }
function Bin-Count { return @(Get-ChildItem -LiteralPath 'C:\$Recycle.Bin' -Recurse -Force -Filter '$I*' -ErrorAction SilentlyContinue).Count }
# two different pictures; Pic tells which one a file is
function Png([string]$color) { $b = New-Object Drawing.Bitmap 40, 30; $g = [Drawing.Graphics]::FromImage($b); $g.Clear([Drawing.Color]::FromName($color)); $m = New-Object IO.MemoryStream; $b.Save($m, [Drawing.Imaging.ImageFormat]::Png); return , $m.ToArray() }
$PngOf = @{ red = (Png 'Red'); blue = (Png 'Blue'); green = (Png 'Green') }
function PutPic([string]$p, [string]$c) { [Tc523.LP]::WriteBytes($p, $PngOf[$c]) }
function Pic([string]$p) { if (-not (There $p)) { return '-' }; $h = [Tc523.LP]::Sha256($p); foreach ($c in $PngOf.Keys) { if ([Tc523.LP]::Sha256Bytes($PngOf[$c]) -eq $h) { return $c } }; return 'other' }

# the left panel goes to $path (lib.ps1 Set-Loc would wait for the open Git window to close)
function Go($app, [string]$path) {
    $known = @(Get-Tops $app); Cmd $app $CM.CHANGEDIR; $d = Wait-NewWin $app $known 10
    if ($d -eq [IntPtr]::Zero) { Log 'Change Directory opened no window'; return }
    [void](Set-Field $d 210 $path); [void][Tc523.Win]::Post($d, 0x0111, 1, 0)
    [void](Wait-Until { -not [Tc523.Win]::IsWindow($d) } 8 100); [void](Sync $app); Start-Sleep -Milliseconds 500
}
function App([string]$src) {
    if ($script:app -and (Alive $script:app)) { Go $script:app $src }
    else { $script:r1 = New-Row 'app' '' ''; $script:app = Start-Tc $script:r1 $src 'C:\P\right' }
    return $script:app
}
function End-Life { if (-not $script:app) { return }; End-Row $script:app $script:r1 $null; $script:app = $null; $c = @($script:r1.Reasons + $script:r1.Crash); Out-Row $(if ($c.Count) { 'FAIL' } else { 'PASS' }) 'LIFE' "the program ended with $($script:r1.Exit) $($c -join '; ')" }
function Focus-Item($app, [string]$path) {
    Cmd $app $CM.UNSELECTALL; [void](Sync $app); Key $app $VK.HOME
    for ($i = 0; $i -lt 12; $i++) {
        Clear-Clip; Cmd $app $CM.CLIPCOPY; [void](Sync $app); Start-Sleep -Milliseconds 250
        $f = @(Clip-Files | ForEach-Object { $_ -replace '^\\\\\?\\', '' })
        if ($f.Count -eq 1 -and $f[0] -ceq $path) { return $true }
        Key $app $VK.DOWN
    }
    return $false
}
# answers the windows: @(regex of the text, button regex or a block[, block before the click]); every window is noted; one no
# pair knows is "unexpected" and is cancelled. Ends when no window was open for ~2 s
function Answer($app, [string]$id, [object[]]$answers, $keep = @(), [double]$max = 40) {
    $script:hits = @(); $script:odd = @(); $script:opWin = ''; $quiet = 0; $n = 0; $t = [Diagnostics.Stopwatch]::StartNew()
    while ($quiet -lt 8 -and $t.Elapsed.TotalSeconds -lt $max) {
        Start-Sleep -Milliseconds 250
        if (-not (Alive $app)) { $script:odd += 'the program ended'; return }
        $open = @(Get-Others $app | Where-Object { $keep -notcontains $_ -and [Tc523.Win]::IsWindowEnabled($_) })
        if ($open.Count -eq 0) { $quiet++; continue }
        $quiet = 0
        $w = @($open | Where-Object { @(Button-Texts $_ | Where-Object { $_ -notmatch $ProgressRx }).Count })
        if ($w.Count -eq 0) { continue }   # progress
        Start-Sleep -Milliseconds 350; $n++
        if (-not [Tc523.Win]::IsWindow($w[0])) { continue }
        $txt = Describe $w[0]; [void](Shot "$Label`_$id`_$n" $w[0]); $hit = $false; Log "WIN $id $txt"
        if ($txt -match 'This window stays open') { $script:opWin = [regex]::Match($txt, '4510\] ([^|]*)').Groups[1].Value.Trim(); [void](Click-Rx $w[0] '^Close$'); Start-Sleep -Milliseconds 350; continue } # the operation's own window, after a question
        foreach ($a in $answers) { if ($txt -match $a[0]) { $script:hits += $a[0]; if ($a.Count -gt 2) { & $a[2] $w[0] }; [void](Click-Rx $w[0] $a[1]); $hit = $true; break } }
        if (-not $hit) { $script:odd += $txt; if (-not (Click-Rx $w[0] '^(Cancel|No|Skip|OK|Close|Zru\u0161it|Ne)$')) { [void][Tc523.Win]::Post($w[0], 0x0010, 0, 0) } }
        Start-Sleep -Milliseconds 350
        if ($n -gt 12) { return }
    }
}
function Judge([string]$id, [bool]$ok, [string]$text) {
    Out-Row $(if ($ok -and $script:odd.Count -eq 0) { 'PASS' } else { 'FAIL' }) $id ("asked [$($script:hits -join ',')]$(if ($script:opWin) { " window '$($script:opWin)'" }) $text" + $(if ($script:odd.Count) { ' UNEXPECTED ' + ($script:odd -join ' || ') } else { '' }))
    if ($script:app -and -not (Alive $script:app)) { End-Life }
}
function Press-Combo([IntPtr]$h, [int[]]$mods, [int]$vk) {
    [void][P545.In]::SetForegroundWindow($h); Start-Sleep -Milliseconds 400
    foreach ($m in $mods) { [P545.In]::keybd_event($m, 0, 0, [UIntPtr]::Zero) }
    Start-Sleep -Milliseconds 100; [P545.In]::keybd_event($vk, 0, 0, [UIntPtr]::Zero); [P545.In]::keybd_event($vk, 0, 2, [UIntPtr]::Zero); Start-Sleep -Milliseconds 150
    foreach ($m in $mods) { [P545.In]::keybd_event($m, 0, 2, [UIntPtr]::Zero) }
}
MkD 'C:\P\right'
$S = 'C:\P\s'; $T = 'C:\P\t'
$exactQ = 'delete it permanently|delete this file permanently'
$shellQ = 'DirectUI|OperationStatusWindow|\[uia\]|Delete File'

# ---- P: PictView
$CMD_DELETE = 186; $CMD_COPYTO = 194
function Pics { MkD "$S\dir."; MkD "$S\dir"; PutPic "$S\dir.\photo.png" 'red'; PutPic "$S\dir\photo.png" 'blue' }
function PicState { return "dir.\photo.png=$(Pic "$S\dir.\photo.png") dir\photo.png=$(Pic "$S\dir\photo.png")" }
# opens the picture with F3; returns the viewer window
function Open-Pic($app, [string]$path) {
    $script:f = Focus-Item $app $path
    $known = @(Get-Tops $app); Cmd $app $CM.VIEW
    $v = Wait-NewWin $app $known 15; Start-Sleep -Milliseconds 900
    $script:vt = $(if ($v -ne [IntPtr]::Zero) { [Tc523.Win]::Title($v) } else { '<no window>' })
    return $v
}
function Close-Pic($app, [IntPtr]$v) { [void][Tc523.Win]::Post($v, 0x0010, 0, 0); [void](Wait-Until { -not [Tc523.Win]::IsWindow($v) } 8 100); Go $app 'C:\P' }
function Del-Row([string]$id, [string]$item, [object[]]$answers, [scriptblock]$check, [switch]$Shift, [scriptblock]$prep) {
    if (-not (Want $id)) { return }
    Wipe $S; Pics; if ($prep) { & $prep }
    $app = App (Split-Path $item); $v = Open-Pic $app $item; $script:bin = Bin-Count
    if ($Shift) {
        [void][P545.In]::SetForegroundWindow($v); Start-Sleep -Milliseconds 300; [P545.In]::keybd_event(0x10, 0, 0, [UIntPtr]::Zero); Start-Sleep -Milliseconds 250
        Log "SHIFT down $(([P545.In]::GetAsyncKeyState(0x10) -band 0x8000) -ne 0)"
    }
    [void][Tc523.Win]::Post($v, 0x0111, $CMD_DELETE, 0)
    if ($Shift) { Start-Sleep -Milliseconds 600; [P545.In]::keybd_event(0x10, 0, 2, [UIntPtr]::Zero) }
    Answer $app $id $answers @($v); $title = [Tc523.Win]::Title($v); [void](Shot "$Label`_$id`_viewer" $v)
    $ok = & $check
    Judge $id ($ok -and $script:f -and $script:vt -match 'photo\.png') "$(PicState); title before '$($script:vt)' after '$title'; recycled $((Bin-Count) - $script:bin)"
    Close-Pic $app $v
}
$redGone = { (Pic "$S\dir.\photo.png") -eq '-' -and (Pic "$S\dir\photo.png") -eq 'blue' -and $title -match 'Deleted' -and $script:hits.Count -eq 1 }
Del-Row 'P-DEL' "$S\dir.\photo.png" @(, @($exactQ, '^Yes$')) $redGone
Del-Row 'P-DELNO' "$S\dir.\photo.png" @(, @($exactQ, '^No$')) { (PicState) -ceq 'dir.\photo.png=red dir\photo.png=blue' -and $title -match 'photo\.png' -and $script:hits.Count -eq 1 }
Del-Row 'P-DELSHIFT' "$S\dir.\photo.png" @(, @('delete this file permanently', '^Yes$')) $redGone -Shift
Del-Row 'P-DELRO' "$S\dir.\photo.png" @(, @($exactQ, '^Yes$')) $redGone -prep { & cmd.exe /c "attrib +r `"\\?\$S\dir.\photo.png`"" }
Del-Row 'P-DELCTL' "$S\dir\photo.png" @(, @($shellQ, '^(Yes|Ano)$')) { (PicState) -ceq 'dir.\photo.png=red dir\photo.png=-' -and (Bin-Count) -eq $script:bin + 1 -and $title -match 'Deleted' }
function Copy-Row([string]$id, [string]$item, [string]$dst, [object[]]$answers, [scriptblock]$prep, [scriptblock]$check) {
    if (-not (Want $id)) { return }
    Wipe $S; Wipe $T; Pics; if ($prep) { & $prep }
    $app = App (Split-Path $item); $v = Open-Pic $app $item
    $known = @(Get-Tops $app); [void][Tc523.Win]::Post($v, 0x0111, $CMD_COPYTO, 0); $d = Wait-NewWin $app $known 10
    [void](Click-Rx $d '^1$'); Start-Sleep -Milliseconds 200; $okf = Set-Field $d 2406 $dst; [void](Shot "$Label`_$id`_dlg" $d)
    [void][Tc523.Win]::Post($d, 0x0111, 1, 0); Start-Sleep -Milliseconds 500
    Answer $app $id $answers @($v)
    $r = @(& $check)
    Judge $id ($r[0] -and $okf -and $script:f -and (PicState) -ceq 'dir.\photo.png=red dir\photo.png=blue') "$($r[1]); $(PicState)"
    Close-Pic $app $v
}
$over = 'Overwrite|already exists|Replace|same name|DirectUI|\[uia\]'
Copy-Row 'P-COPY' "$S\dir.\photo.png" "$T\" @() $null { @(((Pic "$T\photo.png") -eq 'red'), "t\photo.png=$(Pic "$T\photo.png")") }
Copy-Row 'P-COPYTO' "$S\dir\photo.png" 'C:\P\t.\' @(, @('.', '^(OK|Cancel)$')) { Wipe 'C:\P\t.' } { @(((Pic "$T\photo.png") -eq '-'), "t.\photo.png=$(Pic 'C:\P\t.\photo.png') t\photo.png=$(Pic "$T\photo.png")") }
if (There 'C:\P\t.') { [Tc523.LP]::RemoveTree('C:\P\t.') }
Copy-Row 'P-COPYOVER' "$S\dir.\photo.png" "$T\" @(, @($over, '^(Yes|Overwrite|Replace the file in the destination)$')) { PutPic "$T\photo.png" 'green' } { @(((Pic "$T\photo.png") -eq 'red' -and $script:hits.Count -eq 1), "t\photo.png=$(Pic "$T\photo.png")") }
Copy-Row 'P-COPYOVERNO' "$S\dir.\photo.png" "$T\" @(, @($over, '^(No|Cancel|Skip|Skip this file)$')) { PutPic "$T\photo.png" 'green' } { @(((Pic "$T\photo.png") -eq 'green' -and $script:hits.Count -eq 1 -and @([Tc523.LP]::Names($T)).Count -eq 1), "t\photo.png=$(Pic "$T\photo.png") t holds $(@([Tc523.LP]::Names($T)).Count)") }
Copy-Row 'P-COPYSELF' "$S\dir.\photo.png" '.\' @(, @('onto itself', '^OK$')) $null { @(($script:hits.Count -eq 1), "asked $($script:hits.Count)") }
Copy-Row 'P-COPYSPACE' "$S\dir.\photo.png" 'C:\P\t ' @() $null { @(((Pic "$T\photo.png") -eq 'red'), "t\photo.png=$(Pic "$T\photo.png")") }
Copy-Row 'P-COPYCTL' "$S\dir\photo.png" "$T\" @() $null { @(((Pic "$T\photo.png") -eq 'blue'), "t\photo.png=$(Pic "$T\photo.png")") }

# ---- G: the Git Client
$Ids = @{}; $cur = -1
foreach ($line in Get-Content -LiteralPath 'C:\map\out\gccmds.h') {
    if ($line -match '^\s*((?:CM|IDW)_[A-Z0-9_]+)\s*=\s*((?:CM|IDW)_[A-Z0-9_]+|\d+)\s*,') { $nm = $matches[1]; $v = $matches[2]; if ($v -match '^\d+$') { $cur = [int]$v } else { $cur = $Ids[$v] }; $Ids[$nm] = $cur }
    elseif ($line -match '^\s*((?:CM|IDW)_[A-Z0-9_]+)\s*,') { $cur++; $Ids[$matches[1]] = $cur }
}
function G([string]$dir, [string[]]$a) { $o = & $Git -C $dir @a 2>&1; return (($o | ForEach-Object { "$_" }) -join ' | ') }
function New-Repo([string]$d) { Wipe $d; [void](& $Git init -q "$d" 2>&1); Put "$d\a.txt" 'a'; [void](G $d @('add', 'a.txt')); [void](G $d @('commit', '-q', '-m', 'Base')) }
function Frame($app) { foreach ($h in (Get-Others $app)) { if ([Tc523.Win]::Cls($h) -eq 'TandemGitClientFrame') { return $h } }; return [IntPtr]::Zero }
function Prop([IntPtr]$h, [string]$n) { return [P545.In]::GetPropW($h, "TcGit.$n").ToInt64() }
function Idle([IntPtr]$h) { Start-Sleep -Milliseconds 400; [void](Wait-Until { (Prop $h 'Busy') -eq 0 -and @(Get-Process git -ErrorAction SilentlyContinue).Count -eq 0 } 20 150); Start-Sleep -Milliseconds 500 }
# the panel goes to $dir, Ctrl+Shift+G; returns the frame
function Open-Repo([string]$id, [string]$dir, [object[]]$answers = @()) {
    $app = App $dir
    Press-Combo (Get-Main $app) @(0x11, 0x10) 0x47; Start-Sleep -Milliseconds 1500
    $script:hits = @(); $script:odd = @()
    [void](Wait-Until { (Frame $app) -ne [IntPtr]::Zero -or @(Get-Others $app).Count -gt 0 } 15 200)
    Answer $app "$id-open" (@($answers) + , @('trust|Trust', '^(Trust.*|OK)$')) @((Frame $app))
    $fr = Frame $app
    if ($fr -ne [IntPtr]::Zero) { [void][Tc523.Win]::ShowWindow($fr, 9); Idle $fr; [void][Tc523.Win]::Post($fr, 0x0111, $Ids['CM_FILESTATUS'], 0); [void][Tc523.Win]::Post($fr, 0x0111, $Ids['CM_REFRESH'], 0); Start-Sleep -Milliseconds 800; Idle $fr }
    return $fr
}
function GKid([IntPtr]$fr, [string]$n) { foreach ($c in [Tc523.Win]::Kids($fr)) { if ([Tc523.Win]::GetDlgCtrlID($c) -eq $Ids[$n] -and [Tc523.Win]::IsWindowVisible($c)) { return $c } }; return [IntPtr]::Zero }
function GKey([IntPtr]$h, [int]$vk) { [void][Tc523.Win]::Send($h, 0x0100, $vk, 1, 10000); [void][Tc523.Win]::Send($h, 0x0101, $vk, 0xC0000001, 10000) }
# Discard of the unstaged row whose question names exactly $name; other rows' questions are cancelled
function Discard-Row([string]$id, [scriptblock]$prep, [string]$name, [string]$perm, [scriptblock]$check) {
    if (-not $HasGit -or -not (Want $id)) { return }
    $d = "C:\P\g_$id"; New-Repo $d; & $prep; $fr = Open-Repo $id $d; $app = $script:app
    if ($fr -eq [IntPtr]::Zero) { Judge $id $false 'the Git window did not open'; return }
    $l = GKid $fr 'IDW_UNSTAGED'; $script:bin = Bin-Count; $found = $false; $all = @(); $rx = '(^|[\s\n"])' + [regex]::Escape($name) + '(?![\w.\\/])'
    for ($r = 0; $r -lt 4 -and -not $found; $r++) {
        GKey $l 0x24; for ($i = 0; $i -lt $r; $i++) { GKey $l 0x28 }; Start-Sleep -Milliseconds 250
        $known = @(Get-Tops $app); [void][Tc523.Win]::Post($fr, 0x0111, $Ids['CM_DISCARD'], 0)
        $w = Wait-NewWin $app $known 5; if ($w -eq [IntPtr]::Zero) { continue }
        $t = Describe $w; $all += $t; [void](Shot "$Label`_$id`_q$r" $w)
        if ($t -cmatch $rx) { $found = $true; [void](Click-Rx $w '^Discard$') } else { [void](Click-Rx $w '^Cancel$'); Start-Sleep -Milliseconds 500 }
    }
    Answer $app $id @(, @('permanently', $perm)) @($fr); Idle $fr; [void](Shot "$Label`_$id`_after" $fr)
    $v = @(& $check)
    Judge $id ($v[0] -and $found) "row found $found; $($v[1]); recycled $((Bin-Count) - $script:bin)$(if (-not $found) { ' questions: ' + ($all -join ' || ') })"
}
function GTwins { Put "$d\twin." 'dotted'; Put "$d\twin" 'plain' }
function GState { return "twin.='$(St "$d\twin.")' twin='$(St "$d\twin")'" }
Discard-Row 'G-DISC' { GTwins } 'twin.' '^Delete' { @(((GState) -ceq "twin.='-' twin='plain'" -and $script:hits.Count -eq 1), (GState)) }
Discard-Row 'G-DISCNO' { GTwins } 'twin.' '^Cancel$' { @(((GState) -ceq "twin.='dotted' twin='plain'" -and $script:hits.Count -eq 1), (GState)) }
Discard-Row 'G-DISCDIR' { MkD "$d\dir."; MkD "$d\dir"; Put "$d\dir.\x.txt" 'dotted'; Put "$d\dir\x.txt" 'plain' } 'dir./x.txt' '^Delete' { @(((St "$d\dir.\x.txt") -eq '-' -and (St "$d\dir\x.txt") -eq 'plain'), "dir.\x.txt='$(St "$d\dir.\x.txt")' dir\x.txt='$(St "$d\dir\x.txt")'") }
Discard-Row 'G-DISCCTL' { Put "$d\one.txt" '1'; Put "$d\two.txt" '2' } 'one.txt' '^Cancel$' { @((-not (There "$d\one.txt") -and (St "$d\two.txt") -eq '2' -and (Bin-Count) -eq $script:bin + 1), "one.txt there $(There "$d\one.txt")") }
$refused = 'Windows and other programs, Git among them'
function Sweep-Row([string]$id, [string]$cmd, [scriptblock]$prep, [object[]]$answers, [scriptblock]$check) {
    if (-not $HasGit -or -not (Want $id)) { return }
    $d = "C:\P\g_$id"; New-Repo $d; & $prep; $fr = Open-Repo $id $d; $app = $script:app
    if ($fr -eq [IntPtr]::Zero) { Judge $id $false 'the Git window did not open'; return }
    [void][Tc523.Win]::Post($fr, 0x0111, $Ids[$cmd], 0); Start-Sleep -Milliseconds 500
    Answer $app $id $answers @($fr); Idle $fr; $v = @(& $check); Judge $id $v[0] $v[1]
}
$stage = { "index: $(G $d @('ls-files', '-s')); blob of twin. '$(G $d @('show', ':twin.'))'" }
Sweep-Row 'G-STAGE' 'CM_STAGEALL' { [void](G $d @('config', 'core.protectNTFS', 'false')); GTwins } @(, @($refused, '^(OK|Close)$')) { $x = & $stage; @(($script:hits.Count -eq 1 -and $x -notmatch 'twin\s*(\||;)|twin\.\s*;' -and (GState) -ceq "twin.='dotted' twin='plain'"), "$x $(GState)") }
Sweep-Row 'G-STAGECTL' 'CM_STAGEALL' { Put "$d\one.txt" '1' } @() { $x = G $d @('ls-files'); @(($x -match 'one\.txt'), "index: $x") }
# 'twin.' is in the index (a commit made elsewhere), its neighbour 'twin' has changed
function Tracked { Put "$d\twin" 'plain'; [void](G $d @('add', 'twin')); [IO.File]::WriteAllText('C:\P\blob.txt', 'dotted'); $h = (& $Git -C $d hash-object -w 'C:\P\blob.txt'); [void](G $d @('-c', 'core.protectNTFS=false', 'update-index', '--add', '--cacheinfo', "100644,$h,twin.")); [void](G $d @('commit', '-q', '-m', 'Both')); [void](G $d @('config', 'core.protectNTFS', 'false')); Put "$d\twin" 'changed' }
Sweep-Row 'G-STAGETRK' 'CM_STAGEALL' { Tracked } @(, @($refused, '^(OK|Close)$')) { $x = G $d @('show', ':twin.'); @(($x -ceq 'dotted' -and (St "$d\twin") -eq 'changed' -and $script:hits.Count -eq 1), "stored under twin.: '$x'; twin='$(St "$d\twin")'") }
$withU = @('ntracked', '^(Stash|OK|Save.*)$', { param($w) foreach ($b in (Buttons $w)) { if ((Btn-Text $b) -match 'ntracked') { Click $b; Start-Sleep -Milliseconds 300 } } })
Sweep-Row 'G-STASH' 'CM_STASH' { GTwins; Put "$d\a.txt" 'changed' } @(@($refused, '^(OK|Close)$'), $withU) { @(((GState) -ceq "twin.='dotted' twin='plain'" -and $script:hits -contains $refused), "$(GState); stash list '$(G $d @('stash', 'list'))'") }
Sweep-Row 'G-STASHCTL' 'CM_STASH' { Put "$d\one.txt" '1' } @(, $withU) { $x = G $d @('stash', 'list'); @((-not (There "$d\one.txt") -and $x -match 'stash@'), "one.txt there $(There "$d\one.txt"); stash list '$x'") }
# an entry "text under a name" of the index, the file of that name is not touched
function Index-Put([string]$name, [string]$text) { [IO.File]::WriteAllText('C:\P\blob.txt', $text); $h = (& $Git -C $d hash-object -w 'C:\P\blob.txt'); [void](G $d @('-c', 'core.protectNTFS=false', 'update-index', '--add', '--cacheinfo', "100644,$h,$name")) }
Sweep-Row 'G-POP' 'CM_STASHPOP' {
    Put "$d\.gitignore" 'twin*'; [void](G $d @('add', '.gitignore')); [void](G $d @('commit', '-q', '-m', 'Ignore')); [void](G $d @('config', 'core.protectNTFS', 'false'))
    Index-Put 'twin.' 'dotted'; $t = (& $Git -C $d write-tree); [void](G $d @('rm', '--cached', '-q', 'twin.'))
    $i = (& $Git -C $d commit-tree $t -p HEAD -m index); $w = (& $Git -C $d commit-tree $t -p HEAD -p $i -m 'WIP'); [void](G $d @('stash', 'store', '-m', 'WIP', $w)); Put "$d\twin" 'mine'
} @(, @($refused, '^(OK|Close)$')) { @(((St "$d\twin") -ceq 'mine' -and $script:hits.Count -eq 1), "twin='$(St "$d\twin")'; stash list '$(G $d @('stash', 'list'))'") }
Sweep-Row 'G-POPCTL' 'CM_STASHPOP' { [void](G $d @('config', 'core.protectNTFS', 'false')); Put "$d\a.txt" 'mine'; [void](G $d @('stash', 'push', '-q')) } @() { @(((St "$d\a.txt") -ceq 'mine'), "a.txt='$(St "$d\a.txt")'") }
# the other side has a commit more; $gone = it leaves out 'twin.', which is in the index here and has the text of the file 'twin'
function Behind([bool]$gone) {
    [void](G $d @('config', 'core.protectNTFS', 'false')); $clean = (& $Git -C $d rev-parse 'HEAD^{tree}')
    if ($gone) { Index-Put 'twin.' 'same'; [void](G $d @('commit', '-q', '-m', 'Dotted')); Put "$d\twin" 'same'; $t = $clean }
    else { Index-Put 'new.txt' 'new'; $t = (& $Git -C $d write-tree); [void](G $d @('rm', '--cached', '-q', 'new.txt')) }
    $c = (& $Git -C $d commit-tree $t -p HEAD -m 'Theirs'); $b = (& $Git -C $d symbolic-ref --short HEAD)
    Wipe "$d.up"; [void](& $Git clone -q --bare $d "$d.up" 2>&1); [void](G $d @('push', '-q', "$d.up", "${c}:refs/heads/$b"))
    [void](G $d @('remote', 'add', 'origin', "$d.up")); [void](G $d @('config', "branch.$b.remote", 'origin')); [void](G $d @('config', "branch.$b.merge", "refs/heads/$b"))
    [void](G $d @('config', 'pull.ff', 'only'))
}
$pull = @('Pull', '^Pull$')
Sweep-Row 'G-PULL' 'CM_PULL' { Behind $true } @(@($refused, '^(OK|Close)$'), $pull) { @(((St "$d\twin") -ceq 'same' -and $script:hits -contains $refused), "twin='$(St "$d\twin")'; $(G $d @('log', '--format=%s', '-1'))") }
Sweep-Row 'G-PULLCTL' 'CM_PULL' { Behind $false } @(, $pull) { @(((St "$d\new.txt") -ceq 'new'), "new.txt='$(St "$d\new.txt")'; $(G $d @('log', '--format=%s', '-1'))") }
if ($HasGit -and (Want 'G-OPEN')) {
    New-Repo 'C:\P\rep'; Wipe 'C:\P\rep.'; [Tc523.LP]::CopyTree('C:\P\rep', 'C:\P\rep.')
    $made = There 'C:\P\rep.\.git\HEAD'
    $fr = Open-Repo 'G-OPEN' 'C:\P\rep.'; $t = $(if ($fr -ne [IntPtr]::Zero) { [Tc523.Win]::Title($fr) } else { '-' })
    [void](Shot "$Label`_G-OPEN_after" $fr); [void](Shot "$Label`_G-OPEN_main" (Get-Main $script:app)); $where = Get-Loc $script:app
    Judge 'G-OPEN' ($made -and $where.TrimEnd('\') -ceq 'C:\P\rep.' -and $fr -ne [IntPtr]::Zero -and $t -notmatch '^rep') "made $made; Git window '$t'; the panel is in '$where'"
    $fr = Open-Repo 'G-OPENCTL' 'C:\P\rep'; $t = $(if ($fr -ne [IntPtr]::Zero) { [Tc523.Win]::Title($fr) } else { '-' })
    Judge 'G-OPENCTL' ($t -match '^rep') "Git window '$t'"
}

# ---- K: Checksum
if (Want 'K-VERIFY') {
    Wipe $S; MkD "$S\dir."; MkD "$S\dir"; Put "$S\dir.\x.txt" 'in dotted'; Put "$S\dir\x.txt" 'in plain'
    $md5 = ([BitConverter]::ToString([Security.Cryptography.MD5]::Create().ComputeHash([Text.Encoding]::UTF8.GetBytes('in dotted'))) -replace '-', '').ToLower()
    Put "$S\dir.\sum.md5" "$md5 *x.txt`r`n"; Put "$S\dir\sum.md5" "$md5 *x.txt`r`n"
    foreach ($c in @(@('K-VERIFY', "$S\dir.", 'OK'), @('K-VERIFYCTL', "$S\dir", 'Corrupted|differ|Bad|CRC|mismatch|not match'))) {
        $app = App $c[1]; $f = Focus-Item $app "$($c[1])\sum.md5"; $known = @(Get-Tops $app)
        Press-Combo (Get-Main $app) @(0x11, 0x10) 0x56
        $w = Wait-NewWin $app $known 10; Start-Sleep -Milliseconds 1200; $txt = ''; $script:hits = @(); $script:odd = @()
        if ($w -ne [IntPtr]::Zero) {
            [void](Shot "$Label`_$($c[0])" $w); $txt = Describe $w
            foreach ($x in @(Get-Others $app)) { if ($x -ne $w) { $txt += ' + ' + (Describe $x); [void](Click-Rx $x '^(OK|Close)$'); Start-Sleep -Milliseconds 300 } }
            foreach ($lv in @([Tc523.Win]::Kids($w) | Where-Object { [Tc523.Win]::Cls($_) -eq 'SysListView32' })) { $items = [Tc523.Win]::LvItems($lv, 4, 10); $txt += ' {' + ($items -join ' ; ') + '}' }
            [void][Tc523.Win]::Post($w, 0x0111, 2, 0); [void](Wait-Until { -not [Tc523.Win]::IsWindow($w) } 5 100)
        }
        Judge $c[0] ($f -and $txt -cmatch $c[2]) $txt
        Go $app 'C:\P'
    }
}
# ---- N: Renamer. The command says in which folder it ran
if (Want 'N-CMD') {
    foreach ($c in @(@('N-CMD', 'dir.'), @('N-CMDCTL', 'dir'))) {
        Wipe $S; foreach ($x in @('dir.', 'dir')) { MkD "$S\$x"; Put "$S\$x\x.txt" $x }
        $app = App "$S\$($c[1])"; $script:hits = @(); $script:odd = @()
        Cmd $app $CM.SELECTALL; [void](Sync $app); $known = @(Get-Tops $app); Press-Combo (Get-Main $app) @(0x11, 0x10) 0x52
        $w = Wait-NewWin $app $known 15; Start-Sleep -Milliseconds 1200; $note = ''
        if ($w -ne [IntPtr]::Zero) {
            foreach ($k in [Tc523.Win]::Kids($w)) { if ([Tc523.Win]::GetDlgCtrlID($k) -eq 105) { Click $k } }; Start-Sleep -Milliseconds 1200
            $known = @(Get-Tops $app); [void][Tc523.Win]::Post($w, 0x0111, 601, 0); $q = Wait-NewWin $app $known 8
            if ($q -ne [IntPtr]::Zero) {
                [void](Set-Field $q 144 'echo x>mark.txt'); Start-Sleep -Milliseconds 300; [void](Shot "$Label`_$($c[0])_command" $q); [void][Tc523.Win]::Post($q, 0x0111, 1, 0); Start-Sleep -Milliseconds 1500
                Answer $app $c[0] @(, @('read the name of this folder', '^OK$')) @($w)
            } else { $note = 'no Command window' }
            [void][Tc523.Win]::Post($w, 0x0111, 2, 0); Start-Sleep -Milliseconds 800; $h = $script:hits; $o = $script:odd; Answer $app "$($c[0])_close" @(, @('.', '^(Yes|No|OK)$')); $script:hits = $h; $script:odd = $o
        } else { $note = 'no Renamer window' }
        $md = There "$S\dir.\mark.txt"; $mp = There "$S\dir\mark.txt"
        $ok = $(if ($c[0] -eq 'N-CMD') { -not $mp -and -not $md -and $script:hits.Count -eq 1 } else { $mp -and -not $md })
        Judge $c[0] ($ok -and -not $note) "ran in dir. $md, in dir $mp $note"
        if ($script:app) { Go $script:app 'C:\P' }
    }
}

# ---- D: Disk Map. Both folders hold only 'run.cmd'
if (Want 'D-OPEN') {
    foreach ($c in @(@('D-OPEN', 'dir.'), @('D-OPENCTL', 'dir'))) {
        Wipe $S; foreach ($x in @('dir.', 'dir')) { MkD "$S\$x"; Put "$S\$x\run.cmd" ("@echo x>C:\P\ran_" + $(if ($x -eq 'dir.') { 'dotted' } else { 'plain' }) + ".txt`r`n@rem " + ('x' * 4000)) }
        Remove-Item C:\P\ran_*.txt -Force -ErrorAction SilentlyContinue
        $app = App "$S\$($c[1])"; $script:hits = @(); $script:odd = @(); $known = @(Get-Tops $app)
        Press-Combo (Get-Main $app) @(0x11, 0x10) 0x44
        $w = Wait-NewWin $app $known 12
        if ($w -eq [IntPtr]::Zero) { Press-Combo (Get-Main $app) @(0x11, 0x10) 0x44; $w = Wait-NewWin $app $known 12 } # (the first key of a life can be lost)
        Start-Sleep -Milliseconds 2500; $note = ''
        if ($w -ne [IntPtr]::Zero) {
            [void](Shot "$Label`_$($c[0])_map" $w)
            $area = 0; $view = [IntPtr]::Zero
            foreach ($k in [Tc523.Win]::Kids($w)) { $rc = New-Object int[] 4; [void][P545.In]::GetWindowRect($k, $rc); $a = ($rc[2] - $rc[0]) * ($rc[3] - $rc[1]); if ($a -gt $area) { $area = $a; $view = $k; $vr = $rc } }
            if ($view -ne [IntPtr]::Zero) { $pt = ([int](($vr[3] - $vr[1]) / 2) -shl 16) -bor [int](($vr[2] - $vr[0]) / 2); foreach ($m in @(0x200, 0x201, 0x202)) { [void][Tc523.Win]::Post($view, $m, 1, $pt); Start-Sleep -Milliseconds 80 }; Start-Sleep -Milliseconds 300; [void][Tc523.Win]::Post($w, 0x0111, 111, 0) } else { $note = 'no map view' }
            Start-Sleep -Milliseconds 2500
            Answer $app $c[0] @(, @('read the name of this item', '^OK$')) @($w); [void](Shot "$Label`_$($c[0])_after" $w)
            [void][Tc523.Win]::Post($w, 0x0010, 0, 0); [void](Wait-Until { -not [Tc523.Win]::IsWindow($w) } 8 100)
        } else { $note = 'no Disk Map window' }
        $rd = There 'C:\P\ran_dotted.txt'; $rp = There 'C:\P\ran_plain.txt'
        $ok = $(if ($c[0] -eq 'D-OPEN') { -not $rd -and -not $rp -and $script:hits.Count -eq 1 } else { $rp -and -not $rd })
        Judge $c[0] ($ok -and -not $note) "ran dir.\run.cmd $rd, dir\run.cmd $rp $note"
        if ($script:app) { Go $script:app 'C:\P' }
    }
}

# the Git window is closed first: its own question would hold the program
if ($script:app -and (Alive $script:app)) { $fr = Frame $script:app; if ($fr -ne [IntPtr]::Zero) { [void][Tc523.Win]::Post($fr, 0x0010, 0, 0); [void](Wait-Until { -not [Tc523.Win]::IsWindow($fr) } 10 200) } }
End-Life

# ---- R: Registry Editor, a life of its own: Export gets the hot key Ctrl+Shift+K in the saved configuration
if (Want 'R-EXP') {
    $script:r1 = $null; $set = 0
    if (-not (Test-Path 'HKCU:\Software\Tandem Commander\Settings\Plugins')) { $a0 = App 'C:\P'; End-Life }
    foreach ($p in @(Get-ChildItem 'HKCU:\Software\Tandem Commander\Settings\Plugins' -ErrorAction SilentlyContinue)) {
        if ((Get-ItemProperty $p.PSPath).DLL -notmatch 'regedt\.spl$') { continue }
        foreach ($m in @(Get-ChildItem (Join-Path $p.PSPath 'Menu') -ErrorAction SilentlyContinue)) { if ((Get-ItemProperty $m.PSPath).ID -eq 4) { Set-ItemProperty -LiteralPath $m.PSPath -Name 'HotKey' -Value 0x1034B -Type DWord; $set++ } }
    }
    # (every start of the program gets the saved configuration back)
    & cmd.exe /c "reg export `"HKCU\Software\Tandem Commander`" `"$env:TEMP\tc523_config.reg`" /y >nul 2>&1"
    [void](New-Item 'HKCU:\Software\TcProbe545' -Force); Set-ItemProperty 'HKCU:\Software\TcProbe545' -Name v -Value 'exported'
    foreach ($c in @(@('R-EXP', 'dir.', 'key.reg'), @('R-EXPCTL', 'dir', 'key.reg'), @('R-EXPSPACE', 'dir', 'key.reg '), @('R-EXPDOT', 'dir', 'key.reg.'))) {
        Wipe $S; foreach ($x in @('dir.', 'dir')) { MkD "$S\$x" }; Put "$S\dir\key.reg" 'plain old'
        $app = App 'C:\P'; $script:hits = @(); $script:odd = @(); $known = @(Get-Tops $app); $note = "hot key set $set"
        Press-Combo (Get-Main $app) @(0x11, 0x10) 0x4B
        $w = Wait-NewWin $app $known 12
        if ($w -ne [IntPtr]::Zero) {
            [void](Set-Field $w 101 'reg:\HKEY_CURRENT_USER\Software\TcProbe545'); [void](Set-Field $w 102 "$S\$($c[1])\$($c[2])"); [void](Shot "$Label`_$($c[0])" $w)
            [void][Tc523.Win]::Post($w, 0x0111, 1, 0); Start-Sleep -Milliseconds 2500; Answer $app $c[0] @(, @('already exists|verwrite|eplace', '^Yes$'))
        } else { $note += ', no Export window' }
        $td = (St "$S\dir.\key.reg") -replace "\0", ''; $tp = (St "$S\dir\key.reg") -replace "\0", ''
        $ok = $(if ($c[0] -eq 'R-EXP') { $td -match 'exported' -and $tp -ceq 'plain old' } else { $tp -match 'exported' -and $td -eq '-' -and $script:hits.Count -eq 1 -and -not (There "$S\dir\key.reg ") -and -not (There "$S\dir\key.reg.") })
        Judge $c[0] $ok "dir.\key.reg exported $($td -match 'exported'), dir\key.reg $(if ($tp -match 'exported') { 'exported' } else { $tp }); $note"
    }
    End-Life
}
[IO.File]::WriteAllText("C:\map\out\DONE_$Label", 'done')

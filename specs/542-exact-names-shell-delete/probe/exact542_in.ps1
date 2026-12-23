<#
Feature 542 probe, INSIDE Windows Sandbox (started by exact542_sbx.ps1). -Setup (as System): V: = FAT32, W: = NTFS
(virtual disks). -Label <x>: the rows with the build C:\map\b_<x>, driven by messages; the drag rows and Shift+Delete
use the sandbox's own mouse and keyboard.
  A  the shell never gets the other item ('twin.' beside 'twin'):
     A-OPEN, A-EDIT, A-PROP, A-MENU, A-MENUIN (an ordinary file inside 'dir.')  a message of the program names the item,
     nothing else opens; A-MAIL  the same for Files > E-mail; A-LNK  Enter on a shortcut in 'dir.' follows that one, not
     the one in 'dir'; A-PROPCTL, A-MENUCTL  controls: an ordinary file gets its window / menu
     A-DRAG       'twin.' dragged to the other panel: the program's copy dialog, then 'twin.' (its own text) is there
     A-DRAGCTL    the same with an ordinary file
     A-FINDCOPY   Find window, Copy: the clipboard names '\\?\...\twin.', never '...\twin' for it
     A-FINDPROP   Find window, Properties of 'twin.': the message
     A-SHELL, A-CMDLINE   Command Shell and a typed command in the panel of 'dir.' (beside 'dir'): the message, nothing starts
     A-ARC, A-ARCDIR   Pack with move by an external archiver (a stand-in that reads the files of its list): 'twin.' selected,
                  the panel in 'dir.': the message, it does not run     A-ZIP  the ZIP plug-in packs 'twin.' with its own text
     A-SFTP       'twin.' and the folder 'dir.' moved to an SFTP server (paramiko on 127.0.0.1): their own text arrives, 'twin' and 'dir' stay
     ...CTL       controls with ordinary names: the shell, the command, the archiver and the upload do run
  B  a delete the user agreed to happens:
     B-DOT        a folder with a lone 'dot.': no shell window, the program's question, Yes = gone
     B-DOTNO      No = nothing changes        B-TWIN  'twin.' beside 'twin' inside: recycled without a question
     B-MIX        with ordinary items: only the folder is asked about
     B-LINK       a junction and a link inside: what they lead to stays
     B-LOCK       a file in use inside: the worker's error, Skip; that file stays, the rest is gone
     B-RACE       during the question about a hidden folder another folder inside is replaced by a junction: what it leads to
                  stays (B-RACECTL: not replaced)
     B-RACENO     the same for the folder above, the answer No; B-RACEESC  the same, replaced while "cancel the operation?" is open
     B-RACEPAST   the same for another selected folder that was already walked to its end
     B-HIDDEN     a hidden folder inside, "ask about hidden folders" on, No: it stays, no error
     B-LONG       255-unit names 3 levels deep  B-CON  a selected file 'CON': asked about, Yes = gone
     B-CTL        control: ordinary items go to the Recycle Bin without a question
     B-FIND, B-FINDNEST (the folder and items inside it), B-FINDONE ('a.b.' alone), B-FINDSHIFT, B-FINDSHCTL (control)   the Find window
     B-FINDTWICE  the same folder searched twice, its item listed twice: deleted once, no error
  C  copy, move and the permanent delete work on the file's own name:
     C-COPY, C-COPYFAT  four files (one with a stream), each with its own text   C-BESIDE  'twin' in the target stays
     C-OVER  'twin.' in the target: the overwrite question, Yes   C-MOVE, C-MOVEVOL   C-PERM  only 'twin.' is deleted
     C-NEWNAME  a typed new name 'new.' becomes 'new', as before (the same on both builds)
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
    foreach ($d in @(@('fat', 300, 'fat32', 'V'), @('ntfs', 300, 'ntfs', 'W'))) {
        $f = "C:\$($d[0]).vhd"
        Set-Content -LiteralPath C:\dp.txt -Value @("create vdisk file=$f maximum=$($d[1]) type=expandable", "select vdisk file=$f", 'attach vdisk', 'create partition primary', "format fs=$($d[2]) quick", "assign letter=$($d[3])") -Encoding ASCII
        & diskpart.exe /s C:\dp.txt | Out-Null
        "$($d[3]): $(Test-Path "$($d[3]):\") $((New-Object IO.DriveInfo $d[3]).DriveFormat)"
        & icacls.exe "$($d[3]):\" /grant 'Everyone:(OI)(CI)F' 2>$null | Out-Null
    }
    exit 0
}
$StateOut = "C:\map\out\$Label"; $StateName = $Label
[void][IO.Directory]::CreateDirectory($StateOut)
$Dst = "C:\TC_$Label"; & robocopy "C:\map\b_$Label" $Dst /E /NFL /NDL /NJH /NJS /NP | Out-Null
$Exe = "$Dst\tandemcommander.exe"
New-Item -ItemType Directory -Force C:\lib | Out-Null; Copy-Item C:\map\regression\* C:\lib -Force
. C:\lib\lib.ps1
Add-Type -Namespace P542 -Name In -MemberDefinition @'
[DllImport("user32.dll")] public static extern bool SetCursorPos(int x, int y);
[DllImport("user32.dll")] public static extern void mouse_event(uint f, int x, int y, int d, UIntPtr e);
[DllImport("user32.dll")] public static extern void keybd_event(byte vk, byte scan, uint f, UIntPtr e);
[DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr h);
[DllImport("user32.dll")] public static extern IntPtr GetForegroundWindow();
[DllImport("user32.dll")] public static extern short GetAsyncKeyState(int k);
[DllImport("kernel32.dll", CharSet = CharSet.Unicode)] public static extern bool CopyFileW(string a, string b, bool f);
[StructLayout(LayoutKind.Sequential)] public struct PT { public int X, Y; }
[DllImport("user32.dll")] public static extern IntPtr WindowFromPoint(PT p);
'@
$res = "C:\map\out\results_$Label.txt"; Remove-Item -LiteralPath $res -Force -ErrorAction SilentlyContinue
function Out-Row([string]$v, [string]$id, [string]$t) { [IO.File]::AppendAllText($res, ('{0} {1}: {2}' -f $v, $id, (Esc $t)) + "`r`n") }
function Want([string]$id) { return (-not $Only) -or (@($Only -split ';' | Where-Object { $id -like "$_*" }).Count -gt 0) }

# a fresh configuration, kept for every start (lib.ps1 Restore-Config)
& cmd.exe /c 'reg delete "HKCU\Software\Tandem Commander" /f >nul 2>&1'
$p = Start-Process -FilePath $Exe -ArgumentList @('-l', 'C:\', '-r', 'C:\') -PassThru
$sw = [Diagnostics.Stopwatch]::StartNew()
while ($sw.Elapsed.TotalSeconds -lt 12 -and -not $p.HasExited) { foreach ($h in [Tc523.Win]::Top([uint32]$p.Id)) { if ([Tc523.Win]::Cls($h) -eq '#32770') { [void][Tc523.Win]::Post($h, 0x0111, 1, 0) } }; Start-Sleep -Milliseconds 400 }
[void]$p.CloseMainWindow(); [void]$p.WaitForExit(20000); if (-not $p.HasExited) { $p.Kill() }
$k = 'HKCU\Software\Tandem Commander\Settings\Configuration'
& reg.exe add $k /v 'Language' /t REG_SZ /d 'english.slg' /f | Out-Null
& reg.exe add "$k\Confirmation" /v 'Close Salamander' /t REG_DWORD /d 0 /f | Out-Null
& reg.exe add "$k\Confirmation" /v 'SH Dir Del' /t REG_DWORD /d 1 /f | Out-Null
# a stand-in archiver / tool: notes its folder and the text of the files it is given
[void][IO.Directory]::CreateDirectory('C:\fake'); $fakeLog = 'C:\fake\log.txt'
if (-not (Test-Path 'C:\fake\fakearc.exe')) {
    Add-Type -OutputType ConsoleApplication -OutputAssembly 'C:\fake\fakearc.exe' -TypeDefinition @'
using System; using System.IO; using System.Text;
class P { static int Main(string[] a) {
    var o = new StringBuilder("in " + Environment.CurrentDirectory);
    string[] f; if (a[0] == "pack") { f = File.ReadAllLines(a[2], Encoding.Default); File.WriteAllText(a[1], "arc"); } else { f = new string[a.Length - 1]; Array.Copy(a, 1, f, 0, f.Length); }
    foreach (string n in f) { string t; try { t = File.ReadAllText(n); } catch (Exception e) { t = e.GetType().Name; } o.Append(" | " + n + " = " + t); }
    File.AppendAllText(@"C:\fake\log.txt", o.ToString() + "\r\n"); return 0; } }
'@
}
$pk = 'HKCU\Software\Tandem Commander\Settings\Packers & Unpackers\Custom Packers'
$np = @(Get-ChildItem -LiteralPath "Registry::$($pk -replace '^HKCU', 'HKEY_CURRENT_USER')" -ErrorAction SilentlyContinue | Where-Object { $_.PSChildName -match '^\d+$' }).Count
foreach ($v in @(@('Type', 'REG_DWORD', '0'), @('Title', 'REG_SZ', 'Fake'), @('Ext', 'REG_SZ', 'fak'), @('Support Long Names', 'REG_DWORD', '1'), @('Need ANSI List', 'REG_DWORD', '1'), @('Support Move', 'REG_DWORD', '1'), @('Copy Command', 'REG_SZ', 'C:\fake\fakearc.exe'), @('Move Command', 'REG_SZ', 'C:\fake\fakearc.exe'), @('Copy Arguments', 'REG_SZ', 'pack $(ArchiveFullName) $(ListFullName)'), @('Move Arguments', 'REG_SZ', 'pack $(ArchiveFullName) $(ListFullName)'))) { & reg.exe add "$pk\$($np + 1)" /v $v[0] /t $v[1] /d $v[2] /f | Out-Null }
& reg.exe add $pk /v 'Preffered' /t REG_DWORD /d $np /f | Out-Null
& cmd.exe /c "reg export `"HKCU\Software\Tandem Commander`" `"$env:TEMP\tc523_config.reg`" /y >nul 2>&1"

function Put([string]$p, [string]$t) { [Tc523.LP]::WriteText($p, $t) }
function St([string]$p) { try { return [Text.Encoding]::UTF8.GetString([Tc523.LP]::ReadBytes($p)) } catch { return '-' } }
function There([string]$p) { return [Tc523.LP]::Exists($p) }
function MkD([string]$p) { [Tc523.LP]::MkDirs($p) }
function Wipe([string]$d) {
    if ([Tc523.LP]::Exists($d)) {
        & cmd.exe /c "for /f `"delims=`" %i in ('dir /s /b /a:l `"$d`" 2^>nul') do @rmdir `"%i`" 2>nul & del `"%i`" 2>nul" | Out-Null
        & attrib.exe -h -r "$d\*" /s /d 2>$null | Out-Null
        [Tc523.LP]::RemoveTree($d)
    }
    MkD $d
}
function Bin-Count { $n = 0; foreach ($d in 'C', 'W') { $n += @(Get-ChildItem -LiteralPath "$d`:\`$Recycle.Bin" -Recurse -Force -Filter '$I*' -ErrorAction SilentlyContinue).Count }; return $n }

function App([string]$src) {
    if ($script:app -and (Alive $script:app)) { [void](Set-Loc $script:app $script:r1 $src) }
    else { $script:r1 = New-Row 'app' '' ''; $script:app = Start-Tc $script:r1 $src 'C:\P\right' }
    return $script:app
}
function End-Life { if (-not $script:app) { return }; End-Row $script:app $script:r1 $null; $script:app = $null; $c = @($script:r1.Reasons + $script:r1.Crash); Out-Row $(if ($c.Count) { 'FAIL' } else { 'PASS' }) 'LIFE' "the program ended with $($script:r1.Exit) $($c -join '; ')" }
# focuses the item named exactly $path in the left panel (its name is read back through Ctrl+C)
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
# answers the windows: @(regex of the text, button regex[, block before the click[, block after it]]); every window is noted; one no pair knows is
# "unexpected" and is closed. Ends when no window was open for ~2 s
function Answer($app, [string]$id, [object[]]$answers, $keep = @(), [double]$max = 60) {
    $script:hits = @(); $script:odd = @(); $quiet = 0; $n = 0; $t = [Diagnostics.Stopwatch]::StartNew()
    while ($quiet -lt 8 -and $t.Elapsed.TotalSeconds -lt $max) {
        Start-Sleep -Milliseconds 250
        if (-not (Alive $app)) { $script:odd += 'the program ended'; return }
        $open = @(Get-Others $app | Where-Object { $keep -notcontains $_ -and [Tc523.Win]::IsWindowEnabled($_) })
        if ($open.Count -eq 0) { $quiet++; continue }
        $quiet = 0
        $w = @($open | Where-Object { @(Button-Texts $_ | Where-Object { $_ -match '^(Yes|OK|Skip|Retry|Ignore|No|Close|Try Again|All|Ano|Ne|Opakovat|P\u0159esko\u010dit|Zav\u0159\u00edt)$' }).Count -or [Tc523.Win]::Cls($_) -notmatch '^(#32770|OperationStatusWindow)$' })
        if ($w.Count -eq 0) { continue }   # progress
        Start-Sleep -Milliseconds 350; $n++
        if (-not [Tc523.Win]::IsWindow($w[0])) { continue }
        $txt = Describe $w[0]; [void](Shot "$Label`_$id`_$n" $w[0]); $hit = $false; Log "WIN $id $txt"
        foreach ($a in $answers) { if ($txt -match $a[0]) { $script:hits += $a[0]; if ($a.Count -gt 2) { & $a[2] }; [void](Click-Rx $w[0] $a[1]); if ($a.Count -gt 3) { & $a[3] }; $hit = $true; break } }
        if (-not $hit) { $script:odd += $txt; if (-not (Click-Rx $w[0] '^(Cancel|Skip|OK|Close|Zru\u0161it)$')) { [void][Tc523.Win]::Post($w[0], 0x0010, 0, 0) } }
        Start-Sleep -Milliseconds 350
        if ($n -gt 15) { return }
    }
}
function Judge([string]$id, [bool]$ok, [string]$text, [switch]$Record) {
    $v = $(if ($Record) { 'INFO' } elseif ($ok -and $script:odd.Count -eq 0) { 'PASS' } else { 'FAIL' })
    Out-Row $v $id ("asked [$($script:hits -join ',')] $text" + $(if ($script:odd.Count) { ' UNEXPECTED ' + ($script:odd -join ' || ') } else { '' }))
    if ($script:app -and -not (Alive $script:app)) { End-Life }
}
MkD 'C:\P\right'
$S = 'C:\P\s'
function Twins([string]$d) { MkD $d; Put "$d\twin." 'dotted'; Put "$d\twin" 'plain'; Put "$d\gap " 'spaced'; Put "$d\gap" 'nospace' }
function ShowT([string]$d) { return "twin.='$(St "$d\twin.")' twin='$(St "$d\twin")' gap_='$(St "$d\gap ")' gap='$(St "$d\gap")'" }
$allT = "twin.='dotted' twin='plain' gap_='spaced' gap='nospace'"
$refused = 'read the name of this item as a different name'

# ---- A
function A-Row([string]$id, [string]$item, [int]$cmd, [int]$key, [scriptblock]$prep) {
    if (-not (Want $id)) { return }
    Wipe $S; & $prep; $dir = Split-Path $item
    $app = App $dir; $f = Focus-Item $app $item
    $before = @(Get-Process | ForEach-Object { $_.Id })
    if ($key) { $l = Left-List $app; [void][Tc523.Win]::Post($l, 0x0100, $key, 1); [void][Tc523.Win]::Post($l, 0x0101, $key, 0xC0000001) } else { Cmd $app $cmd }
    Answer $app $id @(, @($refused, '^OK$'))
    $new = @(Get-Process | Where-Object { $before -notcontains $_.Id -and $_.ProcessName -match '^(notepad|OpenWith|rundll32)$' })
    foreach ($x in $new) { try { $x.Kill() } catch {} }
    Judge $id ($f -and $script:hits.Count -eq 1 -and $new.Count -eq 0) "focused $f; programs started [$(($new | ForEach-Object ProcessName) -join ',')]"
}
A-Row 'A-OPEN' "$S\twin." 0 0x0D { Twins $S }
A-Row 'A-EDIT' "$S\twin." 743 0 { Twins $S }
A-Row 'A-PROP' "$S\twin." 812 0 { Twins $S }
A-Row 'A-MENU' "$S\twin." 858 0 { Twins $S }
A-Row 'A-MENUIN' "$S\dir.\x.txt" 858 0 { MkD "$S\dir."; MkD "$S\dir"; Put "$S\dir.\x.txt" 'in dotted'; Put "$S\dir\x.txt" 'in plain' }
A-Row 'A-MAIL' "$S\twin." 733 0 { Twins $S }
if (Want 'A-LNK') {   # Enter on 'dir.\go.lnk' (to the folder t1) beside 'dir\go.lnk' (to t2)
    Wipe $S; foreach ($x in 'dir.', 'dir', 't1', 't2') { MkD "$S\$x" }; Put "$S\t1\one.txt" '1'; Put "$S\t2\two.txt" '2'
    $wsh = New-Object -ComObject WScript.Shell
    foreach ($x in @(@('dir.', 't1'), @('dir', 't2'))) { $l = $wsh.CreateShortcut("$S\go_$($x[1]).lnk"); $l.TargetPath = "$S\$($x[1])"; $l.Save(); [void][P542.In]::CopyFileW("$S\go_$($x[1]).lnk", "\\?\$S\$($x[0])\go.lnk", $false) }
    $app = App "$S\dir."; $f = Focus-Item $app "$S\dir.\go.lnk"; Key $app 0x0D; Start-Sleep -Milliseconds 1500
    Answer $app 'A-LNK' @(); $n = @(Panel-Files $app) -join '|'
    Judge 'A-LNK' ($f -and $n -ceq "$S\t1\one.txt") "focused $f; the panel shows [$n]"; End-Life
}
# commands that start another program: it must not run for (or in the folder of) the altered name
function Fake-Log { Start-Sleep -Milliseconds 1200; if (Test-Path $fakeLog) { return ((Get-Content -LiteralPath $fakeLog) -join ' / ') }; return '' }
function Run-Row([string]$id, [string]$dir, [string[]]$select, [scriptblock]$do, [bool]$runs, [scriptblock]$check) {
    if (-not (Want $id)) { return }
    Wipe $S; Twins $S; Put "$S\one.txt" 'one'; Put "$S\two.txt" 'two'; foreach ($x in 'dir.', 'dir') { MkD "$S\$x"; Put "$S\$x\x.txt" "in $x" }; Wipe 'C:\P\t'
    Remove-Item -LiteralPath $fakeLog -Force -ErrorAction SilentlyContinue
    $app = App $dir; $f = $true
    if ($select.Count -eq 1) { $f = Focus-Item $app "$dir\$($select[0])" }
    $before = @(Get-Process | ForEach-Object { $_.Id }); & $do $app
    Answer $app $id @(, @($refused, '^OK$')); $new = @(Get-Process | Where-Object { $before -notcontains $_.Id -and $_.ProcessName -match '^(cmd|WindowsTerminal|OpenConsole)$' })
    $log = Fake-Log; foreach ($x in $new) { try { $x.Kill() } catch {} }
    $v = & $check $log $new; $asked = $script:hits.Count
    Judge $id ($f -and $v -and $asked -eq $(if ($runs) { 0 } else { 1 })) "focused $f; shells started $($new.Count); the tool: '$log'; $(ShowT $S)"
}
$shell = { param($a) Cmd $a 738 }
Run-Row 'A-SHELLCTL' "$S\dir" @() $shell $true { param($l, $n) $n.Count -ge 1 }
Run-Row 'A-SHELL' "$S\dir." @() $shell $false { param($l, $n) $n.Count -eq 0 }
$cmdline = { param($a) $e = @([Tc523.Win]::Kids((Get-Main $a)) | Where-Object { [Tc523.Win]::Cls($_) -eq 'Edit' })[0]; [void][Tc523.Win]::SetText($e, 'echo x> made.txt & exit', 5000); [void][Tc523.Win]::Post($e, 0x0100, 0x0D, 1); Start-Sleep -Milliseconds 1500 }
Run-Row 'A-CMDLINECTL' "$S\dir" @() $cmdline $true { There "$S\dir\made.txt" }
Run-Row 'A-CMDLINE' "$S\dir." @() $cmdline $false { -not (There "$S\dir\made.txt") }
$pack = { param($a) $known = @(Get-Tops $a); Cmd $a $CM.PACK; $d = Wait-NewWin $a $known 15; [void](Set-Field $d 210 'C:\P\t\a.fak'); $c = @([Tc523.Win]::Kids($d) | Where-Object { [Tc523.Win]::GetDlgCtrlID($_) -eq 512 })[0]; [void](Click $c); Start-Sleep -Milliseconds 300; [void][Tc523.Win]::Post($d, 0x0111, 1, 0); [void](Wait-Until { -not [Tc523.Win]::IsWindow($d) } 5 50) }
Run-Row 'A-ARCCTL' $S @('one.txt') $pack $true { param($l) $l -like '*one.txt = one*' }
Run-Row 'A-ARC' $S @('twin.') $pack $false { param($l) $l -eq '' -and -not (There 'C:\P\t\a.fak') }
Run-Row 'A-ARCDIR' "$S\dir." @('x.txt') $pack $false { param($l) $l -eq '' -and -not (There 'C:\P\t\a.fak') }
if (Want 'A-ZIP') {   # the ZIP plug-in: an empty-named packer is chosen by the extension of an archive opened in the other panel
    Wipe $S; Twins $S; Wipe 'C:\P\t'; Add-Type -AssemblyName System.IO.Compression, System.IO.Compression.FileSystem
    $z = [IO.Compression.ZipFile]::Open('C:\P\t\a.zip', 'Create'); $w = New-Object IO.StreamWriter($z.CreateEntry('first.txt').Open()); $w.Write('1'); $w.Close(); $z.Dispose()
    $app = App $S; [void](Set-Loc $app $script:r1 'C:\P\t\a.zip' $CM.RIGHT_CHANGEDIR); $f = Focus-Item $app "$S\twin."; $known = @(Get-Tops $app); Cmd $app $CM.MOVE; $d = Wait-NewWin $app $known 15; [void][Tc523.Win]::Post($d, 0x0111, 1, 0); [void](Wait-Until { -not [Tc523.Win]::IsWindow($d) } 5 50)
    Answer $app 'A-ZIP' @(, @('.', '^(Yes|OK)$')); End-Life
    $z = [IO.Compression.ZipFile]::OpenRead('C:\P\t\a.zip'); $in = @($z.Entries | ForEach-Object { $r = New-Object IO.StreamReader($_.Open()); "$($_.FullName)=$($r.ReadToEnd())"; $r.Close() }) -join '|'; $z.Dispose()
    Judge 'A-ZIP' ($f -and $in -ceq 'first.txt=1|twin.=dotted' -and (ShowT $S) -ceq "twin.='-' twin='plain' gap_='spaced' gap='nospace'") "archive [$in]; left $(ShowT $S)"
}
if ((Want 'A-SFTP') -and (Test-Path 'C:\map\py\python.exe')) {
    Wipe 'C:\P\srv'; $py = Start-Process -FilePath 'C:\map\py\python.exe' -ArgumentList @('-I', 'C:\map\out\dropsftp.py', '2279', '\\?\C:\P\srv', "C:\map\out\$Label\sftp.log") -WindowStyle Hidden -PassThru
    Wipe $S; Twins $S; Put "$S\one.txt" 'one'; foreach ($x in 'dir.', 'dir') { MkD "$S\$x"; Put "$S\$x\x.txt" "in $x" }; Start-Sleep -Seconds 4
    $app = App $S; $known = @(Get-Tops $app); Cmd $app $CM.RIGHT_CHANGEDIR; $d = Wait-NewWin $app $known 10; [void](Set-Field $d 210 'sftp:tctest@localhost:2279/pub'); [void][Tc523.Win]::Post($d, 0x0111, 1, 0)
    $t = [Diagnostics.Stopwatch]::StartNew(); $quiet = 0
    while ($t.Elapsed.TotalSeconds -lt 50 -and $quiet -lt 16) {   # the password (630) and the host key (644 / 643)
        Start-Sleep -Milliseconds 400; $w = @(Get-Others $app | Where-Object { [Tc523.Win]::IsWindowEnabled($_) }); if (-not $w.Count) { $quiet++; continue }; $quiet = 0
        $k = @([Tc523.Win]::Kids($w[0])); $pw = @($k | Where-Object { [Tc523.Win]::GetDlgCtrlID($_) -eq 630 }); $hk = @($k | Where-Object { 644, 643 -contains [Tc523.Win]::GetDlgCtrlID($_) } | Sort-Object { -[Tc523.Win]::GetDlgCtrlID($_) })
        Log "SFTP $(Describe $w[0])"
        if ($pw.Count) { [void][Tc523.Win]::SetText($pw[0], 'tandem123', 5000); [void][Tc523.Win]::Post($w[0], 0x0111, 1, 0) } elseif ($hk.Count) { Click $hk[0] }
        Start-Sleep -Milliseconds 700
    }
    foreach ($x in @(@('A-SFTPCTL', 'one.txt'), @('A-SFTP', 'twin.'), @('A-SFTPDIR', 'dir.'))) {
        $f = Focus-Item $app "$S\$($x[1])"; $known = @(Get-Tops $app); Cmd $app $CM.MOVE; $d = Wait-NewWin $app $known 15; [void](Shot "$Label`_$($x[0])" $d); [void][Tc523.Win]::Post($d, 0x0111, 1, 0); [void](Wait-Until { -not [Tc523.Win]::IsWindow($d) } 5 50)
        Answer $app $x[0] @()
        $srv = (@([Tc523.LP]::Names('C:\P\srv\pub')) | ForEach-Object { "$_=$(St "C:\P\srv\pub\$_")" }) -join '|'
        $ok = $(switch ($x[0]) { 'A-SFTPCTL' { (St 'C:\P\srv\pub\one.txt') -eq 'one' -and -not (There "$S\one.txt") } 'A-SFTP' { (St 'C:\P\srv\pub\twin.') -eq 'dotted' -and -not (There "$S\twin.") -and (St "$S\twin") -eq 'plain' } 'A-SFTPDIR' { (St 'C:\P\srv\pub\dir.\x.txt') -eq 'in dir.' -and -not (There "$S\dir.") -and (St "$S\dir\x.txt") -eq 'in dir' } })
        Judge $x[0] ($f -and $ok) "focused $f; server [$srv] dir.\x.txt='$(St 'C:\P\srv\pub\dir.\x.txt')'; here $(ShowT $S) dir.\x.txt='$(St "$S\dir.\x.txt")' dir\x.txt='$(St "$S\dir\x.txt")'"
    }
    End-Life; try { $py.Kill() } catch {}
}
# controls: a window / a menu of the ordinary item appears
foreach ($c in @(@('A-PROPCTL', 812), @('A-MENUCTL', 858))) {
    if (-not (Want $c[0])) { continue }
    Wipe $S; Twins $S; $app = App $S; $f = Focus-Item $app "$S\twin"; $known = @(Get-Tops $app); Cmd $app $c[1]
    $w = Wait-NewWin $app $known 12; $txt = $(if ($w -ne [IntPtr]::Zero) { Describe $w } else { '' }); [void](Shot "$Label`_$($c[0])" $w)
    $script:hits = @(); $script:odd = @()
    if ($c[1] -eq 858) { [P542.In]::keybd_event(0x1B, 0, 0, [UIntPtr]::Zero); [P542.In]::keybd_event(0x1B, 0, 2, [UIntPtr]::Zero); Start-Sleep -Milliseconds 400; if ([Tc523.Win]::IsWindow($w)) { [void][Tc523.Win]::Post($w, 0x0100, 0x1B, 1) } } else { [void][Tc523.Win]::Post($w, 0x0010, 0, 0) }
    Start-Sleep -Milliseconds 600
    Judge $c[0] ($f -and $w -ne [IntPtr]::Zero -and $txt -notmatch $refused) "focused $f; window $txt"
}
# a real drag with the sandbox's mouse: from the focused row of the left list to the middle of the right one
function Drag-Row([string]$id, [string]$name, [string]$text) {
    if (-not (Want $id)) { return }
    Wipe $S; Twins $S; Put "$S\plain.txt" 'ordinary'; Wipe 'C:\P\right'; $app = App $S; [void](Set-Loc $app $script:r1 'C:\P\right' $CM.RIGHT_CHANGEDIR)
    $f = Focus-Item $app "$S\$name"; $m = Get-Main $app; [void][P542.In]::SetForegroundWindow($m)
    $lists = @([Tc523.Win]::Kids($m) | Where-Object { [Tc523.Win]::Cls($_) -eq $ListClass -and [Tc523.Win]::IsWindowVisible($_) } | Sort-Object { $r = New-Object Tc523.Win+RECT; [void][Tc523.Win]::GetWindowRect($_, [ref]$r); $r.Left })
    $rl = New-Object Tc523.Win+RECT; [void][Tc523.Win]::GetWindowRect($lists[0], [ref]$rl); $rr = New-Object Tc523.Win+RECT; [void][Tc523.Win]::GetWindowRect($lists[1], [ref]$rr)
    # the row: a click on each row until the clipboard names the item
    $y = -1
    for ($yy = $rl.Top + 8; $yy -lt $rl.Top + 220; $yy += 8) {
        Key $app $VK.HOME; Start-Sleep -Milliseconds 60   # a click on the focused item would start the rename in the panel
        [void][P542.In]::SetCursorPos($rl.Left + 30, $yy); Start-Sleep -Milliseconds 60
        [P542.In]::mouse_event(2, 0, 0, 0, [UIntPtr]::Zero); [P542.In]::mouse_event(4, 0, 0, 0, [UIntPtr]::Zero); Start-Sleep -Milliseconds 620   # no double click
        $got = @(Selected-Files $app | ForEach-Object { $_ -replace '^\\\\\?\\', '' }) -join '|'; $pt = New-Object P542.In+PT; $pt.X = $rl.Left + 30; $pt.Y = $yy; Log "MOUSE $yy [$(Esc $got)] over $([Tc523.Win]::Cls([P542.In]::WindowFromPoint($pt)))"
        if ($got -ceq "$S\$name") { $y = $yy; break }
    }
    if ($y -lt 0) { $script:hits = @(); $script:odd = @(); [void](Shot "$Label`_$id" $m); Out-Row 'NOTDRIVEN' $id 'the mouse did not reach the item'; return }
    Key $app $VK.HOME; Start-Sleep -Milliseconds 700
    $tx = [int](($rr.Left + $rr.Right) / 2); $ty = [int](($rr.Top + $rr.Bottom) / 2)
    [void][P542.In]::SetCursorPos($rl.Left + 30, $y); [P542.In]::mouse_event(2, 0, 0, 0, [UIntPtr]::Zero); Start-Sleep -Milliseconds 200
    for ($i = 1; $i -le 20; $i++) { [void][P542.In]::SetCursorPos([int]($rl.Left + 30 + ($tx - $rl.Left - 30) * $i / 20), [int]($y + ($ty - $y) * $i / 20)); [P542.In]::mouse_event(1, 0, 0, 0, [UIntPtr]::Zero); Start-Sleep -Milliseconds 40 }
    Start-Sleep -Milliseconds 400; [void](Shot "$Label`_$id" $m); [P542.In]::keybd_event(0x11, 0, 0, [UIntPtr]::Zero); Start-Sleep -Milliseconds 200   # Ctrl = copy
    [P542.In]::mouse_event(4, 0, 0, 0, [UIntPtr]::Zero); Start-Sleep -Milliseconds 400; [P542.In]::keybd_event(0x11, 0, 2, [UIntPtr]::Zero)
    Answer $app $id @(@('Copy', '^(OK|Yes)$'), @('Confirm', '^(OK|Yes)$'))
    $names = @([Tc523.LP]::Names('C:\P\right')) -join ','
    Judge $id ($names -ceq $name -and (St "C:\P\right\$name") -eq $text -and (St "$S\$name") -eq $text) "target holds [$names] '$(St "C:\P\right\$name")'; source '$(St "$S\$name")'"
}
# each with a program of its own: after a drag the sandbox's clicks did not reach the same window any more
if (Want 'A-DRAG') { End-Life; Drag-Row 'A-DRAG' 'twin.' 'dotted'; End-Life; Drag-Row 'A-DRAGCTL' 'plain.txt' 'ordinary'; End-Life }

# ---- the Find window: opens it, searches $mask in $where, selects all; returns the window
function Open-Find($app, [string]$mask, [string]$where) {
    $known = @(Get-Tops $app); Cmd $app $CM.FIND; $d = Wait-NewWin $app $known 15; if ($d -eq [IntPtr]::Zero) { return $d }
    [void](Set-Field $d 2505 $mask); [void](Set-Field $d 2501 $where); [void][Tc523.Win]::Post($d, 0x0111, 1, 0)
    $lv = @([Tc523.Win]::Kids($d) | Where-Object { [Tc523.Win]::GetDlgCtrlID($_) -eq 2510 })[0]; $script:lv = $lv
    $last = -1; for ($i = 0; $i -lt 30; $i++) { Start-Sleep -Milliseconds 300; $n = [Tc523.Win]::LvCount($lv); if ($n -gt 0 -and $n -eq $last) { break }; $last = $n }
    [void][Tc523.Win]::Post($d, 0x0111, 2231, 0); Start-Sleep -Milliseconds 400
    return $d
}
function Close-Find($d) { [void][Tc523.Win]::Post($d, 0x0010, 0, 0); [void](Wait-Until { -not [Tc523.Win]::IsWindow($d) } 10 100) }
if (Want 'A-FINDCOPY') {
    Wipe $S; Twins $S; $app = App $S; $d = Open-Find $app 'twin*;gap*' $S; Clear-Clip; [void][Tc523.Win]::Post($d, 0x0111, 2230, 0); Start-Sleep -Milliseconds 900
    $f = @(Clip-Files | Sort-Object); $want = @("\\?\$S\gap ", "\\?\$S\twin.", "$S\gap", "$S\twin" | Sort-Object); $script:hits = @(); $script:odd = @(); Close-Find $d
    Judge 'A-FINDCOPY' (($f -join '|') -ceq ($want -join '|')) "clipboard [$($f -join '|')]"
}
if (Want 'A-FINDPROP') {
    Wipe $S; Put "$S\twin." 'dotted'; Put "$S\twin" 'plain'; $app = App $S; $d = Open-Find $app 'twin*' $S; [void][Tc523.Win]::Post($d, 0x0111, 2249, 0)
    Answer $app 'A-FINDPROP' @(, @($refused, '^OK$')) @($d); Close-Find $d
    Judge 'A-FINDPROP' ($script:hits.Count -eq 1) 'Properties of [twin., twin]'
    if ($script:odd.Count) { End-Life }   # the shell's property sheet stays open: the next rows get a program of their own
}

# ---- B
$confirm = @("Are you sure you want to|Recycle Bin\?", '^Yes$')
$aside = 'permanently'
# never 'Del': the alias of Remove-Item wins over a function
function Press-Delete($app, [string]$id, [object[]]$answers) { Cmd $app $CM.SELECTALL; [void](Sync $app); Start-Sleep -Milliseconds 250; Cmd $app $CM.DELETE; Answer $app $id $answers }
# the question about the items set aside comes first in the list: both texts speak of a Recycle Bin
$yes = @($aside, '^Yes$'); $no = @($aside, '^No$')
function B-Row([string]$id, [scriptblock]$prep, [object[]]$answers, [scriptblock]$check) {
    if (-not (Want $id)) { return }
    Wipe $S; & $prep; $script:bin = Bin-Count; $app = App $S; Press-Delete $app $id $answers; $v = & $check
    Judge $id $v[0] "$($v[1]); recycled $((Bin-Count) - $script:bin)"
    if (Alive $app) { [void](Set-Loc $app $script:r1 'C:\P') }
}
$gone = { @((-not (There "$S\D") -and $script:hits -contains $aside), "D there $(There "$S\D")") }
B-Row 'B-DOT' { MkD "$S\D"; Put "$S\D\dot." 'd'; Put "$S\D\a.txt" 'a' } @($yes, $confirm) $gone
B-Row 'B-DOTNO' { MkD "$S\D"; Put "$S\D\dot." 'd'; Put "$S\D\a.txt" 'a' } @($no, $confirm) { @(((St "$S\D\dot.") -eq 'd' -and (St "$S\D\a.txt") -eq 'a' -and $script:hits -contains $aside), "dot. '$(St "$S\D\dot.")' a.txt '$(St "$S\D\a.txt")'") }
B-Row 'B-TWIN' { Twins "$S\D" } @($yes, $confirm) { @((-not (There "$S\D") -and $script:hits -notcontains $aside -and (Bin-Count) -eq $script:bin + 1), "D there $(There "$S\D")") }
B-Row 'B-MIX' { MkD "$S\D"; Put "$S\D\dot." 'd'; Put "$S\o.txt" 'o'; MkD "$S\E"; Put "$S\E\e.txt" 'e' } @($yes, $confirm) { @((@([Tc523.LP]::Names($S)).Count -eq 0 -and $script:hits -contains $aside -and (Bin-Count) -eq $script:bin + 2), "left [$(@([Tc523.LP]::Names($S)) -join ',')]") }
B-Row 'B-LINK' { Wipe 'C:\P\real'; Put 'C:\P\real\keep.txt' 'keep'; MkD "$S\D\sub"; Put "$S\D\dot." 'd'; & cmd.exe /c "mklink /j $S\D\J C:\P\real" | Out-Null; & cmd.exe /c "mklink /j $S\D\sub\J2 C:\P\real" | Out-Null } @($yes, $confirm) { @((-not (There "$S\D") -and (St 'C:\P\real\keep.txt') -eq 'keep'), "D there $(There "$S\D"); the junctions' folder keeps '$(St 'C:\P\real\keep.txt')'") }
B-Row 'B-LOCK' { MkD "$S\D"; Put "$S\D\dot." 'd'; Put "$S\D\locked.txt" 'l'; Put "$S\D\a.txt" 'a' } @(@($aside, '^Yes$', { $script:fs = [IO.File]::Open("$S\D\locked.txt", 'Open', 'Read', 'None') }), $confirm, @('Error Deleting File', '^Skip$'), @('Error Deleting', '^Skip$', { $script:fs.Close() })) { try { $script:fs.Close() } catch {}; @(((There "$S\D\locked.txt") -and -not (There "$S\D\dot.") -and -not (There "$S\D\a.txt")), "left [$(@([Tc523.LP]::Names("$S\D")) -join ',')]") }
B-Row 'B-HIDDEN' { MkD "$S\D\H"; MkD "$S\D\E"; Put "$S\D\dot." 'd'; Put "$S\D\H\in.txt" 'in'; Put "$S\D\E\e.txt" 'e'; & attrib.exe +h "$S\D\H" } @(@('hidden|system', '^No$'), $yes, $confirm) { @(((St "$S\D\H\in.txt") -eq 'in' -and -not (There "$S\D\dot.") -and -not (There "$S\D\E") -and $script:hits -contains 'hidden|system'), "left in D [$(@([Tc523.LP]::Names("$S\D")) -join ',')]") }
if (Want 'B-RACE') {
    foreach ($v in @(@('B-RACECTL', $false), @('B-RACE', $true))) {
        Wipe 'C:\P\real'; Put 'C:\P\real\keep.txt' 'keep'; $script:race = $v[1]
        B-Row $v[0] { MkD "$S\D\H"; MkD "$S\D\Z"; Put "$S\D\dot." 'd'; Put "$S\D\H\in.txt" 'in'; & attrib.exe +h "$S\D\H" } @(@('hidden|system', '^Yes$', { if ($script:race) { & cmd.exe /c "rmdir $S\D\Z & mklink /j $S\D\Z C:\P\real" | Out-Null } }), $yes, $confirm, @('were not deleted', '^OK$')) { @(((St 'C:\P\real\keep.txt') -eq 'keep' -and (There "$S\D") -eq $script:race), "what the link leads to: '$(St 'C:\P\real\keep.txt')'; D there $(There "$S\D"), H\in.txt '$(St "$S\D\H\in.txt")'") }
    }
}
# D itself becomes a junction to 'real', which holds the same subfolder Z with a file
$swap = { Rename-Item -LiteralPath "$S\D" -NewName 'Dold'; & cmd.exe /c "mklink /j $S\D C:\P\real" | Out-Null; $script:swapped = There "$S\D\Z\keep.txt"; Log "SWAPPED $script:swapped" }
$raceJudge = { @(($script:swapped -and (St 'C:\P\real\Z\keep.txt') -eq 'keep'), "replaced $script:swapped; what the link leads to: '$(St 'C:\P\real\Z\keep.txt')'") }
$notDel = @('were not deleted', '^OK$')
B-Row 'B-RACENO' { $script:swapped = $false; Wipe 'C:\P\real'; MkD 'C:\P\real\Z'; Put 'C:\P\real\Z\keep.txt' 'keep'; MkD "$S\D\H"; MkD "$S\D\Z"; Put "$S\D\dot." 'd'; & attrib.exe +h "$S\D\H" } @(@('hidden|system', '^No$', $swap), $yes, $confirm, $notDel) $raceJudge
B-Row 'B-RACEESC' { $script:swapped = $false; Wipe 'C:\P\real'; MkD 'C:\P\real\Z'; Put 'C:\P\real\Z\keep.txt' 'keep'; MkD "$S\D"; for ($i = 0; $i -lt 15000; $i++) { [void][IO.Directory]::CreateDirectory("$S\D\a$i") }; MkD "$S\D\Z"; Put "$S\D\dot." 'd' } @(@('cancel', '^No$', { [P542.In]::keybd_event(0x1B, 0, 2, [UIntPtr]::Zero); & $swap }), @($aside, '^Yes$', { }, { [void][P542.In]::SetForegroundWindow((Get-Main $script:app)); [P542.In]::keybd_event(0x1B, 0, 0, [UIntPtr]::Zero) }), $confirm, $notDel) $raceJudge
[P542.In]::keybd_event(0x1B, 0, 2, [UIntPtr]::Zero)
$swapA = { Rename-Item -LiteralPath "$S\A" -NewName 'Aold'; & cmd.exe /c "mklink /j $S\A C:\P\real" | Out-Null; $script:swapped = There "$S\A\keep.txt"; Log "SWAPPED $script:swapped" }
B-Row 'B-RACEPAST' { $script:swapped = $false; Wipe 'C:\P\real'; Put 'C:\P\real\keep.txt' 'keep'; MkD "$S\A"; Put "$S\A\keep.txt" 'mine'; Put "$S\A\dot." 'd'; MkD "$S\D\H"; Put "$S\D\dot." 'd'; & attrib.exe +h "$S\D\H" } @(@('hidden|system', '^Yes$', $swapA), $yes, $confirm, $notDel) { @(($script:swapped -and (St 'C:\P\real\keep.txt') -eq 'keep' -and -not (There "$S\D") -and $script:hits -contains 'were not deleted'), "replaced $script:swapped; what the link leads to: '$(St 'C:\P\real\keep.txt')'; D there $(There "$S\D")") }
B-Row 'B-LONG' { $n = 'n' * 250; MkD "$S\D\$n\$n\$n"; Put "$S\D\$n\$n\$n\x.txt" 'x' } @($yes, $confirm) $gone
B-Row 'B-CTL' { MkD "$S\D"; Put "$S\D\a.txt" 'a'; Put "$S\o.txt" 'o' } @($yes, $confirm) { @((@([Tc523.LP]::Names($S)).Count -eq 0 -and $script:hits -notcontains $aside -and (Bin-Count) -eq $script:bin + 2), "left [$(@([Tc523.LP]::Names($S)) -join ',')]") }
if (Want 'B-CON') { Wipe $S; Put "$S\CON" 'con'; $b = Bin-Count; $app = App $S; Press-Delete $app 'B-CON' @($yes, $confirm); Judge 'B-CON' (-not (There "$S\CON") -and $script:hits -contains $aside) "CON there $(There "$S\CON"); recycled $((Bin-Count) - $b)"; [void](Set-Loc $app $script:r1 'C:\P') }
function Find-Del([string]$id, [string]$mask, [bool]$shift, [scriptblock]$prep, [object[]]$answers, [scriptblock]$check, [string]$where = $S) {
    if (-not (Want $id)) { return }
    Wipe $S; & $prep; $script:bin = Bin-Count; $app = App 'C:\P'; $d = Open-Find $app $mask $where; $n = [Tc523.Win]::LvCount($script:lv)
    if ($shift) { [void][P542.In]::SetForegroundWindow($d); Start-Sleep -Milliseconds 300; [P542.In]::keybd_event(0x10, 0, 0, [UIntPtr]::Zero); Start-Sleep -Milliseconds 250; $down = ([P542.In]::GetAsyncKeyState(0x10) -band 0x8000) -ne 0; Log "SHIFT down for this process $down" }   # the row's result tells whether the program saw it: without Shift the question names the Recycle Bin
    [void][Tc523.Win]::Post($d, 0x0111, 2282, 0)
    if ($shift) { Start-Sleep -Milliseconds 600; [P542.In]::keybd_event(0x10, 0, 2, [UIntPtr]::Zero) }
    Answer $app $id $answers @($d); $left = [Tc523.Win]::LvCount($script:lv); $en = [Tc523.Win]::IsWindowEnabled($d); Close-Find $d
    $v = & $check; Judge $id ($v[0] -and $en) "found $n, listed after $left, the window enabled $en; $($v[1]); recycled $((Bin-Count) - $script:bin)"
}
$dgone = { @((-not (There "$S\D") -and $left -eq 0), "D there $(There "$S\D")") }
Find-Del 'B-FIND' 'D' $false { MkD "$S\D"; Put "$S\D\dot." 'd'; Put "$S\D\a.txt" 'a' } @($yes, $confirm) $dgone
Find-Del 'B-FINDTWICE' 'D' $false { MkD "$S\D"; Put "$S\D\dot." 'd'; Put "$S\D\a.txt" 'a' } @($yes, $confirm) { @((-not (There "$S\D") -and $n -eq 4 -and $left -eq 0), "D there $(There "$S\D")") } "$S;$S"
Find-Del 'B-FINDNEST' '*' $true { MkD "$S\D\sub"; Put "$S\D\dot." 'd'; Put "$S\D\sub\a.txt" 'a' } @(, @('Are you sure', '^Yes$')) $dgone
# the mask 'a.b.' does not list 'a.b' ('twin.' would list 'twin' too: a name without an extension)
Find-Del 'B-FINDSHIFT' 'a.b.' $true { Put "$S\a.b." 'dotted'; Put "$S\a.b" 'plain' } @(, @('Are you sure', '^Yes$')) { @((-not (There "$S\a.b.") -and (St "$S\a.b") -eq 'plain'), "a.b. there $(There "$S\a.b."); a.b '$(St "$S\a.b")'") }
Find-Del 'B-FINDONE' 'a.b.' $false { Put "$S\a.b." 'dotted'; Put "$S\a.b" 'plain' } @($yes, $confirm) { @((-not (There "$S\a.b.") -and (St "$S\a.b") -eq 'plain' -and $script:hits -contains $aside), "a.b. there $(There "$S\a.b."); a.b '$(St "$S\a.b")'") }
Find-Del 'B-FINDSHCTL' 'o.txt' $true { Put "$S\o.txt" 'o' } @(, @('o\.txt|DirectUI|uia', '^(Yes|Ano)$')) { @((-not (There "$S\o.txt") -and (Bin-Count) -eq $script:bin), "o.txt there $(There "$S\o.txt")") }

# ---- C
function C-Row([string]$id, [int]$cmd, [string]$tgt, [scriptblock]$prep, [string]$field, [object[]]$answers, [scriptblock]$check, [string]$item = '') {
    if (-not (Want $id)) { return }
    Wipe $S; Wipe $tgt; & $prep; $app = App $S
    if ($item) { $f = Focus-Item $app $item } else { $f = $true; Cmd $app $CM.SELECTALL; [void](Sync $app); Start-Sleep -Milliseconds 250 }
    $known = @(Get-Tops $app); Cmd $app $cmd; $d = Wait-NewWin $app $known 15; $okf = Set-Field $d 210 $field
    [void][Tc523.Win]::Post($d, 0x0111, 1, 0); [void](Wait-Until { -not [Tc523.Win]::IsWindow($d) } 5 50)
    Answer $app $id $answers; $v = & $check; Judge $id ($v[0] -and $okf -and $f) $v[1]
    if (Alive $app) { [void](Set-Loc $app $script:r1 'C:\P') }
}
$T = 'C:\P\t'
C-Row 'C-COPY' $CM.COPY $T { Twins $S; Put "$S\twin.:note" 'stream' } "$T\" @() { @(((ShowT $T) -ceq $allT -and (ShowT $S) -ceq $allT -and (St "$T\twin.:note") -eq 'stream'), "target $(ShowT $T) stream '$(St "$T\twin.:note")'") }
C-Row 'C-COPYFAT' $CM.COPY 'V:\t' { Twins $S } 'V:\t\' @() { @(((ShowT 'V:\t') -ceq $allT), "target $(ShowT 'V:\t')") }
C-Row 'C-BESIDE' $CM.COPY $T { Put "$S\twin." 'dotted'; Put "$T\twin" 'old' } "$T\" @() { @(((St "$T\twin.") -eq 'dotted' -and (St "$T\twin") -eq 'old'), "target $(ShowT $T)") }
C-Row 'C-OVER' $CM.COPY $T { Put "$S\twin." 'dotted'; Put "$T\twin." 'old'; Put "$T\twin" 'keep' } "$T\" @(, @('Confirm File Overwrite', '^Yes$')) { @(((St "$T\twin.") -eq 'dotted' -and (St "$T\twin") -eq 'keep' -and $script:hits.Count -eq 1), "target $(ShowT $T)") }
$mv = { @(((ShowT $tg) -ceq $allT -and @([Tc523.LP]::Names($S)).Count -eq 0), "target $(ShowT $tg); source left [$(@([Tc523.LP]::Names($S)) -join ',')]") }
$tg = $T; C-Row 'C-MOVE' $CM.MOVE $T { Twins $S } "$T\" @() $mv
$tg = 'W:\t'; C-Row 'C-MOVEVOL' $CM.MOVE 'W:\t' { Twins $S } 'W:\t\' @() $mv
C-Row 'C-NEWNAME' $CM.COPY $T { Put "$S\plain.txt" 'ordinary' } "$T\new." @(, @('.', '^(Skip|OK|Cancel)$')) { @(((@([Tc523.LP]::Names($T)) -join ',') -ceq 'new'), "target holds [$(@([Tc523.LP]::Names($T)) -join ',')]") }
End-Life
if (Want 'C-PERM') {
    $script:ConfigDword = @{ 'Use Recycle Bin' = 0 }
    Wipe $S; Twins $S; $app = App $S; $f = Focus-Item $app "$S\twin."; Cmd $app $CM.DELETE
    Answer $app 'C-PERM' @(, @('Are you sure', '^Yes$'))
    Judge 'C-PERM' ($f -and (ShowT $S) -ceq "twin.='-' twin='plain' gap_='spaced' gap='nospace'") "left $(ShowT $S)"
    End-Life
}
[IO.File]::WriteAllText("C:\map\out\DONE_$Label", 'done')

<#
.SYNOPSIS
    Feature 561 probe: the DOS name (8.3) variables leave the commands of external archivers, stored commands are converted;
    in the user menu, viewers, editors and Make File List they are no longer offered, stored commands with them keep working.

.DESCRIPTION
    Commands are put into the settings, the program is started, then:
      CONV-<n>    the stored unpackers and packers after the start: PASS = exactly the converted text (see $Conv), the others untouched
      ONCE        a second start: PASS = the keys of the unpackers and packers are the same, byte for byte
      UNP-<n>     Files > Unpack of 'a long name 561.cwd' by a stored command with a DOS variable: PASS = three files, no window
      WSL-<n>     the same with the archive in a folder without short names (a WSL share): PASS = three files, no window.
                  NOT DRIVEN without WSL
      PACK-<n>    Files > Pack by a stored packer with DOS variables, long file names switched off, the command over 128
                  characters: PASS = the archive is there under its long name with the packed file in it, no window
      MENU-<p>    the menu of variables beside a field: PASS = no DOS variable in it, no two lines beside each other, no line at an end
      UM / VIEW   a stored user menu item and a stored viewer with the DOS variables: PASS = what Windows gives as the short names
      MFL         Make File List with $(DOSPath) and $(FileDOSName): PASS = the short names
    MUST run through tools\run_on_hidden_desktop.ps1. Registry exported, restored and verified. Exit code = number of FAIL rows.
.NOTES
    Windows PowerShell 5.1; pure ASCII. Driver: specs\098-long-path-overruns\probe\fix_probe_lib.ps1.
#>
[CmdletBinding()]
param([Parameter(Mandatory = $true)][string]$Exe, [string]$Label, [string]$OutFile, [string[]]$Only, [string]$Lib)
$ErrorActionPreference = 'Stop'
$Exe = (Resolve-Path -LiteralPath $Exe).Path
if ($Only) { $Only = @($Only | ForEach-Object { $_ -split ',' } | ForEach-Object { $_.Trim() } | Where-Object { $_ }) }
function Want([string]$n) { return (-not $Only) -or (@($Only | Where-Object { $n -like ($_ + '*') }).Count -gt 0) }
if (@(Get-Process tandemcommander -ErrorAction SilentlyContinue).Count) { Write-Output 'REFUSED: tandemcommander.exe already runs'; exit 99 }
if (-not $Lib) { $Lib = Join-Path $PSScriptRoot '..\..\098-long-path-overruns\probe\fix_probe_lib.ps1' }
. $Lib
if (-not ('Menu561' -as [type])) {
    Add-Type -TypeDefinition @'
using System;
using System.Collections.Generic;
using System.Runtime.InteropServices;
using System.Text;
public static class Menu561
{
    [DllImport("user32.dll", SetLastError = true)] static extern IntPtr SendMessageTimeoutW(IntPtr h, uint msg, IntPtr w, IntPtr l, uint flags, uint timeout, out IntPtr result);
    [DllImport("user32.dll")] static extern int GetMenuItemCount(IntPtr m);
    [DllImport("user32.dll")] static extern uint GetMenuState(IntPtr m, uint pos, uint flags);
    [DllImport("user32.dll")] static extern IntPtr GetSubMenu(IntPtr m, int pos);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern int GetMenuStringW(IntPtr m, uint pos, StringBuilder s, int n, uint flags);
    [DllImport("user32.dll")] public static extern bool PostMessageW(IntPtr h, uint msg, IntPtr w, IntPtr l);
    public static long Send(IntPtr h, uint msg, long w, long l) { IntPtr r; SendMessageTimeoutW(h, msg, (IntPtr)w, (IntPtr)l, 2, 5000, out r); return r.ToInt64(); }
    static void Read(IntPtr m, string pre, List<string> l)
    {
        int n = GetMenuItemCount(m);
        for (uint i = 0; i < n; i++)
        {
            var s = new StringBuilder(500); GetMenuStringW(m, i, s, 500, 0x400);
            IntPtr sub = GetSubMenu(m, (int)i);
            if (sub == IntPtr.Zero && (GetMenuState(m, i, 0x400) & 0x800) != 0) l.Add(pre + "----"); else l.Add(pre + s.ToString());
            if (sub != IntPtr.Zero) Read(sub, pre + "> ", l);
        }
    }
    public static string[] Items(IntPtr popup) { var l = new List<string>(); Read((IntPtr)Send(popup, 0x01E1, 0, 0), "", l); return l.ToArray(); }
}
'@
}
$Root = $TempRoot + '\tc561'; $StartDir = $Root + '\start'
$RKey = 'HKCU:\Software\Tandem Commander\Settings'
$Tar = "$env:SystemRoot\System32\tar.exe"; $Cmd = "$env:SystemRoot\System32\cmd.exe"
$SevenZip = 'C:\Program Files\7-Zip\7z.exe'
$Distro = 'Ubuntu'; $Wsl = "\\wsl.localhost\$Distro\var\tmp\tc561"
# title, program, arguments as stored, arguments after the start, the program after the start when it changes
$Unp = @(
    @('full', $Tar, '-xf $(ArchiveDOSFullName)', '-xf "$(ArchiveFullName)"'),
    @('file', $Tar, '-xf $(archivedosfilename)', '-xf "$(ArchiveFileName)"'),
    @('target', $Tar, '-xf $(ArchiveDOSFullName) -C $(TargetDOSPath)', '-xf "$(ArchiveFullName)" -C "$(TargetPath)"'),
    @('list', $Tar, '-xf $(ArchiveDOSFullName) -T $(ListDOSFullName)', '-xf "$(ArchiveFullName)" -T "$(ListFullName)"'),
    @('quoted', $Tar, '-xf "$(ArchiveDOSFullName)" -C "$(TargetDOSPath)"', '-xf "$(ArchiveFullName)" -C "$(TargetPath)"'),
    @('path', $Tar, '-xf $(ArchivePath)$(ArchiveDOSFileName) -C $(TargetDOSPath)', '-xf "$(ArchivePath)$(ArchiveFileName)" -C "$(TargetPath)"'),
    @('cmdq', $Cmd, ('/c "' + $Root + '\un 561.cmd" $(ArchiveDOSFullName) $(TargetDOSPath)'), ('/c ""' + $Root + '\un 561.cmd" "$(ArchiveFullName)" "$(TargetPath)""')),
    @('cmdall', $Cmd, '/c "tar.exe -xf $(ArchiveDOSFullName) -C $(TargetDOSPath)"', '/c "tar.exe -xf "$(ArchiveFullName)" -C "$(TargetPath)""'),
    @('cmdnul', $Cmd, '/c "tar.exe -xf $(ArchiveDOSFullName) -C $(TargetDOSPath)" >nul', '/c "tar.exe -xf "$(ArchiveFullName)" -C "$(TargetPath)" >nul"'),
    @('cmdprog', ($Cmd + ' /c "' + $Root + '\un 561.cmd"'), '$(ArchiveDOSFullName) $(TargetDOSPath)', '"$(ArchiveFullName)" "$(TargetPath)""', ($Cmd + ' /c ""' + $Root + '\un 561.cmd"')),
    @('cmd7z', $Cmd, '/c $(SevenZipExecutable) x $(ArchiveDOSFullName) -o$(TargetDOSPath) -y >nul', '/c "$(SevenZipExecutable) x "$(ArchiveFullName)" -o"$(TargetPath)" -y >nul"'),
    @('cmd7zq', $Cmd, '/c "$(SevenZipExecutable)" x $(ArchiveDOSFullName) -o$(TargetDOSPath) -y >nul', '/c "$(SevenZipExecutable) x "$(ArchiveFullName)" -o"$(TargetPath)" -y >nul"'),
    @('keep', $Tar, '-xf "$(ArchiveFullName)"  -C "$(TargetPath)"', '-xf "$(ArchiveFullName)"  -C "$(TargetPath)"')
)
# title, program, copy arguments, move arguments, the same after the start
$Pad = 'x' * 60
$Pck = @(
    @('seven', $SevenZip, ('a -tzip -bd -y -x!' + $Pad + ' $(ArchiveDOSFullName) @$(ListDOSFullName)'), 'a -tzip -sdel $(ArchiveDOSFullName) @$(ListDOSFullName)',
        ('a -tzip -bd -y -x!' + $Pad + ' "$(ArchiveFullName)" @"$(ListFullName)"'), 'a -tzip -sdel "$(ArchiveFullName)" @"$(ListFullName)"'),
    @('keep', $SevenZip, 'a -tzip "$(ArchiveFullName)" @"$(ListFullName)"', 'a -tzip -sdel "$(ArchiveFullName)" @"$(ListFullName)"',
        'a -tzip "$(ArchiveFullName)" @"$(ListFullName)"', 'a -tzip -sdel "$(ArchiveFullName)" @"$(ListFullName)"')
)
function Add-Item561([string]$Key, $Words, $Texts) {
    $i = 1; while (Test-Path "$Key\$i") { $i++ }
    [void](New-Item "$Key\$i" -Force)
    foreach ($p in $Words.GetEnumerator()) { Set-ItemProperty -LiteralPath "$Key\$i" -Name $p.Key -Value $p.Value -Type DWord }
    foreach ($p in $Texts.GetEnumerator()) { Set-ItemProperty -LiteralPath "$Key\$i" -Name $p.Key -Value $p.Value -Type String }
    return $i
}
function Export-Packers([string]$File) {
    $t = ''
    foreach ($k in 'Custom Packers', 'Custom Unpackers') { & cmd.exe /c "reg export `"HKCU\Software\Tandem Commander\Settings\Packers & Unpackers\$k`" `"$File`" /y >nul 2>&1"; $t += [IO.File]::ReadAllText($File) }
    return $t
}
function Pick([IntPtr]$Dlg, [int]$CtlId, [string]$Text) {
    $cb = @([Drv098f]::Kids($Dlg) | Where-Object { [Drv098f]::GetDlgCtrlID($_) -eq $CtlId -and [Drv098f]::Cls($_) -eq 'ComboBox' }) | Select-Object -First 1
    if (-not $cb) { throw "combo box $CtlId not found" }
    $n = [Menu561]::Send($cb, 0x0146, 0, 0)
    for ($i = 0; $i -lt $n; $i++) {
        $buf = New-Object char[] 1024; $r = [IntPtr]::Zero
        [void][Drv098f]::SendGetText($cb, 0x0148, [IntPtr]$i, $buf, 2, 5000, [ref]$r)
        if ((New-Object string($buf, 0, [Math]::Max(0, [int]$r.ToInt64()))) -like $Text) {
            [void][Menu561]::Send($cb, 0x014E, $i, 0); [void][Menu561]::Send($Dlg, 0x0111, ((1 -shl 16) -bor $CtlId), $cb.ToInt64()); return
        }
    }
    throw "no entry $Text"
}
# waits for the end of an operation; the windows met
function Settle([int]$Id, [double]$Seconds = 25) {
    $sw = [Diagnostics.Stopwatch]::StartNew(); $quiet = $null
    while ($sw.Elapsed.TotalSeconds -lt $Seconds) {
        $w = @(Get-Tops $Id | Where-Object { [Drv098f]::Cls($_) -ne $MainClass })
        if (-not $w.Count) { if ($null -eq $quiet) { $quiet = $sw.Elapsed.TotalSeconds }; if ($sw.Elapsed.TotalSeconds - $quiet -gt 0.5) { return 'no window' }; Start-Sleep -Milliseconds 50; continue }
        $quiet = $null
        foreach ($h in $w) { if (@(Buttons $h | Where-Object { @(6, 1) -contains [Drv098f]::GetDlgCtrlID($_) }).Count) { return (Msgs (Serve $Id ($Seconds - $sw.Elapsed.TotalSeconds) @(6, 1))) } }
        Start-Sleep -Milliseconds 50
    }
    return 'TIMED OUT'
}
function Focus-Last([int]$Id) { Key $Id 0x23; Start-Sleep -Milliseconds 150 }
function Unpack-Row([int]$Id, [string]$Case, [string]$Dir, [string]$Title) {
    $o = "$Root\out\$Case"; NewDir $o; if ($Title -like "*file.") { [IO.File]::Copy("$Dir\a long name 561.cwd", "$o\a long name 561.cwd"); $Dir = $o }
    [void](Do-ChangeDir $Id $Dir); Focus-Last $Id
    $dlg = Open-ByCmd $Id 851 15; if ($dlg -eq [IntPtr]::Zero) { throw 'Unpack (851) opened no window' }
    Pick $dlg 511 $Title
    $f = Find-Ctl $dlg 210; [void][Drv098f]::SetText($f, $o, 5000); Click-Ok $dlg
    $n = 0; while ([Drv098f]::IsWindow($dlg) -and $n++ -lt 100) { Start-Sleep -Milliseconds 20 }
    $m = Settle $Id
    $got = @([IO.Directory]::GetFiles($o, '*', 'AllDirectories') | Where-Object { $_ -notlike '*.cwd' } | ForEach-Object { $_.Substring($o.Length + 1) } | Sort-Object) -join ','
    Row $Case 'RUN' (V (($got -ceq 'doc561.txt,sub\in.txt,two.txt') -and ($m -eq 'no window'))) ("files [$got]; windows: " + (Tail $m 260))
}
# opens the menu of the button $Button of $Page, reads it, closes it
function Read-Menu([int]$Id, [IntPtr]$Page, [int]$Button) {
    [void][Drv098f]::PostMessageW($Page, 0x0111, [IntPtr]$Button, [IntPtr]::Zero)
    $sw = [Diagnostics.Stopwatch]::StartNew(); $pop = [IntPtr]::Zero
    while ($sw.Elapsed.TotalSeconds -lt 5 -and $pop -eq [IntPtr]::Zero) { Start-Sleep -Milliseconds 80; $pop = [Drv098f]::Top([uint32]$Id) | Where-Object { [Drv098f]::Cls($_) -eq '#32768' } | Select-Object -First 1; if (-not $pop) { $pop = [IntPtr]::Zero } }
    if ($pop -eq [IntPtr]::Zero) { return $null }
    $l = [Menu561]::Items($pop)
    [void][Menu561]::PostMessageW($pop, 0x0100, [IntPtr]0x1B, [IntPtr]1)
    $sw.Restart(); while ($sw.Elapsed.TotalSeconds -lt 3 -and [Drv098f]::IsWindow($pop) -and [Drv098f]::IsWindowVisible($pop)) { Start-Sleep -Milliseconds 50 }
    return $l
}
function Menu-Row([string]$Case, $Items) {
    if (-not $Items) { Row $Case 'RUN' 'FAIL' 'no menu was shown'; return }
    $dos = @($Items | Where-Object { $_ -match '^(> )*DOS ' })
    $lines = 0; $prev = '----'; foreach ($i in $Items) { $x = $i -replace '^(> )+', ''; if ($x -eq '----' -and ($prev -replace '^(> )+', '') -eq '----') { $lines++ }; $prev = $i }
    if ($prev -match '----$') { $lines++ }
    Row $Case 'RUN' (V (($dos.Count -eq 0) -and ($lines -eq 0))) ("entries $(@($Items | Where-Object { $_ -notmatch '----$' }).Count); DOS [$($dos -join ', ')]; wrong lines $lines")
}
function ReadOut([string]$f) {
    $sw = [Diagnostics.Stopwatch]::StartNew(); while ($sw.Elapsed.TotalSeconds -lt 8 -and -not [IO.File]::Exists($f)) { Start-Sleep -Milliseconds 100 }
    if (-not [IO.File]::Exists($f)) { return '<no file>' }; Start-Sleep -Milliseconds 400; return [IO.File]::ReadAllText($f).Trim()
}

$backup = Join-Path $env:TEMP 'tc561_backup.reg'
$existed = Backup-Reg $backup
$nf = 0; $id = 0; $fatal = $null; $before = Reports; $wslMade = $false; $rootMade = $false
$t = [Diagnostics.Stopwatch]::StartNew()
try {
    if ([IO.Directory]::Exists($Root)) { throw "it exists: $Root" }
    $rootMade = $true; NewDir $StartDir; NewDir "$Root\out"; NewDir "$Root\src\sub"; NewDir "$Root\arc"; NewDir "$Root\p"; NewDir "$Root\a long folder"
    Set-Config
    Out ('dos561_probe (feature 561) {0}' -f $Label); Out ('Program : {0}' -f $Exe); Out ''
    WriteFile "$Root\src\doc561.txt" 'DOC'; WriteFile "$Root\src\two.txt" 'TWO'; WriteFile "$Root\src\sub\in.txt" 'IN'
    WriteFile "$Root\un 561.cmd" "@tar.exe -xf %1 -C %2`r`n"
    WriteFile "$Root\p\a long file 561.txt" 'PACKED'
    $long = "$Root\a long folder\a long name 561.cwdx"; WriteFile $long 'VIEWED'
    & $Tar -C "$Root\src" -cf "$Root\arc\a long name 561.cwd" doc561.txt two.txt sub/in.txt
    if (-not (Test-Path ($RKey + '\Packers & Unpackers\Custom Unpackers'))) { $id = Start-Tc $StartDir; Stop-Tc $id; $id = 0 }

    # where 7-Zip is, for $(SevenZipExecutable)
    Get-ChildItem -LiteralPath ($RKey + '\Packers & Unpackers\Predefined Packers') | Where-Object { $_.GetValue('Packer UID') -eq 13 } | ForEach-Object { Set-ItemProperty -LiteralPath $_.PSPath -Name 'Packer Executable' -Value $SevenZip }
    # --- the stored commands
    $ku = $RKey + '\Packers & Unpackers\Custom Unpackers'; $kp = $RKey + '\Packers & Unpackers\Custom Packers'
    $at = @{}
    foreach ($u in $Unp) { $at['u' + $u[0]] = Add-Item561 $ku @{ 'Type' = 0; 'Support Long Names' = 1; 'Need ANSI List' = 0 } @{ 'Title' = "U561 $($u[0])."; 'Ext' = '*.cwd'; 'Extract Command' = $u[1]; 'Extract Arguments' = $u[2] } }
    foreach ($p in $Pck) { $at['p' + $p[0]] = Add-Item561 $kp @{ 'Type' = 0; 'Support Long Names' = 0; 'Need ANSI List' = 0; 'Support Move' = 1 } @{ 'Title' = "P561 $($p[0])."; 'Ext' = 'zip'; 'Copy Command' = $p[1]; 'Copy Arguments' = $p[2]; 'Move Command' = $p[1]; 'Move Arguments' = $p[3] } }
    Remove-Item -LiteralPath ($RKey + '\User Menu') -Recurse -ErrorAction SilentlyContinue
    $all = '[$(DOSFullName)][$(DOSPath)][$(DOSName)][$(DOSNamePart)][$(DOSExtPart)][$(DOSFullPath)][$(DOSWinDir)][$(DOSSysDir)]'
    [void](Add-Item561 ($RKey + '\User Menu') @{ 'Execute Through Shell' = 0; 'Close Shell Window' = 1; 'Open Shell Window' = 0; 'Type' = 0; 'Show In Toolbar' = 0 } @{ 'Item Name' = 'tc561'; 'Command' = $Cmd; 'Arguments' = "/c echo $all>$Root\out\um.txt"; 'Initial Directory' = '$(FullPath)'; 'Icon' = '' })
    # the first viewer of the list
    $kv = $RKey + '\Viewers'; $n = 1; while (Test-Path "$kv\$n") { $n++ }
    for ($i = $n - 1; $i -ge 1; $i--) { Rename-Item -LiteralPath "$kv\$i" -NewName ([string]($i + 1)) }
    [void](Add-Item561 $kv @{ 'Type' = 0 } @{ 'Masks' = '*.cwdx'; 'Command' = $Cmd; 'Arguments' = "/c echo $all>$Root\out\view.txt"; 'Initial Directory' = '$(FullPath)' })
    $umBefore = (Get-ItemProperty -LiteralPath ($RKey + '\User Menu\1')).Arguments

    $id = Start-Tc $StartDir
    $after1 = Export-Packers "$Root\exp.reg"
    foreach ($u in $Unp) {
        if (-not (Want "CONV-u$($u[0])")) { continue }
        $v = Get-ItemProperty -LiteralPath "$ku\$($at['u' + $u[0]])"
        Row "CONV-u$($u[0])" 'RUN' (V (($v.'Extract Arguments' -ceq $u[3]) -and ($v.'Extract Command' -ceq $(if ($u.Count -gt 4) { $u[4] } else { $u[1] })) -and ($v.Title -ceq "U561 $($u[0]).") -and ($v.'Support Long Names' -eq 1))) $v.'Extract Arguments'
    }
    foreach ($p in $Pck) {
        if (-not (Want "CONV-p$($p[0])")) { continue }
        $v = Get-ItemProperty -LiteralPath "$kp\$($at['p' + $p[0]])"
        Row "CONV-p$($p[0])" 'RUN' (V (($v.'Copy Arguments' -ceq $p[4]) -and ($v.'Move Arguments' -ceq $p[5]) -and ($v.'Copy Command' -ceq $p[1]) -and ($v.'Support Long Names' -eq 0))) ($v.'Copy Arguments'.Replace($Pad, 'x..') + ' / ' + $v.'Move Arguments')
    }

    foreach ($u in $Unp) { if (Want "UNP-$($u[0])") { try { Unpack-Row $id "UNP-$($u[0])" "$Root\arc" "U561 $($u[0])." } catch { Row "UNP-$($u[0])" 'ERROR' 'FAIL' $_.Exception.Message; [void](Serve $id 5 @(2, 1)) } } }
    if (Want 'WSL') {
        $ok = $false
        & wsl.exe -d $Distro -- mkdir -p /var/tmp/tc561 2>$null | Out-Null
        if ($LASTEXITCODE -eq 0) { $wslMade = $true; [IO.File]::Copy("$Root\arc\a long name 561.cwd", "$Wsl\a long name 561.cwd"); $ok = $true }
        foreach ($x in 'full', 'target') {
            if (-not $ok) { Row "WSL-$x" 'SKIP' 'NOT DRIVEN' 'no WSL'; continue }
            try { Unpack-Row $id "WSL-$x" $Wsl "U561 $x." } catch { Row "WSL-$x" 'ERROR' 'FAIL' $_.Exception.Message; [void](Serve $id 5 @(2, 1)) }
        }
        [void](Do-ChangeDir $id $StartDir)
    }
    if (Want 'PACK') {
        [void](Do-ChangeDir $id "$Root\p"); Focus-Last $id
        $dlg = Open-ByCmd $id 850 15; if ($dlg -eq [IntPtr]::Zero) { throw 'Pack (850) opened no window' }
        Pick $dlg 511 'P561 seven.'
        $z = "$Root\out\a long archive name of feature 561.zip"
        $f = Find-Ctl $dlg 210; [void][Drv098f]::SetText($f, $z, 5000); Click-Ok $dlg; Start-Sleep -Milliseconds 300
        $m = Settle $id
        $in = ''; if ([IO.File]::Exists($z)) { $in = (@(& $SevenZip l -slt -ba $z | Where-Object { $_ -like 'Path = *' }) -join ',') }
        Row 'PACK-seven' 'RUN' (V (($in -match 'txt|TXT') -and ($m -eq 'no window'))) ("in the archive [$in]; other files in the target [$(@([IO.Directory]::GetFiles("$Root\out", 'PACK*') | ForEach-Object { [IO.Path]::GetFileName($_) }) -join ',')]; windows: " + (Tail $m 260))
    }

    # --- the user menu, a viewer, Make File List
    $fso = New-Object -ComObject Scripting.FileSystemObject
    $s = $fso.GetFile($long).ShortPath; $dir = $s.Substring(0, $s.LastIndexOf('\') + 1); $nm = $s.Substring($s.LastIndexOf('\') + 1); $dot = $nm.LastIndexOf('.')
    $w = $fso.GetFolder($env:SystemRoot).ShortPath + '\'; $sy = $fso.GetFolder("$env:SystemRoot\System32").ShortPath + '\'
    $expect = "[$s][$($dir.Substring(2))][$nm][$($nm.Substring(0, $dot))][$($nm.Substring($dot + 1))][$dir][$w][$sy]"
    if ((Want 'UM') -or (Want 'VIEW') -or (Want 'MFL')) {
        [void](Do-ChangeDir $id "$Root\a long folder"); Focus-Last $id
        if (Want 'UM') { Post-Cmd (Get-Main $id) 3000; $m = Settle $id; $g = ReadOut "$Root\out\um.txt"; Row 'UM' 'RUN' (V (($g -ieq $expect) -and ($m -eq 'no window'))) ("$g; windows: " + (Tail $m 160)) }
        if (Want 'VIEW') { Post-Cmd (Get-Main $id) 742; $g = ReadOut "$Root\out\view.txt"; $m = Settle $id; Row 'VIEW' 'RUN' (V (($g -ieq $expect) -and ($m -eq 'no window'))) ("$g; windows: " + (Tail $m 160)) }
        if ((Want 'MFL') -or (Want 'MENU')) {
            $dlg = Open-ByCmd $id 811 15; if ($dlg -eq [IntPtr]::Zero) { throw 'Make File List (811) opened no window' }
            if (Want 'MENU') { Menu-Row 'MENU-mfl' (Read-Menu $id $dlg 2381) }
            [void][Drv098f]::SetText((Find-Ctl $dlg 2382), '$(DOSPath)|$(FileDOSName)$(CRLF)', 5000)
            $rb = @([Drv098f]::Kids($dlg) | Where-Object { [Drv098f]::GetDlgCtrlID($_) -eq 2390 })[0]; [void][Menu561]::Send($rb, 0x00F5, 0, 0)
            [void][Drv098f]::SetText((Find-Ctl $dlg 2384), "$Root\out\list.txt", 5000); Click-Ok $dlg
            $m = Settle $id; $g = ReadOut "$Root\out\list.txt"; Row 'MFL' 'RUN' (V (($g -ieq "$($dir.Substring(2))|$nm") -and ($m -eq 'no window'))) ("$g; windows: " + (Tail $m 200))
        }
    }

    # --- the menus of the settings: every page of the tree that has one of the buttons
    if (Want 'MENU') {
        $dlg = Open-ByCmd $id 686 15; if ($dlg -eq [IntPtr]::Zero) { throw 'Configuration (686) opened no window' }
        $tree = @([Drv098f]::Kids($dlg) | Where-Object { [Drv098f]::Cls($_) -eq 'SysTreeView32' })[0]
        $todo = New-Object System.Collections.Queue; $h = [Menu561]::Send($tree, 0x110A, 0, 0); $seen = 0
        while ($h) { $todo.Enqueue($h); $c = [Menu561]::Send($tree, 0x110A, 4, $h); while ($c) { $todo.Enqueue($c); $c = [Menu561]::Send($tree, 0x110A, 1, $c) }; $h = [Menu561]::Send($tree, 0x110A, 1, $h) }
        while ($todo.Count -and $seen -lt 12) {
            [void][Menu561]::Send($tree, 0x110B, 9, $todo.Dequeue()); Start-Sleep -Milliseconds 120
            foreach ($b in 358, 2306, 2322) {
                $btn = @([Drv098f]::Kids($dlg) | Where-Object { [Drv098f]::GetDlgCtrlID($_) -eq $b -and [Drv098f]::IsWindowVisible($_) })
                if ($btn.Count) { $seen++; $page = [Drv098f]::GetParent($btn[0]); Menu-Row "MENU-$seen-$b" (Read-Menu $id $page $b) }
            }
        }
        if ($seen -lt 5) { Row 'MENU-all' 'RUN' 'FAIL' "only $seen menus met (user menu, 2 x viewers, editors, packers, unpackers expected)" }
        Close-Win $dlg
    }
    [void](Do-ChangeDir $id $StartDir)
    $um = (Get-ItemProperty -LiteralPath ($RKey + '\User Menu\1')).Arguments
    if (Want 'UMKEEP') { Row 'UMKEEP' 'RUN' (V ($um -ceq $umBefore)) 'the stored user menu command is not changed' }
    $fatal = Fatal-Win $id; End-Row 'LIFE' $id $fatal $before; $id = 0
    if (Want 'ONCE') {
        $a = Export-Packers "$Root\exp.reg"; $id = Start-Tc $StartDir; $b = Export-Packers "$Root\exp.reg"; Stop-Tc $id; $id = 0; $c = Export-Packers "$Root\exp.reg"
        # the 1st run chose packers in the dialogs, so the 'Preffered' numbers may differ, nothing else
        $d = @(Compare-Object ($after1 -split "`r?`n") ($a -split "`r?`n") | ForEach-Object { $_.InputObject.Trim() })
        $other = @($d | Where-Object { $_ -notmatch '^"Preffered"' }).Count
        Row 'ONCE' 'RUN' (V (($a -ceq $b) -and ($b -ceq $c) -and ($other -eq 0))) "the same after the 2nd start $($a -ceq $b), the 2nd end $($b -ceq $c); changed by the 1st run [$($d -join ', ')]; DOS variables left $([regex]::Matches($c, '(?i)DOSF|DOSPath').Count)"
    }
}
catch { Row 'PROBE' 'ERROR' 'FAIL' ($_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
finally {
    if ($id) { $fatal = Fatal-Win $id; End-Row 'LIFE' $id $fatal $before }
    foreach ($p in @($Started)) { if (Test-Alive $p) { Stop-Process -Id $p -Force } }
    Start-Sleep -Milliseconds 400
    $restored = Restore-Reg $backup $existed
    if ($restored -and (Test-Path -LiteralPath $backup)) { Remove-Item -LiteralPath $backup -Force }
    if ($wslMade) { & wsl.exe -d $Distro -- rm -r /var/tmp/tc561 | Out-Null }
    if ($rootMade -and [IO.Directory]::Exists($Root)) { & cmd.exe /c "rd /s /q `"$Root`"" | Out-Null }
    $np = @($script:Rows | Where-Object { $_.Verdict -eq 'PASS' }).Count; $nf = @($script:Rows | Where-Object { $_.Verdict -eq 'FAIL' }).Count
    Out ''
    Out ('Rows: PASS {0}, FAIL {1}, NOT DRIVEN {2}; {3:N0} s; fixture removed: {4}; registry restored+identical: {5}' -f $np, $nf, @($script:Rows | Where-Object { $_.Verdict -eq 'NOT DRIVEN' }).Count, $t.Elapsed.TotalSeconds, (-not [IO.Directory]::Exists($Root)), $restored)
    if ($OutFile) { [IO.File]::WriteAllLines($OutFile, [string[]]$script:Lines, (New-Object Text.ASCIIEncoding)) }
}
exit $nf

<#
.SYNOPSIS
    Feature 554 probe: files unpacked or opened from a marked archive carry the archive's Mark of the Web.

.DESCRIPTION
    One archive per kind is made in <root>\arc\<kind>, with doc554.txt, ro.txt (read-only where the format
    keeps it) and sub\in.txt. Then, in one running copy of the program:
      U-<kind>    the archive is MARKED (Zone.Identifier: ZoneId 3 + ReferrerUrl + HostUrl), Files > Unpack
                  (Alt+F9, 851): PASS = every unpacked file has the same stream, byte for byte
      N-<kind>    the same archive without a mark: PASS = no unpacked file has the stream
                  and (reported in U-) content, attributes and last write time are the same in both
      F5-zip      the marked ZIP entered, everything copied out with F5: PASS = as U-
      VIEW-zip    the marked ZIP entered, F3 on doc554.txt: PASS = the copy in %TEMP% has the stream
      VIEW-7zext  the same in x.arj, which the 7-Zip console program (external archiver) unpacks
      OVER-zip    an existing unmarked doc554.txt is overwritten from the marked ZIP: PASS = marked
      OVER-cwd    the same by the unpacker 'cwd' (below): PASS = the program replaces it without a question (feature 555: as before 554), marked, no temporary folder left
      ERR-cwd     an added unpacker that unpacks over an old file and ends with code 1: PASS = the error shown, what it unpacked is in the
                  target, marked, no temporary folder left (feature 555; 554 kept nothing)
      LONG-7zext  only with -Long <a new folder on a volume without 8.3 names>: x.arj into a target of 250 characters: PASS = marked
      LONG-cwd    the same by the unpacker 'cwd': PASS = refused, as before 554 too (the temporary folder is made for every external program)
      LONG-7zv<n> the same by the 7-Zip command without $(TargetPath) into a target of <n> characters: PASS = marked
      LONG-7zvf   that command with $(ArchiveFileName), the archive in a folder of 257 characters, the target left empty: PASS = marked
      X-<c>-<t>   feature 555: one row per unpacker <c> of $Cmd555 below (commands without $(TargetPath)) and target <t>: 'empty' = the field left
                  empty, 'same' = the archive's own folder typed in, 'other' = another folder, 'plain' = as empty, the archive not marked, 'old' = as
                  empty with an old file there. PASS = every unpacked file is there and marked, two files that were there have no mark, the
                  archive untouched, no other entry; old: replaced without a question, only a command with $(TargetPath) asks.
                  $(ArchiveFileName) or $(ArchiveDOSFileName) into another folder: the error, nothing unpacked (as ever)
                  dosfull, dosfile: since feature 561 the program converts these stored commands to the long names in quotation marks
      ZONE1-zip   the archive's mark says ZoneId 1 with no addresses: PASS = the same bytes
      NEST-zip    an archive unpacked from a marked archive is unpacked in turn: PASS = marked
      NOADS-zip   only with -NoAds <folder on a volume without named streams: FAT, exFAT, a WSL share>:
                  PASS = the files are there, no window, no other entry in the folder
      PERF-zip    2,000 small files without and with a mark: PASS = at most 1 ms longer per file
    Kinds: zip 7z tar tgz gz cab iso rar 7zext (x.arj, the 7-Zip console program) cwd (an unpacker added in the settings, Windows'
    tar.exe, whose command does not name $(TargetPath): it writes into its working folder).
    MUST run through tools\run_on_hidden_desktop.ps1. Registry exported, restored and verified.
    Exit code = number of FAIL rows.
.NOTES
    Windows PowerShell 5.1; pure ASCII. Driver: specs\098-long-path-overruns\probe\fix_probe_lib.ps1.
#>
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$Exe,
    [string]$Label,
    [string]$OutFile,
    [string[]]$Only,
    [string]$Lib,
    [string]$RarFixture,
    [string]$NoAds,
    [string]$Long,
    [string]$SevenZip = 'C:\Program Files\7-Zip\7z.exe'
)
$ErrorActionPreference = 'Stop'
$Exe = (Resolve-Path -LiteralPath $Exe).Path
if ($Only) { $Only = @($Only | ForEach-Object { $_ -split ',' } | ForEach-Object { $_.Trim() } | Where-Object { $_ }) }
function Want([string]$n) { return (-not $Only) -or (@($Only | Where-Object { $n -like ($_ + '*') }).Count -gt 0) }
if (@(Get-Process tandemcommander -ErrorAction SilentlyContinue).Count) { Write-Output 'REFUSED: tandemcommander.exe already runs'; exit 99 }
if (-not $Lib) { $Lib = Join-Path $PSScriptRoot '..\..\098-long-path-overruns\probe\fix_probe_lib.ps1' }
if (-not $RarFixture) { $RarFixture = Join-Path $PSScriptRoot '..\..\084-archiver-cleanup\probe\fixtures\rar\test_read_format_rar.rar' }
. $Lib
if (-not ('Res554' -as [type])) {
    Add-Type -TypeDefinition @'
using System;
using System.IO;
using System.Runtime.InteropServices;
using System.Runtime.InteropServices.ComTypes;
public static class Res554
{
    [DllImport("user32.dll", SetLastError = true)] static extern IntPtr SendMessageTimeoutW(IntPtr h, uint msg, IntPtr w, IntPtr l, uint flags, uint timeout, out IntPtr result);
    public static long SendR(IntPtr h, uint msg, long w, long l, uint timeout) { IntPtr r; SendMessageTimeoutW(h, msg, (IntPtr)w, (IntPtr)l, 2, timeout, out r); return r.ToInt64(); }
    public static void SaveStream(object o, string file)
    {
        IStream s = (IStream)o; byte[] b = new byte[65536]; IntPtr n = Marshal.AllocHGlobal(4);
        using (FileStream f = File.Create(file)) while (true) { s.Read(b, b.Length, n); int k = Marshal.ReadInt32(n); if (k == 0) break; f.Write(b, 0, k); }
        Marshal.FreeHGlobal(n);
    }
}
'@
}
if (-not (Get-Command Get-FileHash -ErrorAction SilentlyContinue)) {
    function Get-FileHash([string]$LiteralPath) {
        $s = [IO.File]::OpenRead($LiteralPath)
        try { $h = [Security.Cryptography.SHA256]::Create().ComputeHash($s) } finally { $s.Dispose() }
        return [pscustomobject]@{ Hash = (-join ($h | ForEach-Object { $_.ToString('X2') })) }
    }
}
$Root = $TempRoot + '\tc554'
$StartDir = $Root + '\start'
$RKey = 'HKCU:\Software\Tandem Commander\Settings'
$Mark = "[ZoneTransfer]`r`nZoneId=3`r`nReferrerUrl=https://example.invalid/page`r`nHostUrl=https://example.invalid/file?id=1`r`n"
$Mark1 = "[ZoneTransfer]`r`nZoneId=1`r`n"

function Get-Mark([string]$p) { try { return [string](Get-Content -LiteralPath $p -Stream 'Zone.Identifier' -Raw -ErrorAction Stop) } catch { return $null } }
function Set-Mark([string]$p, [string]$text) {
    if ($text) { Set-Content -LiteralPath $p -Stream 'Zone.Identifier' -Value $text -NoNewline -Encoding ASCII }
    else { Remove-Item -LiteralPath $p -Stream 'Zone.Identifier' -ErrorAction SilentlyContinue }
}
function Files-Of([string]$d) { if (-not [IO.Directory]::Exists($d)) { return @() }; return @([IO.Directory]::GetFiles($d, '*', [IO.SearchOption]::AllDirectories) | Sort-Object) }
# relative name | attributes | last write time | SHA-256
function Facts-Of([string]$d) {
    return @(Files-Of $d | ForEach-Object { '{0}|{1}|{2}|{3}' -f $_.Substring($d.Length + 1), [int][IO.File]::GetAttributes($_), [IO.File]::GetLastWriteTimeUtc($_).ToString('s'), (Get-FileHash -LiteralPath $_).Hash.Substring(0, 12) })
}
function Marked-Count([string]$d, [string]$text) { return @(Files-Of $d | Where-Object { (Get-Mark $_) -ceq $text }).Count }
function Pick-Combo([IntPtr]$Dlg, [int]$CtlId, [string]$Like, [string]$NotLike = '') {
    $cb = @([Drv098f]::Kids($Dlg) | Where-Object { [Drv098f]::GetDlgCtrlID($_) -eq $CtlId -and [Drv098f]::Cls($_) -eq 'ComboBox' }) | Select-Object -First 1
    if (-not $cb) { return '' }
    $n = [Res554]::SendR($cb, 0x0146, 0, 0, 5000)
    for ($i = 0; $i -lt $n; $i++) {
        $buf = New-Object char[] 1024; $r = [IntPtr]::Zero
        [void][Drv098f]::SendGetText($cb, 0x0148, [IntPtr]$i, $buf, 2, 5000, [ref]$r)
        $t = (New-Object string($buf, 0, [Math]::Max(0, [int]$r.ToInt64())))
        if ($t -like $Like -and -not ($NotLike -and $t -like $NotLike)) {
            [void][Res554]::SendR($cb, 0x014E, $i, 0, 5000)
            [void][Res554]::SendR($Dlg, 0x0111, ((1 -shl 16) -bor $CtlId), $cb.ToInt64(), 5000)
            return $t
        }
    }
    return ''
}
function Set-Combo([IntPtr]$Dlg, [string]$Text) {
    $cb = Find-Ctl $Dlg 210
    if ($cb -eq [IntPtr]::Zero) { throw 'field 210 not found' }
    [void][Res554]::SendR($cb, 0x014E, -1, 0, 5000)
    [void][Drv098f]::SetText($cb, $Text, 5000)
    if ([Drv098f]::GetText($cb, 5000) -cne $Text) { throw 'field 210 did not take the text' }
}
function Set-7zPath {
    foreach ($b in @('\Configuration\Packers & Unpackers\Predefined Packers', '\Packers & Unpackers\Predefined Packers')) {
        foreach ($k in (Get-ChildItem ($RKey + $b) -ErrorAction SilentlyContinue)) {
            if ((Get-ItemProperty -LiteralPath $k.PSPath -Name 'Packer UID' -ErrorAction SilentlyContinue).'Packer UID' -eq 13) { Set-ItemProperty -LiteralPath $k.PSPath -Name 'Packer Executable' -Value $SevenZip; return $true }
        }
    }
    return $false
}
# a custom unpacker that is not told where to unpack, as the settings page leads to: its menu does not offer $(TargetPath)
function Add-CwdUnpacker {
    $k = $RKey + '\Packers & Unpackers\Custom Unpackers'
    if (-not (Test-Path $k)) { return $false }
    [IO.File]::WriteAllText("$Root\err.cmd", "@tar.exe -xf %1`r`n@exit /b 1`r`n")
    # feature 555: a batch file that reads the archive by commands of cmd.exe itself, and one that does not end
    [IO.File]::WriteAllText("$Root\in.cmd", "@type %1 >nul 2>nul || exit /b 7`r`n@tar.exe -xf %1`r`n")
    [IO.File]::WriteAllText("$Root\hang.cmd", "@tar.exe -xf %1`r`n@ping.exe -n 60 127.0.0.1 >nul`r`n")
    # started without waiting; writes beside the archive as gzip does
    [IO.File]::WriteAllText("$Root\slow.cmd", "@ping.exe -n 3 127.0.0.1 >nul`r`n@tar.exe -xf %1`r`n@exit`r`n")
    [IO.File]::WriteAllText("$Root\beside.py", "import sys`nopen(sys.argv[1] + '.out', 'w').write('DOC554')`n")
    $all = @(@('Cwd554', "$env:SystemRoot\System32\tar.exe", '-xf "$(ArchiveFullName)"'), @('Err554', "$env:SystemRoot\System32\cmd.exe", "/c $Root\err.cmd `"`$(ArchiveFullName)`""))
    foreach ($x in $Cmd555) { $all += , @(('X555 ' + $x[0] + ' .'), $x[1], $x[2]) }
    foreach ($c in $all) {
    $i = 1; while (Test-Path "$k\$i") { $i++ }
    [void](New-Item "$k\$i"); $v = "$k\$i"
    foreach ($p in @(@('Type', 0), @('Support Long Names', 1), @('Need ANSI List', 0))) { Set-ItemProperty -LiteralPath $v -Name $p[0] -Value $p[1] -Type DWord }
    foreach ($p in @(@('Title', $c[0]), @('Ext', '*.cwd'), @('Extract Command', $c[1]), @('Extract Arguments', $c[2]))) { Set-ItemProperty -LiteralPath $v -Name $p[0] -Value $p[1] -Type String }
    }
    return $true
}
# feature 555: the commands of the X rows: name, program, arguments, what is unpacked
$Tar = "$env:SystemRoot\System32\tar.exe"; $Cmd = "$env:SystemRoot\System32\cmd.exe"; $Files3 = 'doc554.txt,ro.txt,sub\in.txt'
$Bash = 'C:\Program Files\Git\usr\bin\bash.exe'; $GnuTar = 'C:\Program Files\Git\usr\bin\tar.exe'
$Python = [string](Get-Command python.exe -ErrorAction SilentlyContinue | Where-Object { $_.Source -notlike '*WindowsApps*' } | Select-Object -First 1).Source
$Cmd555 = @(
    @('full', $Tar, '-xf "$(ArchiveFullName)"', $Files3),
    @('file', $Tar, '-xf "$(ArchiveFileName)"', $Files3),
    @('case', $Tar, '-xf $(archivefilename)', $Files3),
    @('dot', $Tar, '-xf ".\$(ArchiveFileName)"', $Files3),
    @('path', $Tar, '-xf "$(ArchivePath)$(ArchiveFileName)"', $Files3),
    @('dosfull', $Tar, '-xf $(ArchiveDOSFullName)', $Files3),
    @('dosfile', $Tar, '-xf $(ArchiveDOSFileName)', $Files3),
    @('list', $Tar, '-xf "$(ArchiveFileName)" -T "$(ListFullName)"', $Files3),
    @('target', $Tar, '-xf "$(ArchiveFileName)" -C "$(TargetPath)"', $Files3),
    @('batch', $Cmd, ('/c ' + $Root + '\in.cmd "$(ArchiveFileName)"'), $Files3),
    @('err', $Cmd, ('/c ' + $Root + '\err.cmd "$(ArchiveFileName)"'), $Files3),
    @('hang', $Cmd, ('/c ' + $Root + '\hang.cmd "$(ArchiveFileName)"'), $Files3),
    @('bash', $Bash, '-c "/c/Windows/System32/tar.exe -xf $(ArchiveFileName)"', $Files3),
    @('wsl', "$env:SystemRoot\System32\wsl.exe", 'python3 -m zipfile -e "$(ArchiveFileName)" .', $Files3),
    @('python', $Python, '-c "import zipfile;zipfile.ZipFile(''$(ArchiveFileName)'').extractall(''.'')"', $Files3),
    @('nested', $Bash, '-c "/c/Windows/System32/tar.exe -xf \"$(ArchiveFileName)\""', $Files3),
    @('helper', $Tar, '-xf "$(ArchiveFullName)" -T list.txt', 'doc554.txt,sub\in.txt'),
    @('parent', $Tar, '-xf "$(ArchiveFullName)" -C ..\pout', '..\pout'),
    @('start', $Cmd, ('/c start "" /min ' + $Root + '\slow.cmd "$(ArchiveFileName)"'), $Files3),
    @('beside', $Python, ('"' + $Root + '\beside.py" "$(ArchiveFileName)"'), 'NAME.out'),
    @('aot', $SevenZip, 'x -y -aot "$(ArchiveFileName)"', 'doc554.txt,ro.txt,sub\in.txt'),
    @('7zpath', $SevenZip, 'x -y "$(ArchiveFileName)"', $Files3),
    @('7zv', '$(SevenZipExecutable)', 'x -y "$(ArchiveFileName)"', $Files3),
    @('7zvfull', '$(SevenZipExecutable)', 'x -y "$(ArchiveFullName)"', $Files3),
    @('7zvuni', '$(SevenZipExecutable)', 'x -y -scsUTF-16LE "$(ArchiveFileName)" @"$(ListUnicodeFullName)"', $Files3),
    @('7zvsub', '$(SevenZipExecutable)', 'x -y "$(ArchiveFileName)" -osub7', 'sub7\doc554.txt,sub7\ro.txt,sub7\sub\in.txt'),
    @('7zvdir', '$(SevenZipExecutable)', 'x -y "$(ArchiveFileName)" -o"$(ArchiveFileName)_dir"', 'NAME_dir\doc554.txt,NAME_dir\ro.txt,NAME_dir\sub\in.txt')
)
# the X rows with a rule of their own
$Extra555 = @('helper', 'parent', 'start', 'aot')
# waits for the end of an operation: the windows met. A window with a choice goes to Serve
function Settle([int]$Id, [double]$Seconds = 40) {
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
# the first file of the panel: after ".." and the folders
function Focus-First([int]$Id, [string]$Dir) { Key $Id 0x24; for ($i = 0; $i -le [IO.Directory]::GetDirectories($Dir).Length; $i++) { Key $Id 0x28 }; Start-Sleep -Milliseconds 200 }
# Alt+F9 of the only file of $Dir into $Tgt; the windows met
function Unpack([int]$Id, [string]$Dir, [string]$Tgt, [string]$Like, [string]$NotLike) {
    if ($Tgt -ceq '' -and ($Dir.StartsWith($Root + '\') -or ($Long -and $Dir.StartsWith($Long + '\')))) { }
    elseif (-not $Tgt.StartsWith($Root + '\') -and -not ($NoAds -and $Tgt.StartsWith($NoAds)) -and -not ($Long -and $Tgt.StartsWith($Long + '\'))) { throw ('path outside the fixture: ' + $Tgt) }
    [void](Do-ChangeDir $Id $Dir)
    if ($Dir.StartsWith($Root + '\x\')) { Focus-First $Id $Dir } else { Key $Id 0x24; Key $Id 0x23; Start-Sleep -Milliseconds 200 }
    $dlg = Open-ByCmd $Id 851 15
    if ($dlg -eq [IntPtr]::Zero) { throw 'Unpack (851) opened no window' }
    if ($Like) { if (-not (Pick-Combo $dlg 511 $Like $NotLike)) { throw ('no unpacker ' + $Like) } }
    Set-Combo $dlg $Tgt
    Click-Ok $dlg
    $script:OpTime = [Diagnostics.Stopwatch]::StartNew()
    $n = 0; while ([Drv098f]::IsWindow($dlg) -and $n++ -lt 100) { Start-Sleep -Milliseconds 20 }
    return (Settle $Id)
}
function Judge([string]$Case, [string]$Tgt, [string]$Text, [string]$Msg, [int]$AtLeast = 1, [string]$Extra = '', [bool]$ExtraOk = $true) {
    $all = @(Files-Of $Tgt).Count; $m = Marked-Count $Tgt $Text; $any = @(Files-Of $Tgt | Where-Object { $null -ne (Get-Mark $_) }).Count
    $ok = ($all -ge $AtLeast) -and $ExtraOk -and $(if ($Text) { $m -eq $all } else { $any -eq 0 })
    Row $Case 'RUN' (V $ok) ('files {0}; with the expected mark {1}; with any mark {2}{3}; windows: {4}' -f $all, $(if ($Text) { $m } else { '-' }), $any, $Extra, (Tail $Msg 160))
}
# feature 555: one unpack by the command $X (an entry of $Cmd555) into the target $T (see .DESCRIPTION)
function Case555([int]$Id, $X, [string]$T) {
    $c = "X-$($X[0])-$T"; $name = $(if ($X[0] -like 'dos*' -or $X[0] -eq 'file') { 'a long name 555.cwd' } else { 'a.cwd' })
    $d = "$Root\x\$c"; NewDir $d; $a = "$d\$name"; [IO.File]::Copy($arc['cwd'], $a, $true); Set-Mark $a $(if ($T -eq 'plain') { '' } else { $Mark })
    $h = (Get-FileHash -LiteralPath $a).Hash; $o = $d; $typed = ''
    if ($T -eq 'same') { $typed = $d }; if ($T -eq 'other') { $o = "$Root\x\$c.o"; NewDir $o; $typed = $o }; $old = "$d\" + ($X[3] -split ',')[0].Replace('NAME', $name); if ($T -eq 'old') { NewDir ([IO.Path]::GetDirectoryName($old)); WriteFile $old 'OLD' }
    NewDir "$o\sub"; $keep = @("$o\keep.txt", "$o\sub\keep.txt"); foreach ($k in $keep) { WriteFile $k 'KEEP' }
    if ($X[0] -eq 'hang') { $m = Unpack-Cancel $Id $d $typed "X555 $($X[0]) .*" } else { $m = Unpack $Id $d $typed "X555 $($X[0]) .*" }
    $kept = @($keep | Where-Object { ([IO.File]::ReadAllText($_) -ceq 'KEEP') -and ($null -eq (Get-Mark $_)) }).Count -eq 2
    $f = @(Files-Of $o | Where-Object { ($_ -ne $a) -and ($keep -notcontains $_) }); $names = @($f | ForEach-Object { $_.Substring($o.Length + 1) } | Sort-Object) -join ','
    $want = $X[3].Replace('NAME', $name); if ($T -eq 'other' -and $X[0] -ne 'beside' -and $X[2] -match '(?<!Path\))\$\(Archive(DOS)?FileName\)') { $want = '' }
    $marked = @($f | Where-Object { (Get-Mark $_) -ceq $Mark }).Count; $any = @($f | Where-Object { $null -ne (Get-Mark $_) }).Count
    $dirs = @([IO.Directory]::GetDirectories($o) | Where-Object { [IO.Path]::GetFileName($_) -match '^(PACK|~)' }).Count
    $err = $m -match 'has returned an error'; $asked = $m -match '&Yes'
    $ok = ($names -ceq $want) -and ($dirs -eq 0) -and ([IO.File]::Exists($a)) -and ((Get-FileHash -LiteralPath $a).Hash -eq $h) -and ($any -eq $marked) -and
        ($marked -eq $(if ($T -eq 'plain') { 0 } else { $f.Count })) -and ($err -eq (($X[0] -ne 'hang') -and (($X[0] -eq 'err') -or ($want -eq '')))) -and ($asked -eq (($T -eq 'old') -and ($X[2] -match '\$\(TargetPath\)'))) -and $kept
    if ($T -eq 'old' -and $want) { $ok = $ok -and ([IO.File]::ReadAllText($old) -ceq 'DOC554') }
    Row $c 'RUN' (V $ok) ("files $($f.Count)$(if ($names -ceq $want) { '' } else { " [$names]" }); marked $marked; files that were there untouched, no mark $kept; temporary folders $dirs; archive kept $([IO.File]::Exists($a)); asked $asked; error $err; windows: " + (Tail $m 110))
}
# 'helper': a list file that is only in the target; 'parent': unpacks into the folder beside the target; 'start': a
# program nobody waits for is ended with the command, before feature 554 too: PASS = nothing unpacked (parent: PASS = there, without a mark: only the target folder gets it, feature 558); 'aot': 7-Zip renames the
# user's old file to doc554_1.txt and that one gets no mark
function Case555x([int]$Id, $X, [string]$T) {
    $c = "X-$($X[0])-$T"; $d = "$Root\x\$c"; NewDir $d; $a = "$d\a.cwd"; [IO.File]::Copy($arc['cwd'], $a, $true); Set-Mark $a $(if ($T -eq 'plain') { '' } else { $Mark }); $o = $d
    if ($X[0] -eq 'helper') { WriteFile "$d\list.txt" "doc554.txt`nsub/in.txt`n" }
    if ($X[0] -eq 'aot') { WriteFile "$d\doc554.txt" 'OLD' }; $bak = "$d\doc554_1.txt"
    if ($X[0] -eq 'parent') { $o = "$Root\x\pout"; if ([IO.Directory]::Exists($o)) { & cmd.exe /c "attrib -r `"$o\*`" /s & rd /s /q `"$o`"" | Out-Null }; NewDir $o }
    $m = Unpack $Id $d $(if ($T -eq 'same') { $d } else { '' }) "X555 $($X[0]) .*"
    if ($X[0] -eq 'start') { Start-Sleep -Milliseconds 5000 }
    $f = @(Files-Of $o | Where-Object { ($_ -ne $a) -and ($_ -ne "$d\list.txt") -and ($_ -ne $bak) }); $names = @($f | ForEach-Object { $_.Substring($o.Length + 1) } | Sort-Object) -join ','
    $want = $(switch ($X[0]) { 'parent' { $Files3 } 'start' { '' } default { $X[3] } })
    $marked = @($f | Where-Object { (Get-Mark $_) -ceq $Mark }).Count; $in = @([IO.Directory]::GetDirectories($d) | Where-Object { [IO.Path]::GetFileName($_) -match '^(PACK|~)' }).Count
    $wm = $(if ($T -eq 'plain' -or 'start', 'parent' -contains $X[0]) { 0 } else { $f.Count })   # start: as before feature 554; parent: not the target (558)
    Row $c 'RUN' (V (($names -ceq $want) -and ($marked -eq $wm) -and ($in -eq 0) -and ($m -eq 'no window') -and [IO.File]::Exists($a) -and -not (Get-Mark "$d\list.txt") -and ($X[0] -ne 'aot' -or ([IO.File]::ReadAllText($bak) -ceq 'OLD' -and $null -eq (Get-Mark $bak))))) ("files $($f.Count)$(if ($names -ceq $want) { '' } else { " [$names]" }); marked $marked; temporary folders $in; windows: " + (Tail $m 110))
}
# the unpacker does not end: Cancel in the wait window once doc554.txt and sub\in.txt are unpacked
function Unpack-Cancel([int]$Id, [string]$Dir, [string]$Tgt, [string]$Like) {
    [void](Do-ChangeDir $Id $Dir); Focus-First $Id $Dir
    $dlg = Open-ByCmd $Id 851 15; if ($dlg -eq [IntPtr]::Zero) { throw 'Unpack (851) opened no window' }
    if (-not (Pick-Combo $dlg 511 $Like)) { throw ('no unpacker ' + $Like) }
    Set-Combo $dlg $Tgt; Click-Ok $dlg; Start-Sleep -Milliseconds 3000
    foreach ($h in (Get-Tops $Id)) { if ([Drv098f]::Cls($h) -ne $MainClass) { $b = Buttons $h | Where-Object { [Drv098f]::GetDlgCtrlID($_) -eq 2 } | Select-Object -First 1; if ($b) { Click $b; return ('cancelled; ' + (Settle $Id)) } } }
    return 'NO CANCEL BUTTON'
}
function File-Id([string]$p) { return [string](& fsutil.exe file queryFileID $p) }
# F3 on doc554.txt inside $Arc: the stream of the copy in %TEMP%
function View-Row([int]$Id, [string]$Case, [string]$Arc) {
    $find = { @(Get-ChildItem -LiteralPath $env:TEMP -Directory -Filter 'SAL*' -ErrorAction SilentlyContinue | ForEach-Object { Get-ChildItem -LiteralPath $_.FullName -Recurse -File -Filter 'doc554.txt' -ErrorAction SilentlyContinue }) }
    $known = @(& $find | ForEach-Object { File-Id $_.FullName })   # by file id: the disk cache gives the next copy the same path
    if (-not (Do-ChangeDir $Id $Arc)) { throw 'the archive path was not taken' }
    [void](Serve $Id 10); Key $Id 0x24; Key $Id 0x28; Key $Id 0x28; Start-Sleep -Milliseconds 200   # "..", sub, doc554.txt
    $w = Open-ByCmd $Id 742 20
    if ($w -eq [IntPtr]::Zero) { throw 'F3 opened no viewer' }
    Start-Sleep -Milliseconds 700
    $title = [Drv098f]::Txt($w)
    $c = @(& $find | Where-Object { $known -notcontains (File-Id $_.FullName) })
    $marks = @($c | ForEach-Object { Get-Mark $_.FullName })
    $ok = ($c.Count -ge 1) -and (@($marks | Where-Object { $_ -cne $Mark }).Count -eq 0)
    Row $Case 'RUN' (V $ok) ("viewer '{0}'; copies {1}; marked {2}" -f (Tail $title 30), $c.Count, @($marks | Where-Object { $_ -ceq $Mark }).Count)
    [void][Drv098f]::PostMessageW($w, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero); Start-Sleep -Milliseconds 500
}

$backup = Join-Path $env:TEMP 'tc554_backup.reg'
$existed = Backup-Reg $backup
$restored = $false; $nf = 0; $id = 0; $fatal = $null; $before = Reports
$t = [Diagnostics.Stopwatch]::StartNew()
try {
    if ([IO.Directory]::Exists($Root)) { & cmd.exe /c "attrib -r `"$Root\*`" /s & rd /s /q `"$Root`"" | Out-Null }
    NewDir $StartDir
    Set-Config
    Out ('motw554_probe (feature 554) {0}' -f $Label); Out ('Program : {0}' -f $Exe); Out ''

    # --- the archives
    $src = $Root + '\src'; NewDir ($src + '\sub')
    WriteFile "$src\doc554.txt" 'DOC554'; WriteFile "$src\ro.txt" 'READONLY'; WriteFile "$src\sub\in.txt" 'INNER'
    foreach ($f in (Files-Of $src)) { [IO.File]::SetLastWriteTime($f, [DateTime]'2021-03-04T05:06:08') }
    [IO.File]::SetAttributes("$src\ro.txt", 'ReadOnly')
    $arc = [ordered]@{}
    foreach ($k in 'zip', '7z', 'tar', 'tgz', 'gz', 'cab', 'iso', 'rar', '7zext', 'cwd') { NewDir "$Root\arc\$k"; $arc[$k] = "$Root\arc\$k\a.$k" }
    $arc['gz'] = "$Root\arc\gz\one.txt.gz"; $arc['7zext'] = "$Root\arc\7zext\x.arj"
    Push-Location $src
    & $SevenZip a -tzip $arc['zip'] '*' | Out-Null; & $SevenZip a -t7z $arc['7z'] '*' | Out-Null; & $SevenZip a -ttar $arc['tar'] '*' | Out-Null
    & $SevenZip a -tgzip $arc['tgz'] $arc['tar'] | Out-Null; & $SevenZip a -tgzip $arc['gz'] 'doc554.txt' | Out-Null
    [IO.File]::Copy($arc['7z'], $arc['7zext']); [IO.File]::Copy($arc['zip'], $arc['cwd'])
    [IO.File]::WriteAllLines("$Root\cab.ddf", @('.Set DiskDirectoryTemplate=', ".Set CabinetName1=$($arc['cab'])", '.Set Cabinet=on', '.Set Compress=on', '.Set RptFileName=nul', '.Set InfFileName=nul', "`"$src\doc554.txt`" doc554.txt", "`"$src\ro.txt`" ro.txt /attr=R", "`"$src\sub\in.txt`" sub\in.txt"))
    & makecab.exe /F "$Root\cab.ddf" | Out-Null
    Pop-Location
    $fs = New-Object -ComObject IMAPI2FS.MsftFileSystemImage
    $fs.FileSystemsToCreate = 1; $fs.FreeMediaBlocks = 0; $fs.VolumeName = 'TC554'; $fs.Root.AddTree($src, $false)
    [Res554]::SaveStream($fs.CreateResultImage().ImageStream, $arc['iso'])
    if (Test-Path -LiteralPath $RarFixture) { [IO.File]::Copy($RarFixture, $arc['rar']) }
    $kinds = @($arc.Keys | Where-Object { [IO.File]::Exists($arc[$_]) })
    Out ('archives: {0} ({1:N0} s)' -f ($kinds -join ' '), $t.Elapsed.TotalSeconds)

    if (-not (Test-Path ($RKey + '\Packers & Unpackers')) -and -not (Test-Path ($RKey + '\Configuration\Packers & Unpackers'))) { $id = Start-Tc $StartDir; Stop-Tc $id; $id = 0 }
    $set7 = Set-7zPath; if (-not (Add-CwdUnpacker)) { throw 'no list of unpackers in the registry' }
    $id = Start-Tc $StartDir

    foreach ($k in $kinds) {
        if (-not ((Want "U-$k") -or (Want "N-$k"))) { continue }
        try {
            $like = ''; $not = ''; if ($k -eq '7zext') { $like = '*7-Zip*'; $not = '*Plugin*' }; if ($k -eq 'rar') { $like = '7-Zip*Plugin*' }; if ($k -eq 'cwd') { $like = 'Cwd554*' }
            $dir = "$Root\arc\$k"; $u = "$Root\out\$k-u"; $n = "$Root\out\$k-n"; NewDir $u; NewDir $n
            Set-Mark $arc[$k] ''
            $m = Unpack $id $dir $n $like $not
            Judge "N-$k" $n '' $m
            Set-Mark $arc[$k] $Mark
            $m = Unpack $id $dir $u $like $not
            $fu = @(Facts-Of $u); $fn = @(Facts-Of $n)
            if ($k -eq 'gz') { $fu = @($fu -replace '\|20[^|]*', ''); $fn = @($fn -replace '\|20[^|]*', '') }   # its file has the time of the unpack
            $same = (($fu -join "`n") -ceq ($fn -join "`n"))
            $ro = @(Files-Of $u | Where-Object { [IO.File]::GetAttributes($_) -band 1 }).Count
            Judge "U-$k" $u $Mark $m 1 ('; read-only {0}; content, attributes, times as without the mark {1}{2}' -f $ro, $same, $(if ($same) { '' } else { ' [' + ($fu -join ' ') + '] / [' + ($fn -join ' ') + ']' })) $same
        }
        catch { Row "U-$k" 'ERROR' 'FAIL' ($_.Exception.Message + ' @ ' + $_.ScriptStackTrace); [void](Serve $id 5 @(2, 1)) }
    }
    Set-Mark $arc['zip'] $Mark; Set-Mark $arc['7zext'] $Mark
    if (Want 'OVER-zip') {
        $o = "$Root\out\over"; NewDir $o; WriteFile "$o\doc554.txt" 'OLD'
        $m = Unpack $id "$Root\arc\zip" $o
        Judge 'OVER-zip' $o $Mark $m 3 ('; doc554.txt = ' + [IO.File]::ReadAllText("$o\doc554.txt")) ([IO.File]::ReadAllText("$o\doc554.txt") -ceq 'DOC554')
    }
    if (Want 'OVER-cwd') {
        $o = "$Root\out\overcwd"; NewDir $o; WriteFile "$o\doc554.txt" 'OLD'; Set-Mark $arc['cwd'] $Mark
        $m = Unpack $id "$Root\arc\cwd" $o 'Cwd554*'; $asked = ($m -match '&?Yes'); $left = @([IO.Directory]::GetDirectories($o) | ForEach-Object { [IO.Path]::GetFileName($_) }) -join ','
        Judge 'OVER-cwd' $o $Mark $m 3 ('; doc554.txt = ' + [IO.File]::ReadAllText("$o\doc554.txt") + "; asked $asked; folders $left") (([IO.File]::ReadAllText("$o\doc554.txt") -ceq 'DOC554') -and -not $asked -and $left -eq 'sub')
    }
    if (Want 'ERR-cwd') {
        $o = "$Root\out\err"; NewDir $o; WriteFile "$o\doc554.txt" 'OLD'
        Set-Mark $arc['cwd'] $Mark; $m = Unpack $id "$Root\arc\cwd" $o 'Err554*'; $asked = ($m -match '&?Yes'); $err = $m -match 'has returned an error'
        $left = @([IO.Directory]::GetDirectories($o) | ForEach-Object { [IO.Path]::GetFileName($_) }) -join ','
        Judge 'ERR-cwd' $o $Mark $m 3 ('; doc554.txt = ' + [IO.File]::ReadAllText("$o\doc554.txt") + "; error $err; asked $asked; folders $left") (([IO.File]::ReadAllText("$o\doc554.txt") -ceq 'DOC554') -and -not $asked -and $err -and $left -eq 'sub')
    }
    foreach ($x in $Cmd555) {
        foreach ($t5 in 'empty', 'same', 'other', 'plain', 'old') {
            if (-not (Want "X-$($x[0])-$t5")) { continue }
            if (-not $x[1] -or ($x[1] -notlike '$*' -and -not [IO.File]::Exists($x[1]))) { Row "X-$($x[0])-$t5" 'SKIP' 'NOT DRIVEN' 'the program is not on this computer'; continue }
            if ($Extra555 -contains $x[0] -and 'other', 'old' -contains $t5) { continue }
            try { if ($Extra555 -contains $x[0]) { Case555x $id $x $t5 } else { Case555 $id $x $t5 } } catch { Row "X-$($x[0])-$t5" 'ERROR' 'FAIL' ($_.Exception.Message + ' @ ' + $_.ScriptStackTrace); [void](Serve $id 5 @(2, 1)) }
        }
    }
    # name, unpacker, not this unpacker, characters of the target, the archive's folder ('' = the target itself, the field left empty)
    foreach ($l in @(@('LONG-7zext', '*7-Zip*', '*Plugin*', 250, "$Root\arc\7zext"), @('LONG-cwd', 'Cwd554*', '', 250, "$Root\arc\cwd"), @('LONG-7zv250', 'X555 7zvfull .*', '', 250, "$Root\arc\cwd"),
            @('LONG-7zv258', 'X555 7zvfull .*', '', 258, "$Root\arc\cwd"), @('LONG-7zvf', 'X555 7zv .*', '', 257, ''), @('LONG-7zvs', 'X555 7zvsub .*', '', 257, ''))) {
        $c = $l[0]; if (-not $Long -or -not (Want $c)) { continue }
        # made below a short folder, which then gets its long name; back for the reading
        if (Test-Path -LiteralPath $Long) { throw ('it exists: ' + $Long) }
        Set-Mark $arc['cwd'] $Mark; Set-Mark $arc['7zext'] $Mark
        $name = 'n' * ($l[3] - $Long.Length - 11); NewDir "$Long\r\target123"; if (-not $l[4]) { [IO.File]::Copy($arc['cwd'], "$Long\r\target123\a.cwd") }
        [IO.Directory]::Move("$Long\r", "$Long\$name"); $o = "$Long\$name\target123"
        $m = Unpack $id $(if ($l[4]) { $l[4] } else { $o }) $(if ($l[4]) { $o } else { '' }) $l[1] $l[2]
        [void](Do-ChangeDir $id $StartDir); [IO.Directory]::Move("$Long\$name", "$Long\r")
        if (-not $l[4]) { [IO.File]::Delete("$Long\r\target123\a.cwd") }
        if ($c -eq 'LONG-cwd') { $n = @(Files-Of "$Long\r\target123").Count; Row $c 'RUN' (V (($n -eq 0) -and ($m -match 'too long'))) "files $n; target of $($o.Length) characters; windows: $(Tail $m 120)" }
        else { Judge $c "$Long\r\target123" $Mark $m 3 "; target of $($o.Length) characters" }
        & cmd.exe /c "attrib -r `"$Long\*`" /s & rd /s /q `"$Long`"" | Out-Null
    }
    if (Want 'ZONE1-zip') {
        $o = "$Root\out\zone1"; NewDir $o; Set-Mark $arc['zip'] $Mark1
        $m = Unpack $id "$Root\arc\zip" $o; Judge 'ZONE1-zip' $o $Mark1 $m 3; Set-Mark $arc['zip'] $Mark
    }
    if (Want 'NEST-zip') {
        NewDir "$Root\arc\outer"; Push-Location "$Root\arc\zip"; & $SevenZip a -tzip "$Root\arc\outer\o.zip" 'a.zip' | Out-Null; Pop-Location
        Set-Mark "$Root\arc\outer\o.zip" $Mark; NewDir "$Root\out\n1"; NewDir "$Root\out\n2"
        $m = Unpack $id "$Root\arc\outer" "$Root\out\n1"; $m += '; ' + (Unpack $id "$Root\out\n1" "$Root\out\n2"); Judge 'NEST-zip' "$Root\out\n2" $Mark $m 3
    }
    if (Want 'PERF-zip') {
        $d = "$Root\many"; NewDir $d; NewDir "$Root\arc\many"; for ($i = 0; $i -lt 2000; $i++) { [IO.File]::WriteAllText("$d\f$i.txt", "file $i") }
        Push-Location $d; & $SevenZip a -tzip -mx1 "$Root\arc\many\m.zip" '*' | Out-Null; Pop-Location
        $ms = @{}
        foreach ($round in 1, 2) { foreach ($w in 'n', 'u') {
            Set-Mark "$Root\arc\many\m.zip" $(if ($w -eq 'u') { $Mark } else { '' }); $o = "$Root\out\many-$w$round"; NewDir $o
            $m = Unpack $id "$Root\arc\many" $o; $x = $script:OpTime.ElapsedMilliseconds; if (-not $ms[$w] -or $x -lt $ms[$w]) { $ms[$w] = $x }
        } }
        $c = Marked-Count "$Root\out\many-u2" $Mark; $c0 = @(Files-Of "$Root\out\many-n2").Count
        Row 'PERF-zip' 'RUN' (V (($c -eq 2000) -and ($c0 -eq 2000) -and ($ms['u'] - $ms['n'] -le 2000))) ('2,000 files, the better of two: without a mark {0} ms, with {1} ms; marked {2}; windows: {3}' -f $ms['n'], $ms['u'], $c, $m)
    }
    if ($NoAds -and (Want 'NOADS-zip')) {
        $o = "$NoAds\tc554out"; [void][IO.Directory]::CreateDirectory($o)
        $m = Unpack $id "$Root\arc\zip" $o; $names = @(Files-Of $o | ForEach-Object { [IO.Path]::GetFileName($_) })
        Row 'NOADS-zip' 'RUN' (V (($names.Count -eq 3) -and ($m -eq 'no window'))) ('files {0}: {1}; windows: {2}' -f $names.Count, ($names -join ','), (Tail $m 160))
        & cmd.exe /c "attrib -r `"$o\*`" /s & rd /s /q `"$o`"" | Out-Null
    }
    if (Want 'F5-zip') {
        $o = "$Root\out\f5"; NewDir $o
        [void](Do-ChangeDir $id $arc['zip']); [void](Serve $id 10)
        Post-Cmd (Get-Main $id) 842; Start-Sleep -Milliseconds 400
        $dlg = Open-ByCmd $id 727 15
        if ($dlg -eq [IntPtr]::Zero) { throw 'F5 opened no window' }
        [void][Drv098f]::SetText((Find-Ctl $dlg 210), $o, 5000); Click-Ok $dlg
        Start-Sleep -Milliseconds 300; $m = Settle $id; Judge 'F5-zip' $o $Mark $m 3
    }
    if (Want 'VIEW-zip') { View-Row $id 'VIEW-zip' $arc['zip'] }
    if ((Want 'VIEW-7zext') -and $set7) { View-Row $id 'VIEW-7zext' $arc['7zext'] }
    [void](Do-ChangeDir $id $StartDir)
}
catch { Row 'PROBE' 'ERROR' 'FAIL' ($_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
finally {
    if ($id) { $fatal = Fatal-Win $id; End-Row 'LIFE' $id $fatal $before }
    foreach ($p in @($Started)) { if (Test-Alive $p) { Stop-Process -Id $p -Force } }
    Start-Sleep -Milliseconds 400
    $restored = Restore-Reg $backup $existed
    if ($restored -and (Test-Path -LiteralPath $backup)) { Remove-Item -LiteralPath $backup -Force }
    if ([IO.Directory]::Exists($Root)) { & cmd.exe /c "attrib -r `"$Root\*`" /s & rd /s /q `"$Root`"" | Out-Null }
    $np = @($script:Rows | Where-Object { $_.Verdict -eq 'PASS' }).Count; $nf = @($script:Rows | Where-Object { $_.Verdict -eq 'FAIL' }).Count
    Out ''
    Out ('Rows: PASS {0}, FAIL {1}; {2:N0} s; fixture removed: {3}; registry restored+identical: {4}' -f $np, $nf, $t.Elapsed.TotalSeconds, (-not [IO.Directory]::Exists($Root)), $restored)
    if ($OutFile) { [IO.File]::WriteAllLines($OutFile, [string[]]$script:Lines, (New-Object Text.ASCIIEncoding)) }
}
exit $nf

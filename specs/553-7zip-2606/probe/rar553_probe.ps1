<#
.SYNOPSIS
    Feature 553 probe: RAR archives through the product with the 7-Zip engine under test.

.DESCRIPTION
    The driver of 204's probe (unpack_dir_probe.ps1), its cases replaced. The unpacked tree is compared
    byte by byte with what 7z.exe unpacks (links left out: the plug-in never makes them).
      rar-ppmd    F5 out of a RAR 1.5-4 archive packed with PPMd (one file, 176 KB packed)
      rar-links   Alt+F9 of a RAR 1.5-4 archive with a link: the files unpacked, the link reported
      rar5-parts  Alt+F9 of a RAR5 archive of eight parts
      rar5-bad    Alt+F9 of a damaged RAR5 archive: an error is shown, no damaged file stays unless kept
    MUST run through tools\run_on_hidden_desktop.ps1. Registry exported, restored and verified.
#>
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$Exe,
    [string]$Label,
    [string]$OutFile,
    [string[]]$Only,
    [string]$SevenZip = 'C:\Program Files\7-Zip\7z.exe'
)
$ErrorActionPreference = 'Stop'
$Exe = (Resolve-Path -LiteralPath $Exe).Path
if ($Only) { $Only = @($Only | ForEach-Object { $_ -split ',' } | ForEach-Object { $_.Trim() }) }
function Want([string]$n) { return (-not $Only) -or (@($Only | Where-Object { $n -like ($_ + '*') }).Count -gt 0) }
$others = @(Get-Process tandemcommander -ErrorAction SilentlyContinue | Where-Object { $_.Path -ine $Exe })
if ($others.Count) { Write-Output ('NOT RUN: another tandemcommander.exe is running: ' + (($others | ForEach-Object { $_.Path }) -join '; ')); exit 3 }

. (Join-Path $PSScriptRoot '..\..\098-long-path-overruns\probe\fix_probe_lib.ps1')
$Root = $TempRoot + '\tc553_rar'
$StartDir = $Root + '\start'
$OutDir = $Root + '\out'
$DavBack = $Root + '\dav'
$DavLog = $Root + '\davnorm.log'
$Nfd = 'cafe' + [char]0x0301 + '.txt'     # how a macOS server stores the name
$Nfc = 'Caf' + [char]0xE9 + '.txt'        # what the user types: another spelling (and case)
$ConfKey = 'HKCU:\Software\Tandem Commander\Settings\Configuration\Confirmation'
$script:Links = New-Object System.Collections.ArrayList
$script:Subst = $null
$script:Dav = $null

function Cmd([string]$c) {
    $old = $ErrorActionPreference; $ErrorActionPreference = 'Continue'
    $o = & cmd.exe /c $c 2>&1; $rc = $LASTEXITCODE; $ErrorActionPreference = $old
    return [pscustomobject]@{ Rc = $rc; Text = (($o | ForEach-Object { "$_" }) -join ' ') }
}
function Put([string]$p, [string]$text) { [IO.File]::WriteAllText($LP + $p, $text, (New-Object Text.ASCIIEncoding)) }
# "name=content; ..." of a folder (names escaped), the file contents read on disk
function Snap([string]$Dir) {
    if (-not [IO.Directory]::Exists($LP + $Dir)) { return '(gone)' }
    $n = @()
    foreach ($e in [IO.Directory]::GetFileSystemEntries($LP + $Dir)) {
        $name = [IO.Path]::GetFileName($e)
        if ([IO.File]::Exists($e)) { $n += ((Esc $name) + '=' + [IO.File]::ReadAllText($e)) } else { $n += ((Esc $name) + '/') }
    }
    return (($n | Sort-Object) -join '; ')
}
function Holders([string]$Dir, [string]$Text) {
    if (-not [IO.Directory]::Exists($LP + $Dir)) { return @() }
    return @([IO.Directory]::GetFiles($LP + $Dir) | Where-Object { [IO.File]::ReadAllText($_) -ceq $Text } | ForEach-Object { [IO.Path]::GetFileName($_) })
}
function Read-Shared([string]$p) {   # the server keeps its log open for writing
    if (-not [IO.File]::Exists($p)) { return @() }
    $fs = New-Object IO.FileStream($p, [IO.FileMode]::Open, [IO.FileAccess]::Read, [IO.FileShare]::ReadWrite)
    try { $sr = New-Object IO.StreamReader($fs); return @(($sr.ReadToEnd() -split "`r?`n") | Where-Object { $_ -ne '' }) } finally { $fs.Dispose() }
}
function Dav-Lines([int]$From) {
    $all = @(Read-Shared $DavLog)
    if ($all.Count -le $From) { return @() }
    return @($all[$From..($all.Count - 1)] | Where-Object { $_ -match ' (MOVE|DELETE|PUT|COPY) ' })
}
function Dav-Count { return @(Read-Shared $DavLog).Count }
function Set-Overwrite([int]$v) {
    if (-not (Test-Path $ConfKey)) { [void](New-Item -Path $ConfKey -Force) }
    Set-ItemProperty -Path $ConfKey -Name 'File Overwrite' -Value $v -Type DWord
}

# serves the instance until idle: records every window; Yes / OK; Skip on an error dialog;
# Cancel on a Quick Rename dialog that comes back (the program re-opens it after a failure)
function Serve103([int]$Id, [double]$Seconds = 60, $Ignore = @()) {
    $r = [pscustomobject]@{ Messages = New-Object System.Collections.ArrayList; Fatal = $null; TimedOut = $false }
    $seen = @{}; $idleSince = $null
    $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($true) {
        if ($sw.Elapsed.TotalSeconds -gt $Seconds) { $r.TimedOut = $true; break }
        if (-not (Test-Alive $Id)) { break }
        $wins = @(Get-Tops $Id | Where-Object { [Drv098f]::Cls($_) -ne $MainClass -and $Ignore -notcontains $_ })
        if (-not $wins.Count) {
            if ($null -eq $idleSince) { $idleSince = $sw.Elapsed.TotalSeconds }
            if ($sw.Elapsed.TotalSeconds - $idleSince -gt 2.0) { break }
            Start-Sleep -Milliseconds 100; continue
        }
        $idleSince = $null
        foreach ($h in $wins) {
            if (-not [Drv098f]::IsWindow($h)) { continue }
            $d = WinDesc $h
            if ($d -match $FatalRx) { $r.Fatal = $d; return $r }
            if (-not [Drv098f]::IsWindowEnabled($h)) { continue }
            $key = $h.ToInt64()
            if (-not $seen.ContainsKey($key)) { $seen[$key] = $sw.Elapsed.TotalSeconds; continue }
            $btn = Buttons $h
            $ids = @($btn | ForEach-Object { [Drv098f]::GetDlgCtrlID($_) })
            if (($ids.Count -eq 1 -and $ids[0] -eq 2) -or ($ids.Count -eq 0)) { continue }   # progress
            if ($sw.Elapsed.TotalSeconds - [double]$seen[$key] -lt 0.6) { continue }
            $seen.Remove($key)
            if (@('Quick Rename', 'Rename File') -contains [Drv098f]::Txt($h)) { [void]$r.Messages.Add([Drv098f]::Txt($h) + ' dialog re-opened (cancelled)'); Close-Win $h; Start-Sleep -Milliseconds 400; continue }
            [void]$r.Messages.Add($d)
            $pick = $null
            foreach ($want in $script:Answers) { if (-not $pick) { $pick = $btn | Where-Object { [Drv098f]::GetDlgCtrlID($_) -eq $want } | Select-Object -First 1 } }
            if ($pick) { Click $pick } else { Close-Win $h }
            Start-Sleep -Milliseconds 500
        }
        Start-Sleep -Milliseconds 150
    }
    return $r
}
function Short([string]$s) {
    $s = $s -replace '\[Button id=\d+\] [^|]*(\||$)', ''
    $s = $s -replace '\[Static id=-?\d+\] ', ''
    if ($s.Length -gt 230) { $s = $s.Substring(0, 230) + '...' }
    return $s.Trim()
}

# one case: $Setup returns @{ Left; Right; Focus; Cmd; Text; Check } (Check: scriptblock -> @{ Ok; Lost; Facts })
function Run-Case([string]$Case, [scriptblock]$Setup) {
    $script:Answers = @(6, 1, 173)
    $before = Reports; $id = 0; $fatal = $null
    try {
        $c = & $Setup
        if ($c.Answers) { $script:Answers = $c.Answers }
        if ($c.Skip) { Row $Case 'RUN' 'NOT DRIVEN' $c.Skip; return }
        $davFrom = Dav-Count
        Set-Overwrite $(if ($c.Silent) { 0 } else { 1 })   # the program writes its configuration back at exit
        $script:StartDirSave = $StartDir
        $StartDir = $c.Right
        $id = Start-Tc $c.Left
        $StartDir = $script:StartDirSave
        if ($c.FocusLast) {   # a folder: Change Directory would enter it - focus the last item instead
            $held = Do-ChangeDir $id $c.Left
            Key $id 0x24; if ($c.FocusFirst) { Key $id 0x28 } else { Key $id 0x23 }   # Change Directory to the archive itself would enter it
        }
        else { $held = Do-ChangeDir $id $c.Focus }
        Start-Sleep -Milliseconds 500
        $viewer = [IntPtr]::Zero
        if ($c.Viewer) {   # PictView: F3 opens the image, CMD_IMG_RENAME (185) its Rename File dialog
            $viewer = Open-ByCmd $id 742 20
            if ($viewer -eq [IntPtr]::Zero -or [Drv098f]::Cls($viewer) -eq '#32770') { throw 'PictView did not open the image' }
            Start-Sleep -Milliseconds 1500
            $known = Get-Tops $id
            Post-Cmd $viewer 185
            $dlg = Wait-NewWin $id $known 10
            if ($dlg -eq [IntPtr]::Zero) { throw 'PictView opened no Rename File dialog' }
            $fld = Find-Ctl $dlg 2172
        }
        else {
            $dlg = Open-ByCmd $id $c.Cmd 15
            if ($dlg -eq [IntPtr]::Zero) { throw ('command ' + $c.Cmd + ' opened no window') }
            $fld = Find-Ctl $dlg 210
        }
        if ($fld -eq [IntPtr]::Zero) { throw 'the name field was not found' }
        $was = [Drv098f]::GetText($fld, 5000)
        [void][Drv098f]::SetText($fld, $c.Text, 5000)
        Click-Ok $dlg
        Start-Sleep -Milliseconds 800
        $r = Serve103 $id 90 @($viewer)
        $fatal = $r.Fatal; if (-not $fatal) { $fatal = Fatal-Win $id }
        if ($viewer -ne [IntPtr]::Zero -and [Drv098f]::IsWindow($viewer)) {
            [void][Drv098f]::PostMessageW($viewer, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero)
            $sw = [Diagnostics.Stopwatch]::StartNew(); while ($sw.Elapsed.TotalSeconds -lt 8 -and [Drv098f]::IsWindow($viewer)) { Start-Sleep -Milliseconds 100 }
            $r2 = Serve103 $id 15
            foreach ($m in $r2.Messages) { [void]$r.Messages.Add('after closing the viewer: ' + $m) }
        }
        Start-Sleep -Milliseconds 500
        $d = $c.Dir
        $res = & $c.Check
        $msgs = (@($r.Messages | ForEach-Object { Short $_ }) -join ' || ')
        $dav = @(Dav-Lines $davFrom | ForEach-Object { ($_ -replace '^\S+ ', '') })
        $shown = $(if ($msgs) { $msgs } else { 'nothing' })
        $as103 = ($shown -match $c.Asked) -and (-not $c.NotAsked -or $shown -notmatch $c.NotAsked)
        $ok = (-not $fatal) -and (-not $r.TimedOut) -and $res.Ok -and $as103
        $verdict = V $ok
        Row $Case 'RUN' $verdict ("lost={0}; windows as expected: $as103; focus held {1}; field was '{2}', set '{3}'; on disk: {4}; asked: {5}{6}{7}{8}" -f $res.Lost, $held, (Tail $was 40), (Tail $c.Text 40), $res.Facts, $(if ($msgs) { $msgs } else { 'nothing' }), $(if ($dav.Count) { '; server: ' + ($dav -join ' / ') } else { '' }), $(if ($r.TimedOut) { '; TIMED OUT' } else { '' }), $(if ($fatal) { '; FATAL ' + $fatal } else { '' }))
    }
    catch { Row $Case 'ERROR' 'FAIL' $_.Exception.Message }
    finally {
        $StartDir = $script:StartDirSave
        if ($id) { End-Row $Case $id $fatal $before }
    }
}

# ---- fixtures and checks -----------------------------------------------------------
function New-Case([string]$Case) { $d = $Root + '\' + $Case; NewDir $d; return $d }
function Dav-Case([string]$Case) { $d = $DavBack + '\' + $Case; NewDir $d; return $d }
function Res([bool]$Ok, [bool]$Lost, [string]$Facts) { return [pscustomobject]@{ Ok = $Ok; Lost = $Lost; Facts = $Facts } }

$Cases = [ordered]@{}
$FixA = (Resolve-Path (Join-Path $PSScriptRoot 'fixtures')).Path
$FixB = (Resolve-Path (Join-Path $PSScriptRoot '..\..\084-archiver-cleanup\probe\fixtures\rar')).Path
function Tree([string]$Dir) {   # "relative name|SHA-256", links left out
    $n = @()
    foreach ($f in @(Get-ChildItem -LiteralPath $Dir -Recurse -Force | Where-Object { -not $_.PSIsContainer -and -not $_.LinkType })) {
        $n += ((Esc $f.FullName.Substring($Dir.Length + 1)) + '|' + [BitConverter]::ToString([Security.Cryptography.SHA256]::Create().ComputeHash([IO.File]::ReadAllBytes($f.FullName))).Replace('-', ''))
    }
    return @($n | Sort-Object)
}
function Rar-Case([string]$Case, [string]$From, [string]$Mask, [string]$First, [string]$Asked, [bool]$Inside) {
    $d = New-Case $Case; NewDir "$d\src"; NewDir "$d\tgt"; NewDir "$d\ref"
    foreach ($f in @(Get-ChildItem -LiteralPath $From -Filter $Mask)) { [IO.File]::Copy($f.FullName, "$d\src\" + $f.Name) }
    & $SevenZip x -y -bse0 "-o$d\ref" "$d\src\$First" | Out-Null
    $c = @{ Asked = $Asked; NotAsked = 'Overwrite'; Dir = $d; Left = "$d\src"; Right = "$d\tgt"; FocusLast = $true; FocusFirst = $true; Cmd = 851; Text = "$d\tgt\"
       Check = {
           # without administrator rights 7z.exe writes the link "testlink" as a plain file
           $ref = @(Tree "$d\ref" | Where-Object { $_ -notmatch '^testlink\|' }); $got = @(Tree "$d\tgt")
           $links = @(Get-ChildItem -LiteralPath "$d\tgt" -Recurse -Force | Where-Object { $_.LinkType }).Count
           # Alt+F9 may unpack into a folder named like the archive: compare without it
           $strip = { param($t) @($t | ForEach-Object { ($_ -replace '^[^\\|]*\\', '') } | Sort-Object) }
           $same = (($ref -join ';') -ceq ($got -join ';')) -or (($ref -join ';') -ceq ((& $strip $got) -join ';'))
           Res ($same -and $ref.Count -gt 0 -and $links -eq 0) $false ('files ' + $got.Count + ' of ' + $ref.Count + ', identical ' + $same + ', links made ' + $links) } }
    if ($Inside) { $c.Left = "$d\src\$First"; $c.FocusFirst = $false; $c.Cmd = 727 }
    return $c
}
$Cases['rar-ppmd'] = { Rar-Case 'rar-ppmd' $FixA '*ppmd_lzss*.rar' 'test_read_format_rar_ppmd_lzss_conversion.rar' '^nothing$' $true }
$Cases['rar-links'] = { Rar-Case 'rar-links' $FixA '*compress_best.rar' 'test_read_format_rar_compress_best.rar' 'link' $false }
$Cases['rar5-parts'] = { Rar-Case 'rar5-parts' $FixB '*rar5_multiarchive.part*.rar' 'test_read_format_rar5_multiarchive.part01.rar' '^nothing$' $false }
$Cases['rar5-bad'] = {
    $c = Rar-Case 'rar5-bad' $FixB 'damaged_rar5.rar' 'damaged_rar5.rar' '.' $false
    $c.Check = { $n = @(Tree "$d\tgt").Count; Res ($n -eq 0) $false ("files left: $n") }
    $c
}

# ---- main --------------------------------------------------------------------------
$backup = Join-Path $env:TEMP 'tc553_rar_backup.reg'
$existed = Backup-Reg $backup
$restored = $false; $nf = 0
try {
    if ([IO.Directory]::Exists($LP + $Root)) { [IO.Directory]::Delete($LP + $Root, $true) }
    NewDir $StartDir; NewDir $OutDir; NewDir $DavBack
    Set-Config
    # RAR as a new installation registers it (7zip.cpp Connect): this machine may read RAR with another program
    $pk = 'HKCU:\Software\Tandem Commander\Settings\Packers & Unpackers'
    $as = @(Get-ChildItem -LiteralPath "$pk\Archive Association")
    $z7 = $as | Where-Object { $_.GetValue('Extension List') -eq '7z' } | Select-Object -First 1
    $rr = $as | Where-Object { $_.GetValue('Extension List') -match '(^|;)rar(;|$)' } | Select-Object -First 1
    $un = @(Get-ChildItem -LiteralPath "$pk\Custom Unpackers") | Where-Object { $_.GetValue('Title') -eq '7-Zip (Plugin)' } | Select-Object -First 1
    if (-not $z7 -or -not $rr -or -not $un) { throw 'the configuration has no 7z / rar association or no 7-Zip (Plugin) unpacker' }
    Set-ItemProperty -LiteralPath $rr.PSPath -Name 'Unpacker Index' -Value $z7.GetValue('Unpacker Index') -Type DWord
    Set-ItemProperty -LiteralPath $un.PSPath -Name 'Ext' -Value '*.7z;*.rar'
    Set-Overwrite 1
    Out ("rar553_probe (feature 553) {0}" -f $Label)
    Out ("Program : {0}" -f $Exe)
    Out ("Date    : {0}; ACP {1}; registry key existed {2}" -f (Get-Date -Format 'yyyy-MM-dd HH:mm'), [Drv098f]::GetACP(), $existed)
    Out ''
    foreach ($k in @($Cases.Keys)) { if (Want $k) { Run-Case $k $Cases[$k] } }
}
catch { Out ('PROBE ERROR: ' + $_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
finally {
    foreach ($p in @($Started)) { if (Test-Alive $p) { Stop-Process -Id $p -Force } }
    Start-Sleep -Milliseconds 600
    if ($script:Subst) { [void](Cmd ("subst {0} /d" -f $script:Subst)) }
    foreach ($l in @($script:Links)) { if ([IO.Directory]::Exists($l)) { [void](Cmd ("rmdir `"{0}`"" -f $l)) } }
    if ($script:Dav -and -not $script:Dav.HasExited) { Stop-Process -Id $script:Dav.Id -Force; Start-Sleep -Milliseconds 500 }
    $restored = Restore-Reg $backup $existed
    if ($restored -and (Test-Path -LiteralPath $backup)) { Remove-Item -LiteralPath $backup -Force }
    try { if ([IO.Directory]::Exists($LP + $Root)) { [IO.Directory]::Delete($LP + $Root, $true) } } catch { Out ("Fixture: could not delete $Root : " + $_.Exception.Message) }
    $leftover = @($Started | Where-Object { Test-Alive $_ })
    $np = @($script:Rows | Where-Object { $_.Verdict -eq 'PASS' }).Count
    $nf = @($script:Rows | Where-Object { $_.Verdict -eq 'FAIL' }).Count
    $nn = @($script:Rows | Where-Object { $_.Verdict -eq 'NOT DRIVEN' }).Count
    Out ''
    Out ("Rows: PASS {0}, FAIL {1}, NOT DRIVEN {2}. Left running: {3}; fixture removed: {4}; subst removed: {5}; registry restored+identical: {6}" -f $np, $nf, $nn, $leftover.Count, (-not [IO.Directory]::Exists($LP + $Root)), (-not $script:Subst -or -not (Test-Path ($script:Subst + '\'))), $restored)
    if ($OutFile) { [IO.File]::WriteAllLines($OutFile, [string[]]$script:Lines, (New-Object Text.ASCIIEncoding)) }
}
exit $nf


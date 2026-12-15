<#
.SYNOPSIS
    Feature 500: HFS+ hard links of a disc image (TN1150, "Hard Links"). A file hard link is a file record
    of type 'hlnk' / creator 'hfs+' with empty forks; its data is the file "iNode<n>" in the metadata folder
    "<4 x U+0000>HFS+ Private Data" of the root. Before, the ISO plug-in extracted every link as an empty
    file and listed the iNode<n> files at the root of "HFS (...)"; a directory hard link ('fdrp' / 'MACS')
    extracted as an empty file too.

.DESCRIPTION
    Seed hfs.iso by mkimg500.sh in WSL Ubuntu (xorriso -hfsplus, no Rock Ridge / Joliet, volume id TC500;
    the ISO 9660 part holds only top.txt): a/link1.txt (empty), b/link2.txt (empty), b/plain.txt (P),
    c/dlink (empty), pd/iNode101 (LINKED), pdd/dir_7/in.txt (IN), top.txt (TOP). Copies by img500.py:
      hfs_link.iso     pd renamed the metadata folder; link1.txt and link2.txt hard links to iNode101
      hfs_nolink.iso   as hfs_link.iso, but link1.txt links to iNode103 (not there: damaged)
      hfs_dirlink.iso  as hfs_link.iso, and pdd renamed ".HFS+ Private Directory Data<CR>", c/dlink a
                       directory hard link to dir_7 as macOS writes it (kHFSHasLinkChainMask, a 464-byte
                       alias record in the resource fork; review 1)
    Unpack rows: the left panel shows <row>\src, Home, End focuses the image, Alt+F9 (851), the target
    field (210) set to <row>\tgt, "Delete archive after unpacking" (6210) checked, OK. Boxes answered
    with OK / Yes. A known "Cannot read sector #00000020." box of xorriso hybrids is not counted.
      H-SEED     (control) hfs.iso: every file as it is (the links are plain empty files there), no box,
                 the image DELETED
      H-LINK     hfs_link.iso: a/link1.txt and b/link2.txt = LINKED, no iNode101 anywhere, no box, the
                 image DELETED. Before 500: both links empty, iNode101 at the HFS+ root
      H-NOLINK   hfs_nolink.iso: link1.txt left out (its data is not in the image), link2.txt = LINKED,
                 no box, the image KEPT (the listing is incomplete). Before 500: both empty, image deleted
      H-DIRLINK  hfs_dirlink.iso: the directory hard link c/dlink is not extracted as an empty file, the
                 directory data folder's dir_7/in.txt still extracted, no box, the image KEPT (the link
                 is not resolved: the listing is incomplete). Before 500: feature 339's "only in its
                 resource fork" box for c/dlink (the first image of this probe, without the flag and
                 the alias record, extracted c/dlink empty and deleted the image)
    Names are compared without case (the ISO 9660 part is upper case). Every row also fails on a program
    exit, a bug report, a fatal window, or a main window that does not answer within 30 s (End-Row).
    Without WSL Ubuntu every row is NOT DRIVEN.
    MUST run through tools\run_on_hidden_desktop.ps1. Registry exported, restored and verified.
    Exit code = number of FAIL rows.

.NOTES
    Windows PowerShell 5.1; pure ASCII. Built on specs\349-uniso-hfs-folder-order\probe\iso349_probe.ps1.
#>
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$Exe,
    [string]$Label,
    [string]$OutFile,
    [string[]]$Only,
    [string]$Lib,
    [switch]$Before
)
$ErrorActionPreference = 'Stop'
$Exe = (Resolve-Path -LiteralPath $Exe).Path
if ($Only) { $Only = @($Only | ForEach-Object { $_ -split ',' } | ForEach-Object { $_.Trim() } | Where-Object { $_ }) }
function Want([string]$n) { return (-not $Only) -or (@($Only | Where-Object { $n -eq $_ }).Count -gt 0) }
$others = @(Get-Process tandemcommander -ErrorAction SilentlyContinue)
if ($others.Count) { Write-Output 'REFUSED: tandemcommander.exe already runs'; exit 99 }

$Here = Split-Path -Parent $MyInvocation.MyCommand.Path
if (-not $Lib) { $Lib = Join-Path $Here '..\..\098-long-path-overruns\probe\fix_probe_lib.ps1' }
. $Lib
$Root = $TempRoot + '\tc500'
$StartDir = $Root + '\start'
$KnownBox = 'Cannot read sector #00000020.'

function WslPath([string]$p) { return ('/mnt/' + $p.Substring(0, 1).ToLower() + $p.Substring(2).Replace('\', '/')) }
function Tgt-Files([string]$Tgt) {
    if (-not [IO.Directory]::Exists($LP + $Tgt)) { return @() }
    $base = ($LP + $Tgt + '\')
    return @([IO.Directory]::GetFiles($LP + $Tgt, '*', [IO.SearchOption]::AllDirectories) | ForEach-Object { $_.Substring($base.Length).Replace('\', '/') } | Sort-Object)
}
function Content([string]$Tgt, [string]$Rel) { try { return [IO.File]::ReadAllText($LP + $Tgt + '\' + $Rel.Replace('/', '\')) } catch { return '<none>' } }
function Find-Btn([IntPtr]$Dlg, [int]$CtlId) {
    return (@([Drv098f]::Kids($Dlg) | Where-Object { [Drv098f]::Cls($_) -eq 'Button' -and [Drv098f]::GetDlgCtrlID($_) -eq $CtlId }) | Select-Object -First 1)
}
function Set-Field([IntPtr]$Dlg, [int]$CtlId, [string]$Text) {
    $f = Find-Ctl $Dlg $CtlId
    if ($f -eq [IntPtr]::Zero) { throw "field $CtlId not found" }
    [void][Drv098f]::SetText($f, $Text, 5000)
    if ([Drv098f]::GetText($f, 5000) -cne $Text) { throw "field $CtlId did not take the text" }
}

# exactly the files of $Want (relative path -> content; compared without case) in tgt; @(ok, facts)
function Check-Files([string]$Tgt, $Want) {
    $files = @(Tgt-Files $Tgt)
    $low = @($files | ForEach-Object { $_.ToLowerInvariant() })
    $missing = @($Want.Keys | Where-Object { $low -notcontains $_.ToLowerInvariant() })
    $bad = @($Want.Keys | Where-Object { $low -contains $_.ToLowerInvariant() } | Where-Object {
            $k = $_.ToLowerInvariant(); $real = @($files | Where-Object { $_.ToLowerInvariant() -eq $k })[0]
            (Content $Tgt $real) -cne $Want[$_] })
    $ok = ($files.Count -eq $Want.Count -and $missing.Count -eq 0 -and $bad.Count -eq 0)
    $f = ('files {0}: {1}' -f $files.Count, ((@($files | ForEach-Object { (Esc $_) + '=' + (Content $Tgt $_) })) -join ', '))
    if ($missing.Count) { $f += ('; missing: ' + ((@($missing | ForEach-Object { Esc $_ })) -join ', ')) }
    if ($bad.Count) { $f += ('; wrong content: ' + ((@($bad | ForEach-Object { Esc $_ })) -join ', ')) }
    return @($ok, $f)
}

# Unpack (Alt+F9) of the whole image into tgt with "Delete archive after unpacking"; $Box = a regex every
# box but the known one must match ('' = no box), answered by its first button (OK / Skip); $Boxes = how
# many; $Kept = the image must stay
function Unpack-Row([string]$Case, [string]$Iso, $Want, [string]$Box, [int]$Boxes, [switch]$Kept) {
    if (-not (Want $Case)) { return }
    if (-not [IO.File]::Exists($Iso)) { Row $Case 'RUN' 'NOT DRIVEN' ('no image ' + $Iso); return }
    $d = $Root + '\' + $Case; $tgt = $d + '\tgt'; NewDir ($d + '\src'); NewDir $tgt
    $img = $d + '\src\' + [IO.Path]::GetFileName($Iso); [IO.File]::Copy($Iso, $LP + $img)
    $id = 0; $fatal = $null; $before = Reports
    try {
        if (-not $img.StartsWith($Root + '\') -or -not $tgt.StartsWith($Root + '\')) { throw ('path outside the fixture: ' + $tgt) }
        $id = Start-Tc ($d + '\src')
        Key $id 0x24; Key $id 0x23
        Start-Sleep -Milliseconds 500
        $dlg = Open-ByCmd $id 851 15
        if ($dlg -eq [IntPtr]::Zero) { throw 'Unpack (851) opened no window' }
        if ([Drv098f]::Txt($dlg) -ne 'Unpack') { throw ("851 opened '{0}', not the Unpack dialog" -f [Drv098f]::Txt($dlg)) }
        Start-Sleep -Milliseconds 400
        Set-Field $dlg 210 $tgt
        $btn = Find-Btn $dlg 6210
        if (-not $btn -or -not [Drv098f]::IsWindowEnabled($btn)) { throw 'the box "Delete archive after unpacking" (6210) is missing or disabled' }
        [void][Drv098f]::Send($btn, 0x00F1, 1, 0, 5000)   # BM_SETCHECK BST_CHECKED
        Click-Ok $dlg
        Start-Sleep -Milliseconds 800
        $r = Serve $id 90 @(1, 6, 173)   # OK, Yes, Skip (the Error dialog of feature 339)
        $msgs = Msgs $r
        $fatal = Fatal-Win $id
        End-Row $Case $id $fatal $before; $id = 0
        $c = Check-Files $tgt $Want
        $isKept = [IO.File]::Exists($LP + $img)
        $other = @($r.Messages | Where-Object { $_ -notmatch [regex]::Escape($KnownBox) })
        $n = $other.Count
        if ($Box) { $winOk = ($n -eq $Boxes) -and (@($other | Where-Object { $_ -notmatch $Box }).Count -eq 0) }
        else { $winOk = ($n -eq 0) }
        $ok = $c[0] -and (-not $fatal) -and $winOk -and ($isKept -eq [bool]$Kept)
        Row $Case 'RUN' (V $ok) ('{0}; files ok: {1}; image kept: {2} (want {3}); boxes as expected ({4}, {5} box(es)): {6}; fatal: {7}; windows: {8}' -f $c[1], $c[0], $isKept, [bool]$Kept, $(if ($Box) { '"' + $Box + '"' } else { 'none' }), $n, $winOk, (Tail ([string]$fatal) 200), (Tail $msgs 700))
    }
    catch { Row $Case 'ERROR' 'FAIL' ($_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
    finally { if ($id) { End-Row $Case $id $fatal $before } }
}

$backup = Join-Path $env:TEMP 'tc500_backup.reg'
$existed = Backup-Reg $backup
$restored = $false; $nf = 0
try {
    if ([IO.Directory]::Exists($LP + $Root)) { [IO.Directory]::Delete($LP + $Root, $true) }
    NewDir $StartDir
    Set-Config
    Out ("iso500_probe (feature 500) {0}" -f $Label)
    Out ("Program : {0}" -f $Exe)
    Out ("Date    : {0}; registry key existed {1}; expectations: {2}" -f (Get-Date -Format 'yyyy-MM-dd HH:mm'), $existed, $(if ($Before) { 'before 500' } else { 'after 500' }))
    Out ''

    $s = $Root + '\seeds'; NewDir $s
    $py = Join-Path $Here 'img500.py'
    $old = $ErrorActionPreference; $ErrorActionPreference = 'Continue'
    $mkOut = & wsl -d Ubuntu -- sh (WslPath (Join-Path $Here 'mkimg500.sh')) (WslPath $s) 2>&1
    $made = @()
    if ([IO.File]::Exists("$s\hfs.iso")) {
        $made += & python -I $py make "$s\hfs.iso" "$s\hfs_link.iso" 'private:pd' 'hlink:a/link1.txt:101' 'hlink:b/link2.txt:101' 2>&1
        $made += & python -I $py make "$s\hfs.iso" "$s\hfs_nolink.iso" 'private:pd' 'hlink:a/link1.txt:103' 'hlink:b/link2.txt:101' 2>&1
        $made += & python -I $py make "$s\hfs.iso" "$s\hfs_dirlink.iso" 'private:pd' 'hlink:a/link1.txt:101' 'hlink:b/link2.txt:101' 'dirprivate:pdd' 'dlink:c/dlink:7' 2>&1
    }
    $ErrorActionPreference = $old
    Out ("seeds: {0}" -f ((@([IO.Directory]::GetFiles($s, '*.*') | ForEach-Object { [IO.Path]::GetFileName($_) }) | Sort-Object) -join ','))
    foreach ($m in $made) { Out ('img500: ' + "$m") }
    if (-not [IO.File]::Exists("$s\hfs.iso")) { Out ('mkimg500.sh: ' + (($mkOut | ForEach-Object { "$_" }) -join ' ')) }
    Out ''

    $H = 'HFS (TC500)/'
    # the directory hard-link folder ".HFS+ Private Directory Data<CR>" as the listing names it (the CR made safe)
    $DD = '.HFS+ Private Directory Data_/'
    function Tree([hashtable]$Parts) {
        $t = [ordered]@{ 'ISO (TC500)/top.txt' = 'TOP'; ($H + 'top.txt') = 'TOP' }
        foreach ($k in ($Parts.Keys | Sort-Object)) { $t[$H + $k] = $Parts[$k] }
        return $t
    }
    $seed = Tree @{ 'a/link1.txt' = ''; 'b/link2.txt' = ''; 'b/plain.txt' = 'P'; 'c/dlink' = ''; 'pd/iNode101' = 'LINKED'; 'pdd/dir_7/in.txt' = 'IN' }
    Unpack-Row 'H-SEED' "$s\hfs.iso" $seed
    if ($Before) {
        # main before 500: the links empty, iNode101 at the HFS+ root (its folder is not listed)
        $link = Tree @{ 'a/link1.txt' = ''; 'b/link2.txt' = ''; 'b/plain.txt' = 'P'; 'c/dlink' = ''; 'iNode101' = 'LINKED'; 'pdd/dir_7/in.txt' = 'IN' }
        $nolink = $link
        # the directory link as macOS writes it (a 464-byte alias in its resource fork, review 1): feature
        # 339's "only in its resource fork" box, Skip, not written, the image kept
        $dirlink = Tree @{ 'a/link1.txt' = ''; 'b/link2.txt' = ''; 'b/plain.txt' = 'P'; 'iNode101' = 'LINKED'; ($DD + 'dir_7/in.txt') = 'IN' }
        Unpack-Row 'H-LINK' "$s\hfs_link.iso" $link
        Unpack-Row 'H-NOLINK' "$s\hfs_nolink.iso" $nolink
        Unpack-Row 'H-DIRLINK' "$s\hfs_dirlink.iso" $dirlink 'resource fork' 1 -Kept
    }
    else {
        $link = Tree @{ 'a/link1.txt' = 'LINKED'; 'b/link2.txt' = 'LINKED'; 'b/plain.txt' = 'P'; 'c/dlink' = ''; 'pdd/dir_7/in.txt' = 'IN' }
        $nolink = Tree @{ 'b/link2.txt' = 'LINKED'; 'b/plain.txt' = 'P'; 'c/dlink' = ''; 'pdd/dir_7/in.txt' = 'IN' }
        $dirlink = Tree @{ 'a/link1.txt' = 'LINKED'; 'b/link2.txt' = 'LINKED'; 'b/plain.txt' = 'P'; ($DD + 'dir_7/in.txt') = 'IN' }
        Unpack-Row 'H-LINK' "$s\hfs_link.iso" $link
        Unpack-Row 'H-NOLINK' "$s\hfs_nolink.iso" $nolink -Kept
        Unpack-Row 'H-DIRLINK' "$s\hfs_dirlink.iso" $dirlink -Kept
    }
}
catch { Out ('PROBE ERROR: ' + $_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
finally {
    foreach ($p in @($Started)) { if (Test-Alive $p) { Stop-Process -Id $p -Force } }
    Start-Sleep -Milliseconds 600
    $restored = Restore-Reg $backup $existed
    if ($restored -and (Test-Path -LiteralPath $backup)) { Remove-Item -LiteralPath $backup -Force }
    try { if ([IO.Directory]::Exists($LP + $Root)) { [IO.Directory]::Delete($LP + $Root, $true) } } catch { Out ('Fixture: ' + $_.Exception.Message) }
    $np = @($script:Rows | Where-Object { $_.Verdict -eq 'PASS' }).Count
    $nf = @($script:Rows | Where-Object { $_.Verdict -eq 'FAIL' }).Count
    $nn = @($script:Rows | Where-Object { $_.Verdict -eq 'NOT DRIVEN' }).Count
    Out ''
    Out ("Rows: PASS {0}, FAIL {1}, NOT DRIVEN {2}. Left running: {3}; fixture removed: {4}; registry restored+identical: {5}" -f $np, $nf, $nn, @($Started | Where-Object { Test-Alive $_ }).Count, (-not [IO.Directory]::Exists($LP + $Root)), $restored)
    if ($OutFile) { [IO.File]::WriteAllLines($OutFile, [string[]]$script:Lines, (New-Object Text.ASCIIEncoding)) }
}
exit $nf

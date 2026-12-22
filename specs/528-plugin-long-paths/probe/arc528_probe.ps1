<#
.SYNOPSIS
    Feature 528: members of an archive in folders deeper than 259 bytes are listed, opened, unpacked, deleted and added to.

.DESCRIPTION
    Fixture per row: %TEMP%\tc528\<row>\t.<ext> (mkarc528.py, mkudf528.sh) with ok.txt 'K', <deep>/one.txt 'ONE',
    <deep>/two.txt 'TWO', <deep>/sub/three.txt 'THREE'; <deep> is <n> characters long (C = Chinese letters; a disc image has 3900 - the
    tool that makes it cannot name 5000).
      <KIND>-<n>[C]    ZIP TAR 7Z UDF RR (ISO 9660 with Rock Ridge)
        OPEN   the archive opens at its root without any message
        COPY   Select All, Copy to an empty folder: all four files with the right content, nothing asked
        PATH   "<archive>\<deep>" typed into Change Directory: the panel is there, whole
        PART   from there Select All, Copy: one.txt, two.txt, sub\three.txt
        DEL    (ZIP, 7Z) the first file there is deleted: exactly one.txt or two.txt is gone, the rest unchanged
        ADD    (ZIP, 7Z) new.txt 'NEW' copied from the other panel into that folder: exactly it is added
    MUST run through tools\run_on_hidden_desktop.ps1. Registry exported, restored, verified. Exit code = FAIL rows.

.NOTES
    Windows PowerShell 5.1; pure ASCII. Built on specs\321-tar-long-component\probe\tar321_probe.ps1.
#>
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$Exe,
    [string]$OutFile,
    [string[]]$Only,
    [string]$Python = 'python',
    [string]$SevenZip = 'C:\Program Files\7-Zip\7z.exe'
)
$ErrorActionPreference = 'Stop'
$Exe = (Resolve-Path -LiteralPath $Exe).Path
if ($Only) { $Only = @($Only | ForEach-Object { $_ -split ',' } | ForEach-Object { $_.Trim() } | Where-Object { $_ }) }
function Want([string]$n) { return (-not $Only) -or (@($Only | Where-Object { $n -like $_ }).Count -gt 0) }
if (@(Get-Process tandemcommander -ErrorAction SilentlyContinue).Count) { Write-Output 'REFUSED: tandemcommander.exe already runs'; exit 99 }
$Here = Split-Path -Parent $MyInvocation.MyCommand.Path
. (Join-Path $Here '..\..\098-long-path-overruns\probe\fix_probe_lib.ps1')
$Root = $TempRoot + '\tc528'
$StartDir = $Root + '\start'

function Start-Arc([string]$Left, [string]$Right) {
    $p = Start-Process -FilePath $Exe -ArgumentList @('-t', 'T528', '-l', ('"{0}"' -f $Left), '-r', ('"{0}"' -f $Right), '-p', '1') -PassThru
    [void]$Started.Add($p.Id); [void]$p.Handle; $script:Procs[$p.Id] = $p
    $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($sw.Elapsed.TotalSeconds -lt 60 -and (Test-Alive $p.Id) -and (Get-Main $p.Id) -eq [IntPtr]::Zero) { Start-Sleep -Milliseconds 100 }
    if ((Get-Main $p.Id) -eq [IntPtr]::Zero) { throw 'the program did not show its main window' }
    try { [void]$p.WaitForInputIdle(30000) } catch { }
    Start-Sleep -Milliseconds 1200
    $script:OpenMsgs = Msgs (Serve $p.Id 15)
    return $p.Id
}
function Check-Tgt([string]$Tgt, $Want) {
    if (-not [IO.Directory]::Exists($LP + $Tgt)) { return @($false, 'nothing copied') }
    $base = $LP + $Tgt + '\'
    $files = @([IO.Directory]::GetFiles($LP + $Tgt, '*', [IO.SearchOption]::AllDirectories) | ForEach-Object { $_.Substring($base.Length).Replace('\', '/') })
    $bad = @($Want.Keys | Where-Object { $files -notcontains $_ -or [IO.File]::ReadAllText($base + $_.Replace('/', '\')) -cne $Want[$_] })
    $note = $(if ($bad.Count) { ' (made: ' + ((@([IO.Directory]::GetFileSystemEntries($LP + $Tgt) | ForEach-Object { Tail ([IO.Path]::GetFileName($_)) 30 }) -join ', ')) + ')' } else { '' })
    return @((($files.Count -eq $Want.Count) -and ($bad.Count -eq 0)), ('{0} of {1} files right{2}' -f ($Want.Count - $bad.Count), $Want.Count, $note))
}
function Arc-List([string]$Arc) { return @(& $Python -I (Join-Path $Here 'lsarc528.py') $Arc $SevenZip) }
function Copy-All([int]$Id) { Post-Cmd (Get-Main $Id) 842; Start-Sleep -Milliseconds 500; Post-Cmd (Get-Main $Id) 727; return (Msgs (Serve $Id 40 @(1, 6))) }

function Run-Row([string]$Kind, [int]$Len, [bool]$Cjk) {
    $name = '{0}-{1}{2}' -f $Kind, $Len, $(if ($Cjk) { 'C' } else { '' })
    if (-not (Want $name)) { return }
    $d = $Root + '\' + $name; $t1 = $d + '\t1'; $t2 = $d + '\t2'; $src = $d + '\src'
    $arc = $d + '\t.' + $(if ($Kind -eq 'UDF' -or $Kind -eq 'RR') { 'iso' } else { $Kind.ToLower() })
    $sub = $(if ($Kind -eq 'UDF') { '\UDF (TC528)' } else { '' })   # the image shows its ISO 9660 tree beside the UDF one
    $id = 0; $before = Reports
    try {
        foreach ($x in $d, $t1, $t2, $src) { NewDir $x }
        WriteFile ($src + '\new.txt') 'NEW'
        $mk = $(if ($Kind -eq 'UDF' -or $Kind -eq 'RR') { 'TAR' } else { $Kind })
        $tmp = $(if ($Kind -eq 'UDF' -or $Kind -eq 'RR') { $d + '\t.tar' } else { $arc })
        [Console]::OutputEncoding = $Utf8
        $deep = (& $Python -I (Join-Path $Here 'mkarc528.py') $mk $Len $(if ($Cjk) { 1 } else { 0 }) $tmp $SevenZip) -join ''
        if ($Kind -eq 'UDF' -or $Kind -eq 'RR') {
            $w = { param($p) '/mnt/' + $p.Substring(0, 1).ToLower() + $p.Substring(2).Replace('\', '/') }
            & wsl.exe -d Ubuntu sh (& $w (Join-Path $Here 'mkudf528.sh')) (& $w $arc) $deep $Kind
        }
        if (-not [IO.File]::Exists($arc) -or $deep.Length -ne $Len) { throw ('no fixture, deep = ' + $deep.Length) }
    }
    catch { Row $name 'RUN' 'NOT DRIVEN' ('fixture: ' + $_.Exception.Message); return }
    try {
        $all = @{ 'ok.txt' = 'K'; ($deep + '/one.txt') = 'ONE'; ($deep + '/two.txt') = 'TWO'; ($deep + '/sub/three.txt') = 'THREE' }
        $part = @{ 'one.txt' = 'ONE'; 'two.txt' = 'TWO'; 'sub/three.txt' = 'THREE' }
        $id = Start-Arc $arc $t1
        Row $name 'OPEN' (V ($script:OpenMsgs -eq 'no window')) (Tail $script:OpenMsgs 200)
        $m = Copy-All $id; $c = Check-Tgt ($t1 + $sub) $all
        Row $name 'COPY' (V ($c[0])) ($c[1] + '; windows: ' + (Tail $m 200))
        End-Row $name $id $null $before; $id = 0

        $id = Start-Arc $d $t2
        [void](Do-ChangeDir $id ($arc + $sub + '\' + $deep.Replace('/', '\')))
        $m = Msgs (Serve $id 20); $loc = Get-Loc $id
        $there = $loc.TrimEnd('\') -ceq ($arc + $sub + '\' + $deep.Replace('/', '\'))
        Row $name 'PATH' (V $there) (('panel path {0} characters: ' -f $loc.Length) + (Tail $loc 40) + '; windows: ' + (Tail $m 160))
        if ($there) {
            $m = Copy-All $id; $c = Check-Tgt $t2 $part
            Row $name 'PART' (V ($c[0])) ($c[1] + '; windows: ' + (Tail $m 200))
            if ($Kind -eq 'ZIP' -or $Kind -eq '7Z') {
                $b = Arc-List $arc
                Post-Cmd (Get-Main $id) 844; Start-Sleep -Milliseconds 300
                Key $id 0x23   # End: the last item is a file
                Post-Cmd (Get-Main $id) 729
                $m = Msgs (Serve $id 30 @(1, 6)); $a = Arc-List $arc
                $gone = @($b | Where-Object { $a -notcontains $_ }); $new = @($a | Where-Object { $b -notcontains $_ })
                $ok = $gone.Count -eq 1 -and $new.Count -eq 0 -and $gone[0] -match "(one|two)\.txt"
                Row $name 'DEL' (V $ok) ('gone: ' + ($gone -join ' | ') + '; new: ' + $new.Count + '; windows: ' + (Tail $m 160))
            }
        }
        End-Row $name $id $null $before; $id = 0
        if ($there -and ($Kind -eq 'ZIP' -or $Kind -eq '7Z')) {
            $id = Start-Arc $src ($arc + $sub + '\' + $deep.Replace('/', '\'))
            $b = Arc-List $arc; $m = Copy-All $id; $a = Arc-List $arc
            $gone = @($b | Where-Object { $a -notcontains $_ }); $new = @($a | Where-Object { $b -notcontains $_ })
            $ok = $gone.Count -eq 0 -and $new.Count -eq 1 -and $new[0] -match "^$($Len + 8) .*new\.txt' b'NEW'"
            Row $name 'ADD' (V $ok) ('new: ' + ($new -join ' | ') + '; gone: ' + $gone.Count + '; windows: ' + (Tail $m 160))
            End-Row $name $id $null $before; $id = 0
        }
    }
    catch { Row $name 'ERROR' 'FAIL' ($_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
    finally { if ($id) { End-Row $name $id $null $before } }
}

$backup = Join-Path $env:TEMP 'tc528_backup.reg'
$existed = Backup-Reg $backup
$restored = $false; $nf = 0
try {
    if ([IO.Directory]::Exists($LP + $Root)) { [IO.Directory]::Delete($LP + $Root, $true) }
    NewDir $StartDir
    Set-Config
    Out ("arc528_probe; {0}; {1}" -f $Exe, (Get-Date -Format 'yyyy-MM-dd HH:mm'))
    foreach ($k in 'ZIP', '7Z', 'TAR', 'UDF', 'RR') { foreach ($n in 300, 1000, $(if ($k -eq 'UDF' -or $k -eq 'RR') { 3900 } else { 5000 })) { Run-Row $k $n $false }; Run-Row $k 200 $true }
}
catch { Out ('PROBE ERROR: ' + $_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
finally {
    foreach ($p in @($Started)) { if (Test-Alive $p) { Stop-Process -Id $p -Force } }
    Start-Sleep -Milliseconds 600
    $restored = Restore-Reg $backup $existed
    if ($restored -and (Test-Path -LiteralPath $backup)) { Remove-Item -LiteralPath $backup -Force }
    try { if ([IO.Directory]::Exists($LP + $Root)) { [IO.Directory]::Delete($LP + $Root, $true) } } catch { Out ('Fixture: ' + $_.Exception.Message) }
    $c = @{}; foreach ($v in 'PASS', 'FAIL', 'NOT DRIVEN') { $c[$v] = @($script:Rows | Where-Object { $_.Verdict -eq $v }).Count }
    $nf = $c['FAIL']
    Out ("Rows: PASS {0}, FAIL {1}, NOT DRIVEN {2}; registry restored+identical: {3}" -f $c['PASS'], $nf, $c['NOT DRIVEN'], $restored)
    if ($OutFile) { [IO.File]::WriteAllLines($OutFile, [string[]]$script:Lines, (New-Object Text.ASCIIEncoding)) }
}
exit $nf

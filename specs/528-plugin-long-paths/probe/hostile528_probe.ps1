<#
.SYNOPSIS
    Feature 528: archives made to hurt - folders nested to the limit of 4000, over it and far over it, names of tens of thousands of bytes.

.DESCRIPTION
    Every archive (mkhostile528.py) also holds ok.txt 'K' and a/last.txt 'L' at its end. Rows <ZIP|TAR|GNU>-<what>:
      D4000    a file in 4000 nested folders of one character: listed and unpacked
      D4001    one folder more: that item is left out and told once, the rest is there
      D30000   30,000 nested folders (TAR, GNU: 300,000)
      NAME60K  a folder name of 60,000 characters
      NAME255  a folder name of 255 CJK letters (765 bytes, legal in Windows): listed and unpacked
      DEVICE   CON\CON\... 2,000 times: listed; the facts of COPY name the folders made
    OPEN = at most one message; COPY = Select All, Copy: the good files with the right content; END = the program is alive and ends cleanly.
    MUST run through tools\run_on_hidden_desktop.ps1. Registry exported, restored, verified. Exit code = FAIL rows.

.NOTES
    Windows PowerShell 5.1; pure ASCII.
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
    return @((($files.Count -eq $Want.Count) -and ($bad.Count -eq 0)), ('{0} of {1} files right' -f ($Want.Count - $bad.Count), $Want.Count))
}
function Arc-List([string]$Arc) { return @(& $Python -I (Join-Path $Here 'lsarc528.py') $Arc $SevenZip) }
function Copy-All([int]$Id) { Post-Cmd (Get-Main $Id) 842; Start-Sleep -Milliseconds 500; Post-Cmd (Get-Main $Id) 727; return (Msgs (Serve $Id 40 @(1, 6))) }

function Run-Hostile([string]$Kind, [string]$What, [bool]$Good) {
    $name = $Kind + '-' + $What
    if (-not (Want $name)) { return }
    $d = $Root + '\' + $name; $t1 = $d + '\t1'; $arc = $d + '\t.' + $(if ($Kind -eq 'ZIP') { 'zip' } else { 'tar' })
    $id = 0; $before = Reports
    try {
        NewDir $t1
        $rel = (& $Python -I (Join-Path $Here 'mkhostile528.py') $Kind $What $arc) -join ''
        if (-not [IO.File]::Exists($arc)) { throw 'no fixture' }
    }
    catch { Row $name 'RUN' 'NOT DRIVEN' ('fixture: ' + $_.Exception.Message); return }
    try {
        $sw = [Diagnostics.Stopwatch]::StartNew()
        $id = Start-Arc $arc $t1; $sec = $sw.Elapsed.TotalSeconds
        $n = $(if ($script:OpenMsgs -eq 'no window') { 0 } else { @($script:OpenMsgs -split ' \|\| ').Count })
        Row $name 'OPEN' (V ($n -eq $(if ($Good -or $What -eq 'DEVICE') { 0 } else { 1 }))) ("messages {0}, {1:0.0} s; {2}" -f $n, $sec, (Tail $script:OpenMsgs 260))
        Post-Cmd (Get-Main $id) 842; Start-Sleep -Milliseconds 500; Post-Cmd (Get-Main $id) 727; $r = Serve $id 60 @(1, 6)
        $good1 = @('ok.txt', 'a\last.txt') | ForEach-Object { $f = $LP + $t1 + '\' + $_; [IO.File]::Exists($f) }
        $deepOk = $true
        if ($Good) {   # .NET Framework refuses a component over 255 UTF-16 units, not a deep path
            [Console]::OutputEncoding = $Utf8; $deepOk = $false; $f = $LP + $t1 + '\' + (& $Python -I (Join-Path $Here 'mkhostile528.py') $Kind $What '-')
            try { $deepOk = [IO.File]::ReadAllText($f) -ceq 'D' } catch { $rel = $_.Exception.Message }
        }
        # refused = nothing of the item was made, not even its first folder (DEVICE: a renamed form is right)
        if (-not $Good -and $What -ne 'DEVICE') { $deepOk = (@([IO.Directory]::GetFileSystemEntries($LP + $t1)).Count -eq 2) }
        Row $name 'COPY' (V (($good1 -notcontains $false) -and $deepOk)) ("ok.txt, a\last.txt: {0}; the special item: {1}; windows: {2}; died {3}, timed out {4}; made: {5}" -f ($good1 -join ','), $(if ($Good) { $deepOk } else { 'refused' }), (Tail (Msgs $r) 400), $r.Died, $r.TimedOut, (@([IO.Directory]::GetFileSystemEntries($LP + $t1) | ForEach-Object { Tail ([IO.Path]::GetFileName($_)) 20 }) -join ','))
    }
    catch { Row $name 'ERROR' 'FAIL' ($_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
    finally {
        if ($id) { End-Row $name $id (Fatal-Win $id) $before }
        & $Python -I (Join-Path $Here 'mkhostile528.py') 'RMTREE' '-' ($LP + $d)
    }
}

$backup = Join-Path $env:TEMP 'tc528_backup.reg'
$existed = Backup-Reg $backup
$restored = $false; $nf = 0
try {
    if ([IO.Directory]::Exists($LP + $Root)) { [IO.Directory]::Delete($LP + $Root, $true) }
    NewDir $StartDir
    Set-Config
    Out ("hostile528_probe; {0}; {1}" -f $Exe, (Get-Date -Format 'yyyy-MM-dd HH:mm'))
    foreach ($k in 'ZIP', 'TAR', 'GNU') {
        foreach ($w in 'D4000', 'NAME255') { Run-Hostile $k $w $true }
        foreach ($w in 'D4001', 'D30000', 'NAME60K') { Run-Hostile $k $w $false }
        Run-Hostile $k 'DEVICE' $false
    }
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

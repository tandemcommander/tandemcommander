<#
.SYNOPSIS
    Feature 528: a Registry Editor and a ZIP plug-in built for interface 112 load into the new program and behave as before.

.DESCRIPTION
    The probe copies the program of -Exe (without symbols and test programs) to %TEMP%\tc528old and puts regedt.spl and zip.spl of a
    112 build (-Old, the folder of its tandemcommander.exe) into it. Rows:
      REG-SHORT  a key of 200 characters opens
      REG-LONG   from there a relative path making 330: refused with the message, the panel stays
      ZIP-SHORT  an archive with a folder of 200 characters: all four files unpacked, nothing asked at opening
      ZIP-LONG   the folder has 300 characters: told, ok.txt is still there and unpacked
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
    [string]$SevenZip = 'C:\Program Files\7-Zip\7z.exe',
    [Parameter(Mandatory = $true)][string]$Old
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

$OldRoot = $TempRoot + '\tc528old'
$FixKey = 'Software\TcProbe528o'
function Make-Tree {
    & robocopy.exe (Split-Path -Parent $Exe) $OldRoot /E /XD Intermediate saltests /XF *.pdb *.ilk *.lib *.exp /NFL /NDL /NJH /NJS /NP | Out-Null
    foreach ($p in 'regedt', 'zip') { Copy-Item -LiteralPath ($Old + '\plugins\' + $p + '\' + $p + '.spl') -Destination ($OldRoot + '\plugins\' + $p + '\' + $p + '.spl') -Force }
    foreach ($p in 'regedt', 'zip') {
        $a = (Get-FileHash -LiteralPath ($OldRoot + '\plugins\' + $p + '\' + $p + '.spl')).Hash; $b = (Get-FileHash -LiteralPath ((Split-Path -Parent $Exe) + '\plugins\' + $p + '\' + $p + '.spl')).Hash
        if ($a -eq $b) { throw "the old $p.spl is the new one" }
    }
    $script:Exe = $OldRoot + '\tandemcommander.exe'
}
function Same([string]$a, [string]$b) { return [string]::Equals($a.TrimEnd('\'), $b.TrimEnd('\'), [StringComparison]::OrdinalIgnoreCase) }
function Run-Reg {
    if (-not (Want 'REG')) { return }
    $a = 'a' * 150; $b = 'b' * 130; $base = 'reg:\HKEY_CURRENT_USER\' + $FixKey + '\' + $a; $id = 0; $before = Reports
    try {
        $h = [Microsoft.Win32.Registry]::CurrentUser.CreateSubKey($FixKey + '\' + $a + '\' + $b); $h.Close()
        $id = Start-Arc $StartDir $StartDir
        [void](Do-ChangeDir $id $base); $m = Msgs (Serve $id 10); $loc = Get-Loc $id
        Row 'REG' 'SHORT' (V ((Same $loc $base) -and $m -eq 'no window')) ('at ' + (Tail $loc 40) + '; windows: ' + $m)
        [void](Do-ChangeDir $id $b); $m = Msgs (Serve $id 10); $loc = Get-Loc $id
        Row 'REG' 'LONG' (V ((Same $loc $base) -and $m -match 'too long')) ('at ' + (Tail $loc 40) + '; windows: ' + (Tail $m 300))
    }
    catch { Row 'REG' 'ERROR' 'FAIL' ($_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
    finally { if ($id) { End-Row 'REG' $id (Fatal-Win $id) $before }; [Microsoft.Win32.Registry]::CurrentUser.DeleteSubKeyTree($FixKey, $false) }
}
function Run-Zip([int]$Len) {
    $name = 'ZIP-' + $Len; if (-not (Want $name)) { return }
    $d = $Root + '\' + $name; $t1 = $d + '\t1'; $arc = $d + '\t.zip'; $id = 0; $before = Reports
    try {
        NewDir $t1
        $deep = (& $Python -I (Join-Path $Here 'mkarc528.py') 'ZIP' $Len 0 $arc $SevenZip) -join ''
        $all = @{ 'ok.txt' = 'K'; ($deep + '/one.txt') = 'ONE'; ($deep + '/two.txt') = 'TWO'; ($deep + '/sub/three.txt') = 'THREE' }
        $id = Start-Arc $arc $t1; $short = $Len -lt 259
        Row $name 'OPEN' (V (($script:OpenMsgs -eq 'no window') -eq $short)) (Tail $script:OpenMsgs 260)
        $m = Copy-All $id
        if ($short) { $c = Check-Tgt $t1 $all } else { $c = @([IO.File]::Exists($t1 + '\ok.txt'), 'ok.txt') }
        Row $name 'COPY' (V ($c[0])) ($c[1] + '; windows: ' + (Tail $m 200))
    }
    catch { Row $name 'ERROR' 'FAIL' ($_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
    finally { if ($id) { End-Row $name $id (Fatal-Win $id) $before } }
}

$backup = Join-Path $env:TEMP 'tc528_backup.reg'
$existed = Backup-Reg $backup
$restored = $false; $nf = 0
try {
    if ([IO.Directory]::Exists($LP + $Root)) { [IO.Directory]::Delete($LP + $Root, $true) }
    NewDir $StartDir
    Set-Config
    Out ("old528_probe; {0}; {1}" -f $Exe, (Get-Date -Format 'yyyy-MM-dd HH:mm'))
    if ([IO.Directory]::Exists($OldRoot)) { [IO.Directory]::Delete($LP + $OldRoot, $true) }
    Make-Tree
    Run-Reg; Run-Zip 200; Run-Zip 300
    [IO.Directory]::Delete($LP + $OldRoot, $true)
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

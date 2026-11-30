<#
.SYNOPSIS
    Feature 433 probe: file operations of the Portable Devices plug-in on the simulated device of the
    Debug build (TC_WPD_FAKE_DEVICE; specs/433-portables-file-ops/contracts/fake-device.md).

.DESCRIPTION
    Per row a fixture %TEMP%\tc433\<row>\dev (the device's storage "Internal storage" of "TC Fake Device")
    and %TEMP%\tc433\<row>\disk; the program starts with one panel on the device folder and the other on
    the disk folder, the left panel active; the rows drive the program's own commands (727 Copy, 728 Move,
    729 Delete, 730 Create Directory, 754 Rename) and answer its dialogs; every check compares the files
    byte for byte.
      DOWN-FILE / DOWN-DIR      copy a file / a nested folder from the device to the disk
      DOWN-OVR-YES / -SKIP      the disk file exists: Yes replaces it, Skip keeps it
      DOWN-FAILREAD             the device read fails part-way over an existing disk file: the old file stays
      DOWN-BADNAME              "bad." (a name Windows cannot hold) refused, "good.txt" of the same selection copied
      DOWN-MOVE                 move a file and a folder from the device: on the disk, gone from the device
      UP-FILE / UP-DIR          copy a file / a nested folder from the disk to the device
      UP-OVR-YES / -SKIP        the device file exists: Yes replaces it (nothing left over), Skip keeps it
      UP-FAILWRITE              the device write fails while replacing: the old device file keeps its name and content
      UP-MERGE                  a folder that exists on the device is merged
      UP-MOVE                   move a file and a folder to the device: on the device, gone from the disk
      DEL / DEL-NODELETE        delete a file and a nested folder; a folder whose item cannot be deleted stays
      MKDIR / RENAME / RENAME-EXISTS   create a folder, rename a file, a rename onto an existing name is refused
      LEVEL                     Delete on the storage level is refused, nothing changes
      LIST-FAIL                 (feature 434) Enter on a folder holding an object the device cannot describe:
                                one error box naming it, the panel stays at the storage, the program answers
      LIST-FAIL-REFRESH         (feature 434) the shown folder gets such an object, Refresh: one error box,
                                the panel goes to the storage, the program answers
    MUST run through tools\run_on_hidden_desktop.ps1. Registry exported, restored and verified.
    -Portable: $Exe is the Debug PORTABLE edition (feature 428); the probe copies its tree to
    %TEMP%\tc433\TC and runs the copy, whose configuration is its own hive - the installed edition's
    key is not backed up, deleted or imported, only hashed before and after (row REGISTRY), so the probe
    can run while the maintainer's own Tandem Commander runs. Feature 434: -Portable refuses (exit 97)
    a program whose folder is not a "*_portable" build tree - a normal edition's copy would use and
    overwrite the installed edition's key (measured in 434).
    Exit code = number of FAIL rows.
#>
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$Exe,
    [string]$Label,
    [string]$OutFile,
    [string[]]$Only,
    [switch]$Portable
)
$ErrorActionPreference = 'Stop'
$Exe = (Resolve-Path -LiteralPath $Exe).Path
if ($Only) { $Only = @($Only | ForEach-Object { $_ -split ',' } | ForEach-Object { $_.Trim() } | Where-Object { $_ }) }
# LIST-FAIL / LIST-FAIL-REFRESH: a device object whose properties cannot be read hung the program (the
# framework's ChangePath never shortened an unlistable path; fixed in feature 434) - run by default
function Want([string]$n) { return (-not $Only) -or (@($Only | Where-Object { $n -eq $_ }).Count -gt 0) }
# feature 434: a copy of a normal (non-portable) tree would read and write the installed edition's key
if ($Portable -and (Split-Path -Leaf (Split-Path -Parent $Exe)) -notlike '*_portable') {
    Write-Output ('REFUSED: -Portable needs the portable edition (a *_portable build folder), not ' + $Exe); exit 97
}
if ($Portable) { $others = @(Get-Process tandemcommander -ErrorAction SilentlyContinue | Where-Object { $_.Path -and $_.Path -like ($env:TEMP + '\tc433\*') }) }
else { $others = @(Get-Process tandemcommander -ErrorAction SilentlyContinue) }
if ($others.Count) { Write-Output 'REFUSED: tandemcommander.exe already runs'; exit 99 }

. (Join-Path $PSScriptRoot '..\..\098-long-path-overruns\probe\fix_probe_lib.ps1')
$Root = $TempRoot + '\tc433'

# the portable copy: its settings file (UTF-16 .reg of its own hive) gets English and no close question
function Set-PortableLine([string]$File, [string]$Key, [string]$Name, [string]$Line) {
    $lines = New-Object System.Collections.ArrayList
    if ([IO.File]::Exists($File)) { foreach ($l in ([IO.File]::ReadAllText($File, [Text.Encoding]::Unicode) -split "`r`n")) { [void]$lines.Add($l) } }
    else { [void]$lines.Add('Windows Registry Editor Version 5.00'); [void]$lines.Add('') }
    $head = '[' + $Key + ']'
    $i = $lines.IndexOf($head)
    if ($i -lt 0) { [void]$lines.Add(''); [void]$lines.Add($head); [void]$lines.Add($Line); [void]$lines.Add('') }
    else {
        $j = $i + 1; $done = $false
        while ($j -lt $lines.Count -and $lines[$j] -and -not $lines[$j].StartsWith('[')) { if ($lines[$j].StartsWith('"' + $Name + '"=')) { $lines[$j] = $Line; $done = $true; break }; $j++ }
        if (-not $done) { $lines.Insert($i + 1, $Line) }
    }
    [IO.File]::WriteAllText($File, ($lines -join "`r`n"), [Text.Encoding]::Unicode)
}
function KeyHash {
    $f = Join-Path $env:TEMP 'tc433_keyhash.reg'
    & cmd.exe /c "reg export `"$RegKey`" `"$f`" /y >nul 2>&1"
    if ($LASTEXITCODE -ne 0) { return 'absent' }
    $h = (Get-FileHash -LiteralPath $f).Hash; Remove-Item -LiteralPath $f -Force; return $h
}
if ($Portable) {
    $tc = $Root + '\TC'
    if ([IO.Directory]::Exists($LP + $Root)) { [IO.Directory]::Delete($LP + $Root, $true) }
    NewDir $tc
    & robocopy.exe (Split-Path -Parent $Exe) $tc /E /NFL /NDL /NJH /NJS /NP /XD Intermediate saltests settings /XF *.pdb *.ilk *.lib *.exp | Out-Null
    $Exe = $tc + '\tandemcommander.exe'
    if (-not [IO.File]::Exists($Exe)) { Write-Output 'REFUSED: the portable copy was not made'; exit 98 }
}
$Storage = 'pd:\TC Fake Device\Internal storage'
# the rows whose expected outcome includes an error box of the plug-in
$ErrRows = @('DOWN-FAILREAD', 'DOWN-BADNAME', 'MOVE-DOWN-FAIL', 'UP-FAILWRITE', 'MOVE-UP-FAIL', 'DEL-NODELETE', 'RENAME-EXISTS', 'LEVEL', 'LIST-FAIL', 'LIST-FAIL-REFRESH',
    'DOWN-SHORTREAD', 'MOVE-DOWN-BADSIZE', 'UP-OVR-BADSIZE', 'MOVE-UP-BADSIZE', 'MOVE-MSC-EXISTS',
    'REV5-UP-CASE', 'REV5-UP-CASE-YES', 'REV5-DOWN-83B', 'REV5-DOWN-83C')
$Rng = New-Object Random 433

function RandBytes([int]$n) { $b = New-Object byte[] $n; $Rng.NextBytes($b); return , $b }
function PutBytes([string]$p, [byte[]]$b) { [IO.File]::WriteAllBytes($LP + $p, $b) }
function PutText([string]$p, [string]$t) { [IO.File]::WriteAllText($LP + $p, $t, (New-Object Text.ASCIIEncoding)) }
function Same([string]$a, [string]$b) {
    if (-not [IO.File]::Exists($LP + $a) -or -not [IO.File]::Exists($LP + $b)) { return $false }
    $x = [IO.File]::ReadAllBytes($LP + $a); $y = [IO.File]::ReadAllBytes($LP + $b)
    if ($x.Length -ne $y.Length) { return $false }
    for ($i = 0; $i -lt $x.Length; $i++) { if ($x[$i] -ne $y[$i]) { return $false } }
    return $true
}
function TextOf([string]$p) { if ([IO.File]::Exists($LP + $p)) { return [IO.File]::ReadAllText($LP + $p) } else { return '<missing>' } }
function Exists([string]$p) { return [IO.File]::Exists($LP + $p) -or [IO.Directory]::Exists($LP + $p) }
function Names([string]$d) { if (-not [IO.Directory]::Exists($LP + $d)) { return '<no folder>' }; return ((@([IO.Directory]::GetFileSystemEntries($LP + $d) | ForEach-Object { [IO.Path]::GetFileName($_) }) | Sort-Object) -join ',') }
function Leftovers([string]$d) { return @(Get-ChildItem -LiteralPath $d -Recurse -Force -ErrorAction SilentlyContinue | Where-Object { $_.Name -like 'tcwpd*.tmp' -or $_.Name -like '~tcold-*' -or $_.Name -like '.~fake*' } | ForEach-Object { $_.Name }) }

# starts the program; $DevLeft: the device in the left panel (else the disk left, the device right)
function Start-Row([string]$Dev, [string]$Disk, [bool]$DevLeft, [string]$DevPath = $Storage) {
    $env:TC_WPD_FAKE_DEVICE = $Dev
    if ($DevLeft) { $l = $DevPath; $r = $Disk } else { $l = $Disk; $r = $DevPath }
    $a = @('-t', 'T433', '-l', ('"{0}"' -f $l), '-r', ('"{0}"' -f $r), '-p', '1')
    $p = Start-Process -FilePath $Exe -ArgumentList $a -PassThru
    [void]$Started.Add($p.Id); [void]$p.Handle; $script:Procs[$p.Id] = $p
    $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($sw.Elapsed.TotalSeconds -lt 60 -and (Test-Alive $p.Id) -and (Get-Main $p.Id) -eq [IntPtr]::Zero) { Start-Sleep -Milliseconds 100 }
    if ((Get-Main $p.Id) -eq [IntPtr]::Zero) { throw 'the program did not show its main window' }
    try { [void]$p.WaitForInputIdle(30000) } catch { }
    Start-Sleep -Milliseconds 2500
    return $p.Id
}

function Keys([int]$Id, [int[]]$Vks) { foreach ($k in $Vks) { Key $Id $k; Start-Sleep -Milliseconds 150 } }

# quick rename of the focused item to $Name (the rename dialog, or the edit in the panel)
function Do-Rename([int]$Id, [string]$Name) {
    $known = Get-Tops $Id
    Post-Cmd (Get-Main $Id) 754
    $dlg = [IntPtr]::Zero; $edit = [IntPtr]::Zero
    $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($sw.Elapsed.TotalSeconds -lt 6 -and $dlg -eq [IntPtr]::Zero -and $edit -eq [IntPtr]::Zero) {
        foreach ($h in (Get-Tops $Id)) { if ($known -notcontains $h -and [Drv098f]::Cls($h) -eq '#32770') { $dlg = $h } }
        if ($dlg -eq [IntPtr]::Zero) {
            $e = @([Drv098f]::Kids((Get-LeftList $Id)) | Where-Object { [Drv098f]::Cls($_) -ieq 'Edit' -and [Drv098f]::IsWindowVisible($_) })
            if ($e.Count) { $edit = $e[0] }
        }
        Start-Sleep -Milliseconds 100
    }
    if ($dlg -ne [IntPtr]::Zero) {
        Start-Sleep -Milliseconds 300
        $ed = @([Drv098f]::Kids($dlg) | Where-Object { @('Edit', 'ComboBox') -contains [Drv098f]::Cls($_) -and [Drv098f]::IsWindowVisible($_) }) | Select-Object -First 1
        if (-not $ed) { Close-Win $dlg; return 'rename dialog without an edit' }
        [void][Drv098f]::SetText($ed, $Name, 5000)
        Click-Ok $dlg
        return 'dialog'
    }
    if ($edit -ne [IntPtr]::Zero) {
        [void][Drv098f]::SetText($edit, $Name, 5000)
        [void][Drv098f]::Send($edit, 0x0100, 0x0D, 1, 5000)
        [void][Drv098f]::Send($edit, 0x0101, 0x0D, 0xC0000001, 5000)
        return 'inline'
    }
    return 'no rename editor'
}

# one row: $Setup prepares dev/disk, $Act drives the program (returns the Serve result), $Check returns @{Ok; Facts}
function Run-Row([string]$Case, [bool]$DevLeft, [scriptblock]$Setup, [scriptblock]$Act, [scriptblock]$Check, [string]$DevPath = $Storage) {
    if (-not (Want $Case)) { return }
    $d = $Root + '\' + $Case
    $dev = $d + '\dev'; $disk = $d + '\disk'
    NewDir $dev; NewDir $disk
    $id = 0; $before = Reports
    $env:TC_WPD_FAKE_PROTOCOL = ''
    try {
        & $Setup $dev $disk
        $id = Start-Row $dev $disk $DevLeft $DevPath
        [void](Serve $id 8)
        $r = & $Act $id
        $c = & $Check $dev $disk $r
        End-Row $Case $id $null $before; $id = 0
        $left = @(Leftovers $d)
        # review of 433: a row that expects success fails on any error box of the plug-in
        $errBox = (Msgs $r) -match "'Portable Devices'"
        if ($errBox -and $ErrRows -notcontains $Case) { $c.Facts += '; UNEXPECTED error box of the plug-in' }
        $ok = $c.Ok -and ($left.Count -eq 0) -and (-not $errBox -or $ErrRows -contains $Case)
        Row $Case 'RUN' (V $ok) ("{0}; leftovers: {1}; windows: {2}" -f $c.Facts, $(if ($left.Count) { $left -join ',' } else { 'none' }), (Msgs $r))
    }
    catch { Row $Case 'ERROR' 'FAIL' ($_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
    finally { if ($id) { End-Row $Case $id $null $before } }
}

# feature 434: exactly one "Error Changing Directory" box naming the folder F, and the panel at $Want
function ListFailCheck($r, [string]$Want) {
    $boxes = @($r.Messages | Where-Object { $_ -match "'Error Changing Directory'" })
    $named = @($boxes | Where-Object { $_ -match [regex]::Escape($Want + '\F') }).Count
    $loc = [string](@($r.Messages | Where-Object { $_ -like 'location: *' }) | Select-Object -Last 1) -replace '^location: ', ''
    $atParent = ($loc.TrimEnd('\') -ieq $Want.TrimEnd('\'))
    return @{ Ok = ($boxes.Count -eq 1 -and $named -eq 1 -and $atParent); Facts = ("error boxes {0} (naming F {1}); panel at '{2}' (expected the storage {3})" -f $boxes.Count, $named, $loc, $atParent) }
}

function Cmd([int]$Id, [int]$C, [int[]]$Answers = @(1, 6), [double]$Sec = 40) {
    Post-Cmd (Get-Main $Id) $C
    return (Serve $Id $Sec $Answers)
}

$backup = Join-Path $env:TEMP 'tc433_backup.reg'
$existed = $false; $keyBefore = ''
if ($Portable) { $keyBefore = KeyHash } else { $existed = Backup-Reg $backup }
$restored = $false; $nf = 0
$oldFake = $env:TC_WPD_FAKE_DEVICE
try {
    if (-not $Portable) {
        if ([IO.Directory]::Exists($LP + $Root)) { [IO.Directory]::Delete($LP + $Root, $true) }
        NewDir $Root
        Set-Config
    }
    Out ("wpd433_probe (feature 433) {0}" -f $Label)
    Out ("Program : {0}" -f $Exe)
    Out ("Date    : {0}; portable copy {1}; registry key existed {2}" -f (Get-Date -Format 'yyyy-MM-dd HH:mm'), [bool]$Portable, $existed)
    if ($Portable) {
        # the first start makes the copy's settings file; then English and no question at exit
        $first = $Root + '\first'; NewDir $first
        $env:TC_WPD_FAKE_DEVICE = ''
        $p = Start-Process -FilePath $Exe -ArgumentList @('-l', ('"{0}"' -f $first), '-r', ('"{0}"' -f $first)) -PassThru
        [void]$Started.Add($p.Id); [void]$p.Handle; $script:Procs[$p.Id] = $p
        $sw = [Diagnostics.Stopwatch]::StartNew()
        while ($sw.Elapsed.TotalSeconds -lt 60 -and (Test-Alive $p.Id) -and (Get-Main $p.Id) -eq [IntPtr]::Zero) { [void](Serve $p.Id 2 @(1, 7)); Start-Sleep -Milliseconds 200 }
        $fr = Serve $p.Id 10 @(1, 7)
        Out ('First start of the copy: ' + (Msgs $fr))
        [void][Drv098f]::PostMessageW((Get-Main $p.Id), 0x0010, [IntPtr]::Zero, [IntPtr]::Zero)
        $sw.Restart()
        while ($sw.Elapsed.TotalSeconds -lt 30 -and (Test-Alive $p.Id)) { [void](Serve $p.Id 2 @(1, 6)) }
        Stop-Tc $p.Id
        $sf = $tc + '\settings\tandemcommander.reg'
        Set-PortableLine $sf 'HKEY_CURRENT_USER\Software\Tandem Commander\Settings\Configuration' 'Language' '"Language"="english.slg"'
        Set-PortableLine $sf 'HKEY_CURRENT_USER\Software\Tandem Commander\Settings\Configuration\Confirmation' 'Close Salamander' '"Close Salamander"=dword:00000000'
        Out ('Settings of the copy: ' + $sf + ' (English, no close question)')
    }
    Out ''

    # ---- device -> disk
    Run-Row 'DOWN-FILE' $true { param($dev, $disk) PutBytes "$dev\a.bin" (RandBytes 300000) } { param($id) Keys $id @(0x24, 0x28); Cmd $id 727 } {
        param($dev, $disk, $r) @{ Ok = (Same "$dev\a.bin" "$disk\a.bin"); Facts = ("disk a.bin identical {0}; device keeps it {1}" -f (Same "$dev\a.bin" "$disk\a.bin"), (Exists "$dev\a.bin")) } }
    Run-Row 'DOWN-DIR' $true { param($dev, $disk) NewDir "$dev\F\G"; PutText "$dev\F\x.txt" 'X'; PutBytes "$dev\F\G\y.bin" (RandBytes 200000) } { param($id) Keys $id @(0x24, 0x28); Cmd $id 727 } {
        param($dev, $disk, $r) $ok = (Same "$dev\F\x.txt" "$disk\F\x.txt") -and (Same "$dev\F\G\y.bin" "$disk\F\G\y.bin"); @{ Ok = $ok; Facts = ("F\x.txt and F\G\y.bin identical {0}" -f $ok) } }
    Run-Row 'DOWN-OVR-YES' $true { param($dev, $disk) PutBytes "$dev\a.bin" (RandBytes 150000); PutText "$disk\a.bin" 'OLD' } { param($id) Keys $id @(0x24, 0x28); Cmd $id 727 @(1, 6) } {
        param($dev, $disk, $r) $ok = (Same "$dev\a.bin" "$disk\a.bin") -and ((Msgs $r) -match 'Overwrite'); @{ Ok = $ok; Facts = ("replaced by the device's content {0}" -f (Same "$dev\a.bin" "$disk\a.bin")) } }
    Run-Row 'DOWN-OVR-SKIP' $true { param($dev, $disk) PutBytes "$dev\a.bin" (RandBytes 150000); PutText "$disk\a.bin" 'OLD' } { param($id) Keys $id @(0x24, 0x28); Cmd $id 727 @(1, 173) } {
        param($dev, $disk, $r) $t = TextOf "$disk\a.bin"; @{ Ok = ($t -eq 'OLD'); Facts = ("disk a.bin '{0}'" -f (Tail $t 20)) } }
    Run-Row 'DOWN-FAILREAD' $true { param($dev, $disk) PutBytes "$dev\~failread.bin" (RandBytes 300000); PutText "$disk\~failread.bin" 'OLD' } { param($id) Keys $id @(0x24, 0x28); Cmd $id 727 @(1, 6, 173) } {
        param($dev, $disk, $r) $t = TextOf "$disk\~failread.bin"; $told = (Msgs $r) -match 'cannot be read'; @{ Ok = ($t -eq 'OLD' -and $told); Facts = ("disk file kept '{0}'; error shown {1}; disk folder: {2}" -f (Tail $t 20), $told, (Names $disk)) } }
    Run-Row 'DOWN-BADNAME' $true { param($dev, $disk) PutText "$dev\bad." 'B'; PutText "$dev\good.txt" 'G' } { param($id) Keys $id @(0x24, 0x28, 0x2D, 0x2D); Cmd $id 727 @(1, 173) } {
        param($dev, $disk, $r) $told = (Msgs $r) -match 'cannot be used'; $ok = $told -and ((Names $disk) -eq 'good.txt') -and (Same "$dev\good.txt" "$disk\good.txt"); @{ Ok = $ok; Facts = ("refused with a message {0}; disk folder: {1}" -f $told, (Names $disk)) } }
    Run-Row 'DOWN-MOVE' $true { param($dev, $disk) NewDir "$dev\MF"; PutText "$dev\MF\z.txt" 'Z'; PutBytes "$dev\m.bin" (RandBytes 100000); Copy-Item -LiteralPath "$dev\m.bin" -Destination "$(Split-Path $disk)\m.ref" } { param($id) Keys $id @(0x24, 0x28, 0x2D, 0x2D); Cmd $id 728 } {
        param($dev, $disk, $r) $ok = (Same "$(Split-Path $disk)\m.ref" "$disk\m.bin") -and ((TextOf "$disk\MF\z.txt") -eq 'Z') -and ((Names $dev) -eq ''); @{ Ok = $ok; Facts = ("disk: {0}; device left: '{1}'" -f (Names $disk), (Names $dev)) } }

    # FR-006: a move whose copy failed keeps its source (and leaves nothing at the target)
    Run-Row 'MOVE-DOWN-FAIL' $true { param($dev, $disk) PutBytes "$dev\~failread.bin" (RandBytes 300000) } { param($id) Keys $id @(0x24, 0x28); Cmd $id 728 @(1, 173) } {
        param($dev, $disk, $r) $ok = ((Names $dev) -eq '~failread.bin') -and ((Names $disk) -eq '') -and ((Msgs $r) -match 'cannot be read'); @{ Ok = $ok; Facts = ("device keeps: '{0}'; disk: '{1}'" -f (Names $dev), (Names $disk)) } }

    # review 2: a device that stops early or reports another size; a move onto an existing disk file
    Run-Row 'DOWN-SHORTREAD' $true { param($dev, $disk) PutBytes "$dev\~shortread.bin" (RandBytes 300000); PutText "$disk\~shortread.bin" 'OLD' } { param($id) Keys $id @(0x24, 0x28); Cmd $id 727 @(1, 6, 173) } {
        param($dev, $disk, $r) $t = TextOf "$disk\~shortread.bin"; $told = (Msgs $r) -match 'not transferred whole'; @{ Ok = ($t -eq 'OLD' -and $told); Facts = ("disk file kept '{0}'; incomplete told {1}" -f (Tail $t 20), $told) } }
    Run-Row 'MOVE-DOWN-BADSIZE' $true { param($dev, $disk) PutBytes "$dev\~badsize.bin" (RandBytes 100000) } { param($id) Keys $id @(0x24, 0x28); Cmd $id 728 @(1, 173) } {
        param($dev, $disk, $r) $told = (Msgs $r) -match 'not transferred whole'; $ok = $told -and ((Names $dev) -eq '~badsize.bin') -and ((Names $disk) -eq ''); @{ Ok = $ok; Facts = ("device keeps: '{0}'; disk: '{1}'; incomplete told {2}" -f (Names $dev), (Names $disk), $told) } }
    Run-Row 'MOVE-OVR' $true { param($dev, $disk) PutBytes "$dev\a.bin" (RandBytes 120000); Copy-Item -LiteralPath "$dev\a.bin" -Destination "$(Split-Path $dev)\a.ref"; PutText "$disk\a.bin" 'OLD' } { param($id) Keys $id @(0x24, 0x28); Cmd $id 728 @(1, 6) } {
        param($dev, $disk, $r) $ok = (Same "$(Split-Path $dev)\a.ref" "$disk\a.bin") -and ((Names $dev) -eq ''); @{ Ok = $ok; Facts = ("disk a.bin replaced {0}; device left: '{1}'" -f (Same "$(Split-Path $dev)\a.ref" "$disk\a.bin"), (Names $dev)) } }
    Run-Row 'MOVE-MSC-EXISTS' $true { param($dev, $disk) $env:TC_WPD_FAKE_PROTOCOL = 'MSC:'; PutBytes "$dev\a.bin" (RandBytes 120000); PutText "$disk\a.bin" 'OLD' } { param($id) Keys $id @(0x24, 0x28); Cmd $id 728 @(1, 6, 173) } {
        param($dev, $disk, $r) $told = (Msgs $r) -match 'storage drive'; $ok = $told -and ((TextOf "$disk\a.bin") -eq 'OLD') -and ((Names $dev) -eq 'a.bin'); @{ Ok = $ok; Facts = ("refused {0}; disk a.bin '{1}'; device: '{2}'" -f $told, (Tail (TextOf "$disk\a.bin") 20), (Names $dev)) } }

    # ---- disk -> device
    Run-Row 'UP-FILE' $false { param($dev, $disk) PutBytes "$disk\x.bin" (RandBytes 300000) } { param($id) Keys $id @(0x24, 0x28); Cmd $id 727 } {
        param($dev, $disk, $r) $ok = (Same "$disk\x.bin" "$dev\x.bin") -and ((Names $dev) -eq 'x.bin'); @{ Ok = $ok; Facts = ("device x.bin identical {0}; device: {1}" -f (Same "$disk\x.bin" "$dev\x.bin"), (Names $dev)) } }
    Run-Row 'UP-DIR' $false { param($dev, $disk) NewDir "$disk\F\G"; PutText "$disk\F\a.txt" 'A'; PutBytes "$disk\F\G\b.bin" (RandBytes 200000) } { param($id) Keys $id @(0x24, 0x28); Cmd $id 727 } {
        param($dev, $disk, $r) $ok = (Same "$disk\F\a.txt" "$dev\F\a.txt") -and (Same "$disk\F\G\b.bin" "$dev\F\G\b.bin"); @{ Ok = $ok; Facts = ("F\a.txt and F\G\b.bin identical on the device {0}" -f $ok) } }
    Run-Row 'UP-OVR-YES' $false { param($dev, $disk) PutBytes "$disk\x.bin" (RandBytes 150000); PutText "$dev\x.bin" 'OLD' } { param($id) Keys $id @(0x24, 0x28); Cmd $id 727 @(1, 6) } {
        param($dev, $disk, $r) $ok = (Same "$disk\x.bin" "$dev\x.bin") -and ((Names $dev) -eq 'x.bin') -and ((Msgs $r) -match 'Overwrite'); @{ Ok = $ok; Facts = ("replaced {0}; device: {1}" -f (Same "$disk\x.bin" "$dev\x.bin"), (Names $dev)) } }
    Run-Row 'UP-OVR-SKIP' $false { param($dev, $disk) PutBytes "$disk\x.bin" (RandBytes 150000); PutText "$dev\x.bin" 'OLD' } { param($id) Keys $id @(0x24, 0x28); Cmd $id 727 @(1, 173) } {
        param($dev, $disk, $r) $t = TextOf "$dev\x.bin"; @{ Ok = ($t -eq 'OLD' -and (Names $dev) -eq 'x.bin'); Facts = ("device x.bin '{0}'; device: {1}" -f (Tail $t 20), (Names $dev)) } }
    Run-Row 'UP-FAILWRITE' $false { param($dev, $disk) PutBytes "$disk\~failwrite.bin" (RandBytes 150000); PutText "$dev\~failwrite.bin" 'OLD' } { param($id) Keys $id @(0x24, 0x28); Cmd $id 727 @(1, 6, 173) } {
        param($dev, $disk, $r) $t = TextOf "$dev\~failwrite.bin"; $told = (Msgs $r) -match 'cannot be written'; @{ Ok = ($t -eq 'OLD' -and $told -and (Names $dev) -eq '~failwrite.bin'); Facts = ("device file kept '{0}' under its name; error shown {1}; device: {2}" -f (Tail $t 20), $told, (Names $dev)) } }
    Run-Row 'UP-MERGE' $false { param($dev, $disk) NewDir "$dev\F"; PutText "$dev\F\old.txt" 'O'; NewDir "$disk\F"; PutText "$disk\F\new.txt" 'N' } { param($id) Keys $id @(0x24, 0x28); Cmd $id 727 } {
        param($dev, $disk, $r) $n = Names "$dev\F"; @{ Ok = ($n -eq 'new.txt,old.txt' -and (TextOf "$dev\F\new.txt") -eq 'N'); Facts = ("device F: {0}" -f $n) } }
    Run-Row 'UP-MOVE' $false { param($dev, $disk) NewDir "$disk\MD"; PutText "$disk\MD\q.txt" 'Q'; PutBytes "$disk\mv.bin" (RandBytes 100000); Copy-Item -LiteralPath "$disk\mv.bin" -Destination "$(Split-Path $dev)\mv.ref" } { param($id) Keys $id @(0x24, 0x28, 0x2D, 0x2D); Cmd $id 728 } {
        param($dev, $disk, $r) $ok = (Same "$(Split-Path $dev)\mv.ref" "$dev\mv.bin") -and ((TextOf "$dev\MD\q.txt") -eq 'Q') -and ((Names $disk) -eq ''); @{ Ok = $ok; Facts = ("device: {0}; disk left: '{1}'" -f (Names $dev), (Names $disk)) } }

    Run-Row 'MOVE-UP-FAIL' $false { param($dev, $disk) PutBytes "$disk\~failwrite.bin" (RandBytes 150000) } { param($id) Keys $id @(0x24, 0x28); Cmd $id 728 @(1, 173) } {
        param($dev, $disk, $r) $ok = ((Names $disk) -eq '~failwrite.bin') -and ((Names $dev) -eq '') -and ((Msgs $r) -match 'cannot be written'); @{ Ok = $ok; Facts = ("disk keeps: '{0}'; device: '{1}'" -f (Names $disk), (Names $dev)) } }

    Run-Row 'UP-OVR-BADSIZE' $false { param($dev, $disk) PutBytes "$disk\~badsize.bin" (RandBytes 100000); PutText "$dev\~badsize.bin" 'OLD' } { param($id) Keys $id @(0x24, 0x28); Cmd $id 727 @(1, 6, 173) } {
        param($dev, $disk, $r) $t = TextOf "$dev\~badsize.bin"; $told = (Msgs $r) -match 'not transferred whole'; $ok = $told -and $t -eq 'OLD' -and ((Names $dev) -eq '~badsize.bin'); @{ Ok = $ok; Facts = ("rolled back: device '{0}' = '{1}'; incomplete told {2}" -f (Names $dev), (Tail $t 20), $told) } }
    Run-Row 'MOVE-UP-BADSIZE' $false { param($dev, $disk) PutBytes "$disk\~badsize.bin" (RandBytes 100000) } { param($id) Keys $id @(0x24, 0x28); Cmd $id 728 @(1, 173) } {
        param($dev, $disk, $r) $told = (Msgs $r) -match 'not transferred whole'; $ok = $told -and ((Names $disk) -eq '~badsize.bin'); @{ Ok = $ok; Facts = ("disk keeps: '{0}'; device: '{1}'; incomplete told {2}" -f (Names $disk), (Names $dev), $told) } }

    # ---- on the device
    Run-Row 'DEL' $true { param($dev, $disk) NewDir "$dev\F\G"; PutText "$dev\F\c.txt" 'C'; PutText "$dev\F\G\d.txt" 'D'; PutText "$dev\a.txt" 'A'; PutText "$dev\b.txt" 'B' } { param($id) Keys $id @(0x24, 0x28, 0x2D, 0x2D); Cmd $id 729 @(1, 6) } {
        param($dev, $disk, $r) $n = Names $dev; @{ Ok = ($n -eq 'b.txt'); Facts = ("device left: {0}" -f $n) } }
    Run-Row 'DEL-NODELETE' $true { param($dev, $disk) NewDir "$dev\F"; PutText "$dev\F\~nodelete.txt" 'N'; PutText "$dev\F\e.txt" 'E' } { param($id) Keys $id @(0x24, 0x28); Cmd $id 729 @(1, 6, 173) } {
        param($dev, $disk, $r) $n = Names "$dev\F"; $told = (Msgs $r) -match 'cannot be deleted'; @{ Ok = ($told -and $n -match '~nodelete.txt'); Facts = ("F still holds: {0}; error shown {1}" -f $n, $told) } }
    Run-Row 'MKDIR' $true { param($dev, $disk) PutText "$dev\a.txt" 'A' } { param($id) $dlg = Open-ByCmd $id 730; $ctl = Find-Ctl $dlg 210; [void][Drv098f]::SetText($ctl, 'New Folder', 5000); Click-Ok $dlg; Serve $id 20 } {
        param($dev, $disk, $r) @{ Ok = ([IO.Directory]::Exists($LP + "$dev\New Folder")); Facts = ("device: {0}" -f (Names $dev)) } }
    Run-Row 'RENAME' $true { param($dev, $disk) PutBytes "$dev\r.txt" (RandBytes 5000); Copy-Item -LiteralPath "$dev\r.txt" -Destination "$(Split-Path $dev)\r.ref" } { param($id) Keys $id @(0x24, 0x28); $how = Do-Rename $id 's.txt'; $r = Serve $id 20; [void]$r.Messages.Add('rename: ' + $how); $r } {
        param($dev, $disk, $r) $ok = ((Names $dev) -eq 's.txt') -and (Same "$(Split-Path $dev)\r.ref" "$dev\s.txt"); @{ Ok = $ok; Facts = ("device: {0}" -f (Names $dev)) } }
    Run-Row 'RENAME-EXISTS' $true { param($dev, $disk) PutText "$dev\r.txt" 'R'; PutText "$dev\s.txt" 'S' } { param($id) Keys $id @(0x24, 0x28); $how = Do-Rename $id 's.txt'; $r = Serve $id 20 @(2); [void]$r.Messages.Add('rename: ' + $how); $r } {
        param($dev, $disk, $r) $told = (Msgs $r) -match 'already exists'; $ok = $told -and ((TextOf "$dev\r.txt") -eq 'R') -and ((TextOf "$dev\s.txt") -eq 'S'); @{ Ok = $ok; Facts = ("refused {0}; r.txt '{1}', s.txt '{2}'" -f $told, (TextOf "$dev\r.txt"), (TextOf "$dev\s.txt")) } }
    # ---- review 3: the disk panel shows the very folder the (MSC) device presents - a USB stick seen
    # through its drive letter and as a portable device at once; nothing may be lost or nested
    function Run-ARow([string]$Case, [bool]$DevLeft, [string]$DiskSub, [scriptblock]$Setup, [scriptblock]$Act, [scriptblock]$Check) {
        if (-not (Want $Case)) { return }
        $d = $Root + '\' + $Case
        $dev = $d + '\dev'
        NewDir $dev
        $disk = $dev + $DiskSub
        $id = 0; $before = Reports
        $env:TC_WPD_FAKE_PROTOCOL = 'MSC:'
        try {
            & $Setup $dev $disk
            $id = Start-Row $dev $disk $DevLeft $Storage
            [void](Serve $id 8)
            $r = & $Act $id
            $c = & $Check $dev $disk $r
            End-Row $Case $id $null $before; $id = 0
            Row $Case 'RUN' (V $c.Ok) ("{0}; windows: {1}" -f $c.Facts, (Msgs $r))
        }
        catch { Row $Case 'ERROR' 'FAIL' ($_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
        finally { if ($id) { End-Row $Case $id $null $before }; $env:TC_WPD_FAKE_PROTOCOL = '' }
    }
    Run-ARow 'ALIAS-MOVE-FILE' $true '' { param($dev, $disk) PutBytes "$dev\a.bin" (RandBytes 120000); Copy-Item -LiteralPath "$dev\a.bin" -Destination "$(Split-Path $dev)\a.ref" } { param($id) Keys $id @(0x24, 0x28); Cmd $id 728 @(1, 6, 173) } {
        param($dev, $disk, $r) $ok = (Same "$(Split-Path $dev)\a.ref" "$dev\a.bin"); @{ Ok = $ok; Facts = ("a.bin intact {0}; folder: '{1}'" -f $ok, (Names $dev)) } }
    Run-ARow 'ALIAS-MOVE-DIR' $true '' { param($dev, $disk) NewDir "$dev\F"; PutText "$dev\F\x.txt" 'X' } { param($id) Keys $id @(0x24, 0x28); Cmd $id 728 @(1, 6, 173) } {
        param($dev, $disk, $r) $ok = (TextOf "$dev\F\x.txt") -eq 'X'; @{ Ok = $ok; Facts = ("F\x.txt kept {0}; folder: '{1}'" -f $ok, (Names $dev)) } }
    Run-ARow 'ALIAS-MOVE-EMPTYDIR' $true '' { param($dev, $disk) NewDir "$dev\E"; PutText "$dev\keep.txt" 'K' } { param($id) Keys $id @(0x24, 0x28); Cmd $id 728 @(1, 6, 173) } {
        param($dev, $disk, $r) $ok = [IO.Directory]::Exists($LP + "$dev\E"); @{ Ok = $ok; Facts = ("empty folder E still there {0}; folder: '{1}'" -f $ok, (Names $dev)) } }
    Run-ARow 'ALIAS-UP-MOVE-FILE' $false '' { param($dev, $disk) PutBytes "$dev\a.bin" (RandBytes 120000); Copy-Item -LiteralPath "$dev\a.bin" -Destination "$(Split-Path $dev)\a.ref" } { param($id) Keys $id @(0x24, 0x28); Cmd $id 728 @(1, 6, 173) } {
        param($dev, $disk, $r) $ok = (Same "$(Split-Path $dev)\a.ref" "$dev\a.bin") -and ((Msgs $r) -match 'storage drive'); @{ Ok = $ok; Facts = ("a.bin intact and refused as the same drive {0}; folder: '{1}'" -f $ok, (Names $dev)) } }
    Run-ARow 'ALIAS-UP-MOVE-EMPTYDIR' $false '' { param($dev, $disk) NewDir "$dev\E"; PutText "$dev\keep.txt" 'K' } { param($id) Keys $id @(0x24, 0x28); Cmd $id 728 @(1, 6, 173) } {
        param($dev, $disk, $r) $ok = [IO.Directory]::Exists($LP + "$dev\E"); @{ Ok = $ok; Facts = ("empty folder E still there {0}; folder: '{1}'" -f $ok, (Names $dev)) } }
    Run-ARow 'ALIAS-COPY-INTO-SELF' $true '\F' { param($dev, $disk) NewDir "$dev\F"; PutText "$dev\F\x.txt" 'X' } { param($id) Keys $id @(0x24, 0x28); Cmd $id 727 @(1, 6, 173) 60 } {
        param($dev, $disk, $r) $n = 0; $p = "$dev\F"; while ([IO.Directory]::Exists($LP + "$p\F")) { $n++; $p = "$p\F" }; @{ Ok = ($n -le 1 -and (TextOf "$dev\F\x.txt") -eq 'X'); Facts = ("nested F levels created inside F: {0}; F\x.txt kept" -f $n) } }

    # review 4: a folder copied / moved into its OWN SUBFOLDER through the stick's two faces (MSC)
    function Run-BRow([string]$Case, [bool]$DevLeft, [string]$DiskSub, [string]$DevSub, [scriptblock]$Setup, [scriptblock]$Act, [scriptblock]$Check) {
        if (-not (Want $Case)) { return }
        $d = $Root + '\' + $Case
        $dev = $d + '\dev'
        NewDir $dev
        $disk = $dev + $DiskSub
        $id = 0; $before = Reports
        $env:TC_WPD_FAKE_PROTOCOL = 'MSC:'
        try {
            & $Setup $dev $disk
            $id = Start-Row $dev $disk $DevLeft ($Storage + $DevSub)
            [void](Serve $id 8)
            $r = & $Act $id
            $c = & $Check $dev $disk $r
            End-Row $Case $id $null $before; $id = 0
            Row $Case 'RUN' (V $c.Ok) ("{0}; windows: {1}" -f $c.Facts, (Msgs $r))
        }
        catch { Row $Case 'ERROR' 'FAIL' ($_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
        finally { if ($id) { End-Row $Case $id $null $before }; $env:TC_WPD_FAKE_PROTOCOL = '' }
    }
    function Depth-Of([string]$base, [string]$leaf) {
        $all = @(Get-ChildItem -LiteralPath ($LP + $base) -Recurse -Force -ErrorAction SilentlyContinue | Where-Object { $_.Name -eq $leaf })
        $max = 0; $cnt = $all.Count
        foreach ($a in $all) { $n = ($a.FullName.Substring(($LP + $base).Length) -split '\\').Count; if ($n -gt $max) { $max = $n } }
        return @{ Count = $cnt; Max = $max }
    }
    Run-BRow 'REV4-DOWN-COPY-INTO-SUB' $true '\X\Y' '' { param($dev, $disk) NewDir "$dev\X\Y"; PutText "$dev\X\f.txt" 'F' } { param($id) Keys $id @(0x24, 0x28); Cmd $id 727 @(1, 6, 173) 90 } {
        param($dev, $disk, $r) $q = Depth-Of "$dev\X" 'f.txt'; @{ Ok = ($q.Count -le 2); Facts = ("copies of f.txt under X: {0}, deepest at level {1}" -f $q.Count, $q.Max) } }
    Run-BRow 'REV4-DOWN-MOVE-INTO-SUB' $true '\X\Y' '' { param($dev, $disk) NewDir "$dev\X\Y"; PutText "$dev\X\f.txt" 'F' } { param($id) Keys $id @(0x24, 0x28); Cmd $id 728 @(1, 6, 173) 90 } {
        param($dev, $disk, $r) $q = Depth-Of "$dev\X" 'f.txt'; @{ Ok = ($q.Max -le 4 -and $q.Count -eq 1); Facts = ("f.txt copies {0}, deepest at level {1} below X" -f $q.Count, $q.Max) } }
    Run-BRow 'REV4-DOWN-MOVE-INTO-SELF' $true '\F' '' { param($dev, $disk) NewDir "$dev\F"; PutText "$dev\F\x.txt" 'X' } { param($id) Keys $id @(0x24, 0x28); Cmd $id 728 @(1, 6, 173) 60 } {
        param($dev, $disk, $r) $ok = (TextOf "$dev\F\F\x.txt") -eq 'X'; @{ Ok = $ok; Facts = ("F\F\x.txt present {0}; F exists {1}; tree: '{2}'" -f $ok, [IO.Directory]::Exists($LP + "$dev\F"), ((Get-ChildItem -LiteralPath ($LP + $dev) -Recurse -Force | ForEach-Object { $_.FullName.Substring(($LP + $dev).Length) }) -join ' ')) } }
    Run-BRow 'REV4-UP-MOVE-INTO-SELF' $false '' '\F' { param($dev, $disk) NewDir "$dev\F"; PutText "$dev\F\x.txt" 'X' } { param($id) Keys $id @(0x24, 0x28); Cmd $id 728 @(1, 6, 173) 60 } {
        param($dev, $disk, $r) $ok = (TextOf "$dev\F\F\x.txt") -eq 'X'; @{ Ok = $ok; Facts = ("F\F\x.txt present {0}; F exists {1}; tree: '{2}'" -f $ok, [IO.Directory]::Exists($LP + "$dev\F"), ((Get-ChildItem -LiteralPath ($LP + $dev) -Recurse -Force | ForEach-Object { $_.FullName.Substring(($LP + $dev).Length) }) -join ' ')) } }
    Run-BRow 'REV4-UP-COPY-INTO-SUB' $false '' '\X\Y' { param($dev, $disk) NewDir "$dev\X\Y"; PutText "$dev\X\f.txt" 'F' } { param($id) Keys $id @(0x24, 0x28); Cmd $id 727 @(1, 6, 173) 90 } {
        param($dev, $disk, $r) $q = Depth-Of "$dev\X" 'f.txt'; @{ Ok = ($q.Count -le 2); Facts = ("copies of f.txt under X: {0}, deepest at level {1}" -f $q.Count, $q.Max) } }
    Run-BRow 'REV4-UP-MOVE-INTO-SUB' $false '' '\X\Y' { param($dev, $disk) NewDir "$dev\X\Y"; PutText "$dev\X\f.txt" 'F' } { param($id) Keys $id @(0x24, 0x28); Cmd $id 728 @(1, 6, 173) 90 } {
        param($dev, $disk, $r) $q = Depth-Of "$dev\X" 'f.txt'; @{ Ok = ($q.Max -le 4 -and $q.Count -eq 1); Facts = ("f.txt copies {0}, deepest at level {1} below X" -f $q.Count, $q.Max) } }

    function AllTexts([string]$d) { return ((@(Get-ChildItem -LiteralPath ($LP + $d) -Recurse -File -Force -ErrorAction SilentlyContinue | ForEach-Object { [IO.File]::ReadAllText($_.FullName) }) | Sort-Object) -join ',') }
    function CaseSens([string]$d) { & fsutil.exe file setCaseSensitiveInfo $d enable | Out-Null }
    # disk -> device (MTP): "A.txt" and "a.txt" in a case-sensitive disk folder, Move with "All": both contents must survive
    Run-Row 'REV5-UP-CASE' $false { param($dev, $disk) CaseSens $disk; PutText "$disk\A.txt" 'AAA'; PutText "$disk\a.txt" 'bbb' } { param($id) Keys $id @(0x24, 0x28, 0x2D, 0x2D); Cmd $id 728 @(1, 185, 173) } {
        param($dev, $disk, $r) $all = (AllTexts $dev) + '|' + (AllTexts $disk); $ok = ($all -match 'AAA') -and ($all -match 'bbb'); @{ Ok = $ok; Facts = ("dev: '{0}' [{1}]; disk: '{2}' [{3}]" -f (Names $dev), (AllTexts $dev), (Names $disk), (AllTexts $disk)) } }
    # same with Yes (one by one) instead of All
    Run-Row 'REV5-UP-CASE-YES' $false { param($dev, $disk) CaseSens $disk; PutText "$disk\A.txt" 'AAA'; PutText "$disk\a.txt" 'bbb' } { param($id) Keys $id @(0x24, 0x28, 0x2D, 0x2D); Cmd $id 728 @(1, 6, 173) } {
        param($dev, $disk, $r) $all = (AllTexts $dev) + '|' + (AllTexts $disk); $ok = ($all -match 'AAA') -and ($all -match 'bbb'); @{ Ok = $ok; Facts = ("dev: '{0}' [{1}]; disk: '{2}' [{3}]" -f (Names $dev), (AllTexts $dev), (Names $disk), (AllTexts $disk)) } }
    # device -> disk: a device name equal to the 8.3 short name the disk gives the first file written (rule 103)
    Run-Row 'REV5-DOWN-83B' $true { param($dev, $disk) PutText "$dev\ABCDEF~1.TXT" 'SHORT'; PutText "$dev\abcdef xyz.txt" 'LONG' } { param($id) Keys $id @(0x24, 0x28, 0x2D, 0x2D); Cmd $id 728 @(1, 185, 173) } {
        param($dev, $disk, $r) $all = (AllTexts $dev) + '|' + (AllTexts $disk); $ok = ($all -match 'SHORT') -and ($all -match 'LONG'); @{ Ok = $ok; Facts = ("dev: '{0}' [{1}]; disk: '{2}' [{3}]; dir /x: {4}" -f (Names $dev), (AllTexts $dev), (Names $disk), (AllTexts $disk), ((& cmd.exe /c "dir /x `"$disk`"" | Select-String 'TXT') -join ' / ')) } }
    Run-Row 'REV5-DOWN-83C' $true { param($dev, $disk) PutText "$dev\ABCDEF~1.TXT" 'SHORT'; PutText "$dev\abcdef!xyz.txt" 'LONG' } { param($id) Keys $id @(0x24, 0x28, 0x2D, 0x2D); Cmd $id 728 @(1, 185, 173) } {
        param($dev, $disk, $r) $all = (AllTexts $dev) + '|' + (AllTexts $disk); $ok = ($all -match 'SHORT') -and ($all -match 'LONG'); @{ Ok = $ok; Facts = ("dev: '{0}' [{1}]; disk: '{2}' [{3}]; dir /x: {4}" -f (Names $dev), (AllTexts $dev), (Names $disk), (AllTexts $disk), ((& cmd.exe /c "dir /x `"$disk`"" | Select-String 'TXT') -join ' / ')) } }

    # feature 434: a folder holding an object the device cannot describe (seam ~failprops) - opened with
    # Enter (posted: a box inside a sent key would block the probe), and refreshed while shown
    Run-Row 'LIST-FAIL' $true { param($dev, $disk) NewDir "$dev\F"; PutText "$dev\F\~failprops.txt" 'P'; PutText "$dev\F\ok.txt" 'O' } {
        param($id) Keys $id @(0x24, 0x28); $l = Get-LeftList $id
        [void][Drv098f]::PostMessageW($l, 0x0100, [IntPtr]0x0D, [IntPtr]1); [void][Drv098f]::PostMessageW($l, 0x0101, [IntPtr]0x0D, [IntPtr]0xC0000001)
        $r = Serve $id 20; [void]$r.Messages.Add('location: ' + (Get-Loc $id)); $r } {
        param($dev, $disk, $r) ListFailCheck $r $Storage }
    Run-Row 'LIST-FAIL-REFRESH' $true { param($dev, $disk) NewDir "$dev\F"; PutText "$dev\F\ok.txt" 'O' } {
        param($id) $f = $Root + '\LIST-FAIL-REFRESH\dev\F\~failprops.txt'; PutText $f 'P'
        $r = Cmd $id 724 @(1) 20; [void]$r.Messages.Add('location: ' + (Get-Loc $id)); $r } {
        param($dev, $disk, $r) ListFailCheck $r $Storage } ($Storage + '\F')
    Run-Row 'LEVEL' $true { param($dev, $disk) PutText "$dev\a.txt" 'A' } { param($id) Keys $id @(0x24, 0x28); Cmd $id 729 @(1, 6) } {
        param($dev, $disk, $r) $told = (Msgs $r) -match 'Only files and folders'; @{ Ok = ($told -and (Names $dev) -eq 'a.txt'); Facts = ("refused {0}; device: {1}" -f $told, (Names $dev)) } } 'pd:\TC Fake Device'
}
catch { Out ('PROBE ERROR: ' + $_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
finally {
    foreach ($p in @($Started)) { if (Test-Alive $p) { Stop-Process -Id $p -Force } }
    Start-Sleep -Milliseconds 600
    $env:TC_WPD_FAKE_DEVICE = $oldFake
    $env:TC_WPD_FAKE_PROTOCOL = ''
    if ($Portable) {
        $keyAfter = KeyHash
        $restored = ($keyAfter -eq $keyBefore)
        Row 'REGISTRY' 'CHECK' (V $restored) ("the installed edition's key untouched by the portable copy: SHA-256 before {0} / after {1}" -f $keyBefore, $keyAfter)
    }
    else {
        $restored = Restore-Reg $backup $existed
        if ($restored -and (Test-Path -LiteralPath $backup)) { Remove-Item -LiteralPath $backup -Force }
    }
    try { if ([IO.Directory]::Exists($LP + $Root)) { [IO.Directory]::Delete($LP + $Root, $true) } } catch { Out ('Fixture: ' + $_.Exception.Message) }
    $np = @($script:Rows | Where-Object { $_.Verdict -eq 'PASS' }).Count
    $nf = @($script:Rows | Where-Object { $_.Verdict -eq 'FAIL' }).Count
    $nn = @($script:Rows | Where-Object { $_.Verdict -eq 'NOT DRIVEN' }).Count
    Out ''
    Out ("Rows: PASS {0}, FAIL {1}, NOT DRIVEN {2}. Left running: {3}; fixture removed: {4}; registry restored+identical: {5}" -f $np, $nf, $nn, @($Started | Where-Object { Test-Alive $_ }).Count, (-not [IO.Directory]::Exists($LP + $Root)), $restored)
    if ($OutFile) { [IO.File]::WriteAllLines($OutFile, [string[]]$script:Lines, (New-Object Text.ASCIIEncoding)) }
}
exit $nf

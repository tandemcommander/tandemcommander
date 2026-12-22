<#
.SYNOPSIS
    The Google Drive folder read by utils\sqlite.dll (feature 532, GUI probe).
.DESCRIPTION
    Every row starts the program with USERPROFILE set to a fixture folder under %TEMP%, so that
    %LOCALAPPDATA%\Google\Drive\...\sync_config.db is the fixture's, never the real one, opens the
    Alt+F1 menu and reads the drive list through the seam TC_PROBE_DRIVES_DUMP (Debug build).
      GOOD    user_default\sync_config.db - Google Drive is offered; choosing it opens the folder
              (a name with diacritics)
      WAL     the same, database in WAL mode
      OLD     the older place, Google\Drive\sync_config.db
      NOROW   no record of the folder - not offered
      BAD     a damaged database - not offered, no crash
      ABSENT  no database - not offered (control: the entry really comes from the database)
      DLL     the version resource and sqlite3_libversion of the DLL agree
    Run through tools\run_on_hidden_desktop.ps1. Backs up and restores the registry key. Exit = FAIL rows.
.NOTES
    Windows PowerShell 5.1; pure ASCII.
#>
[CmdletBinding()]
param([Parameter(Mandatory = $true)][string]$Exe, [string]$Label = '', [string]$OutFile)
$ErrorActionPreference = 'Stop'
$Exe = (Resolve-Path -LiteralPath $Exe).Path
if (@(Get-Process tandemcommander -ErrorAction SilentlyContinue).Count) { Write-Output 'REFUSED: tandemcommander.exe already runs'; exit 99 }
. (Join-Path $PSScriptRoot '..\..\098-long-path-overruns\probe\fix_probe_lib.ps1')
$Root = $TempRoot + '\tcgd532'
$StartDir = $Root + '\start'
$RealProfile = $env:USERPROFILE
$Drive = $Root + '\M' + [char]0x16F + 'j disk'

function Google-Items([string]$File) {
    if (-not (Test-Path -LiteralPath $File)) { return $null }
    $t = [IO.File]::ReadAllText($File, [Text.Encoding]::UTF8)
    $cur = $null
    foreach ($l in ($t -split "`r`n")) {
        if ($l -match '^BUILD bar=(\d)') { if ($Matches[1] -eq '0') { $cur = New-Object Collections.ArrayList } else { $cur = $null }; if ($null -ne $cur) { $script:Last = $cur }; continue }
        if ($null -ne $cur -and $l -match '^ALL idx=(\d+) type=(\d+) text=(.*)$') { [void]$cur.Add([pscustomobject]@{ Type = [int]$Matches[2]; Text = ($Matches[3] -replace '^.*\t', '') }) }
    }
    return , $script:Last
}
function MenuKey([IntPtr]$M, [int]$Vk) {
    [void][Drv098f]::PostMessageW($M, 0x0100, [IntPtr]$Vk, [IntPtr]1); [void][Drv098f]::PostMessageW($M, 0x0101, [IntPtr]$Vk, [IntPtr]0xC0000001)
    Start-Sleep -Milliseconds 120
}
function Run-Row([string]$Name, [string]$Kind, [string]$Rel, [bool]$Expect) {
    $prof = $Root + '\p_' + $Name
    foreach ($d in 'AppData\Local', 'AppData\Roaming', 'Documents', 'Desktop') { NewDir ($prof + '\' + $d) }
    if ($Kind) {
        & python -I (Join-Path $PSScriptRoot 'mkdb532.py') $Kind ($prof + '\AppData\Local\Google\Drive\' + $Rel) $Drive
        if ($LASTEXITCODE) { throw 'mkdb532.py failed' }
    }
    $dump = $Root + '\dump_' + $Name + '.txt'; $script:Last = $null
    $env:TC_PROBE_DRIVES_DUMP = $dump; $id = 0
    try {
        $env:USERPROFILE = $prof
        try { $id = Start-Tc $StartDir } finally { $env:USERPROFILE = $RealProfile }
        Post-Cmd (Get-Main $id) 707   # CM_LCHANGEDRIVE
        $m = [IntPtr]::Zero; $sw = [Diagnostics.Stopwatch]::StartNew()
        while ($sw.Elapsed.TotalSeconds -lt 15 -and $m -eq [IntPtr]::Zero -and (Test-Alive $id)) {
            $x = @(Get-Tops $id | Where-Object { [Drv098f]::Cls($_) -eq 'PopupMenuClass' }) | Select-Object -First 1
            if ($x) { $m = $x } else { Start-Sleep -Milliseconds 100 }
        }
        Start-Sleep -Milliseconds 400
        $items = Google-Items $dump
        $pos = -1; for ($i = 0; $null -ne $items -and $i -lt $items.Count; $i++) { if ($items[$i].Type -eq $TypeGoogle) { $pos = $i } }
        $loc = ''
        if ($m -ne [IntPtr]::Zero) {
            if ($pos -ge 0) { MenuKey $m 0x24; for ($i = 0; $i -lt $pos; $i++) { MenuKey $m 0x28 }; MenuKey $m 0x0D } else { MenuKey $m 0x1B }
            Start-Sleep -Milliseconds 900
        }
        $loc = Get-Loc $id
        $fatal = Fatal-Win $id
        $ok = $m -ne [IntPtr]::Zero -and $null -ne $items -and $items.Count -gt 3 -and -not $fatal -and (($pos -ge 0) -eq $Expect)
        if ($Expect) { $ok = $ok -and $loc -ceq $Drive } else { $ok = $ok -and $loc -ceq $StartDir }
        $n = 0; if ($null -ne $items) { $n = $items.Count }
        Row $Name 'RUN' (V $ok) ("menu {0}, items {1}, Google Drive at {2}, panel '{3}', fatal {4}" -f ($m -ne [IntPtr]::Zero), $n, $pos, (Esc $loc), $(if ($fatal) { $fatal } else { 'none' }))
        Stop-Tc $id; $id = 0
    }
    finally { if ($id) { Kill-Mine $id }; Remove-Item Env:\TC_PROBE_DRIVES_DUMP -ErrorAction SilentlyContinue }
}

$TypeGoogle = @{}; $k = 0
$enum = [IO.File]::ReadAllText((Join-Path $PSScriptRoot '..\..\..\src\drivelst.h'))
if ($enum -notmatch '(?s)enum\s+CDriveTypeEnum\s*\{(.*?)\}') { throw 'CDriveTypeEnum not found' }
foreach ($l in ($Matches[1] -split "`n")) { if ($l -match '^\s*(drvt\w+)') { $TypeGoogle[$Matches[1]] = $k; $k++ } }
$TypeGoogle = $TypeGoogle['drvtGoogleDrive']

$backup = Join-Path $env:TEMP 'tc532_backup.reg'
$existed = Backup-Reg $backup
$restored = $false; $nf = 0
try {
    if ([IO.Directory]::Exists($LP + $Root)) { [IO.Directory]::Delete($LP + $Root, $true) }
    NewDir $StartDir; NewDir $Drive; Set-Config
    & reg.exe add "$RegKey\Settings\Configuration" /v 'Change Drive Show Cloud Storages' /t REG_DWORD /d 1 /f | Out-Null
    $dll = Join-Path (Split-Path -Parent $Exe) 'utils\sqlite.dll'
    Out ("gdrive532 probe {0}; {1}; type {2}; {3}" -f $Label, $Exe, $TypeGoogle, (Get-Date -Format 'yyyy-MM-dd HH:mm'))
    $lib = & python -I -c "import ctypes,sys; d=ctypes.CDLL(sys.argv[1]); d.sqlite3_libversion.restype=ctypes.c_char_p; print(d.sqlite3_libversion().decode())" $dll
    $res = (Get-Item -LiteralPath $dll).VersionInfo.FileVersion
    Row 'DLL' 'VER' (V ($lib -and $lib -ceq $res)) ("library {0}, resource {1}" -f $lib, $res)
    Run-Row 'GOOD' 'good' 'user_default\sync_config.db' $true
    Run-Row 'WAL' 'wal' 'user_default\sync_config.db' $true
    Run-Row 'OLD' 'good' 'sync_config.db' $true
    Run-Row 'NOROW' 'norow' 'user_default\sync_config.db' $false
    Run-Row 'BAD' 'bad' 'user_default\sync_config.db' $false
    Run-Row 'ABSENT' '' '' $false
}
catch { Row 'PROBE' 'ERROR' 'FAIL' ($_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
finally {
    $env:USERPROFILE = $RealProfile
    foreach ($p in @($Started)) { if (Test-Alive $p) { Stop-Process -Id $p -Force } }
    Start-Sleep -Milliseconds 500
    $restored = Restore-Reg $backup $existed
    if ($restored -and (Test-Path -LiteralPath $backup)) { Remove-Item -LiteralPath $backup -Force }
    try { if ([IO.Directory]::Exists($LP + $Root)) { [IO.Directory]::Delete($LP + $Root, $true) } } catch { Out ('Fixture: ' + $_.Exception.Message) }
    $nf = @($script:Rows | Where-Object { $_.Verdict -eq 'FAIL' }).Count
    Out ("Rows: PASS {0}, FAIL {1}; fixture removed: {2}; registry restored+identical: {3}" -f @($script:Rows | Where-Object { $_.Verdict -eq 'PASS' }).Count, $nf, (-not [IO.Directory]::Exists($LP + $Root)), $restored)
    if ($OutFile) { [IO.File]::WriteAllLines($OutFile, [string[]]$script:Lines, (New-Object Text.ASCIIEncoding)) }
}
exit $nf

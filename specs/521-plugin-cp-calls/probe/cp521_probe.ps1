<#
.SYNOPSIS
    Feature 521 probe: the plug-ins whose code changed with the guard of code-page Windows calls still
    open and pack files named outside the code page (the renamed open functions of the viewers, the
    wide icon and library loads, the Debug handle tracker's new wide twins).

.DESCRIPTION
    Rows (each in its own fixture folder under %TEMP%\tc521probe; the left panel shows that folder, Home,
    Down focuses its only file):
      VIEW-CODE  F3 (742) on <Chinese>.cpp      PASS = a plug-in viewer window (not the internal
                 viewer's class) whose title names the file; no message
      VIEW-MD    F3 on <Chinese>.md             (MD View)
      VIEW-CSV   F3 on <Czech>.csv              (DB Viewer)
      VIEW-PNG   F3 on <Czech>.png              (PictView)
      ZIP-PACK   F5 (727) of <Chinese>.txt into the archive <Czech folder>\t.zip shown in the right
                 panel; the dialogs answered OK. PASS = the archive holds seed.txt and the file
      END rows   the program exits with 0, no stray window, no new bug report, and (Debug) no
                 "monitored handles remained opened" message
      NOT DRIVEN FTPS-FOLDER (the FTP plug-in loads OpenSSL from a program folder named outside the
                 code page: needs an FTPS server) - owed to a person. SFX-ICON and SFX-SETTINGS (ZIP:
                 the self-extractor's icon change and its settings Export / Import) are unreachable in
                 the shipped build: no .sfx package ships (plugins\zip has no sfx folder), so the
                 option is disabled and Create SFX says no package is installed (features 106, 212) -
                 recorded, owed to nobody.
    MUST run through tools\run_on_hidden_desktop.ps1. Registry exported, restored and verified.
    Exit code = number of FAIL rows.
#>
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$Exe,
    [string]$Label,
    [string]$OutFile,
    [string[]]$Only
)
$ErrorActionPreference = 'Stop'
$Exe = (Resolve-Path -LiteralPath $Exe).Path
if ($Only) { $Only = @($Only | ForEach-Object { $_ -split ',' } | ForEach-Object { $_.Trim() } | Where-Object { $_ }) }
function Want([string]$n) { return (-not $Only) -or (@($Only | Where-Object { $n -like ($_ + '*') }).Count -gt 0) }
# a copy of the normal edition shares the probe's registry key; the portable edition (README-portable.txt
# next to its program) keeps its own hive and is no conflict. Checked before and during every row.
$script:ProbePids = New-Object System.Collections.ArrayList
function Foreign-Copies {
    return @(Get-Process tandemcommander -ErrorAction SilentlyContinue | Where-Object {
            $_.Id -notin $script:ProbePids -and -not ($_.Path -and (Test-Path -LiteralPath (Join-Path (Split-Path $_.Path) 'README-portable.txt')))
        })
}
function Guard { $f = Foreign-Copies; if ($f.Count) { throw ('FOREIGN: a normal-edition tandemcommander.exe started (pid ' + $f[0].Id + ') - the probe stops without touching the key') } }
if ((Foreign-Copies).Count) { Write-Output 'REFUSED: a normal-edition tandemcommander.exe already runs'; exit 99 }

. (Join-Path $PSScriptRoot '..\..\098-long-path-overruns\probe\fix_probe_lib.ps1')
# Windows PowerShell started from PowerShell 7 may not load the module of Get-FileHash (the registry
# check of Restore-Reg): the same SHA-256 through .NET
if (-not (Get-Command Get-FileHash -ErrorAction SilentlyContinue)) {
    function global:Get-FileHash([string]$LiteralPath) {
        $s = [IO.File]::OpenRead($LiteralPath)
        try { $h = [Security.Cryptography.SHA256]::Create().ComputeHash($s) } finally { $s.Dispose() }
        return [pscustomobject]@{ Hash = (($h | ForEach-Object { $_.ToString('X2') }) -join '') }
    }
}
Add-Type -AssemblyName System.IO.Compression
Add-Type -AssemblyName System.IO.Compression.FileSystem
Add-Type -AssemblyName System.Drawing
$Root = $TempRoot + '\tc521probe'
$StartDir = $Root + '\start'
$NameZH = [string][char]0x4E2D + [char]0x6587 + [char]0x6587 + [char]0x4EF6
$NameCZ = 'Zlu' + [char]0x0165 + 'ou' + [char]0x010D + 'k' + [char]0x00FD + ' k' + [char]0x016F + [char]0x0148
$FolderCZ = 'Z' + [char]0x00E1 + 'lohy'
$InternalViewer = "Salamander's Viewer Window"

function Zip-Entries([string]$Zip) {
    $z = [IO.Compression.ZipFile]::OpenRead($Zip)
    try { return @($z.Entries | ForEach-Object { $_.FullName }) } finally { $z.Dispose() }
}

function Start-Row([string]$Left, [string]$Right) {
    Guard
    $a = @('-t', 'T521', '-l', ('"{0}"' -f $Left), '-r', ('"{0}"' -f $Right), '-p', '1')
    $p = Start-Process -FilePath $Exe -ArgumentList $a -PassThru
    [void]$Started.Add($p.Id); [void]$script:ProbePids.Add($p.Id); [void]$p.Handle; $script:Procs[$p.Id] = $p
    $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($sw.Elapsed.TotalSeconds -lt 60 -and (Test-Alive $p.Id) -and (Get-Main $p.Id) -eq [IntPtr]::Zero) { Start-Sleep -Milliseconds 100 }
    if ((Get-Main $p.Id) -eq [IntPtr]::Zero) { throw 'the program did not show its main window' }
    try { [void]$p.WaitForInputIdle(30000) } catch { }
    [void][Drv098f]::Send((Get-Main $p.Id), 0, 0, 0, 20000)
    Start-Sleep -Milliseconds 2000
    [void](Serve $p.Id 10)
    return $p.Id
}

# F3 on the focused item: (class, title) of the viewer window, or a message's text
function View-Focused([int]$Id) {
    $w = Open-ByCmd $Id 742 20
    if ($w -eq [IntPtr]::Zero) { return @('<none>', '<no viewer window>') }
    Start-Sleep -Milliseconds 1500
    Guard
    $cls = [Drv098f]::Cls($w)
    $d = WinDesc $w
    if ($d -match $FatalRx) { return @('<fatal>', $d) }
    if ($cls -eq '#32770') { Click-Ok $w; return @($cls, ('<message> ' + $d)) }
    $t = [Drv098f]::Txt($w)
    [void][Drv098f]::PostMessageW($w, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero)
    Start-Sleep -Milliseconds 1000
    return @($cls, $t)
}

function Run-View([string]$Case, [string]$FileName, [scriptblock]$Make) {
    if (-not (Want $Case)) { return }
    $d = $Root + '\' + $Case
    NewDir $d
    & $Make ($d + '\' + $FileName)
    $id = 0; $before = Reports
    try {
        $id = Start-Row $d $StartDir
        Key $id 0x24; Key $id 0x28
        Start-Sleep -Milliseconds 500
        $v = View-Focused $id
        $r = Serve $id 10
        $ok = ($v[0] -ne $InternalViewer) -and ($v[0] -notmatch '^<') -and ($v[0] -ne '#32770') -and
              ($v[1] -like ('*' + $FileName + '*')) -and ($r.Messages.Count -eq 0)
        Row $Case 'RUN' (V $ok) ("viewer class '{0}'; title '{1}'; windows after: {2}" -f $v[0], (Tail $v[1] 120), (Msgs $r))
        End-Row $Case $id $null $before; $id = 0
    }
    catch { Row $Case 'ERROR' 'FAIL' ($_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
    finally { if ($id) { End-Row $Case $id $null $before } }
}

function Run-Pack {
    $Case = 'ZIP-PACK'
    if (-not (Want $Case)) { return }
    $d = $Root + '\' + $Case
    $src = $d + '\src'
    $arcDir = $d + '\' + $FolderCZ
    NewDir $src; NewDir $arcDir
    $file = $NameZH + '.txt'
    [IO.File]::WriteAllText($LP + $src + '\' + $file, 'F')
    $seedDir = $d + '\seed'; NewDir $seedDir; [IO.File]::WriteAllText($LP + $seedDir + '\seed.txt', 'S')
    $zip = $arcDir + '\t.zip'
    [IO.Compression.ZipFile]::CreateFromDirectory($seedDir, $zip)
    $id = 0; $before = Reports
    try {
        $id = Start-Row $src $zip
        Key $id 0x24; Key $id 0x28
        Start-Sleep -Milliseconds 500
        Post-Cmd (Get-Main $id) 727
        $r = Serve $id 40 @(1, 6)
        End-Row $Case $id $null $before; $id = 0
        $entries = @(Zip-Entries $zip)
        $ok = ($entries -contains 'seed.txt') -and ($entries -contains $file) -and -not $r.Fatal
        Row $Case 'RUN' (V $ok) ("zip entries: {0}; windows: {1}" -f (($entries | ForEach-Object { Esc $_ }) -join ', '), (Msgs $r))
    }
    catch { Row $Case 'ERROR' 'FAIL' ($_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
    finally { if ($id) { End-Row $Case $id $null $before } }
}

$backup = Join-Path $env:TEMP 'tc521_backup.reg'
$existed = Backup-Reg $backup
$restored = $false; $nf = 0
try {
    if ([IO.Directory]::Exists($LP + $Root)) { [IO.Directory]::Delete($LP + $Root, $true) }
    NewDir $StartDir
    Set-Config
    Out ("cp521_probe (feature 521) {0}" -f $Label)
    Out ("Program : {0}" -f $Exe)
    Out ("Date    : {0}; registry key existed {1}; ACP {2}" -f (Get-Date -Format 'yyyy-MM-dd HH:mm'), $existed, [Drv098f]::GetACP())
    Out ''
    Run-View 'VIEW-CODE' ($NameZH + '.cpp') { param($p) [IO.File]::WriteAllText($LP + $p, "int main()`r`n{`r`n    return 0;`r`n}`r`n") }
    Run-View 'VIEW-MD' ($NameZH + '.md') { param($p) [IO.File]::WriteAllText($LP + $p, "# Title`r`n`r`nText.`r`n") }
    Run-View 'VIEW-CSV' ($NameCZ + '.csv') { param($p) [IO.File]::WriteAllText($LP + $p, "a,b`r`n1,2`r`n3,4`r`n") }
    Run-View 'VIEW-PNG' ($NameCZ + '.png') {
        param($p)
        $bmp = New-Object Drawing.Bitmap 16, 16
        try {
            for ($x = 0; $x -lt 16; $x++) { for ($y = 0; $y -lt 16; $y++) { $bmp.SetPixel($x, $y, [Drawing.Color]::FromArgb(255, 16 * $x, 16 * $y, 128)) } }
            $ms = New-Object IO.MemoryStream
            $bmp.Save($ms, [Drawing.Imaging.ImageFormat]::Png)
            [IO.File]::WriteAllBytes($LP + $p, $ms.ToArray())
        }
        finally { $bmp.Dispose() }
    }
    Run-Pack
    foreach ($nd in @(
            @('FTPS-FOLDER', 'the FTP plug-in loads OpenSSL from a program folder named outside the code page - needs an FTPS server; owed to a person'),
            @('SFX-ICON', 'ZIP: a self-extractor with another icon - unreachable in the shipped build (no .sfx package ships, the option is disabled)'),
            @('SFX-SETTINGS', 'ZIP: Export / Import of the self-extractor settings - unreachable in the shipped build (no .sfx package ships)'))) {
        if (Want $nd[0]) { Row $nd[0] 'RUN' 'NOT DRIVEN' $nd[1] }
    }
}
catch { Out ('PROBE ERROR: ' + $_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
finally {
    foreach ($p in @($Started)) { if (Test-Alive $p) { Stop-Process -Id $p -Force } }
    Start-Sleep -Milliseconds 600
    if ((Foreign-Copies).Count) { Out 'Registry: NOT restored - a normal-edition copy runs now (its key stays as it is); backup kept'; $restored = $false }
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

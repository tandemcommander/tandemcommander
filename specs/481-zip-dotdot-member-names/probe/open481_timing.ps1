<#
.SYNOPSIS
    Feature 481, SC-006: how long opening a ZIP of 100,000 members takes in the program (the panel's
    Change Directory into the archive), 5 times; prints the times and the median.

.DESCRIPTION
    Fixture %TEMP%\tc481t\big481.zip (100,000 empty stored members "d<nnn>/file<nnnnnn>.txt", made by
    Python). The left panel starts in the fixture folder; each run: Change Directory (862) to the
    archive, OK, wait until the dialog is gone and the main window answers WM_NULL, check the panel's
    location; then back to the folder. Run it once per zip.spl (swap the plug-in between runs).
    MUST run through tools\run_on_hidden_desktop.ps1. Registry exported, restored and verified.

.NOTES
    Windows PowerShell 5.1; pure ASCII. Uses specs\098-long-path-overruns\probe\fix_probe_lib.ps1.
#>
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$Exe,
    [string]$Python = 'python',
    [string]$Label,
    [string]$Lib
)
$ErrorActionPreference = 'Stop'
$Exe = (Resolve-Path -LiteralPath $Exe).Path
$Here = Split-Path -Parent $MyInvocation.MyCommand.Path
$others = @(Get-Process tandemcommander -ErrorAction SilentlyContinue)
if ($others.Count) { Write-Output 'REFUSED: tandemcommander.exe already runs'; exit 99 }
if (-not $Lib) { $Lib = Join-Path $Here '..\..\098-long-path-overruns\probe\fix_probe_lib.ps1' }
. $Lib
$Root = $TempRoot + '\tc481t'
$StartDir = $Root + '\start'
$Arc = $Root + '\big481.zip'

$backup = Join-Path $env:TEMP 'tc481t_backup.reg'
$existed = Backup-Reg $backup
$restored = $false
try {
    if (-not [IO.File]::Exists($Arc)) {
        NewDir $StartDir
        $code = "import zipfile,sys`nz=zipfile.ZipFile(sys.argv[1],'w',zipfile.ZIP_STORED)`nfor i in range(100000):`n    z.writestr('d%03d/file%06d.txt'%(i%1000,i),b'')`nz.close()"
        $py = $Root + '\mkbig.py'
        [IO.File]::WriteAllText($py, $code, (New-Object Text.ASCIIEncoding))
        & $Python -I $py $Arc
        if ($LASTEXITCODE -ne 0) { throw 'fixture failed' }
    }
    Set-Config
    Out ("open481_timing {0}; archive {1} bytes" -f $Label, (Get-Item -LiteralPath $Arc).Length)
    $id = Start-Tc $Root
    $times = @()
    for ($run = 1; $run -le 5; $run++) {
        $dlg = Open-ByCmd $id 862
        if ($dlg -eq [IntPtr]::Zero) { throw 'Change Directory (862) opened no window' }
        $ctl = Find-Ctl $dlg 210
        [void][Drv098f]::SetText($ctl, $Arc, 5000)
        $sw = [Diagnostics.Stopwatch]::StartNew()
        Click-Ok $dlg
        while ([Drv098f]::IsWindow($dlg) -and $sw.Elapsed.TotalSeconds -lt 120) { Start-Sleep -Milliseconds 5 }
        [void][Drv098f]::Send((Get-Main $id), 0, 0, 0, 120000)
        $ms = $sw.Elapsed.TotalMilliseconds
        $loc = Get-Loc $id
        $ok = $loc.StartsWith($Arc, [StringComparison]::OrdinalIgnoreCase)
        Out ("run {0}: {1:F0} ms; panel at {2}; opened {3}" -f $run, $ms, (Tail $loc 60), $ok)
        if (-not $ok) { throw 'the archive did not open' }
        $times += $ms
        [void](Do-ChangeDir $id $StartDir)
        [void][Drv098f]::Send((Get-Main $id), 0, 0, 0, 120000)
        Start-Sleep -Milliseconds 500
    }
    $sorted = @($times | Sort-Object)
    Out ("median {0:F0} ms (min {1:F0}, max {2:F0})" -f $sorted[2], $sorted[0], $sorted[4])
    Stop-Tc $id
}
catch { Out ('ERROR: ' + $_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
finally {
    foreach ($p in @($Started)) { if (Test-Alive $p) { Stop-Process -Id $p -Force } }
    Start-Sleep -Milliseconds 600
    $restored = Restore-Reg $backup $existed
    if ($restored -and (Test-Path -LiteralPath $backup)) { Remove-Item -LiteralPath $backup -Force }
    Out ("registry restored+identical: {0}" -f $restored)
}

# Feature 515: runs inside Windows Sandbox (the LogonCommand of the .wsb run_sandbox.ps1 writes).
# Read-only maps: C:\map\repo (the repository), C:\map\rel (a build tree); writable: C:\map\out.
# A fresh configuration (.txt opens the internal viewer), LongPathsEnabled 1, WER local dumps;
# phase A without page heap, phase B with full page heap, phase C with LongPathsEnabled 0.
# Clipboard rows run here (the Sandbox has its own clipboard). Ends with DONE and a shutdown.
param([string]$Phases = 'A,B,C', [string]$RowsB = '')
$ErrorActionPreference = 'Continue'
$out = 'C:\map\out'
$probe = 'C:\map\repo\specs\515-viewer-close-in-box\probe\hcf3_probe.ps1'
function L([string]$s) { Add-Content -LiteralPath "$out\sbx_log.txt" -Value ('{0:HH:mm:ss} {1}' -f (Get-Date), $s) }
function Probe([string]$Label, [string]$Only, [int]$Repeat) {
    L ("probe $Label start (LongPathsEnabled " + (Get-ItemProperty HKLM:\SYSTEM\CurrentControlSet\Control\FileSystem).LongPathsEnabled + ')')
    & powershell -NoProfile -ExecutionPolicy Bypass -File $probe -Exe $exe -Repo C:\map\repo -Label $Label -OutFile "$out\$Label.txt" -Only $Only -Repeat $Repeat -Clipboard -KeepReports "$out\reports" -Wait 10 *> "$out\$Label.console.txt"
    L ("probe $Label exit $LASTEXITCODE")
}
L 'start'
try {
    $exe = 'C:\TC\tandemcommander.exe'
    & robocopy C:\map\rel C:\TC /E /NFL /NDL /NJH /NJS | Out-Null
    L ('exe exists ' + (Test-Path $exe) + '; version ' + (Get-Item $exe).VersionInfo.FileVersion)
    $wv = Get-ItemProperty 'HKLM:\SOFTWARE\WOW6432Node\Microsoft\EdgeUpdate\Clients\{F3017226-FE2A-4295-8BDF-00C3A9A7E4C5}' -ErrorAction SilentlyContinue
    L ('WebView2 runtime: ' + $(if ($wv) { $wv.pv } else { 'not registered' }) + '; ACP ' + (Get-ItemProperty HKLM:\SYSTEM\CurrentControlSet\Control\Nls\CodePage).ACP)
    Set-ItemProperty HKLM:\SYSTEM\CurrentControlSet\Control\FileSystem -Name LongPathsEnabled -Value 1 -Type DWord
    $dumps = 'C:\dumps'; New-Item -ItemType Directory -Force $dumps | Out-Null
    $w = 'HKLM:\SOFTWARE\Microsoft\Windows\Windows Error Reporting\LocalDumps\tandemcommander.exe'
    New-Item -Path $w -Force | Out-Null
    New-ItemProperty -Path $w -Name DumpFolder -Value $dumps -PropertyType ExpandString -Force | Out-Null
    New-ItemProperty -Path $w -Name DumpType -Value 1 -PropertyType DWord -Force | Out-Null
    New-ItemProperty -Path $w -Name DumpCount -Value 20 -PropertyType DWord -Force | Out-Null
    $env:TC_PROBE_ALLOW_VISIBLE_DESKTOP = '1'
    # warm-up: the first start creates the configuration
    $p = Start-Process $exe -PassThru
    Start-Sleep 20
    L ('warm-up: main window "' + $p.MainWindowTitle + '"')
    [void]$p.CloseMainWindow(); Start-Sleep 10
    if (-not $p.HasExited) { L 'warm-up: still running - killed'; Stop-Process -Id $p.Id -Force; Start-Sleep 2 }
    if ($Phases -match 'A') { Probe 'sbx-A-nopageheap' 'L1000c,L10000c,L32000c,L32000,Q1000,Q32000,X1000,X32000,D1000,M1000' 2 }
    if ($Phases -match 'B') {
        $k = 'HKLM:\SOFTWARE\Microsoft\Windows NT\CurrentVersion\Image File Execution Options\tandemcommander.exe'
        New-Item -Path $k -Force | Out-Null
        New-ItemProperty -Path $k -Name GlobalFlag -Value 0x02000000 -PropertyType DWord -Force | Out-Null
        New-ItemProperty -Path $k -Name PageHeapFlags -Value 3 -PropertyType DWord -Force | Out-Null
        L 'page heap on'
        if (-not $RowsB) { $RowsB = 'L32000c,L32000,L10000c,Q1000,Q32000,X1000,X32000,D1000,M1000,S1000,E1000,K1000,Y1000,Z1000' }
        Probe 'sbx-B-pageheap' $RowsB 2
    }
    if ($Phases -match 'C') {
        Set-ItemProperty HKLM:\SYSTEM\CurrentControlSet\Control\FileSystem -Name LongPathsEnabled -Value 0 -Type DWord
        Probe 'sbx-C-lpe0' 'L1000c,L10000c,L32000c,Q32000,X32000' 1
    }
    New-Item -ItemType Directory -Force "$out\dumps" | Out-Null
    Get-ChildItem $dumps -ErrorAction SilentlyContinue | ForEach-Object { Copy-Item $_.FullName "$out\dumps" -Force; L ('dump ' + $_.Name + ' ' + $_.Length) }
    Get-WinEvent -FilterHashtable @{ LogName = 'Application'; Id = 1000, 1001 } -ErrorAction SilentlyContinue | ForEach-Object { '{0:HH:mm:ss} {1} {2}' -f $_.TimeCreated, $_.Id, ($_.Message -replace '\s+', ' ') } | Set-Content "$out\events.txt"
}
catch { L ('ERROR ' + $_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
L 'DONE'
'DONE' | Set-Content "$out\DONE"
shutdown /s /t 5

# Feature 560 probe, runs INSIDE Windows Sandbox (started by sbx560.ps1): a clean Windows without the Visual C++ runtime.
$ErrorActionPreference = 'Stop'
$out = 'C:\map\out\results.txt'
function Row([string]$n, [bool]$ok, [string]$t) { Add-Content -LiteralPath $out -Encoding UTF8 -Value ('{0}   {1,-60} {2}' -f $(if ($ok) { 'PASS' } else { 'FAIL' }), $n, $t) }
try {
    $sys = @(Get-ChildItem "$env:SystemRoot\System32" -Include vcruntime140.dll, vcruntime140_1.dll, msvcp140.dll, concrt140.dll -Name -ErrorAction SilentlyContinue)
    foreach ($n in 'vcruntime140.dll', 'vcruntime140_1.dll', 'msvcp140.dll', 'concrt140.dll') { if (Test-Path "$env:SystemRoot\System32\$n") { $sys += $n } }
    Row 'no runtime is installed in this Windows' ($sys.Count -eq 0) "$sys"
    Copy-Item C:\map\tree C:\tc -Recurse; New-Item -ItemType Directory C:\docs | Out-Null; 'a' | Set-Content C:\docs\a.txt; 'b' | Set-Content C:\docs\b.txt
    $p = Start-Process C:\tc\tandemcommander.exe -ArgumentList '-l C:\docs -r C:\docs' -WorkingDirectory C:\docs -PassThru
    $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($sw.Elapsed.TotalSeconds -lt 60 -and -not $p.HasExited -and -not ($p.MainWindowTitle -like '*Tandem Commander*x64*')) { Start-Sleep -Milliseconds 500; $p.Refresh() }
    Start-Sleep 6; $p.Refresh()
    Row 'the program starts' (-not $p.HasExited -and $p.MainWindowHandle -ne 0) ("title '{0}' exit {1}" -f $p.MainWindowTitle, $(if ($p.HasExited) { '0x{0:X8}' -f $p.ExitCode } else { '-' }))
    if (-not $p.HasExited) {
        $m = @($p.Modules | ForEach-Object FileName)
        $rt = @($m | Where-Object { $_ -match '\\(vcruntime140(_1)?|msvcp140|concrt140)\.dll$' })
        Row 'the runtime comes from the program folder' ($rt.Count -eq 4 -and -not @($rt | Where-Object { $_ -notlike 'C:\tc\*' })) ($rt -join ' ')
        $spl = @($m | Where-Object { $_ -like '*.spl' }); Row 'plug-ins loaded' ($spl.Count -eq 21) "$($spl.Count)"
        $f = Start-Process C:\tc\plugins\filecomp\fcremote.exe -ArgumentList 'a.txt b.txt' -WorkingDirectory C:\docs -PassThru
        $done = $f.WaitForExit(15000); Row 'fcremote.exe starts and ends' ($done -and $f.ExitCode -eq 0) $(if ($done) { "exit $($f.ExitCode)" } else { 'still runs' })
    }
}
catch { Row 'the script' $false $_.Exception.Message }
'done' | Set-Content C:\map\out\DONE

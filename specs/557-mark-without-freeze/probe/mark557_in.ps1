<#
Feature 557 probe, INSIDE Windows Sandbox (started by mark557_sbx.ps1). -Setup (as System): a ReFS disk R: (a Dev Drive) and an exFAT
disk X:. -Label <x>: saltests --zone557 with %TEMP% on R:, then the rows of mark557_probe.ps1 with the test folder on R: and the target of
the EXFAT rows on X:, all with the build C:\map\b_<x>.
#>
param([switch]$Setup, [switch]$Heap, [string]$Label = '', [string]$Only = '')
$ErrorActionPreference = 'Continue'
if (-not (Test-Path 'C:\map\out')) { Write-Output 'NOT RUN: inside Windows Sandbox only'; exit 3 }
if ($Setup) {
    [void][IO.Directory]::CreateDirectory('C:\P')
    [IO.File]::WriteAllText('C:\P\dp.txt', "create vdisk file=C:\P\x.vhdx maximum=64 type=expandable`r`nselect vdisk file=C:\P\x.vhdx`r`nattach vdisk`r`ncreate partition primary`r`nformat fs=exfat quick label=T557`r`nassign letter=X`r`ncreate vdisk file=C:\P\r.vhdx maximum=60000 type=expandable`r`nselect vdisk file=C:\P\r.vhdx`r`nattach vdisk`r`nconvert gpt`r`ncreate partition primary`r`nassign letter=R`r`n")
    $d = (& diskpart.exe /s C:\P\dp.txt 2>&1 | Out-String) + (& cmd.exe /c 'format R: /FS:ReFS /DevDrv /Q /Y /V:T557 2>&1' | Out-String)
    [IO.File]::WriteAllText('C:\map\out\disks.txt', $d)
    # A volume without a letter (mounted in C:\mnt) and whose root the user later cannot list, for base557.exe (no share: without a network the sandbox does not reach its own).
    [void][IO.Directory]::CreateDirectory('C:\mnt')
    [IO.File]::WriteAllText('C:\P\dm.txt', "create vdisk file=C:\P\m.vhdx maximum=256 type=expandable`r`nselect vdisk file=C:\P\m.vhdx`r`nattach vdisk`r`ncreate partition primary`r`nformat fs=ntfs quick label=M557`r`nassign mount=C:\mnt`r`n")
    $d += (& diskpart.exe /s C:\P\dm.txt 2>&1 | Out-String)
    [void][IO.Directory]::CreateDirectory('C:\mnt\t'); & icacls.exe C:\mnt /setowner WDAGUtilityAccount | Out-Null; & icacls.exe C:\mnt /grant 'Everyone:(OI)(CI)F' | Out-Null
    [IO.File]::AppendAllText('C:\map\out\disks.txt', $d)
    [void][IO.Directory]::CreateDirectory('R:\t'); & icacls.exe R:\t /grant 'Everyone:(OI)(CI)F' /T | Out-Null; & icacls.exe X:\ /grant 'Everyone:(OI)(CI)F' 2>&1 | Out-Null
    (Get-CimInstance Win32_LogicalDisk | ForEach-Object { "$($_.DeviceID) $($_.FileSystem)" }) -join ', '
    exit 0
}
$res = "C:\map\out\results_$Label.txt"; Remove-Item -LiteralPath $res -Force -ErrorAction SilentlyContinue
$Dst = "C:\TC_$Label"; & robocopy "C:\map\b_$Label" $Dst /E /XF *.pdb /NFL /NDL /NJH /NJS /NP | Out-Null
foreach ($b in @(@('MOUNTED', 'C:\mnt\t', 'C:\mnt\t'), @('HIDDEN-ROOT', 'C:\mnt\t', 'C:\mnt\t'))) {
    if ($b[0] -eq 'HIDDEN-ROOT') { & icacls.exe C:\mnt\ /deny 'Everyone:(RD)' | Out-Null; & icacls.exe C:\mnt\t /deny 'Everyone:(RD)' | Out-Null }
    if (-not (Test-Path 'C:\map\out\base557.exe')) { [IO.File]::AppendAllText($res, "NOT-DRIVEN $($b[0]): no base557.exe`r`n"); continue }
    foreach ($s in 'out', 'arc') { [void][IO.Directory]::CreateDirectory("$($b[2])\$s") }
    [IO.File]::WriteAllText("$($b[2])\arc\a.zip", 'x'); & cmd.exe /c "(echo [ZoneTransfer]& echo ZoneId=3)> `"$($b[2])\arc\a.zip:Zone.Identifier`""
    $o = ((& C:\map\out\base557.exe $b[1] 'ver >nul' $b[2] 2>&1 | Out-String).Trim() -replace "`r?`n", ' | ')
    [IO.File]::AppendAllText($res, $(if ($o -match 'put 1, command 0, marked 1 1, failed 0 ') { 'PASS' } else { 'FAIL' }) + " $($b[0]): $o`r`n")
}
$fs = [string](Get-CimInstance Win32_LogicalDisk -Filter "DeviceID='R:'" -ErrorAction SilentlyContinue).FileSystem
if ($fs -ne 'ReFS') { [IO.File]::AppendAllText($res, "NOT-DRIVEN REFS: no ReFS disk (R: '$fs'), see disks.txt`r`n") }
else {
    $env:TEMP = 'R:\t'; $env:TMP = 'R:\t'
    $o = & C:\map\out\saltests.exe --zone557 2>&1 | Out-String
    [IO.File]::WriteAllText("C:\map\out\saltests_$Label.txt", $o)
    $last = ($o.Trim() -split "`r?`n")[-1]
    [IO.File]::AppendAllText($res, $(if ($last -match ' 0 failed') { 'PASS' } else { 'FAIL' }) + " SALTESTS on ReFS: $last`r`n")
    if (-not $Only) { $Only = 'GAP-cwd-L,GAP-tp-L,GAP-7z-L,GAP-zip-L,PLAIN,JUNC,CASE,EXFAT,ARCPATH,FIXED,FIXEDBAT,DENY,TIMES,GROUP' }
    $c = "powershell.exe -NoProfile -ExecutionPolicy Bypass -File C:\map\out\mark557_probe.ps1 -Exe $Dst\tandemcommander.exe -Lib C:\map\out\fix_probe_lib.ps1 -Label $Label -OutFile C:\map\out\probe_$Label.txt -Files 1000 -SevenZip C:\map\7z\7z.exe -ExFat X: -Only $Only"
    & powershell.exe -NoProfile -ExecutionPolicy Bypass -File C:\map\out\run_on_hidden_desktop.ps1 -Log "C:\map\out\probe_$Label.log" -WaitSeconds 900 -CommandLine $c 2>&1 | Out-File "C:\map\out\desktop_$Label.log" -Encoding UTF8
    foreach ($l in (Get-Content "C:\map\out\probe_$Label.txt" -ErrorAction SilentlyContinue)) { if ($l -match '^(\S+)\s+\S+\s+(PASS|FAIL)\s+(.*)') { [IO.File]::AppendAllText($res, "$($Matches[2]) $($Matches[1]): $($Matches[3])`r`n") } else { [IO.File]::AppendAllText($res, "- $l`r`n") } }
}
[IO.File]::WriteAllText("C:\map\out\DONE_$Label", 'done')

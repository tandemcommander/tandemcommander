<#
Feature 554 probe, INSIDE Windows Sandbox (started by motw554_sbx.ps1). -Setup (as System): the test folder C:\P and, when the sandbox
can make one, an exFAT disk. -Label <x>: the rows with the build C:\map\b_<x>, all in one run of the program: Alt+F9 of the marked
C:\P\src\a.zip into an empty folder, once per state of the Windows setting SaveZoneInformation (1 = do not preserve, 2 = preserve).
  P-NONE        not set: the files get the mark
  P-USER1       the user's value 1: no mark            P-USER2       2: the mark
  P-MACH1       the computer's value 1: no mark        P-MACH2USER1  the computer's 2 wins over the user's 1: the mark
  P-MACH1USER2  the computer's 1 wins over the user's 2: no mark
  P-BACK        both removed again: the mark - the setting is read at each unpack, without a restart
  D-EXFAT       the target is an exFAT disk: the three files, nothing besides, no question (NOT DRIVEN when the disk could not be made)
  A-EXFAT       the archive is on the exFAT disk (it cannot have a mark): no mark
  LIFE          the program ended by itself with code 0, no crash report
#>
param([switch]$Setup, [switch]$Heap, [string]$Label = '', [string]$Only = '')
$ErrorActionPreference = 'Continue'
if (-not (Test-Path 'C:\map\out')) { Write-Output 'NOT RUN: inside Windows Sandbox only'; exit 3 }
if ($Setup) {
    [void][IO.Directory]::CreateDirectory('C:\P'); & icacls.exe C:\P /grant 'Everyone:(OI)(CI)F' /T | Out-Null
    [IO.File]::WriteAllText('C:\P\dp.txt', "create vdisk file=C:\P\x.vhd maximum=64 type=fixed`r`nselect vdisk file=C:\P\x.vhd`r`nattach vdisk`r`ncreate partition primary`r`nformat fs=exfat quick label=T554`r`nassign letter=X`r`n")
    $d = & diskpart.exe /s C:\P\dp.txt 2>&1
    $fs = (Get-CimInstance Win32_LogicalDisk -Filter "DeviceID='X:'" -ErrorAction SilentlyContinue).FileSystem
    if (-not $fs) { [IO.File]::WriteAllText('C:\P\nodisk.txt', (($d | Select-Object -Last 4) -join ' ')) }
    "C:\P ready, disk X: '$fs'"
    exit 0
}
$StateOut = "C:\map\out\$Label"; $StateName = $Label
[void][IO.Directory]::CreateDirectory($StateOut)
$Dst = "C:\TC_$Label"; & robocopy "C:\map\b_$Label" $Dst /E /NFL /NDL /NJH /NJS /NP | Out-Null
$Exe = "$Dst\tandemcommander.exe"
New-Item -ItemType Directory -Force C:\lib | Out-Null; Copy-Item C:\map\regression\* C:\lib -Force
Copy-Item C:\map\out\probe_capture.* C:\ -Force # lib.ps1 loads it from the folder above its own
. C:\lib\lib.ps1
$res = "C:\map\out\results_$Label.txt"; Remove-Item -LiteralPath $res -Force -ErrorAction SilentlyContinue
function Out-Row([string]$v, [string]$id, [string]$t) { [IO.File]::AppendAllText($res, ('{0} {1}: {2}' -f $v, $id, (Esc $t)) + "`r`n") }

# a fresh configuration, kept for the start (lib.ps1 Restore-Config)
& cmd.exe /c 'reg delete "HKCU\Software\Tandem Commander" /f >nul 2>&1'
$p = Start-Process -FilePath $Exe -ArgumentList @('-l', 'C:\', '-r', 'C:\') -PassThru
$sw = [Diagnostics.Stopwatch]::StartNew()
while ($sw.Elapsed.TotalSeconds -lt 12 -and -not $p.HasExited) { foreach ($h in [Tc523.Win]::Top([uint32]$p.Id)) { if ([Tc523.Win]::Cls($h) -eq '#32770') { [void][Tc523.Win]::Post($h, 0x0111, 1, 0) } }; Start-Sleep -Milliseconds 400 }
[void]$p.CloseMainWindow(); [void]$p.WaitForExit(20000); if (-not $p.HasExited) { $p.Kill() }
$k = 'HKCU\Software\Tandem Commander\Settings\Configuration'
& reg.exe add $k /v 'Language' /t REG_SZ /d 'english.slg' /f | Out-Null
& reg.exe add "$k\Confirmation" /v 'Close Salamander' /t REG_DWORD /d 0 /f | Out-Null
& cmd.exe /c "reg export `"HKCU\Software\Tandem Commander`" `"$env:TEMP\tc523_config.reg`" /y >nul 2>&1"

$Mark = "[ZoneTransfer]`r`nZoneId=3`r`nHostUrl=https://example.invalid/a.zip`r`n"
$Pol = 'Software\Microsoft\Windows\CurrentVersion\Policies\Attachments'
function Set-Pol([string]$hive, $v) { if ($null -eq $v) { & cmd.exe /c "reg delete `"$hive\$Pol`" /v SaveZoneInformation /f >nul 2>&1" } else { & reg.exe add "$hive\$Pol" /v SaveZoneInformation /t REG_DWORD /d $v /f 2>&1 | Out-Null } }
function Get-Pol([string]$hive) { $x = (Get-ItemProperty "Registry::$hive\$Pol" -Name SaveZoneInformation -ErrorAction SilentlyContinue).SaveZoneInformation; if ($null -eq $x) { return '-' }; return "$x" }
function Get-Mark([string]$f) { try { return [string](Get-Content -LiteralPath $f -Stream 'Zone.Identifier' -Raw -ErrorAction Stop) } catch { return $null } }

foreach ($d in 'C:\P\mk\sub', 'C:\P\src', 'C:\P\right') { [void][IO.Directory]::CreateDirectory($d) }
[IO.File]::WriteAllText('C:\P\mk\a.txt', 'A'); [IO.File]::WriteAllText('C:\P\mk\b.txt', 'B'); [IO.File]::WriteAllText('C:\P\mk\sub\c.txt', 'C')
Compress-Archive -Path 'C:\P\mk\*' -DestinationPath 'C:\P\src\a.zip' -Force
$HasX = Test-Path 'X:\'
if ($HasX) { [void][IO.Directory]::CreateDirectory('X:\src'); Copy-Item 'C:\P\src\a.zip' 'X:\src\a.zip' }
Set-Content -LiteralPath 'C:\P\src\a.zip' -Stream 'Zone.Identifier' -Value $Mark -NoNewline -Encoding ASCII

$r = New-Row 'app' '' ''
$app = Start-Tc $r 'C:\P\src' 'C:\P\right'
# Alt+F9 of the only file of $Src; the files below $Tgt and their marks
function Run-Row([string]$id, $mach, $user, [bool]$want, [string]$Src = 'C:\P\src', [string]$Root = 'C:\P') {
    Set-Pol 'HKLM' $mach; Set-Pol 'HKCU' $user
    $m = Get-Pol 'HKEY_LOCAL_MACHINE'; $u = Get-Pol 'HKEY_CURRENT_USER'
    $set = ($m -eq $(if ($null -eq $mach) { '-' } else { "$mach" })) -and ($u -eq $(if ($null -eq $user) { '-' } else { "$user" }))
    $tgt = "$Root\o_$id"; [void][IO.Directory]::CreateDirectory($tgt); $r.Dialogs = @()
    [void](Set-Loc $app $r $Src); Key $app $VK.HOME; Key $app $VK.END; Start-Sleep -Milliseconds 200
    [void](Do-Op $app $r $CM.UNPACK { param($d) Set-Field $d 210 $tgt } 60)
    $f = @([IO.Directory]::GetFiles($tgt, '*', [IO.SearchOption]::AllDirectories) | ForEach-Object { $_.Substring($tgt.Length + 1) } | Sort-Object)
    $n = @($f | Where-Object { (Get-Mark "$tgt\$_") -ceq $Mark }).Count; $any = @($f | Where-Object { $null -ne (Get-Mark "$tgt\$_") }).Count
    $ok = $set -and (($f -join ',') -eq 'a.txt,b.txt,sub\c.txt') -and $(if ($want) { $n -eq 3 } else { $any -eq 0 }) -and ($r.Dialogs.Count -eq 1)
    Out-Row $(if ($ok) { 'PASS' } else { 'FAIL' }) $id "setting: computer $m, user $u; files $($f -join ','); with the archive's mark $n, with any $any; windows $($r.Dialogs.Count)$(if ($r.Dialogs.Count -ne 1) { ' ' + ($r.Dialogs -join ' || ') })"
}
Run-Row 'P-NONE' $null $null $true
Run-Row 'P-USER1' $null 1 $false
Run-Row 'P-USER2' $null 2 $true
Run-Row 'P-MACH1' 1 $null $false
Run-Row 'P-MACH2USER1' 2 1 $true
Run-Row 'P-MACH1USER2' 1 2 $false
Run-Row 'P-BACK' $null $null $true
if ($HasX) {
    Run-Row 'D-EXFAT' $null $null $false 'C:\P\src' 'X:'
    Run-Row 'A-EXFAT' $null $null $false 'X:\src' 'C:\P'
}
else { Out-Row 'NOT-DRIVEN' 'D-EXFAT' ('no exFAT disk: ' + $(if (Test-Path 'C:\P\nodisk.txt') { [IO.File]::ReadAllText('C:\P\nodisk.txt') })) }
End-Row $app $r $null
$c = @($r.Reasons + $r.Crash)
Out-Row $(if ($c.Count) { 'FAIL' } else { 'PASS' }) 'LIFE' "the program ended with $($r.Exit) $($c -join '; ')"
[IO.File]::WriteAllText("C:\map\out\DONE_$Label", 'done')

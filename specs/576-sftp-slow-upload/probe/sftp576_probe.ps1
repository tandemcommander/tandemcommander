<#
.SYNOPSIS
    Feature 576, points 3-6: a folder, a file here or a file there is exchanged at one exact moment (server576.py, in memory, no Docker).
.DESCRIPTION
    Portable edition on the hidden desktop (tools\run_on_hidden_desktop.ps1). Functions and server are those of the probe of feature 575.
    The program before the change fails on every row but RESUME-PLAIN and RESUME-OTHER-2; PARTIAL-STAYS needs a Debug build that knows the
    seam TC_SFTP_PROBE_NO_IDENTITY.
.EXAMPLE
    powershell -File tools\run_on_hidden_desktop.ps1 -Log %TEMP%\tc576\gui.txt -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File specs\576-sftp-slow-upload\probe\sftp576_probe.ps1 -Exe <...>_portable\tandemcommander.exe -OutDir %TEMP%\tc576\gui_out -Data %TEMP%\tc576\gui_data"
#>
param([Parameter(Mandatory = $true)][string]$Exe, [Parameter(Mandatory = $true)][string]$OutDir, [Parameter(Mandatory = $true)][string]$Data,
      [string]$Only = '', [int]$Port = 22577)
$dir575 = Join-Path $PSScriptRoot '..\..\575-sftp-audit-defects\probe'
$text575 = [IO.File]::ReadAllText((Join-Path $dir575 'sftp575_probe.ps1'))
$from = $text575.IndexOf('$dir573 = '); $to = $text575.IndexOf('    # ---- 1: a resume only behind'); $end = $text575.LastIndexOf("`ncatch {")
if ($from -lt 0 -or $to -lt $from -or $end -lt $to) { Write-Output 'NOT RUN: the probe of 575 has another shape'; exit 3 }
$rows = @'
    Row 'RESUME-PLAIN' { param($id)
        [void](Srv @{ do = 'put'; path = '/d/big.bin'; size = 300000; seed = 1 }); [void](Srv @{ do = 'save'; file = "$InDir\big.bin"; size = 300000; seed = 1; first = 100000 })
        $s = Do-All $id '/d' 'down'
        Check 'RESUME-PLAIN' ($s.Texts.Count -eq 1 -and $s.Texts[0] -match 'looks like the beginning' -and (Sha-File "$InDir\big.bin") -eq (Node '/d/big.bin').sha) ("whole: {0}; {1}" -f ((Sha-File "$InDir\big.bin") -eq (Node '/d/big.bin').sha), (Say $s))
    }
    # ---- 5: another file takes the place of the server's before its n-th open: 1 = the comparison before the question
    foreach ($n in 2, 3) {
        Row "RESUME-OTHER-$n" { param($id)
            [void](Srv @{ do = 'put'; path = '/d/big.bin'; size = 300000; seed = 1 }); [void](Srv @{ do = 'save'; file = "$InDir\big.bin"; size = 300000; seed = 1; first = 100000 })
            $good = @((Sha-File "$InDir\big.bin"), (Srv @{ do = 'sha'; size = 300000; seed = 1 }), (Srv @{ do = 'sha'; size = 300000; seed = 9 })); Fault @{ other_at = @{ '/d/big.bin' = @($n, 9) } }
            $s = Do-All $id '/d' 'down'; $i = [array]::IndexOf($good, (Sha-File "$InDir\big.bin")); $i = $(if ($i -lt 0) { 'JOINED FROM TWO FILES' } else { @('the old part', 'the whole first file', 'the whole other file')[$i] })
            Check "RESUME-OTHER-$n" ($i -notmatch 'JOINED') ("here is {0}; {1}" -f $i, (Say $s))
        }
    }
    # ---- 3: a folder becomes a link while it is listed
    foreach ($way in 'DELETE', 'CHMOD') {
        Row "$way-IN-LISTING" { param($id)
            Put '/x/d/a.txt' 'AAA'; Put '/other/a.txt' 'K'; [void](Panels $id ($Root + '/x') 'down'); Fault @{ swap = @{ '/x/d' = @(1, '/other') } }; All $id; [void](Srv @{ do = 'log' })
            if ($way -eq 'DELETE') { Post-Cmd (Get-Main $id) 729 }
            else { $d = Open-ByCmd $id 748; foreach ($c in @([Drv098f]::Kids($d) | Where-Object { [Drv098f]::GetDlgCtrlID($_) -eq 663 })) { [void][Drv098f]::Send($c, 0x00F5, 0, 0, 3000) }; Click-Ok $d }
            $s = Settle $id 40; $log = @(Srv @{ do = 'log' } | Where-Object { $_ -match '^(remove|rmdir|setstat|list) ' -and $_ -notmatch '^list /x$' }); $n = (Node '/x/d').kind
            Check "$way-IN-LISTING" ($n -eq 'l' -and (There '/other') -eq '/other/a.txt' -and -not @($log | Where-Object { $_ -match '^(remove|rmdir)|^setstat /x/d/' }).Count -and $s.Texts.Count -ge 1 -and $s.Texts[-1] -match 'folder|directory') ("in the other folder: {0}; asked for: {1}; {2}" -f (There '/other'), ($log -join ', '), (Say $s))
        }
    }
    # ---- 4: another local file with the same size and date
    Row 'UP-OTHER-SAME-DATE' { param($id)
        Put '/up/c.txt' 'old'; [void](Srv @{ do = 'link'; path = '/up/b.txt'; to = 'c.txt' }); [IO.File]::WriteAllText("$OutFiles\b.txt", 'BBB'); $t = [IO.File]::GetLastWriteTimeUtc("$OutFiles\b.txt"); Fault @{ swap_here = @{ 'realpath /up/b.txt' = @("$OutFiles\b.txt", 'NEW') } }
        $s = Do-All $id '/up' 'up' 728; $left = Text-Of "$OutFiles\b.txt"; $same = $left -eq '<none>' -or [IO.File]::GetLastWriteTimeUtc("$OutFiles\b.txt") -eq $t
        Check 'UP-OTHER-SAME-DATE' ($same -and (Node '/up/c.txt').sha -eq (Sha-Text 'BBB') -and $left -eq 'NEW' -and $s.Texts[-1] -match 'changed in the meantime') ("there: {0}; here: {1}, the same date {2}; {3}" -f ((Node '/up/c.txt').sha -eq (Sha-Text 'BBB')), $left, $same, (Say $s))
    }
    Row 'UP-PLAIN' { param($id)
        [void](Srv @{ do = 'dir'; path = '/up' }); [IO.File]::WriteAllText("$OutFiles\b.txt", 'BBB'); $s = Do-All $id '/up' 'up' 728
        Check 'UP-PLAIN' ((Node '/up/b.txt').sha -eq (Sha-Text 'BBB') -and (Text-Of "$OutFiles\b.txt") -eq '<none>' -and -not $s.Texts.Count) ("moved: {0}; here: {1}; {2}" -f ((Node '/up/b.txt').sha -eq (Sha-Text 'BBB')), (Text-Of "$OutFiles\b.txt"), (Say $s))
    }
    # ---- 6: the read fails after 5,000 bytes; the disk removes, or tells nothing about the file
    foreach ($w in 'GONE', 'STAYS') {
        $env:TC_SFTP_PROBE_XFER_FAIL = 'part.bin;5000'; $env:TC_SFTP_PROBE_NO_IDENTITY = $(if ($w -eq 'STAYS') { '1' } else { $null })
        Row "PARTIAL-$w" { param($id)
            [void](Srv @{ do = 'put'; path = '/d/part.bin'; size = 300000; seed = 1 }); $s = Do-All $id '/d' 'down'; $there = [IO.File]::Exists("$InDir\part.bin"); $told = @($s.Texts | Where-Object { $_ -match 'delete' -and $_.Contains("$InDir\part.bin") }).Count
            Check "PARTIAL-$w" ($there -eq ($w -eq 'STAYS') -and $told -eq [int]$there -and $s.Texts.Count -eq 1 + $told) ("the part is there: {0}; told where {1}x; {2}" -f $there, $told, (Say $s))
        }
        $env:TC_SFTP_PROBE_XFER_FAIL = $null; $env:TC_SFTP_PROBE_NO_IDENTITY = $null
    }
}
'@
$text = $text575.Substring($from, $to - $from) + $rows + $text575.Substring($end)
. ([scriptblock]::Create($text.Replace("(Join-Path `$PSScriptRoot 'server575.py')", "'" + (Join-Path $PSScriptRoot 'server576.py') + "'").Replace('Join-Path $PSScriptRoot ', "Join-Path '" + $dir575 + "' ")))

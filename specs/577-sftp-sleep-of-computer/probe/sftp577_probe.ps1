<#
.SYNOPSIS
    Feature 577, point 2: another local file takes the place of a downloaded one at one exact moment (server577.py, in memory, no Docker).
.DESCRIPTION
    Portable edition on the hidden desktop (tools\run_on_hidden_desktop.ps1). Functions and server are those of the probes of features 575 and
    576. The program before the change fails on the three rows *-OTHER*.
.EXAMPLE
    powershell -File tools\run_on_hidden_desktop.ps1 -Log %TEMP%\tc577\gui.txt -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File specs\577-sftp-sleep-of-computer\probe\sftp577_probe.ps1 -Exe <...>_portable\tandemcommander.exe -OutDir %TEMP%\tc577\gui_out -Data %TEMP%\tc577\gui_data"
#>
param([Parameter(Mandatory = $true)][string]$Exe, [Parameter(Mandatory = $true)][string]$OutDir, [Parameter(Mandatory = $true)][string]$Data,
      [string]$Only = '', [int]$Port = 22579)
$dir575 = Join-Path $PSScriptRoot '..\..\575-sftp-audit-defects\probe'
$text575 = [IO.File]::ReadAllText((Join-Path $dir575 'sftp575_probe.ps1'))
$from = $text575.IndexOf('$dir573 = '); $to = $text575.IndexOf('    # ---- 1: a resume only behind'); $end = $text575.LastIndexOf("`ncatch {")
if ($from -lt 0 -or $to -lt $from -or $end -lt $to) { Write-Output 'NOT RUN: the probe of 575 has another shape'; exit 3 }
$rows = @'
    function Temps { return @([IO.Directory]::GetFiles($InDir, 'tcp*.tmp')) }
    # the temporary file of a download is another one when it is to take the place of the old file
    Row 'REPLACE-OTHER' { param($id)
        Put '/d/b.txt' 'BBB'; [IO.File]::WriteAllText("$InDir\b.txt", 'OLD'); Fault @{ swap_closed = @{ '/d/b.txt' = @("$InDir\tcp*.tmp", 'NEW', 'now') } }
        $s = Do-All $id '/d' 'down'; $t = @(Temps); $swapped = @(Srv @{ do = 'log' } | Where-Object { $_ -eq 'swapped 1' }).Count
        Check 'REPLACE-OTHER' ($swapped -eq 1 -and (Text-Of "$InDir\b.txt") -eq 'OLD' -and $t.Count -eq 1 -and (Text-Of $t[0]) -eq 'NEW' -and $s.Texts.Count -eq 2 -and $s.Texts[1] -match 'changed in the meantime') ("exchanged {0}x; the old file holds {1}; the file of somebody else: {2}; {3}" -f $swapped, (Text-Of "$InDir\b.txt"), $(if ($t.Count) { Text-Of $t[0] } else { 'gone' }), (Say $s))
    }
    Row 'REPLACE-PLAIN' { param($id)
        Put '/d/b.txt' 'BBB'; [IO.File]::WriteAllText("$InDir\b.txt", 'OLD'); $s = Do-All $id '/d' 'down'
        Check 'REPLACE-PLAIN' ((Text-Of "$InDir\b.txt") -eq 'BBB' -and -not @(Temps).Count -and $s.Texts.Count -eq 1) ("here: {0}; {1}" -f (Text-Of "$InDir\b.txt"), (Say $s))
    }
    # the local copy is another file of the same size and date when the source of a move is to be removed: exchanged when the file of
    # the server is closed, and (a replaced old file) when the server is asked for its size once more
    Row 'MOVE-OTHER' { param($id)
        Put '/d/b.txt' 'BBB'; Fault @{ swap_closed = @{ '/d/b.txt' = @("$InDir\b.txt", 'NEW', 'now') } }
        $s = Do-All $id '/d' 'down' 728; $there = (Node '/d/b.txt').sha -eq (Sha-Text 'BBB')
        Check 'MOVE-OTHER' ($there -and (Text-Of "$InDir\b.txt") -eq 'NEW' -and $s.Texts.Count -eq 1 -and $s.Texts[0] -match 'could not be confirmed') ("the source is there: {0}; here: {1}; {2}" -f $there, (Text-Of "$InDir\b.txt"), (Say $s))
    }
    Row 'MOVE-REPLACE-OTHER' { param($id)
        Put '/d/b.txt' 'BBB'; [IO.File]::WriteAllText("$InDir\b.txt", 'OLD'); Fault @{ swap_closed = @{ '/d/b.txt' = @("$InDir\b.txt", 'NEW', 'stat') } }
        $s = Do-All $id '/d' 'down' 728; $there = (Node '/d/b.txt').sha -eq (Sha-Text 'BBB')
        Check 'MOVE-REPLACE-OTHER' ($there -and (Text-Of "$InDir\b.txt") -eq 'NEW' -and $s.Texts.Count -eq 2 -and $s.Texts[1] -match 'could not be confirmed') ("the source is there: {0}; here: {1}; {2}" -f $there, (Text-Of "$InDir\b.txt"), (Say $s))
    }
    foreach ($old in $false, $true) {
        $name = $(if ($old) { 'MOVE-REPLACE-PLAIN' } else { 'MOVE-PLAIN' })
        Row $name { param($id)
            Put '/d/b.txt' 'BBB'; if ($old) { [IO.File]::WriteAllText("$InDir\b.txt", 'OLD') }; $s = Do-All $id '/d' 'down' 728
            Check $name (-not (Node '/d/b.txt') -and (Text-Of "$InDir\b.txt") -eq 'BBB' -and $s.Texts.Count -eq [int]$old) ("moved: {0}; here: {1}; {2}" -f (-not (Node '/d/b.txt')), (Text-Of "$InDir\b.txt"), (Say $s))
        }
    }
}
'@
$text = $text575.Substring($from, $to - $from) + $rows + $text575.Substring($end)
. ([scriptblock]::Create($text.Replace("(Join-Path `$PSScriptRoot 'server575.py')", "'" + (Join-Path $PSScriptRoot 'server577.py') + "'").Replace('Join-Path $PSScriptRoot ', "Join-Path '" + $dir575 + "' ")))

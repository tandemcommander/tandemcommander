<#
    Feature 458 GUI probe helper: a named pipe that accepts its clients and never writes or reads
    (a credential helper's file, or a Git configuration file, that never answers). Started by
    probe458.ps1 as a hidden child process and ended by its pid. Pure ASCII.

    -Name        the pipe's name (\\.\pipe\<Name>)
    -Count       instances that wait for a client at the same time
    -Seconds     how long the pipe exists (then the process ends; the probe usually ends it earlier)
    -Log         optional: a file rewritten every 200 ms with "connected=<n>" - the instances a client
                 holds now -, "ever=<n>", the clients that hung on the pipe so far, and "answered=<n>"
    -AnswerFile  optional: while this file exists, a client is answered at once with an empty
                 configuration ("# empty") and let go - the pipe hangs only once the file is removed
                 (the probe lets the Git Client detect its Git first)
#>
param([Parameter(Mandatory = $true)][string]$Name, [int]$Count = 16, [int]$Seconds = 300, [string]$Log, [string]$AnswerFile)
$ErrorActionPreference = 'Stop'
$servers = New-Object System.Collections.ArrayList
$results = New-Object System.Collections.ArrayList
$hung = New-Object System.Collections.ArrayList
function New-Instance {
    $s = New-Object System.IO.Pipes.NamedPipeServerStream($Name, [System.IO.Pipes.PipeDirection]::InOut, $Count,
        [System.IO.Pipes.PipeTransmissionMode]::Byte, [System.IO.Pipes.PipeOptions]::Asynchronous)
    return @{ S = $s; R = $s.BeginWaitForConnection($null, $null) } # (a hung client is never answered)
}
$inst = New-Object System.Collections.ArrayList
for ($i = 0; $i -lt $Count; $i++) { [void]$inst.Add((New-Instance)) }
[Console]::Out.WriteLine("hangpipe: \\.\pipe\$Name with $Count instance(s)")
$answered = 0
$body = [Text.Encoding]::ASCII.GetBytes("# empty`n")
$sw = [Diagnostics.Stopwatch]::StartNew()
while ($sw.Elapsed.TotalSeconds -lt $Seconds) {
    for ($i = 0; $i -lt $inst.Count; $i++) {
        $x = $inst[$i]
        if ($x.R -and $x.R.IsCompleted -and -not $x.Hung) {
            if ($AnswerFile -and (Test-Path -LiteralPath $AnswerFile)) {
                try { $x.S.EndWaitForConnection($x.R); $x.S.Write($body, 0, $body.Length); $x.S.Flush(); $x.S.WaitForPipeDrain() } catch { }
                try { $x.S.Disconnect() } catch { }
                $x.S.Dispose()
                $answered++
                $inst[$i] = (New-Instance)
            }
            else { $x.Hung = $true; [void]$hung.Add($x) }
        }
    }
    if ($Log) {
        $now = @($inst | Where-Object { $_.S.IsConnected }).Count
        try { [IO.File]::WriteAllText($Log, "connected=$now ever=$($hung.Count) answered=$answered") } catch { }
    }
    Start-Sleep -Milliseconds 100
}
foreach ($x in $inst) { $x.S.Dispose() }

param([string]$Runner)
# Negative control of the host's state check (review of 523, MUST 1): a state that failed, stopped half-way or
# left crash evidence no row names must never pass. Takes Check-State and Read-Rows from run-regression.ps1
# with the PowerShell parser and feeds it made-up state folders.
$ast = [System.Management.Automation.Language.Parser]::ParseFile($Runner, [ref]$null, [ref]$null)
foreach ($n in 'Check-State', 'Read-Rows') {
    $fn = $ast.FindAll({ param($a) $a -is [System.Management.Automation.Language.FunctionDefinitionAst] -and $a.Name -eq $n }, $true) | Select-Object -First 1
    . ([scriptblock]::Create($fn.Extent.Text))
}
$Out = Join-Path $env:TEMP ('tc523_ncstate_' + [guid]::NewGuid().ToString('N'))
$wantGroups = @('copy', 'view')
function Make([string]$name, [string[]]$done, [bool]$suiteDone, [string[]]$groups, [string[]]$rows, [string[]]$events, [int]$dumps) {
    $d = Join-Path $Out $name; New-Item -ItemType Directory -Force $d | Out-Null
    if ($done) { Set-Content -LiteralPath (Join-Path $d 'DONE') -Value $done }
    if ($suiteDone) { Set-Content -LiteralPath (Join-Path $d 'SUITE_DONE') -Value 'rows=2' }
    if ($groups) { Set-Content -LiteralPath (Join-Path $d 'groups.txt') -Value $groups }
    if ($rows) { Set-Content -LiteralPath (Join-Path $d 'results.jsonl') -Value $rows }
    if ($events) { Set-Content -LiteralPath (Join-Path $d 'events.txt') -Value $events }
    if ($dumps) { New-Item -ItemType Directory -Force (Join-Path $d 'dumps') | Out-Null; 1..$dumps | ForEach-Object { Set-Content (Join-Path $d "dumps\d$_.dmp") 'x' } }
}
$okDone = @('DONE', 'suite-exit=0', 'error=')
$pass = '{"Test":"copy_unicode","Verdict":"PASS","Reasons":[]}'
$crashRow = '{"Test":"view_lp32000","Verdict":"FAIL","Reasons":["crash: exit code 0xC0000374"]}'
$ev = '12:00:00 [Application Error 1000] Faulting application name: tandemcommander.exe, version: 0.6.1.200'
$cases = @(
    @('good', $okDone, $true, @('copy 1', 'view 1'), @($pass), @(), 0, 0),
    @('no_done', @(), $false, @(), @(), @(), 0, 1),
    @('old_done', @('DONE'), $true, @('copy 1', 'view 1'), @($pass), @(), 0, 1),
    @('script_error', @('DONE', 'suite-exit=-1', 'error=Cannot bind argument'), $false, @(), @(), @(), 0, 4),
    @('suite_died', @('DONE', 'suite-exit=1', 'error='), $false, @('copy 1'), @($pass), @(), 0, 3),
    @('group_missing', $okDone, $true, @('copy 1'), @($pass), @(), 0, 1),
    @('crash_unnamed_event', $okDone, $true, @('copy 1', 'view 1'), @($pass), @($ev), 0, 1),
    @('crash_unnamed_dump', $okDone, $true, @('copy 1', 'view 1'), @($pass), @(), 2, 1),
    @('crash_named', $okDone, $true, @('copy 1', 'view 1'), @($pass, $crashRow), @($ev), 1, 0))
$bad = 0
foreach ($c in $cases) {
    Make $c[0] $c[1] $c[2] $c[3] $c[4] $c[5] $c[6]
    $why = @(Check-State $c[0])
    $ok = ($why.Count -eq $c[7])
    if (-not $ok) { $bad++ }
    Write-Output ('{0} {1,-20} expected {2} reason(s), got {3}: {4}' -f $(if ($ok) { 'OK ' } else { 'BAD' }), $c[0], $c[7], $why.Count, ($why -join ' | '))
}
Remove-Item -LiteralPath $Out -Recurse -Force
Write-Output "cases: $($cases.Count), wrong: $bad"
exit $bad

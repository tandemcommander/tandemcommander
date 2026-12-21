param([string]$Lib)
# Negative control of the KNOWN rule (T010): a crash is never KNOWN, even when an entry matches every reason.
$ast = [System.Management.Automation.Language.Parser]::ParseFile($Lib, [ref]$null, [ref]$null)
$fn = $ast.FindAll({ param($a) $a -is [System.Management.Automation.Language.FunctionDefinitionAst] -and $a.Name -eq 'Save-Row' }, $true) | Select-Object -First 1
. ([scriptblock]::Create($fn.Extent.Text))
function Log([string]$s) { Write-Output $s }
$StateName = 'cp1250-lpe1'
$StateOut = Join-Path $env:TEMP 'tc523_nc2\known_out'
New-Item -ItemType Directory -Force $StateOut | Out-Null
$script:Known = @([pscustomobject]@{ test = 'view_lp32000'; states = @('*'); match = '.*'; slug = 'nc-any' },
                  [pscustomobject]@{ test = 'copy_unicode'; states = @('*'); match = '^disk: MISSING=2 OK=\d+ \[MISSING s\\dot\.; MISSING s\\space\]$'; slug = 'nc-copy' })
function Row($t, $reasons) { [ordered]@{ State = $StateName; Test = $t; Verdict = ''; Reasons = $reasons; Known = ''; T0 = (Get-Date); Disk = '' } }
$cases = @(
    @('view_lp32000', @('crash: exit code 0xC0000374', 'crash: event in the Application log'), 'FAIL'),
    @('view_lp32000', @('title differs'), 'KNOWN'),
    @('copy_unicode', @('disk: MISSING=2 OK=125 [MISSING s\dot.; MISSING s\space]'), 'KNOWN'),
    @('copy_unicode', @('disk: MISSING=3 OK=125 [MISSING s\dot.; MISSING s\space; MISSING u\nc2_missing.txt]'), 'FAIL'),
    @('copy_unicode', @('disk: MISSING=2 OK=125 [MISSING s\dot.; MISSING s\space]', 'program did not end'), 'FAIL'),
    @('copy_long', @('disk: MISSING=2 OK=125 [MISSING s\dot.; MISSING s\space]'), 'FAIL'),
    @('copy_unicode', @(), 'PASS'))
$bad = 0
foreach ($c in $cases) {
    $r = Row $c[0] $c[1]
    [void](Save-Row $r)
    $ok = ($r.Verdict -eq $c[2])
    if (-not $ok) { $bad++ }
    Write-Output ('{0} {1,-14} expected {2,-5} got {3,-5} [{4}]' -f $(if ($ok) { 'OK ' } else { 'BAD' }), $c[0], $c[2], $r.Verdict, ($c[1] -join '; '))
}
Write-Output "cases: $($cases.Count), wrong: $bad"
exit $bad

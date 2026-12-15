<#
.SYNOPSIS
    Feature 493, review 3: the include stamp against a crafted refStorage include (M1), a chain of
    symbolic refs (S1) and a plain commit (no rescan) - through the Debug export GcTest493Stamp.

.DESCRIPTION
    Fixtures under %TEMP%\tc493_r3 (made new each run) with plain git; GIT_CONFIG_GLOBAL = an empty
    file, GIT_CONFIG_NOSYSTEM=1. The harness cost493.exe (built by cost493.ps1 into %TEMP%\tc493_cost)
    loads the given gitclient.spl, scans the repository, checks the stamp 200 times, then runs the
    row's command and reports "after=<quick>/<batch>" (1 = the stamp still equal: the change unseen).
    Rows:
      R3-REFSTORAGE  reftable repository, includeIf onbranch:other + an include that says
                     refStorage = files: full=1 (the fake cannot switch the guard off)
      R3-REFTABLE    the same without the fake: full=1 (control)
      R3-SWITCH      files repository, onbranch:other, git switch other: after=0/0
      R3-SYMCHAIN    HEAD -> refs/heads/main2 -> refs/heads/safe, onbranch:evil, main2 pointed at
                     evil (HEAD unchanged): after=0/0
      R3-COMMIT      files repository, onbranch:other, a commit on the current branch: after=1/1
                     (a commit does not rescan)
    Exit code = number of FAIL rows. Pure ASCII.
#>
[CmdletBinding()]
param([Parameter(Mandatory = $true)][string]$Spl)
$ErrorActionPreference = 'Stop'
$Spl = (Resolve-Path -LiteralPath $Spl).Path
$exe = Join-Path $env:TEMP 'tc493_cost\cost493.exe'
if (-not (Test-Path -LiteralPath $exe)) { throw 'cost493.exe missing: run cost493.ps1 first' }
$git = (Get-Command git.exe).Source
$root = Join-Path $env:TEMP 'tc493_r3'
if (Test-Path -LiteralPath $root) { Remove-Item -LiteralPath $root -Recurse -Force }
[void][IO.Directory]::CreateDirectory($root)
$glob = Join-Path $root 'global.gitconfig'
[IO.File]::WriteAllText($glob, '')
$env:GIT_CONFIG_GLOBAL = $glob
$env:GIT_CONFIG_NOSYSTEM = '1'

function G([string]$dir, [string[]]$a) {
    $out = & $git -C $dir -c user.name=t -c user.email=t@t @a 2>&1
    if ($LASTEXITCODE -ne 0) { throw "git $($a -join ' ') failed: $out" }
    return $out
}
function WriteF([string]$path, [string]$text) { [IO.File]::WriteAllText($path, $text) }
function NewRepo([string]$name, [string[]]$initArgs) {
    $d = Join-Path $root $name
    [void][IO.Directory]::CreateDirectory($d)
    G $d (@('init', '-q', '-b', 'main') + $initArgs) | Out-Null
    WriteF (Join-Path $d 'a.txt') "a`n"
    G $d @('add', '-A') | Out-Null
    G $d @('commit', '-q', '-m', 'i') | Out-Null
    return $d
}
$fails = 0
function Row([string]$id, [string]$what, [bool]$ok, [string]$detail) {
    if (-not $ok) { $script:fails++ }
    '{0,-14} {1} {2}        {3}' -f $id, $what, $(if ($ok) { 'PASS' } else { 'FAIL' }), $detail
}
$step = 0
function Cost([string]$dir, [string]$cmd) {
    $a = @($Spl, $dir, $git)
    if ($cmd) {
        # (a batch file: Windows PowerShell 5.1 does not pass quotes inside an argument to a program)
        $script:step++
        $bat = Join-Path $root "step$script:step.cmd"
        [IO.File]::WriteAllText($bat, "@$cmd`r`n")
        $a += "cmd.exe /c $bat"
    }
    $r = & $exe @a
    return ($r -join ' ')
}
function Short([string]$rep) { return (($rep -replace ' per-item-us:[^a]*', ' ') -replace '  +', ' ').Trim() }
function Field([string]$rep, [string]$name) {
    if ($rep -match "(^| )$name=([^ ]+)") { return $Matches[2] }
    return ''
}
$filter = "[filter `"y`"]`n`tclean = C:/tc493_r3_marker.exe`n"

# R3-REFSTORAGE / R3-REFTABLE
foreach ($fake in @($true, $false)) {
    $d = NewRepo $(if ($fake) { 'atk' } else { 'ctl' }) @('--ref-format=reftable')
    G $d @('branch', 'other') | Out-Null
    WriteF (Join-Path $root "$(Split-Path $d -Leaf)-branch.gitconfig") $filter
    G $d @('config', 'includeIf.onbranch:other.path', "../../$(Split-Path $d -Leaf)-branch.gitconfig") | Out-Null
    if ($fake) {
        WriteF (Join-Path $root 'atk-fake.gitconfig') "[extensions]`n`trefStorage = files`n"
        G $d @('config', 'include.path', '../../atk-fake.gitconfig') | Out-Null
    }
    $fmt = (G $d @('rev-parse', '--show-ref-format')) -join ''
    $rep = Cost $d ''
    $id = $(if ($fake) { 'R3-REFSTORAGE' } else { 'R3-REFTABLE' })
    Row $id $(if ($fake) { 'reftable + include refStorage = files, onbranch: full scan' } else { 'reftable, onbranch: full scan (control)' }) ((Field $rep 'full') -eq '1') ("ref format {0}; {1}" -f $fmt, (Short $rep))
}

# R3-SWITCH and R3-COMMIT
$d = NewRepo 'sw' @()
G $d @('branch', 'other') | Out-Null
WriteF (Join-Path $root 'sw-branch.gitconfig') $filter
G $d @('config', 'includeIf.onbranch:other.path', '../../sw-branch.gitconfig') | Out-Null
$rep = Cost $d "`"$git`" -C `"$d`" switch -q other"
Row 'R3-SWITCH' 'files repository, git switch other after the scan: the stamp differs' ((Field $rep 'full') -eq '0' -and (Field $rep 'after') -eq '0/0') (Short $rep)
$rep = Cost $d "`"$git`" -C `"$d`" -c user.name=t -c user.email=t@t commit -q --allow-empty -m x"
Row 'R3-COMMIT' 'files repository, a commit after the scan: the stamp stays equal (no rescan)' ((Field $rep 'full') -eq '0' -and (Field $rep 'after') -eq '1/1') (Short $rep)

# R3-SYMCHAIN
$d = NewRepo 'sym' @()
G $d @('branch', 'safe') | Out-Null
G $d @('branch', 'evil') | Out-Null
G $d @('symbolic-ref', 'refs/heads/main2', 'refs/heads/safe') | Out-Null
G $d @('symbolic-ref', 'HEAD', 'refs/heads/main2') | Out-Null
WriteF (Join-Path $root 'sym-b.gitconfig') $filter
G $d @('config', 'includeIf.onbranch:evil.path', '../../sym-b.gitconfig') | Out-Null
$before = (& $git -C $d config filter.y.clean) -join ''
$rep = Cost $d "`"$git`" -C `"$d`" symbolic-ref refs/heads/main2 refs/heads/evil"
$now = (& $git -C $d config filter.y.clean) -join ''
Row 'R3-SYMCHAIN' 'HEAD -> main2 -> safe, main2 pointed at evil after the scan: the stamp differs' ((Field $rep 'full') -eq '0' -and (Field $rep 'after') -eq '0/0' -and $before -eq '' -and $now -ne '') ("filter.y.clean before '{0}', after '{1}'; {2}" -f $before, $now, (Short $rep))

"FAIL rows: $fails"
exit $fails

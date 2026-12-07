<#
.SYNOPSIS
    Feature 455: S3 replayed with Git directly - the read guard against a repository's
    protocol.<x>.allow when GIT_NO_LAZY_FETCH is not honoured.

.DESCRIPTION
    The GUI row S3-LAZY passes on the negative control too: the plug-in also sets
    GIT_NO_LAZY_FETCH=1, which Git 2.51 honours, so the lazy fetch never starts there. The defect
    (review R1 F3) needs a Git that ignores that variable (before the 2024-05 security releases,
    e.g. 2.45.1). This replay removes the variable and runs the plug-in's read with each read guard:
    - S3-ENV: the plug-in's environment (GIT_NO_LAZY_FETCH=1), the old guard: no marker (why the
      GUI row cannot fail on Git 2.51);
    - S3-OLDGUARD: no GIT_NO_LAZY_FETCH, the guard before 455 (-c protocol.allow=never): the
      repository's protocol.ext.allow=always wins, the ext:: promisor runs (marker) - the defect;
    - S3-NEWGUARD: no GIT_NO_LAZY_FETCH, the 455 guard (SalGitReadGuardArgs: protocol.allow plus
      protocol.<file|ext|git|ssh|http|https>.allow=never): no marker.
    Fixture as part A's S3 (a blob:none partial clone whose remote is ext::<marker>). No GUI.
    Exit code = number of FAIL rows. Pure ASCII.
#>
[CmdletBinding()]
param()
$ErrorActionPreference = 'Stop'
$Repo = (Resolve-Path (Join-Path $PSScriptRoot '..\..\..')).Path
$ShotDir = Join-Path $env:TEMP 'tc455_s3replay'
. (Join-Path $Repo 'specs\098-long-path-overruns\probe\fix_probe_lib.ps1')
. (Join-Path $PSScriptRoot 'probe455_lib.ps1')
function FX([string]$n) { return (Join-Path $FxBase $n) }

$oldGlobal = $env:GIT_CONFIG_GLOBAL; $oldLazy = $env:GIT_NO_LAZY_FETCH
$fails = 0
try {
    $env:GIT_CONFIG_GLOBAL = $GlobalCfg; $env:GIT_CONFIG_NOSYSTEM = '1'
    Fx-Reset @('r_s3src', 'r_s3lazy')
    [void](Build-Helpers)
    $s = FX 'r_s3src'; New-Repo $s
    WriteF "$s\big.txt" "one`n"; Commit $s 'Lazy one'
    WriteF "$s\big.txt" "two`n"; Commit $s 'Lazy two'
    G $s @('config', 'uploadpack.allowFilter', 'true') | Out-Null
    G $FxBase @('clone', '-q', '--filter=blob:none', ('file://' + ($s -replace '\\', '/')), (FX 'r_s3lazy')) | Out-Null
    $d = FX 'r_s3lazy'
    $oid = GQ $d @('rev-parse', 'HEAD~1:big.txt')
    $missing = (GQ $d @('cat-file', '--batch-check=%(objectname)', '--batch-all-objects')) -notmatch $oid
    G $d @('config', 'remote.origin.url', ('ext::' + (New-Marker 'lazy') + ' %S x')) | Out-Null
    G $d @('config', 'protocol.ext.allow', 'always') | Out-Null
    Out ("Fixture {0}; blob {1} missing locally {2}; git {3}" -f $d, $oid, $missing, (& $RealGit --version))

    $old = @('-c', 'protocol.allow=never')
    $new = @('-c', 'protocol.allow=never') + @('file', 'ext', 'git', 'ssh', 'http', 'https' | ForEach-Object { '-c'; "protocol.$_.allow=never" })
    function Try-Read([string[]]$Guard, [bool]$NoLazy) {
        $mk = Join-Path $MarkDir 'm_lazy.hit'
        if (Test-Path -LiteralPath $mk) { Remove-Item -LiteralPath $mk -Force }
        if ($NoLazy) { $env:GIT_NO_LAZY_FETCH = '1' } else { $env:GIT_NO_LAZY_FETCH = $null }
        $ErrorActionPreference = 'Continue'
        $out = & $RealGit @Guard -C $d cat-file blob $oid 2>&1
        $code = $LASTEXITCODE
        $env:GIT_NO_LAZY_FETCH = $null
        $hit = Marker-Hit 'lazy'
        return @($hit, $code, (Tail (($out | ForEach-Object { "$_" }) -join ' ') 160))
    }
    $a = Try-Read $old $true
    Row 'S3-ENV' 'the plug-in environment (GIT_NO_LAZY_FETCH=1), the guard before 455: no marker' (V ($missing -and -not $a[0])) ("marker '{0}'; exit {1}; {2}" -f (Esc $a[0]), $a[1], $a[2])
    $b = Try-Read $old $false
    Row 'S3-OLDGUARD' 'without GIT_NO_LAZY_FETCH, the guard before 455: the promisor runs (the defect shown)' (V ($missing -and $b[0])) ("marker '{0}'; exit {1}; {2}" -f (Esc $b[0]), $b[1], $b[2])
    $c = Try-Read $new $false
    Row 'S3-NEWGUARD' 'without GIT_NO_LAZY_FETCH, the 455 guard: no marker' (V ($missing -and -not $c[0])) ("marker '{0}'; exit {1}; {2}" -f (Esc $c[0]), $c[1], $c[2])
}
catch {
    Out ("PROBE ERROR: " + $_.Exception.Message + ' @ ' + $_.InvocationInfo.PositionMessage)
    $fails++
}
finally {
    $env:GIT_CONFIG_GLOBAL = $oldGlobal; $env:GIT_CONFIG_NOSYSTEM = $null; $env:GIT_NO_LAZY_FETCH = $oldLazy
}
$failRows = @($script:Rows | Where-Object { $_.Verdict -eq 'FAIL' }).Count
if ($fails -gt $failRows) { $failRows = $fails }
Out ("FAIL rows: {0}" -f $failRows)
exit $failRows

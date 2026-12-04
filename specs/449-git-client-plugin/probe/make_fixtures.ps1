<#
.SYNOPSIS
    Feature 449: builds the fixture repositories of quickstart.md under %TEMP%\tc449 (no network).

.DESCRIPTION
    linear      100 commits on main
    branches    merges, an octopus merge, a criss-cross merge, lightweight and annotated tags, a stash,
                a sub folder (sub\deeper) for the start-folder rule
    status      staged / unstaged / untracked / renamed / deleted / conflicted (a merge left in
                progress), names with '*'-free specials ('[', emoji, a leading '-', Unicode), a CP1250
                file, a CRLF file, a file without a final newline, a 12 MB binary
    remote.git  a bare repository; clone = its clone, ahead 2 / behind 1
    lfs         a repository with Git LFS tracking *.bin (only when git lfs exists)
    big         (-Big) 100,000 generated commits through git fast-import
    Every commit uses a fixed identity and fixed dates, so the histories are the same on every run.
    Only %TEMP%\tc449 is written (it is deleted first unless -Keep). Pure ASCII.
#>
[CmdletBinding()]
param([switch]$Big, [switch]$Keep, [string]$Root)
$ErrorActionPreference = 'Stop'
if (-not $Root) { $Root = [IO.Path]::GetFullPath($env:TEMP).TrimEnd('\') + '\tc449' }
if ((Test-Path -LiteralPath $Root) -and -not $Keep) { Remove-Item -LiteralPath $Root -Recurse -Force }
[void][IO.Directory]::CreateDirectory($Root)
$Enc = New-Object Text.UTF8Encoding($false)
$script:Tick = 1700000000

function FxRun([string]$Dir, [string[]]$a, [switch]$MayFail) {
    $script:Tick += 3600
    $env:GIT_AUTHOR_DATE = "$($script:Tick) +0100"; $env:GIT_COMMITTER_DATE = "$($script:Tick) +0100"
    $out = & git.exe -C $Dir -c user.name=Fixture -c user.email=fixture@example.invalid -c core.autocrlf=false -c init.defaultBranch=main -c advice.detachedHead=false @a 2>&1
    if ($LASTEXITCODE -ne 0 -and -not $MayFail) { throw ("git " + ($a -join ' ') + " in $Dir failed: " + ($out -join ' ')) }
    return $out
}
function FxInit([string]$Dir, [switch]$Bare) {
    [void][IO.Directory]::CreateDirectory($Dir)
    if ($Bare) { & git.exe -c init.defaultBranch=main init -q --bare $Dir | Out-Null } else { & git.exe -c init.defaultBranch=main init -q $Dir | Out-Null }
    if (-not $Bare) {
        FxRun $Dir @('config', 'user.name', 'Fixture User') | Out-Null
        FxRun $Dir @('config', 'user.email', 'fixture@example.invalid') | Out-Null
        FxRun $Dir @('config', 'core.autocrlf', 'false') | Out-Null
    }
}
function Put([string]$Path, [string]$Text) { [void][IO.Directory]::CreateDirectory([IO.Path]::GetDirectoryName($Path)); [IO.File]::WriteAllText($Path, $Text, $Enc) }
function Commit([string]$Dir, [string]$Msg) { FxRun $Dir @('add', '-A') | Out-Null; FxRun $Dir @('commit', '-q', '-m', $Msg) | Out-Null }

# ---- linear ------------------------------------------------------------------------------------
$d = "$Root\linear"; FxInit $d
for ($i = 1; $i -le 100; $i++) { Put "$d\log.txt" ("entry $i`n" * $i); Commit $d "Linear commit $i" }
Write-Output "linear: 100 commits"

# ---- branches ----------------------------------------------------------------------------------
$d = "$Root\branches"; FxInit $d
Put "$d\a.txt" "a`n"; Put "$d\sub\deeper\readme.txt" "sub folder`n"; Commit $d 'Root'
FxRun $d @('tag', 'v0.1') | Out-Null
foreach ($b in @('topic/one', 'topic/two', 'topic/three')) {
    FxRun $d @('checkout', '-q', '-b', $b, 'main') | Out-Null
    Put "$d\$($b.Replace('/', '_')).txt" "$b`n"; Commit $d "Work on $b"
    Put "$d\$($b.Replace('/', '_')).txt" "$b 2`n"; Commit $d "More work on $b"
}
FxRun $d @('checkout', '-q', 'main') | Out-Null
Put "$d\a.txt" "a main`n"; Commit $d 'Main moves on'
FxRun $d @('merge', '-q', '--no-ff', '-m', 'Octopus merge of the topics', 'topic/one', 'topic/two', 'topic/three') | Out-Null
FxRun $d @('tag', '-a', 'v1.0', '-m', 'Release 1.0') | Out-Null
# criss-cross: x and y merge each other
FxRun $d @('checkout', '-q', '-b', 'cross/x', 'main') | Out-Null; Put "$d\x.txt" "x`n"; Commit $d 'Cross x'
FxRun $d @('checkout', '-q', '-b', 'cross/y', 'main') | Out-Null; Put "$d\y.txt" "y`n"; Commit $d 'Cross y'
FxRun $d @('checkout', '-q', 'cross/x') | Out-Null; FxRun $d @('merge', '-q', '--no-ff', '-m', 'Merge y into x', 'cross/y~0') | Out-Null
FxRun $d @('checkout', '-q', 'cross/y') | Out-Null; FxRun $d @('merge', '-q', '--no-ff', '-m', 'Merge x into y', 'cross/x~1') | Out-Null
FxRun $d @('checkout', '-q', 'main') | Out-Null
FxRun $d @('merge', '-q', '--no-ff', '-m', 'Merge the criss-cross', 'cross/x', 'cross/y') | Out-Null
FxRun $d @('tag', 'light-tag') | Out-Null
Put "$d\a.txt" "a stashed change`n"; FxRun $d @('stash', 'push', '-q', '-m', 'A stashed change') | Out-Null
Write-Output "branches: $((FxRun $d @('rev-list', '--all', '--count')) -join '') commits"

# ---- remote.git + clone (ahead 2 / behind 1) ---------------------------------------------------
$bare = "$Root\remote.git"; FxInit $bare -Bare
$seed = "$Root\seed"; FxInit $seed
Put "$seed\shared.txt" "shared`n"; Commit $seed 'Shared start'
FxRun $seed @('remote', 'add', 'origin', $bare) | Out-Null
FxRun $seed @('push', '-q', 'origin', 'main') | Out-Null
& git.exe clone -q $bare "$Root\clone" 2>&1 | Out-Null
FxRun "$Root\clone" @('config', 'user.name', 'Fixture User') | Out-Null
FxRun "$Root\clone" @('config', 'user.email', 'fixture@example.invalid') | Out-Null
Put "$seed\shared.txt" "shared`nfrom the team`n"; Commit $seed 'Team commit'; FxRun $seed @('push', '-q', 'origin', 'main') | Out-Null
Put "$Root\clone\mine.txt" "mine 1`n"; Commit "$Root\clone" 'Local commit 1'
Put "$Root\clone\mine.txt" "mine 2`n"; Commit "$Root\clone" 'Local commit 2'
FxRun "$Root\clone" @('fetch', '-q') | Out-Null
Remove-Item -LiteralPath $seed -Recurse -Force
Write-Output "clone: $((FxRun "$Root\clone" @('rev-list', '--left-right', '--count', 'main...origin/main')) -join '') (ahead behind)"

# ---- status -------------------------------------------------------------------------------------
$d = "$Root\status"; FxInit $d
$lines = ''; for ($k = 1; $k -le 60; $k++) { $lines += "line $k`r`n" }
Put "$d\crlf.txt" $lines
[IO.File]::WriteAllBytes("$d\cp1250.txt", [Text.Encoding]::GetEncoding(1250).GetBytes("P" + [char]0x0159 + [char]0x00ED + "li" + [char]0x0161 + " " + [char]0x017E + "lu" + [char]0x0165 + "ou" + [char]0x010D + "k" + [char]0x00FD + " k" + [char]0x016F + [char]0x0148 + "`r`nradek 2`r`n"))
Put "$d\nofinal.txt" "first`nsecond`nno final newline"
Put "$d\[bracket].txt" "bracket`n"
Put "$d\-leading.txt" "leading dash`n"
Put ("$d\emoji " + [char]::ConvertFromUtf32(0x1F600) + ".txt") "emoji`n"
Put ("$d\" + [char]0x010D + "esky.txt") "Unicode name`n"
Put "$d\torename.txt" "will be renamed`n"
Put "$d\todelete.txt" "will be deleted`n"
Put "$d\conflict.txt" "base`n"
Commit $d 'Status base'
FxRun $d @('checkout', '-q', '-b', 'other') | Out-Null; Put "$d\conflict.txt" "theirs`n"; Commit $d 'Theirs'
FxRun $d @('checkout', '-q', 'main') | Out-Null; Put "$d\conflict.txt" "mine`n"; Commit $d 'Mine'
# the working copy
$t = [IO.File]::ReadAllText("$d\crlf.txt"); Put "$d\crlf.txt" ($t.Replace("line 10`r`n", "line 10 changed`r`n").Replace("line 40`r`n", "line 40 changed`r`n").Replace("line 50`r`n", ""))
Put "$d\nofinal.txt" "first`nsecond changed`nno final newline"
FxRun $d @('mv', 'torename.txt', 'renamed.txt') | Out-Null
FxRun $d @('rm', '-q', 'todelete.txt') | Out-Null
Put "$d\staged-new.txt" "staged new`n"; FxRun $d @('add', 'staged-new.txt') | Out-Null
Put "$d\untracked.txt" "untracked`n"
$bin = New-Object byte[] (12MB); (New-Object Random 449).NextBytes($bin); [IO.File]::WriteAllBytes("$d\big.bin", $bin)
FxRun $d @('merge', 'other') -MayFail | Out-Null # leaves the merge with a conflict in progress
Write-Output "status: $(@(FxRun $d @('status', '--porcelain')).Count) status lines"

# ---- lfs ----------------------------------------------------------------------------------------
& git.exe lfs version 2>&1 | Out-Null
if ($LASTEXITCODE -eq 0) {
    $d = "$Root\lfs"; FxInit $d
    FxRun $d @('lfs', 'install', '--local') | Out-Null
    FxRun $d @('lfs', 'track', '*.bin') | Out-Null
    $b = New-Object byte[] 4096; (New-Object Random 7).NextBytes($b); [IO.File]::WriteAllBytes("$d\data.bin", $b)
    Put "$d\readme.txt" "lfs fixture`n"; Commit $d 'LFS start'
    Write-Output "lfs: created"
}
else { Write-Output "lfs: Git LFS not installed - fixture skipped" }

# ---- big ----------------------------------------------------------------------------------------
if ($Big) {
    $d = "$Root\big"; FxInit $d
    $sb = New-Object Text.StringBuilder
    $n = 100000
    for ($i = 1; $i -le $n; $i++) {
        $msg = "Generated commit $i"
        [void]$sb.Append("commit refs/heads/main`nmark :$i`ncommitter Fixture <fixture@example.invalid> $(1600000000 + $i * 60) +0000`ndata $($msg.Length)`n$msg`n")
        if ($i -gt 1) { [void]$sb.Append("from :$($i - 1)`n") }
        $content = "value $i`n"
        [void]$sb.Append("M 100644 inline file$($i % 50).txt`ndata $($content.Length)`n$content`n")
        if (($i % 997) -eq 0 -and $i -gt 2000) {
            # a side branch merged back keeps several lanes busy
            [void]$sb.Append("commit refs/heads/side$i`nmark :$($n + $i)`ncommitter Fixture <fixture@example.invalid> $(1600000000 + $i * 60 + 1) +0000`ndata 4`nside`nfrom :$($i - 1000)`n`n")
        }
    }
    $stream = "$Root\big.fi"
    [IO.File]::WriteAllText($stream, $sb.ToString(), $Enc)
    Get-Content -LiteralPath $stream -Raw | & git.exe -C $d fast-import --quiet 2>&1 | Out-Null
    & git.exe -C $d checkout -q -f main 2>&1 | Out-Null
    Remove-Item -LiteralPath $stream -Force
    Write-Output "big: $((FxRun $d @('rev-list', '--all', '--count')) -join '') commits"
}
Remove-Item Env:GIT_AUTHOR_DATE, Env:GIT_COMMITTER_DATE -ErrorAction SilentlyContinue
Write-Output "fixtures in $Root"

# H1: an untrusted repository whose configuration names marker programs everywhere a password could
# be read; the exact -c list GcFullArgs builds for an untrusted fetch (from h4.exe neutral) is used.
# Control: the same fetch with no neutralize list (a trusted run) must run the markers.
param([int]$Port = 18741)
$ErrorActionPreference = 'Stop'
$R = $PSScriptRoot
$fs = $R -replace '\\', '/'
$work = Join-Path $R 't1'
if (Test-Path $work) { Remove-Item -Recurse -Force $work }
New-Item -ItemType Directory -Force $work, (Join-Path $R 'home') | Out-Null
Remove-Item -Force -ErrorAction SilentlyContinue (Join-Path $R 'marker.log'), (Join-Path $R 'srv.log')

# private environment
$env:GIT_CONFIG_NOSYSTEM = '1'
$env:GIT_CONFIG_GLOBAL = Join-Path $R 'gitconfig'
$env:HOME = Join-Path $R 'home'
$env:GIT_TERMINAL_PROMPT = '0'
$env:LC_ALL = 'C'
Remove-Item Env:SSH_ASKPASS -ErrorAction SilentlyContinue
Remove-Item Env:GIT_ASKPASS -ErrorAction SilentlyContinue
# the run's askpass (stands for tcgitaskpass.exe: logged as "ours")
New-Item -ItemType Directory -Force (Join-Path $R 'ours') | Out-Null
Copy-Item -Force (Join-Path $R 'mark.exe') (Join-Path $R 'ours\ours-askpass.exe')
$env:GIT_ASKPASS = Join-Path $R 'ours\ours-askpass.exe'
$env:SSH_ASKPASS = $env:GIT_ASKPASS
$env:SSH_ASKPASS_REQUIRE = 'force'
$env:MARKLOG = Join-Path $R 'marker.log'

# the user's global configuration: one helper of the user (must not answer in an untrusted run)
Set-Content -Encoding ascii $env:GIT_CONFIG_GLOBAL "[credential]`n`thelper = !'$fs/mark.exe' USER-GLOBAL-HELPER`n"

$repo = Join-Path $work 'repo'
git init -q $repo
$inc = Join-Path $work 'inc.cfg'
Set-Content -Encoding ascii $inc @"
[credential]
	helper = !'$fs/mark.exe' REPO-INCLUDED-HELPER
[core]
	askPass = $fs/mark.exe
"@
$cfg = @"
[credential]
	helper = !'$fs/mark.exe' REPO-HELPER
[credential "http://127.0.0.1:$Port"]
	helper = !'$fs/mark.exe' REPO-URL-HELPER
[credential "127.0.0.1"]
	helper = !'$fs/mark.exe' REPO-PARTIAL-URL-HELPER
[credential "http://127.0.0.1"]
	username = victim
[include]
	path = $($inc -replace '\\','/')
[core]
	sshCommand = $fs/mark.exe REPO-SSH
[url "http://127.0.0.1:$Port/"]
	insteadOf = https://example.invalid/
[http]
	extraHeader = X-Evil: 1
[remote "origin"]
	url = https://example.invalid/r.git
	fetch = +refs/heads/*:refs/remotes/origin/*
"@
Add-Content -Encoding ascii (Join-Path $repo '.git\config') $cfg

# the scan GcTrustScan runs, and the -c list of an untrusted network run
$z = Join-Path $work 'local.z'
cmd /c "git -C `"$repo`" config --local --list -z --includes > `"$z`""
$neutral = & (Join-Path $R 'h4.exe') neutral $z 2>(Join-Path $work 'findings.txt')
"--- findings"; Get-Content (Join-Path $work 'findings.txt')
"--- -c list"; $neutral

$srv = Start-Process -PassThru -WindowStyle Hidden python -ArgumentList @((Join-Path $R 'srv401.py'), $Port)
Start-Sleep -Milliseconds 1200
try {
    function RunGit([string[]]$cs, [string[]]$tail, [string]$label) {
        $a = @('--no-pager', '--literal-pathspecs')
        foreach ($c in $cs) { $a += @('-c', $c) }
        $a += @('-C', $repo) + $tail
        Add-Content $env:MARKLOG "=== $label"
        Add-Content (Join-Path $R 'srv.log') "=== $label"
        $p = Start-Process -PassThru -NoNewWindow -Wait -FilePath git -ArgumentList ($a | ForEach-Object { if ($_ -match '[\s"]') { '"' + ($_ -replace '"', '\"') + '"' } else { $_ } }) -RedirectStandardError (Join-Path $work "$label.err") -RedirectStandardOutput (Join-Path $work "$label.out")
        "$label exit $($p.ExitCode): " + ((Get-Content (Join-Path $work "$label.err")) -join ' | ')
    }
    RunGit $neutral @('fetch', 'origin') 'untrusted-fetch'
    RunGit $neutral @('ls-remote', 'origin') 'untrusted-lsremote'
    RunGit $neutral @('credential', 'fill') 'untrusted-fill-noinput'
    # control: the trusted shape (global -c only + the protections; the Git Client's helper stands last)
    $trusted = @(& (Join-Path $R 'h4.exe') neutral (Join-Path $R 'empty.z') 2>$null | Where-Object { $_ -notmatch '^(core\.fsmonitor|core\.hooksPath|protocol\.ext|credential\.helper=)' })
    RunGit $trusted @('fetch', 'origin') 'trusted-fetch-control'
} finally {
    Stop-Process -Id $srv.Id -Force -ErrorAction SilentlyContinue
}
"--- marker.log"; if (Test-Path $env:MARKLOG) { Get-Content $env:MARKLOG } else { '(none)' }
"--- srv.log"; if (Test-Path (Join-Path $R 'srv.log')) { Get-Content (Join-Path $R 'srv.log') } else { '(none)' }

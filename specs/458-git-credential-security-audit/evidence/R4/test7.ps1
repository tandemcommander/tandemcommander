# Beyond the list: an untrusted LFS repository, a checkout (gccWrite: not a GcCredWants command, so no
# "-c credential.helper=") - Git LFS's smudge asks the user's credential helpers for the host the
# repository's tracked .lfsconfig names. The -c list is the untrusted one from h4.exe (no findings).
param([int]$Port = 18742)
$ErrorActionPreference = 'Stop'
$R = $PSScriptRoot
$fs = $R -replace '\\', '/'
$work = Join-Path $R 't7'
if (Test-Path $work) { Remove-Item -Recurse -Force $work }
New-Item -ItemType Directory -Force $work, (Join-Path $work 'home') | Out-Null
$env:GIT_CONFIG_NOSYSTEM = '1'
$env:GIT_CONFIG_GLOBAL = Join-Path $work 'gitconfig'
$env:HOME = Join-Path $work 'home'
$env:GIT_TERMINAL_PROMPT = '0'
$env:LC_ALL = 'C'
Remove-Item Env:SSH_ASKPASS, Env:GIT_ASKPASS -ErrorAction SilentlyContinue
$env:MARKLOG = Join-Path $work 'marker.log'
Remove-Item -Force -ErrorAction SilentlyContinue (Join-Path $R 'srv.log')
# the user's configuration: git lfs install's filter + one helper of the user
Set-Content -Encoding ascii $env:GIT_CONFIG_GLOBAL @"
[filter "lfs"]
	clean = git-lfs clean -- %f
	smudge = git-lfs smudge -- %f
	process = git-lfs filter-process
	required = true
[credential]
	helper = !'$fs/mark.exe' USER-GLOBAL-HELPER
"@
$repo = Join-Path $work 'repo'
git init -q -b main $repo
git -C $repo config user.email a@b.c; git -C $repo config user.name a
Set-Content -Encoding ascii (Join-Path $repo '.gitattributes') "*.bin filter=lfs diff=lfs merge=lfs -text`n"
Set-Content -Encoding ascii (Join-Path $repo '.lfsconfig') "[lfs]`n`turl = http://127.0.0.1:$Port/lfs`n"
git -C $repo add .gitattributes .lfsconfig; git -C $repo commit -qm base
git -C $repo checkout -qb other
# an LFS pointer whose object is not local
$oid = 'a' * 64
[IO.File]::WriteAllText((Join-Path $work 'ptr'), "version https://git-lfs.github.com/spec/v1`noid sha256:$oid`nsize 12`n")
$blob = git -C $repo hash-object -w (Join-Path $work 'ptr')
git -C $repo update-index --add --cacheinfo "100644,$blob,big.bin"
git -C $repo commit -qm lfs
git -C $repo checkout -q main
# the repository's own config: nothing (no finding) -> the untrusted -c list without neutralize values
$neutral = @(& (Join-Path $R 'h4.exe') neutral (Join-Path $R 'empty.z') 2>$null | Where-Object { $_ -notmatch '^credential\.' })
$srv = Start-Process -PassThru -WindowStyle Hidden python -ArgumentList @((Join-Path $R 'srv401.py'), $Port)
Start-Sleep -Milliseconds 1200
try {
    $a = @('--no-pager', '--literal-pathspecs')
    foreach ($c in $neutral) { $a += @('-c', $c) }
    Add-Content $env:MARKLOG '=== untrusted switch (gccWrite)'
    & git @a -C $repo switch other 2>&1 | Select-Object -First 4 | ForEach-Object { "  switch: $_" }
    Remove-Item -Force -ErrorAction SilentlyContinue (Join-Path $repo '.git\index.lock'); git -C $repo checkout -qf main 2>$null
    Add-Content $env:MARKLOG '=== untrusted pull-shaped (GcCredWants adds credential.helper= - same checkout)'
    Remove-Item -Force -ErrorAction SilentlyContinue (Join-Path $repo '.git\index.lock')
    & git @a -c credential.helper= -C $repo switch other 2>&1 | Select-Object -First 4 | ForEach-Object { "  switch+reset: $_" }
} finally { Stop-Process -Id $srv.Id -Force -ErrorAction SilentlyContinue }
'--- marker.log'; if (Test-Path $env:MARKLOG) { Get-Content $env:MARKLOG } else { '(none)' }
'--- srv.log'; if (Test-Path (Join-Path $R 'srv.log')) { Get-Content (Join-Path $R 'srv.log') } else { '(none)' }



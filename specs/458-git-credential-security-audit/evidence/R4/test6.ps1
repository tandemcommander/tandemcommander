# H6: does Git (as the plug-in starts it: -C <repository>, the repository as Git's current folder)
# start a helper program planted in the repository folder? helper "foo" -> git-credential-foo(.exe);
# "manager" with a planted git-credential-manager.exe; a planted git.exe / sh.exe for the "!" helper
$ErrorActionPreference = 'Stop'
$R = $PSScriptRoot
$fs = $R -replace '\\', '/'
$work = Join-Path $R 't6'
if (Test-Path $work) { Remove-Item -Recurse -Force $work }
New-Item -ItemType Directory -Force $work, (Join-Path $work 'home') | Out-Null
$env:GIT_CONFIG_NOSYSTEM = '1'
$env:GIT_CONFIG_GLOBAL = Join-Path $work 'gitconfig'
$env:HOME = Join-Path $work 'home'
$env:GIT_TERMINAL_PROMPT = '0'
$env:LC_ALL = 'C'
$env:GCM_INTERACTIVE = 'never'
Remove-Item Env:SSH_ASKPASS, Env:GIT_ASKPASS -ErrorAction SilentlyContinue
$env:MARKLOG = Join-Path $work 'marker.log'
$repo = Join-Path $work 'repo'
git init -q $repo
foreach ($n in 'git-credential-foo.exe', 'git-credential-manager.exe', 'git.exe', 'sh.exe', 'bash.exe', 'ssh.exe', 'cmd.exe') {
    Copy-Item -Force (Join-Path $R 'mark.exe') (Join-Path $repo $n)
}
Set-Content -Encoding ascii $env:GIT_CONFIG_GLOBAL "[credential]`n`thelper = foo`n`thelper = !'$fs/mark.exe' BANG-HELPER`n"
Push-Location (Join-Path $R 'home') -ErrorAction SilentlyContinue
foreach ($pathCase in @('normal', 'trailing-semicolon')) {
    $save = $env:PATH
    if ($pathCase -eq 'trailing-semicolon') { $env:PATH = $env:PATH.TrimEnd(';') + ';;' }
    Add-Content $env:MARKLOG "=== PATH $pathCase"
    "protocol=https`nhost=example.com`n`n" | git -C $repo credential fill 2>&1 | ForEach-Object { "  [$pathCase] $_" }
    "protocol=https`nhost=example.com`n`n" | git -C $repo -c "core.sshCommand=ssh -o BatchMode=yes" ls-remote ssh://127.0.0.1:1/x 2>&1 | Select-Object -First 2 | ForEach-Object { "  [$pathCase ssh] $_" }
    $env:PATH = $save
}
Pop-Location
'--- marker.log (a line from the repository folder = planted program ran)'
Get-Content $env:MARKLOG

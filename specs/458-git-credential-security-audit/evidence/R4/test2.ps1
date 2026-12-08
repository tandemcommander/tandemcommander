# H2: the helpers the Sign-In dialog shows (SalGitCredHelpersFor), the path it uses (GcSiHttpPath:
# config --get-urlmatch credential.useHttpPath) and what Git really does - for the dialog's own
# request (fields, path only when GcSiHttpPath says so) and for a fetch's request (url=, as http.c)
$ErrorActionPreference = 'Stop'
$R = $PSScriptRoot
$fs = $R -replace '\\', '/'
$work = Join-Path $R 't2'
if (Test-Path $work) { Remove-Item -Recurse -Force $work }
New-Item -ItemType Directory -Force $work, (Join-Path $R 'home') | Out-Null
$env:GIT_CONFIG_NOSYSTEM = '1'
$env:GIT_CONFIG_GLOBAL = Join-Path $work 'gitconfig'
$env:HOME = Join-Path $R 'home'
$env:GIT_TERMINAL_PROMPT = '0'
$env:LC_ALL = 'C'
Remove-Item Env:SSH_ASKPASS, Env:GIT_ASKPASS -ErrorAction SilentlyContinue
$env:MARKLOG = Join-Path $work 'marker.log'
$env:MARKSTDIN = '1'
$repo = Join-Path $work 'repo'
git init -q $repo
$h = "!'$fs/mark.exe'"

function Case([string]$name, [string]$cfg, [string]$remote) {
    Set-Content -Encoding ascii $env:GIT_CONFIG_GLOBAL $cfg
    "=================== $name  (remote $remote)"
    $u = [Uri]$remote
    $scheme = $u.Scheme; $hostp = $u.Authority -replace '^[^@]*@', ''; $path = $u.AbsolutePath.TrimStart('/')
    $user = if ($u.UserInfo) { $u.UserInfo } else { '' }
    $dialogUrl = "${scheme}://$hostp/$path"   # gcsignin.cpp:706 (no user)
    $z = Join-Path $work "$name.z"
    cmd /c "git -C `"$repo`" config --show-scope --show-origin -z --get-regexp ^credential\. > `"$z`""
    "dialog shows (SalGitCredHelpersFor '$dialogUrl'):"
    & (Join-Path $R 'h4.exe') helpers $z $dialogUrl | ForEach-Object { "   $_" }
    $hp = (git -C $repo config --type=bool --get-urlmatch credential.useHttpPath $dialogUrl) 2>$null
    "GcSiHttpPath: get-urlmatch useHttpPath = '$hp'"
    $req = "protocol=$scheme`nhost=$hostp`n"
    if ($hp -eq 'true') { $req += "path=$path`n" }
    if ($user) { $req += "username=$user`n" }
    Remove-Item -Force -ErrorAction SilentlyContinue $env:MARKLOG
    $req + "`n" | git -C $repo -c core.askPass= credential fill 2>$null | Out-Null
    "Git, the dialog's request:"
    if (Test-Path $env:MARKLOG) { Get-Content $env:MARKLOG | ForEach-Object { '   ' + ($_ -replace '^RAN \S+ ', '' -replace '\| cwd=\S+ \|', '') } } else { '   (no helper)' }
    Remove-Item -Force -ErrorAction SilentlyContinue $env:MARKLOG
    "url=$remote`n`n" | git -C $repo -c core.askPass= credential fill 2>$null | Out-Null
    "Git, a fetch's request (url=):"
    if (Test-Path $env:MARKLOG) { Get-Content $env:MARKLOG | ForEach-Object { '   ' + ($_ -replace '^RAN \S+ ', '' -replace '\| cwd=\S+ \|', '') } } else { '   (no helper)' }
}

Case 'partial-host' "[credential]`n`thelper = $h GENERIC`n[credential `"example.com`"]`n`thelper = $h PARTIAL-HOST`n" 'https://example.com/org/repo.git'
Case 'user-scoped' "[credential]`n`thelper = $h GENERIC`n[credential `"https://alice@example.com`"]`n`thelper = $h ALICE-ONLY`n" 'https://alice@example.com/org/repo.git'
Case 'path-scoped' "[credential]`n`thelper = $h GENERIC`n[credential `"https://example.com/org`"]`n`thelper = $h PATH-ORG`n" 'https://example.com/org/repo.git'
Case 'usehttppath-order' "[credential `"https://example.com`"]`n`tuseHttpPath = true`n[credential]`n`tuseHttpPath = false`n`thelper = $h H`n" 'https://example.com/org/repo.git'
Case 'usehttppath-partial' "[credential `"example.com`"]`n`tuseHttpPath = true`n[credential]`n`thelper = $h H`n" 'https://example.com/org/repo.git'
Case 'url-reset' "[credential]`n`thelper = $h FIRST`n[credential `"https://example.com`"]`n`thelper =`n[credential]`n`thelper = $h AFTER-RESET`n" 'https://example.com/org/repo.git'
Case 'pct-user' "[credential]`n`thelper = $h H`n" 'https://john%40corp@example.com/org/repo.git'

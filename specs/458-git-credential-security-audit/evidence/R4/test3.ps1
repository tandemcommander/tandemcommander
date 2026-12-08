# H3: "Use Git Credential Manager" - the exact Git calls of useGcm (gcsignin.cpp:1027, 1121, 1129)
# replayed in a private global configuration; then which helpers Git asks for a server afterwards.
# Also H2-fix check: a request with path= while useHttpPath is off matches path-scoped helpers.
$ErrorActionPreference = 'Stop'
$R = $PSScriptRoot
$fs = $R -replace '\\', '/'
$work = Join-Path $R 't3'
if (Test-Path $work) { Remove-Item -Recurse -Force $work }
New-Item -ItemType Directory -Force $work | Out-Null
$env:GIT_CONFIG_NOSYSTEM = '1'
$env:GIT_TERMINAL_PROMPT = '0'
$env:LC_ALL = 'C'
Remove-Item Env:SSH_ASKPASS, Env:GIT_ASKPASS -ErrorAction SilentlyContinue
$env:MARKLOG = Join-Path $work 'marker.log'
$env:MARKSTDIN = '1'
$h = "!'$fs/mark.exe'"
$repo = Join-Path $work 'repo'
git init -q $repo

function Helpers([string]$label, [string]$req) {
    Remove-Item -Force -ErrorAction SilentlyContinue $env:MARKLOG
    $req | git -C $repo -c core.askPass= credential fill 2>$null | Out-Null
    "  Git asks ($label):"
    if (Test-Path $env:MARKLOG) { Get-Content $env:MARKLOG | ForEach-Object { '     ' + ($_ -replace '^RAN \S+ ', '' -replace '\| cwd=\S+ \|', '') } } else { '     (no helper)' }
}
function UseGcm([string]$label) {
    "---- $label"
    $out = cmd /c "git -C `"$repo`" config --global --show-origin -z --get-all credential.helper"
    $parts = $out -split "`0"
    $origins = @()
    for ($i = 0; $i + 1 -lt $parts.Count; $i += 2) {
        $o = $parts[$i] -replace '^file:', ''
        "  confirmation lists: credential.helper = '$($parts[$i+1])'  ($o)"
        if ($origins -notcontains $o) { $origins += $o }
    }
    foreach ($o in $origins) { git -C $repo config --file $o --unset-all credential.helper; "  unset-all in $o -> exit $LASTEXITCODE" }
    git -C $repo config --global --add credential.helper "$h MANAGER-STANDIN"
    "  add -> exit $LASTEXITCODE"
}

# A: URL-scoped and included plain-text store lines at the global level
$env:HOME = Join-Path $work 'homeA'
$env:GIT_CONFIG_GLOBAL = ''
Remove-Item Env:GIT_CONFIG_GLOBAL
New-Item -ItemType Directory -Force $env:HOME | Out-Null
Set-Content -Encoding ascii (Join-Path $env:HOME 'creds.inc') "[credential]`n`thelper = $h STORE-VIA-INCLUDE`n"
Set-Content -Encoding ascii (Join-Path $env:HOME '.gitconfig') "[include]`n`tpath = creds.inc`n[credential]`n`thelper = $h STORE-GENERIC`n[credential `"https://github.com`"]`n`thelper = $h STORE-URL-SCOPED`n"
Helpers 'before' "protocol=https`nhost=github.com`n`n"
UseGcm 'A: include + URL-scoped'
Helpers 'after' "protocol=https`nhost=github.com`n`n"
'  ~/.gitconfig now:'; Get-Content (Join-Path $env:HOME '.gitconfig') | ForEach-Object { "     $_" }

# B: ~/.gitconfig is a symbolic link to a dotfiles file
$env:HOME = Join-Path $work 'homeB'
New-Item -ItemType Directory -Force $env:HOME, (Join-Path $work 'dotfiles') | Out-Null
$target = Join-Path $work 'dotfiles\gitconfig'
Set-Content -Encoding ascii $target "[user]`n`tname = Keep Me`n[credential]`n`thelper = $h OLD`n"
try {
    New-Item -ItemType SymbolicLink -Path (Join-Path $env:HOME '.gitconfig') -Target $target | Out-Null
    UseGcm 'B: symlinked ~/.gitconfig'
    $it = Get-Item (Join-Path $env:HOME '.gitconfig')
    "  ~/.gitconfig link type after: '$($it.LinkType)'  target: $($it.Target)"
    '  dotfiles target now:'; Get-Content $target | ForEach-Object { "     $_" }
} catch { "  B: no symlink privilege: $($_.Exception.Message)" }

# C: HOME not set - which file does Git write, which does the dialog name (HOME, else USERPROFILE)?
Remove-Item Env:HOME
$saveDrive = $env:HOMEDRIVE; $savePath = $env:HOMEPATH; $saveProfile = $env:USERPROFILE
$hd = Join-Path $work 'homedrive'
New-Item -ItemType Directory -Force $hd, (Join-Path $work 'profile') | Out-Null
$env:HOMEDRIVE = $hd.Substring(0, 2); $env:HOMEPATH = $hd.Substring(2)
$env:USERPROFILE = Join-Path $work 'profile'
"---- C: HOME unset, HOMEDRIVE+HOMEPATH=$hd, USERPROFILE=$env:USERPROFILE"
"  dialog names: $env:USERPROFILE\.gitconfig"
git -C $repo config --global --add credential.helper manager 2>&1 | ForEach-Object { "  $_" }
"  file Git wrote: " + ((Get-ChildItem -Recurse -Force -Filter .gitconfig $work | Where-Object { $_.FullName -like "*homedrive*" -or $_.FullName -like "*profile*" }).FullName -join ', ')
$env:HOMEDRIVE = $saveDrive; $env:HOMEPATH = $savePath; $env:USERPROFILE = $saveProfile

# D (H2 fix check): path= sent while useHttpPath is off
$env:HOME = Join-Path $work 'homeD'
New-Item -ItemType Directory -Force $env:HOME | Out-Null
Set-Content -Encoding ascii (Join-Path $env:HOME '.gitconfig') "[credential `"https://example.com/org`"]`n`thelper = $h PATH-ORG`n"
"---- D: path-scoped helper, useHttpPath off"
Helpers 'request without path (the dialog today)' "protocol=https`nhost=example.com`nusername=u`npassword=p`n`n"
Helpers 'request with path= (suggested fix)' "protocol=https`nhost=example.com`npath=org/repo.git`n`n"
Remove-Item -Force -ErrorAction SilentlyContinue $env:MARKLOG
"protocol=https`nhost=example.com`nusername=u`npassword=p`n`n" | git -C $repo credential approve 2>&1 | Out-Null
"  approve without path: exit $LASTEXITCODE, helpers run: " + $(if (Test-Path $env:MARKLOG) { (Get-Content $env:MARKLOG).Count } else { 0 })

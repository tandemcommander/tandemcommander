# R8: (1) GcRunAsk's clone query "config --global --get core.askPass" misses a value in an included
# file (the sshCommand query of GcRun passes --includes); (2) does "git -C <parent> clone" read the
# configuration of a repository around <parent>?
$ErrorActionPreference = 'Continue'
$D = 'C:\Users\pavel\AppData\Local\Temp\claude\s\475274651813\scratchpad\audit\R8'
$Q = "$D\q"
if (Test-Path $Q) { Remove-Item -Recurse -Force $Q }
New-Item -ItemType Directory -Force "$Q\home" | Out-Null
$env:GIT_CONFIG_NOSYSTEM = '1'
$env:GIT_CONFIG_GLOBAL = "$Q\gitconfig"
$env:HOME = "$Q\home"
$env:GIT_TERMINAL_PROMPT = '0'
Set-Content -Encoding ascii "$Q\inc.cfg" "[core]`n`taskPass = C:/my/askpass.exe`n[core]`n`tsshCommand = ssh -i C:/my/key"
Set-Content -Encoding ascii "$Q\gitconfig" "[include]`n`tpath = $($Q.Replace('\','/'))/inc.cfg"
Push-Location $Q
"(1) the clone query as GcRunAsk runs it: git config --global --get core.askPass"
& git config --global --get core.askPass; "    exit $LASTEXITCODE"
"    with --includes (as GcRun's sshCommand query):"
& git config --global --includes --get core.askPass; "    exit $LASTEXITCODE"
"    what Git itself uses (no file named):"
& git config --get core.askPass; "    exit $LASTEXITCODE"
Pop-Location
# (2)
$P = "$Q\outer"
& git init -q $P
& git -C $P config url.http://127.0.0.1:1/.insteadOf http://example.invalid/
"(2) git -C <repo> clone http://example.invalid/x <repo>\sub:"
& git -C $P clone http://example.invalid/x "$P\sub" 2>&1 | ForEach-Object { "    $_" }

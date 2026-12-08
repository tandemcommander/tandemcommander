# R8-2: a write (checkout / merge) killed while a filter waits - as Git LFS's smudge waits for a
# sign-in question that the user cancels (TerminateJobObject) - leaves index.lock and a half-updated tree
$ErrorActionPreference = 'Continue'
$D = 'C:\Users\pavel\AppData\Local\Temp\claude\s\475274651813\scratchpad\audit\R8'
$R = "$D\kw"
if (Test-Path $R) { Remove-Item -Recurse -Force $R }
New-Item -ItemType Directory -Force "$R\home" | Out-Null
$env:GIT_CONFIG_NOSYSTEM = '1'
$env:GIT_CONFIG_GLOBAL = "$R\gitconfig"
$env:HOME = "$R\home"
$env:GIT_TERMINAL_PROMPT = '0'
Set-Content -Encoding ascii "$R\gitconfig" "[user]`n`tname = t`n`temail = t@t`n[init]`n`tdefaultBranch = main"
& git init -q "$R\repo"
Set-Location "$R\repo"
Set-Content -Encoding ascii .gitattributes "*.bin filter=slow"
1..5 | ForEach-Object { Set-Content -Encoding ascii "f$_.bin" "main $_" }
& git add -A; & git commit -q -m base
& git switch -q -c other
1..5 | ForEach-Object { Set-Content -Encoding ascii "f$_.bin" "other $_" }
& git add -A; & git commit -q -m other
& git switch -q main
# the smudge "downloads": the third file waits (a question open)
& git config filter.slow.clean cat
& git config filter.slow.smudge ("sh '" + $D.Replace('\', '/') + "/slowsmudge.sh'")
& git config filter.slow.required true
$p = Start-Process -FilePath git -ArgumentList @('merge', '--ff-only', 'other') -PassThru -WindowStyle Hidden -WorkingDirectory "$R\repo"
Start-Sleep -Seconds 4
"while the filter waits: index.lock = " + (Test-Path "$R\repo\.git\index.lock")
& taskkill /T /F /PID $p.Id | Out-Null
Start-Sleep -Seconds 1
"after the kill: index.lock = " + (Test-Path "$R\repo\.git\index.lock")
"HEAD: " + (& git log -1 --format=%s)
"files: " + ((1..5 | ForEach-Object { (Get-Content "f$_.bin") }) -join ', ')
"a next write: " + ((& git switch -q other 2>&1) -join ' | ')
Set-Location $D

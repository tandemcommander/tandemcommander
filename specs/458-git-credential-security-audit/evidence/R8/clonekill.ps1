# R8: a clone killed while its credential question is open (= a cancelled sign-in, TerminateJobObject)
# leaves its target folder; a clone whose question fails normally removes it (Git's own cleanup)
$ErrorActionPreference = 'Stop'
$D = 'C:\Users\pavel\AppData\Local\Temp\claude\s\475274651813\scratchpad\audit\R8'
$env:GIT_CONFIG_NOSYSTEM = '1'
$env:GIT_CONFIG_GLOBAL = "$D\gitconfig"
$env:HOME = "$D\home"
$env:GIT_TERMINAL_PROMPT = '0'
Remove-Item Env:GCM_INTERACTIVE -ErrorAction SilentlyContinue
$port = 18431
$srv = Start-Process -FilePath python -ArgumentList @('-I', "$D\srv401.py", "$port", '60') -PassThru -WindowStyle Hidden
Start-Sleep -Milliseconds 1500
try {
    foreach ($case in @('fail', 'kill')) {
        $target = "$D\t\clone_$case"
        if (Test-Path $target) { Remove-Item -Recurse -Force $target }
        $env:GIT_ASKPASS = if ($case -eq 'fail') { "$D\askfail.sh" } else { "$D\askslow.sh" }
        $p = Start-Process -FilePath git -ArgumentList @('-c', 'credential.helper=', 'clone', '--progress', "http://127.0.0.1:$port/repo.git", $target) -PassThru -WindowStyle Hidden -RedirectStandardError "$D\t\clone_$case.err"
        if ($case -eq 'kill') {
            Start-Sleep -Seconds 4
            "kill: target exists while the question is open: " + (Test-Path $target)
            # the whole tree, as TerminateJobObject does
            & taskkill /T /F /PID $p.Id | Out-Null
            Start-Sleep -Seconds 1
        } else {
            $null = $p.WaitForExit(30000)
            "fail: exit " + $p.ExitCode
        }
        "${case}: target exists afterwards: " + (Test-Path $target)
        if (Test-Path $target) { "  contents: " + ((Get-ChildItem -Force -Recurse $target | Measure-Object).Count) + " items; .git: " + (Test-Path "$target\.git") }
        "  stderr: " + ((Get-Content "$D\t\clone_$case.err" -ErrorAction SilentlyContinue) -join ' | ')
    }
} finally {
    Stop-Process -Id $srv.Id -Force -ErrorAction SilentlyContinue
}

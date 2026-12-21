# Contract - the host command `tools/regression/run-regression.ps1`

```text
powershell -NoProfile -ExecutionPolicy Bypass -File tools\regression\run-regression.ps1
    [-Build <Release tree or unpacked portable ZIP>]   default build\tandemcommander\Release_x64 ($env:OPENSAL_BUILD_DIR honoured)
    [-Out <empty or new folder>]                        default %TEMP%\tc-regression-<yyyyMMdd-HHmmss>
    [-States cp1250-lpe1,cp1250-lpe0,utf8-lpe1,utf8-lpe0]   default all four
    [-Tests <group,...>]                                default all: browse,copy,move,delete,rename,find,view,compare,pack,unpack
    [-Manifest <alternative manifest for the negative control>]  (only with -Tests copy)
    [-KeepSandbox]                                      leave the sandbox running for inspection
    [-Minutes <n>]                                      overall limit, default 180
```

Help: `Get-Help tools\regression\run-regression.ps1 -Full` (comment-based help).

Refuses (exit 101..105, nothing started): `wsb.exe` missing (101); a sandbox already runs (102); the build has
no `tandemcommander.exe` (103); `-Out` exists and is not empty (104); not on Windows PowerShell / bad option (105).
Exit 106: the sandbox did not become ready (results so far kept). Otherwise exit = number of FAIL rows.

Outputs under `-Out`: `host.log`, `summary.txt`, `<state>\results.jsonl`, `<state>\suite.log`,
`<state>\state.txt`, `<state>\shots\*.png`, `<state>\verify\*.csv`, `<state>\Application.evtx`,
`<state>\events.txt`, `<state>\dumps\*`, `<state>\reports\TC*.TXT`.

Host guarantees: no write to the host registry, clipboard or desktop (the session is on a hidden desktop); the
sandbox is stopped at the end (unless `-KeepSandbox`), also after an error or timeout.

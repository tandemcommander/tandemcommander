# Quickstart - validating 496

Prerequisites: Windows PowerShell 5.1; a validly signed installer (e.g. the maintainer's
`setup\output\tandemcommander-0.6.0-x64-setup.exe`); a local copy of the pinned wingetcreate
(download it once from the pinned URL in `tools/winget/wingetcreate-pin.ps1` and check its SHA-256).

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File specs\496-pinned-wingetcreate\probe\winget_publish_probe.ps1 `
  -Repo (Get-Location).Path `
  -SignedInstaller setup\output\tandemcommander-0.6.0-x64-setup.exe `
  -WingetCreateCopy <path>\wingetcreate.exe `
  -UnsignedExe build\tandemcommander\Debug_x64\tandemcommander.exe `
  -Network
```

Expected: R1-R7 PASS, `rows: 7, failed: 0`, exit 0; `git status` clean afterwards (the probe's
`tools\winget\manifests\9.9.9` is removed). Before the fix (main's publish.ps1): 5 FAIL, 2 NOT DRIVEN; the fake on PATH received the token. `-Network` (R6) downloads the real pinned release from GitHub; without it R6 is NOT DRIVEN.

Nothing is submitted: no row that reaches a genuine wingetcreate has a token (R3, R5, R6 stop on
`no GitHub token`).

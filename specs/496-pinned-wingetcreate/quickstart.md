# Quickstart - validating 496

Prerequisites: Windows PowerShell 5.1; a validly signed installer (e.g. the maintainer's
`setup\output\tandemcommander-0.6.0-x64-setup.exe`); a local copy of the pinned wingetcreate
(download it once from the pinned URL in `tools/winget/wingetcreate.ps1` and check its SHA-256).

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File specs\496-pinned-wingetcreate\probe\winget_publish_probe.ps1 `
  -Repo (Get-Location).Path `
  -SignedInstaller setup\output\tandemcommander-0.6.0-x64-setup.exe `
  -WingetCreateCopy <path>\wingetcreate.exe `
  -UnsignedExe build\tandemcommander\Debug_x64\tandemcommander.exe
```

Expected: R1-R4 PASS, `rows: 4, failed: 0`, exit 0; `git status` clean afterwards (the probe's
`tools\winget\manifests\9.9.9` is removed). Before the fix: 4/4 FAIL, the fake on PATH received the token.

Nothing is submitted: rows R1/R2 stop before any genuine wingetcreate runs, R3 runs with no token
and stops on `no GitHub token`.

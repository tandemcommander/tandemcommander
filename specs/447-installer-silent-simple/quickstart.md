# Quickstart: validating 447 installer-silent-simple

All commands from the repository root. Nothing here needs administrator rights unless marked.

## 1. Static checks

```powershell
python tools/check_licence_files.py          # the licence entries of [Files] still match the portable ZIP
Select-String -Path setup\tandemcommander.iss -Pattern 'LicenseFile|Disclaimer|CustomMessages'   # no output
Select-String -Path setup\tandemcommander.iss -Pattern 'DisableReadyPage=yes|msgButtonInstall'    # both present
```

## 2. The real script compiles (Inno Setup 7, unsigned, into a scratch folder)

```powershell
& "$env:ProgramFiles\Inno Setup 7\ISCC.exe" /Q /O"$env:TEMP\tc447" setup\tandemcommander.iss
```

Expected: exit code 0, `tandemcommander-<ver>-x64-setup.exe` in `%TEMP%\tc447` (never compile a
test build into `setup\output`).

## 3. The probe (hidden desktop, per user only, its own AppId)

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File tools\run_on_hidden_desktop.ps1 `
  -Log "$env:TEMP\tc447_probe_log.txt" `
  -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File specs\447-installer-silent-simple\probe\installer_probe.ps1"
```

It generates `TC447 Probe` from `setup\tandemcommander.iss` (identity and payload replaced, every
`[Setup]`, `[Languages]` and `[Code]` line kept), compiles it and runs the cases of
`probe/installer_probe.ps1`'s header: the negative control (`/VERYSILENT` without
`/SUPPRESSMSGBOXES` stops at the install-mode question), the unattended per-user install and
update, the interactive fresh install (English) and update (Czech) page by page with the *Next*
caption, the real installer per user into a scratch folder with its licence texts, and the silent
uninstalls. Result: `probe/result.txt`, every row `PASS`, `NOT DRIVEN` rows name the person's step.

## 4. Steps owed to a person (elevation / UAC on a real desktop)

- Elevated shell: the winget pre-submission check of `tools/winget/README.md` on the new installer
  (`/VERYSILENT /SUPPRESSMSGBOXES /NORESTART /SP- /LOG=...` -> exit code 0, per machine).
- Elevated shell, on a machine with 0.4.0 per machine: the same command without a switch updates
  it in place (`C:\Program Files\Tandem Commander`).
- Normal shell, fresh machine: `/VERYSILENT /SUPPRESSMSGBOXES /NORESTART` raises a UAC prompt
  (documented behaviour of the per-machine default).
- Interactive install on a real desktop in one more language: no licence, no disclaimer, no Ready
  page; the tasks page's button reads *Install* in that language.

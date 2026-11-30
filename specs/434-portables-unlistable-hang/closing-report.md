# Closing report - 434-portables-unlistable-hang
Backlog item: portables-a-device-object-whose-properties-cannot-be-read - Portables: a device object whose properties cannot be read hangs the program
Outcome: closed

## What changed

- `src/plugins/portables/fxfs.cpp` / `fxfs.h` (`CFxPluginFSInterface`, the plug-in's framework):
  a failed `ListCurrentPath` records the path and the device's error; the next `ChangePath` takes the
  record and, for that same path, shows the existing "Error Changing Directory" box once and changes to
  the parent folder (at the device list: returns FALSE, the core leaves the file system). Before, it
  accepted the same path again and the core's change-and-list loop never ended.
- The same failure path now frees what it listed (`dir->Clear(pluginData)`, the data interface deleted),
  as `spl_fs.h` asks - finding fixed on the way.
- `src/common/salwpdrules.h`: `SalWpdAfterFailedListing`; `src/saltests/saltests.cpp`:
  `TestWpdFailedListing434`.
- `specs/433-portables-file-ops/probe/wpd433_probe.ps1`: `LIST-FAIL` runs by default and drives the
  opening of such a folder; new row `LIST-FAIL-REFRESH`; `-Portable` refuses a non-portable tree.
- The core, the plug-in ABI, UI strings, settings: unchanged.

## Measurements (before / after, commands)

- Before (`371826ed`): `tools\run_on_hidden_desktop.ps1 ... wpd433_probe.ps1 -Exe build\tandemcommander\Debug_x64_portable\tandemcommander.exe -Portable -Only LIST-FAIL`
  -> `LIST-FAIL END FAIL ... WM_NULL False` (`probe/result_before.txt`).
- Negative control of the new rows (this branch with `main`'s `fxfs.*`): 4 FAIL, both rows hang
  (`probe/result_negative.txt`).
- After: the two rows 5 PASS / 0 FAIL (`probe/result_after_rows.txt`); the whole probe `-Portable`
  **93 PASS / 0 FAIL** (`probe/result_after.txt`).

## Checks (encoding guard, build, saltests, probes - with numbers)

- `python tools/check_encoding.py --strict` -> `TOTAL: 0 finding(s)`.
- `.\build.cmd` and `.\build.cmd portable` -> `BUILD SUCCEEDED`.
- `saltests` -> `saltests: 287800 checks, 0 failed`.
- Probe `wpd433_probe` 93 PASS / 0 FAIL; REGISTRY CHECK PASS.
- No UI string / dialog changed: no `.slt` refresh.

## Reviews (findings and what was done)

Review 1 (refute-first): no MUST, no SHOULD; 13 PASS / 0 FAIL on its own copy of the probe with four
extra rows (nested failure, start in the folder, Change Directory mode 3, recovery), its negative
control without the leak fix FAILs. NOTEs: several boxes for a nested failure (accepted), the saltests
rule is a truth table (accepted, the probe covers the rest), spec wording of the top level (fixed), an
environment quirk of `powershell.exe` under PowerShell 7 (accepted). Details: `fix-log.md` *Review*.

## Owed to a person (the lines added to the release checklist)

- 1 line added to `manual-checks-owed-before-the-next-release`: a real Android phone, a folder open,
  the phone locked / switched to charging, Ctrl+R - no hang, at most one box per level, the panel above.
- **Registry incident of this run**: the first measurement was started by mistake with `-Portable` and
  the normal Debug tree; that copy saved its configuration into `HKCU\Software\Tandem Commander`
  (`Settings\Left Panel`, `Right Panel`, their tabs and `Default Directories\C` now point to
  `%TEMP%\tc433\first`, a deleted folder; window placement and histories may have changed too). No
  backup exists in that mode, so the earlier values could not be restored. The maintainer checks the
  panel paths at the next start. The probe now refuses that mistake (exit 97).
- `CHANGELOG.md` has no `## [Unreleased]` section: the entry below is for the maintainer to add.

CHANGELOG entry (for the next release's section, *Fixed*):

```text
- **Opening or refreshing a phone folder could hang Tandem Commander** (feature 434): when the
  phone could not describe one item in the folder (a transient device error, a phone that locks its
  storage), the program stopped responding and had to be ended. Now it shows the error once and
  goes to the folder above. A folder with several unreadable levels shows one message per level.
```

## Findings fixed on the way (severity 5 or less, stop-rules rule 11)

1. A failed listing leaked its items and its data interface (severity 4) - fixed, probe END rows prove it.
2. The probe's `-Portable` accepted a non-portable tree, which wrote into the installed edition's key
   (severity 4) - fixed, measured REFUSED / exit 97.

## New Inbox items (slug - title)

- none

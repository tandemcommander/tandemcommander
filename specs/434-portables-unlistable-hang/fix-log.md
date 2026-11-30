# Fix log - 434 A device folder that cannot be listed no longer hangs the program

Backlog item `portables-a-device-object-whose-properties-cannot-be-read` (source `measure:433`). Branch
`434-portables-unlistable-hang`, from `main` at `371826ed`. The item has no `## Decisions`.

## Measurement before (at `371826ed`)

- `.\build.cmd portable` -> `BUILD SUCCEEDED` (Debug portable edition).
- Hidden desktop: `tools\run_on_hidden_desktop.ps1 ... wpd433_probe.ps1 -Exe build\tandemcommander\Debug_x64_portable\tandemcommander.exe -Portable -Only LIST-FAIL -Label before`
  -> `LIST-FAIL END FAIL exit ended by the probe; alive True; WM_NULL False` (the main window never answered;
  `location: <no dialog>`); `REGISTRY CHECK PASS` (`probe/result_before.txt`).
- Reading: the only core caller of `ListCurrentPath` is `CFilesWindow::ChangeAndListPathOnFS`
  (`src/fileswn2.cpp`; `plugins1.cpp` is the wrapper). After a FALSE it calls `GetCurrentPath` and
  `ChangePath` with that path. `CFxPluginFSInterface::ChangePath` (`src/plugins/portables/fxfs.cpp`) walks
  only the parents (`GetEnumeratorForPath`) and accepts the same path again; `ListCurrentPath` enumerates
  the folder, `CWpdBaseContentEnumerator::MoveNext` (`wpdfscontentlevel.cpp`) ends with the `GetValues`
  failure (the simulated device: `E_FAIL` for `~failprops*`) -> FALSE again, forever.

## Incident of this run (recorded for the maintainer)

The first measurement was started by mistake with `-Portable` and the **normal** Debug tree
(`build\tandemcommander\Debug_x64\tandemcommander.exe`). The probe copies the given tree and treats the
copy as the portable edition; this copy was not portable, so it used the installed edition's key
`HKCU\Software\Tandem Commander`: its first start ran on the hidden desktop and saved its configuration
at the probe's WM_CLOSE. The probe's REGISTRY row reported the change (SHA-256 `224CFA94...` ->
`A94F49DC...`). In `-Portable` mode the probe takes no backup, so the earlier values cannot be restored.
What is known to have changed (export of the key after the run): `Settings\Left Panel` `Path`,
`Settings\Left Panel\Tabs\1` `Path`, `Settings\Right Panel` `Path`, `Settings\Right Panel\Tabs\0` `Path`
and `Settings\Default Directories` `C` now hold `C:\Users\...\Temp\tc433\first` (a folder the probe
deleted); other values the program saves at exit (window placement, histories) may have changed too.
Nothing else was written to the key; the run did not touch it again. Owed to the maintainer: check the
panel paths at the next start. Cause fixed on the way (below, *Findings fixed on the way*): the probe now
refuses `-Portable` with a tree that is not a portable build.

## Decisions

- The fix stays in the plug-in framework (`CFxPluginFSInterface`); the core loop is correct by the
  plug-in contract and shared by every FS plug-in (research R1).
- Pure rule `SalWpdAfterFailedListing` in `src/common/salwpdrules.h` with `saltests` checks.

## Accepted analyze finding

- LOW: the edge "the parent of the failing folder fails too" has no probe row; it is covered by the rule's
  checks (a same-path record shortens again) and the bound of the core's loop (one component per pass).

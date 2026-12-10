# Quickstart: validating 461

## Prerequisites

- `build.cmd` (Debug x64) of the branch; Python; Git for Windows.
- The GUI probe runs only on the hidden desktop (`tools/run_on_hidden_desktop.ps1`); it backs up and
  restores `HKCU\Software\Tandem Commander\Settings` and neutralises the Git Client's saved tabs.

## 1. Pure rules

```bat
build\tandemcommander\Debug_x64\saltests.exe
```

Expect `0 failed`; the 461 checks are tagged `SalGitSuccessKept`, `SalGitWindowWanted`,
`SalGitRunLocks`, `SalGitVeilWanted`, `SalGitDoneNoteWanted`.

## 2. GUI probe

```powershell
powershell -File tools\run_on_hidden_desktop.ps1 -Script specs\461-git-progress-autoclose\probe\probe461.ps1
```

Rows (each several runs): clean pull closes ≤ 0.2 s after the end and the status note shows;
the same with a click / move / expanded output (posted messages); option off keeps; a message
keeps; a cancel keeps; a failure keeps; a quick stage shows nothing; window + veil at 0.3 s;
posted clicks / keys to the history, sidebar and file lists during a run change nothing (selection
and focus compared); the tab switch works during a run; a diff window is veiled; an operation
started during a background fetch waits and then runs; an inactive tab's kept result marks the
tab and shows on return. Results in `probe/result_*.txt`.

## 3. By a person (owed, recorded in the release's manual checks)

- Real mouse over the window and real clicks at the end of a pull: it closes.
- The veil's look in Light, Dark, High Contrast; 150 % scaling.
- Narrator reads the end note.

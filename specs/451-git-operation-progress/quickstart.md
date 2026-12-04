# 451 — Quickstart: validate the progress window

## Prerequisites

- A Debug x64 build of the branch: `build.cmd` (or `build.cmd full` after string changes).
- Git ≥ 2.41 on `PATH` (Git for Windows); Python 3 on `PATH`, for the slow transport of the
  fixtures.
- Tandem Commander is not running (the probe refuses otherwise).

## Automated (hidden desktop)

```text
powershell -File tools\run_on_hidden_desktop.ps1 -Log specs\451-git-operation-progress\probe\result_after.txt -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File specs\451-git-operation-progress\probe\probe451.ps1 -Exe build\tandemcommander\Debug_x64\tandemcommander.exe"
```

Expected: every row `PASS` or `NOT DRIVEN` (reason given), and the last line `FAIL rows: 0`. The
screenshots go to `probe\shots\` (Light / Dark, 100 % / 150 %) for the UX review.

The pure rules: `build\tandemcommander\Debug_x64\saltests\saltests.exe` → `saltests: <n> checks,
0 failed`.

Regression: the 449 probes `probe_i1.ps1` … `probe_i4.ps1` give the same results as at `main`.

## Manual (a person, before the release)

1. **A slow pull.** Pull a large repository over HTTPS on a slow connection. The window appears
   after about 1.5 s with *Contacting origin...*, then the phases with counts and speed. The step
   list shows *Get changes* → *Merge them into main*, and the elapsed time counts.
2. **Sign-in.** Clear the stored credential and pull. Git Credential Manager's window appears in
   front, and the progress window says *Git is waiting for you in another window.*; *Show Window*
   brings the prompt forward.
3. **Cancel during the download.** Cancel during *Downloading objects*. Within 5 s the window
   says *Pull was cancelled.*, and the working tree has the local changes back.
4. **A commit with a long hook.** *Cancel* is disabled with the reason. The hook's lines are in
   *Show Output*, and after 15 s of silence the note says so.
5. **A minimised Git window.** Minimise the Git window during a long fetch. The taskbar button
   shows the progress, and a failure turns it red.
6. **Narrator.** The window name is read, and a step change and the end are announced once.
7. **High Contrast, 150 % and a second monitor of another scale.** No clipped text, and the
   window relays out when moved.

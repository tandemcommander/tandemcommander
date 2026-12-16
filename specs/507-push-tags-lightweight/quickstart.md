# Quickstart - validating 507

1. Build: `.\build.cmd full` (strings changed) -> `BUILD SUCCEEDED`.
2. Pure rules: `build\tandemcommander\Debug_x64\saltests\saltests.exe` -> `0 failed`
   (`TestGit507`: the tag plan's three forms and its budget, the line filter, `[new tag]` parsing,
   the `already exists` headline and its precedence, `SalGitPushRejectedBehind` false for a tag
   clash; each with a negative control against the old behaviour).
3. GUI probe on the hidden desktop (registry backed up and restored):

   ```text
   powershell -File tools\run_on_hidden_desktop.ps1 -Log specs\507-push-tags-lightweight\probe\result_after.txt -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File specs\507-push-tags-lightweight\probe\probe507.ps1 -Exe build\tandemcommander\Debug_x64\tandemcommander.exe"
   ```

   Rows (fixture: a bare remote + the window's clone, no network):
   - T1 up-to-date branch, lightweight `lw1` + annotated `an1` on it, `side1` on another branch:
     after one Push with the box, `lw1` and `an1` on the remote, `side1` not; the window stays with
     the note naming both.
   - T2 new commit + lightweight `lw2`: branch and `lw2` on the remote.
   - T3 remote has `clash` elsewhere, local `clash` in the branch: failed, headline names `clash`,
     remote's `clash` unchanged, no question window, the other new tag pushed.
   - T4 every tag already there: clean success, the window closes itself.
   - T5 the checkbox text and its default (unchecked).
   - T6 force push (option on) with the box: the branch forced under its lease, a new lightweight
     tag pushed.
   Before the fix (the build of `main`): T1, T2 and T3 fail (the lightweight tags stay local, the clash is
   not reported), T5 shows the old text.

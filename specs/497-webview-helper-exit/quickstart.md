# Quickstart - validating 497

Prerequisites: a Debug x64 build (`build.cmd`), the build before the change kept as
`build\tandemcommander\Debug_x64_before497\` (copied at the measurement), no `tandemcommander.exe`
running (the probe refuses otherwise: it restores the shared registry key at its end).

## 1. The rule

```powershell
& "build\tandemcommander\Debug_x64\saltests\saltests.exe"   # last line: saltests: <n> checks, 0 failed
```

## 2. The probe (hidden desktop)

```powershell
powershell -File tools\run_on_hidden_desktop.ps1 -Log specs\497-webview-helper-exit\probe\result_after.txt -CommandLine "specs\497-webview-helper-exit\probe\run_wvfail.cmd after all"
powershell -File tools\run_on_hidden_desktop.ps1 -Log specs\497-webview-helper-exit\probe\result_before.txt -CommandLine "specs\497-webview-helper-exit\probe\run_wvfail.cmd before all"
```

Expected after: every `CHECK` PASS - GPU (code, md) and utility rows: no box, viewer stays, keeper
stays armed; renderer rows: no box, viewer stays, a renderer runs again; renderer-limit: the third
kill (each kill some seconds after the previous) reports; browser row: reported, closed, keeper disarmed, next view re-arms;
registry restored identical. Expected before: the GPU / utility / renderer rows FAIL, the browser
row PASS.

## 3. Regression

The 081 probe (`specs/081-mdview-shared-webhost/probe/mdview_probe.ps1 -Scenario keeper-crash` and
`keeper-warm`, through `specs/450-prohlizec-souboru-pomaly/probe/regress450.ps1` - its own engine
folder, registry export / import).

## 4. Owed to a person

Nothing new: an unresponsive renderer cannot be driven on the hidden desktop; it is covered by the
rule's checks. (Optional, on a machine: Task Manager → end the GPU process of
`msedgewebview2.exe` while a Code Viewer is open - the viewer stays.)

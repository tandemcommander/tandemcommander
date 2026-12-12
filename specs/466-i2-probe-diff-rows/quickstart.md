# Quickstart - validating 466

Prerequisites: Debug x64 build (`.\build.cmd`), no `tandemcommander.exe` running, PowerShell from
the repository root.

1. New probe, default settings:
   `powershell -File tools\run_on_hidden_desktop.ps1 -Log specs\466-i2-probe-diff-rows\probe\result_i2_after.txt -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File specs\449-git-client-plugin\probe\probe_i2.ps1 -Exe build\tandemcommander\Debug_x64\tandemcommander.exe"`
   -> `FAIL rows: 0`, a line `Probe environment:` naming the pinned values, `Registry: restored; identical=True`.
2. New probe with the tester's settings simulated: the same with `-PreSet ctx2`, `-PreSet sbs`,
   `-PreSet tabs` (a decoy repository in OpenTabs) -> `FAIL rows: 0` each; for `tabs` the row
   DECOY says the decoy repository is unchanged.
3. Negative control: `specs\466-i2-probe-diff-rows\probe\diag_ctx466.ps1 -Ctx 2` (the probe of
   `main` with DiffContext 2 written) -> LINE-PLUS / LINE-MINUS FAIL (`probe/measure_i2_ctx2.txt`).
4. Probes I1, I3, I4 -> `FAIL rows: 0`.

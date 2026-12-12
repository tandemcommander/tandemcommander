# Data model - 466

## Probe environment (registry, for one probe run)

| Value | Under `HKCU\Software\Tandem Commander\Settings\Plugins Configuration\GITCLIENT` | Run value |
|---|---|---|
| OpenTabs, OpenTabsActive | (key itself) | deleted (I1-I4) |
| DiffContext | `Options` | 3 (I2) |
| DiffSideBySide, DiffIgnoreWhitespace, DiffShowWhitespace | `Options` | 0 (I2) |
| DiffTabWidth | `Options` | 4 (I2) |
| DiffPlace | `Window` | deleted (I2) |

Lifecycle: backup (existing `Backup-Reg`) -> `Set-Config` -> `Set-GcProbeEnv` -> run ->
`Restore-Reg` (whole key deleted and re-imported, hash compared).

## Diff window calibration (I2, per window)

- `ReportedRowH` = window property `TcGit.RowH`
- `MeasuredRowH` = first y (px) whose click selection differs from the selection at y = 0
- Click position of row r = `r * MeasuredRowH + MeasuredRowH / 2`

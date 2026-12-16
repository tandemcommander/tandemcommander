# Data model - 504

No stored data changes. The values involved:

- **Run output** (`CGcResult::Out`, `Err`): what a Git run printed - stdout up to the run's `OutLimit`
  (256 MiB by default, 32 MiB for a diff window), stderr up to 1 MiB; `OutCut` / `ErrCut` when cut.
- **Excerpt window** (`SalGitExcerptEnd`): the prefix of a run output the command log and the failed-run
  message read - at most limit + 2 MiB (`SALGIT_EXCERPT_AHEAD` + `SALGIT_EXCERPT_LINE_MAX`).
- **Command log entry** (`CGcLogEntry`): `Out` at most 16 KiB, `Err` at most 64 KiB, redacted.
- **Run message**: at most 64 KiB, redacted.

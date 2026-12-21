# Contract - the strict plug-in encoding scan (feature 522)

`python tools/check_encoding.py --plugins [--strict] [--rule <id>] [--format report|list]`

| Mode | Scans | Exit |
|---|---|---|
| `--plugins` | every `.cpp` under `src/plugins` except the vendored folders (as feature 239) | 0 always (report) |
| `--plugins --strict` | the same files | 1 when (a) a finding lies in a *shipped* file, or (b) the shipped-file set cannot be determined (project findings of `check_cp_calls`: an on plug-in without a built project, a compiled item the check cannot read, a compiled item naming no file; review of 522: a guarded project file that is missing, or one that compiles no source the check can read); else 0 |

- *Shipped file*: a source compiled by a project that `check_cp_calls.guarded_projects` guards and that
  lives under `src/plugins/` (the on plug-ins of `plugins.cfg`, their helper projects; vendored
  projects and the shell extension excluded), as listed by `check_cp_calls.project_sources` (wildcards
  and `;`-lists expanded). Compared without case, as Windows opened the file (review of 522: the 7-Zip
  project names `..\fstreams.cpp`, the file is `FStreams.cpp`). `plugins.cfg` is read as the build
  reads it (`gen_plugins_filter.ps1`): names and `on` / `off` in any case.
- The report prints every finding; in strict plug-in mode each finding line is tagged `[shipped]` or
  `[report only]`, and a summary line states the shipped count (`SHIPPED: <n> finding(s)`), followed by
  `TOTAL: <n> finding(s)`.
- A marker `// encoding-check: allow <rule-id> - <reason>` on the line or the line above suppresses a
  finding (unchanged).
- `build.cmd` runs `--plugins --strict` on every build after the core's scan; its output is shown only
  when it exits non-zero, followed by `Plug-in encoding guard FAILED`.

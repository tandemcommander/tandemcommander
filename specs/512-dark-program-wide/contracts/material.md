# Contract - the material (captures) of 512

## Probes

- `probe/dark512_core.ps1` (agent M1) and `probe/dark512_plugins.ps1` (agent M2), in the style of
  `specs/511-dark-pictview-menus/probe/pvdark511_probe.ps1` (libraries
  `specs/098-long-path-overruns/probe/fix_probe_lib.ps1`, `specs/416-fluent-icon-set/probe/capture416_lib.ps1`).
- Parameters: `-Exe <tandemcommander.exe> -Repo <repository root> -Label <label> [-Only <section list>] [-Themes Dark,Default]`.
- Run only through `tools\run_on_hidden_desktop.ps1` (PowerShell tool, `-WaitSeconds` a hard limit).
- Before anything else a probe takes the named mutex `Local\Tandem512Probe` (wait at most 30 min,
  then exit 98 `REFUSED: another probe holds the mutex`), refuses (exit 99) when a
  `tandemcommander.exe` already runs, backs up the registry key (`Backup-Reg`), and on every exit
  path restores and verifies it (`Restore-Reg`) - except when a foreign `tandemcommander.exe`
  (not started by the probe) appeared during the run: then the probe stops at once, writes
  `ABORTED: foreign instance` and does **not** touch the key (the maintainer's copy would read or
  write it); the run restores it later when no foreign copy runs.
- Fixture files only under `%TEMP%\tc512probe\` (a text file, a Markdown file, an image, a small
  archive, a git repository for Git Client if the material needs it).
- The theme is switched by the program's own commands (Dark / Default, as in 511: 2944 / 2943) or
  set in the registry before the start; both themes are captured in one run when possible.
- Never more than the hidden desktop: no real keyboard, mouse or clipboard.

## Labels

`before` (the build of HEAD0 `a3e853aa`), `after1`, `after2`, ... (the merged branch after each fix
round). The Default captures of every `after*` label are compared with `before` (FR-008).

## Output

`probe/captures_<label>/` holds PNG files named `<id>__<theme>.png`, where `<id>` is
`<area>-<window>[-<state>]` in lower case with `-` only (for example
`core-config-panels-checked`, `codeview-menu-view`, `mdview-window`).

`probe/captures_<label>/index.tsv` - one line per capture, tab separated, header line:

```text
id	theme	file	window	what	state	notes
```

- `window`: the window / dialog / menu as a user names it (`Configuration > Panels`, `Code View > View menu`);
- `what`: what the capture shows (`whole dialog`, `popup`, `submenu Encoding`, `control: Show hidden files`);
- `state`: `normal`, `checked`, `unchecked`, `disabled`, `focused`, `hot`, `selected-row`, ...;
- `notes`: anything a reviewer must know (a capture artefact, a timing, NOT DRIVEN reason).

An entry of the catalogue that could not be captured gets a line with `file` = `-` and the reason
in `notes` (`NOT DRIVEN: ...`).

`probe/result_<label>_<core|plugins>.txt` - the probe's log; `ROWS:` lines for measured rows when
the probe measures (optional for the material, required for the rows of `quickstart.md`).

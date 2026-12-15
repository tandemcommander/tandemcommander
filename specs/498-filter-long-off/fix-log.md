# Fix log - 498 filter-long-off

Backlog item `filter-dialog-cannot-switch-off-a-panel-filter-longer-than` (source review:392, severity 4).
No maintainer decisions (the item has no `## Decisions`).

## Measurement before (a86506e6, Debug x64)

`.\build.cmd` at a86506e6, then the new probe `probe/fltlong_probe.ps1` (392's state: two left tabs
from the registry, tab 1 with a valid 300-byte filter F; fixture `a.zzz`, `b.last`) on the hidden
desktop:

```text
powershell -File tools\run_on_hidden_desktop.ps1 -Log <scratch>\result_before.txt -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File <scratch>\fltlong_probe.ps1 -Exe ...\Debug_x64\tandemcommander.exe -Lib ...\098...\fix_probe_lib.ps1 -Label before -OutFile <scratch>\out_before.txt"
```

Results (`probe/result_before.txt`; the two group rows re-run after a probe fix,
`probe/result_before_groups.txt` - the first run's helper `Group` was shadowed by PowerShell's
`group` alias and produced empty texts):

| Row | Before |
|---|---|
| dontuse | FAIL - "The path specified is too long.", dialog stays, filter stays on |
| unchanged | FAIL - same refusal |
| edited (306 bytes) | FAIL - same refusal |
| max-1000 | FAIL - same refusal |
| over-1001 | PASS (control: refused) |
| type-at-end | FAIL - the field keeps 300 units after a typed `;` (259-unit `CB_LIMITTEXT`) |
| restart | FAIL - box "Error Loading Configuration: (234) More data is available" at start; panel comes up without the filter (Change Filter shows `*.*`, "Do not use filter") |

Reachability: Ctrl+F12 / *Change Filter* -> `CFilesWindow::ChangeFilter` (fileswn9.cpp) ->
`CFilterDialog` (dialogs3.cpp). A filter over 259 bytes reaches the panel from a tab record
(`SAL_TAB_FILTER_MAX` = 1001) on tab activation; `SaveConfig` writes `panel->Filter` whole into
`<Left|Right> Panel\Filter`; `LoadConfig` read it into `char[MAX_PATH]` -> ERROR_MORE_DATA.

## Consumers enumerated (fix protocol)

See `research.md` R2: history (add / save / load / combo) take any length; tab records take 1001;
`GetFilterFromPanel` checks the caller's size; the tooltip uses a std::string. Two sites could not
take it: the panel's `Filter` value at start (mainwnd2.cpp) and the directory line (fileswn1.cpp).

## Changes

- `src/dialogs3.cpp` `CFilterDialog::Validate`: `DlgItemTextFitsU8(..., MAX_GROUPMASK)` and the check
  group's `EditLine(..., MAX_GROUPMASK)`; `Transfer`: `CB_LIMITTEXT MAX_GROUPMASK - 1`,
  `SalGetWindowTextU8(..., MAX_GROUPMASK)`.
- `src/mainwnd2.cpp` panel load: `char filter[MAX_GROUPMASK]`, `GetValue(..., MAX_GROUPMASK)`; the
  `ConfigVersion < 22` conversion (`"|"` + an old history entry) is used only when it fits the
  buffer (the old `strcat` was unbounded).
- `src/fileswn1.cpp` `DirectoryLineSetText`: the line's text is built by the new header-only
  `src/common/saldirlinefilter.h` (`SalDirLineWithFilterAlloc`: location + `\` or `:` + the whole
  filter, sized for both) with saltests checks `src/saltests/dirlinefilter498_tests.inc` (finding on
  the way, below; the first version did the same inline - moved to the header after review 1).

## Findings fixed on the way (severity 5 or less, stop-rules rule 11)

- Severity 3 - the directory line copied the filter into `MAX_PATH` bytes (`lstrcpyn`): a filter over
  259 bytes was shown cut, possibly inside a UTF-8 character (the standing rule "cut at a whole
  character"). Now shown whole. Test: `TestDirLineFilter498` (8 checks: separators, a 1000-byte
  filter after a 3999-byte location, a 1000-byte UTF-8 filter, empty / NULL arguments). Negative
  control: the header's copy changed to cut at 259 bytes -> `saltests: 659642 checks, 3 failed`
  (the three whole-filter checks); restored -> 0 failed. The line's text cannot be read from
  outside (a custom window; the clipboard is not available on the hidden desktop), so the probe
  does not read it.
- Severity 2 - the `ConfigVersion < 22` conversion in mainwnd2.cpp `strcat`ed an old history entry of
  any length into the filter buffer. Now bounded. Not driven (needs a configuration of version < 22).

## Measurement after

`.\build.cmd` -> BUILD SUCCEEDED.

| Row | After |
|---|---|
| dontuse | PASS - accepted, nothing asked, lists `a.zzz`, next dialog F whole with "Do not use filter" |
| unchanged | PASS |
| edited | PASS - 306 bytes stored whole, history entry 1 whole (306 bytes) |
| max-1000 | PASS |
| over-1001 | PASS - refused "too long", F kept |
| utf8-1000 | PASS - 333 CJK + `*` (1000 bytes, 334 units) accepted whole |
| utf8-1003 | PASS - 334 CJK + `*` (1003 bytes, 335 units) refused, F kept |
| type-at-end | PASS - 301 units |
| restart | PASS - nothing at start, panel lists `b.last`, F whole with "Use filter" |

| restart-utf8 (added after review 1) | PASS - a 1000-byte UTF-8 tab filter survives a restart |

Full run `probe/result_after.txt` (after review 1): 20 PASS / 0 FAIL (10 RUN + 10 END), registry
restored identical.

Probe fix during the run: the restart row counted the untitled `#32770` splash window shown at every
start (also before the fix) as a message; it now counts only windows with buttons
(`probe/result_after_restart.txt`, then the full run). The before run's error box has buttons, so it
is still caught.

## Regression

- Feature 392's probe: 8 PASS / 0 FAIL (`probe/regress_392.txt`).
- Feature 270's filter rows: first run with 270's probe unchanged - `flt` and `flt-unused` (88 CJK
  units / 260 bytes, expected a refusal at 260 bytes) FAIL by design (the text is accepted and
  stored whole: the limit moved to the panel's 1000 bytes, spec FR-007 / SC-002), `flt-ctl` PASS.
  After review 1 (SHOULD 2) 270's probe moves those rows to the new limit (MF = 333 CJK letters:
  `flt` / `flt-unused` type MF*Q = 1001 bytes in 335 units, refused; `flt-ctl` MF* = 1000 bytes,
  accepted): 6 PASS / 0 FAIL (`probe/regress_270_flt.txt`).

## Checks

- `python tools/check_encoding.py --strict` -> `TOTAL: 0 finding(s)`
- `build\tandemcommander\Debug_x64\saltests\saltests.exe` -> `saltests: 659634 checks, 0 failed`;
  after review 1 (with `TestDirLineFilter498`) `saltests: 659642 checks, 0 failed`
- No UI string, dialog or resource change -> no `.slt` refresh (stop-rules §2.13 not triggered).

## Review

### Review 1 (refute-first, general-purpose agent)

No MUST. Re-ran the probe on the branch build: 18 / 0; the before run is a valid negative control.
Enumerated callers (ChangeFilter, GetFilterFromPanel, tree probe rules, tab save, SaveConfig,
directory line -> QFSetDirLineText -> CStatusWindow::SetText, history functions, plug-ins): all take
the longer filter.

- SHOULD 1 - the directory-line fix had no test that a revert would fail. Fixed: the composition
  moved to `src/common/saldirlinefilter.h` with `TestDirLineFilter498`; negative control fails 3 of
  8 checks (above).
- SHOULD 2 - 270's probe rows `flt` / `flt-unused` fail by design but the probe was not updated.
  Fixed: the rows moved to the new limit (above); the 498 FEATURE-HISTORY entry names the change of
  270's limit.
- NOTE 1 - restart not driven for a 1000-byte / UTF-8 filter. Fixed: row `restart-utf8` (PASS).
- NOTE 2 - the `ConfigVersion < 22` conversion is not driven (as recorded). Accepted: needs a
  configuration of version < 22; the size check was read correct by the reviewer.
- NOTE 3 - a downgrade to 0.6.0 with a panel filter over 259 bytes shows "More data is available" at
  start. Accepted: tab filters could already cause it before 498; an older build is not changed.
- NOTE 4 - over 333 CJK characters are refused at OK although typing allows 1000 characters, with
  the message that calls the filter a path (270's wording). Accepted: as the spec says (bytes are the
  limit; no new UI string, FR-008).

### Review 2 (refute-first, general-purpose agent)

No MUST, no SHOULD. Re-ran the probe: 20 / 0; saltests 659642 / 0; encoding 0. Checked the new
header against the old inline code in a separate program (297 cases: disk, archive, plug-in file
system, paths with and without a trailing backslash, UNC, UTF-8, filters up to 259 bytes): the same
text and `pathLen`; the only differences are the intended ones (a filter of 260 bytes and more is
no longer cut; an empty location no longer reads `buf[-1]`, unreachable). Compiled the header test
against a cutting copy: 3 of 8 fail.

- NOTE 1 - the test guards the header, not its call site in `fileswn1.cpp`. Accepted: the line's
  text cannot be read from outside the program.
- NOTE 2 - the FEATURE-HISTORY entry must name the change of 270's limit. Done at closing.
- NOTE 3 - 270's probe printed only M in its header. Fixed (it also prints MF).

Only notes of severity 1-3 left: no further review round (maintainer rule: low-severity findings
do not start another fixing round).

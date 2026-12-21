# Contract - verdict rules

A row is **FAIL** when any holds (reasons listed in the row):

1. `crash: process ended` - the program's process ended before the suite closed it.
2. `crash: unresponsive` - `WM_NULL` to the main window times out (10 s) at the end of the row.
3. `crash: window` - a top-level window of the program matches the fatal pattern (bug report, run-time check,
   assertion, "problem has occurred", "has stopped").
4. `crash: exit` - after the suite's close (WM_CLOSE to the main window, confirmation boxes answered) the process
   does not exit within 30 s, or exits with a code other than 0.
5. `crash: report` / `crash: dump` / `crash: event` - a new bug report file, WER dump, or Application-log event
   (Application Error 1000, Windows Error Reporting 1001, Application Hang 1002) naming `tandemcommander.exe`
   since the row started - read **after** the close.
6. `disk: ...` - the row's verification found MISSING / TYPE / SIZE / HASH mismatches or EXTRA items, or the
   expected result (renamed name, new folder, archive member) is not on the disk.
7. `timeout` - the operation did not finish within its limit; `not started` - the main window never appeared.
8. Test-specific checks (find: expected names not in the results; compare: wrong selection; view: no viewer
   window or wrong title).

**KNOWN**: a FAIL row whose reasons contain no `crash:` reason and whose every reason matches an entry of
`known-failures.json` for that test and state. **PASS** otherwise.

A message box of the program is recorded (`Dialogs`) and answered (Skip / Yes / OK), never a verdict by itself.

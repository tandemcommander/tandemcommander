# Research - 486 Registry Editor Export never loses the file it replaces

All measured at d2166cae on Windows 11 (administrator account with UAC, medium integrity),
the tools started like the plug-in starts them (CreateProcessW, `SW_HIDE`, a new console).

## R1 reg.exe and an existing output file

- Decision: reserve a new `tcrXXXX.tmp` (CREATE_NEW) and pass `/y`.
- Measured: without `/y` onto an existing file reg.exe waits at "overwrite?" on its hidden console
  (killed after 8 s - the plug-in's INFINITE wait would hang); with `/y` exit 0 and overwritten;
  a missing key with `/y` onto an existing file: exit 1 and the file untouched; a missing folder: exit 1.
- Alternatives: create the temporary name and delete it before the export (a race for the name,
  and no `/y` needed) - rejected: the reserved file guarantees `/y` can only hit our own file.

## R2 regedit.exe /e and elevation

- Decision: start it with `__COMPAT_LAYER=RunAsInvoker` added to a copy of the environment
  (`CREATE_UNICODE_ENVIRONMENT`); success = exit 0 and a non-empty file.
- Measured: plain CreateProcessW fails with 740 (whole registry and one key); with RunAsInvoker the
  whole registry exported in 19 s (748 MB), exit 0; a missing key: exit 0 and no file (the exit code
  alone says nothing); onto an existing file: overwritten silently; a missing folder: regedit shows
  its own error box and waits (does not arise: the temporary file exists in that folder).
- Alternatives: `ShellExecuteEx` "runas" (a UAC prompt for every full export, a change of
  behaviour); exporting each root with reg.exe and joining (a different file format/header and much
  more code) - rejected.

## R3 Key names on the command line

- Decision: quote by the CommandLineToArgvW / CRT rules (2n backslashes before a quote + `\"`,
  backslashes before the closing quote doubled).
- Measured: `Quote"Key` unescaped -> exit 1, no file; escaped -> exported. `Inj" /y "` unescaped
  changed the argument list (exit 1); escaped -> exported. `Slash/y` exports either way. A subkey
  that denies reading is skipped silently by reg.exe (exit 0) - not a failure of the export.

## R4 Replacing the target

- Decision: `SalReplaceWithTempW(target, temp, existed, TRUE, &err)` - the project's rule (105);
  a file symbolic link resolved with `SalReplaceTargetOfLinkW` (399) so the temporary file lives on
  the real file's volume. `srrLeftAtTemp` keeps the temporary file and names it (new string).

## R5 Messages

- Decision: `ErrorL(err, IDS_BADEXPORT)` with the reason of the failure (0 when the tool failed -
  no stray system text; before, `Error()` appended whatever `GetLastError` held, measured:
  "The system cannot find the file specified." after every failure); `ErrorL(err,
  IDS_REPLACEERROR)` when the replace fails; `IDS_PROCESS2` when the tool cannot start or its folder
  cannot be read; `IDS_EXPORTLEFTAT` (new) names the kept temporary file.

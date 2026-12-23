# Fix log - 544-email-default-mail-app

Backlog item `email-files-subject-heap-overrun`. Newest last.

## Measured before (c72f1da87)

- The subject loop of `CSimpleMAPI::SendMail`, copied verbatim into `overrun.cpp` (names of 200 bytes and `a.txt`), `cl /fsanitize=address`:
  `ERROR: AddressSanitizer: global-buffer-overflow ... READ of size 200 ... 0 bytes to the right of global variable '<C++ string literal>'
  ... is ascii string ', '`. The same `memcpy` writes 200 bytes with about 10 left in the heap block.
- Reachable: `CFilesWindow::EmailFiles` (Ctrl+E) → `SimpleMAPISendMail` → `SendMail`; no condition besides two files.
- Registry of the reported machine, read only: `HKLM\Software\Clients\Mail` = `Microsoft Outlook`; the app of `mailto` is the Store app
  `Microsoft.OutlookForWindows`; its manifest declares `mailto`, `.eml` and a share target, no `windows.mailProvider`; `HKCR\.eml` belongs to
  classic Outlook, so opening an `.eml` "the ordinary way" would start classic Outlook again.
- `probe/measure_mail_app.cpp` (reads only): for a Store app `AssocQueryString(mailto)` gives no command and no executable, but its app id and name.
  `SHAssocEnumHandlers(".eml")` lists that app with the same app id, "recommended" = it registered the type; browsers and editors are listed too, not recommended.
- The system's `mapi32.dll` names `windows.mailProvider`, `AlwaysUseLegacyMapiRegistration`, `DLLPath`, `DLLPathEx`.
- Web reports (2024-2026) about new Outlook and `X-Unsent: 1`: opens as a draft; body or attachments missing in versions of 2025; a file saved as
  UTF-8 (with a byte order mark) failed where ANSI worked; a repeated `Message-ID` blocked the second sending; saving fixed in 1.2026.105.
  Thunderbird honours the header since 91. Nothing official.

## Measured in Windows Sandbox (26100, code page 1250): `probe/mail544_measure_in.ps1` with the stand-in clients `probe/fakemapi.cpp`

| Question | Result |
|---|---|
| Which client does `mapi32.dll` call? | the default value of `Software\Clients\Mail`, although `mailto` belonged to Edge - so never the default mail app as such |
| UTF-8 names through `MAPISendMail` (the program before) | the client gets the UTF-8 bytes; it finds neither `žluť α 日.txt` nor `voilà.txt` (`opensA=0`): **confirmed, accented names do not arrive** |
| `MAPISendMailW`, client with a wide function | exact names, the files open |
| `MAPISendMailW`, client without it, names outside of the code page | error 2, the client is not called |
| the same with `voilà.txt` on code page 1250 | the system converts by best fit: the client gets **`voila.txt`, another file** - so the names are checked before |
| No default app, two candidates | `mailto` = `OpenWith.exe`, ProgId `Undecided` |
| Edge as the default app | no `.eml` handler: it takes addresses only |
| A Store app and an ordinary app that registered `.eml` | both listed as "recommended", the first with its app id, the second with its program file |

## speckit-analyze

CRITICAL 0, HIGH 0; 11 of 11 requirements have a task. MEDIUM: constitution II asks for opt-in behaviour changes - another mail program than before may open; it is the
maintainer's binding decision and the changelog says so. Accepted.

## Translations (stop-rules 2.13, module `salamand`)

- Entries: 8 new strings (`IDS_EMAILFILES_NOAPP`, `_PREPARING`, `_NOFILES`, `_NOTOPENED`, `_MAPIFAILED`, `_TOOLARGE`, `_READERR`, `_WRITEERR`), 1 removed
  (`_MAPIERROR`), none changed. The new ones have ids of their own, so no old translation is carried to another text.
- `build_langs.cmd --export-templates --module salamand`; dry run: 8 unique gaps, ~1,086 characters in each of the 8 languages.
- Real merge `--formality prefer_more --budget 19400`: 10,352 characters. 9 validation failures (kept English): `_NOTOPENED` in all 8 languages and
  `_MAPIFAILED` in Hungarian - DeepL dropped line breaks or a `%s`. Read back; 26 pins in `translations/ui-overrides.json` with the reasons in `_feature_544`
  (the failures; de *Meldung* for a mail; hu *törölheti* = delete, *kapcsolatos* = about; cs / sk attach in the app, not to it; one word for the app per
  language; the wording of "press ESC" and "Folder" as in the module). Second merge: 1,730 characters, every row is a translation.
- `git diff`: exactly +8 / -1 rows per language, no layout drift. `python -m translate.slt --verify`: 306 files, byte-exact.

## Probe in Windows Sandbox, before / after (`probe/mail544_sbx.ps1` -> `mail544_in.ps1`, page heap on, code page 1250)

Build before = Release of c72f1da87. Two stand-in mail programs: `fakemail.exe` (default app, with or without an own MAPI DLL) and *Fake Other*, the selected
Simple MAPI client that is **not** the default app - what classic Outlook is on the reported machine.

| Row | Before | After |
|---|---|---|
| M-DRAFT 4 files, 3 accented, default app without MAPI | *Fake Other* called, accented names garbled, files not found | the default app gets one message file; *Fake Other* nothing |
| M-LONG 200-character name + `y.txt`, 10 times | **10 of 10 crash**: `access violation: write`, `CSimpleMAPI::SendMail()` | 10 of 10 good |
| M-DEEP a file at 268 characters | *Fake Other*, file not found | message file with both |
| M-READ a locked file | *Fake Other*, no message | message names the file and the error of Windows; no message file left |
| M-BIG 160 MB | *Fake Other* | "too large ... at most 150 MB" |
| M-OWNW default app with an own wide DLL that is not the selected client | *Fake Other* | its own DLL, exact names, files found |
| M-LONGM as M-LONG through the own DLL | **10 of 10 crash** | 10 of 10 good, whole subject |
| M-FAIL / M-ABORT the app returns 2 / 1 | *Fake Other* | message with the app and the error / nothing |
| M-OWNA code-page DLL, names it can carry | *Fake Other*, garbled | `MAPISendMail`, exact names |
| M-OWNAJ code-page DLL, `voilà.txt`, Japanese name | *Fake Other* | message file (the names would not arrive) |
| M-STUB default app = selected client with `DLLPathEx` | called, accented names garbled, file not found | through `mapi32.dll`, exact names |
| M-STUBNS the same, another client is selected | *Fake Other* | message file |
| M-STORE a Store app is the default | *Fake Other* | message file opened in the Store app |
| M-NOAPP / M-ASK nothing opens `mailto` / Windows would ask | *Fake Other* | "No default mail app is set in Windows" |
| M-BROWSER Edge is the default | *Fake Other* | "Microsoft Edge does not accept files" |
| M-EXIT, M-CLEAN, M-LINK | - | kept < 1 h; older ones of exactly our name go, `letter.eml` and `other.txt` stay; nothing written or deleted through a junction |

First run of the new build: M-STUB and M-NOAPP failed through the probe's own set-up, not the program (`DLLPath` = `mapi32.dll` works only together with the
`MSIComponentID` of an Office installation; with both extra apps removed `mailto` has no app at all instead of "Undecided"). Set-up corrected, M-ASK added; the three rows repeated: 3 of 3 PASS (run `r3`, 21:29; a run before
it without the stand-in programs in its folder proved nothing).
Classic Outlook itself (the `MSIComponentID` route) stays a person check; the call of `mapi32.dll` is the one the program always made.

`python probe/check_eml.py`: 7 of 7 message files parsed without a defect, names and contents equal to the source files.

## Review

Review 1 (independent agent, 766a47e73): 1 MUST, 1 SHOULD, 4 NOTE.

- **M1 (severity 5)** the wait window "Preparing the message ... press the ESC key" never appeared: `CreateSafeWaitWindow` got the panel, and it shows the window only
  while the window it got is the foreground one. Fixed: the main window. New probe row M-WAIT (140 MB, the main thread slowed down, Esc) with the
  build of review 1 as the negative control.
- **S1 (3)** no check noticed an encoded word cut inside a character: `saltests` now decodes every word by itself.
- N1 the log claimed the repeated rows before they had passed: corrected above. N2 a mail app that saved the user's text back into our message file would lose it after an
  hour: apps save drafts in their own store; added to the person check. N3 an app may report a cancel by another number than 1: accepted in the spec. N4 the
  changelog: at closing.

Second opinion (`codex`, read only, not a review round; `agy` was at its quota): 8 findings, each checked in the code.

- Fixed: the name for a code-page client was cut at the byte of `\`, which on code page 932 is also the second byte of a letter - now taken from the UTF-8 path; two
  different application ids never match by a shared program file (`SalMailSameApp`, web apps of one browser); the clean-up timer starts before the file is written, so
  it also covers a failure; the first encoded word leaves room for the name of the header (76 characters in a line).
- Not changed: the message file has the access rights of the temporary folder, as every temporary copy of the program (per user by default); reading files from a
  dead share blocks until Windows gives up, as in other commands that read files; half of a surrogate pair cannot be carried by any message; encoded words inside `name="..."` are
  against RFC 2047 but what mail programs write and read, the exact name is in `filename*`; a handle left when memory runs out.

After the fixes of review 1: `saltests` 777,272 checks, 0 failed; `build.cmd` and `build.cmd release` BUILD SUCCEEDED; encoding guard TOTAL: 0. Whole probe on
the fixed build (run `r5`, page heap): every row PASS, 7 of 7 message files as written.

M-WAIT with both builds (run `r7`), the main window in front in 63 of 63 samples: the build of review 1 FAIL - no window (Esc did cancel); the fixed build PASS - window
after 1.0 s, Esc cancels, nothing opened, no file left. **An earlier run of this row proved nothing**: Windows lets only the process of the last input put a window in
front, so the build tested second was never in front and failed whichever it was. The probe now makes an input first and refuses the row without the program in front.
It also waits until Windows has noticed a change of the default app (M-BROWSER failed once in the set-up).

Review 2 (independent agent, a7a74b905): 0 MUST, 1 SHOULD (3), 4 NOTE (1-2). It confirmed the fixes of review 1 with negative controls, read back 600 random names and ten
files around the buffer limits. Only severities 1-3 were left, so nothing more was changed (maintainer's rule); S1, N1, N2 and N4 are the Inbox item
`email-files-small-improvements-after-544`, N3 (changelog) is in `closing-report.md`.

## Owed to a person

No real mail app was driven (new Outlook, classic Outlook, Thunderbird): one line of the release checklist. Classic Outlook is reached through `mapi32.dll` and its
`MSIComponentID`, which the stand-in cannot have.

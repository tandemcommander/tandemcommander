# Closing report - 544-email-default-mail-app
Backlog item: email-files-subject-heap-overrun - E-mail command: a heap overrun, and no mail when Windows uses new Outlook
Outcome: closed

## What changed

- **Heap overrun**: the subject is built by a rule that counts what it writes (`SalMailSubject`, whole names only, at most 400 characters).
- **The default mail app of Windows** (the app of `mailto`) gets the files, never another program only because it is the selected Simple MAPI client:
  through its own Simple MAPI DLL when it has one, otherwise as an unsent message file opened by that app's own `.eml` handler.
- **Names** arrive exactly (`MAPISendMailW`, or a code page that carries them; otherwise the message file).
- **Eight messages** of the program explain what failed; preparing a large message can be cancelled with Esc.
- **Temporary message files**: `%TEMP%\TandemCommanderMail`, deleted after an hour; described in `PRIVACY.md`, which had not mentioned them because there were none.
- Manual page *Emailing Files*, translations into the 8 enabled languages.

## Maintainer decisions

All binding ones followed. The one on the stop limits is a rule of the procedure; the run kept to it.

## Measurements (before / after)

- Old subject loop under AddressSanitizer: `global-buffer-overflow READ of size 200`.
- Windows Sandbox, page heap, two files, one name of 200 characters: before 20 of 20 crashes in `CSimpleMAPI::SendMail()`, after 0 of 20.
- Default app that is not the selected client: before the other program was called in every row, after in none.
- Table of all rows: `fix-log.md`.

## Checks

- `check_encoding.py --strict` TOTAL: 0; `build.cmd full` and `build.cmd release` BUILD SUCCEEDED; `saltests` 777,272 checks, 0 failed.
- `probe/mail544_in.ps1`: all rows PASS on the final build; 7 of 7 message files parsed by Python's `email` with equal names and contents.

## Reviews

- Review 1: 1 MUST (the wait window was never shown), 1 SHOULD, 4 NOTE - fixed or recorded.
- A read-only second opinion (`codex`; `agy` was at its quota): 8 findings, 4 fixed, 4 not changed with the reason in `fix-log.md`.
- Review 2: 0 MUST, 1 SHOULD of severity 3, 4 NOTE - to *Inbox*.

## Owed to a person (the line added to the release checklist)

- One check with the real mail apps: new Outlook, classic Outlook, Thunderbird. **No real mail app was driven**: the probe uses stand-ins, and reports on the web
  say that versions of the new Outlook in 2025 lost the attachments of such a message file.
- New text in `PRIVACY.md` (public claim): *Temporary files*, *E-mail*, the two lists of what remains after uninstalling.
- The changelog entry below.

## Findings fixed on the way (severity 5 or less)

- The wait window was not shown (review 1); the name for a code-page client on code page 932; two apps that share one program file; the clean-up after a failure.

## New Inbox items

- email-files-small-improvements-after-544 - Email files: four small improvements after feature 544

### CHANGELOG entry (no `[Unreleased]` section exists - for the maintainer to add)

- **Files → Email could end the program, and with the new Outlook as the default mail app it did not create a message** (feature 544). With
  several selected files the program wrote behind its memory; a long file name was enough to end it. The command also ignored the default mail
  app: it called whichever program was registered for the old Windows mail interface, typically classic Outlook with its "create a profile" window.
  Now the message opens in the mail app you chose in Windows (Settings > Apps > Default apps, link type MAILTO) with all files attached,
  also those with accented or other national letters in their names. When no mail app is chosen, the app cannot take files (a web
  browser), a file cannot be read or the app reports an error, the program tells you what happened and what to do. An app without the old
  interface, such as the new Outlook, gets the files in a temporary message file, which the program deletes after an hour; the files can then have at most
  150 MB together. Nothing is sent until you send the message in the mail app.

---
title: E-mail command: a heap overrun, and no mail when Windows uses new Outlook
type: bug
status: in-progress
severity: 6
area: file-ops
source: review:542
who: agent
created: 2026-12-23
updated: 2026-12-23
verified: 2026-12-23 c72f1da87
effort: M
feature: 544
related: [email-files-deep-folder-with-mapi-client]
depends-on: []
reason: -
---

# E-mail command: a heap overrun, and no mail when Windows uses new Outlook

## Problem

Files > E-mail with two or more files writes behind the end of a heap block when the first of them has a longer name
than the rest of the list needs. The program can crash at once or later, also in another operation.
A second, not measured, suspicion on the same route: the file names go to the mail program as UTF-8 through a code-page function, so
attachments with accented names may not be found.

**The command does not work where the mail program in use is the new Outlook** (reported by the maintainer 2026-12-23): instead of a
new message, classic Outlook shows "you have to create a Microsoft Outlook profile" (Control Panel > Mail > Show Profiles > Add) and
nothing is sent. The program says nothing itself, so the user cannot tell why.

## Evidence

Read in the code at 279b4be48 by the independent review of feature 542 and checked by the run; not run with a mail client.

- `src/mapi.cpp`, `CSimpleMAPI::SendMail`, the loop that builds the subject: the separator is copied with
  `memcpy(p, ", ", len)`, where `len` is the length of the file name just written, not 2. It reads behind the text `", "` and
  writes `len` bytes; the block was allocated for the names and 2 bytes per file (`subjectSize`).
- Example: a file with a 200-byte name followed by `a.txt`: about 10 bytes are left, 200 are written.
- Same function: `MapiFileDesc::lpszPathName` / `lpszFileName` get the core's UTF-8 names; the function looked up is `MAPISendMail`
  (code page), not `MAPISendMailW`.

Outlook profile error, settings read on the machine where it happens (Windows 11 26300), the cause is concluded from them:

- `HKLM\Software\Clients\Mail` names `Microsoft Outlook` (classic, installed with Office), and `HKCU` names nothing, so `MAPISendMail` of
  `mapi32.dll` goes to classic Outlook;
- classic Outlook has no profile: `HKCU\Software\Microsoft\Office\16.0\Outlook\Profiles` exists and is empty;
- the app chosen for `mailto:` is the new Outlook (`Microsoft.OutlookForWindows`), which Simple MAPI does not reach here; its manifest
  declares `mailto`, `.eml` and `.msg`; no user choice is set for `.eml`;
- `CSimpleMAPI::SendMail` ignores the return value of `MAPISendMail`, so no error is reported.

## Expected

The separator is written with its own length, checked by a unit test of the subject text (a pure function) or under page heap. It is
measured whether a mail program gets a file with an accented name; when not, `MAPISendMailW` is used when the system has it.

Files > E-mail opens a new message with the files attached in the default mail app set in Windows (Settings > Default apps, the app chosen for
`mailto:`), whichever it is - new Outlook, Thunderbird, classic Outlook. Classic Outlook is never started only because it is the registered
Simple MAPI client while another app is the default one; so the dialog about the profile does not appear. Simple MAPI stays the way for a default app
that is itself the registered MAPI client. `mailto:` alone carries no attachments, so it is not enough by itself. When the default app cannot take the
files, or no mail app is set, the program says so itself, in its own language, and says what to do.
Ways to measure (none is verified): a draft `.eml` file with `X-Unsent: 1` opened in the app chosen for mail; the Windows Share dialog.
A temporary file with copies of the user's files needs a clean-up rule and a check of `PRIVACY.md`. A run never sends a mail and never opens
or changes the maintainer's own mail program, accounts or default apps; what needs a real mail program is a line of the manual checks.

## Decisions

- The error "create a Microsoft Outlook profile" is solved in this item, together with the heap overrun - the maintainer gets it on every use of the command (2026-12-23)
- The command uses the default mail app set in Windows, not classic Outlook as such - classic Outlook is on its way out (2026-12-23)
- This item is one feature and is never split; its size or the length of a run is never a reason to stop or split (stop-rules row 5, condition c) - the maintainer wants the item finished whole (2026-12-23)
- Stop rules 2 and 3 count ten here, not three: ten honest fix attempts, each different and recorded in `fix-log.md`, and ten review rounds with MUST findings (a stop for no progress only when three reviews in a row repeat the same MUST finding unchanged) - more rounds of testing are allowed so that the item closes successfully (2026-12-23)

## Log

- 2026-12-23 — created (source review:542)
- 2026-12-23 — moved to Next position 1
- 2026-12-23 — maintainer 2026-12-23: the Outlook profile error is solved in this item too
- 2026-12-23 — added to Problem
- 2026-12-23 — added to Evidence
- 2026-12-23 — added to Expected
- 2026-12-23 — added to Decisions
- 2026-12-23 — verified at c72f1da87: subject loop copied verbatim, AddressSanitizer: READ of size 200 past ", "; the default mail app (new Outlook) is not the registered Simple MAPI client, registry read
- 2026-12-23 — run started, feature 544

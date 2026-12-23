---
title: Email files: four small improvements after feature 544
type: improvement
status: new
severity: 3
area: file-ops
source: review:544
who: agent
created: 2026-12-23
updated: 2026-12-23
verified: -
effort: S
feature: -
related: []
depends-on: []
reason: -
---

# Email files: four small improvements after feature 544

## Problem

Files > Email opens the message in the default mail app of Windows since feature 544. Its second review left four points of low severity:

1. (severity 3) A default mail app whose registrations for `mailto` and `.eml` carry **different** application ids is refused with "does not accept files from other programs", although both start the same program file. The rule keeps the files away from another app that shares the program file (web apps of one browser). No mail app registered this way is known.
2. (severity 2) The message file, up to 150 MB, is written before the program looks whether the default app opens `.eml` files. With a web browser as the default the user waits and gets the refusal afterwards.
3. (severity 2) No probe covers the name of an attachment for a code-page Simple MAPI client on code page 932, where the byte of the backslash is also the second byte of a letter.
4. (severity 1) A message file that cannot be deleted (read-only) is tried again every 10 minutes for the whole session.

## Evidence

Review 2 of feature 544 at a7a74b905 (`specs/544-email-default-mail-app/fix-log.md`, *Review*):

1. `SalMailSameApp` in `src/common/salmaildraft.h`, called from `OpenInMailApp` in `src/mapi.cpp`; reproduced in Windows Sandbox with a stand-in whose two ProgIDs have `AppUserModelID` `Probe.A` and `Probe.B`.
2. `CSimpleMAPI::OpenDraft` in `src/mapi.cpp`: `WriteDraft` runs before `OpenInMailApp`.
3. `CallSendMail` in `src/mapi.cpp`; the sandbox of the probe has code page 1250.
4. `DeleteOldMailDrafts` in `src/mapi.cpp` and the timer `IDT_MAILDRAFTS`.

## Expected

1. An exact match of the application id wins; without one, the same program file is accepted unless it is known to start several apps.
2. The app's handler is looked up first; the refusal comes at once.
3. A check on code page 932 (a pure rule in `saltests` is enough).
4. The timer ends when nothing more can be deleted.

## Log

- 2026-12-23 — created (source review:544)
- 2026-12-23 — set area=file-ops

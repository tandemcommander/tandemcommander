---
title: A Master Password with letters outside the system code page is stored as question marks
type: bug
status: in-progress
severity: 6
area: privacy-security
source: leftover:465
who: agent
created: 2026-12-12
updated: 2026-12-12
verified: 2026-12-12 5703dc8d
effort: M
feature: 467
related: []
depends-on: []
reason: -
---

# A Master Password with letters outside the system code page is stored as question marks

## Problem

Letters of a Master Password that the system code page cannot hold become question marks, so a Cyrillic password is the same as one of question marks. A user on a Czech or Western system who chooses a Cyrillic, Greek or Asian Master Password believes the stored FTP and other passwords are protected by it, while anyone who types the same number of question marks opens them. The password is taken as code-page bytes (up to 127, `SAL_AES_MAX_PWD_LENGTH`) since Open Salamander; feature 465 kept those bytes for compatibility (existing verifiers must keep matching).

## Evidence

At b766578b (branch 465-window-text-reads):
- `src/pwdmngr.cpp:198` `ReadMasterPasswordField` -> `SalGetDlgItemTextCp(..., SAL_AES_MAX_PWD_LENGTH)` -> `src/common/salwintext.h` `SalWToCpBuf`: `WideCharToMultiByte(CP_ACP, 0, ...)` with the default character - a letter outside the code page becomes `?` (the A read before 465 did the same).
- Probe `specs/465-window-text-reads/probe/wt_probe.ps1 -Only limit`, row `limit-mp-cyr` (`result_limits_plain.txt`, ACP 1250): the Master Password set to `Пароль1`, then removed by typing `??????1` - accepted ("You have deleted your Master Password").

## Expected

Every letter of the Master Password counts: a new password is taken whole (for example as UTF-8, with a verifier version), or a password with a letter the current scheme cannot keep is refused with a message saying so. A Master Password set by an earlier version keeps working (its verifier is checked the old way, then upgraded).

## Notes

- Compatibility is the hard part: the AES key and the verifier are derived from the code-page bytes; a changed derivation needs a stored scheme version and a migration on the first correct entry. `saltests` `CompatA465` holds the current byte rule.
- Under the system-wide UTF-8 setting (ACP 65001) no letter is lost (UTF-8 bytes, at most 127).
- Severity 6: narrow (a password in a script the system code page lacks), but the protection is silently far weaker than the user thinks.

## Log

- 2026-12-12 — created (source leftover:465)
- 2026-12-12 — related item under-the-utf-8-code-page-a-window-text-reads-into-small done in feature 465
- 2026-12-12 — moved to Next position 1
- 2026-12-12 — verified at 5703dc8d: reproduced at 5703dc8d: wt_probe -Only limit-mp-cyr (ACP 1250) set Пароль1, removal with ??????1 accepted
- 2026-12-12 — run started, feature 467

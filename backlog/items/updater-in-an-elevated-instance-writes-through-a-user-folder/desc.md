---
title: Updater in an elevated instance writes and deletes in a user-writable folder
type: bug
status: open
severity: 4
area: privacy-security
source: analysis:2026_12_13
who: agent
created: 2026-12-13
updated: 2026-12-25
verified: -
effort: M
feature: -
related: [msi-inno-coexistence-and-updater]
depends-on: []
reason: -
---

# Updater in an elevated instance writes and deletes in a user-writable folder

## Problem

The updater's download, rename, refusal-delete and start-up clean-up work on fixed names in
`%LOCALAPPDATA%\Tandem Commander\Updates` without checking for reparse points or the owner, and open
the `.part` file with CREATE_ALWAYS (which follows links). When the program runs elevated, a process
of the same user at medium integrity can redirect the folder (a junction, or a junction plus an
object-manager symlink) and make the elevated program overwrite, rename onto or delete files
anywhere with admin rights. Non-elevated, no privilege boundary is crossed.

## Evidence

Analysis: [Codex](../../../analysis/2026_12_13/analysis_codex_sol_6_2_high_2026_12_13.md) SEC-12 ([Antigravity](../../../analysis/2026_12_13/analysis_agy_neon_high_2026_12_13.md) TC-SEC-058, the working-directory part, as context)

Verified at 1c165131 by reading: `src/updinstall.cpp:368-384` `UpdiFolder`; `:1166`
`UpdiDownloadBody` (`CreateFileW(CREATE_ALWAYS)`); `:1243-1249`, `:1379` (`MoveFileExW`
REPLACE_EXISTING), `:1382` (`DeleteFileW`) in `UpdiDownload`; `:622` (`UpdiVerify` deletes a
refused file); `:1764-1798` (start-up clean-up); no elevation check anywhere in the file. The time
between verification and launch is already closed by the held handle (`:782-811`). The bytes
written are GitHub's (HTTPS, SHA-256, exact size): the attacker chooses where, not what.

## Expected

An elevated instance does not download, stage, rename or delete in the per-user folder (notify
only, like the non-admin rule), or every operation is link-safe: the folder checked as a
non-reparse directory owned by the user, the `.part` created with CREATE_NEW under a unique name,
handles opened with `FILE_FLAG_OPEN_REPARSE_POINT` and the final path confirmed, the clean-up
skipping reparse points; a probe with a planted junction shows nothing outside the folder is
touched.

## Notes

Severity 4: needs an elevated instance and malware already in the user's session (and a pending
release); Microsoft does not treat UAC as a boundary. Needs measuring: whether a background
download starts in an elevated instance, and the junction route end to end (hidden desktop, a
junction to a scratch folder). The eligibility function `UpdInstall_IsEligible` is shared with the
related non-admin item.

## Log

- 2026-12-13 — created (source analysis:2026_12_13)
- 2026-12-13 — moved to Next
- 2026-12-25 — related item updates-notify-only-for-non-admin-and-multi-session closed: fixed by feature 534; maintainer 2026-12-25

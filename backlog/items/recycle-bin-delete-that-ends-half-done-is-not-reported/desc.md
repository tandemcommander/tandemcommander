---
title: Deleting to the Recycle Bin can end half done without any message
type: bug
status: rejected
severity: 6
area: file-ops
source: manual
who: agent
created: 2026-12-20
updated: 2026-12-21
verified: -
effort: M
feature: -
related: [cloud-placeholder-deep-path-onedrive]
depends-on: []
reason: merged into one-path-length-rule-and-the-recycle-bin-limit to save runs - one run does the work of both; maintainer 2026-12-20
---

# Deleting to the Recycle Bin can end half done without any message

## Problem

When Windows deletes only part of the selection (deep folders, names it cannot handle), the program
says nothing. Windows asked the user to confirm permanent deletion, the user agreed, and part of the
files stayed on the disk. The user believes they are gone.

## Evidence

Windows Sandbox test of the released 0.6.1 (2026-12-20): deleting a tree with long paths left 115 items
in one run and 320 in another, with no message from Windows or the program.

At f48b4167: `src/fileswn8.cpp`, `DeleteThroughRecycleBin`: the result of `SHFileOperationW` is stored in
`ret`, then not used; `fAnyOperationsAborted` is not read. `src/finddlg2.cpp`, `CFindDialog::OnDelete`
ignores the result as well. Which result Windows returned in the test is not known.

## Expected

After the operation the user learns that something was not deleted, with the number or the names.
A deletion the user cancelled does not show an error. Both the panel and the Find window do this.

## Approach

Measure first what `SHFileOperationW` returns in this case. If it reports success, check which selected
items still exist afterwards. Consider `IFileOperation`, which reports each item; it needs its own
measurement with long paths.

## Notes

Found on 2026-12-20 while checking a comparison of the Open Salamander forks made outside the repository; the maintainer asked for these items the same day.

## Log

- 2026-12-20 — created (source manual)
- 2026-12-20 — relations added
- 2026-12-20 — moved to Next
- 2026-12-20 — moved to Rejected: merged into one-path-length-rule-and-the-recycle-bin-limit to save runs - one run does the work of both; maintainer 2026-12-20
- 2026-12-21 — related item one-path-length-rule-and-the-recycle-bin-limit done in feature 518

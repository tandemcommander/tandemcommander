---
title: Crash (heap corruption) after F3 on a file with a 32,000-character path
type: bug
status: in-progress
severity: 7
area: viewer
source: manual
who: agent
created: 2026-12-20
updated: 2026-12-20
verified: 2026-12-20 d19cf856
effort: M
feature: 515
related: [long-path-and-unicode-regression-suite]
depends-on: []
reason: -
---

# Crash (heap corruption) after F3 on a file with a 32,000-character path

## Problem

In an automated test of the released 0.6.1 the program ended with a heap corruption about two seconds
after F3 on a file whose path has about 32,000 characters. The cause is unknown. Memory corruption may
also reach shorter paths, only less visibly.

## Evidence

Windows Sandbox, Windows 11 26100, Czech, code page 1250, `LongPathsEnabled` = 1, installed 0.6.1
(build 200). Application log: event 1000 at 18:08:42 on 2026-12-20, `tandemcommander.exe` 0.6.1.200,
module `ntdll.dll`, code 0xc0000374, offset 0x112f75, process 0x14F0; event 1001 (APPCRASH) followed.

Steps of the test in one process: start with `-L C:\T\lp\L32000 -R C:\`; Enter into the subfolder 317
times (path of 31,949 characters); command 709 (copy the full name to the clipboard) at 18:08:39.6;
command 742 (F3) at 18:08:40.1. The viewer window appeared, its picture was empty.

One run of two: the same test with `LongPathsEnabled` = 0 passed, there the viewer asked about a line
longer than 10,000 characters. No memory dump was kept.

Read without finding the cause: `ViewFileInt`, `SalGetShortPathName`, `CFileHistory::AddFile`, the
viewer thread, `SetViewerCaption`. Not read: the clipboard command 709, loading of the file, plug-ins
that see the path (`CanViewFile`).

## Expected

The cause is found and fixed, with a test that fails on the code before the fix. Copying the name and
F3 at 1,000, 10,000 and 32,000 characters work for both values of `LongPathsEnabled`.

## Decisions

- This item is one feature and is never split; its size or the length of a run is never a reason to stop or split (stop-rules row 5, condition c) - the maintainer wants big items finished whole (2026-12-20)
- Stop rules 2 and 3 count ten here, not three: ten honest fix attempts, ten review rounds with MUST findings (and no progress in three in a row) before a stop - success matters more than speed (2026-12-20)

## Approach

Reproduce first: repeat the steps many times, separately without command 709 and without the 317
steps of navigation, with page heap (`gflags /p /enable tandemcommander.exe /full`) and WER LocalDumps
into a folder that survives. Do it in Windows Sandbox: page heap and the registry value are settings of
the whole machine. Then read the stack of the first bad write.

## Notes

If it is not reproduced with page heap in both settings, record the number of runs and block the item.

Found on 2026-12-20 while checking a comparison of the Open Salamander forks made outside the repository; the maintainer asked for these items the same day.

## Log

- 2026-12-20 — created (source manual)
- 2026-12-20 — relations added
- 2026-12-20 — moved to Next
- 2026-12-20 — maintainer decisions 2026-12-20: never split, ten attempts
- 2026-12-20 — verified at d19cf856: reproduced in Windows Sandbox on 0.6.1: 0xc0000374 ntdll+0x112f75; page heap: use-after-free of CViewerWindow when WM_CLOSE reaches the internal viewer inside its long-line question box
- 2026-12-20 — run started, feature 515

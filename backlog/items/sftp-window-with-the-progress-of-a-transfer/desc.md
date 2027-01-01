---
title: SFTP: a window with the progress of a transfer
type: improvement
status: in-progress
severity: 6
area: sftp
source: manual
who: agent
created: 2027-01-01
updated: 2027-01-01
verified: 2027-01-01 02d4c3f14
effort: M
feature: 574
related: []
depends-on: []
reason: -
---

# SFTP: a window with the progress of a transfer

## Problem

Whoever copies or moves files over SFTP sees only a small window with the name of the file, "Downloading big.iso...". It does not say how
much is done, how fast it goes, how long it will take or how many files remain. With a large file or a slow server it cannot be told
whether the transfer runs at all. The FTP plug-in and the program's own Copy show all this.

## Evidence

By reading at 00472f809 (branch of feature 573); the texts and the window are the same in 0.8.0.

- `src/plugins/sftp/operats.cpp`: `WaitText` makes a fresh safe wait window for each file with `IDS_DOWNLOADINGFILE` / `IDS_UPLOADINGFILE`
  ("Downloading %s...", "Uploading %s..."); nothing else is shown until the next file.
- The transfers go through `SFTPDownloadFromPanel` and the upload of `SFTPUploadToFS`: one file after another over one connection, in the
  main thread; the loops `DownloadOneFileImpl` and `UploadWriteData` know the bytes of each step (256 KB) and ask `CheckCancel` there.
- The sizes of the files of the panel are in its listing (`CSFTPDirEntry::Size`); the content of selected folders is known only after they
  have been listed.
- The ready progress dialog of the interface (`CSalamanderForOperationsAbstract::OpenProgressDialog`, `spl_com.h`) is given to menu and
  archive plug-ins, not to the copy methods of a file system (`spl_fs.h`).

## Expected

- Copy and Move in both directions show one window with: the name of the file, percent and bar of the file, percent and bar of the whole
  operation, the speed, the time left, and the number of files ("3 of 20"). It stays open from the first file to the last.
- The numbers are true: bytes that arrived or that the server has confirmed; a resumed file starts at its offset, skipped and failed files
  leave the rest right; nothing goes over 100 % or back. Where a size is not known, no percent is made up.
- The time left is shown only when the speed is known and does not jump at every step.
- Cancel (button, Esc, closing the window) works as after feature 573: free within 1.5 s, no half file under its name, also at a server that
  stopped answering; the window is not frozen meanwhile.
- The questions (overwrite, errors) appear above the window and can be answered; the time of waiting for an answer is not counted as speed.
- A short transfer does not flash a window (today it appears after 0.5 s).
- Transfers are not slower than before, one large file and a folder of many small ones, on a fast line and with 60 ms.
- The window is right in Light and Dark, at every scaling and text size, and in all 11 languages.
- Tests of the counting, and rows of a probe in the program for the above; the probes of 573 still pass.

## Decisions

- The window shows the percent of the file and of the whole, the speed, the time left and the number of files - it is a smaller piece of work with a large benefit (2027-01-01)
- Only the window is done here; transfers in the background, a queue and several files at once are not part of it (2027-01-01)
- It is done right after the change to libssh, before the other items of Next (2027-01-01)

## Approach

1. A dialog of the plug-in with two bars from `CSalamanderGUIAbstract::AttachProgressBar`; `CCopyProgressDlg` of Undelete and the Copy
   dialog of the core show the look. The counting (bytes, files, speed, time left) is a header of pure rules with checks.
2. The transfer runs in the main thread: either the dialog has a thread of its own, as the safe wait window has, or messages are let through
   in the waiting of the link. The second opens the way to a command of the user inside a running transfer - read the entries of 143 and
   421 first.
3. The whole of selected folders: list them before the transfer, with a text that says so and with Cancel, and use that list for the
   transfer instead of asking twice; measure it with a tree of many folders at 60 ms. If that costs too much, show the whole as "so far".

## Notes

- Deleting, changing attributes and opening a file with F3 keep their small window; F3 may use the new one if it costs nothing.
- Importance 6: no transfer is impossible without it, but everybody who transfers larger files misses it.

## Log

- 2027-01-01 — created (source manual)
- 2027-01-01 — moved to Next position 3
- 2027-01-01 — maintainer decisions of 2027-01-01 recorded
- 2027-01-01 — moved to Next position 1
- 2027-01-01 — dependency sftp-replace-libssh2-with-libssh-and-post-quantum-exchange done in feature 573
- 2027-01-01 — verified at 02d4c3f14: read at 02d4c3f14: WaitText of operats.cpp still makes one small wait window per file, with the name only; every copy and move of the file system goes through it
- 2027-01-01 — run started, feature 574

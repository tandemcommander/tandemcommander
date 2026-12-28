---
title: Phone panel: Close does not stop a reading, the viewer has no next picture
type: bug
status: in-progress
severity: 6
area: other-plugins
source: manual
who: both
created: 2026-12-28
updated: 2026-12-28
verified: 2026-12-28 f095282a2
effort: L
feature: 563
related: []
depends-on: []
reason: -
---

# Phone panel: Close does not stop a reading, the viewer has no next picture

## Problem

The maintainer tried the phone panel of feature 562 on a real phone (2026-12-28). Reading, F3 and thumbnails work; two things do not:

1. **Reading a folder cannot be cancelled with the mouse.** While a large folder of the phone is read (a camera folder, 2,900 items read so far and counting), a click on the close button of the wait window *Portable devices - Reading folder* makes the window disappear and appear again; sometimes it stays away, but the reading goes on. The user has to wait for the whole folder.
2. **The picture viewer stays on one picture.** F3 on a picture of the phone opens it, but Space and Backspace (next / previous file) do nothing, as if it were the only picture of the folder. On a disk they go through the folder.

## Evidence

Measured by the maintainer on a real phone, 2026-12-28, version 0.7.0 (x64) with feature 562. The causes below were read in the code at 32d86dd85, not yet reproduced by a probe.

1. `src/dialogs3.cpp`, `CWaitWindow::WindowProc`: a click first calls `SetForegroundWindow` / `SetActiveWindow` for the main window and only then sets `SafeWaitWindowClosePressed = TRUE`. The main window answers with `WM_ACTIVATE` (`src/mainwnd3.cpp`), which calls `ShowSafeWaitWindow` (`src/salamdr2.cpp`); that posts hide or show (shown again after 100 ms) and sets `SafeWaitWindowClosePressed = FALSE`. The waiting loop of the plug-in (`WpdWaitForJobs` in `src/plugins/portables/wpdsession.cpp`) lets sent messages in (`PeekMessageW`) before it asks `GetSafeWaitWindowClosePressed`, so the press can be erased before anybody has read it. Older callers rarely handle messages while they wait, which would explain why it was not seen there; the panel on a silent server (559) waits without handling messages. `CWpdWait::Poll` can also call `ShowSafeWaitWindow(TRUE)` itself when the program becomes active.
   The probe of 562 (`specs/562-phone-view-thumbnails/probe/wpd562_probe.ps1`, `W562.Close`) did not find it: it posts the click to a window on the hidden desktop, and `Settle` presses again every 150 ms until the window is gone.
2. `src/mainwnd3.cpp`, `CM_VIEW` / `CM_ALTVIEW` / `CM_VIEW_WITH`: the viewer gets `EnumFileNamesSourceUID` only for a disk panel, else -1. `CSalamanderForViewFileOnFS::OpenViewer` (`src/zip.cpp`) always passes -1, -1. The panel answers `WM_USER_ENUMFILENAMES` only when `Is(ptDisk)` (`src/fileswnb.cpp`), and the name it gives is the panel's path with the file's name, which is no Windows path for a phone. The viewer asks in `src/plugins/pictview/render1.cpp` (`CMD_FILE_NEXT`, `CMD_FILE_PREV`).

## Expected

1. One click on the close button of the wait window ends the reading of a phone folder: the window goes away and does not come back, the panel stays as it was within the times of 562 (about 2 seconds also when the driver does not answer). A press is never lost, in every place that uses this wait window, not only for phones. Esc works as before.
2. In a viewer opened by F3 on a file of a phone, next / previous / first / last (Space, Backspace and their menu commands) go through the files of that folder in the order of the panel, as on a disk. The next file is copied from the phone when it is asked for, with a wait window that can be cancelled; after a cancel or an error the viewer keeps the picture it shows. The program and the viewer answer all the time. When the panel has left the folder, the viewer behaves as it does for a disk panel that has left its folder.
3. A probe presses the close button once, with the main window really being activated by the click, and fails on the build before the repair.

## Notes

- Severity 6: two functions do not work in the usual folder of a phone; nothing is lost, the only way round is to wait or to open each picture from the panel.
- Both findings come from one check by the maintainer, so they are one item and one run.
- An agent never reads or writes a real phone, also when one is connected: only the simulated device (`TC_WPD_FAKE_DEVICE`) is used. The check on a real phone is a line of the release checklist.
- The viewer waits at most 1 second for the answer of the panel (`FILENAMESENUM_TIMEOUT`, `src/salamdr6.cpp`), and the panel answers in the main thread under a lock: a copy from the phone takes longer, so it must not run inside that answer as it is.

## Log

- 2026-12-28 — created (source manual)
- 2026-12-28 — added to Notes
- 2026-12-28 — moved to Next position 1
- 2026-12-28 — verified at f095282a2: both reproduced by a probe at f095282a2 on the simulated device: one press of Close with the activation Windows sends is lost in 4 of 5 rows; Space and Backspace stay on the same picture
- 2026-12-28 — run started, feature 563

---
title: Dark theme: small wait and progress windows keep a light title bar
type: bug
status: in-progress
severity: 3
area: panels-ui
source: manual
who: agent
created: 2026-12-26
updated: 2026-12-26
verified: 2026-12-26 a7e00ebf0
effort: M
feature: 552
related: []
depends-on: []
reason: -
---

# Dark theme: small wait and progress windows keep a light title bar

## Problem

In the Dark theme the small "please wait" window the program shows before a copy ("Reading directory tree, press ESC to cancel...") has dark content under a light title bar. The same wait window serves many other operations (listing an archive, reading a tree for delete or move, reconnecting a drive, preparing files for e-mail, saving the configuration, closing Find windows, and every plug-in that asks the core for a wait window), so the user meets it often. Other small windows the program creates by itself, not as a dialog, may have the same fault; the maintainer noticed it on several popups.

## Evidence

By reading at 688a5d2d8, and by the maintainer's screenshot (Czech UI, 2026-12-26: a light caption strip with the title and a greyed close button above a dark client area; the picture file is not stored).

- Only `ThemeApplyToTopLevel` (`src/themes.cpp`, sets `DWMWA_USE_IMMERSIVE_DARK_MODE`) makes a title bar dark; dialogs get it through `ThemeApplyToDialog`. A window created directly with `CreateEx` / `CreateWindowEx` must call it by itself.
- `CWaitWindow::Create` (`src/dialogs3.cpp` ~2829) never calls it, while its content is painted with `ThemeSysColorBrush`. Users: `CreateSafeWaitWindow` (`src/salamdr2.cpp` ~564, its own thread) with callers in `fileswn2/3/5/6/7/8/b/t.cpp`, `drivelst.cpp`, `mapi.cpp`, `salamdr3.cpp`; direct uses in `icncache.cpp`, `mainwnd2.cpp`, `mainwnd3.cpp`.
- `src/pack3.cpp` ~2109 (the window shown while an external packer runs): calls only `ThemeApplyToWindowTree`, which by its own comment in `src/themes.h` does not touch the title bar.
- Suspected, not checked: `src/plugins/automation/abortpalette.cpp` ~264 and `guiform.cpp` ~307 (captioned windows, no theme call in the plug-in's sources).

## Expected

In the Dark theme every titled window that the core or a shipped plug-in creates has a dark title bar from the first frame it is shown (no light flash). In the default theme nothing changes. An audit of all window creations of the core and the shipped plug-ins (captioned windows, dialogs that do not go through the common dialog classes, system boxes) is recorded in the feature's folder with a verdict per site, and a check keeps a new captioned window without the dark title bar from coming back.

## Log

- 2026-12-26 — created (source manual)
- 2026-12-26 — moved to Next position 1
- 2026-12-26 — verified at a7e00ebf0: measured at a7e00ebf0 on the hidden desktop: in Dark the wait window and the Saving configuration window have DWMWA_USE_IMMERSIVE_DARK_MODE 0, the main window 1
- 2026-12-26 — run started, feature 552

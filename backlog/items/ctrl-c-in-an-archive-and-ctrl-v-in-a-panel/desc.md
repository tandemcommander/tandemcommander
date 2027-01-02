---
title: Files copied in an archive with Ctrl+C cannot be pasted in a panel
type: bug
status: open
severity: 5
area: archives
source: manual
who: agent
created: 2027-01-02
updated: 2027-01-02
verified: -
effort: M
feature: -
related: [copy-hook-for-drag-out-of-archives, shell-extension-runtime-self-registration, paste-of-a-case-twin-from-an-archive-and-sftp-twins-by-hand]
depends-on: []
reason: -
---

# Files copied in an archive with Ctrl+C cannot be pasted in a panel

## Problem

A user opens an archive in a panel, selects files and presses Ctrl+C, leaves the archive, and presses Ctrl+V in another folder of Tandem Commander. Nothing is pasted. Ctrl+C in the archive puts nothing on the clipboard, and the installed program does not say so (only the portable edition shows a message). Servant Salamander and Open Salamander could do this. The user is left with F5 from the open archive, or Alt+F9 on the archive file.

The cause is that the whole clipboard route out of an archive depends on the Explorer shell extension, which is not shipped. A paste inside the program does not need that extension: the program unpacks the files itself.

## Evidence

By reading at e92b02d3d, not run in the program. Reported by the maintainer on 2027-01-02.

- `src/shellsup.cpp` ~1533-1551, `ShellAction`: in an archive, `saCopyToClipboard` returns at once when `SalShExtRegistered` is FALSE. There is only a `TRACE_E`, plus the message `IDS_PORTABLE_NOSHELLEXT` under `TC_PORTABLE`.
- `src/salamdr1.cpp` ~4735-4773: `SalShExtRegistered` becomes TRUE only when `utils/salextx86.dll` and `utils/salextx64.dll` exist, and `InitSalShLib()` runs only then. Without it `SalShExtSharedMemView` is NULL. The two projects are built only in the solution configuration `Utils (Release)`, which `build.cmd` never runs (the same in the first commit 3945ecf7a).
- `src/fileswn9.cpp` ~171-233, `CFilesWindow::ClipboardPaste`: a paste of the program's own archive data calls `SalShExtPastedData.DoPasteOperation` directly, without the copy hook. It is skipped while `SalShExtSharedMemView` is NULL.
- `src/salshlib.cpp` ~649, `CSalShExtPastedData::DoPasteOperation`: unpacks the remembered selection; it lists the archive again when no panel shows it.

## Expected

- Without the shell extension, Ctrl+C (also the menu command and the toolbar button) in an archive and then Ctrl+V in a disk folder of either panel of the same window unpacks the selected files and folders there. It works after the archive was left, and the *Paste* command is enabled.
- The archive itself is not changed by it, and an existing target file is asked about as with F5.
- A paste into Explorer or another program never creates an empty `CLIPFAKE` folder or any other wrong item.
- Where the copied files cannot be pasted, the user is told or *Paste* is disabled; nothing fails silently.
- The installed and the portable edition behave the same, and the text `IDS_PORTABLE_NOSHELLEXT` is true for both.
- No shell extension is shipped or registered; the installer does not change.

## Approach

Separate the paste inside the program from the objects shared with the copy hook: keep the remembered selection (`SalShExtPastedData`) and recognise the program's own data object on the clipboard without the shared memory. Measure first:

- What the clipboard should offer without the extension. Today the data object wraps a real `CLIPFAKE` folder in the temporary folder, and only the copy hook stops Explorer from copying that empty folder. Without the hook the object should probably offer only the program's private formats.
- Whether *Paste* gets enabled then: `ClipboardPaste` with `onlyTest` looks for `CF_HDROP` or an ID list (`src/fileswn9.cpp` ~240-256, used by `src/mainwnd1.cpp` ~3034).
- How the data are released when the clipboard changes, when the plug-in of the archive is unloaded and when the program ends (`WM_USER_SALSHEXT_TRYRELDATA`, `CanUnloadPlugin`).

Do not create the shared objects of feature 495 when no extension is registered; that feature removed them on purpose.

## Notes

Severity 5: a function does not work and a workaround exists (F5, Alt+F9); every user of archives can meet it with the default settings.

Out of scope: a real paste into Explorer and dragging files out of an archive with the mouse. They belong to the decision `copy-hook-for-drag-out-of-archives`. `shell-extension-runtime-self-registration` removes the registration of the extension; the paste inside the program must not depend on it.

Not verified: a paste into another archive or a plug-in file system (`ClipboardPasteToArcOrFS`), and a paste into a second running copy of the program (today only the copy that made the data can paste them).

`PRIVACY.md` changes only if what is stored in the temporary folder changes.

Ctrl+C and Ctrl+V with the real clipboard are a person's check: a line for the item *Manual checks owed before the next release*.

## Log

- 2027-01-02 — created (source manual)
- 2027-01-02 — edited Approach
- 2027-01-02 — edited Notes
- 2027-01-02 — moved to Next position 1

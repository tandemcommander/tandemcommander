---
title: Phone panel: a large folder freezes, files do not open, no thumbnails
type: bug
status: in-progress
severity: 8
area: other-plugins
source: github#42
who: both
created: 2026-12-28
updated: 2026-12-28
verified: 2026-12-28 8fdaef030
effort: L
feature: 562
related: []
depends-on: []
reason: -
---

# Phone panel: a large folder freezes, files do not open, no thumbnails

## Problem

With a phone in the Portable Devices panel (`pd:`) the user cannot look at their photos:

- **A folder with many photos never opens**: entering `Camera` freezes the whole program (no wait window, no way to cancel).
- **F3 does nothing**, and neither does Enter or a double-click on a file: it opens neither in a viewer nor in the program Windows has for it.
- **No thumbnails**: the *Thumbnails* view shows only the icon of the file type; the reporter names the *Tiles* view too.

The reporter describes the second and third point; the maintainer confirmed them on their own Android phone on 2026-12-28 and found the first.

## Evidence

GitHub issue #42: https://github.com/tandemcommander/tandemcommander/issues/42 (2026-12-14, no version given) - original text in `issue.md`. Confirmed by the maintainer on a real phone, 2026-12-28 (number of files in `Camera` and the time not measured). Code read at 243d9e554, nothing measured yet:

- **Freeze.** `CFxPluginFSInterface::ListCurrentPath` (`src/plugins/portables/fxfs.cpp` ~531) runs in the main thread and reads the folder to its end; there is no wait window and no test of a cancel. `CWpdBaseContentEnumerator::MoveNext` (`wpdfscontentlevel.cpp` ~257) asks the device for one object id at a time (`Next(1)`) and then for the eight properties of that one object (`GetValues`), so the time grows with the number of files by at least one device request each. `IPortableDevicePropertiesBulk` is not used anywhere in the plug-in. The same loop runs for every level of the path in `GetEnumeratorForPath` (~1040). `CWpdObjects::List` (`wpdobjects.cpp` ~140) reads ids by 32 but properties one by one too, and `Find` (called for every copied file, `wpdops.cpp` ~1408 and ~1455) lists the whole target folder each time.
- **F3.** `FS_SERVICE_VIEWFILE` is missing in `CWpdFS::SUPPORTED_SERVICES` (`wpdfs.h:47`); the core then returns without a word (`CFilesWindow::ViewFile`, `src/fileswn5.cpp` ~985).
- **Enter, double-click.** `CFxPluginFSInterface::ExecuteItem` (`fxfs.cpp` ~1162) only calls the framework's `item.Execute()` for a file (a `TODO`); no class of the plug-in overrides it.
- **Thumbnails.** The core sets `UseThumbnails` only for a disk panel (`CFilesWindow::ReadDirectory`, `src/fileswn3.cpp:450`), and a thumbnail loader takes a disk path (`LoadThumbnail`, `src/fileswn1.cpp` ~1090). No plug-in file system can supply a thumbnail: interface 113 has no such service. *Tiles* show a 48-pixel icon also on a disk, never a preview (`GetIconSizeForCurrentViewMode`, `src/fileswn0.cpp` ~4664).

## Expected

- A folder with thousands of photos opens without freezing the program: a wait window with *Cancel* appears after a moment, the windows answer, and a cancelled listing leaves the panel in a usable folder - never a part shown as the whole.
- F3 shows a phone's file in the viewer the user has set for its type; a long transfer can be cancelled.
- Enter and a double-click open the file in the program Windows has for it.
- The *Thumbnails* view shows previews of the phone's pictures; reading them never blocks the panel and ends when the folder is left.
- A phone that is locked or unplugged during any of these gives a message, not a freeze.
- The simulated device proves the listing with thousands of slow objects, the cancel, F3, opening and thumbnails; a real phone is checked by a person.

## Decisions

- An opened file is only for reading: Enter and a double-click open a temporary copy, and changes made to it are never written back to the phone - writing back would put the user's data at risk (2026-12-28)
- Previews appear in the *Thumbnails* view only, the way the program works for a disk now; *Tiles* keep their icon - the phone's panel behaves like a disk panel (2026-12-28)
- A picture for which the phone has no ready thumbnail shows only the icon of its type; the whole picture is never read to make one - the phone must not be loaded (2026-12-28)
- A cancelled listing returns to the previous folder; a part of the folder is never shown - it would look like the whole (2026-12-28)

## Approach

Ideas from reading, not decisions; measure first.

1. **Listing.** Measure on the simulated device with thousands of files and a delay per request (`TC_WPD_FAKE_DEVICE`, a new seam), - both slow answers and a request that never returns, because the cause on a real phone is not known (see *Notes*). Then read ids in batches and properties in bulk (`IPortableDevicePropertiesBulk`, falling back to one by one when the driver has none), on a helper thread with a wait window and *Cancel*. `salanswer.h` (559) is a pattern for calls that may not return; the device objects need `CLSID_PortableDeviceFTM` to cross threads (`device.cpp` falls back to the apartment-bound class). A cancel must also work with the failed-listing rule of 434. Use the same bulk reading in `CWpdObjects::List`.
2. **F3.** `ViewFile` with the disk cache (`AllocFileNameInCache`, `OpenViewer`, `FreeFileNameInCache`) as in SFTP (`src/plugins/sftp/fs.cpp` ~1271): a safe local name (477), a key that changes with the size and time of the file, a wait window with *Cancel*.
3. **Enter, double-click.** The same copy in the cache, then the associated program. The copy is only for reading (*Decisions*): marking it read-only would let the other program say so instead of losing an edit silently. A program file (`.exe`) is treated as one opened from an archive.
4. **Thumbnails.** An append-only addition to the plug-in interface (114): the panel's icon thread asks the file system for a thumbnail; Portables answers from `WPD_RESOURCE_THUMBNAIL`, which the phone has ready, without copying the picture. Without one the type icon stays (*Decisions*).

## Notes

Severity 8: the program freezes and has to be ended in the most usual folder of a phone, with default settings - the upper band asks for a crash or lost data in a common scenario; here nothing is lost and only users of the Portable Devices panel are hit. GitHub labels: bug, ai backlog.

- Features 433 (file operations, GitHub #36) and 434 (a folder the device cannot describe) are the earlier work here; neither covers this. The draft reply of 433 names viewing (F3) as not part of it.
- Not verified: that the freeze is only slowness and not an endless wait of the driver; how long a real phone takes per file.
- Files left in the disk cache and a new way of reading the device may touch the *Privacy statement* in `PRIVACY.md`: check it in the same change.
- The maintainer does not connect a phone for measuring (2026-12-28: too dangerous). An agent never reads or writes a real phone, also when one happens to be connected: only the simulated device is used. The fix must therefore hold for both possible causes of the freeze.
- A person's part: a check with a real phone and a large `Camera` folder, a line of the release checklist.

## Log

- 2026-12-28 — created (source github#42)
- 2026-12-28 — edited Problem
- 2026-12-28 — edited Evidence
- 2026-12-28 — edited Expected
- 2026-12-28 — edited Approach
- 2026-12-28 — edited Notes
- 2026-12-28 — fields set from the issue text, its labels and the maintainer's check on a real phone
- 2026-12-28 — moved to Next position 1
- 2026-12-28 — edited Decisions
- 2026-12-28 — edited Approach
- 2026-12-28 — edited Notes
- 2026-12-28 — verified at 8fdaef030: code trace at 8fdaef030: ListCurrentPath reads one object per request on the main thread without a wait window; no FS_SERVICE_VIEWFILE; ExecuteItem does nothing for a file; UseThumbnails only for ptDisk. Timed on the simulated device on the feature branch (needs a seam that keeps real devices out first)
- 2026-12-28 — run started, feature 562

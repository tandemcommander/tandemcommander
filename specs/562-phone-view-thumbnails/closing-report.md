# Closing report - 562-phone-view-thumbnails

Backlog item: portables-open-view-and-thumbnails-of-phone-files - Phone panel: a large folder freezes, files do not open, no thumbnails
Outcome: closed

## What changed

- **Listing** (`src/plugins/portables/wpdsession.*`, `wpdobjects.h`): every request to a device runs in a thread of its own; the main thread waits with a window and *Cancel* and always answers. A folder is read in
  batches; a driver that cannot do it is asked for one object at a time. *Cancel* leaves the old folder in the panel, a part of a folder is never shown. A request that never returns is left behind with its thread and connection.
- **F3, Enter, double-click** (`wpdview.*`): a whole temporary copy in the viewer of the program or in the program of Windows; the copy for Enter is read-only, changes are never written back.
- **Thumbnails** (`wpdthumb.*`, core `fileswn0/1.cpp`, `icncache.*`, interface 114 `CanHaveThumbnail` / `LoadThumbnail`): the ready previews of the device in the view *Thumbnails*; no preview - the icon of the type; the content of a picture is never read for it.
- **Copy, move, delete, rename, new folder on a device**: the same threads; a change that was left without an answer is told as "not known", an original that stays under another name is always named.
- Nine new texts in 11 languages; `CHANGELOG.md`, `README.md`, `PRIVACY.md` (*temporary copies*), `CLAUDE.md` (interface version), `architecture/06`, contract `contracts/`.

All four decisions of the maintainer are followed.

## Measurements (before / after, commands)

`fix-log.md`, *Before* and *After*. Simulated device, portable Debug edition, hidden desktop, `probe/wpd562_probe.ps1`: 3,000 files with 20 ms per request - 190.2 s without an answer before, shown in about 3 s with
answers within 70 ms after (71 requests instead of 6,011). F3 and Enter: nothing before, the right content after. Thumbnails: 0 of 3 before, 3 of 3 after.

## Checks (encoding guard, build, saltests, probes - with numbers)

Encoding guard TOTAL: 0; `build.cmd full` (Debug) with all guards, `translator.vcxproj` from scratch and `build.cmd full release` into a folder of its own: BUILD SUCCEEDED; `saltests` 794,572 checks, 0 failed;
`wpd562_probe` 113 PASS, 0 FAIL: 105 lines of the whole run (`probe/result_after.txt`) and the eight of four listing rows from a run of their own (`probe/result_after_listing.txt`) - in the whole run a mistake of the
probe had made their folders with 1 file, so those lines are void (found by the coordinator of the run; `fix-log.md`, *Hollow listing rows*; with the mistake put back all four now fail); six rows about the icon of a device in `probe/result_after_icon.txt`, 15 PASS, 0 FAIL; `wpd433_probe` (copy, move, delete, rename on a device) 93 PASS, 0 FAIL.

## Reviews (findings and what was done)

Four rounds by independent reviewers: three MUST in the first (repaired, with rows that fail without the repair), none in the second, third and fourth. Tables in `fix-log.md`, *Review*. `agy` and `codex` were asked as well: five usable
answers, each claim checked in the code (*Outside helpers*, with the reason why the first calls gave nothing).

## Owed to a person (the lines added to the release checklist)

Two lines (feature 562): the whole on a real phone (listing, *Cancel*, F3, Enter, thumbnails, lock and unplug), and copying to and from it. Post the answer to GitHub issue #42 (draft: `reply.md`) and close it.

## Findings fixed on the way (severity 5 or less, stop-rules rule 11)

`fix-log.md`, *Findings fixed on the way*: "not responding" of a painted window, two folders differing by an accented letter taken for one, the end of the Debug program while a request had not returned, and others.

## Limits

- **One failure without a proven cause**: in one run of ICON-BESIDE the main window did not answer for 7.0 s (otherwise 64 ms); 22 of 22 repeats passed. The computer was slow in that minute, but no recorded event covers it. A second
  row that failed once (CANCEL-REPLACE-700, 63 of 63 repeats passed) is explained by a disk stalled for 31 s. `fix-log.md`, *Two failures seen once*.
- When the list of devices is left while the device does not answer about its icon, the window waits for up to 2 s (4 s at the worst), once for a device; measured 0.9 s.
- Not tried on a real phone. Which of the two causes the reporter had (slowness or a request that never returns) is not known; both are shown by the simulated device and survived.
- At most 8 requests of one device are left behind; then it has to be connected again. After a driver that does not return even from *Cancel*, the next action ends with "The device does not answer".
- Changes to an opened copy are not written back (decision). A preview the device does not have is not made (decision).
- The Debug program can hang at its end while its note about open handles is shown (about 1 of 100 runs, not in a Release build): `fix-log.md`, *Hang at exit*.

## New Inbox items (slug - title)

- `phone-upload-messages-and-names-in-rare-ends` - Copy to a phone: messages and names in three rare ends (severity 2)

Test data: the folder `%TEMP%\tc562` was removed whole; nothing of this run is left in the root of a drive or in the registry.

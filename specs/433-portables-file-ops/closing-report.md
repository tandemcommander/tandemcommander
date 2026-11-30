# Closing report - 433-portables-file-ops
Backlog item: portable-devices-file-operations - Portable devices file operations
Outcome: closed

## What changed

The Portable Devices plug-in (`pd:`, shipped and on) was a browser only - it advertised no file-operation
service, so copy and delete did nothing in either direction (GitHub issue #36). It now offers:

- Copy and Move from a device to a disk folder, files and folders (modes 1-5 of `CopyOrMoveFromFS`, drop
  included); Copy and Move from a disk folder to a device (the other panel, a typed `pd:` path, a drop),
  an existing device folder merged;
- Delete (the program's question, the non-empty-folder question by its setting), Create Directory, Rename;
- refusals before any dialog on the device list or a storage (only files and folders inside a storage).

Data safety: a disk file is replaced through a temporary file beside it (`SalReplaceWithTempW`, 105); a
device file is renamed aside, the new file committed, the old one deleted only when the new one's size is
confirmed and the two objects are apart (a wrong size is rolled back); the source of a move goes only after
a confirmed copy, a folder only when a fresh listing shows it empty; every selected source tree is listed
before anything is written; an operation never replaces a file it wrote (device object ids; disk files by
the file system's identity, 8.3 names included); a device name Windows cannot hold is refused; a mass-storage
device (a USB stick, protocol MSC) never has an existing target replaced or a source folder removed where the
target existed (the same file may be seen through its drive letter).

Files: `src/plugins/portables/wpdobjects.*` (WPD primitives), `wpdops.*` (operations), `wpdfs.*` (services and
overrides), `wpdfake.*` + `device.cpp` (the simulated device, Debug only), `wpdfscontentlevel.cpp` (a storage
reported itself as content), `fxfs.h`, `precomp.h` (`_WIN32_WINNT` 0x0501 -> 0x0601, the project's value),
`lang/lang.rc` / `.rh` (35 strings, ids 19472-19506), `src/common/salwpdrules.h` + saltests.

## Measurements (before / after, commands)

- Before (`2e06e1a5`, by reading): `CWpdFS::SUPPORTED_SERVICES = 0U`; the framework's operation methods
  were stubs; the core left the F5 target empty and disabled F5 / F8 in the device panel. No WPD device on
  the build machine.
- After: `specs/433-portables-file-ops/probe/wpd433_probe.ps1 -Portable` on the hidden desktop (a copy of the
  Debug portable edition, because the maintainer's own instance ran and the normal-edition probe shares the
  registry key): `result_after8.txt` **89 PASS / 0 FAIL** - copy / move each way (files, nested folders),
  overwrite Yes / Skip each way, failed / short / wrong-size transfers (the user's files kept), a bad Windows
  name, delete (and a folder whose item cannot be deleted), create folder, rename (and onto an existing name),
  the storage level, the MSC alias rows (a USB stick seen through both faces), folders into themselves and
  into their own subfolders, case / 8.3 name collisions; the installed edition's registry key unchanged.

## Checks (encoding guard, build, saltests, probes - with numbers)

- `python tools/check_encoding.py --strict`: TOTAL 0 finding(s).
- `build.cmd` and `build.cmd portable`: BUILD SUCCEEDED; `build.cmd full`: BUILD SUCCEEDED (after the last
  string change).
- saltests: 287,792 checks, 0 failed (`TestWpdRules433`).
- Translations: 35 strings x 8 languages, DeepL 15,752 + 1,280 + 816 characters, 0 validation failures,
  35 pins (`_feature_433`), `slt --verify` byte-exact.
- Probe: 89 PASS / 0 FAIL (above).

## Reviews (findings and what was done)

Five refute-first reviews, none with a MUST. Fixed SHOULDs: a cloud-placeholder (OneDrive) folder refused as
a link; probe rows not failing on an error box; FR-006 unproven; a move from a USB stick onto the same file
through its drive letter (MSC guard); incomplete transfers unproven (seams `~shortread`, `~badsize`); a
wrong-size replacement left the short file under the user's name (rolled back); an empty folder moved onto
itself deleted; the device replace assumed ids survive a rename (identity check, no replace on MSC); a folder
copied into itself / into its own subfolder nested to the depth limit (trees listed first); a device folder
removed trusting the driver (fresh emptiness check); a move replacing a file it had just written (case
twins, 8.3 names - by device id and file identity). Details: `fix-log.md`, section *Review*.

## Owed to a person (the lines added to the release checklist)

Three lines in `manual-checks-owed-before-the-next-release` (feature 433): a real Android phone (all
operations, overwrite leaves no `~tcold-*`, a file over 4 GB, an emptied folder removed after a move); a USB
stick (the MSC refusals, a OneDrive folder copied, a junction skipped); a typed `pd:` target, a drop from
Explorer, the refusals on the device list / storage.

Also: answer and close GitHub issue #36 (draft in `specs/433-portables-file-ops/reply.md`); add the CHANGELOG
entry below (the changelog has no `[Unreleased]` section yet).

### CHANGELOG entry (for the next release's section)

- **Nothing could be done with a phone in the Portable Devices panel** (feature 433).
  - **Before:** with a phone (or another portable device) open in a panel, files could only be browsed: Copy, Move and Delete did nothing in either direction, and copying from a disk folder to the phone ended with an error box.
  - **Now:** Copy and Move work from the phone to a disk folder and back (files and whole folders, also by typing a `pd:` path or by dragging), and Delete, Create Directory and Rename work on the phone. An existing file is replaced only after the usual question and keeps its content until the new one has arrived whole; the source of a move is removed only when its copy is confirmed; a folder is deleted only when everything in it is gone; a name Windows cannot use is refused with a message, never changed.
  - **Limitation:** no copying between two places on the phone itself, no viewing (F3) or properties of a file on the phone. A USB stick that Windows also shows as a portable device is treated cautiously: a move never replaces or removes an item that may be the same one seen through the drive letter - use the drive letter for that.

## Findings fixed on the way (severity 5 or less, stop-rules rule 11)

- A storage item reported itself as content (`CWpdBaseContentItem` passed a fixed level) - now its own level
  (severity 1; needed for the storage-level refusal, probe row LEVEL).

## New Inbox items (slug - title)

- `portables-a-device-object-whose-properties-cannot-be-read` - Portables: a device object whose properties
  cannot be read hangs the program (severity 7, measure:433; probe row LIST-FAIL reproduces it).

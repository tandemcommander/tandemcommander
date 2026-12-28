# Fix log: 562-phone-view-thumbnails

## Measured first (8fdaef030)

Code trace (nothing run yet - listing the devices opens every real device of the machine, so the simulated device first needs a way to keep them out):
`ListCurrentPath` -> `CWpdBaseContentEnumerator::MoveNext`: `Next(1)` + `GetValues` per object, main thread, no wait window; no `FS_SERVICE_VIEWFILE`;
`ExecuteItem` calls the empty `item.Execute()`; `UseThumbnails` only for `ptDisk`. All three parts of the item are present and reachable with default settings.

## Before (the old code with only the simulated device changed; `probe/result_before.txt`)

`wpd562_probe.ps1 -Label before -Limit 400` on the portable Debug edition, hidden desktop, simulated device only:

| Row | Result |
|---|---|
| LIST-SLOW | 3,000 files, 20 ms per request: the main thread answered nothing for **190.2 s** (Windows called the window "not responding" 327 times), no wait window, 6,011 requests |
| VIEW-TEXT | F3: no viewer |
| OPEN-ENTER | Enter: nothing started |
| THUMB | *Thumbnails*: 0 of 3 previews, the device was never asked for one |

A request that never returns (`hang=enum`) was not run on the old code: the main thread makes the request itself, so it would never answer again.

## Decisions of the run

See *Clarifications* in spec.md.

## Design (what was built)

- **Lanes** (`wpdsession.cpp`): every request runs in a thread of the device (`wlMain`), of its previews (`wlPreview`) or of the device manager (`wlManager`), each with a connection of its own.
  The main thread waits in `WpdWaitForJobs`: it paints, shows the program's wait window after 500 ms and listens to *Cancel* / Esc. After *Cancel* the driver is asked to end (`IPortableDevice::Cancel`, in
  a thread of its own); a request that does not return is **left behind** with its thread and connection, the next request gets a new thread. At most 8 requests are left behind (previews: 4). A job owns everything it writes to.
- **Listing**: ids in batches of 100, their properties by `IPortableDevicePropertiesBulk`; what the answer leaves out, a driver without it, or 15 s of silence -> one request per object. The whole folder is read before the
  panel gets it; *Cancel* returns the panel to its old listing.
- **F3, Enter**: a whole copy in the disk cache (key: path, object id, size, time); a copy that is not whole is deleted. The copy for Enter is read-only and kept until the plug-in ends.
- **Thumbnails**: interface 114 (`CanHaveThumbnail`, `LoadThumbnail`), only `WPD_RESOURCE_THUMBNAIL`, decoded by WIC in the lane; no answer in 10 s ends the previews of the listing.

## Findings fixed on the way

| Finding (severity) | Before | After |
|---|---|---|
| "Not responding" although the window was painted (4): Windows counts only a thread that asks for messages without a filter | rows LIST-NOBULK, LIST-BULKHANG: `IsHungAppWindow` true 80 / 161 times | 0; `PeekMessage` without a filter and without removing |
| Two folders that differ only by an accented letter (`Ê`, `Ú`) were one path (5): `IsCurrentPath` used the program's code-page fold; typing the other path left the panel where it was | row LIST-NAMES FAIL (the panel showed the content of `Ê`) | PASS; `SalNameOrderEqualCI`, as the item lookup |
| Assertion of the Debug program for a device that does not say its type (Release: the general icon) (2) | row ROOT-HANG: bug report | PASS, the general icon |
| End of the program while a request had not returned (Debug): 0xC0000005 in the destructors of the module, which stays loaded for its thread, after the program's own objects were gone (4) | row EXIT-HUNG: exit 0xC0000005 | exit 0; `SalamanderDebug` is cleared when a thread stays |
| The old picture stayed at a file that had changed and has no preview any more (3, new code of this feature only) | row THUMB: old picture | the icon of its type (`GetIconsAndThumbsFrom`) |

## Checks

- `saltests` (whole suite, Debug): 794,572 checks, 0 failed; `saltests --wpd562` runs the rules of the phone panel alone (122 checks, 1 s).
- `build.cmd full`: BUILD SUCCEEDED, all guards 0 findings; `check_encoding.py --strict`: TOTAL: 0.

## Translations

New: `portables` strings 19507-19512 (6). Dry run 6 gaps in each of 11 languages; 3,223 characters sent; no validation failure; no control laid out anew. Read back whole. Pins (`ui-overrides.json`, `_feature_562`):
French 4 (*appareil*, three dots), German 1 (*Dateifenster*), Slovak 1 (*zložka*), Hungarian 1, Chinese 2 (three dots). `slt --verify`: byte-exact.

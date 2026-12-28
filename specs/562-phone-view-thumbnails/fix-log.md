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

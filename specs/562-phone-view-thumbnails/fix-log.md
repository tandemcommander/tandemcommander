# Fix log: 562-phone-view-thumbnails

## Measured first (8fdaef030)

Code trace (nothing run yet - listing the devices opens every real device of the machine, so the simulated device first needs a way to keep them out):
`ListCurrentPath` -> `CWpdBaseContentEnumerator::MoveNext`: `Next(1)` + `GetValues` per object, main thread, no wait window; no `FS_SERVICE_VIEWFILE`;
`ExecuteItem` calls the empty `item.Execute()`; `UseThumbnails` only for `ptDisk`. All three parts of the item are present and reachable with default settings.

## Decisions of the run

See *Clarifications* in spec.md.

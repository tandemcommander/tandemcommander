# Data model - 434

## Failed listing record (per `CFxPluginFSInterface`, i.e. per panel's file-system object)

| Field | Meaning |
|---|---|
| path | copy of the current path whose `ListCurrentPath` failed (`CFxPath*`, null = no record) |
| hr | the HRESULT the enumeration failed with (the device's error) |

Transitions:

- `ListCurrentPath` fails during the enumeration -> record = (current path, hr).
- `ListCurrentPath` succeeds -> record cleared.
- `ChangePath` (any mode, any path) -> record taken and cleared first; decision by
  `SalWpdAfterFailedListing(haveRecord, samePath, canCut)`:
  - no record or another path -> change as asked (unchanged behaviour);
  - same path, a component can be cut -> error box once, change to the parent, `pathWasCut` = TRUE;
  - same path, nothing to cut -> error box once, return FALSE (no path accessible).
- Destructor -> record freed.

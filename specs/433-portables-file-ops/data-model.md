# Data model - 433 Portables file operations

## Device object (`CWpdObjectInfo`, wpdobjects.h)

| Field | Meaning |
|---|---|
| `Id` | the driver's object id (`std::wstring`); stable across a rename |
| `Name` | `WPD_OBJECT_ORIGINAL_FILE_NAME`, else `WPD_OBJECT_NAME` (wide) |
| `IsFolder` | content type FOLDER or FUNCTIONAL_OBJECT |
| `HasSize`, `Size` | `WPD_OBJECT_SIZE` when the device reports it |

## Operation context (`CWpdOpContext`, wpdops.cpp)

| Field | Meaning |
|---|---|
| `Parent` | the HWND for every box |
| `Cancelled` | wait window's Close pressed, or Cancel in a box |
| `OverwriteAll`, `SkipAllExisting` | the answers All / Skip all of the overwrite question |
| `SkipAllErrors` | Skip all of an error box |
| `DeleteNonEmptyAll`, `SkipNonEmpty` | answers of the non-empty folder question |
| `Failed` | at least one item failed or was not done (no unselect) |

## Target resolution (`CWpdFS::ResolveFolder`)

`\<device friendly name>\<storage name>\<folder>...` → walk the device list, the storage enumerator, the
content enumerators (the panel's own name rule) → `{device (AddRef'd), object id, level}`. Level 0 (root)
and 1 (a device) are not folders for files; level 2 (a storage root) and deeper are.

## Replacement on the device (state transitions)

```
existing E (id e)            new data
  rename e -> aside name     (fails: report, skip - nothing changed)
  write new object N         (fails: rename e back to the name; report)
  delete e                   (fails: report "the old file stays as <aside>" - both exist, nothing lost)
```

## Pure rules (`src/common/salwpdrules.h`, saltests)

- `SalWpdNameEqual(a, b)` - one name on the device (ordinal, case-insensitive; `CompareStringOrdinal`).
- `SalWpdMoveMayRemoveSource(hasSize, reportedSize, copiedBytes)` - TRUE only for a known equal size.
- `SalWpdTargetUserPart(in, out)` - a `pd:` target: drops the FS name, a trailing `\*.*` or `\*`, trailing
  backslashes; refuses any other mask (`*` / `?` in the path); returns the components.
- `SalWpdAsideName(name, random)` - `<name>.~tc<8 hex>` (valid wherever the name is valid; never equal to it).

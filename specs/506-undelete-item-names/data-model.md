# Data model - 506

- **Deleted item** (`FL_ITEM`: `Name`, `Record`): the name as read from the volume (`DIR_ITEM_I::FileName->FNName`),
  numbered by `RenameDuplicateFiles` only when the name is usable; `Record->IsDir` selects `CopyDir` / `CopyFile`.
- **Operation state** (`CPluginFSInterface`): `SkipAllBadItemNames` (new, reset per operation like
  `SkipAllLongPaths` / `SkipAllBadStreamNames`), `TotalProgress` / `GrandTotal`.
- Item outcome: restored | skipped (box: Skip / Skip all) | operation cancelled (box: Cancel).

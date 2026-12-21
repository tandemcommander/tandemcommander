# Data model - 516

## File-list block (`DROPFILES`, `CF_HDROP`)

| Field | Meaning | Rule of the reader |
|---|---|---|
| `pFiles` | offset of the list from the block start | `sizeof(DROPFILES) <= pFiles <= blockSize` |
| `fWide` | names are UTF-16 (else ANSI code page) | wide read as is; narrow decoded from the code page, invalid bytes refuse |
| list | NUL-terminated names, an empty name ends it | every name and the end inside the block, else malformed |

Result of `SalDropFilesFirstPathU8`: `OK` (path, count) / `NONE` / `TOOLONG` (>= 32,767 units) /
`BADTEXT` / `NOMEM`.

## `CCopyMoveRecord`

| Field | Before | Now |
|---|---|---|
| `FileName` | UTF-8, or code-page / raw bytes on a failed conversion | UTF-8 or NULL |
| `MapName` | the same; NULL = no map name | UTF-8 or NULL; NULL from a NULL input = no map name |
| `Failed` | - | TRUE when a non-NULL input could not be stored; the caller refuses the operation |

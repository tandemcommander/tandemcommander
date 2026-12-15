# Data model - 494

## CSalTopIndexMemW<PathCap, Levels> (in-memory, per plug-in file-system object)

| Field | Meaning | Rule |
|---|---|---|
| `Path[PathCap]` | the path of the last remembered level | always terminated; holds at most `PathCap - 1` characters |
| `TopIndexes[Levels]` | remembered top indexes, oldest first | `0 <= TopIndexesCount <= Levels` |
| `TopIndexesCount` | number of remembered levels | never taken from path text |

State transitions:

- `Push(path, top)`: `path` NULL or `wcslen(path) >= PathCap` -> cleared (`Path` empty, count 0);
  `path` continues `Path` (is `Path` + `\` + one name) -> `Path = path`, top appended (the oldest
  dropped when `Levels` are kept); otherwise -> `Path = path`, count 1, top = first.
- `FindAndPop(path, top)`: `path` equals `Path` (a trailing `\` ignored, case-insensitive) and count
  > 0 -> `Path` loses its last component, the last top is returned; equal with count 0 -> cleared,
  not found; not equal -> cleared, not found (a long jump ends the chain).

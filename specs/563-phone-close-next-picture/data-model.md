# Data model - 563

- **Press**: `none` -> `pressed` (click) -> `read` (the operation asked) -> `none` (`ShowSafeWaitWindow`, a new window). `pressed` is never cleared by showing or hiding.
- **Copy**: number of the panel, path of the temporary copy, name of the file in the panel. Used only in the main thread; at most 2,000 are remembered.
- **Request**: number of the panel, index, name, window of the viewer; `waiting` -> `taken` (main thread) | `withdrawn` (viewer after 1.5 s); result path or none.
- **Lock of a copy**: one event per viewer's thread; signalled when the thread gets another copy or ends.

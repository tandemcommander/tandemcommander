# Data model - 432

## Viewer find state (core, `GlobalFindDialog`, one per process)

| Field | Type | Notes |
|---|---|---|
| Text | UTF-8 (WTF-8), `char[FIND_TEXT_LEN = 201]` | at most 200 bytes; saved as `VIEWER_FINDTEXT_REG` |
| CaseSensitive, WholeWords | BOOL | written by the Find window, the built-in viewer's Find dialog OK, the Code Viewer |
| HexMode, Regular | BOOL | reported on read; switched off by a plug-in write |
| Forward | BOOL | the built-in viewer's direction; kept by a plug-in write |

Guard: `ViewerFindStateCS`. Writers: Find window copy (*Copy find text*), the built-in viewer's Find dialog OK (review 2: no longer a closed
window), configuration load, `SetViewerFindStateW`. Readers: a new built-in viewer window,
configuration save, `GetViewerFindStateW`.

## Viewer find history (`ViewerHistory[VIEWER_HISTORY_SIZE]`)

UTF-8 strings, most recent first, no duplicates (an existing entry moves to the top). Same guard.

## Code Viewer window term

| Field | Type | Notes |
|---|---|---|
| FindText | `std::wstring` | any length, from the shared state at open (if taken) |
| FindCase, FindWholeWord | BOOL | likewise |

Transitions: open → read (taken when not Hex / Regular and not empty); a search with a non-empty
term → posted to the page, then `SetViewerFindStateW` (a refused write leaves the shared state).

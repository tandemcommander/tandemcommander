# Research - 432 viewer find state

## R-01 Interface shape

- **Decision**: `BOOL GetViewerFindStateW(WCHAR* text, int textSize, DWORD* flags)` and
  `BOOL SetViewerFindStateW(const WCHAR* text, DWORD flags)`, appended at the end of
  `CSalamanderGeneralAbstract`, with `SALVIEWERFIND_CASESENSITIVE` (1), `_WHOLEWORDS` (2),
  `_HEXMODE` (4), `_REGULAR` (8) and `SALVIEWERFIND_TEXTSIZE` (201, a buffer of this many WCHARs
  always holds the text).
- **Rationale**: the maintainer's decision (option A, a pair of methods); UTF-16 like
  `GetUserDataFolderW` and the Code Viewer's own text; a flag word keeps the signature stable if a
  flag is ever added (append-only).
- **Alternatives**: UTF-8 text (the Code Viewer would convert twice); a struct with a size field
  (heavier than two flags the decision names).

## R-02 The guard

- **Decision**: one `CCriticalSection ViewerFindStateCS` (`src/consts.h` wrapper, constructed
  statically, so it exists before the configuration load) in `viewer.cpp`; helpers
  `ViewerFindStateGet(CFindSetDialog&)` / `ViewerFindStateStore(CFindSetDialog&)`; every core access
  of `GlobalFindDialog` goes through them or holds the guard: `UpdateInternalViewerData` (Find
  thread), `OpenViewer` (`viewer2.cpp`, a new built-in viewer window), `WM_DESTROY`
  (`viewer3.cpp`, viewer thread), configuration save / load (`mainwnd2.cpp`, main thread), the two
  new methods (any thread).
- `ViewerHistory` is changed under the same guard: `HistoryComboBox` gets a trailing parameter
  `CCriticalSection* historyCS` held only around the history update and the list fill (after any
  message box, own-thread combo box messages only); `ClearViewerHistory`'s data loop, the
  configuration's `SaveHistory` / `LoadHistory` of `ViewerHistory`, and the settings import's write
  of it take it too.
- **Rationale**: decision 3; a guard is never held across a message box or a cross-thread
  `SendMessage` (no hang of another thread).
- **Alternatives**: an `InterlockedExchange` of a heap state (more code at every site); guarding
  only the new methods (the decision names every access).

## R-03 Write semantics

- **Decision**: text converted with `SalWToU8` (WTF-8) into a local `char[FIND_TEXT_LEN]`; refused
  when NULL, empty, or the UTF-8 form with its terminator is longer than `FIND_TEXT_LEN`; on success,
  under the guard: `Text`, `CaseSensitive`, `WholeWords` set, `HexMode` = `Regular` = FALSE,
  `Forward` kept; `HistoryComboBox(NULL, ti, 0, text, len, FALSE, VIEWER_HISTORY_SIZE,
  ViewerHistory, TRUE)` as `UpdateInternalViewerData` does.
- **Rationale**: spec Clarifications (plain term; direction is the built-in viewer's own).

## R-04 Read semantics

- **Decision**: a copy taken under the guard, converted with `SalU8ToW`; FALSE and `text[0] = 0`
  (when `textSize > 0`) when the buffer is too small or `text` / `flags` is NULL; the flags always
  carry all four bits.
- The Code Viewer takes the state when it is not Hex / Regular and the text is not empty
  (`SalViewerFindTakeForView`).

## R-05 Point 3 - selection

- **Decision**: `FindDlgProc` sets the text, focuses the edit, `EM_SETSEL(0, -1)`, and returns FALSE
  (the focus is set by the dialog itself).
- **Measurement first**: the probe reads `EM_GETSEL` of the Code Viewer's dialog and of the built-in
  viewer's Find dialog on the unchanged build (`result_before.txt`).

## R-06 The Code Viewer's term

- **Decision**: `std::wstring FindText`; the dialog reads the whole text with
  `GetWindowTextLengthW` + a sized buffer; `CvMsgFind` gets the whole term.
- **Rationale**: rule 097 (a heap buffer instead of a cut); no new message string needed.

## R-07 Observables for the probe

- A search's result is visible outside the WebView2 page as the caret position in the status bar
  (`Ln %d, Col %d`), and a not-found search shows a message box; F3 with an empty term opens the Find
  dialog. The built-in viewer's Find dialog is `CM_FINDSET`; its combo box text is read with
  `WM_GETTEXT`. The saved term is `...\Settings\Viewer` value `Find Text`.

# Contract - refusing a text that does not fit (feature 468)

## C1 `CTransferInfo::EditLine(int ctrlID, char* buffer, DWORD bufferSizeInChars, BOOL select)` (core)

`ttDataFromWindow`:
- the control's whole wide text is measured as UTF-8 (WTF-8 for a lone surrogate) with its terminator;
- fits → converted into `buffer` exactly as before;
- does not fit → if `IsGood()`: a message box (`WinLibStrings[WLS_TEXT_TOO_LONG]`, title
  `WinLibStrings[WLS_ERROR]`) owned by the dialog, `ErrorOn(ctrlID)`; `buffer` is not written;
- no memory for the wide copy → as feature 465 (empty buffer, `ErrorOn`, no message).

## C2 `DlgItemTextFitsU8(HWND dlg, int ctrlID, CTransferInfo* ti, int bufSize, int msgID = IDS_TOOLONGPATH)`

As 251; the refusal message is `LoadStr(msgID)`.

## C3 Edit list box in-place edit

- `OnSaveEdit()` with a non-empty text that does not fit `MAX_PATH` bytes: nothing is sent to the
  owner, `EditRefused = TRUE`, one `WM_USER_EDTLB_TOOLONG` posted (not while a refusal message is
  shown); returns FALSE.
- While `EditRefused`, Enter, Tab, a click in the list and `EN_KILLFOCUS` do not end the edit.
- `WM_USER_EDTLB_TOOLONG`: if the edit still exists and still does not fit: `ReleaseCapture`, the
  message (`IDS_TOOLONGPATH` with `ELB_PATHITEMS`, else `IDS_TEXTTOOLONG`), then the focus back to the
  edit with the whole text selected if the edit is visible.
- Esc / F2 discard the edit as before; `OnBeginEdit` / `OnEndEdit` clear `EditRefused`.

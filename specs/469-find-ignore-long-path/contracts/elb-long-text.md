# Contract - edit list text longer than the list's buffer (feature 469)

`src/common/salelbtext.h`, header-only, covered by saltests (`elb469_tests.inc`).

- `BOOL SalElbDisplayCopyU8(char* buf, int bufSize, const char* text)`
  - writes at most `bufSize` bytes including the terminator; never past `buf + bufSize`;
  - `text` shorter than `bufSize` bytes: copied whole, returns TRUE;
  - otherwise: the first `bufSize - 1` bytes with an incomplete trailing UTF-8 sequence dropped
    (`SalU8TrimIncompleteTail`), returns FALSE;
  - `text == NULL`: empty, TRUE; `buf == NULL` or `bufSize <= 0`: nothing written, FALSE.

- `EDTLB_DISPINFO::Cut` (`src/edtlbwnd.h`, appended; the header is core-internal): set by the owner in
  `edtlbGetData` to `!SalElbDisplayCopyU8(...)`; `CEditListBox` sets it FALSE before every
  `edtlbGetData`. `CEditListBox::OnBeginEdit` (every way of starting the edit: F2, a typed letter, a
  click on the selected item, the header's Modify, the owner's `WM_USER_EDIT`) puts no text into the
  edit when `Cut` is TRUE - it opens empty. An empty edit is not saved (`OnSaveEdit`), so Enter / Esc
  keep the owner's whole text; a typed text is handed back whole (468 refuses one that does not fit).

Owners: `CFindIgnoreDialog` and `CFindOptionsDialog` (`src/finddlg2.cpp`), `EDTLBN_GETDISPINFO`
with `bufSize = MAX_PATH` (`CEditListBox::Buffer`).

# Contract - edit list text longer than the list's buffer (feature 469)

`src/common/salelbtext.h`, header-only, covered by saltests (`elb469_tests.inc`).

- `BOOL SalElbDisplayCopyU8(char* buf, int bufSize, const char* text)`
  - writes at most `bufSize` bytes including the terminator; never past `buf + bufSize`;
  - `text` shorter than `bufSize` bytes: copied whole, returns TRUE;
  - otherwise: the first `bufSize - 1` bytes with an incomplete trailing UTF-8 sequence dropped
    (`SalU8TrimIncompleteTail`), returns FALSE;
  - `text == NULL`: empty, TRUE; `buf == NULL` or `bufSize <= 0`: nothing written, FALSE.
- `BOOL SalElbEditKeepsStored(const char* stored, const char* edited, int bufSize)`
  - TRUE only when `stored` does not fit `bufSize` (strlen >= bufSize) and `edited` equals its display
    copy byte for byte; the owner then keeps `stored` and ignores `edited`;
  - FALSE for a `stored` that fits (the edit is stored as typed), any other `edited`, or NULL input;
  - out of memory for the comparison copy (only `bufSize` > 1024): TRUE - the whole text is kept
    rather than a cut one stored.

- `EDTLB_DISPINFO::Cut` (`src/edtlbwnd.h`, appended; the header is core-internal): set by the owner in
  `edtlbGetData` to `!SalElbDisplayCopyU8(...)`; `CEditListBox` sets it FALSE before every
  `edtlbGetData`. `CEditListBox::OnBeginEdit` asks the owner first and, when `Cut` is TRUE, opens no
  edit and shows `IDS_TOOLONGPATH` (`ELB_PATHITEMS`) or `IDS_TOOLONGNAME` - every way of starting the
  edit (F2, a typed letter, a click on the selected item, the owner's `WM_USER_EDIT`) goes through it.

Owners: `CFindIgnoreDialog` and `CFindOptionsDialog` (`src/finddlg2.cpp`), `EDTLBN_GETDISPINFO`
with `bufSize = MAX_PATH` (`CEditListBox::Buffer`).

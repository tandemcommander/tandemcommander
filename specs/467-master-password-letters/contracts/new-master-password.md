# Contract - a new Master Password (feature 467)

Header-only `src/common/salmasterpwd.h` (core; no plug-in uses it).

## SalWTextKeptInCp(cp, w, wLen) -> BOOL

TRUE when `w` (`wLen` units, < 0 = null-terminated, NULL = empty) converted with
`WideCharToMultiByte(cp, 0, ...)` and back with `MultiByteToWideChar(cp, 0, ...)` equals `w` unit for
unit. Empty text: TRUE. Without memory: FALSE (refuse, never guess). Temporary copies are wiped.

## SalNewMasterPasswordCp(cp, w, wLen, buf, bufSize) -> SalNewMpwResult

- `SAL_NEWMPW_NOTKEPT` when `SalWTextKeptInCp` is FALSE (checked first); `buf` empty.
- `SAL_NEWMPW_TOOLONG` when the code-page form with its terminator does not fit `bufSize`; `buf`
  empty.
- `SAL_NEWMPW_OK`: `buf` holds exactly the bytes `SalWToCpBuf(cp, w, wLen, buf, bufSize, &whole)`
  gives (whole = TRUE), terminated.

## The dialog (CChangeMasterPassword)

- Validate: the new password goes through `SalNewMasterPasswordCp(CP_ACP, ..., SAL_AES_MAX_PWD_LENGTH)`;
  NOTKEPT -> `IDS_MASTERPASSWORD_NOTKEPT`, TOOLONG -> `IDS_MASTERPASSWORD_TOOLONG`, both with
  `IDS_WARNINGTITLE`, `MB_ICONEXCLAMATION`, `ti.ErrorOn(IDC_CHMP_NEWPWD)`.
- Transfer: unchanged (`ReadMasterPasswordField` gives the same bytes for a kept password).
- EnableControls: OK enabled when the wide texts are equal (and not both empty without a Master
  Password).
- Unchanged: `CEnterMasterPassword`, `CRemoveMasterPassword`, the current-password field, the settings
  import (`cfgimpdlg.cpp`).

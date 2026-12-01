# Research - 442 update level in an unpacked copy

## R1 How the page decides today

- `CCfgPageGeneral::EnableControls` (`src/dialogs4.cpp`): `check = IsDlgButtonChecked(IDC_CHECKNEWVERSION)`;
  label and list enabled = `check`. Called from `Transfer` (data to window) and on every
  `BN_CLICKED`.
- `CCfgPageGeneral::Transfer` writes the level only when the list's selection differs from the
  level shown at opening (`ShownUpdateLevel`) - a disabled list cannot be changed by the user, so
  nothing is written.
- `#ifdef TC_PORTABLE` the list and label are hidden and `hLevel = NULL` (428).

## R2 How the notification decides

`CUpdateNoticeDialog::RefreshLevel` (`src/upddlg.cpp`): `enable = Eligible && check`, where
`Eligible = UpdInstall_IsEligible(NULL)` is taken in `ApplyForm`.

## R3 Cost and thread of `UpdInstall_IsEligible`

`src/updinstall.cpp`: the first call reads the uninstall entries (HKLM 64-bit view, then HKCU)
and caches the answer for the process (`UpdiEligibleKnown`); later calls return the cached value.
It is called on the main thread already (`mainwnd3.cpp`, the notification). The configuration
page runs on the main thread. `TC_PORTABLE`: always FALSE, but the page never reaches the
rule there (hLevel hidden).

## Decision

- Decision: one pure rule `SalUpdLevelChoiceEnabled(BOOL checkOn, BOOL eligible)` = both, in
  `salupdinstall.h`, used by the page and the notification.
- Rationale: one rule for both windows (FR-004), testable in `saltests` (CLAUDE.md: pure
  decisions in a header under `src/common/`).
- Alternatives considered: (a) a text on the page saying why - needs a new string, a layout
  change of a full page and a translation refresh, while the notification already explains it
  at the moment it matters; rejected as larger than the item needs (spec Clarifications).
  (b) Hide the list as the portable edition does - an installed copy and an unpacked copy share
  the configuration; hiding changes the page's layout per copy and hides the stored level;
  the item asks for disabling or explaining.

# Tasks: Every letter of a new Master Password counts

**Input**: `specs/467-master-password-letters/` (spec.md, plan.md, research.md, data-model.md, contracts/new-master-password.md, quickstart.md)
**Tests**: requested by the spec (FR-006 unit checks, SC-001..SC-004 probe rows).

## Phase 1: Setup

- [X] T001 Start `specs/467-master-password-letters/fix-log.md` with the measurement at 5703dc8d (wt_probe `limit-mp-cyr`: set `Пароль1`, removed with `??????1`)

## Phase 2: Foundational (the pure rule)

- [X] T002 Create the header-only rule `SalWTextKeptInCp` / `SalNewMasterPasswordCp` (contract) in `src/common/salmasterpwd.h` (UTF-8 BOM, SPDX header, English comments)
- [X] T003 Add unit checks in `src/saltests/mp467_tests.inc` (code page 1250: Cyrillic / best fit refused, Czech / ASCII / literal `?` kept, too long, empty; UTF-8: Cyrillic, CJK and emoji kept, lone surrogate refused; 932 when installed; the OK bytes equal `SalWToCpBuf`; the buffer never written past its size; letter check before the length check) and include + call them in `src/saltests/saltests.cpp`

## Phase 3: User Story 1 - a new password with a letter not kept is refused (P1)

**Independent test**: probe rows mp-cyr, mp-bestfit (refused, nothing set), mp-ascii, mp-cz (set and removed).

- [X] T004 [US1] Add `IDS_MASTERPASSWORD_NOTKEPT` 13912 in `src/texts.rh2` and its English text in `src/lang/texts.rc2`
- [X] T005 [US1] In `src/pwdmngr.cpp` `CChangeMasterPassword::Validate` check the new password with `SalNewMasterPasswordCp(CP_ACP, …, SAL_AES_MAX_PWD_LENGTH)`: NOTKEPT -> the new message, TOOLONG -> `IDS_MASTERPASSWORD_TOOLONG`, field marked, every copy wiped
- [X] T006 [US1] Write the probe `specs/467-master-password-letters/probe/mp467_probe.ps1` (style of the 465 `wt_probe.ps1`, registry backup / restore verified) with rows mp-ascii, mp-cz, mp-cyr, mp-bestfit, mp-retype-cyr, mp-old-cyr; with `-Acp UTF-8` mp-cyr and mp-cyr-q

## Phase 4: User Story 2 - the confirmation must be the same text (P2)

**Independent test**: probe row mp-retype-cyr (`Пароль1` / `Парель1`: OK disabled).

- [X] T007 [US2] In `src/pwdmngr.cpp` `CChangeMasterPassword::EnableControls` compare the two fields' wide texts (`SalWindowTextWAlloc` / `SalWindowTextWFree`)

## Phase 5: User Story 3 - an earlier version's Master Password keeps working (P1)

**Independent test**: probe row mp-old-cyr (set `??????1`, removed by typing `Пароль1`: accepted).

- [X] T008 [US3] Confirm by reading and by the probe that `CEnterMasterPassword`, `CRemoveMasterPassword`, the current-password field and `src/cfgimpdlg.cpp` still read through `ReadMasterPasswordField` / `SalGetDlgItemTextCp` unchanged; record in `fix-log.md`

## Phase 6: Polish & cross-cutting

- [X] T009 [P] Manual: say which new passwords are refused in `help/src/hh/salamand/dlgboxes_masterpwd_change.htm`
- [X] T010 Translations of the module `salamand` for the new string (stop-rules §2.13, steps 0-8), record in `fix-log.md` *Translations*
- [X] T011 Checks: `python tools/check_encoding.py --strict`, `.\build.cmd full`, `saltests`, probe before (main build, negative control) / after (plain and UTF-8 copy); record in `fix-log.md`
- [X] T012 `CHANGELOG.md` entry under `## [Unreleased]`

## Phase 7: Review 1 findings

- [X] T013 [US3] Warn once per run when an entered Master Password has a letter not kept (`IDS_MASTERPASSWORD_WEAKOLD` 13913, `CEnterMasterPassword::Validate` in `src/pwdmngr.cpp`), translations, probe rows mp-enter-old-cyr / mp-enter-old-q and mp-change-cyr in `specs/467-master-password-letters/probe/mp467_probe.ps1`
- [X] T014 Help page and CHANGELOG wording (same code page; UTF-8 refuses only length or broken text) in `help/src/hh/salamand/dlgboxes_masterpwd_change.htm` and `CHANGELOG.md`

## Dependencies

T001 -> T002 -> T003 -> T004 -> T005 -> T007 -> T006 (probe needs both dialog changes) -> T008 -> T009/T010 -> T011 -> T012.
US1 and US2 touch the same file (`src/pwdmngr.cpp`): sequential. US3 is a check of unchanged code.

## Parallel opportunities

T009 (manual) can run beside T010 (translations); T003's checks are independent of the dialog changes.

## Implementation strategy

MVP = Phase 2 + US1 (the refusal); US2 and US3 complete the item in the same feature.

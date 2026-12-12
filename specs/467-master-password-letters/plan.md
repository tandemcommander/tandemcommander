# Implementation Plan: Every letter of a new Master Password counts

**Branch**: `467-master-password-letters` | **Date**: 2026-12-12 | **Spec**: [spec.md](spec.md)
**Input**: Feature specification from `specs/467-master-password-letters/spec.md`

## Summary

A new Master Password whose text does not survive the round trip to the system code page and back
(a letter that becomes `?`, or a best-fit "similar" letter) is refused with a new message; a kept
password gives exactly the bytes it gave before. Passwords typed to enter / change / remove the Master
Password, and the settings import's old-program password, are read exactly as before, so every
existing verifier keeps matching. The change dialog's confirmation is compared as wide text.

Maintainer decisions followed: none (the item has no `## Decisions`). The run's own choices are in the
spec's *Clarifications* (refusal instead of a new scheme - a new scheme is maintainer-owned *Stored
data*).

## Technical Context

**Language/Version**: C++20 (`/std:c++latest`), MSVC v143
**Primary Dependencies**: Win32 (`WideCharToMultiByte`, `MultiByteToWideChar`); `src/common/salwintext.h` (465)
**Storage**: unchanged - `Password Manager\Master Password Verifier` (42 bytes) in the configuration key
**Testing**: `saltests` (new `mp467_tests.inc`), GUI probe on the hidden desktop (`specs/467-*/probe/mp467_probe.ps1`)
**Target Platform**: Windows 11 x64
**Project Type**: desktop application (core module `salamand`)
**Performance Goals**: n/a (one conversion per OK press)
**Constraints**: bytes of a kept password identical to `SalWToCpBuf(CP_ACP, …, 128)`; wipe every password copy (`SecureZeroMemory`)
**Scale/Scope**: `src/pwdmngr.cpp` (two dialog functions), one new header, one new string, the manual page, translations of the module `salamand`

## Constitution Check

| Principle | Check |
|---|---|
| I. Build reproducibility | No new dependency; header-only rule; `build.cmd full` must pass |
| II. Backward compatibility | Stored format, key derivation and verifiers unchanged; entered passwords read as before (FR-004); a kept new password has the old bytes (FR-003) - PASS |
| III. Incremental modernization | A refusal at one dialog; no scheme change |
| IV. Windows commitment | Win32 only |
| V. Plugin architecture | No plug-in API change (`CSalamanderPasswordManager` untouched) |
| VI. UI consistency | Message box in the style of `IDS_MASTERPASSWORD_TOOLONG` (warning title, exclamation icon), dialog stays open with the field marked (`ti.ErrorOn`) |

Gate: PASS (re-checked after design: PASS).

## Project Structure

### Documentation (this feature)

```text
specs/467-master-password-letters/
├── plan.md  research.md  data-model.md  quickstart.md
├── contracts/new-master-password.md
├── fix-log.md  closing-report.md
├── probe/mp467_probe.ps1 + result_*.txt
└── tasks.md
```

### Source Code (repository root)

```text
src/common/salmasterpwd.h        # new: SalWTextKeptInCp, SalNewMasterPasswordCp (header-only)
src/pwdmngr.cpp                  # CChangeMasterPassword::Validate / EnableControls
src/texts.rh2, src/lang/texts.rc2  # IDS_MASTERPASSWORD_NOTKEPT (13912, free slot of bundle 869)
src/saltests/mp467_tests.inc, src/saltests/saltests.cpp
help/src/hh/salamand/dlgboxes_masterpwd_change.htm
translations/<language>/salamand.slt / .origin (refresh, stop-rules §2.13)
CHANGELOG.md, specs/FEATURE-HISTORY.md
```

**Structure Decision**: core-only change; the rule is a header under `src/common/` with `saltests`
checks (CLAUDE.md working method).

## Complexity Tracking

None.

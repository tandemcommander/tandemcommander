# Implementation Plan: One-time codes at SFTP login, and stronger protection of saved passwords

**Branch**: `531-one-time-code-dpapi` | **Date**: 2026-12-22 | **Spec**: [spec.md](spec.md)
**Input**: Feature specification from `specs/531-one-time-code-dpapi/spec.md`

## Summary

Two parts in one feature, as the maintainer decided.

1. **SFTP**: a pure rule decides which keyboard-interactive question is the request for the password; every
   other one is carried from the connect worker to the UI thread and shown in a dialog. The login follows the
   methods the server names after a partial success.
2. **Password vault** (`src/pwdmngr.*`): two new stored forms - bound to the Windows account (DPAPI) without a
   Master Password, PBKDF2-HMAC-SHA256 (600,000) + AES-256-GCM with one. Old forms stay readable; the plug-ins
   convert what they can open when the configuration is saved.

Binding decisions followed: one feature; DPAPI (current user) by default, old passwords readable and converted at
the next save; stronger derivation, existing configurations keep working and are converted at the next save; every
prompt other than the password shown, nothing typed saved; `PRIVACY.md` in the same change.

## Technical Context

**Language/Version**: C++20 (`/std:c++latest`), MSVC v143
**Primary Dependencies**: CNG (`bcrypt.dll`), DPAPI (`crypt32.dll`), vendored libssh2 - all already linked
**Storage**: registry (`HKCU\Software\Tandem Commander\Settings`), portable: private hive
**Testing**: `saltests`; hidden-desktop probe `probe/otp531_probe.ps1` with a paramiko server; independent reader `probe/vault531.py`
**Target Platform**: Windows 11+ x64
**Project Type**: desktop application with plug-ins
**Performance Goals**: one key derivation per unlock, not per password (SC-004)
**Constraints**: plug-in interface 113 unchanged; portable passwords stay portable; ZIP untouched
**Scale/Scope**: `src/pwdmngr.*`, plug-ins ftp and sftp, two pure headers, one dialog, documentation

## Constitution Check

| Principle | Result |
|---|---|
| I Build reproducibility | pass - no new dependency |
| II Backward compatibility | pass - every form of 0.1.0-0.6.1 stays readable, ABI unchanged; an older program cannot read converted values (written in PRIVACY.md) |
| III Incremental modernization | pass - pure rules in `src/common/` headers |
| IV Windows commitment | pass - CNG, DPAPI |
| V Plug-in architecture | pass - the same services, only the stored bytes differ |
| VI UI consistency | pass - a themed dialog like the others of the plug-in |

Re-checked after the design: unchanged.

## Project Structure

```text
specs/531-one-time-code-dpapi/
  spec.md plan.md research.md data-model.md quickstart.md tasks.md fix-log.md
  contracts/stored-password.md  contracts/keyboard-interactive.md
  probe/

src/common/salpwdblob.h      stored forms: pure format + CNG / DPAPI primitives
src/common/salsshkbdint.h    which question is the password; cleaning the server's text
src/pwdmngr.cpp, .h          the vault
src/cfgimport.cpp, cfgimpdlg.cpp   import: old forms only; Debug fixture
src/plugins/sftp/            session, dialogs, sftp, lang
src/plugins/ftp/             ftp, ftp2, ftp3, lang
src/saltests/pwd531_tests.inc
PRIVACY.md, help/src/hh/salamand/, translations/
```

**Structure Decision**: header-only rules in `src/common/` so that the core, the plug-ins and `saltests` share them.

## Complexity Tracking

No violations.

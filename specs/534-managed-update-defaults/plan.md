# Implementation Plan: Update defaults of managed installations and no downgrade

**Branch**: `534-managed-update-defaults` | **Date**: 2026-12-22 | **Spec**: [spec.md](spec.md)

## Summary

One decision, `notify only`, is taken from the kind of installation, the user's membership in Administrators and the kind of Windows. It makes the existing gate `UpdInstall_IsEligible` answer "no", so every route that downloads, plans or starts an installer stops there. The notification and the About box offer the release notes instead of a download. The installer compares versions before it changes anything.

Maintainer decisions followed: option A (notify only; MSI never updates itself; the support window, already in `SECURITY.md`; downgrade only by uninstall and install); one feature, not split.

## Technical Context

C++20, WinAPI, MSVC v143; Inno Setup 7 Pascal script. Pure rules in `src/common/salupdinstall.h` with `saltests`; GUI probe on the hidden desktop with Debug seams; installer probe per user. Text in 8 languages (`.slt` refresh; the installer's own `[CustomMessages]`).

## Constitution Check

- Build reproducibility: no new dependency. PASS
- Backward compatibility: stored values are read and kept, none is added; ordinary installations unchanged. PASS
- Incremental, Windows, plug-in architecture: core and installer only, no ABI change. PASS
- UI consistency: the existing window and disabled controls as in 442. PASS

## Project Structure

- `src/common/salupdinstall.h` - `SalUpdNotifyOnlyDefault`, `SalUpdMultiSessionHost`, `SalUpdStartupArmNotifyOnly`
- `src/updinstall.cpp`, `.h` - the facts, `UpdInstall_IsNotifyOnly`, the start-up clean-up
- `src/upddlg.cpp`, `src/logo.cpp` - the notification and the About box
- `src/texts.rh2`, `src/lang/texts.rc2`, `translations/` - one text
- `setup/tandemcommander.iss` - `InitializeSetup` and `[CustomMessages]`
- `src/saltests/saltests.cpp`; `probe/downgrade534_probe.ps1`, `probe/notify534_probe.ps1`
- `README.md`, `PRIVACY.md`, `SECURITY.md` (link only if needed), `help/`, `architecture/13-enterprise-readiness.md`

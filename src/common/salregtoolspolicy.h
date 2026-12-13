// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

//*****************************************************************************
//
// The Windows policy "Prevent access to registry editing tools" (feature 474)
//
// Group Policy writes it as the value DisableRegistryTools under
// Software\Microsoft\Windows\CurrentVersion\Policies\System (HKCU; administrators
// also set it under HKLM). With 1 or 2 Windows' Registry Editor does not open its
// window - the two differ only in whether "regedit /s" (a silent import) runs too.
// The Registry Editor plug-in has no silent mode, so any non-zero value refuses
// the whole plug-in (contract specs/474-regedt-registry-policy/contracts/
// regtools-policy.md).
//
// SalRegToolsPolicyValue  - the raw data of the value read from one hive is a
//                           policy number: REG_DWORD or REG_BINARY of exactly
//                           4 bytes (little-endian), the forms Windows' policy
//                           readers accept. Any other type or size -> FALSE
//                           (ignored, as if the value were absent).
// SalRegToolsPolicyBlocks - the plug-in is refused: a present value of either
//                           hive is non-zero (a restriction of one hive is never
//                           lifted by the other).
// SalRegToolsRetryOfTold  - a refusal is the core's immediate retry of one the
//                           user has just been told about (no second box).
//
// Header-only: the plug-in reads the registry, saltests check the rule.
//
//*****************************************************************************

#include <windows.h>

inline bool SalRegToolsPolicyValue(DWORD type, const BYTE* data, DWORD size, DWORD* value)
{
    if (value != NULL)
        *value = 0;
    if (data == NULL || value == NULL || size != 4 || (type != REG_DWORD && type != REG_BINARY))
        return false;
    *value = (DWORD)data[0] | ((DWORD)data[1] << 8) | ((DWORD)data[2] << 16) | ((DWORD)data[3] << 24);
    return true;
}

inline bool SalRegToolsPolicyBlocks(bool userHas, DWORD user, bool machineHas, DWORD machine)
{
    return (userHas && user != 0) || (machineHas && machine != 0);
}

// One action, one message: when the plug-in's file system refuses a path change in a panel, the
// core at once retries the old path on the same file system (fileswn2.cpp) - that retry is refused
// silently. 'toldAt' is the tick (GetTickCount64) at which this file system's last refusal box was
// closed, 0 = never; a refusal within SAL_REGTOOLS_RETRY_MS of it is the retry.
#define SAL_REGTOOLS_RETRY_MS 2000
inline bool SalRegToolsRetryOfTold(ULONGLONG toldAt, ULONGLONG now)
{
    return toldAt != 0 && now >= toldAt && now - toldAt <= SAL_REGTOOLS_RETRY_MS;
}

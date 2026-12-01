// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

//*****************************************************************************
//
// salpluginhotkey.h
//
// The hot key a key-down looks up among the plug-in menu commands (feature 444).
// The form is the one Plugins Manager's hot-key control stores (HKM_GETHOTKEY):
// LOBYTE the virtual-key code, HIBYTE the HOTKEYF_* modifiers.
//
// The key code is used as it is. Before 444 CPlugins::QueryHotKey passed it
// through the character case table (UpperCase[], CharUpperA of each byte) "for
// Caps Lock" - but the virtual key of a letter is always 'A'..'Z', so the table
// changed only keys that are no letters: F1..F11 (0x70..0x7A) became P..Z, the
// numeric keypad 1..9 and its operators (0x61..0x6F) A..O, and by code page some
// OEM keys (cp1250: '.' 0xBE became ',' 0xBC). An F-key binding never ran and
// those keys ran the command bound to the letter.
// Header-only, no globals; saltests checks it.
//
//*****************************************************************************

#include <windows.h>
#include <commctrl.h>

// the hot key of a key-down: 'vk' is the WM_KEYDOWN / WM_SYSKEYDOWN wParam, the flags
// are the pressed modifiers and the extended-key bit (bit 24 of lParam); 0 = nothing
// to look up (no key code, or a code that no hot key can hold)
inline WORD SalPluginHotKeyFromKeyDown(WPARAM vk, BOOL ctrl, BOOL shift, BOOL alt, BOOL extended)
{
    if (vk == 0 || vk > 0xFF)
        return 0;
    BYTE mods = 0;
    if (ctrl)
        mods |= HOTKEYF_CONTROL;
    if (shift)
        mods |= HOTKEYF_SHIFT;
    if (alt)
        mods |= HOTKEYF_ALT;
    if (extended)
        mods |= HOTKEYF_EXT;
    return MAKEWORD((BYTE)vk, mods);
}

// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

// Feature 546: the compiler refuses a text shown or fetched through the code page.
//
// The texts of a language module are UTF-16. A text loaded with LoadStringA, or shown with SetWindowTextA,
// DrawTextA, LB_ADDSTRING through SendMessageA, ..., passes the system code page and loses every letter the
// code page does not have ("Zmenit" for "Změnit" on a Windows with code page 1252, '?' for Cyrillic).
// The core and the shipped plug-ins therefore load texts as UTF-8 (LoadStrU8) or UTF-16 (LoadStrW) and show
// them with the wide functions, through the helpers saltextu8.h (core) and spltextu8.h (plug-ins).
//
// This header marks the code-page variants of the text functions and of the text messages of the common
// controls as deprecated; salnocpcalls.h, which includes it, makes any use error C4995. The exceptions are
// marked and listed exactly as those of salnocpcalls.h:
//
//     #pragma warning(suppress : 4995) // code-page call: <reason>
//
// tools/check_cp_texts.py refuses what the compiler cannot see: SendMessage(A) with a text message that has
// one name for both kinds (LB_ADDSTRING, CB_ADDSTRING, WM_SETTEXT, EM_REPLACESEL, ...), a code-page LoadStr.

#pragma once

#include <commctrl.h>
#include <prsht.h>

// --- texts of windows --------------------------------------------------------------------------
#pragma deprecated(SetWindowTextA, SetDlgItemTextA, GetWindowTextA, GetDlgItemTextA, CreateWindowExA)
#pragma deprecated(MessageBoxA, MessageBoxExA, MessageBoxIndirectA, CreateMDIWindowA)
#pragma deprecated(PropertySheetA, CreatePropertySheetPageA, Shell_NotifyIconA)

// --- drawing and measuring ---------------------------------------------------------------------
#pragma deprecated(DrawTextA, DrawTextExA, TextOutA, ExtTextOutA, PolyTextOutA, TabbedTextOutA)
#pragma deprecated(GrayStringA, DrawStateA, GetTextExtentPointA, GetTextExtentPoint32A)
#pragma deprecated(GetTextExtentExPointA, GetTabbedTextExtentA, GetCharacterPlacementA)

// --- menus -------------------------------------------------------------------------------------
#pragma deprecated(InsertMenuA, AppendMenuA, ModifyMenuA, ChangeMenuA, InsertMenuItemA)
#pragma deprecated(SetMenuItemInfoA, GetMenuStringA)

// --- texts from Windows and from a language module ---------------------------------------------
#pragma deprecated(LoadStringA, FormatMessageA, GetDateFormatA, GetTimeFormatA, GetLocaleInfoA)
#pragma deprecated(GetNumberFormatA, GetCurrencyFormatA, GetCalendarInfoA, GetKeyNameTextA, VerLanguageNameA)

// --- text messages of the common controls (macros: the names are in quotes) --------------------
#pragma deprecated("LVM_SETITEMA", "LVM_INSERTITEMA", "LVM_SETITEMTEXTA", "LVM_INSERTCOLUMNA", "LVM_SETCOLUMNA")
#pragma deprecated("TVM_INSERTITEMA", "TVM_SETITEMA", "TCM_INSERTITEMA", "TCM_SETITEMA")
#pragma deprecated("HDM_INSERTITEMA", "HDM_SETITEMA", "SB_SETTEXTA", "SB_SETTIPTEXTA")
#pragma deprecated("TTM_ADDTOOLA", "TTM_SETTOOLINFOA", "TTM_UPDATETIPTEXTA", "TTM_SETTITLEA", "TTM_NEWTOOLRECTA")
#pragma deprecated("TB_INSERTBUTTONA", "TB_ADDBUTTONSA", "TB_ADDSTRINGA", "TB_SETBUTTONINFOA")
#pragma deprecated("RB_INSERTBANDA", "RB_SETBANDINFOA", "PSM_SETTITLEA", "PSM_SETFINISHTEXTA")
#pragma deprecated("CBEM_INSERTITEMA", "CBEM_SETITEMA")
// a control that asks for its texts: it must ask for UTF-16 ones
#pragma deprecated("LVN_GETDISPINFOA", "LVN_GETINFOTIPA", "TVN_GETDISPINFOA", "TVN_GETINFOTIPA")
#pragma deprecated("TTN_GETDISPINFOA", "TTN_NEEDTEXTA", "TBN_GETINFOTIPA", "TBN_GETDISPINFOA", "HDN_GETDISPINFOA")

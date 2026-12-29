// SPDX-FileCopyrightText: 2023 Open Salamander Authors
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#define WIN32_LEAN_AND_MEAN // exclude rarely-used stuff from Windows headers

#include <tchar.h>
#include <windows.h>
#include <CommDlg.h>
#include <ShellAPI.h>
#include <crtdbg.h>
#include <ostream>
#include <olectl.h>
#include <commctrl.h>
#include <limits.h>
#include <exdisp.h>
#include <process.h>
#include <objbase.h>
#include <stdio.h>

// feature 512: workaround for the runtime check failure in the debug build (/RTCc) - the SDK's
// macro casts rgb to WORD, reporting a data loss (the red component); themes_bitmap.h calls it on
// the theme's face colour (the same workaround as PictView and File Comparator have)
#undef GetGValue
#define GetGValue(rgb) ((BYTE)(((rgb) >> 8) & 0xFF))

#if defined(_DEBUG) && defined(_MSC_VER) // without passing file+line to 'new' operator, list of memory leaks shows only 'crtdbg.h(552)'
#define new new (_NORMAL_BLOCK, __FILE__, __LINE__)
#endif

#include "versinfo.rh2"

#include "spl_com.h"
#include "spl_base.h"
#include "spl_arc.h"
#include "spl_gen.h"
#include "spl_view.h"
#include "spl_vers.h"
#include "spl_gui.h"
#include "dbg.h"
#include "../../common/salwintext.h"    // feature 465: window text read whole or terminated at a whole letter
#include "../../common/saltextsearch.h" // feature 530: search in Unicode cells
#include "../../common/salregexu.h"
#include "arraylt.h"
#include "winliblt.h"

#include "const.h"

// feature 546: texts are UTF-8 and shown with the wide functions
#include "../../common/saltextu8.h"
#include "../../common/salrebar.h"
#include "splloadstru8.h"

// feature 521: code-page Windows file calls are refused (included last, after every Windows header)
#include "../../common/salnocpcalls.h"

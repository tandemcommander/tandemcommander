// SPDX-FileCopyrightText: 2023 Open Salamander Authors
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#define WIN32_LEAN_AND_MEAN // exclude rarely-used stuff from Windows headers

#include <windows.h>
#include <CommDlg.h>
#include <ShellAPI.h>
#include <crtdbg.h>
#include <ostream>
#include <stdio.h>
#include <commctrl.h>
#include <limits.h>
//#include <io.h>
//#include <zmouse.h>

#if defined(_DEBUG) && defined(_MSC_VER) // without passing file+line to 'new' operator, list of memory leaks shows only 'crtdbg.h(552)'
#define new new (_NORMAL_BLOCK, __FILE__, __LINE__)
#endif

#include "versinfo.rh2"

#include "spl_com.h"
#include "spl_base.h"
#include "spl_gen.h"
#include "spl_fs.h"
#include "spl_gui.h"
#include "spl_menu.h"
#include "spl_vers.h"

#include "splunicode.h"
#include "../../common/salwintext.h" // feature 465: window text read whole or terminated at a whole letter
#include "splfiledlg.h" // feature 104: Unicode file and folder pickers

#include "dbg.h"
#include "arraylt.h"
#include "winliblt.h"
#include "auxtools.h"

#include "regedt.rh"
#include "regedt.rh2"
#include "lang\lang.rh"

#include "../../common/salwideinserts.h" // feature 129
#include "../../common/salmultisz.h"     // feature 189
#include "../../common/saltopindexmem.h" // feature 494
#include "../../common/salregfind.h"     // feature 257
#include "../../common/salregkeyid.h"    // feature 292
#include "../../common/salfindsort.h"    // feature 407
#include "../../common/salregtoolspolicy.h" // feature 474
#include "../../common/salsafereplace.h"    // feature 486: Export replaces the target safely
#include "../../common/salregexport.h"      // feature 486
#include "utils.h"
#include "regedt.h"
#include "dialogs.h"
#include "chmon.h"
#include "finddlg.h"
#include "editor.h"
#include "export.h"

// feature 546: texts are UTF-8 and shown with the wide functions
#include "../../common/saltextu8.h"
#include "splloadstru8.h"

// feature 521: code-page Windows file calls are refused (included last, after every Windows header)
#include "../../common/salnocpcalls.h"

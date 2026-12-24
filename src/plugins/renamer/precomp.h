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
#include <tchar.h>

#if defined(_DEBUG) && defined(_MSC_VER) // without passing file+line to 'new' operator, list of memory leaks shows only 'crtdbg.h(552)'
#define new new (_NORMAL_BLOCK, __FILE__, __LINE__)
#endif

#include "versinfo.rh2"

#include "spl_com.h"
#include "spl_base.h"
#include "spl_file.h"
#include "spl_gen.h"
#include "spl_gui.h"
#include "spl_menu.h"
#include "spl_vers.h"

#include "splunicode.h" // UTF-8 <-> UTF-16 helpers (plugin interface 104)
#include "splfiledlg.h" // feature 104: Unicode file and folder pickers

#include "dbg.h"
#include "arraylt.h"
#include "winliblt.h"
#include "auxtools.h"

#include "renamer.rh"
#include "renamer.rh2"
#include "lang\lang.rh"

#include "../../common/salpathfits.h" // feature 529: new names and folders in UTF-16 units against the long-path form
#include "str.h"
#include "regiface.h"
#include "utils.h"
#include "varstr.h"
#include "renamer.h"
#include "crenamer.h"
#include "dialogs.h"
#include "preview.h"
#include "rendlg.h"
#include "editor.h"

// feature 546: texts are UTF-8 and shown with the wide functions
#include "../../common/saltextu8.h"
#include "splloadstru8.h"

// feature 521: code-page Windows file calls are refused (included last, after every Windows header)
#include "../../common/salnocpcalls.h"

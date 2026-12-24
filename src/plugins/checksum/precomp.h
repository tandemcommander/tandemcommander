// SPDX-FileCopyrightText: 2023 Open Salamander Authors
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#define WIN32_LEAN_AND_MEAN // exclude rarely-used stuff from Windows headers

#include <tchar.h>
#include <windows.h>
#include <CommDlg.h>
#include <cderr.h> // FNERR_* error codes from CommDlgExtendedError()
#include <crtdbg.h>
#include <ostream>
#include <commctrl.h>
#include <shlobj.h>
#include <stdio.h>
#include <limits.h>

#if defined(_DEBUG) && defined(_MSC_VER) // without passing file+line to 'new' operator, list of memory leaks shows only 'crtdbg.h(552)'
#define new new (_NORMAL_BLOCK, __FILE__, __LINE__)
#endif

#include "versinfo.rh2"

#include "spl_com.h"
#include "spl_crypt.h"
#include "spl_base.h"
#include "spl_file.h"
#include "spl_gen.h"
#include "spl_gui.h"
#include "spl_menu.h"
#include "spl_file.h"
#include "spl_vers.h"

#include "splunicode.h" // UTF-8 <-> UTF-16 helpers (plugin interface 104)
#include "../../common/salexactpath.h" // feature 545: names Windows reads as other ones

#include "dbg.h"
#include "arraylt.h"
#include "mhandles.h"
#include "winliblt.h"
#include "auxtools.h"

// feature 546: texts are UTF-8 and shown with the wide functions
#include "../../common/saltextu8.h"
#include "splloadstru8.h"

// feature 521: code-page Windows file calls are refused (included last, after every Windows header)
#include "../../common/salnocpcalls.h"

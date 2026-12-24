// SPDX-FileCopyrightText: 2023 Open Salamander Authors
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#define WIN32_LEAN_AND_MEAN // exclude rarely-used stuff from Windows headers

#include <windows.h>
#include <CommDlg.h>
#include <crtdbg.h>
#include <ostream>
#include <limits.h>
#include <stdio.h>
#include <commctrl.h>
#include <string>        // feature 309: the names written by an extraction
#include <unordered_set> // (before the Debug 'new' macro below - it breaks placement new)
#include <unordered_map> // feature 325: the hard links of a pass (saltarlink.h)
#include <map>           // feature 310: the hard-link groups of a cpio extraction
#include <vector>

#if defined(_DEBUG) && defined(_MSC_VER) // without passing file+line to 'new' operator, list of memory leaks shows only 'crtdbg.h(552)'
#define new new (_NORMAL_BLOCK, __FILE__, __LINE__)
#endif

#include "versinfo.rh2"

#include "spl_com.h"
#include "spl_base.h"
#include "spl_gen.h"
#include "spl_arc.h"
#include "spl_view.h"
#include "spl_menu.h"
#include "spl_vers.h"
#include "spl_file.h"
#include "splunicode.h"
#include "splnameread.h" // feature 522: which stored name bytes are kept as they are
#include "dbg.h"
#include "arraylt.h"

// feature 546: texts are UTF-8 and shown with the wide functions
#include "../../common/saltextu8.h"
#include "splloadstru8.h"

// feature 521: code-page Windows file calls are refused (included last, after every Windows header)
#include "../../common/salnocpcalls.h"

// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

//****************************************************************************
//
// gitclient - the Git Client plug-in of Tandem Commander (feature 449)
//
//****************************************************************************

#pragma once

#define WIN32_LEAN_AND_MEAN

#include <windows.h>
#include <CommDlg.h>
#include <ShellAPI.h>
#include <shlobj.h>
#include <shlwapi.h>
#ifdef _MSC_VER
#include <crtdbg.h>
#endif
#include <limits.h>
#include <process.h>
#include <commctrl.h>
#include <uxtheme.h>
#include <dwmapi.h>
#include <windowsx.h>
#include <ostream>
#include <stdio.h>
#include <time.h>

#include <string>
#include <vector>
#include <deque>
#include <map>
#include <set>
#include <mutex>
#include <memory>
#include <functional>
#include <algorithm>
#include <utility>
#include <atomic>
#include <cwctype>
#include <cstdlib>
#include <cwchar>
#include <cstdint>
#include <objidl.h>
#include <gdiplus.h>

#if defined(_DEBUG) && defined(_MSC_VER)
#define new new (_NORMAL_BLOCK, __FILE__, __LINE__)
#endif

// UTF-8 <-> UTF-16 helpers (plugin interface 104): every char* path crossing the
// Tandem Commander interface is UTF-8. Include before the spl_* headers.
#include "splunicode.h"

#include "versinfo.rh2"

#include "spl_com.h"
#include "spl_base.h"
#include "spl_gen.h"
#include "spl_menu.h"
#include "spl_vers.h"
#include "spl_gui.h"

#include "dbg.h"
#include "mhandles.h"
#include "arraylt.h"
#include "winliblt.h"
#include "auxtools.h"

#include "../../common/salnameorder.h"
#include "../../common/salgitparse.h"
#include "../../common/salgitrules.h"

#include "gitclient.h"
#include "gitclient.rh2"
#include "lang\lang.rh"

// feature 546: texts are UTF-8 and shown with the wide functions
#include "../../common/saltextu8.h"
#include "splloadstru8.h"

// feature 521: code-page Windows file calls are refused (included last, after every Windows header)
#include "../../common/salnocpcalls.h"

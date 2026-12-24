// SPDX-FileCopyrightText: 2023 Open Salamander Authors
// SPDX-License-Identifier: GPL-2.0-or-later
// CommentsTranslationProject: TRANSLATED

#pragma once

//#define WIN32_LEAN_AND_MEAN // exclude rarely-used stuff from Windows headers

#include <windows.h>
#include <tchar.h>
#include <commctrl.h>
#include <shlobj.h>
#include <crtdbg.h>
#include <limits.h>
#include <process.h>
#include <commctrl.h>
#include <ostream> // for version 2.5 beta 7 and newer
#include <stdio.h>
#include <time.h>

#if defined(_DEBUG) && defined(_MSC_VER) // without passing file+line to 'new' operator, list of memory leaks shows only 'crtdbg.h(552)'
#define new new (_NORMAL_BLOCK, __FILE__, __LINE__)
#endif

#include "versinfo.rh2"

#include "spl_com.h"
#include "spl_base.h"
#include "spl_gen.h"
#include "spl_fs.h"
#include "spl_menu.h"
#include "spl_gui.h"
#include "spl_vers.h"
#include "spl_zlib.h"

#include "splunicode.h" // interface 104: UTF-8 <-> UTF-16 helpers for W file APIs
#include "../../common/salwintext.h" // feature 465: window text read whole or terminated at a whole letter
#include "splfiledlg.h" // feature 104: Unicode file and folder pickers
#include "splloadstru8.h" // feature 134: resource texts as UTF-8 (LoadStrU8), texts of either encoding as UTF-8

#include "dbg.h"
#include "mhandles.h"
#include "arraylt.h"
#include "winliblt.h"
#include "auxtools.h"
#include "ftp.rh"
#include "ftp.rh2"
#include "lang\lang.rh"
#include "../../common/salpathfits.h" // feature 529: local paths in UTF-16 units against the long-path form
#include "../../common/salmaskname.h" // feature 529: whole-character prefixes by units (SalNamePrefixBytesU8)
#include "../../common/salvalidname.h" // feature 529: a valid local name, never shortened (SalMakeValidNameNoCutU8)
#include "ftputils.h"
#include "../../common/salpwdblob.h"   // feature 531: the stored forms of a password
#include "../../common/salftpsecret.h" // feature 116: the secret fields' limits (PASSWORD_MAX_SIZE)
#include "ftp.h"
#include "dialogs.h"
#include "ssl.h"
#include "sockets.h"
#include "ctrlcon.h"
#include "parser.h"
#include "operats.h"
#include "datacon.h"

// feature 546: texts are UTF-8 and shown with the wide functions
#include "../../common/saltextu8.h"

// feature 521: code-page Windows file calls are refused (included last, after every Windows header)
#include "../../common/salnocpcalls.h"

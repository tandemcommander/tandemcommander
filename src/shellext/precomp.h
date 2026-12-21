// SPDX-FileCopyrightText: 2023 Open Salamander Authors
// SPDX-License-Identifier: GPL-2.0-or-later

// ShellExt does not use precomp.h...
// ...except src/common/lstrfix.c, which includes "precomp.h" (found here through the include path)

// feature 521: code-page Windows file calls are refused (included last, after every Windows header)
#include "salnocpcalls.h"

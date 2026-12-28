// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

//*****************************************************************************
//
// saldllpath.h
//
// Feature 560: where a library may come from. A library of the program (a plug-in, a language
// file, a helper) is loaded by its full path, its own imports from its own folder and System32
// (SAL_DLL_LOAD_OWN); a library of Windows only from System32 (LOAD_LIBRARY_SEARCH_SYSTEM32).
// Never from the current folder or a folder of PATH: whoever can write there could put a library of
// theirs into the program. The program's folder is left out too (so not
// LOAD_LIBRARY_SEARCH_DEFAULT_DIRS): libraries of Windows load each other by bare name with the
// rules of the process, and a bcrypt.dll beside the program was taken - the portable edition is
// often unpacked into a folder with other downloads. The C++ runtime beside the program is
// already loaded when a plug-in needs it, so it is found.
//
//   SalDllPathIsFull     a path the loader never searches for: "X:\...", "\\server\..." (also \\?\)
//   SalDllPathNormalize  "/" -> "\" (LoadLibraryExW with search flags refuses "/")
//
// Header-only; saltests checks it (dll560_tests.inc).
//
//*****************************************************************************

#include <windows.h>

// the folders of the process (SetDefaultDllDirectories): System32, folders added by AddDllDirectory
#define SAL_DLL_DEFAULT_DIRS (LOAD_LIBRARY_SEARCH_SYSTEM32 | LOAD_LIBRARY_SEARCH_USER_DIRS)

// the flags for a library that is loaded by its full path
#define SAL_DLL_LOAD_OWN (LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | SAL_DLL_DEFAULT_DIRS)

inline BOOL SalDllPathIsFull(const WCHAR* path)
{
    if (path == NULL)
        return FALSE;
    if (path[0] == L'\\' && path[1] == L'\\')
        return path[2] != 0 && path[2] != L'\\';
    WCHAR letter = path[0] | 0x20;
    return letter >= L'a' && letter <= L'z' && path[1] == L':' && path[2] == L'\\' && path[3] != 0;
}

inline void SalDllPathNormalize(WCHAR* path)
{
    for (; path != NULL && *path != 0; path++)
        if (*path == L'/')
            *path = L'\\';
}

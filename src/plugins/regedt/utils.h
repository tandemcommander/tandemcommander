// SPDX-FileCopyrightText: 2023 Open Salamander Authors
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#ifndef QWORD
typedef unsigned __int64 QWORD;
typedef QWORD* LPQWORD;
#define LODWORD(qw) ((DWORD)qw)
#define HIDWORD(qw) ((DWORD)(qw >> 32))
#define MAKEQWORD(lo, hi) (((QWORD)hi << 32) + lo)
#endif

BOOL KeyPathAppend(WCHAR* path, WCHAR* more, int pathSize);
BOOL CutDirectory(WCHAR* path, WCHAR* cutDir = NULL, int size = 0);
WCHAR* DupStr(const WCHAR* str);
char* DupStrA(const WCHAR* str);
char* StrNCat(char* dest, const char* sour, int destSize);

inline DWORD WStrToStr(char* dest, int destSize, const WCHAR* sour, int sourLen)
{
    int ret = WideCharToMultiByte(CP_ACP, 0, sour, sourLen, dest, destSize, NULL, NULL);
    if (ret == 0 && destSize > 0)
        dest[destSize - 1] = 0;
    return ret;
}

inline DWORD WStrToStr(char* dest, int destSize, const WCHAR* sour)
{
    return WStrToStr(dest, destSize, sour, -1);
}

inline DWORD StrToWStr(WCHAR* dest, int destSize, const char* sour, int sourLen)
{
    int res = MultiByteToWideChar(CP_ACP, 0, sour, sourLen, dest, destSize);
    if (res == 0 && destSize > 0)
        dest[destSize - 1] = 0;
    return res;
}

inline DWORD StrToWStr(WCHAR* dest, int destSize, const char* sour)
{
    return StrToWStr(dest, destSize, sour, -1);
}

// UTF-8 <-> UTF-16 conversions for the Salamander interface: registry key and
// value names are natively Unicode and every name/path crossing the plugin
// interface is UTF-8 (interface 104). The WStrToStr/StrToWStr pair above stays
// on the ANSI code page and serves the plugin's own A dialogs and the LoadStr
// texts.
inline DWORD WStrToU8(char* dest, int destSize, const WCHAR* sour, int sourLen)
{
    int ret = WideCharToMultiByte(CP_UTF8, 0, sour, sourLen, dest, destSize, NULL, NULL);
    if (ret == 0 && destSize > 0)
        dest[destSize - 1] = 0;
    return ret;
}

inline DWORD WStrToU8(char* dest, int destSize, const WCHAR* sour)
{
    return WStrToU8(dest, destSize, sour, -1);
}

inline DWORD U8ToWStr(WCHAR* dest, int destSize, const char* sour, int sourLen)
{
    int res = MultiByteToWideChar(CP_UTF8, 0, sour, sourLen, dest, destSize);
    if (res == 0 && destSize > 0)
        dest[destSize - 1] = 0;
    return res;
}

inline DWORD U8ToWStr(WCHAR* dest, int destSize, const char* sour)
{
    return U8ToWStr(dest, destSize, sour, -1);
}

void RemoveTrailingSlashes(char* path);
void RemoveTrailingSlashes(LPWSTR path);

BOOL RegOperationError(int lastError, int error, int title, int keyRoot, LPWSTR keyName,
                       LPBOOL skip, LPBOOL skipAllErrors);

void LoadHistory(HKEY regKey, const char* keyPattern, LPWSTR* history,
                 LPWSTR buffer, int bufferSize, CSalamanderRegistryAbstract* registry);
void SaveHistory(HKEY regKey, const char* keyPattern, LPWSTR* history,
                 CSalamanderRegistryAbstract* registry);

BOOL TestForCancel();

BOOL DuplicateChar(WCHAR dup, LPWSTR buffer, int bufferSize);
LPWSTR UnDuplicateChar(WCHAR dup, LPWSTR buffer);

BOOL ParseFullPath(WCHAR* path, WCHAR*& keyName, int& keyRoot);

// feature 191: 'hexSize' is the size of 'hex'; a pattern that does not fit gives len -1 (never cut)
void ConvertHexToString(LPWSTR text, char* hex, int hexSize, int& len);
// feature 191: 'len' (when not NULL) receives the number of bytes the pattern makes
BOOL ValidateHexString(LPWSTR text, int* len = NULL);

// ****************************************************************************

class CBuffer
{
public:
    CBuffer()
    {
        Buffer = NULL;
        Allocated = 0;
    }
    ~CBuffer() { Release(); }
    BOOL Reserve(int size);
    void Release()
    {
        if (Buffer)
            free(Buffer);
        Buffer = NULL;
        Allocated = 0;
    }
    int GetSize() { return Allocated; }

protected:
    void* Buffer;
    int Allocated;
};

template <class DATA_TYPE>
class TBuffer : public CBuffer
{
public:
    BOOL Reserve(int size) { return CBuffer::Reserve(size * sizeof(DATA_TYPE)); }
    DATA_TYPE* Get() { return (DATA_TYPE*)Buffer; }
};

// ****************************************************************************

// feature 527: a file or folder of the dialogs is as long as Windows takes it there: MAX_PATH UTF-16
// units, i.e. up to three bytes each in UTF-8
#define REGEDT_PATH_U8 (3 * MAX_PATH)

// 'title', 'filter' and 'buffer' (REGEDT_PATH_U8 bytes, in and out) are UTF-8
BOOL AskForFileName(HWND parent, const char* title, const char* filter,
                    char* buffer, BOOL save = FALSE);

// the edit field 'id' takes at most MAX_PATH - 1 units (EditLine sets the size of its buffer in bytes)
void LimitPathField(HWND dialog, int id);

BOOL RemoveFSNameFromPath(LPWSTR path);

BOOL DecStringToNumber(char* string, QWORD& qw);
BOOL HexStringToNumber(char* string, QWORD& qw);

char* ReplaceUnsafeCharacters(char* string);

// feature 474: the Windows policy DisableRegistryTools (src/common/salregtoolspolicy.h) - read at
// every entry into the registry, from the user's and the machine's policy key
BOOL RegistryToolsBlocked();
// TRUE = blocked: the message has been shown (owner 'parent', (HWND)-1 = the main window); the
// caller then does nothing with the registry
BOOL RefuseIfRegistryToolsBlocked(HWND parent);

//LPDLGTEMPLATE LoadDlgTemplate(int id, DWORD &size);
//LPDLGTEMPLATE ReplaceDlgTemplateFont(LPDLGTEMPLATE dlgTemplate, DWORD &size, LPCWSTR newFont);

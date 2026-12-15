// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

//*****************************************************************************
//
// salipcobj.h
//
// Feature 495: the session objects the copies share - the process list
// (memory, mutex, two events: Tasks dialog, "only one instance", Break) and
// the copy-hook memory (mutex, memory, paste event of the Explorer shell
// extension) - were created with an Everyone GENERIC_ALL descriptor and no
// label, and every reader trusted the item count and the mapped size. Any
// program of the session (a lower integrity level, another account started
// with Run as) could break, end, re-path or freeze a copy, or crash every new
// start with an impossible count.
//
// Now every such object belongs to one class: the user's account at one
// integrity level. Its name carries both ("<base>_<SID>_<RID hex>"), its
// descriptor grants only the user and SYSTEM, and a mandatory label at the
// creator's level refuses writes, reads and waits from below. An object found
// existing is used only when its owner is the user (or the token's default
// owner) and its label is not below the copy's level; a view must hold the
// whole structure; a count is bounded before use.
//
// This header holds the pure rules; the kernel calls are in salamdr6.cpp
// (SalIpc*), tasklist.cpp, salshlib.cpp and the shell extension (C - so this
// header is C-compatible). Contract: specs/495-session-ipc-trust/contracts/
// session-ipc.md. Covered by saltests (ipcobj495_tests.inc).
//
//*****************************************************************************

#include <windows.h>

// longest scoped name (wide characters with the terminator); a SID is at most ~190 characters
#define SAL_IPC_NAME_MAX 400
// longest descriptor text (wide characters with the terminator)
#define SAL_IPC_SDDL_MAX 400
// the bound of every wait on the copy-hook mutex (the process list's own bound, TASKLIST_TODO_TIMEOUT)
#define SAL_IPC_LOCK_MS 5000

// a part of a name: non-empty, printable ASCII without a backslash (a backslash would leave the
// session's namespace)
static __inline BOOL SalIpcNamePartOk(const char* s)
{
    if (s == NULL || *s == 0)
        return FALSE;
    for (; *s != 0; s++)
    {
        unsigned char c = (unsigned char)*s;
        if (c < 0x21 || c > 0x7E || c == '\\')
            return FALSE;
    }
    return TRUE;
}

// a SID's text form: "S-" followed by digits and dashes only (so it cannot change a descriptor's text)
static __inline BOOL SalIpcSidTextOk(const char* s)
{
    if (s == NULL || s[0] != 'S' || s[1] != '-' || s[2] == 0)
        return FALSE;
    for (s += 2; *s != 0; s++)
    {
        if ((*s < '0' || *s > '9') && *s != '-')
            return FALSE;
    }
    return TRUE;
}

// appends the ASCII 's' to 'buf' at '*n'; FALSE when it does not fit (the terminator included)
static __inline BOOL SalIpcAppendW(WCHAR* buf, int size, int* n, const char* s)
{
    for (; *s != 0; s++)
    {
        if (*n + 1 >= size)
            return FALSE;
        buf[(*n)++] = (WCHAR)(unsigned char)*s;
    }
    buf[*n] = 0;
    return TRUE;
}

// "<base>_<sid>_<rid as uppercase hex>" into 'buf'; FALSE and an empty buffer when a part is
// empty or not allowed (SalIpcNamePartOk, SalIpcSidTextOk) or the name does not fit - a name is never cut
static __inline BOOL SalIpcScopedNameW(WCHAR* buf, int size, const char* base, const char* sid, DWORD rid)
{
    char ridText[12];
    int n = 0;
    int i = 0;
    DWORD v = rid;
    char tmp[12];
    if (buf == NULL || size <= 0)
        return FALSE;
    buf[0] = 0;
    if (!SalIpcNamePartOk(base) || !SalIpcSidTextOk(sid))
        return FALSE;
    do
    {
        DWORD d = v & 0xF;
        tmp[i++] = (char)(d < 10 ? '0' + d : 'A' + d - 10);
        v >>= 4;
    } while (v != 0);
    for (n = 0; n < i; n++)
        ridText[n] = tmp[i - 1 - n];
    ridText[i] = 0;
    n = 0;
    if (!SalIpcAppendW(buf, size, &n, base) || !SalIpcAppendW(buf, size, &n, "_") ||
        !SalIpcAppendW(buf, size, &n, sid) || !SalIpcAppendW(buf, size, &n, "_") ||
        !SalIpcAppendW(buf, size, &n, ridText))
    {
        buf[0] = 0;
        return FALSE;
    }
    return TRUE;
}

// the descriptor "D:P(A;;GA;;;<sid>)(A;;GA;;;SY)S:(ML;;NWNRNX;;;S-1-16-<rid decimal>)"; FALSE and
// an empty buffer when the SID text is not one (SalIpcSidTextOk) or the text does not fit
static __inline BOOL SalIpcSddlW(WCHAR* buf, int size, const char* sid, DWORD rid)
{
    char ridText[12];
    char tmp[12];
    int i = 0;
    int n = 0;
    DWORD v = rid;
    if (buf == NULL || size <= 0)
        return FALSE;
    buf[0] = 0;
    if (!SalIpcSidTextOk(sid))
        return FALSE;
    do
    {
        tmp[i++] = (char)('0' + v % 10);
        v /= 10;
    } while (v != 0);
    for (n = 0; n < i; n++)
        ridText[n] = tmp[i - 1 - n];
    ridText[i] = 0;
    n = 0;
    if (!SalIpcAppendW(buf, size, &n, "D:P(A;;GA;;;") || !SalIpcAppendW(buf, size, &n, sid) ||
        !SalIpcAppendW(buf, size, &n, ")(A;;GA;;;SY)S:(ML;;NWNRNX;;;S-1-16-") ||
        !SalIpcAppendW(buf, size, &n, ridText) || !SalIpcAppendW(buf, size, &n, ")"))
    {
        buf[0] = 0;
        return FALSE;
    }
    return TRUE;
}

// an item count read from shared memory, bounded to the capacity
static __inline DWORD SalIpcClampCount(DWORD count, DWORD capacity)
{
    return count > capacity ? capacity : count;
}

// the mapped region (VirtualQuery's RegionSize from the view's base) holds the whole structure
static __inline BOOL SalIpcViewHolds(SIZE_T regionSize, SIZE_T structSize)
{
    return structSize > 0 && regionSize >= structSize;
}

// an object found existing may be used: its owner is the token's user or the token's default
// owner (an elevated administrator's objects are owned by Administrators), and its mandatory label
// is not below the copy's level (an object without a label counts as Medium, Windows' default)
static __inline BOOL SalIpcObjectTrusted(BOOL ownerIsUser, BOOL ownerIsDefaultOwner, BOOL hasLabel,
                                         DWORD labelRid, DWORD ownRid)
{
    DWORD rid = hasLabel ? labelRid : 0x2000 /* SECURITY_MANDATORY_MEDIUM_RID */;
    if (!ownerIsUser && !ownerIsDefaultOwner)
        return FALSE;
    return rid >= ownRid;
}

// a text field of a shared structure ends inside the field
static __inline void SalIpcForceNul(char* field, size_t size)
{
    if (field != NULL && size > 0)
        field[size - 1] = 0;
}

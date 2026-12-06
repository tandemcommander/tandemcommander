// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

//*****************************************************************************
//
// salsyncrootcache.h
//
// Feature 454 test phase (G1 D5): the icon reader asks once per cycle whether the panel's folder
// lies in a cloud-files sync root (feature 059, the "sync pending" badge fallback). The answer comes
// from CfGetSyncRootInfoByPath, and that call - like CfGetSyncRootInfoByHandle - leaves one kernel
// handle open in the process per call (measured on Windows 11 26300: +200 handles over 200 calls,
// for a folder outside a sync root, 0x80070186, and on a volume without the filter, 0x80070001).
// A tree watches its whole subtree and refreshes often: a 25-minute soak grew the process by
// 25,350 handles. The answer for a folder is therefore remembered by each reader thread: "a sync
// root" for a minute, "no sync root" - the common answer - for ten (review 23); a sync root
// registered meanwhile gets its badge fallback at most ten minutes late.
//
// Header-only and pure (no I/O): the saltests check it.
//

#include <wchar.h>

#define SAL_SYNCROOT_CACHE_TTL 60000     // ms the answer "a sync root" stays valid
#define SAL_SYNCROOT_CACHE_TTL_NO 600000 // ms the answer "no sync root" stays valid
#define SAL_SYNCROOT_CACHE_SIZE 8        // folders remembered (both panels' roots, a few changes)
#define SAL_SYNCROOT_CACHE_PATH 280      // WCHARs of a remembered folder (the reader's is MAX_PATH + 10)

struct CSalSyncRootCache
{
    struct CEntry
    {
        // exactly as asked (another spelling only costs one more query); a fixed buffer, not a heap
        // string - a reader thread ended by TerminateThread never runs a thread_local's destructor, and
        // the Debug leak report at exit would list its blocks (review 24)
        wchar_t Path[SAL_SYNCROOT_CACHE_PATH] = {};
        BOOL Result = FALSE;
        DWORD Tick = 0;
        BOOL Used = FALSE;
    };
    CEntry Items[SAL_SYNCROOT_CACHE_SIZE];
    int Next = 0; // the entry a new folder replaces (round robin)

    // TRUE = a fresh answer for 'path' is remembered (in '*result'); the tick difference is unsigned,
    // so a GetTickCount wrap-around does not keep an answer forever
    BOOL Lookup(const wchar_t* path, DWORD now, BOOL* result) const
    {
        for (int i = 0; i < SAL_SYNCROOT_CACHE_SIZE; i++)
        {
            const CEntry& e = Items[i];
            DWORD ttl = e.Result ? SAL_SYNCROOT_CACHE_TTL : SAL_SYNCROOT_CACHE_TTL_NO;
            if (e.Used && (DWORD)(now - e.Tick) < ttl && wcscmp(e.Path, path) == 0)
            {
                *result = e.Result;
                return TRUE;
            }
        }
        return FALSE;
    }

    // remembers the answer for 'path': its own entry is renewed, else the next one is replaced; a
    // folder longer than the buffer is not remembered (asked each time)
    void Store(const wchar_t* path, DWORD now, BOOL result)
    {
        if (wcslen(path) >= SAL_SYNCROOT_CACHE_PATH)
            return;
        int slot = -1;
        for (int i = 0; i < SAL_SYNCROOT_CACHE_SIZE && slot < 0; i++)
            if (Items[i].Used && wcscmp(Items[i].Path, path) == 0)
                slot = i;
        if (slot < 0)
        {
            slot = Next;
            Next = (Next + 1) % SAL_SYNCROOT_CACHE_SIZE;
        }
        CEntry& e = Items[slot];
        wcscpy_s(e.Path, path);
        e.Result = result;
        e.Tick = now;
        e.Used = TRUE;
    }
};

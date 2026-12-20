// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#include <new.h>

// feature 514: the stack the threads of the scan and of the window get at once, when they are created
// (CreateThread commits it). A stack that grows while the memory is used up ends the program with a stack
// overflow - also inside the handling of the std::bad_alloc that reports it. The folders nest at most
// 390 levels (the scan's path buffer), a level of the scan takes 2.5 KB in a Release build: 1 MB + a reserve.
#define DISKMAP_STACK_COMMIT (1536 * 1024)

// feature 514: the core installs a handler of failed memory requests for the whole process
// (src/common/allochan.cpp): 'new' and 'malloc' of a plug-in open its box "Insufficient memory...
// Abort / Retry / Ignore" before they fail. The Disk Map says by itself that the memory ran out, and
// the box must not open there: the layout runs inside WM_SIZE with the map half built (a loop of
// the window's thread, feature 143) and the box has no memory for itself either - the program ended
// in it. Within a CNoMemoryScope a failed request of the thread fails at once; all other
// requests go to the previous handler.
class CNoMemoryScope
{
public:
    CNoMemoryScope() { ++Depth; }
    ~CNoMemoryScope() { --Depth; }
    CNoMemoryScope(const CNoMemoryScope&) = delete;
    CNoMemoryScope& operator=(const CNoMemoryScope&) = delete;

    // when the plug-in is loaded and unloaded
    static void Install()
    {
        Previous = _query_new_handler();
        _set_new_handler(Handler);
    }
    static void Remove()
    {
        // at the program's end the core has already removed its own; a handler set after this one (none in
        // the tree) would keep calling into the unloaded plug-in
        if (_query_new_handler() == Handler)
            _set_new_handler(Previous);
    }

private:
    static int __cdecl Handler(size_t size)
    {
        if (Depth > 0)
            return 0; // 'malloc' returns NULL, 'new' throws std::bad_alloc
        return Previous != NULL ? Previous(size) : 0;
    }

    static inline constinit thread_local int Depth = 0;
    static inline _PNH Previous = NULL;
};

// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

//*****************************************************************************
//
// salpathbuf.h (feature 525)
//
// Heap storage for a path some function fills. The core keeps no path in a
// MAX_PATH array (a limit of 259 bytes Windows does not have) and no buffer of
// SAL_MAX_PATH_UTF8 bytes on the stack (98 KB in nested calls end the program);
// tools/check_path_buffers.py refuses both at every build.
//
// Which type:
//   CSalMaxPathBuffer (spl_base.h)   one path of any length Windows opens
//   CSalHeapArray<T, N>              another element type or a size with a reserve
//                                    (SAL_MAX_PATH_UTF8 + 4 for a mask, WCHAR)
//   CSalPathBuf / CSalHeapString     a path that is built or copied (exact size)
//
// Every one of them can be empty-handed when memory is low: the caller checks
// for NULL before the first use and ends as for its other errors. sizeof() of
// such an object is the size of a pointer - use Size(). Both rules are checked
// by tools/check_path_buffers.py.
//

#include <stdlib.h>

// 'Count' elements of T on the heap, the first one zero (an empty string);
// Get() is NULL when memory is low. Not copyable.
template <class T, size_t Count>
class CSalHeapArray
{
public:
    CSalHeapArray()
    {
        Buffer = (T*)malloc(Count * sizeof(T));
        if (Buffer != NULL)
            Buffer[0] = 0;
    }
    ~CSalHeapArray() { free(Buffer); }

    operator T*() { return Buffer; }
    T* Get() { return Buffer; }
    static constexpr int Size() { return (int)Count; } // in elements

private:
    T* Buffer;
    CSalHeapArray(const CSalHeapArray&) = delete;
    CSalHeapArray& operator=(const CSalHeapArray&) = delete;
};

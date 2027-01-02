// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

//*****************************************************************************
//
// salkeepawake.h
//
// Feature 579: while an operation works, the computer does not fall asleep by itself. The screen may go off, and a sleep or a shutdown of the user is
// not prevented. Header-only; checked by saltests.
//
//*****************************************************************************

#include <windows.h>

// The rule of the progress dialog: awake only while its worker works. 'suspended': paused, in the queue, or the menu of the Pause button or the
// question of Cancel is open. 'asks': a window of the worker waits for the user. After Cancel only the last step of the worker is left; on a server
// that does not answer it can take minutes.
inline bool SalOperationKeepsAwake(bool hasWorker, bool suspended, bool asks, bool cancelled)
{
    return hasWorker && !suspended && !asks && !cancelled;
}

// A request to Windows of its own for every object. It belongs to the process, not to a thread, and ends with the object, or with the process.
class CSalKeepAwake
{
public:
    CSalKeepAwake() = default;
    CSalKeepAwake(const CSalKeepAwake&) = delete;
    CSalKeepAwake& operator=(const CSalKeepAwake&) = delete;
    ~CSalKeepAwake() { Off(); }

    // 'reason' is shown to an administrator who asks Windows what keeps it awake (powercfg /requests). FALSE: Windows refused (GetLastError), no error
    // of the operation; the next call tries it again
    BOOL On(const WCHAR* reason)
    {
        if (Request != NULL)
            return TRUE;
        REASON_CONTEXT context = {};
        context.Version = POWER_REQUEST_CONTEXT_VERSION;
        context.Flags = POWER_REQUEST_CONTEXT_SIMPLE_STRING;
        context.Reason.SimpleReasonString = const_cast<WCHAR*>(reason);
        const HANDLE request = PowerCreateRequest(&context);
        if (request == NULL || request == INVALID_HANDLE_VALUE)
            return FALSE;
        if (!PowerSetRequest(request, PowerRequestSystemRequired))
        {
            const DWORD err = GetLastError();
            CloseHandle(request);
            SetLastError(err);
            return FALSE;
        }
        Request = request;
        return TRUE;
    }
    void Off()
    {
        if (Request == NULL)
            return;
        PowerClearRequest(Request, PowerRequestSystemRequired);
        CloseHandle(Request); // the request ends with its handle at the latest
        Request = NULL;
    }
    bool IsOn() const { return Request != NULL; }

private:
    HANDLE Request = NULL;
};

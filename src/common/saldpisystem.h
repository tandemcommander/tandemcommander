// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

//*****************************************************************************
//
// saldpisystem.h
//
// Header-only (plug-ins include it): the calling thread is system DPI aware for the life of the object
// (feature 536).
//
// A plug-in's own window thread is system aware, the program's main thread is per-monitor aware. A place
// read on the main thread for a window such a thread will create must be read in this scope, otherwise the
// window opens elsewhere, or in another size, on a monitor whose scaling differs from the system's.
//
//*****************************************************************************

class CSalSystemDpiScope
{
public:
    CSalSystemDpiScope()
    {
        SetContext = (FSetContext)(void*)GetProcAddress(GetModuleHandleW(L"user32.dll"), "SetThreadDpiAwarenessContext");
        Old = SetContext != NULL ? SetContext((HANDLE)(INT_PTR)-2 /* DPI_AWARENESS_CONTEXT_SYSTEM_AWARE */) : NULL;
    }
    ~CSalSystemDpiScope()
    {
        if (Old != NULL)
            SetContext(Old);
    }

private:
    CSalSystemDpiScope(const CSalSystemDpiScope&);
    CSalSystemDpiScope& operator=(const CSalSystemDpiScope&);

    typedef HANDLE(WINAPI* FSetContext)(HANDLE);
    FSetContext SetContext;
    HANDLE Old;
};

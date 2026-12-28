// SPDX-FileCopyrightText: 2023 Open Salamander Authors
// SPDX-License-Identifier: GPL-2.0-or-later

/*
	Windows Portable Devices Plugin for Open Salamander
	
	Copyright (c) 2015 Milan Kase <manison@manison.cz>
	Copyright (c) 2015 Open Salamander Authors
	
	wpdplug.cpp
	Salamander plugin interface.
*/

#include "precomp.h"
#include "wpdplug.h"
#include "wpdplugfs.h"
#include "wpdview.h"
#include "globals.h"
#include "notifier.h"
#include "wpddeviceicons.h"
#include "device.h"
#include "lang/lang.rh"
#include "wpd.rh"

const TCHAR CWpdPluginInterface::c_szEnglishName[] = TEXT("Portable Devices");

CWpdNotifier* g_pNotifier;
extern CWpdDeviceIcons g_oDeviceIcons;
extern CWpdDeviceList g_oDeviceList;

DWORD WINAPI CWpdPluginInterface::GetSupportedFunctions() const
{
    return ////FUNCTION_CONFIGURATION |
        ////FUNCTION_LOADSAVECONFIGURATION |
        FUNCTION_FILESYSTEM;
}

void WINAPI CWpdPluginInterface::GetPluginEnglishName(CFxString& name) const
{
    name = c_szEnglishName;
}

void WINAPI CWpdPluginInterface::Connect(HWND parent, CSalamanderConnectAbstract* salamander)
{
    __super::Connect(parent, salamander);

    g_oDeviceIcons.Initialize();

    g_pNotifier = new CWpdNotifier();
}

BOOL WINAPI CWpdPluginInterface::Release(HWND parent, BOOL force)
{
    BOOL res = __super::Release(parent, force);

    if (res)
    {
        // feature 562: no more work for the threads that talk to the devices; one that waits for its
        // driver keeps this module loaded and touches nothing of the program
        bool ended = WpdStopLanes();
        WpdReleaseCopies(CWpdFS::GetAssignedName());

        delete g_pNotifier;
        g_pNotifier = nullptr;

        g_oDeviceIcons.Destroy();
        g_oDeviceList.SetForceUpdate(); // (the module can stay loaded and be used again)

        if (!ended) // the destructors of this module then run when the program's own objects are gone (measured: 0xC0000005)
            SalamanderDebug = nullptr;
    }

    return res;
}

CFxPluginInterfaceForFS* WINAPI CWpdPluginInterface::CreateInterfaceForFS()
{
    return new CWpdPluginInterfaceForFS(*this);
}

bool WINAPI CWpdPluginInterface::NeedsWinLib() const
{
    // No need for Salamander's WinLib, we rather use ATL/WTL combo.
    return false;
}

// SPDX-FileCopyrightText: 2023 Open Salamander Authors
// SPDX-License-Identifier: GPL-2.0-or-later

/*
	Windows Portable Devices Plugin for Open Salamander
	
	Copyright (c) 2015 Milan Kase <manison@manison.cz>
	Copyright (c) 2015 Open Salamander Authors
	
	wpdfs.cpp
	Salamander file system.
*/

#include "precomp.h"
#include "fxfs.h"
#include "wpdfs.h"
#include "wpdfsdevicelevel.h"
#include "wpdfscontentlevel.h"
#include "device.h"
#include "config.h"
#include "wpdops.h" // feature 433
#include "lang/lang.rh"
#include "../../common/salwpdrules.h" // feature 433

////////////////////////////////////////////////////////////////////////////////
// CWpdFS

extern CWpdDeviceList g_oDeviceList;

PCSTR CWpdFS::SUGGESTED_NAME = SuggestedFSName;

CWpdFS::CWpdFS(CFxPluginInterfaceForFS& owner)
    : TFxPluginFSInterface(owner)
{
}

HRESULT WINAPI CWpdFS::GetChildEnumerator(
    _Out_ CFxItemEnumerator*& enumerator,
    CFxItem* parentItem,
    int level,
    bool forceRefresh)
{
    HRESULT hr;

    if (forceRefresh)
    {
        g_oDeviceList.SetForceUpdate();
    }

    if (level == 0)
    {
        auto* deviceEnumerator = new CWpdDeviceEnumerator();
        hr = deviceEnumerator->Initialize();
        if (SUCCEEDED(hr))
        {
            enumerator = deviceEnumerator;
        }
        else
        {
            deviceEnumerator->Release();
        }
    }
    else
    {
        CWpdDevice* device;
        PCWSTR parentObjectId;

        if (static_cast<CWpdItem*>(parentItem)->IsDevice())
        {
            auto* deviceItem = static_cast<CWpdDeviceItem*>(parentItem);
            device = deviceItem->GetDeviceNoAddRef();
            parentObjectId = WPD_DEVICE_OBJECT_ID;
        }
        else
        {
            auto* contentItem = static_cast<CWpdBaseContentItem*>(parentItem);
            device = contentItem->GetDeviceNoAddRef();
            parentObjectId = contentItem->GetObjectId();
        }

        CWpdBaseContentEnumerator* contentEnumerator;
        if (level == 1)
        {
            contentEnumerator = new CWpdStorageEnumerator();
        }
        else
        {
            contentEnumerator = new CWpdContentEnumerator();
        }

        hr = contentEnumerator->Initialize(device, parentObjectId);
        if (SUCCEEDED(hr))
        {
            enumerator = contentEnumerator;
        }
        else
        {
            contentEnumerator->Release();
        }
    }

    return hr;
}

CFxPluginDataInterface* WINAPI CWpdFS::CreatePluginData(CFxItemEnumerator* enumerator)
{
    // Redirect the call to the enumerator, since the enumerator knows what
    // data it needs.
    auto wpdEnum = static_cast<CWpdEnumerator*>(enumerator);
    return wpdEnum->CreatePluginData(*this);
}

////////////////////////////////////////////////////////////////////////////////
// feature 433: the file operations (wpdops.cpp does the work)

static bool IsWindowsPathU8(const char* p)
{
    return p != nullptr && ((p[0] != 0 && p[1] == ':') || (p[0] == '\\' && p[1] == '\\'));
}

std::string WINAPI CWpdFS::DisplayDir() const
{
    std::string d = GetAssignedName();
    d += ":";
    d += HasCurrentPath() ? GetCurrentPath().GetString() : "\\";
    return d;
}

bool WINAPI CWpdFS::ResolveCurrentFolder(HWND parent, CWpdDevice** device, std::wstring& folderId)
{
    *device = nullptr;
    std::vector<std::string> comps;
    if (!HasCurrentPath() ||
        SalWpdParseTarget(DisplayDir().c_str(), GetAssignedName(), comps) != swtpOk ||
        WpdResolveFolder(comps, device, folderId) != S_OK)
    {
        WpdMessage(parent, WpdText(IDS_ERRNOTCONTENT));
        return false;
    }
    return true;
}

BOOL WINAPI CWpdFS::CopyOrMoveFromFS(BOOL copy, int mode, const char* fsName, HWND parent, int panel,
                                     int selectedFiles, int selectedDirs, char* targetPath,
                                     BOOL& operationMask, BOOL& cancelOrHandlePath, HWND dropTarget)
{
    return CopyOrMoveFromFSEx(copy, mode, fsName, parent, panel, selectedFiles, selectedDirs, targetPath,
                              2 * MAX_PATH, operationMask, cancelOrHandlePath, dropTarget);
}

BOOL WINAPI CWpdFS::CopyOrMoveFromFSEx(BOOL copy, int mode, const char* fsName, HWND parent, int panel,
                                       int selectedFiles, int selectedDirs, char* targetPath, int targetPathSize,
                                       BOOL& operationMask, BOOL& cancelOrHandlePath, HWND dropTarget)
{
    UNREFERENCED_PARAMETER(targetPathSize); // 'targetPath' is only read and emptied (feature 528)
    UNREFERENCED_PARAMETER(fsName);
    UNREFERENCED_PARAMETER(dropTarget);
    operationMask = FALSE; // a target is a folder; no rename masks
    cancelOrHandlePath = FALSE;
    if (mode == 1) // the standard dialog with the core's proposal (the other panel's disk path)
    {
        std::vector<CWpdSelItem> items; // a device or a storage is refused before the dialog
        if (!WpdCollectPanelItems(parent, panel, selectedFiles, selectedDirs, items))
        {
            cancelOrHandlePath = TRUE;
            return TRUE;
        }
        if (targetPath[0] != 0)
            SalamanderGeneral->SetUserWorkedOnPanelPath(PANEL_TARGET);
        return FALSE;
    }
    if (mode == 2) // the core parses the typed path (a disk path; a missing folder is offered to be created)
    {
        cancelOrHandlePath = TRUE;
        return FALSE;
    }
    if (mode == 4) // the path was wrong (already said): the dialog again
        return FALSE;
    // mode 3 ("dir\0mask\0", no mask allowed) or 5 (a drop)
    if (!IsWindowsPathU8(targetPath))
    {
        WpdMessage(parent, WpdText(IDS_ERRONLYDISK));
        cancelOrHandlePath = TRUE;
        return TRUE;
    }
    std::vector<CWpdSelItem> items;
    if (!WpdCollectPanelItems(parent, panel, selectedFiles, selectedDirs, items))
    {
        cancelOrHandlePath = TRUE;
        return TRUE;
    }
    std::string dir = targetPath; // the first of the two strings
    bool ok = WpdDownload(parent, items, DisplayDir(), dir.c_str(), !copy);
    SalamanderGeneral->PostChangeOnPathNotification(dir.c_str(), TRUE);
    if (!copy)
        SalamanderGeneral->PostRefreshPanelFS(this, FALSE);
    targetPath[0] = 0; // the focus stays
    cancelOrHandlePath = ok ? FALSE : TRUE;
    return TRUE;
}

BOOL WINAPI CWpdFS::CopyOrMoveFromDiskToFS(BOOL copy, int mode, const char* fsName, HWND parent,
                                           const char* sourcePath, SalEnumSelection2 next, void* nextParam,
                                           int sourceFiles, int sourceDirs, char* targetPath,
                                           BOOL* invalidPathOrCancel)
{
    return CopyOrMoveFromDiskToFSEx(copy, mode, fsName, parent, sourcePath, next, nextParam, sourceFiles,
                                    sourceDirs, targetPath, 2 * MAX_PATH, invalidPathOrCancel);
}

BOOL WINAPI CWpdFS::CopyOrMoveFromDiskToFSEx(BOOL copy, int mode, const char* fsName, HWND parent,
                                             const char* sourcePath, SalEnumSelection2 next, void* nextParam,
                                             int sourceFiles, int sourceDirs, char* targetPath, int targetPathSize,
                                             BOOL* invalidPathOrCancel)
{
    UNREFERENCED_PARAMETER(sourceFiles);
    UNREFERENCED_PARAMETER(sourceDirs);
    if (invalidPathOrCancel != nullptr)
        *invalidPathOrCancel = FALSE;
    if (mode == 1) // the target proposed in the Copy dialog: this panel's path
    {
        if (!HasCurrentPath())
            return FALSE;
        std::string p = std::string(fsName) + ":" + GetCurrentPath().GetString();
        if (p.size() >= (size_t)targetPathSize) // never offered cut
        {
            targetPath[0] = 0;
            return FALSE;
        }
        memcpy(targetPath, p.c_str(), p.size() + 1);
        return TRUE;
    }
    std::vector<std::string> comps;
    switch (SalWpdParseTarget(targetPath, GetAssignedName(), comps))
    {
    case swtpNotOurs:
        return FALSE; // another file system takes it
    case swtpBadMask:
        WpdMessage(parent, WpdFormat(IDS_ERRTARGETMASK, FxPathForMessage(targetPath).GetString()));
        if (invalidPathOrCancel != nullptr)
            *invalidPathOrCancel = TRUE;
        return FALSE;
    case swtpBadPath:
        WpdMessage(parent, WpdFormat(IDS_ERRTARGET, FxPathForMessage(targetPath).GetString()));
        if (invalidPathOrCancel != nullptr)
            *invalidPathOrCancel = TRUE;
        return FALSE;
    default:
        break;
    }
    CWpdDevice* device = nullptr;
    std::wstring folderId;
    if (WpdResolveFolder(comps, &device, folderId) != S_OK)
    {
        WpdMessage(parent, WpdFormat(IDS_ERRTARGET, FxPathForMessage(targetPath).GetString()));
        if (invalidPathOrCancel != nullptr)
            *invalidPathOrCancel = TRUE;
        return FALSE;
    }
    std::string disp = std::string(GetAssignedName()) + ":";
    for (const std::string& c : comps)
        disp += "\\" + c;
    bool ok = WpdUpload(parent, device, folderId, disp, sourcePath, next, nextParam, !copy);
    device->Release();
    SalamanderGeneral->PostRefreshPanelFS(this, FALSE);
    if (!copy)
        SalamanderGeneral->PostChangeOnPathNotification(sourcePath, TRUE);
    if (!ok && invalidPathOrCancel != nullptr)
        *invalidPathOrCancel = TRUE;
    return TRUE;
}

BOOL WINAPI CWpdFS::Delete(const char* fsName, int mode, HWND parent, int panel, int selectedFiles,
                           int selectedDirs, BOOL& cancelOrError)
{
    UNREFERENCED_PARAMETER(fsName);
    cancelOrError = FALSE;
    std::vector<CWpdSelItem> items; // a device or a storage is refused before the core's question
    if (!WpdCollectPanelItems(parent, panel, selectedFiles, selectedDirs, items))
    {
        cancelOrError = TRUE;
        return TRUE;
    }
    if (mode == 1)
        return FALSE; // the core's standard question
    bool ok = WpdDelete(parent, items, DisplayDir());
    SalamanderGeneral->PostRefreshPanelFS(this, FALSE);
    cancelOrError = ok ? FALSE : TRUE;
    return TRUE;
}

BOOL WINAPI CWpdFS::CreateDir(const char* fsName, int mode, HWND parent, char* newName, BOOL& cancel)
{
    return CreateDirEx(fsName, mode, parent, newName, 2 * MAX_PATH, cancel);
}

BOOL WINAPI CWpdFS::CreateDirEx(const char* fsName, int mode, HWND parent, char* newName, int newNameSize, BOOL& cancel)
{
    UNREFERENCED_PARAMETER(newNameSize); // 'newName' is only read (feature 528)
    UNREFERENCED_PARAMETER(fsName);
    cancel = FALSE;
    CWpdDevice* device = nullptr;
    std::wstring folderId;
    if (!ResolveCurrentFolder(parent, &device, folderId)) // the device list or a device: refused before the dialog
    {
        cancel = TRUE;
        return FALSE;
    }
    if (mode == 1)
    {
        device->Release();
        return FALSE; // the standard dialog
    }
    bool ok = WpdCreateFolder(parent, device, folderId, newName, DisplayDir());
    device->Release();
    if (!ok)
        return FALSE; // the dialog again with the name
    SalamanderGeneral->PostRefreshPanelFS(this, TRUE);
    return TRUE; // 'newName' is the plain name: it gets the focus
}

BOOL WINAPI CWpdFS::QuickRename(const char* fsName, int mode, HWND parent, CFileData& file, BOOL isDir,
                                char* newName, BOOL& cancel)
{
    return QuickRenameEx(fsName, mode, parent, file, isDir, newName, MAX_PATH, cancel);
}

BOOL WINAPI CWpdFS::QuickRenameEx(const char* fsName, int mode, HWND parent, CFileData& file, BOOL isDir,
                                  char* newName, int newNameSize, BOOL& cancel)
{
    UNREFERENCED_PARAMETER(newNameSize); // 'newName' is only read (feature 528)
    UNREFERENCED_PARAMETER(fsName);
    UNREFERENCED_PARAMETER(isDir);
    cancel = FALSE;
    auto* item = reinterpret_cast<CFxItem*>(file.PluginData);
    if (item == nullptr || !static_cast<CWpdItem*>(item)->IsContent()) // refused before the dialog
    {
        WpdMessage(parent, WpdText(IDS_ERRNOTCONTENT));
        cancel = TRUE;
        return FALSE;
    }
    if (mode == 1)
        return FALSE; // the standard dialog
    auto* c = static_cast<CWpdBaseContentItem*>(static_cast<CWpdItem*>(item));
    CWpdDevice* device = nullptr;
    std::wstring folderId;
    if (!ResolveCurrentFolder(parent, &device, folderId))
    {
        cancel = TRUE;
        return FALSE;
    }
    bool ok = WpdRename(parent, device, folderId, c->GetObjectId(), newName, DisplayDir());
    device->Release();
    if (!ok)
        return FALSE;
    SalamanderGeneral->PostRefreshPanelFS(this, FALSE);
    return TRUE;
}

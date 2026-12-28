// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

/*
	Windows Portable Devices Plugin

	wpdops.h
	Feature 433: the file operations of the Portables file system - copy and
	move from a device to a disk folder and back, delete, create a folder,
	rename. Every function shows its own messages (UTF-8 texts of the
	language module) and returns true only when everything was done.
*/

#pragma once

#include "wpdobjects.h"

// an item of the panel's selection (or the focused item) on the content level
struct CWpdSelItem
{
    CWpdDevice* Device; // not AddRef'd: the panel's listing keeps it alive during the operation
    CWpdObjectInfo Info; // as the panel read it
    ULONG Epoch;         // the connection it was read from (feature 562)
    std::string NameU8;
};

// the selection of 'panel' (none selected: the focused item); false (and a message) when an item
// is a device or a storage, not a file or folder on a storage
bool WpdCollectPanelItems(HWND parent, int panel, int selectedFiles, int selectedDirs, std::vector<CWpdSelItem>& items);

// the device and the folder object a "pd:" path names; S_OK = a folder on a storage (the storage
// itself included), S_FALSE = no such folder or not a folder for files (the root, a device), else
// the device's error (FX_E_CANCELLED: the user's). '*device' is AddRef'd on S_OK; 'epoch' = the
// connection 'folderId' is valid in.
HRESULT WpdResolveFolder(const std::vector<std::string>& comps, CWpdDevice** device, std::wstring& folderId, ULONG& epoch);

// what an item of the panel is now; WPD_E_RECONNECTED when its id could mean another file (feature 562)
HRESULT WpdGetPanelItem(CWpdObjects& obj, const CWpdSelItem& item, bool changes, CWpdObjectInfo& now);

// device -> disk folder 'targetDirU8' (copy, or move = the sources removed when complete);
// 'srcDisplayDir' is the panel's path for messages ("pd:\phone\storage\DCIM")
bool WpdDownload(HWND parent, const std::vector<CWpdSelItem>& items, const std::string& srcDisplayDir,
                 const char* targetDirU8, bool move);

// disk -> the device folder 'folderId'; the sources are given by the core's enumerator
bool WpdUpload(HWND parent, CWpdDevice* device, const std::wstring& folderId, ULONG epoch, const std::string& targetDisplayDir,
               const char* sourcePathU8, SalEnumSelection2 next, void* nextParam, bool move);

bool WpdDelete(HWND parent, const std::vector<CWpdSelItem>& items, const std::string& displayDir);

// 'nameU8' a plain name; false after a message (the caller lets the user correct the name)
// 'unknown' = the request was left, it may have been done: the panel is to be read again
bool WpdCreateFolder(HWND parent, CWpdDevice* device, const std::wstring& parentId, ULONG epoch, const char* nameU8,
                     const std::string& displayDir, bool& unknown);

bool WpdRename(HWND parent, const std::wstring& parentId, ULONG epoch, const CWpdSelItem& item, const char* newNameU8,
               const std::string& displayDir, bool& unknown);

// a plain name for a new or renamed device item: no path separator, valid as a Windows name
bool WpdIsPlainValidName(const char* nameU8);

void WpdMessage(HWND parent, const std::string& text);
const char* WpdText(int id);
std::string WpdFormat(int id, const std::string& arg);

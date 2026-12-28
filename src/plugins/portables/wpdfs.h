// SPDX-FileCopyrightText: 2023 Open Salamander Authors
// SPDX-License-Identifier: GPL-2.0-or-later

/*
	Windows Portable Devices Plugin for Open Salamander
	
	Copyright (c) 2015 Milan Kase <manison@manison.cz>
	Copyright (c) 2015 Open Salamander Authors
	
	wpdfs.h
	Salamander file system.
*/

#pragma once

#include "fx.h"
#include "fxfs.h"

class CWpdDevice;

class CWpdFS final : public TFxPluginFSInterface<CWpdFS>
{
protected:
    /* CFxPluginFSInterface Overrides */

    virtual CFxPluginDataInterface* WINAPI CreatePluginData(CFxItemEnumerator* enumerator) override;

    virtual HRESULT WINAPI GetChildEnumerator(
        _Out_ CFxItemEnumerator*& enumerator,
        CFxItem* parentItem,
        int level,
        PCTSTR wantedChild,
        bool forceRefresh) override;

    // feature 562: one wait window for all the folders on the way
    virtual HRESULT WINAPI GetEnumeratorForPath(
        _Out_ CFxItemEnumerator*& enumerator,
        _Inout_ CFxPath& path,
        _Out_ int& pathCutIndex,
        _Out_ FILETIME& parentItemTime,
        bool forceRefresh) override;

    virtual void WINAPI GetErrorText(HRESULT hr, CFxString& text) const override;

    virtual void WINAPI ExecuteItem(CFxItem& item) override; // feature 562: a file is opened

    // feature 433: "pd:<current path>" for messages (UTF-8)
    std::string WINAPI DisplayDir() const;

    // feature 433: the names of the panel's path; false (and a message) when it is not a folder on
    // a storage (the device is not asked)
    bool WINAPI IsFolderForFiles(HWND parent, std::vector<std::string>& comps);

    // feature 433: the device folder the panel shows; false after a message (none after Cancel)
    bool WINAPI ResolveCurrentFolder(HWND parent, CWpdDevice** device, std::wstring& folderId, ULONG& epoch);

public:
    CWpdFS(CFxPluginInterfaceForFS& owner);

    // feature 433: the file operations (the plug-in was browse-only)
    enum _SupportedServices
    {
        SUPPORTED_SERVICES = FS_SERVICE_COPYFROMFS | FS_SERVICE_MOVEFROMFS |
                             FS_SERVICE_COPYFROMDISKTOFS | FS_SERVICE_MOVEFROMDISKTOFS |
                             FS_SERVICE_DELETE | FS_SERVICE_CREATEDIR | FS_SERVICE_QUICKRENAME |
                             FS_SERVICE_VIEWFILE // feature 562
    };

    virtual BOOL WINAPI CopyOrMoveFromFS(BOOL copy, int mode, const char* fsName, HWND parent, int panel,
                                         int selectedFiles, int selectedDirs, char* targetPath,
                                         BOOL& operationMask, BOOL& cancelOrHandlePath, HWND dropTarget) override;

    virtual BOOL WINAPI CopyOrMoveFromDiskToFS(BOOL copy, int mode, const char* fsName, HWND parent,
                                               const char* sourcePath, SalEnumSelection2 next, void* nextParam,
                                               int sourceFiles, int sourceDirs, char* targetPath,
                                               BOOL* invalidPathOrCancel) override;

    virtual BOOL WINAPI Delete(const char* fsName, int mode, HWND parent, int panel, int selectedFiles,
                               int selectedDirs, BOOL& cancelOrError) override;

    virtual BOOL WINAPI CreateDir(const char* fsName, int mode, HWND parent, char* newName, BOOL& cancel) override;

    virtual BOOL WINAPI QuickRename(const char* fsName, int mode, HWND parent, CFileData& file, BOOL isDir,
                                    char* newName, BOOL& cancel) override;

    // feature 528 (interface 113): the same with the size of the text buffer; the methods above call them
    virtual BOOL WINAPI CopyOrMoveFromFSEx(BOOL copy, int mode, const char* fsName, HWND parent, int panel,
                                           int selectedFiles, int selectedDirs, char* targetPath, int targetPathSize,
                                           BOOL& operationMask, BOOL& cancelOrHandlePath, HWND dropTarget) override;

    virtual BOOL WINAPI CopyOrMoveFromDiskToFSEx(BOOL copy, int mode, const char* fsName, HWND parent,
                                                 const char* sourcePath, SalEnumSelection2 next, void* nextParam,
                                                 int sourceFiles, int sourceDirs, char* targetPath, int targetPathSize,
                                                 BOOL* invalidPathOrCancel) override;

    virtual BOOL WINAPI CreateDirEx(const char* fsName, int mode, HWND parent, char* newName, int newNameSize,
                                    BOOL& cancel) override;

    virtual BOOL WINAPI QuickRenameEx(const char* fsName, int mode, HWND parent, CFileData& file, BOOL isDir,
                                      char* newName, int newNameSize, BOOL& cancel) override;

    virtual void WINAPI ViewFile(const char* fsName, HWND parent, CSalamanderForViewFileOnFSAbstract* salamander,
                                 CFileData& file) override;

    static PCTSTR SUGGESTED_NAME;
};

typedef enum _WPDFS_LEVEL
{
    WPDFS_LEVEL_DEVICE = 1,
    WPDFS_LEVEL_STORAGE = 2,
    WPDFS_LEVEL_CONTENT = 3,
} WPDFS_LEVEL;

class CWpdType
{
protected:
    WPDFS_LEVEL m_level;

    CWpdType(WPDFS_LEVEL level)
        : m_level(level)
    {
    }

public:
    bool IsDevice() const
    {
        return m_level == WPDFS_LEVEL_DEVICE;
    }

    bool IsStorage() const
    {
        return m_level == WPDFS_LEVEL_STORAGE;
    }

    bool IsContent() const
    {
        return m_level == WPDFS_LEVEL_CONTENT;
    }
};

class CWpdItem : public CFxItem, public CWpdType
{
protected:
    CWpdItem(WPDFS_LEVEL level)
        : CWpdType(level)
    {
    }
};

class CWpdEnumerator : public CFxItemEnumerator, public CWpdType
{
protected:
    CWpdEnumerator(WPDFS_LEVEL level)
        : CWpdType(level)
    {
    }

public:
    virtual class CWpdPluginDataInterface* WINAPI CreatePluginData(CFxPluginFSInterface& owner) = 0;
};

class CWpdPluginDataInterface : public CFxPluginFSDataInterface, public CWpdType
{
protected:
    CWpdPluginDataInterface(CFxPluginFSInterface& owner, WPDFS_LEVEL level)
        : CFxPluginFSDataInterface(owner),
          CWpdType(level)
    {
    }
};

// SPDX-FileCopyrightText: 2023 Open Salamander Authors
// SPDX-License-Identifier: GPL-2.0-or-later

/*
	Salamander Plugin Development Framework
	
	Copyright (c) 2015 Milan Kase <manison@manison.cz>
	Copyright (c) 2015 Open Salamander Authors
	
	fxfs.cpp
	Contains classes for developing Salamander file system plugins.
*/

#include "precomp.h"
#include "fxfs.h"
#include "fx_lang.rh"
#include <splloadstru8.h> // feature 130
#include "../../common/salwpdrules.h" // feature 434
#include "../../common/salfspathfits.h" // feature 528: the length of a whole path

namespace Fx
{

    const CFxPath::XCHAR CFxStandardPathTraits::RootPath[] = {CFxStandardPathTraits::PathSeparator, 0};

    void WINAPI FxPathAltSepToSepAndRemoveDups(
        CFxPath::XCHAR* path,
        CFxPath::XCHAR sep,
        CFxPath::XCHAR altSep)
    {
        // feature 528: one pass (a path has up to 98,301 bytes)
        CFxPath::XCHAR* d = path;
        for (const CFxPath::XCHAR* s = path; *s != TEXT('\0'); ++s)
        {
            CFxPath::XCHAR c = *s == altSep ? sep : *s;
            if (c != sep || d == path || *(d - 1) != sep)
            {
                *d++ = c;
            }
        }
        *d = TEXT('\0');
    }

    bool WINAPI FxCopyWhole(_Out_writes_(size) PTSTR buf, int size, PCTSTR text)
    {
        if (buf == nullptr || size <= 0)
        {
            return false;
        }
        size_t len = _tcslen(text);
        if (len >= (size_t)size)
        {
            buf[0] = TEXT('\0');
            return false;
        }
        memcpy(buf, text, (len + 1) * sizeof(TCHAR));
        return true;
    }

    CFxString WINAPI FxPathForMessage(PCTSTR path)
    {
        const size_t part = 480;
        size_t len = _tcslen(path);
        if (len <= 2 * part + 40)
        {
            return CFxString(path);
        }
        size_t head = part;
        while (head > 0 && ((unsigned char)path[head] & 0xC0) == 0x80) // back to the start of a character
        {
            --head;
        }
        size_t tail = len - part;
        while (tail < len && ((unsigned char)path[tail] & 0xC0) == 0x80)
        {
            ++tail;
        }
        CFxString s(path, (int)head);
        s.Append(TEXT("..."));
        s.Append(path + tail);
        return s;
    }

    ////////////////////////////////////////////////////////////////////////////////
    // CFxPluginInterfaceForFS

    CFxPluginInterfaceForFS::CFxPluginInterfaceForFS(CFxPluginInterface& owner)
        : m_owner(owner)
    {
    }

    CFxPluginInterfaceForFS::~CFxPluginInterfaceForFS()
    {
    }

    void WINAPI CFxPluginInterfaceForFS::ExecuteChangeDriveMenuItem(int panel)
    {
        CALL_STACK_MESSAGE2("CFxPluginInterfaceForFS::ExecuteChangeDriveMenuItem(%d)", panel);

        BOOL changeRes;
        int failReason;

        changeRes = SalamanderGeneral->ChangePanelPathToPluginFS(
            panel,
            GetAssignedFSName(),
            TEXT(""),
            &failReason);
    }

    BOOL WINAPI CFxPluginInterfaceForFS::ChangeDriveMenuItemContextMenu(
        HWND parent,
        int panel,
        int x,
        int y,
        CPluginFSInterfaceAbstract* pluginFS,
        const char* pluginFSName,
        int pluginFSNameIndex,
        BOOL isDetachedFS,
        BOOL& refreshMenu,
        BOOL& closeMenu,
        int& postCmd,
        void*& postCmdParam)
    {
        return FALSE;
    }

    void WINAPI CFxPluginInterfaceForFS::ExecuteChangeDrivePostCommand(int panel, int postCmd, void* postCmdParam)
    {
    }

    void WINAPI CFxPluginInterfaceForFS::ExecuteOnFS(
        int panel,
        CPluginFSInterfaceAbstract* pluginFS,
        const char* pluginFSName,
        int pluginFSNameIndex,
        CFileData& file,
        int isDir)
    {
        // Redirect call to the file system.
        auto* fxPluginFS = static_cast<CFxPluginFSInterface*>(pluginFS);
        fxPluginFS->ExecuteOnFS(file, isDir);
    }

    BOOL WINAPI CFxPluginInterfaceForFS::DisconnectFS(
        HWND parent,
        BOOL isInPanel,
        int panel,
        CPluginFSInterfaceAbstract* pluginFS,
        const char* pluginFSName,
        int pluginFSNameIndex)
    {
        BOOL ret = FALSE;

        CALL_STACK_MESSAGE5("CFxPluginInterfaceForFS::DisconnectFS(, %d, %d, , %s, %d)",
                            isInPanel, panel, pluginFSName, pluginFSNameIndex);

        auto* fxPluginFS = static_cast<CFxPluginFSInterface*>(pluginFS);
        fxPluginFS->m_calledFromDisconnectDialog = true;

        if (isInPanel)
        {
            SalamanderGeneral->DisconnectFSFromPanel(parent, panel);
            ret = SalamanderGeneral->GetPanelPluginFS(panel) != pluginFS;
        }
        else
        {
            ret = SalamanderGeneral->CloseDetachedFS(parent, pluginFS);
        }

        if (!ret)
        {
            fxPluginFS->m_calledFromDisconnectDialog = false;
        }

        return ret;
    }

    void WINAPI CFxPluginInterfaceForFS::ConvertPathToInternal(
        const char* fsName,
        int fsNameIndex,
        char* fsUserPart)
    {
    }

    void WINAPI CFxPluginInterfaceForFS::ConvertPathToExternal(
        const char* fsName,
        int fsNameIndex,
        char* fsUserPart)
    {
    }

    void WINAPI CFxPluginInterfaceForFS::EnsureShareExistsOnServer(int panel, const char* server, const char* share)
    {
    }

    ////////////////////////////////////////////////////////////////////////////////
    // CFxPluginFSInterface

    CFxPluginFSInterface::CFxPluginFSInterface(CFxPluginInterfaceForFS& owner)
        : m_owner(owner),
          m_calledFromDisconnectDialog(false),
          m_currentPath(nullptr),
          m_currentPathEnumerator(nullptr),
          m_lastParentItemTime(FILETIME_Nul),
          m_failedListPath(nullptr),
          m_failedListHr(S_OK)
    {
    }

    CFxPluginFSInterface::~CFxPluginFSInterface()
    {
        delete m_currentPath;
        delete m_failedListPath;

        if (m_currentPathEnumerator != nullptr)
        {
            m_currentPathEnumerator->Release();
        }
    }

    BOOL WINAPI CFxPluginFSInterface::IsCurrentPath(int currentFSNameIndex, int fsNameIndex, const char* userPart)
    {
        if (currentFSNameIndex != fsNameIndex)
        {
            return FALSE;
        }
        // feature 562: IsTheSamePath of the program folds letters by the code page, so the folders "Ê" and "Ú"
        // were the same one and the panel stayed where it was. A backslash at either end does not matter, as there.
        std::string paths[2] = {m_currentPath != nullptr ? m_currentPath->GetString() : "", userPart};
        for (std::string& path : paths)
        {
            if (!path.empty() && path.front() == '\\')
                path.erase(0, 1);
            if (!path.empty() && path.back() == '\\')
                path.pop_back();
        }
        return SalNameOrderEqualCI(paths[0].c_str(), (int)paths[0].size(), paths[1].c_str(), (int)paths[1].size());
    }

    BOOL WINAPI CFxPluginFSInterface::IsOurPath(int currentFSNameIndex, int fsNameIndex, const char* userPart)
    {
        UNREFERENCED_PARAMETER(currentFSNameIndex);
        UNREFERENCED_PARAMETER(fsNameIndex);
        UNREFERENCED_PARAMETER(userPart);

        // It's always our path.
        return TRUE;
    }

    BOOL WINAPI CFxPluginFSInterface::GetRootPath(char* userPart)
    {
        return GetRootPathEx(userPart, MAX_PATH);
    }

    BOOL WINAPI CFxPluginFSInterface::GetRootPathEx(char* userPart, int userPartSize)
    {
        // Ineffective default implementation, if possible override in your descendant.
        CFxPath* root = CreatePath(TEXT(""));
        root->SetRoot();
        bool ok = FxCopyWhole(userPart, userPartSize, root->GetString());
        delete root;
        return ok;
    }

    BOOL WINAPI CFxPluginFSInterface::GetCurrentPath(char* userPart)
    {
        return GetCurrentPathEx(userPart, MAX_PATH);
    }

    BOOL WINAPI CFxPluginFSInterface::GetCurrentPathEx(char* userPart, int userPartSize)
    {
        // feature 528: whole or FALSE, never cut
        return FxCopyWhole(userPart, userPartSize, m_currentPath != nullptr ? m_currentPath->GetString() : TEXT(""));
    }

    BOOL WINAPI CFxPluginFSInterface::ChangePath(
        int currentFSNameIndex,
        char* fsName,
        int fsNameIndex,
        const char* userPart,
        char* cutFileName,
        BOOL* pathWasCut,
        BOOL forceRefresh,
        int mode)
    {
        return ChangePathInt(userPart, cutFileName, MAX_PATH, pathWasCut, forceRefresh, mode, MAX_PATH);
    }

    BOOL WINAPI CFxPluginFSInterface::ChangePathEx(
        int currentFSNameIndex,
        char* fsName,
        int fsNameIndex,
        const char* userPart,
        char* cutFileName,
        int cutFileNameSize,
        BOOL* pathWasCut,
        BOOL forceRefresh,
        int mode)
    {
        return ChangePathInt(userPart, cutFileName, cutFileNameSize, pathWasCut, forceRefresh, mode,
                             m_owner.GetPathBufferSize());
    }

    BOOL WINAPI CFxPluginFSInterface::ChangePathInt(
        const char* userPart,
        char* cutFileName,
        int cutFileNameSize,
        BOOL* pathWasCut,
        BOOL forceRefresh,
        int mode,
        int pathBufSize)
    {
        // Changes the current path in this FS to the path specified through 'fsName' and 'userPart'
        // (either exactly or to the closest accessible subpath of 'userPart'—see the value of
        // 'mode'). If the path is shortened because it points to a file (it is enough to suspect
        // that it might be a file—the file existence is verified after listing the path and a
        // message is shown to the user if the file is missing) and 'cutFileName' is not NULL (only
        // possible in 'mode' 3), the buffer 'cutFileName' ('cutFileNameSize' bytes) receives the
        // name of that file (without the path). Otherwise, the buffer 'cutFileName' receives an
        // empty string. 'currentFSNameIndex' is the index of the current FS name; 'fsName' is a
        // MAX_PATH-sized buffer that contains, on input, the FS name from the path that belongs to
        // this plugin (it does not have to match the current FS name of this object as long as
        // IsOurPath() returns TRUE for it) and, on output, the current FS name of this object (it
        // must belong to this plugin). 'fsNameIndex' is the index of the FS name 'fsName' inside the
        // plugin (to make it easier to detect which FS name is used). If 'pathWasCut' is not NULL,
        // TRUE is returned in it when the path was shortened. Salamander uses 'cutFileName' and
        // 'pathWasCut' with the Change Directory command (Shift+F7) when a file name is entered—it
        // selects that file. If 'forceRefresh' is TRUE, this is a hard refresh (Ctrl+R) and the
        // plugin should change the path without using cached information (it is necessary to verify
        // that the new path exists). 'mode' controls how the path is changed:
        //   1 (refresh path) - shortens the path if needed; does not report path non-existence (cut
        //                      silently), but reports files instead of paths, path inaccessibility,
        //                      and other errors
        //   2 (ChangePanelPathToPluginFS call, back/forward in history, etc.) - shortens the path if
        //                      needed; reports all path errors (file instead of path, non-existence,
        //                      inaccessibility, and others)
        //   3 (change-dir command) - shortens the path only when it points to a file or the path
        //                      cannot be listed (ListCurrentPath returns FALSE for it); does not
        //                      report a file instead of a path (cut silently and return the file
        //                      name), but reports all other path errors (non-existence,
        //                      inaccessibility, and others)
        // If 'mode' is 1 or 2, the function returns FALSE only when no path is accessible on this
        // FS (e.g. when the connection is down). If 'mode' is 3, it returns FALSE when the desired
        // path or file is not accessible (the path is shortened only if it points to a file). If
        // opening the FS is time-consuming (e.g. connecting to an FTP server) and 'mode' is 3, the
        // behavior can be adjusted like for archives—shorten the path if necessary and return FALSE
        // only when no path is accessible on the FS; error reporting remains unchanged.
        //
        // Feature 528: a path that GetCurrentPath(Ex) could not return ('pathBufSize' bytes and 32,767
        // UTF-16 units with the FS name) is never entered: refused in 'mode' 3, shortened in 1 and 2.

        HRESULT hr;

        if (pathWasCut != nullptr)
        {
            *pathWasCut = FALSE;
        }

        if (cutFileName != nullptr)
        {
            *cutFileName = TEXT('\0');
        }

        // Feature 434: take the record of a failed listing (it serves this one call only, so a
        // folder the device describes again later lists normally).
        CFxPath* failedPath = m_failedListPath;
        HRESULT failedHr = m_failedListHr;
        m_failedListPath = nullptr;
        m_failedListHr = S_OK;

        CFxPath* newPath = CreatePath(userPart);
        hr = newPath->Canonicalize();
        if (SUCCEEDED(hr))
        {
            int prefixLen = (int)_tcslen(m_owner.GetAssignedFSName()) + 1; // "fsName:"
            if (!SalFSUserPartFits(prefixLen, newPath->GetString(), pathBufSize))
            {
                HRESULT hrTooLong = HRESULT_FROM_WIN32(ERROR_FILENAME_EXCED_RANGE);
                if (mode == 3)
                {
                    hr = hrTooLong; // shown below
                }
                else
                {
                    ShowChangePathError(newPath->GetString(), hrTooLong);
                    while (!SalFSUserPartFits(prefixLen, newPath->GetString(), pathBufSize) && newPath->CutLastComponent())
                    {
                    }
                    if (pathWasCut != nullptr)
                    {
                        *pathWasCut = TRUE;
                    }
                }
            }
        }
        if (SUCCEEDED(hr) && failedPath != nullptr)
        {
            // The core asks again for the path it could not list and expects a shorter one
            // (spl_fs.h, ChangePath: "shortens the path ... when the path cannot be listed");
            // the same path again made its change-and-list loop endless. The folder is not shown
            // as if it were complete: the device's error once, then its parent.
            BOOL samePath = newPath->Equals(failedPath->GetString());
            CFxPath* shorter = CreatePath(newPath->GetString());
            BOOL canCut = samePath && shorter->CutLastComponent();
            switch (SalWpdAfterFailedListing(TRUE, samePath, canCut))
            {
            case swflShorten:
                ShowChangePathError(newPath->GetString(), FAILED(failedHr) ? failedHr : E_FAIL);
                delete newPath;
                newPath = shorter;
                shorter = nullptr;
                if (pathWasCut != nullptr)
                {
                    *pathWasCut = TRUE;
                }
                break;

            case swflNoneAccessible:
                ShowChangePathError(newPath->GetString(), FAILED(failedHr) ? failedHr : E_FAIL);
                delete shorter;
                delete newPath;
                delete failedPath;
                return FALSE; // no path of this FS is accessible: the core leaves it

            default: // another path: change to it as asked
                break;
            }
            delete shorter;
        }
        delete failedPath;

        if (FAILED(hr))
        {
            ShowChangePathError(newPath->GetString(), hr);
        }
        else
        {
            // Path is syntactically correct, now check if the path physically exists on the file
            // system. Feature 562: the folder is read whole here, so what is accepted can be listed;
            // each round takes a shorter path, the first error is shown.
            CFxItemEnumerator* enumerator = nullptr;
            FILETIME parentItemTime = FILETIME_Nul;
            bool errorShown = false;
            bool errorPathCut = false;
            for (;;)
            {
                int cutIndex = 0;
                hr = GetEnumeratorForPath(enumerator, *newPath, cutIndex, parentItemTime, !!forceRefresh);
                if (SUCCEEDED(hr) || hr == FX_E_CANCELLED)
                {
                    break;
                }
                _ASSERTE(enumerator == nullptr);

                bool wholePath = cutIndex >= newPath->GetLength();
                if (hr == FX_E_PATH_IS_FILE && wholePath && mode == 3 && !errorShown)
                {
                    // The last path component is a file and we are in Shift+F7
                    // mode. Trim the file specification.
                    if (!newPath->CutLastComponent(cutFileName, cutFileNameSize))
                    {
                        break;
                    }
                    if (pathWasCut != nullptr)
                    {
                        *pathWasCut = TRUE;
                    }
                    continue;
                }

                // During refresh (mode == 1) do not display non-existent paths, just change
                // to the accessible path silently.
                if (!errorShown && !(hr == FX_E_PATH_NOT_FOUND && mode == 1))
                {
                    if (mode == 3)
                    {
                        CFxString wrongPart = newPath->Left(cutIndex);
                        ShowChangePathError(wrongPart, hr);
                    }
                    else
                    {
                        ShowChangePathError(newPath->GetString(), hr);
                    }
                    errorShown = true;
                }

                // In mode 3 only a folder that exists but cannot be listed is replaced by its parent.
                bool notListable = hr != FX_E_PATH_NOT_FOUND && hr != FX_E_PATH_IS_FILE;
                if (mode == 3 && !(notListable && (wholePath || errorPathCut)))
                {
                    break;
                }
                newPath->Truncate(cutIndex);
                if (!newPath->CutLastComponent())
                {
                    break; // not even the top level is accessible
                }
                errorPathCut = true;
                if (cutFileName != nullptr)
                {
                    *cutFileName = TEXT('\0');
                }
                if (pathWasCut != nullptr)
                {
                    *pathWasCut = TRUE;
                }
            }

            if (hr == FX_E_CANCELLED)
            {
                // Feature 562: the user does not want to wait. The panel stays where it is, with the
                // listing it has; a part of the new folder is never shown.
                if (cutFileName != nullptr)
                {
                    *cutFileName = TEXT('\0');
                }
                if (pathWasCut != nullptr)
                {
                    *pathWasCut = FALSE;
                }
                if (m_currentPath != nullptr && m_currentPathEnumerator != nullptr)
                {
                    hr = S_OK;
                }
            }
            else if (SUCCEEDED(hr))
            {
                SetCurrentPathEnumerator(newPath, enumerator);
                m_lastParentItemTime = parentItemTime;
                newPath = nullptr; // Prevent double delete.
            }
        }

        delete newPath;
        return SUCCEEDED(hr);
    }

    BOOL WINAPI CFxPluginFSInterface::ListCurrentPath(
        CSalamanderDirectoryAbstract* dir,
        CPluginDataInterfaceAbstract*& pluginData,
        int& iconsType,
        BOOL forceRefresh)
    {
        iconsType = pitSimple;

        ClearFailedListing();

        CFxItemEnumerator* enumerator;
        HRESULT hr;
        hr = GetEnumeratorForCurrentPath(enumerator, !!forceRefresh);
        if (FAILED(hr))
        {
            TRACE_E("GetEnumerator failed with HRESULT 0x" << std::hex << hr);
            RecordFailedListing(hr);
            return FALSE;
        }

        auto fxPluginData = this->CreatePluginData(enumerator);
        pluginData = fxPluginData;
        bool assignItemForFiles = false;
        bool assignItemForDirs = false;
        if (pluginData != nullptr)
        {
            assignItemForFiles = !!pluginData->CallReleaseForFiles();
            assignItemForDirs = !!pluginData->CallReleaseForDirs();
            iconsType = fxPluginData->GetIconsType();
        }

        DWORD validData = enumerator->GetValidData();
        dir->SetValidData(validData);

        IFxItemConverter* converter = GetConverter();
        _ASSERTE(converter != nullptr);

        bool upDirAdded = false;

        while ((hr = enumerator->MoveNext()) == S_OK)
        {
            CFxItem* item = enumerator->GetCurrent();
            _ASSERTE(item != nullptr);
            CFileData fileData;
            bool fileDataIsDir;
            if (converter->ConvertItemToFileData(item, validData, fileData, fileDataIsDir))
            {
                bool addedOk;

                if (fileDataIsDir)
                {
                    if (assignItemForDirs)
                    {
                        // Tranfer ownership of the FSItem to the PluginData.
                        fileData.PluginData = reinterpret_cast<DWORD_PTR>(item);
                        item->AddRef();
                    }
                    addedOk = !!dir->AddDir(nullptr, fileData, nullptr);
                    if (addedOk && !upDirAdded)
                    {
                        upDirAdded = fileData.NameLen == 2 &&
                                     fileData.Name[0] == '.' &&
                                     fileData.Name[1] == '.';
                    }
                }
                else
                {
                    if (assignItemForFiles)
                    {
                        // Tranfer ownership of the FSItem to the PluginData.
                        fileData.PluginData = reinterpret_cast<DWORD_PTR>(item);
                        item->AddRef();
                    }
                    addedOk = !!dir->AddFile(nullptr, fileData, nullptr);
                }

                item->Release();

                _ASSERTE(addedOk);
                if (!addedOk)
                {
                    converter->FreeFileData(fileData);
                }
            }
        }

        enumerator->Release();

        if (SUCCEEDED(hr) && !upDirAdded && IsUpDirNeededForCurrentPath())
        {
            CFileData upDirFileData = {
                0,
            };
            if (GetFileDataForUpDir(upDirFileData))
            {
                _ASSERTE(upDirFileData.NameLen == 2 &&
                         upDirFileData.Name[0] == '.' &&
                         upDirFileData.Name[1] == '.' &&
                         upDirFileData.Name[2] == '\0');
                dir->AddDir(nullptr, upDirFileData, nullptr);
            }
        }

        if (FAILED(hr))
        {
            // Feature 434: the folder could not be listed whole (e.g. the device cannot describe
            // one of its objects); the core asks ChangePath for this path next and it is shortened.
            TRACE_E("ListCurrentPath: the enumeration failed with HRESULT 0x" << std::hex << hr);
            RecordFailedListing(hr);

            // spl_fs.h, ListCurrentPath: after FALSE the core ignores 'pluginData' and clears 'dir'
            // only for its own part - the items added so far and the data interface are the
            // plug-in's to free (they leaked once a failed listing no longer hung the program).
            dir->Clear(pluginData);
            delete fxPluginData; // virtual destructor, as ReleasePluginDataInterface does
            pluginData = nullptr;
        }

        return SUCCEEDED(hr);
    }

    void WINAPI CFxPluginFSInterface::ClearFailedListing()
    {
        delete m_failedListPath;
        m_failedListPath = nullptr;
        m_failedListHr = S_OK;
    }

    void WINAPI CFxPluginFSInterface::RecordFailedListing(HRESULT hr)
    {
        ClearFailedListing();
        if (m_currentPath != nullptr)
        {
            m_failedListPath = CreatePath(m_currentPath->GetString());
            m_failedListHr = hr;
        }
    }

    CFxPluginDataInterface* WINAPI CFxPluginFSInterface::CreatePluginData(CFxItemEnumerator* enumerator)
    {
        UNREFERENCED_PARAMETER(enumerator);
        return new CFxPluginFSDataInterface(*this);
    }

    IFxItemConverter* WINAPI CFxPluginFSInterface::GetConverter() const
    {
        return CFxStandardItemConverter::GetInstance();
    }

    HICON WINAPI CFxPluginFSInterface::GetFSIcon(BOOL& destroyIcon)
    {
        destroyIcon = FALSE;
        return m_owner.GetOwner().GetPluginIcon();
    }

    BOOL WINAPI CFxPluginFSInterface::GetFullName(CFileData& file, int isDir, char* buf, int bufSize)
    {
        return FALSE;
    }

    BOOL WINAPI CFxPluginFSInterface::GetFullFSPath(
        HWND parent,
        const char* fsName,
        char* path,
        int pathSize,
        BOOL& success)
    {
        return FALSE;
    }

    BOOL WINAPI CFxPluginFSInterface::TryCloseOrDetach(BOOL forceClose, BOOL canDetach, BOOL& detach, int reason)
    {
        return TRUE;
    }

    void WINAPI CFxPluginFSInterface::Event(int event, DWORD param)
    {
    }

    void WINAPI CFxPluginFSInterface::ReleaseObject(HWND parent)
    {
    }

    BOOL WINAPI CFxPluginFSInterface::GetChangeDriveOrDisconnectItem(
        const char* fsName,
        char*& title,
        HICON& icon,
        BOOL& destroyIcon)
    {
        // If you support FS_SERVICE_GETCHANGEDRIVEORDISCONNECTITEM service,
        // then you must override this method in your descendant class and
        // provide your own implementation.
        _ASSERTE(0);
        return FALSE;
    }

    void WINAPI CFxPluginFSInterface::GetDropEffect(
        const char* srcFSPath,
        const char* tgtFSPath,
        DWORD allowedEffects,
        DWORD keyState,
        DWORD* dropEffect)
    {
    }

    void WINAPI CFxPluginFSInterface::GetFSFreeSpace(CQuadWord* retValue)
    {
        // If you support FS_SERVICE_GETFREESPACE service, then you must override this
        // method in your descendant class and provide your own implementation.
        _ASSERTE(0);
    }

    BOOL WINAPI CFxPluginFSInterface::GetNextDirectoryLineHotPath(const char* text, int pathLen, int& offset)
    {
        // If you support FS_SERVICE_GETNEXTDIRLINEHOTPATH service, then you must override this
        // method in your descendant class and provide your own implementation.
        _ASSERTE(0);
        return FALSE;
    }

    void WINAPI CFxPluginFSInterface::CompleteDirectoryLineHotPath(char* path, int pathBufSize)
    {
        // If you support FS_SERVICE_GETNEXTDIRLINEHOTPATH service, then you must override this
        // method in your descendant class and provide your own implementation.
        _ASSERTE(0);
    }

    BOOL WINAPI CFxPluginFSInterface::GetPathForMainWindowTitle(const char* fsName, int mode, char* buf, int bufSize)
    {
        // If you support FS_SERVICE_GETPATHFORMAINWNDTITLE service, then you
        // must override this method in your descendant class and provide your
        // own implementation.
        _ASSERTE(0);
        return FALSE;
    }

    void WINAPI CFxPluginFSInterface::ShowInfoDialog(const char* fsName, HWND parent)
    {
        // If you support FS_SERVICE_SHOWINFO service, then you must override this
        // method in your descendant class and provide your own implementation.
        _ASSERTE(0);
    }

    BOOL WINAPI CFxPluginFSInterface::ExecuteCommandLine(HWND parent, char* command, int& selFrom, int& selTo)
    {
        // If you support FS_SERVICE_COMMANDLINE service, then you must override this
        // method in your descendant class and provide your own implementation.
        _ASSERTE(0);
        return FALSE;
    }

    BOOL WINAPI CFxPluginFSInterface::QuickRename(
        const char* fsName,
        int mode,
        HWND parent,
        CFileData& file,
        BOOL isDir,
        char* newName,
        BOOL& cancel)
    {
        // If you support FS_SERVICE_QUICKRENAME service, then you must override this
        // method in your descendant class and provide your own implementation.
        _ASSERTE(0);
        return FALSE;
    }

    void WINAPI CFxPluginFSInterface::AcceptChangeOnPathNotification(
        const char* fsName,
        const char* path,
        BOOL includingSubdirs)
    {
        // If you support FS_SERVICE_ACCEPTSCHANGENOTIF service, then you must
        // override this method in your descendant class and provide your own
        // implementation.
        _ASSERTE(0);
    }

    BOOL WINAPI CFxPluginFSInterface::CreateDir(
        const char* fsName,
        int mode,
        HWND parent,
        char* newName,
        BOOL& cancel)
    {
        // If you support FS_SERVICE_CREATEDIR service, then you must override this
        // method in your descendant class and provide your own implementation.
        _ASSERTE(0);
        return FALSE;
    }

    void WINAPI CFxPluginFSInterface::ViewFile(
        const char* fsName,
        HWND parent,
        CSalamanderForViewFileOnFSAbstract* salamander,
        CFileData& file)
    {
        // If you support FS_SERVICE_VIEWFILE service, then you must override this
        // method in your descendant class and provide your own implementation.
        _ASSERTE(0);
    }

    BOOL WINAPI CFxPluginFSInterface::Delete(
        const char* fsName,
        int mode,
        HWND parent,
        int panel,
        int selectedFiles,
        int selectedDirs,
        BOOL& cancelOrError)
    {
        // If you support FS_SERVICE_DELETE service, then you must override this
        // method in your descendant class and provide your own implementation.
        _ASSERTE(0);
        return FALSE;
    }

    BOOL WINAPI CFxPluginFSInterface::CopyOrMoveFromFS(
        BOOL copy,
        int mode,
        const char* fsName,
        HWND parent,
        int panel,
        int selectedFiles,
        int selectedDirs,
        char* targetPath,
        BOOL& operationMask,
        BOOL& cancelOrHandlePath,
        HWND dropTarget)
    {
        // If you support FS_SERVICE_COPYFROMFS/MOVEFROMFS service, then you
        // must override this method in your descendant class and provide your
        // own implementation.
        _ASSERTE(0);
        return FALSE;
    }

    BOOL WINAPI CFxPluginFSInterface::CopyOrMoveFromDiskToFS(
        BOOL copy,
        int mode,
        const char* fsName,
        HWND parent,
        const char* sourcePath,
        SalEnumSelection2 next,
        void* nextParam,
        int sourceFiles,
        int sourceDirs,
        char* targetPath,
        BOOL* invalidPathOrCancel)
    {
        // If you support FS_SERVICE_COPYFROMDISKTOFS/MOVEFROMDISKTOFS service,
        // then you must override this method in your descendant class and
        // provide your own implementation.
        _ASSERTE(0);
        return FALSE;
    }

    BOOL WINAPI CFxPluginFSInterface::ChangeAttributes(
        const char* fsName,
        HWND parent,
        int panel,
        int selectedFiles,
        int selectedDirs)
    {
        // If you support FS_SERVICE_CHANGEATTRS service, then you must override this
        // method in your descendant class and provide your own implementation.
        _ASSERTE(0);
        return FALSE;
    }

    void WINAPI CFxPluginFSInterface::ShowProperties(
        const char* fsName,
        HWND parent,
        int panel,
        int selectedFiles,
        int selectedDirs)
    {
        // If you support FS_SERVICE_SHOWPROPERTIES service, then you must override this
        // method in your descendant class and provide your own implementation.
        _ASSERTE(0);
    }

    void WINAPI CFxPluginFSInterface::ContextMenu(
        const char* fsName,
        HWND parent,
        int menuX,
        int menuY,
        int type,
        int panel,
        int selectedFiles,
        int selectedDirs)
    {
        // If you support FS_SERVICE_CONTEXTMENU service, then you must override this
        // method in your descendant class and provide your own implementation.
        _ASSERTE(0);
    }

    BOOL WINAPI CFxPluginFSInterface::HandleMenuMsg(
        UINT uMsg,
        WPARAM wParam,
        LPARAM lParam,
        LRESULT* plResult)
    {
        return FALSE;
    }

    BOOL WINAPI CFxPluginFSInterface::OpenFindDialog(const char* fsName, int panel)
    {
        // If you support FS_SERVICE_OPENFINDDLG service, then you must override this
        // method in your descendant class and provide your own implementation.
        _ASSERTE(0);
        return FALSE;
    }

    void WINAPI CFxPluginFSInterface::OpenActiveFolder(const char* fsName, HWND parent)
    {
        // If you support FS_SERVICE_OPENACTIVEFOLDER service, then you must override this
        // method in your descendant class and provide your own implementation.
        _ASSERTE(0);
    }

    void WINAPI CFxPluginFSInterface::GetAllowedDropEffects(int mode, const char* tgtFSPath, DWORD* allowedEffects)
    {
    }

    BOOL WINAPI CFxPluginFSInterface::GetNoItemsInPanelText(char* textBuf, int textBufSize)
    {
        return FALSE;
    }

    void WINAPI CFxPluginFSInterface::ShowSecurityInfo(HWND parent)
    {
        // If you support FS_SERVICE_SHOWSECURITYINFO service, then you must override this
        // method in your descendant class and provide your own implementation.
        _ASSERTE(0);
    }

    void WINAPI CFxPluginFSInterface::ShowChangePathError(PCTSTR path, HRESULT hr)
    {
        CFxString s;
        GetErrorText(hr, s);
        ShowChangePathError(path, s);
    }

    void WINAPI CFxPluginFSInterface::GetErrorText(HRESULT hr, CFxString& text) const
    {
        FxGetErrorDescription(hr, text);
    }

    void WINAPI CFxPluginFSInterface::ShowChangePathError(PCTSTR path, PCTSTR error)
    {
        CFxString title, message;
        FxLoadString(title, IDS_FX_CHANGEPATHERRORTITLE);
        CFxString fullPath;
        PTSTR fullPathBuffer = fullPath.GetBuffer(MAX_PATH);
        SalamanderGeneral->GetPluginFSName(fullPathBuffer, 0);
        fullPath.ReleaseBuffer();
        fullPath.AppendChar(TEXT(':'));
        fullPath.Append(path);
        fullPath = FxPathForMessage(fullPath); // feature 528
        // feature 130: the path is UTF-8; the template and the error text (of an
        // older source it may be code-page text) join it as UTF-8, or the box showed the path garbled
        char* errorU8 = SplLegacyToU8Alloc(error);
        message.Format(SplLoadStrU8(SalamanderGeneral, FxGetLangInstance(), IDS_FX_CHANGEPATHERRORFMT),
                       fullPath.GetString(), errorU8 != NULL ? errorU8 : error);
        if (errorU8 != NULL)
            free(errorU8);
        SalamanderGeneral->ShowMessageBox(message, title, MSGBOX_ERROR);
    }

    void WINAPI CFxPluginFSInterface::SetCurrentPath(CFxPath* path)
    {
        _ASSERTE(path != nullptr);

        if (m_currentPath != nullptr)
        {
            delete m_currentPath;
        }

        m_currentPath = path;
    }

    void WINAPI CFxPluginFSInterface::SetCurrentPathEnumerator(CFxItemEnumerator* enumerator)
    {
        _ASSERTE(enumerator != nullptr);
        _ASSERTE(m_currentPath != nullptr);

        if (m_currentPathEnumerator != nullptr)
        {
            m_currentPathEnumerator->Release();
        }

        m_currentPathEnumerator = enumerator;
    }

    HRESULT WINAPI CFxPluginFSInterface::GetEnumeratorForPath(
        _Out_ CFxItemEnumerator*& enumerator,
        _Inout_ CFxPath& path,
        _Out_ int& pathCutIndex,
        _Out_ FILETIME& parentItemTime,
        bool forceRefresh)
    {
        CFxItem* parentItem = nullptr;
        CFxPathComponentToken pathComponentToken;
        HRESULT hr;

        enumerator = nullptr;
        pathCutIndex = 0;
        parentItemTime = FILETIME_Nul;

        for (int level = 0;; ++level)
        {
            bool gotPathComponent = path.GetNextPathComponent(pathComponentToken);
            CFxString component;
            if (gotPathComponent)
            {
                component = pathComponentToken.GetComponent();
            }

            CFxItemEnumerator* children = nullptr;
            hr = GetChildEnumerator(children, parentItem, level, gotPathComponent ? component.GetString() : nullptr, forceRefresh);
            if (parentItem != nullptr)
            {
                parentItem->Release();
                parentItem = nullptr;
            }
            if (FAILED(hr))
            {
                return hr; // 'pathCutIndex' = the end of the folder that cannot be listed
            }
            if (!gotPathComponent)
            {
                enumerator = children;
                return S_OK;
            }

            pathCutIndex = pathComponentToken.GetTokenEnd();
            while ((hr = children->MoveNext()) == S_OK)
            {
                CFxItem* item = children->GetCurrent();
                _ASSERTE(item != nullptr);

                CFxString name;
                item->GetName(name);
                if (pathComponentToken.ComponentEquals(name))
                {
                    parentItem = item;

                    // Update the path components because
                    // it may differ in letter cases.
                    pathComponentToken.ReplaceComponent(name);
                    pathCutIndex = pathComponentToken.GetTokenEnd();
                    break;
                }
                item->Release();
            }
            DWORD validData = children->GetValidData();
            children->Release();
            if (parentItem == nullptr)
            {
                return hr == S_FALSE ? FX_E_PATH_NOT_FOUND : hr;
            }

            // Path components need to be directories.
            if (!(parentItem->GetAttributes() & FILE_ATTRIBUTE_DIRECTORY))
            {
                parentItem->Release();
                return FX_E_PATH_IS_FILE;
            }

            // Remember last write time of the parent item so we have data
            // for the up-dir item.
            FILETIME time;
            parentItemTime = FILETIME_Nul;
            if ((validData & (VALID_DATA_DATE | VALID_DATA_TIME | VALID_DATA_PL_DATE | VALID_DATA_PL_TIME)) &&
                SUCCEEDED(parentItem->GetLastWriteTime(time)))
            {
                parentItemTime = time;
            }
        }
    }

    HRESULT WINAPI CFxPluginFSInterface::GetEnumeratorForCurrentPath(_Out_ CFxItemEnumerator*& enumerator, bool forceRefresh)
    {
        UNREFERENCED_PARAMETER(forceRefresh);

        _ASSERTE(m_currentPathEnumerator != nullptr);

        enumerator = m_currentPathEnumerator;
        enumerator->AddRef();
        enumerator->Reset();

        return S_OK;
    }

    bool WINAPI CFxPluginFSInterface::IsUpDirNeededForCurrentPath()
    {
        // We only want up dirs for non-root paths.
        bool isRoot = false;
        TCHAR rootPath[MAX_PATH];
        if (GetRootPath(rootPath) && m_currentPath != nullptr)
        {
            isRoot = m_currentPath->Equals(rootPath);
        }
        return !isRoot;
    }

    void WINAPI CFxPluginFSInterface::ExecuteOnFS(CFileData& file, int isDir)
    {
        if (isDir == 2)
        {
            ExecuteUpDir();
        }
        else
        {
            auto item = reinterpret_cast<CFxItem*>(file.PluginData);
            _ASSERTE(item != nullptr);
            ExecuteItem(*item);
        }
    }

    void WINAPI CFxPluginFSInterface::ExecuteUpDir()
    {
        _ASSERTE(m_currentPath != nullptr);
        CFxPath* newPath = CreatePath(m_currentPath->GetString());
        CFxString cutComponent; // feature 528: a name of any length
        int cutSize = m_currentPath->GetLength() + 1;
        PTSTR cutBuffer = cutComponent.GetBuffer(cutSize);
        cutBuffer[0] = TEXT('\0');
        newPath->CutLastComponent(cutBuffer, cutSize);
        cutComponent.ReleaseBuffer();
        ChangeDirectory(newPath->GetString(), cutComponent);
        delete newPath;
    }

    void WINAPI CFxPluginFSInterface::ExecuteItem(CFxItem& item)
    {
        DWORD attr = item.GetAttributes();
        if (attr & FILE_ATTRIBUTE_DIRECTORY)
        {
            _ASSERTE(m_currentPath != nullptr);
            CFxPath* newPath = CreatePath(m_currentPath->GetString());
            newPath->IncludeTrailingSeparator();
            CFxString name;
            item.GetName(name);
            newPath->Append(name);
            ChangeDirectory(newPath->GetString());
            delete newPath;
        }
        else
        {
            // TODO:
            ////SalamanderGeneral->SetUserWorkedOnPanelPath(panel);
            item.Execute();
        }
    }

    void WINAPI CFxPluginFSInterface::ChangeDirectory(PCTSTR newPath, PCTSTR focusedName)
    {
        int panel;
        bool gotFSOk = !!SalamanderGeneral->GetPanelWithPluginFS(this, panel);
        _ASSERTE(gotFSOk);

        TCHAR fsName[MAX_PATH];
        SalamanderGeneral->GetPluginFSName(fsName, 0);

        SalamanderGeneral->ChangePanelPathToPluginFS(
            panel,
            fsName,
            newPath,
            nullptr,
            -1,
            focusedName);
    }

    bool WINAPI CFxPluginFSInterface::GetFileDataForUpDir(_Out_ CFileData& upDirFileData)
    {
        upDirFileData.Name = SalamanderGeneral->DupStr(TEXT(".."));
        upDirFileData.NameLen = 2;
        upDirFileData.Ext = upDirFileData.Name + upDirFileData.NameLen;
        upDirFileData.Attr = FILE_ATTRIBUTE_DIRECTORY;

        if (m_lastParentItemTime.dwLowDateTime != 0U && m_lastParentItemTime.dwHighDateTime != 0U)
        {
            // We have time information from the last ChangePath.
            upDirFileData.LastWrite = m_lastParentItemTime;
        }
        else
        {
            // Just use the current time.
            ::GetSystemTimeAsFileTime(&upDirFileData.LastWrite);
        }

        return true;
    }

    ////////////////////////////////////////////////////////////////////////////////
    // CFxPluginFSDataInterface

    CFxPluginFSDataInterface::CFxPluginFSDataInterface(CFxPluginFSInterface& owner)
        : m_owner(owner)
    {
    }

    CFxPluginFSDataInterface::~CFxPluginFSDataInterface()
    {
    }

    void WINAPI CFxPluginFSDataInterface::SetupView(
        BOOL leftPanel,
        CSalamanderViewAbstract* view,
        const char* archivePath,
        const CFileData* upperDir)
    {
        __super::SetupView(leftPanel, view, archivePath, upperDir);

        view->SetPluginSimpleIconCallback(&CFxPluginFSDataInterface::GetSimpleIconIndex);
    }

    int WINAPI CFxPluginFSDataInterface::GetSimpleIconIndex()
    {
        auto item = reinterpret_cast<CFxItem*>((*CFxPluginDataInterface::s_transferFileData)->PluginData);
        int iconIndex = item->GetSimpleIconIndex();
        return iconIndex;
    }

}; // namespace Fx

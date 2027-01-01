// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#include "session.h"
#include "sftputils.h"

// ****************************************************************************
// CPluginInterfaceForFS - FS factory + Change-Drive / Enter handling.
// ****************************************************************************

class CPluginFSInterface;

class CPluginInterfaceForFS : public CPluginInterfaceForFSAbstract
{
protected:
    int ActiveFSCount;

public:
    CPluginInterfaceForFS() { ActiveFSCount = 0; }
    int GetActiveFSCount() { return ActiveFSCount; }

    virtual CPluginFSInterfaceAbstract* WINAPI OpenFS(const char* fsName, int fsNameIndex);
    virtual void WINAPI CloseFS(CPluginFSInterfaceAbstract* fs);

    virtual void WINAPI ExecuteChangeDriveMenuItem(int panel);
    virtual BOOL WINAPI ChangeDriveMenuItemContextMenu(HWND parent, int panel, int x, int y,
                                                       CPluginFSInterfaceAbstract* pluginFS,
                                                       const char* pluginFSName, int pluginFSNameIndex,
                                                       BOOL isDetachedFS, BOOL& refreshMenu,
                                                       BOOL& closeMenu, int& postCmd, void*& postCmdParam);
    virtual void WINAPI ExecuteChangeDrivePostCommand(int panel, int postCmd, void* postCmdParam);
    virtual void WINAPI ExecuteOnFS(int panel, CPluginFSInterfaceAbstract* pluginFS,
                                    const char* pluginFSName, int pluginFSNameIndex,
                                    CFileData& file, int isDir);
    virtual BOOL WINAPI DisconnectFS(HWND parent, BOOL isInPanel, int panel,
                                     CPluginFSInterfaceAbstract* pluginFS,
                                     const char* pluginFSName, int pluginFSNameIndex);
    virtual void WINAPI ConvertPathToInternal(const char* fsName, int fsNameIndex, char* fsUserPart);
    virtual void WINAPI ConvertPathToExternal(const char* fsName, int fsNameIndex, char* fsUserPart);
    virtual void WINAPI EnsureShareExistsOnServer(int panel, const char* server, const char* share) {}
    // feature 528: interface 113 - long paths; both forms of a path are the same here
    virtual int WINAPI GetPathBufferSize() { return SAL_MAX_PATH_UTF8; }
    virtual BOOL WINAPI ConvertPathToInternalEx(const char* fsName, int fsNameIndex, char* fsUserPart, int size) { return TRUE; }
    virtual BOOL WINAPI ConvertPathToExternalEx(const char* fsName, int fsNameIndex, char* fsUserPart, int size) { return TRUE; }
};

// ****************************************************************************
// CPluginFSInterface - one live SFTP connection bound to a panel.
// The FS user-part has the form "user@host:port/remote/path".
// ****************************************************************************

class CPluginFSInterface : public CPluginFSInterfaceAbstract
{
protected:
    char Host[256];
    int Port;
    char User[256];
    // (feature 528: the object is always on the heap - OpenFS)
    char Path[SFTP_REMOTE_PATH_MAX + 1];               // current remote absolute path (POSIX, UTF-8)
    char LastFailedListPath[SFTP_REMOTE_PATH_MAX + 1]; // last path ListCurrentPath could not list
                                                       // (loop-breaker: ChangePath shortens it)

    CSFTPSession Session;
    CSFTPConnectParams Params;
    BOOL HasParams;    // Params filled from a bookmark/quick-connect
    BOOL FatalError;   // last connect attempt failed (no usable session)
    BOOL WasConnected; // feature 051 (U7): a session existed and was lost -> reconnect
    int LogUID;
    BOOL PathShown;     // feature 573: 'Path' is the folder whose listing the panel shows
    ULONGLONG GaveUpAt; // feature 573: when the user or a failure ended the last attempt (0 = it did not)

    // feature 573: the core answers a failed change of path by trying the former path, a shorter one ... at
    // once. None of these tries may wait for the same server again: the attempt is over.
    BOOL GaveUp()
    {
        GaveUpAt = GetTickCount64();
        return FALSE;
    }
    BOOL JustGaveUp() const { return GaveUpAt != 0 && GetTickCount64() - GaveUpAt < 500; }
    // feature 573: the change of path ended without an answer of the server. TRUE = the panel keeps the folder
    // and the listing it has ("the path was shortened to the former one": the core asks for nothing then).
    BOOL StayInPath(int mode, BOOL* pathWasCut, char* cutFileName);
    // refreshes the panel after an operation - not when the server gave no answer: the refresh would only wait
    // for it again
    void RefreshAfterOperation();
    // feature 575: a copy of a viewed file is not shown again: called after every operation and every refresh. All connections
    // to one server have the copies in common.
    void ForgetViews();
    static LONG ViewGeneration; // main thread only

public:
    CPluginFSInterface();
    virtual ~CPluginFSInterface();

    // sets the connection parameters (decrypted secrets) before the first
    // ChangePath; used by the connect flow
    void SetConnectParams(const CSFTPConnectParams* params);

    // builds "user@host:port/path" into 'buf'; feature 131: returns FALSE and leaves
    // 'buf' empty when it does not fit - a path is never cut, the caller refuses
    BOOL MakeUserPart(const char* path, char* buf, int bufSize);
    // like GetCurrentPath but honors the real buffer size; internal navigation
    // must not truncate a long remote path to MAX_PATH (CF-7)
    BOOL GetCurrentPathFull(char* buf, int bufSize);
    // feature 528: does the user part of 'path' on this server fit 'bufSize' bytes, the length of a
    // whole path (32,767 UTF-16 units with the file system's name) and a request to the server?
    static BOOL UserPartFits(const char* user, const char* host, int port, const char* path, int bufSize);
    // parses a user-part into host/port/user (256 bytes each) and '*path' - feature 528: a
    // pointer into 'userPart', or "/"; returns FALSE on syntax error
    static BOOL ParseUserPart(const char* userPart, char* host, int* port, char* user, const char** path);

    BOOL EnsureConnected(HWND parent, BOOL hurry = FALSE); // 'hurry': CSFTPConnectParams::Hurry
    // feature 140: ChangePath found the session lost - connects again, once per call
    BOOL ReconnectLostInChangePath(BOOL* reconnected, int mode);
    // feature 528: ChangePath / ChangePathEx; the new path fits 'pathBufSize' (GetCurrentPath(Ex))
    BOOL ChangePathInt(const char* userPart, char* cutFileName, int cutFileNameSize, BOOL* pathWasCut,
                       int mode, int pathBufSize);

    virtual BOOL WINAPI GetCurrentPath(char* userPart);
    virtual BOOL WINAPI GetFullName(CFileData& file, int isDir, char* buf, int bufSize);
    virtual BOOL WINAPI GetFullFSPath(HWND parent, const char* fsName, char* path, int pathSize, BOOL& success);
    virtual BOOL WINAPI GetRootPath(char* userPart);
    virtual BOOL WINAPI IsCurrentPath(int currentFSNameIndex, int fsNameIndex, const char* userPart);
    virtual BOOL WINAPI IsOurPath(int currentFSNameIndex, int fsNameIndex, const char* userPart);
    virtual BOOL WINAPI ChangePath(int currentFSNameIndex, char* fsName, int fsNameIndex,
                                   const char* userPart, char* cutFileName, BOOL* pathWasCut,
                                   BOOL forceRefresh, int mode);
    // feature 528: the methods of interface 113; each old method calls the new one with its old size
    virtual BOOL WINAPI GetCurrentPathEx(char* userPart, int userPartSize);
    virtual BOOL WINAPI GetRootPathEx(char* userPart, int userPartSize);
    virtual BOOL WINAPI ChangePathEx(int currentFSNameIndex, char* fsName, int fsNameIndex,
                                     const char* userPart, char* cutFileName, int cutFileNameSize,
                                     BOOL* pathWasCut, BOOL forceRefresh, int mode);
    virtual BOOL WINAPI QuickRenameEx(const char* fsName, int mode, HWND parent, CFileData& file,
                                      BOOL isDir, char* newName, int newNameSize, BOOL& cancel);
    virtual BOOL WINAPI CreateDirEx(const char* fsName, int mode, HWND parent, char* newName, int newNameSize, BOOL& cancel);
    virtual BOOL WINAPI CopyOrMoveFromFSEx(BOOL copy, int mode, const char* fsName, HWND parent,
                                           int panel, int selectedFiles, int selectedDirs,
                                           char* targetPath, int targetPathSize, BOOL& operationMask,
                                           BOOL& cancelOrHandlePath, HWND dropTarget);
    virtual BOOL WINAPI CopyOrMoveFromDiskToFSEx(BOOL copy, int mode, const char* fsName, HWND parent,
                                                 const char* sourcePath, SalEnumSelection2 next,
                                                 void* nextParam, int sourceFiles, int sourceDirs,
                                                 char* targetPath, int targetPathSize, BOOL* invalidPathOrCancel);
    virtual BOOL WINAPI ListCurrentPath(CSalamanderDirectoryAbstract* dir,
                                        CPluginDataInterfaceAbstract*& pluginData,
                                        int& iconsType, BOOL forceRefresh);
    virtual BOOL WINAPI TryCloseOrDetach(BOOL forceClose, BOOL canDetach, BOOL& detach, int reason);
    virtual void WINAPI Event(int event, DWORD param);
    virtual void WINAPI ReleaseObject(HWND parent);
    virtual DWORD WINAPI GetSupportedServices();
    virtual BOOL WINAPI GetChangeDriveOrDisconnectItem(const char* fsName, char*& title, HICON& icon, BOOL& destroyIcon);
    virtual HICON WINAPI GetFSIcon(BOOL& destroyIcon);
    virtual void WINAPI GetDropEffect(const char* srcFSPath, const char* tgtFSPath,
                                      DWORD allowedEffects, DWORD keyState, DWORD* dropEffect);
    virtual void WINAPI GetFSFreeSpace(CQuadWord* retValue);
    virtual BOOL WINAPI GetNextDirectoryLineHotPath(const char* text, int pathLen, int& offset);
    virtual void WINAPI CompleteDirectoryLineHotPath(char* path, int pathBufSize);
    virtual BOOL WINAPI GetPathForMainWindowTitle(const char* fsName, int mode, char* buf, int bufSize);
    virtual void WINAPI ShowInfoDialog(const char* fsName, HWND parent);
    virtual BOOL WINAPI ExecuteCommandLine(HWND parent, char* command, int& selFrom, int& selTo);
    virtual BOOL WINAPI QuickRename(const char* fsName, int mode, HWND parent, CFileData& file,
                                    BOOL isDir, char* newName, BOOL& cancel);
    virtual void WINAPI AcceptChangeOnPathNotification(const char* fsName, const char* path, BOOL includingSubdirs);
    virtual BOOL WINAPI CreateDir(const char* fsName, int mode, HWND parent, char* newName, BOOL& cancel);
    virtual void WINAPI ViewFile(const char* fsName, HWND parent,
                                 CSalamanderForViewFileOnFSAbstract* salamander, CFileData& file);
    virtual BOOL WINAPI Delete(const char* fsName, int mode, HWND parent, int panel,
                               int selectedFiles, int selectedDirs, BOOL& cancelOrError);
    virtual BOOL WINAPI CopyOrMoveFromFS(BOOL copy, int mode, const char* fsName, HWND parent,
                                         int panel, int selectedFiles, int selectedDirs,
                                         char* targetPath, BOOL& operationMask,
                                         BOOL& cancelOrHandlePath, HWND dropTarget);
    virtual BOOL WINAPI CopyOrMoveFromDiskToFS(BOOL copy, int mode, const char* fsName, HWND parent,
                                               const char* sourcePath, SalEnumSelection2 next,
                                               void* nextParam, int sourceFiles, int sourceDirs,
                                               char* targetPath, BOOL* invalidPathOrCancel);
    virtual BOOL WINAPI ChangeAttributes(const char* fsName, HWND parent, int panel,
                                         int selectedFiles, int selectedDirs);
    virtual void WINAPI ShowProperties(const char* fsName, HWND parent, int panel, int selectedFiles, int selectedDirs) {}
    virtual void WINAPI ContextMenu(const char* fsName, HWND parent, int menuX, int menuY, int type,
                                    int panel, int selectedFiles, int selectedDirs);
    virtual BOOL WINAPI HandleMenuMsg(UINT uMsg, WPARAM wParam, LPARAM lParam, LRESULT* plResult) { return FALSE; }
    virtual BOOL WINAPI OpenFindDialog(const char* fsName, int panel) { return FALSE; }
    virtual void WINAPI OpenActiveFolder(const char* fsName, HWND parent) {}
    virtual void WINAPI GetAllowedDropEffects(int mode, const char* tgtFSPath, DWORD* allowedEffects);
    virtual BOOL WINAPI GetNoItemsInPanelText(char* textBuf, int textBufSize) { return FALSE; }
    virtual void WINAPI ShowSecurityInfo(HWND parent) {}
};

extern CPluginInterfaceForFS InterfaceForFS;

// launches the Connect dialog and opens the chosen server in 'panel'
void ConnectSFTPServer(HWND parent, int panel);

// performs a path change queued by ExecuteCommandLine (runs from ExecuteMenuItem,
// outside any FS-interface method, where ChangePanelPathToPluginFS is legal)
void ExecuteDeferredCd();

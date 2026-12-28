// SPDX-FileCopyrightText: 2023 Open Salamander Authors
// SPDX-License-Identifier: GPL-2.0-or-later

/*
	Salamander Plugin Development Framework
	
	Copyright (c) 2015 Milan Kase <manison@manison.cz>
	Copyright (c) 2015 Open Salamander Authors
	
	fxfs.h
	Contains classes for developing Salamander file system plugins.
*/

#pragma once

#include "globals.h"
#include "fx.h"
#include "../../common/salnameorder.h" // feature 562: names are compared as Windows compares them

extern "C" CPluginInterfaceAbstract* WINAPI SalamanderPluginEntry(_In_::CSalamanderPluginEntryAbstract* salamander);

namespace Fx
{

    class CFxPathComponentToken;

    class CFxPath : public CFxString
    {
    protected:
        CFxPath()
        {
        }

        CFxPath(const CFxString::XCHAR* userPart)
            : CFxString(userPart)
        {
        }

        CFxPath(const CFxString& path)
            : CFxString(path)
        {
        }

    public:
        virtual void WINAPI SetRoot() = 0;

        virtual HRESULT WINAPI Canonicalize() = 0;

        virtual void WINAPI ExcludeTrailingSeparator() = 0;

        virtual void WINAPI IncludeTrailingSeparator() = 0;

        virtual bool WINAPI IsRooted() const = 0;

        /// 'lastComponent' gets the name whole, or "" when it does not fit (feature 528).
        virtual bool WINAPI CutLastComponent(PTSTR lastComponent, int lastComponentMaxSize) = 0;

        bool WINAPI CutLastComponent()
        {
            return CutLastComponent(nullptr, 0);
        }

        virtual bool WINAPI GetNextPathComponent(_Inout_ CFxPathComponentToken& token) = 0;

        virtual bool WINAPI Equals(const CFxPath::XCHAR* path1, const CFxPath::XCHAR* path2) const = 0;

        virtual bool WINAPI EqualsLen(const CFxPath::XCHAR* path1, const CFxPath::XCHAR* path2, int len) const = 0;

        virtual bool WINAPI Equals(const CFxPath::XCHAR* otherPath) const
        {
            return Equals(GetString(), otherPath);
        }
    };

    /// Feature 528: copies a text whole; when it does not fit, 'buf' gets "" and the result is false.
    bool WINAPI FxCopyWhole(_Out_writes_(size) PTSTR buf, int size, PCTSTR text);

    /// Feature 528: a path for a message box: whole up to about 1000 bytes, a longer one with "..." in
    /// its middle (whole UTF-8 characters) - a box with 32,767 characters would not fit any screen.
    CFxString WINAPI FxPathForMessage(PCTSTR path);

    void WINAPI FxPathAltSepToSepAndRemoveDups(
        CFxPath::XCHAR* path,
        CFxPath::XCHAR sep,
        CFxPath::XCHAR altSep);

    class CFxPathComponentToken
    {
    protected:
        CFxPath* m_path;
        int m_tokenStart;
        int m_tokenLength;

        friend class CFxPath;

    public:
        CFxPathComponentToken()
            : m_path(nullptr),
              m_tokenStart(-1),
              m_tokenLength(0)
        {
        }

        CFxString WINAPI GetComponent() const
        {
            _ASSERTE(m_path != nullptr);
            _ASSERTE(m_tokenStart >= 0);
            _ASSERTE(m_tokenLength > 0);
            return m_path->Mid(m_tokenStart, m_tokenLength);
        }

        /// Feature 562: the same name as Windows sees it (feature 092). A code-page comparison of the
        /// UTF-8 bytes took "\xC3\x8A" and "\xC3\x9A" (two accented letters) for one.
        bool WINAPI ComponentEquals(const CFxString& component) const
        {
            CFxString own = GetComponent();
            return !!SalNameOrderEqualCI(component.GetString(), component.GetLength(), own.GetString(), own.GetLength());
        }

        /// The name in the form the file system has it; its length in bytes may differ.
        void WINAPI ReplaceComponent(const CFxString& component)
        {
            _ASSERTE(!component.IsEmpty());
            _ASSERTE(m_path != nullptr);
            _ASSERTE(m_tokenStart >= 0);
            CFxString path = m_path->Left(m_tokenStart) + component + m_path->Mid(m_tokenStart + m_tokenLength);
            m_path->SetString(path);
            m_tokenLength = component.GetLength();
        }

        int WINAPI GetTokenEnd() const
        {
            _ASSERTE(m_path != nullptr);
            _ASSERTE(m_tokenStart >= 0);
            return m_tokenStart + m_tokenLength;
        }
    };

    template <typename TTraits>
    class TFxPath : public CFxPath
    {
    private:
        class CFxPathComponentTokenFriend : public CFxPathComponentToken
        {
            friend class TFxPath<TTraits>;
        };

    public:
        typedef TTraits TTraits;

        TFxPath()
        {
        }

        TFxPath(const CFxPath::XCHAR* userPart)
            : CFxPath(userPart)
        {
        }

        TFxPath(const CFxString& path)
            : CFxString(path)
        {
        }

        virtual void WINAPI SetRoot() override
        {
            SetString(TTraits::RootPath);
        }

        virtual HRESULT WINAPI Canonicalize() override
        {
            // Remove whitespace characters from the beginning and from
            // the end of the path.
            Trim();

            // Change alternative path separator (forward slash) to the regular
            // separator (backslash) and remove duplicate separators.
            FxPathAltSepToSepAndRemoveDups(GetBuffer(), TTraits::PathSeparator, TTraits::AltPathSeparator);
            ReleaseBuffer();

            // Remove the slash from the end of the path (only keep it for the root path).
            ExcludeTrailingSeparator();

            // Ensure that the path is rooted.
            bool startsWithRoot = IsRooted();
            if (!startsWithRoot && !TTraits::AllowRelativePaths)
            {
                Insert(0, TTraits::RootPath);
                startsWithRoot = true;
            }

            // Remove navigation components . and ..
            if (TTraits::UseDotAndDotDotSemantics)
            {
                _ASSERTE(TTraits::PathSeparator == '\\');
                // SalRemovePointsFromPath removes . and .. components.
                // The method wants pointer *after* the root.
                int skip = startsWithRoot ? TTraits::RootPathLen : 0;
                BOOL removedOk = SalamanderGeneral->SalRemovePointsFromPath(GetBuffer() + skip);
                ReleaseBuffer();
                if (!removedOk)
                {
                    return FX_E_BAD_PATHNAME;
                }
            }

            return S_OK;
        }

        virtual void WINAPI ExcludeTrailingSeparator() override
        {
            int len = GetLength();
            if (len > 0)
            {
                CFxPath::XCHAR c = GetAt(len - 1);
                if ((c == TTraits::PathSeparator || c == TTraits::AltPathSeparator) && len > 1)
                {
                    Truncate(len - 1);
                }
            }
        }

        virtual void WINAPI IncludeTrailingSeparator() override
        {
            int len = GetLength();
            if (len > 0)
            {
                CFxPath::XCHAR c = GetAt(len - 1);
                if (c == TTraits::PathSeparator)
                {
                    // Already contains path separator.
                    return;
                }
                else if (c == TTraits::AltPathSeparator)
                {
                    // Change alternative path separator to the regular one.
                    SetAt(len - 1, TTraits::PathSeparator);
                    return;
                }
            }

            // No separator, append one.
            AppendChar(TTraits::PathSeparator);
        }

        virtual bool WINAPI IsRooted() const override
        {
            if (TTraits::RootPathLen == 0)
            {
                return true;
            }
            else if (TTraits::RootPathLen == 1)
            {
                return GetLength() > 0 && GetAt(0) == TTraits::PathSeparator;
            }
            else
            {
                _ASSERTE(TTraits::RootPathLen > 1);
                return Find(TTraits::RootPath) == 0;
            }
        }

        virtual bool WINAPI CutLastComponent(PTSTR lastComponent, int lastComponentMaxSize) override
        {
            ExcludeTrailingSeparator();

            int lastSep = ReverseFind(TTraits::PathSeparator);
            if (lastSep < 0)
            {
                return false;
            }

            int len = GetLength();
            if (lastSep + 1 == len)
            {
                // There's nothing after the last separator, we're at root.
                return false;
            }

            if (lastComponent != nullptr)
            {
                FxCopyWhole(lastComponent, lastComponentMaxSize, GetString() + lastSep + 1);
            }

            if (lastSep == 0)
            {
                // Do not truncate the root.
                ++lastSep;
            }

            Truncate(lastSep);

            return true;
        }

        virtual bool WINAPI GetNextPathComponent(_Inout_ CFxPathComponentToken& token_) override
        {
            CFxPathComponentTokenFriend& token = *static_cast<CFxPathComponentTokenFriend*>(&token_);
            _ASSERTE(token.m_path == this || token.m_path == nullptr);
            token.m_path = this;

            int len = GetLength();
            int startIndex = token.m_tokenStart + token.m_tokenLength;
            int separatorIndex;
            bool found = true;

            do
            {
                // Start right after the previous token.
                ++startIndex;
                if (startIndex >= len)
                {
                    separatorIndex = -1;
                    found = false;
                    break;
                }

                separatorIndex = Find(TTraits::PathSeparator, startIndex);
            } while (separatorIndex >= 0 && separatorIndex == startIndex);

            // Skip the separator.
            token.m_tokenStart = startIndex;
            token.m_tokenLength = (separatorIndex < 0 ? len : separatorIndex) - token.m_tokenStart;

            _ASSERTE(token.m_tokenLength > 0 || !found);

            return found;
        }

        virtual bool WINAPI Equals(const CFxPath::XCHAR* path1, const CFxPath::XCHAR* path2) const override
        {
            int res;

            if (TTraits::CaseSensitive)
            {
                res = StrTraits::StringCompare(path1, path2);
            }
            else
            {
                return !!SalNameOrderEqualCI(path1, (int)_tcslen(path1), path2, (int)_tcslen(path2)); // feature 562
            }

            return res == 0;
        }

        virtual bool WINAPI EqualsLen(const CFxPath::XCHAR* path1, const CFxPath::XCHAR* path2, int len) const override
        {
            int res;

            _ASSERTE(len >= 0);

            if (TTraits::CaseSensitive)
            {
                res = StrCmpN(path1, path2, len);
            }
            else
            {
                return !!SalNameOrderEqualCI(path1, (int)strnlen(path1, len), path2, (int)strnlen(path2, len)); // feature 562
            }

            return res == 0;
        }
    };

    class CFxStandardPathTraitsBase
    {
    public:
        static const CFxPath::XCHAR PathSeparator = '\\';
        static const CFxPath::XCHAR AltPathSeparator = '/';
        static const CFxPath::XCHAR RootPath[];
        static const int RootPathLen = 1;

        /// Whether . and .. are recognized as current dir and up dir respectively.
        static const bool UseDotAndDotDotSemantics = true;
    };

    class CFxStandardPathTraits : public CFxStandardPathTraitsBase
    {
    public:
        static const bool AllowRelativePaths = false;
        static const bool CaseSensitive = false;
    };

    typedef TFxPath<CFxStandardPathTraits> CFxStandardPath;

    class CFxPluginInterfaceForFS : public CPluginInterfaceForFSAbstract
    {
    protected:
        CFxPluginInterface& m_owner;

        CFxPluginInterfaceForFS(CFxPluginInterface& owner);

        virtual void WINAPI RetrieveAssignedFSName() = 0;

        // RetrieveAssignedName can only be called from SalamanderPluginEntry.
        friend CPluginInterfaceAbstract* WINAPI ::SalamanderPluginEntry(_In_ CSalamanderPluginEntryAbstract* salamander);

    public:
        virtual ~CFxPluginInterfaceForFS();

        virtual PCTSTR WINAPI GetSuggestedFSName() const = 0;

        virtual PCTSTR WINAPI GetAssignedFSName() const = 0;

        CFxPluginInterface& GetOwner()
        {
            return m_owner;
        }

        /* CPluginInterfaceForFSAbstract */

        virtual void WINAPI ExecuteChangeDriveMenuItem(int panel) override;

        virtual BOOL WINAPI ChangeDriveMenuItemContextMenu(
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
            void*& postCmdParam) override;

        virtual void WINAPI ExecuteChangeDrivePostCommand(int panel, int postCmd, void* postCmdParam) override;

        virtual void WINAPI ExecuteOnFS(
            int panel,
            CPluginFSInterfaceAbstract* pluginFS,
            const char* pluginFSName,
            int pluginFSNameIndex,
            CFileData& file,
            int isDir) override;

        virtual BOOL WINAPI DisconnectFS(
            HWND parent,
            BOOL isInPanel,
            int panel,
            CPluginFSInterfaceAbstract* pluginFS,
            const char* pluginFSName,
            int pluginFSNameIndex) override;

        virtual void WINAPI ConvertPathToInternal(
            const char* fsName,
            int fsNameIndex,
            char* fsUserPart) override;

        virtual void WINAPI ConvertPathToExternal(
            const char* fsName,
            int fsNameIndex,
            char* fsUserPart) override;

        virtual void WINAPI EnsureShareExistsOnServer(int panel, const char* server, const char* share) override;

        // feature 528 (interface 113): paths of any length; the conversions change nothing
        virtual int WINAPI GetPathBufferSize() override { return SAL_MAX_PATH_UTF8; }
        virtual BOOL WINAPI ConvertPathToInternalEx(const char* fsName, int fsNameIndex, char* fsUserPart, int size) override { return TRUE; }
        virtual BOOL WINAPI ConvertPathToExternalEx(const char* fsName, int fsNameIndex, char* fsUserPart, int size) override { return TRUE; }
    };

    template <class TFS>
    class TFxPluginInterfaceForFS : public CFxPluginInterfaceForFS
    {
    public:
        typedef TFS TPluginFSInterface;

    private:
        int m_cActiveFS;

    protected:
        TFxPluginInterfaceForFS(CFxPluginInterface& owner)
            : CFxPluginInterfaceForFS(owner)
        {
            m_cActiveFS = 0;
        }

        virtual void WINAPI RetrieveAssignedFSName() override
        {
            TPluginFSInterface::RetrieveAssignedName();
        }

        virtual CPluginFSInterfaceAbstract* WINAPI CreateFS(const char* fsName, int fsNameIndex)
        {
            UNREFERENCED_PARAMETER(fsName);
            UNREFERENCED_PARAMETER(fsNameIndex);
            return new TPluginFSInterface(*this);
        }

    public:
        virtual ~TFxPluginInterfaceForFS()
        {
            _ASSERTE(m_cActiveFS == 0);
        }

        virtual PCTSTR WINAPI GetSuggestedFSName() const override
        {
            return TPluginFSInterface::SUGGESTED_NAME;
        }

        virtual PCTSTR WINAPI GetAssignedFSName() const override
        {
            return TPluginFSInterface::GetAssignedName();
        }

        /* CPluginInterfaceForFSAbstract */

        virtual CPluginFSInterfaceAbstract* WINAPI OpenFS(const char* fsName, int fsNameIndex) override
        {
            auto tfs = CreateFS(fsName, fsNameIndex);
            ++m_cActiveFS;
            return tfs;
        }

        virtual void WINAPI CloseFS(CPluginFSInterfaceAbstract* fs) override
        {
            _ASSERTE(fs != nullptr);

            // Typecast to call the correct destructor.
            auto tfs = static_cast<TPluginFSInterface*>(fs);
            delete tfs;

            --m_cActiveFS;
        }
    };

    class CFxPluginFSInterface : public CPluginFSInterfaceAbstract
    {
    private:
        CFxPath* m_currentPath;

        CFxItemEnumerator* m_currentPathEnumerator;

        bool m_calledFromDisconnectDialog;

        FILETIME m_lastParentItemTime;

        // Feature 434: the path whose ListCurrentPath failed and the device's error; the next
        // ChangePath takes it and shortens that path (spl_fs.h contract), or the core's
        // change-and-list loop asked for the same path forever (the program hung).
        CFxPath* m_failedListPath;
        HRESULT m_failedListHr;

        void WINAPI ClearFailedListing();
        void WINAPI RecordFailedListing(HRESULT hr);

        void WINAPI ExecuteOnFS(CFileData& file, int isDir);

        // feature 528: ChangePath and ChangePathEx; 'pathBufSize' = the size the entered path must fit
        BOOL WINAPI ChangePathInt(
            const char* userPart,
            char* cutFileName,
            int cutFileNameSize,
            BOOL* pathWasCut,
            BOOL forceRefresh,
            int mode,
            int pathBufSize);

        friend class CFxPluginInterfaceForFS;

    protected:
        CFxPluginInterfaceForFS& m_owner;

        CFxPluginFSInterface(CFxPluginInterfaceForFS& owner);

        void WINAPI ShowChangePathError(PCTSTR path, HRESULT hr);
        void WINAPI ShowChangePathError(PCTSTR path, PCTSTR error);

        /// Feature 562: the text of an error of this file system (UTF-8 or of the language module).
        virtual void WINAPI GetErrorText(HRESULT hr, CFxString& text) const;

        void WINAPI SetCurrentPath(CFxPath* path);
        void WINAPI SetCurrentPathEnumerator(CFxItemEnumerator* enumerator);

        void WINAPI SetCurrentPathEnumerator(CFxPath* path, CFxItemEnumerator* enumerator)
        {
            SetCurrentPath(path);
            SetCurrentPathEnumerator(enumerator);
        }

        const CFxPath& WINAPI GetCurrentPath() const
        {
            return *m_currentPath;
        }

        bool WINAPI HasCurrentPath() const // feature 433
        {
            return m_currentPath != nullptr;
        }

        bool WINAPI IsCalledFromDisconnectDialog() const
        {
            return m_calledFromDisconnectDialog;
        }

        void WINAPI ChangeDirectory(PCTSTR newPath, PCTSTR focusedName = nullptr);

        /* Overridables */

        /// Returns enumerator for the current path.
        virtual HRESULT WINAPI GetEnumeratorForCurrentPath(_Out_ CFxItemEnumerator*& enumerator, bool forceRefresh);

        /// \param wantedChild Feature 562: the only child the caller needs (a folder on the way to
        ///        another one); the enumerator may end with it. NULL = the whole folder.
        virtual HRESULT WINAPI GetChildEnumerator(
            _Out_ CFxItemEnumerator*& enumerator,
            CFxItem* parentItem,
            int level,
            PCTSTR wantedChild,
            bool forceRefresh) = 0;

        /// \param enumerator The whole folder 'path' names, or NULL when the method fails.
        /// \param pathCutIndex When the method fails: the end of the part of the path that is wrong
        ///        (not found, a file, a folder that cannot be listed); 0 = the top level itself.
        /// \param parentItemTime The time of the folder (for the up-dir item), or zero.
        /// \remarks The method may update the path - e.g. letter casing.
        virtual HRESULT WINAPI GetEnumeratorForPath(
            _Out_ CFxItemEnumerator*& enumerator,
            _Inout_ CFxPath& path,
            _Out_ int& pathCutIndex,
            _Out_ FILETIME& parentItemTime,
            bool forceRefresh);

        virtual IFxItemConverter* WINAPI GetConverter() const;

        /// Factory method to create CPluginDataInterfaceAbstract.
        virtual CFxPluginDataInterface* WINAPI CreatePluginData(CFxItemEnumerator* enumerator);

        virtual CFxPath* WINAPI CreatePath(const CFxPath::XCHAR* userPart) = 0;

        virtual bool WINAPI IsUpDirNeededForCurrentPath();

        virtual void WINAPI ExecuteUpDir();

        virtual void WINAPI ExecuteItem(CFxItem& item);

        virtual bool WINAPI GetFileDataForUpDir(_Out_ CFileData& upDirFileData);

    public:
        virtual ~CFxPluginFSInterface();

        /* CPluginFSInterfaceAbstract */

        virtual BOOL WINAPI IsCurrentPath(int currentFSNameIndex, int fsNameIndex, const char* userPart) override;

        virtual BOOL WINAPI IsOurPath(int currentFSNameIndex, int fsNameIndex, const char* userPart) override;

        virtual BOOL WINAPI GetRootPath(char* userPart) override;

        virtual BOOL WINAPI GetCurrentPath(char* userPart) override;

        virtual BOOL WINAPI ChangePath(
            int currentFSNameIndex,
            char* fsName,
            int fsNameIndex,
            const char* userPart,
            char* cutFileName,
            BOOL* pathWasCut,
            BOOL forceRefresh,
            int mode) override;

        // feature 528 (interface 113): the same with the size of the buffers
        virtual BOOL WINAPI GetCurrentPathEx(char* userPart, int userPartSize) override;

        virtual BOOL WINAPI GetRootPathEx(char* userPart, int userPartSize) override;

        virtual BOOL WINAPI ChangePathEx(
            int currentFSNameIndex,
            char* fsName,
            int fsNameIndex,
            const char* userPart,
            char* cutFileName,
            int cutFileNameSize,
            BOOL* pathWasCut,
            BOOL forceRefresh,
            int mode) override;

        virtual BOOL WINAPI ListCurrentPath(
            CSalamanderDirectoryAbstract* dir,
            CPluginDataInterfaceAbstract*& pluginData,
            int& iconsType,
            BOOL forceRefresh) override;

        virtual HICON WINAPI GetFSIcon(BOOL& destroyIcon) override;

        virtual BOOL WINAPI GetFullName(CFileData& file, int isDir, char* buf, int bufSize) override;

        virtual BOOL WINAPI GetFullFSPath(
            HWND parent,
            const char* fsName,
            char* path,
            int pathSize,
            BOOL& success) override;

        virtual BOOL WINAPI TryCloseOrDetach(BOOL forceClose, BOOL canDetach, BOOL& detach, int reason) override;

        virtual void WINAPI Event(int event, DWORD param) override;

        virtual void WINAPI ReleaseObject(HWND parent) override;

        virtual BOOL WINAPI GetChangeDriveOrDisconnectItem(
            const char* fsName,
            char*& title,
            HICON& icon,
            BOOL& destroyIcon) override;

        virtual void WINAPI GetDropEffect(
            const char* srcFSPath,
            const char* tgtFSPath,
            DWORD allowedEffects,
            DWORD keyState,
            DWORD* dropEffect) override;

        virtual void WINAPI GetFSFreeSpace(CQuadWord* retValue) override;

        virtual BOOL WINAPI GetNextDirectoryLineHotPath(const char* text, int pathLen, int& offset) override;

        virtual void WINAPI CompleteDirectoryLineHotPath(char* path, int pathBufSize) override;

        virtual BOOL WINAPI GetPathForMainWindowTitle(const char* fsName, int mode, char* buf, int bufSize) override;

        virtual void WINAPI ShowInfoDialog(const char* fsName, HWND parent) override;

        virtual BOOL WINAPI ExecuteCommandLine(HWND parent, char* command, int& selFrom, int& selTo) override;

        virtual BOOL WINAPI QuickRename(
            const char* fsName,
            int mode,
            HWND parent,
            CFileData& file,
            BOOL isDir,
            char* newName,
            BOOL& cancel) override;

        virtual void WINAPI AcceptChangeOnPathNotification(
            const char* fsName,
            const char* path,
            BOOL includingSubdirs) override;

        virtual BOOL WINAPI CreateDir(
            const char* fsName,
            int mode,
            HWND parent,
            char* newName,
            BOOL& cancel) override;

        virtual void WINAPI ViewFile(
            const char* fsName,
            HWND parent,
            CSalamanderForViewFileOnFSAbstract* salamander,
            CFileData& file) override;

        virtual BOOL WINAPI Delete(
            const char* fsName,
            int mode,
            HWND parent,
            int panel,
            int selectedFiles,
            int selectedDirs,
            BOOL& cancelOrError) override;

        virtual BOOL WINAPI CopyOrMoveFromFS(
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
            HWND dropTarget) override;

        virtual BOOL WINAPI CopyOrMoveFromDiskToFS(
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
            BOOL* invalidPathOrCancel) override;

        virtual BOOL WINAPI ChangeAttributes(
            const char* fsName,
            HWND parent,
            int panel,
            int selectedFiles,
            int selectedDirs) override;

        virtual void WINAPI ShowProperties(
            const char* fsName,
            HWND parent,
            int panel,
            int selectedFiles,
            int selectedDirs) override;

        virtual void WINAPI ContextMenu(
            const char* fsName,
            HWND parent,
            int menuX,
            int menuY,
            int type,
            int panel,
            int selectedFiles,
            int selectedDirs) override;

        virtual BOOL WINAPI HandleMenuMsg(
            UINT uMsg,
            WPARAM wParam,
            LPARAM lParam,
            LRESULT* plResult) override;

        virtual BOOL WINAPI OpenFindDialog(const char* fsName, int panel) override;

        virtual void WINAPI OpenActiveFolder(const char* fsName, HWND parent) override;

        virtual void WINAPI GetAllowedDropEffects(int mode, const char* tgtFSPath, DWORD* allowedEffects) override;

        virtual BOOL WINAPI GetNoItemsInPanelText(char* textBuf, int textBufSize) override;

        virtual void WINAPI ShowSecurityInfo(HWND parent) override;
    };

    class CFxPluginFSDataInterface : public CFxPluginDataInterface
    {
    protected:
        CFxPluginFSInterface& m_owner;

    private:
        static int WINAPI GetSimpleIconIndex();

    public:
        CFxPluginFSDataInterface(CFxPluginFSInterface& owner);

        virtual ~CFxPluginFSDataInterface();

        /* CFxPluginDataInterface Overrides */

        virtual void WINAPI SetupView(
            BOOL leftPanel,
            CSalamanderViewAbstract* view,
            const char* archivePath,
            const CFileData* upperDir) override;
    };

    template <class TFS, class TPath = CFxStandardPath>
    class TFxPluginFSInterface : public CFxPluginFSInterface
    {
    private:
        /**
		Name of the filesystem assigned to us by Salamander
		(need not to be the same as suggested name).
	*/
        static TCHAR s_szAssignedFSName[MAX_PATH];
        static unsigned s_cchAssignedFSName;

        static void RetrieveAssignedName()
        {
            _ASSERTE(SalamanderGeneral != nullptr);
            SalamanderGeneral->GetPluginFSName(s_szAssignedFSName, 0);
            s_cchAssignedFSName = static_cast<unsigned>(_tcslen(s_szAssignedFSName));
        }

        friend class TFxPluginInterfaceForFS<TFS>;

    protected:
        virtual CFxPath* WINAPI CreatePath(const CFxPath::XCHAR* userPart) override
        {
            return new TPath(userPart);
        }

    public:
        typedef TPath TPath;

        TFxPluginFSInterface(CFxPluginInterfaceForFS& owner)
            : CFxPluginFSInterface(owner)
        {
        }

        virtual ~TFxPluginFSInterface()
        {
        }

        static PCSTR GetAssignedName()
        {
            return s_szAssignedFSName;
        }

        /* CPluginFSInterfaceAbstract */

        virtual DWORD WINAPI GetSupportedServices() override
        {
            return static_cast<TFS*>(this)->SUPPORTED_SERVICES |
                   FS_SERVICE_GETFSICON; // GetFSIcon provided by the framework
        }

        virtual BOOL WINAPI GetRootPathEx(char* userPart, int userPartSize) override // GetRootPath calls it (feature 528)
        {
            return FxCopyWhole(userPart, userPartSize, TPath::TTraits::RootPath);
        }
    };

    template <typename TFS, typename TPath = CFxStandardPath>
    TCHAR TFxPluginFSInterface<TFS, TPath>::s_szAssignedFSName[MAX_PATH];

    template <typename TFS, typename TPath = CFxStandardPath>
    unsigned TFxPluginFSInterface<TFS, TPath>::s_cchAssignedFSName;

}; // namespace Fx

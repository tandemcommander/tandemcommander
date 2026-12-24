// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

// Feature 520: the compiler refuses code-page Windows file calls in the core.
//
// The core keeps every path and name as UTF-8 (precisely WTF-8, feature 066) but is built without
// UNICODE, so an un-suffixed CreateFile(path) is CreateFileA: Windows reads the UTF-8 bytes as
// code-page letters and names another file. Such a call worked with ASCII names and failed only with
// accented, Chinese or long names - every earlier fix of this class came after it was found.
//
// This header marks the code-page ("A") variant of every Windows function that takes or returns a
// path, a file name or a module name as deprecated and makes any use of such a name - a direct call,
// a call through the un-suffixed macro, an address taken - error C4995. Use the wide function or a
// wrapper (src/common/salfileio.h, SalSetCurrentDirectoryU8, SalGetFolderPathU8, SalGetEnvVarU8, ...).
//
// The only exceptions are marked on the line before the call:
//
//     #pragma warning(suppress : 4995) // code-page call: <reason; the backlog item when one exists>
//
// tools/check_cp_calls.py lists them (--list), refuses a mark without a reason and every other way to
// switch C4995 off, and reports what the compiler cannot see (code-page flags such as SHCNF_PATH, a listed
// name taken with GetProcAddress, shlwapi path queries). Its --negative-control proves that one added
// call fails the build.
//
// Included last by src/precomp.h: after every Windows header, so that no later include re-declares a
// listed name (a declaration after the mark is itself a use). Since feature 521 also by the precomp.h
// of every shipped plug-in, of the helper fcremote and of the shell extension, and by the plug-in
// sources compiled without a precompiled header (tcgitaskpass.cpp, mdview's remotefetch.cpp, shexreg.c).
// It is not part of the plug-in SDK: plug-ins of other authors are not affected. Functions of headers the core includes
// only in some sources (psapi.h, shlwapi.h) are therefore not listed here; the check covers the shlwapi
// path functions by text. Not listed either: environment variables, kernel-object names, window texts.

#pragma once

#include <windows.h>
#include <shellapi.h>
#include <shlobj.h>
#include <commdlg.h>
#include <commctrl.h>
#include <winver.h>
#include <winnetwk.h>
#include <aclapi.h>
#include "htmlhelp.h" // src/plugins/shared: the help file's path (feature 520, review 1)

// --- files and folders -------------------------------------------------------------------------
#pragma deprecated(CreateFileA, OpenFile, _lopen, _lcreat)
#pragma deprecated(FindFirstFileA, FindFirstFileExA, FindNextFileA)
#pragma deprecated(DeleteFileA, MoveFileA, MoveFileExA, MoveFileWithProgressA, CopyFileA, CopyFileExA)
#pragma deprecated(ReplaceFileA, CreateHardLinkA, CreateSymbolicLinkA)
#pragma deprecated(CreateDirectoryA, CreateDirectoryExA, RemoveDirectoryA)
#pragma deprecated(GetFileAttributesA, GetFileAttributesExA, SetFileAttributesA)
#pragma deprecated(GetFullPathNameA, GetShortPathNameA, GetLongPathNameA, GetFinalPathNameByHandleA)
#pragma deprecated(SetCurrentDirectoryA, GetCurrentDirectoryA, GetTempPathA, GetTempFileNameA)
#pragma deprecated(GetCompressedFileSizeA, SetFileShortNameA, GetBinaryTypeA, SearchPathA)
#pragma deprecated(FindFirstChangeNotificationA)
#pragma deprecated(EncryptFileA, DecryptFileA, FileEncryptionStatusA, OpenEncryptedFileRawA)
#pragma deprecated(CreateFileTransactedA, CreateDirectoryTransactedA, RemoveDirectoryTransactedA)
#pragma deprecated(DeleteFileTransactedA, MoveFileTransactedA, CopyFileTransactedA, FindFirstFileTransactedA)
#pragma deprecated(GetFileAttributesTransactedA, SetFileAttributesTransactedA, GetFullPathNameTransactedA)
#pragma deprecated(GetLongPathNameTransactedA, GetCompressedFileSizeTransactedA)
#pragma deprecated(CreateHardLinkTransactedA, CreateSymbolicLinkTransactedA)
#pragma deprecated(CheckNameLegalDOS8Dot3A, VerFindFileA, VerInstallFileA)
#pragma deprecated(GetFileSecurityA, SetFileSecurityA, GetNamedSecurityInfoA, SetNamedSecurityInfoA)
#pragma deprecated(TreeSetNamedSecurityInfoA, GetInheritanceSourceA, GetTempPath2A, GetDiskSpaceInformationA)
#pragma deprecated(BeginUpdateResourceA, CreateActCtxA, OpenBackupEventLogA, BackupEventLogA)

// --- volumes and drives ------------------------------------------------------------------------
#pragma deprecated(GetDiskFreeSpaceA, GetDiskFreeSpaceExA, GetVolumeInformationA, SetVolumeLabelA)
#pragma deprecated(GetDriveTypeA, GetLogicalDriveStringsA, QueryDosDeviceA, DefineDosDeviceA)
#pragma deprecated(GetVolumeNameForVolumeMountPointA, GetVolumePathNameA, GetVolumePathNamesForVolumeNameA)
#pragma deprecated(SetVolumeMountPointA, DeleteVolumeMountPointA, FindFirstVolumeA, FindNextVolumeA)
#pragma deprecated(FindFirstVolumeMountPointA, FindNextVolumeMountPointA)

// --- modules and processes ---------------------------------------------------------------------
#pragma deprecated(GetModuleFileNameA, GetModuleHandleA, GetModuleHandleExA)
#pragma deprecated(LoadLibraryA, LoadLibraryExA, SetDllDirectoryA, GetDllDirectoryA)
#pragma deprecated(QueryFullProcessImageNameA)
#pragma deprecated(CreateProcessA, CreateProcessAsUserA, WinExec, LoadModule)

// --- system folders and expansion --------------------------------------------------------------
#pragma deprecated(GetWindowsDirectoryA, GetSystemDirectoryA, GetSystemWindowsDirectoryA)
#pragma deprecated(GetSystemWow64DirectoryA, ExpandEnvironmentStringsA)

// --- initialization files ----------------------------------------------------------------------
#pragma deprecated(GetPrivateProfileStringA, WritePrivateProfileStringA, GetPrivateProfileIntA)
#pragma deprecated(GetPrivateProfileSectionA, WritePrivateProfileSectionA, GetPrivateProfileSectionNamesA)
#pragma deprecated(GetPrivateProfileStructA, WritePrivateProfileStructA)

// --- shell -------------------------------------------------------------------------------------
#pragma deprecated(ShellExecuteA, ShellExecuteExA, SHFileOperationA, SHGetFileInfoA, DragQueryFileA)
#pragma deprecated(ExtractIconA, ExtractIconExA, ExtractAssociatedIconA, ExtractAssociatedIconExA)
#pragma deprecated(FindExecutableA, SHBrowseForFolderA, SHGetPathFromIDListA)
#pragma deprecated(SHGetFolderPathA, SHGetFolderPathAndSubDirA, SHGetSpecialFolderPathA)
#pragma deprecated(SHCreateDirectoryExA, SHEmptyRecycleBinA, SHQueryRecycleBinA, SHGetDiskFreeSpaceExA)
#pragma deprecated(SHGetNewLinkInfoA, ILCreateFromPathA, SHPathPrepareForWriteA)
#pragma deprecated(GetOpenFileNameA, GetSaveFileNameA, GetFileTitleA)
#pragma deprecated(GetFileVersionInfoA, GetFileVersionInfoSizeA, GetFileVersionInfoExA, GetFileVersionInfoSizeExA)
#pragma deprecated(HtmlHelpA, SHGetDataFromIDListA, SHDefExtractIconA, SHSetFolderPathA, DoEnvironmentSubstA)

// --- network -----------------------------------------------------------------------------------
#pragma deprecated(WNetGetConnectionA, WNetAddConnectionA, WNetAddConnection2A, WNetAddConnection3A)
#pragma deprecated(WNetCancelConnectionA, WNetCancelConnection2A, WNetUseConnectionA)
#pragma deprecated(WNetGetUniversalNameA, WNetGetResourceInformationA, WNetGetResourceParentA)
#pragma deprecated(WNetGetUserA, MultinetGetConnectionPerformanceA)
#pragma deprecated(WNetOpenEnumA, WNetEnumResourceA, WNetConnectionDialog1A, WNetDisconnectDialog1A)

// --- files read by GDI, USER, multimedia, common controls and the registry ---------------------
#pragma deprecated(LoadImageA, LoadCursorFromFileA, ImageList_LoadImageA)
#pragma deprecated(AddFontResourceA, AddFontResourceExA, RemoveFontResourceA, RemoveFontResourceExA)
#pragma deprecated(PlaySoundA, sndPlaySoundA, GetEnhMetaFileA, CreateEnhMetaFileA, CopyEnhMetaFileA)
#pragma deprecated(GetMetaFileA, CreateMetaFileA, CopyMetaFileA, CreateScalableFontResourceA)
#pragma deprecated(GetICMProfileA, SetICMProfileA, DlgDirListA, DlgDirListComboBoxA)
#pragma deprecated(DlgDirSelectExA, DlgDirSelectComboBoxExA)
#pragma deprecated(RegLoadKeyA, RegSaveKeyA, RegSaveKeyExA, RegRestoreKeyA, RegReplaceKeyA, RegLoadAppKeyA)

#ifdef SAL_NOCPTEXTS
#include "salnocptexts.h" // feature 546: texts shown or fetched through the code page
#endif

#pragma warning(error : 4995)

// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

//*****************************************************************************
//
// salfileio.h
//
// Central W-API file-I/O layer (feature 004-long-paths-unicode, R2).
//
// Every function takes UTF-8 display-form paths (no \\?\ prefix),
// converts to UTF-16, normalizes to extended-length form and calls
// the W API - so long paths and full Unicode names work regardless
// of the LongPathsEnabled registry state. GetLastError() is preserved
// from the underlying API call; unconvertible paths fail with
// ERROR_INVALID_NAME.
//
// Handle-returning wrappers register with the HANDLES tracker.
// Close find handles with HANDLES(FindClose(h)), file handles with
// HANDLES(CloseHandle(h)) as usual.
//

// enumeration: u8pattern is a directory pattern like "C:\\dir\\*";
// names come back wide in data->cFileName (transcode via SalWToU8)
HANDLE SalFindFirstFile(const char* u8pattern, WIN32_FIND_DATAW* data);
// plain ::FindNextFileW re-export for call-site symmetry. A listing opened in a scope of salanswer.h is read by parts: read it to its end and close
// it in the same scope (feature 559)
BOOL SalFindNextFile(HANDLE find, WIN32_FIND_DATAW* data);
// feature 559: FindClose for code that can run in a scope of salanswer.h (a FindNextFile that was given up holds the handle)
BOOL SalFindClose(HANDLE find);

// recommended UTF-8 buffer sizes for a single find-data record
#define SAL_FIND_NAME_U8 (3 * MAX_PATH)  // cFileName worst case (3 B per WCHAR)
#define SAL_FIND_DOSNAME_U8 (3 * 14 + 2) // cAlternateFileName (8.3)

// fills the legacy-shaped 'a' view (attributes/times/sizes for helpers that
// take WIN32_FIND_DATA*) + UTF-8 name buffers from wide find data; names
// containing unpaired surrogates convert losslessly as WTF-8 (feature 066),
// so operations address the true on-disk name; a too-small target buffer
// yields an EMPTY string (never a truncated identity);
// a->cFileName/cAlternateFileName are always emptied
void SalConvertFindDataW(const WIN32_FIND_DATAW* w, WIN32_FIND_DATA* a,
                         char* nameU8, int nameU8Size, char* dosNameU8, int dosNameU8Size);

HANDLE SalCreateFile(const char* u8path, DWORD desiredAccess, DWORD shareMode,
                     LPSECURITY_ATTRIBUTES securityAttributes, DWORD creationDisposition,
                     DWORD flagsAndAttributes, HANDLE templateFile);

// NOHANDLES variant for call sites that register the handle with
// HANDLES_ADD later (or never) - no tracker registration happens here
HANDLE SalCreateFileNH(const char* u8path, DWORD desiredAccess, DWORD shareMode,
                       LPSECURITY_ATTRIBUTES securityAttributes, DWORD creationDisposition,
                       DWORD flagsAndAttributes, HANDLE templateFile);

//*****************************************************************************
//
// SalCreateProcess
//
// CreateProcessW with UTF-8 inputs (feature 004, FR-011): the command line and
// the working directory may contain names that the active code page cannot
// represent, so the A variant would launch the wrong (or no) file. 'siA' is the
// caller's STARTUPINFO - its non-string fields are copied; lpDesktop/lpTitle
// are not supported (must be NULL). The returned handles are registered with
// the HANDLES tracker exactly like HANDLES(CreateProcess(...)) did.
//
BOOL SalCreateProcess(const char* u8AppName, const char* u8CmdLine,
                      LPSECURITY_ATTRIBUTES processAttrs, LPSECURITY_ATTRIBUTES threadAttrs,
                      BOOL inheritHandles, DWORD creationFlags, LPVOID environment,
                      const char* u8CurrentDir, STARTUPINFOA* siA, PROCESS_INFORMATION* pi);

// ShellExecuteExW with UTF-8 inputs (feature 004, FR-011). The A structure is
// taken as input; its string fields (lpVerb/lpFile/lpParameters/lpDirectory/
// lpClass) are converted from UTF-8; other fields are copied through and the
// output fields (hInstApp, hProcess, ...) are copied back.
BOOL SalShellExecuteEx(SHELLEXECUTEINFOA* seiA);

// Feature 170: the program's own files (language modules, plug-ins) under an install folder
// whose name is outside the system code page - GetModuleFileName A gave '?' in their place and
// LoadLibrary A failed (the program did not start at all).
// Loads a library by its full UTF-8 path (feature 560: a name is refused, ERROR_BAD_PATHNAME),
// registered with the HANDLES tracker (SalLoadLibraryQ: quietly,
// as HANDLES_Q - for a library that may be missing).
HINSTANCE SalLoadLibrary(const char* u8path);
HINSTANCE SalLoadLibraryQ(const char* u8path);
// The folder of 'module' (NULL: the program) as UTF-8 with a trailing backslash into buf
// (bufSize bytes); FALSE when it cannot be read or does not fit - never a code-page form.
BOOL SalGetModuleDirU8(HMODULE module, char* buf, int bufSize);
// recommended size of a buffer for SalGetModuleDirU8 plus a relative name after it
#define SAL_MODULE_PATH_U8 (3 * MAX_PATH + 2 * MAX_PATH)
// Feature 519: the full path of 'module' (NULL: the program) as UTF-8 into 'buf' (bufSize bytes);
// FALSE (and "") when it cannot be read whole or does not fit - never a code-page or cut form.
// No allocation (the bug report calls it).
BOOL SalGetModuleFileNameU8(HMODULE module, char* buf, int bufSize);

// Feature 519: GetCompressedFileSizeW of a UTF-8 path (\\?\ form, never cut): the low DWORD, '*hi'
// the high one; INVALID_FILE_SIZE with GetLastError() as the W call sets it, ERROR_INVALID_NAME for a
// path that cannot be converted. (The A call failed on any name outside the code page.)
DWORD SalGetCompressedFileSize(const char* u8path, DWORD* hi);

// Feature 519: GetVolumeNameForVolumeMountPointW of a UTF-8 mount point or root ("C:\",
// "C:\mnt\Zalohy\"; the trailing backslash is the caller's, as for the W call): the whole path, as is
// below MAX_PATH UTF-16 units, the \\?\ form from MAX_PATH on. The volume name ("\\?\Volume{...}\")
// as UTF-8 into 'volumeName' (size in bytes); FALSE and "" when the call fails (GetLastError() kept),
// the path cannot be converted (ERROR_INVALID_NAME) or the name does not fit
// (ERROR_INSUFFICIENT_BUFFER).
BOOL SalGetVolumeNameForVolumeMountPointU8(const char* u8mountPoint, char* volumeName, int volumeNameSize);

// Feature 525: the form of a UTF-8 folder or root that the volume calls (GetDriveTypeW, GetDiskFreeSpaceW,
// GetVolumeInformationW, ...) take, any length: as is below MAX_PATH UTF-16 units, the \\?\ form from
// MAX_PATH on, the caller's trailing backslash kept. free() it; NULL when it cannot be converted.
WCHAR* SalFolderToWAlloc(const char* u8folder);

// Feature 520: the wide twins of the code-page calls the compiler now refuses in the core
// (src/common/salnocpcalls.h). Each takes and gives UTF-8; a text the strict conversion refuses is
// never handed to Windows in another spelling - the call fails (ERROR_INVALID_NAME) as the W call
// would for a name that does not exist. A NULL root or path means the current drive, as for the
// W calls.
//
// GetDriveTypeW of a UTF-8 root or path ("C:\", "\\server\share\", a mount folder with its trailing
// backslash); DRIVE_NO_ROOT_DIR for a text that cannot be converted (what Windows returns for an
// invalid root).
UINT SalGetDriveTypeU8(const char* u8root);
// GetSystemDirectoryW / GetWindowsDirectoryW as UTF-8 into 'buf' (bufSize bytes), no trailing
// backslash; FALSE and "" when not read or it does not fit.
BOOL SalGetSystemDirectoryU8(char* buf, int bufSize);
BOOL SalGetWindowsDirectoryU8(char* buf, int bufSize);
// GetDiskFreeSpaceExW / GetDiskFreeSpaceW of a UTF-8 path (a root or a folder with its trailing
// backslash); any of the out parameters may be NULL as for the W calls.
BOOL SalGetDiskFreeSpaceExU8(const char* u8path, ULARGE_INTEGER* availBytes, ULARGE_INTEGER* totalBytes,
                             ULARGE_INTEGER* freeBytes);
BOOL SalGetDiskFreeSpaceU8(const char* u8root, LPDWORD sectorsPerCluster, LPDWORD bytesPerSector,
                           LPDWORD freeClusters, LPDWORD totalClusters);
// GetVolumeInformationW of a UTF-8 root: the volume label and the file-system name come back as
// UTF-8 ('volName' / 'fsName' may be NULL; sizes in bytes; a text that does not fit is emptied).
BOOL SalGetVolumeInformationU8(const char* u8root, char* volName, DWORD volNameSize, LPDWORD serial,
                               LPDWORD maxComponent, LPDWORD fsFlags, char* fsName, DWORD fsNameSize);
// WNetGetConnectionW of a UTF-8 local name ("X:") into 'remoteName' (size in bytes, UTF-8); the
// Windows error code (NO_ERROR on success), ERROR_INVALID_NAME for a text that cannot be converted,
// ERROR_MORE_DATA when the name does not fit.
DWORD SalWNetGetConnectionU8(const char* u8local, char* remoteName, int remoteNameSize);
// (SetCurrentDirectoryW of a UTF-8 folder: SalSetCurrentDirectoryU8, consts.h.)
// SHGetPathFromIDListW as UTF-8 into 'buf' (bufSize bytes); FALSE and "" when the item has no
// file-system path or the path does not fit.
BOOL SalGetPathFromIDListW(LPCITEMIDLIST pidl, WCHAR* path, int pathSize); // the wide form; never a \\?\ or short (8.3) path when the long one is known
BOOL SalGetPathFromIDListU8(LPCITEMIDLIST pidl, char* buf, int bufSize);
// WNetOpenEnumW / WNetEnumResourceW of disk resources ('scope' RESOURCE_CONNECTED or
// RESOURCE_REMEMBERED, 'usage' as for the W call): 'fn' gets each one's local name, remote name and
// provider as UTF-8 (NULL where Windows gives none) and returns FALSE to stop. Returns the error of
// WNetOpenEnumW, ERROR_NOT_ENOUGH_MEMORY when its buffer could not be allocated, else NO_ERROR (the
// list ends quietly at the first failure of WNetEnumResourceW, as before feature 520).
typedef BOOL (*FSalNetDiskU8)(const char* localName, const char* remoteName, const char* provider, void* ctx);
DWORD SalEnumNetDisksU8(DWORD scope, DWORD usage, FSalNetDiskU8 fn, void* ctx);

BOOL SalDeleteFile(const char* u8path);
BOOL SalRemoveDirectory(const char* u8path);
BOOL SalCreateDirectory(const char* u8path, LPSECURITY_ATTRIBUTES securityAttributes);
BOOL SalMoveFile(const char* u8from, const char* u8to);
// feature 221: returns an entry moved aside under a temporary name (an 8.3 name clash) to its own
// name; a scanner or an indexer may hold it for a moment - tried for about a second
BOOL SalMoveFileBack(const char* u8from, const char* u8to);
BOOL SalMoveFileEx(const char* u8from, const char* u8to, DWORD flags);
BOOL SalCopyFile(const char* u8from, const char* u8to, BOOL failIfExists);

// W-backed GetShortPathName with UTF-8 in/out; returns FALSE when the
// short name does not exist or does not fit into bufSize
BOOL SalGetShortPathName(const char* u8path, char* buf, int bufSize);

DWORD SalGetFileAttributes(const char* u8path);
BOOL SalSetFileAttributes(const char* u8path, DWORD attributes);
BOOL SalGetFileAttributesEx(const char* u8path, WIN32_FILE_ATTRIBUTE_DATA* data);

// Get/SetNamedSecurityInfoW with a UTF-8 path (feature 027): the ANSI
// variants fail on long/Unicode paths, silently dropping ACL/owner during
// copy/move with "preserve permissions". Return a Win32 error code (as the
// *NamedSecurityInfo APIs do), ERROR_INVALID_NAME for an unconvertible path.
DWORD SalGetNamedSecurityInfo(const char* u8path, SECURITY_INFORMATION si,
                              PSID* owner, PSID* group, PACL* dacl, PACL* sacl,
                              PSECURITY_DESCRIPTOR* sd);
DWORD SalSetNamedSecurityInfo(const char* u8path, SECURITY_INFORMATION si,
                              PSID owner, PSID group, PACL dacl, PACL sacl);

// EncryptFileW/DecryptFileW with a UTF-8 path (feature 027). The extended-
// length \\?\ prefix is accepted by these APIs. Return the same BOOL as the
// underlying API; on an unconvertible path they fail with ERROR_INVALID_NAME.
BOOL SalEncryptFile(const char* u8path);
BOOL SalDecryptFile(const char* u8path);

//*****************************************************************************
//
// feature 103: is an existing target the source itself? (rules in salsamefile.h)
//

#include "salsamefile.h"

// the identity of a file or directory named by a UTF-8 path (SalGetFileIdentityW through
// the \\?\ form); FALSE when nothing could be read ('id' is then cleared)
// 'volumeTraits' (feature 107): also SnapshotTag and WeakIds (the folder checks)
BOOL SalGetFileIdentity(const char* u8path, BOOL linkItself, CSalFileIdentity* id, BOOL volumeTraits = FALSE);

// feature 107: one directory entry or two (SalSameDirEntry: the identities of the two holding
// folders, read through links, and the two names as stored in them)? sseYes / sseNo / sseUnknown
int SalSameDirEntryU8(const char* u8src, const char* u8tgt);

// feature 107: one name up to case and Unicode normalization (NFC) - "the same name" for a server
// that gives no file ids (a WebDAV alias keeps the folder's name in some spelling)
BOOL SalNamesLooselyEqualU8(const char* u8a, const char* u8b);

// feature 107: "the same folder" for a server that gives no file ids (WebDAV). Both paths are
// resolved first (SalGetFinalPathU8Alloc: a mapped or SUBST drive letter becomes the UNC path, a
// link its target), then compared below the server name (SalCanonicalBelowServerU8Alloc), one path
// up to case and Unicode normalization: a second name of the server (IP, localhost, @SSL, @port), a
// mapped drive, the "DavWWWRoot" form or another spelling keep that path, a backup in another folder
// does not. A side that cannot be resolved falls back to the folder names (a "maybe" - fail closed).
BOOL SalPathsBelowServerLooselyEqualU8(const char* u8a, const char* u8b);

// feature 107, pure: the canonical form of a RESOLVED path below its server name - a UNC path
// "\\server\share\a" (the server with any @SSL / @port) -> "\\share\a", "\\server\DavWWWRoot\share\a"
// -> "\\share\a"; a drive path stays as it is; a trailing backslash dropped; NULL for anything else
// (also NULL in). malloc'ed.
char* SalCanonicalBelowServerU8Alloc(const char* path);

// feature 107: the path the file system resolves 'u8path' to (GetFinalPathNameByHandle,
// normalized, DOS volume name; links and SUBST letters resolved), without the \\?\ prefix
// (\\?\UNC\ becomes \\); malloc'ed UTF-8, NULL when it cannot be read
char* SalGetFinalPathU8Alloc(const char* u8path);
// feature 145: the same for an open handle (any access)
char* SalGetFinalPathOfHandleU8Alloc(HANDLE h);

// SalRenameViaTempName through SalMoveFile: u8src -> "sal###" beside it -> u8tgt; the
// temporary path is written to 'tmpName' (strlen(u8src) + 8 bytes suffice) - for
// svtLeftAtTemp it is where the source now is
CSalViaTempResult SalRenameViaTempNameU8(const char* u8src, const char* u8tgt,
                                         char* tmpName, int tmpNameSize, DWORD* err);

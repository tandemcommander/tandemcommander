// SPDX-FileCopyrightText: 2023 Open Salamander Authors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "precomp.h"

#include "lib/pvw32dll.h"
#include "pictview.h"
#include "wicengine.h"
#include "exif/exif.h"
#include "pictview.rh"
#include "pictview.rh2"
#include "lang/lang.rh"
#include "../../common/salsafereplace.h" // feature 105: replace only by a complete file
#include "../../common/saljpegkeep.h"    // feature 132: ... that is still the user's picture
#include "../../common/salimagebuf.h"    // feature 537: the megapixel limit

// Salamander-proprietary flag for super-fast low-quality JPEG-decompression

#define PVSF_SUPERFAST 0x8000000

// DeleteFile/MoveFile on a UTF-8 path (interface 104) via the W API (Unicode + long paths)
static BOOL DeleteFileU8(const char* u8Path)
{
    WCHAR* w = SplU8ToWExtAlloc(u8Path);
    BOOL ret = w != NULL && DeleteFileW(w);
    free(w);
    return ret;
}

// feature 105: the complete file 'u8New' takes the place of 'u8Target' in one step (salsafereplace.h);
// the old code deleted the target and then moved the new file without checking the move
static CSalReplaceResult ReplaceFileU8(const char* u8Target, const char* u8New, BOOL clearReadOnly, DWORD* err)
{
    WCHAR* wTarget = SplU8ToWExtAlloc(u8Target);
    WCHAR* wNew = SplU8ToWExtAlloc(u8New);
    CSalReplaceResult ret = srrFailedKept;
    if (wTarget == NULL || wNew == NULL)
        *err = ERROR_INVALID_NAME;
    else
        ret = SalReplaceWithTempW(wTarget, wNew, TRUE, clearReadOnly, err);
    free(wTarget);
    free(wNew);
    return ret;
}

// feature 132: the whole file 'u8Path' in memory (malloc); NULL = cannot be read, too large or
// low memory
static unsigned char* ReadWholeFileU8(const char* u8Path, size_t* size)
{
    *size = 0;
    WCHAR* w = SplU8ToWExtAlloc(u8Path);
    if (w == NULL)
        return NULL;
    HANDLE h = CreateFileW(w, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING,
                           FILE_FLAG_SEQUENTIAL_SCAN, NULL);
    free(w);
    if (h == INVALID_HANDLE_VALUE)
        return NULL;
    unsigned char* data = NULL;
    LARGE_INTEGER li;
    if (GetFileSizeEx(h, &li) && li.QuadPart > 0 && li.QuadPart < 0x7FFFFFFF)
    {
        data = (unsigned char*)malloc((size_t)li.QuadPart);
        size_t done = 0;
        while (data != NULL && done < (size_t)li.QuadPart)
        {
            DWORD read = 0;
            DWORD want = (DWORD)min((size_t)li.QuadPart - done, (size_t)(16 * 1024 * 1024));
            if (!ReadFile(h, data + done, want, &read, NULL) || read == 0)
            {
                free(data);
                data = NULL;
            }
            else
                done += read;
        }
        if (data != NULL)
            *size = done;
    }
    CloseHandle(h);
    return data;
}

// feature 132: has the JPEG file an Exif block? The built-in engine did not report PVFF_EXIF
// (until 267), so every file - also one with Exif, whose Exif thumbnail is then updated - was
// asked the question "this file does not contain EXIF data, create a JFXX thumbnail instead?". The
// blocks before the picture data are looked at (the first megabyte of the file is enough for
// any real file; a block that starts later counts as absent and the question is asked).
static BOOL ThumbFileHasExif(const char* u8Path)
{
    WCHAR* w = SplU8ToWExtAlloc(u8Path);
    if (w == NULL)
        return FALSE;
    HANDLE h = CreateFileW(w, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING,
                           FILE_FLAG_SEQUENTIAL_SCAN, NULL);
    free(w);
    if (h == INVALID_HANDLE_VALUE)
        return FALSE;
    const DWORD headSize = 1024 * 1024;
    unsigned char* head = (unsigned char*)malloc(headSize);
    DWORD done = 0;
    while (head != NULL && done < headSize)
    {
        DWORD read = 0;
        if (!ReadFile(h, head + done, headSize - done, &read, NULL) || read == 0)
            break;
        done += read;
    }
    CloseHandle(h);
    BOOL ret = head != NULL && SalJpegHasExif(head, done);
    free(head);
    return ret;
}

// feature 132: may the file EXIF.DLL wrote ('u8New') take the place of the user's file
// ('u8Orig')? Only when it differs from it in the thumbnail's own blocks and in nothing else
// (saljpegkeep.h). EXIF.DLL reported success also for a file of which it had understood only
// the beginning, and it dropped the XMP block of every file. Not everything checked = no.
static BOOL ThumbNewFileKeepsOriginal(const char* u8Orig, const char* u8New)
{
    size_t origSize, newSize;
    unsigned char* orig = ReadWholeFileU8(u8Orig, &origSize);
    unsigned char* fresh = orig != NULL ? ReadWholeFileU8(u8New, &newSize) : NULL;
    BOOL ret = FALSE;
    if (orig != NULL && fresh != NULL)
    {
        CSalJpegKeepResult res = SalJpegRewriteKeepsFile(orig, origSize, fresh, newSize);
        ret = res == sjkSame;
        if (!ret)
            TRACE_E("UpdateThumbnails: the rewritten file is not the original with a new thumbnail, result " << (int)res);
    }
    free(orig);
    free(fresh);
    return ret;
}

#define FL_SKIP_ALL 1
#define FL_SKIP 2
#define FL_OVERWRITE_RO_ALL 4
#define FL_OVERWRITE_RO 8
#define FL_CANCEL 0x10
#define FL_JFXX 0x20
#define FL_JFXX_ALL 0x40
#define FL_JFXX_SKIP_ALL 0x80
#define FL_NON_JPEG_ALL 0x100
#define FL_NON_IMG_SKIP_ALL 0x200
// feature 142: "Skip all" of the question about a read-only file. It shared FL_SKIP_ALL with
// the errors - which nobody read; now that it is honoured, one must not answer the other
// (skipping all write errors is not "leave all read-only files alone").
#define FL_RO_SKIP_ALL 0x400
// feature 142: "Skip all" of "the new thumbnail could not be written" (ThumbWriteFailed);
// FL_SKIP_ALL is the one of a failed replace - an answer to one kind does not silence the other
#define FL_WRITE_SKIP_ALL 0x800
#define FL_KEEP (FL_SKIP_ALL | FL_OVERWRITE_RO_ALL | FL_JFXX_ALL | FL_JFXX_SKIP_ALL | FL_NON_JPEG_ALL | FL_NON_IMG_SKIP_ALL | FL_RO_SKIP_ALL | FL_WRITE_SKIP_ALL)

// feature 142: the new thumbnail of the file 'name' could not be written, 'reason' says why
// (both UTF-8): the command's Skip / Skip all / Cancel dialog. It was a box with OK only, one
// for every file of a selection. The file is skipped; after "Skip all" (FL_WRITE_SKIP_ALL)
// without a dialog.
static void ThumbWriteFailed(HWND hProgress, const char* name, const char* reason, int* flags)
{
    *flags |= FL_SKIP;
    if (*flags & FL_WRITE_SKIP_ALL)
        return;
    switch (SalamanderGeneral->DialogError(hProgress, BUTTONS_SKIPCANCEL, name, reason, LoadStrU8(IDS_ERRORTITLE)))
    {
    case DIALOG_SKIPALL:
        *flags |= FL_WRITE_SKIP_ALL;
        break;
    case DIALOG_SKIP:
        break;
    case DIALOG_CANCEL:
    default:
        *flags |= FL_CANCEL;
        break;
    }
}

// feature 142: a file replaced with the user's consent although it was read-only is read-only
// again (SalReplaceWithTempW clears the attribute for the replace and puts it back only when
// the replace fails; the file in place afterwards has the attributes of the cleared original).
// A failure is not an error of the operation - the thumbnail is updated.
static void ThumbSetReadOnlyAgain(const char* u8Path)
{
    WCHAR* w = SplU8ToWExtAlloc(u8Path);
    DWORD attr = w != NULL ? GetFileAttributesW(w) : INVALID_FILE_ATTRIBUTES;
    if (attr == INVALID_FILE_ATTRIBUTES ||
        (!(attr & FILE_ATTRIBUTE_READONLY) && !SetFileAttributesW(w, attr | FILE_ATTRIBUTE_READONLY)))
    {
        TRACE_E("UpdateThumbnails: the read-only attribute could not be set again, error " << GetLastError());
    }
    free(w);
}

class CEnumFiles
{
    int iFiles, iDirs, index;
    const CFileData* pFile;
    CSalMaxPathBuffer path; // feature 131: the panel path is UTF-8 and may be longer than MAX_PATH bytes

public:
    CEnumFiles(void);
    // 'fileName' gets the full name; it is EMPTY when the name does not fit 'fileNameSize'
    // bytes - the caller refuses such a file (a full name is never cut)
    const CFileData* GetFile(LPTSTR fileName, int fileNameSize);
    int GetFileCount(void);
};

// feature 131: the full name "path\name" into 'buf' of 'bufSize' bytes; FALSE (and an empty
// 'buf') when it does not fit - it used to be cut at _MAX_PATH bytes and left without a terminator
inline BOOL ThumbsMakeFullName(char* buf, int bufSize, const char* path, const char* name)
{
    if (buf == NULL || bufSize <= 0)
        return FALSE;
    buf[0] = 0;
    if (path == NULL || name == NULL)
        return FALSE;
    size_t pathLen = strlen(path);
    size_t nameLen = strlen(name);
    BOOL addSlash = pathLen > 0 && path[pathLen - 1] != '\\';
    if (pathLen + (addSlash ? 1 : 0) + nameLen >= (size_t)bufSize)
        return FALSE;
    memcpy(buf, path, pathLen);
    if (addSlash)
        buf[pathLen++] = '\\';
    memcpy(buf + pathLen, name, nameLen + 1);
    return TRUE;
}

/* MyMemWriteFunc - used for creating JPEG thumbnails */
DWORD WINAPI MyMemWriteFunc(void* AppSpecific, void* pData, DWORD Size)
{
    psReadMemFuncData tmp = (psReadMemFuncData)AppSpecific;

    if (tmp->Pos + (int)Size > tmp->Size)
    {
        tmp->Buffer = (unsigned char*)realloc(tmp->Buffer, tmp->Pos + Size);
    }
    memcpy(tmp->Buffer + tmp->Pos, pData, Size);
    tmp->Pos += Size;
    if (tmp->Size < tmp->Pos)
    {
        tmp->Size = tmp->Pos;
    }
    return Size;
}

/* MyMemReadFunc - used for reading JPEG thumbnail data */
DWORD WINAPI MyMemReadFunc(void* AppSpecific, void* pData, DWORD Size)
{
    psReadMemFuncData tmp = (psReadMemFuncData)AppSpecific;

    if (tmp->Pos + (int)Size > tmp->Size)
    {
        Size = tmp->Size - tmp->Pos;
    }
    memcpy(pData, tmp->Buffer + tmp->Pos, Size);
    tmp->Pos += Size;
    return Size;
}

/* MyMemSeekFunc - used for reading JPEG thumbnail data */
DWORD WINAPI MyMemSeekFunc(void* AppSpecific, LONG NewPos, int Origin)
{
    psReadMemFuncData tmp = (psReadMemFuncData)AppSpecific;

    /* Origin can be any of FILE_BEGIN/FILE_CURRENT/FILE_END */
    switch (Origin)
    {
    case FILE_BEGIN:
        tmp->Pos = NewPos;
        break;
    case FILE_CURRENT:
        tmp->Pos += NewPos;
        break;
    case FILE_END:
        tmp->Pos = tmp->Size - NewPos;
        break;
    }
    return tmp->Pos;
} /* MyMemSeekFunc */

/* MySeekFunc - used for export */
DWORD WINAPI MySeekFunc(void* AppSpecific, LONG NewPos, int Origin)
{
    return NewPos;
}

/* MyWriteFunc - used for export */
DWORD WINAPI MyWriteFunc(void* AppSpecific, void* pData, DWORD Size)
{
    psWriteFuncData tmp = (psWriteFuncData)AppSpecific;

    return tmp->thumbMaker->ProcessBuffer(pData, Size / tmp->bytesperline) * Size;
}

CEnumFiles::CEnumFiles(void)
{
    int type;
    BOOL bDir;

    pFile = NULL;
    index = iFiles = iDirs = NULL;
    // We only support raw Windows-mapped (local or remote) paths
    if (path.Get() != NULL && // NULL: low memory
        SalamanderGeneral->GetPanelPath(PANEL_SOURCE, path, path.Size(), &type, NULL) && (type == PATH_TYPE_WINDOWS))
    {
        if (!SalamanderGeneral->GetPanelSelection(PANEL_SOURCE, &iFiles, &iDirs))
        {
            iFiles = iDirs = 0;
        }
        else if (!iFiles && !iDirs)
        {
            // nothing selected; get the focused item
            pFile = SalamanderGeneral->GetPanelFocusedItem(PANEL_SOURCE, &bDir);
            if (bDir)
            {
                // directory: nothing to process
                pFile = NULL;
            }
        }
    }
}

const CFileData* CEnumFiles::GetFile(LPTSTR fileName, int fileNameSize)
{
    const CFileData* ret;
    BOOL bDir;

    if (!iFiles && !iDirs)
    {
        ret = pFile;
        pFile = NULL;
    }
    else
    {
        while (((ret = SalamanderGeneral->GetPanelSelectedItem(PANEL_SOURCE, &index, &bDir)) != NULL) && bDir)
            ;
    }
    if (ret)
    {
        ThumbsMakeFullName(fileName, fileNameSize, path, ret->Name); // an empty 'fileName' = does not fit
    }
    return ret;
}

int CEnumFiles::GetFileCount(void)
{
    int ret;
    BOOL bDir;

    if (!iFiles && !iDirs)
    {
        return pFile ? 1 : 0;
    }
    ret = 0;
    while (SalamanderGeneral->GetPanelSelectedItem(PANEL_SOURCE, &index, &bDir))
    {
        if (!bDir)
            ret++;
    }
    index = 0;
    return ret;
}

typedef struct tagThumbProgressData
{
    sReadMemFuncData wfd;
    int ind;
    int last;
    CSalamanderForOperationsAbstract* Salamander;
} sThumbProgressData, *psThumbProgressData;

// Return FALSE if stop processing
BOOL WINAPI ThumbProgresProc(int done, void* data)
{
    psThumbProgressData ppd = (psThumbProgressData)data;

    if (ppd->last < done)
    {
        ppd->last = done;
        return !ppd->Salamander->ProgressSetSize(CQuadWord(0, done), CQuadWord(0, ppd->ind), TRUE);
    }
    return FALSE;
}

void UpdateThumbnails(CSalamanderForOperationsAbstract* Salamander)
{
    int fileCnt, processed = 0;
    CEnumFiles fileEnum;
    // feature 131: full names are UTF-8 and may be as long as SAL_MAX_PATH_UTF8 - heap buffers
    // (two _MAX_PATH stack arrays before, which also served as message buffers); messages have
    // 'msg' now
    CSalMaxPathBuffer pathBuf;
    CSalMaxPathBuffer newFileBuf; // SalGetTempFileName wants this size for a long folder
    char* path = pathBuf;
    char* newFile = newFileBuf;
    TCHAR msg[1200];
    sThumbProgressData pd;
    const CFileData* pFile = NULL;
    int flags = 0;
    HWND hProgress = 0;

    CALL_STACK_MESSAGE1("UpdateThumbnails");
    if (!(G.DontShowAnymore & DSA_UPDATE_THUMBNAILS))
    {
        BOOL checked = FALSE;

        fileCnt = ShowOneTimeMessage(SalamanderGeneral->GetMainWindowHWND(), IDS_REGENERATE_THUMB_WARNING,
                                     &checked, MSGBOXEX_YESNO | MSGBOXEX_SILENT, IDS_DONT_SHOW_AGAIN_UTH);
        if (checked)
        {
            G.DontShowAnymore |= DSA_UPDATE_THUMBNAILS;
        }
        if (fileCnt != IDYES)
        {
            return;
        }
    }

    if (path == NULL || newFile == NULL)
        return; // low memory

    fileCnt = fileEnum.GetFileCount();
    if (fileCnt)
    {
        Salamander->OpenProgressDialog(LoadStrU8(IDS_REGENERATE_THUMBNAIL_TITLE), TRUE, NULL, TRUE);
        Salamander->ProgressSetTotalSize(CQuadWord(0, 100), CQuadWord(0, fileCnt));
        hProgress = Salamander->ProgressGetHWND();
    }
    pd.ind = -1;
    pd.Salamander = Salamander;
    while ((pFile = fileEnum.GetFile(path, pathBuf.Size())) != NULL && !(flags & FL_CANCEL))
    {
        LPPVHandle PVHandle;
        PVImageInfo pvii;
        PVCODE code;
        LPTSTR str = (LPTSTR)_tcsrchr(path, '\\');
        PVOpenImageExInfo oiei;
        PVSaveImageInfo sii;
        EXIFREPLACETHUMBNAIL ReplaceThumbnail;

        CALL_STACK_MESSAGE1("PVW32DLL.PVOpenImageEx");
        flags &= FL_KEEP;
        if (path[0] == 0)
        {
            // feature 131: the full name does not fit even the largest buffer - the file is refused
            // (nothing is opened or replaced under a shortened name)
            Salamander->ProgressDialogAddText(pFile->Name, TRUE /*update later*/);
            Salamander->ProgressSetSize(CQuadWord(0, 0), CQuadWord(0, ++pd.ind), FALSE /*update now*/);
            if (!(flags & FL_NON_IMG_SKIP_ALL))
            {
                switch (SalamanderGeneral->DialogError(hProgress, BUTTONS_SKIPCANCEL,
                                                       pFile->Name, LoadStrU8(IDS_TOOLONGNAME), LoadStrU8(IDS_ERRORTITLE)))
                {
                case DIALOG_SKIPALL:
                    flags |= FL_NON_IMG_SKIP_ALL;
                    break;
                case DIALOG_CANCEL:
                    flags |= FL_CANCEL;
                    break;
                }
            }
            continue;
        }
        memset(&oiei, 0, sizeof(oiei));
        oiei.cbSize = sizeof(oiei);
        // feature 131: 'path' is UTF-8 and so is what the engine reads (the built-in WIC engine,
        // OpenFromFileU8 in wicengine.cpp). The path used to be converted to the code page for the
        // former ANSI-only engine - a name with a letter outside ASCII could not be opened.
        oiei.FileName = path;

        Salamander->ProgressDialogAddText(str ? str + 1 : path, TRUE /*update later*/);
        Salamander->ProgressSetSize(CQuadWord(0, 0), CQuadWord(0, ++pd.ind), FALSE /*update now*/);
        code = PVW32DLL.PVOpenImageEx(&PVHandle, &oiei, &pvii, sizeof(pvii));
        if (code != PVC_OK)
        {
            if (!(flags & FL_NON_IMG_SKIP_ALL))
            {
                _snprintf_s(msg, _TRUNCATE, LoadStrU8(IDS_ERROR_OPENING_CONTINUE), code, PVW32DLL.PVGetErrorText(code));
                switch (SalamanderGeneral->DialogError(hProgress, BUTTONS_SKIPCANCEL,
                                                       str ? str + 1 : path, msg, LoadStrU8(IDS_ERRORTITLE)))
                {
                case DIALOG_SKIPALL:
                    flags |= FL_NON_IMG_SKIP_ALL;
                    break;
                case DIALOG_CANCEL:
                    flags |= FL_CANCEL;
                    break;
                }
            }
            continue;
        }
        if (pvii.Format != PVF_JPG)
        {
            flags |= FL_SKIP;
            if (!(flags & FL_NON_JPEG_ALL))
            {
                switch (SalamanderGeneral->DialogError(hProgress, BUTTONS_SKIPCANCEL,
                                                       str ? str + 1 : path, LoadStrU8(IDS_NOT_JPEG_FILE), LoadStrU8(IDS_ERRORTITLE)))
                {
                case DIALOG_SKIPALL:
                    flags |= FL_NON_JPEG_ALL;
                    break;
                case DIALOG_CANCEL:
                    flags |= FL_CANCEL;
                    break;
                }
            }
        }
        // feature 267: the engine reports PVFF_EXIF now (from WIC's reading of the file) - this
        // decision stays 132's own walk of the file's blocks, the one EXIF.DLL's writer follows
        else if (!ThumbFileHasExif(path))
        {
            if (flags & FL_JFXX_SKIP_ALL)
            {
                flags |= FL_SKIP;
            }
            else if (!(flags & FL_JFXX_ALL))
            {
                switch (SalamanderGeneral->DialogQuestion(hProgress, fileCnt > 1 ? BUTTONS_YESALLSKIPCANCEL : BUTTONS_YESNOCANCEL,
                                                          str ? str + 1 : path, LoadStrU8(IDS_NOT_EXIF_CREATE_JFXX), LoadStrU8(IDS_ERRORTITLE)))
                {
                case DIALOG_ALL:
                    flags |= FL_JFXX_ALL;
                    break;
                case DIALOG_SKIPALL:
                    flags |= FL_JFXX_SKIP_ALL;
                    // fall through
                case DIALOG_SKIP:
                case DIALOG_NO:
                    flags |= FL_SKIP;
                    break;
                case DIALOG_CANCEL:
                    flags |= FL_CANCEL;
                    break;
                }
            }
        }
        if (!(flags & (FL_SKIP | FL_CANCEL)))
        {
            //         if ((pvii.Format == PVF_JPG) && (pvii.Flags & PVFF_EXIF)) {

            memset(&sii, 0, sizeof(sii));
            sii.cbSize = sizeof(sii);
            sii.Format = PVF_JPG;
            sii.Colors = pvii.Colors;
            sii.ColorModel = PVCM_RGB;

            /* Image is saved using user-defined output handling functions */
            sii.Flags |= PVSF_USERDEFINED_OUTPUT;
            sii.WriteFunc = MyMemWriteFunc;
            sii.SeekFunc = MyMemSeekFunc;
            sii.Width = PV_THUMB_CREATE_WIDTH;
            sii.Height = pvii.Height * PV_THUMB_CREATE_WIDTH / pvii.Width;
            sii.ColorModel = pvii.Colors <= 256 ? PVCM_GRAYS : PVCM_RGB;
            if (sii.Height > PV_THUMB_CREATE_HEIGHT)
            {
                sii.Height = PV_THUMB_CREATE_HEIGHT;
                sii.Width = pvii.Width * PV_THUMB_CREATE_HEIGHT / pvii.Height;
            }
            /* Handle patological cases */
            if (!sii.Height)
                sii.Height = 1;
            if (!sii.Width)
                sii.Width = 1;

            memset(&pd.wfd, 0, sizeof(pd.wfd));
            /* AppSpecific is passed as handle to WriteFunc and SeekFunc */
            pd.last = 0;
            CALL_STACK_MESSAGE1("PVW32DLL.PVSaveImage");
            code = PVW32DLL.PVSaveImage(PVHandle, NULL, &sii, ThumbProgresProc, (void*)&pd, 0);
            // Free the image from memory as soon as possible, libexif may keep 2 copies in memory
            Salamander->ProgressSetSize(CQuadWord(0, 75), CQuadWord(0, pd.ind), FALSE /*update now*/);
            PVW32DLL.PVCloseImage(PVHandle);
            PVHandle = NULL;

            if (code == PVC_OK)
            {
                // feature 142: the wide entry point of EXIF.DLL first - any file name, long paths;
                // an older EXIF.DLL (a partly updated installation) has the code-page one only.
                // Without the library no file can be updated: InitEXIF has said so, and once
                // is enough (it was said for every file of the selection).
                EXIFREPLACETHUMBNAILW ReplaceThumbnailW = NULL;
                ReplaceThumbnail = NULL;
                if (InitEXIF(hProgress, FALSE))
                {
                    ReplaceThumbnailW = (EXIFREPLACETHUMBNAILW)GetProcAddress(EXIFLibrary, "EXIFReplaceThumbnailW");
                    ReplaceThumbnail = (EXIFREPLACETHUMBNAIL)GetProcAddress(EXIFLibrary, "EXIFReplaceThumbnail");
                }
                else
                    flags |= FL_CANCEL;

                if (ReplaceThumbnailW || ReplaceThumbnail)
                {
                    DWORD tmpErr = ERROR_SUCCESS;
                    str = (LPTSTR)_tcsrchr(path, '\\');
                    _tcscpy(newFile, path);
                    SalamanderGeneral->CutDirectory(newFile);
                    if (!SalamanderGeneral->SalGetTempFileName(newFile, _T("pv"), newFile, TRUE, &tmpErr))
                    {
                        // feature 142: the temporary file next to the picture cannot be created (a
                        // folder that denies it, ...) - nothing was said; the Windows error is the
                        // reason, the text of the former box when no error code came
                        if (tmpErr != ERROR_SUCCESS)
                            ThumbWriteFailed(hProgress, str ? str + 1 : path, SalamanderGeneral->GetErrorText(tmpErr), &flags);
                        else
                        {
                            _snprintf_s(msg, _TRUNCATE, LoadStrU8(IDS_REGENERATE_THUMB_WRITEFILE), str ? str + 1 : path);
                            SplU8TrimTornTail(msg);
                            ThumbWriteFailed(hProgress, str ? str + 1 : path, msg, &flags);
                        }
                    }
                    else
                    {
                        BOOL replaced = FALSE;
                        DWORD libErr = ERROR_SUCCESS; // a Windows error known to be the reason of the failure
                        if (ReplaceThumbnailW)
                        {
                            // the wide form ReadWholeFileU8, ReplaceFileU8 and DeleteFileU8 use, so the
                            // library opens exactly the files that are compared and replaced below
                            WCHAR* pathW = SplU8ToWExtAlloc(path);
                            WCHAR* newFileW = SplU8ToWExtAlloc(newFile);
                            if (pathW != NULL && newFileW != NULL)
                            {
                                replaced = ReplaceThumbnailW(pathW, newFileW, pd.wfd.Buffer, pd.wfd.Size);
                                if (!replaced)
                                {
                                    libErr = GetLastError(); // the contract of the wide entry point (exif.h)
                                    if (libErr == ERROR_INVALID_DATA)
                                        libErr = ERROR_SUCCESS; // the file was refused: not an error of a file call
                                }
                            }
                            free(pathW);
                            free(newFileW);
                        }
                        else
                        {
                            // the old EXIF.DLL: code-page paths, or the short name when there is one
                            // (NULL = the file cannot be reached this way; the call fails)
                            char* pathA = U8ToDLLPathAlloc(path);
                            char* newFileA = U8ToDLLPathAlloc(newFile);
                            replaced = pathA != NULL && newFileA != NULL &&
                                       ReplaceThumbnail(pathA, newFileA, pd.wfd.Buffer, pd.wfd.Size);
                            free(pathA);
                            free(newFileA);
                        }
                        // feature 132: the library's "success" is not enough to give up the original
                        if (replaced && !ThumbNewFileKeepsOriginal(path, newFile))
                            replaced = FALSE;
                        if (!replaced)
                        {
                            // SalamanderGeneral->SalGetTempFileName created the file
                            DeleteFileU8(newFile);
                            if (libErr != ERROR_SUCCESS)
                            {
                                // feature 142: a file call failed in the library - its error, not "Disk full?"
                                ThumbWriteFailed(hProgress, str ? str + 1 : path, SalamanderGeneral->GetErrorText(libErr), &flags);
                            }
                            else
                            {
                                // the file was refused (the library or the check of 132 / 135), or the
                                // reason is not known: the text of the former box.
                                // feature 130: the name is UTF-8 - the template too; a buffer of its own
                                // (the template with a name did not have to fit the _MAX_PATH of 'newFile')
                                _snprintf_s(msg, _TRUNCATE, LoadStrU8(IDS_REGENERATE_THUMB_WRITEFILE), str ? str + 1 : path);
                                SplU8TrimTornTail(msg);
                                ThumbWriteFailed(hProgress, str ? str + 1 : path, msg, &flags);
                            }
                        }
                        else
                        {
                            BOOL replaced = FALSE;
                            BOOL keepNew = FALSE; // the new file is the only copy left (the original vanished)
                            BOOL clearRO = FALSE; // agreed: the read-only attribute is cleared for the replace (and put back if it fails)
                            do
                            {
                                // feature 105: the new file replaces the original in one step; the original was
                                // deleted here before and the new file moved afterwards without a check
                                DWORD repErr = ERROR_SUCCESS;
                                CSalReplaceResult rr = ReplaceFileU8(path, newFile, clearRO, &repErr);
                                if (rr == srrDone)
                                {
                                    replaced = TRUE;
                                    break;
                                }
                                if (rr == srrLeftAtTemp)
                                {
                                    keepNew = TRUE;
                                    // always shown, also after "Skip all": it names the file that now holds
                                    // the picture. feature 142: Cancel ends the command (it was ignored).
                                    if (SalamanderGeneral->DialogError(hProgress, BUTTONS_SKIPCANCEL, newFile,
                                                                       SalamanderGeneral->GetErrorText(repErr), LoadStrU8(IDS_ERRORTITLE)) == DIALOG_CANCEL)
                                        flags |= FL_CANCEL;
                                    flags |= FL_SKIP;
                                    break;
                                }
                                flags &= ~FL_OVERWRITE_RO; // decided anew for every attempt
                                // the read-only attribute is the reason only until the replace has been tried without
                                // it (with "All" a failure for another reason used to loop forever)
                                DWORD curAttr = SalamanderGeneral->SalGetFileAttributes(path);
                                BOOL readOnly = !clearRO && repErr == ERROR_ACCESS_DENIED && curAttr != 0xFFFFFFFF &&
                                                (curAttr & FILE_ATTRIBUTE_READONLY);
                                if (readOnly && (flags & FL_OVERWRITE_RO_ALL))
                                {
                                    flags |= FL_OVERWRITE_RO;
                                }
                                else if (flags & (readOnly ? FL_RO_SKIP_ALL : FL_SKIP_ALL))
                                {
                                    // feature 142: "Skip all" was stored and never read - the dialog came
                                    // again for every following file
                                    flags |= FL_SKIP;
                                }
                                else
                                {
                                    int ret = repErr;
                                    TCHAR errBuff[MAX_PATH + 20];
                                    int btns = BUTTONS_SKIPCANCEL;

                                    SalamanderGeneral->GetErrorText(ret, errBuff, SizeOf(errBuff));
                                    if (readOnly)
                                    {
                                        // No rights or R/O attribute - check what is the case
                                        ret = SalamanderGeneral->SalGetFileAttributes(path); // 0xFFFFFFFF on error
                                        if ((ret != 0xFFFFFFFF) && (ret & FILE_ATTRIBUTE_READONLY))
                                        {
                                            _tcscpy(errBuff, LoadStrU8(IDS_READ_ONLY_MODIFY));
                                            btns = BUTTONS_YESALLSKIPCANCEL;
                                        }
                                    }
                                    // oh my God, each of the two functions supports just one of the two modes we need
                                    if (btns == BUTTONS_YESALLSKIPCANCEL)
                                    {
                                        ret = SalamanderGeneral->DialogQuestion(hProgress, btns,
                                                                                str ? str + 1 : path, errBuff, LoadStrU8(IDS_ERRORTITLE));
                                    }
                                    else
                                    {
                                        ret = SalamanderGeneral->DialogError(hProgress, btns,
                                                                             str ? str + 1 : path, errBuff, LoadStrU8(IDS_ERRORTITLE));
                                    }
                                    switch (ret)
                                    {
                                    case DIALOG_ALL:
                                        flags |= FL_OVERWRITE_RO_ALL;
                                        // fall through
                                    case DIALOG_YES:
                                        flags |= FL_OVERWRITE_RO;
                                        break;
                                    case DIALOG_SKIPALL:
                                        // the question about a read-only file and the error have a
                                        // "Skip all" each (feature 142)
                                        flags |= btns == BUTTONS_YESALLSKIPCANCEL ? FL_RO_SKIP_ALL : FL_SKIP_ALL;
                                        // fall through
                                    case DIALOG_SKIP:
                                        flags |= FL_SKIP;
                                        break;
                                    case DIALOG_CANCEL:
                                    default:
                                        flags |= FL_SKIP | FL_CANCEL;
                                        break;
                                    }
                                }
                                clearRO = (flags & FL_OVERWRITE_RO) != 0; // cleared inside the next replace only
                            } while (flags & FL_OVERWRITE_RO);
                            if (replaced)
                            {
                                if (clearRO) // feature 142: agreed to modify a read-only file - it stays read-only
                                    ThumbSetReadOnlyAgain(path);
                                SalamanderGeneral->CutDirectory(path);
                                SalamanderGeneral->PostChangeOnPathNotification(path, FALSE);
                                processed++;
                            }
                            else if (!keepNew)
                            {
                                // delete the temporary file (the original is as it was)
                                DeleteFileU8(newFile);
                            }
                        }
                    }
                }
            }
            else if (code != PVC_CANCELED)
            {
                _snprintf_s(msg, _TRUNCATE, LoadStrU8(IDS_SAVEERROR), PVW32DLL.PVGetErrorText(code));
                SalamanderGeneral->ShowMessageBox(msg, LoadStrU8(IDS_ERRORTITLE), MSGBOX_ERROR);
            }
            free(pd.wfd.Buffer);
            Salamander->ProgressSetSize(CQuadWord(0, 100), CQuadWord(0, pd.ind + 1), FALSE /*update now*/);
            if (code == PVC_CANCELED)
            {
                // canceled from the progress function
                flags |= FL_CANCEL;
            }
        }
        PVW32DLL.PVCloseImage(PVHandle);
    }
    if (fileCnt)
    {
        Salamander->CloseProgressDialog();
        if (processed < fileCnt)
        {
            if (processed)
            {
                TCHAR fmt[500];
                CQuadWord cnts[2] = {CQuadWord(processed, 0), CQuadWord(fileCnt - processed, 0)};
                SalamanderGeneral->ExpandPluralString(fmt, sizeof(fmt), LoadStrU8(IDS_N_OF_N_FILES_PROCESSED), 2, cnts);
                _snprintf_s(msg, _TRUNCATE, fmt, processed, fileCnt);
            }
            else
            {
                lstrcpyn(msg, LoadStrU8(IDS_NO_FILES_FOUND), SizeOf(msg));
            }
            SalamanderGeneral->ShowMessageBox(msg, LoadStrU8(IDS_PLUGINNAME), MSGBOX_INFO);
        }
    }
    else
    {
        SalamanderGeneral->ShowMessageBox(LoadStrU8(IDS_NO_FILES_FOUND), LoadStrU8(IDS_PLUGINNAME), MSGBOX_INFO);
    }
}

BOOL WINAPI ThumbProgressProc(int Done, void* AppSpecific)
{
    psWriteFuncData tmp = (psWriteFuncData)AppSpecific;
    // ProcessBuffer returns FALSE when cancelled
    // ThumbProgressProc must return TRUE when cancelled
    return tmp->thumbMaker->ProcessBuffer(NULL, 0) ? FALSE : TRUE;
}

int ExtractWinThumbnail(LPCTSTR filename, unsigned char** pptr)
{
    HRESULT hr;
    LPSTORAGE pIStorage;
    LPSTREAM pIStream;
    int i, j, imglen = 0;
    LPTSTR tmp;
    OLECHAR *pwcFile, *pwcFName, *pwcImg = NULL, *pwcImgName;
    int ret = 0;
    ULONG nBytesRead;
    HANDLE hFind;
    WIN32_FIND_DATAW ffd; // used with FindFirstFileW (only ftLastWriteTime is read)
    WORD fileDate, fileTime;
#pragma pack(push, 1)
    struct
    {
        short cbSize;
        short version;
        ULONG cnt;
    } hdr;
    struct
    {
        ULONG cbSize;
        ULONG fileNum;
        FILETIME timeStamp;
    } item;
#pragma pack(pop)
    LARGE_INTEGER lint;
    static unsigned char HuffmanTbl[216] = {255, 196, 0, 31, 0, 0, 1, 5, 1, 1, 1, 1, 1,
                                            1, 0, 0, 0, 0, 0, 0, 0, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11,
                                            255, 196, 0, 181, 16, 0, 2, 1, 3, 3, 2, 4, 3, 5, 5, 4, 4, 0, 0, 1,
                                            125, 1, 2, 3, 0, 4, 17, 5, 18, 33, 49, 65, 6, 19, 81, 97, 7, 34, 113, 20,
                                            50, 129, 145, 161, 8, 35, 66, 177, 193, 21, 82, 209, 240, 36, 51, 98, 114, 130, 9, 10,
                                            22, 23, 24, 25, 26, 37, 38, 39, 40, 41, 42, 52, 53, 54, 55, 56, 57, 58, 67, 68,
                                            69, 70, 71, 72, 73, 74, 83, 84, 85, 86, 87, 88, 89, 90, 99, 100, 101, 102, 103, 104,
                                            105, 106, 115, 116, 117, 118, 119, 120, 121, 122, 131, 132, 133, 134, 135, 136, 137, 138, 146, 147,
                                            148, 149, 150, 151, 152, 153, 154, 162, 163, 164, 165, 166, 167, 168, 169, 170, 178, 179, 180, 181,
                                            182, 183, 184, 185, 186, 194, 195, 196, 197, 198, 199, 200, 201, 202, 210, 211, 212, 213, 214, 215,
                                            216, 217, 218, 225, 226, 227, 228, 229, 230, 231, 232, 233, 234, 241, 242, 243, 244, 245, 246, 247,
                                            248, 249, 250};
    static unsigned char Quant75Tbl[71] = {255, 216, 255, 219, 0, 67, 0, 8, 6, 6, 7, 6, 5,
                                           8, 7, 7, 7, 9, 9, 8, 10, 12, 20, 13, 12, 11, 11, 12, 25, 18, 19, 15, 20,
                                           29, 26, 31, 30, 29, 26, 28, 28, 32, 36, 46, 39, 32, 34, 44, 35, 28, 28, 40, 55,
                                           41, 44, 48, 49, 52, 52, 52, 31, 39, 57, 61, 56, 50, 60, 46, 51, 52, 50};
    static unsigned char Quant50Tbl[71] = {255, 216, 255, 219, 0, 67, 0, 16, 11, 12, 14, 12, 10,
                                           16, 14, 13, 14, 18, 17, 16, 19, 24, 40, 26, 24, 22, 22, 24, 49, 35, 37, 29, 40,
                                           58, 51, 61, 60, 57, 51, 56, 55, 64, 72, 92, 78, 64, 68, 87, 69, 55, 56, 80, 109,
                                           81, 87, 95, 98, 103, 104, 103, 62, 77, 113, 121, 112, 100, 120, 92, 101, 103, 99};

    CALL_STACK_MESSAGE2(_T("ExtractWinThumbnail(%s)"), filename);
    *pptr = NULL;
    tmp = (LPTSTR)_tcsrchr(filename, '\\');
    if (!tmp)
    {
        tmp = (LPTSTR)filename; // can this ever happen?
    }
    else
    {
        tmp++;
    }
#ifdef _UNICODE
    i = tmp - filename;
    j = wcslen(filename);
    pwcFile = new OLECHAR[max(i + 9, j) + 1];
    lstrcpyn(pwcFile, filename, i);
#else
    // 'filename' is UTF-8 since plugin interface 104 -> decode it as UTF-8, not ACP
    i = MultiByteToWideChar(CP_UTF8, 0, filename, (int)(tmp - filename), NULL, 0);
    j = MultiByteToWideChar(CP_UTF8, 0, filename, -1, NULL, 0);
    pwcFile = new OLECHAR[max(i + 9, j) + 1];
    MultiByteToWideChar(CP_UTF8, 0, filename, (int)(tmp - filename), pwcFile, i);
#endif
    wcscpy(pwcFile + i, L"Thumbs.db");

    // get the last modification time (viewed file: open on the W layer)
    WCHAR* wFindName = SplU8ToWExtAlloc(filename);
    hFind = wFindName != NULL ? FindFirstFileW(wFindName, &ffd) : INVALID_HANDLE_VALUE;
    free(wFindName);
    if (hFind != INVALID_HANDLE_VALUE)
    {
        FindClose(hFind);
    }
    else
    { // what's wrong?
        memset(&ffd.ftLastWriteTime, 0, sizeof(ffd.ftLastWriteTime));
    }
    // Get FAT-format time - see comment below
    FileTimeToDosDateTime(&ffd.ftLastWriteTime, &fileDate, &fileTime);

    // feature 545: the exact form - the plain path of a folder "dir." opened the thumbnails of the folder "dir"
    WCHAR* wThumbsDb = SalExactPathWAlloc(pwcFile);
    hr = wThumbsDb == NULL ? E_OUTOFMEMORY : StgOpenStorage(wThumbsDb, NULL, STGM_DIRECT | STGM_READ | STGM_SHARE_EXCLUSIVE, NULL, 0, &pIStorage);
    free(wThumbsDb);
    if (!FAILED(hr))
    {
        hr = pIStorage->OpenStream(L"Catalog", NULL, STGM_READ | STGM_SHARE_EXCLUSIVE,
                                   NULL, &pIStream);
        if (!FAILED(hr))
        {
            // file structure:
            // hdr; some data; item array
            // each item:  cbSize, dwFileId, FILETIME, wcFileName
            CALL_STACK_MESSAGE1("ExtractWinThumbnail: Inside Thumbs.db");
#ifdef _UNICODE
            wcscpy(pwcFile, filename);
#else
            MultiByteToWideChar(CP_UTF8, 0, filename, -1, pwcFile, j); // 'filename' is UTF-8
#endif
            pwcFName = (LPWSTR)wcsrchr(pwcFile, '\\');
            if (!pwcFName)
            {
                pwcFName = pwcFile; // can this ever happen?
            }
            else
            {
                pwcFName++;
            }
            pIStream->Read(&hdr, sizeof(hdr), &nBytesRead);
            if (nBytesRead == 2 * 2 + 4)
            {
                // hdr.cbSize: 8 -> W2K; 16: XP: skip the rest of the header
                lint.QuadPart = hdr.cbSize;
                pIStream->Seek(lint, STREAM_SEEK_SET, NULL);

                while ((int)hdr.cnt-- > 0)
                {
                    pIStream->Read(&item, sizeof(item), &nBytesRead);
                    if (nBytesRead != 2 * 4 + 8)
                    {
                        break;
                    }
                    item.cbSize -= sizeof(item);
                    if ((int)item.cbSize > imglen)
                    {
                        delete pwcImg;
                        pwcImg = new OLECHAR[item.cbSize / 2 /*from bytes to chars*/];
                        imglen = item.cbSize;
                    }
                    pIStream->Read(pwcImg, item.cbSize, &nBytesRead);
                    if (nBytesRead != item.cbSize)
                    {
                        break;
                    }
                    // get the file name without path
                    pwcImgName = (LPWSTR)wcsrchr(pwcImg, '\\');
                    if (!pwcImgName)
                    {
                        pwcImgName = pwcImg;
                    }
                    else
                    {
                        pwcImgName++;
                    }
                    // got the thumbnailed filename -> check if it's the one we're looking for
                    if (!wcscmp(pwcImgName, pwcFName))
                    {
                        OLECHAR wcNumFName[10], *wcptr = wcNumFName;
                        ULARGE_INTEGER newPos;
#if 1
                        WORD fatDate, fatTime;

                        FileTimeToDosDateTime(&item.timeStamp, &fatDate, &fatTime);
                        if ((fatDate != fileDate) || (fatTime != fileTime))
                        {
                            // FAT time is rounded to multiple of 2 seconds.
                            // Better to compare these low-precision times otherwise we would reject
                            // thumb caches copied along with images to FAT disks
                            break;
                        }
#else
                        if (memcmp(&item.timeStamp, &ffd.ftLastWriteTime, sizeof(FILETIME)))
                        {
                            // timestamp does not match the time/date of the file
                            break;
                        }
#endif
                        pIStream->Release();
                        pIStream = NULL;

                        while (item.fileNum > 0)
                        {
                            *wcptr++ = (WCHAR)((item.fileNum % 10) + '0');
                            item.fileNum /= 10;
                        }
                        *wcptr = 0;

                        // open the stream with the thumbnail
                        hr = pIStorage->OpenStream(wcNumFName, NULL, STGM_READ | STGM_SHARE_EXCLUSIVE,
                                                   NULL, &pIStream);
                        if (!FAILED(hr))
                        {
                            lint.QuadPart = 0;
                            hr = pIStream->Seek(lint, STREAM_SEEK_END, &newPos);
                            if (!FAILED(hr))
                            {
                                // There are some 28 bytes of irrelevant or unknown meaning
                                // We also skip the SOF marker present here
                                lint.QuadPart = 28 + 2;
                                newPos.QuadPart -= 28 + 2;
                                pIStream->Seek(lint, STREAM_SEEK_SET, NULL);
                                *pptr = (unsigned char*)malloc(sizeof(HuffmanTbl) + sizeof(Quant75Tbl) + (int)newPos.QuadPart);
                                if (*pptr)
                                {
                                    // concatenate file header w/ appropriate quantization tables, Huffman tables
                                    // and the image data itself
                                    memcpy(*pptr, (hdr.version >= 5) ? Quant75Tbl : Quant50Tbl, sizeof(Quant75Tbl));
                                    memcpy(*pptr + sizeof(Quant75Tbl), HuffmanTbl, sizeof(HuffmanTbl));
                                    pIStream->Read(*pptr + sizeof(HuffmanTbl) + sizeof(Quant75Tbl), (DWORD)newPos.QuadPart, &nBytesRead);
                                    if (newPos.QuadPart == nBytesRead)
                                    {
                                        ret = sizeof(HuffmanTbl) + sizeof(Quant75Tbl) + (int)newPos.QuadPart;
                                    }
                                    else
                                    {
                                        free(*pptr);
                                        *pptr = NULL;
                                    }
                                }
                            }
                        }
                        break;
                    }
                }
            }
            if (pIStream)
            {
                pIStream->Release();
            }
        }
        pIStorage->Release();
    }
    else
    {
        // the thumbnail is stored in an alternate data stream of the viewed file; build the
        // "<path>:<stream>" name in UTF-16 and open it on the W layer (Unicode + long paths)
        WCHAR* wFile = SplU8ToWExtAlloc(filename);
        WCHAR* wStreamName = NULL;
        if (wFile != NULL)
        {
            static const WCHAR stream[] = L":\5Q30lsldxJoudresxAaaqpcawXc";
            wStreamName = (WCHAR*)malloc((wcslen(wFile) + wcslen(stream) + 1) * sizeof(WCHAR));
            if (wStreamName != NULL)
            {
                wcscpy(wStreamName, wFile);
                wcscat(wStreamName, stream);
            }
        }
        free(wFile);
        if (wStreamName != NULL)
        {
            HANDLE hFile;

            // plain path: the exact form of the file with the name of its stream
            hFile = CreateFileW(wStreamName, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
            free(wStreamName);
            if (hFile != INVALID_HANDLE_VALUE)
            {
                CALL_STACK_MESSAGE1("ExtractWinThumbnail: Parsing ADS");
                j = SetFilePointer(hFile, 0, NULL, FILE_END) - 140 - 2;
                if (j > 0)
                {
                    SetFilePointer(hFile, 0x74, NULL, FILE_BEGIN);
                    *pptr = (unsigned char*)malloc(sizeof(HuffmanTbl) + sizeof(Quant50Tbl) + j);
                    if (*pptr)
                    {
                        WORD fatDate, fatTime;

                        ReadFile(hFile, *pptr, 140 + 2 - 0x74, &nBytesRead, NULL);
                        FileTimeToDosDateTime((FILETIME*)*pptr, &fatDate, &fatTime);
                        if ((fatDate == fileDate) && (fatTime == fileTime))
                        {
                            // FAT time is rounded to multiple of 2 seconds.
                            // Better to compare these low-precision times otherwise we would reject

                            // concatenate file header w/ appropriate quantization tables, Huffman tables
                            // and the image data itself
                            memcpy(*pptr, Quant50Tbl, sizeof(Quant75Tbl));
                            memcpy(*pptr + sizeof(Quant50Tbl), HuffmanTbl, sizeof(HuffmanTbl));
                            ReadFile(hFile, *pptr + sizeof(HuffmanTbl) + sizeof(Quant75Tbl), j, &nBytesRead, NULL);
                            if (j == (int)nBytesRead)
                            {
                                ret = sizeof(HuffmanTbl) + sizeof(Quant75Tbl) + j;
                            }
                            else
                            {
                                free(*pptr);
                                *pptr = NULL;
                            }
                        }
                        else
                        {
                            // wrong time stamp -> ignore the thumbnail
                            free(*pptr);
                            *pptr = NULL;
                        }
                    }
                }
                CloseHandle(hFile);
            }
        }
    }
    delete pwcImg;
    delete pwcFile;
    return ret;
} /* ExtractWinThumbnail */

// open the specified file and convert it into a sequence of DWORDs
// i.e. 24 bits for color (R, G, B) and 8 bits of padding
// the size of one row in bytes is: image_width * sizeof(DWORD)

BOOL CPluginInterfaceForThumbLoader::LoadThumbnail(LPCTSTR filename, int thumbWidth, int thumbHeight,
                                                   CSalamanderThumbnailMakerAbstract* thumbMaker,
                                                   BOOL fastThumbnail)
{
    CALL_STACK_MESSAGE5(_T("CPluginInterfaceForThumbLoader::LoadThumbnail(%s, %d, %d, , %d)"),
                        filename, thumbWidth, thumbHeight, fastThumbnail);

    PVSaveImageInfo sii;
    LPPVHandle hPVImage;
    PVImageInfo pvii;
    PVOpenImageExInfo pvoi;
    sReadMemFuncData rmfd;
    PVCODE code;
    unsigned char* thumbData = NULL;
    DWORD pictureFlags = 0;
    BOOL fromWinThumb = FALSE; // Thumbs.db/ADS fallback in use
    DWORD effWidth, effHeight;

    // feature 064 (contract C4): open the real file first - the WIC engine can
    // serve the thumbnail from an embedded EXIF preview or a reduced-resolution
    // decode; the Thumbs.db/ADS probe used to run for every file on every round
    // and is now only the fallback when the file cannot be opened as an image
    pvoi.cbSize = sizeof(pvoi);
    /* PVFF_FAST: Discard/do not alloc all unnecessary info */
    pvoi.Flags = PVFF_FAST | (G.IgnoreThumbnails ? 0 : (fastThumbnail ? PVOF_THUMBNAIL : 0));
    // 'filename' is UTF-8; the WIC engine opens Unicode/long paths directly (feature 006)
    pvoi.FileName = filename;
    pvoi.DataSize = 0;
    code = PVW32DLL.PVOpenImageEx(&hPVImage, &pvoi, &pvii, sizeof(pvii));
    if (code != PVC_OK && !G.IgnoreThumbnails)
    {
        pvoi.DataSize = ExtractWinThumbnail(filename, &thumbData);
        if (pvoi.DataSize)
        {
            fromWinThumb = TRUE;
            pvoi.Flags |= PVOF_USERDEFINED_INPUT;
            pvoi.ReadFunc = MyMemReadFunc;
            pvoi.SeekFunc = MyMemSeekFunc;
            pvoi.Handle = &rmfd;
            rmfd.Size = pvoi.DataSize;
            rmfd.Pos = 0;
            rmfd.Buffer = thumbData;
            code = PVW32DLL.PVOpenImageEx(&hPVImage, &pvoi, &pvii, sizeof(pvii));
        }
    }
    if (code != PVC_OK)
    {
        free(thumbData);
        return FALSE; // probably not a bitmap
    }
    if (SalImageOverMegapixels(pvii.Width, pvii.Height, G.MaxThumbImgSize))
    {
        // image too large and presumably thumbnailing it would take too much time
        free(thumbData);
        PVW32DLL.PVCloseImage(hPVImage);
        return FALSE;
    }

    /* Set transparent handle - must precede the fast path, which composites
       alpha sources over this background (feature 064) */
    CALL_STACK_MESSAGE1("PVW32DLL.PVSetBkHandle");
    PVW32DLL.PVSetBkHandle(hPVImage, G.rgbPanelBackground);

    // feature 064: cheapest pixel source (EXIF preview in the fast round,
    // reduced-resolution decode otherwise); when nothing cheaper is available
    // the classic full decode inside PVSaveImage still applies
    effWidth = pvii.Width;
    effHeight = pvii.Height;
    if (!fromWinThumb)
    {
        int onlyPreview = FALSE;
        if (WicPrepareThumbnailSource(hPVImage, thumbWidth, thumbHeight,
                                      fastThumbnail && !G.IgnoreThumbnails,
                                      &effWidth, &effHeight, &onlyPreview) == PVC_OK)
        {
            if (onlyPreview)
                pictureFlags |= SSTHUMB_ONLY_PREVIEW; // core schedules the quality round
        }
        else
        {
            effWidth = pvii.Width;
            effHeight = pvii.Height;
        }
    }

    // EXIF orientation via WIC metadata (feature 064, contract C5) - restores
    // rotated panel thumbnails; the old EXIF.DLL path needed engine flags the
    // WIC engine never set, so it was unreachable since feature 006
    switch (WicGetExifOrientation(hPVImage))
    {
        //         case 1: /* normal case */
    case 2:
        pictureFlags |= SSTHUMB_MIRROR_HOR;
        break;
    case 3:
        pictureFlags |= SSTHUMB_MIRROR_HOR | SSTHUMB_MIRROR_VERT;
        break;
    case 4:
        pictureFlags |= SSTHUMB_MIRROR_VERT;
        break;
    case 5:
        pictureFlags |= SSTHUMB_MIRROR_VERT | SSTHUMB_ROTATE_90CW;
        break;
    case 6:
        pictureFlags |= SSTHUMB_ROTATE_90CW;
        break;
    case 7:
        pictureFlags |= SSTHUMB_MIRROR_HOR | SSTHUMB_ROTATE_90CW;
        break;
    case 8:
        pictureFlags |= SSTHUMB_MIRROR_VERT | SSTHUMB_MIRROR_HOR | SSTHUMB_ROTATE_90CW;
        break;
    }
    if (pictureFlags & SSTHUMB_ROTATE_90CW)
    {
        // the maker rotates after shrinking; the shrink box must be swapped so
        // the rotated result fits the requested thumbnail box
        int tmp = thumbWidth;
        thumbWidth = thumbHeight;
        thumbHeight = tmp;
    }
    if (fromWinThumb && (pvii.Width < (DWORD)thumbWidth) && (pvii.Height < (DWORD)thumbHeight))
    {
        pictureFlags |= SSTHUMB_ONLY_PREVIEW;
    }
    // legacy engine-flag translations kept for completeness (the WIC engine
    // reports none of these flags - only PVFF_EXIF, since 267)
    if ((pvii.Flags & PVFF_BOTTOMTOTOP) == PVFF_BOTTOMTOTOP)
    {
        pictureFlags |= SSTHUMB_MIRROR_VERT;
    }
    if (pvii.Flags & PVFF_FLIP_HOR)
    {
        pictureFlags |= SSTHUMB_MIRROR_HOR;
    }
    memset(&sii, 0, sizeof(sii));
    sii.cbSize = sizeof(sii);
    sii.Format = PVF_RAW;
    sii.Compression = PVCS_NO_COMPRESSION;
    sii.Colors = PV_COLOR_TC32;
    sii.ColorModel = PVCM_RGB;

    if (((int)effWidth >= 8 * thumbWidth) || ((int)effHeight >= 8 * thumbHeight))
    {
        sii.Flags |= PVSF_SUPERFAST;
    }

    /*     if (pvii.Flags & PVFF_ROTATE90) {
        sii.Flags |= PVSF_ROTATE90;
     }*/
    // Ask the lib to do upside-down mirror possibly to avoid caching.
    // Works only if no simultaneous rotation
    // 2007.05.03: Do not rotate Win2K NTFS ADS thumbnails
    if (((pvii.Flags & (PVFF_BOTTOMTOTOP | PVFF_ROTATE90)) == PVFF_BOTTOMTOTOP) && !fromWinThumb)
    {
        sii.Flags |= PVSF_FLIP_VERT;
    }
    /*     if (pvii.Flags & PVFF_FLIP_HOR) {
        sii.Flags |= PVSF_FLIP_HOR;
     }*/

    { // Group needed by CALL_STACK_MESSAGE macros
        sWriteFuncData wfd;

        CALL_STACK_MESSAGE3("PVW32DLL.PVSaveImage, thumbFlags: %x, sii.Flags: %x", pictureFlags, sii.Flags);

        wfd.thumbMaker = thumbMaker;
        wfd.bytesperline = effWidth * 4; // rows arrive at the effective (possibly reduced) size (feature 064)
        wfd.Size = wfd.bytesperline * effHeight;
        code = PVW32DLL.CreateThumbnail(hPVImage, &sii, pvii.CurrentImage, effWidth, effHeight,
                                        thumbWidth, thumbHeight, thumbMaker, pictureFlags, ThumbProgressProc, &wfd);

        // close the image
        CALL_STACK_MESSAGE1("PVW32DLL.PVCloseImage");
        free(thumbData);
        PVW32DLL.PVCloseImage(hPVImage);
    }
    // PVC_OK covers both full delivery and a consumer-side stop; real decode/
    // export failures must fall through so the core can try another loader
    return code == PVC_OK;
}

PVCODE CreateThumbnail(LPPVHandle hPVImage, LPPVSaveImageInfo pSii, int imageIndex, DWORD imgWidth, DWORD imgHeight,
                       int thumbWidth, int thumbHeight, CSalamanderThumbnailMakerAbstract* thumbMaker, DWORD thumbFlags,
                       TProgressProc progressProc, void* progressProcArg)
{
    if (thumbMaker->SetParameters(imgWidth, imgHeight, thumbFlags))
    {
        /* Image is saved using user-defined output handling functions */
        pSii->Flags |= PVSF_USERDEFINED_OUTPUT;
        pSii->WriteFunc = MyWriteFunc;
        pSii->SeekFunc = MySeekFunc;

        /* progressProcArg is passed as handle also to WriteFunc and SeekFunc */
        return PVW32DLL.PVSaveImage(hPVImage, NULL, pSii, progressProc, progressProcArg, imageIndex);
    }

    // thumbMaker->SetParameters can basically fail only because of out of memory
    return PVC_OOM;
}

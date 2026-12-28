// SPDX-FileCopyrightText: 2023 Open Salamander Authors
// SPDX-License-Identifier: GPL-2.0-or-later
// CommentsTranslationProject: TRANSLATED

#include "precomp.h"

#include "shellib.h"
#include "salclip.h"
#include "cfgdlg.h"
#include "plugins.h"
extern "C"
{
#include "shexreg.h"
}
#include "salshlib.h"
#include "salshelllink.h" // feature 194
#include "salmydocs.h"    // feature 386
#include "salfolderpick.h" // feature 453
#include "salexactpath.h"  // feature 523
#include "salshellname.h"  // feature 526
#include "common/salshdelete.h" // feature 542: SalShDelDisplayCut

// original location in fileswnd.h (kept here only because of MakeCopyOfName in CImpDropTarget::ProcessClipboardData)
extern BOOL OurClipDataObject; // TRUE when "paste" is done with our IDataObject
                               // (detecting our custom copy/move routine with foreign data)

// feature 528: see fileswnd.h
class CFilesWindow;
extern CFilesWindow* DropSourcePanel;
extern CSalHeapString DropFSTargetPath;

void* LastSafeDataObject = NULL;

DWORD ExecuteAssociationTlsIndex = TLS_OUT_OF_INDEXES; // allows only one call at a time (prevents recursion) in each thread

BOOL DragFromPluginFSEffectIsFromPlugin = FALSE;

// converts a name from a legacy ANSI clipboard format (CP_ACP) to allocated
// UTF-8 (feature 004); ASCII fast path just copies bytes; free() the result;
// returns NULL for bytes invalid in the code page or on low memory
static char* LegacyAToU8Alloc(const char* s, int len)
{
    if (len == -1)
        len = (int)strlen(s);
    if (SalIsASCII(s, len))
    {
        char* copy = (char*)malloc(len + 1);
        if (copy != NULL)
        {
            memcpy(copy, s, len);
            copy[len] = 0;
        }
        return copy;
    }
    // feature 516: strictly - bytes that are not valid text of the code page give NULL (the callers
    // refuse); the lenient decode put a substitute character into the name = another file
    return SalAcpToU8AllocStrict(s, len, CP_ACP);
}

//*****************************************************************************
//
// CCopyMoveRecord
//

CCopyMoveRecord::CCopyMoveRecord(const char* fileName, const char* mapName)
{
    FileName = AllocChars(fileName);
    MapName = AllocChars(mapName);
    Failed = (fileName != NULL && FileName == NULL) || (mapName != NULL && MapName == NULL);
}

CCopyMoveRecord::CCopyMoveRecord(const wchar_t* fileName, const char* mapName)
{
    FileName = AllocChars(fileName);
    MapName = AllocChars(mapName);
    Failed = (fileName != NULL && FileName == NULL) || (mapName != NULL && MapName == NULL);
}

CCopyMoveRecord::CCopyMoveRecord(const char* fileName, const wchar_t* mapName)
{
    FileName = AllocChars(fileName);
    MapName = AllocChars(mapName);
    Failed = (fileName != NULL && FileName == NULL) || (mapName != NULL && MapName == NULL);
}

CCopyMoveRecord::CCopyMoveRecord(const wchar_t* fileName, const wchar_t* mapName)
{
    FileName = AllocChars(fileName);
    MapName = AllocChars(mapName);
    Failed = (fileName != NULL && FileName == NULL) || (mapName != NULL && MapName == NULL);
}

char* CCopyMoveRecord::AllocChars(const char* name)
{
    if (name == NULL)
        return NULL;

    // narrow names come from legacy ANSI clipboard formats: code-page text, stored as UTF-8 (feature
    // 004); feature 516: when the conversion fails (bytes invalid in the code page, low memory) the
    // name is not stored - the raw code-page bytes are never taken as UTF-8 (they named another
    // file); the caller refuses
    char* newName = LegacyAToU8Alloc(name, -1);
    if (newName == NULL)
        TRACE_E("CCopyMoveRecord::AllocChars(): cannot store a narrow name as UTF-8");
    return newName;
}

char* CCopyMoveRecord::AllocChars(const wchar_t* name)
{
    if (name == NULL)
        return NULL;

    // wide names are stored as UTF-8 (feature 004). Every UTF-16 text converts (WTF-8 keeps a lone
    // surrogate, feature 066), so this fails only on low memory; feature 516: then the name is not
    // stored - never converted through the code page (best-fit "voila" for "voil\u00e0" = another
    // file, a Move would act on it); the caller refuses. Feature 523: a \\?\X:\ (\\?\UNC\) path - the
    // program's own Ctrl+C puts one there for an item Win32 would read as another ('twin.', 'gap ',
    // 'NUL') - is stored as the program's plain path, which its file layer opens exactly; any other
    // \\?\ path (\\?\Volume{...}\) has no plain form and is stored as it is (salexactpath.h)
    char* newName = SalExactPathHasPlainForm(name) ? SalPathFromWAlloc(name) : SalWToU8Alloc(name);
    if (newName == NULL)
        TRACE_E(LOW_MEMORY);
    return newName;
}

//*****************************************************************************
//
// DestroyCopyMoveData
//

void DestroyCopyMoveData(CCopyMoveData* data)
{
    if (data != NULL)
    {
        int i;
        for (i = 0; i < data->Count; i++)
        {
            if (data->At(i)->FileName != NULL)
                free(data->At(i)->FileName);
            if (data->At(i)->MapName != NULL)
                free(data->At(i)->MapName);
        }
        delete data;
    }
}

//*****************************************************************************
//
// CImpDropTarget
//

void CImpDropTarget::SetDirectory(const char* path, DWORD grfKeyState, POINTL pt,
                                  DWORD* effect, IDataObject* dataObject, BOOL tgtIsFile,
                                  int tgtType)
{
    CALL_STACK_MESSAGE5("CImpDropTarget::SetDirectory(%s, 0x%X, , , , %d, %d)", path,
                        grfKeyState, tgtIsFile, tgtType);

    if (path == NULL)
    {
        if (CurDirDropTarget != NULL)
        {
            CurDirDropTarget->DragLeave();
            CurDirDropTarget->Release();
        }
        CurDirDropTarget = NULL;
        CurDir[0] = 0;
        TgtType = idtttWindows;
        return;
    }

    TgtType = tgtType;
    if (tgtType == idtttWindows)
    {
        if (strcmp(path, CurDir) != 0 || CurDirDropTarget == NULL)
        {
            if (CurDirDropTarget != NULL)
            {
                CurDirDropTarget->DragLeave();
                CurDirDropTarget->Release();
            }
            if (tgtIsFile && dataObject != NULL && IsFakeDataObject(dataObject, NULL, NULL, 0))
                CurDirDropTarget = NULL;
            else
                CurDirDropTarget = CreateIDropTarget(OwnerWindow, path);
            if (CurDirDropTarget != NULL && dataObject != NULL && effect != NULL)
            {
                if (CurDirDropTarget->DragEnter(dataObject, grfKeyState, pt, effect) != S_OK)
                { // drop-target error -> release it
                    CurDirDropTarget->Release();
                    CurDirDropTarget = NULL;
                    CurDir[0] = 0;
                    return;
                }
            }
            strcpy(CurDir, path);
        }
    }
    else // archives + filesystem
    {
        if (CurDirDropTarget != NULL)
        {
            CurDirDropTarget->DragLeave();
            CurDirDropTarget->Release();
        }
        CurDirDropTarget = NULL;
        strcpy(CurDir, path);
    }
}

const char* FindNextString(const char* txt)
{
    while (*txt++ != 0)
        ;
    return txt;
}

const wchar_t* FindNextString(const wchar_t* txt)
{
    while (*txt++ != 0)
        ;
    return txt;
}

// feature 516: adds 'cr' to 'array' unless one of its names could not be stored (cr->Failed) - then
// the record is released and FALSE returned, and the caller refuses the whole operation (as when a
// record cannot be created): no copy / move starts with a name missing or guessed
static BOOL AddCopyMoveRecord(CCopyMoveData* array, CCopyMoveRecord* cr)
{
    if (cr->Failed)
    {
        TRACE_E("ProcessClipboardData(): a dropped or pasted name could not be stored, the operation is refused");
        if (cr->FileName != NULL)
            free(cr->FileName);
        if (cr->MapName != NULL)
            free(cr->MapName);
        delete cr;
        return FALSE;
    }
    array->Add(cr);
    if (!array->IsGood()) // the array could not grow: the record is not in it - release it here
    {
        array->ResetState();
        TRACE_E(LOW_MEMORY);
        if (cr->FileName != NULL)
            free(cr->FileName);
        if (cr->MapName != NULL)
            free(cr->MapName);
        delete cr;
        return FALSE;
    }
    return TRUE;
}

BOOL CImpDropTarget::ProcessClipboardData(BOOL copy, const DROPFILES* data,
                                          const char* mapA, const wchar_t* mapW)
{
    CALL_STACK_MESSAGE4("CImpDropTarget::ProcessClipboardData(%d, , %s, %S)", copy, mapA, mapW);
    BOOL ret = FALSE;
    CCopyMoveData* array = new CCopyMoveData(100, 50);
    if (array != NULL)
    {
        // array->MakeCopyOfName will be TRUE if it is our own copy & paste from the clipboard
        // (copying with the rule that if the destination already exists, "Copy of ..." will be created)
        //    array->MakeCopyOfName = copy && OurClipDataObject && mapA == NULL && mapW == NULL;  // to make it work even through drag&drop
        array->MakeCopyOfName = copy && mapA == NULL && mapW == NULL; // only our data object arrives here

        if (data->fWide)
        {
            const wchar_t* fileW = (wchar_t*)(((char*)data) + data->pFiles);
            while (1) // double null terminated, assumes no empty strings (start)
            {
                if (*fileW == 0)
                {
                    ret = DoCopyMove(copy, CurDir, array, DoCopyMoveParam);
                    array = NULL; // released by DoCopyMove
                    break;
                }
                CCopyMoveRecord* cr;
                if (mapA != NULL)
                    cr = new CCopyMoveRecord(fileW, mapA);
                else
                    cr = new CCopyMoveRecord(fileW, mapW);
                if (cr == NULL || !AddCopyMoveRecord(array, cr)) // feature 516: a name not stored refuses all
                    break;
                if (!array->IsGood())
                {
                    array->ResetState();
                    break;
                }
                fileW = FindNextString(fileW);
                if (mapA != NULL && *mapA != 0)
                    mapA = FindNextString(mapA);
                else if (mapW != NULL && *mapW != 0)
                    mapW = FindNextString(mapW);
            }
        }
        else
        {
            const char* fileA = ((char*)data) + data->pFiles;
            while (1) // double null terminated, assumes no empty strings (start)
            {
                if (*fileA == 0)
                {
                    ret = DoCopyMove(copy, CurDir, array, DoCopyMoveParam);
                    array = NULL; // released by DoCopyMove
                    break;
                }
                CCopyMoveRecord* cr;
                if (mapA != NULL)
                    cr = new CCopyMoveRecord(fileA, mapA);
                else
                    cr = new CCopyMoveRecord(fileA, mapW);
                if (cr == NULL || !AddCopyMoveRecord(array, cr)) // feature 516: a name not stored refuses all
                    break;
                if (!array->IsGood())
                {
                    array->ResetState();
                    break;
                }
                fileA = FindNextString(fileA);
                if (mapA != NULL && *mapA != 0)
                    mapA = FindNextString(mapA);
                else if (mapW != NULL && *mapW != 0)
                    mapW = FindNextString(mapW);
            }
        }
        if (array != NULL)
            DestroyCopyMoveData(array);
    }
    return ret;
}

BOOL CImpDropTarget::TryCopyOrMove(BOOL copy, IDataObject* pDataObject, UINT CF_FileMapA,
                                   UINT CF_FileMapW, BOOL cfFileMapA, BOOL cfFileMapW)
{
    CALL_STACK_MESSAGE2("CImpDropTarget::TryCopyOrMove(%d, , , , ,)", copy);

    FORMATETC formatEtc;
    formatEtc.cfFormat = CF_HDROP;
    formatEtc.ptd = NULL;
    formatEtc.dwAspect = DVASPECT_CONTENT;
    formatEtc.lindex = -1;
    formatEtc.tymed = TYMED_HGLOBAL;

    STGMEDIUM stgMedium;
    stgMedium.tymed = TYMED_HGLOBAL;
    stgMedium.hGlobal = NULL;
    stgMedium.pUnkForRelease = NULL;

    BOOL ret = FALSE;
    if (pDataObject->GetData(&formatEtc, &stgMedium) == S_OK)
    {
        if (stgMedium.tymed == TYMED_HGLOBAL && stgMedium.hGlobal != NULL)
        {
            SIZE_T dataSize = GlobalSize(stgMedium.hGlobal);
            DROPFILES* data = (DROPFILES*)HANDLES(GlobalLock(stgMedium.hGlobal));
            // feature 516: the list is parsed by ProcessClipboardData up to its terminators - it must
            // end inside the block (a malformed list was read past it)
            if (data != NULL && (dataSize < sizeof(DROPFILES) || data->pFiles < sizeof(DROPFILES) ||
                                 SalScanDropFiles(data, dataSize, NULL) <= 0))
            {
                TRACE_E("CImpDropTarget::TryCopyOrMove(): a malformed file list is refused");
                HANDLES(GlobalUnlock(stgMedium.hGlobal));
                data = NULL;
            }
            if (data != NULL)
            {
                if (cfFileMapA || cfFileMapW)
                {
                    formatEtc.cfFormat = (CLIPFORMAT)(cfFileMapA ? CF_FileMapA : CF_FileMapW);
                    formatEtc.ptd = NULL;
                    formatEtc.dwAspect = DVASPECT_CONTENT;
                    formatEtc.lindex = -1;
                    formatEtc.tymed = TYMED_HGLOBAL;

                    STGMEDIUM stgMediumMap;
                    stgMediumMap.tymed = TYMED_HGLOBAL;
                    stgMediumMap.hGlobal = NULL;
                    stgMediumMap.pUnkForRelease = NULL;

                    if (pDataObject->GetData(&formatEtc, &stgMediumMap) == S_OK)
                    {
                        if (stgMediumMap.tymed == TYMED_HGLOBAL && stgMediumMap.hGlobal != NULL)
                        {
                            SIZE_T mapSize = GlobalSize(stgMediumMap.hGlobal);
                            void* map = HANDLES(GlobalLock(stgMediumMap.hGlobal));
                            // feature 516: the map must also end inside its block
                            if (map != NULL && SalScanStringList(map, mapSize, !cfFileMapA) < 0)
                            {
                                TRACE_E("CImpDropTarget::TryCopyOrMove(): a malformed file-name map is refused");
                                HANDLES(GlobalUnlock(stgMediumMap.hGlobal));
                                map = NULL;
                            }
                            if (map != NULL)
                            {
                                ret = ProcessClipboardData(copy, data,
                                                           (char*)(cfFileMapA ? map : NULL),
                                                           (wchar_t*)(cfFileMapA ? NULL : map));
                                HANDLES(GlobalUnlock(stgMediumMap.hGlobal));
                            }
                        }
                        ReleaseStgMedium(&stgMediumMap);
                    }
                }
                else
                    ret = ProcessClipboardData(copy, data, NULL, NULL);
                HANDLES(GlobalUnlock(stgMedium.hGlobal));
            }
        }
        ReleaseStgMedium(&stgMedium);
    }
    return ret;
}

BOOL SalGetHDropLongestPathLen(IDataObject* pDataObject, int* longestLen)
{
    if (longestLen != NULL)
        *longestLen = 0;
    if (pDataObject == NULL)
        return FALSE;

    FORMATETC formatEtc;
    formatEtc.cfFormat = CF_HDROP;
    formatEtc.ptd = NULL;
    formatEtc.dwAspect = DVASPECT_CONTENT;
    formatEtc.lindex = -1;
    formatEtc.tymed = TYMED_HGLOBAL;

    STGMEDIUM stgMedium;
    stgMedium.tymed = TYMED_HGLOBAL;
    stgMedium.hGlobal = NULL;
    stgMedium.pUnkForRelease = NULL;

    BOOL ret = FALSE;
    if (pDataObject->GetData(&formatEtc, &stgMedium) == S_OK)
    {
        if (stgMedium.tymed == TYMED_HGLOBAL && stgMedium.hGlobal != NULL)
        {
            SIZE_T size = GlobalSize(stgMedium.hGlobal);
            DROPFILES* data = (DROPFILES*)HANDLES(GlobalLock(stgMedium.hGlobal));
            if (data != NULL)
            {
                ret = SalScanDropFiles(data, size, longestLen) > 0;
                HANDLES(GlobalUnlock(stgMedium.hGlobal));
            }
        }
        ReleaseStgMedium(&stgMedium);
    }
    return ret;
}

int SalGetDropFirstPathU8(IDataObject* pDataObject, char** pathU8, int* count)
{
    if (pathU8 != NULL)
        *pathU8 = NULL;
    if (count != NULL)
        *count = 0;
    if (pDataObject == NULL || pathU8 == NULL)
        return SAL_DROPPATH_NONE;

    FORMATETC formatEtc;
    formatEtc.cfFormat = CF_HDROP;
    formatEtc.ptd = NULL;
    formatEtc.dwAspect = DVASPECT_CONTENT;
    formatEtc.lindex = -1;
    formatEtc.tymed = TYMED_HGLOBAL;

    STGMEDIUM stgMedium;
    stgMedium.tymed = TYMED_HGLOBAL;
    stgMedium.hGlobal = NULL;
    stgMedium.pUnkForRelease = NULL;

    int ret = SAL_DROPPATH_NONE;
    if (pDataObject->GetData(&formatEtc, &stgMedium) == S_OK)
    {
        if (stgMedium.tymed == TYMED_HGLOBAL && stgMedium.hGlobal != NULL)
        {
            // feature 516: the block is read only within its size (a 260-byte copy of the first name
            // overwrote the stack of the user menu bar; the code-page fallbacks gave other names)
            SIZE_T size = GlobalSize(stgMedium.hGlobal);
            DROPFILES* data = (DROPFILES*)HANDLES(GlobalLock(stgMedium.hGlobal));
            if (data != NULL)
            {
                ret = SalDropFilesFirstPathU8(data, size, CP_ACP, pathU8, count);
                HANDLES(GlobalUnlock(stgMedium.hGlobal));
            }
        }
        ReleaseStgMedium(&stgMedium);
    }
    return ret;
}

BOOL IsSimpleSelection(IDataObject* pDataObject, CDragDropOperData* namesList)
{
    CALL_STACK_MESSAGE1("IsSimpleSelection()");
    BOOL ret = FALSE;
    if (pDataObject != NULL && !IsFakeDataObject(pDataObject, NULL, NULL, 0)) // data from an archive or plug-in filesystem are not accepted here
    {
        IEnumFORMATETC* enumFormat;
        if (pDataObject->EnumFormatEtc(DATADIR_GET, &enumFormat) == S_OK)
        {
            BOOL cfHDrop = FALSE;
            BOOL cfFileMapA = FALSE;
            BOOL cfFileMapW = FALSE;
            UINT CF_FileMapA = RegisterClipboardFormat(CFSTR_FILENAMEMAPA);
            UINT CF_FileMapW = RegisterClipboardFormat(CFSTR_FILENAMEMAPW);

            // Windows XP Remote Desktop problem, viz https://forum.altap.cz/viewtopic.php?p=13176#13176
            // If we detect truncated versions of format names, it is almost certainly Remote Desktop
            // and we must not call pDataObject->GetData(), because that would trigger copying the file on the remote machine
            // to our temp directory and we would stay frozen during that time
            // Since Windows Vista the problem has been fixed and the names are no longer truncated, so this patch
            // concerns only XP.
            BOOL cfRemoteDesktop1 = FALSE;
            BOOL cfRemoteDesktop2 = FALSE;
            BOOL cfRemoteDesktop3 = FALSE;
            UINT CF_RemoteDesktop1 = RegisterClipboardFormat("Preferred DropEf");
            UINT CF_RemoteDesktop2 = RegisterClipboardFormat("Shell Object Off");
            UINT CF_RemoteDesktop3 = RegisterClipboardFormat("Shell IDList Arr");

            FORMATETC formatEtc;
            enumFormat->Reset();
            while (enumFormat->Next(1, &formatEtc, NULL) == S_OK)
            {
                // debug only
                // char formatName[1000];
                // if (GetClipboardFormatName(formatEtc.cfFormat, formatName, 1000) == 0)
                //   formatName[0] = 0;
                // TRACE_I("formatEtc.cfFormat="<<formatEtc.cfFormat<<" tymed="<<formatEtc.tymed<<" name:"<<formatName);

                if (formatEtc.cfFormat == CF_FileMapA)
                    cfFileMapA = TRUE;
                if (formatEtc.cfFormat == CF_FileMapW)
                    cfFileMapW = TRUE;
                if (formatEtc.cfFormat == CF_HDROP)
                    cfHDrop = TRUE;
                if (formatEtc.cfFormat == CF_RemoteDesktop1)
                    cfRemoteDesktop1 = TRUE;
                if (formatEtc.cfFormat == CF_RemoteDesktop2)
                    cfRemoteDesktop2 = TRUE;
                if (formatEtc.cfFormat == CF_RemoteDesktop3)
                    cfRemoteDesktop3 = TRUE;
            }
            enumFormat->Release();

            BOOL remoteDesktop = cfRemoteDesktop1 && cfRemoteDesktop2 && cfRemoteDesktop3; // do the data come from Remote Desktop

            if (cfHDrop && !cfFileMapA && !cfFileMapW && !remoteDesktop) // no mapping (we block the Recycle Bin)
            {
                FORMATETC formatEtc2;
                formatEtc2.cfFormat = CF_HDROP;
                formatEtc2.ptd = NULL;
                formatEtc2.dwAspect = DVASPECT_CONTENT;
                formatEtc2.lindex = -1;
                formatEtc2.tymed = TYMED_HGLOBAL;

                STGMEDIUM stgMedium;
                stgMedium.tymed = TYMED_HGLOBAL;
                stgMedium.hGlobal = NULL;
                stgMedium.pUnkForRelease = NULL;

                if (pDataObject->GetData(&formatEtc2, &stgMedium) == S_OK)
                {
                    if (stgMedium.tymed == TYMED_HGLOBAL && stgMedium.hGlobal != NULL)
                    {
                        DROPFILES* data = (DROPFILES*)HANDLES(GlobalLock(stgMedium.hGlobal));
                        if (data != NULL)
                        {
                            int prefixLen = -1;
                            wchar_t prefixBuf[MAX_PATH]; // fast case; prefixes >= MAX_PATH go to the heap (feature 027)
                            prefixBuf[0] = 0;
                            void* prefixHeap = NULL; // heap block when the common prefix does not fit prefixBuf
                            if (data->fWide)
                            {
                                wchar_t* prefix = prefixBuf;
                                const wchar_t* itemW = (wchar_t*)(((char*)data) + data->pFiles);
                                WCHAR* plainW = NULL;
                                while (1) // double null terminated, assumes no empty strings (start)
                                {
                                    // feature 542: an item in its exact form (\\?\C:\dir\twin., from a drag or
                                    // Ctrl+C of the program) is read as the program's plain path, so that it
                                    // shares its folder with the other items
                                    if (plainW != NULL)
                                        free(plainW);
                                    plainW = SalExactPathPlainWAlloc(itemW);
                                    if (plainW == NULL)
                                    {
                                        TRACE_E(LOW_MEMORY);
                                        ret = FALSE;
                                        break;
                                    }
                                    const wchar_t* fileW = plainW;
                                    if (*fileW == 0) // no more names, success!
                                    {
                                        if (namesList != NULL) // add the common path of all names to namesList
                                        {
                                            // the path is stored as UTF-8 (feature 004); heap conversion so prefixes
                                            // beyond MAX_PATH survive (feature 027). Feature 259: no code-page
                                            // fallback (it gave another path, cut at 259 bytes) - a failed conversion
                                            // (low memory; WTF-8 takes every UTF-16 text) refuses the selection
                                            char* prefixU8 = SalWToU8Alloc(prefix);
                                            if (prefixU8 == NULL)
                                            {
                                                TRACE_E("IsSimpleSelection(): cannot convert the source path to UTF-8");
                                                ret = FALSE;
                                                break;
                                            }
                                            if (strlen(prefixU8) < SAL_MAX_PATH_UTF8) // SrcPath is SAL-sized (feature 013)
                                                strcpy(namesList->SrcPath, prefixU8);
                                            else
                                            {
                                                namesList->SrcPath[0] = 0;
                                                namesList->SrcPathTooLong = TRUE; // feature 259: said as "too long", not as a Unicode problem
                                            }
                                            free(prefixU8);
                                            if (prefixLen < 3)
                                                SalPathAddBackslash(namesList->SrcPath, SAL_MAX_PATH_UTF8);
                                        }
                                        ret = TRUE;
                                        break;
                                    }

                                    // test the common path of all listed names
                                    const wchar_t* s = fileW;
                                    const wchar_t* lastBackslash = NULL; // last backslash (except the one at the end of the string)
                                    while (*s != 0)
                                    {
                                        if (*s == L'\\' && *(s + 1) != 0)
                                            lastBackslash = s;
                                        s++;
                                    }
                                    if (lastBackslash != NULL)
                                    {
                                        if (lastBackslash - fileW == prefixLen)
                                        {
                                            if (CompareStringW(LOCALE_USER_DEFAULT, NORM_IGNORECASE, fileW,
                                                               prefixLen, prefix, prefixLen) != CSTR_EQUAL)
                                            {
                                                ret = FALSE; // path changed, error
                                                break;
                                            }
                                        }
                                        else
                                        {
                                            if (prefixLen == -1)
                                            {
                                                prefixLen = (int)(lastBackslash - fileW);
                                                if (prefixLen >= MAX_PATH) // long path: keep the exact prefix on the heap (feature 027)
                                                {
                                                    prefixHeap = malloc((prefixLen + 1) * sizeof(wchar_t));
                                                    if (prefixHeap == NULL)
                                                    {
                                                        ret = FALSE;
                                                        break;
                                                    }
                                                    prefix = (wchar_t*)prefixHeap;
                                                }
                                                memmove(prefix, fileW, prefixLen * sizeof(wchar_t));
                                                prefix[prefixLen] = 0;
                                            }
                                            else
                                            {
                                                ret = FALSE; // path changed, error
                                                break;
                                            }
                                        }

                                        if (namesList != NULL) // add the current file or directory name to namesList
                                        {
                                            if (s > fileW && *(s - 1) == L'\\')
                                                s--; // optional trimming of the trailing backslash
                                            // names are stored as UTF-8 (feature 004), whole (feature 259: the code-page
                                            // fallback cut a name over 780 bytes at 259 bytes of another name); a failed
                                            // conversion (low memory) refuses the selection; an empty name of a malformed
                                            // list stays "" as before (the converter refuses an empty text)
                                            char* add = s > lastBackslash + 1 ? SalWToU8Alloc(lastBackslash + 1, (int)(s - (lastBackslash + 1)))
                                                                              : DupStr("");
                                            if (add != NULL)
                                            {
                                                namesList->Names.Add(add);
                                                if (!namesList->Names.IsGood())
                                                {
                                                    namesList->Names.ResetState();
                                                    free(add);
                                                    ret = FALSE; // not enough memory for file/directory names, error
                                                    break;
                                                }
                                            }
                                            else
                                            {
                                                ret = FALSE; // not enough memory for file/directory names, error
                                                break;
                                            }
                                        }
                                    }
                                    else
                                    {
                                        ret = FALSE; // not a full path, error
                                        break;
                                    }

                                    itemW = FindNextString(itemW);
                                }
                                if (plainW != NULL)
                                    free(plainW);
                            }
                            else
                            {
                                char* prefix = (char*)prefixBuf;
                                const char* fileA = ((char*)data) + data->pFiles;
                                while (1) // double null terminated, assumes no empty strings (start)
                                {
                                    if (*fileA == 0) // no more names, success!
                                    {
                                        if (namesList != NULL) // add the common path of all names to namesList
                                        {
                                            // legacy ANSI list: the path is stored as UTF-8 (feature 004). Feature 259:
                                            // a failed conversion refuses the selection (the code-page bytes were kept
                                            // as if they were UTF-8 - another path); a too long one is said as such
                                            char* prefixU8 = LegacyAToU8Alloc(prefix, prefixLen == -1 ? 0 : prefixLen);
                                            if (prefixU8 == NULL)
                                            {
                                                TRACE_E("IsSimpleSelection(): cannot convert the source path to UTF-8");
                                                ret = FALSE;
                                                break;
                                            }
                                            if (strlen(prefixU8) < SAL_MAX_PATH_UTF8)
                                                strcpy(namesList->SrcPath, prefixU8);
                                            else
                                            {
                                                namesList->SrcPath[0] = 0;
                                                namesList->SrcPathTooLong = TRUE;
                                            }
                                            free(prefixU8);
                                            if (prefixLen < 3)
                                                SalPathAddBackslash(namesList->SrcPath, SAL_MAX_PATH_UTF8);
                                        }
                                        ret = TRUE;
                                        break;
                                    }

                                    // test the common path of all listed names
                                    const char* s = fileA;
                                    const char* lastBackslash = NULL; // last backslash (except the one at the end of the string)
                                    while (*s != 0)
                                    {
                                        if (*s == '\\' && *(s + 1) != 0)
                                            lastBackslash = s;
                                        s++;
                                    }
                                    if (lastBackslash != NULL)
                                    {
                                        if (lastBackslash - fileA == prefixLen)
                                        {
                                            if (StrICmpEx(fileA, prefixLen, prefix, prefixLen) != 0)
                                            {
                                                ret = FALSE; // path changed, error
                                                break;
                                            }
                                        }
                                        else
                                        {
                                            if (prefixLen == -1)
                                            {
                                                prefixLen = (int)(lastBackslash - fileA);
                                                if (prefixLen >= MAX_PATH) // long path: keep the exact prefix on the heap (feature 027)
                                                {
                                                    prefixHeap = malloc(prefixLen + 1);
                                                    if (prefixHeap == NULL)
                                                    {
                                                        ret = FALSE;
                                                        break;
                                                    }
                                                    prefix = (char*)prefixHeap;
                                                }
                                                memmove(prefix, fileA, prefixLen);
                                                prefix[prefixLen] = 0;
                                            }
                                            else
                                            {
                                                ret = FALSE; // path changed, error
                                                break;
                                            }
                                        }

                                        if (namesList != NULL) // add the current file or directory name to namesList
                                        {
                                            if (s > fileA && *(s - 1) == '\\')
                                                s--; // optional trimming of the trailing backslash
                                            // legacy ANSI list: names are stored as UTF-8 (feature 004); feature 259: a
                                            // failed conversion refuses the selection (no code-page bytes as a UTF-8 name)
                                            char* add = LegacyAToU8Alloc(lastBackslash + 1, (int)(s - (lastBackslash + 1)));
                                            if (add != NULL)
                                            {
                                                namesList->Names.Add(add);
                                                if (!namesList->Names.IsGood())
                                                {
                                                    namesList->Names.ResetState();
                                                    free(add);
                                                    ret = FALSE; // not enough memory for file/directory names, error
                                                    break;
                                                }
                                            }
                                            else
                                            {
                                                ret = FALSE; // not enough memory for file/directory names, error
                                                break;
                                            }
                                        }
                                    }
                                    else
                                    {
                                        ret = FALSE; // not a full path, error
                                        break;
                                    }

                                    fileA = FindNextString(fileA);
                                }
                            }
                            if (prefixHeap != NULL)
                                free(prefixHeap);
                            HANDLES(GlobalUnlock(stgMedium.hGlobal));
                        }
                    }
                    ReleaseStgMedium(&stgMedium);
                }
            }
        }
    }
    return ret;
}

STDMETHODIMP CImpDropTarget::QueryInterface(REFIID refiid, void FAR* FAR* ppv)
{
    if (refiid == IID_IUnknown || refiid == IID_IDropTarget)
    {
        *ppv = this;
        AddRef();
        return NOERROR;
    }
    else
    {
        *ppv = NULL;
        return E_NOINTERFACE;
    }
}

STDMETHODIMP CImpDropTarget::DragEnter(IDataObject* pDataObject,
                                       DWORD grfKeyState,
                                       POINTL pt, DWORD* pdwEffect)
{
    CALL_STACK_MESSAGE2("CImpDropTarget::DragEnter(, 0x%X, ,)", grfKeyState);

    DWORD origEffect = *pdwEffect;
    DWORD origKeyState = grfKeyState;
    if (EnterLeaveDrop != NULL)
        EnterLeaveDrop(TRUE, EnterLeaveDropParam);
    RButton = (grfKeyState & MK_RBUTTON) && !(grfKeyState & MK_LBUTTON);

    if (OldDataObject != NULL)
        OldDataObject->Release();
    OldDataObject = pDataObject;
    OldDataObjectIsFake = IsFakeDataObject(OldDataObject, &OldDataObjectSrcType,
                                           OldDataObjectSrcFSPath, SAL_MAX_PATH_UTF8);

    OldDataObjectIsSimple = -1; // unknown value
    OldDataObject->AddRef();

    if (ImageDragging)
        ImageDragEnter(pt.x, pt.y);
    if (GetCurDir != NULL)
    {
        BOOL tgtFile;
        int tgtType;
        const char* tgtPath = GetCurDir(pt, GetCurDirParam, pdwEffect, RButton, tgtFile,
                                        grfKeyState, tgtType, OldDataObjectSrcType);
        SetDirectory(tgtPath, 0, pt, NULL, OldDataObject, tgtFile, tgtType);
        if (TgtType != idtttWindows && TgtType != idtttFullPluginFSPath)
        { // if the selection is not from a single path (likely only with Find), we cannot copy/move into archives or the filesystem
            OldDataObjectIsSimple = IsSimpleSelection(OldDataObject, NULL);
            if (!OldDataObjectIsSimple)
                SetDirectory(NULL, 0, pt, NULL, OldDataObject, FALSE, idtttWindows);
        }
    }

    if (CurDirDropTarget != NULL) // jen idtttWindows
    {
        HRESULT res = CurDirDropTarget->DragEnter(pDataObject, grfKeyState, pt, pdwEffect);
        if (res != S_OK) // drop-target error - report it as a "none" drop effect because
        {                // other drop targets in the panel may still work
            LastEffect = -1;
            *pdwEffect = DROPEFFECT_NONE;
            CurDirDropTarget->Release(); // remove the drop target so that drag-over is not called on it
            CurDirDropTarget = NULL;
        }
        else
        {
            if (OldDataObjectIsFake)
            { // our data object (may not be from this process): default is Copy (the fake is in TEMP; on the same disk it defaulted to Move, so we work around it this way)
                if ((origKeyState & MK_SHIFT) != 0 && (origKeyState & MK_CONTROL) == 0 &&
                    (origEffect & DROPEFFECT_MOVE) != 0)
                {
                    *pdwEffect = DROPEFFECT_MOVE;
                }
                else
                {
                    if ((origEffect & DROPEFFECT_COPY) != 0)
                        *pdwEffect = DROPEFFECT_COPY;
                    else
                    {
                        if ((origEffect & DROPEFFECT_MOVE) != 0)
                            *pdwEffect = DROPEFFECT_MOVE;
                        else // drop-target error
                        {
                            *pdwEffect = DROPEFFECT_NONE;
                            pdwEffect = NULL;
                            CurDirDropTarget->DragLeave();
                            CurDirDropTarget->Release(); // remove the drop target so that drag-over is not called on it
                            CurDirDropTarget = NULL;
                        }
                    }
                }
            }
            LastEffect = (pdwEffect != NULL) ? *pdwEffect : -1;
        }
    }
    else
    {
        if (TgtType == idtttArchive || TgtType == idtttPluginFS ||
            TgtType == idtttArchiveOnWinPath || TgtType == idtttFullPluginFSPath)
        {
            DWORD allowedEffects = *pdwEffect;
            if ((origKeyState & MK_SHIFT) != 0 && (origKeyState & MK_CONTROL) == 0 &&
                (*pdwEffect & DROPEFFECT_MOVE) != 0) // user wants Move
            {
                *pdwEffect = DROPEFFECT_MOVE;
            }
            else
            {
                if ((origKeyState & MK_SHIFT) == 0 && (origKeyState & MK_CONTROL) != 0 &&
                    (*pdwEffect & DROPEFFECT_COPY) != 0) // user wants Copy
                {
                    *pdwEffect = DROPEFFECT_COPY;
                }
            }
            // determine the default drop effect
            if (TgtType == idtttFullPluginFSPath && OldDataObjectSrcType == 2 /* FS */ &&
                OldDataObjectSrcFSPath[0] != 0 && GetFSToFSDropEffect != NULL)
            { // FS to FS: ask the plugin which effect it prefers
                GetFSToFSDropEffect(OldDataObjectSrcFSPath, CurDir, allowedEffects, origKeyState,
                                    pdwEffect, GetFSToFSDropEffectParam);
                DragFromPluginFSEffectIsFromPlugin = TRUE;
            }
            else // from disk to archive and from disk to FS: Copy has priority
            {
                if ((*pdwEffect & DROPEFFECT_COPY) != 0)
                    *pdwEffect = DROPEFFECT_COPY;
                else
                {
                    if ((*pdwEffect & DROPEFFECT_MOVE) != 0)
                        *pdwEffect = DROPEFFECT_MOVE;
                    else
                        *pdwEffect = DROPEFFECT_NONE; // drop-target error
                }
            }
            if (*pdwEffect == DROPEFFECT_NONE)
                pdwEffect = NULL; // drop-target error
            LastEffect = (pdwEffect != NULL) ? *pdwEffect : -1;
        }
        else
        {
            *pdwEffect = DROPEFFECT_NONE;
            LastEffect = -1;
        }
    }
    return S_OK;
}

STDMETHODIMP CImpDropTarget::DragOver(DWORD grfKeyState, POINTL pt,
                                      DWORD* pdwEffect)
{
    CALL_STACK_MESSAGE2("CImpDropTarget::DragOver(0x%X, ,)", grfKeyState);

    DWORD origEffect = *pdwEffect;
    DWORD origKeyState = grfKeyState;
    RButton = (grfKeyState & MK_RBUTTON) && !(grfKeyState & MK_LBUTTON);

    if (ImageDragging)
        ImageDragMove(pt.x, pt.y);

    if (GetCurDir != NULL)
    {
        BOOL tgtFile;
        int tgtType;
        const char* tgtPath = GetCurDir(pt, GetCurDirParam, pdwEffect, RButton, tgtFile,
                                        grfKeyState, tgtType, OldDataObjectSrcType);
        SetDirectory(tgtPath, grfKeyState, pt, pdwEffect, OldDataObject, tgtFile, tgtType);
        if (TgtType != idtttWindows && TgtType != idtttFullPluginFSPath)
        { // if the selection is not from a single path (likely only with Find), we cannot copy/move into archives or the filesystem
            if (OldDataObjectIsSimple == -1)
                OldDataObjectIsSimple = IsSimpleSelection(OldDataObject, NULL);
            if (!OldDataObjectIsSimple)
                SetDirectory(NULL, grfKeyState, pt, pdwEffect, OldDataObject, FALSE, idtttWindows);
        }
    }
    if (CurDirDropTarget != NULL) // jen idtttWindows
    {
        HRESULT res = CurDirDropTarget->DragOver(grfKeyState, pt, pdwEffect);
        if (res == S_OK && OldDataObjectIsFake)
        { // our data object (may not be from this process): default is Copy (the fake is in TEMP; on the same disk it defaulted to Move, so we work around it this way)
            if ((origKeyState & MK_SHIFT) != 0 && (origKeyState & MK_CONTROL) == 0 &&
                (origEffect & DROPEFFECT_MOVE) != 0)
            {
                *pdwEffect = DROPEFFECT_MOVE;
            }
            else
            {
                if ((origEffect & DROPEFFECT_COPY) != 0)
                    *pdwEffect = DROPEFFECT_COPY;
                else
                {
                    if ((origEffect & DROPEFFECT_MOVE) != 0)
                        *pdwEffect = DROPEFFECT_MOVE;
                    else // drop-target error
                    {
                        *pdwEffect = DROPEFFECT_NONE;
                        pdwEffect = NULL;
                        CurDirDropTarget->DragLeave();
                        CurDirDropTarget->Release(); // remove the drop target so that drag-over is not called on it
                        CurDirDropTarget = NULL;
                    }
                }
            }
        }
        LastEffect = (pdwEffect != NULL) ? *pdwEffect : -1;
        return res;
    }
    else
    {
        if (TgtType == idtttArchive || TgtType == idtttPluginFS ||
            TgtType == idtttArchiveOnWinPath || TgtType == idtttFullPluginFSPath)
        {
            DWORD allowedEffects = *pdwEffect;
            if ((origKeyState & MK_SHIFT) != 0 && (origKeyState & MK_CONTROL) == 0 &&
                (*pdwEffect & DROPEFFECT_MOVE) != 0) // user wants Move
            {
                *pdwEffect = DROPEFFECT_MOVE;
            }
            else
            {
                if ((origKeyState & MK_SHIFT) == 0 && (origKeyState & MK_CONTROL) != 0 &&
                    (*pdwEffect & DROPEFFECT_COPY) != 0) // user wants Copy
                {
                    *pdwEffect = DROPEFFECT_COPY;
                }
            }
            // determine the default drop effect
            if (TgtType == idtttFullPluginFSPath && OldDataObjectSrcType == 2 /* FS */ &&
                OldDataObjectSrcFSPath[0] != 0 && GetFSToFSDropEffect != NULL)
            { // FS to FS: ask the plugin which effect it prefers
                GetFSToFSDropEffect(OldDataObjectSrcFSPath, CurDir, allowedEffects,
                                    origKeyState, pdwEffect, GetFSToFSDropEffectParam);
                DragFromPluginFSEffectIsFromPlugin = TRUE;
            }
            else // from disk to archive and from disk to FS: Copy has priority
            {
                if ((*pdwEffect & DROPEFFECT_COPY) != 0)
                    *pdwEffect = DROPEFFECT_COPY;
                else
                {
                    if ((*pdwEffect & DROPEFFECT_MOVE) != 0)
                        *pdwEffect = DROPEFFECT_MOVE;
                    else
                        *pdwEffect = DROPEFFECT_NONE; // drop-target error
                }
            }
            if (*pdwEffect == DROPEFFECT_NONE)
                pdwEffect = NULL; // drop-target error
            LastEffect = (pdwEffect != NULL) ? *pdwEffect : -1;
        }
        else
        {
            *pdwEffect = DROPEFFECT_NONE;
            LastEffect = -1;
        }
        return S_OK;
    }
}

STDMETHODIMP CImpDropTarget::DragLeave()
{
    CALL_STACK_MESSAGE1("CImpDropTarget::DragLeave()");

    if (ImageDragging)
        ImageDragLeave();
    if (EnterLeaveDrop != NULL)
        EnterLeaveDrop(FALSE, EnterLeaveDropParam);

    RButton = FALSE;
    if (OldDataObject != NULL)
    {
        OldDataObject->Release();
        OldDataObject = NULL;
        OldDataObjectIsFake = FALSE;
        OldDataObjectIsSimple = -1; // unknown value
        OldDataObjectSrcType = 0;
        OldDataObjectSrcFSPath[0] = 0;
    }

    HRESULT ret = S_OK;
    if (CurDirDropTarget != NULL)
    {
        ret = CurDirDropTarget->DragLeave();
        CurDirDropTarget->Release();
        CurDirDropTarget = NULL;
    }
    if (DropEnd != NULL)
        DropEnd(FALSE, FALSE, DropEndParam, FALSE, FALSE, TgtType);
    TgtType = idtttWindows;
    LastEffect = -1;
    return ret;
}

STDMETHODIMP CImpDropTarget::Drop(IDataObject* pDataObject, DWORD grfKeyState,
                                  POINTL pt, DWORD* pdwEffect)
{
    CALL_STACK_MESSAGE2("CImpDropTarget::Drop(, 0x%X, ,)", grfKeyState);

    DWORD lastEffect = LastEffect;
    LastEffect = -1; // simplified invalidation (not required before every return)

    if (pdwEffect == NULL)
    {
        DragLeave();
        return E_INVALIDARG;
    }

    CSalMaxPathBuffer dataObjectSrcFSPath; // feature 525: on the heap; source FS path
    if (dataObjectSrcFSPath.Get() == NULL) // low memory: nothing is dropped
    {
        TRACE_E(LOW_MEMORY);
        *pdwEffect = DROPEFFECT_NONE;
        DragLeave();
        return E_OUTOFMEMORY;
    }

    DWORD origEffect = *pdwEffect;
    DWORD origKeyState = grfKeyState;

    if (ImageDragging)
        ImageDragLeave();
    if (EnterLeaveDrop != NULL)
        EnterLeaveDrop(FALSE, EnterLeaveDropParam);

    DWORD defEffect = -1;
    if (RButton || ConfirmDropEnable != NULL && *ConfirmDropEnable)
    {
        if (GetCurDir != NULL) // we must allow pdwEffect to be limited when dragging within the panel
        {
            BOOL tgtFile;
            int tgtType;
            const char* tgtPath = GetCurDir(pt, GetCurDirParam, pdwEffect, RButton, tgtFile,
                                            grfKeyState, tgtType, OldDataObjectSrcType);
            SetDirectory(tgtPath, grfKeyState, pt, pdwEffect, OldDataObject, tgtFile, tgtType);
            if (TgtType != idtttWindows && TgtType != idtttFullPluginFSPath)
            { // if the selection is not from a single path (likely only with Find), we cannot copy/move into archives or the filesystem
                if (OldDataObjectIsSimple == -1)
                    OldDataObjectIsSimple = IsSimpleSelection(OldDataObject, NULL);
                if (!OldDataObjectIsSimple)
                {
                    SetDirectory(NULL, grfKeyState, pt, pdwEffect, OldDataObject, FALSE, idtttWindows);
                    *pdwEffect = DROPEFFECT_NONE;
                    return DragLeave();
                }
            }
        }
        defEffect = *pdwEffect;

        if (TgtType == idtttWindows)
        {
            if (OldDataObjectIsFake)
            {
                if ((origKeyState & MK_SHIFT) != 0 && (origKeyState & MK_CONTROL) == 0 &&
                    (origEffect & DROPEFFECT_MOVE) != 0)
                {
                    defEffect = DROPEFFECT_MOVE;
                }
                else
                {
                    if ((origEffect & DROPEFFECT_COPY) != 0)
                        defEffect = DROPEFFECT_COPY;
                    else
                    {
                        if ((origEffect & DROPEFFECT_MOVE) != 0)
                            defEffect = DROPEFFECT_MOVE;
                        else
                            defEffect = 0; // drop-target error
                    }
                }
            }
            else
            {
                if (CurDirDropTarget != NULL) // obtain the default drop effect
                {
                    CurDirDropTarget->DragOver(grfKeyState, pt, &defEffect);
                }
                else
                    defEffect = 0;
            }
        }
        else
        {
            if (TgtType == idtttArchive || TgtType == idtttPluginFS ||
                TgtType == idtttArchiveOnWinPath || TgtType == idtttFullPluginFSPath)
            {
                defEffect = *pdwEffect;
                if ((origKeyState & MK_SHIFT) != 0 && (origKeyState & MK_CONTROL) == 0 &&
                    (defEffect & DROPEFFECT_MOVE) != 0) // user wants Move
                {
                    defEffect = DROPEFFECT_MOVE;
                }
                else
                {
                    if ((origKeyState & MK_SHIFT) == 0 && (origKeyState & MK_CONTROL) != 0 &&
                        (defEffect & DROPEFFECT_COPY) != 0) // user wants Copy
                    {
                        defEffect = DROPEFFECT_COPY;
                    }
                }
                // determine the default drop effect
                if (TgtType == idtttFullPluginFSPath && OldDataObjectSrcType == 2 /* FS */ &&
                    OldDataObjectSrcFSPath[0] != 0 && GetFSToFSDropEffect != NULL)
                { // FS to FS: ask the plugin which effect it prefers
                    GetFSToFSDropEffect(OldDataObjectSrcFSPath, CurDir, *pdwEffect,
                                        origKeyState, &defEffect, GetFSToFSDropEffectParam);
                    if (defEffect == DROPEFFECT_NONE)
                        defEffect = 0; // drop-target error
                    DragFromPluginFSEffectIsFromPlugin = TRUE;
                }
                else // from disk to archive and from disk to FS: Copy has priority
                {
                    if ((defEffect & DROPEFFECT_COPY) != 0)
                        defEffect = DROPEFFECT_COPY;
                    else
                    {
                        if ((defEffect & DROPEFFECT_MOVE) != 0)
                            defEffect = DROPEFFECT_MOVE;
                        else
                            defEffect = DROPEFFECT_NONE; // should not happen (handled via TgtType==idtttWindows + CurDirDropTarget==NULL)
                    }
                }
            }
            else
                defEffect = 0;
        }

        if (ConfirmDrop != NULL && !ConfirmDrop(*pdwEffect, defEffect, grfKeyState))
        {
            *pdwEffect = DROPEFFECT_NONE;
            return DragLeave();
        }
        *pdwEffect = defEffect;
        origEffect = *pdwEffect;

        if (CurDirDropTarget != NULL) // info about key changes (shift+control for other...), probably redundant since W2K
        {
            CurDirDropTarget->DragOver(grfKeyState, pt, &defEffect);
            defEffect = *pdwEffect;
        }
    }

    if (OldDataObject != NULL)
    {
        OldDataObject->Release();
        OldDataObject = NULL;
        OldDataObjectIsFake = FALSE;
        OldDataObjectIsSimple = -1; // unknown value
        OldDataObjectSrcType = 0;
        OldDataObjectSrcFSPath[0] = 0;
    }

    int dataObjectSrcType;
    BOOL isFake = IsFakeDataObject(pDataObject, &dataObjectSrcType, dataObjectSrcFSPath, dataObjectSrcFSPath.Size());
    BOOL tgtFile = TRUE; // is the target of the operation a file?
    CDragDropOperData* namesList = new CDragDropOperData;
    if (GetCurDir != NULL)
    {
        int tgtType;
        const char* tgtPath = GetCurDir(pt, GetCurDirParam, pdwEffect, RButton, tgtFile,
                                        grfKeyState, tgtType, dataObjectSrcType);
        SetDirectory(tgtPath, grfKeyState, pt, pdwEffect, pDataObject, tgtFile, tgtType);
        if (TgtType != idtttWindows && TgtType != idtttFullPluginFSPath &&
            !IsSimpleSelection(pDataObject, namesList))
        { // if the selection is not from a single path (likely only with Find), we cannot copy/move into archives or the filesystem
            SetDirectory(NULL, grfKeyState, pt, pdwEffect, pDataObject, FALSE, idtttWindows);
            if (DropEnd != NULL)
                DropEnd(FALSE, FALSE, DropEndParam, FALSE, FALSE, TgtType);
            if (namesList != NULL)
                delete namesList;
            return S_OK;
        }
    }

    BOOL operationDone = FALSE;
    HRESULT ret = E_UNEXPECTED;
    if (TgtType == idtttWindows)
    {
        // determine defEffect
        BOOL ownRutine = !tgtFile && !isFake && (UseOwnRutine == NULL || UseOwnRutine(pDataObject));
        if (ownRutine && defEffect == -1)
        {
            if (lastEffect != -1)
                defEffect = lastEffect;
            else
            {
                defEffect = *pdwEffect;
                if (CurDirDropTarget != NULL) // obtain the default drop effect
                {
                    CurDirDropTarget->DragOver(grfKeyState, pt, &defEffect);
                }
                else
                    defEffect = 0;
            }
        }

        // try to handle it ourselves
        defEffect &= DROPEFFECT_COPY | DROPEFFECT_MOVE;
        if (ownRutine &&
            (defEffect == DROPEFFECT_COPY || defEffect == DROPEFFECT_MOVE) &&
            pDataObject != NULL && DoCopyMove != NULL)
        { // are we unable to perform the operation ourselves?
            IEnumFORMATETC* enumFormat;
            if (pDataObject->EnumFormatEtc(DATADIR_GET, &enumFormat) == S_OK)
            {
                BOOL cfHDrop = FALSE;
                BOOL cfFileMapA = FALSE;
                BOOL cfFileMapW = FALSE;
                UINT CF_FileMapA = RegisterClipboardFormat(CFSTR_FILENAMEMAPA);
                UINT CF_FileMapW = RegisterClipboardFormat(CFSTR_FILENAMEMAPW);

                FORMATETC formatEtc;
                enumFormat->Reset();
                while (enumFormat->Next(1, &formatEtc, NULL) == S_OK)
                {
                    if (formatEtc.cfFormat == CF_FileMapA)
                        cfFileMapA = TRUE;
                    if (formatEtc.cfFormat == CF_FileMapW)
                        cfFileMapW = TRUE;
                    if (formatEtc.cfFormat == CF_HDROP)
                        cfHDrop = TRUE;
                }
                enumFormat->Release();

                if (cfHDrop &&
                    TryCopyOrMove(defEffect == DROPEFFECT_COPY, pDataObject, CF_FileMapA,
                                  CF_FileMapW, cfFileMapA, cfFileMapW))
                {
                    if (CurDirDropTarget != NULL)
                    {
                        CurDirDropTarget->DragLeave();
                        CurDirDropTarget->Release();
                        CurDirDropTarget = NULL;
                        operationDone = TRUE;
                        ret = S_OK;
                    }
                }
            }
        }

        // if this is a "fake" directory (unpack from the archive, copy/move from FS), handle it here
        if (!operationDone && isFake && CurDir[0] != 0)
        {
            // determining the default drop effect - our data object (may not be from this process): default is
            // Copy (the fake is in TEMP; on the same disk it defaulted to Move, so we work around it this way)
            if ((origKeyState & MK_SHIFT) != 0 && (origKeyState & MK_CONTROL) == 0 &&
                (origEffect & DROPEFFECT_MOVE) != 0)
            {
                *pdwEffect = DROPEFFECT_MOVE;
            }
            else
            {
                if ((origEffect & DROPEFFECT_COPY) != 0)
                    *pdwEffect = DROPEFFECT_COPY;
                else
                {
                    if ((origEffect & DROPEFFECT_MOVE) != 0)
                        *pdwEffect = DROPEFFECT_MOVE;
                    else
                        *pdwEffect = DROPEFFECT_NONE; // drop-target error
                }
            }

            if (*pdwEffect == DROPEFFECT_COPY || *pdwEffect == DROPEFFECT_MOVE)
            {
                BOOL success = FALSE;
                BOOL tooLongTarget = FALSE;
                if (SalShExtSharedMemView != NULL && SalShExtLockSharedMem()) // feature 495: bounded wait
                {
                    if (SalShExtSharedMemView->DoDragDropFromSalamander)
                    {
                        if ((int)strlen(CurDir) < MAX_PATH) // the shellext IPC contract caps the target path (feature 027)
                        {
                            SalShExtSharedMemView->DropDone = TRUE;
                            SalShExtSharedMemView->PasteDone = FALSE;
                            lstrcpyn(SalShExtSharedMemView->TargetPath, CurDir, MAX_PATH); // disk path only, bounded by the IPC contract
                            SalShExtSharedMemView->Operation = *pdwEffect == DROPEFFECT_COPY ? SALSHEXT_COPY : SALSHEXT_MOVE;
                            success = TRUE;
                        }
                        else
                            tooLongTarget = TRUE; // refuse instead of truncating (wrong-target extraction)
                    }
                    ReleaseMutex(SalShExtSharedMemMutex);
                }
                if (tooLongTarget)
                {
                    SalMessageBox(OwnerWindow, LoadStrU8(IDS_TOOLONGPATH), LoadStrU8(IDS_ERRORTITLE),
                                  MB_OK | MB_ICONEXCLAMATION);
                    if (CurDirDropTarget != NULL)
                    {
                        CurDirDropTarget->DragLeave();
                        CurDirDropTarget->Release();
                        CurDirDropTarget = NULL;
                    }
                    operationDone = TRUE;
                    ret = S_OK;
                    *pdwEffect = DROPEFFECT_NONE;
                }
                if (success && CurDirDropTarget != NULL)
                {
                    CurDirDropTarget->DragLeave();
                    CurDirDropTarget->Release();
                    CurDirDropTarget = NULL;
                    operationDone = TRUE;
                    ret = S_OK;
                }
            }
        }

        // we cannot handle it ourselves, let the system do it
        if (!operationDone && CurDirDropTarget != NULL)
        {
            ret = CurDirDropTarget->Drop(pDataObject, grfKeyState, pt, pdwEffect);
            CurDirDropTarget->Release();
            CurDirDropTarget = NULL;
        }
    }
    else // archives and filesystem
    {
        if (TgtType == idtttArchive || TgtType == idtttPluginFS ||
            TgtType == idtttArchiveOnWinPath || TgtType == idtttFullPluginFSPath)
        {
            DWORD allowedEffects = *pdwEffect;
            if ((origKeyState & MK_SHIFT) != 0 && (origKeyState & MK_CONTROL) == 0 &&
                (*pdwEffect & DROPEFFECT_MOVE) != 0) // user wants Move
            {
                *pdwEffect = DROPEFFECT_MOVE;
            }
            else
            {
                if ((origKeyState & MK_SHIFT) == 0 && (origKeyState & MK_CONTROL) != 0 &&
                    (*pdwEffect & DROPEFFECT_COPY) != 0) // user wants Copy
                {
                    *pdwEffect = DROPEFFECT_COPY;
                }
            }
            // determine the default drop effect
            if (TgtType == idtttFullPluginFSPath && dataObjectSrcType == 2 /* FS */ &&
                dataObjectSrcFSPath[0] != 0 && GetFSToFSDropEffect != NULL)
            { // FS to FS: ask the plugin which effect it prefers
                GetFSToFSDropEffect(dataObjectSrcFSPath, CurDir, allowedEffects,
                                    origKeyState, pdwEffect, GetFSToFSDropEffectParam);
                DragFromPluginFSEffectIsFromPlugin = TRUE;
            }
            else // from disk to archive and from disk to FS: Copy has priority
            {
                if ((*pdwEffect & DROPEFFECT_COPY) != 0)
                    *pdwEffect = DROPEFFECT_COPY;
                else
                {
                    if ((*pdwEffect & DROPEFFECT_MOVE) != 0)
                        *pdwEffect = DROPEFFECT_MOVE;
                    else
                        *pdwEffect = DROPEFFECT_NONE; // should not happen (handled via TgtType==idtttWindows + CurDirDropTarget==NULL)
                }
            }

            if (*pdwEffect != DROPEFFECT_NONE)
            {
                if (TgtType == idtttFullPluginFSPath) // drag & drop from FS to FS
                {
                    if (isFake && dataObjectSrcType == 2 /* FS */ && CurDir[0] != 0 &&      // "always true"
                        (*pdwEffect == DROPEFFECT_COPY || *pdwEffect == DROPEFFECT_MOVE) && // "always true"
                        SalShExtSharedMemView != NULL)
                    {
                        BOOL fsTargetTooLong = FALSE;
                        BOOL locked = SalShExtLockSharedMem(); // feature 495: bounded wait
                        if (locked && SalShExtSharedMemView->DoDragDropFromSalamander)
                        {
                            // the shellext IPC contract caps the target path (feature 027); feature 528: a drag that
                            // started in this process gets it whole beside the shared memory
                            BOOL inShared = (int)strlen(CurDir) < 2 * MAX_PATH;
                            if (inShared || DropSourcePanel != NULL && DropFSTargetPath.Copy(CurDir))
                            {
                                SalShExtSharedMemView->DropDone = TRUE;
                                SalShExtSharedMemView->PasteDone = FALSE;
                                lstrcpyn(SalShExtSharedMemView->TargetPath, inShared ? CurDir : "", 2 * MAX_PATH); // full filesystem path, bounded by the IPC contract
                                SalShExtSharedMemView->Operation = *pdwEffect == DROPEFFECT_COPY ? SALSHEXT_COPY : SALSHEXT_MOVE;
                            }
                            else
                                fsTargetTooLong = TRUE; // refuse instead of truncating (wrong-target operation)
                        }
                        if (locked)
                            ReleaseMutex(SalShExtSharedMemMutex);
                        if (fsTargetTooLong)
                        {
                            SalMessageBox(OwnerWindow, LoadStrU8(IDS_TOOLONGPATH), LoadStrU8(IDS_ERRORTITLE),
                                          MB_OK | MB_ICONEXCLAMATION);
                            *pdwEffect = DROPEFFECT_NONE;
                        }
                    }
                }
                else // TgtType: idtttArchive, idtttArchiveOnWinPath, idtttPluginFS
                {
                    if (DoDragDropOper != NULL && (*pdwEffect == DROPEFFECT_COPY || *pdwEffect == DROPEFFECT_MOVE) &&
                        namesList != NULL)
                    {
                        DoDragDropOper(*pdwEffect == DROPEFFECT_COPY, TgtType == idtttArchive || TgtType == idtttArchiveOnWinPath,
                                       TgtType == idtttArchiveOnWinPath ? CurDir : NULL,
                                       TgtType == idtttArchiveOnWinPath ? "" : CurDir, namesList, DoDragDropOperParam);
                        namesList = NULL; // DoDragDropOper will deallocate it; we won’t do it here anymore
                    }
                }
                ret = S_OK;
            }
        }
    }

    if (DropEnd != NULL) // the parameters 'operationDone' and 'isFake' are ignored in DropEnd for TgtType != idtttWindows
        DropEnd(TRUE, (*pdwEffect == DROPEFFECT_LINK), DropEndParam, operationDone, isFake, TgtType);
    TgtType = idtttWindows;
    if (namesList != NULL)
        delete namesList;
    return ret;
}

//*****************************************************************************
//
// CImpIDropSource
//

STDMETHODIMP CImpIDropSource::QueryInterface(REFIID refiid, void FAR* FAR* ppv)
{
    if (refiid == IID_IUnknown || refiid == IID_IDropSource)
    {
        *ppv = this;
        AddRef();
        return NOERROR;
    }
    else
    {
        *ppv = NULL;
        return E_NOINTERFACE;
    }
}

//*****************************************************************************
//
// InitializeShellib
//

BOOL InitializeShellib()
{
    CALL_STACK_MESSAGE1("InitializeShellib()");

    // We now initialize OLE directly in WinMainBody because we attach SPY to it
    //  if (OleInitialize(NULL) != S_OK) // CoInitialize is no longer sufficient; registering windows for drag&drop would stop working
    //  {
    //    TRACE_E("Error in OleInitialize.");
    //    return FALSE;
    //  }
    if (ExecuteAssociationTlsIndex == TLS_OUT_OF_INDEXES)
        ExecuteAssociationTlsIndex = HANDLES(TlsAlloc());
    return TRUE;
}

//*****************************************************************************
//
// ReleaseShellib
//

void ReleaseShellib()
{
    __try
    {
        if (ExecuteAssociationTlsIndex != TLS_OUT_OF_INDEXES)
        {
            HANDLES(TlsFree(ExecuteAssociationTlsIndex));
            ExecuteAssociationTlsIndex = TLS_OUT_OF_INDEXES;
        }
        OleFlushClipboard(); // hand the data from the IDataObject we left on the clipboard over to the system (this will release that IDataObject)
        // We now deinitialize OLE directly in WinMainBody (SPY)
        //    OleUninitialize();
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        OCUExceptionHasOccured++;
    }
}

//*****************************************************************************
//
// GetItemIdListForFileName
//

LPITEMIDLIST GetItemIdListForFileName(LPSHELLFOLDER folder, const char* fileName,
                                      BOOL addUNCPrefix = FALSE, BOOL useEnumForPIDLs = FALSE,
                                      const char* enumNamePrefix = NULL)
{
    CALL_STACK_MESSAGE4("GetItemIdListForFileName(, %s, %d, %d,)", fileName, addUNCPrefix, useEnumForPIDLs);

    // when looking for a name that ends with a space or dot, we have to search slowly
    // using enumeration of the entire folder
    if (!useEnumForPIDLs && enumNamePrefix != NULL && !addUNCPrefix)
    {
        int len = (int)strlen(fileName);
        if (len > 0 && (fileName[len - 1] <= ' ' || fileName[len - 1] == '.'))
            useEnumForPIDLs = TRUE;
    }
    if (useEnumForPIDLs) // slower variant, unfortunately required to obtain the PIDL of a share on the server
    {
        LPITEMIDLIST foundPidl = NULL;
        LPENUMIDLIST enumIDList;
        if (SUCCEEDED(folder->EnumObjects(NULL, SHCONTF_FOLDERS | SHCONTF_NONFOLDERS | SHCONTF_INCLUDEHIDDEN,
                                          &enumIDList)))
        {
            ULONG celt;
            LPITEMIDLIST idList;
            STRRET str;
            enumIDList->Reset();
            IMalloc* alloc;
            if (SUCCEEDED(CoGetMalloc(1, &alloc)))
            {
                int enumNamePrefixLen = enumNamePrefix == NULL ? 0 : (int)strlen(enumNamePrefix);
                if (enumNamePrefixLen > 0 && enumNamePrefix[enumNamePrefixLen - 1] == '\\')
                    enumNamePrefixLen--;
                while (1)
                {
                    if (enumIDList->Next(1, &idList, &celt) == NOERROR)
                    {
                        if (folder->GetDisplayNameOf(idList, SHGDN_FORPARSING, &str) == NOERROR)
                        {
                            // feature 525: the whole name (the parsing name of an item in a folder is its
                            // full path); one cut at 259 bytes was not found, and the parsing below then
                            // trims a trailing space or dot - another file
                            CSalHeapString buf;
                            char* name;
                            switch (str.uType)
                            {
                            case STRRET_CSTR:
                                name = str.cStr;
                                break;
                            case STRRET_OFFSET:
                                name = (char*)idList + str.uOffset;
                                break;
                            case STRRET_WSTR:
                            {
                                // compared names are UTF-8 (feature 004); NULL only when memory is low
                                char* nameU8 = SalWToU8Alloc(str.pOleStr);
                                if (nameU8 != NULL)
                                    buf.Adopt(nameU8, strlen(nameU8) + 1);
                                name = buf.Get();
                                if (alloc->DidAlloc(str.pOleStr) == 1)
                                    alloc->Free(str.pOleStr);
                                break;
                            }
                            default:
                                name = NULL;
                            }

                            if (name != NULL && name[0] != 0)
                            {
                                if (*(name + strlen(name) - 1) == '\\')
                                    *(name + strlen(name) - 1) = 0;
                                if (enumNamePrefix != NULL && StrNICmp(name, enumNamePrefix, enumNamePrefixLen) == 0 &&
                                        name[enumNamePrefixLen] == '\\' && StrICmp(name + enumNamePrefixLen + 1, fileName) == 0 ||
                                    enumNamePrefix == NULL && StrICmp(name, fileName) == 0) // we found the share we were looking for
                                {
                                    foundPidl = idList;
                                    break; // PIDL found (obtained)
                                }
                            }
                        }
                        if (alloc->DidAlloc(idList) == 1)
                            alloc->Free(idList);
                    }
                    else
                        break;
                }
                alloc->Release();
            }
            enumIDList->Release();
        }
        if (foundPidl != NULL)
            return foundPidl;
        else
            TRACE_E("GetItemIdListForFileName(): unable to find PIDL usign enumeration, trying to get it using ParseDisplayName...");
    }

    // the name is UTF-8 (feature 004): build the wide parsing name on the heap (any length);
    // feature 526: a UTF-8 name is never read as code-page text, also when memory is low
    OLECHAR* olePath = NULL;
    WCHAR* nameW = SalLegacyToWAlloc(fileName);
    if (nameW != NULL)
    {
        int lw = lstrlenW(nameW);
        olePath = (OLECHAR*)malloc((lw + 3) * sizeof(OLECHAR));
        if (olePath != NULL)
        {
            if (addUNCPrefix)
                olePath[0] = olePath[1] = L'\\';
            memcpy(olePath + (addUNCPrefix ? 2 : 0), nameW, (lw + 1) * sizeof(OLECHAR));
        }
        free(nameW);
    }
    if (olePath == NULL)
    {
        TRACE_E("GetItemIdListForFileName(): unable to convert the name");
        return NULL;
    }

    LPITEMIDLIST pidl;
    ULONG chEaten;
    HRESULT ret;
    ret = folder->ParseDisplayName(NULL, NULL, olePath, &chEaten, &pidl, NULL);
    free(olePath);
    if (SUCCEEDED(ret))
    {
        return pidl;
    }
    else
    {
        TRACE_E("ParseDisplayName error: 0x" << std::hex << ret << std::dec);
        return NULL;
    }
}

//*****************************************************************************
//
// DestroyItemIdList
//

void DestroyItemIdList(ITEMIDLIST** list, int itemsInList)
{
    CALL_STACK_MESSAGE2("DestroyItemIdList(, %d)", itemsInList);
    IMalloc* alloc;
    if (SUCCEEDED(CoGetMalloc(1, &alloc)))
    {
        int i;
        for (i = 0; i < itemsInList; i++)
        {
            if (list[i] != NULL && alloc->DidAlloc(list[i]) == 1)
            {
                alloc->Free(list[i]);
            }
        }
        alloc->Free(list);
        alloc->Release();
    }
}

//*****************************************************************************
//
// CreateItemIdList
//

ITEMIDLIST** CreateItemIdList(LPSHELLFOLDER folder, int files,
                              CEnumFileNamesFunction nextFile, void* param,
                              UINT& itemsInList, BOOL addUNCPrefix = FALSE,
                              BOOL useEnumForPIDLs = FALSE, const char* enumNamePrefix = NULL,
                              BOOL namesMustBeValid = FALSE)
{
    CALL_STACK_MESSAGE5("CreateItemIdList(, %d, , , , %d, %d, , %d)",
                        files, addUNCPrefix, useEnumForPIDLs, namesMustBeValid);
    if (files <= 0)
        return NULL;

    ITEMIDLIST** list = NULL;
    IMalloc* alloc;
    if (SUCCEEDED(CoGetMalloc(1, &alloc)))
    {
        list = (ITEMIDLIST**)alloc->Alloc(sizeof(ITEMIDLIST*) * files);
        alloc->Release();
    }
    if (list == NULL)
    {
        TRACE_E(LOW_MEMORY);
        return NULL;
    }
    memset(list, 0, sizeof(ITEMIDLIST*) * files);

    ITEMIDLIST* pidl = NULL;
    int i;
    for (i = 0; i < files; i++)
    {
        const char* fileName = nextFile(i, param);
        // for example, to obtain a working data object, the contained names must be valid,
        // drag&drop of an invalid name results in an operation on a name with silently trimmed spaces/dots
        // at the end (instead of "a   " it uses "a"), which we definitely do not want
        if (namesMustBeValid && FileNameIsInvalid(fileName, FALSE))
        {
            TRACE_I("CreateItemIdList: unable to create IdList becuase of invalid name: \"" << fileName << "\"");
            pidl = NULL;
            break;
        }
        // feature 542: no shell object is ever made for a name the shell reads as another item - any
        // component (a tree row's 'dir.\in.txt'), whoever asks. The callers tell the user
        // (ShellNamesRefused); this is the last guard
        if (fileName == NULL || SalRelPathWin32Alters(fileName, fileName + strlen(fileName)))
        {
            TRACE_I("CreateItemIdList: the shell would read this name as another item: " << (fileName != NULL ? fileName : "(null)"));
            pidl = NULL;
            break;
        }
        pidl = (ITEMIDLIST*)GetItemIdListForFileName(folder, fileName, addUNCPrefix, useEnumForPIDLs, enumNamePrefix);
        if (pidl != NULL)
            list[i] = pidl;
        else
            break; // some error
    }

    if (pidl == NULL)
    {
        DestroyItemIdList(list, files);
        itemsInList = 0;
        return NULL;
    }
    else
    {
        itemsInList = files;
        return list;
    }
}

//*****************************************************************************
//
// GetShellFolder
//

BOOL GetShellFolder(const char* dir, IShellFolder*& shellFolderObj, LPITEMIDLIST& pidlFolder)
{
    CALL_STACK_MESSAGE2("GetShellFolder(%s, ,)", dir);
    shellFolderObj = NULL;
    pidlFolder = NULL;
    // feature 012: 'dir' is the panel path (long-path capable); feature 525: on the heap
    CSalMaxPathBuffer rootBuf;
    if (rootBuf.Get() == NULL)
    {
        TRACE_E(LOW_MEMORY);
        return FALSE;
    }
    char* root = rootBuf.Get();
    HRESULT ret;
    LPSHELLFOLDER desktop;
    // if the path contains components ending with spaces or dots, the shell will not return
    // the folder for the requested path, but only for the path created by trimming those
    // spaces/dots, so we should give up on it early... (feature 542: also a bare device name)
    if (PathContainsValidComponents((char*)dir, FALSE) && !SalPathWin32Alters(dir))
    {
        if (SUCCEEDED((ret = SHGetDesktopFolder(&desktop))))
        {
            int rootFolder;
            if (dir[0] != '\\')
                rootFolder = CSIDL_DRIVES; // normal path
            else
                rootFolder = CSIDL_NETWORK; // UNC - network resources
            LPITEMIDLIST rootFolderID;
            if (SUCCEEDED((ret = SHGetSpecialFolderLocation(NULL, rootFolder, &rootFolderID))))
            {
                if (SUCCEEDED((ret = desktop->BindToObject(rootFolderID, NULL,
                                                           IID_IShellFolder,
                                                           (LPVOID*)&shellFolderObj))))
                {
                    GetRootPath(root, dir, rootBuf.Size());
                    if (strlen(root) < strlen(dir)) // not a root path
                    {
                        strcpy(root, dir);
                        char* name = root + strlen(root);
                        if (*--name == '\\')
                            *name = 0;
                        else
                            name++;
                        while (*--name != '\\')
                            ;
                        char c = *++name;
                        *name = 0;
                        LPITEMIDLIST pidlUpperDir = GetItemIdListForFileName(shellFolderObj, root);
                        LPSHELLFOLDER folder2;
                        if (pidlUpperDir != NULL &&
                            SUCCEEDED((ret = shellFolderObj->BindToObject(pidlUpperDir, NULL,
                                                                          IID_IShellFolder, (LPVOID*)&folder2))))
                        {
                            shellFolderObj->Release();
                            shellFolderObj = folder2;
                            *name = c;
                            dir = name;
                        }
                        else
                            TRACE_E("BindToObject error: 0x" << std::hex << ret << std::dec); // dir remains
                        IMalloc* alloc;
                        if (pidlUpperDir != NULL && SUCCEEDED(CoGetMalloc(1, &alloc)))
                        {
                            if (alloc->DidAlloc(pidlUpperDir) == 1)
                                alloc->Free(pidlUpperDir);
                            alloc->Release();
                        }
                    }
                    else
                    {
                        if (rootFolder == CSIDL_DRIVES)
                        {
                            LPENUMIDLIST enumIDList;
                            if (SUCCEEDED((ret = shellFolderObj->EnumObjects(NULL, SHCONTF_FOLDERS | SHCONTF_INCLUDEHIDDEN,
                                                                             &enumIDList))))
                            {
                                ULONG celt;
                                LPITEMIDLIST idList;
                                STRRET str;
                                enumIDList->Reset();
                                IMalloc* alloc;
                                if (SUCCEEDED(CoGetMalloc(1, &alloc)))
                                {
                                    while (1)
                                    {
                                        ret = enumIDList->Next(1, &idList, &celt);
                                        if (ret == NOERROR)
                                        {
                                            ret = shellFolderObj->GetDisplayNameOf(idList, SHGDN_FORPARSING, &str);
                                            if (ret == NOERROR)
                                            {
                                                // compared names are UTF-8 (feature 004), whole (feature 526)
                                                CSalHeapString buf;
                                                char* name = SalStrRetToU8Alloc(&str, idList, alloc);
                                                if (name != NULL)
                                                    buf.Adopt(name, strlen(name) + 1);

                                                if (name != NULL)
                                                {
                                                    if (strlen(name) <= 3 && StrNICmp(name, root, 2) == 0) // name = "c:" nebo "c:\"
                                                    {
                                                        pidlFolder = idList;
                                                        break; // PIDL found (obtained)
                                                    }
                                                }
                                            }
                                            if (alloc->DidAlloc(idList) == 1)
                                                alloc->Free(idList);
                                        }
                                        else
                                            break;
                                    }
                                    alloc->Release();
                                }
                                enumIDList->Release();
                            }
                        }
                        else
                        {
                            if (rootFolder == CSIDL_NETWORK) // we must obtain the complex PIDL, otherwise mapping does not work
                            {
                                *(root + strlen(root) - 1) = 0;
                                dir = root;
                                char* s = root + 2;
                                if (*s == 0) // network path "\\" (network root)
                                {
                                    shellFolderObj->Release();
                                    shellFolderObj = desktop;
                                    desktop = NULL;
                                    pidlFolder = rootFolderID;
                                    rootFolderID = NULL;
                                }
                                else
                                {
                                    BOOL setWait = (GetCursor() != LoadCursor(NULL, IDC_WAIT)); // already waiting?
                                    HCURSOR oldCur;
                                    if (setWait)
                                        oldCur = SetCursor(LoadCursor(NULL, IDC_WAIT));

                                    while (*s != 0 && *s != '\\')
                                        s++;
                                    BOOL dirIsOnlyServer = *s == 0;
                                    *s = 0;
                                    LPITEMIDLIST pidl = GetItemIdListForFileName(shellFolderObj, root);
                                    if (dirIsOnlyServer) // network path "\\server" (a server on the network)
                                    {
                                        pidlFolder = pidl;
                                        pidl = NULL;
                                    }
                                    else
                                    {
                                        *s = '\\';
                                        LPSHELLFOLDER folder2;
                                        if (pidl != NULL &&
                                            SUCCEEDED((ret = shellFolderObj->BindToObject(pidl, NULL,
                                                                                          IID_IShellFolder, (LPVOID*)&folder2))))
                                        {
                                            LPENUMIDLIST enumIDList;
                                            if (SUCCEEDED((ret = folder2->EnumObjects(NULL, SHCONTF_FOLDERS | SHCONTF_NONFOLDERS | SHCONTF_INCLUDEHIDDEN,
                                                                                      &enumIDList))))
                                            {
                                                ULONG celt;
                                                LPITEMIDLIST idList;
                                                STRRET str;
                                                enumIDList->Reset();
                                                IMalloc* alloc;
                                                if (SUCCEEDED(CoGetMalloc(1, &alloc)))
                                                {
                                                    while (1)
                                                    {
                                                        ret = enumIDList->Next(1, &idList, &celt);
                                                        if (ret == NOERROR)
                                                        {
                                                            ret = folder2->GetDisplayNameOf(idList, SHGDN_FORPARSING, &str);
                                                            if (ret == NOERROR)
                                                            {
                                                                // compared names are UTF-8 (feature 004), whole (feature 526)
                                                                CSalHeapString buf;
                                                                char* name = SalStrRetToU8Alloc(&str, idList, alloc);
                                                                if (name != NULL)
                                                                    buf.Adopt(name, strlen(name) + 1);

                                                                if (name != NULL)
                                                                {
                                                                    if (name[0] != 0 && *(name + strlen(name) - 1) == '\\')
                                                                        *(name + strlen(name) - 1) = 0;
                                                                    if (StrICmp(name, root) == 0)
                                                                    {
                                                                        pidlFolder = idList;
                                                                        LPSHELLFOLDER swap = shellFolderObj;
                                                                        shellFolderObj = folder2;
                                                                        folder2 = swap;
                                                                        break; // PIDL found (obtained)
                                                                    }
                                                                }
                                                            }
                                                            if (alloc->DidAlloc(idList) == 1)
                                                                alloc->Free(idList);
                                                        }
                                                        else
                                                            break;
                                                    }
                                                    alloc->Release();
                                                }
                                                enumIDList->Release();
                                            }
                                            folder2->Release();
                                        }
                                    }
                                    IMalloc* alloc;
                                    if (pidl != NULL && SUCCEEDED(CoGetMalloc(1, &alloc)))
                                    {
                                        if (alloc->DidAlloc(pidl) == 1)
                                            alloc->Free(pidl);
                                        alloc->Release();
                                    }
                                    if (setWait)
                                        SetCursor(oldCur);
                                }
                            }
                        }
                    }
                    if (pidlFolder == NULL)
                        pidlFolder = GetItemIdListForFileName(shellFolderObj, dir);

                    // shellFolderObj + pidlFolder together form the "dir" folder
                }
                else
                    TRACE_E("BindToObject error: 0x" << std::hex << ret << std::dec);
                IMalloc* alloc;
                if (rootFolderID != NULL && SUCCEEDED(CoGetMalloc(1, &alloc)))
                {
                    if (alloc->DidAlloc(rootFolderID) == 1)
                        alloc->Free(rootFolderID);
                    alloc->Release();
                }
            }
            else
                TRACE_E("SHGetSpecialFolderLocation error: 0x" << std::hex << ret << std::dec);
            if (desktop != NULL)
                desktop->Release();
        }
        else
            TRACE_E("SHGetDesktopFolder error: 0x" << std::hex << ret << std::dec);
    }
    else
        TRACE_I("GetShellFolder: unable to get folder for path containing invalid components: \"" << dir << "\"");
    if (shellFolderObj != NULL && pidlFolder != NULL)
        return TRUE;
    else
    {
        if (shellFolderObj != NULL)
            shellFolderObj->Release();
        if (pidlFolder != NULL)
        {
            IMalloc* alloc;
            if (SUCCEEDED(CoGetMalloc(1, &alloc)))
            {
                if (alloc->DidAlloc(pidlFolder) == 1)
                    alloc->Free(pidlFolder);
                alloc->Release();
            }
        }
        return FALSE;
    }
}

//*****************************************************************************
//
// CShellItemPaths (feature 542)
//

#define SALCF_EXACTPATHS "SalExactPathList" // the mark of CShellItemPaths::CreateDataObject

BOOL CShellItemPaths::Collect(const char* rootDir, int files, CEnumFileNamesFunction nextFile, void* param)
{
    try
    {
        Paths.clear();
        std::string root = rootDir;
        if (root.empty() || root.back() != '\\')
            root += '\\';
        Paths.reserve(files);
        for (int i = 0; i < files; i++)
        {
            const char* name = nextFile(i, param);
            if (name == NULL)
            {
                TRACE_E("CShellItemPaths::Collect(): a name is missing");
                Paths.clear();
                return FALSE;
            }
            Paths.push_back(root + name);
        }
        return files > 0;
    }
    catch (...)
    {
        TRACE_E(LOW_MEMORY);
        Paths.clear();
        return FALSE;
    }
}

const char* CShellItemPaths::FirstAltered() const
{
    for (const std::string& p : Paths)
        if (SalPathWin32Alters(p.c_str()))
            return p.c_str();
    return NULL;
}

BOOL CShellItemPaths::AnyLong() const
{
    for (const std::string& p : Paths)
        if (!SalPathFitsU8(p.c_str(), SAL_PATHFIT_CLASSIC))
            return TRUE;
    return FALSE;
}

HGLOBAL CShellItemPaths::BuildDropFiles() const
{
    int count = (int)Paths.size();
    if (count == 0)
        return NULL;
    char** paths = (char**)calloc(count, sizeof(char*));
    if (paths == NULL)
        return NULL;
    BOOL ok = TRUE;
    for (int i = 0; i < count && ok; i++)
    {
        paths[i] = SalExactPathU8Alloc(Paths[i].c_str());
        ok = paths[i] != NULL;
    }
    HGLOBAL hDrop = ok ? SalBuildWideDropFiles(paths, count) : NULL;
    for (int i = 0; i < count; i++)
        free(paths[i]);
    free(paths);
    return hDrop;
}

IDataObject* CShellItemPaths::CreateDataObject() const
{
    HGLOBAL hDrop = BuildDropFiles();
    if (hDrop == NULL)
    {
        TRACE_E("CShellItemPaths::CreateDataObject(): the list of paths cannot be built");
        return NULL;
    }
    IDataObject* dataObject = NULL;
    HRESULT hr = SHCreateDataObject(NULL, 0, NULL, NULL, IID_IDataObject, (void**)&dataObject);
    if (SUCCEEDED(hr) && dataObject != NULL)
    {
        FORMATETC formatEtc = {CF_HDROP, NULL, DVASPECT_CONTENT, -1, TYMED_HGLOBAL};
        STGMEDIUM stgMedium;
        memset(&stgMedium, 0, sizeof(stgMedium));
        stgMedium.tymed = TYMED_HGLOBAL;
        stgMedium.hGlobal = hDrop;
        hr = dataObject->SetData(&formatEtc, &stgMedium, TRUE); // on success the object owns the block
        if (SUCCEEDED(hr))
        {
            // the mark for IsExactPathsDataObject; without it the drop would only have no effect
            HGLOBAL hMark = GlobalAlloc(GMEM_MOVEABLE | GMEM_ZEROINIT, sizeof(DWORD));
            if (hMark != NULL)
            {
                formatEtc.cfFormat = (CLIPFORMAT)RegisterClipboardFormat(SALCF_EXACTPATHS);
                stgMedium.hGlobal = hMark;
                HRESULT hrMark = dataObject->SetData(&formatEtc, &stgMedium, TRUE);
                if (FAILED(hrMark))
                {
                    TRACE_E("CShellItemPaths::CreateDataObject(): the mark cannot be set: 0x" << std::hex << hrMark << std::dec);
                    GlobalFree(hMark);
                }
            }
            return dataObject;
        }
        dataObject->Release();
    }
    TRACE_E("CShellItemPaths::CreateDataObject(): 0x" << std::hex << hr << std::dec);
    GlobalFree(hDrop);
    return NULL;
}

BOOL IsExactPathsDataObject(IDataObject* pDataObject)
{
    if (pDataObject == NULL)
        return FALSE;
    FORMATETC formatEtc = {(CLIPFORMAT)RegisterClipboardFormat(SALCF_EXACTPATHS), NULL, DVASPECT_CONTENT, -1, TYMED_HGLOBAL};
    return pDataObject->QueryGetData(&formatEtc) == S_OK;
}

DWORD CShellItemPaths::PlaceOnClipboard(HWND hOwnerWindow) const
{
    HGLOBAL hDrop = BuildDropFiles();
    if (hDrop == NULL)
        return ERROR_NOT_ENOUGH_MEMORY;
    DWORD err = ERROR_SUCCESS;
    if (OpenClipboard(hOwnerWindow))
    {
        EmptyClipboard();
        if (SetClipboardData(CF_HDROP, hDrop) == NULL)
            err = GetLastError();
        CloseClipboard();
    }
    else
    {
        err = GetLastError();
        if (err == ERROR_SUCCESS)
            err = ERROR_ACCESS_DENIED; // another program holds the clipboard
        TRACE_E("OpenClipboard() has failed!");
    }
    if (err != ERROR_SUCCESS)
        GlobalFree(hDrop);
    return err;
}

void ShowShellNameRefused(HWND hParent, const char* path)
{
    // a very long path is shown by its beginning and its end, as in the questions of a delete (518)
    std::string shown;
    try
    {
        int headBytes, tailStart;
        if (SalShDelDisplayCut(path, 400, 120, 200, &headBytes, &tailStart))
        {
            shown.assign(path, headBytes);
            shown += "...";
            shown += path + tailStart;
        }
        else
            shown = path;
    }
    catch (...)
    {
        TRACE_E(LOW_MEMORY);
    }
    CSalHeapString text;
    if (text.Printf(LoadStrU8(IDS_SHELLNAME_REFUSED), shown.c_str()))
        SalMessageBox(hParent, text.Get(), LoadStrU8(IDS_ERRORTITLE), MB_OK | MB_ICONEXCLAMATION);
    else
        SalMessageBox(hParent, GetErrorText(ERROR_NOT_ENOUGH_MEMORY), LoadStrU8(IDS_ERRORTITLE), MB_OK | MB_ICONEXCLAMATION);
}

BOOL ShellNamesRefused(HWND hParent, const char* rootDir, int files, CEnumFileNamesFunction nextFile, void* param)
{
    if (files <= 0)
        return FALSE;
    CShellItemPaths paths;
    if (!paths.Collect(rootDir, files, nextFile, param))
    {
        // not checked = not handed over (salopen.exe would get the plain path)
        SalMessageBox(hParent, GetErrorText(ERROR_NOT_ENOUGH_MEMORY), LoadStrU8(IDS_ERRORTITLE), MB_OK | MB_ICONEXCLAMATION);
        return TRUE;
    }
    const char* altered = paths.FirstAltered();
    if (altered == NULL)
        return FALSE;
    ShowShellNameRefused(hParent, altered);
    return TRUE;
}

//*****************************************************************************
//
// CreateIDataObject
//

IDataObject* CreateIDataObjectAux(HWND hOwnerWindow, const char* rootDir, int files,
                                  CEnumFileNamesFunction nextFile, void* param)
{
    CALL_STACK_MESSAGE3("CreateIDataObjectAux(, %s, %d, ,)", rootDir, files);

    IDataObject* dataObj = NULL;
    IShellFolder* shellFolderObj;
    LPITEMIDLIST pidlFolder;
    if (GetShellFolder(rootDir, shellFolderObj, pidlFolder))
    {
        HRESULT ret;
        LPSHELLFOLDER folder;
        if (SUCCEEDED((ret = shellFolderObj->BindToObject(pidlFolder, NULL,
                                                          IID_IShellFolder, (LPVOID*)&folder))))
        {
            UINT itemsInList;
            ITEMIDLIST** list;

            list = CreateItemIdList(folder, files, nextFile, param, itemsInList, FALSE, FALSE, NULL, TRUE);
            if (list != NULL)
            {
                if (!SUCCEEDED((ret = folder->GetUIObjectOf(hOwnerWindow, itemsInList, (LPCITEMIDLIST*)list,
                                                            IID_IDataObject, NULL,
                                                            (LPVOID*)&dataObj))))
                {
                    TRACE_E("GetUIObjectOf error: 0x" << std::hex << ret << std::dec);
                }
                DestroyItemIdList(list, itemsInList);
            }
            folder->Release();
        }
        else
            TRACE_E("BindToObject error: 0x" << std::hex << ret << std::dec);

        IMalloc* alloc;
        if (pidlFolder != NULL && SUCCEEDED(CoGetMalloc(1, &alloc)))
        {
            if (alloc->DidAlloc(pidlFolder) == 1)
                alloc->Free(pidlFolder);
            alloc->Release();
        }
        shellFolderObj->Release();
    }
    return dataObj;
}

IDataObject* CreateIDataObject(HWND hOwnerWindow, const char* rootDir, int files,
                               CEnumFileNamesFunction nextFile, void* param)
{
    __try
    {
        return CreateIDataObjectAux(hOwnerWindow, rootDir, files, nextFile, param);
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        SHLExceptionHasOccured++;
    }
    return NULL; // error
}

//*****************************************************************************
//
// CreateIContextMenu2
//

IContextMenu2* CreateIContextMenu2Aux(HWND hOwnerWindow, const char* rootDir, int files,
                                      CEnumFileNamesFunction nextFile, void* param)
{
    CALL_STACK_MESSAGE3("CreateIContextMenu2Aux(, %s, %d, ,)", rootDir, files);
    IContextMenu2* contextMenu2Obj = NULL;
    IShellFolder* shellFolderObj;
    LPITEMIDLIST pidlFolder;
    if (GetShellFolder(rootDir, shellFolderObj, pidlFolder))
    {
        HRESULT ret;
        LPSHELLFOLDER folder;
        if (SUCCEEDED((ret = shellFolderObj->BindToObject(pidlFolder, NULL,
                                                          IID_IShellFolder, (LPVOID*)&folder))))
        {
            UINT itemsInList;
            ITEMIDLIST** list;

            list = CreateItemIdList(folder, files, nextFile, param, itemsInList,
                                    strcmp(rootDir, "\\\\") == 0,                                                                     // jde o "\\\\"?
                                    rootDir[0] == '\\' && rootDir[1] == '\\' && rootDir[2] != 0 && strchr(rootDir + 2, '\\') == NULL, // jde o "\\\\server"?
                                    rootDir);
            if (list != NULL)
            {
                IContextMenu* contextMenuObj;
                if (SUCCEEDED((ret = folder->GetUIObjectOf(hOwnerWindow, itemsInList, (LPCITEMIDLIST*)list,
                                                           IID_IContextMenu, NULL,
                                                           (LPVOID*)&contextMenuObj))))
                {
                    if (!SUCCEEDED((ret = contextMenuObj->QueryInterface(IID_IContextMenu2,
                                                                         (void**)&contextMenu2Obj))))
                    {
                        TRACE_E("QueryInterface error: 0x" << std::hex << ret << std::dec);
                    }
                    contextMenuObj->Release();
                }
                else
                    TRACE_E("GetUIObjectOf error: 0x" << std::hex << ret << std::dec);
                DestroyItemIdList(list, itemsInList);
            }
            folder->Release();
        }
        else
            TRACE_E("BindToObject error: 0x" << std::hex << ret << std::dec);

        IMalloc* alloc;
        if (pidlFolder != NULL && SUCCEEDED(CoGetMalloc(1, &alloc)))
        {
            if (alloc->DidAlloc(pidlFolder) == 1)
                alloc->Free(pidlFolder);
            alloc->Release();
        }
        shellFolderObj->Release();
    }
    return contextMenu2Obj;
}

IContextMenu2* CreateIContextMenu2(HWND hOwnerWindow, const char* rootDir, int files,
                                   CEnumFileNamesFunction nextFile, void* param)
{
    __try
    {
        return CreateIContextMenu2Aux(hOwnerWindow, rootDir, files, nextFile, param);
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        SHLExceptionHasOccured++;
    }
    return NULL; // error
}

//*****************************************************************************
//
// CreateIContextMenu2
//

IContextMenu2* CreateIContextMenu2Aux(HWND hOwnerWindow, const char* dir)
{
    CALL_STACK_MESSAGE2("CreateIContextMenu2Aux(, %s)", dir);
    IContextMenu2* contextMenu2Obj = NULL;
    IShellFolder* shellFolderObj;
    LPITEMIDLIST pidlFolder;
    if (GetShellFolder(dir, shellFolderObj, pidlFolder))
    {
        HRESULT ret;
        IContextMenu* contextMenuObj;
        if (SUCCEEDED((ret = shellFolderObj->GetUIObjectOf(hOwnerWindow, 1, (LPCITEMIDLIST*)&pidlFolder,
                                                           IID_IContextMenu, NULL,
                                                           (LPVOID*)&contextMenuObj))))
        {
            if (!SUCCEEDED((ret = contextMenuObj->QueryInterface(IID_IContextMenu2,
                                                                 (void**)&contextMenu2Obj))))
            {
                TRACE_E("QueryInterface error: 0x" << std::hex << ret << std::dec);
            }
            contextMenuObj->Release();
        }
        else
            TRACE_E("GetUIObjectOf error: 0x" << std::hex << ret << std::dec);

        IMalloc* alloc;
        if (pidlFolder != NULL && SUCCEEDED(CoGetMalloc(1, &alloc)))
        {
            if (alloc->DidAlloc(pidlFolder) == 1)
                alloc->Free(pidlFolder);
            alloc->Release();
        }
        shellFolderObj->Release();
    }
    return contextMenu2Obj;
}

IContextMenu2* CreateIContextMenu2(HWND hOwnerWindow, const char* dir)
{
    __try
    {
        return CreateIContextMenu2Aux(hOwnerWindow, dir);
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        SHLExceptionHasOccured++;
    }
    return NULL; // error
}

//*****************************************************************************
//
// HasDropTarget
//

BOOL HasDropTarget(const char* dir)
{
    CALL_STACK_MESSAGE2("HasDropTarget(%s)", dir);
    /*
  IShellFolder *shellFolderObj;
  LPITEMIDLIST pidlFolder;
  ULONG attrs = 0;
  if (GetShellFolder(dir, shellFolderObj, pidlFolder))
  {
    HRESULT ret;
    attrs = SFGAO_DROPTARGET;  // ask only for this attribute
    if (!SUCCEEDED((ret = shellFolderObj->GetAttributesOf(1, (LPCITEMIDLIST *)&pidlFolder, &attrs))))
    {
      TRACE_E("GetAttributesOf error: " << hex << ret);
      attrs = 0;
    }

    IMalloc *alloc;
    if (pidlFolder != NULL && SUCCEEDED(CoGetMalloc(1, &alloc)))
    {
      if (alloc->DidAlloc(pidlFolder) == 1) alloc->Free(pidlFolder);
      alloc->Release();
    }
    shellFolderObj->Release();
  }
  return (attrs & SFGAO_DROPTARGET) != 0;
*/
    IDropTarget* drop = CreateIDropTarget(NULL, dir); // unfortunately, there is no other way...
    if (drop != NULL)
    {
        drop->Release();
        return TRUE;
    }
    return FALSE;
}

//*****************************************************************************
//
// CreateIDropTarget
//

IDropTarget* CreateIDropTargetAux(HWND hOwnerWindow, const char* dir)
{
    CALL_STACK_MESSAGE2("CreateIDropTargetAux(, %s)", dir);
    IDropTarget* dropTargetObj = NULL;
    IShellFolder* shellFolderObj;
    LPITEMIDLIST pidlFolder;
    if (GetShellFolder(dir, shellFolderObj, pidlFolder))
    {
        HRESULT ret;
        if (!SUCCEEDED((ret = shellFolderObj->GetUIObjectOf(hOwnerWindow, 1,
                                                            (LPCITEMIDLIST*)&pidlFolder,
                                                            IID_IDropTarget, NULL,
                                                            (LPVOID*)&dropTargetObj))))
        {
            TRACE_I("GetUIObjectOf error: 0x" << std::hex << ret << std::dec);
        }

        IMalloc* alloc;
        if (pidlFolder != NULL && SUCCEEDED(CoGetMalloc(1, &alloc)))
        {
            if (alloc->DidAlloc(pidlFolder) == 1)
                alloc->Free(pidlFolder);
            alloc->Release();
        }
        shellFolderObj->Release();
    }
    return dropTargetObj;
}

IDropTarget* CreateIDropTarget(HWND hOwnerWindow, const char* dir)
{
    __try
    {
        return CreateIDropTargetAux(hOwnerWindow, dir);
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        SHLExceptionHasOccured++;
    }
    return NULL; // error
}

//*****************************************************************************
//
// OpenSpecFolder
//

void OpenSpecFolder(HWND hOwnerWindow, int specFolder)
{
    CALL_STACK_MESSAGE2("OpenSpecFolder(, %d)", specFolder);
    ITEMIDLIST* pidl;
    if (SHGetSpecialFolderLocation(NULL, specFolder, &pidl) == NOERROR && pidl != NULL)
    {
        CShellExecuteWnd shellExecuteWnd;
        SHELLEXECUTEINFOW se; // W variant (feature 004); only the PIDL is passed, no names
        memset(&se, 0, sizeof(SHELLEXECUTEINFOW));
        se.cbSize = sizeof(SHELLEXECUTEINFOW);
        se.fMask = SEE_MASK_IDLIST;
        se.lpVerb = L"open";
        se.hwnd = shellExecuteWnd.Create(hOwnerWindow, "SEW: OpenSpecFolder specFolder=%d verb=open", specFolder);
        se.nShow = SW_SHOWNORMAL;
        se.lpIDList = pidl;
        ShellExecuteExW(&se);

        IMalloc* alloc;
        if (SUCCEEDED(CoGetMalloc(1, &alloc)))
        {
            if (pidl != NULL && alloc->DidAlloc(pidl) == 1)
                alloc->Free(pidl);
            alloc->Release();
        }
    }
}

//*****************************************************************************
//
// OpenFolder
//

void OpenFolderAndFocusItem(HWND hOwnerWindow, const char* dir, const char* item)
{
    CALL_STACK_MESSAGE2("OpenFolder(, %s)", dir);
    // if the path contains components ending with spaces or dots, the shell will not return
    // the PIDL for the requested path, but for the path created by trimming those
    // spaces/dots, so it is better to give up on it early...
    CSalMaxPathBuffer mydir; // long-path capable (feature 013); 'dir' is a panel/shell path
    if (mydir.Get() == NULL)
    {
        TRACE_E(LOW_MEMORY);
        return;
    }
    strcpy(mydir, dir);
    if (item[0] != 0)
        SalPathAppend(mydir, item, mydir.Size());
    if (!PathContainsValidComponents(mydir.Get(), FALSE) || SalPathWin32Alters(mydir.Get()))
        ShowShellNameRefused(hOwnerWindow, mydir.Get()); // feature 542: refused as before, but not silently
    else
    {
        BOOL useOldMethod = TRUE; // SHOpenFolderAndSelectItems is supported from XP onward, and we still run on W2K and XP without SPx
        if (item[0] != 0)         // if no item should be selected, avoid using SHOpenFolderAndSelectItems because it would display the parent directory (see MSDN)
        {
            HMODULE hShell32 = LoadLibraryExW(L"shell32.dll", NULL, LOAD_LIBRARY_SEARCH_SYSTEM32);
            if (hShell32 != NULL)
            {
                typedef HRESULT(WINAPI * F_SHOpenFolderAndSelectItems)(PCIDLIST_ABSOLUTE pidlFolder, UINT cidl, PCUITEMID_CHILD_ARRAY apidl, DWORD dwFlags);
                F_SHOpenFolderAndSelectItems mySHOpenFolderAndSelectItems = NULL;
                mySHOpenFolderAndSelectItems = (F_SHOpenFolderAndSelectItems)GetProcAddress(hShell32, "SHOpenFolderAndSelectItems"); // Min: XP
                if (mySHOpenFolderAndSelectItems != NULL)
                {
                    LPITEMIDLIST pidl = NULL;
                    LPSHELLFOLDER desktop;
                    if (SUCCEEDED(SHGetDesktopFolder(&desktop)))
                    {
                        pidl = GetItemIdListForFileName(desktop, mydir);
                        desktop->Release();
                    }
                    else
                        TRACE_E("SHGetDesktopFolder error");

                    mySHOpenFolderAndSelectItems(pidl, 0, NULL, 0);
                    useOldMethod = FALSE;

                    IMalloc* alloc;
                    if (SUCCEEDED(CoGetMalloc(1, &alloc)))
                    {
                        if (pidl != NULL && alloc->DidAlloc(pidl) == 1)
                            alloc->Free(pidl);
                        alloc->Release();
                    }
                }
                FreeLibrary(hShell32);
            }
        }

        if (useOldMethod)
        {
            LPITEMIDLIST pidl = NULL;
            LPSHELLFOLDER desktop;
            if (SUCCEEDED(SHGetDesktopFolder(&desktop)))
            {
                pidl = GetItemIdListForFileName(desktop, dir);
                desktop->Release();
            }
            else
                TRACE_E("SHGetDesktopFolder error");

            if (pidl != NULL)
            {
                CShellExecuteWnd shellExecuteWnd;
                SHELLEXECUTEINFOW se; // W variant (feature 004); only the PIDL is passed, no names
                memset(&se, 0, sizeof(SHELLEXECUTEINFOW));
                se.cbSize = sizeof(SHELLEXECUTEINFOW);
                se.fMask = SEE_MASK_IDLIST;
                se.lpVerb = L"open";
                se.hwnd = shellExecuteWnd.Create(hOwnerWindow, "SEW: OpenFolderAndFocusItem verb=open");
                se.nShow = SW_SHOWNORMAL;
                se.lpIDList = pidl;
                ShellExecuteExW(&se);

                IMalloc* alloc;
                if (SUCCEEDED(CoGetMalloc(1, &alloc)))
                {
                    if (pidl != NULL && alloc->DidAlloc(pidl) == 1)
                        alloc->Free(pidl);
                    alloc->Release();
                }
            }
        }
    }
}

//*****************************************************************************
//
// GetTargetDirectory
//
//  parent  - owner window of the dialog
//  title   - dialog title (UTF-8)
//  comment - a line of text shown in the picker (UTF-8; review 2 of 453)
//  path    - buffer for the selected path (UTF-8, 'pathSize' bytes - feature 524; MAX_PATH by default)
//
//  returns TRUE if the path is a valid new path

// the picker inside __try (a shell extension may crash it); no C++ objects here (C2712)
static HRESULT PickFolderGuarded(HWND parent, const WCHAR* titleW, const WCHAR* commentW,
                                 const WCHAR* initDirW, BOOL onlyNet, WCHAR** picked)
{
    __try
    {
        return SalPickFolderW(parent, titleW, commentW, initDirW, onlyNet, picked);
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        GTDExceptionHasOccured++;
        *picked = NULL; // never released: the state after an exception inside the shell is unknown
        return E_UNEXPECTED;
    }
}

// feature 453: the modern Windows folder picker (salfolderpick.h) replaced the SHBrowseForFolder
// tree, whose callback set the UTF-8 caption with the code-page SetWindowText (a garbled title in
// Czech) and passed the UTF-8 start folder to the code-page BFFM_SETSELECTION.
// Feature 286 (kept): '*tooLong' = the picked folder's UTF-8 path does not fit 'path' (MAX_PATH
// bytes); FALSE without it = nothing picked; 'path' must not be 'initDir'.
static BOOL GetTargetDirectoryAux(HWND parent, const char* title, const char* comment, char* path,
                                  int pathSize, BOOL onlyNet, const char* initDir, BOOL* tooLong)
{
    *tooLong = FALSE;
    path[0] = 0;
    WCHAR* titleW = (title != NULL && title[0] != 0) ? SalU8ToWAlloc(title) : NULL;
    if (titleW == NULL && title != NULL && title[0] != 0)
        titleW = SalU8ToWDisplayAlloc(title); // only shown: a stray byte must not cost the title
    WCHAR* commentW = (comment != NULL && comment[0] != 0) ? SalU8ToWAlloc(comment) : NULL;
    if (commentW == NULL && comment != NULL && comment[0] != 0)
        commentW = SalU8ToWDisplayAlloc(comment); // only shown, like the title
    WCHAR* initDirW = (!onlyNet && initDir != NULL && initDir[0] != 0) ? SalU8ToWAlloc(initDir) : NULL;
    WCHAR* picked = NULL;
    HRESULT hr = PickFolderGuarded(parent, titleW, commentW, initDirW, onlyNet, &picked);
    free(titleW);
    free(commentW);
    free(initDirW);
    BOOL ret = FALSE;
    if (hr == S_OK && picked != NULL)
    {
        if (SalWToU8(picked, -1, path, pathSize) != 0) // feature 524: 'pathSize' (was MAX_PATH)
            ret = TRUE;
        else
        {
            path[0] = 0;
            *tooLong = TRUE; // whole or not at all (feature 286)
        }
    }
    else if (FAILED(hr))
        TRACE_E("GetTargetDirectory: the folder picker could not be shown, error 0x" << std::hex << hr << std::dec);
    if (picked != NULL)
        CoTaskMemFree(picked);
    return ret;
}

BOOL ResolveNetHoodPath(char* path, int pathSize)
{
    if (path[0] == '\\')
        return TRUE; // UNC path -> cannot be NetHood

    char root[SAL_ROOT_PATH_SIZE];
    GetRootPath(root, path, _countof(root));
    if (SalGetDriveTypeU8(root) != DRIVE_FIXED)
        return TRUE; // not a local fixed path -> cannot be NetHood

    // feature 286: the folder-shortcut rule (desktop.ini naming the class + target.lnk) reads the
    // names and the target whole (salshelllink.h); the target replaces 'path' only when it fits
    // 'pathSize' bytes (feature 525; was MAX_PATH) - a longer one used to leave the shortcut folder
    // itself, silently
    CSalMaxPathBuffer target;
    if (target.Get() == NULL)
    {
        TRACE_E(LOW_MEMORY);
        return FALSE; // unknown whether it is a shortcut: refused
    }
    HCURSOR oldCur = SetCursor(LoadCursor(NULL, IDC_WAIT));
    HRESULT res = SalFolderShortcutTargetU8(path, target, min(pathSize, target.Size())); // no Resolve: not that critical and slow
    SetCursor(oldCur);
    if (res == NOERROR)
        strcpy(path, target); // bingo, we finally know where the link points
    return res != HRESULT_FROM_WIN32(ERROR_FILENAME_EXCED_RANGE);
}

#ifdef _DEBUG
static WCHAR* ProbeDocumentsPathW(const WCHAR* variable = L"TC_PROBE_MYDOCS_FILE");
#endif // _DEBUG

BOOL GetTargetDirectory(HWND parent, HWND hCenterWindow,
                        const char* title, const char* comment,
                        char* path, BOOL onlyNet, const char* initDir, int pathSize)
{
    CALL_STACK_MESSAGE5("GetTargetDirectory(, , %s, %s, , %d, %s)", title, comment, onlyNet, initDir);
    // feature 286: resolved in 'picked', 'path' is written only when TRUE is returned; feature 524:
    // 'pathSize' bytes (a caller that holds a folder of any length passes SAL_MAX_PATH_UTF8)
    if (pathSize > SAL_MAX_PATH_UTF8)
        pathSize = SAL_MAX_PATH_UTF8;
    CSalMaxPathBuffer picked;
    if (picked.Get() == NULL || pathSize <= 0)
        return FALSE;
    BOOL tooLong;
    BOOL ret;
#ifdef _DEBUG
    // probe seam, Debug builds only (feature 524, like TC_PROBE_MYDOCS_FILE): with
    // TC_PROBE_PICKFOLDER_FILE=<file> the picked folder is the UTF-8 text of that file - the folder
    // picker cannot be driven on the probe's hidden desktop
    WCHAR* probeW = ProbeDocumentsPathW(L"TC_PROBE_PICKFOLDER_FILE");
    if (probeW != NULL)
    {
        tooLong = SalWToU8(probeW, -1, picked, pathSize) == 0;
        ret = !tooLong;
        free(probeW);
    }
    else
#endif // _DEBUG
        // feature 453: 'hCenterWindow' is not used by the modern picker (it places itself)
        ret = GetTargetDirectoryAux(parent, title, comment, picked, pathSize, onlyNet, initDir, &tooLong);
    // review 3 of 453: the folder shortcut is read through COM - on a thread without COM of its own
    // the picker had OLE only for its call, so the reading gets it the same way
    BOOL resolved = TRUE;
    if (ret)
        SalFolderPickDetail::WithCom([&]() -> HRESULT
                                     { resolved = ResolveNetHoodPath(picked, pathSize); return S_OK; });
    if (ret && (!resolved || (int)strlen(picked) >= pathSize))
    {
        ret = FALSE; // a folder shortcut whose target does not fit 'path'
        tooLong = TRUE;
    }
    // feature 286: a folder (or a folder shortcut's target) longer than 'path' is refused - never
    // cut and never its code-page form
    if (tooLong)
        SalMessageBox(parent, LoadStrU8(IDS_TOOLONGPATH), LoadStrU8(IDS_ERRORTITLE), MB_OK | MB_ICONEXCLAMATION);
    if (ret)
        strcpy(path, picked);
    return ret;
}

//*****************************************************************************
//
// GetNewOrBackgroundMenu
//
// hOwnerWindow - parent of opened windows (errors as well as context menu commands)
// dir - directory from which the New menu is obtained
// menu - return value - the New submenu and its interfaces
// minCmd, maxCmd - range of possible command values in the menu
// backgoundMenu - TRUE = we want the full view background menu (right-click beyond items in Explorer; not only the New menu but also things like Tortoise CVS, etc.)

void GetMenuNewAux(IContextMenu2* contextMenu2, HMENU m, int minCmd, int maxCmd)
{
    CALL_STACK_MESSAGE_NONE

    // temporarily lower the thread priority so a confused shell extension will not eat the CPU
    HANDLE hThread = GetCurrentThread(); // pseudo-handle, no need to release it
    int oldThreadPriority = GetThreadPriority(hThread);
    SetThreadPriority(hThread, THREAD_PRIORITY_NORMAL);

    __try
    {
        UINT flags = CMF_NORMAL | CMF_EXPLORE;
        // handle the pressed Shift key - extended context menu; on W2K it contains items like Run as...
#define CMF_EXTENDEDVERBS 0x00000100 // rarely used verbs
        BOOL shiftPressed = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
        if (shiftPressed)
            flags |= CMF_EXTENDEDVERBS;

        contextMenu2->QueryContextMenu(m, 0, minCmd, maxCmd, flags);
    }
    __except (CCallStack::HandleException(GetExceptionInformation(), 16))
    {
        QCMExceptionHasOccured++;
    }

    SetThreadPriority(hThread, oldThreadPriority);
}

void GetNewOrBackgroundMenu(HWND hOwnerWindow, const char* dir, CMenuNew* menu,
                            int minCmd, int maxCmd, BOOL backgoundMenu)
{
    CALL_STACK_MESSAGE4("GetNewOrBackgroundMenu(, %s, , %d, %d)", dir, minCmd, maxCmd);
    menu->Init();
    IShellFolder* shellFolderObj;
    LPITEMIDLIST pidlFolder;
    if (GetShellFolder(dir, shellFolderObj, pidlFolder))
    {
        HRESULT ret;
        LPSHELLFOLDER folder;
        if (SUCCEEDED((ret = shellFolderObj->BindToObject(pidlFolder, NULL,
                                                          IID_IShellFolder, (LPVOID*)&folder))))
        {
            IContextMenu* contextMenu;
            if (SUCCEEDED((ret = folder->CreateViewObject(hOwnerWindow, IID_IContextMenu,
                                                          (void**)&contextMenu))))
            {
                IContextMenu2* contextMenu2 = NULL;
                if (SUCCEEDED((ret = contextMenu->QueryInterface(IID_IContextMenu2,
                                                                 (void**)&contextMenu2))))
                {
                    HMENU m = CreatePopupMenu();
                    if (m != NULL)
                    {
                        GetMenuNewAux(contextMenu2, m, minCmd, maxCmd);
                        RemoveUselessSeparatorsFromMenu(m);

                        if (backgoundMenu) // take the entire background menu
                        {
                            menu->Set(contextMenu2, m);
                        }
                        else // keep only the New menu
                        {
                            MENUITEMINFO mi;
                            int index = 0;
                            int foundIndex = -1;
                            HMENU foundSubMenu = NULL;
                            while (1)
                            {
                                mi.cbSize = sizeof(mi);
                                mi.fMask = MIIM_SUBMENU;
                                if (GetMenuItemInfo(m, index, TRUE, &mi))
                                {
                                    if (mi.hSubMenu != NULL)
                                    { // looking for the last submenu (user items probably appear only before the Windows items; we will see over time)
                                        foundIndex = index;
                                        foundSubMenu = mi.hSubMenu;
                                    }
                                }
                                else
                                    break;
                                index++;
                            }
                            if (foundIndex != -1)
                            {
                                menu->Set(contextMenu2, foundSubMenu);
                                RemoveMenu(m, foundIndex, MF_BYPOSITION);
                            }
                            DestroyMenu(m);
                        }
                    }
                    if (!menu->MenuIsAssigned())
                        contextMenu2->Release();
                }
                contextMenu->Release();
            }
            folder->Release();
        }

        IMalloc* alloc;
        if (pidlFolder != NULL && SUCCEEDED(CoGetMalloc(1, &alloc)))
        {
            if (alloc->DidAlloc(pidlFolder) == 1)
                alloc->Free(pidlFolder);
            alloc->Release();
        }
        shellFolderObj->Release();
    }
}

//*****************************************************************************
//
// CMenuNew
//

void CMenuNew::ReleaseBody()
{
    __try
    {
        // the HMENU Menu is destroyed directly from the menu it was attached to
        if (Menu2 != NULL)
            Menu2->Release(); // this call occasionally crashes
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        MenuNewExceptionHasOccured++;
    }
    Init();
}

void CMenuNew::Release()
{
    CALL_STACK_MESSAGE1("CMenuNew::Release()");
    ReleaseBody();
}

//
//*****************************************************************************
// CTextDataObject
//

STDMETHODIMP CTextDataObject::QueryInterface(REFIID iid, void** ppv)
{
    if (iid == IID_IUnknown || iid == IID_IDataObject)
    {
        *ppv = this;
        AddRef();
        return NOERROR;
    }
    else
    {
        *ppv = NULL;
        return E_NOINTERFACE;
    }
}

STDMETHODIMP CTextDataObject::GetData(FORMATETC* formatEtc, STGMEDIUM* medium)
{
    if (formatEtc == NULL || medium == NULL)
        return E_INVALIDARG;
    if ((formatEtc->cfFormat == CF_TEXT || formatEtc->cfFormat == CF_UNICODETEXT) && (formatEtc->tymed & TYMED_HGLOBAL))
    {
        HGLOBAL dataDup = NULL; // create a copy of Data
        if (Data != NULL)
        {
            BOOL ok = FALSE;
            if (formatEtc->cfFormat == CF_TEXT)
            {
                // feature 526: CF_TEXT is code-page text; a UTF-8 text (a panel path) is converted - its bytes
                // showed as mojibake in a program that takes only CF_TEXT. Other text goes as it is, and
                // so does a selection of the viewer, also when its bytes happen to be valid UTF-8
                char* acp = NULL;
                BOOL failed = FALSE;
                const char* text = (const char*)HANDLES(GlobalLock(Data));
                if (text != NULL && DataIsU8)
                {
                    acp = SalU8ToCodePageTextAlloc(text, CP_ACP);
                    failed = acp == NULL && !SalIsASCII(text, -1) && SalU8ToW(text, -1, NULL, 0) != 0; // low memory
                }
                if (text != NULL)
                {
                    HANDLES(GlobalUnlock(Data));
                }
                SIZE_T size = acp != NULL ? strlen(acp) + 1 : GlobalSize(Data);
                if (!failed)
                    dataDup = NOHANDLES(GlobalAlloc(GMEM_MOVEABLE | GMEM_DDESHARE, size));
                if (dataDup != NULL && acp != NULL)
                {
                    void* ptr1 = HANDLES(GlobalLock(dataDup));
                    if (ptr1 != NULL)
                    {
                        memcpy(ptr1, acp, size);
                        ok = TRUE;
                        HANDLES(GlobalUnlock(dataDup));
                    }
                }
                if (dataDup != NULL && acp == NULL)
                {
                    void* ptr1 = HANDLES(GlobalLock(dataDup));
                    void* ptr2 = HANDLES(GlobalLock(Data));
                    if (ptr1 != NULL && ptr2 != NULL)
                    {
                        memcpy(ptr1, ptr2, size);
                        ok = TRUE;
                    }
                    if (ptr2 != NULL)
                        HANDLES(GlobalUnlock(Data));
                    if (ptr1 != NULL)
                        HANDLES(GlobalUnlock(dataDup));
                }
                free(acp);
            }
            else // formatEtc->cfFormat == CF_UNICODETEXT
            {
                const char* ptr2 = (const char*)HANDLES(GlobalLock(Data));
                if (ptr2 != NULL)
                {
                    // the text carries UTF-8 (panel paths, feature 004); CP_ACP fallback for invalid UTF-8
                    BOOL isUTF8 = TRUE;
                    int len = SalU8ToW(ptr2, -1, NULL, 0);
                    if (len == 0)
                    {
                        isUTF8 = FALSE;
                        len = MultiByteToWideChar(CP_ACP, 0, ptr2, -1, NULL, 0);
                    }
                    if (len > 0)
                    {
                        dataDup = NOHANDLES(GlobalAlloc(GMEM_MOVEABLE | GMEM_DDESHARE, len * sizeof(WCHAR)));
                        if (dataDup != NULL)
                        {
                            WCHAR* ptr1 = (WCHAR*)HANDLES(GlobalLock(dataDup));
                            if (ptr1 != NULL)
                            {
                                if (isUTF8 ? SalU8ToW(ptr2, -1, ptr1, len) != 0 : ConvertA2U(ptr2, -1, ptr1, len) != 0)
                                    ok = TRUE;
                                else
                                    TRACE_E("Failed to make unicode translation for our text.");
                                HANDLES(GlobalUnlock(dataDup));
                            }
                        }
                    }
                    else
                        TRACE_E("MultiByteToWideChar() failed to return size of unicode translation for our ANSI text.");
                    HANDLES(GlobalUnlock(Data));
                }
            }
            if (!ok && dataDup != NULL)
            {
                NOHANDLES(GlobalFree(dataDup));
                dataDup = NULL;
            }
        }
        if (dataDup != NULL) // we have the data, store them in the medium and return
        {
            medium->tymed = TYMED_HGLOBAL;
            medium->hGlobal = dataDup;
            medium->pUnkForRelease = NULL;
            return S_OK;
        }
        else
            return E_UNEXPECTED;
    }
    return (formatEtc->tymed & TYMED_HGLOBAL) ? DV_E_FORMATETC : DV_E_TYMED;
}

//
//*****************************************************************************
// GetMyDocumentsOrDesktopPath
//

#ifdef _DEBUG
// probe seam, Debug builds only (feature 386, specs/386-mydocs-path-whole/contracts/salmydocs.md):
// with TC_PROBE_MYDOCS_FILE=<file> the Documents folder is the UTF-8 text of that file (without a
// BOM and line ends) instead of the folder the shell reports. A file, not the variable itself: until
// feature 445 the environment was copied through the code page at start (CEnvVariables,
// salamdr7.cpp) and a value with letters outside it arrived as '?'. Returns a heap copy (free()) or NULL.
// Feature 425: the same for the Desktop drive item with TC_PROBE_DESKTOP_FILE (an empty file = the
// shell reports no Desktop path; specs/425-desktop-drive-item/contracts/probe-seams.md).
static WCHAR* ProbeDocumentsPathW(const WCHAR* variable)
{
    WCHAR file[MAX_PATH];
    DWORD len = GetEnvironmentVariableW(variable, file, _countof(file));
    if (len == 0 || len >= _countof(file))
        return NULL;
    HANDLE h = CreateFileW(file, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE)
        return NULL;
    char* text = (char*)malloc(65536 + 1);
    DWORD read = 0;
    BOOL ok = text != NULL && ReadFile(h, text, 65536, &read, NULL);
    CloseHandle(h);
    WCHAR* ret = NULL;
    if (ok)
    {
        text[read] = 0;
        while (read > 0 && (text[read - 1] == '\r' || text[read - 1] == '\n'))
            text[--read] = 0;
        const char* start = text;
        if (read >= 3 && (unsigned char)start[0] == 0xEF && (unsigned char)start[1] == 0xBB && (unsigned char)start[2] == 0xBF)
            start += 3;
        ret = SalU8ToWAlloc(start, -1);
    }
    free(text);
    return ret;
}
#endif // _DEBUG

// the file-system path of a special folder as the shell reports it (any length up to 'pathSize' - 1
// units; feature 525, was MAX_PATH - 1); FALSE = the folder has none (a virtual location) or cannot
// be found
static BOOL GetSpecialFolderPathW(int csidl, WCHAR* pathW, int pathSize)
{
    pathW[0] = 0;
    BOOL ret = FALSE;
    ITEMIDLIST* pidl = NULL;
    if (SHGetSpecialFolderLocation(NULL, csidl, &pidl) == NOERROR)
    {
        ret = SalGetPathFromIDListW(pidl, pathW, pathSize);
        IMalloc* alloc;
        if (SUCCEEDED(CoGetMalloc(1, &alloc)))
        {
            alloc->Free(pidl);
            alloc->Release();
        }
    }
    return ret;
}

// feature 386: the whole path or FALSE - a Documents path that does not fit 'pathLen' bytes was
// cut by lstrcpyn and the Documents drive opened the folder named like its prefix; it is refused
// now (and not replaced by the Desktop: SalDocumentsOrDesktopToU8, salmydocs.h). The 520-byte
// intermediate buffer is gone too: a 259-unit path can need 778 bytes.
BOOL GetMyDocumentsOrDesktopPath(char* path, int pathLen)
{
    CSalHeapArray<WCHAR, SAL_MAX_PATH_W> docsW;
    CSalHeapArray<WCHAR, SAL_MAX_PATH_W> desktopW;
    if (docsW == NULL || desktopW == NULL)
    {
        TRACE_E(LOW_MEMORY);
        if (pathLen > 0)
            path[0] = 0;
        return FALSE;
    }
    desktopW[0] = 0;
    BOOL haveDocs;
#ifdef _DEBUG
    // probe seam (feature 386): the Documents folder named by the probe instead of the shell
    WCHAR* probeW = ProbeDocumentsPathW();
    if (probeW != NULL)
    {
        haveDocs = probeW[0] != 0 && wcslen(probeW) < SAL_MAX_PATH_W;
        lstrcpynW(docsW, haveDocs ? probeW : L"", SAL_MAX_PATH_W);
        free(probeW);
    }
    else
        haveDocs = GetSpecialFolderPathW(CSIDL_PERSONAL, docsW, docsW.Size());
#else
    haveDocs = GetSpecialFolderPathW(CSIDL_PERSONAL, docsW, docsW.Size());
#endif
    if (!haveDocs)
        GetSpecialFolderPathW(CSIDL_DESKTOP, desktopW, desktopW.Size()); // only when Documents has no path

    int res = SalDocumentsOrDesktopToU8(haveDocs ? docsW.Get() : NULL, desktopW, path, pathLen);
    if (res == SAL_DOCS_TOO_LONG)
        TRACE_E("GetMyDocumentsOrDesktopPath(): the path does not fit " << pathLen << " bytes - refused");
    return res == SAL_DOCS_OK;
}

// feature 425: the Desktop folder (FOLDERID_Desktop - a redirected or OneDrive desktop included) as
// UTF-8 (WTF-8), any length, whole or refused (SalDesktopPathToU8); KF_FLAG_DONT_VERIFY keeps the
// path of a missing folder, so that the caller can tell "missing" from "no path"
int GetDesktopPathU8(char* path, int pathSize)
{
    WCHAR* probeW = NULL;
#ifdef _DEBUG
    probeW = ProbeDocumentsPathW(L"TC_PROBE_DESKTOP_FILE"); // probe seam (feature 425)
#endif
    PWSTR knownW = NULL;
    if (probeW == NULL && FAILED(SHGetKnownFolderPath(FOLDERID_Desktop, KF_FLAG_DONT_VERIFY, NULL, &knownW)))
        knownW = NULL;
    int res = SalDesktopPathToU8(probeW != NULL ? probeW : knownW, path, pathSize);
    if (knownW != NULL)
        CoTaskMemFree(knownW);
    if (probeW != NULL)
        free(probeW);
    if (res == SAL_DOCS_TOO_LONG)
        TRACE_E("GetDesktopPathU8(): the path does not fit " << pathSize << " bytes - refused");
    return res;
}

//
//*****************************************************************************
// GetSHObjectName
//

BOOL GetSHObjectName(ITEMIDLIST* pidl, DWORD flags, char* name, int nameSize, IMalloc* alloc)
{
    BOOL ret = FALSE;
    if (nameSize > 0)
        name[0] = 0;
    if (pidl != NULL && pidl->mkid.cb != 0) // the list must contain at least one ID or there is nothing to examine
    {
        // find the last ID in the list
        ITEMIDLIST* lastID = pidl;
        while (1)
        {
            ITEMIDLIST* nextID = (ITEMIDLIST*)((BYTE*)lastID + lastID->mkid.cb);
            if (nextID->mkid.cb != 0)
                lastID = nextID;
            else
                break;
        }

        // temporarily shorten the ID list and obtain the IShellFolder containing the original 'pidl'
        USHORT lastCB = lastID->mkid.cb;
        lastID->mkid.cb = 0;

        // get the Desktop folder
        IShellFolder* desktopFolder;
        if (SHGetDesktopFolder(&desktopFolder) == NOERROR && desktopFolder != NULL)
        {
            IShellFolder* folder;
            if (pidl->mkid.cb != 0) // non-empty list of IDs; ask the desktop for the relevant folder
            {
                if (desktopFolder->BindToObject(pidl, NULL, IID_IShellFolder, (void**)&folder) != S_OK)
                {
                    folder = NULL;
                    TRACE_E("GetSHObjectName(): unable to get folder for 'pidl' without last ID");
                }
                desktopFolder->Release();
            }
            else // empty list of IDs = the folder is the desktop itself
                folder = desktopFolder;

            if (folder != NULL)
            {
                // restore the 'pidl' list to its original size
                lastID->mkid.cb = lastCB;

                STRRET str;
                if (folder->GetDisplayNameOf(lastID, flags, &str) == S_OK)
                {
                    // feature 526: wide -> UTF-8, whole or not at all (it went through the code page and was cut)
                    char* nameU8 = SalStrRetToU8Alloc(&str, lastID, alloc);
                    if (nameU8 != NULL && strlen(nameU8) < (size_t)max(nameSize, 0))
                    {
                        strcpy(name, nameU8);
                        ret = TRUE;
                    }
                    else
                        TRACE_E("GetSHObjectName(): the name cannot be converted or does not fit");
                    free(nameU8);
                }
                else
                    TRACE_E("GetSHObjectName(): GetDisplayNameOf has failed");

                folder->Release();
            }
        }
        else
            TRACE_E("GetSHObjectName(): unable to get Desktop folder");

        // restore the 'pidl' list to its original size
        lastID->mkid.cb = lastCB;
    }
    else
        TRACE_E("GetSHObjectName(): unable to get name for empty 'pidl'");
    return ret;
}

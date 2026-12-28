// SPDX-FileCopyrightText: 2023 Open Salamander Authors
// SPDX-License-Identifier: GPL-2.0-or-later
// CommentsTranslationProject: TRANSLATED

#include "precomp.h"
#include <Sddl.h>
#include "salbatchtext.h" // feature 229

#include "cfgdlg.h"
#include "mainwnd.h"
#include "plugins.h"
#include "fileswnd.h"
#include "dialogs.h"
#include "tasklist.h"
#include "md5.h"
#include "salwintext.h"
#include "salcfglock.h" // feature 473
#include "salipcobj.h"  // feature 495
#include "viewnext.h" // feature 563
#include <aclapi.h>

CProgressDlgArray ProgressDlgArray; // array of disk operation dialogs (only dialogs running in their own threads)

// section for calling GetNextFileNameForViewer, GetPreviousFileNameForViewer,
// IsFileNameForViewerSelected, and SetSelectionOnFileNameForViewer
CRITICAL_SECTION FileNamesEnumSect;
// section for working with data tied to enumeration (FileNamesEnumSources, FileNamesEnumData,
// FileNamesEnumDone, NextRequestUID, and NextSourceUID)
CRITICAL_SECTION FileNamesEnumDataSect;

// array of sources for enumeration: even indexes (including zero): UID, odd indexes: HWND
TDirectArray<HWND> FileNamesEnumSources(10, 10);
// structure containing the enumeration request and results
CFileNamesEnumData FileNamesEnumData;
// the event is "signaled" once the source fills FileNamesEnumData with the result
HANDLE FileNamesEnumDone;
// next free UID of a request
int NextRequestUID = 0;
// next free UID of a source
int NextSourceUID = 0;

HWND GetWndToFlash(HWND parent)
{
    HWND mainWnd = parent;
    if (parent != NULL)
    {
        HWND tmp;
        while ((tmp = ::GetParent(mainWnd)) != NULL && IsWindowEnabled(tmp))
            mainWnd = tmp;
        HWND foregrWnd = GetForegroundWindow();
        if (foregrWnd != mainWnd)
        {
            while ((tmp = ::GetParent(mainWnd)) != NULL)
                mainWnd = tmp;
            FlashWindow(mainWnd, TRUE);
        }
        else
            mainWnd = NULL;
    }
    return mainWnd;
}

BOOL CALLBACK CloseAllOwnedEnabledDialogsEnumProc(HWND wnd, LPARAM lParam)
{
    HWND parent = (HWND)lParam;
    LONG style = GetWindowLong(wnd, GWL_STYLE);
    if ((style & WS_CHILD) == 0 && IsWindowEnabled(wnd) && IsWindowVisible(wnd))
    {
        char clsName[200];
        if (GetClassName(wnd, clsName, _countof(clsName)) != 0 && strcmp(clsName, "#32770") == 0) // DIALOG class
        {
            HWND owner = wnd;
            while (1)
            {
                owner = IsWindow(owner) ? GetWindow(owner, GW_OWNER) : NULL;
                if (owner == NULL)
                    break;
                if (owner == parent)
                {
                    PostMessage(wnd, WM_CLOSE, 0, 0);
                    break;
                }
            }
        }
    }
    return TRUE; // walk through all windows; there may be multiple dialogs next to each other from the same owner
}

void CloseAllOwnedEnabledDialogs(HWND parent, DWORD tid)
{
    if (!IsWindowEnabled(parent))
        EnumThreadWindows(tid == 0 ? GetCurrentThreadId() : tid, CloseAllOwnedEnabledDialogsEnumProc, (LPARAM)parent);
}

void InitFileNamesEnumForViewers()
{
    CALL_STACK_MESSAGE_NONE
    HANDLES(InitializeCriticalSection(&FileNamesEnumSect));
    HANDLES(InitializeCriticalSection(&FileNamesEnumDataSect));
    FileNamesEnumDone = HANDLES(CreateEvent(NULL, FALSE, FALSE, NULL)); // auto, nonsignaled
    if (FileNamesEnumDone == NULL)
        TRACE_E("Unable to create synchronization event for enumerating of file names for viewers!");
}

void ReleaseFileNamesEnumForViewers()
{
    CALL_STACK_MESSAGE_NONE
    if (FileNamesEnumDone != NULL)
        HANDLES(CloseHandle(FileNamesEnumDone));
    HANDLES(DeleteCriticalSection(&FileNamesEnumDataSect));
    HANDLES(DeleteCriticalSection(&FileNamesEnumSect));
}

BOOL IsFileEnumSourcePanel(int srcUID, int* panel)
{
    CALL_STACK_MESSAGE2("IsFileEnumSourcePanel(%d,)", srcUID);

    BOOL ret = FALSE;
    if (panel != NULL)
        *panel = -1;
    HANDLES(EnterCriticalSection(&FileNamesEnumDataSect));
    int i;
    for (i = 0; i < FileNamesEnumSources.Count; i += 2)
    {
        if ((int)(UINT_PTR)(FileNamesEnumSources[i]) == srcUID)
        {
            if (i + 1 < FileNamesEnumSources.Count &&
                MainWindow != NULL && MainWindow->LeftPanel != NULL && MainWindow->RightPanel != NULL) // just to be extra safe
            {
                HWND hWnd = FileNamesEnumSources[i + 1];
                if (MainWindow->LeftPanel->HWindow == hWnd)
                {
                    ret = TRUE;
                    if (panel != NULL)
                        *panel = PANEL_LEFT;
                }
                if (MainWindow->RightPanel->HWindow == hWnd)
                {
                    ret = TRUE;
                    if (panel != NULL)
                        *panel = PANEL_RIGHT;
                }
            }
            break;
        }
    }
    HANDLES(LeaveCriticalSection(&FileNamesEnumDataSect));
    return ret;
}

BOOL GetFileNameForViewer(CFileNamesEnumRequestType requestType, int srcUID, int* lastFileIndex, const char* lastFileName,
                          BOOL preferSelected, BOOL onlyAssociatedExtensions, char* fileName,
                          BOOL* noMoreFiles, BOOL* srcBusy, CPluginInterfaceAbstract* plugin,
                          BOOL* isFileSelected, BOOL select, BOOL onlyAsk = FALSE)
{
    CALL_STACK_MESSAGE9("GetFileNameForViewer(%d, %d, %d, %s, %d, %d, %s, , , %d)",
                        requestType, srcUID, *lastFileIndex, lastFileName, preferSelected,
                        onlyAssociatedExtensions, fileName, select);
    if (noMoreFiles != NULL)
        *noMoreFiles = FALSE;
    if (srcBusy != NULL)
        *srcBusy = FALSE;
    if (isFileSelected != NULL)
        *isFileSelected = FALSE;
    if (FileNamesEnumDone == NULL)
        return FALSE; // this will probably never happen, but we still handle it (error: "source does not exist")
    if (ViewNextClosing()) // feature 563: the main thread waits until this viewer is closed; it would not answer
    {
        if (srcBusy != NULL)
            *srcBusy = TRUE;
        return FALSE;
    }

    BOOL ret = FALSE;
    BOOL onPluginFS = FALSE; // feature 563
    const int origLastFileIndex = *lastFileIndex;
    HANDLES(EnterCriticalSection(&FileNamesEnumSect));

    HANDLES(EnterCriticalSection(&FileNamesEnumDataSect));
    int reqUID = FileNamesEnumData.RequestUID = NextRequestUID++;
    FileNamesEnumData.RequestType = requestType;
    FileNamesEnumData.SrcUID = srcUID;
    FileNamesEnumData.LastFileIndex = *lastFileIndex;
    lstrcpyn(FileNamesEnumData.LastFileName, lastFileName != NULL ? lastFileName : "", SAL_MAX_PATH_UTF8);
    FileNamesEnumData.PreferSelected = preferSelected;
    FileNamesEnumData.OnlyAssociatedExtensions = onlyAssociatedExtensions;
    FileNamesEnumData.Plugin = plugin;
    FileNamesEnumData.FileName[0] = 0;
    FileNamesEnumData.OnPluginFS = FALSE;
    FileNamesEnumData.TimedOut = FALSE;
    FileNamesEnumData.Found = FALSE;
    FileNamesEnumData.NoMoreFiles = FALSE;
    FileNamesEnumData.SrcBusy = FALSE;
    FileNamesEnumData.IsFileSelected = FALSE;
    FileNamesEnumData.Select = select;
    ResetEvent(FileNamesEnumDone);
    HWND hWnd = NULL;
    int i;
    for (i = 0; i < FileNamesEnumSources.Count; i += 2)
    {
        if ((int)(UINT_PTR)(FileNamesEnumSources[i]) == srcUID)
        {
            if (i + 1 < FileNamesEnumSources.Count)
                hWnd = FileNamesEnumSources[i + 1];
            break;
        }
    }
    HANDLES(LeaveCriticalSection(&FileNamesEnumDataSect));

    if (hWnd != NULL)
    {
        PostMessage(hWnd, WM_USER_ENUMFILENAMES, reqUID, 0);

        DWORD waitRes = WaitForSingleObject(FileNamesEnumDone, FILENAMESENUM_TIMEOUT);
        if (waitRes == WAIT_OBJECT_0) // done
        {
            HANDLES(EnterCriticalSection(&FileNamesEnumDataSect));
            *lastFileIndex = FileNamesEnumData.LastFileIndex;
            if (fileName != NULL)
                lstrcpyn(fileName, FileNamesEnumData.FileName, SAL_MAX_PATH_UTF8);
            if (noMoreFiles != NULL)
                *noMoreFiles = FileNamesEnumData.NoMoreFiles;
            if (srcBusy != NULL)
                *srcBusy = FileNamesEnumData.SrcBusy;
            if (isFileSelected != NULL)
                *isFileSelected = FileNamesEnumData.IsFileSelected;
            ret = FileNamesEnumData.Found;
            onPluginFS = FileNamesEnumData.OnPluginFS;
            HANDLES(LeaveCriticalSection(&FileNamesEnumDataSect));
        }
        else // maybe a timeout
        {
            HANDLES(EnterCriticalSection(&FileNamesEnumDataSect));
            waitRes = WaitForSingleObject(FileNamesEnumDone, 0);
            if (waitRes == WAIT_OBJECT_0) // done (the timeout was a false alarm; the message was delivered, the name lookup just was not finished)
            {
                *lastFileIndex = FileNamesEnumData.LastFileIndex;
                if (fileName != NULL)
                    lstrcpyn(fileName, FileNamesEnumData.FileName, SAL_MAX_PATH_UTF8);
                if (noMoreFiles != NULL)
                    *noMoreFiles = FileNamesEnumData.NoMoreFiles;
                if (srcBusy != NULL)
                    *srcBusy = FileNamesEnumData.SrcBusy;
                if (isFileSelected != NULL)
                    *isFileSelected = FileNamesEnumData.IsFileSelected;
                ret = FileNamesEnumData.Found;
                onPluginFS = FileNamesEnumData.OnPluginFS;
            }
            else // a real timeout (timed out while delivering the message to the source)
            {
                FileNamesEnumData.TimedOut = TRUE;
                if (srcBusy != NULL)
                    *srcBusy = TRUE;
            }
            HANDLES(LeaveCriticalSection(&FileNamesEnumDataSect));
        }
    }

    HANDLES(LeaveCriticalSection(&FileNamesEnumSect));

    // feature 563: 'fileName' is the name in the panel; the file is copied here, where nobody else waits for the answer
    if (ret && onPluginFS && !onlyAsk && fileName != NULL)
    {
        CSalHeapString item;
        if (!item.Copy(fileName) || !ViewNextGetCopy(srcUID, *lastFileIndex, item.Get(), fileName))
        {
            *lastFileIndex = origLastFileIndex; // the viewer keeps its file
            fileName[0] = 0;
            if (srcBusy != NULL)
                *srcBusy = TRUE; // "try it again": there is another file, it only did not come
            ret = FALSE;
        }
    }
    return ret;
}

BOOL GetNextFileNameForViewer(int srcUID, int* lastFileIndex, const char* lastFileName,
                              BOOL preferSelected, BOOL onlyAssociatedExtensions, char* fileName,
                              BOOL* noMoreFiles, BOOL* srcBusy,
                              CPluginInterfaceAbstract* plugin, BOOL onlyAsk)
{
    CALL_STACK_MESSAGE_NONE
    return GetFileNameForViewer(fnertFindNext, srcUID, lastFileIndex, lastFileName, preferSelected,
                                onlyAssociatedExtensions, fileName, noMoreFiles,
                                srcBusy, plugin, NULL, FALSE, onlyAsk);
}

BOOL GetPreviousFileNameForViewer(int srcUID, int* lastFileIndex, const char* lastFileName,
                                  BOOL preferSelected, BOOL onlyAssociatedExtensions,
                                  char* fileName, BOOL* noMoreFiles, BOOL* srcBusy,
                                  CPluginInterfaceAbstract* plugin, BOOL onlyAsk)
{
    CALL_STACK_MESSAGE_NONE
    return GetFileNameForViewer(fnertFindPrevious, srcUID, lastFileIndex, lastFileName, preferSelected,
                                onlyAssociatedExtensions, fileName, noMoreFiles,
                                srcBusy, plugin, NULL, FALSE, onlyAsk);
}

BOOL IsFileNameForViewerSelected(int srcUID, int lastFileIndex, const char* lastFileName,
                                 BOOL* isFileSelected, BOOL* srcBusy)
{
    CALL_STACK_MESSAGE_NONE
    return GetFileNameForViewer(fnertIsSelected, srcUID, &lastFileIndex, lastFileName, FALSE,
                                FALSE, NULL, NULL, srcBusy, NULL, isFileSelected, FALSE);
}

BOOL SetSelectionOnFileNameForViewer(int srcUID, int lastFileIndex, const char* lastFileName,
                                     BOOL select, BOOL* srcBusy)
{
    CALL_STACK_MESSAGE_NONE
    return GetFileNameForViewer(fnertSetSelection, srcUID, &lastFileIndex, lastFileName, FALSE,
                                FALSE, NULL, NULL, srcBusy, NULL, NULL, select);
}

void EnumFileNamesChangeSourceUID(HWND hWnd, int* srcUID)
{
    CALL_STACK_MESSAGE1("EnumFileNamesChangeSourceUID()");
    HANDLES(EnterCriticalSection(&FileNamesEnumDataSect));
    *srcUID = NextSourceUID++;
    int i;
    for (i = 1; i < FileNamesEnumSources.Count; i += 2)
    {
        if (FileNamesEnumSources[i] == hWnd)
        {
            FileNamesEnumSources[i - 1] = (HWND)(UINT_PTR)*srcUID;
            break;
        }
    }
    if (i >= FileNamesEnumSources.Count)
        TRACE_E("Incorrect call to EnumFileNamesChangeSourceUID(): hWnd is not in array of sources!");
    HANDLES(LeaveCriticalSection(&FileNamesEnumDataSect));
}

void EnumFileNamesAddSourceUID(HWND hWnd, int* srcUID)
{
    CALL_STACK_MESSAGE1("EnumFileNamesAddSourceUID()");
    HANDLES(EnterCriticalSection(&FileNamesEnumDataSect));
    *srcUID = NextSourceUID++;
    FileNamesEnumSources.Add((HWND)(UINT_PTR)(*srcUID));
    if (FileNamesEnumSources.IsGood())
    {
        FileNamesEnumSources.Add(hWnd);
        if (!FileNamesEnumSources.IsGood())
        {
            FileNamesEnumSources.ResetState();
            FileNamesEnumSources.Delete(FileNamesEnumSources.Count - 1);
            if (!FileNamesEnumSources.IsGood())
                FileNamesEnumSources.ResetState();
        }
    }
    else
        FileNamesEnumSources.ResetState();
    HANDLES(LeaveCriticalSection(&FileNamesEnumDataSect));
}

void EnumFileNamesRemoveSourceUID(HWND hWnd)
{
    CALL_STACK_MESSAGE1("EnumFileNamesRemoveSourceUID()");
    HANDLES(EnterCriticalSection(&FileNamesEnumDataSect));
    int i;
    for (i = 1; i < FileNamesEnumSources.Count; i += 2)
    {
        if (FileNamesEnumSources[i] == hWnd)
        {
            FileNamesEnumSources.Delete(i);
            if (!FileNamesEnumSources.IsGood())
                FileNamesEnumSources.ResetState();
            FileNamesEnumSources.Delete(i - 1);
            if (!FileNamesEnumSources.IsGood())
                FileNamesEnumSources.ResetState();
            break;
        }
    }
    HANDLES(LeaveCriticalSection(&FileNamesEnumDataSect));
}

void AddValueToStdHistoryValues(char** historyArr, int historyItemsCount,
                                const char* value, BOOL caseSensitiveValue)
{
    CALL_STACK_MESSAGE1("AddValueToStdHistoryValues()");
    if (historyItemsCount <= 0 || historyArr == NULL || value == NULL)
    {
        TRACE_E("AddValueToStdHistoryValues(): Incorrect parameters!");
        return;
    }
    int from = -1;
    int i;
    for (i = 0; i < historyItemsCount; i++)
    {
        if (historyArr[i] != NULL &&
            (!caseSensitiveValue && StrICmp(historyArr[i], value) == 0 ||
             caseSensitiveValue && strcmp(historyArr[i], value) == 0))
        {
            from = i;
            break;
        }
    }
    if (from == -1 || from > 0)
    {
        if (from == -1)
            from = historyItemsCount - 1;
        char* text = (char*)malloc(strlen(value) + 1);
        if (text != NULL)
        {
            free(historyArr[from]);
            for (i = from - 1; i >= 0; i--)
                historyArr[i + 1] = historyArr[i];
            historyArr[0] = text;
            strcpy(historyArr[0], value);
        }
    }
}

void LoadComboFromStdHistoryValues(HWND combo, char** historyArr, int historyItemsCount)
{
    CALL_STACK_MESSAGE1("LoadComboFromStdHistoryValues()");
    SendMessage(combo, CB_RESETCONTENT, 0, 0);
    int i;
    for (i = 0; i < historyItemsCount; i++)
        if (historyArr[i] != NULL && strlen(historyArr[i]) > 0)
            SalComboAddStringU8(combo, historyArr[i]); // entries carry UTF-8 (feature 005)
}

BOOL IsPathOnVolumeSupADS(const char* path, BOOL* isFAT32)
{
    CALL_STACK_MESSAGE1("IsPathOnVolumeSupADS()");
    DWORD fileSystemFlags;
    char fileSystemNameBuffer[100];
    if (isFAT32 != NULL)
        *isFAT32 = FALSE;
    if (!MyGetVolumeInformation(path, NULL, NULL, NULL, NULL, 0, NULL, NULL, &fileSystemFlags, fileSystemNameBuffer, 100))
    {
        TRACE_E("MyGetVolumeInformation failed for: " << path);
        return TRUE; // we would rather assume the filesystem supports ADS; if not, something will fail later
    }
    if (isFAT32 != NULL)
        *isFAT32 = StrICmp(fileSystemNameBuffer, "FAT32") == 0;
    return (fileSystemFlags & FILE_NAMED_STREAMS) != 0 && StrICmp(fileSystemNameBuffer, "FAT") != 0 || // flag for ADS support (+ not a FAT volume — incorrectly reports ADS support on Windows DFS server) or
           StrICmp(fileSystemNameBuffer, "NTFS") == 0 && fileSystemFlags == 0x1F;                      // NTFS from NT 4.0
}

//******************************************************************************
//
// PrintDiskSize
//

BOOL CopyTextOrRefuse(char* buf, int bufSize, const char* text)
{
    if (buf == NULL || bufSize <= 0)
        return FALSE;
    size_t len = text != NULL ? strlen(text) : 0;
    if (text == NULL || len >= (size_t)bufSize)
    {
        buf[0] = 0;
        return FALSE;
    }
    memcpy(buf, text, len + 1);
    return TRUE;
}

#define DISKSIZE_TEMPLATE_SIZE 1500

// feature 527: 'whole' = the template is not limited to 200 bytes; 'buf' then has DISKSIZE_TEMPLATE_SIZE + 500 bytes
static char* PrintDiskSizeAux(char* buf, const CQuadWord& size2, int mode, BOOL u8, BOOL whole)
{
    CALL_STACK_MESSAGE3("PrintDiskSize(, %g, %d)", size2.GetDouble(), mode);
    CQuadWord size(size2);

    // feature 067: with 'u8' the localized texts load as UTF-8, so they compose
    // with the UTF-8 number (feature 041 separator) into one valid UTF-8 string
    char* (*loadStr)(int, HINSTANCE) = u8 ? LoadStrU8 : LoadStrCodePage;

    buf[0] = 0;
    if (mode == 1 || mode == 2)
    {
        char expanded[DISKSIZE_TEMPLATE_SIZE];
        ExpandPluralString(expanded, whole ? _countof(expanded) : 200, HLanguage != NULL ? loadStr(IDS_PLURAL_X_BYTES, NULL) : "{!}%s byte{s|0||1|s}", 1, &size);
        char num[50];
        sprintf(buf, expanded, NumberToStr(num, size));
    }
    switch (mode)
    {
    case 0: //mode==0 "1.23 MB"
    case 1: //mode==1 "1 230 000 bytes, 1.23 MB"
    case 4: //mode==4; always at least 3 significant digits, e.g. "2.00 MB"
    {
        int i = 0;
        while (size > CQuadWord(0xFFFFFFFF, 0)) // first reduce it so it can be conveniently converted to double
        {
            size /= CQuadWord(1024, 0); // integer division! (shifting would work too, but...)
            i++;
        }

        double sizeDouble = size.GetDouble(); // perform the rest of the calculation in double because we need decimal places
        for (; i < 6; i++)
        {
            if (sizeDouble >= 1023.5)
                sizeDouble /= 1024; // division in double!
            else
                break;
        }
        const char* s = NULL;
        switch (i)
        {
        case 0:
        {
            if (mode == 0 || mode == 4)
                s = HLanguage != NULL ? loadStr(IDS_SIZE_B, NULL) : "B";
            break;
        }

        case 1:
            s = HLanguage != NULL ? loadStr(IDS_SIZE_KB, NULL) : "KB";
            break;
        case 2:
            s = HLanguage != NULL ? loadStr(IDS_SIZE_MB, NULL) : "MB";
            break;
        case 3:
            s = HLanguage != NULL ? loadStr(IDS_SIZE_GB, NULL) : "GB";
            break;
        case 4:
            s = HLanguage != NULL ? loadStr(IDS_SIZE_TB, NULL) : "TB";
            break;
        case 5:
            s = HLanguage != NULL ? loadStr(IDS_SIZE_PB, NULL) : "PB";
            break;
        case 6:
            s = HLanguage != NULL ? loadStr(IDS_SIZE_EB, NULL) : "EB";
            break;
        }

        if (s != NULL)
        {
            if (sizeDouble > 0.01)
                sizeDouble += 1E-7; // we only use the first three digits; this removes 0.9999999 rounding glitches
            else
                sizeDouble = 0;
            char n[30];
            if (sizeDouble >= 999.5 && sizeDouble < 1000)
                sizeDouble = 1000; // the "rounding" will not happen automatically
            if (sizeDouble >= 1000)
                sprintf(n, "%.4g", sizeDouble);
            else
            {
                sprintf(n, "%.3g", sizeDouble);
                if (mode == 4)
                {
                    char* t = n + 1;
                    if (*t == 0)
                        strcpy(t, ".00"); // "2" -> "2.00"
                    else
                    {
                        if (*t == '.') // "2."
                        {
                            t += 2;
                            if (*t == 0)
                                strcpy(t, "0"); // "2.2" -> "2.20"
                        }
                        else
                        {
                            if (*++t == 0)
                                strcpy(t, ".0"); // "22" -> "22.0"
                        }
                    }
                }
            }
            PointToLocalDecimalSeparator(n, _countof(n));
            sprintf(buf + strlen(buf), "%s%s %s%s", (mode == 1) ? " (" : "", n, s, (mode == 1) ? ")" : "");
        }
        break;
    }

    case 3: //mode==3 (always in whole KB)
    {
        size += CQuadWord(1023, 0);
        size /= CQuadWord(1024, 0); // integer division! (it could also be done by bit-shifting, but...)
        NumberToStr(buf, size);
        strcat(buf, " ");
        strcat(buf, HLanguage != NULL ? loadStr(IDS_SIZE_KB, NULL) : "KB");
        break;
    }
    }
    return buf;
}

char* PrintDiskSize(char* buf, const CQuadWord& size, int mode, BOOL u8)
{
    return PrintDiskSizeAux(buf, size, mode, u8, FALSE);
}

BOOL PrintDiskSizeU8(char* buf, int bufSize, const CQuadWord& size, int mode)
{
    if (mode < 0 || mode > 4)
    {
        TRACE_E("PrintDiskSizeU8: unknown mode: " << mode);
        CopyTextOrRefuse(buf, bufSize, NULL);
        return FALSE;
    }
    char text[DISKSIZE_TEMPLATE_SIZE + 500];
    return CopyTextOrRefuse(buf, bufSize, PrintDiskSizeAux(text, size, mode, TRUE, TRUE));
}

//******************************************************************************
//
// PrintTimeLeft
//

char* PrintTimeLeft(char* buf, CQuadWord const& secs)
{
    CALL_STACK_MESSAGE1("PrintTimeLeft(,)");
    //  sprintf(buf, "%u:%02u:%02u", (int)(secs / CQuadWord(3600, 0)).Value,
    //          (int)((secs / CQuadWord(60, 0)) % CQuadWord(60, 0)).Value,
    //          (int)(secs % CQuadWord(60, 0)).Value);

    int s = (int)(secs % CQuadWord(60, 0)).Value;
    int m = (int)((secs / CQuadWord(60, 0)) % CQuadWord(60, 0)).Value;
    int h = (int)(secs / CQuadWord(3600, 0)).Value;
    int off = 0;
    if (h > 0)
    {
        int res = _snprintf_s(buf, 100, _TRUNCATE, ProgDlgHoursStr, h);
        if (res > 0)
            off += res;
    }
    if (m > 0)
    {
        if (off > 0 && off < 99)
            buf[off++] = ' ';
        int res = _snprintf_s(buf + off, 100 - off, _TRUNCATE, ProgDlgMinutesStr, m);
        if (res > 0)
            off += res;
    }
    if (s > 0 || off == 0)
    {
        if (off > 0 && off < 99)
            buf[off++] = ' ';
        int res = _snprintf_s(buf + off, 100 - off, _TRUNCATE, ProgDlgSecsStr, s);
        if (res > 0)
            off += res;
    }
    return buf;
}

BOOL PrintTimeLeftU8(char* buf, int bufSize, const CQuadWord& secs)
{
    int s = (int)(secs % CQuadWord(60, 0)).Value;
    int m = (int)((secs / CQuadWord(60, 0)) % CQuadWord(60, 0)).Value;
    int h = (int)(secs / CQuadWord(3600, 0)).Value;
    char text[1000]; // the parts are never cut: a part that does not fit refuses the whole text
    int off = 0;
    text[0] = 0;
    for (int i = 0; i < 3; i++)
    {
        int value = i == 0 ? h : i == 1 ? m : s;
        if (value <= 0 && (i < 2 || off > 0))
            continue;
        const char* format = HLanguage != NULL ? LoadStrU8(i == 0 ? IDS_PROGDLGHOURS : i == 1 ? IDS_PROGDLGMINUTES
                                                                                             : IDS_PROGDLGSECS)
                                               : (i == 0 ? "%d hr" : i == 1 ? "%d min" : "%d sec");
        int res = -1;
        if (off + 1 < _countof(text))
        {
            if (off > 0)
                text[off++] = ' ';
            res = _snprintf_s(text + off, _countof(text) - off, _TRUNCATE, format, value);
        }
        if (res < 0)
        {
            CopyTextOrRefuse(buf, bufSize, NULL);
            return FALSE;
        }
        off += res;
    }
    return CopyTextOrRefuse(buf, bufSize, text);
}

//
// ****************************************************************************
// CNames
//

CNames::CNames()
    : Dirs(10, 50), Files(10, 300)
{
    CaseSensitive = FALSE;
    NeedSort = TRUE;
}

CNames::~CNames()
{
    Clear();
}

void CNames::SetCaseSensitive(BOOL caseSensitive)
{
    if (CaseSensitive != caseSensitive)
    {
        CaseSensitive = caseSensitive;
        if (Dirs.Count > 1 || Files.Count > 1)
            NeedSort = TRUE;
    }
}

void SortNames(char* files[], int left, int right)
{

LABEL_SortNames:

    int i = left, j = right;
    char* pivot = files[(i + j) / 2];

    do
    {
        // feature 092: the file system's identity rule; FindNameInArray, CDirectorySizes::GetIndex
        // and ContainsString search lists sorted here and must use the same comparison
        while (SalNameCompareOrdinalCI(files[i], -1, pivot, -1) < 0 && i < right)
            i++;
        while (SalNameCompareOrdinalCI(pivot, -1, files[j], -1) < 0 && j > left)
            j--;

        if (i <= j)
        {
            char* swap = files[i];
            files[i] = files[j];
            files[j] = swap;
            i++;
            j--;
        }
    } while (i <= j);

    // we replaced the following "nice" code with one that saves stack space significantly (max. log(N) recursion depth)
    //  if (left < j) SortNames(files, left, j);
    //  if (i < right) SortNames(files, i, right);

    if (left < j)
    {
        if (i < right)
        {
            if (j - left < right - i) // we need to sort both "halves", so send the smaller one into recursion and process the other via "goto"
            {
                SortNames(files, left, j);
                left = i;
                goto LABEL_SortNames;
            }
            else
            {
                SortNames(files, i, right);
                right = j;
                goto LABEL_SortNames;
            }
        }
        else
        {
            right = j;
            goto LABEL_SortNames;
        }
    }
    else
    {
        if (i < right)
        {
            left = i;
            goto LABEL_SortNames;
        }
    }
}

void SortNamesCaseSensitive(char* files[], int left, int right)
{

LABEL_SortNamesCaseSensitive:

    int i = left, j = right;
    char* pivot = files[(i + j) / 2];

    do
    {
        while (strcmp(files[i], pivot) < 0 && i < right)
            i++;
        while (strcmp(pivot, files[j]) < 0 && j > left)
            j--;

        if (i <= j)
        {
            char* swap = files[i];
            files[i] = files[j];
            files[j] = swap;
            i++;
            j--;
        }
    } while (i <= j);

    // we replaced the following "nice" code with one that saves stack space significantly (max. log(N) recursion depth)
    //  if (left < j) SortNamesCaseSensitive(files, left, j);
    //  if (i < right) SortNamesCaseSensitive(files, i, right);

    if (left < j)
    {
        if (i < right)
        {
            if (j - left < right - i) // we need to sort both "halves", so send the smaller one into recursion and process the other via "goto"
            {
                SortNamesCaseSensitive(files, left, j);
                left = i;
                goto LABEL_SortNamesCaseSensitive;
            }
            else
            {
                SortNamesCaseSensitive(files, i, right);
                right = j;
                goto LABEL_SortNamesCaseSensitive;
            }
        }
        else
        {
            right = j;
            goto LABEL_SortNamesCaseSensitive;
        }
    }
    else
    {
        if (i < right)
        {
            left = i;
            goto LABEL_SortNamesCaseSensitive;
        }
    }
}

BOOL FindNameInArray(TDirectArray<char*>* items, const char* name, BOOL caseSensitive, int* foundOnIndex)
{
    int l = 0, r = items->Count - 1, m;
    while (1)
    {
        m = (l + r) / 2;
        int res = caseSensitive ? strcmp(items->At(m), name)
                                : SalNameCompareOrdinalCI(items->At(m), -1, name, -1); // as SortNames
        if (res == 0)
        {
            if (foundOnIndex != NULL)
                *foundOnIndex = m;
            return TRUE; // found
        }
        else
        {
            if (res > 0)
            {
                if (l == r || l > m - 1)
                    return FALSE; // not found
                r = m - 1;
            }
            else
            {
                if (l == r)
                    return FALSE; // not found
                l = m + 1;
            }
        }
    }
}

void CNames::Sort()
{
    if (!NeedSort) // not necessary; we are already sorted
        return;

    if (Dirs.Count > 1)
    {
        if (CaseSensitive)
            SortNamesCaseSensitive(Dirs.GetData(), 0, Dirs.Count - 1);
        else
            SortNames(Dirs.GetData(), 0, Dirs.Count - 1);
    }

    if (Files.Count > 1)
    {
        if (CaseSensitive)
            SortNamesCaseSensitive(Files.GetData(), 0, Files.Count - 1);
        else
            SortNames(Files.GetData(), 0, Files.Count - 1);
    }

    NeedSort = FALSE;
}

void CNames::Clear()
{
    int i;
    for (i = 0; i < Dirs.Count; i++)
        free(Dirs[i]);
    Dirs.DestroyMembers();
    for (i = 0; i < Files.Count; i++)
        free(Files[i]);
    Files.DestroyMembers();
}

BOOL CNames::Add(BOOL nameIsDir, const char* name)
{
    char* dup = DupStr(name);
    if (dup == NULL)
    {
        TRACE_E(LOW_MEMORY);
        return FALSE;
    }

    TDirectArray<char*>* items = nameIsDir ? &Dirs : &Files;

    items->Add(dup);
    if (!items->IsGood())
    {
        items->ResetState();
        return FALSE;
    }

    NeedSort = TRUE;

    return TRUE;
}

BOOL CNames::Contains(BOOL nameIsDir, const char* name, int* foundOnIndex)
{
    TDirectArray<char*>* items;
    if (foundOnIndex != NULL)
        *foundOnIndex = -1;
    if (nameIsDir)
    {
        if (Dirs.Count == 0)
            return FALSE;
        items = &Dirs;
    }
    else
    {
        if (Files.Count == 0)
            return FALSE;
        items = &Files;
    }

    if (NeedSort)
    {
        TRACE_E("CNames::Contains is called on unsorted data. Calling Sort() now.");
        Sort();
    }

    return FindNameInArray(items, name, CaseSensitive, foundOnIndex);
}

BOOL CNames::LoadFromClipboard(HWND hWindow)
{
    CALL_STACK_MESSAGE1("CNamesFromClipboard::LoadFromClipboard()");

    Clear();

    if (OpenClipboard(hWindow))
    {
        const char* text = NULL;
        BOOL textIsAlloc = FALSE;
        HANDLE handle = GetClipboardData(CF_UNICODETEXT);
        if (handle != NULL)
        {
            const WCHAR* textW = (const WCHAR*)HANDLES(GlobalLock(handle));
            if (textW != NULL)
            {
                SIZE_T size = GlobalSize(handle); // size in bytes
                if (size == 0)
                    TRACE_E("CNames::LoadFromClipboard(): unexpected situation: size == 0!");

                // for example Miranda appends additional Unicode data after the text, so we
                // prefer to find the end of the null-terminated string ourselves, but without exceeding
                // the end of the allocated memory block
                const WCHAR* s = textW;
                const WCHAR* end = textW + size / sizeof(WCHAR);
                while (s < end && *s != 0)
                    s++;
                size = s - textW; // ted uz ve WCHARech

                text = ConvertAllocU2A(textW, (int)size);
                if (text != NULL)
                    textIsAlloc = TRUE;
                else
                    TRACE_E("CNames::LoadFromClipboard(): unable to convert unicode from clipboard to ANSI.");
                HANDLES(GlobalUnlock(handle));
            }
        }
        if (text == NULL) // probably not Unicode, try ANSI (when Unicode is present, ANSI is usually broken — without diacritics)
        {
            handle = GetClipboardData(CF_TEXT);
            if (handle != NULL)
                text = (const char*)HANDLES(GlobalLock(handle));
        }

        if (text != NULL)
        {
            const char* textEnd;
            if (textIsAlloc)
                textEnd = text + strlen(text);
            else
            {
                SIZE_T size = GlobalSize(handle);
                if (size == 0)
                    TRACE_E("CNames::LoadFromClipboard(): unexpected situation: size == 0!");

                // for example Miranda appends additional Unicode data after the text, so we
                // prefer to find the end of the null-terminated string ourselves, but without exceeding
                // the end of the allocated memory block
                textEnd = text + size;
                const char* s = text;
                while (s < textEnd && *s != 0)
                    s++;
                textEnd = s;
            }

            // search from the left for CR | LF | CRLF or the end of memory
            // add the found file and directory names to the array
            CSalHeapString name; // feature 525: a path of any length (one of 519 or more bytes was skipped)
            const char* s = text;
            const char* begin = s;
            while (s <= textEnd)
            {
                // watch out! 's' and 'begin' will point past valid memory at the end => DO NOT READ
                if (s >= textEnd || *s == '\r' || *s == '\n' || *s == 0)
                {
                    if (s - begin > 0)
                    {
                        if (name.Printf("%.*s", (int)(s - begin), begin))
                        {
                            char* nameBeg = name.Get();
                            // trim the backslash at the end of the path
                            char* end = nameBeg + (s - begin) - 1;
                            if (*end == '\\')
                            {
                                *end = 0;
                                end--;
                            }
                            // trim garbage at the end of the path
                            while (end > nameBeg && *end <= ' ')
                            {
                                *end = 0;
                                end--;
                            }
                            if (end < nameBeg)
                                end = nameBeg; // only a backslash: an empty name (feature 525: read before the buffer)
                            // trim full paths
                            while (end > nameBeg && *end != '\\')
                                end--;
                            if (*end == '\\')
                                end++;

                            // trim garbage at the beginning of the path
                            while (*end != 0 && *end <= ' ')
                                end++;

                            if (*end != 0)
                            {
                                if (!Add(FALSE, end))
                                    break;
                            }
                        }
                        else
                            TRACE_E(LOW_MEMORY);
                    }
                    begin = s + 1; // we are at the terminator, move the start past it
                }
                s++;
            }

            if (textIsAlloc)
                free((void*)text); // we use an allocated ANSI copy of the Unicode clipboard text
            else
                HANDLES(GlobalUnlock(handle)); // we use the text directly from the clipboard (it is locked)
        }
        CloseClipboard();
    }
    else
        TRACE_E("CNames::LoadFromClipboard(): OpenClipboard() has failed!");

    return TRUE;
}

//******************************************************************************
//
// CDirectorySizes
//

CDirectorySizes::CDirectorySizes(const char* path, BOOL caseSensitive)
    : Names(20, 50)
{
    Path = DupStr(path);
    if (Path == NULL)
        TRACE_E(LOW_MEMORY); // IsGood returns FALSE
    CaseSensitive = caseSensitive;
    NeedSort = FALSE;
}

CDirectorySizes::~CDirectorySizes()
{
    Clean();

    if (Path != NULL)
    {
        free(Path);
        Path = NULL;
    }
}

void CDirectorySizes::Clean()
{
    int i;
    for (i = 0; i < Names.Count; i++)
        free(Names[i]);
    Names.DestroyMembers();
}

BOOL CDirectorySizes::Add(const char* name, const CQuadWord* size)
{
    int nameLen = (int)strlen(name);
    char* item = (char*)malloc(nameLen + 1 + sizeof(CQuadWord));
    if (item == NULL)
    {
        TRACE_E(LOW_MEMORY);
        return FALSE;
    }

    memcpy(item, name, nameLen + 1);
    CQuadWord* itemSize = (CQuadWord*)(item + nameLen + 1);
    *itemSize = *size;

    Names.Add(item);
    if (!Names.IsGood())
    {
        TRACE_E(LOW_MEMORY);
        Names.ResetState();
        return FALSE;
    }

    NeedSort = TRUE;

    return TRUE;
}

const CQuadWord*
CDirectorySizes::GetSize(const char* name)
{
    int index = GetIndex(name);
    if (index == -1)
        return NULL;
    else
    {
        const char* item = Names[index];
        CQuadWord* itemSize = (CQuadWord*)(item + strlen(item) + 1);
        return itemSize;
    }
}

void CDirectorySizes::Sort()
{
    if (!NeedSort) // not necessary; we are already sorted
        return;

    SortNames(Names.GetData(), 0, Names.Count - 1);

    NeedSort = FALSE;
}

int CDirectorySizes::GetIndex(const char* name)
{
    if (Names.Count == 0)
        return -1;

    if (NeedSort)
    {
        TRACE_E("CDirectorySizes::GetIndex is called on unsorted data. Calling Sort() now.");
        Sort();
    }

    int l = 0, r = Names.Count - 1, m;
    while (1)
    {
        m = (l + r) / 2;
        int res = CaseSensitive ? strcmp(Names[m], name)
                                : SalNameCompareOrdinalCI(Names[m], -1, name, -1); // as SortNames
        if (res == 0)
            return m; // found
        else
        {
            if (res > 0)
            {
                if (l == r || l > m - 1)
                    return -1; // not found
                r = m - 1;
            }
            else
            {
                if (l == r)
                    return -1; // not found
                l = m + 1;
            }
        }
    }
}

//******************************************************************************
//
// CDirectorySizesHolder
//

CDirectorySizesHolder::CDirectorySizesHolder()
{
    int i;
    for (i = 0; i < DIRECOTRY_SIZES_COUNT; i++)
        Items[i] = NULL;
    ItemsCount = 0;
}

CDirectorySizesHolder::~CDirectorySizesHolder()
{
    Clean();
}

void CDirectorySizesHolder::Clean()
{
    int i;
    for (i = 0; i < DIRECOTRY_SIZES_COUNT; i++)
    {
        if (Items[i] != NULL)
        {
            delete Items[i];
            Items[i] = NULL;
        }
    }
    ItemsCount = 0;
}

CDirectorySizes*
CDirectorySizesHolder::Add(const char* path)
{
    // try to locate the requested path
    int index = GetIndex(path);
    if (index != -1)
        return Items[index];

    // the path does not exist; allocate it
    CDirectorySizes* item = new CDirectorySizes(path, FALSE);
    if (item == NULL)
    {
        TRACE_E(LOW_MEMORY);
        return FALSE;
    }

    if (!item->IsGood())
    {
        delete item;
        return FALSE;
    }

    if (ItemsCount >= DIRECOTRY_SIZES_COUNT)
    {
        // the array is full
        // drop the item at index zero
        delete Items[0];
        // a pole setrepeme
        memmove(Items, Items + 1, sizeof(void*) * (DIRECOTRY_SIZES_COUNT - 1));
        // append the item at the end
        Items[ItemsCount] = item;
    }
    else
    {
        // append the item at the end
        Items[ItemsCount] = item;
        ItemsCount++;
    }

    return item;
}

CDirectorySizes*
CDirectorySizesHolder::Get(const char* path)
{
    int index = GetIndex(path);
    if (index != -1)
        return Items[index];
    else
        return NULL;
}

int CDirectorySizesHolder::GetIndex(const char* path)
{
    int i;
    for (i = 0; i < ItemsCount; i++)
    {
        if (stricmp(Items[i]->Path, path) == 0)
            return i;
    }
    return -1;
}

BOOL CDirectorySizesHolder::Store(CFilesWindow* panel)
{
    CDirectorySizes* item = Add(panel->GetPath());
    if (item == NULL)
        return FALSE;

    // discard the previous directories and sizes
    item->Clean();

    // add directories for which the size is known
    int first = 0;
    if (panel->Dirs->Count > 0 && strcmp(panel->Dirs->At(0).Name, "..") == 0)
        first = 1;
    int i;
    for (i = first; i < panel->Dirs->Count; i++)
    {
        CFileData* dir = &panel->Dirs->At(i);
        if (dir->SizeValid == 1)
        {
            if (!item->Add(dir->Name, &dir->Size))
                return FALSE;
        }
    }

    return TRUE;
}

void CDirectorySizesHolder::Restore(CFilesWindow* panel)
{
    int index = GetIndex(panel->GetPath());
    if (index == -1)
        return;

    CDirectorySizes* item = Items[index];

    int first = 0;
    if (panel->Dirs->Count > 0 && strcmp(panel->Dirs->At(0).Name, "..") == 0)
        first = 1;
    int i;
    for (i = first; i < panel->Dirs->Count; i++)
    {
        CFileData* dir = &panel->Dirs->At(i);
        if (dir->SizeValid == 0)
        {
            const CQuadWord* size = item->GetSize(dir->Name);
            if (size != NULL)
            {
                dir->SizeValid = 1;
                dir->Size = *size;
            }
        }
    }
}

//******************************************************************************
//
// CProgressDlgArray
//

CProgressDlgArray::CProgressDlgArray() : Dlgs(5, 10)
{
    HANDLES(InitializeCriticalSection(&Monitor));
}

CProgressDlgArray::~CProgressDlgArray()
{
    if (Dlgs.Count > 0)
        TRACE_E("Unexpected situation in CProgressDlgArray::~CProgressDlgArray(): some dialog with disk operation still exists!");
    HANDLES(DeleteCriticalSection(&Monitor));
}

CProgressDlgArrItem*
CProgressDlgArray::PrepareNewDlg()
{
    CALL_STACK_MESSAGE1("CProgressDlgArray::PrepareNewDlg()");

    HANDLES(EnterCriticalSection(&Monitor));
    CProgressDlgArrItem* ret = new CProgressDlgArrItem;
    if (ret != NULL)
    {
        Dlgs.Add(ret);
        if (!Dlgs.IsGood())
        {
            Dlgs.ResetState();
            delete ret;
            ret = NULL;
        }
    }
    else
        TRACE_E(LOW_MEMORY);
    HANDLES(LeaveCriticalSection(&Monitor));
    return ret;
}

void CProgressDlgArray::SetDlgData(CProgressDlgArrItem* dlg, HANDLE dlgThread, HWND dlgWindow)
{
    CALL_STACK_MESSAGE1("CProgressDlgArray::SetDlgData()");

    HANDLES(EnterCriticalSection(&Monitor));
    if (dlgThread != NULL)
        dlg->DlgThread = dlgThread;
    if (dlgWindow != NULL)
        dlg->DlgWindow = dlgWindow;
    HANDLES(LeaveCriticalSection(&Monitor));
}

void CProgressDlgArray::RemoveDlg(CProgressDlgArrItem* dlg)
{
    CALL_STACK_MESSAGE1("CProgressDlgArray::RemoveDlg()");

    HANDLES(EnterCriticalSection(&Monitor));
    int i;
    for (i = Dlgs.Count - 1; i >= 0; i--)
    {
        if (Dlgs[i] == dlg)
        {
            Dlgs.Delete(i);
            if (!Dlgs.IsGood())
                Dlgs.ResetState();
            break;
        }
    }
    if (i < 0)
        TRACE_E("CProgressDlgArray::RemoveDlg(): specified dialog was not found!");
    HANDLES(LeaveCriticalSection(&Monitor));
}

int CProgressDlgArray::RemoveFinishedDlgs()
{
    CALL_STACK_MESSAGE1("CProgressDlgArray::RemoveFinishedDlgs()");

    HANDLES(EnterCriticalSection(&Monitor));
    int i;
    for (i = Dlgs.Count - 1; i >= 0; i--)
    {
        CProgressDlgArrItem* dlg = Dlgs[i];
        DWORD code;
        if (dlg->DlgThread != NULL &&
            (!GetExitCodeThread(dlg->DlgThread, &code) || code != STILL_ACTIVE))
        { // found a finished thread, remove it from the array
            HANDLES(CloseHandle(dlg->DlgThread));
            Dlgs.Delete(i);
            if (!Dlgs.IsGood())
                Dlgs.ResetState();
        }
    }
    int count = Dlgs.Count;
    HANDLES(LeaveCriticalSection(&Monitor));
    return count;
}

void CProgressDlgArray::ClearDlgWindow(HWND hdlg)
{
    CALL_STACK_MESSAGE1("CProgressDlgArray::ClearDlgWindow()");

    HANDLES(EnterCriticalSection(&Monitor));
    if (hdlg != NULL)
    {
        int i;
        for (i = Dlgs.Count - 1; i >= 0; i--)
        {
            CProgressDlgArrItem* dlg = Dlgs[i];
            if (dlg->DlgWindow == hdlg)
            {
                dlg->DlgWindow = NULL;
                break;
            }
        }
        if (i < 0)
            TRACE_E("CProgressDlgArray::ClearDlgWindow(): specified dialog was not found!");
    }
    HANDLES(LeaveCriticalSection(&Monitor));
}

HWND CProgressDlgArray::GetNextOpenedDlg(int* index)
{
    CALL_STACK_MESSAGE1("CProgressDlgArray::GetNextOpenedDlg()");

    HANDLES(EnterCriticalSection(&Monitor));
    HWND ret = NULL;
    if (index != NULL)
    {
        if (*index >= Dlgs.Count)
            *index = 0;
        int attempts = 0;
        while (*index < Dlgs.Count)
        {
            ret = Dlgs[*index]->DlgWindow;
            if (ret != NULL)
            {
                (*index)++;
                break; // found an open dialog, return it
            }
            else // we encountered a closed dialog; we have to skip it
            {
                if (++attempts >= Dlgs.Count)
                    break; // all dialogs in the array are closed
                (*index)++;
                if (*index >= Dlgs.Count)
                    *index = 0;
            }
        }
    }
    HANDLES(LeaveCriticalSection(&Monitor));
    return ret;
}

void CProgressDlgArray::PostCancelToAllDlgs()
{
    CALL_STACK_MESSAGE1("CProgressDlgArray::PostCancelToAllDlgs()");

    HANDLES(EnterCriticalSection(&Monitor));
    int i;
    for (i = Dlgs.Count - 1; i >= 0; i--)
    {
        CProgressDlgArrItem* dlg = Dlgs[i];
        if (dlg->DlgWindow != NULL)
            PostMessage(dlg->DlgWindow, WM_USER_CANCELPROGRDLG, 0, 0);
    }
    HANDLES(LeaveCriticalSection(&Monitor));
}

void CProgressDlgArray::PostIconChange()
{
    CALL_STACK_MESSAGE1("CProgressDlgArray::PostIconChange()");

    HANDLES(EnterCriticalSection(&Monitor));
    int i;
    for (i = Dlgs.Count - 1; i >= 0; i--)
    {
        CProgressDlgArrItem* dlg = Dlgs[i];
        if (dlg->DlgWindow != NULL)
            PostMessage(dlg->DlgWindow, WM_USER_PROGRDLG_UPDATEICON, 0, 0);
    }
    HANDLES(LeaveCriticalSection(&Monitor));
}

//****************************************************************************
//
// CShellExecuteWnd
//

CShellExecuteWnd::CShellExecuteWnd()
    : CWindow(ooStatic)
{
    CanClose = FALSE;
}

CShellExecuteWnd::~CShellExecuteWnd()
{
    CanClose = TRUE;
    if (HWindow != NULL)
        DestroyWindow(HWindow);
}

HWND CShellExecuteWnd::Create(HWND hParent, const char* format, ...)
{
    va_list args;
    va_start(args, format);
    if (HWindow != NULL)
    {
        TRACE_E("CShellExecuteWnd::Create HWindow=0x" << HWindow);
    }
    else
    {
        CanClose = FALSE;
        char buff[2 * MAX_PATH];
        _vsnprintf_s(buff, _TRUNCATE, format, args);

        // we inherit the size of the parent window because some users complained that emails
        // opened from SS (via Mozilla) are displayed in a tiny window; some shell extensions probably
        // take the size of CMINVOKECOMMANDINFOEX::hwnd into account when constructing their window, and 1x1 pixel was not
        // an optimal size
        RECT r;
        if (!IsWindow(hParent) || !GetClientRect(hParent, &r))
        {
            // hopefully a good default...
            r.right = 800;
            r.bottom = 600;
        }

        // the window will be stretched across the MainWindow/Find area and must be transparent (otherwise the dialog background will not redraw)
        // example: if I remove WS_EX_TRANSPARENT, open Find and press Delete (to the Recycle Bin), then move the
        // confirmation dialog for deleting to the Recycle Bin, the background of the Find window will not repaint beneath it (this shell window,
        // which has WM_ERASEBKGND/WM_PAINT suppressed, will show up there)
        CWindow::CreateEx(WS_EX_TRANSPARENT,
                          SHELLEXECUTE_CLASSNAME,
                          buff,
                          WS_CHILDWINDOW | WS_CLIPSIBLINGS | WS_CLIPCHILDREN | WS_VISIBLE, // without WS_CLIPSIBLINGS the main window flickered
                          0, 0, r.right, r.bottom,
                          hParent,
                          (HMENU)0,
                          HInstance,
                          this);
    }
    va_end(args);
    if (HWindow != NULL)
        return HWindow;
    else
        return hParent; // in case of an error we return at least the correct parent
}

LRESULT
CShellExecuteWnd::WindowProc(UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    CALL_STACK_MESSAGE4("CShellExecuteWnd::WindowProc(0x%X, 0x%IX, 0x%IX)", uMsg, wParam, lParam);

    switch (uMsg)
    {
    case WM_ERASEBKGND:
    {
        // the window will be tucked under other child windows, but we'll disable erase just to be safe
        return TRUE;
    }

    case WM_DESTROY:
    {
        if (!CanClose)
        {
            MSG msg; // flush the message queue (WMP9 buffered Enter and pressed OK for us)
            // while (PeekMessage(&msg, HWindow, 0, 0, PM_REMOVE));  // Petr: replaced it with just discarding messages from the keyboard (without TranslateMessage and DispatchMessage an endless loop threatens; observed when unloading Automation with memory leaks, before the message box about leaks appeared there was an infinite loop, WM_PAINT kept being added to the queue and we kept throwing it away)
            while (PeekMessage(&msg, NULL, WM_KEYFIRST, WM_KEYLAST, PM_REMOVE))
                ;

            MSGBOXEX_PARAMS params;
            memset(&params, 0, sizeof(params));
            params.HParent = HWindow;
            params.Flags = MSGBOXEX_OK | MSGBOXEX_ICONINFORMATION;
            params.Caption = SALAMANDER_TEXT_VERSION;
            params.Text = LoadStrU8(IDS_SHELLEXTBREAK2);
            SalMessageBoxEx(&params);

            // trigger a breakpoint
            char text[200];
            SalGetWindowTextU8(HWindow, text, 200);
            sprintf(BugReportReasonBreak, "Some faulty shell extension has destroyed our window.\r\n%s", text);
            TaskList.FireEvent(TASKLIST_TODO_BREAK, GetCurrentProcessId());

            // freeze this thread
            while (1)
                Sleep(1000);
            /*
        // the creation of the bug report has started in a separate thread
        // now we ensure this thread gets stuck as long as the bug report dialog is open
        // this thread will freeze on the following macro thanks to the DontSuspend and ExceptionExists variables
        CALL_STACK_MESSAGE1("CShellExecuteWnd::WindowProc: LOCK");
*/
        }
        break;
    }
    }
    return CWindow::WindowProc(uMsg, wParam, lParam);
}

struct EnumWndStruct
{
    char* Iterator; // add the next window starting from this position
    int Remains;    // how many characters remain before the end of the buffer?
    int Count;
};

BOOL CALLBACK EnumChildProc(HWND hwnd, LPARAM lParam)
{
    // is this a window whose class is SHELLEXECUTE_CLASSNAME?
    char className[100];
    if (GetClassName(hwnd, className, 100) > 0 && stricmp(className, SHELLEXECUTE_CLASSNAME) == 0)
    {
        EnumWndStruct* data = (EnumWndStruct*)lParam;
        // the window title holds the requested string
        if (data->Remains > 2)
        {
            if (GetWindowTextLength(hwnd) > 0)
            {
                strcpy(data->Iterator, "\r\n"); // no need to guard against a buffer overflow; we have a three-character reserve
                data->Remains -= 2;
                data->Iterator += 2;
                // feature 465: at most Remains - 1 bytes and terminated (the A read returned more
                // than Remains under the UTF-8 code page and the iterator ran past the buffer)
                int chars = SalGetWindowTextU8(hwnd, data->Iterator, data->Remains);
                if (chars > 0)
                {
                    data->Iterator += chars;
                    data->Remains -= chars;
                }
            }
        }
        data->Count++;
    }
    return TRUE; // keep searching; we want every window
}

int EnumCShellExecuteWnd(HWND hParent, char* text, int textMax)
{
    // enumerate all child windows of hParent (also descends into sub-children)
    EnumWndStruct data;
    data.Iterator = text;
    data.Remains = textMax - 3; // reserve
    data.Count = 0;
    EnumChildWindows(hParent, EnumChildProc, (LPARAM)&data);
    *data.Iterator = 0; // terminator
    return data.Count;
}

int IsFileLink(const char* fileExtension)
{
    // convert the extension characters to lowercase and detect whether it is a link
    char lowerExt[7];
    char* dstExt = lowerExt;
    if (*fileExtension != 0)
        *dstExt++ = LowerCase[*fileExtension++];
    if (*fileExtension != 0)
        *dstExt++ = LowerCase[*fileExtension++];
    if (*fileExtension != 0)
        *dstExt++ = LowerCase[*fileExtension++];
    if (*fileExtension != 0)
        return 0; // the extension is longer than three characters => cannot be .lnk, .url, or .pif
    *((DWORD*)dstExt) = 0;
    return (*(DWORD*)lowerExt == *(DWORD*)"lnk" ||
            *(DWORD*)lowerExt == *(DWORD*)"pif" ||
            *(DWORD*)lowerExt == *(DWORD*)"url")
               ? 1
               : 0;
}

BOOL IsSambaDrivePath(const char* path)
{
    char root[SAL_ROOT_PATH_SIZE];
    GetRootPath(root, path, _countof(root));

    DWORD dummy1, flags;
    char fsName[MAX_PATH];
    BOOL sambaDrive = FALSE;
    if (SalGetVolumeInformationU8(root, NULL, 0, NULL, &dummy1, &flags, fsName, MAX_PATH))
    {
        return StrICmp(fsName, "NTFS") == 0 && (flags & FS_UNICODE_STORED_ON_DISK) == 0;
    }
    return FALSE;
}

BOOL AddToListOfNames(char** list, char* listEnd, const char* name, int nameLen)
{
    if (SalListNameNeedsQuotes(name, nameLen)) // a space or (feature 229) a cmd delimiter / operator: in quotation marks
    {
        if (*list + nameLen + 2 /* for the quotation marks */ <= listEnd)
        {
            *(*list)++ = '"';
            memcpy(*list, name, nameLen);
            *list += nameLen;
            *(*list)++ = '"';
        }
        else
            return FALSE;
    }
    else
    {
        if (*list + nameLen <= listEnd)
        {
            memcpy(*list, name, nameLen);
            *list += nameLen;
        }
        else
            return FALSE;
    }
    return TRUE;
}

CTargetPathState GetTargetPathState(CTargetPathState upperDirState, const char* targetPath)
{
    switch (upperDirState)
    {
    case tpsUnknown:
    {
        DWORD attr = SalGetFileAttributes(targetPath);
        if (attr == INVALID_FILE_ATTRIBUTES)
        {
            TRACE_E("GetTargetPathState(): unexpected situation, target path should always exists!");
            return tpsNotEncryptedNotExisting; // if the path truly does not exist, nothing happens anyway, and if we just cannot read the attributes, assume the path has no Encrypted attribute
        }
        if (attr & FILE_ATTRIBUTE_ENCRYPTED)
            return tpsEncryptedExisting;
        else
            return tpsNotEncryptedExisting;
    }

    case tpsEncryptedExisting:
    case tpsNotEncryptedExisting:
    {
        DWORD attr = SalGetFileAttributes(targetPath);
        if (attr == INVALID_FILE_ATTRIBUTES) // the next subdirectory no longer exists, inherit the Encrypted attribute
            return upperDirState == tpsEncryptedExisting ? tpsEncryptedNotExisting : tpsNotEncryptedNotExisting;
        if (attr & FILE_ATTRIBUTE_ENCRYPTED)
            return tpsEncryptedExisting;
        else
            return tpsNotEncryptedExisting;
    }

    case tpsEncryptedNotExisting:
    case tpsNotEncryptedNotExisting:
        return upperDirState;
    }
    TRACE_E("GetTargetPathState(): unexpected situation, unknown value of upperDirState!");
    return tpsUnknown;
}

BOOL SafeGetOpenFileName(LPOPENFILENAME lpofn)
{
#pragma warning(suppress : 4995) // code-page call: the plug-in service SafeGetOpenFileName hands an older plug-in's code-page OPENFILENAME to the common dialog; plugin-ansi-services-interface-decision
    BOOL ret = GetOpenFileName(lpofn);
    if (!ret && FNERR_INVALIDFILENAME == CommDlgExtendedError())
    {
        // Windows refuse to open the dialog for a path like "C:\" or for a non-existent path.
        // In that case, force Documents
        // feature 069 (F-P1-24): GetMyDocumentsOrDesktopPath returns UTF-8 now,
        // and this is an OPENFILENAME handed to the ANSI common dialog - it must
        // receive code-page bytes, exactly as before.  (The W twin below does
        // SalU8ToW on the same value; this is the other side of that coin.)
        char initDir[MAX_PATH];
        CSalMaxPathBuffer initDirU8; // feature 525: on the heap
        const char* oldInitDir = lpofn->lpstrInitialDir;
        lpofn->lpstrInitialDir = initDir;
        if (initDirU8 == NULL || !GetMyDocumentsOrDesktopPath(initDirU8, initDirU8.Size()) ||
            SalU8ToACP(initDirU8, initDir, MAX_PATH) == 0)
        {
            strcpy(initDir, "");
        }
        strcpy(lpofn->lpstrFile, "");
#pragma warning(suppress : 4995) // code-page call: the plug-in service SafeGetOpenFileName hands an older plug-in's code-page OPENFILENAME to the common dialog; plugin-ansi-services-interface-decision
        ret = GetOpenFileName(lpofn);
        lpofn->lpstrInitialDir = oldInitDir;
    }
    if (!ret && CommDlgExtendedError() != 0 /* only if this is not Cancel in the dialog */)
        TRACE_E("Cannot open OpenFile dialog box. CommDlgExtendedError()=" << CommDlgExtendedError());
    return ret;
}

BOOL SafeGetSaveFileName(LPOPENFILENAME lpofn)
{
#pragma warning(suppress : 4995) // code-page call: the plug-in service SafeGetSaveFileName hands an older plug-in's code-page OPENFILENAME to the common dialog; plugin-ansi-services-interface-decision
    BOOL ret = GetSaveFileName(lpofn);
    if (!ret && FNERR_INVALIDFILENAME == CommDlgExtendedError())
    {
        // Windows refuse to open the dialog for a path like "C:\" or for a non-existent path.
        // In that case, force Documents
        // feature 069 (F-P1-24): GetMyDocumentsOrDesktopPath returns UTF-8 now,
        // and this is an OPENFILENAME handed to the ANSI common dialog - it must
        // receive code-page bytes, exactly as before.  (The W twin below does
        // SalU8ToW on the same value; this is the other side of that coin.)
        char initDir[MAX_PATH];
        CSalMaxPathBuffer initDirU8; // feature 525: on the heap
        const char* oldInitDir = lpofn->lpstrInitialDir;
        lpofn->lpstrInitialDir = initDir;
        if (initDirU8 == NULL || !GetMyDocumentsOrDesktopPath(initDirU8, initDirU8.Size()) ||
            SalU8ToACP(initDirU8, initDir, MAX_PATH) == 0)
        {
            strcpy(initDir, "");
        }
        strcpy(lpofn->lpstrFile, "");
#pragma warning(suppress : 4995) // code-page call: the plug-in service SafeGetSaveFileName hands an older plug-in's code-page OPENFILENAME to the common dialog; plugin-ansi-services-interface-decision
        ret = GetSaveFileName(lpofn);
        lpofn->lpstrInitialDir = oldInitDir;
    }
    if (!ret && CommDlgExtendedError() != 0 /* only if this is not Cancel in the dialog */)
        TRACE_E("Cannot open SaveFile dialog box. CommDlgExtendedError()=" << CommDlgExtendedError());
    return ret;
}

// feature 005: Unicode variant used internally so a UTF-8 name/path fed to the
// browse dialog round-trips with full fidelity (the exposed ANSI SafeGet*
// wrappers keep their signatures for plugin ABI compatibility)
BOOL SafeGetSaveFileNameW(LPOPENFILENAMEW lpofn)
{
    BOOL ret = GetSaveFileNameW(lpofn);
    if (!ret && FNERR_INVALIDFILENAME == CommDlgExtendedError())
    {
        CSalMaxPathBuffer initDir; // feature 386: the Documents path whole (a 259-unit path fits initDirW)
        WCHAR initDirW[MAX_PATH];
        const WCHAR* oldInitDir = lpofn->lpstrInitialDir;
        if (initDir == NULL || !GetMyDocumentsOrDesktopPath(initDir, initDir.Size()) || SalU8ToW(initDir, -1, initDirW, MAX_PATH) == 0)
            initDirW[0] = 0;
        lpofn->lpstrInitialDir = initDirW;
        lpofn->lpstrFile[0] = 0;
        ret = GetSaveFileNameW(lpofn);
        lpofn->lpstrInitialDir = oldInitDir;
    }
    if (!ret && CommDlgExtendedError() != 0)
        TRACE_E("Cannot open SaveFile dialog box. CommDlgExtendedError()=" << CommDlgExtendedError());
    return ret;
}

// feature 071: the Open twin of SafeGetSaveFileNameW (the Command Shell page
// browses for an executable; a UTF-8 path must round-trip)
BOOL SafeGetOpenFileNameW(LPOPENFILENAMEW lpofn)
{
    BOOL ret = GetOpenFileNameW(lpofn);
    if (!ret && FNERR_INVALIDFILENAME == CommDlgExtendedError())
    {
        CSalMaxPathBuffer initDir; // feature 386: the Documents path whole (a 259-unit path fits initDirW)
        WCHAR initDirW[MAX_PATH];
        const WCHAR* oldInitDir = lpofn->lpstrInitialDir;
        if (initDir == NULL || !GetMyDocumentsOrDesktopPath(initDir, initDir.Size()) || SalU8ToW(initDir, -1, initDirW, MAX_PATH) == 0)
            initDirW[0] = 0;
        lpofn->lpstrInitialDir = initDirW;
        lpofn->lpstrFile[0] = 0;
        ret = GetOpenFileNameW(lpofn);
        lpofn->lpstrInitialDir = oldInitDir;
    }
    if (!ret && CommDlgExtendedError() != 0)
        TRACE_E("Cannot open OpenFile dialog box. CommDlgExtendedError()=" << CommDlgExtendedError());
    return ret;
}

void GetIfPathIsInaccessibleGoTo(char* path, int pathSize, BOOL forceIsMyDocs)
{
    // feature 386: a Documents path that does not fit is refused (it used to be cut = another
    // folder); the rescue path then takes the Windows drive root. Feature 524: 'pathSize' - the core
    // holds Documents and a configured path whole; only a plug-in's MAX_PATH (the interface) is less
    BOOL fits;
    if (forceIsMyDocs || Configuration.IfPathIsInaccessibleGoToIsMyDocs)
        fits = GetMyDocumentsOrDesktopPath(path, pathSize);
    else
    {
        // the text and its terminator, + "\\" only for a bare "C:" (every byte counted: a 259-byte
        // path still fits a plug-in's MAX_PATH)
        const char* p = Configuration.IfPathIsInaccessibleGoTo;
        int need = (int)strlen(p) + 1 + (p[0] != 0 && p[1] == ':' && p[2] == 0 ? 1 : 0);
        fits = need <= pathSize;
    }
    if (!fits)
    {
        char winPath[MAX_PATH];
        if (SalGetWindowsDirectoryU8(winPath, MAX_PATH) != 0)
            GetRootPath(path, winPath);
        else
            strcpy(path, "C:\\");
    }
    else if (!forceIsMyDocs && !Configuration.IfPathIsInaccessibleGoToIsMyDocs)
    {
        strcpy(path, Configuration.IfPathIsInaccessibleGoTo);
        if (path[0] != 0 && path[1] == ':')
        {
            path[0] = UpperCase[path[0]];
            if (path[2] == 0)
            { // "C:" -> "C:\"
                path[2] = '\\';
                path[3] = 0;
            }
        }
    }
}

HICON SalLoadImage(int vistaResID, int otherResID, int cx, int cy, UINT flags)
{
    // JRYFIXME - convert to calling SalLoadIcon
    return SalLoadIcon(ImageResDLL, vistaResID, cx);
    //return (HICON)HANDLES(LoadImage(ImageResDLL, MAKEINTRESOURCE(vistaResID), IMAGE_ICON, cx, cy, flags));
}

HICON LoadArchiveIcon(int cx, int cy, UINT flags)
{
    // JRYFIXME - convert to calling SalLoadIcon
    return SalLoadIcon(ImageResDLL, 174, cx);
    //return (HICON)HANDLES(LoadImage(ImageResDLL, MAKEINTRESOURCE(174), IMAGE_ICON, cx, cy, flags));
}

BOOL DuplicateBackslashes(char* buffer, int bufferSize)
{
    if (buffer == NULL)
    {
        TRACE_E("Unexpected situation (1) in DuplicateBackslashes()");
        return FALSE;
    }
    char* s = buffer;
    int l = (int)strlen(buffer);
    if (l >= bufferSize)
    {
        TRACE_E("Unexpected situation (2) in DuplicateBackslashes()");
        return FALSE;
    }
    BOOL ret = TRUE;
    while (*s != 0)
    {
        if (*s == '\\')
        {
            if (l + 1 < bufferSize)
            {
                memmove(s + 1, s, l - (s - buffer) + 1); // double '\\'
                l++;
                s++;
            }
            else // it does not fit; trim the buffer
            {
                ret = FALSE;
                memmove(s + 1, s, l - (s - buffer)); // double '\\', cut off one character
                buffer[l] = 0;
                s++;
            }
        }
        s++;
    }
    return ret;
}

BOOL DuplicateDollars(char* buffer, int bufferSize)
{
    if (buffer == NULL)
    {
        TRACE_E("Unexpected situation (1) in DuplicateDollars()");
        return FALSE;
    }
    char* s = buffer;
    int l = (int)strlen(buffer);
    if (l >= bufferSize)
    {
        TRACE_E("Unexpected situation (2) in DuplicateDollars()");
        return FALSE;
    }
    BOOL ret = TRUE;
    while (*s != 0)
    {
        if (*s == '$')
        {
            if (l + 1 < bufferSize)
            {
                memmove(s + 1, s, l - (s - buffer) + 1); // double the '$'
                l++;
                s++;
            }
            else // it does not fit; trim the buffer
            {
                ret = FALSE;
                memmove(s + 1, s, l - (s - buffer)); // double the '$', cut off one character
                buffer[l] = 0;
                s++;
            }
        }
        s++;
    }
    return ret;
}

BOOL AddDoubleQuotesIfNeeded(char* buf, int bufSize)
{
    char* beg = buf;
    while (*beg != 0 && *beg <= ' ')
        beg++;
    char* end = beg + strlen(beg);
    char* bufEnd = end;
    while (end > beg && *(end - 1) <= ' ')
        end--;
    if (end > beg && (*beg != '"' || *(end - 1) != '"'))
    {
        char* sp = beg;
        while (*++sp > ' ')
            ;
        if (sp < end) // the name contains at least one space, we need to add quotation marks
        {
            if ((bufEnd - buf) + 2 >= bufSize)
                return FALSE; // not enough room in the buffer
            memmove(end + 2, end, (bufEnd - end) + 1);
            memmove(beg + 1, beg, end - beg);
            *beg = '"';
            *(end + 1) = '"';
        }
    }
    return TRUE;
}

BOOL GetStringSid(LPTSTR* stringSid)
{
    *stringSid = NULL;

    HANDLE hToken = NULL;
    DWORD dwBufferSize = 0;
    PTOKEN_USER pTokenUser = NULL;

    // Open the access token associated with the calling process.
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &hToken))
    {
        TRACE_E("OpenProcessToken failed.");
        return FALSE;
    }

    // get the size of the memory buffer needed for the SID
    GetTokenInformation(hToken, TokenUser, NULL, 0, &dwBufferSize);

    pTokenUser = (PTOKEN_USER)malloc(dwBufferSize);
    memset(pTokenUser, 0, dwBufferSize);

    // Retrieve the token information in a TOKEN_USER structure.
    if (!GetTokenInformation(hToken, TokenUser, pTokenUser, dwBufferSize, &dwBufferSize))
    {
        TRACE_E("GetTokenInformation failed.");
        CloseHandle(hToken);
        return FALSE;
    }

    CloseHandle(hToken);

    if (!IsValidSid(pTokenUser->User.Sid))
    {
        TRACE_E("The owner SID is invalid.\n");
        free(pTokenUser);
        return FALSE;
    }

    // the caller must free the returned memory using LocalFree, see MSDN
    ConvertSidToStringSid(pTokenUser->User.Sid, stringSid);

    free(pTokenUser);

    return TRUE;
}

//
// ****************************************************************************
// feature 473: the user namespace (src/common/salcfglock.h,
// specs/473-user-namespace-mutexes/contracts/user-namespace.md)
//

namespace
{
    INIT_ONCE UserNsOnce = INIT_ONCE_STATIC_INIT;
    HANDLE UserNs = NULL;        // the open private namespace; kept until the process ends
    WCHAR UserNsSddl[300] = L""; // "D:P(A;;GA;;;<user SID>)(A;;GA;;;SY)"; empty = no user SID

    // the user's SID from the process token (LocalFree the result), NULL on failure
    PSID UserNsGetUserSid()
    {
        HANDLE token = NULL;
        if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token))
            return NULL;
        DWORD size = 0;
        GetTokenInformation(token, TokenUser, NULL, 0, &size);
        PSID ret = NULL;
        TOKEN_USER* user = size > 0 ? (TOKEN_USER*)malloc(size) : NULL;
        if (user != NULL && GetTokenInformation(token, TokenUser, user, size, &size) &&
            IsValidSid(user->User.Sid))
        {
            DWORD len = GetLengthSid(user->User.Sid);
            ret = (PSID)LocalAlloc(LMEM_FIXED, len);
            if (ret != NULL && !CopySid(len, ret, user->User.Sid))
            {
                LocalFree(ret);
                ret = NULL;
            }
        }
        free(user);
        CloseHandle(token);
        return ret;
    }

    BOOL CALLBACK UserNsInit(PINIT_ONCE, PVOID, PVOID*)
    {
        PSID sid = UserNsGetUserSid();
        if (sid == NULL)
        {
            TRACE_E("SalUserNamespace: cannot read the user's SID: " << GetLastError());
            return TRUE; // no namespace, no descriptor: every caller falls back
        }
        LPWSTR sidText = NULL;
        if (ConvertSidToStringSidW(sid, &sidText) && sidText != NULL)
        {
            if (_snwprintf_s(UserNsSddl, _TRUNCATE, L"D:P(A;;GA;;;%s)(A;;GA;;;SY)", sidText) < 0)
                UserNsSddl[0] = 0; // cannot happen (a SID is at most ~190 characters)
            LocalFree(sidText);
        }

#ifdef _DEBUG
        // test seam, Debug builds only (FR-011): the namespace counts as unavailable
        char seam[4];
        DWORD seamLen = GetEnvironmentVariableA("TC_PROBE_NO_USERNS", seam, sizeof(seam));
        if (seamLen == 1 && seam[0] == '1')
        {
            TRACE_I("SalUserNamespace: TC_PROBE_NO_USERNS=1 - the namespace is not used");
            LocalFree(sid);
            return TRUE;
        }
#endif // _DEBUG

        PSECURITY_DESCRIPTOR sd = NULL;
        HANDLE boundary = CreateBoundaryDescriptorW(SAL_USERNS_BOUNDARY, 0);
        if (UserNsSddl[0] != 0 && boundary != NULL && AddSIDToBoundaryDescriptor(&boundary, sid) &&
            ConvertStringSecurityDescriptorToSecurityDescriptorW(UserNsSddl, SDDL_REVISION_1, &sd, NULL))
        {
            SECURITY_ATTRIBUTES sa;
            sa.nLength = sizeof(sa);
            sa.lpSecurityDescriptor = sd;
            sa.bInheritHandle = FALSE;
            // research R4: another copy may create it first, or close the last handle between our
            // create and open - a few rounds, then give up (the callers fall back)
            for (int round = 0; round < 5 && UserNs == NULL; round++)
            {
                UserNs = CreatePrivateNamespaceW(&sa, boundary, SAL_USERNS_ALIAS);
                if (UserNs != NULL)
                    break;
                DWORD err = GetLastError();
                if (err != ERROR_ALREADY_EXISTS)
                {
                    TRACE_E("SalUserNamespace: CreatePrivateNamespace failed: " << err);
                    break;
                }
                UserNs = OpenPrivateNamespaceW(boundary, SAL_USERNS_ALIAS);
                if (UserNs != NULL)
                    break;
                err = GetLastError();
                if (err != ERROR_PATH_NOT_FOUND && err != ERROR_FILE_NOT_FOUND)
                {
                    TRACE_E("SalUserNamespace: OpenPrivateNamespace failed: " << err);
                    break;
                }
            }
        }
        else
            TRACE_E("SalUserNamespace: cannot prepare the boundary or the descriptor: " << GetLastError());
        if (sd != NULL)
            LocalFree(sd);
        if (boundary != NULL)
            DeleteBoundaryDescriptor(boundary);
        LocalFree(sid);
        return TRUE;
    }

    void UserNsEnsure()
    {
        InitOnceExecuteOnce(&UserNsOnce, UserNsInit, NULL, NULL);
    }

    // creates or opens 'name' with the user-only descriptor; NULL on failure
    HANDLE UserNsCreate(const WCHAR* name, BOOL initialOwner, BOOL* existed)
    {
        *existed = FALSE;
        PSECURITY_DESCRIPTOR sd = NULL;
        if (UserNsSddl[0] == 0 ||
            !ConvertStringSecurityDescriptorToSecurityDescriptorW(UserNsSddl, SDDL_REVISION_1, &sd, NULL))
        {
            return NULL; // never an object another user could open
        }
        SECURITY_ATTRIBUTES sa;
        sa.nLength = sizeof(sa);
        sa.lpSecurityDescriptor = sd;
        sa.bInheritHandle = FALSE;
        HANDLE h = CreateMutexW(&sa, initialOwner, name);
        DWORD err = GetLastError();
        LocalFree(sd);
        if (h != NULL)
            *existed = err == ERROR_ALREADY_EXISTS;
        SetLastError(err);
        return h;
    }
} // namespace

BOOL SalUserNamespaceOpen()
{
    UserNsEnsure();
    return UserNs != NULL;
}

HANDLE SalUserCreateMutex(const char* base, BOOL initialOwner, BOOL* existed, BOOL* inNamespace)
{
    *existed = FALSE;
    *inNamespace = FALSE;
    UserNsEnsure();
    WCHAR name[300];
    if (!SalUserNsObjectNameW(name, 300, UserNs != NULL ? SAL_USERNS_ALIAS : L"Local", base))
    {
        SetLastError(ERROR_INVALID_NAME);
        return NULL;
    }
    *inNamespace = UserNs != NULL;
    return UserNsCreate(name, initialOwner, existed);
}

HANDLE SalUserOpenMutex(const char* base, DWORD access, BOOL* inNamespace)
{
    *inNamespace = FALSE;
    UserNsEnsure();
    WCHAR name[300];
    if (!SalUserNsObjectNameW(name, 300, UserNs != NULL ? SAL_USERNS_ALIAS : L"Local", base))
    {
        SetLastError(ERROR_INVALID_NAME);
        return NULL;
    }
    *inNamespace = UserNs != NULL;
    return OpenMutexW(access, FALSE, name);
}

BOOL GetSidMD5(BYTE* sidMD5)
{
    ZeroMemory(sidMD5, 16);

    HANDLE hToken = NULL;
    DWORD dwBufferSize = 0;
    PTOKEN_USER pTokenUser = NULL;

    // Open the access token associated with the calling process.
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &hToken))
    {
        TRACE_E("OpenProcessToken failed.");
        return FALSE;
    }

    // get the size of the memory buffer needed for the SID
    GetTokenInformation(hToken, TokenUser, NULL, 0, &dwBufferSize);

    pTokenUser = (PTOKEN_USER)malloc(dwBufferSize);
    memset(pTokenUser, 0, dwBufferSize);

    // Retrieve the token information in a TOKEN_USER structure.
    if (!GetTokenInformation(hToken, TokenUser, pTokenUser, dwBufferSize, &dwBufferSize))
    {
        TRACE_E("GetTokenInformation failed.");
        CloseHandle(hToken);
        return FALSE;
    }

    CloseHandle(hToken);

    if (!IsValidSid(pTokenUser->User.Sid))
    {
        TRACE_E("The owner SID is invalid.\n");
        free(pTokenUser);
        return FALSE;
    }

    MD5 context;
    context.update((BYTE*)pTokenUser->User.Sid, GetLengthSid(pTokenUser->User.Sid));
    context.finalize();
    memcpy(sidMD5, context.digest, 16);

    free(pTokenUser);

    return TRUE;
}

//
// ****************************************************************************
// feature 495: session objects of one class - the user's account at one integrity level
// (src/common/salipcobj.h, specs/495-session-ipc-trust/contracts/session-ipc.md). They replace
// CreateAccessableSecurityAttributes (an Everyone GENERIC_ALL descriptor without a label; its
// GetLengthSid got a PSID* - removed with it).
//

namespace
{
    INIT_ONCE IpcOnce = INIT_ONCE_STATIC_INIT;
    char IpcSidText[200] = ""; // the user's SID as text; empty = unknown: no session object is used
    DWORD IpcRid = 0;          // the integrity level's RID
    PSID IpcUserSid = NULL;    // LocalAlloc'd copies, kept until the process ends
    PSID IpcOwnerSid = NULL;   // the token's default owner (Administrators for an elevated administrator)

    // a copy of the token's user (TokenUser) or default owner (TokenOwner) SID; NULL on failure
    PSID IpcTokenSid(HANDLE token, TOKEN_INFORMATION_CLASS cls)
    {
        DWORD size = 0;
        GetTokenInformation(token, cls, NULL, 0, &size);
        if (size == 0)
            return NULL;
        BYTE* buf = (BYTE*)malloc(size);
        PSID ret = NULL;
        if (buf != NULL && GetTokenInformation(token, cls, buf, size, &size))
        {
            PSID sid = cls == TokenUser ? ((TOKEN_USER*)buf)->User.Sid : ((TOKEN_OWNER*)buf)->Owner;
            if (sid != NULL && IsValidSid(sid))
            {
                DWORD len = GetLengthSid(sid);
                ret = (PSID)LocalAlloc(LMEM_FIXED, len);
                if (ret != NULL && !CopySid(len, ret, sid))
                {
                    LocalFree(ret);
                    ret = NULL;
                }
            }
        }
        free(buf);
        return ret;
    }

    BOOL CALLBACK IpcInit(PINIT_ONCE, PVOID, PVOID*)
    {
        HANDLE token = NULL;
        if (OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token))
        {
            IpcUserSid = IpcTokenSid(token, TokenUser);
            IpcOwnerSid = IpcTokenSid(token, TokenOwner);
            CloseHandle(token);
        }
        BOOL ridKnown = GetProcessIntegrityLevel(&IpcRid);
        LPWSTR text = NULL;
        if (IpcUserSid != NULL && ridKnown && ConvertSidToStringSidW(IpcUserSid, &text) && text != NULL)
        {
            // the text form is ASCII ("S-1-5-21-..."); anything else, or too long, leaves it unknown
            int i = 0;
            BOOL ok = TRUE;
            for (; text[i] != 0; i++)
            {
                if (i + 1 >= (int)sizeof(IpcSidText) || text[i] > 0x7E)
                {
                    ok = FALSE;
                    break;
                }
                IpcSidText[i] = (char)text[i];
            }
            IpcSidText[ok ? i : 0] = 0;
            if (!SalIpcSidTextOk(IpcSidText))
                IpcSidText[0] = 0;
        }
        if (text != NULL)
            LocalFree(text);
        if (IpcSidText[0] == 0)
            TRACE_E("SalIpc: the user's SID or the integrity level is unknown - no session object is used");
        return TRUE;
    }

    void IpcEnsure()
    {
        InitOnceExecuteOnce(&IpcOnce, IpcInit, NULL, NULL);
    }
} // namespace

BOOL SalIpcObjectName(const char* base, WCHAR* buf, int size)
{
    IpcEnsure();
    if (IpcSidText[0] == 0)
    {
        if (buf != NULL && size > 0)
            buf[0] = 0;
        return FALSE;
    }
    return SalIpcScopedNameW(buf, size, base, IpcSidText, IpcRid);
}

BOOL SalIpcCreateAttributes(SECURITY_ATTRIBUTES* sa, PSECURITY_DESCRIPTOR* sd)
{
    *sd = NULL;
    IpcEnsure();
    WCHAR sddl[SAL_IPC_SDDL_MAX];
    if (IpcSidText[0] == 0 || !SalIpcSddlW(sddl, SAL_IPC_SDDL_MAX, IpcSidText, IpcRid) ||
        !ConvertStringSecurityDescriptorToSecurityDescriptorW(sddl, SDDL_REVISION_1, sd, NULL))
    {
        TRACE_E("SalIpcCreateAttributes(): no descriptor: " << GetLastError());
        *sd = NULL;
        return FALSE;
    }
    sa->nLength = sizeof(SECURITY_ATTRIBUTES);
    sa->lpSecurityDescriptor = *sd;
    sa->bInheritHandle = FALSE;
    return TRUE;
}

BOOL SalIpcFoundObjectTrusted(HANDLE h)
{
    IpcEnsure();
    PSID owner = NULL;
    PACL sacl = NULL;
    PSECURITY_DESCRIPTOR sd = NULL;
    DWORD err = GetSecurityInfo(h, SE_KERNEL_OBJECT, OWNER_SECURITY_INFORMATION | LABEL_SECURITY_INFORMATION,
                                &owner, NULL, NULL, &sacl, &sd);
    if (err != ERROR_SUCCESS)
    {
        TRACE_E("SalIpcFoundObjectTrusted(): cannot read the descriptor: " << err);
        return FALSE;
    }
    BOOL ownerIsUser = owner != NULL && IpcUserSid != NULL && EqualSid(owner, IpcUserSid);
    BOOL ownerIsDefault = owner != NULL && IpcOwnerSid != NULL && EqualSid(owner, IpcOwnerSid);
    BOOL hasLabel = FALSE;
    DWORD labelRid = 0;
    if (sacl != NULL)
    {
        for (DWORD i = 0; i < sacl->AceCount; i++)
        {
            ACE_HEADER* ace = NULL;
            if (GetAce(sacl, i, (LPVOID*)&ace) && ace->AceType == SYSTEM_MANDATORY_LABEL_ACE_TYPE)
            {
                PSID labelSid = (PSID) & ((SYSTEM_MANDATORY_LABEL_ACE*)ace)->SidStart;
                if (IsValidSid(labelSid) && *GetSidSubAuthorityCount(labelSid) > 0)
                {
                    hasLabel = TRUE;
                    labelRid = *GetSidSubAuthority(labelSid, (DWORD)*GetSidSubAuthorityCount(labelSid) - 1);
                }
                break;
            }
        }
    }
    if (sd != NULL)
        LocalFree(sd);
    BOOL ok = IpcSidText[0] != 0 && SalIpcObjectTrusted(ownerIsUser, ownerIsDefault, hasLabel, labelRid, IpcRid);
    if (!ok)
    {
        TRACE_E("SalIpcFoundObjectTrusted(): a session object of this copy's name belongs to another account "
                "or a lower integrity level (owner user "
                << ownerIsUser << ", default owner " << ownerIsDefault
                << ", label " << hasLabel << " 0x" << std::hex << labelRid
                << std::dec << ") - not used");
    }
    return ok;
}

BOOL SalIpcViewTrusted(const void* view, SIZE_T structSize)
{
    MEMORY_BASIC_INFORMATION mbi;
    if (view == NULL || VirtualQuery(view, &mbi, sizeof(mbi)) != sizeof(mbi))
        return FALSE;
    BOOL ok = mbi.State == MEM_COMMIT && SalIpcViewHolds(mbi.RegionSize, structSize);
    if (!ok)
        TRACE_E("SalIpcViewTrusted(): the mapped view holds " << mbi.RegionSize << " bytes, needed " << structSize << " - not used");
    return ok;
}

//****************************************************************************
//
// GetProcessIntegrityLevel (taken from MSDN)
// On success, returns TRUE and fills the DWORD referenced by 'integrityLevel'
// otherwise (on failure or on OS versions older than Vista) it returns FALSE
//

BOOL GetProcessIntegrityLevel(DWORD* integrityLevel)
{
    HANDLE hToken;
    HANDLE hProcess;

    DWORD dwLengthNeeded;
    DWORD dwError = ERROR_SUCCESS;

    PTOKEN_MANDATORY_LABEL pTIL = NULL;
    DWORD dwIntegrityLevel;

    BOOL ret = FALSE;

    if (WindowsVistaAndLater) // integrity levels were introduced starting with Windows Vista
    {
        hProcess = GetCurrentProcess();
        if (OpenProcessToken(hProcess, TOKEN_QUERY, &hToken))
        {
            // Get the Integrity level.
            if (!GetTokenInformation(hToken, (_TOKEN_INFORMATION_CLASS)25 /*TokenIntegrityLevel*/, NULL, 0, &dwLengthNeeded))
            {
                dwError = GetLastError();
                if (dwError == ERROR_INSUFFICIENT_BUFFER)
                {
                    pTIL = (PTOKEN_MANDATORY_LABEL)LocalAlloc(0, dwLengthNeeded);
                    if (pTIL != NULL)
                    {
                        if (GetTokenInformation(hToken, (_TOKEN_INFORMATION_CLASS)25 /*TokenIntegrityLevel*/, pTIL, dwLengthNeeded, &dwLengthNeeded))
                        {
                            dwIntegrityLevel = *GetSidSubAuthority(pTIL->Label.Sid, (DWORD)(UCHAR)(*GetSidSubAuthorityCount(pTIL->Label.Sid) - 1));
                            ret = TRUE;

                            /*
              if (dwIntegrityLevel == SECURITY_MANDATORY_LOW_RID)
              {
               // Low Integrity
               wprintf(L"Low Process");
              }
              else if (dwIntegrityLevel >= SECURITY_MANDATORY_MEDIUM_RID && 
                   dwIntegrityLevel < SECURITY_MANDATORY_HIGH_RID)
              {
               // Medium Integrity
               wprintf(L"Medium Process");
              }
              else if (dwIntegrityLevel >= SECURITY_MANDATORY_HIGH_RID)
              {
               // High Integrity
               wprintf(L"High Integrity Process");
              }
              else if (dwIntegrityLevel >= SECURITY_MANDATORY_SYSTEM_RID)
              {
               // System Integrity
               wprintf(L"System Integrity Process");
              }
              */
                        }
                        LocalFree(pTIL);
                    }
                }
            }
            CloseHandle(hToken);
        }
    }
    if (ret)
        *integrityLevel = dwIntegrityLevel;
    else
        *integrityLevel = 0;
    return ret;
}

LONG SalRegQueryValue(HKEY hKey, LPCSTR lpSubKey, LPSTR lpData, PLONG lpcbData)
{
    DWORD dataBufSize = lpData == NULL || lpcbData == NULL ? 0 : *lpcbData;
    LONG ret = RegQueryValue(hKey, lpSubKey, lpData, lpcbData);
    if (lpcbData != NULL &&
        (ret == ERROR_MORE_DATA || lpData == NULL && ret == ERROR_SUCCESS))
    {
        (*lpcbData)++; // proactively ask for a possible extra null terminator
    }
    if (ret == ERROR_SUCCESS && lpData != NULL)
    {
        if (*lpcbData < 1 || ((char*)lpData)[*lpcbData - 1] != 0)
        {
            if ((DWORD)*lpcbData < dataBufSize) // only values of REG_SZ and REG_EXPAND_SZ type reach this point, so one null terminator is enough
            {
                ((char*)lpData)[*lpcbData] = 0;
                (*lpcbData)++;
            }
            else // not enough room for the null terminator in the buffer
            {
                (*lpcbData)++; // request the necessary null terminator
                return ERROR_MORE_DATA;
            }
        }
    }
    return ret;
}

LONG SalRegQueryValueEx(HKEY hKey, LPCSTR lpValueName, LPDWORD lpReserved,
                        LPDWORD lpType, LPBYTE lpData, LPDWORD lpcbData)
{
    DWORD dataBufSize = lpData == NULL ? 0 : *lpcbData;
    DWORD type = REG_NONE;
    LONG ret = RegQueryValueEx(hKey, lpValueName, lpReserved, &type, lpData, lpcbData);
    if (lpType != NULL)
        *lpType = type;
    if (type == REG_SZ || type == REG_MULTI_SZ || type == REG_EXPAND_SZ)
    {
        if (hKey != HKEY_PERFORMANCE_DATA &&
            lpcbData != NULL &&
            (ret == ERROR_MORE_DATA || lpData == NULL && ret == ERROR_SUCCESS))
        {
            (*lpcbData) += type == REG_MULTI_SZ ? 2 : 1; // proactively ask for the possible extra null terminator(s)
            return ret;
        }
        if (ret == ERROR_SUCCESS && lpData != NULL)
        {
            if (*lpcbData < 1 || ((char*)lpData)[*lpcbData - 1] != 0)
            {
                if (*lpcbData < dataBufSize)
                {
                    ((char*)lpData)[*lpcbData] = 0;
                    (*lpcbData)++;
                }
                else // not enough room for the null terminator in the buffer
                {
                    (*lpcbData) += type == REG_MULTI_SZ ? 2 : 1; // request the necessary null terminator(s)
                    return ERROR_MORE_DATA;
                }
            }
            if (type == REG_MULTI_SZ && (*lpcbData < 2 || ((char*)lpData)[*lpcbData - 2] != 0))
            {
                if (*lpcbData < dataBufSize)
                {
                    ((char*)lpData)[*lpcbData] = 0;
                    (*lpcbData)++;
                }
                else // not enough room for the second null terminator in the buffer
                {
                    (*lpcbData)++; // request the necessary null terminator
                    return ERROR_MORE_DATA;
                }
            }
        }
    }
    return ret;
}

//******************************************************************************
//
// SalRegQueryValueExW8 / SalRegSetValueExW8
//
// W-API registry string I/O with UTF-8 payload (feature 004, research R9).
// REG_SZ/REG_EXPAND_SZ/REG_MULTI_SZ data crosses this boundary as UTF-8 and is
// stored in the registry's native UTF-16 - so values written by older (ANSI)
// versions load correctly with no migration, and any Unicode path round-trips.
// Termination is guaranteed like in SalRegQueryValueEx. Value names are
// expected to be ASCII/UTF-8 (core-controlled).
//

LONG SalRegQueryValueExW8(HKEY hKey, LPCSTR lpValueName, LPDWORD lpType,
                          LPBYTE lpData, LPDWORD lpcbData)
{
    // a value name may have up to 16,383 characters: one that does not fit the stack buffer goes
    // to the heap (feature 174 - the export of such a value failed with ERROR_INVALID_PARAMETER)
    WCHAR nameW[512];
    struct CFreeName
    {
        WCHAR* P;
        ~CFreeName() { free(P); }
    } nameHeap = {NULL};
    const WCHAR* name = NULL;
    if (lpValueName != NULL)
    {
        if (SalU8ToW(lpValueName, -1, nameW, _countof(nameW)) != 0)
            name = nameW;
        else if ((nameHeap.P = SalU8ToWAlloc(lpValueName)) != NULL)
            name = nameHeap.P;
        else
            return ERROR_INVALID_PARAMETER;
    }

    DWORD type = REG_NONE;
    DWORD wsize = 0;
    LONG ret = RegQueryValueExW(hKey, name, NULL, &type, NULL, &wsize);
    if (lpType != NULL)
        *lpType = type;
    if (ret != ERROR_SUCCESS)
        return ret;

    if (type == REG_SZ || type == REG_EXPAND_SZ || type == REG_MULTI_SZ)
    {
        DWORD walloc = wsize + 2 * sizeof(WCHAR); // room for possibly missing terminator(s)
        WCHAR* wbuf = (WCHAR*)malloc(walloc);
        if (wbuf == NULL)
            return ERROR_NOT_ENOUGH_MEMORY;
        DWORD rsize = wsize;
        ret = RegQueryValueExW(hKey, name, NULL, NULL, (BYTE*)wbuf, &rsize);
        if (ret != ERROR_SUCCESS)
        {
            free(wbuf);
            return ret;
        }
        int wlen = rsize / sizeof(WCHAR);
        while (wlen > 0 && wbuf[wlen - 1] == 0)
            wlen--; // strip stored terminators, we add our own below
        int terminators = type == REG_MULTI_SZ ? 2 : 1;
        wbuf[wlen] = 0;
        if (type == REG_MULTI_SZ)
            wbuf[wlen + 1] = 0;

        // SalWToU8 instead of a lenient WinAPI call (feature 066): a stored
        // path carrying an unpaired surrogate must come back as WTF-8, not
        // with U+FFFD baked in; for valid Unicode values the bytes are
        // identical. SalWToU8 counts one extra terminator of its own - the
        // value's terminator(s) are already among the converted units.
        int needed = SalWToU8(wbuf, wlen + terminators, NULL, 0) - 1;
        if (needed <= 0)
        {
            free(wbuf);
            return ERROR_INVALID_DATA;
        }
        if (lpData == NULL)
        {
            if (lpcbData != NULL)
                *lpcbData = needed;
            free(wbuf);
            return ERROR_SUCCESS;
        }
        if (lpcbData == NULL || *lpcbData < (DWORD)needed)
        {
            if (lpcbData != NULL)
                *lpcbData = needed;
            free(wbuf);
            return ERROR_MORE_DATA;
        }
        char* u8 = (char*)malloc(needed + 1); // + SalWToU8's own terminator
        if (u8 == NULL)
        {
            free(wbuf);
            return ERROR_NOT_ENOUGH_MEMORY;
        }
        if (SalWToU8(wbuf, wlen + terminators, u8, needed + 1) == 0)
        {
            free(u8);
            free(wbuf);
            return ERROR_INVALID_DATA;
        }
        memcpy(lpData, u8, needed);
        free(u8);
        *lpcbData = needed;
        free(wbuf);
        return ERROR_SUCCESS;
    }

    // non-string types: raw passthrough
    if (lpData == NULL)
    {
        if (lpcbData != NULL)
            *lpcbData = wsize;
        return ERROR_SUCCESS;
    }
    return RegQueryValueExW(hKey, name, NULL, NULL, lpData, lpcbData);
}

LONG SalRegSetValueExW8(HKEY hKey, LPCSTR lpValueName, DWORD type,
                        CONST BYTE* lpData, DWORD cbData)
{
    // a value name may have up to 16,383 characters: one that does not fit the stack buffer goes
    // to the heap (feature 174 - the export of such a value failed with ERROR_INVALID_PARAMETER)
    WCHAR nameW[512];
    struct CFreeName
    {
        WCHAR* P;
        ~CFreeName() { free(P); }
    } nameHeap = {NULL};
    const WCHAR* name = NULL;
    if (lpValueName != NULL)
    {
        if (SalU8ToW(lpValueName, -1, nameW, _countof(nameW)) != 0)
            name = nameW;
        else if ((nameHeap.P = SalU8ToWAlloc(lpValueName)) != NULL)
            name = nameHeap.P;
        else
            return ERROR_INVALID_PARAMETER;
    }

    if ((type == REG_SZ || type == REG_EXPAND_SZ || type == REG_MULTI_SZ) &&
        lpData != NULL && cbData > 0)
    {
        // WTF-8-aware probe + conversion (feature 066): a path value carrying
        // an unpaired surrogate must be stored as its true UTF-16 - a raw
        // MB_ERR_INVALID_CHARS probe would misroute it into the ANSI branch
        // and corrupt it on save
        int wlen = SalU8ToW((const char*)lpData, cbData, NULL, 0); // converted units + 1
        if (wlen > 0)
        {
            WCHAR* wbuf = (WCHAR*)malloc(wlen * sizeof(WCHAR));
            if (wbuf == NULL)
                return ERROR_NOT_ENOUGH_MEMORY;
            if (SalU8ToW((const char*)lpData, cbData, wbuf, wlen) == 0)
            { // cannot happen (sized above); keep the fail-safe honest
                free(wbuf);
                return ERROR_INVALID_DATA;
            }
            LONG ret = RegSetValueExW(hKey, name, 0, type, (CONST BYTE*)wbuf,
                                      (wlen - 1) * sizeof(WCHAR)); // exclude the added terminator
            free(wbuf);
            return ret;
        }
        { // transitional tolerance: a not-yet-migrated caller passed ANSI bytes; feature 464: decoded
            // like SalLegacyToU8Alloc decodes names (equal to CP_ACP unless the code page is UTF-8,
            // where the bytes are the system locale's legacy code page, never U+FFFD)
            int alen = SalAcpToWDisplay((const char*)lpData, cbData, NULL, 0);
            if (alen <= 0)
                return ERROR_INVALID_DATA;
            WCHAR* wbuf = (WCHAR*)malloc(alen * sizeof(WCHAR));
            if (wbuf == NULL)
                return ERROR_NOT_ENOUGH_MEMORY;
            if (SalAcpToWDisplay((const char*)lpData, cbData, wbuf, alen) != alen)
            {
                free(wbuf);
                return ERROR_INVALID_DATA;
            }
            LONG ret = RegSetValueExW(hKey, name, 0, type, (CONST BYTE*)wbuf, alen * sizeof(WCHAR));
            free(wbuf);
            return ret;
        }
    }
    return RegSetValueExW(hKey, name, 0, type, lpData, cbData);
}

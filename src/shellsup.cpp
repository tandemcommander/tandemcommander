// SPDX-FileCopyrightText: 2023 Open Salamander Authors
// SPDX-License-Identifier: GPL-2.0-or-later
// CommentsTranslationProject: TRANSLATED

#include "precomp.h"

#include "menu.h"
#include "cfgdlg.h"
#include "plugins.h"
#include "fileswnd.h"
#include "mainwnd.h"
#include "snooper.h"
#include "shellib.h"
#include "salclip.h"
#include "salexactpath.h" // feature 523: a clipboard path names the same item in the receiver
#include "pack.h"
extern "C"
{
#include "shexreg.h"
}
#include "salshlib.h"
#include "tasklist.h"
#include "salshelllink.h" // feature 194
#include "salnamerun.h"   // feature 261
#include "saluncserver.h" // feature 284
#include "saltreeview.h"  // feature 454
//#include "drivelst.h"

// a text the shell extension shows (feature 546): an extension left from an older version reads it in the
// code page, the present one tries UTF-8 first - so the code page as long as it holds every letter, else UTF-8
static void CopyTextForShellExt(char (&buf)[300], int resID)
{
    if (!SalWToACPLossless(LoadStrW(resID), -1, buf, _countof(buf)))
    {
        lstrcpyn(buf, LoadStrU8(resID), _countof(buf));
        SalU8TrimIncompleteTail(buf);
    }
}

//
// ****************************************************************************
// UseOwnRutine
//

BOOL UseOwnRutine(IDataObject* pDataObject)
{
    return DropSourcePanel != NULL ||            // either it is being dragged from us
           OurClipDataObject ||                  // or it is ours on the clipboard
           IsExactPathsDataObject(pDataObject); // or it is dragged from a Find window or another instance with exact paths (542)
}

//
// ****************************************************************************
// MouseConfirmDrop
//

BOOL MouseConfirmDrop(DWORD& effect, DWORD& defEffect, DWORD& grfKeyState)
{
    HMENU menu = CreatePopupMenu();
    if (menu != NULL)
    {
        /* used by the export_mnu.py script, which generates salmenu.mnu for Translator
   keep synchronized with the AppendMenu() calls below...
MENU_TEMPLATE_ITEM MouseDropMenu1[] =
{
	{MNTT_PB, 0
	{MNTT_IT, IDS_DROPMOVE
	{MNTT_IT, IDS_DROPCOPY
	{MNTT_IT, IDS_DROPLINK
	{MNTT_IT, IDS_DROPCANCEL
	{MNTT_PE, 0
};
MENU_TEMPLATE_ITEM MouseDropMenu2[] =
{
	{MNTT_PB, 0
	{MNTT_IT, IDS_DROPUNKNOWN
	{MNTT_IT, IDS_DROPCANCEL
	{MNTT_PE, 0
};
*/
        DWORD cmd = 4;
        char *item1 = NULL, *item2 = NULL, *item3 = NULL, *item4 = NULL;
        if (effect & DROPEFFECT_MOVE)
            item1 = LoadStrU8(IDS_DROPMOVE);
        if (effect & DROPEFFECT_COPY)
            item2 = LoadStrU8(IDS_DROPCOPY);
        if (effect & DROPEFFECT_LINK)
            item3 = LoadStrU8(IDS_DROPLINK);
        if (item1 == NULL && item2 == NULL && item3 == NULL)
            item4 = LoadStrU8(IDS_DROPUNKNOWN);

        if ((item1 == NULL || SalAppendMenuU8(menu, MF_ENABLED | MF_STRING, 1, item1)) &&
            (item2 == NULL || SalAppendMenuU8(menu, MF_ENABLED | MF_STRING, 2, item2)) &&
            (item3 == NULL || SalAppendMenuU8(menu, MF_ENABLED | MF_STRING, 3, item3)) &&
            (item4 == NULL || SalAppendMenuU8(menu, MF_ENABLED | MF_STRING | MF_DEFAULT,
                                         4, item4)) &&
            SalAppendMenuU8(menu, MF_SEPARATOR, 0, NULL) &&
            SalAppendMenuU8(menu, MF_ENABLED | MF_STRING | MF_DEFAULT, 5, LoadStrU8(IDS_DROPCANCEL)))
        {
            int defItem = 0;
            if (item1 != NULL && (defEffect & DROPEFFECT_MOVE))
                defItem = 1;
            if (item2 != NULL && (defEffect & DROPEFFECT_COPY))
                defItem = 2;
            if (item3 != NULL && (defEffect & DROPEFFECT_LINK))
                defItem = 3;
            if (defItem != 0)
            {
                MENUITEMINFO item;
                memset(&item, 0, sizeof(item));
                item.cbSize = sizeof(item);
                item.fMask = MIIM_STATE;
                item.fState = MFS_DEFAULT | MFS_ENABLED;
                SalSetMenuItemInfoU8(menu, defItem, FALSE, &item);
            }
            POINT p;
            GetCursorPos(&p);
            cmd = TrackPopupMenuEx(menu, TPM_RETURNCMD | TPM_LEFTALIGN | TPM_LEFTBUTTON, p.x, p.y, MainWindow->HWindow, NULL);
        }
        DestroyMenu(menu);
        switch (cmd)
        {
        case 1: // move
        {
            effect = defEffect = DROPEFFECT_MOVE;
            grfKeyState = 0;
            break;
        }

        case 2: // copy
        {
            effect = defEffect = DROPEFFECT_COPY;
            grfKeyState = 0;
            break;
        }

        case 3: // link
        {
            effect = defEffect = DROPEFFECT_LINK;
            grfKeyState = MK_SHIFT | MK_CONTROL;
            break;
        }

        case 0: // ESC
        case 5:
            return FALSE; // cancel
        }
    }
    return TRUE;
}

//
// ****************************************************************************
// DoCopyMove
//

BOOL DoCopyMove(BOOL copy, char* targetDir, CCopyMoveData* data, void* param)
{
    CFilesWindow* panel = (CFilesWindow*)param;

    CTmpDropData* tmp = new CTmpDropData;
    if (tmp != NULL)
    {
        tmp->Copy = copy;
        strcpy(tmp->TargetPath, targetDir);
        tmp->Data = data;
        PostMessage(panel->HWindow, WM_USER_DROPCOPYMOVE, (WPARAM)tmp, 0);
        return TRUE;
    }
    else
    {
        DestroyCopyMoveData(data);
        return FALSE;
    }
}

//
// ****************************************************************************
// DoDragDropOper
//

void DoDragDropOper(BOOL copy, BOOL toArchive, const char* archiveOrFSName, const char* archivePathOrUserPart,
                    CDragDropOperData* data, void* param)
{
    CFilesWindow* panel = (CFilesWindow*)param;
    CTmpDragDropOperData* tmp = new CTmpDragDropOperData;
    if (tmp != NULL)
    {
        tmp->Copy = copy;
        tmp->ToArchive = toArchive;
        BOOL ok = TRUE;
        if (archiveOrFSName == NULL)
        {
            if (toArchive)
            {
                if (panel->Is(ptZIPArchive))
                    archiveOrFSName = panel->GetZIPArchive();
                else
                {
                    TRACE_E("DoDragDropOper(): unexpected type of drop panel (should be archive)!");
                    ok = FALSE;
                }
            }
            else
            {
                if (panel->Is(ptPluginFS))
                    archiveOrFSName = panel->GetPluginFS()->GetPluginFSName();
                else
                {
                    TRACE_E("DoDragDropOper(): unexpected type of drop panel (should be FS)!");
                    ok = FALSE;
                }
            }
        }
        if (ok)
        {
            // feature 097: a name that does not fit is never cut (the operation would pack into, or
            // delete, whatever file has the cut name); the panel shows the message instead. Feature 160:
            // the archive's name is kept whole (the packer and the plug-in decide whether they take
            // it, as for every other route since 097); feature 528: so is the path inside the archive or of
            // the file system
            tmp->ArchiveOrFSName = DupStr(archiveOrFSName);
            tmp->ArchivePathOrUserPart = DupStr(archivePathOrUserPart);
            if (tmp->ArchiveOrFSName == NULL || tmp->ArchivePathOrUserPart == NULL)
            {
                TRACE_E(LOW_MEMORY);
                ok = FALSE;
            }
        }
        if (ok)
        {
            tmp->Data = data;
            PostMessage(panel->HWindow, WM_USER_DROPTOARCORFS, (WPARAM)tmp, 0);
            data = NULL;
            tmp = NULL;
        }
    }
    else
        TRACE_E(LOW_MEMORY);
    if (tmp != NULL)
        delete tmp;
    if (data != NULL)
        delete data;
}

//
// ****************************************************************************
// DoGetFSToFSDropEffect
//

void DoGetFSToFSDropEffect(const char* srcFSPath, const char* tgtFSPath,
                           DWORD allowedEffects, DWORD keyState,
                           DWORD* dropEffect, void* param)
{
    CFilesWindow* panel = (CFilesWindow*)param;
    DWORD orgEffect = *dropEffect;
    if (panel->Is(ptPluginFS) && panel->GetPluginFS()->NotEmpty())
    {
        panel->GetPluginFS()->GetDropEffect(srcFSPath, tgtFSPath, allowedEffects,
                                            keyState, dropEffect);
    }

    // if the FS did not respond or returned nonsense, give priority to Copy
    if (*dropEffect != DROPEFFECT_COPY && *dropEffect != DROPEFFECT_MOVE &&
        *dropEffect != DROPEFFECT_NONE)
    {
        *dropEffect = orgEffect;
        if ((*dropEffect & DROPEFFECT_COPY) != 0)
            *dropEffect = DROPEFFECT_COPY;
        else
        {
            if ((*dropEffect & DROPEFFECT_MOVE) != 0)
                *dropEffect = DROPEFFECT_MOVE;
            else
                *dropEffect = DROPEFFECT_NONE; // drop target error
        }
    }
}

//
// ****************************************************************************
// GetCurrentDir
//

// feature 454 (FR-033): the folder a drop goes to in a tree when no folder row takes it - the
// folder of the row 'index' (an item dropped onto itself: a copy beside it), else (-1: no row
// marked) the focused folder or the focused file's folder; the panel path outside a tree. NULL =
// the path does not fit (no target, never cut).
static const char* TreeDropFolder(CFilesWindow* panel, int index)
{
    if (!panel->IsTreeActive())
        return panel->GetPath();
    int total = panel->Dirs->Count + panel->Files->Count;
    BOOL ok;
    if (index >= 0 && index < total)
    {
        const CFileData* f = index < panel->Dirs->Count ? &panel->Dirs->At(index) : &panel->Files->At(index - panel->Dirs->Count);
        ok = panel->TreeItemFolder(f, panel->DropPath, SAL_MAX_PATH_UTF8);
    }
    else
        ok = panel->TreeTargetFolder(panel->DropPath, SAL_MAX_PATH_UTF8);
    return ok ? panel->DropPath : NULL;
}

// feature 454 (review 14): the folder row 'index' of a tree holds every item dragged from this panel
// (the selection, else the focused item) - a drop there would move them into the folder they are in
static BOOL TreeDropOnOwnFolder(CFilesWindow* panel, int index)
{
    if (!panel->IsTreeActive() || index < 0 || index >= panel->Dirs->Count)
        return FALSE;
    const CFileData* folder = &panel->Dirs->At(index);
    int total = panel->Dirs->Count + panel->Files->Count;
    auto itemAt = [panel](int i) -> const CFileData*
    { return i < panel->Dirs->Count ? &panel->Dirs->At(i) : &panel->Files->At(i - panel->Dirs->Count); };
    if (panel->GetSelCount() == 0)
    {
        int c = panel->GetCaretIndex();
        if (c < 0 || c >= total)
            return FALSE;
        const CFileData* f = itemAt(c);
        return SalTreeIsParentOf(folder->Name, folder->NameLen, f->Name, f->NameLen);
    }
    BOOL any = FALSE;
    for (int i = 0; i < total; i++)
    {
        if (panel->GetSel(i) == 0)
            continue;
        const CFileData* f = itemAt(i);
        if (!SalTreeIsParentOf(folder->Name, folder->NameLen, f->Name, f->NameLen))
            return FALSE;
        any = TRUE;
    }
    return any;
}

const char* GetCurrentDir(POINTL& pt, void* param, DWORD* effect, BOOL rButton, BOOL& isTgtFile,
                          DWORD keyState, int& tgtType, int srcType)
{
    CFilesWindow* panel = (CFilesWindow*)param;
    isTgtFile = FALSE; // drop target is not a file yet -> we can still handle the operation ourselves
    int treeFileRow = -1; // feature 454: a drop on a plain file row of a tree goes into that file's folder
    tgtType = idtttWindows;
    RECT r;
    GetWindowRect(panel->GetListBoxHWND(), &r);
    int index = panel->GetIndex(pt.x - r.left, pt.y - r.top);
    if (panel->Is(ptZIPArchive) || panel->Is(ptPluginFS))
    {
        if (panel->Is(ptZIPArchive))
        {
            int format = PackerFormatConfig.PackIsArchive(panel->GetZIPArchive());
            if (format != 0) // we have found a supported archive
            {
                format--;
                if (PackerFormatConfig.CanPack(format) && // feature 084: and its packer program is found
                        (*effect & (DROPEFFECT_MOVE | DROPEFFECT_COPY)) != 0 || // Edit available? + is the effect copy or move?
                    index == 0 && panel->Dirs->Count > 0 && strcmp(panel->Dirs->At(0).Name, "..") == 0 &&
                        (panel->GetZIPPath()[0] == 0 || panel->GetZIPPath()[0] == '\\' && panel->GetZIPPath()[1] == 0)) // drop onto a disk path
                {
                    tgtType = idtttArchive;
                    DWORD origEffect = *effect;
                    *effect &= (DROPEFFECT_MOVE | DROPEFFECT_COPY); // trim the effect to copy+move

                    if (index >= 0 && index < panel->Dirs->Count) // drop on a directory
                    {
                        panel->SetDropTarget(index);
                        int l = (int)strlen(panel->GetZIPPath());
                        memcpy(panel->DropPath, panel->GetZIPPath(), l);
                        if (index == 0 && strcmp(panel->Dirs->At(index).Name, "..") == 0)
                        {
                            if (l > 0 && panel->DropPath[l - 1] == '\\')
                                panel->DropPath[--l] = 0;
                            int backSlash = 0;
                            if (l == 0) // drop-path will be a drive (".." leads out of the archive)
                            {
                                tgtType = idtttWindows;
                                *effect = origEffect;
                                l = (int)strlen(panel->GetZIPArchive());
                                memcpy(panel->DropPath, panel->GetZIPArchive(), l);
                                backSlash = 1;
                            }
                            char* s = panel->DropPath + l;
                            while (--s >= panel->DropPath && *s != '\\')
                                ;
                            if (s > panel->DropPath)
                                *(s + backSlash) = 0;
                            else
                                panel->DropPath[0] = 0;
                        }
                        else
                        {
                            if (l > 0 && panel->DropPath[l - 1] != '\\')
                                panel->DropPath[l++] = '\\';
                            if (l + panel->Dirs->At(index).NameLen >= SAL_MAX_PATH_UTF8) // feature 528: the packer judges the length
                            {
                                TRACE_E("GetCurrentDir(): too long file name!");
                                tgtType = idtttWindows;
                                panel->SetDropTarget(-1); // hide the marker
                                return NULL;
                            }
                            strcpy(panel->DropPath + l, panel->Dirs->At(index).Name);
                        }
                        return panel->DropPath;
                    }
                    else
                    {
                        panel->SetDropTarget(-1); // hide the marker
                        return panel->GetZIPPath();
                    }
                }
            }
        }
        else
        {
            if (panel->GetPluginFS()->NotEmpty())
            {
                if (srcType == 2 /* FS */) // drag&drop from FS to FS (any FS among themselves, restrictions only in CPluginFSInterfaceAbstract::CopyOrMoveFromFS)
                {
                    tgtType = idtttFullPluginFSPath;
                    int l = (int)strlen(panel->GetPluginFS()->GetPluginFSName());
                    memcpy(panel->DropPath, panel->GetPluginFS()->GetPluginFSName(), l);
                    panel->DropPath[l++] = ':';
                    if (index >= 0 && index < panel->Dirs->Count) // drop on a directory
                    {
                        if (panel == DropSourcePanel) // drag&drop within a single panel
                        {
                            if (panel->GetSelCount() == 0 &&
                                    index == panel->GetCaretIndex() ||
                                panel->GetSel(index) != 0)
                            {                             // directory onto itself
                                panel->SetDropTarget(-1); // hide the marker (the copy goes to the active directory, not the focused subdirectory)
                                if (!rButton && (keyState & (MK_CONTROL | MK_SHIFT | MK_ALT)) == 0)
                                {
                                    tgtType = idtttWindows;
                                    return NULL; // without modifiers, the stop cursor remains (prevents accidental copying into the current directory)
                                }
                                if (effect != NULL)
                                    *effect &= ~DROPEFFECT_MOVE;
                                if (panel->GetPluginFS()->GetCurrentPath(panel->DropPath + l, SAL_MAX_PATH_UTF8 - l))
                                    return panel->DropPath;
                                else
                                {
                                    tgtType = idtttWindows;
                                    return NULL;
                                }
                            }
                        }

                        if (panel->GetPluginFS()->GetFullName(panel->Dirs->At(index),
                                                              (index == 0 && strcmp(panel->Dirs->At(0).Name, "..") == 0) ? 2 : 1,
                                                              panel->DropPath + l,
                                                              panel->GetPluginFS()->SizeFor(SAL_MAX_PATH_UTF8 - l, MAX_PATH)))
                        {
                            if (DropSourcePanel != NULL && DropSourcePanel->Is(ptPluginFS) &&
                                DropSourcePanel->GetPluginFS()->NotEmpty() && effect != NULL)
                            { // the source FS can influence the allowed drop effects
                                DropSourcePanel->GetPluginFS()->GetAllowedDropEffects(1 /* drag-over-fs */, panel->DropPath,
                                                                                      effect);
                            }

                            panel->SetDropTarget(index);
                            return panel->DropPath;
                        }
                    }

                    panel->SetDropTarget(-1);                       // hide the marker
                    if (panel == DropSourcePanel && effect != NULL) // drag&drop within a single panel
                    {
                        if (!rButton && (keyState & (MK_CONTROL | MK_SHIFT | MK_ALT)) == 0)
                        {
                            tgtType = idtttWindows;
                            return NULL; // without modifiers, the stop cursor remains (prevents accidental copying into the current directory)
                        }
                        *effect &= ~DROPEFFECT_MOVE;
                    }
                    if (panel->GetPluginFS()->GetCurrentPath(panel->DropPath + l, SAL_MAX_PATH_UTF8 - l))
                    {
                        if (DropSourcePanel != NULL && DropSourcePanel->Is(ptPluginFS) &&
                            DropSourcePanel->GetPluginFS()->NotEmpty() && effect != NULL)
                        { // the source FS can influence the allowed drop effects
                            DropSourcePanel->GetPluginFS()->GetAllowedDropEffects(1 /* drag-over-fs */, panel->DropPath,
                                                                                  effect);
                        }
                        return panel->DropPath;
                    }
                    else
                    {
                        tgtType = idtttWindows;
                        return NULL;
                    }
                }

                DWORD posEff = 0;
                if (panel->GetPluginFS()->IsServiceSupported(FS_SERVICE_COPYFROMDISKTOFS))
                    posEff |= DROPEFFECT_COPY;
                if (panel->GetPluginFS()->IsServiceSupported(FS_SERVICE_MOVEFROMDISKTOFS))
                    posEff |= DROPEFFECT_MOVE;
                if ((*effect & posEff) != 0)
                {
                    tgtType = idtttPluginFS;
                    *effect &= posEff; // trim the effect to the FS capabilities

                    if (index >= 0 && index < panel->Dirs->Count) // drop on a directory
                    {
                        if (panel->GetPluginFS()->GetFullName(panel->Dirs->At(index),
                                                              (index == 0 && strcmp(panel->Dirs->At(0).Name, "..") == 0) ? 2 : 1,
                                                              panel->DropPath, panel->GetPluginFS()->SizeFor(SAL_MAX_PATH_UTF8, MAX_PATH)))
                        {
                            panel->SetDropTarget(index);
                            return panel->DropPath;
                        }
                    }
                    panel->SetDropTarget(-1); // hide the marker
                    if (panel->GetPluginFS()->GetCurrentPath(panel->DropPath, SAL_MAX_PATH_UTF8))
                        return panel->DropPath;
                    else
                    {
                        tgtType = idtttWindows;
                        return NULL;
                    }
                }
            }
        }
        panel->SetDropTarget(-1); // hide the marker
        return NULL;
    }

    if (index >= 0 && index < panel->Dirs->Count) // drop on a directory
    {
        if (panel == DropSourcePanel) // drag&drop within a single panel
        {
            if (panel->GetSelCount() == 0 &&
                    index == panel->GetCaretIndex() ||
                panel->GetSel(index) != 0)
            {                             // directory onto itself
                panel->SetDropTarget(-1); // hide the marker (the copy/shortcut goes to the active directory, not the focused subdirectory)
                if (!rButton && (keyState & (MK_CONTROL | MK_SHIFT | MK_ALT)) == 0)
                    return NULL; // without modifiers, the stop cursor remains (prevents accidental copying into the current directory)
                if (effect != NULL)
                    *effect &= ~DROPEFFECT_MOVE;
                return TreeDropFolder(panel, index); // feature 454: in a tree the directory's own folder
            }
            if (TreeDropOnOwnFolder(panel, index))
            { // feature 454 (review 14): the folder the dragged items are in - as a drop onto themselves
                if (!rButton && (keyState & (MK_CONTROL | MK_SHIFT | MK_ALT)) == 0)
                {
                    panel->SetDropTarget(-1); // hide the marker
                    return NULL;              // the stop cursor (no move into the folder they are in)
                }
                if (effect != NULL)
                    *effect &= ~DROPEFFECT_MOVE; // a copy beside them, as onto themselves
            }
        }

        if (strcmp(panel->Dirs->At(index).Name, "..") == 0)
        { // feature 284: the `..` of a share's root (listed without a Network plugin too) leads to
            // "\\server\", where nothing can be dropped - no target, the stop cursor
            char uncServerPath[SAL_ROOT_PATH_SIZE];
            if (!Plugins.GetFirstNethoodPluginFSName() &&
                SalUncShareRootServerPath(panel->GetPath(), uncServerPath, _countof(uncServerPath)))
            {
                panel->SetDropTarget(-1); // hide the marker
                return NULL;
            }
        }
        panel->SetDropTarget(index);
        int l = (int)strlen(panel->GetPath());
        memcpy(panel->DropPath, panel->GetPath(), l);
        if (strcmp(panel->Dirs->At(index).Name, "..") == 0)
        {
            char* s = panel->DropPath + l;
            if (l > 0 && *(s - 1) == '\\')
                s--;
            while (--s > panel->DropPath && *s != '\\')
                ;
            if (s > panel->DropPath)
                *(s + 1) = 0;
        }
        else
        {
            if (panel->GetPath()[l - 1] != '\\')
                panel->DropPath[l++] = '\\';
            if (l + panel->Dirs->At(index).NameLen >= SAL_MAX_PATH_UTF8) // long-path capable (feature 027; DropPath is SAL-sized)
            {
                TRACE_E("GetCurrentDir(): too long file name!");
                panel->SetDropTarget(-1); // hide the marker
                return NULL;
            }
            strcpy(panel->DropPath + l, panel->Dirs->At(index).Name);
        }
        return panel->DropPath;
    }
    else
    {
        if (index >= panel->Dirs->Count && index < panel->Dirs->Count + panel->Files->Count)
        {                                 // drop on a file
            if (panel == DropSourcePanel) // drag&drop within a single panel
            {
                if (panel->GetSelCount() == 0 &&
                        index == panel->GetCaretIndex() ||
                    panel->GetSel(index) != 0)
                {                             // file onto itself
                    panel->SetDropTarget(-1); // hide the marker (the copy/shortcut goes to the active directory, not the focused file)
                    if (!rButton && (keyState & (MK_CONTROL | MK_SHIFT | MK_ALT)) == 0)
                        return NULL; // without modifiers, the stop cursor remains (prevents accidental copying into the current directory)
                    if (effect != NULL)
                        *effect &= ~DROPEFFECT_MOVE;
                    return TreeDropFolder(panel, index); // feature 454: in a tree the file's own folder
                }
            }
            CSalMaxPathBuffer fullName; // long-path capable (feature 012); feature 525: on the heap
            if (fullName.Get() == NULL)
            {
                TRACE_E(LOW_MEMORY);
                panel->SetDropTarget(-1); // hide the marker
                return NULL;
            }
            int l = (int)strlen(panel->GetPath());
            memcpy(fullName, panel->GetPath(), l);
            if (fullName[l - 1] != '\\')
                fullName[l++] = '\\';
            CFileData* file = &(panel->Files->At(index - panel->Dirs->Count));
            if (l + file->NameLen >= SAL_MAX_PATH_UTF8)
            {
                TRACE_E("GetCurrentDir(): too long file name!");
                panel->SetDropTarget(-1); // hide the marker
                return NULL;
            }
            strcpy(fullName + l, file->Name);

            // if it is a shortcut, we need to analyze it
            BOOL linkIsDir = FALSE;  // TRUE -> shortcut to a directory -> ChangePathToDisk
            BOOL linkIsFile = FALSE; // TRUE -> shortcut to a file -> test archive
            // feature 194: a target of any length (DropPath has this size); on the heap - about 96 KB -
            // and only for a shortcut
            struct CLinkTgt
            {
                char* P;
                ~CLinkTgt() { free(P); }
            } linkTgtBuf = {NULL};
            char* linkTgt = NULL;
            if (StrICmp(file->Ext, "lnk") == 0 && // is it not a directory shortcut?
                (linkTgt = linkTgtBuf.P = (char*)malloc(SAL_MAX_PATH_UTF8)) != NULL)
            {
                IShellLinkW* link; // feature 069 (F-P1-25): the wide interface
                // feature 069 (F-P1-25): the wide shell-link interface.  Two
                // defects met here: 'fullName' is UTF-8 and was widened through
                // the code page, so a .lnk under an accented path could not be
                // loaded at all; and IShellLink (the A interface) returned the
                // TARGET in the code page, which the strict SalGetFileAttributes
                // below then rejected - so a shortcut TO an accented directory
                // was taken for a file and Enter did not follow it.  That second
                // case needs no accented .lnk of its own, which makes it the
                // more reachable of the two.
                if (CoCreateInstance(CLSID_ShellLink, NULL,
                                     CLSCTX_INPROC_SERVER, IID_IShellLinkW,
                                     (LPVOID*)&link) == S_OK)
                {
                    IPersistFile* fileInt;
                    if (link->QueryInterface(IID_IPersistFile, (LPVOID*)&fileInt) == S_OK)
                    {
                        // feature 194: the shortcut's own name whole (\\?\ from MAX_PATH characters on -
                        // a UTF-8 name that did not fit MAX_PATH units went to the code-page fallback and
                        // was tried cut) and its target whole or refused (a target of MAX_PATH bytes or
                        // more was not followed)
                        WCHAR* oleName = SalShellLinkLoadNameAlloc(fullName);
                        if (oleName != NULL && fileInt->Load(oleName, STGM_READ) == S_OK &&
                            SalShellLinkGetPathU8(link, linkTgt, SAL_MAX_PATH_UTF8, SLGP_UNCPRIORITY) == NOERROR)
                        {
                            DWORD attr = SalGetFileAttributes(linkTgt);
                            if (attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_DIRECTORY))
                                linkIsDir = TRUE;
                            else
                                linkIsFile = TRUE;
                        }
                        free(oleName);
                        fileInt->Release();
                    }
                    link->Release();
                }
            }
            if (linkIsDir) // link points to a directory, the path is fine, switch to it
            {
                panel->SetDropTarget(index);
                strcpy(panel->DropPath, linkTgt);
                return panel->DropPath;
            }

            int format = PackerFormatConfig.PackIsArchive(linkIsFile ? linkTgt : fullName.Get());
            if (format != 0) // found a supported archive
            {
                format--;
                if (PackerFormatConfig.CanPack(format) && // is edit available? (feature 084: with its packer program found)
                    (*effect & (DROPEFFECT_MOVE | DROPEFFECT_COPY)) != 0)
                {
                    tgtType = idtttArchiveOnWinPath;
                    *effect &= (DROPEFFECT_MOVE | DROPEFFECT_COPY); // trim the effect to copy+move
                    panel->SetDropTarget(index);
                    strcpy(panel->DropPath, linkIsFile ? linkTgt : fullName.Get());
                    return panel->DropPath;
                }
                panel->SetDropTarget(-1); // hide the marker
                return NULL;
            }

            if (HasDropTarget(fullName))
            {
                isTgtFile = TRUE; // drop target file -> must be handled by the shell
                panel->SetDropTarget(index);
                strcpy(panel->DropPath, fullName);
                return panel->DropPath;
            }
            treeFileRow = index;
        }
        panel->SetDropTarget(-1); // hide the marker
    }

    if (panel == DropSourcePanel && effect != NULL) // drag&drop within a single panel
    {
        if (!rButton && (keyState & (MK_CONTROL | MK_SHIFT | MK_ALT)) == 0)
            return NULL; // without modifiers, the stop cursor remains (prevents accidental copying into the current directory)
        *effect &= ~DROPEFFECT_MOVE;
    }
    // feature 454 (FR-033, FR-034): in a tree a drop on a plain file row goes into that file's folder;
    // on empty space where new items go - the focused folder, or the focused file's folder
    return TreeDropFolder(panel, treeFileRow);
}

const char* GetCurrentDirClipboard(POINTL& pt, void* param, DWORD* effect, BOOL rButton,
                                   BOOL& isTgtFile, DWORD keyState, int& tgtType, int srcType)
{ // simpler version of the previous one for "paste" from the clipboard
    CFilesWindow* panel = (CFilesWindow*)param;
    isTgtFile = FALSE;
    tgtType = idtttWindows;
    if (panel->Is(ptZIPArchive) || panel->Is(ptPluginFS)) // not into archives or FS yet
    {
        //    if (panel->Is(ptZIPArchive)) tgtType = idtttArchive;
        //    else tgtType = idtttPluginFS;
        return NULL;
    }
    return panel->DropPath;
}

//
// ****************************************************************************
// DropEnd
//

int CountNumberOfItemsOnPath(const char* path)
{
    // feature 525: the whole path (cut at 269 bytes: the items of a long path counted as 0, or those
    // of the folder named like its prefix)
    CSalHeapString mask;
    if (!mask.Copy(path, 5))
        return 0;
    char* s = mask.Get();
    if (SalPathAppend(s, "*.*", mask.Size()))
    {
        // feature 069 (F-P1-21): 's' is a UTF-8 panel path, so the ANSI enumeration returned
        // nothing for every non-ASCII path and the post-operation refresh
        // decision was made on a count of 0.  Only the count is used, so the
        // names need no conversion here.
        WIN32_FIND_DATAW fileData;
        HANDLE search = SalFindFirstFile(s, &fileData); // registers with HANDLES itself
        if (search != INVALID_HANDLE_VALUE)
        {
            int num = 0;
            do
            {
                num++;
            } while (SalFindNextFile(search, &fileData));
            HANDLES(FindClose(search));
            return num;
        }
    }
    return 0;
}

void DropEnd(BOOL drop, BOOL shortcuts, void* param, BOOL ownRutine, BOOL isFakeDataObject, int tgtType)
{
    CFilesWindow* panel = (CFilesWindow*)param;
    if (drop && GetActiveWindow() == NULL)
        SetForegroundWindow(MainWindow->HWindow);
    // feature 244: a drag from an archive or a plug-in FS (a fake data object) posts its operation to
    // the source panel, which must still show what was dragged - its quick search ends after it
    if (drop)
        MainWindow->FocusPanel(panel, FALSE, isFakeDataObject);

    panel->SetDropTarget(-1); // hide the marker
    if (tgtType == idtttWindows &&
        !isFakeDataObject && (!ownRutine || shortcuts) && drop && // refresh panels
        (!MainWindow->LeftPanel->AutomaticRefresh ||
         !MainWindow->RightPanel->AutomaticRefresh ||
         MainWindow->LeftPanel->GetNetworkDrive() ||
         MainWindow->RightPanel->GetNetworkDrive()))
    {
        BOOL again = TRUE; // keep loading while files are still appearing
        int numLeft = MainWindow->LeftPanel->NumberOfItemsInCurDir;
        int numRight = MainWindow->RightPanel->NumberOfItemsInCurDir;
        while (again)
        {
            again = FALSE;
            Sleep(shortcuts ? 333 : 1000); // they run in another thread, give them time

            if ((!MainWindow->LeftPanel->AutomaticRefresh || MainWindow->LeftPanel->GetNetworkDrive()) &&
                MainWindow->LeftPanel->Is(ptDisk))
            {
                int newNum = CountNumberOfItemsOnPath(MainWindow->LeftPanel->GetPath());
                again |= newNum != numLeft;
                numLeft = newNum;
            }
            if ((!MainWindow->RightPanel->AutomaticRefresh || MainWindow->RightPanel->GetNetworkDrive()) &&
                MainWindow->RightPanel->Is(ptDisk))
            {
                int newNum = CountNumberOfItemsOnPath(MainWindow->RightPanel->GetPath());
                again |= newNum != numRight;
                numRight = newNum;
            }
        }

        // let the panels refresh
        HANDLES(EnterCriticalSection(&TimeCounterSection));
        int t1 = MyTimeCounter++;
        int t2 = MyTimeCounter++;
        HANDLES(LeaveCriticalSection(&TimeCounterSection));
        if (!MainWindow->LeftPanel->AutomaticRefresh || MainWindow->LeftPanel->GetNetworkDrive())
            PostMessage(MainWindow->LeftPanel->HWindow, WM_USER_REFRESH_DIR, 0, t1);
        if (!MainWindow->RightPanel->AutomaticRefresh || MainWindow->RightPanel->GetNetworkDrive())
            PostMessage(MainWindow->RightPanel->HWindow, WM_USER_REFRESH_DIR, 0, t2);
        MainWindow->RefreshDiskFreeSpace();
    }
}

void EnterLeaveDrop(BOOL enter, void* param)
{
    CFilesWindow* panel = (CFilesWindow*)param;
    if (enter)
        panel->DragEnter();
    else
        panel->DragLeave();
}

//
// ****************************************************************************
// SetClipCutCopyInfo
//

void SetClipCutCopyInfo(HWND hwnd, BOOL copy, BOOL salObject)
{
    UINT cfPrefDrop = RegisterClipboardFormat(CFSTR_PREFERREDDROPEFFECT);
    UINT cfSalDataObject = RegisterClipboardFormat(SALCF_IDATAOBJECT);
    HANDLE effect = NOHANDLES(GlobalAlloc(GMEM_MOVEABLE | GMEM_DDESHARE, sizeof(DWORD)));
    HANDLE effect2 = NOHANDLES(GlobalAlloc(GMEM_MOVEABLE | GMEM_DDESHARE, sizeof(DWORD)));
    if (effect != NULL && effect2 != NULL)
    {
        DWORD* ef = (DWORD*)HANDLES(GlobalLock(effect));
        if (ef != NULL)
        {
            *ef = copy ? (DROPEFFECT_COPY | DROPEFFECT_LINK) : DROPEFFECT_MOVE;
            HANDLES(GlobalUnlock(effect));
            if (OpenClipboard(hwnd))
            {
                if (SetClipboardData(cfPrefDrop, effect) == NULL)
                    NOHANDLES(GlobalFree(effect));
                if (!salObject || SetClipboardData(cfSalDataObject, effect2) == NULL)
                    NOHANDLES(GlobalFree(effect2));
                CloseClipboard();
            }
            else
            {
                TRACE_E("OpenClipboard() has failed!");
                NOHANDLES(GlobalFree(effect));
                NOHANDLES(GlobalFree(effect2));
            }
        }
        else
        {
            NOHANDLES(GlobalFree(effect));
            NOHANDLES(GlobalFree(effect2));
        }
    }
}

// feature 027: TRUE when any selected item's full name reaches MAX_PATH WCHARs --
// the shell "copy"/"cut" verb route (ParseDisplayName) cannot represent such
// paths and would silently place nothing on the clipboard
static BOOL ClipboardSelectionNeedsLongPathData(CFilesWindow* panel, int* indexes, int count)
{
    const char* path = panel->GetPath();
    int pathLen = (int)strlen(path);
    BOOL pathHasBackslash = pathLen > 0 && path[pathLen - 1] == '\\';
    int i;
    for (i = 0; i < count; i++)
    {
        int idx = indexes[i];
        CFileData* f = (idx < panel->Dirs->Count) ? &panel->Dirs->At(idx) : &panel->Files->At(idx - panel->Dirs->Count);
        int u8Len = pathLen + (pathHasBackslash ? 0 : 1) + (int)f->NameLen;
        if (u8Len < MAX_PATH)
            continue; // the UTF-8 byte length bounds the WCHAR length from above
        char* full = (char*)malloc(u8Len + 1);
        if (full == NULL)
            return FALSE; // low memory: keep the legacy route
        sprintf(full, pathHasBackslash ? "%s%s" : "%s\\%s", path, f->Name);
        WCHAR* w = SalU8ToWAlloc(full);
        free(full);
        if (w == NULL)
            continue; // invalid UTF-8: the legacy route's CP_ACP handling applies
        BOOL isLong = (int)wcslen(w) >= MAX_PATH;
        free(w);
        if (isLong)
            return TRUE;
    }
    return FALSE;
}

// feature 523: the selection holds an item whose full path Win32 would read as another name or a
// device ('twin.', 'gap ', 'CON', a folder 'folder.' on the way): the shell's parser cannot be
// trusted with it (it returned 'twin' for 'twin.' when both exist), so the program's own CF_HDROP
// carries the exact path (salexactpath.h)
static BOOL ClipboardSelectionNeedsExactPaths(CFilesWindow* panel, int* indexes, int count)
{
    if (SalPathWin32Alters(panel->GetPath()))
        return TRUE;
    int i;
    for (i = 0; i < count; i++)
    {
        int idx = indexes[i];
        CFileData* f = (idx < panel->Dirs->Count) ? &panel->Dirs->At(idx) : &panel->Files->At(idx - panel->Dirs->Count);
        // every component: in the tree view (454) the name is relative to the tree's root ('twin.\x.txt' - the
        // shell bound it to 'twin\x.txt', review 3 of 523)
        if (SalRelPathWin32Alters(f->Name, f->Name + f->NameLen))
            return TRUE;
    }
    return FALSE;
}

// feature 027: places the selection on the clipboard as a wide CF_HDROP block
// built by Salamander itself (no shell verb); the DROPFILES format carries
// paths of any length, so Ctrl+C/Ctrl+X works from long-path directories;
// the caller adds CFSTR_PREFERREDDROPEFFECT + SALCF_IDATAOBJECT via
// SetClipCutCopyInfo exactly as on the legacy route
static BOOL PlaceLongPathSelectionOnClipboard(CFilesWindow* panel, int* indexes, int count)
{
    const char* path = panel->GetPath();
    int pathLen = (int)strlen(path);
    BOOL pathHasBackslash = pathLen > 0 && path[pathLen - 1] == '\\';
    char** paths = (char**)calloc(count, sizeof(char*));
    if (paths == NULL)
        return FALSE;
    BOOL ok = TRUE;
    int i;
    for (i = 0; i < count; i++)
    {
        int idx = indexes[i];
        CFileData* f = (idx < panel->Dirs->Count) ? &panel->Dirs->At(idx) : &panel->Files->At(idx - panel->Dirs->Count);
        char* full = (char*)malloc(pathLen + 1 + f->NameLen + 1);
        if (full == NULL)
        {
            ok = FALSE;
            break;
        }
        sprintf(full, pathHasBackslash ? "%s%s" : "%s\\%s", path, f->Name);
        // feature 523: a path Win32 would read as another item goes in its \\?\ form
        paths[i] = SalExactPathU8Alloc(full);
        free(full);
        if (paths[i] == NULL)
        {
            ok = FALSE;
            break;
        }
    }
    HGLOBAL hDrop = ok ? SalBuildWideDropFiles(paths, count) : NULL;
    for (i = 0; i < count; i++)
        free(paths[i]);
    free(paths);
    if (hDrop == NULL)
        return FALSE;

    BOOL placed = FALSE;
    if (OpenClipboard(panel->HWindow))
    {
        EmptyClipboard();
        if (SetClipboardData(CF_HDROP, hDrop) != NULL)
            placed = TRUE;
        CloseClipboard();
    }
    else
        TRACE_E("OpenClipboard() has failed!");
    if (!placed)
        GlobalFree(hDrop);
    return placed;
}

//
// ****************************************************************************
// ShellAction
//

const char* EnumFileNames(int index, void* param)
{
    CTmpEnumData* data = (CTmpEnumData*)param;
    if (data->Indexes[index] >= 0 &&
        data->Indexes[index] < data->Panel->Dirs->Count + data->Panel->Files->Count)
    {
        CFileData* f = (data->Indexes[index] < data->Panel->Dirs->Count) ? &data->Panel->Dirs->At(data->Indexes[index]) : &data->Panel->Files->At(data->Indexes[index] - data->Panel->Dirs->Count);
        // feature 454 (FR-030): a tree row's own name - the shell objects are bound to its folder
        // (ShellItemsFolder), a multi-level name would make a multi-level PIDL
        return f->Name + data->Panel->TreeNameSkip(f);
    }
    else
        return NULL;
}

// feature 454 (FR-030): the folder the shell objects of ShellAction are bound to - the folder of
// the items 'idx' (all in one folder, FR-032) in a tree, the panel path elsewhere; FALSE = the
// items are not in one folder or the path does not fit (never guessed, never cut)
static BOOL ShellItemsFolder(CFilesWindow* panel, const int* idx, int cnt, char* path, int pathSize, BOOL* moreFolders)
{
    *moreFolders = FALSE;
    if (!panel->IsTreeActive())
    {
        if ((int)strlen(panel->GetPath()) >= pathSize)
            return FALSE;
        lstrcpyn(path, panel->GetPath(), pathSize);
        return TRUE;
    }
    int total = panel->Dirs->Count + panel->Files->Count;
    const CFileData* first = NULL;
    for (int i = 0; i < cnt; i++)
    {
        if (idx[i] < 0 || idx[i] >= total)
            return FALSE;
        const CFileData* f = idx[i] < panel->Dirs->Count ? &panel->Dirs->At(idx[i]) : &panel->Files->At(idx[i] - panel->Dirs->Count);
        if (first == NULL)
            first = f;
        else
        {
            int skip = panel->TreeNameSkip(f);
            if (skip != panel->TreeNameSkip(first) || (skip > 0 && memcmp(f->Name, first->Name, skip) != 0))
            {
                *moreFolders = TRUE; // byte-equal folder parts: rows of one folder carry its listing's spelling
                return FALSE;
            }
        }
    }
    if (first == NULL)
        return FALSE;
    return panel->TreeItemFolder(first, path, pathSize);
}

// feature 454 (FR-033): where new items go from the panel's background menu (New, Paste): the
// focused folder (or the focused file's folder) in a tree, the panel path elsewhere
static BOOL ShellNewItemsFolder(CFilesWindow* panel, char* path, int pathSize)
{
    if (panel->IsTreeActive())
        return panel->TreeTargetFolder(path, pathSize);
    if ((int)strlen(panel->GetPath()) >= pathSize)
        return FALSE;
    lstrcpyn(path, panel->GetPath(), pathSize);
    return TRUE;
}

const char* EnumOneFileName(int index, void* param)
{
    return index == 0 ? (char*)param : NULL;
}

void AuxInvokeCommand2(CFilesWindow* panel, CMINVOKECOMMANDINFO* ici)
{
    CALL_STACK_MESSAGE_NONE

    // temporarily lower the thread priority so a confused shell extension does not eat the CPU
    HANDLE hThread = GetCurrentThread(); // pseudo-handle, no need to release it
    int oldThreadPriority = GetThreadPriority(hThread);
    SetThreadPriority(hThread, THREAD_PRIORITY_NORMAL);

    __try
    {
        panel->ContextSubmenuNew->GetMenu2()->InvokeCommand(ici);
    }
    __except (CCallStack::HandleException(GetExceptionInformation(), 17))
    {
        ICExceptionHasOccured++;
    }

    SetThreadPriority(hThread, oldThreadPriority);
}

void AuxInvokeCommand(CFilesWindow* panel, CMINVOKECOMMANDINFO* ici)
{ // ATTENTION: also used from CSalamanderGeneral::OpenNetworkContextMenu()
    CALL_STACK_MESSAGE_NONE

    // temporarily lower the thread priority so a confused shell extension does not eat the CPU
    HANDLE hThread = GetCurrentThread(); // pseudo-handle, no need to release it
    int oldThreadPriority = GetThreadPriority(hThread);
    SetThreadPriority(hThread, THREAD_PRIORITY_NORMAL);

    __try
    {
        panel->ContextMenu->InvokeCommand(ici);
    }
    __except (CCallStack::HandleException(GetExceptionInformation(), 18))
    {
        ICExceptionHasOccured++;
    }

    SetThreadPriority(hThread, oldThreadPriority);
}

void AuxInvokeAndRelease(IContextMenu2* menu, CMINVOKECOMMANDINFO* ici)
{
    CALL_STACK_MESSAGE_NONE

    // temporarily lower the thread priority so a confused shell extension does not eat the CPU
    HANDLE hThread = GetCurrentThread(); // pseudo-handle, no need to release it
    int oldThreadPriority = GetThreadPriority(hThread);
    SetThreadPriority(hThread, THREAD_PRIORITY_NORMAL);

    __try
    {
        menu->InvokeCommand(ici);
    }
    __except (CCallStack::HandleException(GetExceptionInformation(), 19))
    {
        ICExceptionHasOccured++;
    }

    SetThreadPriority(hThread, oldThreadPriority);

    __try
    {
        menu->Release();
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        RelExceptionHasOccured++;
    }
}

HRESULT AuxGetCommandString(IContextMenu2* menu, UINT_PTR idCmd, UINT uType, UINT* pReserved, LPSTR pszName, UINT cchMax)
{
    CALL_STACK_MESSAGE_NONE
    HRESULT ret = E_UNEXPECTED;
    __try
    {
        // for years we have been getting crashes when calling IContextMenu2::GetCommandString()
        // the program does not depend on this call, so wrap it in a try/except block
        ret = menu->GetCommandString(idCmd, uType, pReserved, pszName, cchMax);
    }
    __except (CCallStack::HandleException(GetExceptionInformation(), 19))
    {
        ICExceptionHasOccured++;
    }
    return ret;
}

void ShellActionAux5(UINT flags, CFilesWindow* panel, HMENU h)
{ // ATTENTION: also used from CSalamanderGeneral::OpenNetworkContextMenu()
    CALL_STACK_MESSAGE_NONE

    // temporarily lower the thread priority so a confused shell extension does not eat the CPU
    HANDLE hThread = GetCurrentThread(); // pseudo-handle, no need to release it
    int oldThreadPriority = GetThreadPriority(hThread);
    SetThreadPriority(hThread, THREAD_PRIORITY_NORMAL);

    __try
    {
        panel->ContextMenu->QueryContextMenu(h, 0, 0, 4999, flags);
    }
    __except (CCallStack::HandleException(GetExceptionInformation(), 20))
    {
        QCMExceptionHasOccured++;
    }

    SetThreadPriority(hThread, oldThreadPriority);
}

void ShellActionAux6(CFilesWindow* panel)
{ // ATTENTION: also used from CSalamanderGeneral::OpenNetworkContextMenu()
    __try
    {
        if (panel->ContextMenu != NULL)
            panel->ContextMenu->Release();
        panel->ContextMenu = NULL;
        if (panel->ContextSubmenuNew->MenuIsAssigned())
            panel->ContextSubmenuNew->Release();
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        RelExceptionHasOccured++;
    }
}

void ShellActionAux7(IDataObject* dataObject, CImpIDropSource* dropSource)
{
    __try
    {
        if (dropSource != NULL)
            dropSource->Release(); // that one is ours, hopefully it will not crash ;-)
        if (dataObject != NULL)
            dataObject->Release();
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        RelExceptionHasOccured++;
    }
}

void DoDragFromArchiveOrFS(CFilesWindow* panel, BOOL& dropDone, CSalHeapString& targetPath, int& operation,
                           char* realDraggedPath, DWORD allowedEffects,
                           int srcType, const char* srcFSPath, BOOL leftMouseButton)
{
    if (SalShExtSharedMemView != NULL) // shared memory is available (when drag&drop fails we cannot handle it)
    {
        CALL_STACK_MESSAGE1("ShellAction::archive/FS::drag_files");

        // create a "fake" directory
        char fakeRootDir[MAX_PATH];
        char* fakeName;
        if (SalGetTempFileName(NULL, "SAL", fakeRootDir, FALSE))
        {
            fakeName = fakeRootDir + strlen(fakeRootDir);
            // jr: I found a note on the net "Did implementing "IPersistStream" and providing the undocumented
            // "OleClipboardPersistOnFlush" format solve the problem?" -- in case we need to
            // get rid of the DROPFAKE method
            if (SalPathAppend(fakeRootDir, "DROPFAKE", MAX_PATH))
            {
                // feature 069 (F-P1-21): deliberately still ANSI.  The name is
                // published into shared memory (SalShExtSharedMemView->
                // DragDropFakeDirName, a char[MAX_PATH] ABI field) and compared
                // by the ANSI-built shell extension (shellext/copyhook.c), which
                // receives pszSrcFile from ICopyHookA in the code page - so a
                // UTF-8 name would never match there.  Creating the directory
                // successfully while the hook cannot recognise it is WORSE than
                // failing: the shell then really copies the empty DROPFAKE
                // folder to the drop target.  Deferred under FR-012 with the
                // shell extension (cluster B-5 shape).
#pragma warning(suppress : 4995) // code-page call: the DROPFAKE name must match the code-page copy hook of the shell extension; encoding-sites-069-chose-not-to-convert
                if (CreateDirectory(fakeRootDir, NULL))
                {
                    // create objects for drag&drop
                    *fakeName = 0;
                    IDataObject* dataObject = CreateIDataObject(MainWindow->HWindow, fakeRootDir,
                                                                1, EnumOneFileName, fakeName + 1);
                    BOOL dragFromPluginFSWithCopyAndMove = allowedEffects == (DROPEFFECT_MOVE | DROPEFFECT_COPY);
                    CImpIDropSource* dropSource = new CImpIDropSource(dragFromPluginFSWithCopyAndMove);
                    if (dataObject != NULL && dropSource != NULL)
                    {
                        CFakeDragDropDataObject* fakeDataObject = new CFakeDragDropDataObject(dataObject, realDraggedPath,
                                                                                              srcType, srcFSPath);
                        if (fakeDataObject != NULL)
                        {
                            // initialize shared memory
                            BOOL locked = SalShExtLockSharedMem(); // feature 495: bounded wait
                            BOOL sharedMemOK = locked && SalShExtSharedMemView->Size >= sizeof(CSalShExtSharedMem);
                            if (sharedMemOK)
                            {
                                if (SalShExtSharedMemView->DoDragDropFromSalamander)
                                    TRACE_E("Drag&drop from archive/FS: SalShExtSharedMemView->DoDragDropFromSalamander is TRUE, this should never happen here!");
                                SalShExtSharedMemView->DoDragDropFromSalamander = TRUE;
                                *fakeName = '\\';
                                lstrcpyn(SalShExtSharedMemView->DragDropFakeDirName, fakeRootDir, MAX_PATH);
                                SalShExtSharedMemView->DropDone = FALSE;
                            }
                            if (locked)
                                ReleaseMutex(SalShExtSharedMemMutex);

                            if (sharedMemOK)
                            {
                                DWORD dwEffect;
                                HRESULT hr;
                                DropSourcePanel = panel;
                                LastWndFromGetData = NULL; // just in case fakeDataObject->GetData is not called
                                DropFSTargetPath.Free();   // feature 528
                                hr = DoDragDrop(fakeDataObject, dropSource, allowedEffects, &dwEffect);
                                DropSourcePanel = NULL;
                                // read the drag&drop results
                                // Note: returns dwEffect == 0 for MOVE, so we introduce a workaround via dropSource->LastEffect,
                                // see "Handling Shell Data Transfer Scenarios", section "Handling Optimized Move Operations" for the reasons:
                                // http://msdn.microsoft.com/en-us/library/windows/desktop/bb776904%28v=vs.85%29.aspx
                                // (in short: an optimized Move is performed, which means no copy to the target followed by deletion
                                //            of the original is not used. This prevents the source from accidentally deleting the original (it might not have been moved yet), it gets
                                //            the operation result DROPEFFECT_NONE or DROPEFFECT_COPY)
                                if (hr == DRAGDROP_S_DROP && dropSource->LastEffect != DROPEFFECT_NONE)
                                {
                                    if (SalShExtLockSharedMem()) // feature 495: bounded; busy = treated as no drop result
                                    {
                                        dropDone = SalShExtSharedMemView->DropDone;
                                        SalShExtSharedMemView->DoDragDropFromSalamander = FALSE;
                                        if (dropDone)
                                        {
                                            // feature 528: a target in this process whole, else what the shared memory has
                                            if (DropFSTargetPath.Size() > 0)
                                                targetPath.Swap(DropFSTargetPath);
                                            else
                                                targetPath.Copy(SalShExtSharedMemView->TargetPath);
                                            if (leftMouseButton && dragFromPluginFSWithCopyAndMove)
                                                operation = (dropSource->LastEffect & DROPEFFECT_MOVE) ? SALSHEXT_MOVE : SALSHEXT_COPY;
                                            else // archives + FS with Copy or Move (not both) + FS with Copy+Move when dragging with the right button, where the result from the right-button menu is not affected by changing the mouse cursor (the trick with the Copy cursor for a Move effect), so we take the result from the copy-hook (SalShExtSharedMemView->Operation)
                                                operation = SalShExtSharedMemView->Operation;
                                        }
                                        ReleaseMutex(SalShExtSharedMemMutex);
                                    }

                                    if (!dropDone &&                 // copy-hook does not respond or the user selected Cancel in the drop menu (shown for right-button drag&drop)
                                        dwEffect != DROPEFFECT_NONE) // Cancel detection: because the copy-hook did not kick in, the returned drop effect is valid, so compare it to Cancel
                                    {
                                        SalMessageBox(MainWindow->HWindow, LoadStrU8(IDS_SHEXT_NOTLOADEDYET),
                                                      LoadStrU8(IDS_ERRORTITLE), MB_OK | MB_ICONEXCLAMATION);
                                    }
                                }
                                else
                                {
                                    if (SalShExtLockSharedMem()) // feature 495: bounded wait
                                    {
                                        SalShExtSharedMemView->DoDragDropFromSalamander = FALSE;
                                        ReleaseMutex(SalShExtSharedMemMutex);
                                    }
                                }
                            }
                            else
                                TRACE_E("Shared memory is too small!");
                            fakeDataObject->Release(); // dataObject is released later in ShellActionAux7
                        }
                        else
                            TRACE_E(LOW_MEMORY);
                    }

                    ShellActionAux7(dataObject, dropSource);
                }
                else
                    TRACE_E("Unable to create fake directory in TEMP for drag&drop from archive/FS: unable to create subdir!");
            }
            else
                TRACE_E("Unable to create fake directory in TEMP for drag&drop from archive/FS: too long name!");
            *fakeName = 0;
            RemoveTemporaryDir(fakeRootDir);
        }
        else
            TRACE_E("Unable to create fake directory in TEMP for drag&drop from archive/FS!");
    }
}

void GetLeftTopCornert(POINT* pt, BOOL posByMouse, BOOL useSelection, CFilesWindow* panel)
{
    if (posByMouse)
    {
        // coordinates according to the mouse position
        DWORD pos = GetMessagePos();
        pt->x = GET_X_LPARAM(pos);
        pt->y = GET_Y_LPARAM(pos);
    }
    else
    {
        if (useSelection)
        {
            // based on the position for the context menu
            panel->GetContextMenuPos(pt);
        }
        else
        {
            // top-left corner of the panel
            RECT r;
            GetWindowRect(panel->GetListBoxHWND(), &r);
            pt->x = r.left;
            pt->y = r.top;
        }
    }
}

void RemoveUselessSeparatorsFromMenu(HMENU h)
{
    int miCount = GetMenuItemCount(h);
    MENUITEMINFO mi;
    int lastSep = -1;
    int i;
    for (i = miCount - 1; i >= 0; i--)
    {
        memset(&mi, 0, sizeof(mi));
        mi.cbSize = sizeof(mi);
        mi.fMask = MIIM_FTYPE;
        if (GetMenuItemInfo(h, i, TRUE, &mi) && (mi.fType & MFT_SEPARATOR))
        {
            if (lastSep != -1 && lastSep == i + 1) // two separators in a row, remove one because it is redundant
                DeleteMenu(h, i, MF_BYPOSITION);
            lastSep = i;
        }
    }
}

#define GET_WORD(ptr) (*(WORD*)(ptr))
#define GET_DWORD(ptr) (*(DWORD*)(ptr))

BOOL ResourceGetDialogName(WCHAR* buff, int buffSize, char* name, int nameMax)
{
    DWORD style = GET_DWORD(buff);
    buff += 2; // dlgVer + signature
    if (style != 0xffff0001)
    {
        TRACE_E("ResourceGetDialogName(): resource is not DLGTEMPLATEEX!");
        // reading the classic DLGTEMPLATE see Altap Translator, but it probably will not be necessary to implement
        return FALSE;
    }

    //  typedef struct {
    //    WORD dlgVer;     // Specifies the version number of the extended dialog box template. This member must be 1.
    //    WORD signature;  // Indicates whether a template is an extended dialog box template. If signature is 0xFFFF, this is an extended dialog box template.
    //    DWORD helpID;
    //    DWORD exStyle;
    //    DWORD style;
    //    WORD cDlgItems;
    //    short x;
    //    short y;
    //    short cx;
    //    short cy;
    //    sz_Or_Ord menu;
    //    sz_Or_Ord windowClass;
    //    WCHAR title[titleLen];
    //    WORD pointsize;
    //    WORD weight;
    //    BYTE italic;
    //    BYTE charset;
    //    WCHAR typeface[stringLen];
    //  } DLGTEMPLATEEX;

    buff += 2; // helpID
    buff += 2; // exStyle
    buff += 2; // style
    buff += 1; // cDlgItems
    buff += 1; // x
    buff += 1; // y
    buff += 1; // cx
    buff += 1; // cy

    // menu name
    switch (GET_WORD(buff))
    {
    case 0x0000:
    {
        buff++;
        break;
    }

    case 0xffff:
    {
        buff += 2;
        break;
    }

    default:
    {
        buff += wcslen(buff) + 1;
        break;
    }
    }

    // class name
    switch (GET_WORD(buff))
    {
    case 0x0000:
    {
        buff++;
        break;
    }

    case 0xffff:
    {
        buff += 2;
        break;
    }

    default:
    {
        buff += wcslen(buff) + 1;
        break;
    }
    }

    // window name
    WideCharToMultiByte(CP_ACP, WC_COMPOSITECHECK, buff, (int)wcslen(buff) + 1, name, nameMax, NULL, NULL);

    return TRUE;
}

// it tries to load aclui.dll and retrieve the dialog name stored under ID 103 (Security tab)
// if successful, it fills pageName with the dialog name and returns TRUE; otherwise it returns FALSE
BOOL GetACLUISecurityPageName(char* pageName, int pageNameMax)
{
    BOOL ret = FALSE;

    HINSTANCE hModule = LoadLibraryExW(L"aclui.dll", NULL, LOAD_LIBRARY_AS_DATAFILE | LOAD_LIBRARY_SEARCH_SYSTEM32);

    if (hModule != NULL)
    {
        HRSRC hrsrc = FindResource(hModule, MAKEINTRESOURCE(103), RT_DIALOG); // 103 - Security tab
        if (hrsrc != NULL)
        {
            int size = SizeofResource(hModule, hrsrc);
            if (size > 0)
            {
                HGLOBAL hglb = LoadResource(hModule, hrsrc);
                if (hglb != NULL)
                {
                    LPVOID data = LockResource(hglb);
                    if (data != NULL)
                        ret = ResourceGetDialogName((WCHAR*)data, size, pageName, pageNameMax);
                }
            }
            else
                TRACE_E("GetACLUISecurityPageName() invalid Security dialog box resource.");
        }
        else
            TRACE_E("GetACLUISecurityPageName() cannot find Security dialog box.");
        FreeLibrary(hModule);
    }
    else
        TRACE_E("GetACLUISecurityPageName() cannot load aclui.dll");

    return ret;
}

void ShellAction(CFilesWindow* panel, CShellAction action, BOOL useSelection,
                 BOOL posByMouse, BOOL onlyPanelMenu)
{
    CALL_STACK_MESSAGE5("ShellAction(, %d, %d, %d, %d)", action, useSelection, posByMouse, onlyPanelMenu);
    if (panel->QuickSearchMode && !panel->QFMode) // feature 244: the new mode acts on the matches shown
        panel->EndQuickSearch();
    if (panel->Dirs->Count + panel->Files->Count == 0 && useSelection)
    { // without files and directories -> nothing to do
        return;
    }

    BOOL dragFiles = action == saLeftDragFiles || action == saRightDragFiles;
    if (panel->Is(ptZIPArchive) && action != saContextMenu &&
        (!dragFiles && action != saCopyToClipboard || !SalShExtRegistered))
    {
        if (dragFiles && !SalShExtRegistered)
        {
            TRACE_E("Drag&drop from archives is not possible, shell extension utils\\salextx86.dll or utils\\salextx64.dll is missing!");
        }
        if (action == saCopyToClipboard && !SalShExtRegistered)
            TRACE_E("Copy&paste from archives is not possible, shell extension utils\\salextx86.dll or utils\\salextx64.dll is missing!");
#ifdef TC_PORTABLE
        // feature 428 (FR-006a): the portable edition never installs the Explorer integration - say so
        // instead of doing nothing
        if ((dragFiles || action == saCopyToClipboard) && !SalShExtRegistered)
            SalMessageBox(MainWindow->HWindow, LoadStrU8(IDS_PORTABLE_NOSHELLEXT), SALAMANDER_TEXT_VERSION,
                          MB_OK | MB_ICONINFORMATION);
#endif
        // we cannot do any more actions in the archive yet
        return;
    }
    if (panel->Is(ptPluginFS) && dragFiles &&
        (!SalShExtRegistered ||
         !panel->GetPluginFS()->NotEmpty() ||
         !panel->GetPluginFS()->IsServiceSupported(FS_SERVICE_MOVEFROMFS) &&    // FS umi "move from FS"
             !panel->GetPluginFS()->IsServiceSupported(FS_SERVICE_COPYFROMFS))) // FS umi "copy from FS"
    {
        if (!SalShExtRegistered)
            TRACE_E("Drag&drop from file-systems is not possible, shell extension utils\\salextx86.dll or utils\\salextx64.dll is missing!");
#ifdef TC_PORTABLE
        if (!SalShExtRegistered && panel->GetPluginFS()->NotEmpty() &&
            (panel->GetPluginFS()->IsServiceSupported(FS_SERVICE_MOVEFROMFS) ||
             panel->GetPluginFS()->IsServiceSupported(FS_SERVICE_COPYFROMFS)))
        { // feature 428 (FR-006a): the drag would work in the installed program - say why not here
            SalMessageBox(MainWindow->HWindow, LoadStrU8(IDS_PORTABLE_NOSHELLEXT), SALAMANDER_TEXT_VERSION,
                          MB_OK | MB_ICONINFORMATION);
        }
#endif
        if (!panel->GetPluginFS()->NotEmpty())
            TRACE_E("Unexpected situation in ShellAction(): panel->GetPluginFS() is empty!");
        return;
    }

    //  MainWindow->ReleaseMenuNew();  // Windows are not built for multiple context menus

    // feature 525: on the heap, allocated before anything is done
    CSalMaxPathBuffer shellPath; // see feature 454 below
    CSalMaxPathBuffer pastePath; // the path where "our paste" is executed (if it happens)
    if (shellPath.Get() == NULL || pastePath.Get() == NULL)
    {
        TRACE_E(LOW_MEMORY);
        return;
    }

    BeginStopRefresh(); // we do not need any refreshes

    int* indexes = NULL;
    int index = 0;
    int count = 0;
    if (useSelection)
    {
        BOOL subDir;
        if (panel->Dirs->Count > 0)
            subDir = (strcmp(panel->Dirs->At(0).Name, "..") == 0);
        else
            subDir = FALSE;

        count = panel->GetSelCount();
        if (count != 0)
        {
            indexes = new int[count];
            panel->GetSelItems(count, indexes, action == saContextMenu); // we abandoned this (see GetSelItems): for context menus we start from the focused item and end with the item before the focused one (there is an intermediate wrap-around to the beginning of the name list); the system does the same, see Add To Windows Media Player List on MP3 files
        }
        else
        {
            index = panel->GetCaretIndex();
            if (subDir && index == 0)
            {
                EndStopRefresh();
                return;
            }
        }
    }
    else
        index = -1;

    // feature 454 (FR-030/033): 'shellPath' is the folder the shell sees - the items' own folder
    // (each item then goes by its own name, EnumFileNames), or where new items go for the panel's own
    // menu; the panel path outside a tree
    if (panel->Is(ptDisk))
    {
        BOOL moreFolders = FALSE;
        BOOL folderOk = useSelection ? ShellItemsFolder(panel, (count == 0) ? &index : indexes, (count == 0) ? 1 : count,
                                                        shellPath, SAL_MAX_PATH_UTF8, &moreFolders)
                                     : ShellNewItemsFolder(panel, shellPath, SAL_MAX_PATH_UTF8);
        if (!folderOk)
        {
            SalMessageBox(MainWindow->HWindow, LoadStrU8(moreFolders ? IDS_TREE_MOREFOLDERS : IDS_TOOLONGPATH),
                          LoadStrU8(IDS_ERRORTITLE), MB_OK | MB_ICONEXCLAMATION);
            if (indexes != NULL)
                delete[] (indexes);
            EndStopRefresh();
            return;
        }
    }
    else
        lstrcpyn(shellPath, panel->GetPath(), SAL_MAX_PATH_UTF8);

    CSalHeapString targetPath; // feature 528: whole
    CSalHeapArray<char, 2 * SAL_MAX_PATH_UTF8> realDraggedPath; // 'D'/'F' + archive or FS path with the name
    if (realDraggedPath == NULL)
    {
        TRACE_E(LOW_MEMORY);
        if (indexes != NULL)
            delete[] (indexes);
        EndStopRefresh();
        return;
    }
    if (panel->Is(ptZIPArchive) && SalShExtRegistered)
    {
        if (dragFiles)
        {
            // if a single archive subdirectory is dragged, determine which one it is (to change the path
            // in the directory line and insert it into the command line)
            int i = -1;
            if (count == 1)
                i = indexes[0];
            else if (count == 0)
                i = index;
            if (i >= 0 && i < panel->Dirs->Count)
            {
                // feature 097: whole or not at all (a cut path would be offered as a path to go to;
                // the copy at offset 1 with the full buffer size wrote one byte past the buffer)
                realDraggedPath[0] = 'D';
                if ((int)strlen(panel->GetZIPArchive()) >= realDraggedPath.Size() - 1)
                    realDraggedPath[0] = 0;
                else
                {
                    strcpy(realDraggedPath + 1, panel->GetZIPArchive());
                    if (!SalPathAppend(realDraggedPath, panel->GetZIPPath(), realDraggedPath.Size()) ||
                        !SalPathAppend(realDraggedPath, panel->Dirs->At(i).Name, realDraggedPath.Size()))
                    {
                        realDraggedPath[0] = 0;
                    }
                }
            }
            else
            {
                if (i >= 0 && i >= panel->Dirs->Count && i < panel->Dirs->Count + panel->Files->Count)
                {
                    // feature 097: whole or not at all (a cut path would be offered as a path to go to;
                    // the copy at offset 1 with the full buffer size wrote one byte past the buffer)
                    realDraggedPath[0] = 'F';
                    if ((int)strlen(panel->GetZIPArchive()) >= realDraggedPath.Size() - 1)
                        realDraggedPath[0] = 0;
                    else
                    {
                        strcpy(realDraggedPath + 1, panel->GetZIPArchive());
                        if (!SalPathAppend(realDraggedPath, panel->GetZIPPath(), realDraggedPath.Size()) ||
                            !SalPathAppend(realDraggedPath, panel->Files->At(i - panel->Dirs->Count).Name, realDraggedPath.Size()))
                        {
                            realDraggedPath[0] = 0;
                        }
                    }
                }
            }

            BOOL dropDone = FALSE;
            int operation = SALSHEXT_NONE;
            DoDragFromArchiveOrFS(panel, dropDone, targetPath, operation, realDraggedPath,
                                  DROPEFFECT_COPY, 1 /* archiv */, NULL, action == saLeftDragFiles);

            if (indexes != NULL)
                delete[] (indexes);
            EndStopRefresh();

            if (dropDone) // let the operation complete
            {
                char* p = targetPath.Size() > 0 ? DupStr(targetPath.Get()) : NULL;
                if (p != NULL)
                    PostMessage(panel->HWindow, WM_USER_DROPUNPACK, (WPARAM)p, operation);
            }
            else if (MainWindow->GetActivePanel() != panel)
                panel->QFEndAtPathChange(); // feature 244: dropped elsewhere, nothing to post

            return;
        }
        else
        {
            if (action == saCopyToClipboard)
            {
                if (SalShExtSharedMemView != NULL) // shared memory is available (when copy&paste fails we cannot handle it)
                {
                    CALL_STACK_MESSAGE1("ShellAction::archive::clipcopy_files");

                    // create a "fake" directory
                    char fakeRootDir[MAX_PATH];
                    char* fakeName;
                    if (SalGetTempFileName(NULL, "SAL", fakeRootDir, FALSE))
                    {
                        BOOL delFakeDir = TRUE;
                        fakeName = fakeRootDir + strlen(fakeRootDir);
                        if (SalPathAppend(fakeRootDir, "CLIPFAKE", MAX_PATH))
                        {
                            // feature 069 (F-P1-21): still ANSI on purpose - see the
                            // note at the drag site (PasteFakeDirName is the same
                            // shared-memory ABI, copyhook.c the same comparison)
#pragma warning(suppress : 4995) // code-page call: the CLIPFAKE name must match the code-page copy hook of the shell extension; encoding-sites-069-chose-not-to-convert
                            if (CreateDirectory(fakeRootDir, NULL))
                            {
                                DWORD prefferedDropEffect = DROPEFFECT_COPY; // DROPEFFECT_MOVE (we used it for debugging purposes)

                                // create objects for copy&paste
                                *fakeName = 0;
                                IDataObject* dataObject = CreateIDataObject(MainWindow->HWindow, fakeRootDir,
                                                                            1, EnumOneFileName, fakeName + 1);
                                if (dataObject != NULL)
                                {
                                    *fakeName = '\\';
                                    CFakeCopyPasteDataObject* fakeDataObject = new CFakeCopyPasteDataObject(dataObject, fakeRootDir);
                                    if (fakeDataObject != NULL)
                                    {
                                        UINT cfPrefDrop = RegisterClipboardFormat(CFSTR_PREFERREDDROPEFFECT);
                                        HANDLE effect = NOHANDLES(GlobalAlloc(GMEM_MOVEABLE | GMEM_DDESHARE, sizeof(DWORD)));
                                        if (effect != NULL)
                                        {
                                            DWORD* ef = (DWORD*)HANDLES(GlobalLock(effect));
                                            if (ef != NULL)
                                            {
                                                *ef = prefferedDropEffect;
                                                HANDLES(GlobalUnlock(effect));

                                                if (SalShExtPastedData.SetData(panel->GetZIPArchive(), panel->GetZIPPath(),
                                                                               panel->Files, panel->Dirs,
                                                                               panel->IsCaseSensitive(),
                                                                               (count == 0) ? &index : indexes,
                                                                               (count == 0) ? 1 : count))
                                                {
                                                    BOOL clearSalShExtPastedData = TRUE;
                                                    if (OleSetClipboard(fakeDataObject) == S_OK)
                                                    { // on a successful save - the system calls fakeDataObject->AddRef() +
                                                        // store the default drop effect
                                                        if (OpenClipboard(MainWindow->HWindow))
                                                        {
                                                            if (SetClipboardData(cfPrefDrop, effect) != NULL)
                                                                effect = NULL;
                                                            CloseClipboard();
                                                        }
                                                        else
                                                            TRACE_E("OpenClipboard() has failed!");

                                                        // our data are already on the clipboard (we must clean them up when Salamander exits)
                                                        OurDataOnClipboard = TRUE;

                                                        // initialize shared memory
                                                        BOOL locked = SalShExtLockSharedMem(); // feature 495: bounded wait
                                                        BOOL sharedMemOK = locked && SalShExtSharedMemView->Size >= sizeof(CSalShExtSharedMem);
                                                        if (sharedMemOK)
                                                        {
                                                            SalShExtSharedMemView->DoPasteFromSalamander = TRUE;
                                                            SalShExtSharedMemView->ClipDataObjLastGetDataTime = GetTickCount() - 60000; // initialize to 1 minute before creating the data object
                                                            *fakeName = '\\';
                                                            lstrcpyn(SalShExtSharedMemView->PasteFakeDirName, fakeRootDir, MAX_PATH);
                                                            SalShExtSharedMemView->SalamanderMainWndPID = GetCurrentProcessId();
                                                            SalShExtSharedMemView->SalamanderMainWndTID = GetCurrentThreadId();
                                                            SalShExtSharedMemView->SalamanderMainWnd = (UINT64)(DWORD_PTR)MainWindow->HWindow;
                                                            SalShExtSharedMemView->PastedDataID++;
                                                            SalShExtPastedData.SetDataID(SalShExtSharedMemView->PastedDataID);
                                                            clearSalShExtPastedData = FALSE;
                                                            SalShExtSharedMemView->PasteDone = FALSE;
                                                            CopyTextForShellExt(SalShExtSharedMemView->ArcUnableToPaste1, IDS_ARCUNABLETOPASTE1);
                                                            CopyTextForShellExt(SalShExtSharedMemView->ArcUnableToPaste2, IDS_ARCUNABLETOPASTE2);

                                                            delFakeDir = FALSE; // everything is OK, the fake directory is used
                                                            fakeDataObject->SetCutOrCopyDone();
                                                        }
                                                        else
                                                            TRACE_E("Shared memory is too small!");
                                                        if (locked)
                                                            ReleaseMutex(SalShExtSharedMemMutex);

                                                        if (!sharedMemOK) // if communication with salextx86.dll or salextx64.dll cannot be established, there is no point in leaving the data object on the clipboard
                                                        {
                                                            OleSetClipboard(NULL);
                                                            OurDataOnClipboard = FALSE; // theoretically redundant (should be set in fakeDataObject::Release() a few lines below)
                                                        }
                                                        // clipboard change, verify it...
                                                        IdleRefreshStates = TRUE;  // force a check of the state variables on the next Idle
                                                        IdleCheckClipboard = TRUE; // also let it check the clipboard

                                                        // for COPY clear the CutToClip flag
                                                        if (panel->CutToClipChanged)
                                                            panel->ClearCutToClipFlag(TRUE);
                                                        CFilesWindow* anotherPanel = MainWindow->LeftPanel == panel ? MainWindow->RightPanel : MainWindow->LeftPanel;
                                                        // for COPY clear the CutToClip flag on the other panel as well
                                                        if (anotherPanel->CutToClipChanged)
                                                            anotherPanel->ClearCutToClipFlag(TRUE);
                                                    }
                                                    else
                                                        TRACE_E("Unable to set data object to clipboard (copy&paste from archive)!");
                                                    if (clearSalShExtPastedData)
                                                        SalShExtPastedData.Clear();
                                                }
                                            }
                                            if (effect != NULL)
                                                NOHANDLES(GlobalFree(effect));
                                        }
                                        else
                                            TRACE_E(LOW_MEMORY);
                                        fakeDataObject->Release(); // if fakeDataObject is on the clipboard, it is released when the application exits or when removed from the clipboard
                                    }
                                    else
                                        TRACE_E(LOW_MEMORY);
                                }
                                ShellActionAux7(dataObject, NULL);
                            }
                            else
                                TRACE_E("Unable to create fake directory in TEMP for copy&paste from archive: unable to create subdir!");
                        }
                        else
                            TRACE_E("Unable to create fake directory in TEMP for copy&paste from archive: too long name!");
                        *fakeName = 0;
                        if (delFakeDir)
                            RemoveTemporaryDir(fakeRootDir);
                    }
                    else
                        TRACE_E("Unable to create fake directory in TEMP for copy&paste from archive!");
                }
                if (indexes != NULL)
                    delete[] (indexes);
                EndStopRefresh();
                return;
            }
        }
    }

    if (panel->Is(ptPluginFS))
    {
        // lower the thread priority to "normal" (so the operations do not overload the machine)
        SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_NORMAL);

        int panelID = MainWindow->LeftPanel == panel ? PANEL_LEFT : PANEL_RIGHT;

        int selectedDirs = 0;
        if (count > 0)
        {
            // count how many directories are selected (the remaining selected items are files)
            int i;
            for (i = 0; i < panel->Dirs->Count; i++) // ".." cannot be selected, testing would be pointless
            {
                if (panel->Dirs->At(i).Selected)
                    selectedDirs++;
            }
        }

        if (action == saProperties && useSelection &&
            panel->GetPluginFS()->NotEmpty() &&
            panel->GetPluginFS()->IsServiceSupported(FS_SERVICE_SHOWPROPERTIES)) // show-properties
        {
            panel->GetPluginFS()->ShowProperties(panel->GetPluginFS()->GetPluginFSName(),
                                                 panel->HWindow, panelID,
                                                 count - selectedDirs, selectedDirs);
        }
        else
        {
            if (action == saContextMenu &&
                panel->GetPluginFS()->NotEmpty() &&
                panel->GetPluginFS()->IsServiceSupported(FS_SERVICE_CONTEXTMENU)) // context-menu
            {
                // calculate the top-left corner of the context menu
                POINT p;
                if (posByMouse)
                {
                    DWORD pos = GetMessagePos();
                    p.x = GET_X_LPARAM(pos);
                    p.y = GET_Y_LPARAM(pos);
                }
                else
                {
                    if (useSelection)
                    {
                        panel->GetContextMenuPos(&p);
                    }
                    else
                    {
                        RECT r;
                        GetWindowRect(panel->GetListBoxHWND(), &r);
                        p.x = r.left;
                        p.y = r.top;
                    }
                }

                if (useSelection) // menu for items in the panel (click on an item)
                {
                    panel->GetPluginFS()->ContextMenu(panel->GetPluginFS()->GetPluginFSName(),
                                                      panel->GetListBoxHWND(), p.x, p.y, fscmItemsInPanel,
                                                      panelID, count - selectedDirs, selectedDirs);
                }
                else
                {
                    if (onlyPanelMenu) // panel menu (click below the items in the panel)
                    {
                        panel->GetPluginFS()->ContextMenu(panel->GetPluginFS()->GetPluginFSName(),
                                                          panel->GetListBoxHWND(), p.x, p.y, fscmPanel,
                                                          panelID, 0, 0);
                    }
                    else // menu for the current path (click on the change-drive button)
                    {
                        panel->GetPluginFS()->ContextMenu(panel->GetPluginFS()->GetPluginFSName(),
                                                          panel->GetListBoxHWND(), p.x, p.y, fscmPathInPanel,
                                                          panelID, 0, 0);
                    }
                }
            }
            else
            {
                if (dragFiles && SalShExtRegistered &&
                    panel->GetPluginFS()->NotEmpty() &&
                    (panel->GetPluginFS()->IsServiceSupported(FS_SERVICE_MOVEFROMFS) || // FS umi "move from FS"
                     panel->GetPluginFS()->IsServiceSupported(FS_SERVICE_COPYFROMFS)))  // FS umi "copy from FS"
                {
                    // if it drags a single FS subdirectory, determine which one (to change the path
                    // in the directory line and insert it into the command line)
                    int i = -1;
                    if (count == 1)
                        i = indexes[0];
                    else if (count == 0)
                        i = index;
                    if (i >= 0 && i < panel->Dirs->Count)
                    {
                        realDraggedPath[0] = 'D';
                        strcpy(realDraggedPath + 1, panel->GetPluginFS()->GetPluginFSName());
                        strcat(realDraggedPath, ":");
                        int l = (int)strlen(realDraggedPath);
                        if (!panel->GetPluginFS()->GetFullName(panel->Dirs->At(i), 1, realDraggedPath + l,
                                                               panel->GetPluginFS()->SizeFor(SAL_MAX_PATH_UTF8 - l, 2 * MAX_PATH - l)))
                            realDraggedPath[0] = 0;
                    }
                    else
                    {
                        if (i >= 0 && i >= panel->Dirs->Count && i < panel->Dirs->Count + panel->Files->Count)
                        {
                            realDraggedPath[0] = 'F';
                            strcpy(realDraggedPath + 1, panel->GetPluginFS()->GetPluginFSName());
                            strcat(realDraggedPath, ":");
                            int l = (int)strlen(realDraggedPath);
                            if (!panel->GetPluginFS()->GetFullName(panel->Files->At(i - panel->Dirs->Count),
                                                                   0, realDraggedPath + l,
                                                               panel->GetPluginFS()->SizeFor(SAL_MAX_PATH_UTF8 - l, 2 * MAX_PATH - l)))
                            {
                                realDraggedPath[0] = 0;
                            }
                        }
                    }

                    BOOL dropDone = FALSE;
                    int operation = SALSHEXT_NONE;
                    DWORD allowedEffects = (panel->GetPluginFS()->IsServiceSupported(FS_SERVICE_MOVEFROMFS) ? DROPEFFECT_MOVE : 0) |
                                           (panel->GetPluginFS()->IsServiceSupported(FS_SERVICE_COPYFROMFS) ? DROPEFFECT_COPY : 0);
                    CSalMaxPathBuffer srcFSPath; // feature 528
                    if (srcFSPath.Get() != NULL)
                        panel->GetPluginFS()->GetCurrentFullPath(srcFSPath, srcFSPath.Size()); // "" when it has none
                    else
                        TRACE_E(LOW_MEMORY); // NULL: no source path is offered
                    panel->GetPluginFS()->GetAllowedDropEffects(0 /* start */, NULL, &allowedEffects);
                    DoDragFromArchiveOrFS(panel, dropDone, targetPath, operation, realDraggedPath,
                                          allowedEffects, 2 /* FS */, srcFSPath, action == saLeftDragFiles);
                    panel->GetPluginFS()->GetAllowedDropEffects(2 /* end */, NULL, NULL);

                    if (dropDone) // let the operation complete
                    {
                        char* p = targetPath.Size() > 0 ? DupStr(targetPath.Get()) : NULL;
                        if (p != NULL)
                            PostMessage(panel->HWindow, WM_USER_DROPFROMFS, (WPARAM)p, operation);
                    }
                    else if (MainWindow->GetActivePanel() != panel)
                        panel->QFEndAtPathChange(); // feature 244: dropped elsewhere, nothing to post
                }
            }
        }

        // raise the thread priority again, the operation has finished
        SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_ABOVE_NORMAL);

        if (indexes != NULL)
            delete[] (indexes);
        EndStopRefresh();
        return;
    }

    if (!panel->Is(ptDisk) && !panel->Is(ptZIPArchive))
    {
        if (indexes != NULL)
            delete[] (indexes);
        EndStopRefresh();
        return; // for safety do not allow other panel types further
    }

#ifndef _WIN64
    char redirectedDir[MAX_PATH];
    char msg[300 + MAX_PATH];
#endif // _WIN64
    switch (action)
    {
    case saPermissions:
    case saProperties:
    {
        CALL_STACK_MESSAGE1("ShellAction::properties");
        if (useSelection)
        {
#ifndef _WIN64
            if (ContainsWin64RedirectedDir(panel, (count == 0) ? &index : indexes, (count == 0) ? 1 : count, redirectedDir, TRUE))
            {
                _snprintf_s(msg, _TRUNCATE, LoadStrU8(IDS_ERROPENPROPSELCONTW64ALIAS), redirectedDir);
                SalMessageBox(MainWindow->HWindow, msg, LoadStrU8(IDS_ERRORTITLE), MB_OK | MB_ICONEXCLAMATION);
            }
            else
            {
#endif // _WIN64
                CTmpEnumData data;
                data.Indexes = (count == 0) ? &index : indexes;
                data.Panel = panel;
                IContextMenu2* menu = NULL;
                if (!ShellNamesRefused(MainWindow->HWindow, shellPath, (count == 0) ? 1 : count, EnumFileNames, &data)) // feature 542: never the properties of another item
                    menu = CreateIContextMenu2(MainWindow->HWindow, shellPath, // feature 454: the items' folder
                                               (count == 0) ? 1 : count,
                                               EnumFileNames, &data);
                if (menu != NULL)
                {
                    CShellExecuteWnd shellExecuteWnd;
                    CMINVOKECOMMANDINFOEX ici;
                    ZeroMemory(&ici, sizeof(CMINVOKECOMMANDINFOEX));
                    ici.cbSize = sizeof(CMINVOKECOMMANDINFOEX);
                    ici.fMask = CMIC_MASK_PTINVOKE;
                    ici.hwnd = shellExecuteWnd.Create(MainWindow->HWindow, "SEW: ShellAction::properties");
                    ici.lpVerb = "properties";
                    char pageName[200];
                    if (action == saPermissions)
                    {
                        // force opening the Security tab; unfortunately we must pass the string for the OS localization
                        ici.lpParameters = pageName;
                        if (!GetACLUISecurityPageName(pageName, 200))
                            lstrcpy(pageName, "Security"); // if the name could not be retrieved, use the English "Security" and accept that localized versions will quietly not work
                    }
                    ici.lpDirectory = shellPath;
                    ici.nShow = SW_SHOWNORMAL;
                    GetLeftTopCornert(&ici.ptInvoke, posByMouse, useSelection, panel);

                    AuxInvokeAndRelease(menu, (CMINVOKECOMMANDINFO*)&ici);
                }
#ifndef _WIN64
            }
#endif // _WIN64
        }
        break;
    }

    case saCopyToClipboard:
    case saCutToClipboard:
    {
        CALL_STACK_MESSAGE1("ShellAction::copy_cut_clipboard");
        if (useSelection)
        {
#ifndef _WIN64
            if (action == saCutToClipboard &&
                ContainsWin64RedirectedDir(panel, (count == 0) ? &index : indexes, (count == 0) ? 1 : count, redirectedDir, FALSE))
            {
                _snprintf_s(msg, _TRUNCATE, LoadStrU8(IDS_ERRCUTSELCONTW64ALIAS), redirectedDir);
                SalMessageBox(MainWindow->HWindow, msg, LoadStrU8(IDS_ERRORTITLE), MB_OK | MB_ICONEXCLAMATION);
            }
            else
            {
#endif // _WIN64
                CTmpEnumData data;
                data.Indexes = (count == 0) ? &index : indexes;
                data.Panel = panel;
                // feature 027: selections with full names beyond MAX_PATH cannot go through
                // the shell "copy"/"cut" verb (its PIDL parser rejects them and nothing
                // lands on the clipboard) -- build our own wide CF_HDROP instead;
                // sub-MAX_PATH selections keep the legacy shell route unchanged
                BOOL longPathClip = ClipboardSelectionNeedsLongPathData(panel, data.Indexes, (count == 0) ? 1 : count) ||
                                    ClipboardSelectionNeedsExactPaths(panel, data.Indexes, (count == 0) ? 1 : count);
                BOOL clipboardSet = FALSE;
                IContextMenu2* menu = NULL;
                if (longPathClip)
                    clipboardSet = PlaceLongPathSelectionOnClipboard(panel, data.Indexes, (count == 0) ? 1 : count);
                else
                {
                    menu = CreateIContextMenu2(MainWindow->HWindow, shellPath, (count == 0) ? 1 : count,
                                               EnumFileNames, &data);
                    // feature 523: when the shell gives no menu for any other reason, the copy put nothing
                    // on the clipboard, without a word; the program's own CF_HDROP carries every name
                    if (menu == NULL)
                        clipboardSet = PlaceLongPathSelectionOnClipboard(panel, data.Indexes, (count == 0) ? 1 : count);
                }
                if (menu != NULL || clipboardSet)
                {
                    if (menu != NULL)
                    {
                        CShellExecuteWnd shellExecuteWnd;
                        CMINVOKECOMMANDINFO ici;
                        ici.cbSize = sizeof(CMINVOKECOMMANDINFO);
                        ici.fMask = 0;
                        ici.lpVerb = (action == saCopyToClipboard) ? "copy" : "cut";
                        ici.hwnd = shellExecuteWnd.Create(MainWindow->HWindow, "SEW: ShellAction::copy_cut_clipboard verb=%s", ici.lpVerb);
                        ici.lpParameters = NULL;
                        ici.lpDirectory = shellPath;
                        ici.nShow = SW_SHOWNORMAL;
                        ici.dwHotKey = 0;
                        ici.hIcon = 0;

                        AuxInvokeAndRelease(menu, &ici);
                    }

                    // clipboard change, verify it...
                    IdleRefreshStates = TRUE;  // force a check of the state variables on the next Idle
                    IdleCheckClipboard = TRUE; // also let it check the clipboard

                    BOOL repaint = FALSE;
                    if (panel->CutToClipChanged)
                    {
                        // before CUT and COPY clear the CutToClip flag
                        panel->ClearCutToClipFlag(FALSE);
                        repaint = TRUE;
                    }
                    CFilesWindow* anotherPanel = MainWindow->LeftPanel == panel ? MainWindow->RightPanel : MainWindow->LeftPanel;
                    BOOL samePaths = panel->Is(ptDisk) && anotherPanel->Is(ptDisk) &&
                                     SalPathEqualOrdinalCI(panel->GetPath(), anotherPanel->GetPath());
                    if (anotherPanel->CutToClipChanged)
                    {
                        // before CUT and COPY clear the CutToClip flag on the other panel as well
                        anotherPanel->ClearCutToClipFlag(!samePaths);
                    }

                    if (action != saCopyToClipboard)
                    {
                        // for CUT set the file's CutToClip bit (ghosted)
                        int idxCount = count;
                        int* idxs = (idxCount == 0) ? &index : indexes;
                        if (idxCount == 0)
                            idxCount = 1;
                        int i;
                        for (i = 0; i < idxCount; i++)
                        {
                            int idx = idxs[i];
                            CFileData* f = (idx < panel->Dirs->Count) ? &panel->Dirs->At(idx) : &panel->Files->At(idx - panel->Dirs->Count);
                            f->CutToClip = 1;
                            f->Dirty = 1;
                            if (samePaths) // select the file/directory in the other panel (quadratic complexity, not great ...)
                            {
                                // search among directories or among files; feature 092: the file system's identity
                                // rule - feature 261 (salnamerun.h): the byte-identical item, else the only one of the
                                // same name ignoring case (in a case-sensitive folder the first case-insensitive
                                // match of "A.txt" was its twin "a.txt", ghosted instead)
                                CFilesArray* list = (idx < panel->Dirs->Count) ? anotherPanel->Dirs : anotherPanel->Files;
                                int k = SalNamePickIndex(list->Count, f->Name, (int)f->NameLen,
                                                         [list](int item, const char** n, int* len)
                                                         {
                                                             *n = list->At(item).Name;
                                                             *len = (int)list->At(item).NameLen;
                                                         });
                                if (k != -1)
                                {
                                    CFileData* f2 = &list->At(k);
                                    f2->CutToClip = 1;
                                    f2->Dirty = 1;
                                }
                            }
                        }
                        panel->CutToClipChanged = TRUE;
                        if (samePaths)
                            anotherPanel->CutToClipChanged = TRUE;
                        repaint = TRUE;
                    }

                    if (repaint)
                        panel->RepaintListBox(DRAWFLAG_DIRTY_ONLY | DRAWFLAG_SKIP_VISTEST);
                    if (samePaths)
                        anotherPanel->RepaintListBox(DRAWFLAG_DIRTY_ONLY | DRAWFLAG_SKIP_VISTEST);

                    // we also set the preferred drop effect + origin from Salamander
                    SetClipCutCopyInfo(panel->HWindow, action == saCopyToClipboard, TRUE);
                }
#ifndef _WIN64
            }
#endif // _WIN64
        }
        break;
    }

    case saLeftDragFiles:
    case saRightDragFiles:
    {
        CALL_STACK_MESSAGE1("ShellAction::drag_files");
        if (useSelection)
        {
            CTmpEnumData data;
            data.Indexes = (count == 0) ? &index : indexes;
            data.Panel = panel;
            // feature 542: an item the shell would read as another one goes in its exact form in the
            // program's own data object (the drag was refused without a word); no link then - the
            // program does not make links by a drag itself, and the shell cannot name the item
            DWORD allowedEffects = DROPEFFECT_MOVE | DROPEFFECT_LINK | DROPEFFECT_COPY;
            IDataObject* dataObject = NULL;
            CShellItemPaths paths;
            BOOL collected = paths.Collect(shellPath, (count == 0) ? 1 : count, EnumFileNames, &data); // feature 454: the items' folder
            BOOL exact = collected && paths.FirstAltered() != NULL;
            if (!exact)
                dataObject = CreateIDataObject(MainWindow->HWindow, shellPath, (count == 0) ? 1 : count,
                                               EnumFileNames, &data);
            if (dataObject == NULL && collected) // also: the shell made no object (a path too long for it)
            {
                dataObject = paths.CreateDataObject();
                allowedEffects = DROPEFFECT_MOVE | DROPEFFECT_COPY;
            }
            CImpIDropSource* dropSource = new CImpIDropSource(FALSE);

            if (dataObject != NULL && dropSource != NULL)
            {
                DWORD dwEffect;
                HRESULT hr;
                DropSourcePanel = panel;
                hr = DoDragDrop(dataObject, dropSource, allowedEffects, &dwEffect);
                DropSourcePanel = NULL;
            }

            ShellActionAux7(dataObject, dropSource);
        }
        break;
    }

    case saContextMenu:
    {
        CALL_STACK_MESSAGE1("ShellAction::context_menu");

        // calculate the top-left corner of the context menu
        POINT pt;
        GetLeftTopCornert(&pt, posByMouse, useSelection, panel);

        if (panel->Is(ptZIPArchive))
        {
            if (useSelection) // only when it concerns items in the panel (not the current path in the panel)
            {
                // if command states need to be computed, do it (ArchiveMenu.UpdateItemsState uses them)
                RequestIdleClipCheckIfBusy(); // feature 375: a clipboard busy at the last check is looked at again
                MainWindow->OnEnterIdle();

                // let the enabler set the states and open the menu
                ArchiveMenu.UpdateItemsState();
                DWORD cmd = ArchiveMenu.Track(MENU_TRACK_RETURNCMD | MENU_TRACK_RIGHTBUTTON,
                                              pt.x, pt.y, panel->GetListBoxHWND(), NULL);
                // send the result to the main window
                if (cmd != 0)
                    PostMessage(MainWindow->HWindow, WM_COMMAND, cmd, 0);
            }
            else
            {
                if (onlyPanelMenu) // context menu in the panel (behind the items) -> paste only
                {
                    // if command states need to be computed, do it (ArchivePanelMenu.UpdateItemsState uses them)
                    RequestIdleClipCheckIfBusy(); // feature 375: a clipboard busy at the last check is looked at again
                    MainWindow->OnEnterIdle();

                    // let the enabler set the states and open the menu
                    ArchivePanelMenu.UpdateItemsState();

                    // if this is a "change directory" type paste, show it in the Paste item
                    char text[600];
                    char tail[100];
                    tail[0] = 0;

                    // UTF-8 like every label of the program's menus (feature 464)
                    lstrcpyn(text, LoadStrU8(IDS_ARCHIVEMENU_CLIPPASTE), _countof(text));

                    if (EnablerPastePath &&
                        (!panel->Is(ptDisk) || !EnablerPasteFiles) && // PasteFiles has priority
                        !EnablerPasteFilesToArcOrFS)                  // PasteFilesToArcOrFS has priority
                    {
                        char* p = strrchr(text, '\t');
                        if (p != NULL)
                            lstrcpyn(tail, p, _countof(tail));
                        else
                            p = text + strlen(text);

                        if (_snprintf_s(p, _countof(text) - (p - text), _TRUNCATE, " (%s)%s", LoadStrU8(IDS_PASTE_CHANGE_DIRECTORY), tail) < 0)
                            strcpy(p, tail); // never a label cut inside a character: without the suffix
                    }

                    MENU_ITEM_INFO mii;
                    mii.Mask = MENU_MASK_STRING;
                    mii.String = text;
                    ArchivePanelMenu.SetItemInfo(CM_CLIPPASTE, FALSE, &mii);

                    DWORD cmd = ArchivePanelMenu.Track(MENU_TRACK_RETURNCMD | MENU_TRACK_RIGHTBUTTON,
                                                       pt.x, pt.y, panel->GetListBoxHWND(), NULL);
                    // send the result to the main window
                    if (cmd != 0)
                        PostMessage(MainWindow->HWindow, WM_COMMAND, cmd, 0);
                }
            }
        }
        else
        {
            BOOL uncRootPath = FALSE;
            if (panel->ContextMenu != NULL) // we got a crash likely caused by recursive calls via the message loop in contextPopup.Track (panel->ContextMenu was nulled, apparently when leaving the inner recursive call)
            {
                TRACE_E("ShellAction::context_menu: panel->ContextMenu must be NULL (probably forbidden recursive call)!");
            }
            else // ptDisk
            {
                HMENU h = CreatePopupMenu();

                UINT flags = CMF_NORMAL | CMF_EXPLORE;
                // handle the Shift key press – extended context menu, under W2K it contains for example Run as...
#define CMF_EXTENDEDVERBS 0x00000100 // rarely used verbs
                BOOL shiftPressed = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
                if (shiftPressed)
                    flags |= CMF_EXTENDEDVERBS;

                if (useSelection && count <= 1)
                    flags |= CMF_CANRENAME;

                BOOL alreadyHaveContextMenu = FALSE;

                if (onlyPanelMenu)
                {
#ifndef _WIN64
                    if (IsWin64RedirectedDir(shellPath, NULL, TRUE))
                    {
                        SalMessageBox(MainWindow->HWindow, LoadStrU8(IDS_ERROPENMENUFORW64ALIAS),
                                      LoadStrU8(IDS_ERRORTITLE), MB_OK | MB_ICONEXCLAMATION);
                    }
                    else
                    {
#endif // _WIN64
                        if (SalPathWin32Alters(shellPath)) // feature 542: the menu was silently missing
                            ShowShellNameRefused(MainWindow->HWindow, shellPath);
                        panel->ContextMenu = CreateIContextMenu2(MainWindow->HWindow, shellPath);
                        if (panel->ContextMenu != NULL && h != NULL)
                        {
                            // work around a bug in the TortoiseHg shell extension: it has a global variable with mapping of item IDs
                            // in the THg menu and commands, i.e. in our case when two menus are obtained
                            // (panel->ContextMenu and panel->ContextSubmenuNew) so this mapping gets overwritten
                            // by a later obtained menu (QueryContextMenu call). As a result, commands from the menu obtained earlier
                            // cannot be executed; in the original version this affected panel->ContextSubmenuNew,
                            // which contains all panel context menu commands except Open and Explore:
                            // to work around this problem we take advantage of the fact that from panel->ContextMenu menu we only take
                            // Open and Explore, i.e. Windows commands unaffected by this bug, so
                            // it is enough to obtain the menu (call QueryContextMenu) from panel->ContextSubmenuNew as
                            // the second one in order
                            // NOTE: we cannot always do this, because if only the New menu is added,
                            //           it is reasonable to retrieve panel->ContextMenu as the second menu instead,
                            //           so that its commands work correctly (e.g. THg does not add anything to the New menu at all,
                            //           so the problem does not occur there)
                            ShellActionAux5(flags, panel, h);
                            alreadyHaveContextMenu = TRUE;
                        }
                        GetNewOrBackgroundMenu(MainWindow->HWindow, shellPath, panel->ContextSubmenuNew, 5000, 6000, TRUE);
                        uncRootPath = IsUNCRootPath(shellPath);
#ifndef _WIN64
                    }
#endif // _WIN64
                }
                else
                {
                    if (useSelection)
                    {
#ifndef _WIN64
                        if (ContainsWin64RedirectedDir(panel, (count == 0) ? &index : indexes, (count == 0) ? 1 : count, redirectedDir, TRUE))
                        {
                            _snprintf_s(msg, _TRUNCATE, LoadStrU8(IDS_ERROPENMENUSELCONTW64ALIAS), redirectedDir);
                            SalMessageBox(MainWindow->HWindow, msg, LoadStrU8(IDS_ERRORTITLE), MB_OK | MB_ICONEXCLAMATION);
                        }
                        else
                        {
#endif // _WIN64
                            CTmpEnumData data;
                            data.Indexes = (count == 0) ? &index : indexes;
                            data.Panel = panel;
                            if (!ShellNamesRefused(MainWindow->HWindow, shellPath, (count == 0) ? 1 : count, EnumFileNames, &data)) // feature 542: never a menu of another item
                                panel->ContextMenu = CreateIContextMenu2(MainWindow->HWindow, shellPath, (count == 0) ? 1 : count,
                                                                         EnumFileNames, &data);
#ifndef _WIN64
                        }
#endif // _WIN64
                    }
                    else
                    {
#ifndef _WIN64
                        if (IsWin64RedirectedDir(shellPath, NULL, TRUE))
                        {
                            SalMessageBox(MainWindow->HWindow, LoadStrU8(IDS_ERROPENMENUFORW64ALIAS),
                                          LoadStrU8(IDS_ERRORTITLE), MB_OK | MB_ICONEXCLAMATION);
                        }
                        else
                        {
#endif // _WIN64
                            if (SalPathWin32Alters(shellPath)) // feature 542: the menu was silently missing
                                ShowShellNameRefused(MainWindow->HWindow, shellPath);
                            panel->ContextMenu = CreateIContextMenu2(MainWindow->HWindow, shellPath);
                            GetNewOrBackgroundMenu(MainWindow->HWindow, shellPath, panel->ContextSubmenuNew, 5000, 6000, FALSE);
                            uncRootPath = IsUNCRootPath(shellPath);
#ifndef _WIN64
                        }
#endif // _WIN64
                    }
                }

                BOOL clipCopy = FALSE;             // is it "our copy"?
                BOOL clipCut = FALSE;              // is it "our cut"?
                BOOL cmdDelete = FALSE;            // is it "our delete"?
                BOOL cmdMapNetDrv = FALSE;         // is this our "Map Network Drive"? (only for a UNC root, let us not complicate life)
                DWORD cmd = 0;                     // command number for the context menu (10000 = "our paste")
                if (panel->ContextMenu != NULL && h != NULL)
                {
                    if (!alreadyHaveContextMenu)
                        ShellActionAux5(flags, panel, h);
                    RemoveUselessSeparatorsFromMenu(h);

                    char cmdName[2000]; // we intentionally use 2000 instead of 200; shell extensions sometimes write twice as much (idea: Unicode = 2 * "number of characters"), etc.
                    if (onlyPanelMenu)
                    {
                        // feature 375: the Paste items below read the Enabler* values; a clipboard
                        // busy at the last check is looked at again first
                        if (RequestIdleClipCheckIfBusy())
                            MainWindow->RefreshCommandStates(); // only the command states (not the rest of OnEnterIdle)
                        if (panel->ContextSubmenuNew->MenuIsAssigned())
                        {
                            HMENU bckgndMenu = panel->ContextSubmenuNew->GetMenu();
                            int bckgndMenuInsert = 0;
                            if (useSelection)
                                TRACE_E("Unexpected value in 'useSelection' (TRUE) in ShellAction(saContextMenu).");
                            int miCount = GetMenuItemCount(h);
                            MENUITEMINFO mi;
                            memset(&mi, 0, sizeof(mi));
                            char itemName[500]; // the Paste items below
                            int i;
                            for (i = 0; i < miCount; i++)
                            {
                                // feature 464: the label is copied WIDE and whole - the A copy cut it under
                                // the UTF-8 code page ("Otevrit" with r-caron became "Otev" with the cut of
                                // CMenuPopup::LoadFromHandle), GitHub #40
                                MENUITEMINFOW miw;
                                memset(&miw, 0, sizeof(miw)); // necessary here
                                miw.cbSize = sizeof(miw);
                                miw.fMask = MIIM_STATE | MIIM_TYPE | MIIM_ID | MIIM_SUBMENU;
                                miw.dwTypeData = NULL; // the length first
                                if (GetMenuItemInfoW(h, i, TRUE, &miw))
                                {
                                    if (miw.hSubMenu == NULL && (miw.fType & MFT_SEPARATOR) == 0) // not a submenu nor a separator
                                    {
                                        if (AuxGetCommandString(panel->ContextMenu, miw.wID, GCS_VERB, NULL, cmdName, 200) == NOERROR)
                                        {
                                            if (stricmp(cmdName, "explore") == 0 || stricmp(cmdName, "open") == 0)
                                            {
                                                WCHAR* labelW = NULL;
                                                if ((miw.fType & (MFT_BITMAP | MFT_OWNERDRAW)) == 0)
                                                {
                                                    UINT len = miw.cch;
                                                    labelW = (WCHAR*)malloc((len + 1) * sizeof(WCHAR));
                                                    if (labelW != NULL)
                                                    {
                                                        labelW[0] = 0;
                                                        miw.dwTypeData = labelW;
                                                        miw.cch = len + 1;
                                                        if (!GetMenuItemInfoW(h, i, TRUE, &miw))
                                                            labelW[0] = 0;
                                                        miw.dwTypeData = labelW;
                                                    }
                                                }
                                                if (labelW != NULL || (miw.fType & (MFT_BITMAP | MFT_OWNERDRAW)) != 0)
                                                {
                                                    InsertMenuItemW(bckgndMenu, bckgndMenuInsert++, TRUE, &miw);
                                                    if (labelW != NULL)
                                                        free(labelW);
                                                    if (bckgndMenuInsert == 2)
                                                        break; // we don't need any more items from here
                                                }
                                                else
                                                    TRACE_E(LOW_MEMORY);
                                            }
                                        }
                                    }
                                }
                                else
                                {
                                    DWORD err = GetLastError();
                                    TRACE_E("Unable to get item information from menu: " << GetErrorText(err));
                                }
                            }
                            if (bckgndMenuInsert > 0) // separate Explore + Open from the rest of the menu
                            {
                                // separator
                                mi.cbSize = sizeof(mi);
                                mi.fMask = MIIM_TYPE;
                                mi.fType = MFT_SEPARATOR;
                                mi.dwTypeData = NULL;
                                SalInsertMenuItemInfoU8(bckgndMenu, bckgndMenuInsert++, TRUE, &mi);
                            }

                            /* used by the export_mnu.py script, which generates salmenu.mnu for Translator
   keep synchronized with the InsertMenuItem() calls below...
MENU_TEMPLATE_ITEM PanelBkgndMenu[] =
{
  {MNTT_PB, 0
  {MNTT_IT, IDS_MENU_EDIT_PASTE
  {MNTT_IT, IDS_PASTE_CHANGE_DIRECTORY
  {MNTT_IT, IDS_MENU_EDIT_PASTELINKS   
  {MNTT_PE, 0
};
*/

                            // add the Paste command (if it is a "change directory" type paste, show it in the Paste item)
                            char tail[50];
                            tail[0] = 0;
                            strcpy(itemName, LoadStrU8(IDS_MENU_EDIT_PASTE)); // UTF-8: the item is inserted with SalInsertMenuItemU8 (feature 464)
                            if (EnablerPastePath && !EnablerPasteFiles) // PasteFiles has priority
                            {
                                char* p = strrchr(itemName, '\t');
                                if (p != NULL)
                                    strcpy(tail, p);
                                else
                                    p = itemName + strlen(itemName);

                                if (_snprintf_s(p, _countof(itemName) - (p - itemName), _TRUNCATE, " (%s)%s", LoadStrU8(IDS_PASTE_CHANGE_DIRECTORY), tail) < 0)
                                    strcpy(p, tail); // never a label cut inside a character: without the suffix
                            }
                            mi.cbSize = sizeof(mi);
                            mi.fMask = MIIM_STATE | MIIM_ID | MIIM_TYPE;
                            mi.fType = MFT_STRING;
                            mi.fState = EnablerPastePath || EnablerPasteFiles ? MFS_ENABLED : MFS_DISABLED;
                            mi.wID = 10000;
                            SalInsertMenuItemU8(bckgndMenu, bckgndMenuInsert++, TRUE, &mi, itemName); // localized text is UTF-8 (feature 010)

                            // add the Paste Shortcuts command
                            mi.cbSize = sizeof(mi);
                            mi.fMask = MIIM_STATE | MIIM_ID | MIIM_TYPE;
                            mi.fType = MFT_STRING;
                            mi.fState = EnablerPasteLinksOnDisk ? MFS_ENABLED : MFS_DISABLED;
                            mi.wID = 10001;
                            SalInsertMenuItemU8(bckgndMenu, bckgndMenuInsert++, TRUE, &mi, LoadStrU8(IDS_MENU_EDIT_PASTELINKS));

                            // insert a separator if it is not there yet
                            MENUITEMINFO mi2;
                            memset(&mi2, 0, sizeof(mi2));
                            mi2.cbSize = sizeof(mi);
                            mi2.fMask = MIIM_FTYPE;
                            if (!GetMenuItemInfo(bckgndMenu, bckgndMenuInsert, TRUE, &mi2) ||
                                (mi2.fType & MFT_SEPARATOR) == 0)
                            {
                                mi.cbSize = sizeof(mi);
                                mi.fMask = MIIM_TYPE;
                                mi.fType = MFT_SEPARATOR;
                                mi.dwTypeData = NULL;
                                SalInsertMenuItemInfoU8(bckgndMenu, bckgndMenuInsert++, TRUE, &mi);
                            }

                            DestroyMenu(h);
                            h = bckgndMenu;
                        }
                    }
                    else
                    {
                        // originally adding the New item was called before ShellActionAux5, but
                        // under Windows XP calling ShellActionAux5 caused the new item
                        // to be removed (when an Edit/Copy operation had been performed beforehand)
                        if (panel->ContextSubmenuNew->MenuIsAssigned())
                        {
                            MENUITEMINFO mi;

                            // separator
                            mi.cbSize = sizeof(mi);
                            mi.fMask = MIIM_TYPE;
                            mi.fType = MFT_SEPARATOR;
                            mi.dwTypeData = NULL;
                            SalInsertMenuItemInfoU8(h, -1, TRUE, &mi);

                            // New submenu
                            mi.cbSize = sizeof(mi);
                            mi.fMask = MIIM_STATE | MIIM_SUBMENU | MIIM_TYPE;
                            mi.fType = MFT_STRING;
                            mi.fState = MFS_ENABLED;
                            mi.hSubMenu = panel->ContextSubmenuNew->GetMenu();
                            SalInsertMenuItemU8(h, -1, TRUE, &mi, LoadStrU8(IDS_MENUNEWTITLE)); // localized text is UTF-8 (feature 010)
                        }
                    }

                    if (GetMenuItemCount(h) > 0) // protection against a completely cut-out menu
                    {
                        CMenuPopup contextPopup;
                        contextPopup.SetTemplateMenu(h);
                        cmd = contextPopup.Track(MENU_TRACK_RETURNCMD | MENU_TRACK_RIGHTBUTTON,
                                                 pt.x, pt.y, panel->GetListBoxHWND(), NULL);
                        //            for testing only -- show the menu via the Windows API
                        //            cmd = TrackPopupMenuEx(h, TPM_RETURNCMD | TPM_LEFTALIGN |
                        //                                   TPM_LEFTBUTTON, pt.x, pt.y, panel->GetListBoxHWND(), NULL);
                    }
                    else
                        cmd = 0;
                    if (cmd != 0)
                    {
                        CALL_STACK_MESSAGE1("ShellAction::context_menu::exec0");
                        if (cmd < 5000)
                        {
                            if (AuxGetCommandString(panel->ContextMenu, cmd, GCS_VERB, NULL, cmdName, 200) != NOERROR)
                            {
                                cmdName[0] = 0;
                            }
                        }
                        if (cmd == 10000 || cmd == 10001)
                            strcpy(pastePath, shellPath);
                        BOOL pasteRefused = FALSE; // feature 454: a refused paste runs no other command either
                        if (cmd < 5000 && stricmp(cmdName, "paste") == 0 && count <= 1)
                        {
                            if (useSelection) // paste into a subdirectory of shellPath
                            {
                                int specialIndex;
                                if (count == 1) // select
                                {
                                    panel->GetSelItems(1, &specialIndex);
                                }
                                else
                                    specialIndex = panel->GetCaretIndex(); // focus
                                if (specialIndex >= 0 && specialIndex < panel->Dirs->Count)
                                {
                                    // in a tree Name is relative to the root (feature 454): the path is
                                    // the root + Name; a path that does not fit is refused, never cut
                                    const char* subdir = panel->Dirs->At(specialIndex).Name;
                                    lstrcpyn(pastePath, panel->GetPath(), SAL_MAX_PATH_UTF8);
                                    if (SalPathAppend(pastePath, subdir, SAL_MAX_PATH_UTF8))
                                        cmd = 10000; // the command will be executed elsewhere
                                    else
                                    {
                                        SalMessageBox(MainWindow->HWindow, LoadStrU8(IDS_TOOLONGPATH), LoadStrU8(IDS_ERRORTITLE),
                                                      MB_OK | MB_ICONEXCLAMATION);
                                        pasteRefused = TRUE;
                                    }
                                }
                            }
                            else // paste do shellPath
                            {
                                strcpy(pastePath, shellPath);
                                cmd = 10000; // the command will be executed elsewhere
                            }
                        }
                        clipCopy = (cmd < 5000 && stricmp(cmdName, "copy") == 0);
                        clipCut = (cmd < 5000 && stricmp(cmdName, "cut") == 0);
                        cmdDelete = useSelection && (cmd < 5000 && stricmp(cmdName, "delete") == 0);

                        // Map Network Drive command is 40 on XP, 43 on W2K, and only on Vista does it have a defined cmdName
                        cmdMapNetDrv = uncRootPath && (stricmp(cmdName, "connectNetworkDrive") == 0 ||
                                                       !WindowsVistaAndLater && cmd == 40);

                        if (cmd != 10000 && cmd != 10001 && !clipCopy && !clipCut && !cmdDelete && !cmdMapNetDrv && !pasteRefused)
                        {
                            if (cmd < 5000 && stricmp(cmdName, "rename") == 0)
                            {
                                int specialIndex;
                                if (count == 1) // select
                                {
                                    panel->GetSelItems(1, &specialIndex);
                                }
                                else
                                    specialIndex = -1;           // focus
                                panel->RenameFile(specialIndex); // only a drive is relevant (enabling "Rename" is not necessary)
                            }
                            else
                            {
                                BOOL releaseLeft = FALSE;                  // disconnect the left panel from the drive?
                                BOOL releaseRight = FALSE;                 // disconnect the right panel from the drive?
                                if (!useSelection && cmd < 5000 &&         // this is a context menu for a directory
                                    stricmp(cmdName, "properties") != 0 && // not necessary for properties
                                    stricmp(cmdName, "find") != 0 &&       // not necessary for Find
                                    stricmp(cmdName, "open") != 0 &&       // not necessary for Open
                                    stricmp(cmdName, "explore") != 0 &&    // not necessary for Explore
                                    stricmp(cmdName, "link") != 0)         // not necessary for Create Shortcut
                                {
                                    char root[SAL_ROOT_PATH_SIZE];
                                    GetRootPath(root, shellPath, _countof(root));
                                    if (strlen(root) >= strlen(shellPath)) // menu for the whole drive - because of commands like
                                    {                                             // for "format..." we must "take our hands off" the media
                                        CFilesWindow* win;
                                        int i;
                                        for (i = 0; i < 2; i++)
                                        {
                                            win = i == 0 ? MainWindow->LeftPanel : MainWindow->RightPanel;
                                            if (HasTheSameRootPath(win->GetPath(), root)) // the same drive (UNC and normal)
                                            {
                                                if (i == 0)
                                                    releaseLeft = TRUE;
                                                else
                                                    releaseRight = TRUE;
                                            }
                                        }
                                    }
                                }

                                CALL_STACK_MESSAGE1("ShellAction::context_menu::exec1");
                                if (!useSelection || count == 0 && index < panel->Dirs->Count ||
                                    count == 1 && indexes[0] < panel->Dirs->Count)
                                {
                                    SetCurrentDirectoryToSystem(); // so the drive can also be unmapped from the panel
                                }
                                else
                                {
                                    // feature 014: set the working directory as Unicode; an ANSI cwd with
                                    // non-ANSI characters (e.g. "...\Můj disk\AI") is mis-decoded so Open With
                                    // fails ("The directory name is invalid")
                                    // (for files whose names contain spaces: to make Open With work even for
                                    // Microsoft Paint; feature 520: no code-page retry)
                                    SalSetCurrentDirectoryU8(shellPath);
                                }

                                DWORD disks = GetLogicalDrives();

                                CShellExecuteWnd shellExecuteWnd;
                                // feature 014: pass the working directory as Unicode (see ExecuteAssociation)
                                WCHAR* iciDirW = SalU8ToWAlloc(shellPath);
                                CMINVOKECOMMANDINFOEX ici;
                                ZeroMemory(&ici, sizeof(CMINVOKECOMMANDINFOEX));
                                ici.cbSize = sizeof(CMINVOKECOMMANDINFOEX);
                                ici.fMask = CMIC_MASK_PTINVOKE | (iciDirW != NULL ? CMIC_MASK_UNICODE : 0);
                                if (CanUseShellExecuteWndAsParent(cmdName))
                                    ici.hwnd = shellExecuteWnd.Create(MainWindow->HWindow, "SEW: ShellAction::context_menu cmd=%d", cmd);
                                else
                                    ici.hwnd = MainWindow->HWindow;
                                if (cmd < 5000)
                                {
                                    ici.lpVerb = MAKEINTRESOURCE(cmd);
                                    ici.lpVerbW = (LPCWSTR)MAKEINTRESOURCEW(cmd);
                                }
                                else
                                {
                                    ici.lpVerb = MAKEINTRESOURCE(cmd - 5000);
                                    ici.lpVerbW = (LPCWSTR)MAKEINTRESOURCEW(cmd - 5000);
                                }
                                ici.lpDirectory = shellPath;
                                ici.lpDirectoryW = iciDirW;
                                ici.nShow = SW_SHOWNORMAL;
                                ici.ptInvoke = pt;

                                panel->FocusFirstNewItem = TRUE; // for both WinZip and its archives and the New menu (works well only when the panel is auto-refreshing)
                                if (cmd < 5000)
                                {
                                    BOOL changeToFixedDrv = cmd == 35; // "format" is not modal, requires switching to a fixed drive
                                    if (releaseLeft)
                                    {
                                        if (changeToFixedDrv)
                                        {
                                            MainWindow->LeftPanel->ChangeToFixedDrive(MainWindow->LeftPanel->HWindow);
                                        }
                                        else
                                            MainWindow->LeftPanel->HandsOff(TRUE);
                                    }
                                    if (releaseRight)
                                    {
                                        if (changeToFixedDrv)
                                        {
                                            MainWindow->RightPanel->ChangeToFixedDrive(MainWindow->RightPanel->HWindow);
                                        }
                                        else
                                            MainWindow->RightPanel->HandsOff(TRUE);
                                    }

                                    AuxInvokeCommand(panel, (CMINVOKECOMMANDINFO*)&ici);

                                    // we intercept cut/copy/paste, but just to be safe we still execute the refresh of the clipboard enablers:
                                    IdleRefreshStates = TRUE;  // force a check of the state variables on the next Idle
                                    IdleCheckClipboard = TRUE; // also let it check the clipboard

                                    if (releaseLeft && !changeToFixedDrv)
                                        MainWindow->LeftPanel->HandsOff(FALSE);
                                    if (releaseRight && !changeToFixedDrv)
                                        MainWindow->RightPanel->HandsOff(FALSE);

                                    //---  refresh directories that are not refreshed automatically
                                    // report the change in the current directory and its subdirectories (just to be safe)
                                    MainWindow->PostChangeOnPathNotification(shellPath, TRUE);
                                }
                                else
                                {
                                    if (panel->ContextSubmenuNew->MenuIsAssigned()) // an exception might have occurred
                                    {
                                        AuxInvokeCommand2(panel, (CMINVOKECOMMANDINFO*)&ici);

                                        //---  refresh directories that are not refreshed automatically
                                        // report the change in the current directory (a new file/directory can probably only be created there)
                                        MainWindow->PostChangeOnPathNotification(shellPath, FALSE);
                                    }
                                }

                                if (iciDirW != NULL)
                                    free(iciDirW); // feature 014

                                if (GetLogicalDrives() < disks) // unmapping
                                {
                                    if (MainWindow->LeftPanel->CheckPath(FALSE) != ERROR_SUCCESS)
                                        MainWindow->LeftPanel->ChangeToRescuePathOrFixedDrive(MainWindow->LeftPanel->HWindow);
                                    if (MainWindow->RightPanel->CheckPath(FALSE) != ERROR_SUCCESS)
                                        MainWindow->RightPanel->ChangeToRescuePathOrFixedDrive(MainWindow->RightPanel->HWindow);
                                }
                            }
                        }
                    }
                }
                {
                    CALL_STACK_MESSAGE1("ShellAction::context_menu::release");
                    ShellActionAux6(panel);
                    if (h != NULL)
                        DestroyMenu(h);
                }

                if (cmd == 10000) // our own "paste" on pastePath
                {
                    if (!panel->ClipboardPaste(FALSE, FALSE, pastePath))
                        panel->ClipboardPastePath(); // regular paste failed, we probably just need to change the current path
                }
                else
                {
                    if (cmd == 10001) // our own "paste shortcuts" on pastePath
                    {
                        panel->ClipboardPaste(TRUE, FALSE, pastePath);
                    }
                    else
                    {
                        if (clipCopy) // our own "copy"
                        {
                            panel->ClipboardCopy(); // recursive ShellAction call
                        }
                        else
                        {
                            if (clipCut) // our own "cut"
                            {
                                panel->ClipboardCut(); // recursive ShellAction call
                            }
                            else
                            {
                                if (cmdDelete)
                                {
                                    PostMessage(MainWindow->HWindow, WM_COMMAND, CM_DELETEFILES, 0);
                                }
                                else
                                {
                                    if (cmdMapNetDrv) // is this our "Map Network Drive"? (only for a UNC root, let us not complicate life)
                                    {
                                        panel->ConnectNet(TRUE);
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
        break;
    }
    }

    if (count != 0)
        delete[] (indexes);

    EndStopRefresh();
}

const char* ReturnNameFromParam(int, void* param)
{
    return (const char*)param;
}

void ExecuteAssociationAux(IContextMenu2* menu, CMINVOKECOMMANDINFO& ici)
{
    CALL_STACK_MESSAGE_NONE

    // temporarily lower the thread priority so a confused shell extension does not eat the CPU
    HANDLE hThread = GetCurrentThread(); // pseudo-handle, no need to release it
    int oldThreadPriority = GetThreadPriority(hThread);
    SetThreadPriority(hThread, THREAD_PRIORITY_NORMAL);

    __try
    {
        menu->InvokeCommand(&ici);
    }
    __except (CCallStack::HandleException(GetExceptionInformation(), 21))
    {
        ICExceptionHasOccured++;
    }

    SetThreadPriority(hThread, oldThreadPriority);
}

void ExecuteAssociationAux2(IContextMenu2* menu, HMENU h, DWORD flags)
{
    CALL_STACK_MESSAGE_NONE

    // temporarily lower the thread priority so a confused shell extension does not eat the CPU
    HANDLE hThread = GetCurrentThread(); // pseudo-handle, no need to release it
    int oldThreadPriority = GetThreadPriority(hThread);
    SetThreadPriority(hThread, THREAD_PRIORITY_NORMAL);

    __try
    {
        menu->QueryContextMenu(h, 0, 0, -1, flags);
    }
    __except (CCallStack::HandleException(GetExceptionInformation(), 22))
    {
        QCMExceptionHasOccured++;
    }

    SetThreadPriority(hThread, oldThreadPriority);
}

void ExecuteAssociationAux3(IContextMenu2* menu)
{
    __try
    {
        menu->Release();
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        RelExceptionHasOccured++;
    }
}

extern DWORD ExecuteAssociationTlsIndex; // allows only one call at a time (prevents recursion) in each thread

void ExecuteAssociation(HWND hWindow, const char* path, const char* name)
{
    CALL_STACK_MESSAGE3("ExecuteAssociation(, %s, %s)", path, name);

    if (ExecuteAssociationTlsIndex == TLS_OUT_OF_INDEXES || // TLS is not allocated (always false)
        TlsGetValue(ExecuteAssociationTlsIndex) == 0)       // this is not a recursive call
    {
        if (ExecuteAssociationTlsIndex != TLS_OUT_OF_INDEXES) // a new call is not possible
            TlsSetValue(ExecuteAssociationTlsIndex, (void*)1);

        //  MainWindow->ReleaseMenuNew();  // Windows are not built for multiple context menus

        // feature 542: the association would open another item (neither salopen.exe nor the shell has
        // an exact form of the name)
        if (ShellNamesRefused(hWindow, path, 1, ReturnNameFromParam, (void*)name))
        {
            if (ExecuteAssociationTlsIndex != TLS_OUT_OF_INDEXES) // a new call is possible now
                TlsSetValue(ExecuteAssociationTlsIndex, (void*)0);
            return;
        }

        if (Configuration.UseSalOpen)
        {
            // try to open the association via salopen.exe
            // (feature 525: on the heap, whole; low memory = the classic way below)
            CSalHeapString execName;
            if (execName.Copy(path, strlen(name) + 2) &&
                SalPathAppend(execName.Get(), name, execName.Size()) && SalOpenExecute(hWindow, execName.Get()))
            {
                if (ExecuteAssociationTlsIndex != TLS_OUT_OF_INDEXES) // a new call is possible now
                    TlsSetValue(ExecuteAssociationTlsIndex, (void*)0);
                return; // done, it was launched in the salopen.exe process
            }

            // if salopen.exe fails, launch the classic way (there is a risk of open handles in the directory)
        }

        IContextMenu2* menu = CreateIContextMenu2(hWindow, path, 1,
                                                  ReturnNameFromParam, (void*)name);
        if (menu != NULL)
        {
            CALL_STACK_MESSAGE1("ExecuteAssociation::1");
            HMENU h = CreatePopupMenu();
            if (h != NULL)
            {
                DWORD flags = CMF_DEFAULTONLY | ((GetKeyState(VK_SHIFT) & 0x8000) ? CMF_EXPLORE : 0);
                ExecuteAssociationAux2(menu, h, flags);

                UINT cmd = GetMenuDefaultItem(h, FALSE, GMDI_GOINTOPOPUPS);
                if (cmd == -1) // we did not find default item -> try searching only among verbs
                {
                    DestroyMenu(h);
                    h = CreatePopupMenu();
                    if (h != NULL)
                    {
                        ExecuteAssociationAux2(menu, h, CMF_VERBSONLY | CMF_DEFAULTONLY);

                        cmd = GetMenuDefaultItem(h, FALSE, GMDI_GOINTOPOPUPS);
                        if (cmd == -1)
                            cmd = 0; // try the "default verb" (index 0)
                    }
                }
                if (cmd != -1)
                {
                    CShellExecuteWnd shellExecuteWnd;
                    // feature 014: pass the working directory as Unicode. 'path' is
                    // UTF-8; an ANSI lpDirectory with non-ANSI characters (e.g.
                    // "...\Můj disk\AI") is mis-decoded by the shell, so the verb's
                    // CreateProcess fails with ERROR_DIRECTORY ("The directory name
                    // is invalid"). CMINVOKECOMMANDINFOEX + lpDirectoryW fixes it;
                    // the ANSI lpDirectory stays as the fallback.
                    WCHAR* dirW = SalU8ToWAlloc(path);
                    CMINVOKECOMMANDINFOEX ici;
                    memset(&ici, 0, sizeof(ici));
                    ici.cbSize = sizeof(CMINVOKECOMMANDINFOEX);
                    ici.fMask = (dirW != NULL) ? CMIC_MASK_UNICODE : 0;
                    ici.hwnd = shellExecuteWnd.Create(hWindow, "SEW: ExecuteAssociation cmd=%d", cmd);
                    ici.lpVerb = MAKEINTRESOURCE(cmd);
                    ici.lpVerbW = (LPCWSTR)MAKEINTRESOURCEW(cmd);
                    ici.lpParameters = NULL;
                    ici.lpDirectory = path;
                    ici.lpDirectoryW = dirW;
                    ici.nShow = SW_SHOWNORMAL;

                    CALL_STACK_MESSAGE1("ExecuteAssociation::2");
                    ExecuteAssociationAux(menu, (CMINVOKECOMMANDINFO&)ici);
                    if (dirW != NULL)
                        free(dirW);
                }
                DestroyMenu(h);
            }
            CALL_STACK_MESSAGE1("ExecuteAssociation::3");
            ExecuteAssociationAux3(menu);
        }

        if (ExecuteAssociationTlsIndex != TLS_OUT_OF_INDEXES) // a new call is possible now
            TlsSetValue(ExecuteAssociationTlsIndex, (void*)0);
    }
    else
    {
        // TRACE_E("Attempt to call ExecuteAssociation() recursively! (skipping this call...)");
        // ask whether Salamander should continue or generate a bug report
        if (SalMessageBox(hWindow, LoadStrU8(IDS_SHELLEXTBREAK4), SALAMANDER_TEXT_VERSION,
                          MSGBOXEX_CONTINUEABORT | MB_ICONINFORMATION | MSGBOXEX_SETFOREGROUND) == IDABORT)
        { // break into the debugger
            strcpy(BugReportReasonBreak, "Attempt to call ExecuteAssociation() recursively.");
            TaskList.FireEvent(TASKLIST_TODO_BREAK, GetCurrentProcessId());
            // freeze this thread
            while (1)
                Sleep(1000);
        }
    }
}

// returns TRUE if it is "safe" to provide a special invisible window as the parent window to the shell extension,
// which the shell extension could kill via DestroyWindow (normally it closes Explorer, but used to crash Salamander)
// there are exceptions when the Salamander main window must be passed as the parent
BOOL CanUseShellExecuteWndAsParent(const char* cmdName)
{
    // for Map Network Drive we cannot use shellExecuteWnd, otherwise it hangs (MainWindow->HWindow gets disabled and the Map Network Drive window does not open)
    if (WindowsVistaAndLater && stricmp(cmdName, "connectNetworkDrive") == 0)
        return FALSE;

    // under Windows 8 Open With misbehaved – when selecting a custom program, the Open dialog did not appear
    // https://forum.altap.cz/viewtopic.php?f=16&t=6730 a https://forum.altap.cz/viewtopic.php?t=6782
    // the problem is that the code returns from Invoke, but later MS accesses the parent window, which we have already destroyed
    // TODO: one possible solution would be to keep ShellExecuteWnd alive (a child window stretched over the entire Salamander area, completely in the background)
    // we would just have to verify before passing it that it still exists (no one destroyed it)
    // TODO2: I tried the idea and specifically under W8 with Open With it does not work; the Open dialog is not modal to our main window (or the Find window)
    // for now we will pass Salamander's main window in this case
    if (Windows8AndLater && stricmp(cmdName, "openas") == 0)
        return FALSE;

    // for the other cases (the majority) we can use ShellExecuteWnd
    return TRUE;
}

/*
//const char *EnumFileNamesFunction_OneFile(int index, void *param)
//{
//  return (const char *)param;
//}

BOOL MakeFileAvailOfflineIfOneDriveOnWin81(HWND parent, const char *name)
{
  CALL_STACK_MESSAGE2("MakeFileAvailOfflineIfOneDriveOnWin81(, %s)", name);

  BOOL ret = TRUE;    // ATTENTION: missing support for OneDriveBusinessStorages, add it if needed!!!
  if (Windows8_1AndLater && OneDrivePath[0] != 0 && strlen(name) < MAX_PATH)
  {
    char path[MAX_PATH];
    char *cutName;
    strcpy_s(path, name);
    if (CutDirectory(path, &cutName) && SalPathIsPrefix(OneDrivePath, path)) // handle it only under the OneDrive folder
    {
      BOOL makeOffline = FALSE;
      WIN32_FIND_DATA findData;
      HANDLE hFind = FindFirstFile(name, &findData);
      if (hFind != INVALID_HANDLE_VALUE)
      {
        makeOffline = IsFilePlaceholder(&findData);
        FindClose(hFind);
      }

      if (makeOffline)  // convert the file to offline
      {
        // doing it this stupid way will not work; it is asynchronous and that offline conversion (download from the network)
        // may happen a minute later or not at all; we have no control over it,
        // wait until it can be done via some Win32 API
//        IContextMenu2 *menu = CreateIContextMenu2(parent, path, 1, EnumFileNamesFunction_OneFile, cutName);
//        if (menu != NULL)
//        {
//          CShellExecuteWnd shellExecuteWnd;
//          CMINVOKECOMMANDINFO ici;
//          ici.cbSize = sizeof(CMINVOKECOMMANDINFO);
//          ici.fMask = 0;
//          ici.hwnd = shellExecuteWnd.Create(parent, "SEW: MakeFileAvailOfflineIfOneDriveOnWin81");
//          ici.lpVerb = "MakeAvailableOffline";
//          ici.lpParameters = NULL;
//          ici.lpDirectory = path;
//          ici.nShow = SW_SHOWNORMAL;
//          ici.dwHotKey = 0;
//          ici.hIcon = 0;
//
//          TRACE_I("SafeInvokeCommand");
//          ret = SafeInvokeCommand(menu, ici);
//
//          menu->Release();
//        }
      }
    }
  }
  return ret;
}
*/
// SPDX-FileCopyrightText: 2023 Open Salamander Authors
// SPDX-License-Identifier: GPL-2.0-or-later
// CommentsTranslationProject: TRANSLATED

#include "precomp.h"

#include "tooltip.h"
#include "stswnd.h"
#include "plugins.h"
#include "fileswnd.h"
#include "filesbox.h"
#include "mainwnd.h"
#include "editwnd.h"
#include "cfgdlg.h"
#include "dialogs.h"
#include "usermenu.h"
#include "toolbar.h"
#include "shellib.h"
#include "menu.h"
#include "pack.h"
#include "gui.h"
#include "execute.h"
#include "jumplist.h"
#include "salclipcheck.h" // feature 375
#include "salheapstr.h" // feature 524

#include "versinfo.rh2"

const char* SALAMANDER_TEXT_VERSION = "Tandem Commander " VERSINFO_VERSION;

//****************************************************************************
//
// ToolTip's calls redirection
//

void SetCurrentToolTip(HWND hNotifyWindow, DWORD id, int showDelay)
{
    if (MainWindow != NULL && MainWindow->ToolTip != NULL)
        MainWindow->ToolTip->SetCurrentToolTip(hNotifyWindow, id, showDelay);
}

void SuppressToolTipOnCurrentMousePos()
{
    if (MainWindow != NULL && MainWindow->ToolTip != NULL)
        MainWindow->ToolTip->SuppressToolTipOnCurrentMousePos();
}

void RefreshToolTip()
{
    if (MainWindow != NULL && MainWindow->ToolTip != NULL)
        PostMessage(MainWindow->ToolTip->HWindow, WM_USER_REFRESHTOOLTIP, 0, 0); // ask the window to load new text and redraw
}

//****************************************************************************
//
// CHotPathItems
//

const char* SALAMANDER_HOTPATHS_NAME = "Name";
const char* SALAMANDER_HOTPATHS_PATH = "Path";
const char* SALAMANDER_HOTPATHS_VISIBLE = "Visible";
const char* SALAMANDER_HOTPATHS_ICON = "Icon"; // feature 047: gallery icon index (absent = default)

// feature 047: converts a stored (escaped) hot path to its user-visible form:
// collapses the doubled '$' characters ("$$" -> "$")
static void UnescapeHotPathDollars(const char* src, char* dst, int dstSize)
{
    if (dstSize <= 0)
        return;
    const char* s = src;
    char* d = dst;
    char* end = dst + dstSize - 1;
    while (*s != 0 && d < end)
    {
        if (s[0] == '$' && s[1] == '$')
            s++;
        *d++ = *s++;
    }
    *d = 0;
}

// feature 524: a hot path's name or path value whole (neither has a fixed length any more; a
// buffer too small for the stored text used to fail with a "more data" message at start-up and
// leave the slot empty); FALSE (and 'out' empty) when the value is missing or unreadable
static BOOL ReadHotPathValue(HKEY key, const char* name, CSalHeapString& out)
{
    out.Free();
    DWORD size = 0;
    if (!GetSize(key, name, REG_SZ, size) || size == 0 || size > (DWORD)HOTPATHITEM_MAXPATH)
        return FALSE;
    char* buf = (char*)malloc(size + 1);
    if (buf == NULL)
        return FALSE;
    if (!GetValue(key, name, REG_SZ, buf, size + 1))
    {
        free(buf);
        return FALSE;
    }
    buf[size] = 0;
    out.Adopt(buf, size + 1);
    return TRUE;
}

// feature 524: the label of a slot whole (see GetDisplayName); FALSE when memory is low
BOOL CHotPathItems::GetDisplayNameAlloc(int index, CSalHeapString& out)
{
    out.Free();
    if (index < 0 || index >= HOT_PATHS_COUNT)
        return out.Copy("");
    if (Items[index].Name != NULL && Items[index].Name[0] != 0)
        return out.Copy(Items[index].Name);
    if (Items[index].Path == NULL)
        return out.Copy("");
    size_t len = strlen(Items[index].Path);
    if (!out.Copy("", len))
        return FALSE;
    UnescapeHotPathDollars(Items[index].Path, out.Get(), (int)len + 1);
    return TRUE;
}

void CHotPathItems::GetDisplayName(int index, char* buffer, int bufferSize)
{
    if (bufferSize <= 0)
        return;
    buffer[0] = 0;
    if (index < 0 || index >= HOT_PATHS_COUNT)
        return;
    if (Items[index].Name != NULL && Items[index].Name[0] != 0)
        lstrcpyn(buffer, Items[index].Name, bufferSize);
    else if (Items[index].Path != NULL)
        UnescapeHotPathDollars(Items[index].Path, buffer, bufferSize);
    // feature 251: a label longer than the buffer (a long path, or a text being edited and
    // refused at OK) ends at a whole letter - a torn one fell back to the code page (mojibake)
    SalU8TrimIncompleteTail(buffer);
}

BOOL CHotPathItems::SwapItems(int index1, int index2)
{
    // CHotPathItem has no destructor, so we can assign it directly to a local variable
    CHotPathItem item = Items[index1];
    Items[index1] = Items[index2];
    Items[index2] = item;
    return TRUE;
}

void CHotPathItems::FillHotPathsMenu(CMenuPopup* menu, int minCommand, BOOL emptyItems, BOOL emptyEcho,
                                     BOOL customize, BOOL topSeparator, BOOL forAssign)
{
    CALL_STACK_MESSAGE1("CHotPathItems::FillMenu()");
    BOOL menuIsEmpty = TRUE;
    int firstIndex = menu->GetItemCount();
    MENU_ITEM_INFO mii;
    mii.Mask = MENU_MASK_TYPE | MENU_MASK_ID | MENU_MASK_STATE | MENU_MASK_STRING | MENU_MASK_ICON;
    mii.Type = MENU_TYPE_STRING;
    mii.State = 0;
    int i;
    for (i = 0; i < HOT_PATHS_COUNT; i++)
    {
        BOOL assigned = GetPathLen(i) > 0; // feature 047: the path defines the slot
        if (i >= 10)
        {
            if (emptyItems)
                emptyItems = FALSE; // starting with the tenth hot path we display the trimmed array
        }
        if (emptyItems || assigned)
        {
            menuIsEmpty = FALSE;
            // feature 525: a path as its label is shown whole; one the menu could not show anyway
            // keeps its start and its end (the label ended at 259 bytes)
            CSalHeapString label;
            CSalHeapString name;
            CSalHeapString root;
            if (!GetDisplayNameAlloc(i, label) || !name.Copy(label.Text(), strlen(label.Text()))) // room for every '&' doubled
            {
                TRACE_E(LOW_MEMORY);
                continue;
            }
            if (strlen(label.Text()) >= 2 * MAX_PATH)
                SalU8EllipsizeMiddle(label.Text(), name.Get(), 2 * MAX_PATH);
            DuplicateAmpersands(name.Get(), name.Size());
            BOOL rootOK;
            if (i < 10)
            {
                int key = (i == 9 ? 0 : i + 1);
                if (emptyItems)
                    rootOK = root.Printf("%s\t%s+%s+%d", name.Text(), LoadStrU8(IDS_CTRL), LoadStrU8(IDS_SHIFT), key);
                else
                    rootOK = root.Printf("%s\t%s+%d", name.Text(), LoadStrU8(IDS_CTRL), key);
            }
            else
                rootOK = root.Copy(name.Text());
            if (!rootOK)
            {
                TRACE_E(LOW_MEMORY);
                continue;
            }
            mii.ID = minCommand + i;
            mii.String = root.Get();
            mii.HIcon = assigned ? HHotPathIcons[GetIconIndex(i)] : NULL; // feature 047: per-item gallery icon
            menu->InsertItem(0xFFFFFFFF, TRUE, &mii);
        }
    }
    int unassignedIndex = GetUnassignedHotPathIndex();
    if (forAssign && unassignedIndex != -1)
    {
        mii.ID = minCommand + unassignedIndex;
        mii.String = LoadStrU8(IDS_NEWHOTPATH);
        mii.HIcon = NULL;
        menu->InsertItem(0xFFFFFFFF, TRUE, &mii);
    }

    if (!menuIsEmpty && topSeparator)
    {
        mii.Mask = MENU_MASK_TYPE;
        mii.Type = MENU_TYPE_SEPARATOR;
        menu->InsertItem(firstIndex, TRUE, &mii);
    }

    if (emptyEcho && !emptyItems && menuIsEmpty)
    {
        mii.Mask = MENU_MASK_TYPE | MENU_MASK_STATE | MENU_MASK_STRING;
        mii.Type = MENU_TYPE_STRING;
        mii.State = MENU_STATE_GRAYED;
        mii.String = LoadStrU8(IDS_EMPTYHOTPATHS);
        menu->InsertItem(0xFFFFFFFF, TRUE, &mii);
    }

    if (customize)
    {
        // add a separator and the configuration option
        mii.Mask = MENU_MASK_TYPE;
        mii.Type = MENU_TYPE_SEPARATOR;
        mii.HIcon = NULL;
        menu->InsertItem(0xFFFFFFFF, TRUE, &mii);

        mii.Mask = MENU_MASK_TYPE | MENU_MASK_ID | MENU_MASK_STATE | MENU_MASK_STRING;
        mii.Type = MENU_TYPE_STRING;
        mii.State = 0;
        mii.ID = CM_CUSTOMIZE_HOTPATHS;
        mii.String = LoadStrU8(IDS_CUSTOMIZE_HOTPATHS);
        mii.HIcon = NULL;
        menu->InsertItem(0xFFFFFFFF, TRUE, &mii);
    }
}

int CHotPathItems::GetUnassignedHotPathIndex()
{
    for (int i = 10; i < HOT_PATHS_COUNT; i++)
    {
        BOOL assigned = GetPathLen(i) > 0; // feature 047: the path defines the slot
        if (!assigned)
            return i;
    }
    return -1;
}

BOOL CHotPathItems::CleanName(char* name)
{
    char* start = name;
    char* end = name + strlen(name) - 1;
    while (*start != 0 && *start == ' ')
        start++;
    while (end >= name && *end == ' ')
        end--;
    end++;
    *end = 0;
    if (start > name && start < end)
        memmove(name, start, end - start + 1);
    return strlen(name) > 0;
}

BOOL CHotPathItems::Save(HKEY hKey)
{
    char keyName[5];
    int i;
    for (i = 0; i < HOT_PATHS_COUNT; i++)
    {
        itoa(i + 1, keyName, 10);
        HKEY actKey;
        if (CreateKey(hKey, keyName, actKey))
        {
            const char* path = "";
            if (GetPathLen(i) > 0)
                path = Items[i].Path;
            DWORD visible = Items[i].Visible;
            DWORD iconIndex = Items[i].IconIndex;

            if (*path == 0 && GetNameLen(i) == 0 && visible == TRUE && iconIndex == 0)
            {
                // optimization: don't clutter the registry unless needed
                // not ready for configuration merging, but neither is the rest of our configuration
                ClearKey(actKey);
                CloseKey(actKey);
                DeleteKey(hKey, keyName);
            }
            else
            {
                // feature 047: the Name value keeps its pre-047 on-disk meaning - the
                // effective label (custom name, otherwise the user-visible path text) -
                // so older builds read this configuration without any loss
                CSalHeapString name; // feature 524: the label whole (a long path's label is the path)
                GetDisplayNameAlloc(i, name);
                SetValue(actKey, SALAMANDER_HOTPATHS_NAME, REG_SZ, name.Text(), -1);
                SetValue(actKey, SALAMANDER_HOTPATHS_PATH, REG_SZ, path, -1);
                SetValue(actKey, SALAMANDER_HOTPATHS_VISIBLE, REG_DWORD, &visible, sizeof(DWORD));
                if (iconIndex != 0)
                    SetValue(actKey, SALAMANDER_HOTPATHS_ICON, REG_DWORD, &iconIndex, sizeof(DWORD));
                else
                    DeleteValue(actKey, SALAMANDER_HOTPATHS_ICON);
                CloseKey(actKey);
            }
        }
    }
    return TRUE;
}

BOOL CHotPathItems::Load(HKEY hKey)
{
    char keyName[5];
    int i;
    for (i = 0; i <= HOT_PATHS_COUNT; i++)
    {
        itoa(i, keyName, 10);
        HKEY actKey;
        if (OpenKey(hKey, keyName, actKey))
        {
            // when there were only 10 hot paths, the tenth entry was stored under key '0', so we attempt to load it here
            int index = (i == 0) ? 9 : i - 1;
            // feature 524: the name and the path are read whole (were MAX_PATH and 4 * MAX_PATH bytes)
            CSalHeapString nameStr;
            CSalHeapString pathStr;
            DWORD visible;
            visible = TRUE;
            if (!ReadHotPathValue(actKey, SALAMANDER_HOTPATHS_NAME, nameStr))
                nameStr.Copy("");
            char* name = nameStr.Get();
            if (name != NULL)
                CleanName(name);
            if (ReadHotPathValue(actKey, SALAMANDER_HOTPATHS_PATH, pathStr))
            {
                if (Configuration.ConfigVersion < 47) // the old path limit was MAX_PATH: double its '$' (room for all of them)
                {
                    CSalHeapString escaped;
                    if (escaped.Copy(pathStr.Text(), strlen(pathStr.Text())))
                    {
                        DuplicateDollars(escaped.Get(), escaped.Size());
                        pathStr.Swap(escaped);
                    }
                }
            }
            else
                pathStr.Copy("");
            const char* path = pathStr.Text();
            if (name == NULL)
                name = (char*)"";
            GetValue(actKey, SALAMANDER_HOTPATHS_VISIBLE, REG_DWORD, &visible, sizeof(DWORD));
            DWORD iconIndex = 0;
            GetValue(actKey, SALAMANDER_HOTPATHS_ICON, REG_DWORD, &iconIndex, sizeof(DWORD));

            // feature 047: a stored name identical to the user-visible path text is the
            // historical auto-fill (and what Save writes for unnamed slots) - such an
            // entry is unnamed and its label keeps following the path
            if (name[0] != 0)
            {
                CSalHeapString pathText;
                if (pathText.Copy("", strlen(path)))
                {
                    UnescapeHotPathDollars(path, pathText.Get(), pathText.Size());
                    if (strcmp(name, pathText.Text()) == 0)
                        name = (char*)"";
                }
            }

            Set(index, name, path, visible);
            SetIconIndex(index, (int)iconIndex); // clamps out-of-range values to the default
            CloseKey(actKey);
        }
    }
    return TRUE;
}

BOOL CHotPathItems::Load1_52(HKEY hKey)
{
    // convert configuration from version 1.52 to 1.6
    char keyName[5];
    int i;
    for (i = 0; i < HOT_PATHS_COUNT; i++)
    {
        CSalHeapString stored;
        CSalHeapString path; // feature 525: whole, also with every '$' doubled
        DWORD visible;
        visible = FALSE; // do not display converted paths because they are long

        itoa(i, keyName, 10);
        if (ReadHotPathValue(hKey, keyName, stored) &&
            path.Copy(stored.Text(), strlen(stored.Text()))) // room for every '$' doubled
        {
            DuplicateDollars(path.Get(), path.Size());
            // feature 047: no name auto-fill - unnamed entries display their path
        }

        Set(i == 0 ? 9 : i - 1, "", path.Text(), visible);
    }
    return TRUE;
}

//
// ****************************************************************************
// CMainWindow
//

CMainWindow::CMainWindow() : ChangeNotifArray(3, 5)
{
    HANDLES(InitializeCriticalSection(&DispachChangeNotifCS));
    LastDispachChangeNotifTime = 0;
    NeedToResentDispachChangeNotif = FALSE;
    DoNotLoadAnyPlugins = FALSE;

    ActivateSuspMode = 0;
    FirstActivateApp = TRUE;
    UserMenuItems = new CUserMenuItems(10, 5);
    ViewerMasks = new CViewerMasks(10, 5);
    HANDLES(InitializeCriticalSection(&ViewerMasksCS));
    AltViewerMasks = new CViewerMasks(10, 5);
    EditorMasks = new CEditorMasks(10, 5);
    HighlightMasks = new CHighlightMasks(10, 5);
    DetachedFSList = new CDetachedFSList;
    DirHistory = new CPathHistory(TRUE);
    CanAddToDirHistory = FALSE;
    FileHistory = new CFileHistory;
    LeftPanel = RightPanel = NULL;
    SetActivePanel(NULL);
    EditWindow = NULL;
    EditMode = FALSE;
    EditPermanentVisible = FALSE;
    TopToolBar = NULL;
    PluginsBar = NULL;
    MiddleToolBar = NULL;
    UMToolBar = NULL;
    HPToolBar = NULL;
    DriveBar = NULL;
    DriveBar2 = NULL;
    BottomToolBar = NULL;
    //AnimateBar = NULL;
    //  TipOfTheDayDialog = NULL;
    HTopRebar = NULL;
    MenuBar = NULL;
    WindowWidth = WindowHeight = EditHeight = 0;
    SplitPosition = 0.5; // split is in the middle
    BeforeZoomSplitPosition = 0.5;
    DragMode = FALSE;
    ContextMenuNew = new CMenuNew;
    ContextMenuChngDrv = NULL;
    TaskbarRestartMsg = 0;
    CanClose = FALSE;
    CanCloseButInEndSuspendMode = FALSE;
    SaveCfgInEndSession = FALSE;
    WaitInEndSession = FALSE;
    DisableIdleProcessing = FALSE;
    strcpy(SelectionMask, "*.*");
    Created = FALSE;
    //  DrivesControlHWnd = NULL;
    HDisabledKeyboard = NULL;
    CmdShow = SW_SHOWNORMAL;
    IdleStatesChanged = TRUE;
    PluginsStatesChanged = FALSE;
    UMIconsReloadPending = FALSE;
    CaptionIsActive = FALSE;
    SHChangeNotifyRegisterID = 0;
    IgnoreWM_SETTINGCHANGE = FALSE;
    LockedUI = FALSE;
    LockedUIToolWnd = NULL;
    LockedUIReason = NULL;

    ToolTip = new CToolTip(ooStatic);

    // viewers
    CViewerMasksItem* item;

    item = new CViewerMasksItem();
    if (ViewerMasks != NULL && item != NULL)
    {
        ViewerMasks->Add(item); // no critical section needed, we're in the constructor
        item->Set("*.rpm", "", "", "");
        item->ViewerType = -2; // TAR (2nd plugin in the default configuration)
    }

    item = new CViewerMasksItem();
    if (ViewerMasks != NULL && item != NULL)
    {
        ViewerMasks->Add(item); // no critical section needed, we're in the constructor
        item->Set("*.*", "", "", "");
        item->ViewerType = VIEWER_INTERNAL; // internal viewer
    }

    item = new CViewerMasksItem();
    if (AltViewerMasks != NULL && item != NULL)
    {
        AltViewerMasks->Add(item);
        item->Set("*.*", "", "", "");
        item->ViewerType = VIEWER_INTERNAL; // internal viewer
    }

    CEditorMasksItem* eItem;
    eItem = new CEditorMasksItem();
    if (EditorMasks != NULL && eItem != NULL)
    {
        EditorMasks->Add(eItem);
        eItem->Set("*.*", "notepad.exe", "\"$(Name)\"", "$(FullPath)");
    }

    if (HighlightMasks != NULL)
    {
        CHighlightMasksItem* hItem = new CHighlightMasksItem();
        if (hItem != NULL)
        {
            HighlightMasks->Add(hItem);
            hItem->Set("*.*");
            int errPos;
            hItem->Masks->PrepareMasks(errPos);
            hItem->NormalFg = RGBF(0, 0, 255, 0);
            hItem->FocusedFg = RGBF(0, 0, 255, 0);
            hItem->ValidAttr = FILE_ATTRIBUTE_COMPRESSED;
            hItem->Attr = FILE_ATTRIBUTE_COMPRESSED;
        }

        hItem = new CHighlightMasksItem();
        if (hItem != NULL)
        {
            HighlightMasks->Add(hItem);
            hItem->Set("*.*");
            int errPos;
            hItem->Masks->PrepareMasks(errPos);
            hItem->NormalFg = RGBF(19, 143, 13, 0); // color taken from Windows XP
            hItem->FocusedFg = RGBF(19, 143, 13, 0);
            hItem->ValidAttr = FILE_ATTRIBUTE_ENCRYPTED;
            hItem->Attr = FILE_ATTRIBUTE_ENCRYPTED;
        }
    }
}

BOOL CMainWindow::IsGood()
{
    return LeftPanel != NULL && LeftPanel->IsGood() &&
           RightPanel != NULL && RightPanel->IsGood() &&
           EditWindow != NULL && EditWindow->IsGood() &&
           UserMenuItems != NULL && ViewerMasks != NULL &&
           AltViewerMasks != NULL && EditorMasks != NULL &&
           HighlightMasks != NULL && ContextMenuNew != NULL &&
           ToolTip != NULL && DetachedFSList != NULL &&
           FileHistory != NULL && DirHistory != NULL;
}

CMainWindow::~CMainWindow()
{
    HANDLES(DeleteCriticalSection(&DispachChangeNotifCS));
    for (int i = 0; i < ChangeNotifArray.Count; i++) // feature 525: notifications nobody took
        free(ChangeNotifArray[i].Path);
    if (FileHistory != NULL)
        delete FileHistory;
    if (DetachedFSList != NULL)
        delete DetachedFSList;
    if (DirHistory != NULL)
        delete DirHistory;
    if (UserMenuItems != NULL)
        delete UserMenuItems;
    if (ViewerMasks != NULL)
        delete ViewerMasks;
    HANDLES(DeleteCriticalSection(&ViewerMasksCS));
    if (AltViewerMasks != NULL)
        delete AltViewerMasks;
    if (EditorMasks != NULL)
        delete EditorMasks;
    if (HighlightMasks != NULL)
        delete HighlightMasks;
    if (ContextMenuNew != NULL)
        delete ContextMenuNew;
    if (ToolTip != NULL)
        delete ToolTip;
    MainWindow = NULL;
}

void CMainWindow::ClearHistory()
{
    if (FileHistory != NULL)
        FileHistory->ClearHistory();

    if (DirHistory != NULL)
        DirHistory->ClearHistory();
    // feature 454 (FR-042): the remembered tree roots of every panel and tab (the tree on screen stays)
    if (LeftPanel != NULL)
        LeftPanel->TreeClearHistory();
    if (RightPanel != NULL)
        RightPanel->TreeClearHistory();
    // hide the little arrows in the DirLine
    if (LeftPanel != NULL)
        LeftPanel->DirectoryLine->SetHistory(FALSE);
    if (RightPanel != NULL)
        RightPanel->DirectoryLine->SetHistory(FALSE);
}

void CMainWindow::UpdateDefaultDir(BOOL activePrefered)
{
    CFilesWindow *active, *nonactive;
    if (activePrefered)
    {
        nonactive = GetActivePanel();
        active = GetNonActivePanel();
    }
    else
    {
        active = GetActivePanel();
        nonactive = GetNonActivePanel();
    }
    // feature 525: a row holds a folder of any length (it was the drive's root from 260 bytes on)
    const char* pathActive = active->GetPath();
    if (!active->Is(ptPluginFS) && pathActive[0] != '\\')
        lstrcpyn(DefaultDir[LowerCase[pathActive[0]] - 'a'], pathActive, SAL_MAX_PATH_UTF8);
    const char* pathPasive = nonactive->GetPath();
    if (!nonactive->Is(ptPluginFS) && pathPasive[0] != '\\')
        lstrcpyn(DefaultDir[LowerCase[pathPasive[0]] - 'a'], pathPasive, SAL_MAX_PATH_UTF8);
}

BOOL CMainWindow::ToggleTopToolBar(BOOL storePos)
{
    CALL_STACK_MESSAGE2("CMainWindow::ToggleTopToolBar(%d)", storePos);
    if (TopToolBar == NULL)
        return FALSE;

    LockWindowUpdate(HWindow);

    if (TopToolBar->HWindow != NULL)
    {
        TopToolBar->Save(Configuration.TopToolBar);
        int index = (int)SendMessage(HTopRebar, RB_IDTOINDEX, BANDID_TOPTOOLBAR, 0);
        SendMessage(HTopRebar, RB_DELETEBAND, index, 0);
        //    InvalidateRect(HTopRebar, NULL, TRUE);
        //    UpdateWindow(HTopRebar);
        DestroyWindow(TopToolBar->HWindow);
        Configuration.TopToolBarVisible = FALSE;
        if (storePos)
            StoreBandsPos();
    }
    else
    {
        if (!TopToolBar->CreateWnd(HTopRebar))
            return FALSE;
        TopToolBar->Load(Configuration.TopToolBar);
        IdleForceRefresh = TRUE;  // force an update
        IdleRefreshStates = TRUE; // on next Idle, enforce a check on status variables
        InsertTopToolbarBand();
        ShowWindow(TopToolBar->HWindow, SW_SHOW);
        Configuration.TopToolBarVisible = TRUE;
        if (storePos)
            StoreBandsPos();
    }

    LockWindowUpdate(NULL);

    return TRUE;
}

BOOL CMainWindow::TogglePluginsBar(BOOL storePos)
{
    CALL_STACK_MESSAGE2("CMainWindow::TogglePluginsBar(%d)", storePos);
    if (PluginsBar == NULL)
        return FALSE;

    LockWindowUpdate(HWindow);

    if (PluginsBar->HWindow != NULL)
    {
        int index = (int)SendMessage(HTopRebar, RB_IDTOINDEX, BANDID_PLUGINSBAR, 0);
        SendMessage(HTopRebar, RB_DELETEBAND, index, 0);
        DestroyWindow(PluginsBar->HWindow);
        Configuration.PluginsBarVisible = FALSE;
        if (storePos)
            StoreBandsPos();
    }
    else
    {
        if (!PluginsBar->CreateWnd(HTopRebar))
            return FALSE;
        //    IdleForceRefresh = TRUE;   // force an update
        //    IdleRefreshStates = TRUE;  // on next Idle, enforce a check on status variables
        PluginsBar->CreatePluginButtons();
        InsertPluginsBarBand();
        ShowWindow(PluginsBar->HWindow, SW_SHOW);
        Configuration.PluginsBarVisible = TRUE;
        if (storePos)
            StoreBandsPos();
    }

    LockWindowUpdate(NULL);

    return TRUE;
}

BOOL CMainWindow::ToggleMiddleToolBar()
{
    CALL_STACK_MESSAGE1("CMainWindow::ToggleMiddleToolBar()");
    if (MiddleToolBar == NULL)
        return FALSE;

    LockWindowUpdate(HWindow);

    if (MiddleToolBar->HWindow != NULL)
    {
        MiddleToolBar->Save(Configuration.MiddleToolBar);
        DestroyWindow(MiddleToolBar->HWindow);
        Configuration.MiddleToolBarVisible = FALSE;
    }
    else
    {
        if (!MiddleToolBar->CreateWnd(HWindow))
            return FALSE;
        MiddleToolBar->Load(Configuration.MiddleToolBar);
        IdleForceRefresh = TRUE;  // force an update
        IdleRefreshStates = TRUE; // on next Idle, enforce a check on status variables
        ShowWindow(MiddleToolBar->HWindow, SW_SHOW);
        Configuration.MiddleToolBarVisible = TRUE;
    }

    LockWindowUpdate(NULL);

    return TRUE;
}

BOOL CMainWindow::ToggleUserMenuToolBar(BOOL storePos)
{
    CALL_STACK_MESSAGE2("CMainWindow::ToggleUserMenuToolBar(%d)", storePos);
    if (UMToolBar == NULL)
        return FALSE;

    LockWindowUpdate(HWindow);

    if (UMToolBar->HWindow != NULL)
    {
        int index = (int)SendMessage(HTopRebar, RB_IDTOINDEX, BANDID_UMTOOLBAR, 0);
        SendMessage(HTopRebar, RB_DELETEBAND, index, 0);
        //    InvalidateRect(HTopRebar, NULL, TRUE);
        //    UpdateWindow(HTopRebar);
        DestroyWindow(UMToolBar->HWindow);
        Configuration.UserMenuToolBarVisible = FALSE;
        if (storePos)
            StoreBandsPos();
    }
    else
    {
        if (!UMToolBar->CreateWnd(HTopRebar))
            return FALSE;
        UMToolBar->CreateButtons();
        UMToolBar->SetFont();
        InsertUMToolbarBand();
        ShowWindow(UMToolBar->HWindow, SW_SHOW);
        Configuration.UserMenuToolBarVisible = TRUE;
        if (storePos)
            StoreBandsPos();
    }

    LockWindowUpdate(NULL);

    return TRUE;
}

BOOL CMainWindow::ToggleHotPathsBar(BOOL storePos)
{
    CALL_STACK_MESSAGE2("CMainWindow::ToggleHotPathsBar(%d)", storePos);
    if (HPToolBar == NULL)
        return FALSE;

    LockWindowUpdate(HWindow);

    if (HPToolBar->HWindow != NULL)
    {
        int index = (int)SendMessage(HTopRebar, RB_IDTOINDEX, BANDID_HPTOOLBAR, 0);
        SendMessage(HTopRebar, RB_DELETEBAND, index, 0);
        DestroyWindow(HPToolBar->HWindow);
        Configuration.HotPathsBarVisible = FALSE;
        if (storePos)
            StoreBandsPos();
    }
    else
    {
        if (!HPToolBar->CreateWnd(HTopRebar))
            return FALSE;
        HPToolBar->CreateButtons();
        HPToolBar->SetFont();
        InsertHPToolbarBand();
        ShowWindow(HPToolBar->HWindow, SW_SHOW);
        Configuration.HotPathsBarVisible = TRUE;
        if (storePos)
            StoreBandsPos();
    }

    LockWindowUpdate(NULL);

    return TRUE;
}

BOOL CMainWindow::ToggleDriveBar(BOOL twoDriveBars, BOOL storePos)
{
    CALL_STACK_MESSAGE3("CMainWindow::ToggleDriveBar(%d, %d)", twoDriveBars, storePos);
    if (DriveBar == NULL || DriveBar2 == NULL)
        return FALSE;

    LockWindowUpdate(HWindow);

    BOOL forceShow = TRUE;
    BOOL twoBarsVisible = (DriveBar2->HWindow != NULL);

    if (DriveBar->HWindow != NULL)
    {
        forceShow = FALSE;
        int index = (int)SendMessage(HTopRebar, RB_IDTOINDEX, BANDID_DRIVEBAR, 0);
        SendMessage(HTopRebar, RB_DELETEBAND, index, 0);
        DestroyWindow(DriveBar->HWindow);
        Configuration.DriveBarVisible = FALSE;
    }
    if (DriveBar2->HWindow != NULL)
    {
        forceShow = FALSE;
        int index = (int)SendMessage(HTopRebar, RB_IDTOINDEX, BANDID_DRIVEBAR2, 0);
        SendMessage(HTopRebar, RB_DELETEBAND, index, 0);
        DestroyWindow(DriveBar2->HWindow);
        Configuration.DriveBar2Visible = FALSE;
    }

    if (forceShow || twoBarsVisible != twoDriveBars)
    {
        if (!DriveBar->CreateWnd(HTopRebar))
            return FALSE;
        if (twoDriveBars && !DriveBar2->CreateWnd(HTopRebar))
            return FALSE;

        DriveBar->CreateDriveButtons(NULL);
        DriveBar->SetFont();

        if (twoDriveBars)
        {
            DriveBar2->CreateDriveButtons(DriveBar);
            DriveBar2->SetFont();
        }

        InsertDriveBarBand(twoDriveBars);

        ShowWindow(DriveBar->HWindow, SW_SHOW);
        Configuration.DriveBarVisible = TRUE;

        if (twoDriveBars)
        {
            ShowWindow(DriveBar2->HWindow, SW_SHOW);
            Configuration.DriveBar2Visible = TRUE;
        }
        else
            Configuration.DriveBar2Visible = FALSE;
        if (storePos)
            StoreBandsPos();
    }

    LockWindowUpdate(NULL);
    //  InvalidateRect(HTopRebar, NULL, TRUE);
    //  UpdateWindow(HTopRebar);
    return TRUE;
}

BOOL CMainWindow::ToggleBottomToolBar()
{
    CALL_STACK_MESSAGE1("CMainWindow::ToggleBottomToolBar()");
    if (BottomToolBar == NULL)
        return FALSE;
    if (BottomToolBar->HWindow != NULL)
    {
        DestroyWindow(BottomToolBar->HWindow);
        BottomToolBar->SetState(btbsCount); // on the next display, load some valid state
        Configuration.BottomToolBarVisible = FALSE;
        return TRUE;
    }
    else
    {
        if (!CBottomToolBar::InitDataFromResources())
            return FALSE;
        if (!BottomToolBar->CreateWnd(HWindow))
            return FALSE;
        BottomToolBar->SetFont();
        UpdateBottomToolBar();
        ShowWindow(BottomToolBar->HWindow, SW_SHOW);
        Configuration.BottomToolBarVisible = TRUE;
        return TRUE;
    }
}

void CMainWindow::ToggleToolBarGrips()
{
    CALL_STACK_MESSAGE1("CMainWindow::ToggleToolBarGrips()");

    Configuration.GripsVisible = !Configuration.GripsVisible;

    RebuildRebarBands();
}

void CMainWindow::RebuildRebarBands()
{
    CALL_STACK_MESSAGE1("CMainWindow::RebuildRebarBands()");

    LockWindowUpdate(HWindow);

    // menu
    int index = (int)SendMessage(HTopRebar, RB_IDTOINDEX, BANDID_MENU, 0);
    SendMessage(HTopRebar, RB_DELETEBAND, index, 0);
    InsertMenuBand();

    // top toolbar
    index = (int)SendMessage(HTopRebar, RB_IDTOINDEX, BANDID_TOPTOOLBAR, 0);
    if (index != -1)
    {
        SendMessage(HTopRebar, RB_DELETEBAND, index, 0);
        InsertTopToolbarBand();
    }

    // plugin bar
    index = (int)SendMessage(HTopRebar, RB_IDTOINDEX, BANDID_PLUGINSBAR, 0);
    if (index != -1)
    {
        SendMessage(HTopRebar, RB_DELETEBAND, index, 0);
        InsertPluginsBarBand();
    }

    // user menu bar
    index = (int)SendMessage(HTopRebar, RB_IDTOINDEX, BANDID_UMTOOLBAR, 0);
    if (index != -1)
    {
        SendMessage(HTopRebar, RB_DELETEBAND, index, 0);
        InsertUMToolbarBand();
    }

    // hot path bar
    index = (int)SendMessage(HTopRebar, RB_IDTOINDEX, BANDID_HPTOOLBAR, 0);
    if (index != -1)
    {
        SendMessage(HTopRebar, RB_DELETEBAND, index, 0);
        InsertHPToolbarBand();
    }

    // drive bar
    // only if there is one bar; otherwise there are no grips
    if (DriveBar->HWindow != NULL && DriveBar2->HWindow == NULL)
    {
        index = (int)SendMessage(HTopRebar, RB_IDTOINDEX, BANDID_DRIVEBAR, 0);
        SendMessage(HTopRebar, RB_DELETEBAND, index, 0);
        InsertDriveBarBand(FALSE);
    }

    LockWindowUpdate(NULL);
}

void CBandWidths::Take(int from, int to)
{
    MenuWidth = SalDpiScaleLength(Configuration.MenuWidth, from, to);
    TopToolbarWidth = SalDpiScaleLength(Configuration.TopToolbarWidth, from, to);
    PluginsBarWidth = SalDpiScaleLength(Configuration.PluginsBarWidth, from, to);
    UserMenuToolbarWidth = SalDpiScaleLength(Configuration.UserMenuToolbarWidth, from, to);
    HotPathsBarWidth = SalDpiScaleLength(Configuration.HotPathsBarWidth, from, to);
    DriveBarWidth = SalDpiScaleLength(Configuration.DriveBarWidth, from, to);
}

void ScaleBandWidths(int from, int to)
{
    CBandWidths bands;
    bands.Take(from, to);
    Configuration.MenuWidth = bands.MenuWidth;
    Configuration.TopToolbarWidth = bands.TopToolbarWidth;
    Configuration.PluginsBarWidth = bands.PluginsBarWidth;
    Configuration.UserMenuToolbarWidth = bands.UserMenuToolbarWidth;
    Configuration.HotPathsBarWidth = bands.HotPathsBarWidth;
    Configuration.DriveBarWidth = bands.DriveBarWidth;
}

void CMainWindow::StoreBandsPos()
{
    CALL_STACK_MESSAGE1("CMainWindow::StoreBandsPos()");
    // save the layout in the rebar
    REBARBANDINFOW rbbi;

    rbbi.cbSize = sizeof(rbbi);
    rbbi.fMask = RBBIM_STYLE | RBBIM_SIZE;
    Configuration.MenuIndex = (int)SendMessage(HTopRebar, RB_IDTOINDEX, BANDID_MENU, 0);
    SendMessage(HTopRebar, RB_GETBANDINFOW,
                Configuration.MenuIndex, (LPARAM)&rbbi);
    Configuration.MenuBreak = (rbbi.fStyle & RBBS_BREAK) != 0;
    Configuration.MenuWidth = rbbi.cx;

    if (TopToolBar->HWindow != NULL)
    {
        rbbi.cbSize = sizeof(rbbi);
        rbbi.fMask = RBBIM_STYLE | RBBIM_SIZE;
        Configuration.TopToolbarIndex = (int)SendMessage(HTopRebar, RB_IDTOINDEX, BANDID_TOPTOOLBAR, 0);
        SendMessage(HTopRebar, RB_GETBANDINFOW,
                    Configuration.TopToolbarIndex, (LPARAM)&rbbi);
        Configuration.TopToolbarBreak = (rbbi.fStyle & RBBS_BREAK) != 0;
        Configuration.TopToolbarWidth = rbbi.cx;
    }
    if (PluginsBar->HWindow != NULL)
    {
        rbbi.cbSize = sizeof(rbbi);
        rbbi.fMask = RBBIM_STYLE | RBBIM_SIZE;
        Configuration.PluginsBarIndex = (int)SendMessage(HTopRebar, RB_IDTOINDEX, BANDID_PLUGINSBAR, 0);
        SendMessage(HTopRebar, RB_GETBANDINFOW,
                    Configuration.PluginsBarIndex, (LPARAM)&rbbi);
        Configuration.PluginsBarBreak = (rbbi.fStyle & RBBS_BREAK) != 0;
        Configuration.PluginsBarWidth = rbbi.cx;
    }
    if (UMToolBar->HWindow != NULL)
    {
        rbbi.cbSize = sizeof(rbbi);
        rbbi.fMask = RBBIM_STYLE | RBBIM_SIZE;
        Configuration.UserMenuToolbarIndex = (int)SendMessage(HTopRebar, RB_IDTOINDEX, BANDID_UMTOOLBAR, 0);
        SendMessage(HTopRebar, RB_GETBANDINFOW,
                    Configuration.UserMenuToolbarIndex, (LPARAM)&rbbi);
        Configuration.UserMenuToolbarBreak = (rbbi.fStyle & RBBS_BREAK) != 0;
        Configuration.UserMenuToolbarWidth = rbbi.cx;
    }
    if (HPToolBar->HWindow != NULL)
    {
        rbbi.cbSize = sizeof(rbbi);
        rbbi.fMask = RBBIM_STYLE | RBBIM_SIZE;
        Configuration.HotPathsBarIndex = (int)SendMessage(HTopRebar, RB_IDTOINDEX, BANDID_HPTOOLBAR, 0);
        SendMessage(HTopRebar, RB_GETBANDINFOW,
                    Configuration.HotPathsBarIndex, (LPARAM)&rbbi);
        Configuration.HotPathsBarBreak = (rbbi.fStyle & RBBS_BREAK) != 0;
        Configuration.HotPathsBarWidth = rbbi.cx;
    }
    if (DriveBar->HWindow != NULL && DriveBar2->HWindow == NULL)
    {
        rbbi.cbSize = sizeof(rbbi);
        rbbi.fMask = RBBIM_STYLE | RBBIM_SIZE;
        Configuration.DriveBarIndex = (int)SendMessage(HTopRebar, RB_IDTOINDEX, BANDID_DRIVEBAR, 0);
        SendMessage(HTopRebar, RB_GETBANDINFOW,
                    Configuration.DriveBarIndex, (LPARAM)&rbbi);
        Configuration.DriveBarBreak = (rbbi.fStyle & RBBS_BREAK) != 0;
        Configuration.DriveBarWidth = rbbi.cx;
    }
}

BOOL CMainWindow::InsertMenuBand()
{
    CALL_STACK_MESSAGE1("CMainWindow::InsertMenuBand()");

    REBARBANDINFOW rbbi;
    ZeroMemory(&rbbi, sizeof(rbbi));

    rbbi.cbSize = sizeof(REBARBANDINFOW);
    rbbi.fMask = RBBIM_SIZE | RBBIM_CHILD | RBBIM_CHILDSIZE | RBBIM_STYLE |
                 RBBIM_ID;
    rbbi.cxMinChild = 10;
    rbbi.cyMinChild = MenuBar->GetNeededHeight();
    rbbi.cx = Configuration.MenuWidth;
    if (Configuration.MenuBreak)
        rbbi.fStyle |= RBBS_BREAK;
    if (Configuration.GripsVisible) // both themes: Dark repaints the grip's light middle, ThemeRebarCustomDraw (feature 418)
        rbbi.fStyle |= RBBS_GRIPPERALWAYS;
    else
    {
        rbbi.fStyle |= RBBS_NOGRIPPER;
        // so we are not close to the edge
        rbbi.fMask |= RBBIM_HEADERSIZE;
        rbbi.cxHeader = 2;
    }
    rbbi.hwndChild = MenuBar->HWindow;
    rbbi.wID = BANDID_MENU;

    int count = (int)SendMessage(HTopRebar, RB_GETBANDCOUNT, 0, 0);
    if (count >= 2 && DriveBar2 != NULL && DriveBar2->HWindow != NULL)
        count -= 2;
    if (Configuration.MenuIndex > count)
        Configuration.MenuIndex = count;

    SendMessage(HTopRebar, RB_INSERTBANDW,
                (WPARAM)Configuration.MenuIndex, (LPARAM)&rbbi);

    return TRUE;
}

BOOL CMainWindow::CreateAndInsertWorkerBand()
{
    /*
  CALL_STACK_MESSAGE1("CMainWindow::CreateAndInsertWorkerBand()");

  REBARBANDINFOW  rbbi;
  ZeroMemory(&rbbi, sizeof(rbbi));

  rbbi.cbSize       = sizeof(REBARBANDINFOW);
  rbbi.fMask        = RBBIM_CHILD | RBBIM_CHILDSIZE | RBBIM_STYLE | RBBIM_ID;
  SIZE sz;
  AnimateBar->GetFrameSize(&sz);
  rbbi.cxMinChild   = sz.cx + 10;
  rbbi.cyMinChild   = sz.cy;
  rbbi.fStyle = RBBS_FIXEDSIZE | RBBS_NOGRIPPER | RBBS_VARIABLEHEIGHT;

  AnimateBar->Create(CWINDOW_CLASSNAME2, "",
                     WS_CHILD | WS_CLIPSIBLINGS | WS_CLIPCHILDREN,
                     0, 0, 0, 0,
                     HTopRebar,
                     NULL,
                     HInstance,
                     AnimateBar);

  rbbi.hwndChild    = AnimateBar->HWindow;
  rbbi.wID          = BANDID_WORKER;

//  SendMessage(HTopRebar, RB_INSERTBANDW, (WPARAM)1, (LPARAM)&rbbi);
*/
    return TRUE;
}

BOOL CMainWindow::InsertTopToolbarBand()
{
    CALL_STACK_MESSAGE1("CMainWindow::InsertTopToolbarBand()");
    REBARBANDINFOW rbbi;
    ZeroMemory(&rbbi, sizeof(rbbi));

    rbbi.cbSize = sizeof(REBARBANDINFOW);
    rbbi.fMask = RBBIM_SIZE | RBBIM_CHILD | RBBIM_CHILDSIZE | RBBIM_STYLE |
                 RBBIM_ID;
    rbbi.cxMinChild = 10;
    rbbi.cyMinChild = TopToolBar->GetNeededHeight();
    rbbi.cx = Configuration.TopToolbarWidth;
    if (Configuration.TopToolbarBreak)
        rbbi.fStyle |= RBBS_BREAK;
    if (Configuration.GripsVisible) // both themes: Dark repaints the grip's light middle, ThemeRebarCustomDraw (feature 418)
        rbbi.fStyle |= RBBS_GRIPPERALWAYS;
    else
    {
        rbbi.fStyle |= RBBS_NOGRIPPER;
        // so we are not close to the edge
        rbbi.fMask |= RBBIM_HEADERSIZE;
        rbbi.cxHeader = 2;
    }
    rbbi.hwndChild = TopToolBar->HWindow;
    rbbi.wID = BANDID_TOPTOOLBAR;

    int count = (int)SendMessage(HTopRebar, RB_GETBANDCOUNT, 0, 0);
    if (count >= 2 && DriveBar2 != NULL && DriveBar2->HWindow != NULL)
        count -= 2;
    if (Configuration.TopToolbarIndex > count)
        Configuration.TopToolbarIndex = count;
    SendMessage(HTopRebar, RB_INSERTBANDW,
                (WPARAM)Configuration.TopToolbarIndex, (LPARAM)&rbbi);
    return TRUE;
}

BOOL CMainWindow::InsertPluginsBarBand()
{
    CALL_STACK_MESSAGE1("CMainWindow::InsertPluginsBarBand()");
    REBARBANDINFOW rbbi;
    ZeroMemory(&rbbi, sizeof(rbbi));

    rbbi.cbSize = sizeof(REBARBANDINFOW);
    rbbi.fMask = RBBIM_SIZE | RBBIM_CHILD | RBBIM_CHILDSIZE | RBBIM_STYLE |
                 RBBIM_ID;
    rbbi.cxMinChild = 10;
    rbbi.cyMinChild = PluginsBar->GetNeededHeight();
    rbbi.cx = Configuration.PluginsBarWidth;
    if (Configuration.PluginsBarBreak)
        rbbi.fStyle |= RBBS_BREAK;
    if (Configuration.GripsVisible) // both themes: Dark repaints the grip's light middle, ThemeRebarCustomDraw (feature 418)
        rbbi.fStyle |= RBBS_GRIPPERALWAYS;
    else
    {
        rbbi.fStyle |= RBBS_NOGRIPPER;
        // so we are not close to the edge
        rbbi.fMask |= RBBIM_HEADERSIZE;
        rbbi.cxHeader = 2;
    }
    rbbi.hwndChild = PluginsBar->HWindow;
    rbbi.wID = BANDID_PLUGINSBAR;

    int count = (int)SendMessage(HTopRebar, RB_GETBANDCOUNT, 0, 0);
    if (count >= 2 && DriveBar2 != NULL && DriveBar2->HWindow != NULL)
        count -= 2;
    if (Configuration.PluginsBarIndex > count)
        Configuration.PluginsBarIndex = count;
    SendMessage(HTopRebar, RB_INSERTBANDW,
                (WPARAM)Configuration.PluginsBarIndex, (LPARAM)&rbbi);
    return TRUE;
}

BOOL CMainWindow::InsertUMToolbarBand()
{
    CALL_STACK_MESSAGE1("CMainWindow::InsertUMToolbarBand()");
    REBARBANDINFOW rbbi;
    ZeroMemory(&rbbi, sizeof(rbbi));

    rbbi.cbSize = sizeof(REBARBANDINFOW);
    rbbi.fMask = RBBIM_SIZE | RBBIM_CHILD | RBBIM_CHILDSIZE | RBBIM_STYLE |
                 RBBIM_ID;
    rbbi.cxMinChild = 10;
    rbbi.cyMinChild = UMToolBar->GetNeededHeight();
    rbbi.cx = Configuration.UserMenuToolbarWidth;
    if (Configuration.UserMenuToolbarBreak)
        rbbi.fStyle |= RBBS_BREAK;
    if (Configuration.GripsVisible) // both themes: Dark repaints the grip's light middle, ThemeRebarCustomDraw (feature 418)
        rbbi.fStyle |= RBBS_GRIPPERALWAYS;
    else
    {
        rbbi.fStyle |= RBBS_NOGRIPPER;
        // so we are not close to the edge
        rbbi.fMask |= RBBIM_HEADERSIZE;
        rbbi.cxHeader = 2;
    }
    rbbi.hwndChild = UMToolBar->HWindow;
    rbbi.wID = BANDID_UMTOOLBAR;

    int count = (int)SendMessage(HTopRebar, RB_GETBANDCOUNT, 0, 0);
    if (count >= 2 && DriveBar2 != NULL && DriveBar2->HWindow != NULL)
        count -= 2;
    if (Configuration.UserMenuToolbarIndex > count)
        Configuration.UserMenuToolbarIndex = count;

    SendMessage(HTopRebar, RB_INSERTBANDW,
                (WPARAM)Configuration.UserMenuToolbarIndex, (LPARAM)&rbbi);
    return TRUE;
}

BOOL CMainWindow::InsertHPToolbarBand()
{
    CALL_STACK_MESSAGE1("CMainWindow::InsertHPToolbarBand()");
    REBARBANDINFOW rbbi;
    ZeroMemory(&rbbi, sizeof(rbbi));

    rbbi.cbSize = sizeof(REBARBANDINFOW);
    rbbi.fMask = RBBIM_SIZE | RBBIM_CHILD | RBBIM_CHILDSIZE | RBBIM_STYLE |
                 RBBIM_ID;
    rbbi.cxMinChild = 10;
    rbbi.cyMinChild = HPToolBar->GetNeededHeight();
    rbbi.cx = Configuration.HotPathsBarWidth;
    if (Configuration.HotPathsBarBreak)
        rbbi.fStyle |= RBBS_BREAK;
    if (Configuration.GripsVisible) // both themes: Dark repaints the grip's light middle, ThemeRebarCustomDraw (feature 418)
        rbbi.fStyle |= RBBS_GRIPPERALWAYS;
    else
    {
        rbbi.fStyle |= RBBS_NOGRIPPER;
        // so we are not close to the edge
        rbbi.fMask |= RBBIM_HEADERSIZE;
        rbbi.cxHeader = 2;
    }
    rbbi.hwndChild = HPToolBar->HWindow;
    rbbi.wID = BANDID_HPTOOLBAR;

    int count = (int)SendMessage(HTopRebar, RB_GETBANDCOUNT, 0, 0);
    if (count >= 2 && DriveBar2 != NULL && DriveBar2->HWindow != NULL)
        count -= 2;
    if (Configuration.HotPathsBarIndex > count)
        Configuration.HotPathsBarIndex = count;

    SendMessage(HTopRebar, RB_INSERTBANDW,
                (WPARAM)Configuration.HotPathsBarIndex, (LPARAM)&rbbi);
    return TRUE;
}

BOOL CMainWindow::InsertDriveBarBand(BOOL twoDriveBars)
{
    CALL_STACK_MESSAGE2("CMainWindow::InsertDriveBarBand(%d)", twoDriveBars);
    REBARBANDINFOW rbbi;
    ZeroMemory(&rbbi, sizeof(rbbi));

    rbbi.cbSize = sizeof(REBARBANDINFOW);
    rbbi.fMask = RBBIM_SIZE | RBBIM_CHILD | RBBIM_CHILDSIZE | RBBIM_STYLE |
                 RBBIM_ID;
    rbbi.cyMinChild = DriveBar->GetNeededHeight();
    rbbi.cx = Configuration.DriveBarWidth;
    if (twoDriveBars)
    {
        rbbi.fMask |= RBBIM_HEADERSIZE;
        rbbi.fStyle = RBBS_NOGRIPPER | RBBS_BREAK;
        rbbi.cxHeader = 0; // note: this value is also set elsewhere
        rbbi.cxMinChild = 0;
    }
    else
    {
        if (Configuration.DriveBarBreak)
            rbbi.fStyle |= RBBS_BREAK;
        if (Configuration.GripsVisible) // both themes: Dark repaints the grip's light middle, ThemeRebarCustomDraw (feature 418)
            rbbi.fStyle |= RBBS_GRIPPERALWAYS;
        else
            rbbi.fStyle |= RBBS_NOGRIPPER;
        rbbi.cxMinChild = 10;
    }
    rbbi.hwndChild = DriveBar->HWindow;
    rbbi.wID = BANDID_DRIVEBAR;

    int count = (int)SendMessage(HTopRebar, RB_GETBANDCOUNT, 0, 0);

    if (twoDriveBars)
    {
        SendMessage(HTopRebar, RB_INSERTBANDW, (WPARAM)count, (LPARAM)&rbbi);
        rbbi.wID = BANDID_DRIVEBAR2;
        rbbi.fStyle = RBBS_NOGRIPPER;
        rbbi.hwndChild = DriveBar2->HWindow;
        SendMessage(HTopRebar, RB_INSERTBANDW, (WPARAM)count + 1, (LPARAM)&rbbi);
    }
    else
    {
        if (Configuration.DriveBarIndex > count)
            Configuration.DriveBarIndex = count;
        SendMessage(HTopRebar, RB_INSERTBANDW,
                    (WPARAM)Configuration.DriveBarIndex, (LPARAM)&rbbi);
    }
    return TRUE;
}

void CMainWindow::FocusLeftPanel()
{
    FocusPanel(LeftPanel);
    LeftPanel->SetCaretIndex(0, FALSE);
}

BOOL CMainWindow::EditWindowKnowHWND(HWND hwnd)
{
    return EditWindow->KnowHWND(hwnd);
}

void CMainWindow::EditWindowSetDirectory()
{
    SetWindowTitle(); // current directory into the title bar
    CFilesWindow* panel = GetActivePanel();
    if (panel != NULL &&
        (panel->Is(ptDisk) ||
         panel->Is(ptPluginFS) && panel->GetPluginFS()->NotEmpty() &&
             panel->GetPluginFS()->IsServiceSupported(FS_SERVICE_COMMANDLINE)))
    {
        CSalMaxPathBuffer dir; // CInnerText stores dynamically and compacts for display
        if (dir == NULL)
        {
            TRACE_E(LOW_MEMORY);
            EditWindow->Enable(FALSE); // no command line rather than one with the path of another folder
            EditWindow->SetDirectory("");
            return;
        }
        panel->GetGeneralPath(dir, dir.Size());
        EditWindow->Enable(TRUE); // cached in EditWindow
        EditWindow->SetDirectory(dir);
    }
    else // disable/hide edit-line
    {
        if (EditMode && panel != NULL) // release focus from command line before disabling it
            FocusPanel(panel, TRUE);
        EditWindow->Enable(FALSE); // cached in EditWindow
        EditWindow->SetDirectory("");
    }
}

HWND CMainWindow::GetEditLineHWND(BOOL disableSkip)
{
    if (EditWindow == NULL || EditWindow->EditLine == NULL)
        return NULL;
    if (disableSkip)
        EditWindow->EditLine->SkipCharacter = FALSE;
    return EditWindow->EditLine->HWindow;
}

HWND CMainWindow::GetActivePanelHWND()
{
    return GetActivePanel()->HWindow;
}

int CMainWindow::GetDirectoryLineHeight()
{
    // feature 078: the distance from the panel's top edge to the bottom of the
    // directory line - the tab strip sits above it (both callers anchor popups)
    int height = GetActivePanel()->GetTabStripHeight();
    if (GetActivePanel()->DirectoryLine != NULL &&
        GetActivePanel()->DirectoryLine->HWindow != NULL)
    {
        RECT r;
        GetClientRect(GetActivePanel()->DirectoryLine->HWindow, &r);
        height += r.bottom - r.top;
    }
    return height;
}

void CMainWindow::RefreshDiskFreeSpace()
{
    LeftPanel->RefreshDiskFreeSpace(TRUE, TRUE);
    RightPanel->RefreshDiskFreeSpace(TRUE, TRUE);
}

void CMainWindow::RefreshDirs()
{
    LeftPanel->ChangePathToDisk(LeftPanel->HWindow, LeftPanel->GetPath());
    RightPanel->ChangePathToDisk(RightPanel->HWindow, RightPanel->GetPath());
}

// for passing the path to the configuration dialog
char HotPathSetBufferName[MAX_PATH];
CSalHeapString HotPathSetBufferPath; // feature 524: the escaped path whole (was 4 * MAX_PATH bytes)

BOOL CMainWindow::SetUnescapedHotPath(int index, const char* path)
{
    // feature 097: the one place every route stores a hot path through; never a cut path.
    // Feature 524: a hot path is expanded into SAL_MAX_PATH_UTF8 bytes when it is used, so that is
    // the limit (a panel's location is itself within Windows' limit; 2 * MAX_PATH bytes refused a
    // folder of 174 CJK letters)
    if (strlen(path) >= SAL_MAX_PATH_UTF8)
    {
        SalMessageBox(HWindow, LoadStrU8(IDS_TOOLONGPATH), LoadStrU8(IDS_ERRORTITLE), MB_OK | MB_ICONEXCLAMATION);
        return FALSE;
    }
    if (Configuration.HotPathAutoConfig)
    {
        // switch to the buffer so that Cancel works
        // feature 047: no name auto-fill - the entry displays its path until named
        HotPathSetBufferName[0] = 0;
        if (!HotPathSetBufferPath.Copy(path, strlen(path))) // room for every '$' doubled
            return FALSE;
        DuplicateDollars(HotPathSetBufferPath.Get(), HotPathSetBufferPath.Size());
        // open the HotPaths page and edit item index
        PostMessage(HWindow, WM_USER_CONFIGURATION, 1, index);
    }
    else
    {
        // push the value directly
        // feature 047: no name auto-fill - the entry displays its path until named
        CSalHeapString buff;
        if (!buff.Copy(path, strlen(path))) // room for every '$' doubled
            return FALSE;
        DuplicateDollars(buff.Get(), buff.Size());
        HotPaths.Set(index, "", buff.Text());
        HotPaths.SetIconIndex(index, 0); // feature 047: a fresh assignment starts with the default icon
        // a change occurred, rebuild the Hot Path Bar
        if (HPToolBar != NULL && HPToolBar->HWindow != NULL)
            HPToolBar->CreateButtons();
        if (Windows7AndLater)
            CreateJumpList();
    }
    return TRUE;
}

BOOL CMainWindow::GetExpandedHotPath(HWND hParent, int index, char* buffer, int bufferSize)
{
    // feature 524: the buffer is SAL_MAX_PATH_UTF8 bytes (CSalMaxPathBuffer; was 2 * MAX_PATH): the
    // expansion of any hot path Windows can open fits it
    if (bufferSize < SAL_MAX_PATH_UTF8)
        TRACE_E("CMainWindow::GetExpandedHotPath: the buffer is smaller than SAL_MAX_PATH_UTF8!");

    // if the path is not defined, we can exit immediately
    int pathLen = HotPaths.GetPathLen(index);
    if (pathLen == 0)
        return FALSE;

    // extract the path for us
    char* path = (char*)malloc(pathLen + 1);
    HotPaths.GetPath(index, path, pathLen + 1);

    // perform validation
    int errorPos1, errorPos2;
    if (!ValidateHotPath(hParent, path, errorPos1, errorPos2))
    {
        free(path);
        return FALSE;
    }

    // finally perform the expansion
    BOOL ret = ExpandHotPath(hParent, path, buffer, bufferSize, FALSE);
    free(path);
    return ret;
}

int CMainWindow::GetUnassignedHotPathIndex()
{
    return HotPaths.GetUnassignedHotPathIndex();
}

// font for our GUI (the panel font can be defined in the configuration)
BOOL GetSystemGUIFont(LOGFONT* lf)
{
    // feature 536: the size for the calling thread's DPI
    if (!SalDpiGetIconTitleFont(lf))
    {
        // if SystemParametersInfo fails unexpectedly, use a fallback
        NONCLIENTMETRICS ncm;
        SalDpiGetNonClientMetrics(&ncm);
        *lf = ncm.lfMessageFont;
        lf->lfWeight = FW_NORMAL;
    }
    return TRUE;
}

BOOL CreatePanelFont()
{
    CALL_STACK_MESSAGE1("CreatePanelFont()");

    if (Font != NULL)
        HANDLES(DeleteObject(Font));

    LOGFONT lf;
    if (UseCustomPanelFont)
    {
        lf = LogFont; // the user set a custom font
        SalDpiScaleStoredFont(&lf); // feature 536
    }
    else
        GetSystemGUIFont(&lf); // get the font from the system

    Font = HANDLES(CreateFontIndirect(&lf));
    if (Font == NULL)
    {
        TRACE_E("Unable to create panel font.");
        return FALSE;
    }

    // create an underlined variant
    BYTE oldUnderline = lf.lfUnderline;
    lf.lfUnderline = TRUE;
    if (FontUL != NULL)
        HANDLES(DeleteObject(FontUL));
    FontUL = HANDLES(CreateFontIndirect(&lf));
    lf.lfUnderline = oldUnderline;
    if (FontUL == NULL)
    {
        TRACE_E("Unable to create underlined panel font.");
        return FALSE;
    }

    HDC dc = HANDLES(GetDC(NULL));
    HFONT oldFont = (HFONT)SelectObject(dc, Font);
    TEXTMETRIC tm;
    GetTextMetrics(dc, &tm);
    FontCharHeight = tm.tmHeight;
    FontCharAvgWidth = tm.tmAveCharWidth > 0 ? tm.tmAveCharWidth : 1; // feature 454: the unit of the tree's indentation
    SIZE sz;
    GetTextExtentPoint32W(dc, L"...", 3, &sz); // feature 464: the panels draw L"..."
    TextEllipsisWidth = sz.cx;
    SelectObject(dc, oldFont);
    HANDLES(ReleaseDC(NULL, dc));
    return TRUE;
}

BOOL CreateEnvFonts()
{
    return SalDpiRebuildFonts(); // feature 536: for every DPI in use
}

void CMainWindow::SetFont()
{
    CALL_STACK_MESSAGE1("CMainWindow::SetFont()");

    CreatePanelFont();

    if (IsWindowVisible(HWindow))
    {
        RECT r;
        GetClientRect(HWindow, &r);
        PostMessage(HWindow, WM_SIZE, SIZE_RESTORED,
                    MAKELONG(r.right - r.left, r.bottom - r.top));
        HANDLES(EnterCriticalSection(&TimeCounterSection));
        int t1 = MyTimeCounter++;
        int t2 = MyTimeCounter++;
        HANDLES(LeaveCriticalSection(&TimeCounterSection));
        if (LeftPanel != NULL)
            PostMessage(LeftPanel->HWindow, WM_USER_REFRESH_DIR, 0, t1);
        if (RightPanel != NULL)
            PostMessage(RightPanel->HWindow, WM_USER_REFRESH_DIR, 0, t2);
        InvalidateRect(HWindow, NULL, FALSE);
    }
}

void CMainWindow::SetEnvFont(BOOL dpiOnly)
{
    CALL_STACK_MESSAGE1("CMainWindow::SetEnvFont()");

    if (!dpiOnly) // feature 536: the fonts of the new DPI come with its graphics set
        CreateEnvFonts();

    if (MenuBar != NULL)
        MenuBar->SetFont();
    if (EditWindow != NULL)
        EditWindow->SetFont();
    if (UMToolBar != NULL)
        UMToolBar->SetFont();
    if (HPToolBar != NULL)
        HPToolBar->SetFont();
    if (DriveBar != NULL)
        DriveBar->SetFont();
    if (DriveBar2 != NULL)
        DriveBar2->SetFont();
    if (BottomToolBar != NULL)
        BottomToolBar->SetFont();

    if (HTopRebar != NULL)
    {
        // feature 570: with RBS_AUTOSIZE a rebar whose bars got higher moves them into fewer rows to keep its height, and
        // the drive bar ended behind the last button of the toolbar; without it the rows stay and the rebar grows
        LONG_PTR rebarStyle = GetWindowLongPtr(HTopRebar, GWL_STYLE);
        SetWindowLongPtr(HTopRebar, GWL_STYLE, rebarStyle & ~(LONG_PTR)RBS_AUTOSIZE);

        REBARBANDINFOW rbbi;
        rbbi.cbSize = sizeof(REBARBANDINFOW);
        rbbi.fMask = RBBIM_CHILDSIZE;
        rbbi.cxMinChild = 10;
        rbbi.cxMinChild = 10;
        if (MenuBar != NULL)
        {
            rbbi.cyMinChild = MenuBar->GetNeededHeight();
            SendMessage(HTopRebar, RB_SETBANDINFOW, (WPARAM)Configuration.MenuIndex, (LPARAM)&rbbi);
        }
        if (DriveBar != NULL && DriveBar->HWindow != NULL)
        {
            rbbi.cyMinChild = DriveBar->GetNeededHeight();
            int index;
            if (DriveBar2 != NULL && DriveBar2->HWindow != NULL)
                index = (int)SendMessage(HTopRebar, RB_GETBANDCOUNT, 0, 0) - 2;
            else
                index = Configuration.DriveBarIndex;
            SendMessage(HTopRebar, RB_SETBANDINFOW, (WPARAM)index, (LPARAM)&rbbi);
        }
        if (DriveBar2 != NULL && DriveBar2->HWindow != NULL)
        {
            rbbi.cyMinChild = DriveBar2->GetNeededHeight();
            int index = (int)SendMessage(HTopRebar, RB_GETBANDCOUNT, 0, 0) - 1;
            SendMessage(HTopRebar, RB_SETBANDINFOW, (WPARAM)index, (LPARAM)&rbbi);
        }
        if (UMToolBar != NULL && UMToolBar->HWindow != NULL)
        {
            rbbi.cyMinChild = UMToolBar->GetNeededHeight();
            SendMessage(HTopRebar, RB_SETBANDINFOW, (WPARAM)Configuration.UserMenuToolbarIndex, (LPARAM)&rbbi);
        }
        if (HPToolBar != NULL && HPToolBar->HWindow != NULL)
        {
            rbbi.cyMinChild = HPToolBar->GetNeededHeight();
            SendMessage(HTopRebar, RB_SETBANDINFOW, (WPARAM)Configuration.HotPathsBarIndex, (LPARAM)&rbbi);
        }
        SetWindowLongPtr(HTopRebar, GWL_STYLE, rebarStyle);
    }

    if (LeftPanel != NULL)
        LeftPanel->SetFont();
    if (RightPanel != NULL)
        RightPanel->SetFont();

    if (IsWindowVisible(HWindow))
    {
        RECT r;
        GetClientRect(HWindow, &r);
        PostMessage(HWindow, WM_SIZE, SIZE_RESTORED,
                    MAKELONG(r.right - r.left, r.bottom - r.top));
        HANDLES(EnterCriticalSection(&TimeCounterSection));
        int t1 = MyTimeCounter++;
        int t2 = MyTimeCounter++;
        HANDLES(LeaveCriticalSection(&TimeCounterSection));
        if (LeftPanel != NULL)
        {
            LeftPanel->SleepIconCacheThread();
            LeftPanel->IconCache->Release();
            LeftPanel->EndOfIconReadingTime = GetTickCount() - 10000;
            LeftPanel->UseThumbnails = FALSE;
            PostMessage(LeftPanel->HWindow, WM_USER_REFRESH_DIR, 0, t1);
        }
        if (RightPanel != NULL)
        {
            RightPanel->SleepIconCacheThread();
            RightPanel->IconCache->Release();
            RightPanel->EndOfIconReadingTime = GetTickCount() - 10000;
            RightPanel->UseThumbnails = FALSE;
            PostMessage(RightPanel->HWindow, WM_USER_REFRESH_DIR, 0, t2);
        }
        InvalidateRect(HWindow, NULL, FALSE);
    }
}

void CMainWindow::FillUserMenu2(CMenuPopup* menu, int* iterator, int max)
{
    MENU_ITEM_INFO mii;
    int added = 0;
    for (; *iterator < max; (*iterator)++)
    {
        switch (UserMenuItems->At(*iterator)->Type)
        {
        case umitSeparator:
        {
            mii.Mask = MENU_MASK_TYPE;
            mii.Type = MENU_TYPE_SEPARATOR;
            menu->InsertItem(0xFFFFFFFF, TRUE, &mii);
            break;
        }

        case umitItem:
        {
            mii.Mask = MENU_MASK_TYPE | MENU_MASK_ID | MENU_MASK_STATE | MENU_MASK_STRING | MENU_MASK_ICON;
            mii.State = 0;
            mii.Type = MENU_TYPE_STRING;
            mii.ID = CM_USERMENU_MIN + *iterator;
            mii.String = UserMenuItems->At(*iterator)->ItemName;
            mii.HIcon = UserMenuItems->At(*iterator)->UMIcon;
            menu->InsertItem(0xFFFFFFFF, TRUE, &mii);
            added++;
            break;
        }

        case umitSubmenuBegin:
        {
            CMenuPopup* popup = new CMenuPopup();
            if (popup == NULL)
            {
                TRACE_E(LOW_MEMORY);
                return;
            }
            mii.Mask = MENU_MASK_TYPE | MENU_MASK_STRING | MENU_MASK_ICON | MENU_MASK_SUBMENU;
            mii.Type = MENU_TYPE_STRING;
            mii.SubMenu = popup;
            mii.String = UserMenuItems->At(*iterator)->ItemName;
            mii.HIcon = UserMenuItems->At(*iterator)->UMIcon;
            menu->InsertItem(0xFFFFFFFF, TRUE, &mii);
            // recursion
            (*iterator)++;
            FillUserMenu2(popup, iterator, max);
            added++;
            break;
        }

        case umitSubmenuEnd:
        {
            goto ESCAPE;
        }
        }
    }
ESCAPE:
    if (added == 0)
    {
        mii.Mask = MENU_MASK_TYPE | MENU_MASK_STATE | MENU_MASK_STRING;
        mii.Type = MENU_TYPE_STRING;
        mii.State = MENU_STATE_GRAYED;
        mii.String = LoadStrU8(IDS_EMPTYUSERMENU);
        menu->InsertItem(0xFFFFFFFF, TRUE, &mii);
    }
}

void CMainWindow::FillUserMenu(CMenuPopup* menu, BOOL customize)
{
    int max = min(CM_USERMENU_MAX - CM_USERMENU_MIN, UserMenuItems->Count);

    int iterator = 0;
    FillUserMenu2(menu, &iterator, max);

    if (customize)
    {
        // add a separator and the configuration option
        MENU_ITEM_INFO mii;
        mii.Mask = MENU_MASK_TYPE;
        mii.Type = MENU_TYPE_SEPARATOR;
        menu->InsertItem(0xFFFFFFFF, TRUE, &mii);
        mii.Mask = MENU_MASK_TYPE | MENU_MASK_ID | MENU_MASK_STATE | MENU_MASK_STRING | MENU_MASK_ICON;
        mii.Type = MENU_TYPE_STRING;
        mii.State = 0;
        mii.ID = CM_CUSTOMIZE_USERMENU;
        mii.String = LoadStrU8(IDS_CUSTOMIZE_HOTPATHS);
        mii.HIcon = NULL;
        menu->InsertItem(0xFFFFFFFF, TRUE, &mii);
    }
}

/*
void
CMainWindow::ReleaseMenuNew()
{
  CALL_STACK_MESSAGE1("CMainWindow::ReleaseMenuNew()");
  if (ContextMenuNew != NULL) ContextMenuNew->Release();

  MENUITEMINFO mi;
  mi.cbSize = sizeof(mi);
  mi.fMask = MIIM_STATE | MIIM_SUBMENU;
  mi.fState = MFS_GRAYED;
  mi.hSubMenu = NULL;
  SetMenuItemInfo(GetSubMenu(Menu->HMenu, FILES_MENU_INDEX), CM_NEWMENU, FALSE, &mi);
}
*/

void CMainWindow::LayoutWindows()
{
    RECT r;
    GetClientRect(HWindow, &r);
    SendMessage(HWindow, WM_SIZE, SIZE_RESTORED,
                MAKELONG(r.right - r.left, r.bottom - r.top));
}

// feature 101: every notification-area call uses the Unicode structure (NOTIFYICONDATAW +
// Shell_NotifyIconW), so the tip is set from the UTF-8 title exactly - the ANSI szTip received the
// UTF-8 bytes (read as code-page text: every non-ASCII name garbled) cut at 127 bytes, possibly in
// the middle of a character; SalU8ToWTruncate cuts at a whole character within the 128 units

void CMainWindow::AddTrayIcon(BOOL updateIcon)
{
    CALL_STACK_MESSAGE1("CMainWindow::AddTrayIcon()");

    NOTIFYICONDATAW tnid = {};
    tnid.cbSize = sizeof(NOTIFYICONDATAW);
    tnid.hWnd = HWindow;
    tnid.uID = TASKBAR_ICON_ID;
    tnid.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP;
    tnid.uCallbackMessage = WM_USER_ICON_NOTIFY;
    int resID = MainWindowIcons[Configuration.GetMainWindowIconIndex()].IconResID;
    tnid.hIcon = SalLoadIcon(HInstance, resID, IconSizes[ICONSIZE_16]);
    SalU8ToWTruncate(MAINWINDOW_NAME, tnid.szTip, _countof(tnid.szTip));
    Shell_NotifyIconW(updateIcon ? NIM_MODIFY : NIM_ADD, &tnid);
    HANDLES(DestroyIcon(tnid.hIcon));
}

void CMainWindow::RemoveTrayIcon()
{
    CALL_STACK_MESSAGE1("CMainWindow::RemoveTrayIcon()");
    NOTIFYICONDATAW tnid = {};
    tnid.cbSize = sizeof(NOTIFYICONDATAW);
    tnid.hWnd = HWindow;
    tnid.uID = TASKBAR_ICON_ID;
    tnid.uFlags = 0;
    Shell_NotifyIconW(NIM_DELETE, &tnid);
}

void CMainWindow::SetTrayIconText(const char* text)
{
    CALL_STACK_MESSAGE1("CMainWindow::SetTrayIconText()");
    if (!Configuration.StatusArea)
    {
        TRACE_E("CMainWindow::SetTrayIconText(): !Configuration.StatusArea");
        return;
    }
    NOTIFYICONDATAW tnid = {};
    tnid.cbSize = sizeof(NOTIFYICONDATAW);
    tnid.hWnd = HWindow;
    tnid.uID = TASKBAR_ICON_ID;
    tnid.uFlags = NIF_TIP;
    SalU8ToWTruncate(text, tnid.szTip, _countof(tnid.szTip)); // UTF-8 title (legacy code-page text read as such)
    Shell_NotifyIconW(NIM_MODIFY, &tnid);
}

// feature 097: the title text is built from the WHOLE location in a buffer of 'pathSize' bytes
// (it was built from the first 519 bytes: an archive and its folder got the same title, and a
// cut inside a UTF-8 sequence showed the whole title as code-page text)
static void GetFormatedPathForTitleAux(CMainWindow* wnd, char* path, int pathSize)
{
    path[0] = 0;
    int titleBarMode = Configuration.TitleBarMode;
    // a plugin FS without support for retrieving the path for the window title can only display the Full Path
    CFilesWindow* panel = wnd->GetActivePanel();
    if (panel == NULL)
    {
        path[0] = 0;
        return;
    }
    if (panel->Is(ptPluginFS) &&
        !panel->GetPluginFS()->IsServiceSupported(FS_SERVICE_GETPATHFORMAINWNDTITLE))
    {
        titleBarMode = TITLE_BAR_MODE_FULLPATH;
    }
    switch (titleBarMode)
    {
    case TITLE_BAR_MODE_COMPOSITE:
    {
        if (!panel->Is(ptPluginFS) ||
            !panel->GetPluginFS()->GetPathForMainWindowTitle(panel->GetPluginFS()->GetPluginFSName(),
                                                             2, path, panel->GetPluginFS()->SizeFor(pathSize, 2 * MAX_PATH)))
        {
            // we should display "root\...\current directory"
            panel->GetGeneralPath(path, pathSize);
            if (path[0] != 0)
            {
                char* trimStart = NULL; // place where I insert "...", after which I append 'trimEnd'
                char* trimEnd = NULL;
                if (panel->Is(ptDisk) || panel->Is(ptZIPArchive))
                {
                    char rootPath[SAL_ROOT_PATH_SIZE];
                    GetRootPath(rootPath, path, _countof(rootPath));
                    int chars = (int)strlen(rootPath);
                    // we isolated the root
                    trimStart = path + chars;
                    while (path[chars] != 0)
                    {
                        // we are looking for the last component we want to keep
                        if (path[chars] == '\\' && path[chars + 1] != 0)
                            trimEnd = path + chars;
                        chars++;
                    }
                }
                else
                {
                    if (panel->Is(ptPluginFS))
                    {
                        int chars = 0;
                        int pathLen = (int)strlen(path);
                        // if FS does not support FS_SERVICE_GETNEXTDIRLINEHOTPATH, we get FALSE and show the full path
                        if (panel->GetPluginFS()->GetNextDirectoryLineHotPath(path, pathLen, chars) &&
                            chars < pathLen) // end of path isn't a point of division; bug in GetNextDirectoryLineHotPath implementation
                        {
                            // we isolated the root
                            trimStart = path + chars;
                            int lastChars = chars;
                            while (panel->GetPluginFS()->GetNextDirectoryLineHotPath(path, pathLen, chars))
                            {
                                // we are looking for the last component we want to keep
                                if (chars < pathLen)
                                    lastChars = chars;
                                else
                                    break; // end of path isn't a point of division;bug in GetNextDirectoryLineHotPath implementation
                            }
                            trimEnd = path + lastChars;
                        }
                    }
                }
                // trim the path
                if (trimStart != NULL && trimEnd != NULL && trimEnd > trimStart)
                {
                    memmove(trimStart + 3, trimEnd, strlen(trimEnd) + 1);
                    memcpy(trimStart, "...", 3);
                }
            }
        }
        break;
    }

    case TITLE_BAR_MODE_DIRECTORY:
    {
        if (!panel->Is(ptPluginFS) ||
            !panel->GetPluginFS()->GetPathForMainWindowTitle(panel->GetPluginFS()->GetPluginFSName(),
                                                             1, path, panel->GetPluginFS()->SizeFor(pathSize, MAX_PATH)))
        {
            // we should display only the current directory
            panel->GetGeneralPath(path, pathSize);
            if (path[0] != 0)
            {
                if (panel->Is(ptDisk) || panel->Is(ptZIPArchive))
                {
                    char rootPath[SAL_ROOT_PATH_SIZE];
                    GetRootPath(rootPath, path, _countof(rootPath));
                    int chars = (int)strlen(rootPath);
                    char* p = path + strlen(path);
                    if (*p == '\\')
                        p--;
                    while (p > path && *p != '\\')
                        p--;
                    if (*(p + 1) != 0 && p + 1 >= path + chars)
                        memmove(path, p + 1, strlen(p + 1) + 1);
                }
                else
                {
                    if (panel->Is(ptPluginFS))
                    {
                        int chars = 0;
                        int pathLen = (int)strlen(path);
                        int lastChars = 0;
                        // if FS does not support FS_SERVICE_GETNEXTDIRLINEHOTPATH, we get FALSE and show the full path
                        while (panel->GetPluginFS()->GetNextDirectoryLineHotPath(path, pathLen, chars))
                        {
                            if (chars < pathLen)
                                lastChars = chars;
                            else
                                break; // end of path isn't a point of division; bug in GetNextDirectoryLineHotPath implementation
                        }
                        if (lastChars > 0)
                        {
                            char* p = path + lastChars;
                            if (*p == '/' || *p == '\\')
                                p++;
                            memmove(path, p, strlen(p) + 1);
                        }
                    }
                }
            }
        }
        break;
    }

    case TITLE_BAR_MODE_FULLPATH:
    {
        // return the full path
        panel->GetGeneralPath(path, pathSize);
        break;
    }

    default:
    {
        TRACE_E("Configuration.TitleBarMode = " << Configuration.TitleBarMode);
    }
    }
}

void CMainWindow::GetFormatedPathForTitle(char* path)
{
    // 'path' is a buffer of 2 * MAX_PATH bytes (the caller's contract): the result is cut to it
    // at a whole character
    path[0] = 0;
    // sized for the location (this runs on every title update): disk path, or archive name +
    // path in the archive; a plug-in FS path keeps the 2 * MAX_PATH convention
    int workSize = 2 * MAX_PATH;
    CFilesWindow* active = GetActivePanel();
    if (active != NULL)
    {
        if (active->Is(ptDisk))
            workSize += (int)strlen(active->GetPath());
        else if (active->Is(ptZIPArchive))
            workSize += (int)strlen(active->GetZIPArchive()) + 1 + (int)strlen(active->GetZIPPath());
    }
    char* work = (char*)malloc(workSize);
    if (work == NULL)
    {
        TRACE_E(LOW_MEMORY);
        return;
    }
    GetFormatedPathForTitleAux(this, work, workSize);
    lstrcpyn(path, work, 2 * MAX_PATH);
    SalU8TrimIncompleteTail(path);
    free(work);
}

void CMainWindow::SetWindowTitle(const char* text)
{
    CALL_STACK_MESSAGE2("CMainWindow::SetWindowTitle(%s)", text);
    WCHAR buffW[1000]; // compare and set as wide text - the title carries UTF-8 paths (feature 004)
    // feature 100: the stored title, not GetWindowTextW - this is a code-page window, so
    // GetWindowTextW reads the title through the code page ('?' for a path outside it), and the
    // comparison below would find a change on every call (title and tray tip re-set each time)
    buffW[0] = 0;
    InternalGetWindowText(HWindow, buffW, _countof(buffW));
    buffW[_countof(buffW) - 1] = 0;

    char stdWndName[2 * MAX_PATH + 300];
    if (text == NULL)
    {
        // provide default content
        stdWndName[0] = 0;

        // prefix
        if (Configuration.UseTitleBarPrefixForced)
        {
            strcpy(stdWndName, Configuration.TitleBarPrefixForced);
            if (stdWndName[0] != 0)
                strcat(stdWndName, " - ");
        }
        else
        {
            if (Configuration.UseTitleBarPrefix)
            {
                strcpy(stdWndName, Configuration.TitleBarPrefix);
                if (stdWndName[0] != 0)
                    strcat(stdWndName, " - ");
            }
        }

        // path
        if (Configuration.TitleBarShowPath)
        {
            GetFormatedPathForTitle(stdWndName + strlen(stdWndName));
            if (stdWndName[0] != 0)
                strcat(stdWndName, " - ");
        }

        // Open Salamander name + ver
        lstrcat(stdWndName, MAINWINDOW_NAME);
        lstrcat(stdWndName, " " VERSINFO_VERSION);
#ifdef TC_PORTABLE
        // feature 428 (FR-014): the portable edition says so - the same word in every language,
        // before "(Administrator)"; the taskbar, Alt+Tab and the tray tip show the title too
        lstrcat(stdWndName, " [portable]");
#endif

        if (RunningAsAdmin)
            sprintf(stdWndName + lstrlen(stdWndName), " (%s)", LoadStrU8(IDS_AS_ADMIN_TITLE));

#ifdef X64_STRESS_TEST
        lstrcat(stdWndName, " ST");
#endif //X64_STRESS_TEST

#ifdef USE_BETA_EXPIRATION_DATE
        // beta version Expires on
        lstrcat(stdWndName, " - Expires on ");
        char expire[100];
        if (SalGetDateFormatU8(LOCALE_USER_DEFAULT, DATE_LONGDATE, &BETA_EXPIRATION_DATE, NULL, expire, 100) == 0)
            sprintf(expire, "%u.%u.%u", BETA_EXPIRATION_DATE.wDay, BETA_EXPIRATION_DATE.wMonth, BETA_EXPIRATION_DATE.wYear);
        lstrcat(stdWndName, expire);
#endif // USE_BETA_EXPIRATION_DATE

        text = stdWndName;
    }

    WCHAR* textW = SalU8ToWAlloc(text);
    if (textW != NULL)
    {
        if (wcscmp(textW, buffW) != 0)
        {
            SalSetWindowTitleW(HWindow, textW); // feature 100: exact also on this code-page window
            if (Configuration.StatusArea)
                SetTrayIconText(text);
        }
        free(textW);
    }
    else // not valid UTF-8 (transitional): keep the legacy path
    {
        SalSetWindowTextU8(HWindow, text);
        if (Configuration.StatusArea)
            SetTrayIconText(text);
    }
}

void CMainWindow::SetWindowIcon()
{
    int resID = MainWindowIcons[Configuration.GetMainWindowIconIndex()].IconResID;
    // assign the icon to the window
    SendMessage(HWindow, WM_SETICON, ICON_BIG,
                (LPARAM)HANDLES(LoadIcon(HInstance, MAKEINTRESOURCE(resID))));

    if (Configuration.StatusArea)
        AddTrayIcon(TRUE);
}

// btbsCount == empty toolbar
CBottomTBStateEnum VirtKeyStateTable[2][2][2] =
    {
        {
            {btbsNormal, btbsCtrl},
            {btbsAlt, btbsCount},
        },
        {
            {btbsShift, btbsCtrlShift},
            {btbsAltShift, btbsCount},
        }};

void CMainWindow::UpdateBottomToolBar()
{
    if (BottomToolBar == NULL || BottomToolBar->HWindow == NULL)
        return;

    DWORD shiftPressed = (GetKeyState(VK_SHIFT) & 0x8000) != 0 ? 1 : 0;
    DWORD altPressed = (GetKeyState(VK_MENU) & 0x8000) != 0 ? 1 : 0;
    DWORD ctrlPressed = (GetKeyState(VK_CONTROL) & 0x8000) != 0 ? 1 : 0;

    CBottomTBStateEnum newState = btbsCount;
    if (CaptionIsActive)
    {
        if (MenuBar != NULL && MenuBar->IsInMenuLoop())
            newState = btbsMenu;
        else
            newState = VirtKeyStateTable[shiftPressed][altPressed][ctrlPressed];
    }
    else
        newState = btbsNormal;

    BottomToolBar->SetState(newState);
    BottomToolBar->UpdateItemsState();
}

CMainWindowsHitTestEnum
CMainWindow::HitTest(int xPos, int yPos) // screen coordinates
{
    POINT p;
    p.x = xPos;
    p.y = yPos;
    RECT clientRect;
    RECT r;
    GetClientRect(HWindow, &clientRect);
    r = clientRect;
    MapWindowPoints(HWindow, NULL, (POINT*)&r, 2);

    // if the point is outside the client area, we don't care
    if (!PtInRect(&r, p))
        return mwhteNone;

    CMainWindowsHitTestEnum hit = mwhteNone;

    // find which window owns the point
    ScreenToClient(HWindow, &p);

    // rebar?
    if (PtInChild(HTopRebar, p))
    {
        RBHITTESTINFO hti;
        hti.pt = p;
        if (SendMessage(HTopRebar, RB_HITTEST, 0, (LPARAM)&hti) == -1 ||
            hti.flags == RBHT_NOWHERE || hti.iBand == -1) // perhaps too many tests, but we want to be sure...
        {
            hit = mwhteTopRebar;
        }
        else
        {
            REBARBANDINFOW rbi;
            rbi.cbSize = sizeof(rbi);
            rbi.fMask = RBBIM_ID;
            SendMessage(HTopRebar, RB_GETBANDINFOW, hti.iBand, (LPARAM)&rbi);
            switch (rbi.wID)
            {
            case BANDID_MENU:
                hit = mwhteMenu;
                break;
            case BANDID_TOPTOOLBAR:
                hit = mwhteTopToolbar;
                break;
            case BANDID_PLUGINSBAR:
                hit = mwhtePluginsBar;
                break;
            case BANDID_UMTOOLBAR:
                hit = mwhteUMToolbar;
                break;
            case BANDID_HPTOOLBAR:
                hit = mwhteHPToolbar;
                break;
            case BANDID_DRIVEBAR:
                hit = mwhteDriveBar;
                break;
            case BANDID_DRIVEBAR2:
                hit = mwhteDriveBar;
                break;
            case BANDID_WORKER:
                hit = mwhteWorker;
                break;
            default:
            {
                TRACE_E("Unknown band in rebar id = " << rbi.wID);
                hit = mwhteTopRebar;
            }
            }
        }
    }

    // middle toolbar?
    if (hit == mwhteNone)
    {
        if (PtInChild(MiddleToolBar->HWindow, p))
            hit = mwhteMiddleToolbar;
    }

    // command line?
    if (hit == mwhteNone)
    {
        if (PtInChild(EditWindow->HWindow, p))
            hit = mwhteCmdLine;
    }

    // bottom toolbar?
    if (hit == mwhteNone)
    {
        if (PtInChild(((CWindow*)BottomToolBar)->HWindow, p))
            hit = mwhteBottomToolbar;
    }

    // split line?
    if (hit == mwhteNone)
    {
        GetSplitRect(r);
        if (PtInRect(&r, p))
            hit = mwhteSplitLine;
    }

    // left panel?
    if (hit == mwhteNone)
    {
        if (PtInChild(LeftPanel->HWindow, p))
        {
            if (PtInChild(LeftPanel->GetTabStripHWND(), p)) // feature 078
                hit = mwhteLeftTabStrip;
            else if (PtInChild(LeftPanel->DirectoryLine->HWindow, p))
                hit = mwhteLeftDirLine;
            else if (PtInChild(LeftPanel->GetHeaderLineHWND(), p))
                hit = mwhteLeftHeaderLine;
            else if (PtInChild(LeftPanel->StatusLine->HWindow, p))
                hit = mwhteLeftStatusLine;
            else
                hit = mwhteLeftWorkingArea;
        }
    }

    // right panel?
    if (hit == mwhteNone)
    {
        if (PtInChild(RightPanel->HWindow, p))
        {
            if (PtInChild(RightPanel->GetTabStripHWND(), p)) // feature 078
                hit = mwhteRightTabStrip;
            else if (PtInChild(RightPanel->DirectoryLine->HWindow, p))
                hit = mwhteRightDirLine;
            else if (PtInChild(RightPanel->GetHeaderLineHWND(), p))
                hit = mwhteRightHeaderLine;
            else if (PtInChild(RightPanel->StatusLine->HWindow, p))
                hit = mwhteRightStatusLine;
            else
                hit = mwhteRightWorkingArea;
        }
    }

    return hit;
}

void CMainWindow::OnWmContextMenu(HWND hWnd, int xPos, int yPos)
{
    CALL_STACK_MESSAGE3("CMainWindow::OnWmContextMenu(, %d, %d)", xPos, yPos);

    CMainWindowsHitTestEnum hit = HitTest(xPos, yPos);

    if (hit == mwhteNone)
        return;
    if (hit == mwhteLeftTabStrip || hit == mwhteRightTabStrip)
        return; // feature 078: the strip shows its own menu

    BOOL mainClass = (hit == mwhteTopRebar || hit == mwhteMenu || hit == mwhteTopToolbar ||
                      hit == mwhteUMToolbar || hit == mwhteDriveBar || hit == mwhteCmdLine ||
                      hit == mwhteBottomToolbar || hit == mwhteMiddleToolbar ||
                      hit == mwhteHPToolbar || hit == mwhtePluginsBar);
    BOOL leftPanel = (hit == mwhteLeftDirLine || hit == mwhteLeftHeaderLine ||
                      hit == mwhteLeftStatusLine);
    BOOL panelClass = (leftPanel || hit == mwhteRightDirLine || hit == mwhteRightHeaderLine ||
                       hit == mwhteRightStatusLine);

    // create the menu
    CMenuPopup menu;

    menu.SetImageList(HGrayToolBarImageList, TRUE);
    menu.SetHotImageList(HHotToolBarImageList, TRUE);

    // prepare a separator item
    MENU_ITEM_INFO miiSep;
    miiSep.Mask = MENU_MASK_TYPE;
    miiSep.Type = MENU_TYPE_SEPARATOR;

    MENU_ITEM_INFO mii;
    mii.Mask = MENU_MASK_TYPE | MENU_MASK_ID | MENU_MASK_STATE | MENU_MASK_STRING | MENU_MASK_SUBMENU | MENU_MASK_IMAGEINDEX;
    mii.Type = MENU_TYPE_STRING;
    mii.State = 0;
    mii.ImageIndex = -1;
    mii.SubMenu = NULL;

    // fill it
    if (hit == mwhteSplitLine)
    {
        char buff[20];
        int i;
        for (i = 2; i < 9; i++)
        {
            sprintf(buff, "&%d0 / %d0", i, 10 - i);
            mii.ID = i;
            mii.State = i == 5 ? MENU_STATE_DEFAULT : 0;
            mii.String = buff;
            menu.InsertItem(0xffffffff, TRUE, &mii);
        }
    }

    if (mainClass)
    {
        /* used by the export_mnu.py script that generates salmenu.mnu for Translator;
           keep synchronized with the InsertItem() call below...
MENU_TEMPLATE_ITEM ToolbarsCtxMenu[] = 
{
  {MNTT_PB, 0
  {MNTT_IT, IDS_TOPTOOLBAR
  {MNTT_IT, IDS_PLUGINSBAR
  {MNTT_IT, IDS_UMTOOLBAR
  {MNTT_IT, IDS_HPTOOLBAR
  {MNTT_IT, IDS_DRIVEBAR
  {MNTT_IT, IDS_DRIVEBAR2
  {MNTT_IT, IDS_MIDDLETOOLBAR
  {MNTT_IT, IDS_COMMANDLINE
  {MNTT_IT, IDS_MENU_OPT_VSB_TABS
  {MNTT_IT, IDS_BOTTOMTOOLBAR
  {MNTT_IT, IDS_GRIPSINTOOLBAR
  {MNTT_IT, IDS_SHOWLABELS
  {MNTT_IT, IDS_CUSTOMIZE
  {MNTT_PE, 0
};
*/

        mii.String = LoadStrU8(IDS_TOPTOOLBAR);
        mii.ID = 1;
        mii.State = TopToolBar->HWindow != NULL ? MENU_STATE_CHECKED : 0;
        menu.InsertItem(0xffffffff, TRUE, &mii);

        mii.String = LoadStrU8(IDS_PLUGINSBAR);
        mii.ID = 12;
        mii.State = PluginsBar->HWindow != NULL ? MENU_STATE_CHECKED : 0;
        menu.InsertItem(0xffffffff, TRUE, &mii);

        mii.String = LoadStrU8(IDS_UMTOOLBAR);
        mii.ID = 2;
        mii.State = UMToolBar->HWindow != NULL ? MENU_STATE_CHECKED : 0;
        menu.InsertItem(0xffffffff, TRUE, &mii);

        mii.String = LoadStrU8(IDS_HPTOOLBAR);
        mii.ID = 11;
        mii.State = HPToolBar->HWindow != NULL ? MENU_STATE_CHECKED : 0;
        menu.InsertItem(0xffffffff, TRUE, &mii);

        mii.String = LoadStrU8(IDS_DRIVEBAR);
        mii.ID = 3;
        mii.State = (DriveBar->HWindow != NULL && DriveBar2->HWindow == NULL) ? MENU_STATE_CHECKED : 0;
        menu.InsertItem(0xffffffff, TRUE, &mii);

        mii.String = LoadStrU8(IDS_DRIVEBAR2);
        mii.ID = 4;
        mii.State = (DriveBar->HWindow != NULL && DriveBar2->HWindow != NULL) ? MENU_STATE_CHECKED : 0;
        menu.InsertItem(0xffffffff, TRUE, &mii);

        mii.String = LoadStrU8(IDS_MIDDLETOOLBAR);
        mii.ID = 10;
        mii.State = (MiddleToolBar->HWindow != NULL) ? MENU_STATE_CHECKED : 0;
        menu.InsertItem(0xffffffff, TRUE, &mii);

        mii.String = LoadStrU8(IDS_COMMANDLINE);
        mii.ID = 5;
        mii.State = EditPermanentVisible ? MENU_STATE_CHECKED : 0;
        menu.InsertItem(0xffffffff, TRUE, &mii);

        mii.String = LoadStrU8(IDS_MENU_OPT_VSB_TABS); // feature 312: Show tabs in panels
        mii.ID = 13;
        mii.State = Configuration.PanelTabs ? MENU_STATE_CHECKED : 0;
        menu.InsertItem(0xffffffff, TRUE, &mii);

        mii.String = LoadStrU8(IDS_BOTTOMTOOLBAR);
        mii.ID = 6;
        mii.State = ((CWindow*)BottomToolBar)->HWindow != NULL ? MENU_STATE_CHECKED : 0;
        menu.InsertItem(0xffffffff, TRUE, &mii);

        menu.InsertItem(0xffffffff, TRUE, &miiSep);

        mii.String = LoadStrU8(IDS_GRIPSINTOOLBAR);
        mii.ID = 9;
        mii.State = Configuration.GripsVisible ? 0 : MENU_STATE_CHECKED;
        menu.InsertItem(0xffffffff, TRUE, &mii);

        mii.String = LoadStrU8(IDS_SHOWLABELS);
        mii.ID = 8;
        mii.State = Configuration.UserMenuToolbarLabels ? MENU_STATE_CHECKED : 0;
        menu.InsertItem(0xffffffff, TRUE, &mii);

        if (hit == mwhteTopToolbar || hit == mwhteUMToolbar || hit == mwhteHPToolbar ||
            hit == mwhteMiddleToolbar || hit == mwhtePluginsBar)
        {
            menu.InsertItem(0xffffffff, TRUE, &miiSep);

            mii.String = LoadStrU8(IDS_CUSTOMIZE);
            mii.ID = 7;
            mii.State = 0;
            menu.InsertItem(0xffffffff, TRUE, &mii);
        }
    }

    // feature 097: the hot text whole (it was cut at 519 bytes in char[2 * MAX_PATH], and the cut
    // text was copied to the clipboard or stored as a hot path)
    struct CHotTextFree
    {
        char* P;
        ~CHotTextFree() { free(P); }
    } hotTextFree = {(char*)malloc(SAL_MAX_PATH_UTF8)};
    char hotTextNone[1] = {0};
    char* HotText = hotTextFree.P != NULL ? hotTextFree.P : hotTextNone;
    int hotTextSize = hotTextFree.P != NULL ? SAL_MAX_PATH_UTF8 : 1;
    HotText[0] = 0;
    int HeaderLineItem = -1; // will be filled with the item index if the user clicked on one

    if (panelClass)
    {
        CFilesWindow* panel = leftPanel ? LeftPanel : RightPanel;

        /* used by the export_mnu.py script that generates salmenu.mnu for Translator;
           keep synchronized with the InsertItem() call below...
MENU_TEMPLATE_ITEM DirLineHeaderLineMenu[] = 
{
  {MNTT_PB, 0
  {MNTT_IT, IDS_HDR_ELASTIC
  {MNTT_IT, IDS_HDR_SMARTMODE
  {MNTT_IT, IDS_MENU_LEFT_VIEW
  {MNTT_IT, IDS_DIRECTORYLINE
  {MNTT_IT, IDS_HEADERLINE
  {MNTT_IT, IDS_INFORMATIONLINE
  {MNTT_IT, IDS_CUSTOMIZEPANEL
  {MNTT_PE, 0
};
MENU_TEMPLATE_ITEM DirLinePathMenu[] = 
{
  {MNTT_PB, 0
  {MNTT_IT, IDS_CHANGEDIRECTORY
  {MNTT_IT, IDS_SETHOTPATH
  {MNTT_IT, IDS_COPYTOCLIPBOARD
  {MNTT_IT, IDS_DIRECTORYLINE
  {MNTT_IT, IDS_HEADERLINE
  {MNTT_IT, IDS_INFORMATIONLINE
  {MNTT_IT, IDS_CUSTOMIZEPANEL
  {MNTT_PE, 0
};
MENU_TEMPLATE_ITEM InfoLineMenu[] = 
{
  {MNTT_PB, 0
  {MNTT_IT, IDS_COPYTOCLIPBOARD
  {MNTT_IT, IDS_DIRECTORYLINE
  {MNTT_IT, IDS_HEADERLINE
  {MNTT_IT, IDS_INFORMATIONLINE
  {MNTT_IT, IDS_CUSTOMIZEPANEL
  {MNTT_PE, 0
};
*/

        if (hit == mwhteLeftHeaderLine || hit == mwhteRightHeaderLine)
        {
            CHeaderLine* hdrLine = panel->GetHeaderLine();
            if (hdrLine != NULL)
            {
                // find out over which item of the header line the point is located
                POINT hdrP;
                hdrP.x = xPos;
                hdrP.y = yPos;
                ScreenToClient(hdrLine->HWindow, &hdrP);
                int index;
                BOOL extInName;
                CHeaderHitTestEnum ht = hdrLine->HitTest(hdrP.x, hdrP.y, index, extInName);
                if (index >= 0 && (ht == hhtItem || ht == hhtDivider))
                {
                    HeaderLineItem = index;
                    CColumn* column = &panel->Columns[index];

                    mii.String = LoadStrU8(IDS_HDR_ELASTIC);
                    mii.ID = 1;
                    mii.State = column->FixedWidth ? 0 : MENU_STATE_CHECKED;
                    if (index == 0 && panel->IsTreeActive())
                        mii.State |= MENU_STATE_GRAYED; // feature 454: Name of a tree is always elastic (review 5)
                    menu.InsertItem(0xffffffff, TRUE, &mii);

                    if (index == 0 /* Name column */)
                    {
                        mii.String = LoadStrU8(IDS_HDR_SMARTMODE);
                        mii.ID = 17;
                        mii.State = (GetSmartColumnMode(panel) ? MENU_STATE_CHECKED : 0) |
                                    (panel->IsTreeActive() ? MENU_STATE_GRAYED : 0); // feature 454: not in a tree
                        menu.InsertItem(0xffffffff, TRUE, &mii);
                    }
                }
            }

            mii.String = LoadStrU8(IDS_MENU_LEFT_VIEW);
            mii.ID = 2;
            mii.State = 0;
            menu.InsertItem(0xffffffff, TRUE, &mii);

            menu.InsertItem(0xffffffff, TRUE, &miiSep);

            /*
      char modiBuff[200];
      strcpy(modiBuff, LoadStr(IDS_HDR_ELASTIC));
      mii.String = modiBuff;
      mii.ID = 1;
      mii.State = Configuration.ElasticMode ? MENU_STATE_CHECKED : 0;
      menu.InsertItem(0xffffffff, TRUE, &mii);
      menu.InsertItem(0xffffffff, TRUE, &miiSep);
      strcpy(modiBuff, LoadStr(IDS_HDR_EXTENSION));
      InsertMenu(hMenu, 0xffffffff, MF_BYPOSITION | MF_STRING | 
                 (Configuration.ShowExtension ? MF_CHECKED : 0),
                 2, modiBuff);
      InsertMenu(hMenu, 0xffffffff, MF_BYPOSITION | MF_STRING | 
                 (Configuration.ShowDosName ? MF_CHECKED : 0),
                 3, LoadStr(IDS_HDR_DOS));
      InsertMenu(hMenu, 0xffffffff, MF_BYPOSITION | MF_STRING | 
                 (Configuration.ShowSize ? MF_CHECKED : 0),
                 4, LoadStr(IDS_HDR_SIZE));
      InsertMenu(hMenu, 0xffffffff, MF_BYPOSITION | MF_STRING | 
                 (Configuration.ShowDate ? MF_CHECKED : 0),
                 5, LoadStr(IDS_HDR_DATE));
      InsertMenu(hMenu, 0xffffffff, MF_BYPOSITION | MF_STRING | 
                 (Configuration.ShowTime ? MF_CHECKED : 0),
                 6, LoadStr(IDS_HDR_TIME));
      InsertMenu(hMenu, 0xffffffff, MF_BYPOSITION | MF_STRING | 
                 (Configuration.ShowAttr ? MF_CHECKED : 0),
                 7, LoadStr(IDS_HDR_ATTR));
      InsertMenu(hMenu, 0xffffffff, MF_BYPOSITION | MF_SEPARATOR, 0, NULL);
*/
        }

        // handle the hot path
        if (hit == mwhteLeftDirLine || hit == mwhteRightDirLine)
        {
            mii.String = LoadStrU8(IDS_CHANGEDIRECTORY);
            mii.ID = 16;
            mii.State = 0;
            mii.ImageIndex = IDX_TB_CHANGE_DIR;
            menu.InsertItem(0xffffffff, TRUE, &mii);
            mii.ImageIndex = -1;

            menu.InsertItem(0xffffffff, TRUE, &miiSep);

            panel->DirectoryLine->GetHotText(HotText, hotTextSize);
            if (strlen(HotText) > 0)
            {
                CMenuPopup* popup = new CMenuPopup();
                if (popup != NULL)
                {
                    HotPaths.FillHotPathsMenu(popup, 20, TRUE, FALSE, FALSE, FALSE, TRUE);
                    mii.SubMenu = popup;
                    mii.String = LoadStrU8(IDS_SETHOTPATH);
                    mii.ID = 0;
                    mii.State = 0;
                    menu.InsertItem(0xffffffff, TRUE, &mii);
                    mii.SubMenu = NULL;

                    mii.String = LoadStrU8(IDS_COPYTOCLIPBOARD);
                    mii.ID = 8;
                    mii.State = 0;
                    menu.InsertItem(0xffffffff, TRUE, &mii);

                    menu.InsertItem(0xffffffff, TRUE, &miiSep);
                }
            }
        }

        // handle hot text in the info line
        if (hit == mwhteLeftStatusLine || hit == mwhteRightStatusLine)
        {
            panel->StatusLine->GetHotText(HotText, hotTextSize);
            if (strlen(HotText) > 0)
            {
                mii.String = LoadStrU8(IDS_COPYTOCLIPBOARD);
                mii.ID = 9;
                mii.State = 0;
                menu.InsertItem(0xffffffff, TRUE, &mii);

                menu.InsertItem(0xffffffff, TRUE, &miiSep);
            }
        }

        mii.String = LoadStrU8(IDS_DIRECTORYLINE);
        mii.ID = 11;
        mii.State = panel->DirectoryLine->HWindow != NULL ? MENU_STATE_CHECKED : 0;
        menu.InsertItem(0xffffffff, TRUE, &mii);

        mii.String = LoadStrU8(IDS_HEADERLINE);
        mii.ID = 12;
        mii.State = (panel->GetViewMode() == vmDetailed ? 0 : (MENU_STATE_GRAYED)) |
                    (panel->GetViewMode() == vmDetailed && panel->HeaderLineVisible ? MENU_STATE_CHECKED : 0);
        menu.InsertItem(0xffffffff, TRUE, &mii);

        mii.String = LoadStrU8(IDS_INFORMATIONLINE);
        mii.ID = 13;
        mii.State = panel->StatusLine->HWindow != NULL ? MENU_STATE_CHECKED : 0;
        menu.InsertItem(0xffffffff, TRUE, &mii);

        menu.InsertItem(0xffffffff, TRUE, &miiSep);

        mii.String = LoadStrU8(IDS_CUSTOMIZEPANEL);
        mii.ID = 15;
        mii.State = 0;
        menu.InsertItem(0xffffffff, TRUE, &mii);
    }

    // open the menu
    int cmd = menu.Track(MENU_TRACK_RETURNCMD | MENU_TRACK_RIGHTBUTTON,
                         xPos, yPos, HWindow, NULL);
    if (cmd == 0)
        return;

    // evaluate the result
    if (hit == mwhteSplitLine)
    {
        SplitPosition = (double)cmd / 10;
        LayoutWindows();
        return;
    }

    if (mainClass)
    {
        int cm = 0;
        switch (cmd)
        {
        case 1:
            cm = CM_TOGGLETOPTOOLBAR;
            break;
        case 2:
            cm = CM_TOGGLEUSERMENUTOOLBAR;
            break;
        case 3:
            cm = CM_TOGGLEDRIVEBAR;
            break;
        case 4:
            cm = CM_TOGGLEDRIVEBAR2;
            break;
        case 5:
            cm = CM_TOGGLEEDITLINE;
            break;
        case 6:
            cm = CM_TOGGLEBOTTOMTOOLBAR;
            break;
        case 8:
            cm = CM_TOGGLE_UMLABELS;
            break;
        case 9:
            cm = CM_TOGGLE_GRIPS;
            break;
        case 10:
            cm = CM_TOGGLEMIDDLETOOLBAR;
            break;
        case 11:
            cm = CM_TOGGLEHOTPATHSBAR;
            break;
        case 12:
            cm = CM_TOGGLEPLUGINSBAR;
            break;
        case 13:
            cm = CM_TOGGLEPANELTABS; // feature 312
            break;
        }
        if (cm != 0)
        {
            PostMessage(HWindow, WM_COMMAND, MAKEWPARAM(cm, 0), 0);
            return;
        }
        if (cmd == 7)
        {
            switch (hit)
            {
            case mwhteTopToolbar:
            {
                PostMessage(MainWindow->HWindow, WM_COMMAND, CM_CUSTOMIZETOP, 0);
                break;
            }

            case mwhtePluginsBar:
            {
                PostMessage(MainWindow->HWindow, WM_COMMAND, CM_CUSTOMIZEPLUGINS, 0);
                break;
            }

            case mwhteMiddleToolbar:
            {
                PostMessage(MainWindow->HWindow, WM_COMMAND, CM_CUSTOMIZEMIDDLE, 0);
                break;
            }

            case mwhteUMToolbar:
            {
                // open the UserMenu page and edit the given index
                PostMessage(HWindow, WM_USER_CONFIGURATION, 2, 0);
                break;
            }

            case mwhteHPToolbar:
            {
                // open the HotPaths page
                PostMessage(HWindow, WM_USER_CONFIGURATION, 1, -1);
                break;
            }
            }
            return;
        }
    }

    if (panelClass)
    {
        CFilesWindow* panel = leftPanel ? LeftPanel : RightPanel;
        int cm = 0;
        switch (cmd)
        {
        case 1:
        {
            CColumn* column = &panel->Columns[HeaderLineItem];
            if (column->ID != COLUMN_ID_CUSTOM)
            {
                CColumnConfig* colCfg = &panel->ViewTemplate->Columns[column->ID - 1];
                if (leftPanel)
                    colCfg->LeftFixedWidth = column->FixedWidth ? 0 : 1;
                else
                    colCfg->RightFixedWidth = column->FixedWidth ? 0 : 1;
                if (column->ID == COLUMN_ID_NAME)
                {
                    if (leftPanel)
                    {
                        if (colCfg->LeftFixedWidth)
                            colCfg->LeftWidth = panel->GetResidualColumnWidth();
                        else
                            panel->ViewTemplate->LeftSmartMode = FALSE;
                    }
                    else
                    {
                        if (colCfg->RightFixedWidth)
                            colCfg->RightWidth = panel->GetResidualColumnWidth();
                        else
                            panel->ViewTemplate->RightSmartMode = FALSE;
                    }
                }
                else
                {
                    if (leftPanel)
                        colCfg->LeftWidth = column->Width;
                    else
                        colCfg->RightWidth = column->Width;
                }
            }
            else
            {
                if (panel->PluginData.NotEmpty()) // "always true"
                    panel->PluginData.ColumnFixedWidthShouldChange(leftPanel, column, column->FixedWidth ? 0 : 1);
            }
            // user changed something in the view configuration - let’s rebuild the columns
            if (leftPanel)
                LeftPanel->SelectViewTemplate(LeftPanel->GetViewTemplateIndex(), TRUE, FALSE);
            else
                RightPanel->SelectViewTemplate(RightPanel->GetViewTemplateIndex(), TRUE, FALSE);
            break;
        }

        case 2:
        {
            PostMessage(HWindow, WM_USER_CONFIGURATION, 4,
                        (leftPanel ? LeftPanel : RightPanel)->GetShownViewTemplateIndex());
            break;
        }

            /*
      case 2: Configuration.ShowExtension = !Configuration.ShowExtension; break;
      case 3: Configuration.ShowDosName = !Configuration.ShowDosName; break;
      case 4: Configuration.ShowSize = !Configuration.ShowSize; break;
      case 5: Configuration.ShowDate = !Configuration.ShowDate; break;
      case 6: Configuration.ShowTime = !Configuration.ShowTime; break;
      case 7: Configuration.ShowAttr = !Configuration.ShowAttr; break;
*/
        case 8:
        {
            // HotText is UTF-8 (feature 010; see the correct in-place copy in
            // stswnd.cpp) - feature 063, contract C2
            if (CopyTextToClipboardU8Report(HWindow, HotText)) // feature 121: a failure is reported, not flashed
                panel->DirectoryLine->FlashText(TRUE);
        }
        break;
        case 9:
        {
            if (CopyTextToClipboardU8Report(HWindow, HotText)) // UTF-8 (feature 063, contract C2); feature 121
                panel->StatusLine->FlashText(TRUE);
        }
        break;
        case 11:
            cm = leftPanel ? CM_LEFTDIRLINE : CM_RIGHTDIRLINE;
            break;
        case 12:
            cm = leftPanel ? CM_LEFTHEADER : CM_RIGHTHEADER;
            break;
        case 13:
            cm = leftPanel ? CM_LEFTSTATUS : CM_RIGHTSTATUS;
            break;
        case 15:
            cm = leftPanel ? CM_CUSTOMIZELEFT : CM_CUSTOMIZERIGHT;
            break;
        case 16:
            cm = leftPanel ? CM_LEFT_CHANGEDIR : CM_RIGHT_CHANGEDIR;
            break;
        case 17:
            cm = leftPanel ? CM_LEFT_SMARTMODE : CM_RIGHT_SMARTMODE;
            break;
        }

        // catch hot paths
        if (cmd >= 20 && cmd < 50)
        {
            if (SetUnescapedHotPath(cmd - 20, HotText) && !Configuration.HotPathAutoConfig)
                panel->DirectoryLine->FlashText(TRUE);
        }

        if (cm != 0)
        {
            PostMessage(HWindow, WM_COMMAND, MAKEWPARAM(cm, 0), 0);
            return;
        }
    }
}

static DWORD CheckerViewMode = 0xFFFFFFFF;
static DWORD CheckerLeftViewMode = 0xFFFFFFFF;
static DWORD CheckerRightViewMode = 0xFFFFFFFF;
static DWORD CheckerSortType = 0xFFFFFFFF;
static DWORD CheckerLeftSortType = 0xFFFFFFFF;
static DWORD CheckerRightSortType = 0xFFFFFFFF;
static BOOL CheckerSmartMode = 0xFFFFFFFF;
static BOOL CheckerLeftSmartMode = 0xFFFFFFFF;
static BOOL CheckerRightSmartMode = 0xFFFFFFFF;

void CMainWindow_RefreshCommandStates(CMainWindow* obj)
{
    IdleRefreshStates = FALSE; // clear the control variable

    //---  obtain state values for enabling
    BOOL file = FALSE;                               // cursor on a file
    BOOL subDir = FALSE;                             // cursor on a subdirectory
    BOOL files = FALSE;                              // cursor on a file or directory or a selection
    BOOL linkOnDisk = FALSE;                         // disks only: cursor on a link (file or directory with FILE_ATTRIBUTE_REPARSE_POINT attribute)
    BOOL containsFile = FALSE;                       // cursor (or selection) contains files
    BOOL containsDir = FALSE;                        // cursor (or selection) only on directories
    BOOL compress = FALSE;                           // supports file-based compression?
    BOOL encrypt = FALSE;                            // supports file-based encryption?
    BOOL acls = FALSE;                               // supports ACLs? (NTFS disks)
    BOOL archive = FALSE;                            // is the panel an archive?
    BOOL targetArchive = FALSE;                      // is the other panel an archive?
    BOOL archiveEdit = FALSE;                        // is the panel an editable archive?
    BOOL upDir = FALSE;                              // presence of ".."
    BOOL leftUpDir = FALSE;                          // presence of ".."
    BOOL rightUpDir = FALSE;                         // presence of ".."
    BOOL rootDir = FALSE;                            // TRUE = we are not yet at root
    BOOL leftRootDir = FALSE;                        // TRUE = we are not yet at root
    BOOL rightRootDir = FALSE;                       // TRUE = we are not yet at root
    BOOL hasForward = FALSE;                         // forward possible (path history)
    BOOL hasBackward = FALSE;                        // backward possible (path history)
    BOOL leftHasForward = FALSE;                     // forward possible in left panel (path history)
    BOOL leftHasBackward = FALSE;                    // backward possible in left panel (path history)
    BOOL rightHasForward = FALSE;                    // forward possible in right panel (path history)
    BOOL rightHasBackward = FALSE;                   // backward possible in right panel (path history)
    BOOL pasteFiles = EnablerPasteFiles;             // is Edit/Paste allowed? (cut or copied files)
    BOOL pastePath = EnablerPastePath;               // is Edit/Paste allowed? (path text)
    BOOL pasteLinks = EnablerPasteLinks;             // is Edit/Paste Shortcuts allowed? (copied files)
    BOOL pasteSimpleFiles = EnablerPasteSimpleFiles; // are clipboard files/directories from a single path? (allows Paste into archive or FS)
    DWORD pasteDefEffect = EnablerPasteDefEffect;    // what is the default paste effect, can be a combination of DROPEFFECT_COPY+DROPEFFECT_MOVE (Copy or Cut?)
    BOOL pasteFilesToArcOrFS = FALSE;                // can we paste files into archive/FS in the active panel?
    BOOL onDisk = FALSE;                             // is the panel on a disk?
    BOOL customizeLeftView = FALSE;                  // can columns be configured for the left panel?
    BOOL customizeRightView = FALSE;                 // can columns be configured for the right panel?
    BOOL validPluginFS = FALSE;                      // is the panel a FS with an initialized PluginFS interface?
    DWORD viewMode = 0;                              // panel display mode (tree/brief/detailed/...)
    DWORD leftViewMode = 0;
    DWORD rightViewMode = 0;
    DWORD sortType = 0;
    DWORD leftSortType = 0;
    DWORD rightSortType = 0;
    BOOL existPrevSel = FALSE;
    BOOL existNextSel = FALSE;

    BOOL dirHistory = FALSE; // is there a directory available in directory history?
    BOOL smartMode = FALSE;
    BOOL leftSmartMode = FALSE;
    BOOL rightSmartMode = FALSE;

    int selCount = 0;
    int unselCount = 0;

    CFilesWindow* activePanel = obj->GetActivePanel();
    CFilesWindow* nonActivePanel = obj->GetNonActivePanel();
    if (activePanel != NULL && nonActivePanel != NULL && obj->LeftPanel != NULL && obj->RightPanel != NULL)
    {
        hasForward = activePanel->PathHistory->HasForward();
        hasBackward = activePanel->PathHistory->HasBackward();
        leftHasForward = obj->LeftPanel->PathHistory->HasForward();
        leftHasBackward = obj->LeftPanel->PathHistory->HasBackward();
        rightHasForward = obj->RightPanel->PathHistory->HasForward();
        rightHasBackward = obj->RightPanel->PathHistory->HasBackward();
        compress = activePanel->FileBasedCompression;
        acls = activePanel->SupportACLS;
        encrypt = activePanel->FileBasedEncryption;
        archive = activePanel->Is(ptZIPArchive);
        targetArchive = nonActivePanel->Is(ptZIPArchive);
        selCount = activePanel->GetSelCount();
        onDisk = activePanel->Is(ptDisk);
        dirHistory = obj->DirHistory->HasPaths();
        sortType = activePanel->SortType;
        leftSortType = obj->LeftPanel->SortType;
        rightSortType = obj->RightPanel->SortType;
        validPluginFS = activePanel->Is(ptPluginFS) && activePanel->GetPluginFS()->NotEmpty();
        smartMode = obj->GetSmartColumnMode(activePanel);
        leftSmartMode = obj->GetSmartColumnMode(obj->LeftPanel);
        rightSmartMode = obj->GetSmartColumnMode(obj->RightPanel);

        if (archive)
        {
            int format = PackerFormatConfig.PackIsArchive(activePanel->GetZIPArchive());
            if (format != 0) // we found a supported archive
            {
                archiveEdit = PackerFormatConfig.CanPack(format - 1); // does it have an edit? (feature 084: with its packer program installed)
            }
        }

        upDir = (activePanel->Dirs->Count != 0 &&
                 strcmp(activePanel->Dirs->At(0).Name, "..") == 0);
        leftUpDir = (obj->LeftPanel->Dirs->Count != 0 &&
                     strcmp(obj->LeftPanel->Dirs->At(0).Name, "..") == 0);
        rightUpDir = (obj->RightPanel->Dirs->Count != 0 &&
                      strcmp(obj->RightPanel->Dirs->At(0).Name, "..") == 0);
        if (!leftUpDir)
            leftRootDir = FALSE; // we are already at root (no up-dir exists)
        else
            leftRootDir = TRUE; //!obj->LeftPanel->Is(ptDisk) || !IsUNCRootPath(obj->LeftPanel->GetPath());
        if (!rightUpDir)
            rightRootDir = FALSE; // we are already at root (no up-dir exists)
        else
            rightRootDir = TRUE; //!obj->RightPanel->Is(ptDisk) || !IsUNCRootPath(obj->RightPanel->GetPath());
        rootDir = activePanel == obj->LeftPanel ? leftRootDir : rightRootDir;

        unselCount = activePanel->Dirs->Count + activePanel->Files->Count - selCount;
        if (upDir)
            unselCount--; // do not count up-dir as an unselected directory

        viewMode = activePanel->GetViewTemplateIndex();
        leftViewMode = obj->LeftPanel->GetViewTemplateIndex();
        rightViewMode = obj->RightPanel->GetViewTemplateIndex();

        // feature 454: Tree has columns too; the command opens the view shown (review 10: Brief of a
        // plug-in's file system while Tree is chosen has none)
        int leftShown = obj->LeftPanel->GetShownViewTemplateIndex();
        int rightShown = obj->RightPanel->GetShownViewTemplateIndex();
        customizeLeftView = leftShown > 1 || leftShown == 0;
        customizeRightView = rightShown > 1 || rightShown == 0;

        int caret = activePanel->GetCaretIndex();
        if (caret >= 0)
        {
            if (caret == 0)
            {
                if (!upDir)
                    files = (activePanel->Dirs->Count + activePanel->Files->Count > 0);
                else
                {
                    int count = activePanel->GetSelCount();
                    if (count == 1)
                    {
                        files = (activePanel->GetSel(0) == FALSE);
                    }
                    else
                        files = (count > 0);
                }
            }
            else
                files = TRUE;
            file = files && caret >= activePanel->Dirs->Count;
            subDir = files && caret < activePanel->Dirs->Count && (caret != 0 || !upDir);

            containsFile = activePanel->SelectionContainsFile();
            containsDir = activePanel->SelectionContainsDirectory();

            int dummyIndex;
            existPrevSel = activePanel->SelectFindNext(caret, FALSE, TRUE, dummyIndex);
            existNextSel = activePanel->SelectFindNext(caret, TRUE, TRUE, dummyIndex);

            if (onDisk && (file || subDir))
            {
                if (caret < activePanel->Dirs->Count)
                    linkOnDisk = (activePanel->Dirs->At(caret).Attr & FILE_ATTRIBUTE_REPARSE_POINT) != 0;
                else
                    linkOnDisk = (activePanel->Files->At(caret - activePanel->Dirs->Count).Attr & FILE_ATTRIBUTE_REPARSE_POINT) != 0;
            }
        }

        if (IdleCheckClipboard)
        {
            IdleCheckClipboard = FALSE; // clear the control variable
            BOOL clipBusy = FALSE;      // feature 375: another program keeps the clipboard open
            pasteFiles = activePanel->ClipboardPaste(FALSE, TRUE);
            pastePath = activePanel->IsTextOnClipboard(TRUE /* no wait */, &clipBusy);
            pasteLinks = activePanel->ClipboardPasteLinks(TRUE);
            pasteSimpleFiles = activePanel->ClipboardPasteToArcOrFS(TRUE, &pasteDefEffect);

            // feature 375: a busy clipboard is looked at again later (a bounded series) instead of
            // waiting for it here - the wait blocked every activation ~150 ms
            UINT nextLook = SalClipCheckNextLook(clipBusy, IdleClipCheckIsRetry, &IdleClipCheckRetries);
            IdleClipCheckIsRetry = FALSE;
            IdleClipCheckLastBusy = clipBusy; // a menu looks again before it shows the paste commands
            if (nextLook != 0)
                IdleClipCheckRetryPending = SetTimer(obj->HWindow, IDT_CLIPCHECKRETRY, nextLook, NULL) != 0;
            else
            {
                if (IdleClipCheckRetryPending)
                {
                    KillTimer(obj->HWindow, IDT_CLIPCHECKRETRY);
                    IdleClipCheckRetryPending = FALSE;
                }
            }
        }

        // compute the value of pasteFilesToArcOrFS
        if (pasteSimpleFiles)
        {
            if (archiveEdit)
                pasteFilesToArcOrFS = (pasteDefEffect & (DROPEFFECT_COPY | DROPEFFECT_MOVE)) != 0;
            else
            {
                if (validPluginFS)
                {
                    if ((pasteDefEffect & DROPEFFECT_COPY) &&
                            activePanel->GetPluginFS()->IsServiceSupported(FS_SERVICE_COPYFROMDISKTOFS) ||
                        (pasteDefEffect & DROPEFFECT_MOVE) &&
                            activePanel->GetPluginFS()->IsServiceSupported(FS_SERVICE_MOVEFROMDISKTOFS))
                    {
                        pasteFilesToArcOrFS = TRUE;
                    }
                }
            }
        }
    }

    // transfer results to global variables
    // if any of them changes, obj->IdleStatesChanged variable will be set
    obj->CheckAndSet(&EnablerUpDir, upDir);
    obj->CheckAndSet(&EnablerRootDir, rootDir);
    obj->CheckAndSet(&EnablerForward, hasForward);
    obj->CheckAndSet(&EnablerBackward, hasBackward);
    obj->CheckAndSet(&EnablerFiles, files);
    obj->CheckAndSet(&EnablerFileOnDisk, file && onDisk);
    obj->CheckAndSet(&EnablerFileOrDirLinkOnDisk, (file || linkOnDisk) && onDisk);
    obj->CheckAndSet(&EnablerFileOnDiskOrArchive, file && (onDisk || archive));
    obj->CheckAndSet(&EnablerFilesOnDisk, onDisk && files);
    obj->CheckAndSet(&EnablerFilesOnDiskOrArchive, (onDisk || archive) && files);
    obj->CheckAndSet(&EnablerOccupiedSpace, (onDisk || archive && (activePanel->ValidFileData & VALID_DATA_SIZE)) && files);
    obj->CheckAndSet(&EnablerFilesOnDiskCompress, onDisk && compress && files);
    obj->CheckAndSet(&EnablerFilesOnDiskEncrypt, onDisk && encrypt && files);
    obj->CheckAndSet(&EnablerFileDir, (file || subDir));
    obj->CheckAndSet(&EnablerFileDirANDSelected, (file || subDir) && selCount > 0);
    obj->CheckAndSet(&EnablerOnDisk, onDisk);
    obj->CheckAndSet(&EnablerCalcDirSizes, (onDisk || archive && (activePanel->ValidFileData & VALID_DATA_SIZE)));
    obj->CheckAndSet(&EnablerPasteFiles, pasteFiles);                   // store clipboard state for the next call to RefreshCommandStates()
    obj->CheckAndSet(&EnablerPastePath, pastePath);                     // store clipboard state for the next call to RefreshCommandStates()
    obj->CheckAndSet(&EnablerPasteLinks, pasteLinks);                   // store clipboard state for the next call to RefreshCommandStates()
    obj->CheckAndSet(&EnablerPasteSimpleFiles, pasteSimpleFiles);       // store clipboard state for the next call to RefreshCommandStates()
    obj->CheckAndSet(&EnablerPasteDefEffect, pasteDefEffect);           // store clipboard state for the next call to RefreshCommandStates()
    obj->CheckAndSet(&EnablerPasteFilesToArcOrFS, pasteFilesToArcOrFS); // store state distinguishing "Paste" and "Paste (Change Directory)"
    obj->CheckAndSet(&EnablerPaste, (onDisk && pasteFiles || pasteFilesToArcOrFS || pastePath));
    obj->CheckAndSet(&EnablerPasteLinksOnDisk, onDisk && pasteLinks);
    obj->CheckAndSet(&EnablerSelected, selCount > 0);
    obj->CheckAndSet(&EnablerUnselected, unselCount > 0);
    obj->CheckAndSet(&EnablerHiddenNames, activePanel->HiddenNames.GetCount() > 0);
    obj->CheckAndSet(&EnablerSelectionStored, activePanel->OldSelection.GetCount() > 0);
    obj->CheckAndSet(&EnablerGlobalSelStored, (GlobalSelection.GetCount() > 0 || pastePath));
    obj->CheckAndSet(&EnablerSelGotoPrev, existPrevSel);
    obj->CheckAndSet(&EnablerSelGotoNext, existNextSel);
    obj->CheckAndSet(&EnablerLeftUpDir, leftUpDir);
    obj->CheckAndSet(&EnablerRightUpDir, rightUpDir);
    obj->CheckAndSet(&EnablerLeftRootDir, leftRootDir);
    obj->CheckAndSet(&EnablerRightRootDir, rightRootDir);
    obj->CheckAndSet(&EnablerLeftForward, leftHasForward);
    obj->CheckAndSet(&EnablerRightForward, rightHasForward);
    obj->CheckAndSet(&EnablerLeftBackward, leftHasBackward);
    obj->CheckAndSet(&EnablerRightBackward, rightHasBackward);
    obj->CheckAndSet(&EnablerFileHistory, obj->FileHistory->HasItem());
    obj->CheckAndSet(&EnablerDirHistory, dirHistory);
    obj->CheckAndSet(&EnablerCustomizeLeftView, customizeLeftView);
    obj->CheckAndSet(&EnablerCustomizeRightView, customizeRightView);
    obj->CheckAndSet(&EnablerDriveInfo, (onDisk || archive ||
                                         validPluginFS && activePanel->GetPluginFS()->IsServiceSupported(FS_SERVICE_SHOWINFO)));
    obj->CheckAndSet(&EnablerQuickRename, (file || subDir) &&
                                              (onDisk ||
                                               validPluginFS && activePanel->GetPluginFS()->IsServiceSupported(FS_SERVICE_QUICKRENAME)));
    obj->CheckAndSet(&EnablerCreateDir, (onDisk ||
                                         validPluginFS && activePanel->GetPluginFS()->IsServiceSupported(FS_SERVICE_CREATEDIR)));
    obj->CheckAndSet(&EnablerViewFile, file &&
                                           (onDisk || archive ||
                                            validPluginFS && activePanel->GetPluginFS()->IsServiceSupported(FS_SERVICE_VIEWFILE)));
    obj->CheckAndSet(&EnablerFilesDelete, files &&
                                              (onDisk || archiveEdit ||
                                               validPluginFS && activePanel->GetPluginFS()->IsServiceSupported(FS_SERVICE_DELETE)));
    obj->CheckAndSet(&EnablerFilesCopy, files &&
                                            (onDisk || archive ||
                                             validPluginFS && activePanel->GetPluginFS()->IsServiceSupported(FS_SERVICE_COPYFROMFS)));
    obj->CheckAndSet(&EnablerFilesMove, files &&
                                            (onDisk ||
                                             validPluginFS && activePanel->GetPluginFS()->IsServiceSupported(FS_SERVICE_MOVEFROMFS)));
    obj->CheckAndSet(&EnablerChangeAttrs, files &&
                                              (onDisk ||
                                               validPluginFS && activePanel->GetPluginFS()->IsServiceSupported(FS_SERVICE_CHANGEATTRS)));
    obj->CheckAndSet(&EnablerShowProperties, files &&
                                                 (onDisk ||
                                                  validPluginFS && activePanel->GetPluginFS()->IsServiceSupported(FS_SERVICE_SHOWPROPERTIES)));
    obj->CheckAndSet(&EnablerItemsContextMenu, files &&
                                                   (onDisk ||
                                                    validPluginFS && activePanel->GetPluginFS()->IsServiceSupported(FS_SERVICE_CONTEXTMENU)));
    obj->CheckAndSet(&EnablerOpenActiveFolder, (onDisk ||
                                                validPluginFS && activePanel->GetPluginFS()->IsServiceSupported(FS_SERVICE_OPENACTIVEFOLDER)));
    obj->CheckAndSet(&EnablerPermissions, onDisk && files && acls &&
                                              ((containsFile && !containsDir) || (!containsFile && containsDir)));
    // feature 454 (FR-036): Compare Directories marks items of one listing per panel - not in a tree
    obj->CheckAndSet(&EnablerCompareDirs, obj->LeftPanel != NULL && obj->RightPanel != NULL &&
                                              !obj->LeftPanel->IsTreeActive() && !obj->RightPanel->IsTreeActive());

    if (obj->IdleStatesChanged || IdleForceRefresh)
    {
        // if any variables changed or the cache was cleared
        // via IdleForceRefresh, let visible toolbars fetch new data
        if (obj->TopToolBar != NULL && obj->TopToolBar->HWindow != NULL)
            obj->TopToolBar->UpdateItemsState();
        if (obj->MiddleToolBar != NULL && obj->MiddleToolBar->HWindow != NULL)
            obj->MiddleToolBar->UpdateItemsState();
        if (obj->LeftPanel->DirectoryLine->ToolBar != NULL &&
            obj->LeftPanel->DirectoryLine->ToolBar->HWindow != NULL)
            obj->LeftPanel->DirectoryLine->ToolBar->UpdateItemsState();
        if (obj->RightPanel->DirectoryLine->ToolBar != NULL &&
            obj->RightPanel->DirectoryLine->ToolBar->HWindow != NULL)
            obj->RightPanel->DirectoryLine->ToolBar->UpdateItemsState();
        if (obj->BottomToolBar != NULL && obj->BottomToolBar->HWindow != NULL)
            obj->BottomToolBar->UpdateItemsState();
        if (obj->UMToolBar != NULL && obj->UMToolBar->HWindow != NULL)
            obj->UMToolBar->UpdateItemsState();
    }

    CToolBar* topToolbar = obj->TopToolBar;
    CToolBar* midToolbar = obj->MiddleToolBar;
    if (viewMode != CheckerViewMode || IdleForceRefresh)
    {
        CheckerViewMode = viewMode;
        if (topToolbar != NULL && topToolbar->HWindow != NULL)
        {
            topToolbar->CheckItem(CM_ACTIVEMODE_2, FALSE, CheckerViewMode == 1);
            topToolbar->CheckItem(CM_ACTIVEMODE_3, FALSE, CheckerViewMode == 2);
        }
        if (midToolbar != NULL && midToolbar->HWindow != NULL)
        {
            midToolbar->CheckItem(CM_ACTIVEMODE_2, FALSE, CheckerViewMode == 1);
            midToolbar->CheckItem(CM_ACTIVEMODE_3, FALSE, CheckerViewMode == 2);
        }
    }
    if (sortType != CheckerSortType || IdleForceRefresh)
    {
        CheckerSortType = sortType;
        if (topToolbar != NULL && topToolbar->HWindow != NULL)
        {
            topToolbar->CheckItem(CM_ACTIVENAME, FALSE, CheckerSortType == stName);
            topToolbar->CheckItem(CM_ACTIVEEXT, FALSE, CheckerSortType == stExtension);
            topToolbar->CheckItem(CM_ACTIVETIME, FALSE, CheckerSortType == stTime);
            topToolbar->CheckItem(CM_ACTIVESIZE, FALSE, CheckerSortType == stSize);
        }
        if (midToolbar != NULL && midToolbar->HWindow != NULL)
        {
            midToolbar->CheckItem(CM_ACTIVENAME, FALSE, CheckerSortType == stName);
            midToolbar->CheckItem(CM_ACTIVEEXT, FALSE, CheckerSortType == stExtension);
            midToolbar->CheckItem(CM_ACTIVETIME, FALSE, CheckerSortType == stTime);
            midToolbar->CheckItem(CM_ACTIVESIZE, FALSE, CheckerSortType == stSize);
        }
    }
    if (smartMode != CheckerSmartMode || IdleForceRefresh)
    {
        CheckerSmartMode = smartMode;
        if (topToolbar != NULL && topToolbar->HWindow != NULL)
        {
            topToolbar->CheckItem(CM_ACTIVE_SMARTMODE, FALSE, CheckerSmartMode == TRUE);
        }
        if (midToolbar != NULL && midToolbar->HWindow != NULL)
        {
            midToolbar->CheckItem(CM_ACTIVE_SMARTMODE, FALSE, CheckerSmartMode == TRUE);
        }
    }

    CToolBar* toolbar = obj->LeftPanel->DirectoryLine->ToolBar;
    if (toolbar != NULL && toolbar->HWindow != NULL)
    {
        if (leftViewMode != CheckerLeftViewMode || IdleForceRefresh)
        {
            CheckerLeftViewMode = leftViewMode;
            toolbar->CheckItem(CM_LEFTMODE_2, FALSE, CheckerLeftViewMode == 1);
            toolbar->CheckItem(CM_LEFTMODE_3, FALSE, CheckerLeftViewMode == 2);
        }

        if (leftSortType != CheckerLeftSortType || IdleForceRefresh)
        {
            CheckerLeftSortType = leftSortType;
            toolbar->CheckItem(CM_LEFTNAME, FALSE, CheckerLeftSortType == stName);
            toolbar->CheckItem(CM_LEFTEXT, FALSE, CheckerLeftSortType == stExtension);
            toolbar->CheckItem(CM_LEFTTIME, FALSE, CheckerLeftSortType == stTime);
            toolbar->CheckItem(CM_LEFTSIZE, FALSE, CheckerLeftSortType == stSize);
        }

        if (leftSmartMode != CheckerLeftSmartMode || IdleForceRefresh)
        {
            CheckerLeftSmartMode = leftSmartMode;
            toolbar->CheckItem(CM_LEFT_SMARTMODE, FALSE, CheckerLeftSmartMode == TRUE);
        }
    }

    toolbar = obj->RightPanel->DirectoryLine->ToolBar;
    if (toolbar != NULL && toolbar->HWindow != NULL)
    {
        if (rightViewMode != CheckerRightViewMode || IdleForceRefresh)
        {
            CheckerRightViewMode = rightViewMode;
            toolbar->CheckItem(CM_RIGHTMODE_2, FALSE, CheckerRightViewMode == 1);
            toolbar->CheckItem(CM_RIGHTMODE_3, FALSE, CheckerRightViewMode == 2);
        }

        if (rightSortType != CheckerRightSortType || IdleForceRefresh)
        {
            CheckerRightSortType = rightSortType;
            toolbar->CheckItem(CM_RIGHTNAME, FALSE, CheckerRightSortType == stName);
            toolbar->CheckItem(CM_RIGHTEXT, FALSE, CheckerRightSortType == stExtension);
            toolbar->CheckItem(CM_RIGHTTIME, FALSE, CheckerRightSortType == stTime);
            toolbar->CheckItem(CM_RIGHTSIZE, FALSE, CheckerRightSortType == stSize);
        }

        if (rightSmartMode != CheckerRightSmartMode || IdleForceRefresh)
        {
            CheckerRightSmartMode = rightSmartMode;
            toolbar->CheckItem(CM_RIGHT_SMARTMODE, FALSE, CheckerRightSmartMode == TRUE);
        }
    }
    obj->IdleStatesChanged = FALSE;
    IdleForceRefresh = FALSE;
}

BOOL RequestIdleClipCheckIfBusy()
{
    // feature 375: the idle check does not wait for a busy clipboard; a menu showing the paste
    // commands looks again (one try, ~1 ms) while the last result was "busy" - also after the
    // series of later looks has ended
    if (!IdleClipCheckLastBusy)
        return FALSE;
    IdleRefreshStates = TRUE;
    IdleCheckClipboard = TRUE;
    return TRUE;
}

void CMainWindow::RefreshCommandStates()
{
    CMainWindow_RefreshCommandStates(this); // this hack exists because we can't obtain the object's method address (as a plain function we can)
}

void CMainWindow::OnEnterIdle()
{
    CALL_STACK_MESSAGE3("CMainWindow::OnEnterIdle(R:%d, C:%d)", IdleRefreshStates, IdleCheckClipboard);

    if (DisableIdleProcessing)
        return;

    // the main window is surely fully started now, otherwise idle wouldn't occur
    FirstActivateApp = FALSE;

    // check if someone requested a state update
    if (IdleRefreshStates)
        RefreshCommandStates();

    // update plugin bar and drives bar if needed
    if (!SalamanderBusy && PluginsStatesChanged)
    {
        if (PluginsBar != NULL && PluginsBar->HWindow != NULL)
            PluginsBar->CreatePluginButtons();

        CDriveBar* copyDrivesListFrom = NULL;
        if (DriveBar != NULL && DriveBar->HWindow != NULL)
        {
            DriveBar->RebuildDrives(DriveBar); // no need for slow drive enumeration
            copyDrivesListFrom = DriveBar;
        }
        if (DriveBar2 != NULL && DriveBar2->HWindow != NULL)
            DriveBar2->RebuildDrives(copyDrivesListFrom);

        PluginsStatesChanged = FALSE;
    }

    if (!SalamanderBusy && UMIconsReloadPending && ReloadUserMenuIcons())
    {
        UMIconsReloadPending = FALSE;
        if (UMToolBar != NULL && UMToolBar->HWindow != NULL)
            UMToolBar->CreateButtons();
    }

    // make sure the bottom toolbar reflects the current state (if it doesn't already)
    UpdateBottomToolBar();

    // feature 565: no command runs, so a change of the path is over also in a place without any item
    if (!SalamanderBusy)
    {
        if (LeftPanel != NULL)
            LeftPanel->TreeGoneNoteSettle();
        if (RightPanel != NULL)
            RightPanel->TreeGoneNoteSettle();
    }

    // if panels scrolled or resized, store the new array of visible items
    if (LeftPanel != NULL)
        LeftPanel->RefreshVisibleItemsArray();
    if (RightPanel != NULL)
        RightPanel->RefreshVisibleItemsArray();
}

BOOL CMainWindow::ReloadUserMenuIcons()
{
    if (!UserMenuIconBkgndReader.EnterCSIfUMIconsNotInUse())
        return FALSE;
    CUserMenuIconDataArr* bkgndReaderData = new CUserMenuIconDataArr();
    for (int i = 0; i < UserMenuItems->Count; i++)
        UserMenuItems->At(i)->GetIconHandle(bkgndReaderData, FALSE);
    UserMenuIconBkgndReader.LeaveCSUMIconsNotInUse();
    UserMenuIconBkgndReader.StartBkgndReadingIcons(bkgndReaderData); // NOTE: releases 'bkgndReaderData'
    return TRUE;
}

void CMainWindow::OnColorsChanged(BOOL reloadUMIcons)
{
    // screen colors or color depth changed; new imagelists have been created
    // for the toolbars and must be attached to the controls that use them

    // top toolbar
    if (TopToolBar != NULL)
    {
        TopToolBar->SetImageList(HGrayToolBarImageList);
        TopToolBar->SetHotImageList(HHotToolBarImageList);
        TopToolBar->OnColorsChanged();
    }

    // middle toolbar
    if (MiddleToolBar != NULL)
    {
        MiddleToolBar->SetImageList(HGrayToolBarImageList);
        MiddleToolBar->SetHotImageList(HHotToolBarImageList);
        MiddleToolBar->OnColorsChanged();
    }

    // plugin bar
    if (PluginsBar != NULL)
    {
        PluginsBar->OnColorsChanged();
        // feature 417: its image lists come from CPlugins::CreateIconsList, which draws the active set's
        // plug-in icons (and the hand-made dark variants) - rebuilt for the new set or theme on the next idle
        // through the guarded path of OnEnterIdle (not while Salamander is busy, e.g. with a drop-down open;
        // review 2)
        PluginsStatesChanged = TRUE;
    }

    // user menu toolbar
    if (UMToolBar != NULL)
    {
        UMToolBar->OnColorsChanged(); // new CacheBitmap
        if (reloadUMIcons)
        {
            // The user menu may be open in Find (or the configuration, which works with a copy): its items hold
            // these icons. Feature 536: they are then replaced when the program is idle (OnEnterIdle); till
            // then the old ones are drawn in the new size.
            UMIconsReloadPending = !ReloadUserMenuIcons();
            if (UMIconsReloadPending)
            {
                for (int i = 0; i < UserMenuItems->Count; i++)
                {
                    if (UserMenuItems->At(i)->Type == umitSubmenuBegin)
                        UserMenuItems->At(i)->UMIcon = HGroupIcon; // the shared icon was made again
                }
            }
        }
        UMToolBar->CreateButtons(); // group icon handle changed
    }

    // hot path bar
    if (HPToolBar != NULL)
    {
        HPToolBar->OnColorsChanged(); // new CacheBitmap
        HPToolBar->CreateButtons();   // HFavoritIcon handle has changed
    }

    // drive bars
    CDriveBar* copyDrivesListFrom = NULL;
    if (DriveBar != NULL)
    {
        DriveBar->OnColorsChanged(); // new CacheBitmap
        DriveBar->RebuildDrives();   // load new icons
        copyDrivesListFrom = DriveBar;
    }
    if (DriveBar2 != NULL)
    {
        DriveBar2->OnColorsChanged();                 // new CacheBitmap
        DriveBar2->RebuildDrives(copyDrivesListFrom); // load new icons
    }

    // bottom toolbar
    if (BottomToolBar != NULL)
    {
        BottomToolBar->SetImageList(HBottomTBImageList);
        BottomToolBar->SetHotImageList(HHotBottomTBImageList);
        BottomToolBar->OnColorsChanged();
    }

    // main menu
    MainMenu.SetImageList(HGrayToolBarImageList, TRUE);
    MainMenu.SetHotImageList(HHotToolBarImageList, TRUE);

    // archive menu
    ArchiveMenu.SetImageList(HGrayToolBarImageList, TRUE);
    ArchiveMenu.SetHotImageList(HHotToolBarImageList, TRUE);
    ArchivePanelMenu.SetImageList(HGrayToolBarImageList, TRUE);
    ArchivePanelMenu.SetHotImageList(HHotToolBarImageList, TRUE);

    // left/right panel
    if (LeftPanel != NULL)
    {
        LeftPanel->OnColorsChanged();
    }

    if (RightPanel != NULL)
    {
        RightPanel->OnColorsChanged();
    }

    // feature 028: theme the whole child tree (dark scrollbars of panels and
    // edit-list windows, combo boxes of the command line, ...) and swap the
    // universal window-class background so container gaps do not stay light;
    // both calls are strict no-ops while the Default theme has been active
    // since startup
    if (LeftPanel != NULL && LeftPanel->HWindow != NULL)
        ThemeUpdateWindowClassBackground(LeftPanel->HWindow, COLOR_WINDOW);
    // classic rebar border + band separators: the same in both themes, coloured by the theme (feature 418)
    ThemeUpdateRebarStyle(HTopRebar);
    if (HWindow != NULL)
        ThemeApplyToDialog(HWindow);
}

void CMainWindow::StartAnimate()
{
    //AnimateBar->Start();
}

void CMainWindow::StopAnimate()
{
    //AnimateBar->Stop();
}

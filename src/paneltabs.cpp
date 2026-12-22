// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

#include "precomp.h"

#include <memory>

#include "cfgdlg.h"
#include "menu.h"
#include "mainwnd.h"
#include "stswnd.h"
#include "plugins.h"
#include "fileswnd.h"
#include "filesbox.h"
#include "tabwnd.h"

//
// ****************************************************************************
// CPanelTab
//

CPanelTab::CPanelTab()
{
    SalTabRecordInit(this);
    PathHistory = new CPathHistory();
    ResetSession();
    Visited = TRUE;
    ClosedIndex = -1;
    IconKind = SAL_TAB_KIND_UNKNOWN;
    IconDriveType = 0;
    IconPluginIndex = -1;
    TreeState = NULL;
}

// feature 525: a tab record (196 KB) never lies on the stack: a copy of 'src', or a fresh record
// (NULL); NULL on low memory
static std::unique_ptr<CSalTabRecord> NewTabRecord(const CSalTabRecord* src)
{
    std::unique_ptr<CSalTabRecord> rec(new CSalTabRecord);
    if (rec == NULL)
        TRACE_E(LOW_MEMORY);
    else if (src != NULL)
        *rec = *src;
    else
        SalTabRecordInit(rec.get());
    return rec;
}

CPanelTab::CPanelTab(const CSalTabRecord& rec)
{
    *(CSalTabRecord*)this = rec;
    PathHistory = new CPathHistory();
    ResetSession();
    Visited = TRUE;
    ClosedIndex = -1;
    IconKind = SAL_TAB_KIND_UNKNOWN;
    IconDriveType = 0;
    IconPluginIndex = -1;
    TreeState = NULL;
}

CPanelTab::~CPanelTab()
{
    if (PathHistory != NULL)
        delete PathHistory;
    free(TreeState);
}

void CPanelTab::ResetSession()
{
    FocusName[0] = 0;
    TopIndex = -1;
    XOffset = 0;
    Selection.Clear();
    TopIndexMem.Clear();
    UserWorkedOnThisPath = FALSE;
}

//
// ****************************************************************************
// CPanelTabs
//

CPanelTabs::CPanelTabs() : Tabs(4, 4), Closed(SAL_TABS_CLOSED_MAX + 1, 4)
{
    ActiveIndex = 0;
    ContextTabIndex = -1;
    SwitchInProgress = FALSE;
}

CPanelTabs::~CPanelTabs()
{
}

CPanelTab* CPanelTabs::Add(const CSalTabRecord& rec, int afterIndex)
{
    CPanelTab* tab = new CPanelTab(rec);
    if (tab == NULL || tab->PathHistory == NULL)
    {
        TRACE_E(LOW_MEMORY);
        if (tab != NULL)
            delete tab;
        return NULL;
    }
    int index = (afterIndex < 0 || afterIndex >= Tabs.Count) ? Tabs.Count : afterIndex + 1;
    Tabs.Insert(index, tab);
    if (!Tabs.IsGood())
    {
        Tabs.ResetState();
        delete tab;
        return NULL;
    }
    if (index <= ActiveIndex && Tabs.Count > 1)
        ActiveIndex++;
    return tab;
}

void CPanelTabs::Remove(int index)
{
    if (index < 0 || index >= Tabs.Count)
        return;
    int newActive = SalTabsIndexAfterClose(Tabs.Count, index, ActiveIndex);
    Tabs.Delete(index); // deletes the tab (dtDelete) and its history
    if (!Tabs.IsGood())
        Tabs.ResetState();
    ActiveIndex = newActive;
    if (ActiveIndex >= Tabs.Count)
        ActiveIndex = Tabs.Count - 1;
    if (ActiveIndex < 0)
        ActiveIndex = 0;
    ContextTabIndex = -1;
}

void CPanelTabs::Move(int from, int to)
{
    if (from < 0 || from >= Tabs.Count || to < 0 || to >= Tabs.Count || from == to)
        return;
    CPanelTab* tab = Tabs[from];
    Tabs.Detach(from);
    Tabs.Insert(to, tab);
    if (!Tabs.IsGood())
        Tabs.ResetState();
    SalTabsMove(Tabs.Count, from, to, &ActiveIndex);
}

void CPanelTabs::RemoveToClosed(int index)
{
    if (index < 0 || index >= Tabs.Count)
        return;
    CPanelTab* tab = Tabs[index];
    int newActive = SalTabsIndexAfterClose(Tabs.Count, index, ActiveIndex);
    Tabs.Detach(index); // the tab and its history live on in Closed
    if (!Tabs.IsGood())
        Tabs.ResetState();
    ActiveIndex = newActive;
    if (ActiveIndex >= Tabs.Count)
        ActiveIndex = Tabs.Count - 1;
    if (ActiveIndex < 0)
        ActiveIndex = 0;
    ContextTabIndex = -1;

    tab->ClosedIndex = index;
    Closed.Add(tab);
    if (!Closed.IsGood())
    {
        Closed.ResetState();
        delete tab; // out of memory: forgotten, as every closed tab was before feature 312
        return;
    }
    while (Closed.Count > SAL_TABS_CLOSED_MAX)
        Closed.Delete(0); // the oldest
    if (!Closed.IsGood())
        Closed.ResetState();
}

BOOL CPanelTabs::InsertTab(CPanelTab* tab, int index)
{
    if (tab == NULL)
        return FALSE;
    if (index < 0 || index > Tabs.Count)
        index = Tabs.Count;
    Tabs.Insert(index, tab);
    if (!Tabs.IsGood())
    {
        Tabs.ResetState();
        return FALSE;
    }
    if (index <= ActiveIndex && Tabs.Count > 1)
        ActiveIndex++;
    tab->ClosedIndex = -1;
    return TRUE;
}

void CPanelTabs::ClearClosed()
{
    Closed.DestroyMembers();
    if (!Closed.IsGood())
        Closed.ResetState();
}

//
// ****************************************************************************
// CFilesWindow - tab operations
//

int CFilesWindow::GetTabStripHeight()
{
    if (TabStrip != NULL && TabStrip->HWindow != NULL)
        return TabStrip->GetNeededHeight();
    return 0;
}

void CFilesWindow::UpdateTabStrip()
{
    if (TabStrip != NULL && TabStrip->HWindow != NULL)
        TabStrip->InvalidateAndUpdate(FALSE);
}

void CFilesWindow::ToggleTabStrip()
{
    CALL_STACK_MESSAGE1("CFilesWindow::ToggleTabStrip()");
    if (HWindow == NULL || TabStrip == NULL)
    {
        TRACE_E("CFilesWindow::ToggleTabStrip(): no window");
        return;
    }
    if (TabStrip->HWindow != NULL) // turn off
    {
        DestroyWindow(TabStrip->HWindow);
    }
    else // turn on: created hidden, shown after the panel has laid it out
    {
        if (!TabStrip->Create(CWINDOW_CLASSNAME2,
                              "",
                              WS_CHILD | WS_CLIPSIBLINGS,
                              0, 0, 0, 0,
                              HWindow,
                              (HMENU)IDC_TABSTRIP,
                              HInstance,
                              TabStrip))
            TRACE_E("Unable to create the tab strip.");
    }
    InvalidateRect(HWindow, NULL, TRUE);
    RECT r;
    GetClientRect(HWindow, &r);
    SendMessage(HWindow, WM_SIZE, SIZE_RESTORED,
                MAKELONG(r.right - r.left, r.bottom - r.top));
    if (TabStrip->HWindow != NULL)
        ShowWindow(TabStrip->HWindow, SW_SHOW);
    // the middle toolbar and the popup anchors depend on the chrome height
    if (MainWindow != NULL && MainWindow->HWindow != NULL)
        MainWindow->LayoutWindows();
}

void CFilesWindow::CaptureActiveTab()
{
    CALL_STACK_MESSAGE1("CFilesWindow::CaptureActiveTab()");
    CPanelTab* tab = Tabs.Active();
    if (tab == NULL)
        return;

    GetGeneralPath(tab->Location, SAL_TAB_LOCATION_MAX, TRUE);
    tab->ViewTemplateIndex = GetViewTemplateIndex();
    tab->SortType = SortType;
    tab->ReverseSort = ReverseSort;
    lstrcpyn(tab->FilterMasks, Filter.GetMasksString(), SAL_TAB_FILTER_MAX);
    tab->FilterEnabled = FilterEnabled;

    tab->FocusName[0] = 0;
    tab->TopIndex = -1;
    tab->XOffset = 0;
    tab->Selection.Clear();
    // feature 244: while a quick search filters the panel, the selection is taken from the full listing
    // (it includes the items the search hides); the top index of the filtered view means nothing
    CFilesArray* selDirs = Dirs;
    CFilesArray* selFiles = Files;
    if (QFActive)
    {
        QFWriteBackNow();
        selDirs = QFFullDirs;
        selFiles = QFFullFiles;
    }
    if (ListBox != NULL && ListBox->HWindow != NULL && Files != NULL && Dirs != NULL)
    {
        int total = Files->Count + Dirs->Count;
        int index = GetCaretIndex();
        if (index >= 0 && index < total)
        {
            CFileData* f = (index < Dirs->Count) ? &Dirs->At(index) : &Files->At(index - Dirs->Count);
            if (f->NameLen < SAL_FIND_NAME_U8) // feature 454: a tree row's relative name may be longer - never cut
                lstrcpyn(tab->FocusName, f->Name, SAL_FIND_NAME_U8);
        }
        tab->TopIndex = QFActive ? -1 : ListBox->GetTopIndex();
        if (GetViewMode() == vmDetailed)
            tab->XOffset = ListBox->GetXOffset();
        int selTotal = selFiles->Count + selDirs->Count;
        BOOL anySelected = GetSelCount() > 0;
        for (int i = 0; !anySelected && QFActive && i < selTotal; i++) // a hidden item may be the only one
            anySelected = (i < selDirs->Count ? selDirs->At(i) : selFiles->At(i - selDirs->Count)).Selected;
        if (anySelected)
        {
            // feature 454 (review 12): a tree's rows keep the listings' spelling, and a folder below
            // the root may hold twins of another case (D and d) - its names are matched exactly
            tab->Selection.SetCaseSensitive(IsCaseSensitive() || IsTreeActive());
            int i;
            for (i = 0; i < selTotal; i++)
            {
                BOOL isDir = i < selDirs->Count;
                CFileData* f = isDir ? &selDirs->At(i) : &selFiles->At(i - selDirs->Count);
                if (f->Selected && !tab->Selection.Add(isDir, f->Name))
                    break; // low memory
            }
            tab->Selection.Sort();
        }
    }
    tab->TopIndexMem = TopIndexMem;
    tab->UserWorkedOnThisPath = UserWorkedOnThisPath;
    free(tab->TreeState); // feature 454: the tab's tree roots (expansion and focus of each)
    tab->TreeState = TreeSerializeMemory(FALSE); // in memory: no cap (review 7)
    ResolveTabIconKind(tab, TRUE); // feature 404: the panel still shows it - an archive or plug-in FS keeps its icon
    if (tab->PathHistory != PathHistory)
        TRACE_E("CFilesWindow::CaptureActiveTab(): the panel history is not the active tab's");
    tab->Visited = TRUE;
}

BOOL CFilesWindow::SwitchToTab(int target)
{
    CALL_STACK_MESSAGE2("CFilesWindow::SwitchToTab(%d)", target);
    if (!Configuration.PanelTabs)
        return FALSE;
    if (target < 0 || target >= Tabs.Count() || target == Tabs.ActiveIndex)
        return FALSE;
    if (Tabs.SwitchInProgress || FilesActionInProgress ||
        (MainWindow != NULL && MainWindow->HasLockedUI()))
        return FALSE;
    if (PathHistory != NULL && PathHistory->IsLocked()) // a Back/Forward navigation is running
        return FALSE;
    CPanelTab* cur = Tabs.Active();
    CPanelTab* tab = Tabs.At(target);
    if (cur == NULL || tab == NULL || tab->Location[0] == 0 || tab->PathHistory == NULL)
        return FALSE;

    Tabs.SwitchInProgress = TRUE;
    CancelUI();               // quick search / quick rename, as any path change does
    QFEndAtPathChange();      // feature 244: the tab keeps the full listing's selection and cursor
    RefreshPathHistoryData(); // the leaving cursor into the leaving tab's history
    CaptureActiveTab();

    // what a refused leave has to put back
    CSortType oldSort = SortType;
    BOOL oldReverse = ReverseSort;
    CMaskGroup oldFilter;
    oldFilter = Filter;
    BOOL oldFilterEnabled = FilterEnabled;
    int oldView = GetViewTemplateIndex();
    CPathHistory* oldHistory = PathHistory;

    // pre-set what the new listing must be read with (nothing visible changes yet)
    SortType = (CSortType)tab->SortType;
    ReverseSort = tab->ReverseSort;
    Filter.SetMasksString(tab->FilterMasks[0] != 0 ? tab->FilterMasks : "*.*");
    int errPos;
    if (!Filter.PrepareMasks(errPos))
    {
        Filter.SetMasksString("*.*");
        Filter.PrepareMasks(errPos);
    }
    FilterEnabled = tab->FilterEnabled;
    BOOL viewChanged = FALSE;
    if (tab->ViewTemplateIndex != oldView && IsViewTemplateValid(tab->ViewTemplateIndex))
    {
        SelectViewTemplate(tab->ViewTemplateIndex, FALSE, FALSE, VALID_DATA_ALL, FALSE, TRUE);
        viewChanged = TRUE;
    }
    // the new location is appended to the target tab's history by DirectoryLineSetText,
    // which also refreshes the *active* record's location - so the target is active from here
    PathHistory = tab->PathHistory;
    int oldActive = Tabs.ActiveIndex;
    Tabs.ActiveIndex = target;

    // as the Change Directory dialog does: the leave prompts (archive update, plugin
    // questions) pump messages, and no snooper or plugin refresh may re-enter the
    // panel while its tab bookkeeping is half switched
    BeginStopRefresh();
    TreeLoadMemory(tab->TreeState); // feature 454: the target tab's tree roots
    int failReason = CHPPFR_SUCCESS;
    BOOL refusedTooLong = FALSE;
    BOOL ok = ChangeDir(tab->Location, tab->TopIndex, tab->FocusName[0] != 0 ? tab->FocusName : NULL,
                        3 /*change-dir*/, &failReason, TRUE /*external -> internal FS path*/, FALSE, &refusedTooLong);
    EndStopRefresh();
    if (!ok && (failReason == CHPPFR_CANNOTCLOSEPATH || refusedTooLong))
    {
        // the plugin refused or the user cancelled: the panel is intact, put the rest back
        // (feature 097: also when the location was refused as too long for its archive handler)
        Tabs.ActiveIndex = oldActive;
        SortType = oldSort;
        ReverseSort = oldReverse;
        Filter = oldFilter;
        Filter.PrepareMasks(errPos);
        FilterEnabled = oldFilterEnabled;
        PathHistory = oldHistory;
        if (viewChanged)
            SelectViewTemplate(oldView, FALSE, FALSE, VALID_DATA_ALL, TRUE, TRUE);
        TreeLoadMemory(cur->TreeState); // feature 454: the refresh below restores the tree's expansion
        UpdateFilterSymbol();
        DirectoryLineSetText();
        HANDLES(EnterCriticalSection(&TimeCounterSection)); // review 4: the snooper counts too
        int t1 = MyTimeCounter++;                           // icons may have gone "temporarily simple"
        HANDLES(LeaveCriticalSection(&TimeCounterSection));
        PostMessage(HWindow, WM_USER_REFRESH_DIR, 0, t1);
        Tabs.SwitchInProgress = FALSE;
        UpdateTabStrip();
        return FALSE;
    }

    // the panel shows the target (or, when the location was gone, its fallback)
    if (TreeListingUnread())
    {
        // feature 454 (review 3): the change stayed on the original path without reading it (a plug-in
        // FS that could not be opened) - the rows on screen are the old tab's; read them with the
        // loaded tab's tree state
        HANDLES(EnterCriticalSection(&TimeCounterSection));
        int t1 = MyTimeCounter++;
        HANDLES(LeaveCriticalSection(&TimeCounterSection));
        PostMessage(HWindow, WM_USER_REFRESH_DIR, 0, t1);
    }
    TopIndexMem = tab->TopIndexMem; // ChangeDir cleared the panel's ("long jump")
    // feature 454 (review 18): a tree that fell back to another path does not take the tab's stored
    // names - they are relative to the old root and could name rows of another folder
    if (tab->Selection.GetCount() > 0 && Files != NULL && Dirs != NULL && (ok || !IsTreeActive()))
    {
        int total = Files->Count + Dirs->Count;
        int i;
        if (IsTreeActive())
            TreeSelectStored(tab->Selection, FALSE); // feature 454: twins and case renames (review 13)
        else
        {
            for (i = 0; i < total; i++)
            {
                BOOL isDir = i < Dirs->Count;
                CFileData* f = isDir ? &Dirs->At(i) : &Files->At(i - Dirs->Count);
                if (tab->Selection.Contains(isDir, f->Name))
                    SetSel(TRUE, f);
            }
        }
        TreeConfineToFirstSelected(); // feature 454 (FR-032, review 11): SetSel(BOOL, CFileData*) does not
        RepaintListBox(DRAWFLAG_DIRTY_ONLY | DRAWFLAG_SKIP_VISTEST);
        PostMessage(HWindow, WM_USER_SELCHANGED, 0, 0);
    }
    if (tab->XOffset != 0 && GetViewMode() == vmDetailed && ListBox != NULL)
        RefreshListBox(tab->XOffset, ListBox->GetTopIndex(), FocusedIndex, FALSE, FALSE);
    UserWorkedOnThisPath = tab->UserWorkedOnThisPath;
    tab->Visited = TRUE;
    if (!ok) // fell back to a shorter path / the rescue path: remember where we really are
        GetGeneralPath(tab->Location, SAL_TAB_LOCATION_MAX, TRUE);
    IdleRefreshStates = TRUE; // Back/Forward enablers now read the target tab's history
    tab->IconKind = SAL_TAB_KIND_UNKNOWN; // feature 404: a paint during the switch read the text only - now the panel shows it
    Tabs.SwitchInProgress = FALSE;
    UpdateTabStrip();
    return TRUE;
}

void CFilesWindow::NewTab()
{
    CALL_STACK_MESSAGE1("CFilesWindow::NewTab()");
    if (!Configuration.PanelTabs)
        return;
    CaptureActiveTab();
    CPanelTab* cur = Tabs.Active();
    if (cur == NULL || cur->Location[0] == 0)
        return;
    int newIndex = Tabs.Count();
    if (Tabs.Add(*cur, -1) == NULL)
        return;
    if (!SwitchToTab(newIndex))
        Tabs.Remove(newIndex);
    UpdateTabStrip();
}

void CFilesWindow::DuplicateTab(int index)
{
    CALL_STACK_MESSAGE2("CFilesWindow::DuplicateTab(%d)", index);
    if (!Configuration.PanelTabs)
        return;
    if (index == Tabs.ActiveIndex)
        CaptureActiveTab();
    CPanelTab* src = Tabs.At(index);
    if (src == NULL || src->Location[0] == 0)
        return;
    CPanelTab* added = Tabs.Add(*src, index);
    if (added == NULL)
        return;
    added->TreeState = DupStr(src->TreeState); // feature 454: the copy keeps the tree roots (FR-022)
    if (!SwitchToTab(index + 1))
        Tabs.Remove(index + 1);
    UpdateTabStrip();
}

BOOL CFilesWindow::CloseTab(int index)
{
    CALL_STACK_MESSAGE2("CFilesWindow::CloseTab(%d)", index);
    if (!Configuration.PanelTabs || Tabs.Count() <= 1 || Tabs.At(index) == NULL)
        return FALSE;
    if (index == Tabs.ActiveIndex)
    {
        int neighbour = (index < Tabs.Count() - 1) ? index + 1 : index - 1;
        if (!SwitchToTab(neighbour))
            return FALSE; // leaving was refused - the tab stays
    }
    Tabs.RemoveToClosed(index); // feature 312: kept for Reopen Closed Tab
    UpdateTabStrip();
    return TRUE;
}

void CFilesWindow::CloseOtherTabs(int keepIndex)
{
    CALL_STACK_MESSAGE2("CFilesWindow::CloseOtherTabs(%d)", keepIndex);
    if (!Configuration.PanelTabs || Tabs.At(keepIndex) == NULL)
        return;
    if (keepIndex != Tabs.ActiveIndex && !SwitchToTab(keepIndex))
        return;
    int i;
    for (i = Tabs.Count() - 1; i >= 0; i--)
        if (i != Tabs.ActiveIndex)
            Tabs.RemoveToClosed(i); // feature 312: each one kept for Reopen Closed Tab
    UpdateTabStrip();
}

void CFilesWindow::CloseTabsToRight(int index)
{
    CALL_STACK_MESSAGE2("CFilesWindow::CloseTabsToRight(%d)", index);
    if (!Configuration.PanelTabs || Tabs.At(index) == NULL)
        return;
    if (Tabs.ActiveIndex > index && !SwitchToTab(index))
        return;
    int i;
    for (i = Tabs.Count() - 1; i > index; i--)
        Tabs.RemoveToClosed(i); // feature 312: each one kept for Reopen Closed Tab
    UpdateTabStrip();
}

void CFilesWindow::ReopenClosedTab()
{
    CALL_STACK_MESSAGE1("CFilesWindow::ReopenClosedTab()");
    if (!Configuration.PanelTabs || Tabs.Closed.Count == 0)
        return;
    // what SwitchToTab refuses anyway - the closed tab stays in the list
    if (Tabs.SwitchInProgress || FilesActionInProgress ||
        (MainWindow != NULL && MainWindow->HasLockedUI()) ||
        (PathHistory != NULL && PathHistory->IsLocked()))
        return;
    int last = Tabs.Closed.Count - 1;
    CPanelTab* tab = Tabs.Closed[last];
    int closedIndex = tab->ClosedIndex;
    Tabs.Closed.Detach(last);
    if (!Tabs.Closed.IsGood())
        Tabs.Closed.ResetState();
    int at = SalTabsReopenIndex(Tabs.Count(), closedIndex);
    if (!Tabs.InsertTab(tab, at))
    {
        Tabs.Closed.Add(tab); // out of memory: back into the list (one place was just freed)
        if (!Tabs.Closed.IsGood())
        {
            Tabs.Closed.ResetState();
            delete tab;
        }
        return;
    }
    if (!SwitchToTab(at))
    {
        // showing it was refused (a plugin or the user did not let the current tab go):
        // nothing is lost - it goes back to the top of the list, with its old position
        Tabs.RemoveToClosed(at);
        if (Tabs.Closed.Count > 0 && Tabs.Closed[Tabs.Closed.Count - 1] == tab)
            tab->ClosedIndex = closedIndex;
    }
    UpdateTabStrip();
}

void CFilesWindow::MoveTab(int from, int to)
{
    CALL_STACK_MESSAGE3("CFilesWindow::MoveTab(%d, %d)", from, to);
    if (!Configuration.PanelTabs)
        return;
    Tabs.Move(from, to);
    UpdateTabStrip();
}

// the index of 'tab' in the strip, -1 when it is gone (the leave prompts pump messages)
static int FindPanelTab(CPanelTabs* tabs, CPanelTab* tab)
{
    int i;
    for (i = 0; i < tabs->Count(); i++)
        if (tabs->At(i) == tab)
            return i;
    return -1;
}

// feature 404: undoes the first step of Move to Other Panel - the other panel goes back to its previous
// tab and forgets the new one; when it cannot leave it either, the tab stays in both panels (never in neither)
static void TakeTabBackFromOther(CFilesWindow* other, CPanelTab* added, int otherPrev)
{
    int at = FindPanelTab(&other->Tabs, added);
    if (at >= 0)
    {
        if (at == other->Tabs.ActiveIndex && otherPrev >= 0 && otherPrev < other->Tabs.Count() && otherPrev != at)
            other->SwitchToTab(otherPrev);
        at = FindPanelTab(&other->Tabs, added);
        if (at >= 0 && at != other->Tabs.ActiveIndex)
            other->Tabs.Remove(at);
    }
    other->UpdateTabStrip();
}

BOOL CFilesWindow::MoveTabToOtherPanel(int index)
{
    CALL_STACK_MESSAGE2("CFilesWindow::MoveTabToOtherPanel(%d)", index);
    // feature 404: the tab never disappears from both panels - the other panel opens it first and
    // only then is it closed here; a refused close here takes it back from the other panel
    if (!Configuration.PanelTabs || MainWindow == NULL || Tabs.Count() <= 1 || Tabs.At(index) == NULL)
        return FALSE;
    CFilesWindow* other = MainWindow->GetOtherPanel(this);
    if (other == NULL || other == this || other->GetTabStripHWND() == NULL)
        return FALSE;
    if (Tabs.SwitchInProgress || other->Tabs.SwitchInProgress || FilesActionInProgress ||
        other->FilesActionInProgress || MainWindow->HasLockedUI())
        return FALSE;
    if (index == Tabs.ActiveIndex)
        CaptureActiveTab();
    CPanelTab* moved = Tabs.At(index);
    if (moved == NULL || moved->Location[0] == 0)
        return FALSE;
    CSalHeapString movedLocation; // 'moved' may be gone after the switch below
    if (!movedLocation.Copy(moved->Location, 0))
    {
        TRACE_E(LOW_MEMORY);
        return FALSE;
    }

    // 1. open it in the other panel, at the end, as its active tab
    int otherPrev = other->Tabs.ActiveIndex;
    int otherNew = other->Tabs.Count();
    CPanelTab* added = other->Tabs.Add(*moved, -1); // location, view, sort, filter - as Duplicate Tab copies
    if (added == NULL)
        return FALSE;
    added->TreeState = DupStr(moved->TreeState); // feature 454: the tab keeps its tree roots (FR-022)
    if (!other->SwitchToTab(otherNew))
    {
        int at = FindPanelTab(&other->Tabs, added);
        if (at >= 0 && at != other->Tabs.ActiveIndex)
            other->Tabs.Remove(at);
        other->UpdateTabStrip();
        return FALSE; // the other panel did not open it: nothing changed here
    }

    // the other panel may have fallen back to another place (the folder is gone, a share or a
    // login failed - the error was shown): then the location lives on only here - the move is undone
    // like a refused leave, the tab stays here
    int atNew = FindPanelTab(&other->Tabs, added);
    if (atNew < 0 || !SalTabLocationsSame(added->Location, movedLocation.Get()))
    {
        TakeTabBackFromOther(other, added, otherPrev);
        UpdateTabStrip();
        return FALSE;
    }

    // 2. close it here, not kept for Reopen Closed Tab (it lives on in the other panel)
    index = FindPanelTab(&Tabs, moved);
    if (index < 0) // closed here meanwhile (from a prompt of the other panel's switch)
    {
        UpdateTabStrip();
        return TRUE;
    }
    if (index == Tabs.ActiveIndex)
    {
        if (Tabs.Count() <= 1)
            return TRUE; // cannot happen (checked above); the tab is then in both panels, nothing lost
        int neighbour = (index < Tabs.Count() - 1) ? index + 1 : index - 1;
        if (!SwitchToTab(neighbour))
        {
            // leaving was refused (archive or plug-in leave rules): both panels as they were
            TakeTabBackFromOther(other, added, otherPrev);
            UpdateTabStrip();
            return FALSE;
        }
        index = FindPanelTab(&Tabs, moved);
        if (index < 0)
        {
            UpdateTabStrip();
            return TRUE;
        }
    }
    Tabs.Remove(index);
    UpdateTabStrip();
    other->UpdateTabStrip();
    return TRUE;
}

void CFilesWindow::NewTabAsOtherPanel()
{
    CALL_STACK_MESSAGE1("CFilesWindow::NewTabAsOtherPanel()");
    // feature 404: a new tab here at the location the other panel shows now; the view, sort and
    // filter are those New Tab gives (this panel's current tab)
    if (!Configuration.PanelTabs || MainWindow == NULL)
        return;
    CFilesWindow* other = MainWindow->GetOtherPanel(this);
    if (other == NULL || other == this || other->Tabs.SwitchInProgress)
        return;
    other->CaptureActiveTab();
    CPanelTab* src = other->Tabs.Active();
    if (src == NULL || src->Location[0] == 0)
        return;
    CaptureActiveTab();
    CPanelTab* cur = Tabs.Active();
    std::unique_ptr<CSalTabRecord> rec = NewTabRecord(cur);
    if (rec == NULL)
        return;
    lstrcpyn(rec->Location, src->Location, SAL_TAB_LOCATION_MAX);
    int newIndex = Tabs.Count();
    if (Tabs.Add(*rec, -1) == NULL)
        return;
    if (!SwitchToTab(newIndex))
        Tabs.Remove(newIndex);
    UpdateTabStrip();
}

void CFilesWindow::ResolveTabIconKind(CPanelTab* tab, BOOL panelShowsIt)
{
    if (tab == NULL || tab->IconKind != SAL_TAB_KIND_UNKNOWN)
        return;
    tab->IconDriveType = 0;
    tab->IconPluginIndex = -1;
    BOOL fromPanel = panelShowsIt || (tab == Tabs.Active() && !Tabs.SwitchInProgress);
    if (fromPanel && Is(ptZIPArchive))
    {
        tab->IconKind = SAL_TAB_KIND_ARCHIVE;
        return;
    }
    if (fromPanel && Is(ptPluginFS) && GetPluginFS()->NotEmpty())
    {
        int pluginIndex, fsNameIndex;
        if (Plugins.IsPluginFS(GetPluginFS()->GetPluginFSName(), pluginIndex, fsNameIndex))
            tab->IconPluginIndex = pluginIndex;
        tab->IconKind = SAL_TAB_KIND_PLUGINFS;
        return;
    }
    // from the text alone: no file system access (a remembered tab may be on an unreachable path)
    int fsNameLen = 0;
    int kind = SalTabLocationKind(tab->Location, &fsNameLen);
    if (kind == SAL_TAB_KIND_PLUGINFS)
    {
        char fsName[MAX_PATH];
        int pluginIndex, fsNameIndex;
        if (fsNameLen < MAX_PATH)
        {
            memcpy(fsName, tab->Location, fsNameLen);
            fsName[fsNameLen] = 0;
            if (Plugins.IsPluginFS(fsName, pluginIndex, fsNameIndex))
                tab->IconPluginIndex = pluginIndex;
            else
                kind = SAL_TAB_KIND_FOLDER;
        }
        else
            kind = SAL_TAB_KIND_FOLDER;
    }
    if (kind == SAL_TAB_KIND_DRIVE)
    {
        // the drive type of a letter root is a lookup of the local drive table, no I/O on the drive
        WCHAR root[4] = {(WCHAR)(BYTE)tab->Location[0], L':', L'\\', 0};
        tab->IconDriveType = GetDriveTypeW(root);
    }
    if (kind == SAL_TAB_KIND_UNC)
        tab->IconDriveType = DRIVE_REMOTE;
    tab->IconKind = kind;
}

void CFilesWindow::CreateTabStripBeforeShow(const char* startPath)
{
    CALL_STACK_MESSAGE1("CFilesWindow::CreateTabStripBeforeShow()");
    // feature 448: created after the window was shown and painted (in SetTabsEnabled at the end of
    // LoadConfig), the strip pushed the directory line and the list down by its height - the whole
    // panel jumped at every start. Created here, the panel is laid out once, while still hidden;
    // SetTabsEnabled later only captures the active tab from the real start-up path and repaints.
    if (TabStrip == NULL || TabStrip->HWindow != NULL || HWindow == NULL)
        return;
    // the panel opens 'startPath' (a disk path; a remembered archive / plug-in location of the active tab
    // is not restored), so the first title shows it; the capture at the end of LoadConfig sets the real one
    CPanelTab* tab = Tabs.Active();
    if (tab != NULL && SalTabTakeStartLocation(tab->Location, SAL_TAB_LOCATION_MAX, startPath))
        tab->IconKind = SAL_TAB_KIND_UNKNOWN; // resolved from the text when painted
    ToggleTabStrip();
}

void CFilesWindow::SetTabsEnabled(BOOL on)
{
    CALL_STACK_MESSAGE2("CFilesWindow::SetTabsEnabled(%d)", on);
    if (Tabs.Count() == 0) // cannot happen (the constructor adds the first tab); be safe
    {
        std::unique_ptr<CSalTabRecord> rec = NewTabRecord(NULL);
        if (rec == NULL)
            return;
        CPanelTab* tab = Tabs.Add(*rec, -1);
        if (tab == NULL)
            return;
        Tabs.ActiveIndex = 0;
        PathHistory = tab->PathHistory;
    }
    if (on)
    {
        CaptureActiveTab();
        if (TabStrip != NULL && TabStrip->HWindow == NULL && HWindow != NULL)
            ToggleTabStrip();
        else
            UpdateTabStrip();
    }
    else
    {
        // only the active tab survives; background tabs held nothing open
        int i;
        for (i = Tabs.Count() - 1; i >= 0; i--)
            if (i != Tabs.ActiveIndex)
                Tabs.Remove(i);
        Tabs.ActiveIndex = 0;
        Tabs.ClearClosed(); // feature 312: turning tabs off is not Close Tab - nothing to reopen
        if (TabStrip != NULL && TabStrip->HWindow != NULL)
            ToggleTabStrip();
    }
}

HWND CFilesWindow::GetTabStripHWND()
{
    return (TabStrip != NULL) ? TabStrip->HWindow : NULL;
}

void CFilesWindow::OpenIndexInNewTab(int index)
{
    CALL_STACK_MESSAGE2("CFilesWindow::OpenIndexInNewTab(%d)", index);
    if (!Configuration.PanelTabs || Files == NULL || Dirs == NULL)
        return;
    if (index < 0 || index >= Dirs->Count) // folders only; a file does nothing (US5-1)
        return;
    CFileData* file = &Dirs->At(index);
    BOOL isUpDir = (index == 0 && strcmp(file->Name, "..") == 0);

    CSalHeapArray<char, SAL_TAB_LOCATION_MAX> locBuf;
    char* loc = locBuf.Get();
    if (loc == NULL)
    {
        TRACE_E(LOW_MEMORY);
        return;
    }
    if (Is(ptDisk) || Is(ptZIPArchive))
    {
        GetGeneralPath(loc, SAL_TAB_LOCATION_MAX, TRUE);
        if (isUpDir)
        {
            if (!CutDirectory(loc)) // a root: nothing above it (the UNC-root nethood jump stays a Backspace thing)
                return;
        }
        else if (!SalPathAppend(loc, file->Name, SAL_TAB_LOCATION_MAX))
            return;
    }
    else if (Is(ptPluginFS) && GetPluginFS()->NotEmpty())
    {
        // the OpenFocusedInOtherPanel shape: "fsname:" + the plugin's full name of the item
        int l = (int)strlen(GetPluginFS()->GetPluginFSName());
        if (l + 1 >= SAL_TAB_LOCATION_MAX)
            return;
        memcpy(loc, GetPluginFS()->GetPluginFSName(), l);
        loc[l++] = ':';
        loc[l] = 0;
        int isDir = isUpDir ? 2 : 1;
        if (!GetPluginFS()->GetFullName(*file, isDir, loc + l, GetPluginFS()->SizeFor(SAL_MAX_PATH_UTF8 - l, 2 * MAX_PATH)))
            return;
        if (!PluginFSConvertPathToExternal(loc, SAL_MAX_PATH_UTF8)) // feature 528: too long - no tab, never a cut path
            return;                                             // tabs store the external form (research R2)
    }
    if (loc[0] == 0)
        return;

    CaptureActiveTab();
    CPanelTab* cur = Tabs.Active();
    std::unique_ptr<CSalTabRecord> rec = NewTabRecord(cur); // the same view, sort and filter as here
    if (rec == NULL)
        return;
    lstrcpyn(rec->Location, loc, SAL_TAB_LOCATION_MAX);
    CPanelTab* tab = Tabs.Add(*rec, -1);
    if (tab != NULL)
        tab->Visited = FALSE; // opened when first activated; the current tab stays active
    UpdateTabStrip();
}

BOOL CFilesWindow::OnMButtonUp(WPARAM wParam, LPARAM lParam, LRESULT* lResult)
{
    CALL_STACK_MESSAGE_NONE
    *lResult = 0;
    if (!Configuration.PanelTabs || ListBox == NULL)
        return FALSE;
    int x = (short)LOWORD(lParam);
    int y = (short)HIWORD(lParam);
    int index = GetIndex(x, y);
    if (index == INT_MAX || index < 0 || Files == NULL || Dirs == NULL ||
        index >= Dirs->Count + Files->Count)
        return FALSE;
    OpenIndexInNewTab(index);
    return TRUE;
}

//
// ****************************************************************************
// CMainWindow - the tab commands
//

void CMainWindow::HandleTabCommand(int cmd)
{
    CALL_STACK_MESSAGE2("CMainWindow::HandleTabCommand(%d)", cmd);
    if (!Configuration.PanelTabs)
        return;
    if (cmd >= CM_LEFT_MOVETABTOOTHER && cmd <= CM_RIGHT_NEWTABASOTHER)
    {
        // feature 404: the strip's Move to Other Panel / New Tab as Other Panel (left / right)
        BOOL leftCmd = (cmd == CM_LEFT_MOVETABTOOTHER || cmd == CM_LEFT_NEWTABASOTHER);
        CFilesWindow* p = leftCmd ? LeftPanel : RightPanel;
        if (p == NULL)
            return;
        int c = p->Tabs.ContextTabIndex;
        p->Tabs.ContextTabIndex = -1;
        if (cmd == CM_LEFT_MOVETABTOOTHER || cmd == CM_RIGHT_MOVETABTOOTHER)
            p->MoveTabToOtherPanel((c >= 0 && c < p->Tabs.Count()) ? c : p->Tabs.ActiveIndex);
        else
            p->NewTabAsOtherPanel();
        return;
    }
    if (cmd < CM_ACTIVE_NEWTAB || cmd > CM_RIGHT_REOPENTAB)
        return;
    int which = (cmd - CM_ACTIVE_NEWTAB) % 3; // 0 = active, 1 = left, 2 = right (the CM_*_CHANGEDIR order)
    int op = (cmd - CM_ACTIVE_NEWTAB) / 3;    // 0 new, 1 close, 2 next, 3 previous, 4 duplicate, 5 close others, 6 close right, 7 reopen (312)
    CFilesWindow* panel = (which == 0) ? GetActivePanel() : (which == 1 ? LeftPanel : RightPanel);
    if (panel == NULL)
        return;
    // a strip context menu names the clicked tab; menu and keyboard commands mean the active one
    int ctx = panel->Tabs.ContextTabIndex;
    panel->Tabs.ContextTabIndex = -1;
    int target = (ctx >= 0 && ctx < panel->Tabs.Count()) ? ctx : panel->Tabs.ActiveIndex;
    int count = panel->Tabs.Count();
    switch (op)
    {
    case 0:
        panel->NewTab();
        break;
    case 1:
        panel->CloseTab(target);
        break;
    case 2:
        if (count > 1)
            panel->SwitchToTab(SalTabsCycle(count, panel->Tabs.ActiveIndex, TRUE));
        break;
    case 3:
        if (count > 1)
            panel->SwitchToTab(SalTabsCycle(count, panel->Tabs.ActiveIndex, FALSE));
        break;
    case 4:
        panel->DuplicateTab(target);
        break;
    case 5:
        panel->CloseOtherTabs(target);
        break;
    case 6:
        panel->CloseTabsToRight(target);
        break;
    case 7:
        panel->ReopenClosedTab();
        break;
    }
}

BOOL CMainWindow::ConfirmTabsOff(HWND parent)
{
    CALL_STACK_MESSAGE1("CMainWindow::ConfirmTabsOff()");
    // feature 078 (FR-005): turning tabs off closes every background tab - say so first
    if (!Configuration.PanelTabs || LeftPanel == NULL || RightPanel == NULL)
        return TRUE;
    int closing = (LeftPanel->Tabs.Count() - 1) + (RightPanel->Tabs.Count() - 1);
    if (closing <= 0)
        return TRUE;
    char msg[500];
    _snprintf_s(msg, _TRUNCATE, LoadStrU8(IDS_TABS_CLOSECONFIRM), closing);
    return SalMessageBox(parent, msg, LoadStrU8(IDS_QUESTION), MB_YESNO | MB_ICONQUESTION) == IDYES;
}

void CMainWindow::TogglePanelTabs()
{
    CALL_STACK_MESSAGE1("CMainWindow::TogglePanelTabs()");
    // feature 312: Tabs in Options > Show and in the toolbar context menu = Show tabs in panels
    if (LeftPanel == NULL || RightPanel == NULL)
        return;
    // turning tabs off deletes tabs: never while one is being switched to or the UI is locked
    if (HasLockedUI() || LeftPanel->Tabs.SwitchInProgress || RightPanel->Tabs.SwitchInProgress)
        return;
    if (Configuration.PanelTabs && !ConfirmTabsOff(HWindow))
        return;
    Configuration.PanelTabs = !Configuration.PanelTabs;
    LockWindowUpdate(HWindow); // as the Configuration dialog applies it (RefreshAfterConfiguration)
    LeftPanel->SetTabsEnabled(Configuration.PanelTabs);
    RightPanel->SetTabsEnabled(Configuration.PanelTabs);
    LayoutWindows();
    LockWindowUpdate(NULL);
}

//
// ****************************************************************************
// feature 312: the tab key table in the program
//

int TabKeyCommand(WPARAM vk, BOOL ctrl, BOOL shift, BOOL alt)
{
    int mods = (ctrl ? SAL_TABKEY_CTRL : 0) | (shift ? SAL_TABKEY_SHIFT : 0) | (alt ? SAL_TABKEY_ALT : 0);
    BOOL browserLike = SalTabKeysBrowserLike(Configuration.PanelTabs, Configuration.PanelTabsBrowserKeys);
    switch (SalTabKeyDispatch((int)vk, mods, browserLike))
    {
    case stkaNewTab:
        return CM_ACTIVE_NEWTAB;
    case stkaCloseTab:
        return CM_ACTIVE_CLOSETAB;
    case stkaNextTab:
        return CM_ACTIVE_NEXTTAB;
    case stkaPrevTab:
        return CM_ACTIVE_PREVTAB;
    case stkaReopenTab:
        return CM_ACTIVE_REOPENTAB;
    case stkaRestoreSel:
        return CM_RESELECT; // what Ctrl+W runs in the classic mode
    case stkaGoToShortcut:
        return CM_AFOCUSSHORTCUT; // what Ctrl+T runs in the classic mode
    }
    return 0;
}

// the action whose key a label or tooltip names
static int TabKeyActionOfString(int resID)
{
    switch (resID)
    {
    case IDS_MENU_TAB_NEW:
    case IDS_TABS_TT_NEW:
        return stkaNewTab;
    case IDS_MENU_TAB_CLOSE:
        return stkaCloseTab;
    case IDS_MENU_TAB_NEXT:
        return stkaNextTab;
    case IDS_MENU_TAB_PREVIOUS:
        return stkaPrevTab;
    case IDS_MENU_TAB_REOPEN:
        return stkaReopenTab;
    case IDS_MENU_EDIT_RESELECT:
    case IDS_TBTT_RESELECT:
        return stkaRestoreSel;
    case IDS_MENU_CMD_FOCUSLNK:
    case IDS_TBTT_FOCUSSHORTCUT:
        return stkaGoToShortcut;
    }
    return stkaNone;
}

const char* LoadStrTabKeys(int resID, BOOL utf8)
{
    const char* text = utf8 ? LoadStrU8(resID) : LoadStr(resID);
    int action = TabKeyActionOfString(resID);
    if (action == stkaNone || !SalTabKeysBrowserLike(Configuration.PanelTabs, Configuration.PanelTabsBrowserKeys))
        return text; // the classic mode: the 0.1.10 text
    char key[64];
    int vk, mods;
    if (!SalTabKeyForAction(action, TRUE, &vk, &mods) || !SalTabKeyText(vk, mods, key, sizeof(key)))
        key[0] = 0;
    static char buffers[4][300]; // a few labels are in use at once (menu items are set one by one)
    static int next = 0;
    char* out = buffers[next];
    next = (next + 1) % 4;
    if (!SalTabLabelWithKey(text, key, out, sizeof(buffers[0])))
        return text; // never a cut label
    return out;
}

void SetTabKeyLabel(CMenuPopup* popup, DWORD cmd, int resID)
{
    if (popup == NULL || popup->FindItemPosition(cmd) == -1)
        return;
    MENU_ITEM_INFO mii;
    mii.Mask = MENU_MASK_STRING;
    mii.String = (char*)LoadStrTabKeys(resID, TRUE); // UTF-8 like every menu label (464); the menu copies it
    popup->SetItemInfo(cmd, FALSE, &mii);
}

// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later
//
// gcchrome.cpp - the Git window's chrome (contracts/ui-layout.md): child windows, the menu bar and
// its states, the toolbar, the commit box's band, the filter edits, and the empty state.

#include "precomp.h"
#include "gcframe.h"
#include "gccmds.h"
#include "gcdarkmenu.h"
#include "gcops.h"

#include <commctrl.h>

// ---------------------------------------------------------------------------
// edit subclass: Enter / Escape in the one-line fields

static LRESULT CALLBACK GcEditSubclass(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam, UINT_PTR id, DWORD_PTR ref)
{
    CGcFrame* frame = (CGcFrame*)ref;
    switch (msg)
    {
    case WM_GETDLGCODE:
        if (id != IDW_COMMITEDIT && lParam != 0 && (((MSG*)lParam)->wParam == VK_RETURN || ((MSG*)lParam)->wParam == VK_ESCAPE))
            return DLGC_WANTALLKEYS;
        break;
    case WM_KEYDOWN:
        if (id == IDW_JUMP && wParam == VK_RETURN)
        {
            int len = GetWindowTextLengthW(hwnd);
            std::wstring t(len, L'\0');
            if (len > 0)
                GetWindowTextW(hwnd, &t[0], len + 1);
            frame->JumpTo(t);
            return 0;
        }
        if (id != IDW_COMMITEDIT && wParam == VK_ESCAPE)
        {
            if (GetWindowTextLengthW(hwnd) > 0)
                SetWindowTextW(hwnd, L"");
            else
                SetFocus(frame->Repo() != nullptr && frame->Repo()->View == 0 ? frame->UnstagedList.List.HWindow : frame->History.List.HWindow);
            return 0;
        }
        if (id != IDW_COMMITEDIT && wParam == VK_RETURN)
        {
            if (id == IDW_AUTHOR || id == IDW_MESSAGEFILTER)
            {
                KillTimer(frame->HWindow, 2);
                frame->ApplyHistoryFilters();
            }
            return 0;
        }
        break;
    case WM_CHAR:
        if (id != IDW_COMMITEDIT && (wParam == L'\r' || wParam == 27))
            return 0; // no beep
        break;
    case WM_SETFOCUS:
    case WM_KILLFOCUS:
        if (id == IDW_SIDEFILTER && frame->Sidebar.List.HWindow != NULL)
            InvalidateRect(frame->Sidebar.List.HWindow, NULL, FALSE); // the field's frame shows the focus
        break;
    case WM_NCDESTROY:
        RemoveWindowSubclass(hwnd, GcEditSubclass, id);
        break;
    }
    return DefSubclassProc(hwnd, msg, wParam, lParam);
}

// ---------------------------------------------------------------------------
// children

void CGcFrame::CreateChildren()
{
    HWND h = HWindow;
    CGcConfig cfg = GcConfigGet();
    const CGcPalette& p = GcPal();
    TabStrip.Create(h, IDW_TABS);

    Toolbar.Create(h, IDW_TOOLBAR);
    Toolbar.MoreId = CM_TB_MORE;
    struct B
    {
        int Id, Icon, Label;
        bool Right, Group;
    } buttons[] = {
        {CM_COMMIT, IDR_GCI_TCOMMIT, IDS_TB_COMMIT, false, false},
        {CM_PULL, IDR_GCI_TPULL, IDS_TB_PULL, false, false},
        {CM_PUSH, IDR_GCI_TPUSH, IDS_TB_PUSH, false, false},
        {CM_FETCH, IDR_GCI_TFETCH, IDS_TB_FETCH, false, false},
        {CM_BRANCH, IDR_GCI_TBRANCH, IDS_TB_BRANCH, false, true},
        {CM_MERGE, IDR_GCI_TMERGE, IDS_TB_MERGE, false, false},
        {CM_STASH, IDR_GCI_TSTASH, IDS_TB_STASH, false, true},
        {CM_DISCARD, IDR_GCI_TDISCARD, IDS_TB_DISCARD, false, false},
        {CM_TAG, IDR_GCI_TTAG, IDS_TB_TAG, false, false},
        {CM_REFRESH, IDR_GCI_TREFRESH, IDS_TB_REFRESH, true, false},
        {CM_TERMINAL, IDR_GCI_TTERMINAL, IDS_TB_TERMINAL, true, false},
        {CM_SHOWINPANEL, IDR_GCI_TSHOWINPANEL, IDS_TB_SHOWINPANEL, true, false},
        {CM_REPOSETTINGS, IDR_GCI_TSETTINGS, IDS_TB_SETTINGS, true, false},
    };
    int bit = 0;
    for (const B& b : buttons)
    {
        CGcToolButton tb;
        tb.Id = b.Id;
        tb.IconId = b.Icon;
        tb.Label = GcStr(b.Label);
        tb.Tip = tb.Label;
        tb.RightGroup = b.Right;
        tb.GroupStart = b.Group;
        tb.Hidden = (cfg.Options.ToolbarHidden & (1u << bit)) != 0;
        Toolbar.Buttons.push_back(tb);
        bit++;
    }
    // the shortcut of a button in its tooltip
    for (CGcToolButton& b : Toolbar.Buttons)
    {
        int menuText = 0;
        switch (b.Id)
        {
        case CM_COMMIT:
            menuText = IDS_M_COMMIT;
            break;
        case CM_PULL:
            menuText = IDS_M_PULL;
            break;
        case CM_PUSH:
            menuText = IDS_M_PUSH;
            break;
        case CM_FETCH:
            menuText = IDS_M_FETCH;
            break;
        case CM_BRANCH:
            menuText = IDS_M_BRANCH;
            break;
        case CM_MERGE:
            menuText = IDS_M_MERGE;
            break;
        case CM_STASH:
            menuText = IDS_M_STASH;
            break;
        case CM_DISCARD:
            menuText = IDS_M_DISCARD;
            break;
        case CM_TAG:
            menuText = IDS_M_TAG;
            break;
        case CM_REFRESH:
            menuText = IDS_M_REFRESH;
            break;
        case CM_TERMINAL:
            menuText = IDS_M_TERMINAL;
            break;
        case CM_REPOSETTINGS:
            menuText = IDS_M_REPOSETTINGS;
            break;
        }
        if (menuText != 0)
        {
            const std::wstring& m = GcStr(menuText);
            size_t tab = m.find(L'\t');
            if (tab != std::wstring::npos)
                b.Tip += L" (" + m.substr(tab + 1) + L")";
        }
    }

    Sidebar.Bg = p.BgSidebar;
    Sidebar.Filter = GcCreateEdit(h, IDW_SIDEFILTER, false, false, GcStr(IDS_SB_FILTER));
    SetWindowSubclass(Sidebar.Filter, GcEditSubclass, IDW_SIDEFILTER, (DWORD_PTR)this);
    Sidebar.List.MultiSelect = false;
    Sidebar.List.RowHeightDip = 26;
    Sidebar.List.Background = &Sidebar.Bg;
    Sidebar.List.Create(h, IDW_SIDEBAR, &Sidebar);

    History.FilterBar.Create(h, IDW_HISTFILTER);
    History.JumpEdit = GcCreateEdit(h, IDW_JUMP, false, false, GcStr(IDS_H_JUMPHINT));
    History.AuthorEdit = GcCreateEdit(h, IDW_AUTHOR, false, false, GcStr(IDS_H_AUTHORFILTER));
    History.MessageEdit = GcCreateEdit(h, IDW_MESSAGEFILTER, false, false, GcStr(IDS_H_MESSAGEFILTER));
    for (HWND e : {History.JumpEdit, History.AuthorEdit, History.MessageEdit})
    {
        SetWindowSubclass(e, GcEditSubclass, GetDlgCtrlID(e), (DWORD_PTR)this);
        SetWindowPos(e, HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    }
    History.InitColumns();
    History.LoadColumns(cfg.Window.Columns);
    History.List.RowHeightDip = 24;
    History.List.Create(h, IDW_HISTORY, &History);

    Changed.Header.Create(h, IDW_CHANGEDHDR);
    {
        CGcBandItem t;
        t.Kind = gbiLabel;
        t.Id = 1;
        t.Bold = true;
        Changed.Header.SetItems({t});
    }
    Changed.List.RowHeightDip = 24;
    Changed.List.Create(h, IDW_CHANGED, &Changed);
    Details.Create(h, IDW_DETAILS);
    Details.SetCommit(nullptr, GcStr(IDS_D_NOSELECTION));

    StatusFilterBar.Create(h, IDW_STATUSFILTER);
    StagedList.Header.Create(h, IDW_STAGEDHDR);
    UnstagedList.Header.Create(h, IDW_UNSTAGEDHDR);
    auto header = [](CGcBand& b, int all, int allText, int sel, int selText)
    {
        std::vector<CGcBandItem> items;
        CGcBandItem t;
        t.Kind = gbiLabel;
        t.Id = 1;
        t.Bold = true;
        items.push_back(t);
        CGcBandItem sp;
        sp.Kind = gbiSpacer;
        items.push_back(sp);
        CGcBandItem a;
        a.Kind = gbiButton;
        a.Id = all;
        a.Text = GcStr(allText);
        items.push_back(a);
        CGcBandItem s;
        s.Kind = gbiButton;
        s.Id = sel;
        s.Text = GcStr(selText);
        s.Enabled = false; // nothing selected yet
        items.push_back(s);
        b.SetItems(items);
    };
    header(StagedList.Header, CM_B_UNSTAGEALL_S, IDS_S_UNSTAGEALL, CM_B_UNSTAGESEL_S, IDS_S_UNSTAGESEL);
    header(UnstagedList.Header, CM_B_STAGEALL_S, IDS_S_STAGEALL, CM_B_STAGESEL_S, IDS_S_STAGESEL);
    StagedList.List.RowHeightDip = 24;
    UnstagedList.List.RowHeightDip = 24;
    StagedList.List.Create(h, IDW_STAGED, &StagedList);
    UnstagedList.List.Create(h, IDW_UNSTAGED, &UnstagedList);

    RulerBand.Create(h, IDW_RULER);
    RulerBand.BottomLine = false;
    RulerBand.PadDip = 0;
    // a field like the dialogs' (F03): a frame, the accent line while typing, the placeholder
    CommitEdit = GcCreateEdit(h, IDW_COMMITEDIT, true, false, L"");
    SetWindowLongW(CommitEdit, GWL_EXSTYLE, GetWindowLongW(CommitEdit, GWL_EXSTYLE) | WS_EX_CLIENTEDGE);
    GcStyleField(CommitEdit, true, GcStr(IDS_S_COMMITHINT));
    SendMessageW(CommitEdit, WM_SETFONT, (WPARAM)GcFonts(Dpi()).Mono, FALSE);
    SendMessageW(CommitEdit, EM_SETLIMITTEXT, 0x7FFFFFFE, 0);
    SetWindowSubclass(CommitEdit, GcEditSubclass, IDW_COMMITEDIT, (DWORD_PTR)this);
    CommitBar.Create(h, IDW_COMMITBAR);
    CommitBar.BottomLine = false;

    Banner.Create(h, IDW_BANNER);
    ShowWindow(Banner.HWindow, SW_HIDE);
    ProgressBar.Create(h, IDW_PROGRESS);
    ShowWindow(ProgressBar.HWindow, SW_HIDE);
    StatusBar.Create(h, IDW_STATUSBAR);
    Welcome.Frame = this;
    Welcome.Create(h, IDW_WELCOME);

    if (p.Dark())
        for (HWND e : {CommitEdit, Details.Message})
            SetWindowTheme(e, L"DarkMode_Explorer", NULL);
    UpdateStatusFilterBar();
    UpdateCommitBar();
    UpdateRuler();
    UpdateToolbar();
    UpdateStatusBar();
    ApplyView();
}

void CGcFrame::UpdateStatusFilterBar()
{
    static const int shows[] = {IDS_S_PENDING, IDS_S_CONFLICTS, IDS_S_UNTRACKED, IDS_S_IGNORED, IDS_S_ALL, IDS_S_MODIFIED};
    std::vector<CGcBandItem> items;
    CGcBandItem l;
    l.Kind = gbiLabel;
    l.Text = GcStr(IDS_S_SHOWONLY);
    l.Color = GcPal().Text2;
    items.push_back(l);
    CGcBandItem d;
    d.Kind = gbiDropdown;
    d.Id = CM_B_SHOWONLY;
    d.Text = GcStr(shows[StatusShow >= 0 && StatusShow < 6 ? StatusShow : 0]);
    items.push_back(d);
    StatusFilterBar.SetItems(items);
}

// ---------------------------------------------------------------------------
// the commit box

void CGcFrame::UpdateCommitBar()
{
    CGcTabRepo* repo = Repo();
    std::vector<CGcBandItem> items;
    const CGcPalette& p = GcPal();
    if (repo != nullptr)
    {
        CGcBandItem id;
        id.Kind = gbiLink;
        id.Id = CM_B_IDENTITY;
        if (!repo->UserName.empty() || !repo->UserEmail.empty())
            id.Text = GcFormatStr(IDS_S_IDENTITY, GcW(repo->UserName).c_str(), GcW(repo->UserEmail).c_str());
        else
        {
            id.Text = GcStr(IDS_S_NOIDENTITY);
            id.Color = p.Warning;
        }
        id.Tooltip = GcNoMnemonic(GcStr(IDS_S_RESETAUTHOR));
        items.push_back(id);
        CGcBandItem sp;
        sp.Kind = gbiSpacer;
        items.push_back(sp);
        CGcBandItem am;
        am.Kind = gbiToggle;
        am.Id = CM_B_AMEND;
        am.Text = GcNoMnemonic(GcStr(IDS_S_AMEND));
        am.Checked = CommitAmend;
        // (503: greyed while the veil shows, as the toolbar - CmdEnabled's 'look'; an operation runs
        // only while the repository is locked, and its views take no click then - LockFilter)
        am.Enabled = !repo->HeadOid.empty() && !LockShown;
        items.push_back(am);
        CGcBandItem pu;
        pu.Kind = gbiToggle;
        pu.Id = CM_B_PUSHAFTER;
        std::wstring up = repo->Upstream.size() > 13 ? GcW(repo->Upstream.substr(13)) : GcW(repo->Upstream);
        pu.Text = up.empty() ? GcStr(IDS_S_PUSHNOUPSTREAM) : GcFormat(GcNoMnemonic(GcStr(IDS_S_PUSHAFTER)).c_str(), up.c_str());
        pu.Checked = CommitPush && !repo->Upstream.empty();
        pu.Enabled = !repo->Upstream.empty() && !LockShown;
        items.push_back(pu);
        CGcBandItem op;
        op.Kind = gbiDropdown;
        op.Id = CM_B_COMMITOPTS;
        op.Text = GcNoMnemonic(GcStr(IDS_S_COMMITOPTIONS));
        items.push_back(op);
        CGcBandItem c;
        c.Kind = gbiButton;
        c.Id = CM_COMMIT;
        c.Text = GcNoMnemonic(GcStr(IDS_S_COMMITBTN));
        c.Primary = true;
        c.MinWidthDip = 88;
        CommitSummaryShown = CommitHasSummary();
        c.Enabled = CmdEnabled(CM_COMMIT, true) && (CommitAmend || CommitSummaryShown);
        items.push_back(c);
    }
    CommitBar.Bg = p.BgContent;
    CommitBar.SetItems(items);
    if (HWindow != NULL && CommitAvatarRect.right > CommitAvatarRect.left)
        InvalidateRect(HWindow, &CommitAvatarRect, FALSE);
}

bool CGcFrame::CommitHasSummary() const
{
    int len = CommitEdit != NULL ? GetWindowTextLengthW(CommitEdit) : 0;
    if (len <= 0)
        return false;
    std::wstring t(len, L'\0');
    GetWindowTextW(CommitEdit, &t[0], len + 1);
    for (wchar_t ch : t)
    {
        if (ch == L'\r' || ch == L'\n')
            return false;
        if (!iswspace(ch))
            return true;
    }
    return false;
}

void CGcFrame::UpdateRuler()
{
    // the length of the summary line: up to 50 is right, over 72 is too long
    int len = CommitEdit != NULL ? GetWindowTextLengthW(CommitEdit) : 0;
    std::wstring t(len, L'\0');
    if (len > 0)
        GetWindowTextW(CommitEdit, &t[0], len + 1);
    size_t nl = t.find_first_of(L"\r\n");
    int first = (int)(nl == std::wstring::npos ? t.size() : nl);
    const CGcPalette& p = GcPal();
    std::vector<CGcBandItem> items;
    CGcBandItem sp;
    sp.Kind = gbiSpacer;
    items.push_back(sp);
    CGcBandItem c;
    c.Kind = gbiCounter;
    c.Text = GcFormatStr(IDS_S_COUNTER, first);
    c.Color = first > 72 ? p.Error : first > 50 ? p.Warning
                                                : CLR_INVALID;
    items.push_back(c);
    RulerBand.Bg = p.BgContent;
    // the guides at columns 50 (summary) and 72 (body), Git's conventions: ticks over the message's columns
    RulerBand.Ticks.clear();
    if (CommitEdit != NULL && RulerBand.HWindow != NULL && GcConfigGet().Options.CommitRuler)
    {
        HDC dc = GetDC(CommitEdit);
        HGDIOBJ of = SelectObject(dc, (HFONT)SendMessageW(CommitEdit, WM_GETFONT, 0, 0));
        SIZE s;
        GetTextExtentPoint32W(dc, L"0000000000", 10, &s);
        SelectObject(dc, of);
        ReleaseDC(CommitEdit, dc);
        RECT fr;
        SendMessageW(CommitEdit, EM_GETRECT, 0, (LPARAM)&fr);
        POINT o = {fr.left, 0};
        MapWindowPoints(CommitEdit, RulerBand.HWindow, &o, 1);
        for (int col : {50, 72})
            RulerBand.Ticks.push_back(o.x + s.cx * col / 10);
    }
    RulerBand.SetItems(items);
}

// ---------------------------------------------------------------------------
// command states

bool CGcFrame::CmdEnabled(int id, bool look)
{
    CGcTabRepo* repo = Repo();
    switch (id)
    {
    case CM_NEWTAB: // 459: off while the "New Tab" page is the active tab (one page; never "nothing")
        return SalGitNewTabOn(PageActive());
    case CM_OPENREPO:
    case CM_CLONE:
    case CM_INIT:
    case CM_CLOSEWND:
    case CM_OPTIONS:
    case CM_SIDEBAR:
    case CM_TBLABELS:
    case CM_DETECTGIT:
    case CM_GITDOCS:
    case CM_LFSDOCS:
    case CM_ABOUT:
    case CM_COMMANDLOG:
        return true;
    case CM_PROGRESS_SHOW: // 451 (M6): the active tab's run or a clone's
        return ShownRun() != nullptr;
    case CM_B_CANCEL: // the strip's buttons act on what it shows - a clone also without a tab (451)
    case CM_B_DETAILS:
    case CM_B_COPYERROR:
    case CM_B_CLOSEPANEL:
    case CM_ESCAPE:
    case CM_B_WELCOME_OPEN: // 452: the start panel's items (the "New Tab" page)
    case CM_B_WELCOME_CLONE:
    case CM_B_WELCOME_INIT:
    case CM_TB_HIDE: // the toolbar's context menu - also without a repository (review 452)
    case CM_TB_MORE: // (461: its folded commands ask CmdEnabled each)
        return true;
    case CM_TB_SHOWALL:
        return GcConfigGet().Options.ToolbarHidden != 0;
    case CM_W_REMOVERECENT: // (the menu's state: TrackPopupMenu asks the window - WM_INITMENUPOPUP)
        return Welcome.CanRemoveFocused();
    case CM_NEXTTAB: // 452: the strip holds the page too
    case CM_PREVTAB:
        return SalGitStripCount((int)Tabs.size(), Page.Exists) > 1;
    case CM_MOVETABLEFT:  // 462: never the page, never past it; also for a repository a run locks (461 -
    case CM_MOVETABRIGHT: // moving its tab does not touch it)
        return !PageActive() && SalGitTabMoveTarget(Active, id == CM_MOVETABLEFT ? -1 : 1, (int)Tabs.size()) >= 0;
    case CM_NEXTPANE: // F6: the panes not locked (461: the tab strip and the progress window)
    case CM_PREVPANE:
        return true;
    case CM_CLOSETAB:
        if (PageActive()) // 452: closes the page
            return true;
        break;
    }
    if (id >= CM_RECENT0 && id < CM_RECENT0 + GC_RECENT_MAX)
        return true;
    if (id >= CM_W_RECENT0 && id < CM_W_RECENT0 + GC_RECENT_MAX)
        return true;
    if (repo == nullptr)
        return false;
    bool busy = repo->BusyOp != 0;
    if (look)
    {
        // 503 (FR-010): the toolbar and the commit bar look locked exactly while the veil shows - from
        // 0.3 s, its minimum second included: no grey flash of a quick operation, no button coming
        // back before the veil goes; the commands of a locked repository are refused all the same
        // (OnCommand asks without 'look')
        if (LockShown)
            return id == CM_CLOSETAB && !busy;
        busy = false;
    }
    // 461 (FR-018, FR-022): a repository whose operation runs, or whose result is shown, takes no
    // command; its tab may be closed once the operation has ended (its result goes with it)
    else if (RepoLocked(repo))
        return id == CM_CLOSETAB && !busy;
    bool bare = repo->IsBare();
    bool loaded = repo->Loaded;
    bool unborn = repo->HeadOid.empty();
    bool status = repo->View == 0;
    bool hasRemote = !repo->Remotes.empty();
    bool inOp = repo->State.Any();
    bool lfs = GcDetectGitCached().Lfs.Valid;
    int staged = 0, changes = 0;
    if (repo->StatusValid)
        for (const CSalGitStatusEntry& e : repo->Status.Entries)
            if (e.Kind != sgskIgnored)
            {
                changes++;
                if (e.Kind != sgskUntracked && e.Kind != sgskUnmerged && e.IndexState != '.')
                    staged++;
            }
    switch (id)
    {
    case CM_CLOSETAB:
    case CM_REFRESH:
    case CM_HISTORY:
    case CM_SHOWREMOTES:
    case CM_DATEORDER:
    case CM_ANCESTORORDER:
    case CM_FIRSTPARENT:
    case CM_SHOWTAGS:
    case CM_ALLBRANCHES:
    case CM_CURRENTBRANCH:
    case CM_FIND:
    case CM_COPY:
    case CM_SELECTALL:
    case CM_SHOWINPANEL:
    case CM_EXPLORER:
    case CM_REPOSETTINGS:
    case CM_SIGNIN:
        return true;
    case CM_TERMINAL:
        return !bare;
    case CM_FILESTATUS:
        return !bare;
    case CM_UNDO:
        return !busy && GcCanUndo(repo, nullptr);
    case CM_REMOTESTATUS:
    case CM_FETCH:
        return !busy && hasRemote;
    case CM_PULL:
        return !busy && hasRemote && !bare && !inOp;
    case CM_PUSH:
        return !busy && hasRemote && !unborn && !inOp;
    case CM_REBASE: // 455 G8: a detached HEAD has no branch to rebase
        if (repo->HeadBranch.empty())
            return false;
        return !busy && !bare && !unborn && loaded && !inOp;
    case CM_CHECKOUT:
    case CM_MERGE:
    case CM_RESET:
        return !busy && !bare && !unborn && loaded && !inOp;
    case CM_BRANCH:
    case CM_TAG:
        return !busy && !unborn && loaded;
    case CM_STASH:
        return !busy && !bare && !unborn && changes > 0 && !inOp;
    case CM_OPTIMIZE:
        return !busy;
    case CM_LFS_TRACK:
    case CM_LFS_UNTRACK:
    case CM_LFS_CHECKOUT:
    case CM_LFS_INSTALLREPO:
        return !busy && lfs && !bare;
    case CM_LFS_FETCH:
    case CM_LFS_PULL:
        return !busy && lfs && hasRemote;
    case CM_LFS_PRUNE:
    case CM_LFS_INSTALLUSER:
        return !busy && lfs;
    case CM_COMMIT:
        return !busy && !bare && (staged > 0 || CommitAmend || (inOp && changes > 0));
    case CM_STAGEALLCOMMIT:
        return !busy && !bare && changes > 0;
    case CM_STAGEALL:
        return !busy && !bare && !UnstagedList.Files.empty();
    case CM_UNSTAGEALL:
        return !busy && !bare && !StagedList.Files.empty();
    case CM_STAGE:
        return !busy && status && !bare && FilesFocus == &UnstagedList && !UnstagedList.Selected().empty();
    case CM_UNSTAGE:
        return !busy && status && !bare && FilesFocus == &StagedList && !StagedList.Selected().empty();
    case CM_DISCARD:
        return !busy && !bare && changes > 0;
    case CM_REMOVE:
    case CM_IGNORE:
    case CM_STOPTRACKING:
        return !busy && status && !bare && FilesFocus == &UnstagedList && !UnstagedList.Selected().empty();
    case CM_SHOWDIFF:
    case CM_VIEWFILE:
    case CM_COPYPATH:
    {
        int k;
        return !CurrentFiles(&k).empty();
    }
    case CM_EDITFILE:
    {
        int k;
        return !bare && !CurrentFiles(&k).empty();
    }
    case CM_CONTINUE:
    case CM_ABORT:
        return !busy && inOp;
    case CM_SKIP:
        return !busy && (repo->State.Rebase || repo->State.CherryPick);
    case CM_USEMINE:
    case CM_USETHEIRS:
    case CM_MERGETOOL:
    case CM_RESOLVE_FC:
    case CM_MARKRESOLVED:
    {
        if (busy || !status)
            return false;
        for (const CGcFileItem& f : UnstagedList.Selected())
            if (f.Conflict)
                return true;
        return false;
    }
    case CM_MARKUNRESOLVED:
        return !busy && repo->State.Any() && status && FilesFocus == &StagedList && !StagedList.Selected().empty();
    }
    return true;
}

int CGcFrame::CmdChecked(int id)
{
    CGcTabRepo* repo = Repo();
    CGcConfig cfg = GcConfigGet();
    switch (id)
    {
    case CM_SIDEBAR:
        return SidebarVisible ? 1 : 0;
    case CM_TBLABELS:
        return cfg.Window.ToolbarLabels ? 1 : 0;
    }
    if (repo == nullptr)
        return -1;
    switch (id)
    {
    case CM_FILESTATUS:
        return repo->View == 0 ? 1 : 0;
    case CM_HISTORY:
        return repo->View == 1 ? 1 : 0;
    case CM_SHOWREMOTES:
        return repo->Settings.ShowRemotes ? 1 : 0;
    case CM_SHOWTAGS:
        return repo->Settings.ShowTags ? 1 : 0;
    case CM_DATEORDER:
        return repo->Settings.Order == 0 ? 1 : 0;
    case CM_ANCESTORORDER:
        return repo->Settings.Order == 1 ? 1 : 0;
    case CM_FIRSTPARENT:
        return repo->Settings.FirstParent ? 1 : 0;
    case CM_ALLBRANCHES:
        return repo->Settings.BranchScope == 0 ? 1 : 0;
    case CM_CURRENTBRANCH:
        return repo->Settings.BranchScope == 1 ? 1 : 0;
    }
    return -1;
}

// ---------------------------------------------------------------------------
// the menu bar

void CGcFrame::BuildMenu()
{
    bool dark = GcPal().Dark();
    HMENU old = MenuBar;
    HMENU bar = CreateMenu();
    auto sub = [&](int title)
    {
        HMENU m = CreatePopupMenu();
        AppendMenuW(bar, MF_POPUP | MF_STRING, (UINT_PTR)m, GcStr(title).c_str());
        return m;
    };
    auto item = [&](HMENU m, int cmd, int text)
    { GcMenuAdd(m, cmd, GcStr(text)); };
    HMENU file = sub(IDS_M_FILE);
    item(file, CM_NEWTAB, IDS_M_NEWTAB);
    item(file, CM_OPENREPO, IDS_M_OPENREPO);
    RecentMenu = CreatePopupMenu();
    GcMenuAddSub(file, RecentMenu, GcStr(IDS_M_RECENT));
    GcMenuAddSep(file);
    item(file, CM_CLONE, IDS_M_CLONE);
    item(file, CM_INIT, IDS_M_INIT);
    GcMenuAddSep(file);
    item(file, CM_CLOSETAB, IDS_M_CLOSETAB);
    item(file, CM_CLOSEWND, IDS_M_CLOSEWND);

    HMENU edit = sub(IDS_M_EDIT);
    item(edit, CM_UNDO, IDS_M_UNDO);
    GcMenuAddSep(edit);
    item(edit, CM_COPY, IDS_M_COPY);
    item(edit, CM_SELECTALL, IDS_M_SELECTALL);
    GcMenuAddSep(edit);
    item(edit, CM_FIND, IDS_M_FIND);
    GcMenuAddSep(edit);
    item(edit, CM_OPTIONS, IDS_M_OPTIONS);

    HMENU view = sub(IDS_M_VIEW);
    item(view, CM_FILESTATUS, IDS_M_FILESTATUS);
    item(view, CM_HISTORY, IDS_M_HISTORY);
    GcMenuAddSep(view);
    item(view, CM_REFRESH, IDS_M_REFRESH);
    GcMenuAddSep(view);
    item(view, CM_ALLBRANCHES, IDS_H_ALLBRANCHES);
    item(view, CM_CURRENTBRANCH, IDS_H_CURRENTBRANCH);
    item(view, CM_SHOWREMOTES, IDS_M_SHOWREMOTES);
    item(view, CM_SHOWTAGS, IDS_M_SHOWTAGS);
    GcMenuAddSep(view);
    item(view, CM_DATEORDER, IDS_M_DATEORDER);
    item(view, CM_ANCESTORORDER, IDS_M_ANCESTORORDER);
    item(view, CM_FIRSTPARENT, IDS_M_FIRSTPARENT);
    GcMenuAddSep(view);
    item(view, CM_SIDEBAR, IDS_M_SIDEBAR);
    item(view, CM_TBLABELS, IDS_M_TBLABELS);
    GcMenuAddSep(view);
    item(view, CM_COMMANDLOG, IDS_M_COMMANDLOG);
    item(view, CM_PROGRESS_SHOW, IDS_M_OPPROGRESS);

    HMENU repo = sub(IDS_M_REPO);
    item(repo, CM_REMOTESTATUS, IDS_M_REMOTESTATUS);
    item(repo, CM_FETCH, IDS_M_FETCH);
    item(repo, CM_PULL, IDS_M_PULL);
    item(repo, CM_PUSH, IDS_M_PUSH);
    GcMenuAddSep(repo);
    item(repo, CM_CHECKOUT, IDS_M_CHECKOUT);
    item(repo, CM_BRANCH, IDS_M_BRANCH);
    item(repo, CM_MERGE, IDS_M_MERGE);
    item(repo, CM_REBASE, IDS_M_REBASE);
    item(repo, CM_TAG, IDS_M_TAG);
    item(repo, CM_STASH, IDS_M_STASH);
    item(repo, CM_RESET, IDS_M_RESET);
    GcMenuAddSep(repo);
    HMENU lfs = CreatePopupMenu();
    item(lfs, CM_LFS_TRACK, IDS_M_LFS_TRACK);
    item(lfs, CM_LFS_UNTRACK, IDS_M_LFS_UNTRACK);
    GcMenuAddSep(lfs);
    item(lfs, CM_LFS_FETCH, IDS_M_LFS_FETCH);
    item(lfs, CM_LFS_PULL, IDS_M_LFS_PULL);
    item(lfs, CM_LFS_CHECKOUT, IDS_M_LFS_CHECKOUT);
    item(lfs, CM_LFS_PRUNE, IDS_M_LFS_PRUNE);
    GcMenuAddSep(lfs);
    item(lfs, CM_LFS_INSTALLREPO, IDS_M_LFS_INSTALLREPO);
    item(lfs, CM_LFS_INSTALLUSER, IDS_M_LFS_INSTALLUSER);
    GcMenuAddSub(repo, lfs, GcStr(IDS_M_LFS));
    GcMenuAddSep(repo);
    item(repo, CM_OPTIMIZE, IDS_M_OPTIMIZE);
    item(repo, CM_SIGNIN, IDS_M_SIGNIN);
    item(repo, CM_REPOSETTINGS, IDS_M_REPOSETTINGS);
    GcMenuAddSep(repo);
    item(repo, CM_SHOWINPANEL, IDS_M_SHOWINPANEL);
    item(repo, CM_EXPLORER, IDS_M_EXPLORER);
    item(repo, CM_TERMINAL, IDS_M_TERMINAL);

    HMENU act = sub(IDS_M_ACTIONS);
    item(act, CM_COMMIT, IDS_M_COMMIT);
    item(act, CM_STAGEALLCOMMIT, IDS_M_STAGEALLCOMMIT);
    GcMenuAddSep(act);
    item(act, CM_STAGE, IDS_M_STAGE);
    item(act, CM_UNSTAGE, IDS_M_UNSTAGE);
    item(act, CM_STAGEALL, IDS_M_STAGEALL);
    item(act, CM_UNSTAGEALL, IDS_M_UNSTAGEALL);
    item(act, CM_DISCARD, IDS_M_DISCARD);
    item(act, CM_REMOVE, IDS_M_REMOVE);
    GcMenuAddSep(act);
    item(act, CM_SHOWDIFF, IDS_M_SHOWDIFF);
    item(act, CM_VIEWFILE, IDS_M_VIEWFILE);
    item(act, CM_EDITFILE, IDS_M_EDITFILE);
    GcMenuAddSep(act);
    HMENU res = CreatePopupMenu();
    item(res, CM_USEMINE, IDS_M_USEMINE);
    item(res, CM_USETHEIRS, IDS_M_USETHEIRS);
    GcMenuAddSep(res);
    item(res, CM_MERGETOOL, IDS_M_MERGETOOL);
    item(res, CM_RESOLVE_FC, IDS_M_RESOLVE_FC);
    GcMenuAddSep(res);
    item(res, CM_MARKRESOLVED, IDS_M_MARKRESOLVED);
    item(res, CM_MARKUNRESOLVED, IDS_M_MARKUNRESOLVED);
    GcMenuAddSub(act, res, GcStr(IDS_M_RESOLVE));
    item(act, CM_CONTINUE, IDS_M_CONTINUE);
    item(act, CM_SKIP, IDS_M_SKIP);
    item(act, CM_ABORT, IDS_M_ABORT);
    GcMenuAddSep(act);
    item(act, CM_IGNORE, IDS_M_IGNORE);
    item(act, CM_STOPTRACKING, IDS_M_STOPTRACKING);
    item(act, CM_COPYPATH, IDS_M_COPYPATH);

    HMENU tools = sub(IDS_M_TOOLS);
    item(tools, CM_DETECTGIT, IDS_M_DETECTGIT);
    item(tools, CM_COMMANDLOG, IDS_M_COMMANDLOG);
    GcMenuAddSep(tools);
    item(tools, CM_OPTIONS, IDS_M_OPTIONS);

    HMENU help = sub(IDS_M_HELP); // 452: no Git Client Help - no help file exists
    item(help, CM_GITDOCS, IDS_M_GITDOCS);
    item(help, CM_LFSDOCS, IDS_M_LFSDOCS);
    GcMenuAddSep(help);
    item(help, CM_ABOUT, IDS_M_ABOUT);

    FillRecentMenu();
    if (dark)
        GcDarkMenuApply(bar);
    else
    {
        // the bar on the chrome colour, as the main window's menu and the toolbar under it
        if (MenuBarBrush != NULL)
            DeleteObject(MenuBarBrush);
        MenuBarBrush = CreateSolidBrush(GcPal().BgChrome);
        if (!GcPal().HC())
            GcLightMenuBarApply(bar, MenuBarBrush, GcPal().BgChrome, GcPal().Hover, GcPal().Text, GcPal().TbDisabledText);
    }
    MenuBar = bar;
    SetMenu(HWindow, bar);
    if (old != NULL)
    {
        GcDarkMenuRelease(old);
        DestroyMenu(old);
    }
    DrawMenuBar(HWindow);
}

void CGcFrame::FillRecentMenu()
{
    if (RecentMenu == NULL)
        return;
    GcDarkMenuRelease(RecentMenu); // the paint data of the dark items goes with them
    while (GetMenuItemCount(RecentMenu) > 0)
        DeleteMenu(RecentMenu, 0, MF_BYPOSITION);
    CGcConfig cfg = GcConfigGet();
    int n = 0;
    for (const CGcRepoSettings& r : cfg.Recent)
    {
        if (n >= GC_RECENT_MAX)
            break;
        std::wstring t = (n < 9 ? L"&" + std::to_wstring(n + 1) + L"  " : L"    ") + r.Path;
        // an ampersand in a path is shown, not taken for a mnemonic
        std::wstring esc;
        for (size_t i = 0; i < t.size(); i++)
        {
            if (t[i] == L'&' && i > 1)
                esc += L"&&";
            else
                esc += t[i];
        }
        GcMenuAdd(RecentMenu, CM_RECENT0 + n, esc);
        n++;
    }
    if (n == 0)
        GcMenuAdd(RecentMenu, 0, GcStr(IDS_M_RECENT_EMPTY), false);
}

// sets the items' states; returns whether any item of 'm' (or of its submenus) is enabled - 452:
// a submenu whose items are all disabled is disabled too (Git LFS, Resolve Conflicts on the "New
// Tab" page and in the empty window led to a list of grayed items)
static bool GcUpdateMenuItems(CGcFrame* f, HMENU m)
{
    bool any = false;
    int n = GetMenuItemCount(m);
    for (int i = 0; i < n; i++)
    {
        MENUITEMINFOW mi = {sizeof(mi)};
        mi.fMask = MIIM_ID | MIIM_SUBMENU | MIIM_FTYPE | MIIM_STATE;
        if (!GetMenuItemInfoW(m, i, TRUE, &mi))
            continue;
        if (mi.fType & MFT_SEPARATOR)
            continue;
        if (mi.hSubMenu != NULL)
        {
            // File > Recent Repositories is filled only when it opens (another window may have
            // added an entry meanwhile): it stays enabled and shows "(empty)" itself (review 452)
            bool on = mi.hSubMenu == f->RecentMenu || GcUpdateMenuItems(f, mi.hSubMenu);
            EnableMenuItem(m, i, MF_BYPOSITION | (on ? MF_ENABLED : MF_GRAYED));
            any = any || on;
            continue;
        }
        if (mi.wID < CM_NEWTAB || mi.wID >= 0xF000)
        {
            // an item of a context menu's own numbering (1, 2, 100 + i, or 0) or a system command
            // (SC_*, 0xF000 and up): its code set the
            // state itself - the frame's command of the same number is another one (review 452:
            // the commit options' "skip hooks" was enabled again for an untrusted repository)
            any = any || (mi.fState & MFS_DISABLED) == 0;
            continue;
        }
        bool on = f->CmdEnabled((int)mi.wID);
        EnableMenuItem(m, i, MF_BYPOSITION | (on ? MF_ENABLED : MF_GRAYED));
        any = any || on;
        int c = f->CmdChecked((int)mi.wID);
        if (c >= 0)
            CheckMenuItem(m, i, MF_BYPOSITION | (c ? MF_CHECKED : MF_UNCHECKED));
    }
    return any;
}

void CGcFrame::UpdateMenu(HMENU popup)
{
    if (popup == RecentMenu)
    {
        FillRecentMenu();
        if (GcPal().Dark())
            GcDarkMenuApplyPopup(RecentMenu);
        return;
    }
    // the undo item names the operation (in Dark too: the item draws its own text)
    CGcTabRepo* repo = Repo();
    std::wstring name;
    if (GetMenuState(popup, CM_UNDO, MF_BYCOMMAND) != (UINT)-1)
    {
        std::wstring t = repo != nullptr && GcCanUndo(repo, &name) && !name.empty() ? GcFormatStr(IDS_M_UNDO_NAMED, name.c_str())
                                                                                    : GcStr(IDS_M_UNDO);
        if (!GcDarkMenuSetItemText(popup, CM_UNDO, t))
        {
            MENUITEMINFOW mi = {sizeof(mi)};
            mi.fMask = MIIM_STRING;
            mi.dwTypeData = &t[0];
            SetMenuItemInfoW(popup, CM_UNDO, FALSE, &mi);
        }
    }
    GcUpdateMenuItems(this, popup);
}

// ---------------------------------------------------------------------------
// toolbar

void CGcFrame::UpdateToolbar()
{
    CGcTabRepo* repo = Repo();
    for (CGcToolButton& b : Toolbar.Buttons)
    {
        b.Enabled = CmdEnabled(b.Id, true);
        b.Badge = 0;
        b.BadgeKind = 0;
        if (repo != nullptr)
        {
            if (b.Id == CM_PULL && repo->Behind > 0)
            {
                b.Badge = repo->Behind;
                b.BadgeKind = 2;
            }
            else if (b.Id == CM_PUSH && repo->Ahead > 0)
            {
                b.Badge = repo->Ahead;
                b.BadgeKind = 1;
            }
            else if (b.Id == CM_COMMIT && repo->StatusValid)
            {
                int n = 0;
                for (const CSalGitStatusEntry& e : repo->Status.Entries)
                    if (e.Kind != sgskIgnored)
                        n++;
                b.Badge = n;
            }
        }
    }
    Toolbar.Relayout();
    Toolbar.Invalidate();
}

void CGcFrame::ContextMenuToolbar(POINT screen)
{
    POINT pt = screen;
    if (screen.x == -1 && screen.y == -1)
    {
        RECT r;
        GetWindowRect(Toolbar.HWindow, &r);
        pt = {r.left + 8, r.bottom};
        screen = pt;
    }
    else
        ScreenToClient(Toolbar.HWindow, &pt);
    int over = -1;
    for (size_t i = 0; i < Toolbar.Buttons.size(); i++)
        if (!Toolbar.Buttons[i].Hidden && !Toolbar.Buttons[i].Folded && PtInRect(&Toolbar.Buttons[i].Rect, pt))
            over = (int)i;
    HMENU m = CreatePopupMenu();
    if (over >= 0)
        GcMenuAdd(m, CM_TB_HIDE, GcFormatStr(IDS_M_HIDEBUTTON, Toolbar.Buttons[over].Label.c_str()));
    GcMenuAdd(m, CM_TB_SHOWALL, GcStr(IDS_M_SHOWALLBUTTONS), GcConfigGet().Options.ToolbarHidden != 0);
    GcMenuAddSep(m);
    GcMenuAdd(m, CM_TBLABELS, GcStr(IDS_M_TBLABELS), true, GcConfigGet().Window.ToolbarLabels != FALSE);
    int cmd = GcTrackMenu(m, HWindow, screen.x, screen.y);
    DestroyMenu(m);
    if (cmd == CM_TB_HIDE && over >= 0)
    {
        Toolbar.Buttons[over].Hidden = true;
        DWORD bits = 0;
        for (size_t i = 0; i < Toolbar.Buttons.size(); i++)
            if (Toolbar.Buttons[i].Hidden)
                bits |= 1u << i;
        GcConfigChange([&](CGcConfig& c)
                       { c.Options.ToolbarHidden = bits; });
        UpdateToolbar();
    }
    else if (cmd == CM_TB_SHOWALL)
    {
        for (CGcToolButton& b : Toolbar.Buttons)
            b.Hidden = false;
        GcConfigChange([&](CGcConfig& c)
                       { c.Options.ToolbarHidden = 0; });
        UpdateToolbar();
    }
    else if (cmd != 0)
        OnCommand(cmd, NULL, 0);
}

// ---------------------------------------------------------------------------
// edits of the window

void CGcFrame::SetCommitText(const WCHAR* text)
{
    if (CommitEdit == NULL)
        return;
    SetWindowTextW(CommitEdit, text);
    OnEditNotify(IDW_COMMITEDIT, EN_CHANGE, CommitEdit);
}

void CGcFrame::OnEditNotify(int id, int code, HWND h)
{
    if (code != EN_CHANGE)
        return;
    switch (id)
    {
    case IDW_SIDEFILTER:
        Sidebar.Rebuild();
        break;
    case IDW_AUTHOR:
    case IDW_MESSAGEFILTER:
        SetTimer(HWindow, 2, 500, NULL);
        break;
    case IDW_COMMITEDIT:
        UpdateRuler();
        if (CommitHasSummary() != CommitSummaryShown)
            UpdateCommitBar();
        break;
    }
}

void CGcFrame::ApplyHistoryFilters()
{
    auto text = [](HWND e)
    {
        int len = GetWindowTextLengthW(e);
        std::wstring t(len, L'\0');
        if (len > 0)
            GetWindowTextW(e, &t[0], len + 1);
        return GcU8(t);
    };
    std::string a = text(History.AuthorEdit), m = text(History.MessageEdit);
    if (a == History.AuthorFilter && m == History.MessageFilter)
        return;
    History.AuthorFilter = a;
    History.MessageFilter = m;
    CGcTabRepo* repo = Repo();
    if (repo != nullptr)
        LoadHistory(repo);
}

void CGcFrame::JumpTo(const std::wstring& what)
{
    CGcTabRepo* repo = Repo();
    if (repo == nullptr || what.empty())
        return;
    std::string w = GcU8(what);
    // a loaded commit by SHA prefix first (no Git call)
    if (w.size() >= 4 && w.find_first_not_of("0123456789abcdefABCDEF") == std::string::npos)
    {
        std::string lw = SalGitLower(w);
        for (const CSalGitLogRecord& r : repo->Commits)
            if (r.Oid.compare(0, lw.size(), lw) == 0)
            {
                NavigateTo(r.Oid);
                SetFocus(History.List.HWindow);
                return;
            }
    }
    CGcRepoCtx ctx = repo->Ctx();
    auto oid = std::make_shared<std::string>();
    int id = repo->Id;
    GcAsyncSay(
        HWindow,
        [ctx, w, oid]()
        {
            if (!w.empty() && w[0] == '-')
                return; // never an option
            CGcResult r = GcRun(ctx.Make({L"rev-parse", L"--verify", L"--quiet", L"--end-of-options", GcW(w) + L"^{commit}"}));
            if (r.Ok())
                *oid = SalGitTrimEol(r.Out);
        },
        [this, oid, what, id]()
        {
            CGcTabRepo* repo = TabById(id);
            if (repo == nullptr || repo != Repo())
                return;
            if (oid->empty())
            {
                ShowInfo(GcFormatStr(IDS_H_NOTFOUND, what.c_str()));
                return;
            }
            NavigateTo(*oid);
            SetFocus(History.List.HWindow);
        },
        [this](const std::wstring& t)
        { ShowInfo(t); });
}

// ---------------------------------------------------------------------------
// the start panel: the "New Tab" page (452; 459: the only place it is shown)

static bool GcWelcomeIsRecent(int cmd)
{
    return cmd >= CM_W_RECENT0 && cmd < CM_W_RECENT0 + GC_RECENT_MAX;
}

HWND CGcWelcome::Create(HWND parent, int id)
{
    CGcWnd::Create(L"TandemGitClientWidget", WS_CHILD | WS_TABSTOP, 0, parent, id);
    Tip = GcCreateTooltip(HWindow);
    Rebuild();
    return HWindow;
}

int CGcWelcome::ItemOf(int cmd) const
{
    for (size_t i = 0; i < Items.size(); i++)
        if (Items[i].Cmd == cmd)
            return (int)i;
    return -1;
}

int CGcWelcome::RecentCount() const
{
    int n = 0;
    for (const Item& it : Items)
        if (GcWelcomeIsRecent(it.Cmd))
            n++;
    return n;
}

void CGcWelcome::Rebuild()
{
    std::vector<std::pair<int, std::wstring>> was; // (the rows before: Hot survives an unchanged list)
    for (const Item& it : Items)
        was.push_back({it.Cmd, it.Path + L"|" + it.Sub});
    Items.clear();
    // 452: on a page shown for a folder the actions say that they start from it (the focus is
    // set by ShowPage: Create - the old "not a repository" box's default - for a new folder)
    std::wstring folder = Frame != nullptr && Frame->PageActive() ? Frame->Page.Folder : std::wstring();
    bool here = !folder.empty();
    // the panel's own commands (452): a choice made here knows it was made on the panel
    Items.push_back({CM_B_WELCOME_OPEN, IDR_GCI_FOLDER, GcStr(IDS_W_OPEN), GcStr(here ? IDS_W_OPENSUB_HERE : IDS_W_OPENSUB), {}});
    Items.push_back({CM_B_WELCOME_CLONE, IDR_GCI_FETCH, GcStr(IDS_W_CLONE), GcStr(here ? IDS_W_CLONESUB_HERE : IDS_W_CLONESUB), {}});
    Items.push_back({CM_B_WELCOME_INIT, IDR_GCI_ADD, GcStr(IDS_W_INIT), GcStr(here ? IDS_W_INITSUB_HERE : IDS_W_INITSUB), {}});
    if (folder != ShownFolder)
    {
        ShownFolder = folder;
        KeepTop = -1;
    }
    CGcConfig cfg = GcConfigGet();
    int n = 0;
    for (const CGcRepoSettings& r : cfg.Recent)
    {
        if (n >= 8)
            break;
        std::wstring name = r.Path;
        size_t s = name.find_last_of(L'\\');
        if (s != std::wstring::npos && s + 1 < name.size())
            name = name.substr(s + 1);
        Item it = {CM_W_RECENT0 + n, IDR_GCI_REPO, name, r.Path, {}};
        it.Path = r.Path;
        it.Identity = r.Identity;
        it.Open = Frame != nullptr && Frame->TabOfRepo(r.Identity, r.Path) >= 0;
        Items.push_back(it);
        n++;
    }
    if (Focus >= (int)Items.size())
        Focus = (int)Items.size() - 1;
    if (Focus < 0)
        Focus = 0;
    // the items moved: the row under the mouse is found again by the next mouse move (a click
    // hit-tests its own point - never the row that was hot before a removal); an unchanged list
    // (a background tab finished, the strip was laid out again) keeps the hover and the press
    bool same = was.size() == Items.size();
    for (size_t i = 0; same && i < Items.size(); i++)
        same = was[i].first == Items[i].Cmd && was[i].second == Items[i].Path + L"|" + Items[i].Sub;
    if (!same)
    {
        Hot = -1;
        Pressed = -1;
    }
    if (HWindow != NULL && Frame != nullptr)
    {
        UpdateText();
        SetPropW(Frame->HWindow, L"TcGit.WelcomeItems", (HANDLE)(INT_PTR)Items.size());
        SetPropW(Frame->HWindow, L"TcGit.RecentCount", (HANDLE)(INT_PTR)n);
        SetPropW(Frame->HWindow, L"TcGit.WelcomeFocus", (HANDLE)(INT_PTR)Focus);
    }
    Invalidate();
}

// 452: the panel is painted by the program - its window text is what a screen reader reads: the
// focused item first (read again on every move), then the heading and the folder line
void CGcWelcome::UpdateText()
{
    if (HWindow == NULL || Frame == nullptr)
        return;
    std::wstring text;
    if (Focus >= 0 && Focus < (int)Items.size())
    {
        const Item& it = Items[Focus];
        text = it.Text + L", " + it.Sub;
        if (it.Open)
            text += L", " + GcStr(IDS_W_OPENINTAB);
    }
    text += L"\n" + GcStr(IDS_L_NEWTAB_HEADING); // (459: one heading - the panel is shown only on the page)
    if (!ShownFolder.empty())
        text += L"\n" + GcFormatStr(IDS_E_NOTREPO, ShownFolder.c_str());
    int len = GetWindowTextLengthW(HWindow);
    std::wstring old(len + 1, L'\0');
    old.resize(GetWindowTextW(HWindow, &old[0], len + 1));
    if (old == text)
        return;
    SetWindowTextW(HWindow, text.c_str());
    if (GetFocus() == HWindow)
        NotifyWinEvent(EVENT_OBJECT_NAMECHANGE, HWindow, OBJID_CLIENT, CHILDID_SELF);
}

void CGcWelcome::MoveFocus(int item)
{
    if (item < 0 || item >= (int)Items.size() || item == Focus)
        return;
    Focus = item;
    if (Frame != nullptr)
        SetPropW(Frame->HWindow, L"TcGit.WelcomeFocus", (HANDLE)(INT_PTR)Focus);
    UpdateText();
    Invalidate();
}

void CGcWelcome::Paint(HDC dc)
{
    const CGcPalette& p = GcPal();
    UINT dpi = Dpi();
    const CGcFonts& f = GcFonts(dpi);
    RECT c;
    GetClientRect(HWindow, &c);
    GcFill(dc, c, p.BgContent);
    int w = (std::min)((int)c.right - Dip(48), TextDip(520));
    int x = (c.right - w) / 2;
    int rowH = RowDip(52, 2);
    int recent = RecentCount();
    // 452: the page shown for a folder that is not inside a repository names it right under the
    // heading (the reason the page is shown) in place of the hint
    const std::wstring& folder = ShownFolder;
    int total = RowDip(40, 2) + (folder.empty() ? RowDip(52, 2) : RowDip(36)) + 3 * rowH + (recent > 0 ? RowDip(40) + recent * rowH : 0);
    int y = (std::max)(Dip(24), ((int)c.bottom - total) / 2);
    if (KeepTop >= 0 && KeepTop + total <= (int)c.bottom) // (after a removal: the rows do not jump)
        y = KeepTop;
    LastTop = y;
    RECT tr = {x, y, x + w, y + RowDip(40, 2)};
    GcText(dc, GcStr(IDS_L_NEWTAB_HEADING), tr, p.Text, f.Big);
    y += RowDip(40, 2);
    if (!folder.empty())
    {
        // (aligned with the rows: the icon centred on theirs, the text where their text starts)
        int is = Dip(16);
        FolderRect = {x, y, x + w, y + RowDip(24)};
        GcDrawIcon(dc, IDR_GCI_INFO, x + Dip(16), y + (RowDip(24) - is) / 2, is);
        RECT lr = {x + Dip(48), y, x + w - Dip(12), y + RowDip(24)};
        std::wstring line = GcFormatStr(IDS_E_NOTREPO, folder.c_str());
        FolderCut = GcTextWidth(dc, line, f.Normal) > lr.right - lr.left;
        GcText(dc, line, lr, p.Text, f.Normal, DT_LEFT | DT_PATH_ELLIPSIS);
        y += RowDip(36);
    }
    else
    {
        FolderRect = {0, 0, 0, 0};
        FolderCut = false;
        RECT hr = {x, y, x + w, y + RowDip(40, 2)};
        GcText(dc, GcStr(IDS_L_NEWTAB_HINT), hr, p.Text2, f.Normal, DT_LEFT | DT_TOP | DT_WORDBREAK);
        y += RowDip(52, 2);
    }
    bool focus = GetFocus() == HWindow;
    for (size_t i = 0; i < Items.size(); i++)
    {
        Item& it = Items[i];
        bool isRecent = GcWelcomeIsRecent(it.Cmd);
        if (isRecent && (i == 0 || !GcWelcomeIsRecent(Items[i - 1].Cmd)))
        {
            y += Dip(12);
            RECT sr = {x, y, x + w, y + RowDip(24)};
            GcText(dc, GcStr(IDS_W_RECENT), sr, p.Section, f.Small);
            y += RowDip(28);
        }
        it.Rect = {x, y, x + w, y + rowH - Dip(4)};
        bool hot = (int)i == Hot;
        bool foc = focus && (int)i == Focus;
        if (hot || foc)
            GcRoundRect(dc, it.Rect, Dip(6), hot ? p.Hover : p.BgContent, foc ? p.FocusRing : p.Hover, foc);
        int is = Dip(24);
        GcDrawIcon(dc, it.IconId, x + Dip(12), y + (rowH - Dip(4) - is) / 2, is);
        RECT t1 = {x + Dip(48), y + Dip(6), x + w - Dip(12), y + Dip(6) + f.NormalH + Dip(2)};
        GcText(dc, it.Text, t1, isRecent ? p.Text : p.Link, f.Bold);
        RECT t2 = {x + Dip(48), t1.bottom + Dip(2), x + w - Dip(12), y + rowH - Dip(6)};
        if (it.Open) // 452: open in a tab of this window - why Remove from List is off
        {
            std::wstring badge = GcStr(IDS_W_OPENINTAB);
            int bw = GcTextWidth(dc, badge, f.Normal);
            RECT br = {t2.right - bw, t2.top, t2.right, t2.bottom};
            GcText(dc, badge, br, p.Text2, f.Normal, DT_RIGHT);
            t2.right -= bw + Dip(12);
        }
        it.Cut = GcTextWidth(dc, it.Sub, f.Normal) > t2.right - t2.left;
        GcText(dc, it.Sub, t2, p.Text2, f.Normal, DT_LEFT | DT_PATH_ELLIPSIS);
        y += rowH;
    }
    UpdateTips();
}

// tooltips with the whole text on the folder line and the rows whose second line was shortened
// (a recent item's path in the middle); set again only when a rectangle or a text changed (re-adding a tool hides it)
void CGcWelcome::UpdateTips()
{
    if (Tip == NULL)
        return;
    std::wstring key;
    std::vector<std::pair<RECT, std::wstring>> tips;
    if (!IsRectEmpty(&FolderRect) && FolderCut)
        tips.push_back({FolderRect, ShownFolder});
    for (const Item& it : Items)
        if (it.Cut) // (an action's subtitle too: a long translation - review 452)
            tips.push_back({it.Rect, GcWelcomeIsRecent(it.Cmd) ? it.Path : it.Sub});
    for (auto& t : tips)
        key += std::to_wstring(t.first.left) + L"," + std::to_wstring(t.first.top) + L"," + std::to_wstring(t.first.right) + L"," +
               std::to_wstring(t.first.bottom) + L"|" + t.second + L"\n";
    if (key == TipKey)
        return;
    TipKey = key;
    for (UINT_PTR id = 1; id <= TipCount; id++)
        GcSetTooltip(Tip, HWindow, RECT{0, 0, 0, 0}, std::wstring(), id); // removes it
    TipCount = (UINT_PTR)tips.size();
    for (size_t i = 0; i < tips.size(); i++)
        GcSetTooltip(Tip, HWindow, tips[i].first, tips[i].second, i + 1);
}

void CGcWelcome::ContextMenu(int item, POINT screen)
{
    if (item < 0 || item >= (int)Items.size() || !GcWelcomeIsRecent(Items[item].Cmd))
        return;
    MoveFocus(item);
    std::wstring path = Items[item].Path; // (a restore ending under the menu rebuilds the items)
    HMENU m = CreatePopupMenu();
    // an open repository keeps (and saves) its settings: removing its entry would not last (the
    // frame's WM_INITMENUPOPUP sets the same state again: CmdEnabled -> CanRemoveFocused)
    GcMenuAdd(m, CM_W_REMOVERECENT, GcStr(IDS_W_REMOVERECENT), !Items[item].Open);
    int cmd = GcTrackMenu(m, Frame->HWindow, screen.x, screen.y);
    DestroyMenu(m);
    if (cmd != CM_W_REMOVERECENT)
        return;
    // the entry the menu was opened for, wherever it is now (review 452)
    for (size_t i = 0; i < Items.size(); i++)
        if (GcWelcomeIsRecent(Items[i].Cmd) && Items[i].Path == path)
        {
            RemoveItem((int)i);
            return;
        }
    MessageBeep(MB_OK); // gone meanwhile
}

bool CGcWelcome::CanRemoveFocused() const
{
    return Focus >= 0 && Focus < (int)Items.size() && GcWelcomeIsRecent(Items[Focus].Cmd) && !Items[Focus].Open;
}

void CGcWelcome::RemoveFocused()
{
    if (Focus >= 0 && Focus < (int)Items.size() && GcWelcomeIsRecent(Items[Focus].Cmd))
        RemoveItem(Focus);
    else
        MessageBeep(MB_OK);
}

void CGcWelcome::RemoveItem(int item)
{
    if (item < 0 || item >= (int)Items.size() || !GcWelcomeIsRecent(Items[item].Cmd))
        return;
    int first = ItemOf(CM_W_RECENT0);
    int r = item - first;
    Item it = Items[item];
    if (it.Open || !Frame->ForgetRecent(it.Path, it.Identity))
    {
        MessageBeep(MB_OK); // refused: open in a tab of this window (or gone already)
        Rebuild();
        return;
    }
    int top = LastTop;
    Rebuild();
    KeepTop = IsWindowVisible(HWindow) ? top : -1; // the rows stay where they were (the list re-centres only after a resize)
    // the next recent item, else the previous one, else the last action (the list may show one
    // more entry now - the ninth moved up)
    int next = SalGitFocusAfterRemove(r, RecentCount() + 1);
    MoveFocus(next < 0 ? first - 1 : first + next);
    Invalidate();
}

LRESULT CGcWelcome::WndProc(UINT msg, WPARAM wParam, LPARAM lParam)
{
    switch (msg)
    {
    case WM_PAINT:
    {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(HWindow, &ps);
        RECT c;
        GetClientRect(HWindow, &c);
        {
            CGcBuffer buf(HWindow, dc, c);
            Paint(buf.DC());
        }
        EndPaint(HWindow, &ps);
        return 0;
    }
    case WM_SIZE:
        KeepTop = -1;
        Invalidate();
        return 0;
    case WM_SHOWWINDOW:
        if (!wParam)
        {
            KeepTop = -1;
            Pressed = -1; // (a press held while the page closed by the keyboard runs nothing)
            if (GetCapture() == HWindow)
                ReleaseCapture();
        }
        break;
    case WM_MOUSEMOVE:
    {
        POINT pt = {GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
        int hot = -1;
        for (size_t i = 0; i < Items.size(); i++)
            if (PtInRect(&Items[i].Rect, pt))
                hot = (int)i;
        if (hot != Hot)
        {
            Hot = hot;
            Invalidate();
        }
        SetCursor(LoadCursor(NULL, hot >= 0 ? IDC_HAND : IDC_ARROW));
        if (!Tracking)
        {
            GcTrackLeave(HWindow);
            Tracking = true;
        }
        return 0;
    }
    case WM_SETCURSOR:
        if (LOWORD(lParam) == HTCLIENT)
            return TRUE;
        break;
    case WM_MOUSELEAVE:
        Tracking = false;
        Hot = -1;
        Invalidate();
        return 0;
    case WM_LBUTTONUP:
    {
        // 452: a row runs only when the button went down and up on it (a release after a double
        // click on the title bar, or after a drag from another row, runs nothing); the row is
        // found at this point (a row that was hot before a removal moved meanwhile)
        int pressed = IsWindowVisible(HWindow) ? Pressed : -1;
        Pressed = -1;
        if (GetCapture() == HWindow)
            ReleaseCapture();
        POINT pt = {GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
        for (size_t i = 0; i < Items.size(); i++)
            if (PtInRect(&Items[i].Rect, pt))
            {
                if ((int)i == pressed)
                    Frame->OnCommand(Items[i].Cmd, NULL, 0);
                break;
            }
        return 0;
    }
    case WM_CAPTURECHANGED:
        if ((HWND)lParam != HWindow)
            Pressed = -1;
        break;
    case WM_LBUTTONDOWN:
    {
        SetFocus(HWindow);
        POINT pt = {GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
        Pressed = -1;
        for (size_t i = 0; i < Items.size(); i++)
            if (PtInRect(&Items[i].Rect, pt))
                Pressed = (int)i;
        if (Pressed >= 0)
            SetCapture(HWindow);
        return 0;
    }
    case WM_RBUTTONDOWN:
        SetFocus(HWindow);
        return 0;
    case WM_CONTEXTMENU: // 452: Remove from List on a recent item (mouse: the one under it,
    {                    // keyboard: the focused one)
        POINT pt = {GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
        int item = -1;
        if (GET_X_LPARAM(lParam) == -1 && GET_Y_LPARAM(lParam) == -1) // (the keyboard; x64-safe)
        {
            item = Focus;
            if (item >= 0 && item < (int)Items.size())
            {
                pt = {Items[item].Rect.left + Dip(48), Items[item].Rect.bottom};
                ClientToScreen(HWindow, &pt);
            }
        }
        else
        {
            POINT cp = pt;
            ScreenToClient(HWindow, &cp);
            for (size_t i = 0; i < Items.size(); i++)
                if (PtInRect(&Items[i].Rect, cp))
                    item = (int)i;
        }
        ContextMenu(item, pt);
        return 0;
    }
    case WM_SETFOCUS:
    case WM_KILLFOCUS:
        Invalidate();
        return 0;
    case WM_GETDLGCODE:
        return DLGC_WANTARROWS;
    case WM_KEYDOWN:
        if (wParam == VK_DOWN || wParam == VK_UP)
        {
            int n = (int)Items.size();
            if (n > 0)
                MoveFocus((Focus + (wParam == VK_DOWN ? 1 : n - 1)) % n);
            return 0;
        }
        if (wParam == VK_HOME || wParam == VK_END) // 452
        {
            MoveFocus(wParam == VK_HOME ? 0 : (int)Items.size() - 1);
            return 0;
        }
        if ((wParam == VK_RETURN || wParam == VK_SPACE) && Focus >= 0 && Focus < (int)Items.size())
        {
            Frame->OnCommand(Items[Focus].Cmd, NULL, 0);
            return 0;
        }
        if (wParam == VK_DELETE && (GetKeyState(VK_CONTROL) & 0x8000) == 0 && (GetKeyState(VK_SHIFT) & 0x8000) == 0)
        {
            RemoveFocused(); // 452
            return 0;
        }
        break;
    }
    return CGcWnd::WndProc(msg, wParam, lParam);
}

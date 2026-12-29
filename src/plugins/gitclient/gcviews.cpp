// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later
//
// gcviews.cpp - the views of the Git window (contracts/ui-layout.md): the sidebar (workspace,
// branches, tags, remotes, stashes), the History list with its graph, badges and columns, the
// file lists (changed files of a commit, staged / unstaged files) and the commit details.

#include "precomp.h"
#include "gcframe.h"
#include "gccmds.h"

#include <gdiplus.h>

// ---------------------------------------------------------------------------
// helpers

static COLORREF GcRowFg(const CGcRowState& st)
{
    const CGcPalette& p = GcPal();
    if (st.Selected)
        return st.HasFocus ? p.SelFocusFg : p.SelNoFocusFg;
    return p.Text;
}

static COLORREF GcRowFg2(const CGcRowState& st)
{
    const CGcPalette& p = GcPal();
    if (st.Selected)
        return st.HasFocus ? p.SelFocusFg : p.SelNoFocusFg;
    return p.Text2;
}

// local time of a Unix time
static bool GcLocalTime(long long t, SYSTEMTIME* out)
{
    ULONGLONG v = (ULONGLONG)(t + 11644473600LL) * 10000000ULL;
    FILETIME ft = {(DWORD)(v & 0xFFFFFFFFULL), (DWORD)(v >> 32)}; // masked: /RTCc of the debug build
    SYSTEMTIME utc;
    if (!FileTimeToSystemTime(&ft, &utc))
        return false;
    return SystemTimeToTzSpecificLocalTime(NULL, &utc, out) != FALSE;
}

static std::wstring GcDateText(const SYSTEMTIME& st, bool withSeconds)
{
    WCHAR d[80], tm[80];
    d[0] = tm[0] = 0;
    GetDateFormatEx(LOCALE_NAME_USER_DEFAULT, DATE_SHORTDATE, &st, NULL, d, 80, NULL);
    GetTimeFormatEx(LOCALE_NAME_USER_DEFAULT, withSeconds ? 0 : TIME_NOSECONDS, &st, NULL, tm, 80);
    SYSTEMTIME now;
    GetLocalTime(&now);
    FILETIME a, b;
    SYSTEMTIME d1 = st, d2 = now;
    d1.wHour = d1.wMinute = d1.wSecond = d1.wMilliseconds = 0;
    d2.wHour = d2.wMinute = d2.wSecond = d2.wMilliseconds = 0;
    if (!withSeconds && SystemTimeToFileTime(&d1, &a) && SystemTimeToFileTime(&d2, &b))
    {
        ULONGLONG ua = ((ULONGLONG)a.dwHighDateTime << 32) | a.dwLowDateTime;
        ULONGLONG ub = ((ULONGLONG)b.dwHighDateTime << 32) | b.dwLowDateTime;
        ULONGLONG day = 864000000000ULL;
        if (ua == ub)
            return GcFormatStr(IDS_L_TODAY, tm);
        if (ua + day == ub)
            return GcFormatStr(IDS_L_YESTERDAY, tm);
    }
    return std::wstring(d) + L" " + tm;
}

std::wstring GcFormatUnixTime(long long t)
{
    SYSTEMTIME st;
    if (!GcLocalTime(t, &st))
        return std::wstring();
    return GcDateText(st, false);
}

// "2026-11-26T14:32:10+01:00" (strict ISO of %aI) -> the local date and time with seconds
std::wstring GcFormatIsoTime(const std::string& iso)
{
    int y, mo, d, h, mi, s;
    char sign = 'Z';
    int oh = 0, om = 0;
    if (sscanf_s(iso.c_str(), "%d-%d-%dT%d:%d:%d", &y, &mo, &d, &h, &mi, &s) != 6)
        return GcW(iso);
    size_t p = iso.find_first_of("+-Z", 19);
    if (p != std::string::npos)
    {
        sign = iso[p];
        if (sign != 'Z')
            sscanf_s(iso.c_str() + p + 1, "%d:%d", &oh, &om);
    }
    SYSTEMTIME st = {};
    st.wYear = (WORD)y;
    st.wMonth = (WORD)mo;
    st.wDay = (WORD)d;
    st.wHour = (WORD)h;
    st.wMinute = (WORD)mi;
    st.wSecond = (WORD)s;
    FILETIME ft;
    if (!SystemTimeToFileTime(&st, &ft))
        return GcW(iso);
    long long v = ((long long)ft.dwHighDateTime << 32) | ft.dwLowDateTime;
    long long off = ((long long)oh * 60 + om) * 60 * 10000000LL;
    if (sign == '+')
        v -= off;
    else if (sign == '-')
        v += off;
    ft.dwLowDateTime = (DWORD)(v & 0xFFFFFFFFLL); // masked: /RTCc of the debug build
    ft.dwHighDateTime = (DWORD)(v >> 32);
    SYSTEMTIME utc, local;
    if (!FileTimeToSystemTime(&ft, &utc) || !SystemTimeToTzSpecificLocalTime(NULL, &utc, &local))
        return GcW(iso);
    return GcDateText(local, true);
}

static CGcChip GcChipOf(CSalGitBadgeKind k)
{
    switch (k)
    {
    case sgbkHeadBranch:
        return gchHead;
    case sgbkLocal:
        return gchLocal;
    case sgbkRemote:
        return gchRemote;
    case sgbkTag:
        return gchTag;
    case sgbkStash:
        return gchStash;
    default:
        return gchDetached;
    }
}

static int GcChipIcon(CSalGitBadgeKind k, bool synced)
{
    switch (k)
    {
    case sgbkRemote:
        return IDR_GCI_REMOTE;
    case sgbkTag:
        return IDR_GCI_TAG;
    case sgbkStash:
        return IDR_GCI_STASH;
    case sgbkDetached:
        return IDR_GCI_WARNING;
    default:
        return synced ? IDR_GCI_REMOTE : IDR_GCI_BRANCH;
    }
}

// the file name and its folder of a repository-relative path ("a/b/c.txt" -> "c.txt", "a/b")
static void GcSplitPath(const std::string& path, std::wstring* name, std::wstring* folder)
{
    size_t s = path.find_last_of('/');
    if (s == std::string::npos)
    {
        *name = GcW(path);
        folder->clear();
    }
    else
    {
        *name = GcW(path.substr(s + 1));
        *folder = GcW(path.substr(0, s));
    }
}

// ---------------------------------------------------------------------------
// sidebar

static bool GcFilterMatch(const std::wstring& text, const std::wstring& filter)
{
    if (filter.empty())
        return true;
    if (text.size() < filter.size())
        return false;
    for (size_t i = 0; i + filter.size() <= text.size(); i++)
        if (CompareStringOrdinal(text.c_str() + i, (int)filter.size(), filter.c_str(), (int)filter.size(), TRUE) == CSTR_EQUAL)
            return true;
    return false;
}

// review round 4 (E-F1): a row's identity across a rebuild - the kind and the reference (a stash
// by its commit: "stash@{1}" names another stash after `git stash`)
static std::string GcSideRowKey(const CGcSidebar::Row& r)
{
    return std::to_string((int)r.Kind) + ":" + (r.Kind == CGcSidebar::srStash &&!r.Oid.empty() ? r.Oid : r.Ref);
}

// 460 probe seam: the section's place in the sidebar (0 workspace ... 4 stashes)
static int GcSideSectionIndex(int ids)
{
    switch (ids)
    {
    case IDS_SB_BRANCHES:
        return 1;
    case IDS_SB_TAGS:
        return 2;
    case IDS_SB_REMOTES:
        return 3;
    case IDS_SB_STASHES:
        return 4;
    default:
        return 0;
    }
}

void CGcSidebar::Rebuild()
{
    // review round 4 (E-F1): the focus and the selection stay on the same references - kept as row
    // numbers, a branch created above the focused one moved the focus to its neighbour, and Enter
    // switched to it (a stash added: Enter applied another stash)
    std::vector<std::string> selKeys;
    for (int i : List.Selection())
        if (i >= 0 && i < (int)Rows.size())
            selKeys.push_back(GcSideRowKey(Rows[i]));
    int oldFocus = List.FocusRow();
    std::string focusKey = oldFocus >= 0 && oldFocus < (int)Rows.size() ? GcSideRowKey(Rows[oldFocus]) : std::string();
    struct CRestore
    {
        CGcSidebar* S;
        std::vector<std::string>& SelKeys;
        std::string& FocusKey;
        int OldFocus;
        ~CRestore()
        {
            std::vector<std::string> keys;
            for (const Row& r : S->Rows)
                keys.push_back(GcSideRowKey(r));
            S->List.SetSelection(SalGitRestoreSelection(SelKeys, keys));
            if (OldFocus >= 0)
            {
                std::vector<int> f = FocusKey.empty() ? std::vector<int>() : SalGitRestoreSelection({FocusKey}, keys);
                S->List.SetFocusRow(f.empty() ? -1 : f[0], false, false);
            }
        }
    } restore{this, selKeys, focusKey, oldFocus};
    Rows.clear();
    CGcTabRepo* repo = Frame->Repo();
    if (repo == nullptr)
    {
        List.Reset();
        SetPropW(Frame->HWindow, L"TcGit.SideFold", (HANDLE)0); // (460 probe seam)
        return;
    }
    std::wstring filter;
    if (Filter != NULL)
    {
        int len = GetWindowTextLengthW(Filter);
        filter.resize(len);
        if (len > 0)
            GetWindowTextW(Filter, &filter[0], len + 1);
    }
    bool filtering = !filter.empty(); // (Filtering() says the same for the click and key handlers)
    auto collapsed = [&](const std::string& key)
    { return !filtering && repo->SidebarCollapsed.count(key) != 0; };
    auto section = [&](int ids, const char* key, int count)
    {
        Row r;
        r.Kind = srSection;
        r.Section = ids;
        r.Text = GcStr(ids);
        r.Ref = std::string("S:") + key;
        // an empty section shows collapsed (nothing to expand); the others follow the user's choice
        r.Collapsed = count == 0 || collapsed(r.Ref);
        r.Count = count;
        Rows.push_back(r);
        return !r.Collapsed;
    };
    // WORKSPACE
    if (section(IDS_SB_WORKSPACE, "workspace", -1))
    {
        if (!repo->IsBare())
        {
            Row fs;
            fs.Kind = srFileStatus;
            fs.Text = GcStr(IDS_SB_FILESTATUS);
            fs.Indent = 1;
            fs.Count = repo->StatusValid ? (int)repo->Status.Entries.size() : 0;
            Rows.push_back(fs);
        }
        Row h;
        h.Kind = srHistory;
        h.Text = GcStr(IDS_SB_HISTORY);
        h.Indent = 1;
        Rows.push_back(h);
    }
    // the filter of the ref sections below it
    Row fr;
    fr.Kind = srFilter;
    fr.Ref = "F:";
    Rows.push_back(fr);
    // BRANCHES (folders "a/b" nested)
    std::vector<const CSalGitRef*> locals, tags, remotes;
    for (const CSalGitRef& r : repo->Refs)
    {
        if (r.Kind == sgrkLocal)
            locals.push_back(&r);
        else if (r.Kind == sgrkTag)
            tags.push_back(&r);
        else if (r.Kind == sgrkRemote && !SalGitIsRemoteHeadRef(r))
            remotes.push_back(&r);
    }
    auto byName = [](const CSalGitRef* a, const CSalGitRef* b)
    {
        return SalNameOrderCompareCI(a->Name.c_str(), (int)a->Name.size(), b->Name.c_str(), (int)b->Name.size()) < 0;
    };
    std::sort(locals.begin(), locals.end(), byName);
    std::sort(remotes.begin(), remotes.end(), byName);
    // tags: newest version first is what people look for; Git's name order reversed is close enough
    std::sort(tags.begin(), tags.end(), [&](const CSalGitRef* a, const CSalGitRef* b)
              { return byName(b, a); });
    if (section(IDS_SB_BRANCHES, "branches", (int)locals.size()))
    {
        if (repo->HeadBranch.empty() && !repo->HeadOid.empty())
        {
            Row d;
            d.Kind = srBranch;
            d.Text = GcStr(IDS_SB_DETACHED);
            d.Ref = "HEAD";
            d.Indent = 1;
            d.Current = true;
            Rows.push_back(d);
        }
        std::vector<std::string> openFolders; // the folder chain of the previous branch
        for (const CSalGitRef* r : locals)
        {
            std::wstring name = GcW(r->Name);
            if (filtering && !GcFilterMatch(name, filter))
                continue;
            std::vector<std::string> parts = SalGitSplit(r->Name, '/');
            std::string folder;
            bool hidden = false;
            size_t depth = 0;
            for (size_t i = 0; i + 1 < parts.size(); i++)
            {
                folder += (folder.empty() ? "" : "/") + parts[i];
                if (!hidden && (depth >= openFolders.size() || openFolders[depth] != folder))
                {
                    openFolders.resize(depth);
                    openFolders.push_back(folder);
                    Row f;
                    f.Kind = srBranchFolder;
                    f.Text = GcW(parts[i]);
                    f.Ref = "F:" + folder;
                    f.Indent = 1 + (int)depth;
                    f.Collapsed = collapsed(f.Ref);
                    Rows.push_back(f);
                }
                depth++;
                if (collapsed("F:" + folder))
                    hidden = true;
            }
            if (parts.size() == 1)
                openFolders.clear();
            else
                openFolders.resize((std::min)(openFolders.size(), parts.size() - 1));
            if (hidden)
                continue;
            Row b;
            b.Kind = srBranch;
            b.Text = GcW(parts.back());
            b.Ref = r->FullName;
            b.Indent = 1 + (int)(parts.size() - 1);
            b.Current = r->IsHead;
            b.Ahead = r->Ahead;
            b.Behind = r->Behind;
            Rows.push_back(b);
        }
    }
    if (section(IDS_SB_TAGS, "tags", (int)tags.size()))
    {
        for (const CSalGitRef* r : tags)
        {
            std::wstring name = GcW(r->Name);
            if (filtering && !GcFilterMatch(name, filter))
                continue;
            Row t;
            t.Kind = srTag;
            t.Text = name;
            t.Ref = r->FullName;
            t.Indent = 1;
            Rows.push_back(t);
        }
    }
    // REMOTES: remote -> its branches
    std::vector<std::string> remoteNames;
    for (const CSalGitRef* r : remotes)
    {
        size_t s = r->Name.find('/');
        std::string rn = s == std::string::npos ? r->Name : r->Name.substr(0, s);
        if (std::find(remoteNames.begin(), remoteNames.end(), rn) == remoteNames.end())
            remoteNames.push_back(rn);
    }
    if (section(IDS_SB_REMOTES, "remotes", (int)remoteNames.size()))
    {
        for (const std::string& rn : remoteNames)
        {
            Row rr;
            rr.Kind = srRemote;
            rr.Text = GcW(rn);
            rr.Ref = "R:" + rn;
            rr.Indent = 1;
            rr.Collapsed = collapsed(rr.Ref) && !filtering;
            bool any = false;
            size_t at = Rows.size();
            Rows.push_back(rr);
            if (rr.Collapsed)
                continue;
            for (const CSalGitRef* r : remotes)
            {
                if (r->Name.compare(0, rn.size() + 1, rn + "/") != 0)
                    continue;
                std::wstring name = GcW(r->Name.substr(rn.size() + 1));
                if (filtering && !GcFilterMatch(name, filter))
                    continue;
                Row b;
                b.Kind = srRemoteBranch;
                b.Text = name;
                b.Ref = r->FullName;
                b.Indent = 2;
                Rows.push_back(b);
                any = true;
            }
            if (filtering && !any)
                Rows.erase(Rows.begin() + at);
        }
    }
    if (section(IDS_SB_STASHES, "stashes", (int)repo->Stashes.size()))
    {
        for (const CSalGitStash& s : repo->Stashes)
        {
            std::wstring msg = GcW(s.Message);
            if (filtering && !GcFilterMatch(msg, filter))
                continue;
            Row r;
            r.Kind = srStash;
            r.Text = msg.empty() ? GcW(s.Ref) : msg;
            r.Ref = s.Ref;
            r.Oid = s.Oid;
            r.Indent = 1;
            Rows.push_back(r);
        }
    }
    List.Reset();
    // 460 probe seam: the folds as shown - bit per collapsed section (workspace, branches, tags,
    // remotes, stashes) and, from bit 8, the count of collapsed folders and remotes
    INT_PTR fold = 0;
    for (const Row& r : Rows)
        if (r.Collapsed)
            fold += r.Kind == srSection ? ((INT_PTR)1 << GcSideSectionIndex(r.Section)) : ((INT_PTR)1 << 8);
    SetPropW(Frame->HWindow, L"TcGit.SideFold", (HANDLE)fold);
}

void CGcSidebar::ListPaintRow(CGcList* l, HDC dc, int row, const RECT& r, const CGcRowState& stIn)
{
    if (row < 0 || row >= (int)Rows.size())
        return;
    const Row& w = Rows[row];
    const CGcPalette& p = GcPal();
    UINT dpi = l->Dpi();
    const CGcFonts& f = GcFonts(dpi);
    CGcTabRepo* repo = Frame->Repo();
    CGcRowState st = stIn;
    // the workspace rows show the current view as selected
    if (w.Kind == srFileStatus || w.Kind == srHistory)
    {
        // the current view: an accent mark at the left, not a second selection (V2-10)
        bool cur = repo != nullptr && repo->View == (w.Kind == srFileStatus ? 0 : 1);
        if (cur)
        {
            int mh = GcDip(16, dpi);
            RECT mr = {r.left + GcDip(2, dpi), r.top + (r.bottom - r.top - mh) / 2, r.left + GcDip(5, dpi), 0};
            mr.bottom = mr.top + mh;
            GcRoundRect(dc, mr, GcDip(2, dpi), p.Accent, p.Accent, true);
        }
    }
    if (w.Kind == srFilter)
    {
        // the frame of the filter field (the edit lies inside it)
        int h = (r.bottom - r.top) - GcDip(2, dpi);
        RECT box = {r.left + GcDip(8, dpi), r.top + (r.bottom - r.top - h) / 2, r.right - GcDip(8, dpi), 0};
        box.bottom = box.top + h;
        GcRoundRect(dc, box, GcDip(4, dpi), p.BgInput, GetFocus() == Filter ? p.Accent : p.Line, true);
        return;
    }
    int x = r.left + GcDip(8 + 14 * w.Indent, dpi);
    int icon = GcDip(16, dpi);
    int iy = r.top + (r.bottom - r.top - icon) / 2;
    if (w.Kind == srSection)
    {
        // chevron + small caps header
        int cx = r.left + GcDip(6, dpi);
        int cy = (r.top + r.bottom) / 2;
        int a = GcDip(3, dpi);
        HPEN pen = CreatePen(PS_SOLID, (std::max)(1, GcDip(1, dpi)), p.Section);
        HGDIOBJ old = SelectObject(dc, pen);
        if (w.Collapsed)
        {
            POINT pts[3] = {{cx + a / 2, cy - a - 1}, {cx + a + a / 2, cy}, {cx + a / 2, cy + a + 1}};
            Polyline(dc, pts, 3);
        }
        else
        {
            POINT pts[3] = {{cx, cy - a / 2}, {cx + a + 1, cy + a / 2 + 1}, {cx + 2 * a + 2, cy - a / 2}};
            Polyline(dc, pts, 3);
        }
        SelectObject(dc, old);
        DeleteObject(pen);
        RECT tr = {r.left + GcDip(18, dpi), r.top, r.right - GcDip(8, dpi), r.bottom};
        GcText(dc, w.Text, tr, st.Selected ? GcRowFg(st) : p.Section, f.Small);
        return;
    }
    int iconId = 0;
    switch (w.Kind)
    {
    case srFileStatus:
        iconId = IDR_GCI_FILESTATUS;
        break;
    case srHistory:
        iconId = IDR_GCI_HISTORY;
        break;
    case srBranchFolder:
        iconId = IDR_GCI_FOLDER;
        break;
    case srBranch:
    case srRemoteBranch:
        iconId = IDR_GCI_BRANCH;
        break;
    case srTag:
        iconId = IDR_GCI_TAG;
        break;
    case srRemote:
        iconId = IDR_GCI_REMOTE;
        break;
    case srStash:
        iconId = IDR_GCI_STASH;
        break;
    default:
        break;
    }
    if (w.Kind == srBranchFolder || w.Kind == srRemote)
    {
        // a small chevron before the folder icon
        int cx = x - GcDip(12, dpi);
        int cy = (r.top + r.bottom) / 2;
        int a = GcDip(3, dpi);
        HPEN pen = CreatePen(PS_SOLID, (std::max)(1, GcDip(1, dpi)), GcRowFg2(st));
        HGDIOBJ old = SelectObject(dc, pen);
        if (w.Collapsed)
        {
            POINT pts[3] = {{cx + a / 2, cy - a - 1}, {cx + a + a / 2, cy}, {cx + a / 2, cy + a + 1}};
            Polyline(dc, pts, 3);
        }
        else
        {
            POINT pts[3] = {{cx, cy - a / 2}, {cx + a + 1, cy + a / 2 + 1}, {cx + 2 * a + 2, cy - a / 2}};
            Polyline(dc, pts, 3);
        }
        SelectObject(dc, old);
        DeleteObject(pen);
    }
    if (iconId != 0)
        GcDrawIcon(dc, iconId, x, iy, icon);
    int tx = x + icon + GcDip(6, dpi);
    int right = r.right - GcDip(8, dpi);
    // right side: counters
    if (w.Kind == srBranch && (w.Ahead > 0 || w.Behind > 0))
    {
        std::wstring t;
        if (w.Ahead > 0)
            t += L"\x2191" + std::to_wstring(w.Ahead);
        if (w.Behind > 0)
            t += (t.empty() ? L"" : L" ") + std::wstring(L"\x2193") + std::to_wstring(w.Behind);
        int ch = GcRowDip(16, dpi);
        CGcChipColors cc = w.Behind > 0 ? p.Behind : p.Ahead;
        int cw = GcDrawChip(dc, 0, 0, ch, t, cc, f.Small, 0, dpi, true);
        right -= cw;
        GcDrawChip(dc, right, r.top + (r.bottom - r.top - ch) / 2, ch, t, cc, f.Small, 0, dpi);
        right -= GcDip(6, dpi);
    }
    else if (w.Kind == srFileStatus && w.Count > 0)
    {
        // the count of changes: the same accent pill as the toolbar's Commit badge
        std::wstring t = w.Count > 999 ? L"999+" : std::to_wstring(w.Count);
        int ch = GcRowDip(16, dpi);
        const CGcChipColors& cc = p.Chips[gchHead];
        int cw = (std::max)(ch, GcTextWidth(dc, t, f.Small) + GcDip(10, dpi));
        right -= cw;
        RECT pr = {right, r.top + (r.bottom - r.top - ch) / 2, right + cw, r.top + (r.bottom - r.top - ch) / 2 + ch};
        GcRoundRect(dc, pr, ch / 2, cc.Fill, cc.Border, true);
        GcText(dc, t, pr, cc.Text, f.Small, DT_CENTER);
        right -= GcDip(6, dpi);
    }
    RECT tr = {tx, r.top, right, r.bottom};
    HFONT font = w.Current ? f.Bold : f.Normal;
    GcText(dc, w.Text, tr, GcRowFg(st), font);
    if (w.Current && w.Kind == srBranch)
    {
        // the checked-out branch: an accent dot before the icon
        int d = GcDip(6, dpi);
        int dx = x - GcDip(10, dpi);
        RECT dr = {dx, (r.top + r.bottom - d) / 2, dx + d, (r.top + r.bottom + d) / 2};
        GcRoundRect(dc, dr, d / 2, st.Selected && st.HasFocus ? p.SelFocusFg : p.Link, 0, false);
    }
}

bool CGcSidebar::ListSelectable(CGcList* l, int row)
{
    return row < 0 || row >= (int)Rows.size() || Rows[row].Kind != srFilter;
}

int CGcSidebar::FilterRow() const
{
    for (int i = 0; i < (int)Rows.size(); i++)
        if (Rows[i].Kind == srFilter)
            return i;
    return -1;
}

void CGcSidebar::ListScrolled(CGcList* l)
{
    PlaceFilter();
}

void CGcSidebar::PlaceFilter()
{
    if (Filter == NULL || List.HWindow == NULL)
        return;
    int row = FilterRow();
    RECT c, rr = {0, 0, 0, 0};
    GetClientRect(List.HWindow, &c);
    bool show = row >= 0 && IsWindowVisible(List.HWindow);
    if (show)
    {
        rr = List.RowRect(row);
        show = rr.top >= List.HeaderHeight() && rr.bottom <= c.bottom && c.right > 0;
    }
    if (!show)
    {
        if (GetFocus() == Filter)
            SetFocus(List.HWindow);
        ShowWindow(Filter, SW_HIDE);
        return;
    }
    HWND parent = GetParent(Filter);
    MapWindowPoints(List.HWindow, parent, (POINT*)&rr, 2);
    UINT dpi = List.Dpi();
    int eh = GcFonts(dpi).NormalH + GcDip(2, dpi);
    SetWindowPos(Filter, HWND_TOP, rr.left + GcDip(15, dpi), (rr.top + rr.bottom - eh) / 2, (rr.right - rr.left) - GcDip(30, dpi), eh,
                 SWP_NOACTIVATE | SWP_SHOWWINDOW);
}

bool CGcSidebar::Filtering() const
{
    return Filter != NULL && GetWindowTextLengthW(Filter) > 0;
}

static void GcToggleCollapsed(CGcTabRepo* repo, const std::string& key)
{
    if (repo->SidebarCollapsed.count(key))
        repo->SidebarCollapsed.erase(key);
    else
        repo->SidebarCollapsed.insert(key);
    // 460: remembered at once with the repository's settings (FR-003); the folders and remotes the
    // repository no longer has are forgotten (FR-006) - only once its refs are known and were read
    // (review 460 SHOULD-1: a failed read leaves Refs empty and would forget every folder)
    if (repo->Loaded && repo->RefsOk)
    {
        std::vector<std::string> locals, remotes;
        for (const CSalGitRef& r : repo->Refs)
            if (r.Kind == sgrkLocal)
                locals.push_back(r.Name);
            else if (r.Kind == sgrkRemote)
                remotes.push_back(r.Name);
        repo->SidebarCollapsed = SalGitSidebarPrune(repo->SidebarCollapsed, locals, remotes);
    }
    repo->Settings.Sidebar = SalGitSidebarEncode(repo->SidebarCollapsed);
    GcRepoSetSidebar(repo->Paths.Identity, repo->Paths.TopLevel, repo->Settings.Sidebar);
}

// 460 (FR-007): a fold the user cannot see is never changed
static bool GcCanToggle(const CGcSidebar* s, const CGcSidebar::Row& w)
{
    return SalGitSidebarCanToggle(s->Filtering(), w.Kind == CGcSidebar::srSection, w.Count);
}

bool CGcSidebar::ListClick(CGcList* l, int row, POINT client, bool dbl)
{
    if (row < 0 || row >= (int)Rows.size())
        return false;
    CGcTabRepo* repo = Frame->Repo();
    if (repo == nullptr)
        return false;
    const Row& w = Rows[row];
    if (w.Kind == srFilter)
    {
        SetFocus(Filter);
        return true;
    }
    if (w.Kind == srSection || w.Kind == srBranchFolder || w.Kind == srRemote)
    {
        if (!GcCanToggle(this, w))
        {
            // 460: nothing to fold here (the filter shows every group, an empty section stays
            // collapsed) - only the focus moves, as after a fold
            List.SetFocusRow(row, false, true);
            return true;
        }
        // a click folds the group: the selection stays where it was (one selected row, V2-10)
        std::string key = w.Ref;
        RowKind kind = w.Kind; // (w dies with Rebuild)
        std::vector<int> sel = List.Selection();
        RowKind selKind = srSection;
        std::string selRef;
        if (sel.size() == 1 && sel[0] < (int)Rows.size())
        {
            selKind = Rows[sel[0]].Kind;
            selRef = Rows[sel[0]].Ref;
        }
        GcToggleCollapsed(repo, key);
        Rebuild();
        int keep = -1, at = -1;
        for (int i = 0; i < (int)Rows.size(); i++)
        {
            if (Rows[i].Ref == key && Rows[i].Kind == kind)
                at = i;
            if (selKind != srSection && Rows[i].Kind == selKind && Rows[i].Ref == selRef)
                keep = i;
        }
        if (keep >= 0)
            List.SetSelection({keep});
        else
            List.ClearSelection();
        if (at >= 0)
            List.SetFocusRow(at, false, true);
        return true;
    }
    return false;
}

bool CGcSidebar::ListKey(CGcList* l, UINT vk)
{
    int row = List.FocusRow();
    if (row < 0 || row >= (int)Rows.size())
        return false;
    CGcTabRepo* repo = Frame->Repo();
    const Row& w = Rows[row];
    bool group = w.Kind == srSection || w.Kind == srBranchFolder || w.Kind == srRemote;
    if (repo != nullptr && group && GcCanToggle(this, w) && ((vk == VK_LEFT && !w.Collapsed) || (vk == VK_RIGHT && w.Collapsed)))
    {
        std::string key = w.Ref;
        GcToggleCollapsed(repo, key);
        Rebuild();
        for (int i = 0; i < (int)Rows.size(); i++)
            if (Rows[i].Ref == key)
                List.SetFocusRow(i, true, true);
        return true;
    }
    if (vk == VK_LEFT && !group)
    {
        // to the group of the row
        for (int i = row - 1; i >= 0; i--)
            if (Rows[i].Indent < w.Indent)
            {
                List.SetFocusRow(i, true, true);
                return true;
            }
    }
    if (vk == VK_F2 && w.Kind == srBranch && w.Ref.compare(0, 11, "refs/heads/") == 0)
    {
        // F2 renames, as in Explorer and the panels
        Frame->CtxRef = w.Ref;
        Frame->OnCommand(CM_RENAMEBRANCH, NULL, 0);
        return true;
    }
    if (vk == VK_DELETE && (w.Kind == srBranch || w.Kind == srTag || w.Kind == srStash || w.Kind == srRemoteBranch))
    {
        Frame->CtxRef = w.Ref;
        Frame->OnCommand(w.Kind == srBranch ? CM_DELETEBRANCH : w.Kind == srTag ? CM_DELETETAG
                                                            : w.Kind == srStash ? CM_STASHDROP
                                                                                : CM_DELETEREMOTEBRANCH,
                         NULL, 0);
        return true;
    }
    return false;
}

void CGcSidebar::ListSelChanged(CGcList* l)
{
    int row = List.FocusRow();
    if (row < 0 || row >= (int)Rows.size())
        return;
    CGcTabRepo* repo = Frame->Repo();
    if (repo == nullptr)
        return;
    const Row& w = Rows[row];
    // the kind of the focused row, read by UI Automation-less probes like the other TcGit props
    SetPropW(Frame->HWindow, L"TcGit.SideKind", (HANDLE)(INT_PTR)(w.Kind + 1));
    // 460: which section header has the focus (1 workspace ... 5 stashes, 0 = not a section)
    SetPropW(Frame->HWindow, L"TcGit.SideSection", (HANDLE)(INT_PTR)(w.Kind == srSection ? GcSideSectionIndex(w.Section) + 1 : 0));
    switch (w.Kind)
    {
    case srFileStatus:
        if (repo->View != 0)
            Frame->SetView(0), SetFocus(List.HWindow);
        break;
    case srHistory:
        if (repo->View != 1)
            Frame->SetView(1), SetFocus(List.HWindow);
        break;
    case srBranch:
    case srRemoteBranch:
    case srTag:
    {
        // a single click shows the reference's commit in History (SourceTree)
        std::string oid;
        if (w.Ref == "HEAD")
            oid = repo->HeadOid;
        else if (const CSalGitRef* r = repo->FindRef(w.Ref))
            oid = r->Target;
        if (!oid.empty())
        {
            Frame->NavigateTo(oid);
            SetFocus(List.HWindow);
        }
        break;
    }
    case srStash:
        for (const CSalGitStash& s : repo->Stashes)
            if (s.Ref == w.Ref)
            {
                Frame->NavigateTo(s.Oid);
                SetFocus(List.HWindow);
            }
        break;
    default:
        break;
    }
}

void CGcSidebar::ListActivate(CGcList* l, int row)
{
    if (row < 0 || row >= (int)Rows.size())
        return;
    const Row& w = Rows[row];
    Frame->CtxRef = w.Ref;
    switch (w.Kind)
    {
    case srBranch:
        if (!w.Current)
            Frame->OnCommand(CM_CHECKOUTREF, NULL, 0);
        break;
    case srRemoteBranch:
        Frame->OnCommand(CM_CHECKOUTREMOTE, NULL, 0);
        break;
    case srTag:
        Frame->OnCommand(CM_CHECKOUTREF, NULL, 0);
        break;
    case srStash:
        Frame->OnCommand(CM_STASHAPPLY, NULL, 0);
        break;
    case srSection:
    case srBranchFolder:
    case srRemote:
        ListClick(l, row, POINT{0, 0}, false);
        break;
    default:
        break;
    }
}

void CGcSidebar::ListContext(CGcList* l, int row, POINT screen)
{
    if (row < 0 || row >= (int)Rows.size())
        return;
    // review round 4 (E-F3): a copy - the menu's loop dispatches a refresh, which rebuilds Rows
    const Row w = Rows[row];
    CGcTabRepo* repo = Frame->Repo();
    if (repo == nullptr)
        return;
    Frame->CtxRef = w.Ref;
    HMENU m = CreatePopupMenu();
    bool busy = repo->BusyOp != 0;
    switch (w.Kind)
    {
    case srBranch:
    {
        std::wstring name = w.Ref == "HEAD" ? w.Text : GcW(w.Ref.substr(11));
        GcMenuAdd(m, CM_CHECKOUTREF, GcFormatStr(IDS_C_CHECKOUT, name.c_str()), !w.Current && !busy);
        GcMenuAddSep(m);
        if (!w.Current && w.Ref != "HEAD")
        {
            GcMenuAdd(m, CM_MERGEINTO, GcFormatStr(IDS_C_MERGEINTO, name.c_str()), !busy);
            GcMenuAdd(m, CM_REBASEONTO, GcFormatStr(IDS_C_REBASEONTO, name.c_str()), !busy);
            GcMenuAddSep(m);
        }
        if (w.Ref != "HEAD")
        {
            GcMenuAdd(m, CM_PUSH, GcFormatStr(IDS_C_PUSHBRANCH, name.c_str()), !busy);
            GcMenuAdd(m, CM_TRACKREMOTE, GcStr(IDS_M_TRACKREMOTE), !busy);
            GcMenuAddSep(m);
            GcMenuAdd(m, CM_RENAMEBRANCH, GcFormatStr(IDS_C_RENAME, name.c_str()), !busy);
            GcMenuAdd(m, CM_DELETEBRANCH, GcFormatStr(IDS_C_DELETE, name.c_str()), !w.Current && !busy);
            GcMenuAddSep(m);
        }
        else
        {
            GcMenuAdd(m, CM_BRANCH, GcStr(IDS_B_CREATEBRANCH), !busy);
            GcMenuAddSep(m);
        }
        GcMenuAdd(m, CM_COPY, GcStr(IDS_C_COPYNAME));
        break;
    }
    case srRemoteBranch:
    {
        std::wstring name = GcW(w.Ref.substr(13));
        GcMenuAdd(m, CM_CHECKOUTREMOTE, GcFormatStr(IDS_C_CHECKOUTREMOTE, name.c_str()), !busy);
        GcMenuAdd(m, CM_MERGEINTO, GcFormatStr(IDS_C_MERGEINTO, name.c_str()), !busy);
        GcMenuAdd(m, CM_REBASEONTO, GcFormatStr(IDS_C_REBASEONTO, name.c_str()), !busy);
        GcMenuAddSep(m);
        GcMenuAdd(m, CM_DELETEREMOTEBRANCH, GcFormatStr(IDS_C_DELETEREMOTE, name.c_str()), !busy);
        GcMenuAddSep(m);
        GcMenuAdd(m, CM_COPY, GcStr(IDS_C_COPYNAME));
        break;
    }
    case srTag:
    {
        std::wstring name = GcW(w.Ref.substr(10));
        GcMenuAdd(m, CM_CHECKOUTREF, GcFormatStr(IDS_C_CHECKOUT, name.c_str()), !busy);
        GcMenuAdd(m, CM_PUSHTAG, GcFormatStr(IDS_C_PUSHTAG, name.c_str()), !busy);
        GcMenuAddSep(m);
        GcMenuAdd(m, CM_DELETETAG, GcFormatStr(IDS_C_DELETETAG, name.c_str()), !busy);
        GcMenuAddSep(m);
        GcMenuAdd(m, CM_COPY, GcStr(IDS_C_COPYNAME));
        break;
    }
    case srStash:
        GcMenuAdd(m, CM_STASHAPPLY, GcStr(IDS_M_STASHAPPLY), !busy);
        GcMenuAdd(m, CM_STASHPOP, GcStr(IDS_M_STASHPOP), !busy);
        GcMenuAddSep(m);
        GcMenuAdd(m, CM_STASHDROP, GcStr(IDS_M_STASHDROP), !busy);
        break;
    case srRemote:
        GcMenuAdd(m, CM_FETCH, GcStr(IDS_M_FETCH), !busy);
        GcMenuAdd(m, CM_REPOSETTINGS, GcStr(IDS_M_REPOSETTINGS));
        break;
    case srSection:
    case srBranchFolder:
        if (w.Section == IDS_SB_BRANCHES)
            GcMenuAdd(m, CM_BRANCH, GcStr(IDS_M_BRANCH), !busy);
        else if (w.Section == IDS_SB_TAGS)
            GcMenuAdd(m, CM_TAG, GcStr(IDS_M_TAG), !busy);
        else if (w.Section == IDS_SB_REMOTES)
        {
            GcMenuAdd(m, CM_FETCH, GcStr(IDS_M_FETCH), !busy);
            GcMenuAdd(m, CM_REPOSETTINGS, GcStr(IDS_M_REPOSETTINGS));
        }
        else if (w.Section == IDS_SB_STASHES)
            GcMenuAdd(m, CM_STASH, GcStr(IDS_M_STASH), !busy);
        break;
    default:
        break;
    }
    if (GetMenuItemCount(m) > 0)
    {
        int cmd = GcTrackMenu(m, Frame->HWindow, screen.x, screen.y);
        if (cmd == CM_COPY)
            GcCopyText(Frame->HWindow, w.Ref == "HEAD" ? w.Text : GcW(w.Kind == srTag ? w.Ref.substr(10) : w.Kind == srRemoteBranch ? w.Ref.substr(13)
                                                                                                       : w.Kind == srBranch         ? w.Ref.substr(11)
                                                                                                                                    : w.Ref));
        else if (cmd != 0)
            Frame->OnCommand(cmd, NULL, 0);
    }
    DestroyMenu(m);
}

// ---------------------------------------------------------------------------
// History

#define GC_COL_GRAPH 0
#define GC_COL_DESC 1
#define GC_COL_DATE 2
#define GC_COL_AUTHOR 3
#define GC_COL_COMMIT 4

void CGcHistoryView::InitColumns()
{
    List.Columns.clear();
    CGcColumn g;
    g.Id = GC_COL_GRAPH;
    g.Title = GcStr(IDS_H_GRAPH);
    g.Width = 80; // five lanes (10 + 5 x 14 DIP); wider graphs: the user widens the column
    g.MinWidth = 40;
    g.Text = false;
    List.Columns.push_back(g);
    CGcColumn d;
    d.Id = GC_COL_DESC;
    d.Title = GcStr(IDS_H_DESCRIPTION);
    d.Width = 400;
    d.MinWidth = 120;
    d.Fill = true;
    List.Columns.push_back(d);
    CGcColumn dt;
    dt.Id = GC_COL_DATE;
    dt.Title = GcStr(IDS_H_DATE);
    dt.Width = 150;
    List.Columns.push_back(dt);
    CGcColumn a;
    a.Id = GC_COL_AUTHOR;
    a.Title = GcStr(IDS_H_AUTHOR);
    a.Width = 140;
    List.Columns.push_back(a);
    CGcColumn c;
    c.Id = GC_COL_COMMIT;
    c.Title = GcStr(IDS_H_COMMIT);
    c.Width = 76;
    List.Columns.push_back(c);
}

std::string CGcHistoryView::SaveColumns() const
{
    std::string s;
    for (const CGcColumn& c : List.Columns)
    {
        char buf[64];
        sprintf_s(buf, "%d:%d:%d;", c.Id, c.Width, HiddenColumn(c.Id) ? 0 : 1);
        s += buf;
    }
    return s;
}

void CGcHistoryView::LoadColumns(const std::string& s)
{
    for (const std::string& part : SalGitSplit(s, ';'))
    {
        int id = -1, w = 0, v = 1;
        if (sscanf_s(part.c_str(), "%d:%d:%d", &id, &w, &v) != 3)
            continue;
        for (CGcColumn& c : List.Columns)
            if (c.Id == id)
            {
                if (!c.Fill && w >= c.MinWidth && w < 2000)
                    c.Width = w;
                if (id >= GC_COL_DATE && !v)
                    HiddenColumns |= 1u << id;
            }
    }
}

void CGcHistoryView::ListColumnsChanged(CGcList* l)
{
    // saved with the window state
}

int CGcHistoryView::ListCount(CGcList* l)
{
    CGcTabRepo* repo = Frame->Repo();
    if (repo == nullptr)
        return 0;
    return (int)repo->Commits.size() + (ShowWorktreeRow ? 1 : 0);
}

std::wstring CGcHistoryView::ListEmptyText(CGcList* l)
{
    CGcTabRepo* repo = Frame->Repo();
    if (repo == nullptr)
        return std::wstring();
    if (repo->HistoryLoading)
        return GcStr(IDS_H_LOADING);
    if (repo->HeadOid.empty() && repo->Loaded)
        return GcStr(IDS_H_NOCOMMITS);
    return std::wstring();
}

// the graph cell of a row: lanes, the node, the connections
void CGcHistoryView::PaintGraph(HDC dc, int commitRow, const RECT& cell, bool selected)
{
    CGcTabRepo* repo = Frame->Repo();
    UINT dpi = List.Dpi();
    const CGcPalette& p = GcPal();
    int laneW = GcDip(14, dpi);
    int x0 = cell.left + GcDip(10, dpi);
    int top = cell.top, bottom = cell.bottom, mid = (cell.top + cell.bottom) / 2;
    Gdiplus::Graphics g(dc);
    g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
    g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHalf);
    float w = (float)GcDip(2, dpi);
    auto color = [&](int c)
    {
        COLORREF cr = p.Lanes[c % 10];
        return Gdiplus::Color(255, GcRv(cr), GcGv(cr), GcBv(cr));
    };
    auto lx = [&](int lane)
    { return (float)(x0 + lane * laneW); };
    if (commitRow < 0)
    {
        // the "Uncommitted changes" row: a dashed line down to HEAD's lane and a hollow node
        int lane = 0;
        if (repo != nullptr && !repo->HeadOid.empty())
        {
            int hr = repo->Graph->RowOf(repo->HeadOid);
            if (hr >= 0)
                lane = repo->Graph->Row(hr).Lane;
        }
        COLORREF cr = p.Text2;
        Gdiplus::Pen pen(Gdiplus::Color(255, GcRv(cr), GcGv(cr), GcBv(cr)), w);
        pen.SetDashStyle(Gdiplus::DashStyleDot);
        if (repo != nullptr && !repo->HeadOid.empty())
            g.DrawLine(&pen, lx(lane), (float)mid, lx(lane), (float)bottom);
        float r = (float)GcDip(4, dpi);
        Gdiplus::SolidBrush bg(Gdiplus::Color(255, GcRv(p.BgContent), GcGv(p.BgContent), GcBv(p.BgContent)));
        Gdiplus::Pen solid(Gdiplus::Color(255, GcRv(cr), GcGv(cr), GcBv(cr)), w);
        g.FillEllipse(&bg, lx(lane) - r, (float)mid - r, 2 * r, 2 * r);
        g.DrawEllipse(&solid, lx(lane) - r, (float)mid - r, 2 * r, 2 * r);
        return;
    }
    if (repo == nullptr || commitRow >= (int)repo->Graph->RowCount())
        return;
    const CSalGitGraphRow& row = repo->Graph->Row(commitRow);
    const CSalGitSeg* segs = repo->Graph->RowSegs(commitRow);
    bool last = commitRow + 1 == (int)repo->Graph->RowCount();
    if (ShowWorktreeRow && !repo->HeadOid.empty())
    {
        // the dashed line of the "Uncommitted changes" row continues down to HEAD's node
        int hr = repo->Graph->RowOf(repo->HeadOid);
        if (hr >= 0 && commitRow <= hr)
        {
            int lane = repo->Graph->Row(hr).Lane;
            COLORREF cr = p.Text2;
            Gdiplus::Pen pen(Gdiplus::Color(255, GcRv(cr), GcGv(cr), GcBv(cr)), w);
            pen.SetDashStyle(Gdiplus::DashStyleDot);
            g.DrawLine(&pen, lx(lane), (float)top, lx(lane), (float)(commitRow == hr ? mid : bottom));
        }
    }
    for (int i = 0; i < row.SegCount; i++)
    {
        const CSalGitSeg& s = segs[i];
        Gdiplus::Pen pen(color(s.Color), w);
        pen.SetStartCap(Gdiplus::LineCapRound);
        pen.SetEndCap(Gdiplus::LineCapRound);
        if (last && (row.Flags & SALGIT_ROW_CONTINUES) && s.Kind != sgsIn)
            pen.SetDashStyle(Gdiplus::DashStyleDash); // continues to commits not loaded
        float xf = lx(s.From), xt = lx(s.To);
        switch (s.Kind)
        {
        case sgsPass:
            g.DrawLine(&pen, xf, (float)top, xf, (float)bottom);
            break;
        case sgsIn:
            if (s.From == s.To)
                g.DrawLine(&pen, xf, (float)top, xt, (float)mid);
            else
                g.DrawBezier(&pen, xf, (float)top, xf, (float)(top + mid) / 2, xt, (float)(top + mid) / 2, xt, (float)mid);
            break;
        case sgsOut:
            if (s.From == s.To)
                g.DrawLine(&pen, xf, (float)mid, xt, (float)bottom);
            else
                g.DrawBezier(&pen, xf, (float)mid, xf, (float)(mid + bottom) / 2, xt, (float)(mid + bottom) / 2, xt, (float)bottom);
            break;
        }
    }
    // the node
    float r = (float)GcDip(4, dpi);
    float nx = lx(row.Lane), ny = (float)mid;
    bool head = repo->Commits[commitRow].Oid == repo->HeadOid;
    Gdiplus::SolidBrush fill(color(row.Color));
    if (head)
    {
        float hr = r + GcDip(2, dpi);
        COLORREF ring = selected ? p.SelFocusFg : p.BgContent;
        Gdiplus::SolidBrush rb(Gdiplus::Color(255, GcRv(ring), GcGv(ring), GcBv(ring)));
        g.FillEllipse(&fill, nx - hr - w / 2, ny - hr - w / 2, 2 * hr + w, 2 * hr + w);
        g.FillEllipse(&rb, nx - hr + w / 2, ny - hr + w / 2, 2 * hr - w, 2 * hr - w);
        g.FillEllipse(&fill, nx - r + w / 2, ny - r + w / 2, 2 * r - w, 2 * r - w);
    }
    else if (row.Flags & SALGIT_ROW_MERGE)
    {
        COLORREF bgc = selected ? p.SelFocusBg : p.BgContent;
        Gdiplus::SolidBrush bg(Gdiplus::Color(255, GcRv(bgc), GcGv(bgc), GcBv(bgc)));
        Gdiplus::Pen pen(color(row.Color), w);
        g.FillEllipse(&bg, nx - r, ny - r, 2 * r, 2 * r);
        g.DrawEllipse(&pen, nx - r, ny - r, 2 * r, 2 * r);
    }
    else
        g.FillEllipse(&fill, nx - r, ny - r, 2 * r, 2 * r);
}

void CGcHistoryView::ListPaintRow(CGcList* l, HDC dc, int row, const RECT& r, const CGcRowState& st)
{
    CGcTabRepo* repo = Frame->Repo();
    if (repo == nullptr)
        return;
    const CGcPalette& p = GcPal();
    UINT dpi = l->Dpi();
    const CGcFonts& f = GcFonts(dpi);
    int c = CommitRow(row);
    COLORREF fg = GcRowFg(st), fg2 = GcRowFg2(st);
    int left, right;
    if (List.ColumnRange(GC_COL_GRAPH, &left, &right))
    {
        RECT cell = {left, r.top, right, r.bottom};
        HRGN rgn = CreateRectRgn(left, r.top, right, r.bottom);
        SelectClipRgn(dc, rgn);
        PaintGraph(dc, c, cell, st.Selected && st.HasFocus);
        SelectClipRgn(dc, NULL);
        IntersectClipRect(dc, r.left, r.top, r.right, r.bottom);
        DeleteObject(rgn);
    }
    if (c < 0)
    {
        if (List.ColumnRange(GC_COL_DESC, &left, &right))
        {
            RECT tr = {left + GcDip(6, dpi), r.top, right - GcDip(4, dpi), r.bottom};
            int n = repo->StatusValid ? (int)repo->Status.Entries.size() : 0;
            GcText(dc, GcStr(IDS_H_UNCOMMITTED) + L" (" + GcFormatStr(IDS_L_FILESCOUNT, n) + L")", tr, fg, f.Bold);
        }
        return;
    }
    if (c >= (int)repo->Commits.size())
        return;
    const CSalGitLogRecord& rec = repo->Commits[c];
    if (List.ColumnRange(GC_COL_DESC, &left, &right))
    {
        int x = left + GcDip(6, dpi);
        int maxX = right - GcDip(4, dpi);
        if (!rec.Decorations.empty())
        {
            std::vector<CSalGitBadge> badges = SalGitBadges(SalGitParseDecorations(rec.Decorations), repo->Upstreams);
            int ch = GcRowDip(18, dpi);
            int cy = r.top + (r.bottom - r.top - ch) / 2;
            for (const CSalGitBadge& b : badges)
            {
                if (x >= maxX - GcDip(40, dpi))
                    break;
                CGcChipColors cc = p.Chips[GcChipOf(b.Kind)];
                int w = GcDrawChip(dc, x, cy, ch, GcW(b.Text), cc, f.Small, GcChipIcon(b.Kind, b.Synced), dpi, true);
                if (x + w > maxX)
                    w = maxX - x; // clipped by the column (the full list is in the tooltip)
                HRGN rgn = CreateRectRgn(x, r.top, x + w, r.bottom);
                ExtSelectClipRgn(dc, rgn, RGN_AND);
                GcDrawChip(dc, x, cy, ch, GcW(b.Text), cc, f.Small, GcChipIcon(b.Kind, b.Synced), dpi);
                SelectClipRgn(dc, NULL);
                IntersectClipRect(dc, r.left, r.top, r.right, r.bottom);
                DeleteObject(rgn);
                x += w + GcDip(4, dpi);
            }
        }
        RECT tr = {x, r.top, maxX, r.bottom};
        bool head = rec.Oid == repo->HeadOid;
        GcText(dc, GcW(rec.Subject), tr, fg, head ? f.Bold : f.Normal);
    }
    if (List.ColumnRange(GC_COL_DATE, &left, &right))
    {
        RECT tr = {left + GcDip(6, dpi), r.top, right - GcDip(4, dpi), r.bottom};
        bool commitDate = GcConfigGet().Options.CommitDate != FALSE;
        GcText(dc, GcFormatUnixTime(commitDate ? rec.CommitTime : rec.AuthorTime), tr, fg2, f.Normal);
    }
    if (List.ColumnRange(GC_COL_AUTHOR, &left, &right))
    {
        RECT tr = {left + GcDip(6, dpi), r.top, right - GcDip(4, dpi), r.bottom};
        // the name only: the e-mail is in the tooltip and the details (SourceTree shows the same)
        GcText(dc, GcW(rec.AuthorName), tr, fg2, f.Normal);
    }
    if (List.ColumnRange(GC_COL_COMMIT, &left, &right))
    {
        RECT tr = {left + GcDip(6, dpi), r.top, right - GcDip(4, dpi), r.bottom};
        GcText(dc, GcW(rec.Oid.substr(0, 7)), tr, fg2, f.Mono);
    }
}

std::wstring CGcHistoryView::ListTooltip(CGcList* l, int row, POINT client)
{
    CGcTabRepo* repo = Frame->Repo();
    int c = CommitRow(row);
    if (repo == nullptr || c < 0 || c >= (int)repo->Commits.size())
        return std::wstring();
    const CSalGitLogRecord& rec = repo->Commits[c];
    int left, right;
    if (List.ColumnRange(GC_COL_DESC, &left, &right) && client.x >= left && client.x < right)
    {
        std::wstring t;
        if (!rec.Decorations.empty())
        {
            for (const CSalGitBadge& b : SalGitBadges(SalGitParseDecorations(rec.Decorations), repo->Upstreams))
                t += L"[" + GcW(b.Text) + L"] ";
            t += L"\n";
        }
        return t + GcW(rec.Subject);
    }
    if (List.ColumnRange(GC_COL_COMMIT, &left, &right) && client.x >= left && client.x < right)
        return GcW(rec.Oid);
    if (List.ColumnRange(GC_COL_AUTHOR, &left, &right) && client.x >= left && client.x < right)
        return GcW(rec.AuthorName) + (rec.AuthorEmail.empty() ? std::wstring() : L" <" + GcW(rec.AuthorEmail) + L">");
    return std::wstring();
}

void CGcHistoryView::ListSelChanged(CGcList* l)
{
    Frame->SelectCommits();
}

void CGcHistoryView::ListActivate(CGcList* l, int row)
{
    if (CommitRow(row) < 0)
        Frame->SetView(0);
    else if (!Frame->Changed.Files.empty())
        SetFocus(Frame->Changed.List.HWindow);
}

bool CGcHistoryView::ListKey(CGcList* l, UINT vk)
{
    return false;
}

void CGcHistoryView::ListContext(CGcList* l, int row, POINT screen)
{
    CGcTabRepo* repo = Frame->Repo();
    if (repo == nullptr)
        return;
    if (row == -2)
    {
        // the header: the columns that can be hidden
        HMENU m = CreatePopupMenu();
        GcMenuAdd(m, 1, GcStr(IDS_H_DATE), true, !HiddenColumn(GC_COL_DATE));
        GcMenuAdd(m, 2, GcStr(IDS_H_AUTHOR), true, !HiddenColumn(GC_COL_AUTHOR));
        GcMenuAdd(m, 3, GcStr(IDS_H_COMMIT), true, !HiddenColumn(GC_COL_COMMIT));
        int cmd = GcTrackMenu(m, Frame->HWindow, screen.x, screen.y);
        DestroyMenu(m);
        int id = cmd == 1 ? GC_COL_DATE : cmd == 2 ? GC_COL_AUTHOR
                                      : cmd == 3   ? GC_COL_COMMIT
                                                   : -1;
        if (id >= 0)
        {
            HiddenColumns ^= 1u << id;
            Frame->Layout();
            List.Reset();
        }
        return;
    }
    int c = CommitRow(row);
    if (row < 0)
        return;
    if (c < 0)
    {
        HMENU m = CreatePopupMenu();
        GcMenuAdd(m, CM_FILESTATUS, GcStr(IDS_M_FILESTATUS));
        GcMenuAdd(m, CM_STASH, GcStr(IDS_M_STASH), repo->BusyOp == 0);
        GcMenuAdd(m, CM_DISCARD, GcStr(IDS_M_DISCARD), repo->BusyOp == 0);
        int cmd = GcTrackMenu(m, Frame->HWindow, screen.x, screen.y);
        DestroyMenu(m);
        if (cmd == CM_DISCARD)
        {
            // review round 4 (E-F4): the row stands for all uncommitted changes - Discard takes all
            // unstaged ones (CM_DISCARD without a selection), never a file selected there earlier
            Frame->SetView(0);
            Frame->UnstagedList.List.ClearSelection();
            Frame->UnstagedList.List.SetFocusRow(-1, false, false);
            Frame->FilesFocus = &Frame->UnstagedList;
        }
        if (cmd != 0)
            Frame->OnCommand(cmd, NULL, 0);
        return;
    }
    if (c >= (int)repo->Commits.size())
        return;
    std::vector<int> sel = List.Selection();
    Frame->CtxOid = repo->Commits[c].Oid;
    bool busy = repo->BusyOp != 0;
    bool head = Frame->CtxOid == repo->HeadOid;
    std::wstring branch = GcW(repo->HeadBranch);
    HMENU m = CreatePopupMenu();
    if (sel.size() == 2)
    {
        GcMenuAdd(m, CM_SHOWCHANGES, GcStr(IDS_M_SHOWCHANGES));
        GcMenuAddSep(m);
    }
    GcMenuAdd(m, CM_CHECKOUTCOMMIT, GcStr(IDS_M_CHECKOUTCOMMIT), !busy && !repo->IsBare());
    GcMenuAddSep(m);
    GcMenuAdd(m, CM_BRANCHHERE, GcStr(IDS_M_BRANCHHERE), !busy);
    GcMenuAdd(m, CM_TAGHERE, GcStr(IDS_M_TAGHERE), !busy);
    GcMenuAddSep(m);
    bool canMove = !busy && !repo->IsBare() && !repo->HeadOid.empty();
    GcMenuAdd(m, CM_MERGEINTO, GcFormatStr(IDS_C_MERGEINTO, GcW(Frame->CtxOid.substr(0, 7)).c_str()), canMove && !head);
    GcMenuAdd(m, CM_REBASEONTO, GcFormatStr(IDS_C_REBASEONTO, GcW(Frame->CtxOid.substr(0, 7)).c_str()), canMove && !head && !branch.empty());
    GcMenuAdd(m, CM_CHERRYPICK, GcStr(IDS_M_CHERRYPICK), canMove && !head);
    GcMenuAdd(m, CM_REVERT, GcStr(IDS_M_REVERT), canMove);
    GcMenuAdd(m, CM_RESETTO, GcFormatStr(IDS_C_RESETTO, branch.empty() ? L"HEAD" : branch.c_str()), canMove);
    GcMenuAddSep(m);
    GcMenuAdd(m, CM_COPYSHA, GcStr(IDS_M_COPYSHA));
    GcMenuAdd(m, CM_COPYMESSAGE, GcStr(IDS_M_COPYMESSAGE));
    int cmd = GcTrackMenu(m, Frame->HWindow, screen.x, screen.y);
    DestroyMenu(m);
    if (cmd != 0)
        Frame->OnCommand(cmd, NULL, 0);
}

void CGcHistoryView::UpdateFilterBar()
{
    CGcTabRepo* repo = Frame->Repo();
    std::vector<CGcBandItem> items;
    if (repo != nullptr)
    {
        if (!Frame->SidebarShownNow && !repo->IsBare())
        {
            CGcBandItem fs;
            fs.Kind = gbiButton;
            fs.Id = CM_FILESTATUS;
            int n = repo->StatusValid ? (int)repo->Status.Entries.size() : 0;
            fs.Text = n > 0 ? GcStr(IDS_SB_FILESTATUS) + L" (" + std::to_wstring(n) + L")" : GcStr(IDS_SB_FILESTATUS);
            fs.Tooltip = GcStr(IDS_SB_FILESTATUS) + L" (Ctrl+1)";
            items.push_back(fs);
            CGcBandItem sep0;
            sep0.Kind = gbiSeparator;
            items.push_back(sep0);
        }
        CGcBandItem scope;
        scope.Kind = gbiDropdown;
        scope.Id = CM_B_BRANCHSCOPE;
        scope.Text = GcStr(repo->Settings.BranchScope == 0 ? IDS_H_ALLBRANCHES : IDS_H_CURRENTBRANCH);
        items.push_back(scope);
        CGcBandItem rem;
        rem.Kind = gbiToggle;
        rem.Id = CM_SHOWREMOTES;
        rem.Text = GcStr(IDS_H_SHOWREMOTES);
        rem.Checked = repo->Settings.ShowRemotes != FALSE;
        items.push_back(rem);
        CGcBandItem order;
        order.Kind = gbiDropdown;
        order.Id = CM_B_ORDER;
        order.Text = GcStr(repo->Settings.FirstParent ? IDS_H_FIRSTPARENT : repo->Settings.Order == 1 ? IDS_H_ANCESTORORDER
                                                                                                      : IDS_H_DATEORDER);
        items.push_back(order);
        CGcBandItem sp;
        sp.Kind = gbiSpacer;
        items.push_back(sp);
        CGcBandItem a;
        a.Kind = gbiLabel; // placeholder of the author filter edit
        a.Id = CM_B_FIRST + 900;
        a.MinWidthDip = 120;
        items.push_back(a);
        CGcBandItem m;
        m.Kind = gbiLabel; // placeholder of the message filter edit
        m.Id = CM_B_FIRST + 901;
        m.MinWidthDip = 150;
        items.push_back(m);
        CGcBandItem sep;
        sep.Kind = gbiSeparator;
        items.push_back(sep);
        CGcBandItem jl;
        jl.Kind = gbiLabel;
        jl.Text = GcStr(IDS_H_JUMPTO);
        jl.Color = GcPal().Text2;
        items.push_back(jl);
        CGcBandItem j;
        j.Kind = gbiLabel; // placeholder of the jump edit
        j.Id = CM_FIND;
        j.MinWidthDip = 150;
        items.push_back(j);
    }
    FilterBar.SetItems(items);
}

// ---------------------------------------------------------------------------
// file lists

std::vector<CGcFileItem> CGcFilesView::Selected() const
{
    std::vector<CGcFileItem> out;
    for (int row : List.Selection())
        if (row >= 0 && row < (int)Files.size())
            out.push_back(Files[row]);
    if (out.empty() && List.FocusRow() >= 0 && List.FocusRow() < (int)Files.size())
        out.push_back(Files[List.FocusRow()]);
    return out;
}

void CGcFilesView::UpdateHeader()
{
}

std::wstring CGcFilesView::ListEmptyText(CGcList* l)
{
    if (Loading)
        return std::wstring();
    CGcTabRepo* repo = Frame->Repo();
    if (repo == nullptr)
        return std::wstring();
    if (Kind == 2 && repo->StatusValid && repo->Status.Entries.empty())
        return GcStr(IDS_S_NOCHANGES);
    if (Kind == 2 && repo->IsBare())
        return GcStr(IDS_S_BARE);
    return std::wstring();
}

// the stage / unstage button at the right end of a File Status row
static RECT GcRowButton(const CGcList& l, const RECT& r)
{
    int s = l.Dip(20);
    int x = r.right - l.Dip(8) - s;
    RECT b = {x, r.top + (r.bottom - r.top - s) / 2, x + s, r.top + (r.bottom - r.top - s) / 2 + s};
    return b;
}

void CGcFilesView::ListPaintRow(CGcList* l, HDC dc, int row, const RECT& r, const CGcRowState& st)
{
    if (row < 0 || row >= (int)Files.size())
        return;
    const CGcFileItem& fi = Files[row];
    const CGcPalette& p = GcPal();
    UINT dpi = l->Dpi();
    const CGcFonts& f = GcFonts(dpi);
    int x = r.left + GcDip(8, dpi);
    int tile = GcDip(16, dpi);
    GcDrawTile(dc, x, r.top + (r.bottom - r.top - tile) / 2, tile, GcTileOf(fi.Status), st.Selected && st.HasFocus);
    x += tile + GcDip(8, dpi);
    int right = r.right - GcDip(8, dpi);
    if (Kind != 0 && (st.Hot || (st.Selected && st.Focused)))
    {
        // the stage / unstage button (also reachable by Space and the context menu)
        RECT b = GcRowButton(*l, r);
        GcRoundRect(dc, b, GcDip(4, dpi), st.Selected ? (st.HasFocus ? p.SelFocusBg : p.SelNoFocusBg) : p.Hover, GcRowFg2(st), true);
        int is = GcDip(16, dpi);
        GcDrawIcon(dc, Kind == 1 ? IDR_GCI_UNSTAGE : IDR_GCI_STAGE, b.left + (b.right - b.left - is) / 2, b.top + (b.bottom - b.top - is) / 2, is);
        right = b.left - GcDip(6, dpi);
    }
    std::wstring name, folder;
    GcSplitPath(fi.Path, &name, &folder);
    std::wstring extra;
    if (!fi.OrigPath.empty() && fi.OrigPath != fi.Path)
        extra = L"  \x2190 " + GcW(fi.OrigPath);
    if (fi.Submodule)
        extra += L"  [" + GcStr(IDS_S_SUBMODULE) + L"]";
    if (fi.Conflict && !fi.ConflictKind.empty())
    {
        CGcTabRepo* repo = Frame != nullptr ? Frame->Repo() : nullptr;
        int w = SalGitConflictWords(fi.ConflictKind, repo != nullptr && repo->State.Rebase);
        extra += L"  (" + (w >= 0 ? GcStr(IDS_K_BOTHCHANGED + w) : GcW(fi.ConflictKind)) + L")";
    }
    int nw = GcTextWidth(dc, name, f.Normal);
    RECT nr = {x, r.top, (std::min)(right, x + nw + 1), r.bottom};
    GcText(dc, name, nr, GcRowFg(st), f.Normal);
    int fx = nr.right + GcDip(10, dpi);
    if (fx < right && (!folder.empty() || !extra.empty()))
    {
        RECT fr = {fx, r.top, right, r.bottom};
        GcText(dc, folder + extra, fr, GcRowFg2(st), f.Normal);
    }
}

std::wstring CGcFilesView::ListTooltip(CGcList* l, int row, POINT client)
{
    if (row < 0 || row >= (int)Files.size())
        return std::wstring();
    const CGcFileItem& fi = Files[row];
    if (Kind != 0)
    {
        RECT rr = List.RowRect(row);
        RECT b = GcRowButton(List, rr);
        if (PtInRect(&b, client))
            return GcStr(Kind == 1 ? IDS_M_UNSTAGE : IDS_M_STAGE);
    }
    std::wstring t = GcW(fi.Path);
    if (!fi.OrigPath.empty() && fi.OrigPath != fi.Path)
        t += L"\n\x2190 " + GcW(fi.OrigPath);
    return t;
}

bool CGcFilesView::ListClick(CGcList* l, int row, POINT client, bool dbl)
{
    if (Kind == 0 || row < 0 || row >= (int)Files.size() || dbl)
        return false;
    RECT rr = List.RowRect(row);
    RECT b = GcRowButton(List, rr);
    if (!PtInRect(&b, client))
        return false;
    // the row button works on the row (and on the selection when the row is in it)
    if (!List.IsSelected(row))
        List.SelectOnly(row);
    Frame->FilesFocus = this;
    Frame->OnCommand(Kind == 1 ? CM_UNSTAGE : CM_STAGE, NULL, 0);
    return true;
}

void CGcFilesView::ListActivate(CGcList* l, int row)
{
    if (row < 0 || row >= (int)Files.size())
        return;
    Frame->FilesFocus = this;
    Frame->ShowDiff(Files[row], Kind, ContextA, ContextB);
}

bool CGcFilesView::ListKey(CGcList* l, UINT vk)
{
    Frame->FilesFocus = this;
    if (vk == VK_SPACE && Kind != 0)
    {
        Frame->OnCommand(Kind == 1 ? CM_UNSTAGE : CM_STAGE, NULL, 0);
        return true;
    }
    if (vk == VK_DELETE && Kind == 2)
    {
        Frame->OnCommand(CM_DISCARD, NULL, 0);
        return true;
    }
    return false;
}

void CGcFilesView::ListSelChanged(CGcList* l)
{
    Frame->FilesFocus = this;
    // the header's "... Selected" button acts only on a selection
    if (Kind == 1)
        Header.SetEnabled(CM_B_UNSTAGESEL_S, !Selected().empty());
    else if (Kind == 2)
        Header.SetEnabled(CM_B_STAGESEL_S, !Selected().empty());
}

void CGcFilesView::ListScrolled(CGcList* l)
{
    // the stacked History layout sizes this list by its rows: a new count lays the window out again
    if (Kind == 0 && LaidOutCount >= 0 && (int)Files.size() != LaidOutCount && Frame != nullptr && Frame->HWindow != NULL)
    {
        LaidOutCount = (int)Files.size();
        PostMessageW(Frame->HWindow, WM_GC_RELAYOUT, 0, 0);
    }
}

void CGcFilesView::ListFocusChanged(CGcList* l, bool focus)
{
    if (focus)
        Frame->FilesFocus = this;
}

void CGcFilesView::ListContext(CGcList* l, int row, POINT screen)
{
    if (row < 0 || row >= (int)Files.size())
        return;
    Frame->FilesFocus = this;
    CGcTabRepo* repo = Frame->Repo();
    if (repo == nullptr)
        return;
    std::vector<CGcFileItem> sel = Selected();
    bool busy = repo->BusyOp != 0;
    bool anyConflict = false, anyUntracked = false, anyTracked = false;
    for (const CGcFileItem& f : sel)
    {
        anyConflict |= f.Conflict;
        anyUntracked |= f.Status == '?';
        anyTracked |= f.Status != '?' && f.Status != '!';
    }
    HMENU m = CreatePopupMenu();
    if (Kind == 2)
    {
        GcMenuAdd(m, CM_STAGE, GcStr(IDS_M_STAGE), !busy);
        GcMenuAdd(m, CM_DISCARD, GcStr(IDS_M_DISCARD), !busy);
        GcMenuAdd(m, CM_REMOVE, GcStr(IDS_M_REMOVE), !busy);
        GcMenuAddSep(m);
        if (anyConflict)
        {
            GcMenuAdd(m, CM_USEMINE, GcStr(IDS_M_USEMINE), !busy);
            GcMenuAdd(m, CM_USETHEIRS, GcStr(IDS_M_USETHEIRS), !busy);
            GcMenuAdd(m, CM_MERGETOOL, GcStr(IDS_M_MERGETOOL), !busy);
            GcMenuAdd(m, CM_RESOLVE_FC, GcStr(IDS_M_RESOLVE_FC), !busy);
            GcMenuAdd(m, CM_MARKRESOLVED, GcStr(IDS_M_MARKRESOLVED), !busy);
            GcMenuAddSep(m);
        }
        GcMenuAdd(m, CM_IGNORE, GcStr(IDS_M_IGNORE), !busy && anyUntracked);
        GcMenuAdd(m, CM_STOPTRACKING, GcStr(IDS_M_STOPTRACKING), !busy && anyTracked && !anyUntracked);
        GcMenuAdd(m, CM_LFS_TRACKFILE, GcStr(IDS_M_LFS_TRACKFILE), !busy && GcDetectGitCached().Lfs.Valid);
        GcMenuAddSep(m);
    }
    else if (Kind == 1)
    {
        GcMenuAdd(m, CM_UNSTAGE, GcStr(IDS_M_UNSTAGE), !busy);
        GcMenuAddSep(m);
    }
    GcMenuAdd(m, CM_SHOWDIFF, GcStr(IDS_M_SHOWDIFF));
    GcMenuAdd(m, CM_VIEWFILE, GcStr(IDS_M_VIEWFILE));
    GcMenuAdd(m, CM_EDITFILE, GcStr(IDS_M_EDITFILE), Kind != 0 || ContextB.empty());
    GcMenuAddSep(m);
    GcMenuAdd(m, CM_SHOWINPANEL, GcStr(IDS_M_SHOWINPANEL));
    GcMenuAdd(m, CM_COPYPATH, GcStr(IDS_M_COPYPATH));
    int cmd = GcTrackMenu(m, Frame->HWindow, screen.x, screen.y);
    DestroyMenu(m);
    if (cmd == CM_SHOWINPANEL)
    {
        std::wstring p = Frame->AbsPath(sel.front().Path);
        if (!p.empty()) // (D-F6)
            GcPostMainRequest(gmrShowInPanel, p);
    }
    else if (cmd != 0)
        Frame->OnCommand(cmd, NULL, 0);
}

// ---------------------------------------------------------------------------
// commit details

HWND CGcDetailsView::Create(HWND parent, int id)
{
    // (503: WS_CLIPSIBLINGS - the progress strip may lie over its bottom, FR-011)
    CGcWnd::Create(L"TandemGitClientWidget", WS_CHILD | WS_CLIPCHILDREN | WS_CLIPSIBLINGS, 0, parent, id);
    Message = GcCreateEdit(HWindow, IDW_DETAILSMSG, true, true, std::wstring());
    SendMessageW(Message, EM_SETMARGINS, EC_LEFTMARGIN | EC_RIGHTMARGIN, MAKELPARAM(0, 0));
    return HWindow;
}

void CGcDetailsView::SetCommit(const CSalGitShowRecord* rec, const std::wstring& placeholder)
{
    HasCommit = rec != nullptr;
    if (rec != nullptr)
        Rec = *rec;
    Placeholder = placeholder;
    std::wstring body;
    if (HasCommit)
    {
        // CRLF for the edit
        std::wstring b = GcW(Rec.Body);
        for (wchar_t ch : b)
        {
            if (ch == L'\n')
                body += L"\r\n";
            else if (ch != L'\r')
                body += ch;
        }
    }
    SetWindowTextW(Message, body.c_str());
    ShowWindow(Message, HasCommit ? SW_SHOWNA : SW_HIDE);
    Layout();
    Invalidate();
}

void CGcDetailsView::Layout()
{
    if (HWindow == NULL)
        return;
    RECT c;
    GetClientRect(HWindow, &c);
    const CGcFonts& f = GcFonts(Dpi());
    int lh = f.NormalH + Dip(6);
    int rows = 4 + (Rec.Decorations.empty() ? 0 : 1) + (Rec.CommitterName != Rec.AuthorName || Rec.CommitterEmail != Rec.AuthorEmail ? 1 : 0);
    HeaderHeight = Dip(12) + rows * lh + Dip(10);
    int pad = Dip(12);
    MoveWindow(Message, pad, HeaderHeight + Dip(4), (std::max)(0, (int)c.right - 2 * pad), (std::max)(0, (int)c.bottom - HeaderHeight - Dip(8)), TRUE);
}

void CGcDetailsView::Paint(HDC dc)
{
    const CGcPalette& p = GcPal();
    UINT dpi = Dpi();
    const CGcFonts& f = GcFonts(dpi);
    RECT c;
    GetClientRect(HWindow, &c);
    GcFill(dc, c, p.BgContent);
    Links.clear();
    CopyRect = {0, 0, 0, 0};
    if (!HasCommit)
    {
        RECT tr = {Dip(16), Dip(16), c.right - Dip(16), c.bottom};
        GcText(dc, Placeholder, tr, p.Text2, f.Normal, DT_LEFT | DT_TOP | DT_WORDBREAK);
        return;
    }
    int pad = Dip(12);
    int avatar = Dip(40);
    GcDrawAvatar(dc, pad, Dip(12), avatar, GcW(Rec.AuthorName), Rec.AuthorEmail);
    int lx = pad + avatar + Dip(12);
    int labelW = 0;
    int labels[] = {IDS_D_COMMIT, IDS_D_PARENTS, IDS_D_AUTHOR, IDS_D_COMMITTER, IDS_D_DATE, IDS_D_REFS};
    for (int id : labels)
        labelW = (std::max)(labelW, GcTextWidth(dc, GcStr(id), f.Normal));
    int vx = lx + labelW + Dip(10);
    int lh = f.NormalH + Dip(6);
    int y = Dip(12);
    auto label = [&](int id)
    {
        RECT lr = {lx, y, vx, y + lh};
        GcText(dc, GcStr(id), lr, p.Text2, f.Normal);
    };
    // Commit: full SHA + copy button
    label(IDS_D_COMMIT);
    {
        // never a cut SHA: the full one when it fits, else the short one (the copy button and the
        // tooltip give the full)
        std::wstring sha = GcW(Rec.Oid);
        int w = GcTextWidth(dc, sha, f.Mono);
        if (vx + w + 1 > (int)c.right - Dip(40))
        {
            sha = sha.substr(0, 12);
            w = GcTextWidth(dc, sha, f.Mono);
        }
        RECT vr = {vx, y, vx + w + 1, y + lh};
        GcText(dc, sha, vr, p.Text, f.Mono);
        int is = Dip(16);
        CopyRect = {vr.right + Dip(6), y + (lh - is) / 2, vr.right + Dip(6) + is, y + (lh - is) / 2 + is};
        GcDrawIcon(dc, IDR_GCI_COPY, CopyRect.left, CopyRect.top, is);
    }
    y += lh;
    label(IDS_D_PARENTS);
    {
        int x = vx;
        for (size_t i = 0; i < Rec.Parents.size(); i++)
        {
            std::wstring t = GcW(Rec.Parents[i].substr(0, 10));
            int w = GcTextWidth(dc, t, f.Mono);
            RECT lr = {x, y, x + w + 1, y + lh};
            bool hot = HotLink == (int)Links.size();
            HFONT font = f.Mono;
            GcText(dc, t, lr, p.Link, font);
            if (hot)
                GcHLine(dc, lr.left, lr.right, y + lh / 2 + f.MonoH / 2, p.Link);
            Links.push_back({lr, Rec.Parents[i]});
            x += w + Dip(12);
        }
        if (Rec.Parents.empty())
        {
            RECT vr = {vx, y, c.right - pad, y + lh};
            GcText(dc, GcStr(IDS_L_NONE), vr, p.Text2, f.Normal);
        }
    }
    y += lh;
    label(IDS_D_AUTHOR);
    {
        RECT vr = {vx, y, c.right - pad, y + lh};
        GcText(dc, GcW(Rec.AuthorName) + L" <" + GcW(Rec.AuthorEmail) + L">", vr, p.Text, f.Normal);
    }
    y += lh;
    if (Rec.CommitterName != Rec.AuthorName || Rec.CommitterEmail != Rec.AuthorEmail)
    {
        label(IDS_D_COMMITTER);
        RECT vr = {vx, y, c.right - pad, y + lh};
        GcText(dc, GcW(Rec.CommitterName) + L" <" + GcW(Rec.CommitterEmail) + L">", vr, p.Text, f.Normal);
        y += lh;
    }
    label(IDS_D_DATE);
    {
        RECT vr = {vx, y, c.right - pad, y + lh};
        GcText(dc, GcFormatIsoTime(Rec.AuthorDate), vr, p.Text, f.Normal);
    }
    y += lh;
    if (!Rec.Decorations.empty())
    {
        label(IDS_D_REFS);
        CGcTabRepo* repo = Frame->Repo();
        std::vector<std::pair<std::string, std::string>> none;
        int x = vx;
        int ch = RowDip(18);
        for (const CSalGitBadge& b : SalGitBadges(SalGitParseDecorations(Rec.Decorations), repo != nullptr ? repo->Upstreams : none))
        {
            if (x > c.right - Dip(60))
                break;
            x += GcDrawChip(dc, x, y + (lh - ch) / 2, ch, GcW(b.Text), p.Chips[GcChipOf(b.Kind)], f.Small, GcChipIcon(b.Kind, b.Synced), dpi) + Dip(4);
        }
        y += lh;
    }
    GcHLine(dc, pad, c.right - pad, HeaderHeight - Dip(2), p.Line);
}

LRESULT CGcDetailsView::WndProc(UINT msg, WPARAM wParam, LPARAM lParam)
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
        Layout();
        Invalidate();
        return 0;
    case WM_CTLCOLORSTATIC:
    case WM_CTLCOLOREDIT:
    {
        // the message: content background, normal text
        HDC dc = (HDC)wParam;
        const CGcPalette& p = GcPal();
        SetTextColor(dc, p.Text);
        SetBkColor(dc, p.BgContent);
        static HBRUSH br = NULL;
        static COLORREF brc = CLR_INVALID;
        if (br == NULL || brc != p.BgContent)
        {
            if (br != NULL)
                DeleteObject(br);
            br = CreateSolidBrush(p.BgContent);
            brc = p.BgContent;
        }
        return (LRESULT)br;
    }
    case WM_MOUSEMOVE:
    {
        POINT pt = {GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
        int hot = -1;
        for (size_t i = 0; i < Links.size(); i++)
            if (PtInRect(&Links[i].first, pt))
                hot = (int)i;
        bool overCopy = PtInRect(&CopyRect, pt) != 0;
        SetCursor(LoadCursor(NULL, hot >= 0 || overCopy ? IDC_HAND : IDC_ARROW));
        if (hot != HotLink)
        {
            HotLink = hot;
            Invalidate();
        }
        if (!Tracking)
        {
            GcTrackLeave(HWindow);
            Tracking = true;
        }
        return 0;
    }
    case WM_MOUSELEAVE:
        Tracking = false;
        if (HotLink >= 0)
        {
            HotLink = -1;
            Invalidate();
        }
        return 0;
    case WM_SETCURSOR:
        if (LOWORD(lParam) == HTCLIENT && (HWND)wParam == HWindow)
            return TRUE; // set in WM_MOUSEMOVE
        break;
    case WM_LBUTTONDOWN:
    {
        POINT pt = {GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
        if (PtInRect(&CopyRect, pt))
        {
            GcCopyText(Frame->HWindow, GcW(Rec.Oid));
            return 0;
        }
        for (auto& l : Links)
            if (PtInRect(&l.first, pt))
            {
                std::string oid = l.second;
                Frame->NavigateTo(oid);
                return 0;
            }
        return 0;
    }
    case WM_CONTEXTMENU:
        if ((HWND)wParam == Message)
            break; // the edit's own menu (Copy, Select All)
        if (HasCommit)
        {
            Frame->CtxOid = Rec.Oid;
            HMENU m = CreatePopupMenu();
            GcMenuAdd(m, CM_COPYSHA, GcStr(IDS_M_COPYSHA));
            GcMenuAdd(m, CM_COPYMESSAGE, GcStr(IDS_M_COPYMESSAGE));
            int cmd = GcTrackMenu(m, Frame->HWindow, GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam));
            DestroyMenu(m);
            if (cmd != 0)
                Frame->OnCommand(cmd, NULL, 0);
        }
        return 0;
    }
    return CGcWnd::WndProc(msg, wParam, lParam);
}

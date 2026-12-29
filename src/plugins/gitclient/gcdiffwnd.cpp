// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later
//
// gcdiffwnd.cpp - the diff window (gcdiffwnd.h).

#include "precomp.h"
#include "gcframe.h"
#include "gccmds.h"
#include "gcops.h"
#include "gcdiffwnd.h"
#include "gcform.h"
#include "../../common/salgitpatch.h"

#define GC_DIFF_CLASS L"TandemGitClientDiff"

enum
{
    DC_MODE = 100,
    DC_OPTIONS,
    DC_COMPARE,
    DC_REFRESH,
    DC_STAGELINES,
    DC_UNSTAGELINES,
    DC_DISCARDLINES,
    DC_SHOWANYWAY,
};

class CGcDiffWnd;

class CGcDiffBody : public CGcWnd
{
public:
    CGcDiffWnd* Owner = nullptr;
    virtual LRESULT WndProc(UINT msg, WPARAM wParam, LPARAM lParam) override;
};

class CGcDiffWnd : public CGcWnd
{
public:
    CGcFrame* Frame = nullptr;
    HWND FrameHwnd = NULL;
    int TabId = 0;
    CGcFileItem File;
    int Kind = 0;
    std::string A, B, Parent;
    CGcBand Header;
    CGcDiffBody Body;
    CGcVeil Veil;        // 461 (FR-023): over the content while the repository is locked
    bool Locked = false; // (LockFilter drops the content's input)
    CSalGitDiff Diff;
    bool Loading = false, Loaded = false;
    std::wstring LoadError;
    unsigned Gen = 0;
    bool SideBySide = false, IgnoreWs = false, ShowWs = false, ShowLarge = false;
    int Context = 3, TabWidth = 4, CodePage = 0; // 0 automatic, 1 UTF-8, 2 ANSI, 3 OEM
    UINT DecodedCp = CP_UTF8;

    struct Row
    {
        char Type = 'n'; // 'h' hunk header, 'l' line, 'n' notice
        int Hunk = -1, Line = -1, Left = -1, Right = -1;
        std::wstring Text;
    };
    std::vector<Row> Rows;
    std::map<long long, std::vector<CSalGitRange>> Words;
    CSalGitLineSel Sel;
    int AnchorRow = -1;
    int WheelRest = 0; // review round 4 (E-F7): what a fine wheel step left
    bool Dragging = false;
    int Top = 0, ScrollX = 0, MaxTextW = 0;
    int ScrollDepth = 0; // UpdateScroll nested by the size change a shown bar makes
    struct HitBtn
    {
        RECT R;
        int Hunk, Action; // 0 stage, 1 unstage, 2 discard
    };
    std::vector<HitBtn> Buttons;
    int HotBtn = -1;

    bool CreateWnd();
    void Load();
    void Rebuild();
    void UpdateHeader();
    void UpdateTitle();
    void Layout();
    void UpdateScroll();
    void Paint(HDC dc);
    // 22 px rows at 96 DPI: the hunk header's buttons get a 20 px click target (F31)
    int RowH() const { return GcFonts(Dpi()).MonoH + Dip(7); }
    int VisibleRows() const;
    int TextLeft() const; // unified: the x where the code starts
    int RowAt(int y) const { return Top + y / (std::max)(1, RowH()); }
    const char* Refusal() const;
    void SelectRow(int row, bool on);
    void SelectRange(int a, int b, bool add);
    int SelectedCount() const { return SalGitSelectedChanges(Diff, Sel); }
    void ApplySel(CSalGitPatchMode mode, const CSalGitLineSel& sel, int hunkForText);
    void OpenComparator();
    void CopyText();
    void JumpHunk(bool next);
    void ScrollTo(int top);
    std::wstring Dec(const std::string& bytes) const;
    int DrawCode(HDC dc, int x, int y, const std::string& bytes, const std::vector<CSalGitRange>* words, COLORREF wordBg, COLORREF fg,
                 const RECT& clip);
    void SavePlacement();
    virtual LRESULT WndProc(UINT msg, WPARAM wParam, LPARAM lParam) override;
    LRESULT BodyProc(UINT msg, WPARAM wParam, LPARAM lParam);
};

static thread_local std::vector<CGcDiffWnd*>* GcDiffWnds = nullptr;
static thread_local std::vector<CGcDiffWnd*>* GcDiffClosed = nullptr; // destroyed windows, objects not deleted yet

void GcDiffWindowsFlushClosed()
{
    if (GcDiffClosed == nullptr)
        return;
    std::vector<CGcDiffWnd*> v;
    v.swap(*GcDiffClosed);
    delete GcDiffClosed;
    GcDiffClosed = nullptr;
    for (CGcDiffWnd* w : v)
        delete w;
}

LRESULT CGcDiffBody::WndProc(UINT msg, WPARAM wParam, LPARAM lParam)
{
    if (Owner != nullptr)
        return Owner->BodyProc(msg, wParam, lParam);
    return CGcWnd::WndProc(msg, wParam, lParam);
}

// ---------------------------------------------------------------------------
// opening

void GcShowDiffWindow(CGcFrame* f, const CGcFileItem& file, int kind, const std::string& a, const std::string& b)
{
    CGcTabRepo* repo = f->Repo();
    if (repo == nullptr)
        return;
    if (GcDiffWnds != nullptr)
        for (CGcDiffWnd* w : *GcDiffWnds)
            if (w->TabId == repo->Id && w->Kind == kind && w->A == a && w->B == b && w->File.Path == file.Path && w->HWindow != NULL)
            {
                if (IsIconic(w->HWindow))
                    ShowWindow(w->HWindow, SW_RESTORE);
                SetForegroundWindow(w->HWindow);
                w->Load();
                return;
            }
    CGcDiffWnd* w = new CGcDiffWnd;
    w->Frame = f;
    w->FrameHwnd = f->HWindow;
    w->TabId = repo->Id;
    w->File = file;
    w->Kind = kind;
    w->A = a;
    w->B = b;
    if (kind == 0 && a.empty() && !b.empty())
    {
        int row = repo->Graph->RowOf(b);
        if (row >= 0 && row < (int)repo->Commits.size() && !repo->Commits[row].Parents.empty())
            w->Parent = repo->Commits[row].Parents.front();
        else if (row < 0)
            w->Parent = b + "^1";
    }
    CGcOptions o = GcConfigGet().Options;
    w->SideBySide = o.DiffSideBySide != FALSE;
    w->IgnoreWs = o.DiffIgnoreWhitespace != FALSE;
    w->ShowWs = o.DiffShowWhitespace != FALSE;
    w->Context = o.DiffContext;
    w->TabWidth = o.DiffTabWidth > 0 ? o.DiffTabWidth : 4;
    if (!w->CreateWnd())
    {
        delete w;
        return;
    }
    if (GcDiffWnds == nullptr)
        GcDiffWnds = new std::vector<CGcDiffWnd*>;
    GcDiffWnds->push_back(w);
    w->Load();
}

void GcDiffWindowsThemeChanged()
{
    if (GcDiffWnds == nullptr)
        return;
    static UINT fonts = 0; // feature 570: the lines are measured again only for another size of the text
    bool newFonts = GcFontsRefresh() != fonts;
    fonts = GcFontsRefresh();
    for (CGcDiffWnd* w : *GcDiffWnds)
        if (w->HWindow != NULL)
        {
            SalamanderGeneral->ThemeApplyToTopLevel(w->HWindow);
            w->Veil.OnThemeChanged();
            w->UpdateHeader();
            if (newFonts)
                w->Rebuild();
            w->Layout();
            RedrawWindow(w->HWindow, NULL, NULL, RDW_INVALIDATE | RDW_ALLCHILDREN | RDW_FRAME);
        }
}

void GcDiffWindowsLock(int tabId, bool locked, bool veil)
{
    if (GcDiffWnds == nullptr)
        return;
    for (CGcDiffWnd* w : *GcDiffWnds)
        if (w->TabId == tabId && w->HWindow != NULL)
        {
            w->Locked = locked;
            if (veil)
            {
                if (w->Veil.HWindow == NULL)
                    w->Veil.CreateVeil(w->HWindow);
                RECT rc;
                GetClientRect(w->HWindow, &rc);
                w->Veil.Place(rc, true);
            }
            else
                w->Veil.Hide();
        }
}

bool GcDiffWindowLocked(HWND top)
{
    if (GcDiffWnds == nullptr || top == NULL)
        return false;
    for (CGcDiffWnd* w : *GcDiffWnds)
        if (w->HWindow == top)
            return w->Locked;
    return false;
}

void GcDiffWindowsRepoChanged(int tabId)
{
    if (GcDiffWnds == nullptr)
        return;
    for (CGcDiffWnd* w : *GcDiffWnds)
        if (w->TabId == tabId && w->HWindow != NULL)
            w->Load();
}

bool CGcDiffWnd::CreateWnd()
{
    static bool registered = false;
    if (!registered)
    {
        GcRegisterWidgetClasses();
        WNDCLASSEXW wc = {sizeof(wc)};
        wc.style = CS_DBLCLKS;
        wc.lpfnWndProc = CGcWnd::StaticProc;
        wc.hInstance = DLLInstance;
        wc.hCursor = LoadCursor(NULL, IDC_ARROW);
        wc.lpszClassName = GC_DIFF_CLASS;
        wc.hIcon = GcCreateSvgIcon(IDR_GC_APPICON, GetSystemMetrics(SM_CXICON));
        wc.hIconSm = GcCreateSvgIcon(IDR_GC_APPICON, GetSystemMetrics(SM_CXSMICON));
        registered = RegisterClassExW(&wc) != 0 || GetLastError() == ERROR_CLASS_ALREADY_EXISTS;
    }
    UINT dpi = GetDpiForWindow(FrameHwnd);
    RECT fr;
    GetWindowRect(FrameHwnd, &fr);
    int w = GcDip(1000, dpi), h = GcDip(700, dpi);
    int x = fr.left + ((fr.right - fr.left) - w) / 2, y = fr.top + ((fr.bottom - fr.top) - h) / 2;
    CGcConfig cfg = GcConfigGet();
    bool maximize = false;
    if (cfg.Window.DiffPlace.length == sizeof(WINDOWPLACEMENT))
    {
        RECT r = cfg.Window.DiffPlace.rcNormalPosition;
        SalamanderGeneral->MultiMonEnsureRectVisible(&r, TRUE);
        x = r.left;
        y = r.top;
        w = r.right - r.left;
        h = r.bottom - r.top;
        maximize = cfg.Window.DiffPlace.showCmd == SW_SHOWMAXIMIZED;
    }
    // a second window is offset so that it does not hide the first
    if (GcDiffWnds != nullptr && !GcDiffWnds->empty())
    {
        int off = GcDip(24, dpi) * (int)(GcDiffWnds->size() % 8);
        x += off;
        y += off;
    }
    if (CreateWindowExW(0, GC_DIFF_CLASS, L"", WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN, x, y, w, h, FrameHwnd, NULL, DLLInstance, this) == NULL)
        return false;
    SalamanderGeneral->ThemeApplyToTopLevel(HWindow);
    UpdateTitle();
    ShowWindow(HWindow, maximize ? SW_SHOWMAXIMIZED : SW_SHOWNORMAL);
    SetFocus(Body.HWindow);
    return true;
}

void CGcDiffWnd::UpdateTitle()
{
    std::wstring ctx;
    if (Kind == 2)
        ctx = GcStr(IDS_DF_CTX_WORKTREE);
    else if (Kind == 1)
        ctx = GcStr(IDS_DF_CTX_INDEX);
    else if (B.empty())
        ctx = GcFormatStr(IDS_DF_CTX_BETWEEN, GcW(A.substr(0, 7)).c_str(), GcStr(IDS_H_UNCOMMITTED).c_str());
    else if (A.empty())
        ctx = GcFormatStr(IDS_DF_CTX_COMMIT, GcW(B.substr(0, 7)).c_str());
    else
        ctx = GcFormatStr(IDS_DF_CTX_BETWEEN, GcW(A.substr(0, 7)).c_str(), GcW(B.substr(0, 7)).c_str());
    std::string name = File.Path;
    size_t sl = name.rfind('/');
    if (sl != std::string::npos)
        name = name.substr(sl + 1);
    SplSetWindowTitleW(HWindow, GcFormatStr(IDS_DF_TITLE, GcW(name).c_str(), ctx.c_str()).c_str()); // 455 H6
}

void CGcDiffWnd::SavePlacement()
{
    WINDOWPLACEMENT wp = {sizeof(wp)};
    if (HWindow != NULL && GetWindowPlacement(HWindow, &wp))
        GcConfigChange([&](CGcConfig& c)
                       { c.Window.DiffPlace = wp; });
}

// ---------------------------------------------------------------------------
// loading

void CGcDiffWnd::Load()
{
    CGcTabRepo* repo = Frame->TabById(TabId);
    if (repo == nullptr)
    {
        LoadError = GcStr(IDS_DF_NODIFF);
        Rebuild();
        return;
    }
    std::wstring U = L"-U" + std::to_wstring(Context);
    std::vector<std::wstring> a;
    bool untracked = Kind == 2 && File.Status == '?';
    if (untracked)
    {
        a = {L"diff", L"--no-index", L"--no-ext-diff", L"--no-textconv", L"--no-color", U};
        if (IgnoreWs)
            a.push_back(L"-w");
        a.push_back(L"--");
        a.push_back(L"/dev/null");
        a.push_back(GcW(File.Path));
    }
    else
    {
        bool show = Kind == 0 && A.empty() && !B.empty() && Parent.empty();
        if (show)
            a = {L"show", L"--format=", L"--no-ext-diff", L"--no-textconv", L"--no-color", L"--diff-merges=first-parent", U, L"-M"};
        else
            a = {L"diff", L"--no-ext-diff", L"--no-textconv", L"--no-color", U, L"-M"};
        if (IgnoreWs)
            a.push_back(L"-w");
        if (Kind == 1)
            a.push_back(L"--cached");
        else if (Kind == 0)
        {
            if (show)
                a.push_back(GcW(B));
            else if (B.empty())
                a.push_back(GcW(A));
            else
            {
                a.push_back(GcW(A.empty() ? Parent : A));
                a.push_back(GcW(B));
            }
        }
        a.push_back(L"--");
        a.push_back(GcW(File.Path));
        if (!File.OrigPath.empty())
            a.push_back(GcW(File.OrigPath));
    }
    CGcRepoCtx ctx = repo->Ctx();
    unsigned gen = ++Gen;
    Loading = true;
    UpdateHeader();
    auto out = std::make_shared<CGcResult>();
    auto parsed = std::make_shared<CSalGitDiff>();
    DWORD ae = GcAsync(
        HWindow,
        [ctx, a, out, parsed, untracked]()
        {
            // review round 4 (verification F1): a diff window reloads at once after a job - before the
            // refresh's recheck; a work-tree diff runs clean filters
            GcTrustRecheck(ctx);
            CGcRun run = ctx.Make(a);
            run.OutLimit = 32u * 1024 * 1024; // 455 P8: (256 MiB read whole froze and filled memory)
            *out = GcRun(run);
            // review round 4 (C-F2): under 32 MiB, millions of short lines became millions of parsed
            // lines and painted rows (about 850 MB) - too many lines is "too large" as well
            if (!out->OutCut && SalGitTooManyLines(out->Out, SALGIT_DIFF_MAX_LINES))
                out->OutCut = true;
            if (out->OutCut)
            {
                std::string().swap(out->Out);
                return;
            }
            // parsed here, not on the window's thread: a large diff does not freeze the window
            if (out->Ok() || (untracked && out->Exit == 1 && !out->Out.empty()))
            {
                *parsed = SalGitParseUnifiedDiff(out->Out);
                std::string().swap(out->Out);
            }
        },
        [this, gen, out, parsed, untracked]()
        {
            if (gen != Gen)
                return;
            Loading = false;
            Loaded = true;
            bool ok = !out->OutCut && (out->Ok() || (untracked && out->Exit == 1));
            LoadError = out->OutCut ? GcStr(IDS_DF_TOOLARGE) : ok ? std::wstring()
                                                                  : out->Message();
            Diff = ok ? std::move(*parsed) : CSalGitDiff();
            // one code page for the whole diff (Q043): UTF-8 when every line is valid UTF-8
            DecodedCp = CodePage == 1 ? CP_UTF8 : CodePage == 2 ? CP_ACP
                                              : CodePage == 3   ? CP_OEMCP
                                                                : CP_UTF8;
            if (CodePage == 0)
                for (const CSalGitHunk& h : Diff.Hunks)
                    for (const CSalGitDiffLine& l : h.Lines)
                        if (DecodedCp == CP_UTF8 && !SalGitIsValidUtf8(l.Bytes.data(), l.Bytes.size()))
                            DecodedCp = CP_ACP;
            int keepTop = Top;
            Rebuild();
            ScrollTo(keepTop);
        });
    if (ae != 0) // (458 review round 1, V1-4: no worker - the window is not left loading; it says why)
    {
        Loading = false;
        Loaded = true;
        LoadError = GcAsyncFailText(ae);
        Diff = CSalGitDiff();
        UpdateHeader();
        Rebuild();
    }
}

void CGcDiffWnd::Rebuild()
{
    Rows.clear();
    Words.clear();
    Buttons.clear();
    Sel = SalGitSelectNone(Diff);
    AnchorRow = -1;
    MaxTextW = 0;
    auto notice = [&](const std::wstring& t)
    {
        Row r;
        r.Type = 'n';
        r.Text = t;
        Rows.push_back(r);
    };
    if (!LoadError.empty())
        notice(LoadError);
    else if (Loaded)
    {
        if (Diff.Binary)
            notice(GcStr(IDS_DF_BINARY));
        if (!Diff.OldMode.empty() && !Diff.NewMode.empty() && Diff.OldMode != Diff.NewMode)
            notice(GcFormatStr(IDS_DF_MODE, GcW(Diff.OldMode).c_str(), GcW(Diff.NewMode).c_str()));
        if (Diff.LfsPointer)
        {
            std::string oid;
            for (const CSalGitHunk& h : Diff.Hunks)
                for (const CSalGitDiffLine& l : h.Lines)
                    if (l.Op != '-' && l.Bytes.compare(0, 4, "oid ") == 0)
                        oid = l.Bytes.substr(4);
            notice(GcFormatStr(IDS_DF_LFS, GcW(SalGitTrimEol(oid)).c_str()));
        }
        if (!Diff.Valid || (Diff.Hunks.empty() && !Diff.Binary))
            notice(GcStr(IDS_DF_NODIFF));
        else if (!ShowLarge && SalGitDiffTooLarge(Diff.BytesTotal, Diff.ChangedLines))
            notice(GcFormatStr(IDS_DF_LARGE, Diff.ChangedLines));
        else
        {
            // word highlights: the k-th '-' line of a run against the k-th '+' line
            for (int h = 0; h < (int)Diff.Hunks.size(); h++)
            {
                const auto& L = Diff.Hunks[h].Lines;
                int i = 0;
                while (i < (int)L.size())
                {
                    if (L[i].Op == ' ')
                    {
                        i++;
                        continue;
                    }
                    std::vector<int> minus, plus;
                    while (i < (int)L.size() && L[i].Op == '-')
                        minus.push_back(i++);
                    while (i < (int)L.size() && L[i].Op == '+')
                        plus.push_back(i++);
                    for (size_t k = 0; k < minus.size() && k < plus.size(); k++)
                    {
                        std::vector<CSalGitRange> ra, rb;
                        SalGitIntraLine(L[minus[k]].Bytes, L[plus[k]].Bytes, &ra, &rb);
                        Words[((long long)h << 32) | minus[k]] = ra;
                        Words[((long long)h << 32) | plus[k]] = rb;
                    }
                }
                for (const CSalGitDiffLine& l : L)
                    MaxTextW = (std::max)(MaxTextW, (int)l.Bytes.size());
            }
            if (SideBySide)
            {
                for (const CSalGitSideRow& s : SalGitSideBySide(Diff))
                {
                    Row r;
                    r.Type = s.HunkHeader ? 'h' : 'l';
                    r.Hunk = s.Hunk;
                    r.Left = s.Left;
                    r.Right = s.Right;
                    Rows.push_back(r);
                }
            }
            else
                for (int h = 0; h < (int)Diff.Hunks.size(); h++)
                {
                    Row hr;
                    hr.Type = 'h';
                    hr.Hunk = h;
                    Rows.push_back(hr);
                    for (int i = 0; i < (int)Diff.Hunks[h].Lines.size(); i++)
                    {
                        Row r;
                        r.Type = 'l';
                        r.Hunk = h;
                        r.Line = i;
                        Rows.push_back(r);
                    }
                }
        }
    }
    MaxTextW = MaxTextW * GcFonts(Dpi()).MonoW + Dip(48);
    UpdateHeader();
    UpdateScroll();
    if (Body.HWindow != NULL)
        InvalidateRect(Body.HWindow, NULL, FALSE);
}

const char* CGcDiffWnd::Refusal() const
{
    if (Kind == 0)
        return "commit";
    if (File.Conflict)
        return "conflict";
    if (Kind == 2 && File.Status == '?')
        return "untracked";
    if (File.Submodule)
        return "submodule";
    if (IgnoreWs)
        return "whitespace";
    if (!ShowLarge && SalGitDiffTooLarge(Diff.BytesTotal, Diff.ChangedLines))
        return "large";
    return SalGitPartialRefusal(Diff, Context);
}

// ---------------------------------------------------------------------------
// header, layout, scrolling

void CGcDiffWnd::UpdateHeader()
{
    if (Header.HWindow == NULL)
        return;
    // the state for the GUI probes of the feature (window properties, like the Git window's
    // "TcGit.*"): row height in pixels, rows, selected changed lines
    SetPropW(HWindow, L"TcGit.RowH", (HANDLE)(INT_PTR)RowH());
    SetPropW(HWindow, L"TcGit.Rows", (HANDLE)(INT_PTR)Rows.size());
    SetPropW(HWindow, L"TcGit.Sel", (HANDLE)(INT_PTR)SelectedCount());
    std::vector<CGcBandItem> items;
    CGcBandItem path;
    path.Kind = gbiLabel;
    path.Bold = true;
    path.Text = GcW(File.Path);
    items.push_back(path);
    CGcBandItem kind;
    kind.Kind = gbiCounter;
    if (Loading)
        kind.Text = GcStr(IDS_H_LOADING);
    else if (Diff.Kind == sgdkAdded)
        kind.Text = GcStr(IDS_DF_ADDED);
    else if (Diff.Kind == sgdkDeleted)
        kind.Text = GcStr(IDS_DF_DELETED);
    else if (Diff.Kind == sgdkRenamed || Diff.Kind == sgdkCopied)
        kind.Text = GcFormatStr(IDS_DF_RENAMED, GcW(Diff.OldPath.empty() ? File.OrigPath : Diff.OldPath).c_str());
    else
        kind.Text = GcStr(IDS_DF_MODIFIED);
    items.push_back(kind);
    CGcBandItem sp;
    sp.Kind = gbiSpacer;
    items.push_back(sp);
    int n = SelectedCount();
    if (!ShowLarge && Diff.Valid && SalGitDiffTooLarge(Diff.BytesTotal, Diff.ChangedLines))
    {
        CGcBandItem b;
        b.Kind = gbiButton;
        b.Id = DC_SHOWANYWAY;
        b.Text = GcStr(IDS_DF_SHOWANYWAY);
        b.Primary = true;
        items.push_back(b);
    }
    if (n > 0 && Refusal() == nullptr)
    {
        if (Kind == 2)
        {
            CGcBandItem st;
            st.Kind = gbiButton;
            st.Id = DC_STAGELINES;
            st.IconId = IDR_GCI_STAGE;
            st.Text = GcFormatStr(IDS_DF_STAGELINES, n);
            st.Primary = true;
            items.push_back(st);
            CGcBandItem di;
            di.Kind = gbiButton;
            di.Id = DC_DISCARDLINES;
            di.IconId = IDR_GCI_DISCARD;
            di.Text = GcFormatStr(IDS_DF_DISCARDLINES, n);
            items.push_back(di);
        }
        else if (Kind == 1)
        {
            CGcBandItem us;
            us.Kind = gbiButton;
            us.Id = DC_UNSTAGELINES;
            us.IconId = IDR_GCI_UNSTAGE;
            us.Text = GcFormatStr(IDS_DF_UNSTAGELINES, n);
            us.Primary = true;
            items.push_back(us);
        }
        CGcBandItem sep;
        sep.Kind = gbiSeparator;
        items.push_back(sep);
    }
    CGcBandItem mode;
    mode.Kind = gbiDropdown;
    mode.Id = DC_MODE;
    mode.Text = GcStr(SideBySide ? IDS_DF_SIDEBYSIDE : IDS_DF_UNIFIED);
    items.push_back(mode);
    CGcBandItem opt;
    opt.Kind = gbiDropdown;
    opt.Id = DC_OPTIONS;
    opt.IconId = IDR_GCI_SETTINGS;
    opt.Tooltip = GcStr(IDS_DF_OPTIONS);
    items.push_back(opt);
    CGcBandItem cmp;
    cmp.Kind = gbiButton;
    cmp.Id = DC_COMPARE;
    cmp.IconId = IDR_GCI_DIFF;
    cmp.Tooltip = GcStr(IDS_DF_OPENFC);
    items.push_back(cmp);
    CGcBandItem rf;
    rf.Kind = gbiButton;
    rf.Id = DC_REFRESH;
    rf.IconId = IDR_GCI_REFRESH;
    rf.Tooltip = GcStr(IDS_DF_REFRESH) + L" (F5)";
    items.push_back(rf);
    Header.SetItems(items);
}

void CGcDiffWnd::Layout()
{
    if (HWindow == NULL || Header.HWindow == NULL)
        return;
    RECT c;
    GetClientRect(HWindow, &c);
    int hh = Header.IdealHeight();
    MoveWindow(Header.HWindow, 0, 0, c.right, hh, TRUE);
    MoveWindow(Body.HWindow, 0, hh, c.right, (std::max)(0, (int)c.bottom - hh), TRUE);
    UpdateScroll();
    if (Veil.IsShown())
        Veil.Place(c, true); // 461: its new size
}

int CGcDiffWnd::VisibleRows() const
{
    RECT r;
    GetClientRect(Body.HWindow, &r);
    return (std::max)(1, (int)(r.bottom / (std::max)(1, RowH())));
}

int CGcDiffWnd::TextLeft() const
{
    return TextDip(SideBySide ? 36 : 36 + 36) + TextDip(16);
}

void CGcDiffWnd::UpdateScroll()
{
    // the bars show only when there is something to scroll; showing one changes the client size,
    // which calls this again (WM_SIZE): one nested pass settles it, no more
    if (Body.HWindow == NULL || ScrollDepth > 1)
        return;
    struct Depth
    {
        int& D;
        Depth(int& d) : D(d) { D++; }
        ~Depth() { D--; }
    } depth(ScrollDepth);
    RECT r;
    GetClientRect(Body.HWindow, &r);
    int vis = VisibleRows();
    int maxTop = (std::max)(0, (int)Rows.size() - vis);
    if (Top > maxTop)
        Top = maxTop;
    SCROLLINFO si = {sizeof(si)};
    si.fMask = SIF_RANGE | SIF_PAGE | SIF_POS;
    si.nMin = 0;
    si.nMax = (std::max)(0, (int)Rows.size() - 1);
    si.nPage = vis;
    si.nPos = Top;
    SetScrollInfo(Body.HWindow, SB_VERT, &si, TRUE);
    int textW = SideBySide ? r.right / 2 - TextLeft() : r.right - TextLeft();
    int maxX = (std::max)(0, MaxTextW - textW);
    if (ScrollX > maxX)
        ScrollX = maxX;
    si.nMax = (std::max)(0, MaxTextW);
    si.nPage = (std::max)(1, textW);
    si.nPos = ScrollX;
    SetScrollInfo(Body.HWindow, SB_HORZ, &si, TRUE);
}

void CGcDiffWnd::ScrollTo(int top)
{
    int maxTop = (std::max)(0, (int)Rows.size() - VisibleRows());
    Top = (std::max)(0, (std::min)(top, maxTop));
    UpdateScroll();
    InvalidateRect(Body.HWindow, NULL, FALSE);
}

void CGcDiffWnd::JumpHunk(bool next)
{
    if (next)
    {
        for (int i = Top + 1; i < (int)Rows.size(); i++)
            if (Rows[i].Type == 'h')
            {
                ScrollTo(i);
                return;
            }
    }
    else
        for (int i = Top - 1; i >= 0; i--)
            if (Rows[i].Type == 'h')
            {
                ScrollTo(i);
                return;
            }
}

// ---------------------------------------------------------------------------
// selection and operations

void CGcDiffWnd::SelectRow(int row, bool on)
{
    if (row < 0 || row >= (int)Rows.size() || Rows[row].Type != 'l')
        return;
    const Row& r = Rows[row];
    if (r.Hunk < 0 || r.Hunk >= (int)Sel.size())
        return;
    for (int i : {r.Line, r.Left, r.Right})
        if (i >= 0 && i < (int)Sel[r.Hunk].size() && Diff.Hunks[r.Hunk].Lines[i].Op != ' ')
            Sel[r.Hunk][i] = on;
}

void CGcDiffWnd::SelectRange(int a, int b, bool add)
{
    if (!add)
        Sel = SalGitSelectNone(Diff);
    if (a > b)
        std::swap(a, b);
    for (int i = a; i <= b; i++)
        SelectRow(i, true);
    UpdateHeader();
    InvalidateRect(Body.HWindow, NULL, FALSE);
}

void CGcDiffWnd::ApplySel(CSalGitPatchMode mode, const CSalGitLineSel& sel, int hunkForText)
{
    // 455 T2: while a question of this thread is open (the frame's or this window's), the
    // line / hunk actions wait - the question may be about to change the tab or the index
    // 461 (FR-023): nor while the tab's repository is locked - also reached from a dialog's own loop
    // (Options open), where the Git window's input filter does not run (review 1 MUST-1)
    if (GcModalDepth > 0 || Locked)
    {
        MessageBeep(MB_OK);
        return;
    }
    if (const char* why = Refusal())
    {
        // 455 D4, D8, O4: reasons with a sentence of their own
        static const struct
        {
            const char* Key;
            int Id;
        } own[] = {{"context", IDS_DF_REFUSE_CONTEXT}, {"rename", IDS_DF_REFUSE_RENAME}, {"combined", IDS_DF_REFUSE_COMBINED}};
        for (auto& r : own)
            if (strcmp(r.Key, why) == 0)
            {
                Frame->ShowInfo(GcStr(r.Id));
                return;
            }
        static const struct
        {
            const char* Key;
            int Id;
        } reasons[] = {{"binary", IDS_DF_BINARY}, {"lfs", IDS_OP_LFS}, {"conflict", IDS_S_CONFLICTS}, {"untracked", IDS_S_UNTRACKED}, {"submodule", IDS_S_SUBMODULE}, {"whitespace", IDS_DF_IGNOREWS}, {"large", IDS_DF_SHOWANYWAY}};
        std::wstring t = GcW(why);
        for (auto& r : reasons)
            if (strcmp(r.Key, why) == 0)
            {
                t.clear();
                for (wchar_t c : GcStr(r.Id))
                    if (c != L'&')
                        t += c;
            }
        Frame->ShowInfo(GcFormatStr(IDS_DF_NOPARTIAL, t.c_str()));
        return;
    }
    std::string patch = SalGitBuildPartialPatch(Diff, sel, mode);
    if (patch.empty())
        return;
    if (mode == sgpmDiscard)
    {
        int n = SalGitSelectedChanges(Diff, sel);
        std::wstring q = hunkForText >= 0 ? GcStr(IDS_Q_DISCARDHUNK) : GcFormatStr(IDS_Q_DISCARDLINES, n);
        if (!GcAskAction(HWindow, q, GcStr(IDS_BTN_DISCARD), 2, true))
            return;
    }
    // the operation runs in the tab of the window
    for (size_t i = 0; i < Frame->Tabs.size(); i++)
        if (Frame->Tabs[i]->Id == TabId && (int)i != Frame->Active)
            Frame->ActivateTab((int)i);
    if (Frame->Repo() == nullptr || Frame->Repo()->Id != TabId)
        return;
    CGcJob job;
    job.OpId = mode == sgpmStage ? IDS_OP_STAGE : mode == sgpmUnstage ? IDS_OP_UNSTAGE
                                                                      : IDS_OP_DISCARD;
    job.Op = mode == sgpmStage ? "stage" : mode == sgpmUnstage ? "unstage"
                                                               : "discard";
    if (mode == sgpmDiscard)
        job.SnapshotPaths.push_back(File.Path);
    CGcJobStep s;
    s.Args = {L"apply", L"--recount", L"--whitespace=nowarn"};
    if (mode != sgpmDiscard)
        s.Args.push_back(L"--cached");
    if (mode != sgpmStage)
        s.Args.push_back(L"--reverse");
    s.Args.push_back(L"-");
    s.HasStdin = true;
    s.Stdin = patch;
    job.Steps.push_back(s);
    GcRunJob(Frame, job);
}

static std::wstring GcDiffExtract(const CGcRepoCtx& ctx, const std::string& rev, const std::string& path, const std::wstring& tag)
{
    WCHAR tmp[MAX_PATH + 1];
    DWORD n = GetTempPathW(_countof(tmp), tmp);
    if (n == 0 || n > MAX_PATH)
        return std::wstring();
    std::wstring dir = std::wstring(tmp) + L"TandemGitClient";
    CreateDirectoryW(GcExact(dir).c_str(), NULL);
    // review round 4 (D-F4): a folder of its own per request, as GcExtractTemp (455 H3) - two files of
    // one name (docs\README.md, src\README.md) against HEAD took each other's place in the comparator
    static std::atomic<unsigned long> counter{0};
    dir += L"\\" + SalGitTempFolderName(GcW(SalGitTempLeafName(GcU8(tag))), GetCurrentProcessId(), ++counter);
    CreateDirectoryW(GcExact(dir).c_str(), NULL);
    std::string data;
    // an empty 'path' = the side does not exist (compared with an empty file); a side that cannot be
    // read is an error, never an empty file (review:449)
    if (!path.empty() && !GcCatFile(ctx, rev, path, &data))
        return std::wstring();
    std::wstring leaf = GcW(SalGitTempLeafName(path.empty() ? std::string("(empty)") : path));
    std::wstring file = dir + L"\\" + (leaf.empty() ? std::wstring(L"file") : leaf);
    SetFileAttributesW(GcExact(file).c_str(), FILE_ATTRIBUTE_NORMAL);
    HANDLE h = CreateFileW(GcExact(file).c_str(), GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE)
        return std::wstring();
    DWORD w = 0;
    BOOL ok = WriteFile(h, data.data(), (DWORD)data.size(), &w, NULL) && w == data.size();
    CloseHandle(h);
    if (!ok)
        return std::wstring();
    SetFileAttributesW(GcExact(file).c_str(), FILE_ATTRIBUTE_READONLY);
    return file;
}

void CGcDiffWnd::OpenComparator()
{
    CGcTabRepo* repo = Frame->TabById(TabId);
    if (repo == nullptr)
        return;
    CGcRepoCtx ctx = repo->Ctx();
    std::string oldPath = File.OrigPath.empty() ? File.Path : File.OrigPath;
    bool added = Diff.Kind == sgdkAdded || File.Status == '?' || File.Status == 'A';
    bool deleted = Diff.Kind == sgdkDeleted || File.Status == 'D';
    std::string leftRev, rightRev; // "" index, "*" working tree
    if (Kind == 2)
        leftRev = "", rightRev = "*";
    else if (Kind == 1)
        leftRev = "HEAD", rightRev = "";
    else
    {
        leftRev = A.empty() ? Parent : A;
        rightRev = B.empty() ? "*" : B;
    }
    std::wstring work = Frame->AbsPathIn(repo, File.Path); // this window's repository, not the active tab's
    std::string path = File.Path;
    std::wstring tagL = GcW((leftRev.empty() ? std::string("index") : leftRev).substr(0, 10)) + L"-a";
    std::wstring tagR = GcW((rightRev.empty() ? std::string("index") : rightRev).substr(0, 10)) + L"-b";
    auto out = std::make_shared<std::pair<std::wstring, std::wstring>>();
    GcAsyncSay(
        HWindow,
        [ctx, leftRev, rightRev, oldPath, path, added, deleted, work, tagL, tagR, out]()
        {
            out->first = GcDiffExtract(ctx, leftRev, added ? std::string() : oldPath, tagL);
            if (rightRev == "*")
                out->second = deleted ? GcDiffExtract(ctx, "", std::string(), tagR) : work;
            else
                out->second = GcDiffExtract(ctx, rightRev, deleted ? std::string() : path, tagR);
        },
        [this, out]()
        {
            if (out->first.empty() || out->second.empty() || !SalamanderGeneral->CompareFilesW(out->first.c_str(), out->second.c_str()))
                Frame->ShowInfo(GcFormatStr(IDS_E_NOFILE, GcW(File.Path).c_str()));
        },
        [this](const std::wstring& t)
        { Frame->ShowInfo(t); });
}

void CGcDiffWnd::CopyText()
{
    std::wstring t;
    bool any = SelectedCount() > 0;
    for (const Row& r : Rows)
    {
        if (r.Type == 'n')
        {
            t += r.Text + L"\r\n";
            continue;
        }
        if (r.Type == 'h')
        {
            if (!any)
            {
                const CSalGitHunk& h = Diff.Hunks[r.Hunk];
                t += GcFormat(L"@@ -%d,%d +%d,%d @@", h.OldStart, h.OldCount, h.NewStart, h.NewCount) + GcW(h.Header) + L"\r\n";
            }
            continue;
        }
        for (int i : {r.Line, r.Left, r.Right})
        {
            if (i < 0)
                continue;
            const CSalGitDiffLine& l = Diff.Hunks[r.Hunk].Lines[i];
            if (any && !(Sel[r.Hunk][i] && l.Op != ' '))
                continue;
            std::string b = l.Bytes;
            if (!b.empty() && b.back() == '\r')
                b.pop_back();
            t += (any ? L"" : std::wstring(1, (wchar_t)l.Op)) + Dec(b) + L"\r\n";
            if (r.Left == r.Right)
                break; // a context row of the side-by-side view
        }
    }
    GcCopyText(HWindow, t);
}

// ---------------------------------------------------------------------------
// painting

std::wstring CGcDiffWnd::Dec(const std::string& bytes) const
{
    if (bytes.empty())
        return std::wstring();
    int n = MultiByteToWideChar(DecodedCp, 0, bytes.data(), (int)bytes.size(), NULL, 0);
    std::wstring w(n, L'\0');
    if (n > 0)
        MultiByteToWideChar(DecodedCp, 0, bytes.data(), (int)bytes.size(), &w[0], n);
    return w;
}

int CGcDiffWnd::DrawCode(HDC dc, int x, int y, const std::string& bytesIn, const std::vector<CSalGitRange>* words, COLORREF wordBg,
                         COLORREF fg, const RECT& clip)
{
    const CGcPalette& p = GcPal();
    std::string bytes = bytesIn;
    if (!bytes.empty() && bytes.back() == '\r')
        bytes.pop_back();
    // segments: [start, end, highlighted]
    std::vector<std::tuple<int, int, bool>> segs;
    int pos = 0, len = (int)bytes.size();
    if (words != nullptr)
        for (const CSalGitRange& r : *words)
        {
            int s = (std::max)(pos, (std::min)(r.Start, len)), e = (std::min)(len, r.Start + r.Len);
            if (s > pos)
                segs.push_back({pos, s, false});
            if (e > s)
                segs.push_back({s, e, true});
            pos = (std::max)(pos, e);
        }
    if (pos < len)
        segs.push_back({pos, len, false});
    int col = 0, px = x;
    int monoW = GcFonts(Dpi()).MonoW;
    int textH = RowH();
    for (auto& sg : segs)
    {
        std::wstring w = Dec(bytes.substr(std::get<0>(sg), std::get<1>(sg) - std::get<0>(sg)));
        std::wstring out;
        std::vector<int> wsMarks; // positions of shown whitespace (dimmed)
        for (wchar_t c : w)
        {
            if (c == L'\t')
            {
                int spaces = TabWidth - (col % TabWidth);
                if (ShowWs)
                {
                    wsMarks.push_back((int)out.size());
                    out += L'\x2192';
                    out.append(spaces - 1, L' ');
                }
                else
                    out.append(spaces, L' ');
                col += spaces;
            }
            else
            {
                if (ShowWs && c == L' ')
                {
                    wsMarks.push_back((int)out.size());
                    out += L'\x00B7';
                }
                else
                    out += c;
                col++;
            }
        }
        SIZE sz = {0, 0};
        GetTextExtentPoint32W(dc, out.c_str(), (int)out.size(), &sz);
        if (std::get<2>(sg))
        {
            RECT wr = {px, y + Dip(1), px + sz.cx, y + textH - Dip(1)};
            IntersectRect(&wr, &wr, &clip);
            GcFill(dc, wr, wordBg);
        }
        SetTextColor(dc, std::get<2>(sg) ? p.DiffWordText : fg);
        int ty = y + (textH - GcFonts(Dpi()).MonoH) / 2;
        ExtTextOutW(dc, px, ty, ETO_CLIPPED, &clip, out.c_str(), (UINT)out.size(), NULL);
        if (ShowWs && !wsMarks.empty())
        {
            SetTextColor(dc, p.DiffNumFg);
            for (int m : wsMarks)
            {
                SIZE pre = {0, 0};
                GetTextExtentPoint32W(dc, out.c_str(), m, &pre);
                ExtTextOutW(dc, px + pre.cx, ty, ETO_CLIPPED, &clip, &out[m], 1, NULL);
            }
        }
        px += sz.cx;
    }
    (void)monoW;
    return px - x;
}

void CGcDiffWnd::Paint(HDC dc)
{
    const CGcPalette& p = GcPal();
    const CGcFonts& fonts = GcFonts(Dpi());
    RECT c;
    GetClientRect(Body.HWindow, &c);
    GcFill(dc, c, p.BgCode);
    SetBkMode(dc, TRANSPARENT);
    HGDIOBJ oldFont = SelectObject(dc, fonts.Mono);
    int rh = RowH();
    bool focus = GetFocus() == Body.HWindow;
    COLORREF selBg = focus ? p.SelFocusBg : p.SelNoFocusBg, selFg = focus ? p.SelFocusFg : p.SelNoFocusFg;
    Buttons.clear();
    const char* refusal = Refusal();
    int numW = TextDip(36), markW = TextDip(16);
    auto num = [&](int x, int y, int w, int n, COLORREF bg, COLORREF fg)
    {
        RECT r = {x, y, x + w, y + rh};
        GcFill(dc, r, bg);
        if (n > 0)
        {
            RECT t = {x, y, x + w - Dip(6), y + rh};
            SelectObject(dc, fonts.Mono);
            GcText(dc, std::to_wstring(n), t, fg, fonts.Mono, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
        }
    };
    // one side of a line: numbers, marker, code
    auto side = [&](int x0, int x1, int y, int hunk, int li, bool showOld, bool showNew)
    {
        if (li < 0)
        {
            RECT r = {x0, y, x1, y + rh};
            GcFill(dc, r, p.DiffNumBg);
            return;
        }
        const CSalGitDiffLine& l = Diff.Hunks[hunk].Lines[li];
        bool sel = l.Op != ' ' && hunk < (int)Sel.size() && li < (int)Sel[hunk].size() && Sel[hunk][li];
        COLORREF bg = l.Op == '+' ? p.DiffAddBg : l.Op == '-' ? p.DiffDelBg
                                                              : p.DiffCtxBg;
        COLORREF nbg = sel ? selBg : l.Op == '+' ? p.DiffNumAddBg
                                 : l.Op == '-'   ? p.DiffNumDelBg
                                                 : p.DiffNumBg;
        COLORREF nfg = sel ? selFg : p.DiffNumFg;
        int x = x0;
        if (showOld)
        {
            num(x, y, numW, l.OldNo, nbg, nfg);
            x += numW;
        }
        if (showNew)
        {
            num(x, y, numW, l.NewNo, nbg, nfg);
            x += numW;
        }
        RECT mr = {x, y, x + markW, y + rh};
        GcFill(dc, mr, sel ? selBg : bg);
        if (l.Op != ' ')
            GcText(dc, l.Op == '+' ? L"+" : L"\x2212", mr, sel ? selFg : (l.Op == '+' ? p.DiffAddMark : p.DiffDelMark), fonts.MonoBold,
                   DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        x += markW;
        RECT tr = {x, y, x1, y + rh};
        GcFill(dc, tr, bg);
        auto it = Words.find(((long long)hunk << 32) | li);
        SelectObject(dc, fonts.Mono);
        int w = DrawCode(dc, x + Dip(4) - ScrollX, y, l.Bytes, it != Words.end() ? &it->second : nullptr,
                         l.Op == '+' ? p.DiffAddWord : p.DiffDelWord, p.DiffText, tr);
        if (l.NoNewlineAtEnd)
        {
            RECT nr = {x + Dip(4) - ScrollX + w + Dip(12), y, x1, y + rh};
            IntersectRect(&nr, &nr, &tr);
            GcText(dc, GcStr(IDS_DF_NONEWLINE), nr, p.DiffNumFg, fonts.Small, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
        }
    };
    int half = c.right / 2;
    for (int i = Top; i < (int)Rows.size(); i++)
    {
        int y = (i - Top) * rh;
        if (y > c.bottom)
            break;
        const Row& r = Rows[i];
        RECT full = {0, y, c.right, y + rh};
        if (r.Type == 'n')
        {
            GcFill(dc, full, p.BgCode);
            RECT t = {Dip(16), y, c.right - Dip(16), y + rh};
            GcText(dc, r.Text, t, p.Text2, fonts.Normal, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
            continue;
        }
        if (r.Type == 'h')
        {
            GcFill(dc, full, p.DiffHunkBg);
            GcHLine(dc, 0, c.right, y, p.Line);
            const CSalGitHunk& h = Diff.Hunks[r.Hunk];
            std::wstring t = GcFormat(L"@@ -%d,%d +%d,%d @@", h.OldStart, h.OldCount, h.NewStart, h.NewCount);
            if (!h.Header.empty())
                t += L" " + Dec(h.Header);
            // buttons at the right (working-tree contexts)
            int bx = c.right - Dip(8);
            if (refusal == nullptr)
            {
                std::vector<std::pair<int, int>> acts; // action, string
                if (Kind == 2)
                    acts = {{2, IDS_DF_DISCARDHUNK}, {0, IDS_DF_STAGEHUNK}};
                else if (Kind == 1)
                    acts = {{1, IDS_DF_UNSTAGEHUNK}};
                for (auto& a : acts)
                {
                    std::wstring bt = GcStr(a.second);
                    int bw = GcTextWidth(dc, bt, fonts.Normal) + Dip(16);
                    RECT br = {bx - bw, y + 1, bx, y + rh - 1};
                    bool hot = HotBtn == (int)Buttons.size();
                    GcRoundRect(dc, br, Dip(4), hot ? p.Hover : p.BgContent, p.Line, true);
                    GcText(dc, bt, br, a.first == 2 ? p.Error : p.Link, fonts.Normal, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
                    Buttons.push_back({br, r.Hunk, a.first});
                    bx = br.left - Dip(12); // the destructive Discard apart from Stage
                }
            }
            RECT tr = {Dip(8), y, bx - Dip(8), y + rh};
            GcText(dc, t, tr, p.DiffHunkFg, fonts.Mono, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
            continue;
        }
        if (SideBySide)
        {
            side(0, half, y, r.Hunk, r.Left, true, false);
            side(half, c.right, y, r.Hunk, r.Right, false, true);
            GcVLine(dc, half, y, y + rh, p.Line);
        }
        else
            side(0, c.right, y, r.Hunk, r.Line, true, true);
    }
    // the gutters' right edge: along the line rows only, never across a hunk heading (V2-11)
    for (int i = Top; i < (int)Rows.size(); i++)
    {
        int ry = (i - Top) * rh;
        if (ry >= c.bottom)
            break;
        if (Rows[i].Type == 'h' || Rows[i].Type == 'n')
            continue;
        GcVLine(dc, SideBySide ? numW : 2 * numW, ry, ry + rh, p.Line);
        if (SideBySide)
            GcVLine(dc, half + numW, ry, ry + rh, p.Line);
    }
    if (Rows.empty() && Loading)
    {
        RECT t = c;
        GcText(dc, GcStr(IDS_H_LOADING), t, p.Text2, fonts.Normal, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    }
    SelectObject(dc, oldFont);
}

// ---------------------------------------------------------------------------
// window procedures

LRESULT CGcDiffWnd::WndProc(UINT msg, WPARAM wParam, LPARAM lParam)
{
    switch (msg)
    {
    case WM_CREATE:
        Header.Create(HWindow, 1);
        Header.CommandTarget = HWindow;
        Header.BottomLine = true;
        Body.Owner = this;
        Body.Create(GC_WIDGET_CLASS, WS_CHILD | WS_VISIBLE | WS_VSCROLL | WS_HSCROLL | WS_TABSTOP, 0, HWindow, 2);
        UpdateHeader();
        // 455 P4: nothing to lose (its actions are instant jobs of the Git window): an installer's
        // unattended close may close it
        SalamanderGeneral->SetWindowClosesUnattended(HWindow, TRUE);
        return 0;
    case WM_GC_ASYNC:
    {
        auto* fn = GcTakeAsync(lParam);
        if (fn != nullptr)
        {
            (*fn)();
            delete fn;
        }
        return 0;
    }
    case WM_SIZE:
        Layout();
        return 0;
    case WM_SETFOCUS:
        SetFocus(Body.HWindow);
        return 0;
    case WM_GETMINMAXINFO:
    {
        MINMAXINFO* mm = (MINMAXINFO*)lParam;
        mm->ptMinTrackSize.x = Dip(480);
        mm->ptMinTrackSize.y = Dip(320);
        return 0;
    }
    case WM_DPICHANGED:
    {
        RECT* r = (RECT*)lParam;
        SetWindowPos(HWindow, NULL, r->left, r->top, r->right - r->left, r->bottom - r->top, SWP_NOZORDER | SWP_NOACTIVATE);
        UpdateHeader();
        Rebuild();
        Layout();
        return 0;
    }
    case WM_COMMAND:
    {
        int id = LOWORD(wParam);
        HWND from = (HWND)lParam;
        auto dropPoint = [&](int item)
        {
            RECT r = Header.ItemRect(item);
            POINT pt = {r.left, r.bottom};
            ClientToScreen(Header.HWindow, &pt);
            (void)from;
            return pt;
        };
        switch (id)
        {
        case DC_REFRESH:
            Load();
            return 0;
        case DC_SHOWANYWAY:
            ShowLarge = true;
            Rebuild();
            return 0;
        case DC_COMPARE:
            OpenComparator();
            return 0;
        case DC_STAGELINES:
            ApplySel(sgpmStage, Sel, -1);
            return 0;
        case DC_UNSTAGELINES:
            ApplySel(sgpmUnstage, Sel, -1);
            return 0;
        case DC_DISCARDLINES:
            ApplySel(sgpmDiscard, Sel, -1);
            return 0;
        case DC_MODE:
        {
            HMENU m = CreatePopupMenu();
            GcMenuAdd(m, 1, GcStr(IDS_DF_UNIFIED), true, !SideBySide, true);
            GcMenuAdd(m, 2, GcStr(IDS_DF_SIDEBYSIDE), true, SideBySide, true);
            POINT pt = dropPoint(DC_MODE);
            int cmd = GcTrackMenu(m, HWindow, pt.x, pt.y);
            DestroyMenu(m);
            if (cmd != 0 && (cmd == 2) != SideBySide)
            {
                SideBySide = cmd == 2;
                bool sbs = SideBySide;
                GcConfigChange([&](CGcConfig& c)
                               { c.Options.DiffSideBySide = sbs; });
                Rebuild();
            }
            return 0;
        }
        case DC_OPTIONS:
        {
            HMENU m = CreatePopupMenu();
            HMENU ctx = CreatePopupMenu();
            static const int ctxs[] = {1, 3, 6, 12, 25, 50, 100};
            for (int i = 0; i < 7; i++)
                GcMenuAdd(ctx, 100 + i, GcFormatStr(IDS_DF_LINES, ctxs[i]), true, Context == ctxs[i], true);
            GcMenuAddSub(m, ctx, GcStr(IDS_DF_CONTEXT));
            GcMenuAdd(m, 1, GcStr(IDS_DF_IGNOREWS), true, IgnoreWs);
            GcMenuAdd(m, 2, GcStr(IDS_DF_SHOWWS), true, ShowWs);
            HMENU tabs = CreatePopupMenu();
            static const int tws[] = {2, 4, 8};
            for (int i = 0; i < 3; i++)
                GcMenuAdd(tabs, 200 + i, std::to_wstring(tws[i]), true, TabWidth == tws[i], true);
            GcMenuAddSub(m, tabs, GcStr(IDS_DF_TABWIDTH));
            HMENU cps = CreatePopupMenu();
            GcMenuAdd(cps, 300, GcStr(IDS_DF_CP_AUTO), true, CodePage == 0, true);
            GcMenuAdd(cps, 301, L"UTF-8", true, CodePage == 1, true);
            GcMenuAdd(cps, 302, GcFormat(L"Windows-%u", GetACP()), true, CodePage == 2, true);
            GcMenuAdd(cps, 303, GcFormat(L"OEM %u", GetOEMCP()), true, CodePage == 3, true);
            GcMenuAddSub(m, cps, GcStr(IDS_DF_CODEPAGE));
            POINT pt = dropPoint(DC_OPTIONS);
            int cmd = GcTrackMenu(m, HWindow, pt.x, pt.y);
            DestroyMenu(m); // destroys the submenus too
            if (cmd >= 100 && cmd < 107)
            {
                Context = ctxs[cmd - 100];
                int v = Context;
                GcConfigChange([&](CGcConfig& c)
                               { c.Options.DiffContext = v; });
                Load();
            }
            else if (cmd == 1)
            {
                IgnoreWs = !IgnoreWs;
                bool v = IgnoreWs;
                GcConfigChange([&](CGcConfig& c)
                               { c.Options.DiffIgnoreWhitespace = v; });
                Load();
            }
            else if (cmd == 2)
            {
                ShowWs = !ShowWs;
                bool v = ShowWs;
                GcConfigChange([&](CGcConfig& c)
                               { c.Options.DiffShowWhitespace = v; });
                InvalidateRect(Body.HWindow, NULL, FALSE);
            }
            else if (cmd >= 200 && cmd < 203)
            {
                TabWidth = tws[cmd - 200];
                int v = TabWidth;
                GcConfigChange([&](CGcConfig& c)
                               { c.Options.DiffTabWidth = v; });
                InvalidateRect(Body.HWindow, NULL, FALSE);
            }
            else if (cmd >= 300 && cmd < 304)
            {
                CodePage = cmd - 300;
                Load();
            }
            return 0;
        }
        }
        break;
    }
    case WM_CLOSE:
        SavePlacement();
        DestroyWindow(HWindow);
        return 0;
    case WM_DESTROY:
        GcDropQueuedAsync(HWindow);
        for (const wchar_t* prop : {L"TcGit.RowH", L"TcGit.Rows", L"TcGit.Sel"})
            RemovePropW(HWindow, prop);
        if (GcDiffWnds != nullptr)
        {
            auto it = std::find(GcDiffWnds->begin(), GcDiffWnds->end(), this);
            if (it != GcDiffWnds->end())
                GcDiffWnds->erase(it);
            if (GcDiffWnds->empty()) // the list is per thread: freed with its last window
            {
                delete GcDiffWnds;
                GcDiffWnds = nullptr;
            }
        }
        break;
    case WM_NCDESTROY:
    {
        // deleted after the window procedure returned (StaticProc still uses the object): by a
        // message to the Git window, or when the thread ends (the Git window was closing)
        if (GcDiffClosed == nullptr)
            GcDiffClosed = new std::vector<CGcDiffWnd*>;
        GcDiffClosed->push_back(this);
        GcPostAsync(FrameHwnd, []()
                    { GcDiffWindowsFlushClosed(); });
        break;
    }
    }
    return CGcWnd::WndProc(msg, wParam, lParam);
}

LRESULT CGcDiffWnd::BodyProc(UINT msg, WPARAM wParam, LPARAM lParam)
{
    switch (msg)
    {
    case WM_PAINT:
    {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(Body.HWindow, &ps);
        RECT c;
        GetClientRect(Body.HWindow, &c);
        {
            CGcBuffer buf(Body.HWindow, dc, c);
            Paint(buf.DC());
        }
        EndPaint(Body.HWindow, &ps);
        return 0;
    }
    case WM_ERASEBKGND:
        return 1;
    case WM_SIZE:
        UpdateScroll();
        InvalidateRect(Body.HWindow, NULL, FALSE);
        return 0;
    case WM_SETFOCUS:
    case WM_KILLFOCUS:
        InvalidateRect(Body.HWindow, NULL, FALSE);
        return 0;
    case WM_GETDLGCODE:
        return DLGC_WANTARROWS | DLGC_WANTCHARS;
    case WM_VSCROLL:
    {
        SCROLLINFO si = {sizeof(si)};
        si.fMask = SIF_ALL;
        GetScrollInfo(Body.HWindow, SB_VERT, &si);
        int top = Top;
        switch (LOWORD(wParam))
        {
        case SB_LINEUP:
            top--;
            break;
        case SB_LINEDOWN:
            top++;
            break;
        case SB_PAGEUP:
            top -= VisibleRows();
            break;
        case SB_PAGEDOWN:
            top += VisibleRows();
            break;
        case SB_THUMBTRACK:
        case SB_THUMBPOSITION:
            top = si.nTrackPos;
            break;
        case SB_TOP:
            top = 0;
            break;
        case SB_BOTTOM:
            top = (int)Rows.size();
            break;
        }
        ScrollTo(top);
        return 0;
    }
    case WM_HSCROLL:
    {
        SCROLLINFO si = {sizeof(si)};
        si.fMask = SIF_ALL;
        GetScrollInfo(Body.HWindow, SB_HORZ, &si);
        int x = ScrollX, step = GcFonts(Dpi()).MonoW * 4;
        switch (LOWORD(wParam))
        {
        case SB_LINELEFT:
            x -= step;
            break;
        case SB_LINERIGHT:
            x += step;
            break;
        case SB_PAGELEFT:
            x -= (int)si.nPage;
            break;
        case SB_PAGERIGHT:
            x += (int)si.nPage;
            break;
        case SB_THUMBTRACK:
        case SB_THUMBPOSITION:
            x = si.nTrackPos;
            break;
        }
        ScrollX = (std::max)(0, (std::min)(x, (std::max)(0, si.nMax - (int)si.nPage + 1)));
        UpdateScroll();
        InvalidateRect(Body.HWindow, NULL, FALSE);
        return 0;
    }
    case WM_MOUSEWHEEL:
    {
        int delta = GET_WHEEL_DELTA_WPARAM(wParam);
        if (GetKeyState(VK_SHIFT) & 0x8000)
        {
            SendMessageW(Body.HWindow, WM_HSCROLL, delta > 0 ? SB_LINELEFT : SB_LINERIGHT, 0);
            return 0;
        }
        UINT lines = 3;
        SystemParametersInfoW(SPI_GETWHEELSCROLLLINES, 0, &lines, 0);
        // review round 4 (E-F7): "one screen at a time" (WHEEL_PAGESCROLL = -1 scrolled one line
        // the wrong way) and a touchpad's small steps adding up
        if (lines == WHEEL_PAGESCROLL)
            lines = (UINT)(std::max)(1, VisibleRows());
        if ((WheelRest > 0 && delta < 0) || (WheelRest < 0 && delta > 0))
            WheelRest = 0;
        int acc = WheelRest + delta * (int)lines;
        WheelRest = acc % WHEEL_DELTA;
        ScrollTo(Top - acc / WHEEL_DELTA);
        return 0;
    }
    case WM_MOUSEHWHEEL:
        SendMessageW(Body.HWindow, WM_HSCROLL, GET_WHEEL_DELTA_WPARAM(wParam) < 0 ? SB_LINELEFT : SB_LINERIGHT, 0);
        return 0;
    case WM_SETCURSOR:
        if (LOWORD(lParam) == HTCLIENT && HotBtn >= 0)
        {
            SetCursor(LoadCursor(NULL, IDC_HAND));
            return TRUE;
        }
        break;
    case WM_LBUTTONDOWN:
    case WM_LBUTTONDBLCLK:
    {
        SetFocus(Body.HWindow);
        POINT pt = {GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
        for (const HitBtn& b : Buttons)
            if (PtInRect(&b.R, pt))
            {
                CSalGitLineSel s = SalGitSelectHunk(Diff, b.Hunk);
                ApplySel(b.Action == 0 ? sgpmStage : b.Action == 1 ? sgpmUnstage
                                                                   : sgpmDiscard,
                         s, b.Hunk);
                return 0;
            }
        int row = RowAt(pt.y);
        if (row < 0 || row >= (int)Rows.size())
            return 0;
        if (Rows[row].Type == 'h')
        {
            // a click on a hunk header selects the hunk
            Sel = SalGitSelectHunk(Diff, Rows[row].Hunk);
            AnchorRow = row;
            UpdateHeader();
            InvalidateRect(Body.HWindow, NULL, FALSE);
            return 0;
        }
        bool shift = (wParam & MK_SHIFT) != 0, ctrl = (wParam & MK_CONTROL) != 0;
        if (shift && AnchorRow >= 0)
            SelectRange(AnchorRow, row, ctrl);
        else
        {
            if (!ctrl)
                Sel = SalGitSelectNone(Diff);
            const Row& r = Rows[row];
            bool on = true;
            if (ctrl)
                for (int i : {r.Line, r.Left, r.Right})
                    if (i >= 0 && Sel[r.Hunk][i])
                        on = false;
            SelectRow(row, on);
            AnchorRow = row;
            UpdateHeader();
            InvalidateRect(Body.HWindow, NULL, FALSE);
        }
        Dragging = true;
        SetCapture(Body.HWindow);
        return 0;
    }
    case WM_MOUSEMOVE:
    {
        POINT pt = {GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
        if (Dragging && GetCapture() == Body.HWindow)
        {
            RECT c;
            GetClientRect(Body.HWindow, &c);
            if (pt.y < 0)
                ScrollTo(Top - 1);
            else if (pt.y > c.bottom)
                ScrollTo(Top + 1);
            int row = (std::max)(0, (std::min)(RowAt((std::max)(0, (std::min)((int)pt.y, (int)c.bottom - 1))), (int)Rows.size() - 1));
            if (AnchorRow >= 0)
                SelectRange(AnchorRow, row, false);
            return 0;
        }
        int hot = -1;
        for (size_t i = 0; i < Buttons.size(); i++)
            if (PtInRect(&Buttons[i].R, pt))
                hot = (int)i;
        if (hot != HotBtn)
        {
            HotBtn = hot;
            InvalidateRect(Body.HWindow, NULL, FALSE);
            GcTrackLeave(Body.HWindow);
        }
        return 0;
    }
    case WM_MOUSELEAVE:
        if (HotBtn >= 0)
        {
            HotBtn = -1;
            InvalidateRect(Body.HWindow, NULL, FALSE);
        }
        return 0;
    case WM_LBUTTONUP:
        if (Dragging)
        {
            Dragging = false;
            ReleaseCapture();
        }
        return 0;
    case WM_CAPTURECHANGED:
        Dragging = false;
        return 0;
    case WM_CONTEXTMENU:
    {
        if (Locked) // 461 (FR-023): no menu of line actions while the repository is locked
            return 0;
        POINT pt = {GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
        if (pt.x == -1 && pt.y == -1)
        {
            pt = {Dip(40), Dip(40)};
            ClientToScreen(Body.HWindow, &pt);
        }
        int n = SelectedCount();
        bool can = Refusal() == nullptr && n > 0;
        HMENU m = CreatePopupMenu();
        if (Kind == 2)
        {
            GcMenuAdd(m, DC_STAGELINES, GcFormatStr(IDS_DF_STAGELINES, n), can);
            GcMenuAdd(m, DC_DISCARDLINES, GcFormatStr(IDS_DF_DISCARDLINES, n), can);
            GcMenuAddSep(m);
        }
        else if (Kind == 1)
        {
            GcMenuAdd(m, DC_UNSTAGELINES, GcFormatStr(IDS_DF_UNSTAGELINES, n), can);
            GcMenuAddSep(m);
        }
        GcMenuAdd(m, 1, GcStr(IDS_M_COPY));
        GcMenuAdd(m, 2, GcStr(IDS_M_SELECTALL));
        GcMenuAddSep(m);
        GcMenuAdd(m, DC_COMPARE, GcStr(IDS_DF_OPENFC));
        GcMenuAdd(m, DC_REFRESH, GcStr(IDS_DF_REFRESH) + L"\tF5");
        int cmd = GcTrackMenu(m, HWindow, pt.x, pt.y);
        DestroyMenu(m);
        if (cmd == 1)
            CopyText();
        else if (cmd == 2)
            SelectRange(0, (int)Rows.size() - 1, false);
        else if (cmd != 0)
            SendMessageW(HWindow, WM_COMMAND, cmd, 0);
        return 0;
    }
    case WM_SYSKEYDOWN:
        if (wParam == VK_DOWN || wParam == VK_UP)
        {
            JumpHunk(wParam == VK_DOWN);
            return 0;
        }
        break;
    case WM_KEYDOWN:
    {
        bool ctrl = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
        switch (wParam)
        {
        case VK_ESCAPE:
            PostMessageW(HWindow, WM_CLOSE, 0, 0);
            return 0;
        case VK_F5:
            Load();
            return 0;
        case 'C':
        case VK_INSERT:
            if (ctrl)
                CopyText();
            return 0;
        case 'A':
            if (ctrl)
                SelectRange(0, (int)Rows.size() - 1, false);
            return 0;
        case VK_SPACE:
            if (Kind != 0 && SelectedCount() > 0) // (a commit's diff stages nothing - review round 4, E-F8)
                ApplySel(Kind == 1 ? sgpmUnstage : sgpmStage, Sel, -1);
            return 0;
        case VK_UP:
            ScrollTo(Top - 1);
            return 0;
        case VK_DOWN:
            ScrollTo(Top + 1);
            return 0;
        case VK_PRIOR:
            ScrollTo(Top - VisibleRows());
            return 0;
        case VK_NEXT:
            ScrollTo(Top + VisibleRows());
            return 0;
        case VK_HOME:
            ScrollTo(0);
            return 0;
        case VK_END:
            ScrollTo((int)Rows.size());
            return 0;
        case VK_LEFT:
            SendMessageW(Body.HWindow, WM_HSCROLL, SB_LINELEFT, 0);
            return 0;
        case VK_RIGHT:
            SendMessageW(Body.HWindow, WM_HSCROLL, SB_LINERIGHT, 0);
            return 0;
        }
        break;
    }
    }
    return DefWindowProcW(Body.HWindow, msg, wParam, lParam);
}

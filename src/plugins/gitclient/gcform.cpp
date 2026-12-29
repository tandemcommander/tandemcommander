// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later
//
// gcform.cpp - run-time built dialogs of the Git window (see gcform.h).

#include "precomp.h"
#include <uxtheme.h>
#include <vssym32.h>
#include "gcwidgets.h"
#include "gcform.h"
#include "gcprogress.h"
#include "gccred.h"

#include <shobjidl.h>

#define GCF_CTL_BASE 1000
#define GCF_BROWSE_BASE 3000

int CGcForm::AddSection(const std::wstring& t)
{
    CGcField f;
    f.Kind = gfkSection;
    f.Label = t;
    return Add(f);
}

int CGcForm::AddText(const std::wstring& t, COLORREF color)
{
    CGcField f;
    f.Kind = gfkText;
    f.Label = t;
    f.Color = color;
    return Add(f);
}

int CGcForm::AddEdit(const std::wstring& label, const std::wstring& value, const std::wstring& cue)
{
    CGcField f;
    f.Kind = gfkEdit;
    f.Label = label;
    f.Value = value;
    f.Cue = cue;
    return Add(f);
}

int CGcForm::AddMultiEdit(const std::wstring& label, const std::wstring& value, int lines)
{
    CGcField f;
    f.Kind = gfkMultiEdit;
    f.Label = label;
    f.Value = value;
    f.Lines = lines;
    return Add(f);
}

int CGcForm::AddCombo(const std::wstring& label, const std::vector<std::wstring>& items, int sel)
{
    CGcField f;
    f.Kind = gfkCombo;
    f.Label = label;
    f.Items = items;
    f.Sel = sel;
    return Add(f);
}

int CGcForm::AddComboEdit(const std::wstring& label, const std::vector<std::wstring>& items, const std::wstring& value)
{
    CGcField f;
    f.Kind = gfkComboEdit;
    f.Label = label;
    f.Items = items;
    f.Value = value;
    return Add(f);
}

int CGcForm::AddCheck(const std::wstring& label, bool checked, int indent)
{
    CGcField f;
    f.Kind = gfkCheck;
    f.Label = label;
    f.Checked = checked;
    f.Indent = indent;
    return Add(f);
}

int CGcForm::AddRadio(const std::wstring& label, bool checked, int indent)
{
    CGcField f;
    f.Kind = gfkRadio;
    f.Label = label;
    f.Checked = checked;
    f.Indent = indent;
    return Add(f);
}

int CGcForm::AddFolder(const std::wstring& label, const std::wstring& value)
{
    CGcField f;
    f.Kind = gfkFolder;
    f.Label = label;
    f.Value = value;
    return Add(f);
}

int CGcForm::AddFile(const std::wstring& label, const std::wstring& value)
{
    CGcField f;
    f.Kind = gfkFile;
    f.Label = label;
    f.Value = value;
    return Add(f);
}

int CGcForm::AddList(const std::wstring& label, const std::vector<std::wstring>& items, int lines)
{
    CGcField f;
    f.Kind = gfkList;
    f.Label = label;
    f.Items = items;
    f.Lines = lines;
    return Add(f);
}

int CGcForm::AddNumber(const std::wstring& label, int value)
{
    CGcField f;
    f.Kind = gfkNumber;
    f.Label = label;
    f.Value = std::to_wstring(value);
    f.Inline = true;
    return Add(f);
}

void CGcForm::OkCancel(const std::wstring& ok)
{
    Buttons.push_back({IDOK, ok.empty() ? GcStr(IDS_BTN_OK) : ok});
    Buttons.push_back({IDCANCEL, GcStr(IDS_BTN_CANCEL)});
}

// The page tabs of a form are painted here, flat (Fluent 2 "pivot": the page names on the dialog's
// background, the selected one in the normal text colour with an accent bar under it, a line under
// the row). The common control paints a white page and light tabs in Dark, which the core's dialog
// theming does not reach; painting both themes alike keeps Light and Dark the same layout.
static LRESULT CALLBACK GcfTabSubclass(HWND h, UINT msg, WPARAM wParam, LPARAM lParam, UINT_PTR, DWORD_PTR)
{
    switch (msg)
    {
    case WM_ERASEBKGND:
        return 1;
    case WM_PRINTCLIENT:
    case WM_PAINT:
    {
        PAINTSTRUCT ps = {};
        HDC dc = msg == WM_PAINT ? BeginPaint(h, &ps) : (HDC)wParam;
        RECT c;
        GetClientRect(h, &c);
        HWND parent = GetParent(h);
        // the strip is the first window of the form (its Tab order), so it lies above the page's
        // fields: they are cut out of the painting, or the page's background covers them on every
        // repaint of the strip (an empty Options page, review V2)
        if (msg == WM_PAINT)
            for (HWND s = GetWindow(parent, GW_CHILD); s != NULL; s = GetWindow(s, GW_HWNDNEXT))
            {
                if (s == h || !IsWindowVisible(s))
                    continue;
                RECT sr;
                GetWindowRect(s, &sr);
                MapWindowPoints(NULL, h, (POINT*)&sr, 2);
                ExcludeClipRect(dc, sr.left, sr.top, sr.right, sr.bottom);
            }
        // the dialog's own background and text colours, as the core's theming gives them
        HBRUSH bg = (HBRUSH)SendMessageW(parent, WM_CTLCOLORDLG, (WPARAM)dc, (LPARAM)parent);
        if (bg == NULL)
            bg = GetSysColorBrush(COLOR_BTNFACE);
        FillRect(dc, &c, bg);
        SendMessageW(parent, WM_CTLCOLORSTATIC, (WPARAM)dc, (LPARAM)h);
        COLORREF text = GetTextColor(dc);
        const CGcPalette& p = GcPal();
        UINT dpi = GetDpiForWindow(h);
        HFONT font = (HFONT)SendMessageW(h, WM_GETFONT, 0, 0);
        int n = (int)SendMessageW(h, TCM_GETITEMCOUNT, 0, 0);
        int sel = (int)SendMessageW(h, TCM_GETCURSEL, 0, 0);
        bool focus = GetFocus() == h;
        bool cues = (SendMessageW(h, WM_QUERYUISTATE, 0, 0) & UISF_HIDEFOCUS) == 0;
        int rowBottom = 0;
        for (int i = 0; i < n; i++)
        {
            RECT r;
            if (!SendMessageW(h, TCM_GETITEMRECT, i, (LPARAM)&r))
                continue;
            rowBottom = (std::max)(rowBottom, (int)r.bottom);
            WCHAR buf[128] = {};
            TCITEMW ti = {};
            ti.mask = TCIF_TEXT;
            ti.pszText = buf;
            ti.cchTextMax = 127;
            SendMessageW(h, TCM_GETITEMW, i, (LPARAM)&ti);
            bool on = i == sel;
            COLORREF tc = on ? text : (p.HC() ? text : p.Text2);
            RECT tr = r;
            GcText(dc, buf, tr, tc, font, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            if (on)
            {
                int tw = GcTextWidth(dc, buf, font);
                // exactly under the text: its width and where DT_CENTER put it (it was 8 px shorter
                // and centred on its own, which read as not reaching the ends of the label)
                int bw = (std::max)(GcDip(16, dpi), tw);
                int cx = (r.left + r.right) / 2;
                int bl = r.left + ((r.right - r.left) - bw) / 2;
                RECT bar = {bl, r.bottom - GcDip(3, dpi), bl + bw, r.bottom};
                GcRoundRect(dc, bar, GcDip(1, dpi), p.SelFocusBg, p.SelFocusBg, false);
                if (focus && cues)
                {
                    RECT fr = {cx - tw / 2 - GcDip(4, dpi), r.top + GcDip(2, dpi), cx + tw / 2 + GcDip(4, dpi),
                               r.bottom - GcDip(4, dpi)};
                    GcFrame(dc, fr, p.FocusRing);
                }
            }
        }
        if (rowBottom > 0)
            GcHLine(dc, c.left, c.right, rowBottom, p.Line);
        if (msg == WM_PAINT)
            EndPaint(h, &ps);
        return 0;
    }
    case WM_SETFOCUS:
    case WM_KILLFOCUS:
    case WM_UPDATEUISTATE:
    {
        LRESULT r = DefSubclassProc(h, msg, wParam, lParam);
        InvalidateRect(h, NULL, FALSE);
        return r;
    }
    case WM_NCDESTROY:
        RemoveWindowSubclass(h, GcfTabSubclass, 1);
        break;
    }
    return DefSubclassProc(h, msg, wParam, lParam);
}

static void GcfAppendString(std::vector<WORD>& t, const wchar_t* s)
{
    do
        t.push_back((WORD)*s);
    while (*s++ != 0);
}

int CGcForm::Show(HWND parent)
{
    GcNoteQuestion(); // 461: a question of an operation's follow-up keeps its result (FR-007)
    // a minimal template: the dialog manager gives us a themed, modal, DPI-aware frame; the
    // controls are created and laid out in WM_INITDIALOG
    std::vector<WORD> t;
    t.resize(sizeof(DLGTEMPLATE) / sizeof(WORD), 0);
    DLGTEMPLATE* d = (DLGTEMPLATE*)t.data();
    d->style = DS_MODALFRAME | DS_SETFONT | WS_POPUP | WS_CAPTION | WS_SYSMENU;
    d->dwExtendedStyle = 0;
    d->cdit = 0;
    d->x = d->y = 0;
    d->cx = 200;
    d->cy = 100;
    t.push_back(0); // menu
    t.push_back(0); // class
    GcfAppendString(t, Title.c_str());
    t.push_back((WORD)SalUiDialogPoints(SalUiDpi(parent))); // feature 570: the text size of Windows
    GcfAppendString(t, SAL_UI_FACE);
    if (t.size() % 2)
        t.push_back(0);
    CGcModalScope modal;
    EndCalled = false;
    // ui font: the points are those of the text size, the controls get theirs in Layout
    INT_PTR r = DialogBoxIndirectParamW(DLLInstance, (DLGTEMPLATE*)t.data(), parent, DlgProc, (LPARAM)this);
    return r == -1 ? IDCANCEL : Result;
}

void CGcForm::Create()
{
    Creating = true;
    int id = GCF_CTL_BASE;
    bool prevRadio = false;
    auto make = [&](const wchar_t* cls, const std::wstring& text, DWORD style, DWORD ex, int cid)
    {
        HWND h = CreateWindowExW(ex, cls, text.c_str(), WS_CHILD | WS_VISIBLE | style, 0, 0, 10, 10, Hwnd, (HMENU)(INT_PTR)cid,
                                 DLLInstance, NULL);
        return h;
    };
    if (IconKind != 0)
    {
        IconCtl = make(L"STATIC", L"", SS_ICON | SS_REALSIZECONTROL, 0, -1);
    }
    if (!Pages.empty())
    {
        TabCtl = make(WC_TABCONTROLW, L"", WS_TABSTOP | WS_CLIPSIBLINGS, 0, 2999);
        SetWindowSubclass(TabCtl, GcfTabSubclass, 1, 0);
        for (size_t i = 0; i < Pages.size(); i++)
        {
            TCITEMW ti = {};
            ti.mask = TCIF_TEXT;
            ti.pszText = const_cast<LPWSTR>(Pages[i].c_str());
            SendMessageW(TabCtl, TCM_INSERTITEMW, i, (LPARAM)&ti);
        }
    }
    for (size_t i = 0; i < Fields.size(); i++)
    {
        CGcField& f = Fields[i];
        f.CtlId = id + (int)i;
        bool radio = f.Kind == gfkRadio;
        switch (f.Kind)
        {
        // 458 review round 6: SS_EDITCONTROL - the static breaks a word wider than the control (a path
        // without spaces: the Passwords page's store file, the Git program) as Layout measures it
        // (DT_EDITCONTROL); without it the static cut the word at its right edge and left the measured
        // line empty
        case gfkSection:
            f.Ctl = make(L"STATIC", f.Label, SS_LEFT | SS_EDITCONTROL, 0, -1);
            break;
        case gfkText:
            f.Ctl = make(L"STATIC", f.Label, SS_LEFT | SS_NOPREFIX | SS_EDITCONTROL, 0, -1);
            break;
        case gfkEdit:
        case gfkNumber:
        case gfkFolder:
        case gfkFile:
        {
            if (!f.Label.empty())
                f.LabelCtl = make(L"STATIC", f.Label, SS_LEFT, 0, -1);
            DWORD st = WS_TABSTOP | ES_AUTOHSCROLL | (f.Kind == gfkNumber ? ES_NUMBER : 0) | (f.Secret ? ES_PASSWORD : 0);
            f.Ctl = make(L"EDIT", f.Secret ? std::wstring() : f.Value, st, WS_EX_CLIENTEDGE, f.CtlId);
            SendMessageW(f.Ctl, EM_SETLIMITTEXT, 0x7FFFFFFE, 0);
            GcStyleField(f.Ctl, true, f.Cue);
            if (f.Kind == gfkFolder || f.Kind == gfkFile)
                f.Button = make(L"BUTTON", GcStr(IDS_BTN_BROWSE), WS_TABSTOP | BS_PUSHBUTTON, 0, GCF_BROWSE_BASE + (int)i);
            break;
        }
        case gfkMultiEdit:
            if (!f.Label.empty())
                f.LabelCtl = make(L"STATIC", f.Label, SS_LEFT, 0, -1);
            f.Ctl = make(L"EDIT", f.Value, WS_TABSTOP | ES_MULTILINE | ES_AUTOVSCROLL | ES_WANTRETURN | WS_VSCROLL, WS_EX_CLIENTEDGE, f.CtlId);
            SendMessageW(f.Ctl, EM_SETLIMITTEXT, 0x7FFFFFFE, 0);
            GcStyleField(f.Ctl, true, f.Cue);
            break;
        case gfkCombo:
        case gfkComboEdit:
        {
            if (!f.Label.empty())
                f.LabelCtl = make(L"STATIC", f.Label, SS_LEFT, 0, -1);
            DWORD st = WS_TABSTOP | WS_VSCROLL | (f.Kind == gfkCombo ? CBS_DROPDOWNLIST : CBS_DROPDOWN | CBS_AUTOHSCROLL);
            f.Ctl = make(L"COMBOBOX", L"", st, 0, f.CtlId);
            for (const std::wstring& it : f.Items)
                SendMessageW(f.Ctl, CB_ADDSTRING, 0, (LPARAM)it.c_str());
            if (f.Kind == gfkCombo)
                SendMessageW(f.Ctl, CB_SETCURSEL, f.Sel, 0);
            else
            {
                SendMessageW(f.Ctl, CB_LIMITTEXT, 0, 0);
                SetWindowTextW(f.Ctl, f.Value.c_str());
            }
            break;
        }
        case gfkCheck:
            f.Ctl = make(L"BUTTON", f.Label, WS_TABSTOP | BS_AUTOCHECKBOX | BS_MULTILINE, 0, f.CtlId);
            SendMessageW(f.Ctl, BM_SETCHECK, f.Checked ? BST_CHECKED : BST_UNCHECKED, 0);
            break;
        case gfkRadio:
            f.Ctl = make(L"BUTTON", f.Label, (prevRadio ? 0 : WS_GROUP | WS_TABSTOP) | BS_AUTORADIOBUTTON | BS_MULTILINE, 0, f.CtlId);
            SendMessageW(f.Ctl, BM_SETCHECK, f.Checked ? BST_CHECKED : BST_UNCHECKED, 0);
            break;
        case gfkList:
            if (!f.Label.empty())
                f.LabelCtl = make(L"STATIC", f.Label, SS_LEFT, 0, -1);
            f.Ctl = make(L"LISTBOX", L"", WS_TABSTOP | WS_VSCROLL | WS_HSCROLL | LBS_NOINTEGRALHEIGHT | LBS_NOTIFY, WS_EX_CLIENTEDGE, f.CtlId);
            GcStyleField(f.Ctl, true, L"");
            for (const std::wstring& it : f.Items)
                SendMessageW(f.Ctl, LB_ADDSTRING, 0, (LPARAM)it.c_str());
            break;
        }
        if (!radio && f.Kind != gfkSection && f.Kind != gfkText && prevRadio)
        {
            // the control after a radio group starts a new group
            SetWindowLongPtrW(f.LabelCtl != NULL ? f.LabelCtl : f.Ctl, GWL_STYLE,
                              GetWindowLongPtrW(f.LabelCtl != NULL ? f.LabelCtl : f.Ctl, GWL_STYLE) | WS_GROUP);
        }
        prevRadio = radio;
        if (!f.Enabled)
        {
            EnableWindow(f.Ctl, FALSE);
            if (f.LabelCtl)
                EnableWindow(f.LabelCtl, FALSE);
            if (f.Button)
                EnableWindow(f.Button, FALSE);
        }
    }
    for (size_t i = 0; i < Buttons.size(); i++)
    {
        HWND b = make(L"BUTTON", Buttons[i].second, WS_TABSTOP | ((int)i == DefaultIndex ? BS_DEFPUSHBUTTON : BS_PUSHBUTTON) | (i == 0 ? WS_GROUP : 0), 0,
                      Buttons[i].first);
        ButtonCtls.push_back(b);
    }
    Creating = false;
}

void CGcForm::Layout(UINT dpi)
{
    int points = SalUiDialogPoints((int)dpi);
    RECT work;
    BOOL known = SalUiWorkArea(Hwnd, &work);
    for (;;)
    {
        SIZE s = LayoutAt(dpi, points);
        if (!known || points <= SAL_UI_POINTS_MIN || (s.cx <= work.right - work.left && s.cy <= work.bottom - work.top))
            break;
        points = SalUiNextPoints(points, (int)dpi);
    }
}

// the size of the window with a text of 'points' points; like a dialog of a template it grows whole with its text
SIZE CGcForm::LayoutAt(UINT dpi, int points)
{
    const CGcFonts& fonts = GcFonts(dpi, points);
    auto dip = [&](int v)
    { return MulDiv(GcDip(v, dpi), fonts.Size, fonts.Size100); };
    HDC dc = GetDC(Hwnd);
    HGDIOBJ oldFont = SelectObject(dc, fonts.Normal);
    int margin = dip(12);
    int width = dip(WidthDip);
    int bh = dip(26);
    auto buttonWidth = [&](size_t i)
    {
        SIZE s;
        GetTextExtentPoint32W(dc, Buttons[i].second.c_str(), (int)Buttons[i].second.size(), &s);
        return (std::max)(dip(88), (int)s.cx + dip(24));
    };
    {
        // the bottom button row must fit: the left group (the buttons of every page, then the widest
        // page's own) and the right group (OK, Cancel) with a gap between them. Repository settings in
        // Czech overlapped "Přihlásit se..." and OK at the fixed width: the form grows instead.
        int leftW = 0, rightW = 0;
        std::map<int, int> pageW;
        for (size_t i = 0; i < Buttons.size(); i++)
        {
            int id = Buttons[i].first;
            if (ButtonRow.count(id) > 0)
                continue;
            int w = buttonWidth(i) + dip(8);
            if (std::find(LeftButtons.begin(), LeftButtons.end(), id) == LeftButtons.end())
                rightW += w;
            else
            {
                auto pg = ButtonPage.find(id);
                if (pg == ButtonPage.end())
                    leftW += w;
                else
                    pageW[pg->second] += w;
            }
        }
        int widestPage = 0;
        for (auto& p : pageW)
            widestPage = (std::max)(widestPage, p.second);
        leftW += widestPage;
        int need = margin + leftW + dip(16) + rightW - dip(8) + margin;
        if (leftW > 0 && rightW > 0 && need > width)
            width = need;
    }
    if (TabCtl != NULL)
    {
        // feature 570: the names of all pages fit too - with no arrows, in every language
        SendMessageW(TabCtl, WM_SETFONT, (WPARAM)fonts.Normal, FALSE);
        SendMessageW(TabCtl, TCM_SETMINTABWIDTH, 0, 0);
        MoveWindow(TabCtl, margin, margin, 8 * width, dip(200), FALSE);
        RECT last;
        if (SendMessageW(TabCtl, TCM_GETITEMRECT, Pages.size() - 1, (LPARAM)&last))
            width = (std::max)(width, (int)last.right + 2 * margin + dip(4));
    }
    int x0 = margin;
    if (IconCtl != NULL)
    {
        int is = dip(32);
        if (Icon != NULL)
            DestroyIcon(Icon);
        PCWSTR name = MAKEINTRESOURCEW(IconKind == 1 ? 32516 : IconKind == 2 ? 32515
                                                           : IconKind == 3   ? 32514
                                                                             : 32513); // IDI_INFORMATION / WARNING / QUESTION / ERROR
        Icon = NULL;
        LoadIconWithScaleDown(NULL, name, is, is, &Icon);
        SendMessageW(IconCtl, STM_SETICON, (WPARAM)Icon, 0);
        MoveWindow(IconCtl, margin, margin, is, is, FALSE);
        x0 = margin + is + dip(12);
    }
    int cw = width - x0 - margin; // content width
    int textH = fonts.NormalH;
    int editH = (std::max)(dip(23), textH + dip(8));
    int checkH = (std::max)(dip(20), textH + dip(4));
    int y = margin;
    int pageTop = margin, pageBottom = margin;
    RECT tabRect = {0, 0, 0, 0};
    if (TabCtl != NULL)
    {
        SendMessageW(TabCtl, WM_SETFONT, (WPARAM)fonts.Normal, FALSE);
        SendMessageW(TabCtl, TCM_SETMINTABWIDTH, 0, 0); // a short label (Diff) is not padded to the default minimum: even gaps (V2-17)
        // the tab strip's height from a trial rectangle
        RECT tr = {0, 0, width - 2 * margin, dip(200)};
        MoveWindow(TabCtl, margin, margin, tr.right, tr.bottom, FALSE);
        RECT disp = tr;
        SendMessageW(TabCtl, TCM_ADJUSTRECT, FALSE, (LPARAM)&disp);
        tabRect = disp;
        x0 = margin + disp.left + dip(12);
        cw = width - 2 * margin - disp.left - (tr.right - disp.right) - dip(24);
        y = pageTop = margin + disp.top + dip(12);
    }
    // inline label column
    int inlineW = 0;
    for (CGcField& f : Fields)
        if (f.Inline && !f.Label.empty())
        {
            SIZE s;
            GetTextExtentPoint32W(dc, f.Label.c_str(), (int)f.Label.size(), &s);
            inlineW = (std::max)(inlineW, (int)s.cx);
        }
    if (inlineW > 0)
        inlineW += dip(10);
    auto wrapHeight = [&](const std::wstring& s, int w, HFONT font)
    {
        HGDIOBJ o = SelectObject(dc, font);
        RECT r = {0, 0, w, 0};
        DrawTextW(dc, s.c_str(), (int)s.size(), &r, DT_CALCRECT | DT_WORDBREAK | DT_NOPREFIX | DT_EDITCONTROL);
        SelectObject(dc, o);
        return (int)(r.bottom - r.top);
    };
    CGcFieldKind prev = gfkSection;
    int curPage = 0;
    bool firstOfPage = true;
    for (size_t i = 0; i < Fields.size(); i++)
    {
        CGcField& f = Fields[i];
        if (TabCtl != NULL && f.Page != curPage)
        {
            pageBottom = (std::max)(pageBottom, y);
            curPage = f.Page;
            y = pageTop;
            firstOfPage = true;
        }
        int ind = dip(f.Indent);
        int fx = x0 + ind, fw = cw - ind;
        if (!firstOfPage)
        {
            bool tight = (f.Kind == gfkCheck || f.Kind == gfkRadio) && (prev == gfkCheck || prev == gfkRadio);
            y += f.Kind == gfkSection ? dip(16) : tight ? dip(4)
                                                        : dip(10);
        }
        HFONT font = f.Kind == gfkSection ? fonts.Bold : (f.Mono ? fonts.Mono : fonts.Normal);
        SendMessageW(f.Ctl, WM_SETFONT, (WPARAM)font, FALSE);
        if (f.LabelCtl)
            SendMessageW(f.LabelCtl, WM_SETFONT, (WPARAM)fonts.Normal, FALSE);
        if (f.Button)
            SendMessageW(f.Button, WM_SETFONT, (WPARAM)fonts.Normal, FALSE);
        switch (f.Kind)
        {
        case gfkSection:
        case gfkText:
        {
            int h = wrapHeight(f.Label, fw, font);
            MoveWindow(f.Ctl, fx, y, fw, h, FALSE);
            y += h;
            break;
        }
        case gfkCheck:
        case gfkRadio:
        {
            int boxW = GetSystemMetricsForDpi(SM_CXMENUCHECK, dpi) + dip(6);
            int h = (std::max)(checkH, wrapHeight(f.Label, fw - boxW, fonts.Normal) + dip(2));
            MoveWindow(f.Ctl, fx, y, fw, h, FALSE);
            y += h;
            break;
        }
        default:
        {
            int lx = fx, fieldX = fx, fieldW = fw;
            if (f.LabelCtl != NULL)
            {
                if (f.Inline)
                {
                    MoveWindow(f.LabelCtl, lx, y + (editH - textH) / 2, inlineW, textH, FALSE);
                    fieldX = fx + inlineW;
                    fieldW = fw - inlineW;
                }
                else
                {
                    int lh = wrapHeight(f.Label, fw, fonts.Normal);
                    MoveWindow(f.LabelCtl, lx, y, fw, lh, FALSE);
                    y += lh + dip(4);
                }
            }
            if (f.Kind == gfkNumber)
                fieldW = (std::min)(fieldW, dip(80));
            int h = editH;
            if (f.Kind == gfkMultiEdit || f.Kind == gfkList)
                h = (f.Mono ? fonts.MonoH : textH) * f.Lines + dip(8);
            if (f.Button != NULL)
            {
                int bw = dip(88);
                MoveWindow(f.Ctl, fieldX, y, fieldW - bw - dip(8), h, FALSE);
                MoveWindow(f.Button, fieldX + fieldW - bw, y - 1, bw, editH + 2, FALSE);
            }
            else if (f.Kind == gfkCombo || f.Kind == gfkComboEdit)
            {
                MoveWindow(f.Ctl, fieldX, y, fieldW, dip(240), FALSE);
                SendMessageW(f.Ctl, CB_SETITEMHEIGHT, (WPARAM)-1, editH - dip(6));
                RECT cr;
                GetWindowRect(f.Ctl, &cr);
                h = cr.bottom - cr.top;
            }
            else
                MoveWindow(f.Ctl, fieldX, y, fieldW, h, FALSE);
            y += h;
            break;
        }
        }
        prev = f.Kind;
        firstOfPage = false;
        // the buttons that follow this field (a row; wrapped when it is wider than the content)
        int rx = fx;
        bool any = false;
        for (size_t b = 0; b < ButtonCtls.size() && b < Buttons.size(); b++)
        {
            auto row = ButtonRow.find(Buttons[b].first);
            if (row == ButtonRow.end() || row->second != (int)i)
                continue;
            int bw = buttonWidth(b);
            if (!any)
                y += dip(8);
            else if (rx + bw > fx + fw)
            {
                rx = fx;
                y += bh + dip(6);
            }
            SendMessageW(ButtonCtls[b], WM_SETFONT, (WPARAM)fonts.Normal, FALSE);
            MoveWindow(ButtonCtls[b], rx, y, bw, bh, FALSE);
            rx += bw + dip(8);
            any = true;
        }
        if (any)
        {
            y += bh;
            prev = gfkCheck; // (the next field keeps the usual gap)
        }
    }
    if (TabCtl != NULL)
    {
        pageBottom = (std::max)(pageBottom, y);
        int tabH = pageBottom + dip(12) - margin + (dip(200) - tabRect.bottom);
        MoveWindow(TabCtl, margin, margin, width - 2 * margin, tabH, FALSE);
        y = margin + tabH;
        ShowPage(CurPage);
    }
    if (IconCtl != NULL)
        y = (std::max)(y, margin + dip(32));
    // buttons: right aligned, the default first (Windows order: OK, Cancel)
    y += dip(20);
    int bx = width - margin;
    std::vector<int> widths;
    for (size_t i = 0; i < ButtonCtls.size(); i++)
        widths.push_back(buttonWidth(i));
    auto isLeft = [&](size_t i)
    { return std::find(LeftButtons.begin(), LeftButtons.end(), Buttons[i].first) != LeftButtons.end(); };
    for (int i = (int)ButtonCtls.size() - 1; i >= 0; i--)
    {
        if (isLeft(i) || ButtonRow.count(Buttons[i].first) > 0)
            continue;
        bx -= widths[i];
        SendMessageW(ButtonCtls[i], WM_SETFONT, (WPARAM)fonts.Normal, FALSE);
        MoveWindow(ButtonCtls[i], bx, y, widths[i], bh, FALSE);
        bx -= dip(8);
    }
    // the buttons of every page first, then each page's own after them (457: they share the place)
    int lx = margin;
    for (size_t i = 0; i < ButtonCtls.size(); i++)
    {
        if (!isLeft(i) || ButtonPage.count(Buttons[i].first) > 0)
            continue;
        SendMessageW(ButtonCtls[i], WM_SETFONT, (WPARAM)fonts.Normal, FALSE);
        MoveWindow(ButtonCtls[i], lx, y, widths[i], bh, FALSE);
        lx += widths[i] + dip(8);
    }
    std::map<int, int> pageX;
    for (size_t i = 0; i < ButtonCtls.size(); i++)
    {
        auto pg = ButtonPage.find(Buttons[i].first);
        if (!isLeft(i) || pg == ButtonPage.end())
            continue;
        int& px = pageX.count(pg->second) > 0 ? pageX[pg->second] : (pageX[pg->second] = lx);
        SendMessageW(ButtonCtls[i], WM_SETFONT, (WPARAM)fonts.Normal, FALSE);
        MoveWindow(ButtonCtls[i], px, y, widths[i], bh, FALSE);
        px += widths[i] + dip(8);
    }
    y += bh + margin;
    SelectObject(dc, oldFont);
    ReleaseDC(Hwnd, dc);
    // the frame around the client size
    RECT wr = {0, 0, width, y};
    AdjustWindowRectExForDpi(&wr, (DWORD)GetWindowLongPtrW(Hwnd, GWL_STYLE), FALSE, (DWORD)GetWindowLongPtrW(Hwnd, GWL_EXSTYLE), dpi);
    RECT cur;
    GetWindowRect(Hwnd, &cur);
    SetWindowPos(Hwnd, NULL, cur.left, cur.top, wr.right - wr.left, wr.bottom - wr.top, SWP_NOZORDER | SWP_NOACTIVATE);
    InvalidateRect(Hwnd, NULL, TRUE);
    return {wr.right - wr.left, wr.bottom - wr.top};
}

void CGcForm::ShowPage(int page)
{
    CurPage = page;
    if (TabCtl != NULL)
        SendMessageW(TabCtl, TCM_SETCURSEL, page, 0);
    for (CGcField& f : Fields)
    {
        int cmd = f.Page == page || TabCtl == NULL ? SW_SHOW : SW_HIDE;
        for (HWND h : {f.Ctl, f.LabelCtl, f.Button})
            if (h != NULL)
                ShowWindow(h, cmd);
    }
    for (size_t i = 0; i < ButtonCtls.size() && i < Buttons.size(); i++)
    {
        auto pg = ButtonPage.find(Buttons[i].first);
        if (pg != ButtonPage.end() && TabCtl != NULL)
            ShowWindow(ButtonCtls[i], pg->second == page ? SW_SHOW : SW_HIDE);
    }
}

// 457: a secret field's text goes into a buffer that is wiped, never into Value
void CGcForm::StoreSecret(CGcField& f)
{
    if (f.Ctl == NULL)
        return;
    int len = GetWindowTextLengthW(f.Ctl);
    std::wstring v(len, L'\0');
    if (len > 0)
        GetWindowTextW(f.Ctl, &v[0], len + 1);
    GcWipe(f.SecretU8);
    f.SecretU8 = GcU8(v);
    GcWipe(v);
}

void CGcForm::Store(bool secrets)
{
    for (CGcField& f : Fields)
    {
        if (f.Ctl == NULL)
            continue;
        if (f.Secret)
        {
            // 458 (R6-1): a password is read only when it is asked for - Secret() or the closing
            // button - never on a key typed in another field (each read left a copy behind)
            if (secrets)
                StoreSecret(f);
            continue;
        }
        switch (f.Kind)
        {
        case gfkEdit:
        case gfkMultiEdit:
        case gfkFolder:
        case gfkFile:
        case gfkNumber:
        case gfkComboEdit:
        {
            int len = GetWindowTextLengthW(f.Ctl);
            std::wstring v(len, L'\0');
            if (len > 0)
                GetWindowTextW(f.Ctl, &v[0], len + 1);
            f.Value = v;
            if (f.Kind == gfkComboEdit)
                f.Sel = (int)SendMessageW(f.Ctl, CB_GETCURSEL, 0, 0);
            break;
        }
        case gfkCombo:
            f.Sel = (int)SendMessageW(f.Ctl, CB_GETCURSEL, 0, 0);
            break;
        case gfkCheck:
        case gfkRadio:
            f.Checked = SendMessageW(f.Ctl, BM_GETCHECK, 0, 0) == BST_CHECKED;
            break;
        case gfkList:
            f.Sel = (int)SendMessageW(f.Ctl, LB_GETCURSEL, 0, 0);
            break;
        default:
            break;
        }
    }
}

void CGcForm::UpdateRequired()
{
    if (Required.empty() || ButtonCtls.empty())
        return;
    bool ok = true;
    for (int i : Required)
    {
        if (i >= 0 && i < (int)Fields.size() && Fields[i].Secret)
        {
            ok = ok && Fields[i].Ctl != NULL && GetWindowTextLengthW(Fields[i].Ctl) > 0;
            continue;
        }
        std::wstring v = Get(i);
        bool any = false;
        for (wchar_t c : v)
            if (!iswspace(c))
                any = true;
        ok = ok && any;
    }
    EnableWindow(ButtonCtls[0], ok);
}

int CGcForm::AddSecret(const std::wstring& label)
{
    CGcField f;
    f.Kind = gfkEdit;
    f.Label = label;
    f.Secret = true;
    return Add(f);
}

const std::string& CGcForm::Secret(int field)
{
    static const std::string none;
    if (field < 0 || field >= (int)Fields.size() || !Fields[field].Secret)
        return none;
    if (Hwnd != NULL)
        StoreSecret(Fields[field]);
    return Fields[field].SecretU8;
}

CGcForm::~CGcForm()
{
    for (CGcField& f : Fields)
        GcWipe(f.SecretU8);
}

std::wstring CGcForm::Get(int field)
{
    if (field < 0 || field >= (int)Fields.size())
        return std::wstring();
    if (Hwnd != NULL)
        Store(false);
    return Fields[field].Value;
}

int CGcForm::GetInt(int field, int def)
{
    std::wstring v = Get(field);
    if (v.empty())
        return def;
    return _wtoi(v.c_str());
}

bool CGcForm::Checked(int field)
{
    if (field < 0 || field >= (int)Fields.size())
        return false;
    if (Hwnd != NULL)
        Store(false);
    return Fields[field].Checked;
}

int CGcForm::Sel(int field)
{
    if (field < 0 || field >= (int)Fields.size())
        return -1;
    if (Hwnd != NULL)
        Store(false);
    return Fields[field].Sel;
}

void CGcForm::Enable(int field, bool e)
{
    if (field < 0 || field >= (int)Fields.size())
        return;
    CGcField& f = Fields[field];
    f.Enabled = e;
    if (f.Ctl)
        EnableWindow(f.Ctl, e);
    if (f.LabelCtl)
        EnableWindow(f.LabelCtl, e);
    if (f.Button)
        EnableWindow(f.Button, e);
}

void CGcForm::SetValue(int field, const std::wstring& v)
{
    if (field < 0 || field >= (int)Fields.size())
        return;
    Fields[field].Value = v;
    if (Fields[field].Ctl)
        SetWindowTextW(Fields[field].Ctl, v.c_str());
}

void CGcForm::SetSel(int field, int sel)
{
    if (field < 0 || field >= (int)Fields.size())
        return;
    Fields[field].Sel = sel;
    if (Fields[field].Ctl)
        SendMessageW(Fields[field].Ctl, CB_SETCURSEL, (WPARAM)sel, 0);
}

void CGcForm::SetChecked(int field, bool c)
{
    if (field < 0 || field >= (int)Fields.size())
        return;
    Fields[field].Checked = c;
    if (Fields[field].Ctl)
        SendMessageW(Fields[field].Ctl, BM_SETCHECK, c ? BST_CHECKED : BST_UNCHECKED, 0);
}

void CGcForm::Focus(int field)
{
    if (field >= 0 && field < (int)Fields.size() && Fields[field].Ctl && Hwnd)
    {
        if (TabCtl != NULL && Fields[field].Page != CurPage)
            ShowPage(Fields[field].Page);
        SendMessageW(Hwnd, WM_NEXTDLGCTL, (WPARAM)Fields[field].Ctl, TRUE);
        if (Fields[field].Kind == gfkEdit || Fields[field].Kind == gfkFolder || Fields[field].Kind == gfkFile)
            SendMessageW(Fields[field].Ctl, EM_SETSEL, 0, -1);
    }
}

void CGcForm::Error(const std::wstring& text)
{
    CGcModalScope modal;
    SalamanderGeneral->SalMessageBox(Hwnd, GcU8(text).c_str(), GcU8(Title).c_str(), MB_OK | MB_ICONEXCLAMATION);
}

INT_PTR CALLBACK CGcForm::DlgProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    CGcForm* f = (CGcForm*)GetWindowLongPtrW(hwnd, DWLP_USER);
    switch (msg)
    {
    case WM_INITDIALOG:
    {
        f = (CGcForm*)lParam;
        SetWindowLongPtrW(hwnd, DWLP_USER, (LONG_PTR)f);
        f->Hwnd = hwnd;
        SetPropW(hwnd, L"TcGit.Form", (HANDLE)1); // the frame cancels it when the plug-in closes (rule 143)
        SalamanderGeneral->MultiMonCenterWindow(hwnd, GetParent(hwnd), TRUE);
        f->Create();
        f->Layout(GetDpiForWindow(hwnd));
        SalamanderGeneral->MultiMonCenterWindow(hwnd, GetParent(hwnd), TRUE);
        SalamanderGeneral->ThemeApplyToDialog(hwnd);
        SplSetWindowTitleW(hwnd, f->Title.c_str());
        if (f->OnInit)
            f->OnInit(*f);
        f->UpdateRequired();
        // the first input field gets the focus
        for (size_t i = 0; i < f->Fields.size(); i++)
        {
            CGcFieldKind k = f->Fields[i].Kind;
            if (f->Fields[i].Enabled && k != gfkSection && k != gfkText && (f->TabCtl == NULL || f->Fields[i].Page == f->CurPage))
            {
                f->Focus((int)i);
                return FALSE;
            }
        }
        if (!f->ButtonCtls.empty())
            SetFocus(f->ButtonCtls[f->DefaultIndex >= 0 && f->DefaultIndex < (int)f->ButtonCtls.size() ? f->DefaultIndex : 0]);
        return FALSE;
    }
    case WM_NOTIFY:
        if (f != NULL && f->TabCtl != NULL && ((NMHDR*)lParam)->hwndFrom == f->TabCtl && ((NMHDR*)lParam)->code == TCN_SELCHANGE)
        {
            f->ShowPage((int)SendMessageW(f->TabCtl, TCM_GETCURSEL, 0, 0));
            return TRUE;
        }
        if (f != NULL && ((NMHDR*)lParam)->code == NM_CUSTOMDRAW && GcPal().Dark())
        {
            // Dark: the system's dark button theme writes a disabled push button's label almost as
            // bright as an enabled one - the label drawn again in the disabled colour (V2-05)
            NMCUSTOMDRAW* cd = (NMCUSTOMDRAW*)lParam;
            HWND b = cd->hdr.hwndFrom;
            WCHAR cls[16];
            if (cd->dwDrawStage == CDDS_PREPAINT && !IsWindowEnabled(b) && GetClassNameW(b, cls, 16) > 0 &&
                _wcsicmp(cls, L"Button") == 0 && ((DWORD)GetWindowLongPtrW(b, GWL_STYLE) & BS_TYPEMASK) <= BS_DEFPUSHBUTTON)
            {
                HTHEME th = OpenThemeData(b, L"Button");
                if (th != NULL)
                {
                    DrawThemeBackground(th, cd->hdc, BP_PUSHBUTTON, PBS_DISABLED, &cd->rc, NULL);
                    CloseThemeData(th);
                }
                WCHAR text[128];
                GetWindowTextW(b, text, 128);
                HGDIOBJ of = SelectObject(cd->hdc, (HFONT)SendMessageW(b, WM_GETFONT, 0, 0));
                SetBkMode(cd->hdc, TRANSPARENT);
                SetTextColor(cd->hdc, GcPal().TbDisabledText);
                RECT tr = cd->rc;
                DrawTextW(cd->hdc, text, -1, &tr, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_HIDEPREFIX);
                SelectObject(cd->hdc, of);
                SetWindowLongPtrW(hwnd, DWLP_MSGRESULT, CDRF_SKIPDEFAULT);
                return TRUE;
            }
        }
        break;
    case WM_DPICHANGED:
        if (f != NULL)
        {
            RECT* r = (RECT*)lParam;
            SetWindowPos(hwnd, NULL, r->left, r->top, 0, 0, SWP_NOZORDER | SWP_NOSIZE | SWP_NOACTIVATE);
            f->Layout(HIWORD(wParam));
        }
        return TRUE;
    case WM_CTLCOLORDLG:
    case WM_CTLCOLORSTATIC:
    case WM_CTLCOLOREDIT:
    case WM_CTLCOLORLISTBOX:
    case WM_CTLCOLORBTN:
    {
        INT_PTR res = 0;
        BOOL handled = SalamanderGeneral->ThemeHandleCtlColor(msg, wParam, lParam, &res);
        if (f != NULL && msg == WM_CTLCOLORSTATIC)
            for (CGcField& fl : f->Fields)
                if (fl.Ctl == (HWND)lParam && fl.Color != CLR_INVALID)
                {
                    SetTextColor((HDC)wParam, fl.Color); // the palette colour of the theme (secondary text, a warning)
                    if (!handled)
                    {
                        SetBkMode((HDC)wParam, TRANSPARENT);
                        return (INT_PTR)GetSysColorBrush(COLOR_BTNFACE);
                    }
                }
        if (handled)
            return res;
        return FALSE;
    }
    case WM_COMMAND:
    {
        if (f == NULL)
            break;
        int id = LOWORD(wParam), code = HIWORD(wParam);
        if (id >= GCF_BROWSE_BASE && id < GCF_BROWSE_BASE + (int)f->Fields.size())
        {
            CGcField& fl = f->Fields[id - GCF_BROWSE_BASE];
            std::wstring cur = f->Get(id - GCF_BROWSE_BASE);
            std::wstring label = fl.Label;
            label.erase(std::remove(label.begin(), label.end(), L'&'), label.end());
            if (!label.empty() && label.back() == L':')
                label.pop_back();
            std::wstring pick = fl.Kind == gfkFolder ? GcPickFolder(hwnd, label, cur) : GcPickFile(hwnd, label, cur, false, std::wstring());
            if (!pick.empty())
            {
                f->SetValue(id - GCF_BROWSE_BASE, pick);
                if (f->OnChange)
                    f->OnChange(*f, id - GCF_BROWSE_BASE);
            }
            return TRUE;
        }
        if (id >= GCF_CTL_BASE && id < GCF_CTL_BASE + (int)f->Fields.size())
        {
            if (!f->Creating && f->OnChange &&
                (code == BN_CLICKED || code == EN_CHANGE || code == CBN_SELCHANGE || code == CBN_EDITCHANGE || code == LBN_SELCHANGE))
                f->OnChange(*f, id - GCF_CTL_BASE);
            if (!f->Creating && (code == EN_CHANGE || code == CBN_EDITCHANGE || code == CBN_SELCHANGE))
                f->UpdateRequired();
            return TRUE;
        }
        for (size_t k = 0; k < f->Buttons.size(); k++)
            if (f->Buttons[k].first == id && (code == BN_CLICKED || code == 0))
            {
                // Enter reaches a disabled default button too: it waits for its fields
                if (k < f->ButtonCtls.size() && !IsWindowEnabled(f->ButtonCtls[k]))
                    return TRUE;
                if (id != IDCANCEL && f->Validate && !f->Validate(*f, id))
                    return TRUE;
                f->Store();
                f->Result = id;
                f->CallEnd();
                EndDialog(hwnd, id);
                return TRUE;
            }
        if (id == IDCANCEL)
        {
            f->Result = IDCANCEL;
            f->CallEnd();
            EndDialog(hwnd, IDCANCEL);
            return TRUE;
        }
        if (id == IDOK && !f->Buttons.empty())
        {
            // Enter: the default button
            int d = f->DefaultIndex >= 0 && f->DefaultIndex < (int)f->Buttons.size() ? f->DefaultIndex : 0;
            SendMessageW(hwnd, WM_COMMAND, MAKEWPARAM(f->Buttons[d].first, BN_CLICKED), 0);
            return TRUE;
        }
        break;
    }
    case WM_DESTROY:
        RemovePropW(hwnd, L"TcGit.Form");
        if (f != NULL)
        {
            f->CallEnd(); // (destroyed without EndDialog: its owner went away)
            if (f->Icon != NULL)
                DestroyIcon(f->Icon);
            f->Icon = NULL;
            for (CGcField& fl : f->Fields)
                fl.Ctl = fl.LabelCtl = fl.Button = NULL;
            f->ButtonCtls.clear();
            f->IconCtl = NULL;
            f->TabCtl = NULL;
            f->Hwnd = NULL;
        }
        break;
    }
    return FALSE;
}

// ---------------------------------------------------------------------------
// folder / file pickers (IFileOpenDialog: wide, no MAX_PATH limit)

static std::wstring GcPick(HWND parent, const std::wstring& title, const std::wstring& start, bool folder, bool save,
                           const std::wstring& defName)
{
    std::wstring result;
    IFileDialog* dlg = NULL;
    HRESULT hr = CoCreateInstance(save ? CLSID_FileSaveDialog : CLSID_FileOpenDialog, NULL, CLSCTX_INPROC_SERVER,
                                  save ? IID_IFileSaveDialog : IID_IFileOpenDialog, (void**)&dlg);
    if (FAILED(hr) || dlg == NULL)
        return result;
    DWORD opts = 0;
    dlg->GetOptions(&opts);
    opts |= FOS_FORCEFILESYSTEM | FOS_NOCHANGEDIR;
    if (folder)
        opts |= FOS_PICKFOLDERS;
    dlg->SetOptions(opts);
    if (!title.empty())
        dlg->SetTitle(title.c_str());
    if (!defName.empty())
        dlg->SetFileName(defName.c_str());
    if (!start.empty())
    {
        std::wstring s = start;
        DWORD a = GetFileAttributesW(GcExact(s).c_str());
        // (545: nor in one the shell would take for another folder)
        while (!s.empty() && (a == INVALID_FILE_ATTRIBUTES || (a & FILE_ATTRIBUTE_DIRECTORY) == 0 || SalPathWin32AltersW(s.c_str())))
        {
            std::wstring p = SalGitParentFolder(s);
            if (p == s || p.empty())
                break;
            s = p;
            a = GetFileAttributesW(GcExact(s).c_str());
        }
        IShellItem* item = NULL;
        // plain path: the loop above left out names Windows reads as another one
        if (a != INVALID_FILE_ATTRIBUTES && SUCCEEDED(SHCreateItemFromParsingName(s.c_str(), NULL, IID_PPV_ARGS(&item))))
        {
            dlg->SetFolder(item);
            item->Release();
        }
    }
    CGcModalScope modal;
    if (SUCCEEDED(dlg->Show(parent)))
    {
        IShellItem* item = NULL;
        if (SUCCEEDED(dlg->GetResult(&item)) && item != NULL)
        {
            PWSTR path = NULL;
            if (SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH, &path)) && path != NULL)
            {
                result = path;
                CoTaskMemFree(path);
            }
            item->Release();
        }
    }
    dlg->Release();
    return result;
}

std::wstring GcPickFolder(HWND parent, const std::wstring& title, const std::wstring& start)
{
    return GcPick(parent, title, start, true, false, std::wstring());
}

std::wstring GcPickFile(HWND parent, const std::wstring& title, const std::wstring& start, bool save, const std::wstring& defName)
{
    return GcPick(parent, title, start, false, save, defName);
}

bool GcAskAction(HWND owner, const std::wstring& text, const std::wstring& button, int icon, bool safeDefault)
{
    CGcForm form;
    if (safeDefault)
        form.DefaultIndex = 1;
    form.Title = GcStr(IDS_PLUGINNAME);
    form.IconKind = icon;
    form.WidthDip = 460;
    form.AddText(text);
    form.AddButton(IDOK, button);
    form.AddButton(IDCANCEL, GcStr(IDS_BTN_CANCEL));
    CGcModalScope modal;
    return form.Show(owner) == IDOK;
}

#ifdef _DEBUG
// ---------------------------------------------------------------------------
// 458 G6 (R6-1): a Debug-only test seam, never in a release build (specs/458-git-credential-security-
// audit/probe/g6). A test program loads gitclient.spl on its own and measures what copies of a password
// the plug-in's own code leaves in freed heap blocks (gcprocess.cpp's scan of every block freed): 'op' -
//   control  a copy freed without a wipe (the scan must find it: 1)
//   conv     GcU8 and GcW of the password, their results wiped
//   form     a CGcForm with a user field and a password field (both required) in a hidden window: the
//            password typed key by key, each key followed by what EN_CHANGE runs (an OnChange reading
//            the user field, UpdateRequired); then Secret(), the closing button's Store and the end of
//            the form - the password field's text reads (WM_GETTEXT) and the freed copies of each step,
//            and the UTF-8 copies left in memory once the form ended
//   pull     (review round 2, V2-6) the pull's reading of its "config -z --list" (GcPullConfigOf) with the
//            password in an inline helper and in an insteadOf address: the freed copies
void GcTestFreedScanBegin(const unsigned char* masked, size_t n, unsigned char key); // gcprocess.cpp
int GcTestFreedScanEnd(std::string* sizes);
int GcTestCountLive(const unsigned char* masked, size_t n, unsigned char key);
int GcTestPullConfigScan(const unsigned char* masked, size_t n, unsigned char key, std::string* rep); // gccommands.cpp

static std::atomic<int> GcTestSecretReads{0};
static LRESULT CALLBACK GcTestCountReads(HWND h, UINT msg, WPARAM wp, LPARAM lp, UINT_PTR, DWORD_PTR)
{
    if (msg == WM_GETTEXT)
        GcTestSecretReads++;
    return DefSubclassProc(h, msg, wp, lp);
}

extern "C" __declspec(dllexport) int GcTest458Secrets(const wchar_t* op, char* report, int reportSize)
{
    // the password: 32 ASCII characters made at run time, kept XOR-masked (no literal in the image)
    const unsigned char key = 0x5A;
    unsigned char masked[32];
    for (int i = 0; i < 32; i++)
        masked[i] = (unsigned char)((i % 4 == 3 ? '0' + (i * 7) % 10 : (i % 2 ? 'a' : 'A') + (i * 11 + 5) % 26) ^ key);
    std::wstring o = op != nullptr ? op : L"";
    std::string rep, sizes;
    int ret = 0;
    if (o == L"control")
    {
        GcTestFreedScanBegin(masked, 32, key);
        {
            std::string c;
            c.reserve(40);
            for (unsigned char m : masked)
                c.push_back((char)(m ^ key));
        }
        ret = GcTestFreedScanEnd(&sizes);
        rep = "control freed-with-secret=" + std::to_string(ret) + " sizes=" + sizes + "\n";
    }
    else if (o == L"conv")
    {
        std::wstring w;
        w.reserve(40);
        for (unsigned char m : masked)
            w.push_back((wchar_t)(m ^ key));
        GcTestFreedScanBegin(masked, 32, key);
        std::string u8 = GcU8(w);
        std::wstring back = GcW(u8);
        bool same = back == w;
        GcWipe(back);
        GcWipe(u8);
        GcWipe(w);
        back.shrink_to_fit();
        u8.shrink_to_fit();
        w.shrink_to_fit();
        ret = GcTestFreedScanEnd(&sizes);
        rep = "conv roundtrip=" + std::to_string((int)same) + " freed-with-secret=" + std::to_string(ret) + " sizes=" + sizes + "\n";
    }
    else if (o == L"form")
    {
        // title theme: the hidden parent of a self-test, never shown
        HWND top = CreateWindowExW(0, L"STATIC", L"", WS_OVERLAPPED, 0, 0, 300, 200, NULL, NULL, DLLInstance, NULL);
        int readsTyping = 0, readsSecret = 0, readsClose = 0, hitsTyping = 0, hitsSecret = 0, hitsClose = 0;
        bool got = false;
        {
            CGcForm f;
            int u = f.AddEdit(L"User", L"someone");
            int p = f.AddSecret(L"Password");
            f.Required = {u, p};
            f.AddButton(IDOK, L"OK");
            f.Hwnd = top;
            f.Create();
            HWND pc = f.Fields[p].Ctl;
            SetWindowSubclass(pc, GcTestCountReads, 0x458, 0);
            GcTestSecretReads = 0;
            GcTestFreedScanBegin(masked, 32, key);
            for (unsigned char m : masked)
            {
                SendMessageW(pc, WM_CHAR, (WPARAM)(m ^ key), 1);
                f.Get(u); // (an OnChange reading another field)
                f.UpdateRequired();
            }
            readsTyping = GcTestSecretReads.exchange(0);
            hitsTyping = GcTestFreedScanEnd(&sizes);
            GcTestFreedScanBegin(masked, 32, key);
            got = f.Secret(p).size() == 32;
            readsSecret = GcTestSecretReads.exchange(0);
            hitsSecret = GcTestFreedScanEnd(&sizes);
            GcTestFreedScanBegin(masked, 32, key);
            f.Store(); // (the closing button: the dialog's answer)
            readsClose = GcTestSecretReads.exchange(0);
            RemoveWindowSubclass(pc, GcTestCountReads, 0x458);
            DestroyWindow(top);
            f.Hwnd = NULL;
            got = got && f.Secret(p).size() == 32; // (after the dialog: the stored answer)
        }                                          // (~CGcForm: the answer wiped)
        hitsClose = GcTestFreedScanEnd(&sizes);
        int live = GcTestCountLive(masked, 32, key);
        ret = hitsTyping + hitsSecret + hitsClose;
        rep = "form secret-read=" + std::to_string((int)got) + " typing.reads=" + std::to_string(readsTyping) +
              " typing.freed-with-secret=" + std::to_string(hitsTyping) + " secret.reads=" + std::to_string(readsSecret) +
              " secret.freed-with-secret=" + std::to_string(hitsSecret) + " close.reads=" + std::to_string(readsClose) +
              " close.freed-with-secret=" + std::to_string(hitsClose) + " sizes=" + sizes + " utf8-copies-after-form=" + std::to_string(live) +
              "\n";
    }
    else if (o == L"pull") // (458 review round 2, V2-6: gccommands.cpp)
        ret = GcTestPullConfigScan(masked, 32, key, &rep);
    else
        rep = "unknown op\n";
    if (report != nullptr && reportSize > 0)
    {
        size_t n = (std::min)(rep.size(), (size_t)reportSize - 1);
        memcpy(report, rep.data(), n);
        report[n] = 0;
    }
    return ret;
}
#endif // _DEBUG

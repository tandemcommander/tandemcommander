// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later
//
// gcwidgets.h - the custom-painted controls of the Git window (research 04 Rec12: painted rows,
// one look in Light, Dark and High Contrast): a virtual list with an optional header, a band
// (a strip of labels, buttons, toggles and menus: pane headers, banners, filter bars, the status
// bar), the large toolbar and the repository tab strip. All of them read the palette and fonts
// of gcui.h and are per-monitor DPI aware (the window's DPI).

#pragma once

#include "gcui.h"

// counts the menus, boxes and dialogs running on this thread (rule of 143, salloopclose.h): a Git
// window is never destroyed inside one of them; the close waits until the count is zero
extern thread_local int GcModalDepth;
// threads with GcModalDepth > 0 (the plug-in's Release refuses while one is, without side effects)
extern std::atomic<int> GcModalThreads;
inline void GcModalEnter()
{
    if (GcModalDepth++ == 0)
        GcModalThreads++;
}
inline void GcModalLeave()
{
    if (--GcModalDepth == 0)
        GcModalThreads--;
}
struct CGcModalScope
{
    CGcModalScope() { GcModalEnter(); }
    ~CGcModalScope() { GcModalLeave(); }
};

// test seam (Debug only, feature 455 P9): with TC455_SHELL_DELAY_MS set, stands for a shell call
// that pumps messages: dispatches every message of the thread for that many milliseconds,
// appends "alive=<0|1>" (is `hwnd` still a window after the pump) to the file TC455_SHELL_LOG,
// and returns true - the caller then skips the real call. Release builds: always false.
bool GcProbeShellCall(HWND hwnd);

// registered once per process (gcwidgets.cpp)
void GcRegisterWidgetClasses();

// --- the base of the custom windows: a C++ object behind a HWND ---
class CGcWnd
{
public:
    HWND HWindow = NULL;
    virtual ~CGcWnd() {}
    HWND Create(const wchar_t* cls, DWORD style, DWORD exStyle, HWND parent, int id);
    UINT Dpi() const { return HWindow != NULL ? GetDpiForWindow(HWindow) : 96; }
    int Dip(int v) const { return GcDip(v, Dpi()); }
    int RowDip(int v, int lines = 1) const { return GcRowDip(v, Dpi(), lines); } // feature 570: follow the text size
    int TextDip(int v) const { return GcTextDip(v, Dpi()); }
    void Invalidate()
    {
        if (HWindow != NULL)
            InvalidateRect(HWindow, NULL, FALSE);
    }
    virtual LRESULT WndProc(UINT msg, WPARAM wParam, LPARAM lParam);
    static LRESULT CALLBACK StaticProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);
};

#define GC_WIDGET_CLASS L"TandemGitClientWidget"

// --- virtual list ---

struct CGcColumn
{
    int Id = 0;
    std::wstring Title;
    int Width = 100; // DIP
    int MinWidth = 30;
    bool Visible = true;
    bool Fill = false; // takes the rest of the width
    bool Text = true;  // the width follows the text size of Windows (570)
    UINT Align = DT_LEFT;
};

struct CGcRowState
{
    bool Selected = false;
    bool Focused = false;  // the focus row (keyboard caret)
    bool HasFocus = false; // the list has the keyboard focus
    bool Hot = false;      // under the mouse
};

class CGcList;

class CGcListOwner
{
public:
    virtual int ListCount(CGcList* l) = 0;
    // paints one row: the background is already painted (selection / hover) unless the owner
    // asked for ListPaintsBackground
    virtual void ListPaintRow(CGcList* l, HDC dc, int row, const RECT& r, const CGcRowState& st) = 0;
    virtual bool ListPaintsBackground(CGcList* l) { return false; }
    virtual void ListSelChanged(CGcList* l) {}
    virtual void ListActivate(CGcList* l, int row) {}                                     // Enter / double-click
    virtual void ListContext(CGcList* l, int row, POINT screen) {}                        // right click / Shift+F10
    virtual bool ListClick(CGcList* l, int row, POINT client, bool dbl) { return false; } // TRUE = handled
    virtual bool ListKey(CGcList* l, UINT vk) { return false; }                           // TRUE = handled
    virtual std::wstring ListTooltip(CGcList* l, int row, POINT client) { return std::wstring(); }
    virtual bool ListSelectable(CGcList* l, int row) { return true; }
    virtual std::wstring ListEmptyText(CGcList* l) { return std::wstring(); }
    virtual void ListColumnsChanged(CGcList* l) {}
    virtual void ListFocusChanged(CGcList* l, bool focus) {}
    virtual void ListScrolled(CGcList* l) {} // the first visible row or the size changed
};

class CGcList : public CGcWnd
{
public:
    CGcListOwner* Owner = nullptr;
    std::vector<CGcColumn> Columns; // empty = no header
    int RowHeightDip = 22;
    bool MultiSelect = true;
    COLORREF* Background = nullptr; // NULL = BgContent

    HWND Create(HWND parent, int id, CGcListOwner* owner);
    void Reset(); // the row count changed: clamps, repaints
    void SetFocusRow(int row, bool select = true, bool ensureVisible = true);
    int FocusRow() const { return Focus; }
    bool IsSelected(int row) const;
    std::vector<int> Selection() const; // sorted
    void SelectOnly(int row);
    void SelectAll();
    void ClearSelection();
    void SetSelection(const std::vector<int>& rows);
    void EnsureVisible(int row);
    int RowHeight() const { return RowDip(RowHeightDip); }
    int HeaderHeight() const { return Columns.empty() ? 0 : RowDip(22); }
    int TopRow() const { return Top; }
    int RowAt(int y) const; // -1 = none
    RECT RowRect(int row) const;
    // the x range of a column in client pixels (left, right); FALSE when hidden
    bool ColumnRange(int id, int* left, int* right) const;
    void InvalidateRow(int row);
    virtual LRESULT WndProc(UINT msg, WPARAM wParam, LPARAM lParam) override;

private:
    int Top = 0;
    int WheelRest = 0; // review round 4 (E-F7): what a fine wheel step left (in WHEEL_DELTA units)
    int Focus = -1;
    int Anchor = -1;
    int Hot = -1;
    std::set<int> Sel;
    int DragColumn = -1;
    int DragStartX = 0, DragStartW = 0;
    HWND Tip = NULL;
    std::wstring TipText;
    int TipRow = -2;
    bool Tracking = false;

    void Paint(HDC dc, const RECT& clip);
    void UpdateScroll();
    void ScrollTo(int top);
    int VisibleRows() const;
    void ClickRow(int row, bool ctrl, bool shift);
    void MoveFocus(int row, bool shift, bool ctrl);
    int HeaderDivider(int x) const; // column index whose right edge is at x, or -1
    int ColumnPx(const CGcColumn& c, int v) const { return c.Text ? TextDip(v) : Dip(v); }
    void ComputeColumns(std::vector<std::pair<int, int>>* xs) const;
};

// --- band: a strip of items ---

enum CGcBandItemKind
{
    gbiLabel,    // text (Bold optional)
    gbiButton,   // flat button (hover / press)
    gbiToggle,   // check box + text
    gbiDropdown, // text + chevron; click sends the command (the parent shows a menu below)
    gbiLink,     // link-coloured text button
    gbiSpacer,   // the following items align right
    gbiIcon,     // icon only
    gbiCounter,  // secondary text
    gbiSeparator,
    gbiBar, // 451: a small progress bar (Percent; -1 = activity), MinWidthDip wide
};

struct CGcBandItem
{
    CGcBandItemKind Kind = gbiLabel;
    int Id = 0; // WM_COMMAND id sent to the parent
    std::wstring Text;
    int IconId = 0; // IDR_GCI_*
    bool Enabled = true;
    bool Checked = false;
    bool Bold = false;
    bool Primary = false;         // accent-filled button (Commit)
    COLORREF Color = CLR_INVALID; // text colour override
    std::wstring Tooltip;
    int MinWidthDip = 0;
    int Percent = -1;         // gbiBar
    RECT Rect = {0, 0, 0, 0}; // laid out
};

class CGcBand : public CGcWnd
{
public:
    std::vector<CGcBandItem> Items;
    COLORREF Bg = CLR_INVALID; // CLR_INVALID = BgChrome
    COLORREF Fg = CLR_INVALID;
    bool TopLine = false, BottomLine = true;
    int PadDip = 8;
    HWND CommandTarget = NULL; // NULL = parent
    std::vector<int> Ticks;    // x (client) of short marks at the band's bottom (the commit ruler)

    HWND Create(HWND parent, int id);
    void SetItems(const std::vector<CGcBandItem>& items);
    CGcBandItem* Find(int id);
    void SetText(int id, const std::wstring& t);
    void SetEnabled(int id, bool e);
    void SetChecked(int id, bool c);
    RECT ItemRect(int id); // client coordinates (for a dropdown menu)
    int IdealHeight() const;
    // lays the items out for the client size, or for width x height when given (a size a deferred
    // move will give the band: the edits placed over its items need the new rectangles now)
    void Relayout(int width = -1, int height = -1);
    virtual LRESULT WndProc(UINT msg, WPARAM wParam, LPARAM lParam) override;

private:
    int HotItem = -1, PressItem = -1;
    bool Tracking = false;
    HWND Tip = NULL;
    void Paint(HDC dc);
    int ItemAt(POINT p) const;
};

// --- toolbar (56 DIP, icon + label below; Rec5) ---

struct CGcToolButton
{
    int Id = 0;
    int IconId = 0;
    std::wstring Label;
    std::wstring Tip;
    bool Enabled = true;
    bool Hidden = false; // hidden by the user (context menu)
    bool RightGroup = false;
    bool GroupStart = false; // a separator before it
    int Badge = 0;           // count badge (0 = none)
    int BadgeKind = 0;       // 0 neutral, 1 ahead, 2 behind
    RECT Rect = {0, 0, 0, 0};
    bool Folded = false; // in the overflow menu
};

class CGcToolbar : public CGcWnd
{
public:
    std::vector<CGcToolButton> Buttons;
    bool Labels = true;
    bool FoldRight = false; // the right group goes into the overflow menu (narrow window)
    int MoreId = 0;         // the overflow button's command
    HWND Create(HWND parent, int id);
    int IdealHeight() const { return Labels ? RowDip(56) : Dip(36); }
    CGcToolButton* Find(int id);
    void Relayout();
    std::vector<int> FoldedIds() const;
    virtual LRESULT WndProc(UINT msg, WPARAM wParam, LPARAM lParam) override;

private:
    int Hot = -1, Press = -1;
    bool Tracking = false;
    bool Overflow = false;
    RECT MoreRect = {0, 0, 0, 0};
    HWND Tip = NULL;
    void Paint(HDC dc);
    int HitTest(POINT p) const; // index, -2 = more, -1 none
};

// --- repository tab strip (29 DIP, Square style) ---

struct CGcTabItem
{
    std::wstring Title;
    std::wstring Tip;
    bool Busy = false;
    bool Failed = false; // 451: an operation of the tab failed and was not seen yet (the Error icon)
    bool Waits = false;  // 461: a kept result (a success, a cancel) of the tab waits to be seen (the Info icon)
    bool Page = false;   // 452: the "New Tab" page (no icon), not a repository
    int Id = 0;          // 463: the repository tab's id (stable across rebuilds), -1 = the page
    RECT Rect = {0, 0, 0, 0}, CloseRect = {0, 0, 0, 0};
};

#define GCN_TAB_SELECT 1 // WM_COMMAND notifications of the tab strip (HIWORD), LOWORD = index
#define GCN_TAB_CLOSE 2
#define GCN_TAB_NEW 3
#define GCN_TAB_CONTEXT 4
// 462: a repository tab dropped at another place - posted to the parent: wParam = the strip index
// dragged, lParam = the strip index of the slot it landed in (the page is never either)
#define WM_GC_TABMOVE (WM_APP + 4498)
// 462: the probe seam - MAKELRESULT(left, right) of strip item wParam in client pixels, -1 none
#define GC_TABS_ITEMRECT (WM_USER + 1)
// 463: the probe seam - MAKELRESULT(left, right) where strip item wParam is drawn now (dragged,
// gliding), -1 none
#define GC_TABS_DRAWNRECT (WM_USER + 2)

class CGcTabs : public CGcWnd
{
public:
    std::vector<CGcTabItem> Tabs;
    int Active = -1;
    bool PlusOff = false; // 459: "+" off (the "New Tab" page is the active tab) - set before Relayout
    HWND Create(HWND parent, int id);
    int IdealHeight() const { return RowDip(29); }
    void Relayout();
    // 462: ends a drag of a tab without a move (Esc): TRUE if a drag or a press of a tab was under way
    bool CancelDrag();
    virtual LRESULT WndProc(UINT msg, WPARAM wParam, LPARAM lParam) override;

private:
    int Hot = -1, HotClose = -1;
    bool HotPlus = false;
    bool Tracking = false;
    RECT PlusRect = {0, 0, 0, 0};
    HWND Tip = NULL;
    // 462: drag and drop of a repository tab - pressed on it (the mouse captured), a drag once the
    // pointer moved the system's drag distance; DragSlot is where it would land (items are laid out
    // with it there); a change of the items during the drag cancels it
    bool Pressed = false, DragOn = false, SwallowUp = false;
    int PressItem = -1, DragFrom = -1, DragSlot = -1, DragCount = 0;
    std::wstring DragTitle;
    POINT PressPt = {0, 0};
    std::wstring ShownText; // the window text: the items' titles (a screen reader's name of the strip)
    // 463 (specs/463-git-tab-drag-live/contracts/tab-drag.md): the live drag of the panel tab strip
    // - the dragged item is drawn at DragLeft (the pointer minus GrabDx, clamped to the run of
    // repository tabs); every other item at its layout left plus a glide offset easing to 0 (keyed
    // by the item's Id: the frame rebuilds the items); Relayout starts the glides from where the
    // items are drawn while a drag or a glide is on or a drop / cancel armed it (GlideArmed)
    struct CGlide
    {
        int Id;
        int From, Cur;
        DWORD Start;
    };
    std::vector<CGlide> Glides;
    std::vector<std::pair<int, int>> Placed;   // (Id, layout left) of the last Relayout
    int GrabDx = 0, DragLeft = 0, DragId = -2; // (DragId: the pressed tab's id, -2 none; -1 is the page)
    bool InDrop = false;                       // (463: the drop's own WM_GC_TABMOVE is being sent)
    bool GlideArmed = false, TimerOn = false;
    int RepoItems() const; // the repository tabs (the page is the last item, 462)
    void DragUpdate(int x);
    void DragEnd(bool drop);
    RECT DrawnRect(int i) const;
    int GlideOf(int id) const;
    void StopGlides();
    bool StepGlides(); // advances the glides; true when an offset changed
    void EnsureTimer();
    void PaintItem(HDC dc, int i, const RECT& r, bool moving, bool dragged);
    void Paint(HDC dc);
    void Notify(int code, int index);
};

// helpers
void GcTrackLeave(HWND hwnd);
HWND GcCreateTooltip(HWND owner);
void GcSetTooltip(HWND tip, HWND owner, const RECT& r, const std::wstring& text, UINT_PTR id = 1);
// a popup menu at a screen point with the theme's menus (dark owner-drawn in Dark); returns the
// chosen command (TPM_RETURNCMD) or 0
int GcTrackMenu(HMENU menu, HWND owner, int x, int y, UINT flags = 0);
// appends an item (wide text) to a menu
void GcMenuAdd(HMENU menu, UINT id, const std::wstring& text, bool enabled = true, bool checked = false, bool radio = false);
void GcMenuAddSep(HMENU menu);
void GcMenuAddSub(HMENU menu, HMENU sub, const std::wstring& text, bool enabled = true);
// a themed EDIT (single or multi line) child; dark scroll bars in Dark
HWND GcCreateEdit(HWND parent, int id, bool multiLine, bool readOnly, const std::wstring& cue);
// One look of a text field in both themes (Win11): 'flatFrame' - a control with WS_EX_CLIENTEDGE (edit,
// list box) gets a flat 1 px frame in the input border colour and a 2 px accent line at its bottom while it
// has the focus, instead of the classic sunken edge; 'placeholder' - shown while an edit is empty, in the
// palette's placeholder colour (the system cue banner is a grey unreadable on the Dark input fill).
void GcStyleField(HWND ctl, bool flatFrame, const std::wstring& placeholder);
// a field styled by GcStyleField gets another placeholder
void GcSetFieldPlaceholder(HWND ctl, const std::wstring& placeholder);
// WM_CTLCOLOREDIT / STATIC of the window's own edits
LRESULT GcCtlColor(HDC dc, bool input);

// text to the clipboard (the core's service: Unicode, no echo)
void GcCopyText(HWND owner, const std::wstring& text);

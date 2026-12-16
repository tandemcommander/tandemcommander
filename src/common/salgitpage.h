// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later
//
// salgitpage.h - feature 452: pure rules of the Git Client's "New Tab" page (header only,
// saltests in src/saltests/git452_tests.inc; contract specs/452-git-client-new-tab-panel/
// contracts/page-rules.md):
//   - the tab strip's items: the repository tabs with the page inserted before tab 'pagePos';
//     the mapping between strip indices and tab indices both ways;
//   - where a repository opened by a request goes (the page's place, its open tab, a new tab) -
//     a request carries the serial of the page it was made on (0 = another route), so a late
//     result never lands on a page opened after it;
//   - what a "not inside a Git repository" result does (silent for a restore, this page, or the
//     page shown for the folder);
//   - the tab shown after the page closes, Ctrl+Tab over the strip, the panel item focused after
//     a recent entry is removed.

#pragma once

// the strip's item count
inline int SalGitStripCount(int tabs, bool page)
{
    return (tabs < 0 ? 0 : tabs) + (page ? 1 : 0);
}

// the page's position kept inside 0..tabs
inline int SalGitClampPagePos(int pagePos, int tabs)
{
    if (tabs < 0)
        tabs = 0;
    return pagePos < 0 ? 0 : pagePos > tabs ? tabs
                                            : pagePos;
}

// the page's strip index, -1 when there is no page
inline int SalGitPageStrip(int tabs, bool page, int pagePos)
{
    return page ? SalGitClampPagePos(pagePos, tabs) : -1;
}

// strip index -> tab index; -1 = the page, -2 = out of range
inline int SalGitStripToTab(int strip, int tabs, bool page, int pagePos)
{
    if (strip < 0 || strip >= SalGitStripCount(tabs, page))
        return -2;
    if (!page)
        return strip;
    int p = SalGitClampPagePos(pagePos, tabs);
    if (strip == p)
        return -1;
    return strip < p ? strip : strip - 1;
}

// tab index -> strip index; -2 = out of range
inline int SalGitTabToStrip(int tab, int tabs, bool page, int pagePos)
{
    if (tab < 0 || tab >= tabs)
        return -2;
    if (!page)
        return tab;
    return tab < SalGitClampPagePos(pagePos, tabs) ? tab : tab + 1;
}

// the page's position after the repository tab 'closedTab' was removed
inline int SalGitPagePosAfterClose(int pagePos, int closedTab)
{
    return closedTab >= 0 && closedTab < pagePos ? pagePos - 1 : pagePos;
}

// where the repository of a request goes
enum CSalGitPlace
{
    sgplNone,                  // nothing changes (a restore of a repository already open)
    sgplActivateOpen,          // its open tab becomes active
    sgplActivateOpenClosePage, // its open tab becomes active and the page it was chosen on closes
    sgplReplacePage,           // it takes the page's place (position) and becomes active
    sgplAppendActivate,        // a new tab at the end, active
    sgplAppendQuiet,           // a new tab at the end, the active tab stays (a restore)
};

// openIndex: the tab that already holds the repository (-1 none); requestSerial: the serial of
// the page the request was made on (0 = another route); pageExists / pageSerial: the page now;
// interactive: the user asked for it (FALSE = a tab of the last session restored at the start);
// somethingActive: a repository tab or the page is active; tabs: the repository tabs now;
// pageHasFolder: the page shows the line of a folder that is not a repository
// 459: a page that is the window's only tab is its empty state (there is no window without a
// tab) - a repository of any route takes its place, a restore only when it has no folder line
// (the page shown for a folder stays active while the last session's tabs come behind it)
inline CSalGitPlace SalGitPagePlace(int openIndex, unsigned requestSerial, bool pageExists, unsigned pageSerial,
                                    bool interactive, bool somethingActive, int tabs, bool pageHasFolder)
{
    bool lonePage = pageExists && tabs <= 0;
    bool fromPage = (requestSerial != 0 && pageExists && requestSerial == pageSerial) ||
                    (lonePage && (interactive || !pageHasFolder));
    if (openIndex >= 0)
    {
        if (!interactive)
            return sgplNone; // a restore never takes the active tab's place
        return fromPage ? sgplActivateOpenClosePage : sgplActivateOpen;
    }
    if (fromPage)
        return sgplReplacePage;
    return interactive || !somethingActive ? sgplAppendActivate : sgplAppendQuiet;
}

// what a "not inside a Git repository" result does
enum CSalGitNotRepo
{
    sgnrSilent,   // a restore of the last session: skipped without a word
    sgnrThisPage, // the page the request was made on gets the folder (and becomes active)
    sgnrShowPage, // the page (the one that exists, else a new one) is shown for the folder
};

inline CSalGitNotRepo SalGitNotRepoAction(bool restore, unsigned requestSerial, bool pageExists, unsigned pageSerial)
{
    if (restore)
        return sgnrSilent;
    if (requestSerial != 0 && pageExists && requestSerial == pageSerial)
        return sgnrThisPage;
    return sgnrShowPage;
}

// 459: "+", File > New Tab and Ctrl+T are on unless the page is the active tab (at most one page:
// on the active page they could do nothing - they never do visibly nothing)
inline bool SalGitNewTabOn(bool pageActive)
{
    return !pageActive;
}

// the tab active after the page closes (the page is not counted in 'tabs'): the tab that was
// active before the page if it still exists, else the tab now at the page's position, else the
// last one; -1 = no tab remains: the window closes (459 - there is no window without a tab)
inline int SalGitPageCloseTarget(int prevTabIndex, int pagePos, int tabs)
{
    if (tabs <= 0)
        return -1;
    if (prevTabIndex >= 0 && prevTabIndex < tabs)
        return prevTabIndex;
    int p = SalGitClampPagePos(pagePos, tabs);
    return p < tabs ? p : tabs - 1;
}

// Ctrl+Tab (back = Ctrl+Shift+Tab) over the strip: the strip index to activate, -1 = nothing
inline int SalGitStripCycle(int activeStrip, int stripCount, bool back)
{
    if (stripCount <= 0)
        return -1;
    if (activeStrip < 0 || activeStrip >= stripCount)
        return back ? stripCount - 1 : 0;
    return (activeStrip + (back ? stripCount - 1 : 1)) % stripCount;
}

// ---------------------------------------------------------------------------------------------
// 462 (specs/462-git-tab-order-drag/contracts/tab-strip.md): the page is always the strip's last
// item - the frame passes pagePos = tabs to the rules above; the order of the tabs of the last
// session; moving a tab by drag and drop or by keys.

// where a new repository tab goes among 'n' tabs whose ranks are 'ranks' (the index of each in
// the saved list of the last session, -1 = none): a tab without a rank goes to the end; a ranked
// tab goes before the first tab with a higher rank, else right after the last ranked tab (a tab
// opened in this session stays after the restored ones; one the user dragged in front of them
// stays where it was put - review 462 #7) - the saved order whatever the order the lookups end in
inline int SalGitRestoreInsertAt(const int* ranks, int n, int rank)
{
    if (n < 0)
        n = 0;
    if (rank < 0 || ranks == nullptr)
        return n;
    int after = 0; // (right after the last ranked tab seen)
    for (int i = 0; i < n; i++)
    {
        if (ranks[i] > rank)
            return i;
        if (ranks[i] >= 0)
            after = i + 1;
    }
    return after;
}

// the place of a restored tab while the window waits for the tab that was active when the tabs
// were saved ('waiting'): that tab ('wanted') takes the start page's place if that very page is
// still the active one ('startPageActive' - else the user has chosen something meanwhile); any
// other restored tab comes quietly (no activation, the page stays) - one activation, no flicker
inline CSalGitPlace SalGitRestorePlace(CSalGitPlace pl, bool restore, bool waiting, bool wanted, bool startPageActive)
{
    if (!restore || !waiting || pl == sgplNone)
        return pl;
    if (wanted)
        return startPageActive ? sgplReplacePage : sgplAppendQuiet;
    return pl == sgplReplacePage || pl == sgplAppendActivate ? sgplAppendQuiet : pl;
}

// 463 (specs/463-git-tab-drag-live/contracts/tab-drag.md): the live drag of the main window's
// panel tab strip (src/tabwnd.cpp, features 404 / 413) for items of different widths.

// L(j) of a drag: the left the dragged item has at slot j = the sum of the widths of the first j
// other items (the items' own order without the dragged one, item 'from'); laid out from x = 0
inline int SalGitDragSlotLeft(const int* widths, int count, int from, int j)
{
    int left = 0;
    for (int k = 0, seen = 0; k < count && seen < j; k++)
        if (k != from)
        {
            left += widths[k];
            seen++;
        }
    return left;
}

// the landing slot of a dragged item whose drawn left is 'left': 'widths' are the items' widths
// in their own order (the dragged item at 'from'), slots 0..maxSlot. The panel strip's rule
// (SalTabDragSlot) for unequal widths: moving right (left >= L(from)) the largest slot j with
// L(j) <= left - a neighbour gives way once the dragged item's right edge reaches the
// neighbour's right edge; moving left the smallest j with left <= L(j) - once its left edge
// reaches the neighbour's left edge. Equal widths: exactly SalTabDragSlot; with the left clamped
// to 0 .. L(maxSlot) both ends are reachable (413); a pure function of 'left', so the slot never
// flips back and forth at a still pointer. (Replaces 462's SalGitDragSlot: the pointer past the
// neighbour's middle needed about a neighbour and a half.)
inline int SalGitDragSlotAt(const int* widths, int count, int from, int maxSlot, int left)
{
    if (widths == nullptr || count <= 0)
        return 0;
    if (maxSlot > count - 1)
        maxSlot = count - 1;
    if (maxSlot < 0)
        maxSlot = 0;
    if (from < 0)
        from = 0;
    if (from > count - 1)
        from = count - 1;
    if (left >= SalGitDragSlotLeft(widths, count, from, from))
    {
        int s = 0;
        for (int j = 1; j <= maxSlot; j++)
            if (SalGitDragSlotLeft(widths, count, from, j) <= left)
                s = j;
        return s;
    }
    for (int j = 0; j <= maxSlot; j++)
        if (left <= SalGitDragSlotLeft(widths, count, from, j))
            return j;
    return maxSlot;
}

// the largest drawn left of the dragged item: its right edge at the end of slots 0..maxSlot
// (never over the "New Tab" page or "+")
inline int SalGitDragLeftMax(const int* widths, int count, int from, int maxSlot)
{
    if (widths == nullptr || count <= 0)
        return 0;
    if (maxSlot > count - 1)
        maxSlot = count - 1;
    if (from < 0)
        from = 0;
    if (from > count - 1)
        from = count - 1;
    return maxSlot <= 0 ? 0 : SalGitDragSlotLeft(widths, count, from, maxSlot);
}

// the drag's ease-out progress (1 - (1 - t)^3) in 0..1000 after 'elapsedMs' of 'durationMs' -
// the panel strip's SalTabEaseOut (src/common/saltabs.cpp; the plug-in cannot link it), checked
// equal by saltests
inline int SalGitEaseOut(int elapsedMs, int durationMs)
{
    if (durationMs <= 0 || elapsedMs >= durationMs)
        return 1000;
    if (elapsedMs <= 0)
        return 0;
    double t = (double)elapsedMs / durationMs;
    double u = 1.0 - t;
    int p = (int)((1.0 - u * u * u) * 1000.0 + 0.5);
    return p > 1000 ? 1000 : p;
}

// a gliding item's offset from its place: 'from' at 0 ms, eased to 0 at 'durationMs'
inline int SalGitGlideOffset(int from, int elapsedMs, int durationMs)
{
    int p = SalGitEaseOut(elapsedMs, durationMs);
    return p >= 1000 ? 0 : from - (int)(((long long)from * p) / 1000);
}

// Ctrl+Shift+PgUp / PgDn: the index a tab moves to (one place), -1 = it cannot move
inline int SalGitTabMoveTarget(int index, int delta, int tabs)
{
    if (delta == 0 || index < 0 || index >= tabs)
        return -1;
    int to = index + delta;
    return to < 0 || to >= tabs ? -1 : to;
}

// the recent item focused after recent item 'index' of 'recentBefore' was removed: the next one
// (it moves into the same index), else the previous one; -1 = none left (focus the last action)
inline int SalGitFocusAfterRemove(int index, int recentBefore)
{
    int after = recentBefore - 1;
    if (after <= 0)
        return -1;
    if (index < 0)
        return 0;
    return index < after ? index : after - 1;
}

// 508 (specs/508-git-history-background-tab/contracts/history-rules.md): the history of a repository
// tab whose read ends while another tab is shown, and of a tab that is activated.

// what a finished read of a tab does with its history: the read asked for it ('asked': F5, a first
// read, an operation's end), the references changed, or an earlier read's load is still wanted ->
// the shown tab loads it now; a tab in the background keeps it wanted for its activation (before 508
// the background tab's load was dropped: an empty History until F5)
enum CSalGitHistoryOnRead
{
    sghrNone, // nothing to load
    sghrLoad, // load the history now
    sghrKeep, // keep the load wanted (the tab is not shown)
};

inline CSalGitHistoryOnRead SalGitHistoryOnRead(bool asked, bool refsChanged, bool wanted, bool shown)
{
    if (!asked && !refsChanged && !wanted)
        return sghrNone;
    return shown ? sghrLoad : sghrKeep;
}

// what activating a tab reads: a tab never read, or changed while in the background ('stale'), is
// read (with its history when it was never read or a load is wanted); a read tab with a wanted load,
// or with a list loaded with a history filter ('filteredList' - the activation clears the filters),
// loads its history; any other tab is shown as it is
enum CSalGitActivateHistory
{
    sgahNone,            // nothing is read
    sgahRead,            // read the tab (status, references), no history
    sgahReadWithHistory, // read the tab and load its history
    sgahLoad,            // load the history only
};

inline CSalGitActivateHistory SalGitActivateHistory(bool loaded, bool stale, bool wanted, bool filteredList)
{
    bool want = wanted || filteredList;
    if (!loaded)
        return sgahReadWithHistory;
    if (stale)
        return want ? sgahReadWithHistory : sgahRead;
    return want ? sgahLoad : sgahNone;
}

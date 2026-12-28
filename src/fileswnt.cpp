// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

// Feature 454: the panel's Tree view (Alt+1, view template 0).
//
// The panel path is the tree's root. Tree rows are ordinary items of Dirs/Files whose Name
// is the path relative to the root ("src\app\main.cpp"), so every "panel path + Name" site of
// the program reaches exactly the item shown (research.md section 8, D1). The list box shows
// the items in tree order through a display permutation (TreeRowToItem / TreeItemToRow); the
// pure rules (depth, components, order, the remembered roots) are in saltreeview.h.

#include "precomp.h"

#include "cfgdlg.h"
#include "plugins.h"
#include "fileswnd.h"
#include "filesbox.h"
#include "mainwnd.h"
#include "stswnd.h"
#include "snooper.h"
#include "sort.h"
#include "pack.h"
#include "saltreeview.h"
#include "sallistingname.h"

#include <unordered_set>

//*****************************************************************************
//
// CPanelTreeState
//

struct CPanelTreeState
{
    // expanded folders: the relative name as the listing spells it (TreeKey, exact - review 7: twins
    // D and d of a case-sensitive folder) -> the same name
    std::unordered_map<std::string, std::string> Expanded;
    std::unordered_set<std::string> Unreadable;    // keys of folders whose listing failed (row mark)
    std::unordered_map<std::string, DWORD> UnreadableWhy; // the reason of an Unreadable key (a Win32 error;
                                                          // ERROR_FILENAME_EXCED_RANGE = too deep below the root)
    std::unordered_set<std::string> KnownEmpty;           // keys of folders listed without any item shown
    std::unordered_set<std::string> Cycles;               // keys of link folders leading back to an ancestor (never expandable)
    std::string ShiftFolder;                              // the folder of the row a Shift range started at (FR-032)
    BOOL ShiftFolderSet = FALSE;                          // ShiftFolder is valid (set when Shift is pressed)
    std::unordered_set<std::string> ExplicitLinks;        // keys of link folders the user expanded himself
    CSalTreeStateList Memory;                             // the remembered roots of the active tab
    std::string CurrentRoot;                              // the root the expansion above belongs to ("" = none yet)
    std::string LastFocusParent;                          // the focused row's folder at the last guide paint
    BOOL Rerooting = FALSE;                               // TreeSetRootAt runs: a path below the root re-roots, never reveals
    std::string ChangeCaptured;                           // the root ChangePathToDisk captured (CTreeChangeCapture); "" = none
    std::string LeftRoot;                                 // the root of the tree an archive / plug-in FS replaced (FR-023)
    std::string GoneNoteItem;                             // the item focused when TreeGoneNote became tgnShown (feature 565)
    std::string RestoredFocus;                            // the remembered focus of the root just restored (FR-022)
    int SelHint = -1;                                     // an item selected last (a hint only: checked before use)
    BOOL RememberForced = FALSE;                          // TreeGoUp: this one step keeps the old root open (FR-020)
    std::unordered_map<std::string, BOOL> LinkKinds;      // reparse folders of this root: TRUE = a real link (TreeIsLinkFolder)
    // review 13 (FR-038): expanded folders a refresh could not read (a share gone for a moment), with
    // the folders expanded below them - shown collapsed (marked), kept for the memory and read again
    // by the next refresh; given up by an Esc during that read, a collapse above it or the user's own failed
    // attempt to expand it; another root or leaving the tree keeps them in that root's record
    std::unordered_map<std::string, std::string> Retry;
    // the maintainer's report (2026-12-06): collapsed folder rows are looked into (TreeProbeFolders) -
    // one with nothing the tree would show has no expander from the start; the keys looked into since
    // the last listing (a refresh looks again: a change below the root comes as a refresh), and those
    // found without a shown item (an answer stays until the folder is looked into again)
    std::unordered_set<std::string> Probed;
    std::unordered_set<std::string> ProbedEmpty;
    std::string ProbeRules;                       // the rules of showing the answers were looked up under (TreeProbeRules)
    BOOL ProbePosted = FALSE;                     // IDT_TREEPROBE runs (the next slice)
    BOOL ProbeOff = FALSE;                        // the root's drive answered slowly or failed: not looked into for ProbeOffMs
    int ProbeDefer = 0;                           // a reveal opens levels: the looking waits until it ends
    int ProbeCursor = 0;                          // where the last slice stopped in the folders (review 27: no rescan from 0)
    std::string ProbeDrvRoot;                     // the root ProbeDrvType belongs to
    UINT ProbeDrvType = 0;                        // MyGetDriveType of ProbeDrvRoot
    BOOL RecheckPosted = FALSE;                   // IDT_TREEPROBE_EMPTY runs (the "empty" answers looked at again)
    DWORD RecheckDue = 0;                         // when it fires (TreeProbeRecheckLater)
    BOOL RecheckBackoff = FALSE;                  // a look of the last recheck was slow: the next one later
    int RecheckSlowRounds = 0;                    // recheck rounds in a row with a slow look (review 34)
    BOOL ProbeAllDone = FALSE;                    // every folder row looked into: pass 1 skipped (review 34)
    int ProbeOffCount = 0;                        // looking went off this many times in a row on this root
    DWORD ProbeOffMs = 60000;                     // ... and stays off this long (1, 2, 4, 8, 16 min; review 34)
    int RecheckNext = -1;                         // the row the next recheck round starts at (review 33)
    DWORD RecheckHeavyAt = 0;                     // when the heavy folders were last looked at (every 5 s)
    int RecheckHeavyNext = -1;                    // the heavy row the next heavy pass starts at (review 41)
    BOOL RecheckHeavyPending = FALSE;             // a heavy round was cut: the next round goes on with it (review 40)
    std::unordered_set<std::string> ProbeUnsure;  // "cannot tell" for a passing reason (a slow read): looked at again at the next listing (review 45)
    std::unordered_set<std::string> ProbeRetried; // review 47: "cannot tell" keys looked at once more (5 s after) - final until a listing
    DWORD ProbeUnsureAt = 0;                      // review 47: when the last "cannot tell" for a slow read was given
    std::unordered_set<std::string> ProbeCapped;  // "cannot tell" off the screen (256 entries read): looked at whole once on the screen (review 45)
    std::unordered_set<std::string> RecheckHeavy; // "empty" folders full of items the tree hides (review 39)
    BOOL ProbeStopped = FALSE;                    // the user's Esc stopped the listing: nothing is looked into until the next one
    int ProbeSlow = 0;                            // looks whose first answer took a slice's length, 10 s apart at most
    DWORD ProbeSlowAt = 0;                        // the last of them (review 37: unrelated hiccups over hours do not add up)
    int ProbeLooksSinceOff = 0;                   // looks since looking last went off (or since the root) ...
    int ProbeSlowSinceOff = 0;                    // ... and the slow ones among them: the time off resets only without
    DWORD ProbeOffAt = 0;                         // when ProbeOff was set (it expires after ProbeOffMs)
};

// the key of a listed folder in the tree's sets: its exact spelling (review 7: the folded identity
// gave twins D and d of a case-sensitive folder one state - expanded together, collapsed wrongly)
static std::string TreeKey(const char* name, int len)
{
    return std::string(name, len);
}

// Remember expanded folders, or the one step of TreeGoUp that always keeps the old root open (review
// 7: the step changed the global setting across a path change that may show message boxes)
static BOOL TreeRemembers(const CPanelTreeState* st)
{
    return Configuration.TreeRememberExpansion || st != NULL && st->RememberForced;
}

// the file system's identity of a relative name: a remembered or typed spelling found in the
// listing (TreeReadExpanded)
static std::string TreeFoldKey(const char* name, int len)
{
    char* k = SalNameIdentityKeyAlloc(name, len, 0);
    if (k == NULL)
        return std::string(name, len); // low memory: the exact spelling still works for one listing
    std::string s(k);
    free(k);
    return s;
}

static BOOL TreeIsUpDir(const CFileData* f)
{
    return f->NameLen == 2 && f->Name[0] == '.' && f->Name[1] == '.';
}

// the full path of a relative name; FALSE when it would not fit (a path is never cut)
static BOOL TreeFullPath(const char* root, const char* rel, int relLen, char* buf, int bufSize)
{
    int rootLen = (int)strlen(root);
    BOOL sep = rootLen > 0 && root[rootLen - 1] != '\\' && relLen > 0;
    int need = rootLen + (sep ? 1 : 0) + relLen + 1;
    if (need > bufSize)
        return FALSE;
    memcpy(buf, root, rootLen);
    int p = rootLen;
    if (sep)
        buf[p++] = '\\';
    memcpy(buf + p, rel, relLen);
    buf[p + relLen] = 0;
    return TRUE;
}

//*****************************************************************************
//
// state and the row maps
//

BOOL CFilesWindow::IsTreeActive()
{
    return ViewTemplate != NULL && Parent != NULL && ViewTemplate == &Parent->ViewTemplates.Items[0] &&
           Is(ptDisk);
}

BOOL CFilesWindow::IsTreeChosen()
{
    return IsTreeActive() || TreeWanted;
}

void CFilesWindow::TreeFree()
{
    if (Tree != NULL)
    {
        delete Tree;
        Tree = NULL;
    }
    free(TreeRowToItem);
    free(TreeItemToRow);
    TreeRowToItem = NULL;
    TreeItemToRow = NULL;
    TreeRowsCount = 0;
    TreeRowsValid = FALSE;
}

static CPanelTreeState* TreeStateOf(CFilesWindow* w)
{
    if (w->Tree == NULL)
        w->Tree = new CPanelTreeState;
    return w->Tree;
}

// the expanded folders a record of the root keeps (relative names as listed): the expanded ones and
// those a refresh could not read (review 13, Retry); a link the user expanded is never kept (FR-015)
static std::vector<std::string> TreeStoredExpansion(const CPanelTreeState* st)
{
    std::vector<std::string> out;
    for (auto it = st->Expanded.begin(); it != st->Expanded.end(); ++it)
        if (st->ExplicitLinks.find(it->first) == st->ExplicitLinks.end())
            out.push_back(it->second);
    for (auto it = st->Retry.begin(); it != st->Retry.end(); ++it)
        if (st->ExplicitLinks.find(it->first) == st->ExplicitLinks.end() && st->Expanded.find(it->first) == st->Expanded.end())
            out.push_back(it->second);
    return out;
}

// review 14/15: the user's own attempt on 'key' ended its retry - the folder and what was expanded
// below it are no longer read again by a refresh
static void TreeRetryGiveUp(CPanelTreeState* st, const std::string& key)
{
    if (st->Retry.empty())
        return; // (review 17: called for every folder a recursive expansion reads)
    for (auto r = st->Retry.begin(); r != st->Retry.end();)
        r = r->first == key || SalTreeIsUnder(r->first.c_str(), (int)r->first.size(), key.c_str(), (int)key.size()) ? st->Retry.erase(r) : std::next(r);
}

// a reparse folder is a link unless its tag is known and names no other place (review 8: a tag of 0 -
// a redirector that reports none - is unknown: a link)
static BOOL TreeReparseIsLink(DWORD attrs, DWORD tag)
{
    return !(attrs & FILE_ATTRIBUTE_REPARSE_POINT) || tag == 0 || IsReparseTagNameSurrogate(tag);
}

// a folder the tree treats as a link (FR-015: followed only on the user's own action, never by a
// recursive expand, not remembered): a junction, a symbolic link, a mount point - a reparse tag that
// names another place. A cloud folder (OneDrive, a placeholder of a sync provider) is a reparse point
// too but holds its own content: a plain folder here (review 7). The tag is read once per folder
static BOOL TreeIsLinkFolder(CFilesWindow* w, const CFileData* d)
{
    if (!d->IsLink)
        return FALSE;
    CPanelTreeState* st = TreeStateOf(w);
    std::string key(d->Name, d->NameLen);
    auto it = st->LinkKinds.find(key);
    if (it != st->LinkKinds.end())
        return it->second;
    BOOL link = TRUE; // unknown: a link (never followed by itself)
    CSalMaxPathBuffer path;
    if (path.Get() == NULL)
    {
        TRACE_E(LOW_MEMORY);
        return link; // not remembered
    }
    if (TreeFullPath(w->GetPath(), d->Name, d->NameLen, path, path.Size()))
    {
        CReadingServer asking(path); // feature 559
        WIN32_FIND_DATAW fd;
        HANDLE find = SalFindFirstFile(path, &fd);
        if (find != INVALID_HANDLE_VALUE)
        {
            SalFindClose(find);
            link = TreeReparseIsLink(fd.dwFileAttributes, fd.dwReserved0);
        }
        else if (CSalAnswering::IsGivenUp())
            return link; // not remembered
    }
    st->LinkKinds[key] = link;
    return link;
}

CFileData* CFilesWindow::TreeItemAt(int item)
{
    if (item < 0 || item >= Dirs->Count + Files->Count)
        return NULL;
    return item < Dirs->Count ? &Dirs->At(item) : &Files->At(item - Dirs->Count);
}

CFileData* CFilesWindow::TreeDisplayData(CFileData* f, CFileData* tmp)
{
    if (f == NULL || !IsTreeActive())
        return f;
    int compLen;
    const char* comp = SalTreeLastComponent(f->Name, f->NameLen, &compLen);
    if (comp == f->Name)
        return f; // a child of the root: already one component
    *tmp = *f;
    tmp->Name = (char*)comp;
    tmp->NameLen = compLen;
    return tmp;
}

// the panel's sibling order (the comparators of sort.cpp on names of one folder)
static CLessFunction TreeLessFor(CSortType sortType, BOOL isDir)
{
    switch (sortType)
    {
    case stExtension:
        return LessExtName;
    case stTime:
        return (isDir && Configuration.SortDirsByName) ? LessNameExt : LessTimeNameExt;
    case stSize:
        return LessSizeNameExt;
    case stAttr:
        return LessAttrNameExt;
    default:
        return LessNameExt;
    }
}

void CFilesWindow::TreeEnsureRows()
{
    if (!IsTreeActive() || TreeChangingArrays)
    {
        TreeRowsValid = FALSE;
        return;
    }
    int total = Dirs->Count + Files->Count;
    if (TreeRowsValid && TreeRowsDirs == Dirs && TreeRowsFiles == Files && TreeRowsCount == total)
        return;
    TreeRowsValid = FALSE;
    int* r2i = (int*)realloc(TreeRowToItem, (total > 0 ? total : 1) * sizeof(int));
    if (r2i != NULL)
        TreeRowToItem = r2i;
    int* i2r = (int*)realloc(TreeItemToRow, (total > 0 ? total : 1) * sizeof(int));
    if (i2r != NULL)
        TreeItemToRow = i2r;
    if (r2i == NULL || i2r == NULL)
    {
        TRACE_E(LOW_MEMORY); // the identity is used (the rows show in the panel's own order)
        return;
    }
    std::vector<CSalTreeOrderItem> items;
    std::vector<CFileData> disp;
    items.resize(total);
    disp.resize(total);
    for (int i = 0; i < total; i++)
    {
        CFileData* f = i < Dirs->Count ? &Dirs->At(i) : &Files->At(i - Dirs->Count);
        items[i].Name = f->Name;
        items[i].Len = f->NameLen;
        items[i].IsDir = i < Dirs->Count;
        items[i].IsUpDir = i == 0 && items[i].IsDir && TreeIsUpDir(f);
        CFileData tmp;
        disp[i] = *TreeDisplayData(f, &tmp);
    }
    CSortType sortType = SortType;
    BOOL reverse = ReverseSort;
    CLessFunction lessDir = TreeLessFor(sortType, TRUE);
    CLessFunction lessFile = TreeLessFor(sortType, FALSE);
    BOOL reverseDirs = (sortType == stTime && Configuration.SortDirsByName) ? FALSE : reverse;
    std::vector<int> order;
    SalTreeBuildOrder(items, [&](int a, int b)
                      { return items[a].IsDir ? lessDir(disp[a], disp[b], reverseDirs) : lessFile(disp[a], disp[b], reverse); },
                      &order);
    if ((int)order.size() != total)
    {
        TRACE_E("CFilesWindow::TreeEnsureRows(): unexpected order size");
        return;
    }
    for (int r = 0; r < total; r++)
    {
        TreeRowToItem[r] = order[r];
        TreeItemToRow[order[r]] = r;
    }
    TreeRowsCount = total;
    TreeRowsDirs = Dirs;
    TreeRowsFiles = Files;
    TreeRowsValid = TRUE;
}

int CFilesWindow::TreeItemOfRow(int row)
{
    if (!IsTreeActive())
        return row;
    TreeEnsureRows();
    if (TreeRowsValid && row >= 0 && row < TreeRowsCount)
        return TreeRowToItem[row];
    return row;
}

int CFilesWindow::TreeRowOfItem(int item)
{
    if (!IsTreeActive())
        return item;
    TreeEnsureRows();
    if (TreeRowsValid && item >= 0 && item < TreeRowsCount)
        return TreeItemToRow[item];
    return item;
}

int CFilesWindow::TreeDepthOf(int item)
{
    CFileData* f = TreeItemAt(item);
    if (f == NULL || TreeIsUpDir(f))
        return 0;
    return SalTreeDepth(f->Name, f->NameLen);
}

int CFilesWindow::TreeParentItem(int item)
{
    CFileData* f = TreeItemAt(item);
    if (f == NULL)
        return -1;
    int p = SalTreeParentLen(f->Name, f->NameLen);
    if (p == 0)
        return -1;
    for (int i = 0; i < Dirs->Count; i++)
    {
        CFileData* d = &Dirs->At(i);
        if (d->NameLen == p && memcmp(d->Name, f->Name, p) == 0)
            return i;
    }
    return -1;
}

BOOL CFilesWindow::TreeSameFolder(int item1, int item2)
{
    CFileData* a = TreeItemAt(item1);
    CFileData* b = TreeItemAt(item2);
    if (a == NULL || b == NULL)
        return FALSE;
    return SalTreeSameFolder(a->Name, a->NameLen, b->Name, b->NameLen);
}

BOOL CFilesWindow::TreeIsExpanded(const CFileData* f)
{
    if (Tree == NULL || f == NULL || Tree->Expanded.empty())
        return FALSE;
    return Tree->Expanded.find(TreeKey(f->Name, f->NameLen)) != Tree->Expanded.end();
}

BOOL CFilesWindow::TreeIsUnreadable(const CFileData* f)
{
    if (Tree == NULL || f == NULL || Tree->Unreadable.empty())
        return FALSE;
    return Tree->Unreadable.find(TreeKey(f->Name, f->NameLen)) != Tree->Unreadable.end();
}

BOOL CFilesWindow::TreeMayExpand(int item)
{
    if (!IsTreeActive() || item < 0 || item >= Dirs->Count)
        return FALSE;
    CFileData* f = &Dirs->At(item);
    if (TreeIsUpDir(f))
        return FALSE;
    if (Tree != NULL && (!Tree->KnownEmpty.empty() || !Tree->Cycles.empty() || !Tree->ProbedEmpty.empty()))
    {
        std::string key = TreeKey(f->Name, f->NameLen);
        if (Tree->KnownEmpty.find(key) != Tree->KnownEmpty.end())
            return FALSE; // FR-007: no expander on a folder known to be empty
        if (!TreeIsExpanded(f) && Tree->ProbedEmpty.find(key) != Tree->ProbedEmpty.end())
            return FALSE; // FR-007: looked into while collapsed - nothing the tree would show
        if (Tree->Cycles.find(key) != Tree->Cycles.end())
            return FALSE; // FR-015: it leads back to an ancestor
    }
    return TRUE;
}

//*****************************************************************************
//
// drawing
//

int CFilesWindow::TreeIndentPx()
{
    return SalTreeIndentPx(Configuration.TreeIndentChars, FontCharAvgWidth, IconSizes[ICONSIZE_16]);
}

static int TreeExpanderWidth()
{
    return IconSizes[ICONSIZE_16] + 2;
}

int CFilesWindow::TreePrefixWidth(int item)
{
    if (!IsTreeActive())
        return 0;
    CFileData* f = TreeItemAt(item);
    if (f == NULL)
        return 0;
    if (TreeIsUpDir(f))
        return TreeExpanderWidth(); // ".." lines up with the icons of the top level
    return SalTreeDepth(f->Name, f->NameLen) * TreeIndentPx() + TreeExpanderWidth();
}

static COLORREF TreeBlend(COLORREF fg, COLORREF bk, int fgPercent)
{
    int r = (GetRValue(fg) * fgPercent + GetRValue(bk) * (100 - fgPercent)) / 100;
    int g = (GetGValue(fg) * fgPercent + GetGValue(bk) * (100 - fgPercent)) / 100;
    int b = (GetBValue(fg) * fgPercent + GetBValue(bk) * (100 - fgPercent)) / 100;
    return RGB(r, g, b);
}

void CFilesWindow::TreePaintPrefix(HDC hDC, int item, int x, const RECT* r, DWORD drawFlags)
{
    CFileData* f = TreeItemAt(item);
    if (f == NULL)
        return;
    int prefix = TreePrefixWidth(item);
    RECT pr = {x, r->top, x + prefix, r->bottom};
    if (!(drawFlags & DRAWFLAG_SKIP_VISTEST) && !RectVisible(hDC, &pr))
        return;
    FillRect(hDC, &pr, QFPanelBrush());
    if (TreeIsUpDir(f))
        return;

    COLORREF bk = QFPanelBk(GetCOLORREF(CurrentColors[ITEM_BK_NORMAL]));
    COLORREF fg = GetCOLORREF(CurrentColors[ITEM_FG_NORMAL]);
    int indent = TreeIndentPx();
    int expW = TreeExpanderWidth();
    int depth = SalTreeDepth(f->Name, f->NameLen);
    int h = r->bottom - r->top;

    // indent guides (FR-007): faint, the guide of the focused row's folder stronger
    if (Configuration.TreeIndentGuides && depth > 0)
    {
        int strongLevel = -1;
        CFileData* focus = TreeItemAt(FocusedIndex);
        if (focus != NULL && !TreeIsUpDir(focus))
        {
            int fp = SalTreeParentLen(focus->Name, focus->NameLen);
            if (fp > 0 && SalTreeIsUnder(f->Name, f->NameLen, focus->Name, fp))
                strongLevel = SalTreeDepth(focus->Name, fp);
        }
        HBRUSH faint = CreateSolidBrush(TreeBlend(fg, bk, 22));
        HBRUSH strong = CreateSolidBrush(TreeBlend(fg, bk, 60));
        int lineW = IconSizes[ICONSIZE_16] >= 32 ? 2 : 1; // 200 % and more: two pixels
        for (int k = 0; k < depth; k++)
        {
            int gx = x + k * indent + expW / 2;
            RECT gr = {gx, r->top, gx + lineW, r->bottom};
            FillRect(hDC, &gr, k == strongLevel ? strong : faint);
        }
        DeleteObject(faint);
        DeleteObject(strong);
    }

    // the expander of a folder: a chevron (› collapsed, ⌄ expanded) drawn in the scheme's text
    // colour, the same in both icon sets; a cross marks a folder that could not be listed
    if (item < Dirs->Count && TreeMayExpand(item))
    {
        int ex = x + depth * indent;
        int cx = ex + expW / 2;
        int cy = r->top + h / 2;
        int s = IconSizes[ICONSIZE_16] / 4; // half size of the glyph
        if (s < 2)
            s = 2;
        int penW = IconSizes[ICONSIZE_16] >= 24 ? 2 : 1;
        HPEN pen = CreatePen(PS_SOLID, penW, fg);
        HPEN oldPen = (HPEN)SelectObject(hDC, pen);
        if (TreeIsUnreadable(f))
        {
            MoveToEx(hDC, cx - s, cy - s, NULL);
            LineTo(hDC, cx + s + 1, cy + s + 1);
            MoveToEx(hDC, cx + s, cy - s, NULL);
            LineTo(hDC, cx - s - 1, cy + s + 1);
        }
        else if (TreeIsExpanded(f))
        {
            POINT pts[3] = {{cx - s, cy - s / 2}, {cx, cy + s / 2}, {cx + s, cy - s / 2}};
            Polyline(hDC, pts, 3);
            SetPixel(hDC, pts[2].x, pts[2].y, fg);
        }
        else
        {
            POINT pts[3] = {{cx - s / 2, cy - s}, {cx + s / 2, cy}, {cx - s / 2, cy + s}};
            Polyline(hDC, pts, 3);
            SetPixel(hDC, pts[2].x, pts[2].y, fg);
        }
        SelectObject(hDC, oldPen);
        DeleteObject(pen);
    }
}

BOOL CFilesWindow::TreeHitExpander(int item, int x)
{
    if (!TreeMayExpand(item))
        return FALSE;
    int left = ListBox->FilesRect.left - ListBox->XOffset + TreeDepthOf(item) * TreeIndentPx();
    return x >= left && x < left + TreeExpanderWidth();
}

//*****************************************************************************
//
// reading
//

static BOOL TreeIsPlaceholder(const WIN32_FIND_DATA* fd)
{
    return (fd->dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) &&
           (fd->dwReserved0 == IO_REPARSE_TAG_FILE_PLACEHOLDER);
}

// the exclusion masks hide names (in a tree): a change of the view to or from Tree reads the folder
BOOL TreeMasksHide()
{
    return !Configuration.TreeShowExcluded && Configuration.TreeExcludeMasks.GetMasksString()[0] != 0;
}

BOOL CFilesWindow::TreeNameExcluded(const char* name, int len, BOOL isDir)
{
    if (!IsTreeActive() || !TreeMasksHide())
        return FALSE;
    const char* ext = name + len;
    if (!isDir)
    {
        const char* s = name + len;
        while (--s >= name && *s != '.')
            ;
        if (s >= name)
            ext = s + 1;
    }
    return Configuration.TreeExcludeMasks.AgreeMasks(name, isDir ? NULL : ext);
}

// one folder of the tree: its items are appended to Dirs/Files with names relative to the root;
// 'iconNames' receives the names that want an icon from the icon reader. FALSE = it could not be
// listed (no message box - the row is marked, FR-016)
// FALSE = the folder could not be listed ('*err' says why); nothing of it is then added
// review 7: a tree read that takes long (a huge folder, a slow share) shows the wait window with Esc
// after a second - an expand, a recursive expand, the expanded folders of a refresh. Only one wait
// window exists per program: inside a caller's own one none is opened and none closed here
#define TREE_READ_WAIT_DELAY 1000      // ms before the wait window of a tree read appears
static int TreeReadWaitDepth = 0;      // a CTreeReadWait is active (Esc is checked while reading)
static BOOL TreeReadCancelled = FALSE; // Esc or Close stopped the current read (kept until the next read)
static DWORD TreeReadLastEscCheck = 0;
#ifdef _DEBUG
static int TreeProbeStopReads = 0;       // probe seam 9: the next reads are stopped as by Esc
DWORD TreeProbeRefreshBoostMs = 0;       // probe seam 12: added to a tree refresh's measured duration (a slow share)
BOOL TreeProbeForeground = FALSE;        // probe seam 14: the refresh rules take the main window for the foreground one
DWORD TreeProbeRefreshCount[2] = {0, 0}; // probe seam (P line of op 10): refreshes done by the refresh handler, per panel
DWORD TreeProbeRefreshMsSum[2] = {0, 0}; // ... and the milliseconds they took

// probe seam 15 (test phase G3): faults injected into the tree's folder reads - the one place that lists
// a folder for the tree (TreeReadFolderItems: an expansion, a recursive one, a reveal and the re-read of
// the expanded folders by a refresh). The root's own listing (ReadDirectory) is never faulted
struct CTreeProbeFault
{
    std::string Path;   // the folder's full path; "\*" at its end = the folder and every folder below it
    DWORD Error;        // the read fails with it (0 = no failure, only the delays)
    int After;          // -1 = the read fails at once; N >= 0 = the listing breaks off after N entries
    DWORD DelayMs;      // a pause before each entry (a slow share)
    int EscAt;          // >= 0: after this many entries the user's Esc (the next poll stops the read)
    int Times;          // -1 = every read; N = the next N reads of a matching folder, then spent
    DWORD FirstDelayMs; // a pause before the listing starts (a share that hangs)
    DWORD Hits;         // reads it applied to
};
static std::vector<CTreeProbeFault> TreeProbeFaults;
static DWORD TreeProbeFolderReads = 0; // every TreeReadFolderItems call (both panels)

static CTreeProbeFault* TreeProbeFaultFor(const char* folder)
{
    for (CTreeProbeFault& f : TreeProbeFaults)
    {
        if (f.Times == 0)
            continue;
        size_t n = f.Path.size();
        BOOL match;
        if (n >= 2 && f.Path.compare(n - 2, 2, "\\*") == 0)
        {
            int bytes = 0;
            match = SalPathHasPrefixOrdinalCI(folder, f.Path.c_str(), (int)n - 2, &bytes) &&
                    (folder[bytes] == 0 || folder[bytes] == '\\');
        }
        else
            match = SalPathEqualOrdinalCI(folder, f.Path.c_str());
        if (match)
        {
            if (f.Times > 0)
                f.Times--;
            f.Hits++;
            return &f;
        }
    }
    return NULL;
}

// op 15: lParam 0 clears the table; 1 loads it from the file TC_PROBE_TREE_FAULTS names (UTF-8 lines
// "path<TAB>error<TAB>after<TAB>delayMs<TAB>escAt<TAB>times<TAB>firstDelayMs"; missing fields: 0, -1,
// 0, -1, -1, 0)
static void TreeProbeLoadFaults(LPARAM lParam)
{
    TreeProbeFaults.clear();
    if (lParam == 0)
        return;
    WCHAR file[MAX_PATH];
    DWORD len = GetEnvironmentVariableW(L"TC_PROBE_TREE_FAULTS", file, _countof(file));
    if (len == 0 || len >= _countof(file))
        return;
    HANDLE h = CreateFileW(file, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING,
                           FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE)
        return;
    std::string text;
    char buf[4096];
    DWORD read = 0;
    while (ReadFile(h, buf, sizeof(buf), &read, NULL) && read > 0)
        text.append(buf, read);
    CloseHandle(h);
    size_t pos = 0;
    while (pos < text.size())
    {
        size_t eol = text.find('\n', pos);
        if (eol == std::string::npos)
            eol = text.size();
        std::string line = text.substr(pos, eol - pos);
        pos = eol + 1;
        if (!line.empty() && line.back() == '\r')
            line.pop_back();
        if (line.empty() || line[0] == '#')
            continue;
        std::vector<std::string> f;
        size_t s = 0;
        while (TRUE)
        {
            size_t t = line.find('\t', s);
            f.push_back(line.substr(s, t == std::string::npos ? std::string::npos : t - s));
            if (t == std::string::npos)
                break;
            s = t + 1;
        }
        CTreeProbeFault fault;
        fault.Path = f[0];
        fault.Error = f.size() > 1 ? (DWORD)strtoul(f[1].c_str(), NULL, 10) : 0;
        fault.After = f.size() > 2 ? atoi(f[2].c_str()) : -1;
        fault.DelayMs = f.size() > 3 ? (DWORD)strtoul(f[3].c_str(), NULL, 10) : 0;
        fault.EscAt = f.size() > 4 ? atoi(f[4].c_str()) : -1;
        fault.Times = f.size() > 5 ? atoi(f[5].c_str()) : -1;
        fault.FirstDelayMs = f.size() > 6 ? (DWORD)strtoul(f[6].c_str(), NULL, 10) : 0;
        fault.Hits = 0;
        TreeProbeFaults.push_back(fault);
    }
}
#endif
static DWORD TreeReadStart = 0;        // when the outermost read began
static BOOL TreeReadOwnWindow = FALSE; // the wait window is the read's own (shown after a second)
static BOOL TreeReadByUser = FALSE;    // the user started the read (an expansion): Esc counts at once

class CTreeReadWait
{
    BOOL Own;
    std::string Root;                   // feature 559: a server that stops answering: Esc ends the
    std::optional<CSalAnswering> Scope; // reading, every further call of it fails at once

public:
    // 'byUser': an expansion the user asked for (review 12: Esc stops it at any time, FR-013), not
    // a re-read of the expanded folders that a refresh started by itself. 'links' (feature 559): the user has expanded a link - it can lead to a server
    CTreeReadWait(const char* root, const char* rel, int relLen, BOOL byUser, BOOL links)
    {
        Own = FALSE;
        if (TreeReadWaitDepth++ == 0)
        {
            TreeReadCancelled = FALSE;
            TreeReadByUser = byUser;
            TreeReadLastEscCheck = GetTickCount();
            TreeReadStart = TreeReadLastEscCheck;
            TreeReadOwnWindow = FALSE;
            if (!SafeWaitWindowOwnedByThisThread())
            {
                std::string shown = root;
                if (relLen > 0)
                {
                    if (!shown.empty() && shown.back() != '\\')
                        shown += '\\';
                    shown.append(rel, relLen);
                }
                char buf[2 * MAX_PATH + 100];
                _snprintf_s(buf, _TRUNCATE, LoadStrU8(IDS_READINGPATHESC), shown.c_str());
                SalU8TrimIncompleteTail(buf); // a long path is shortened at a whole character (only shown)
                CreateSafeWaitWindow(buf, NULL, TREE_READ_WAIT_DELAY, TRUE, MainWindow->HWindow);
                Own = TRUE;
                TreeReadOwnWindow = TRUE;
            }
            GetAsyncKeyState(VK_ESCAPE); // an Esc pressed before (a quick search ended) does not count
        }
        if (CReadingServer::Open(Scope, root, TreeReadByUser, links))
            Root = root;
    }
    ~CTreeReadWait()
    {
        if (Scope.has_value())
        {
            if (CSalAnswering::IsGivenUp())
            {
                TreeReadCancelled = TRUE;
                if (IsPathOnServer(Root.c_str()))
                    CReadingServer::SetGivenUp(Root.c_str());
            }
            Scope.reset();
        }
        if (--TreeReadWaitDepth == 0 && Own)
            DestroySafeWaitWindow();
    }
    // the user asked to stop (checked at most 5 times a second). Review 8: in a re-read a refresh
    // started, an Esc counts only once the read's own wait window is shown (after a second) - it says
    // Esc stops the read; an Esc tapped before (to clear the command line) is not a stop. Review 12:
    // in an expansion the user asked for, an Esc pressed after it began counts at once
    static BOOL Cancelled()
    {
        if (TreeReadWaitDepth == 0)
            return FALSE;
        if (CSalAnswering::IsGivenUp())
            TreeReadCancelled = TRUE;
#ifdef _DEBUG
        if (!TreeReadCancelled && TreeProbeStopReads > 0)
        {
            TreeProbeStopReads--;
            TreeReadCancelled = TRUE;
        }
#endif
        if (!TreeReadCancelled && GetTickCount() - TreeReadLastEscCheck >= 200)
        {
            TreeReadLastEscCheck = GetTickCount();
            if (TreeReadOwnWindow && !TreeReadByUser && TreeReadLastEscCheck - TreeReadStart < TREE_READ_WAIT_DELAY)
                GetAsyncKeyState(VK_ESCAPE); // not shown yet: an Esc pressed now does not count
            else if (UserWantsToCancelSafeWaitWindow())
                TreeReadCancelled = TRUE;
        }
        return TreeReadCancelled;
    }
    // the last read was stopped by the user (until the next read starts, or Reset)
    static BOOL Stopped() { return TreeReadCancelled || CSalAnswering::IsGivenUp(); }
    static void ResetStopped() { TreeReadCancelled = FALSE; }
};

// whether the tree shows a listed entry (not "." / ".."): the rules of the root's listing
// (ReadDirectory) - hidden/system, the panel's filter, the tree's exclusion; '*extInName' = its extension
static BOOL TreeEntryShown(CFilesWindow* w, const WIN32_FIND_DATA* fd, const char* nameU8, int len, const char** extInName)
{
    BOOL isDir = (fd->dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
    *extInName = nameU8 + len;
    if (len == 0 || (isDir && ((len == 1 && nameU8[0] == '.') || (len == 2 && nameU8[0] == '.' && nameU8[1] == '.'))))
        return FALSE;
    if (Configuration.NotHiddenSystemFiles && !TreeIsPlaceholder(fd) &&
        (fd->dwFileAttributes & (FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_SYSTEM)))
        return FALSE;
    {
        const char* s = nameU8 + len;
        while (--s >= nameU8 && *s != '.')
            ;
        if (s >= nameU8)
            *extInName = s + 1; // ".cvspass" in Windows is an extension
    }
    if (w->FilterEnabled && !isDir && !w->Filter.AgreeMasks(nameU8, *extInName))
        return FALSE;
    if (w->TreeNameExcluded(nameU8, len, isDir))
        return FALSE;
    return TRUE;
}

// the maintainer's report (2026-12-06): a collapsed folder with nothing the tree would show gets no
// expander from the start (before, the chevron vanished only when the user opened it). 1 = it holds
// an item the tree shows (also one too deep to list: its expansion marks the folder), 0 = none,
// -1 = cannot tell (an error: the chevron stays, an expansion shows why; also a folder of more than
// TREE_PROBE_MAX_ENTRIES entries none of which is shown - review 27: one look never reads a huge folder).
// '*firstMs' = how long the first answer of the folder took (a slow drive, not a big folder)
#define TREE_PROBE_MAX_ENTRIES 2000
static int TreeFolderHasShownItem(CFilesWindow* w, const char* rel, int relLen, DWORD* err, DWORD* firstMs,
                                  int* entries = NULL, int maxEntries = TREE_PROBE_MAX_ENTRIES)
{
    *err = NO_ERROR;
    *firstMs = 0;
    if (entries != NULL)
        *entries = 0;
    CSalMaxPathBuffer pathBuf;
    char* path = pathBuf.Get();
    if (path == NULL)
    {
        TRACE_E(LOW_MEMORY);
        *err = ERROR_NOT_ENOUGH_MEMORY;
        return -1;
    }
    if (!TreeFullPath(w->GetPath(), rel, relLen, path, SAL_MAX_PATH_UTF8 - 2)) // + "\\*"
    {
        *err = ERROR_FILENAME_EXCED_RANGE;
        return -1;
    }
    int pl = (int)strlen(path);
    if (pl > 0 && path[pl - 1] != '\\')
        path[pl++] = '\\';
    path[pl++] = '*';
    path[pl] = 0;
    WIN32_FIND_DATAW fdw;
    DWORD t0 = GetTickCount();
    HANDLE search = SalFindFirstFile(path, &fdw);
    DWORD firstErr = search == INVALID_HANDLE_VALUE ? GetLastError() : NO_ERROR;
    *firstMs = GetTickCount() - t0;
    if (search == INVALID_HANDLE_VALUE)
    {
        if (firstErr == ERROR_FILE_NOT_FOUND || firstErr == ERROR_NO_MORE_FILES)
            return 0;
        *err = firstErr;
        return -1;
    }
    WIN32_FIND_DATA fd;
    char nameU8[3 * MAX_PATH + 4];
    char dosNameU8[3 * 14 + 2];
    int result = 0;
    int seen = 0;
    BOOL capped = FALSE;
    do
    {
        SalConvertFindDataW(&fdw, &fd, nameU8, sizeof(nameU8), dosNameU8, sizeof(dosNameU8));
        const char* ext;
        if (TreeEntryShown(w, &fd, nameU8, (int)strlen(nameU8), &ext))
        {
            result = 1;
            break;
        }
        if (++seen >= maxEntries)
        {
            capped = TRUE; // many entries, none shown so far: cannot tell cheaply
            break;
        }
    } while (SalFindNextFile(search, &fdw));
    if (entries != NULL)
        *entries = seen;
    DWORD endErr = result == 0 && !capped ? GetLastError() : NO_ERROR;
    if (capped)
    {
        SalFindClose(search);
        return -1;
    }
    SalFindClose(search);
    if (result == 0 && endErr != NO_ERROR && endErr != ERROR_NO_MORE_FILES)
    {
        *err = endErr;
        return -1; // the listing broke off: not known to be empty
    }
    return result;
}

static BOOL TreeReadFolderItems(CFilesWindow* w, const char* rel, int relLen, CIconSizeEnum iconSize,
                                std::vector<std::string>* iconNames, int* added, DWORD* err)
{
    *added = 0;
    *err = NO_ERROR;
    CSalMaxPathBuffer pathBuf;
    char* path = pathBuf.Get();
    if (path == NULL)
    {
        TRACE_E(LOW_MEMORY);
        *err = ERROR_NOT_ENOUGH_MEMORY;
        return FALSE;
    }
    if (!TreeFullPath(w->GetPath(), rel, relLen, path, SAL_MAX_PATH_UTF8 - 2)) // + "\\*"
    {
        *err = ERROR_FILENAME_EXCED_RANGE; // too long: never cut
        return FALSE;
    }
#ifdef _DEBUG
    std::string probeFolder = path; // probe seam 15: the folder's path, before "\*" is appended
#endif
    int dirs0 = w->Dirs->Count;
    int files0 = w->Files->Count;
    size_t icons0 = iconNames != NULL ? iconNames->size() : 0;
    int pl = (int)strlen(path);
    if (pl > 0 && path[pl - 1] != '\\')
        path[pl++] = '\\';
    path[pl++] = '*';
    path[pl] = 0;

    WIN32_FIND_DATAW fdw;
    WIN32_FIND_DATA fd;
    char nameU8[3 * MAX_PATH + 4];
    char dosNameU8[3 * 14 + 2];
#ifdef _DEBUG
    // probe seam 15: the folder's path without "\*"
    TreeProbeFolderReads++;
    CTreeProbeFault* probeFault = TreeProbeFaults.empty() ? NULL : TreeProbeFaultFor(probeFolder.c_str());
    DWORD probeBreakErr = NO_ERROR;
    if (probeFault != NULL)
    {
        if (probeFault->FirstDelayMs > 0)
            Sleep(probeFault->FirstDelayMs);
        if (probeFault->After < 0 && probeFault->Error != NO_ERROR)
        {
            *err = probeFault->Error;
            return FALSE;
        }
    }
#endif
    HANDLE search = SalFindFirstFile(path, &fdw);
    if (search == INVALID_HANDLE_VALUE)
    {
        DWORD e = GetLastError();
        if (e == ERROR_FILE_NOT_FOUND || e == ERROR_NO_MORE_FILES)
            return TRUE;
        *err = e;
        return FALSE;
    }
    BOOL ok = TRUE;
    int seen = 0;
    do
    {
#ifdef _DEBUG
        if (probeFault != NULL)
        {
            // probe seam 15: entry 'seen' (0-based) is about to be handled
            if (probeFault->EscAt >= 0 && seen == probeFault->EscAt)
                TreeProbeStopReads = 1; // the user's Esc: the next poll stops the read
            if (probeFault->After >= 0 && probeFault->Error != NO_ERROR && seen >= probeFault->After)
            {
                probeBreakErr = probeFault->Error; // the listing breaks off here (FindNextFile fails)
                break;
            }
            if (probeFault->DelayMs > 0)
                Sleep(probeFault->DelayMs);
        }
#endif
        if ((++seen & 127) == 0 && CTreeReadWait::Cancelled())
        {
            *err = ERROR_CANCELLED; // stopped by the user: nothing of the folder is shown
            ok = FALSE;
            break;
        }
        SalConvertFindDataW(&fdw, &fd, nameU8, sizeof(nameU8), dosNameU8, sizeof(dosNameU8));
        int len = (int)strlen(nameU8);
        BOOL isDir = (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
        const char* extInName;
        if (!TreeEntryShown(w, &fd, nameU8, len, &extInName))
            continue;

        // a row's relative name stays as short as a classic listing's name (below SAL_FIND_NAME_U8, the
        // panel's name buffers - sallistingname.h): a folder deeper than that is refused whole, never cut
        // and never shown in part (the user sets a root below it, Ctrl+PgDn)
        if (relLen + 1 + len >= SAL_LISTING_NAME_MAX_BYTES)
        {
            *err = ERROR_FILENAME_EXCED_RANGE;
            ok = FALSE;
            break;
        }
        CFileData file;
        memset(&file, 0, sizeof(file));
        file.PluginData = -1;
        file.IconOverlayIndex = ICONOVERLAYINDEX_NOTUSED;
        file.NameLen = relLen + 1 + len;
        file.Name = (char*)malloc(file.NameLen + 1);
        if (file.Name == NULL)
        {
            TRACE_E(LOW_MEMORY);
            ok = FALSE;
            break;
        }
        memcpy(file.Name, rel, relLen);
        file.Name[relLen] = '\\';
        memcpy(file.Name + relLen + 1, nameU8, len + 1);
        char* comp = file.Name + relLen + 1;
        if (isDir && !Configuration.SortDirsByExt)
            file.Ext = file.Name + file.NameLen; // directories have no extension
        else
            file.Ext = comp + (extInName - nameU8);
        file.Size = CQuadWord(fd.nFileSizeLow, fd.nFileSizeHigh);
        file.Attr = fd.dwFileAttributes;
        file.LastWrite = fd.ftLastWriteTime;
        file.Hidden = (file.Attr & FILE_ATTRIBUTE_HIDDEN) && !TreeIsPlaceholder(&fd) ? 1 : 0;
        file.IsOffline = (file.Attr & FILE_ATTRIBUTE_OFFLINE) ? 1 : 0;
        file.DosName = NULL; // the 8.3 name of a nested item is not shown (data-model.md section 1)
        BOOL addIcon = FALSE;
        if (isDir)
        {
            file.IsLink = (fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) ? 1 : 0;
            if (file.IsLink) // its kind from this listing (review 8: never a kind cached from before)
                TreeStateOf(w)->LinkKinds[std::string(file.Name, file.NameLen)] = TreeReparseIsLink(fdw.dwFileAttributes, fdw.dwReserved0);
            addIcon = TRUE;
        }
        else if (*extInName != 0)
        {
            // the lower-case extension, DWORD-padded for the comparisons below (as ReadDirectory)
            char lext[3 * MAX_PATH + 8];
            int el = (int)strlen(extInName);
            for (int k = 0; k < el; k++)
                lext[k] = LowerCase[(BYTE)extInName[k]]; // encoding-check: allow acp-byte-table-on-name - ASCII fold of an extension, as ReadDirectory
            memset(lext + el, 0, 8);
            if (fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT)
                file.IsLink = 1;
            else
                file.IsLink = (*(DWORD*)lext == *(DWORD*)"lnk" || *(DWORD*)lext == *(DWORD*)"pif" ||
                               *(DWORD*)lext == *(DWORD*)"url")
                                  ? 1
                                  : 0;
            if (PackerFormatConfig.PackIsArchive(comp, len))
            {
                file.Association = 1;
                file.Archive = 1;
            }
            else
            {
                file.Association = Associations.IsAssociated(lext, addIcon, iconSize);
                if (*(DWORD*)lext == *(DWORD*)"scr" || *(DWORD*)lext == *(DWORD*)"pif")
                    addIcon = TRUE;
                else if (*(DWORD*)lext == *(DWORD*)"lnk")
                {
                    char target[3 * MAX_PATH + 4];
                    lstrcpyn(target, comp, (int)sizeof(target));
                    char* dot = strrchr(target, '.');
                    if (dot != NULL)
                    {
                        *dot = 0;
                        if (PackerFormatConfig.PackIsArchive(target))
                        {
                            file.Association = 1;
                            file.Archive = 1;
                        }
                    }
                    addIcon = TRUE;
                }
            }
        }
        else
            file.IsLink = (fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) ? 1 : 0;

        if (isDir)
            w->Dirs->Add(file);
        else
            w->Files->Add(file);
        CFilesArray* arr = isDir ? w->Dirs : w->Files;
        if (!arr->IsGood())
        {
            arr->ResetState();
            free(file.Name);
            ok = FALSE;
            break;
        }
        (*added)++;
        if (addIcon && iconNames != NULL)
            iconNames->push_back(std::string(file.Name, file.NameLen));
    } while (SalFindNextFile(search, &fdw));
    DWORD endErr = ok ? GetLastError() : NO_ERROR;
#ifdef _DEBUG
    if (ok && probeBreakErr != NO_ERROR)
        endErr = probeBreakErr; // probe seam 15: as a FindNextFile that failed
#endif
    SalFindClose(search);
    if (ok && endErr != NO_ERROR && endErr != ERROR_NO_MORE_FILES)
    {
        *err = endErr; // review 7: the listing broke off (a share dropped) - not the whole folder
        ok = FALSE;
    }
    if (!ok)
    {
        // nothing of a folder that failed is shown (a part would look like the whole folder)
        if (*err == NO_ERROR)
            *err = ERROR_NOT_ENOUGH_MEMORY;
        for (int a = 0; a < 2; a++)
        {
            CFilesArray* arr = a == 0 ? w->Dirs : w->Files;
            int first = a == 0 ? dirs0 : files0;
            for (int i = first; i < arr->Count; i++)
                arr->CallDestructor(arr->At(i));
            if (arr->Count > first)
                arr->Detach(first, arr->Count - first);
        }
        if (iconNames != NULL && iconNames->size() > icons0)
            iconNames->resize(icons0);
        *added = 0;
    }
    return ok;
}

// icons for the new items: entries the cache does not have yet (a folder collapsed and expanded
// again keeps its old entries), then the cache is sorted again and the reader woken
static void TreeAddIcons(CFilesWindow* w, const std::vector<std::string>& names)
{
    if (!w->UseSystemIcons || names.empty())
        return;
    std::vector<CIconData> add;
    for (size_t i = 0; i < names.size(); i++)
    {
        int len = (int)names[i].size();
        int size = len + 4;
        size -= (size & 0x3); // 4-byte alignment (the cache compares DWORDs)
        char* nameAndData = (char*)malloc(size);
        if (nameAndData == NULL)
            break;
        memcpy(nameAndData, names[i].c_str(), len);
        memset(nameAndData + len, 0, size - len);
        int index;
        if (w->IconCache->GetIndex(nameAndData, index, NULL, NULL))
        {
            free(nameAndData); // already there
            continue;
        }
        CIconData iconData;
        iconData.FSFileData = NULL;
        iconData.NameAndData = nameAndData;
        iconData.SetFlag(0); // not loaded yet
        iconData.SetIndex(w->IconCache->AllocIcon(NULL, NULL));
        if (iconData.GetIndex() == -1)
        {
            free(nameAndData);
            break;
        }
        add.push_back(iconData);
    }
    for (size_t i = 0; i < add.size(); i++)
    {
        w->IconCache->Add(add[i]);
        if (!w->IconCache->IsGood())
        {
            w->IconCache->ResetState();
            for (size_t k = i; k < add.size(); k++)
                free(add[k].NameAndData);
            break;
        }
    }
    if (w->IconCache->Count > 1)
        w->IconCache->SortArray(0, w->IconCache->Count - 1, NULL);
    // the reader has new work; a pending "reading finished" is removed by WakeupIconCacheThread
    // after the arrays are complete (review 7: PeekMessage here dispatched messages sent from other
    // threads - Find's Focus - while the arrays were half-built)
    w->IconCacheValid = FALSE;
}

static void TreeNoteListed(CPanelTreeState* st, const char* rel, int relLen, BOOL ok, int added, DWORD err)
{
    if (!ok && err == ERROR_CANCELLED)
        return; // the user stopped the read: the folder is not unreadable, its marks stay
    std::string key = TreeKey(rel, relLen);
    if (ok)
    {
        st->Unreadable.erase(key);
        st->UnreadableWhy.erase(key);
    }
    else
    {
        st->Unreadable.insert(key);
        st->UnreadableWhy[key] = err;
    }
    if (ok && added == 0)
        st->KnownEmpty.insert(key);
    else
        st->KnownEmpty.erase(key);
    if (ok || err != ERROR_CANCELLED)
    {
        st->ProbedEmpty.erase(key);  // review 27/29: listed (or failed: its mark shows) - an old "empty" answer is gone
        st->RecheckHeavy.erase(key); // review 45
        st->ProbeCapped.erase(key);  // review 47
        st->ProbeUnsure.erase(key);
    }
}

// a link folder whose target is one of its ancestors (or the root) would expand forever
static BOOL TreeIsCycle(CFilesWindow* w, const char* rel, int relLen)
{
    CSalMaxPathBuffer path, anc;
    if (path.Get() == NULL || anc.Get() == NULL)
    {
        TRACE_E(LOW_MEMORY);
        return TRUE; // cannot tell: not expanded, a cycle would not end
    }
    if (!TreeFullPath(w->GetPath(), rel, relLen, path, path.Size()))
        return FALSE;
    CSalFileIdentity target;
    if (!SalGetFileIdentity(path, FALSE, &target)) // through the link
        return FALSE;
    int p = relLen;
    while (TRUE)
    {
        p = SalTreeParentLen(rel, p);
        if (!TreeFullPath(w->GetPath(), rel, p, anc, anc.Size()))
            return FALSE;
        CSalFileIdentity id;
        if (SalGetFileIdentity(anc, FALSE, &id) && SalFileIdMatch(target, id) == simEqual)
            return TRUE;
        if (p == 0)
            return FALSE;
    }
}

// the maintainer's report (2026-12-06): every collapsed folder row is looked into (TreeFolderHasShownItem)
// - one with nothing the tree would show gets no expander from the start. New rows are looked into in
// slices of TREE_PROBE_SLICE_MS (the shown rows first; a slice continues by the timer IDT_TREEPROBE,
// below the user's input in the queue). An answer stays while the root and the rules of showing stay
// (review 29: a refresh does not look into every folder again): a folder answered "has items" keeps
// its chevron even when it is emptied later (the old rule - never a false "empty"); the folders
// answered "empty" are looked into again every TREE_PROBE_RECHECK_MS (IDT_TREEPROBE_EMPTY, in slices) -
// a file created in one brings its chevron back. Neither a watch of the root alone (measured: it does
// not report a file created in a subfolder) nor a folder's time in its parent's listing (updated lazily,
// measured) could tell. Only on a local volume (fixed, removable, RAM disk): a share or a CD answers
// late or hangs - there the chevron stays until the folder is opened (FR-007). A drive that answers
// slowly or with a device error is not looked into for 1, 2, 4 ... 16 minutes (ProbeOffMs; a full round
// of looks resets it), and every answer is dropped then.
// Not looked into: links (their target may be anywhere) and folders below a link the user expanded,
// folders unreadable, retried, leading to an ancestor, cloud placeholders whose content is not local
// (listing may download). Nothing is looked into during the snooper's suspend mode (a file operation
// works on the tree) or while a listing is read (a box of ReadDirectory runs a modal loop).
#define TREE_PROBE_SLICE_MS 50
#define TREE_PROBE_SLOW_MS 300
#define TREE_PROBE_RECHECK_MS 1000
#define TREE_PROBE_HEAVY_ENTRIES 64      // a folder "empty" with this many hidden items: rechecked every 5 s
#define TREE_PROBE_OFFSCREEN_ENTRIES 256 // a folder off the screen is read this far (review 45)
#define TREE_PROBE_RECHECK_SLOW_MS 5000  // after a slow look of a recheck (review 32)

// what decides whether an item is shown: answers looked up under other rules are dropped
static std::string TreeProbeRules(CFilesWindow* w)
{
    std::string r;
    r += Configuration.NotHiddenSystemFiles ? '1' : '0';
    r += w->FilterEnabled ? '1' : '0';
    if (w->FilterEnabled)
        r += w->Filter.GetMasksString();
    r += '\x1F';
    r += TreeMasksHide() ? '1' : '0';
    if (TreeMasksHide())
        r += Configuration.TreeExcludeMasks.GetMasksString();
    return r;
}

// drops every answer (the chevrons come back): the rules changed, or the answers cannot be renewed
static void TreeProbeDropAnswers(CFilesWindow* w, CPanelTreeState* st)
{
    st->Probed.clear();
    st->ProbeAllDone = FALSE;
    st->ProbeCursor = 0;
    // review 36: always - an answer erased by the look that turned looking off is not painted yet
    if (w->ListBox != NULL && w->IsTreeActive())
        InvalidateRect(w->ListBox->HWindow, NULL, FALSE);
    st->ProbedEmpty.clear();
    st->RecheckHeavy.clear();
    st->ProbeUnsure.clear();
    st->ProbeRetried.clear();
    st->ProbeCapped.clear();
    st->RecheckHeavyNext = -1; // review 43
    st->RecheckHeavyPending = FALSE;
}

// the answers belong to the rules of showing now (review 27: also when nothing is looked into)
void CFilesWindow::TreeProbeCheckRules()
{
    if (Tree == NULL)
        return;
    std::string rules = TreeProbeRules(this);
    if (rules != Tree->ProbeRules)
    {
        Tree->ProbeRules = rules; // hidden files shown, a filter or the masks changed
        TreeProbeDropAnswers(this, Tree);
    }
}

// no answer stays, no slice runs on (the user stopped a listing, looking in was turned off)
void CFilesWindow::TreeProbeStop()
{
    if (Tree == NULL)
        return;
    Tree->RecheckSlowRounds = 0; // review 35: no count carried over
    Tree->RecheckNext = -1;
    Tree->RecheckHeavyNext = -1; // review 42
    Tree->RecheckHeavyPending = FALSE;
    if (Tree->ProbePosted)
    {
        KillTimer(HWindow, IDT_TREEPROBE);
        Tree->ProbePosted = FALSE;
    }
    if (Tree->RecheckPosted)
    {
        KillTimer(HWindow, IDT_TREEPROBE_EMPTY);
        Tree->RecheckPosted = FALSE;
    }
    TreeProbeDropAnswers(this, Tree);
}

// review 28: a folder below a link the user expanded (FR-015) - its target may be a share: not looked into
static BOOL TreeBelowExplicitLink(CPanelTreeState* st, const char* name, int len)
{
    if (st->ExplicitLinks.empty())
        return FALSE;
    int pl = SalTreeParentLen(name, len);
    while (pl > 0)
    {
        if (st->ExplicitLinks.find(TreeKey(name, pl)) != st->ExplicitLinks.end())
            return TRUE;
        pl = SalTreeParentLen(name, pl);
    }
    return FALSE;
}

// a device error of the drive (not of one folder): looking in is turned off for the root
static BOOL TreeProbeDeviceError(DWORD err)
{
    switch (err)
    {
    case ERROR_NOT_READY:
    case ERROR_DEVICE_NOT_CONNECTED:
    case ERROR_IO_DEVICE:
    case ERROR_CRC:
    case ERROR_SEM_TIMEOUT:
    case ERROR_GEN_FAILURE:
    case ERROR_DEV_NOT_EXIST:
    case ERROR_NO_MEDIA_IN_DRIVE:
    case ERROR_MEDIA_CHANGED:
    case ERROR_UNRECOGNIZED_VOLUME:
    case ERROR_FILE_CORRUPT:
    case ERROR_DISK_CORRUPT:
        return TRUE;
    }
    return FALSE;
}

// whether the folders of this tree may be looked into now; FALSE with '*later' = not now, try again
// soon (a file operation, a listing being read, a reveal opening levels)
BOOL CFilesWindow::TreeProbeAllowed(BOOL* later, BOOL inListing)
{
    *later = FALSE;
    if (Tree == NULL && IsTreeActive() && Is(ptDisk))
        TreeStateOf(this); // review 31: the first Alt+1 of the panel looks in before its first paint
    if (Tree == NULL)
        return FALSE;
    if (!IsTreeActive() || !Is(ptDisk))
    {
        if (!Tree->ProbedEmpty.empty())
            TreeProbeStop(); // review 30: no "empty" answer stays that nothing renews
        return FALSE;
    }
    CPanelTreeState* st = Tree;
    TreeProbeCheckRules();
    // review 30: a slow moment (a disk spinning up after sleep) turns looking off for a minute only
    if (st->ProbeOff)
    {
        DWORD offFor = GetTickCount() - st->ProbeOffAt; // review 32: read once (no wrap below)
        if (offFor >= st->ProbeOffMs)
        {
            st->ProbeOff = FALSE;
            st->ProbeSlow = 0;
        }
        else
        {
            // review 31: looking in comes back after the minute even when no listing comes
            TreeProbeRecheckLater(st->ProbeOffMs - offFor + 100);
            return FALSE;
        }
    }
    if (st->ProbeStopped)
        return FALSE;
    // review 30: the call at the end of the listing itself (arrays complete, no box open) is not held;
    // review 31: the depth is this panel's (a box of the other panel's listing does not hold this one)
    if (st->ProbeDefer > 0 || SnooperSuspended > 0 || TreeListingDepth > (inListing ? 1 : 0))
    {
        *later = TRUE; // review 29: never inside a file operation or a listing
        return FALSE;
    }
    // the drive's kind once per listing (review 27: MyGetDriveType follows reparse points)
    if (st->ProbeDrvRoot != GetPath())
    {
        st->ProbeDrvRoot = GetPath();
        st->ProbeDrvType = GetDriveTypeNotAsking(GetPath());
    }
    if (st->ProbeDrvType != DRIVE_FIXED && st->ProbeDrvType != DRIVE_REMOVABLE && st->ProbeDrvType != DRIVE_RAMDISK)
    {
        if (!st->Probed.empty() || !st->ProbedEmpty.empty())
            TreeProbeStop(); // review 29: the same root became a share (a letter mapped again)
        return FALSE;
    }
    return TRUE;
}

// the rows a screen of the panel shows (at least 200; a tall panel shows more - review 32)
static int TreeProbeScreenRows(CFilesWindow* w)
{
    int rows = w->ListBox != NULL ? w->ListBox->GetEntireItemsInColumn() + 2 : 0;
    return max(200, rows);
}

// looking in is turned off: a drive slow again after its time off stays off longer each time (review 34:
// a dying stick does not freeze the panel once a minute); a full round of fast looks resets it
static void TreeProbeGoOff(CPanelTreeState* st)
{
    st->ProbeOff = TRUE;
    st->ProbeOffAt = GetTickCount();
    st->ProbeSlow = 0;
    st->ProbeOffCount++;
    st->ProbeLooksSinceOff = 0;
    st->ProbeSlowSinceOff = 0;
    st->ProbeOffMs = 60000u << min(st->ProbeOffCount - 1, 4);
}

// looks into one collapsed folder row and keeps the answer; FALSE = looking in was turned off
static BOOL TreeProbeLook(CFilesWindow* w, CPanelTreeState* st, CFileData* d, const std::string& key, BOOL* changed,
                          BOOL recheck = FALSE, BOOL offScreen = FALSE)
{
    st->Probed.insert(key);
    int has = -1;
    if (!TreeIsLinkFolder(w, d) && st->Cycles.find(key) == st->Cycles.end() &&
        st->Unreadable.find(key) == st->Unreadable.end() && st->Retry.find(key) == st->Retry.end() &&
        (d->Attr & (FILE_ATTRIBUTE_OFFLINE | FILE_ATTRIBUTE_RECALL_ON_OPEN | FILE_ATTRIBUTE_RECALL_ON_DATA_ACCESS)) == 0 &&
        !TreeBelowExplicitLink(st, d->Name, d->NameLen))
    {
        DWORD err = NO_ERROR;
        DWORD firstMs = 0;
        int entries = 0;
        DWORD lookStart = GetTickCount();
        // review 45: a folder off the screen is read up to TREE_PROBE_OFFSCREEN_ENTRIES (thousands of heavy
        // folders on a cold disk do not keep the panel busy for minutes); more = looked at whole on the screen
        int cap = offScreen ? TREE_PROBE_OFFSCREEN_ENTRIES : TREE_PROBE_MAX_ENTRIES;
        has = TreeFolderHasShownItem(w, d->Name, d->NameLen, &err, &firstMs, &entries, cap);
        if (offScreen && has < 0 && err == NO_ERROR && entries >= cap)
            st->ProbeCapped.insert(key);
        else
            st->ProbeCapped.erase(key); // review 47: a final answer (or a whole read)
        DWORD readMs = GetTickCount() - lookStart;
        // review 44: a folder "empty" only after reading a slice's length of items the tree hides cannot
        // be told cheaply - answered "cannot tell" (it keeps its chevron, the old rule) and not looked at
        // again; the other folders are not paced or turned off because of it
        // review 45: in a recheck against half a slice (pass B's share); a passing slowness (a cold cache)
        // is not for ever - looked at again at the next listing (ProbeUnsure)
        if (has == 0 && entries >= TREE_PROBE_HEAVY_ENTRIES && readMs >= TREE_PROBE_SLICE_MS / 2)
        {
            has = -1;
            st->ProbeUnsure.insert(key);
            st->ProbeUnsureAt = GetTickCount();
        }
        // review 43: another look again that reads for a slice's length sets the pace like a slow first
        // answer (two such rounds - every 5 s, three - looking goes off); review 44: it also keeps the
        // time off from resetting (the escalation)
        else if (readMs >= TREE_PROBE_SLICE_MS)
        {
            if (recheck)
                st->RecheckBackoff = TRUE;
            st->ProbeSlowSinceOff++;
        }
        // review 39: a folder "empty" for the tree but full of items it hides (a filter over a photo
        // archive) costs a whole read - looked at again every 5 s only (pass B)
        if (has == 0 && entries >= TREE_PROBE_HEAVY_ENTRIES)
            st->RecheckHeavy.insert(key);
        else
            st->RecheckHeavy.erase(key);
        if (recheck && firstMs >= TREE_PROBE_SLICE_MS && firstMs < TREE_PROBE_SLOW_MS && !(has < 0 && TreeProbeDeviceError(err)))
        {
            // review 32: a folder looked at again answers slowly (a loaded machine, a slow drive): the
            // answer stays, the round ends and the next one comes later (TREE_PROBE_RECHECK_SLOW_MS) -
            // never every chevron back for a minute because of one hiccup
            st->RecheckBackoff = TRUE;
            if (has != 0 && st->ProbedEmpty.erase(key) > 0)
                *changed = TRUE; // review 33: a slow answer is still an answer
            return FALSE;
        }
        // review 28/38: a slow drive is one slow answer of 300 ms, or three of a slice's length within
        // 10 s of each other, across listings (a virtual drive reported as fixed); a device error - off for a while
        st->ProbeLooksSinceOff++;
        if (firstMs >= TREE_PROBE_SLICE_MS)
        {
            DWORD now = GetTickCount();
            if (now - st->ProbeSlowAt > 10000)
                st->ProbeSlow = 0; // review 37: three slow looks in one burst, not over hours
            st->ProbeSlow++;
            st->ProbeSlowAt = now;
            st->ProbeSlowSinceOff++;
        }
        if (firstMs >= TREE_PROBE_SLOW_MS || st->ProbeSlow >= 3 || has < 0 && TreeProbeDeviceError(err))
        {
            TreeProbeGoOff(st);
            return FALSE;
        }
    }
    if (has == 0)
    {
        if (st->ProbedEmpty.insert(key).second)
            *changed = TRUE;
    }
    else if (st->ProbedEmpty.erase(key) > 0)
        *changed = TRUE;
    return TRUE;
}

// the rows not looked into yet (new rows: a listing, an expansion, another root)
void CFilesWindow::TreeProbeFolders(BOOL shownFirst, BOOL inListing, int focusItem)
{
    BOOL later;
    if (!TreeProbeAllowed(&later, inListing))
    {
        if (later)
            TreeProbeLater(SnooperSuspended > 0 ? 500 : 100); // review 39: a file operation may last
        return;
    }
    CPanelTreeState* st = Tree;
    // rule 244: during a quick search Dirs is the filtered view - every folder of the full listing is
    // looked into (read only), so none keeps an old answer when the search ends
    CFilesArray* all = QFActive && QFFullDirs != NULL ? QFFullDirs : Dirs;
    DWORD start = GetTickCount();
    BOOL changed = FALSE;
    BOOL more = FALSE;
    int looked = 0;
    int total = Dirs->Count + Files->Count;
    int screen = TreeProbeScreenRows(this);
    int top = ListBox != NULL ? ListBox->GetTopIndex() : 0;
    if (top < 0 || top >= total)
        top = 0; // review 32: another view's top (Icons: a pixel offset)
    // review 32: the screen may be scrolled to the focus by the paint that follows - the page around
    // the focused row is looked into too
    if (focusItem < 0)
        focusItem = FocusedIndex; // review 33: a relayout passes the focus its paint will show
    // review 34: not for a listing (no pass -1; the row map would be built only to be thrown away)
    int focusRow = shownFirst && focusItem >= 0 && focusItem < total ? TreeRowOfItem(focusItem) : -1;
    // the rows from the top one (a screen) and around the focus, then every folder from where the last
    // slice stopped
    for (int pass = shownFirst ? -1 : 1; pass < 2 && !more && !st->ProbeOff; pass++)
    {
        if (pass == -1 && focusRow < 0 || pass == 1 && st->ProbeAllDone)
            continue; // review 33: otherwise always - the top may be another view's (a pixel offset that
                      // passed the clamp); rows looked at already are skipped
        CFilesArray* arr = pass <= 0 ? Dirs : all;
        int from0 = pass == -1 ? max(0, focusRow - screen) : top;
        int n = pass == -1 ? min(total, focusRow + screen) - from0 : pass == 0 ? min(total, top + screen) - top
                                                                               : arr->Count;
        int first = pass <= 0 ? from0 : (arr->Count > 0 ? st->ProbeCursor % arr->Count : 0);
        for (int step = 0; step < n; step++)
        {
            int k = pass <= 0 ? first + step : (first + step) % arr->Count;
            int item = pass <= 0 ? TreeItemOfRow(k) : k;
            if (item < 0 || item >= arr->Count)
                continue;
            CFileData* d = &arr->At(item);
            if (TreeIsUpDir(d) || TreeIsExpanded(d))
                continue;
            std::string key = TreeKey(d->Name, d->NameLen);
            // review 45: a folder capped off the screen is looked at whole once it is shown
            if (st->Probed.find(key) != st->Probed.end() &&
                !(pass <= 0 && st->ProbeCapped.find(key) != st->ProbeCapped.end()))
                continue;
            if (looked > 0 && GetTickCount() - start >= TREE_PROBE_SLICE_MS) // review 36: progress in every slice
            {
                more = TRUE; // the next slice goes on (the timer)
                if (pass == 1)
                    st->ProbeCursor = k;
                break;
            }
            looked++;
            if (pass <= 0)
                st->ProbeCapped.erase(key); // review 46: only when it is really looked at
            if (!TreeProbeLook(this, st, d, key, &changed, FALSE, pass == 1))
                break;
        }
    }
    if (!more && !st->ProbeOff)
    {
        st->ProbeAllDone = TRUE; // review 34: until rows are added or an answer is forgotten
        // review 37: and only after fast looks were made since looking came back (a listing that finds
        // everything looked into is no proof the drive recovered)
        if (st->ProbeSlowSinceOff == 0 && st->ProbeLooksSinceOff > 0 && st->RecheckSlowRounds == 0)
        {
            st->ProbeOffCount = 0; // a full round of fast looks (review 36: not one with slow looks)
            st->ProbeOffMs = 60000;
        }
    }
    if (st->ProbeOff)
    {
        TreeProbeStop();                             // review 27: no answer stays that could not be renewed (the old rule)
        TreeProbeRecheckLater(st->ProbeOffMs + 100); // review 30: looking in comes back after the minute
        return;
    }
    if (changed && ListBox != NULL)
        InvalidateRect(ListBox->HWindow, NULL, FALSE); // the expanders
    if (more)
        TreeProbeLater(10);
    else if (!shownFirst && !st->ProbeCapped.empty() && !st->ProbeOff)
        TreeProbeLater(10);                                                               // review 45: a listing's pass capped folders that may be on the screen -
                                                                                          // the next slice (after the sort and the paint) looks at those whole
    if (!st->ProbedEmpty.empty() || !st->ProbeCapped.empty() || !st->ProbeUnsure.empty()) // reviews 46/47
        TreeProbeRecheckLater(TREE_PROBE_RECHECK_MS);
}

// the folders answered "empty" are looked into again - review 30: only the rows on the screen (about a
// page from the top row; a row scrolled into view is looked at by the next round), not while the main
// window is minimised; after looking in was off for a minute, the rows are looked into again
void CFilesWindow::TreeProbeRecheck()
{
    KillTimer(HWindow, IDT_TREEPROBE_EMPTY);
    if (Tree == NULL)
        return;
    Tree->RecheckPosted = FALSE;
    BOOL later;
    if (!TreeProbeAllowed(&later, FALSE))
    {
        if (later)
            TreeProbeRecheckLater(500);
        return;
    }
    CPanelTreeState* st = Tree;
    if (st->Probed.empty())
    {
        TreeProbeFolders(TRUE, FALSE); // back after a minute off (or every answer dropped); it arms
        return;                        // the slices and the recheck (review 33: no second look now)
    }
    if (st->ProbedEmpty.empty() && st->ProbeCapped.empty() && st->ProbeUnsure.empty())
        return;
    if (MainWindow != NULL && MainWindow->HWindow != NULL && IsIconic(MainWindow->HWindow))
    {
        TreeProbeRecheckLater(TREE_PROBE_RECHECK_MS); // nothing to see: nothing looked into
        return;
    }
    DWORD start = GetTickCount();
    BOOL changed = FALSE;
    st->RecheckBackoff = FALSE;
    int total = Dirs->Count + Files->Count;
    int top = ListBox != NULL ? ListBox->GetTopIndex() : 0;
    int end = min(total, top + TreeProbeScreenRows(this));
    // review 33: a round starts where the last one stopped (a slow row or the slice's end), so a slow
    // row at the top never keeps the rows below it from being looked at again
    // review 43: both passes go over the rows really on the screen (a row scrolled into view is looked
    // at by the next round), not the 200 rows a first look covers
    int span = ListBox != NULL ? min(end - top, ListBox->GetEntireItemsInColumn() + 2) : end - top;
    end = top + span;
    // review 47: a folder "cannot tell" for one slow read (a cold cache) on the screen is looked at once
    // more 5 s later (a slice's pass 0 takes a folder not in Probed); slow again - final until a listing
    if (!st->ProbeUnsure.empty() && !st->ProbeOff && GetTickCount() - st->ProbeUnsureAt >= TREE_PROBE_RECHECK_SLOW_MS)
    {
        BOOL any = FALSE;
        for (int r = top; r < end; r++)
        {
            int item = TreeItemOfRow(r);
            if (item < 0 || item >= Dirs->Count)
                continue;
            CFileData* d = &Dirs->At(item);
            if (TreeIsUpDir(d) || TreeIsExpanded(d))
                continue;
            std::string key = TreeKey(d->Name, d->NameLen);
            if (st->ProbeUnsure.find(key) != st->ProbeUnsure.end() && st->ProbeRetried.insert(key).second)
            {
                st->ProbeUnsure.erase(key);
                st->Probed.erase(key);
                st->ProbeAllDone = FALSE;
                any = TRUE;
            }
        }
        if (any)
            TreeProbeLater(10);
    }
    // review 46: a folder read only in part off the screen (ProbeCapped) that is now on the screen -
    // a slice looks at it whole (its passes -1/0 take capped folders)
    if (!st->ProbeCapped.empty() && !st->ProbePosted && !st->ProbeOff)
    {
        for (int r = top; r < end; r++)
        {
            int item = TreeItemOfRow(r);
            if (item < 0 || item >= Dirs->Count)
                continue;
            CFileData* d = &Dirs->At(item);
            if (TreeIsUpDir(d) || TreeIsExpanded(d))
                continue;
            if (st->ProbeCapped.find(TreeKey(d->Name, d->NameLen)) != st->ProbeCapped.end())
            {
                TreeProbeLater(10);
                break;
            }
        }
    }
    // review 42: a heavy pass due takes half the slice, the cheap rows the other half
    BOOL heavyDue = !st->RecheckHeavy.empty() &&
                    (st->RecheckHeavyPending || GetTickCount() - st->RecheckHeavyAt >= TREE_PROBE_RECHECK_SLOW_MS);
    DWORD budgetA = heavyDue ? TREE_PROBE_SLICE_MS / 2 : TREE_PROBE_SLICE_MS;
    // pass A - the folders "empty" that are cheap to read, from where the last round stopped; at least
    // one look (review 41: a row map rebuilt first may take the time)
    int looked = 0;
    int off = st->RecheckNext > top && st->RecheckNext < end ? st->RecheckNext - top : 0;
    st->RecheckNext = -1;
    BOOL slowCut = FALSE;
    for (int s = 0; s < span; s++)
    {
        int r = top + (off + s) % span;
        int item = TreeItemOfRow(r);
        if (item < 0 || item >= Dirs->Count)
            continue;
        CFileData* d = &Dirs->At(item);
        if (TreeIsUpDir(d))
            continue;
        std::string key = TreeKey(d->Name, d->NameLen);
        if (st->ProbedEmpty.find(key) == st->ProbedEmpty.end() || TreeIsExpanded(d) ||
            st->RecheckHeavy.find(key) != st->RecheckHeavy.end())
            continue;
        if (looked > 0 && GetTickCount() - start >= budgetA)
        {
            st->RecheckNext = r; // the rest in the next round
            break;
        }
        looked++;
        if (!TreeProbeLook(this, st, d, key, &changed, TRUE))
        {
            st->RecheckNext = r + 1; // a slow row goes last next time
            slowCut = TRUE;
            break;
        }
    }
    // pass B (reviews 39-42) - the folders "empty" but full of items the tree hides, only the rows
    // really on the screen, from their own cursor forwards (never wrapping: a pass gets through at the
    // last visible row), at least one look; a pass that gets through sets the next one 5 s later. Not
    // after a slow look (the drive's pace rules) - a pass A cut by the clock does not hold it back.
    if (heavyDue && !slowCut && !st->ProbeOff)
    {
        DWORD startB = GetTickCount();
        DWORD budgetB = TREE_PROBE_SLICE_MS - min((DWORD)TREE_PROBE_SLICE_MS, startB - start);
        int vis = span;
        // review 43: a pass whose last look was the last row (slow) gets through (from == vis)
        int from = st->RecheckHeavyNext > top && st->RecheckHeavyNext <= top + vis ? st->RecheckHeavyNext - top : 0;
        st->RecheckHeavyNext = -1;
        int hlooked = 0;
        BOOL hcut = FALSE;
        for (int s = from; s < vis; s++)
        {
            int r = top + s;
            int item = TreeItemOfRow(r);
            if (item < 0 || item >= Dirs->Count)
                continue;
            CFileData* d = &Dirs->At(item);
            if (TreeIsUpDir(d))
                continue;
            std::string key = TreeKey(d->Name, d->NameLen);
            if (st->RecheckHeavy.find(key) == st->RecheckHeavy.end() ||
                st->ProbedEmpty.find(key) == st->ProbedEmpty.end() || TreeIsExpanded(d))
                continue;
            if (hlooked > 0 && GetTickCount() - startB >= budgetB)
            {
                st->RecheckHeavyNext = r;
                hcut = TRUE;
                break;
            }
            hlooked++;
            if (!TreeProbeLook(this, st, d, key, &changed, TRUE))
            {
                st->RecheckHeavyNext = r + 1;
                hcut = TRUE;
                break;
            }
        }
        st->RecheckHeavyPending = hcut;
        if (!hcut)
            st->RecheckHeavyAt = GetTickCount(); // the next heavy pass 5 s after this one got through
    }
    // review 34: one slow round keeps the second's pace (the slice cuts it); two in a row back off;
    // review 35: three in a row (about 6 s) are a slow drive - looking goes off, the chevrons come back
    st->RecheckSlowRounds = st->RecheckBackoff ? st->RecheckSlowRounds + 1 : 0;
    if (st->RecheckSlowRounds >= 3 && !st->ProbeOff)
        TreeProbeGoOff(st);
    if (st->ProbeOff)
    {
        TreeProbeStop();
        TreeProbeRecheckLater(st->ProbeOffMs + 100);
        return;
    }
    if (changed && ListBox != NULL)
        InvalidateRect(ListBox->HWindow, NULL, FALSE);                                    // the expanders
    if (!st->ProbedEmpty.empty() || !st->ProbeCapped.empty() || !st->ProbeUnsure.empty()) // reviews 46/47
        TreeProbeRecheckLater(st->RecheckSlowRounds >= 2 ? TREE_PROBE_RECHECK_SLOW_MS : TREE_PROBE_RECHECK_MS);
}

// review 30: the answers of folders that are no longer rows of the listing are forgotten (a folder
// deleted and created again empty under the same name is looked into anew)
static void TreeProbePrune(CFilesWindow* w, CPanelTreeState* st)
{
    if (st->Probed.empty() && st->ProbedEmpty.empty() && st->ProbeCapped.empty() && st->ProbeUnsure.empty())
        return;
    std::unordered_set<std::string> rows;
    rows.reserve(w->Dirs->Count);
    for (int i = 0; i < w->Dirs->Count; i++)
        rows.insert(TreeKey(w->Dirs->At(i).Name, w->Dirs->At(i).NameLen));
    for (auto it = st->Probed.begin(); it != st->Probed.end();)
    {
        if (rows.find(*it) == rows.end())
            it = st->Probed.erase(it);
        else
            ++it;
    }
    for (auto it = st->ProbedEmpty.begin(); it != st->ProbedEmpty.end();)
    {
        if (rows.find(*it) == rows.end())
            it = st->ProbedEmpty.erase(it);
        else
            ++it;
    }
    for (auto it = st->RecheckHeavy.begin(); it != st->RecheckHeavy.end();) // review 40
    {
        if (rows.find(*it) == rows.end())
            it = st->RecheckHeavy.erase(it);
        else
            ++it;
    }
    for (auto it = st->ProbeCapped.begin(); it != st->ProbeCapped.end();) // review 46
    {
        if (rows.find(*it) == rows.end())
            it = st->ProbeCapped.erase(it);
        else
            ++it;
    }
    for (auto it = st->ProbeUnsure.begin(); it != st->ProbeUnsure.end();)
    {
        if (rows.find(*it) == rows.end())
            it = st->ProbeUnsure.erase(it);
        else
            ++it;
    }
}

// the next slice of TreeProbeFolders, after the user's input waiting in the queue
void CFilesWindow::TreeProbeLater(UINT ms)
{
    if (Tree != NULL && !Tree->ProbePosted)
        Tree->ProbePosted = SetTimer(HWindow, IDT_TREEPROBE, ms, NULL) != 0;
}

// the next look at the folders answered "empty"
void CFilesWindow::TreeProbeRecheckLater(UINT ms)
{
    if (Tree == NULL)
        return;
    if (ms > 20 * 60000)
        ms = 20 * 60000; // review 32: never a timer of weeks
    DWORD due = GetTickCount() + ms;
    if (Tree->RecheckPosted && (int)(due - Tree->RecheckDue) >= 0)
        return;             // one as soon or sooner is pending
    Tree->RecheckDue = due; // review 31: a sooner one replaces a later (the minute after a ProbeOff)
    Tree->RecheckPosted = SetTimer(HWindow, IDT_TREEPROBE_EMPTY, ms, NULL) != 0;
}

void CFilesWindow::TreeProbeContinue()
{
    KillTimer(HWindow, IDT_TREEPROBE);
    if (Tree != NULL)
        Tree->ProbePosted = FALSE;
    TreeProbeFolders(TRUE, FALSE);
}

void CFilesWindow::TreeReadExpanded(BOOL givenUp)
{
    if (!IsTreeActive())
        return;
    BOOL userStopped = FALSE;
    CPanelTreeState* st = TreeStateOf(this);
    // the marks of this root stay (a refresh re-reads only the expanded folders, which renew theirs);
    // a mark is dropped by the user's next attempt on the folder or by another root. "Known empty" is
    // known only while expanded: every expanded folder read below renews it, a vanished or collapsed
    // one must not keep it (it would hide the chevron after the folder gains content)
    st->KnownEmpty.clear();
    TreeProbeCheckRules(); // review 27: an answer of other rules never outlives this listing
    // review 29: the answers stay (a refresh does not look into every folder again); the "empty"
    // ones are looked into again soon - a change below the root comes as this refresh
    if (!st->ProbedEmpty.empty())
        TreeProbeRecheckLater(50);
    st->ProbeStopped = FALSE; // review 28: a new listing (set again below if the user stops it)
    st->ProbeAllDone = FALSE; // review 34: a listing brings new rows (review 38: ProbeSlow kept - its 10 s window counts)
    for (const std::string& k : st->ProbeUnsure)
        st->Probed.erase(k); // review 45: a folder not told because of a slow read is looked at again
    st->ProbeUnsure.clear();
    st->ProbeRetried.clear();
    st->ProbeDrvRoot.clear(); // review 28: the drive's kind again (a USB stick replaced by a mapping)
    if (st->ProbeOff && GetTickCount() - st->ProbeOffAt >= st->ProbeOffMs)
        st->ProbeOff = FALSE; // review 28: a slow moment (a disk spinning up) does not last the session
    // the link kinds are read again with the listing (review 8: a cloud folder replaced by a junction)
    st->LinkKinds.clear();
    for (auto r = st->Retry.begin(); r != st->Retry.end(); ++r)
        st->Expanded.emplace(r->first, r->second); // review 13: read again
    st->Retry.clear();
    if (givenUp) // feature 559: the server does not answer, the next refresh reads them
        st->Retry.swap(st->Expanded);
    if (st->Expanded.empty())
    {
        TreeProbePrune(this, st);      // review 30: answers of rows gone
        TreeProbeFolders(FALSE, TRUE); // review 26: also with nothing expanded (Alt+1 on a folder)
        return;
    }
    // breadth-first: parents before children (a folder is read only when its row was listed)
    std::vector<std::pair<int, std::string>> todo;
    for (auto it = st->Expanded.begin(); it != st->Expanded.end(); ++it)
        todo.push_back(std::make_pair(SalTreeDepth(it->second.c_str(), (int)it->second.size()), it->first));
    std::sort(todo.begin(), todo.end());
    // key -> item index of a listed folder; a remembered spelling another case of a listed one (a
    // folder renamed in case, a path typed so) is found by the file system's rule when that folds to
    // one listed folder only (review 7: twins D and d of a case-sensitive folder keep their own state)
    std::unordered_map<std::string, int> listedDirs;
    std::unordered_map<std::string, int> foldedDirs; // folded key -> index; -1 = twins
    auto addListed = [&](int i)
    {
        CFileData* d = &Dirs->At(i);
        listedDirs[TreeKey(d->Name, d->NameLen)] = i;
        auto r = foldedDirs.emplace(TreeFoldKey(d->Name, d->NameLen), i);
        if (!r.second && r.first->second != i)
            r.first->second = -1;
    };
    for (int i = 0; i < Dirs->Count; i++)
    {
        if (!TreeIsUpDir(&Dirs->At(i)))
            addListed(i);
    }
    CIconSizeEnum iconSize = GetIconSizeForCurrentViewMode();
    std::vector<std::string> iconNames;
    CTreeReadWait wait(GetPath(), "", 0, FALSE, !st->ExplicitLinks.empty());
    std::unordered_set<std::string> done; // folders read in this pass (an alias spelling is not read twice)
    for (size_t t = 0; t < todo.size(); t++)
    {
        std::string key = todo[t].second;
        auto ei = st->Expanded.find(key);
        if (ei == st->Expanded.end())
            continue;
        int idx = -1;
        auto li = listedDirs.find(key);
        if (li != listedDirs.end())
            idx = li->second;
        else
        {
            auto fi = foldedDirs.find(TreeFoldKey(key.c_str(), (int)key.size()));
            if (fi != foldedDirs.end())
                idx = fi->second;
        }
        if (idx < 0)
        {
            st->Expanded.erase(ei); // vanished, or its parent is no longer expanded
            continue;
        }
        CFileData* d = &Dirs->At(idx);
        std::string rel(d->Name, d->NameLen); // the listing's spelling (the stored one may differ in case)
        if (rel != key)
        {
            // re-keyed to the listing's spelling (once: a twin already expanded keeps its own)
            BOOL explicitLink = st->ExplicitLinks.erase(key) > 0;
            if (explicitLink)
                st->ExplicitLinks.insert(rel); // the user's own expansion goes with it (review 8)
            st->Expanded.erase(ei);
            if (st->Expanded.find(rel) != st->Expanded.end() || done.find(rel) != done.end())
                continue; // the listing's spelling is (or was, in this pass) handled itself
            ei = st->Expanded.emplace(rel, rel).first;
            key = rel;
        }
        if (TreeIsLinkFolder(this, d) && st->ExplicitLinks.find(key) == st->ExplicitLinks.end())
        {
            st->Expanded.erase(ei); // FR-015: a link is followed only on the user's own action
            continue;
        }
        ei->second = rel;
        int dirsBefore = Dirs->Count;
        int added;
        DWORD err;
        done.insert(rel);
        BOOL ok = TreeReadFolderItems(this, rel.c_str(), (int)rel.size(), iconSize, &iconNames, &added, &err);
        TreeNoteListed(st, rel.c_str(), (int)rel.size(), ok, added, err);
        if (!ok)
        {
            // review 14: an Esc pressed while the read hung (a dead share) is seen only when it is
            // polled - polled here, so the user's stop drops the folder (else every refresh hangs again);
            // a folder too deep below the root never becomes readable: dropped too
            if (!CTreeReadWait::Cancelled() && err != ERROR_FILENAME_EXCED_RANGE)
            {
                // review 13: not read now (not the user's stop) - kept with what is expanded below it
                std::vector<std::string> moved; // (review 17: only these leave the expansion)
                for (auto e = st->Expanded.begin(); e != st->Expanded.end(); ++e)
                {
                    if (e->first == key || SalTreeIsUnder(e->first.c_str(), (int)e->first.size(), key.c_str(), (int)key.size()))
                    {
                        st->Retry.emplace(e->first, e->second);
                        moved.push_back(e->first);
                    }
                }
                for (const std::string& m : moved)
                    st->Expanded.erase(m);
            }
            else
                st->Expanded.erase(key);
        }
        for (int i = dirsBefore; i < Dirs->Count; i++)
            addListed(i);
        // review 7: Esc counts only from the start of this read (the wait window it shows after a
        // second says Esc stops it) - an Esc used before for something else (a quick search) does not
        if (CTreeReadWait::Cancelled())
        {
            PostMessage(HWindow, WM_USER_TREE_DROPKEYS, 0, 0); // the Esc that stopped it does nothing else
            // the user's own stop: the rest stays collapsed (a folder stopped inside was dropped above -
            // nothing of it is shown)
            userStopped = TRUE;
            for (size_t k = t + 1; k < todo.size(); k++)
                st->Expanded.erase(todo[k].second);
            break;
        }
    }
    if (UseSystemIcons)
    {
        // ReadDirectory sorts the cache and wakes the reader after the listing; only the new entries
        for (size_t i = 0; i < iconNames.size(); i++)
        {
            int len = (int)iconNames[i].size();
            int size = len + 4;
            size -= (size & 0x3);
            CIconData iconData;
            iconData.FSFileData = NULL;
            iconData.NameAndData = (char*)malloc(size);
            if (iconData.NameAndData == NULL)
                break;
            memcpy(iconData.NameAndData, iconNames[i].c_str(), len);
            memset(iconData.NameAndData + len, 0, size - len);
            iconData.SetFlag(0);
            iconData.SetIndex(IconCache->AllocIcon(NULL, NULL));
            if (iconData.GetIndex() == -1)
            {
                free(iconData.NameAndData);
                break;
            }
            IconCache->Add(iconData);
            if (!IconCache->IsGood())
            {
                free(iconData.NameAndData);
                IconCache->ResetState();
                break;
            }
        }
    }
    TreeInvalidateRows();
    // the collapsed folders are looked into before the listing is first shown (no chevron flashes on an
    // empty one); the display order is not built yet: in the array's order, the rest in later slices.
    // Review 26: not after the user's Esc stopped the reads (the drive may be what is slow)
    if (!userStopped)
    {
        TreeProbePrune(this, st);      // review 30: answers of rows gone
        TreeProbeFolders(FALSE, TRUE); // review 30: not held by the listing's own depth (no chevron flash)
    }
    else
    {
        st->ProbeStopped = TRUE; // review 28: no later expansion looks into the drive the user stopped
        TreeProbeStop();         // review 27: no old answer stays, no slice of the old listing runs on
    }
}

//*****************************************************************************
//
// expanding and collapsing
//

// the focused item's relative name (to find it again after the arrays changed)
static std::string TreeFocusName(CFilesWindow* w)
{
    CFileData* f = w->TreeItemAt(w->FocusedIndex);
    return f != NULL ? std::string(f->Name, f->NameLen) : std::string();
}

static int TreeFindItem(CFilesWindow* w, const std::string& name)
{
    if (name.empty())
        return -1;
    int total = w->Dirs->Count + w->Files->Count;
    for (int i = 0; i < total; i++)
    {
        CFileData* f = w->TreeItemAt(i);
        if (f->NameLen == (int)name.size() && memcmp(f->Name, name.c_str(), f->NameLen) == 0)
            return i;
    }
    return -1;
}

// the arrays changed: rows again, the focus on 'focusName' (or 'fallback'), the top row kept
static void TreeRelayout(CFilesWindow* w, const std::string& focusName, int fallback, BOOL ensureVisible)
{
    w->TreeInvalidateRows();
    w->VisibleItemsArray.InvalidateArr();
    w->VisibleItemsArraySurround.InvalidateArr();
    int focus = TreeFindItem(w, focusName);
    if (focus < 0)
        focus = fallback;
    int total = w->Dirs->Count + w->Files->Count;
    if (focus >= total)
        focus = total - 1;
    if (focus < 0)
        focus = 0;
    // review 31: the folders newly shown (an expansion) or collapsed again are looked into before the
    // paint (RefreshListBox paints at once - no chevron flashes on an empty one)
    TreeStateOf(w)->ProbeAllDone = FALSE; // review 34: an expansion added rows
    w->TreeProbeFolders(TRUE, FALSE, focus);
    w->RefreshListBox(-1, w->ListBox->GetTopIndex(), focus, ensureVisible, FALSE);
}

BOOL CFilesWindow::TreeExpand(int item, BOOL explicitUser, BOOL focusIt, BOOL byReveal)
{
    CALL_STACK_MESSAGE3("CFilesWindow::TreeExpand(%d, %d)", item, explicitUser);
    if (!IsTreeActive() || item < 0 || item >= Dirs->Count)
        return FALSE;
    CFileData* f = &Dirs->At(item);
    if (TreeIsUpDir(f))
        return FALSE;
    if (TreeIsExpanded(f))
        return TRUE;
    BOOL isLink = TreeIsLinkFolder(this, f);
    if (isLink && !explicitUser)
        return FALSE; // FR-015
    std::string rel(f->Name, f->NameLen);
    std::string key = TreeKey(f->Name, f->NameLen);
    // 'f' is not used below: ending a quick search replaces the arrays
    CPanelTreeState* st = TreeStateOf(this);
    // review 17/18: the cycle check opens the link's target (a dead share: the network's time-out) -
    // one wait window spans it and the read, so an Esc during the check stops the expansion (a second
    // window started afresh and lost it: the user waited twice)
    CTreeReadWait* linkWait = NULL;
    if (isLink)
    {
        linkWait = new CTreeReadWait(GetPath(), rel.c_str(), (int)rel.size(), TRUE, TRUE);
        BOOL cycle = TreeIsCycle(this, rel.c_str(), (int)rel.size());
        if (cycle || CTreeReadWait::Cancelled())
        {
            delete linkWait;
            if (cycle)
            {
                st->Cycles.insert(key); // never expandable (it leads back to an ancestor)
                RedrawIndex(item);
            }
            else
            {
                if (!byReveal)
                    TreeRetryGiveUp(st, key);                      // the user's own stop (as a stopped read)
                PostMessage(HWindow, WM_USER_TREE_DROPKEYS, 0, 0); // the Esc does nothing else
            }
            return FALSE;
        }
    }
    if (QuickSearchMode || QFActive)
        TreeEndQuickSearch(); // rule 244: the arrays change below
    std::string focusName = focusIt ? rel : TreeFocusName(this);
    BOOL sleep = UseSystemIcons || UseThumbnails;
    if (sleep)
        SleepIconCacheThread();
    TreeChangingArrays = TRUE;
    std::vector<std::string> iconNames;
    int added;
    DWORD err;
    BOOL ok;
    {
        CTreeReadWait wait(GetPath(), rel.c_str(), (int)rel.size(), TRUE, isLink || !st->ExplicitLinks.empty());
        ok = TreeReadFolderItems(this, rel.c_str(), (int)rel.size(), GetIconSizeForCurrentViewMode(),
                                 &iconNames, &added, &err);
    }
    if (linkWait != NULL)
        delete linkWait;
    TreeNoteListed(st, rel.c_str(), (int)rel.size(), ok, added, err);
    if (ok)
    {
        st->Expanded[key] = rel;
        if (isLink)
            st->ExplicitLinks.insert(key);
        // review 14/16: expanded by the user - the retry ends, also below it (shown collapsed); a
        // reveal passing through it (cd, Find's Focus, the return from an archive - review 17) is
        // not the user's choice: the folders below it come back with the next refresh
        if (byReveal)
            st->Retry.erase(key);
        else
            TreeRetryGiveUp(st, key);
    }
    else if (!byReveal || CTreeReadWait::Cancelled() || err == ERROR_FILENAME_EXCED_RANGE)
    {
        // review 14: this attempt failed too - the folder kept for a retry is given up with what was
        // expanded below it (also the way out of a folder that stays unreadable); a reveal that fails
        // through it keeps it, unless the user stopped it by Esc (review 17)
        TreeRetryGiveUp(st, key);
    }
    if (added > 0)
    {
        TreeAddIcons(this, iconNames);
        SortDirectory();
    }
    TreeChangingArrays = FALSE;
    if (sleep)
        WakeupIconCacheThread();
    TreeRelayout(this, focusName, FocusedIndex, TRUE);
    if (ok)
        SnoopTreeWatch(); // an expanded folder (an empty one too): changes below the root are watched now (FR-038)
    else if (err == ERROR_CANCELLED)
    {
        MSG msg; // the buffered Esc that stopped the read (the arrays are complete again)
        while (PeekMessage(&msg, NULL, WM_KEYFIRST, WM_KEYLAST, PM_REMOVE))
            ;
    }
    IdleRefreshStates = TRUE;
    return ok;
}

// removes every item under 'rel' (and forgets their expansion); their selection goes with them.
// An empty 'rel' removes every nested item in one pass (review 7: one pass per top-level folder was
// O(top-level folders x items) - seconds for a collapse-all of a large root)
static void TreeRemoveUnder(CFilesWindow* w, const std::string& rel)
{
    CPanelTreeState* st = TreeStateOf(w);
    const char* r = rel.c_str();
    int rl = (int)rel.size();
    // the visible-items arrays point to the names freed below: invalidated before the icon reader
    // is woken again (ReadDirectory does the same right after DestroyMembers)
    w->VisibleItemsArray.InvalidateArr();
    w->VisibleItemsArraySurround.InvalidateArr();
    for (int a = 0; a < 2; a++)
    {
        CFilesArray* arr = a == 0 ? w->Dirs : w->Files;
        int keep = 0;
        for (int i = 0; i < arr->Count; i++)
        {
            CFileData& d = arr->At(i);
            if (rl == 0 ? SalTreeParentLen(d.Name, d.NameLen) > 0 : SalTreeIsUnder(d.Name, d.NameLen, r, rl))
            {
                if (d.Selected)
                    w->SelectedCount--;
                if (a == 0)
                {
                    std::string k = TreeKey(d.Name, d.NameLen);
                    st->Expanded.erase(k);
                    st->ExplicitLinks.erase(k);
                    st->Unreadable.erase(k);
                    st->UnreadableWhy.erase(k);
                    st->KnownEmpty.erase(k);
                    st->Cycles.erase(k);
                    st->Probed.erase(k);
                    st->ProbeAllDone = FALSE; // review 26: shown again later = looked into again
                    st->ProbedEmpty.erase(k);
                    st->RecheckHeavy.erase(k); // review 43
                    st->ProbeCapped.erase(k);  // review 46
                    st->ProbeUnsure.erase(k);
                    st->ProbeRetried.erase(k);
                }
                arr->CallDestructor(d);
            }
            else
            {
                if (keep != i)
                    arr->At(keep) = d;
                keep++;
            }
        }
        // the moved-out tail holds copies (already kept or destroyed): detach, never destroy
        if (arr->Count > keep)
            arr->Detach(keep, arr->Count - keep);
    }
    if (w->SelectedCount < 0)
        w->SelectedCount = 0;
}

void CFilesWindow::TreeCollapse(int item, BOOL focusIt)
{
    CALL_STACK_MESSAGE2("CFilesWindow::TreeCollapse(%d)", item);
    if (!IsTreeActive() || item < 0 || item >= Dirs->Count)
        return;
    CFileData* f = &Dirs->At(item);
    if (TreeIsUpDir(f))
        return;
    std::string rel(f->Name, f->NameLen);
    CPanelTreeState* st = TreeStateOf(this);
    if (QuickSearchMode || QFActive)
        TreeEndQuickSearch(); // rule 244
    std::string focusName = TreeFocusName(this);
    if (focusIt || SalTreeIsUnder(focusName.c_str(), (int)focusName.size(), rel.c_str(), (int)rel.size()))
        focusName = rel; // the focus was inside: it goes to the collapsed folder
    int oldSel = SelectedCount;
    BOOL sleep = UseSystemIcons || UseThumbnails;
    if (sleep)
        SleepIconCacheThread();
    TreeChangingArrays = TRUE;
    st->Expanded.erase(TreeKey(rel.c_str(), (int)rel.size()));
    st->KnownEmpty.erase(TreeKey(rel.c_str(), (int)rel.size())); // known only while expanded
    st->Probed.erase(TreeKey(rel.c_str(), (int)rel.size()));
    st->ProbeAllDone = FALSE;                                    // looked into again, now collapsed
    TreeRetryGiveUp(st, TreeKey(rel.c_str(), (int)rel.size()));  // review 13/14: a collapse ends a retry of it and below it
    TreeRemoveUnder(this, rel);
    TreeChangingArrays = FALSE;
    if (sleep)
        WakeupIconCacheThread();
    TreeRelayout(this, focusName, item, TRUE);
    if (SelectedCount != oldSel)
        PostMessage(HWindow, WM_USER_SELCHANGED, 0, 0);
    if (st->Expanded.empty())
        SnoopTreeWatch();
    IdleRefreshStates = TRUE;
}

void CFilesWindow::TreeToggle(int item)
{
    CFileData* f = TreeItemAt(item);
    if (f == NULL || item >= Dirs->Count)
        return;
    if (TreeIsExpanded(f))
        TreeCollapse(item, FALSE);
    else
        TreeExpand(item, TRUE, FALSE);
}

void CFilesWindow::TreeExpandRecursive(int item)
{
    CALL_STACK_MESSAGE2("CFilesWindow::TreeExpandRecursive(%d)", item);
    if (!IsTreeActive() || item < 0 || item >= Dirs->Count || TreeIsUpDir(&Dirs->At(item)))
        return;
    CFileData* f = &Dirs->At(item);
    std::string rel(f->Name, f->NameLen);
    BOOL startIsLink = TreeIsLinkFolder(this, f); // 'f' and 'item' are not used below: a quick search ends
    // review 5: the wait window names the folder being expanded, not the root; review 17/18: it spans
    // the link's cycle check too (as TreeExpand)
    CTreeReadWait* wait = new CTreeReadWait(GetPath(), rel.c_str(), (int)rel.size(), TRUE, startIsLink || !TreeStateOf(this)->ExplicitLinks.empty());
    if (startIsLink && (TreeIsCycle(this, rel.c_str(), (int)rel.size()) || CTreeReadWait::Cancelled()))
    {
        if (CTreeReadWait::Cancelled())
        {
            TreeRetryGiveUp(TreeStateOf(this), TreeKey(rel.c_str(), (int)rel.size())); // review 19: as TreeExpand
            PostMessage(HWindow, WM_USER_TREE_DROPKEYS, 0, 0);                         // the Esc that stopped it does nothing else
        }
        delete wait;
        return;
    }
    if (QuickSearchMode || QFActive)
        TreeEndQuickSearch(); // rule 244
    CPanelTreeState* st = TreeStateOf(this);
    std::string focusName = TreeFocusName(this);
    int limit = SalTreeClampLimit(Configuration.TreeExpandLimit);
    CIconSizeEnum iconSize = GetIconSizeForCurrentViewMode();
    std::vector<std::string> iconNames;

    BOOL sleep = UseSystemIcons || UseThumbnails;
    if (sleep)
        SleepIconCacheThread();
    TreeChangingArrays = TRUE;
    std::vector<std::string> queue; // breadth-first, never through links (FR-013, FR-015)
    queue.push_back(rel);
    // the child folders already listed (of folders expanded before), by their parent's relative
    // name - built once: a scan of all folders per queued folder was O(folders x dirs)
    std::unordered_map<std::string, std::vector<std::string>> listedChildren;
    for (int i = 0; i < Dirs->Count; i++)
    {
        CFileData* d = &Dirs->At(i);
        // review 17: only folders below the start can be queued - the link test (a file-system call
        // for a root-level reparse folder) is not paid for the others
        if (TreeIsUpDir(d) || !SalTreeIsUnder(d->Name, d->NameLen, rel.c_str(), (int)rel.size()) ||
            TreeIsLinkFolder(this, d))
            continue;
        int pl = SalTreeParentLen(d->Name, d->NameLen);
        listedChildren[std::string(d->Name, pl)].push_back(std::string(d->Name, d->NameLen));
    }
    int total = 0;
    BOOL limitHit = FALSE;
    BOOL cancelled = FALSE;
    for (size_t q = 0; q < queue.size(); q++)
    {
        std::string folder = queue[q];
        std::string key = TreeKey(folder.c_str(), (int)folder.size());
        BOOL readNow = st->Expanded.find(key) == st->Expanded.end();
        int dirsBefore = Dirs->Count;
        if (readNow)
        {
            int added;
            DWORD err;
            BOOL ok = TreeReadFolderItems(this, folder.c_str(), (int)folder.size(), iconSize, &iconNames, &added, &err);
            TreeNoteListed(st, folder.c_str(), (int)folder.size(), ok, added, err);
            if (ok)
            {
                st->Expanded[key] = folder;
                TreeRetryGiveUp(st, key); // review 15/16: as TreeExpand
            }
            else
                TreeRetryGiveUp(st, key);
            if (q == 0 && startIsLink)
                st->ExplicitLinks.insert(key); // the start folder was the user's own choice
            total += added;
        }
        // the child folders go on: the ones just read were appended at the end of Dirs (sorted only
        // after the loop), the ones listed before come from the map
        if (readNow)
        {
            for (int i = dirsBefore; i < Dirs->Count; i++)
            {
                CFileData* d = &Dirs->At(i);
                if (!TreeIsLinkFolder(this, d))
                    queue.push_back(std::string(d->Name, d->NameLen));
            }
        }
        else
        {
            auto it = listedChildren.find(folder);
            if (it != listedChildren.end())
                queue.insert(queue.end(), it->second.begin(), it->second.end());
        }
        if (total >= limit)
        {
            limitHit = q + 1 < queue.size();
            break;
        }
        if (CTreeReadWait::Cancelled()) // review 7: also inside a huge folder (TreeReadFolderItems)
        {
            cancelled = TRUE;
            break;
        }
    }
    delete wait;
    if (total > 0)
    {
        TreeAddIcons(this, iconNames);
        SortDirectory();
    }
    TreeChangingArrays = FALSE;
    if (sleep)
        WakeupIconCacheThread();
    TreeRelayout(this, focusName, FocusedIndex, TRUE);
    SnoopTreeWatch();
    if (cancelled)
    {
        MSG msg; // the buffered Esc
        while (PeekMessage(&msg, NULL, WM_KEYFIRST, WM_KEYLAST, PM_REMOVE))
            ;
    }
    if (limitHit)
    {
        char text[700];
        _snprintf_s(text, _TRUNCATE, LoadStrU8(IDS_TREE_LIMITREACHED), total); // the rows added (review 12: a folder is read whole)
        SalMessageBox(HWindow, text, LoadStrU8(IDS_INFOTITLE), MB_OK | MB_ICONINFORMATION);
    }
    IdleRefreshStates = TRUE;
}

void CFilesWindow::TreeCollapseSubtreeOrAll(int item)
{
    if (!IsTreeActive())
        return;
    CFileData* f = TreeItemAt(item);
    if (f == NULL || TreeIsUpDir(f))
        return;
    int target = item;
    if (TreeParentItem(item) < 0)
        target = -1; // a top-level row (review 8: an expanded top-level folder too - FR-013)
    else if (item >= Dirs->Count || !TreeIsExpanded(f))
        target = TreeParentItem(item); // a nested file or collapsed folder: its folder's subtree
    if (target < 0)
    {
        // a top-level row: the whole tree
        if (QuickSearchMode || QFActive)
            TreeEndQuickSearch();
        std::string focusName = TreeFocusName(this);
        int cut = (int)focusName.find('\\');
        if (cut > 0)
            focusName.resize(cut); // the focus goes to its top-level folder
        int oldSel = SelectedCount;
        BOOL sleep = UseSystemIcons || UseThumbnails;
        if (sleep)
            SleepIconCacheThread();
        TreeChangingArrays = TRUE;
        CPanelTreeState* st = TreeStateOf(this);
        TreeRemoveUnder(this, std::string()); // every nested item
        st->Expanded.clear();
        st->Retry.clear();
        st->ExplicitLinks.clear();
        st->KnownEmpty.clear(); // known only while expanded
        st->Probed.clear();
        st->ProbeCapped.clear(); // review 47: every folder is looked into anew
        st->ProbeUnsure.clear();
        st->ProbeRetried.clear();
        st->ProbeAllDone = FALSE; // every folder collapsed: looked into again (review 31: the answers stay
                                  // until then - the new look renews or erases each, no chevron flashes)
        TreeChangingArrays = FALSE;
        if (sleep)
            WakeupIconCacheThread();
        TreeRelayout(this, focusName, 0, TRUE);
        if (SelectedCount != oldSel)
            PostMessage(HWindow, WM_USER_SELCHANGED, 0, 0);
        SnoopTreeWatch();
        return;
    }
    TreeCollapse(target, TRUE);
}

//*****************************************************************************
//
// keys and mouse
//

// moves the focus to display row 'row' (Shift selects the passed rows of the anchor's folder)
static void TreeMoveTo(CFilesWindow* w, int row, BOOL shift, BOOL forceSelect)
{
    int total = w->Dirs->Count + w->Files->Count;
    if (total == 0)
        return;
    if (row < 0)
        row = 0;
    if (row >= total)
        row = total - 1;
    int oldItem = w->FocusedIndex;
    int oldRow = w->TreeRowOfItem(oldItem);
    if (row == oldRow && !forceSelect)
        return;
    if (shift)
    {
        BOOL select = w->SelectItems;
        int from = oldRow;
        int to = row;
        if (!forceSelect)
            to += row > oldRow ? -1 : 1; // the new focus is not selected yet (as the classic views)
        if (from > to)
            std::swap(from, to);
        BOOL changed = FALSE;
        // FR-032: the range stays in the folder of the row it started at (Shift pressed there); without
        // that (a key that came without a Shift press) in the folder of the row being left
        std::string folder;
        CPanelTreeState* st = TreeStateOf(w);
        if (st->ShiftFolderSet)
            folder = st->ShiftFolder;
        else
        {
            CFileData* of = w->TreeItemAt(oldItem);
            if (of != NULL && !TreeIsUpDir(of))
                folder.assign(of->Name, SalTreeParentLen(of->Name, of->NameLen));
        }
        if (select && w->TreeConfineToFolder(folder.c_str(), (int)folder.size()))
            changed = TRUE;
        for (int r = from; r <= to; r++)
        {
            int it = w->TreeItemOfRow(r);
            CFileData* f = w->TreeItemAt(it);
            if (f == NULL || TreeIsUpDir(f) ||
                SalTreeParentLen(f->Name, f->NameLen) != (int)folder.size() ||
                !SalTreeIsUnder(f->Name, f->NameLen, folder.c_str(), (int)folder.size()))
                continue; // FR-032: a range stays within the anchor's folder
            if ((f->Selected != 0) != (select != 0))
            {
                w->SetSel(select, f);
                changed = TRUE;
            }
        }
        if (changed)
            PostMessage(w->HWindow, WM_USER_SELCHANGED, 0, 0);
    }
    w->SetCaretIndex(w->TreeItemOfRow(row), FALSE);
    if (shift)
        w->RepaintListBox(DRAWFLAG_DIRTY_ONLY | DRAWFLAG_SKIP_VISTEST);
    IdleRefreshStates = TRUE;
}

BOOL CFilesWindow::TreeOnKeyDown(WPARAM vk, BOOL shift, BOOL ctrl, BOOL alt)
{
    if (!IsTreeActive())
        return FALSE;
    int total = Dirs->Count + Files->Count;
    if (total == 0)
        return FALSE;
    int item = FocusedIndex;
    CFileData* f = TreeItemAt(item);
    if (f == NULL)
        return FALSE;
    BOOL isDir = item < Dirs->Count && !TreeIsUpDir(f);
    int row = TreeRowOfItem(item);

    if (alt && shift && !ctrl && (vk == VK_RIGHT || vk == VK_LEFT))
    {
        if (vk == VK_RIGHT)
        {
            if (isDir)
                TreeExpandRecursive(item);
        }
        else
            TreeCollapseSubtreeOrAll(item);
        return TRUE;
    }
    if (ctrl && !alt)
    {
        // the classic Ctrl keys that move the focus go by rows here (review 5: item order jumped
        // into other folders): Ctrl+Home the first file of the root (row 0 without one), Ctrl+End
        // the last row, Ctrl+Shift+Up/Down/PgUp/PgDn as Shift+Up/Down/PgUp/PgDn (the PgUp/PgDn pair
        // reaches here only with tabs off - review 6). With Shift, Ctrl+Home goes to the first file
        // of the focused row's folder and Ctrl+End to its last item - the range stays in one folder
        // (FR-032; review 7: Ctrl+Shift+End ran to the tree's last row). Ctrl never selects
        // the target at an edge (as the classic keys)
        if (vk == VK_HOME)
        {
            int target = shift ? row : 0;
            for (int r = 0; r < total; r++)
            {
                int it = TreeItemOfRow(r);
                if (it >= Dirs->Count && (shift ? TreeSameFolder(it, item) : TreeNameSkip(TreeItemAt(it)) == 0))
                {
                    target = r;
                    break;
                }
            }
            TreeMoveTo(this, target, shift, shift && target != row);
            return TRUE;
        }
        if (vk == VK_END)
        {
            int target = total - 1;
            if (shift)
            {
                target = row;
                for (int r = total - 1; r > row; r--)
                {
                    if (TreeSameFolder(TreeItemOfRow(r), item))
                    {
                        target = r;
                        break;
                    }
                }
            }
            TreeMoveTo(this, target, shift, shift && target != row);
            return TRUE;
        }
        if (shift && (vk == VK_UP || vk == VK_DOWN))
        {
            TreeMoveTo(this, vk == VK_UP ? row - 1 : row + 1, TRUE, FALSE);
            return TRUE;
        }
        if (shift && (vk == VK_PRIOR || vk == VK_NEXT))
        {
            int c = ListBox->GetEntireItemsInColumn() - 1;
            if (c <= 0)
                c = 1;
            TreeMoveTo(this, vk == VK_NEXT ? row + c : row - c, TRUE, FALSE);
            return TRUE;
        }
    }
    if (ctrl || alt)
        return FALSE; // Ctrl+arrows scroll, Alt+arrows find the selected items: the classic meaning

    switch (vk)
    {
    case VK_RIGHT:
    {
        if (shift)
            return FALSE; // review 12: scrolls sideways, as in Detailed (FR-017)
        if (isDir)
        {
            if (!TreeIsExpanded(f))
                TreeExpand(item, TRUE, FALSE);
            else if (row + 1 < total)
            {
                int next = TreeItemOfRow(row + 1);
                CFileData* nf = TreeItemAt(next);
                if (nf != NULL && SalTreeIsUnder(nf->Name, nf->NameLen, f->Name, f->NameLen))
                    TreeMoveTo(this, row + 1, FALSE, FALSE); // the first child
            }
        }
        return TRUE;
    }

    case VK_LEFT:
    {
        if (shift)
            return FALSE; // review 12: scrolls sideways, as in Detailed (FR-017)
        if (isDir && TreeIsExpanded(f))
            TreeCollapse(item, FALSE);
        else
        {
            int parent = TreeParentItem(item);
            if (parent >= 0)
                TreeMoveTo(this, TreeRowOfItem(parent), FALSE, FALSE);
        }
        return TRUE;
    }

    case VK_UP:
        TreeMoveTo(this, row - 1, shift, shift && row == 0);
        return TRUE;

    case VK_DOWN:
        TreeMoveTo(this, row + 1, shift, shift && row == total - 1);
        return TRUE;

    case VK_PRIOR:
    case VK_NEXT:
    {
        int c = ListBox->GetEntireItemsInColumn() - 1;
        if (c <= 0)
            c = 1;
        int target = vk == VK_NEXT ? row + c : row - c;
        BOOL edge = target < 0 || target >= total;
        TreeMoveTo(this, target, shift, shift && edge);
        return TRUE;
    }

    case VK_HOME:
        TreeMoveTo(this, 0, shift, shift);
        return TRUE;

    case VK_END:
        TreeMoveTo(this, total - 1, shift, shift);
        return TRUE;
    }
    return FALSE;
}

BOOL CFilesWindow::TreeOnClick(int item, int x, BOOL alt)
{
    if (!IsTreeActive() || !TreeHitExpander(item, x))
        return FALSE;
    if (alt)
        TreeExpandRecursive(item);
    else
        TreeToggle(item);
    return TRUE;
}

//*****************************************************************************
//
// selection confined to one folder (FR-032)
//

BOOL CFilesWindow::TreeConfineSelection(int item)
{
    // a quick-search filter counts only the visible rows: hidden ones may still be selected
    if (!IsTreeActive() || SelectedCount <= 0 && !QFActive)
        return FALSE;
    CFileData* target = TreeItemAt(item);
    if (target == NULL)
        return FALSE;
    int p = TreeIsUpDir(target) ? 0 : SalTreeParentLen(target->Name, target->NameLen);
    // the selection is always in one folder (FR-032): when the item selected last is still selected
    // and in this folder, so is all of it - no scan (selecting k items one by one was O(N x k))
    CPanelTreeState* st = TreeStateOf(this);
    CFileData* hint = st->SelHint >= 0 ? TreeItemAt(st->SelHint) : NULL;
    st->SelHint = item; // the caller selects 'item' next
    if (hint != NULL && hint->Selected && !TreeIsUpDir(hint) &&
        SalTreeParentLen(hint->Name, hint->NameLen) == p && memcmp(hint->Name, target->Name, p) == 0)
    {
        return FALSE;
    }
    std::string folder(target->Name, p);
    return TreeConfineToFolder(folder.c_str(), (int)folder.size());
}

// review 13: a stored name of the selection (stored exactly in a tree - twins D and d of a
// case-sensitive folder) is its row; one whose spelling no row has any more (renamed by case: Change
// Case, F6) is the row of the same folder whose own name matches it without case - only in a folder
// the file system says is not case-sensitive (review 14/15: there no twin exists; elsewhere a name only
// gone - moved away, collapsed - would select its twin, and the next Delete would act on it)
void CFilesWindow::TreeSelectStored(CNames& names, BOOL clearOthers)
{
    int total = Dirs->Count + Files->Count;
    std::unordered_set<std::string> rows[2]; // [0] folders, [1] files: the rows' exact names
    for (int i = 0; i < total; i++)
    {
        CFileData* f = i < Dirs->Count ? &Dirs->At(i) : &Files->At(i - Dirs->Count);
        rows[i < Dirs->Count ? 0 : 1].insert(std::string(f->Name, f->NameLen));
    }
    auto fold = [](const char* s, int len) -> std::string
    {
        char* k = SalNameIdentityKeyAlloc(s, len, 0);
        std::string r = k != NULL ? std::string(k) : std::string(s, len);
        free(k);
        return r;
    };
    // the folder exactly + the own name folded (review 15: a fold of the whole relative name matched
    // "Lib\a.txt" to "lib\a.txt" - a file of the twin folder)
    auto renameKey = [&fold](const char* s, int len) -> std::string
    {
        int p = SalTreeParentLen(s, len);
        int own = p > 0 ? p + 1 : 0;
        return std::string(s, p) + '\x01' + fold(s + own, len - own);
    };
    std::unordered_set<std::string> stored[2];  // the stored names, exactly
    std::unordered_set<std::string> renamed[2]; // keys (renameKey) of stored names no row spells exactly
    for (int kind = 0; kind < 2; kind++)
    {
        int n = kind == 0 ? names.GetDirsCount() : names.GetFilesCount();
        for (int j = 0; j < n; j++)
        {
            const char* s = kind == 0 ? names.GetDirName(j) : names.GetFileName(j);
            stored[kind].insert(s);
            if (rows[kind].find(s) == rows[kind].end())
                renamed[kind].insert(renameKey(s, (int)strlen(s)));
        }
    }
    std::unordered_map<std::string, BOOL> folderCI; // a row's folder -> known not case-sensitive (read once)
    CReadingServer asking(GetPath());               // feature 559
    for (int i = 0; i < total; i++)
    {
        BOOL isDir = i < Dirs->Count;
        CFileData* f = isDir ? &Dirs->At(i) : &Files->At(i - Dirs->Count);
        int kind = isDir ? 0 : 1;
        std::string name(f->Name, f->NameLen);
        BOOL sel = stored[kind].find(name) != stored[kind].end();
        if (!sel && !renamed[kind].empty() && renamed[kind].find(renameKey(f->Name, f->NameLen)) != renamed[kind].end())
        {
            int parentLen = SalTreeParentLen(f->Name, f->NameLen);
            std::string parent(f->Name, parentLen);
            auto ci = folderCI.find(parent);
            if (ci == folderCI.end())
            {
                std::string dir = GetPath();
                if (parentLen > 0)
                {
                    if (!dir.empty() && dir.back() != '\\')
                        dir += '\\';
                    dir += parent;
                }
                ci = folderCI.emplace(parent, SalDirCaseSensitivity(dir.c_str()) == 0).first; // -1: not known = no
            }
            sel = ci->second;
        }
        if (sel)
            SetSel(TRUE, f);
        else if (clearOthers)
            SetSel(FALSE, f);
    }
}

void CFilesWindow::TreeConfineToFirstSelected()
{
    if (!IsTreeActive() || SelectedCount <= 0)
        return;
    int total = Dirs->Count + Files->Count;
    for (int i = 0; i < total; i++)
    {
        CFileData* f = TreeItemAt(i); // item order (folders, then files); the selection is in one folder
        if (f != NULL && f->Selected && !TreeIsUpDir(f))
        {
            std::string folder(f->Name, SalTreeParentLen(f->Name, f->NameLen));
            TreeConfineToFolder(folder.c_str(), (int)folder.size());
            return;
        }
    }
}

// clears the selection outside 'folder' (relative, "" = the root); TRUE = something was cleared
BOOL CFilesWindow::TreeConfineToFolder(const char* folder, int folderLen)
{
    if (!IsTreeActive() || SelectedCount <= 0 && !QFActive)
        return FALSE;
    if (QFActive && QFFullDirs != NULL && QFFullFiles != NULL)
    {
        // rows the quick-search filter hides keep their selection in the full listing (it comes back
        // when the search ends): outside 'folder' it goes now (review 2: a selection in two folders).
        // The full listing's copies of the visible rows are overwritten by the write-back.
        for (int pass = 0; pass < 2; pass++)
        {
            CFilesArray* arr = pass == 0 ? QFFullDirs : QFFullFiles;
            for (int i = 0; i < arr->Count; i++)
            {
                CFileData* f = &arr->At(i);
                if (f->Selected && (SalTreeParentLen(f->Name, f->NameLen) != folderLen ||
                                    !SalTreeIsUnder(f->Name, f->NameLen, folder, folderLen)))
                    f->Selected = 0;
            }
        }
    }
    int total = Dirs->Count + Files->Count;
    BOOL cleared = FALSE;
    for (int i = 0; i < total; i++)
    {
        CFileData* f = TreeItemAt(i);
        if (f->Selected && (SalTreeParentLen(f->Name, f->NameLen) != folderLen ||
                            !SalTreeIsUnder(f->Name, f->NameLen, folder, folderLen)))
        {
            f->Selected = 0;
            f->Dirty = 1;
            SelectedCount--;
            cleared = TRUE;
        }
    }
    if (!cleared)
        return FALSE;
    if (SelectedCount < 0)
        SelectedCount = 0;
    RepaintListBox(DRAWFLAG_DIRTY_ONLY | DRAWFLAG_SKIP_VISTEST);
    PostMessage(HWindow, WM_USER_SELCHANGED, 0, 0);
    return TRUE;
}

// Shift was pressed (first press): a range that follows stays in the focused row's folder
void CFilesWindow::TreeShiftPressed()
{
    if (!IsTreeActive())
        return;
    CPanelTreeState* st = TreeStateOf(this);
    CFileData* f = TreeItemAt(FocusedIndex);
    st->ShiftFolder.clear();
    if (f != NULL && !TreeIsUpDir(f))
        st->ShiftFolder.assign(f->Name, SalTreeParentLen(f->Name, f->NameLen));
    st->ShiftFolderSet = TRUE;
}

void CFilesWindow::TreeForgetShiftFolder()
{
    if (Tree != NULL)
    {
        Tree->ShiftFolder.clear();
        Tree->ShiftFolderSet = FALSE;
    }
}

BOOL CFilesWindow::TreeDragSelectRange(BOOL select, int fromItem, int toItem)
{
    int r1 = TreeRowOfItem(fromItem);
    int r2 = TreeRowOfItem(toItem);
    if (r1 > r2)
        std::swap(r1, r2);
    int total = Dirs->Count + Files->Count;
    BYTE sel = select ? 1 : 0;
    BOOL changed = FALSE;
    for (int r = max(r1, 0); r <= r2 && r < total; r++)
    {
        int i = TreeItemOfRow(r);
        CFileData* f = TreeItemAt(i);
        if (f == NULL || TreeIsUpDir(f) || !TreeInShiftFolder(i))
            continue;
        if (f->Selected != sel)
        {
            f->Dirty = 1;
            f->Selected = sel;
            SelectedCount += select ? 1 : -1;
            changed = TRUE;
        }
    }
    return changed;
}

// quick search with Shift: a row is selected only in the folder the Shift range started in (FR-032)
BOOL CFilesWindow::TreeInShiftFolder(int item)
{
    if (!IsTreeActive())
        return TRUE;
    CPanelTreeState* st = TreeStateOf(this);
    if (!st->ShiftFolderSet)
        return TRUE;
    CFileData* f = TreeItemAt(item);
    if (f == NULL || TreeIsUpDir(f))
        return FALSE;
    return SalTreeParentLen(f->Name, f->NameLen) == (int)st->ShiftFolder.size() &&
           SalTreeIsUnder(f->Name, f->NameLen, st->ShiftFolder.c_str(), (int)st->ShiftFolder.size());
}

BOOL CFilesWindow::TreeInFocusFolder(int item)
{
    if (!IsTreeActive())
        return TRUE;
    CFileData* f = TreeItemAt(FocusedIndex);
    if (f == NULL || TreeIsUpDir(f))
    {
        CFileData* g = TreeItemAt(item); // nothing focused / "..": the root's items
        return g != NULL && SalTreeDepth(g->Name, g->NameLen) == 0;
    }
    return TreeSameFolder(item, FocusedIndex);
}

int CFilesWindow::TreeItemOfData(const CFileData* data)
{
    if (Dirs->Count > 0 && data >= &Dirs->At(0) && data <= &Dirs->At(Dirs->Count - 1))
        return (int)(data - &Dirs->At(0));
    if (Files->Count > 0 && data >= &Files->At(0) && data <= &Files->At(Files->Count - 1))
        return Dirs->Count + (int)(data - &Files->At(0));
    return -1;
}

//*****************************************************************************
//
// target folder, scope
//

BOOL CFilesWindow::TreeTargetFolder(char* path, int pathSize)
{
    std::string rel;
    CFileData* f = TreeItemAt(FocusedIndex);
    if (IsTreeActive() && f != NULL)
        rel = SalTreeTargetFolder(f->Name, f->NameLen, FocusedIndex < Dirs->Count, TreeIsUpDir(f));
    return TreeFullPath(GetPath(), rel.c_str(), (int)rel.size(), path, pathSize);
}

int CFilesWindow::TreeNameSkip(const CFileData* f)
{
    if (f == NULL || !IsTreeActive() || TreeIsUpDir(f))
        return 0;
    int p = SalTreeParentLen(f->Name, f->NameLen);
    return p > 0 ? p + 1 : 0;
}

BOOL CFilesWindow::TreeItemFolder(const CFileData* f, char* path, int pathSize)
{
    int skip = TreeNameSkip(f);
    return TreeFullPath(GetPath(), f != NULL ? f->Name : "", skip > 0 ? skip - 1 : 0, path, pathSize);
}

BOOL CFilesWindow::TreeCommandFolder(char* path, int pathSize, int* skip)
{
    *skip = 0;
    if (!IsTreeActive())
    {
        if ((int)strlen(GetPath()) >= pathSize)
            return FALSE;
        lstrcpyn(path, GetPath(), pathSize);
        return TRUE;
    }
    int total = Dirs->Count + Files->Count;
    CFileData* first = NULL;
    if (SelectedCount > 0)
    {
        for (int i = 0; i < total; i++)
        {
            CFileData* f = TreeItemAt(i);
            if (!f->Selected)
                continue;
            if (first == NULL)
                first = f;
            else if (TreeNameSkip(f) != TreeNameSkip(first) ||
                     (TreeNameSkip(f) > 0 && !SalTreeSameFolder(f->Name, f->NameLen, first->Name, first->NameLen)))
            {
                TRACE_E("TreeCommandFolder: the selection is in more folders"); // FR-032 keeps it in one
                *skip = -1;                                                     // review 11: the caller refuses
                return FALSE;
            }
        }
    }
    if (first == NULL)
        first = TreeItemAt(FocusedIndex);
    *skip = TreeNameSkip(first);
    return TreeItemFolder(first, path, pathSize);
}

void CFilesWindow::TreeSetNextFocusName(const CFileData* sibling, const char* ownName)
{
    int skip = TreeNameSkip(sibling);
    int len = (int)strlen(ownName);
    if (skip + len >= (int)sizeof(NextFocusName))
    {
        NextFocusName[0] = 0; // never a cut name (it could focus another item)
        return;
    }
    if (skip > 0)
        memcpy(NextFocusName, sibling->Name, skip);
    memcpy(NextFocusName + skip, ownName, len + 1);
}

BOOL CFilesWindow::TreeSetNextFocusInFolder(const char* fullFolder, const char* ownName)
{
    NextFocusName[0] = 0;
    std::string rel;
    if (IsTreeActive())
    {
        if (!SalTreeRelOfPath(GetPath(), fullFolder, &rel))
            return FALSE; // not inside the root
    }
    else if (!SalPathEqualOrdinalCI(GetPath(), fullFolder))
        return FALSE;
    int len = (int)strlen(ownName);
    int need = (int)rel.size() + (rel.empty() ? 0 : 1) + len + 1;
    if (need > (int)sizeof(NextFocusName))
        return FALSE;
    int p = 0;
    if (!rel.empty())
    {
        memcpy(NextFocusName, rel.c_str(), rel.size());
        p = (int)rel.size();
        NextFocusName[p++] = '\\';
    }
    memcpy(NextFocusName + p, ownName, len + 1);
    return TRUE;
}

void CFilesWindow::PostChangeOnItemFolder(const CFileData* f, BOOL includingSubdirs)
{
    CSalMaxPathBuffer folder;
    if (folder.Get() != NULL && TreeItemFolder(f, folder, folder.Size()))
        MainWindow->PostChangeOnPathNotification(folder, includingSubdirs);
    else
        MainWindow->PostChangeOnPathNotification(GetPath(), TRUE); // the whole tree (never a cut path)
}

void CFilesWindow::TreeExpandForNewItem(const char* fullFolder)
{
    std::string rel;
    if (!IsTreeActive() || !SalTreeRelOfPath(GetPath(), fullFolder, &rel) || rel.empty())
        return;
    CPanelTreeState* st = TreeStateOf(this);
    std::string key = TreeKey(rel.c_str(), (int)rel.size());
    int item = TreeFindItem(this, rel);
    if (item < 0 || item >= Dirs->Count)
        return; // not a shown folder row (its parent is collapsed): nothing to open
    st->Expanded[key] = std::string(Dirs->At(item).Name, Dirs->At(item).NameLen);
    if (TreeIsLinkFolder(this, &Dirs->At(item)))
        st->ExplicitLinks.insert(key); // the user's own action in it
    st->Unreadable.erase(key);
    st->UnreadableWhy.erase(key);
    st->KnownEmpty.erase(key);
    // the snooper may not watch that folder yet (nothing below the root was expanded): read now
    HANDLES(EnterCriticalSection(&TimeCounterSection));
    int t = MyTimeCounter++;
    HANDLES(LeaveCriticalSection(&TimeCounterSection));
    PostMessage(HWindow, WM_USER_REFRESH_DIR, 0, t);
}

BOOL CFilesWindow::TreeNewItemSubject(CTruncatedString* subject, const char* fullFolder, int textWithFolder,
                                      int plainText)
{
    std::string rel;
    if (IsTreeActive() && SalTreeRelOfPath(GetPath(), fullFolder, &rel) && !rel.empty())
        return subject->Set(LoadStrU8(textWithFolder), rel.c_str());
    return subject->Set(LoadStrU8(plainText), NULL);
}

BOOL CFilesWindow::TreeItemsFolder(HWND parent, int selCount, const int* selection, const CFileData* oneFile,
                                   char* path, int pathSize, int* skip)
{
    *skip = 0;
    const CFileData* first = oneFile;
    if ((selCount > 1 || oneFile == NULL) && selection != NULL && selCount > 0)
        first = TreeItemAt(selection[0]);
    if (IsTreeActive() && first != NULL && (selCount > 1 || oneFile == NULL) && selection != NULL)
    {
        for (int i = 1; i < selCount; i++)
        {
            const CFileData* f = TreeItemAt(selection[i]);
            if (f == NULL || TreeNameSkip(f) != TreeNameSkip(first) ||
                (TreeNameSkip(f) > 0 && !SalTreeSameFolder(f->Name, f->NameLen, first->Name, first->NameLen)))
            {
                SalMessageBox(parent, LoadStrU8(IDS_TREE_MOREFOLDERS), LoadStrU8(IDS_ERRORTITLE), MB_OK | MB_ICONEXCLAMATION);
                return FALSE; // FR-030: never guessed
            }
        }
    }
    *skip = TreeNameSkip(first);
    if (!TreeItemFolder(first, path, pathSize))
    {
        SalMessageBox(parent, LoadStrU8(IDS_TOOLONGPATH), LoadStrU8(IDS_ERRORTITLE), MB_OK | MB_ICONEXCLAMATION);
        return FALSE;
    }
    return TRUE;
}

//*****************************************************************************
//
// root: re-root, up, reveal, the remembered roots
//

// review 9: two spellings of a root are the same folder unless the file system's identity says
// they are two (twins D and d of a case-sensitive folder); a spelling only the volume differs in
// (c: and C:) is the same root without asking; an unknown identity (a folder gone) counts as the same
// only where every folder the spellings part in is known to ignore case
static BOOL TreeSameRootFolder(const char* a, const char* b)
{
    if (SalTreeRootsSameSpelling(a, b))
        return TRUE;
    std::string rel;
    if (!SalTreeRelOfPath(a, b, &rel) || !rel.empty())
        return FALSE;
    CReadingServer asking(a); // feature 559
    CSalFileIdentity x, y;
    BOOL readA = SalGetFileIdentity(a, FALSE, &x), readB = SalGetFileIdentity(b, FALSE, &y);
    int m = readA && readB ? SalFileIdMatch(x, y) : simUnknown;
    if (m != simUnknown)
        return m == simEqual;
    // review 19: an identity that cannot be read (access denied, not only a folder gone) where the two
    // spellings part in a folder that tells names apart by case: two folders - fail closed (the
    // reveal of d\foo under the root D focused D\foo, and F8 deleted it). Review 20: every folder in which
    // they part counts, not only the first ("C:\cs\d" against "C:\CS\D" parts in C:\ and in C:\CS)
    // Feature 454 test phase (G1 D4): a folder whose rule cannot be read either (-1: listing denied, a
    // share that does not answer the query) is not known to ignore case - two folders as well (Change
    // Directory to d\foo.txt under the root D kept D and focused D\foo.txt)
    std::vector<std::string> parting;
    SalTreePartingFolders(a, b, &parting);
    for (const std::string& folder : parting)
        if (SalDirCaseSensitivity(folder.c_str()) != 0)
            return FALSE;
    return TRUE;
}

// review 8/9: "d\foo" while the root is "D" - in a case-sensitive folder a path below another folder
// (the root's twin): the identity decides, an unknown one keeps the reveal (as before)
static BOOL TreePathThroughTwin(const char* root, const char* path)
{
    std::string spelled;
    return SalTreeRootSpelledOtherwise(root, path, &spelled) && !TreeSameRootFolder(root, spelled.c_str());
}

// the remembered state of 'root': its own spelling, else another spelling of the same folder
static const CSalTreeRootState* TreeMemoryFind(CSalTreeStateList* mem, const char* root)
{
    const CSalTreeRootState* rs = mem->Find(root);
    if (rs != NULL)
        return rs;
    // review 10: every other spelling is asked (twins D and d both remembered, the root spelled C:\CS\D)
    for (int i = mem->FindFolded(root); i >= 0; i = mem->FindFolded(root, i + 1))
        if (TreeSameRootFolder(mem->Roots[i].Root.c_str(), root))
            return &mem->Roots[i];
    return NULL;
}

// stores the state of a root as the newest; a record of another spelling of the same folder goes
static void TreeMemoryPut(CSalTreeStateList* mem, const CSalTreeRootState& rs)
{
    for (int i = mem->FindFolded(rs.Root.c_str()); i >= 0;)
    {
        if (TreeSameRootFolder(mem->Roots[i].Root.c_str(), rs.Root.c_str()))
        {
            mem->RemoveAt(i); // review 10: every record of the same folder goes (one is kept: the new)
            i = mem->FindFolded(rs.Root.c_str(), i);
        }
        else
            i = mem->FindFolded(rs.Root.c_str(), i + 1);
    }
    mem->Put(rs);
}

// the expansion of the current root into the root memory (before the root or the tab changes)
void CFilesWindow::TreeCaptureState()
{
    // with Remember off nothing is kept, also not for later in the session (review 3: turned on
    // again, the roots browsed meanwhile came back and were saved)
    if (Tree == NULL || Tree->CurrentRoot.empty() || !TreeRemembers(Tree))
        return;
    CSalTreeRootState rs;
    rs.Root = Tree->CurrentRoot;
    CFileData* f = TreeItemAt(FocusedIndex);
    if (IsTreeActive() && f != NULL && !TreeIsUpDir(f) && SalPathEqualOrdinalCI(GetPath(), Tree->CurrentRoot.c_str()))
        rs.Focus.assign(f->Name, f->NameLen);
    else if (f == NULL || Dirs->Count + Files->Count == 0)
    {
        // review 12 (SC-004): the listing is already released (the exit closes the panels' paths
        // before the configuration is saved) - the focus last captured for this root stays
        const CSalTreeRootState* old = TreeMemoryFind(&Tree->Memory, Tree->CurrentRoot.c_str());
        if (old != NULL)
            rs.Focus = old->Focus;
    }
    rs.Expanded = TreeStoredExpansion(Tree); // a link is never stored (FR-015: restored only by the user's own action)
    // review 13: a root only tried (its listing failed, a shorter path shown) is no remembered root -
    // nothing to keep, and it must not push a real one out of the ten
    if (rs.Focus.empty() && rs.Expanded.empty() && TreeMemoryFind(&Tree->Memory, rs.Root.c_str()) == NULL)
        return;
    TreeMemoryPut(&Tree->Memory, rs);
}

// rule 244 before the tree changes its arrays: a search ends and the full listing is back - also
// while a search is being set up (review 15: a Find "Focus" handled inside QFApply's icon-reader wake
// revealed into the filtered view; QuickSearchMode is set only after QFApply)
void CFilesWindow::TreeEndQuickSearch()
{
    if (QFActive)
        QFMode = TRUE; // EndQuickSearch puts the full listing back only in the new mode (as ReadDirectory)
    EndQuickSearch();
}

// CloseCurrentPath: the tree's state is taken while the listing exists (a change to an archive or a
// plug-in's file system reads it only after it is released) - unless ChangePathToDisk captured this
// root already (review 14: a reveal stopped half way has expanded folders the user never opened)
void CFilesWindow::TreeCaptureBeforeRelease()
{
    if (Tree != NULL && !Tree->ChangeCaptured.empty() &&
        SalPathEqualOrdinalCI(Tree->ChangeCaptured.c_str(), Tree->CurrentRoot.c_str()))
        return;
    TreeCaptureState();
}

// called at the start of ReadDirectory with the new path set: the old root's state goes into the
// memory, the new root's (if remembered) is taken from it
void CFilesWindow::TreeRestoreState()
{
    CPanelTreeState* st = TreeStateOf(this);
    // review 8/9: roots D and d of a case-sensitive folder are two roots - the marks and link kinds of
    // one never apply to the other; another spelling of the same folder (C:\Proj, c:\proj) is the
    // same root: its state stays, the new spelling is kept
    if (!st->CurrentRoot.empty() && TreeSameRootFolder(st->CurrentRoot.c_str(), GetPath()))
    {
        st->CurrentRoot = GetPath(); // the same root (a refresh)
        return;
    }
    st->Expanded.clear();
    st->Retry.clear();
    st->ExplicitLinks.clear();
    st->Unreadable.clear();
    st->UnreadableWhy.clear();
    st->KnownEmpty.clear();
    st->Probed.clear();
    st->ProbeAllDone = FALSE; // another root: looked into afresh
    st->ProbedEmpty.clear();
    st->ProbeOff = FALSE;
    st->ProbeOffCount = 0;
    st->ProbeOffMs = 60000;
    st->RecheckSlowRounds = 0; // review 35
    st->RecheckNext = -1;
    st->RecheckHeavyNext = -1; // review 42
    st->RecheckHeavyPending = FALSE;
    st->ProbeLooksSinceOff = st->ProbeSlowSinceOff = 0;
    st->ProbeSlow = 0; // review 39: slow looks of the old root do not count here
    st->RecheckHeavy.clear();
    st->ProbeUnsure.clear();
    st->ProbeRetried.clear();
    st->ProbeCapped.clear();
    st->ProbeStopped = FALSE; // review 29: another root
    st->Cycles.clear();
    st->LinkKinds.clear();
    st->RestoredFocus.clear();
    st->CurrentRoot = GetPath();
    if (!TreeRemembers(st))
        return;
    const CSalTreeRootState* rs = TreeMemoryFind(&st->Memory, GetPath());
    if (rs == NULL)
        return;
    st->RestoredFocus = rs->Focus; // CommonRefresh focuses it when nothing else is asked for
    for (size_t i = 0; i < rs->Expanded.size(); i++)
    {
        const std::string& e = rs->Expanded[i];
        st->Expanded[TreeKey(e.c_str(), (int)e.size())] = e;
    }
}

// the remembered focus of the root ReadDirectory has just restored, taken once (it is forgotten
// either way); FALSE = none, or not in a tree
BOOL CFilesWindow::TreeTakeRestoredFocus(char* buf, int bufSize)
{
    if (Tree == NULL || Tree->RestoredFocus.empty())
        return FALSE;
    std::string focus;
    focus.swap(Tree->RestoredFocus);
    if (!IsTreeActive() || (int)focus.size() >= bufSize)
        return FALSE;
    memcpy(buf, focus.c_str(), focus.size() + 1);
    return TRUE;
}

// ReadDirectory, before it destroys the old listing: the old root's expansion and focus are kept
void CFilesWindow::TreeBeforeRead()
{
    if (Tree == NULL || Tree->CurrentRoot.empty() || !TreeRemembers(Tree))
        return;
    if (TreeSameRootFolder(Tree->CurrentRoot.c_str(), GetPath())) // review 8/9: not a twin
        return; // a refresh of the same root
    if (!Tree->ChangeCaptured.empty() && SalPathEqualOrdinalCI(Tree->ChangeCaptured.c_str(), Tree->CurrentRoot.c_str()))
        return; // ChangePathToDisk stored this root's state before it set the listing aside
    CSalTreeRootState rs;
    rs.Root = Tree->CurrentRoot;
    // the old listing may be here (a refresh-like read) or already set aside (ChangePathToDisk, which
    // captured the root's state before - TreeCaptureState); a focus found here is the newer one
    CFileData* f = IsTreeActive() ? TreeItemAt(FocusedIndex) : NULL;
    if (f != NULL && !TreeIsUpDir(f))
        rs.Focus.assign(f->Name, f->NameLen);
    const CSalTreeRootState* old = TreeMemoryFind(&Tree->Memory, rs.Root.c_str());
    if (old != NULL && rs.Focus.empty())
        rs.Focus = old->Focus;
    rs.Expanded = TreeStoredExpansion(Tree);
    if (rs.Focus.empty() && rs.Expanded.empty() && old == NULL)
        return; // review 13: a root only tried (its listing failed): nothing to keep, no record
    TreeMemoryPut(&Tree->Memory, rs);
}

BOOL CFilesWindow::TreeSetRootAt(int item)
{
    if (!IsTreeActive() || item < 0 || item >= Dirs->Count)
        return FALSE;
    CFileData* f = &Dirs->At(item);
    if (TreeIsUpDir(f))
    {
        TreeGoUp();
        return TRUE;
    }
    CSalMaxPathBuffer path;
    if (path.Get() == NULL)
    {
        TRACE_E(LOW_MEMORY);
        return FALSE;
    }
    if (!TreeFullPath(GetPath(), f->Name, f->NameLen, path, path.Size()))
    {
        SalMessageBox(HWindow, LoadStrU8(IDS_TOOLONGPATH), LoadStrU8(IDS_ERRORCHANGINGDIR), MB_OK | MB_ICONEXCLAMATION);
        return FALSE;
    }
    // the new root keeps what was expanded inside it (the names lose the folder's prefix)
    CPanelTreeState* st = TreeStateOf(this);
    TreeCaptureState();
    if (Configuration.TreeRememberExpansion && TreeMemoryFind(&st->Memory, path) == NULL)
    {
        CSalTreeRootState rs;
        rs.Root = path;
        std::vector<std::string> kept = TreeStoredExpansion(st); // review 14: with those kept for a retry
        for (const std::string& e : kept)
        {
            if (SalTreeIsUnder(e.c_str(), (int)e.size(), f->Name, f->NameLen))
                rs.Expanded.push_back(e.substr(f->NameLen + 1));
        }
        TreeMemoryPut(&st->Memory, rs);
    }
    st->Rerooting = TRUE; // a folder below the root: ChangePathToDisk must change the path (FR-019)
    BOOL ret = ChangePathToDisk(HWindow, path);
    st->Rerooting = FALSE;
    return ret;
}

BOOL CFilesWindow::TreeGoUp()
{
    if (!IsTreeActive())
        return TRUE;
    CFileData* f = TreeItemAt(FocusedIndex);
    if (f != NULL && !TreeIsUpDir(f))
    {
        int parent = TreeParentItem(FocusedIndex);
        if (parent >= 0)
        {
            SetCaretIndex(parent, FALSE); // FR-020: the parent row
            IdleRefreshStates = TRUE;
            return TRUE;
        }
    }
    // a top-level row (or ".."): the tree re-roots one level up with the old root expanded and focused
    if (Dirs->Count == 0 || !TreeIsUpDir(&Dirs->At(0)))
        return TRUE; // a drive root: there is nothing above
    CSalMaxPathBuffer parentPath;
    if (parentPath.Get() == NULL)
    {
        TRACE_E(LOW_MEMORY);
        return TRUE; // nothing is done
    }
    lstrcpyn(parentPath, GetPath(), parentPath.Size());
    char oldName[SAL_FIND_NAME_U8];
    if (!CutDirectory(parentPath, NULL))
        return FALSE; // a share's root: the Network plug-in or the server's shares (review 6)
    const char* last = GetPath() + strlen(parentPath);
    while (*last == '\\')
        last++;
    lstrcpyn(oldName, last, SAL_FIND_NAME_U8);
    int ol = (int)strlen(oldName);
    while (ol > 0 && oldName[ol - 1] == '\\')
        oldName[--ol] = 0;
    CPanelTreeState* st = TreeStateOf(this);
    TreeCaptureState();
    // the parent root: what it remembers + the old root and everything expanded in it
    CSalTreeRootState rs;
    const CSalTreeRootState* known = TreeMemoryFind(&st->Memory, parentPath);
    if (known != NULL)
        rs = *known;
    rs.Root = parentPath;
    if (ol > 0)
    {
        // review 17: what the parent remembers already is not added again (a failed change to the
        // parent, tried again, doubled the record and ate the registry's cap)
        // review 18: what the parent remembers of the old root itself is replaced by its state now (a
        // folder collapsed under the old root came back expanded)
        // review 19: the old root's name is the path's spelling (typed); the record holds the listing's -
        // the same folder unless the parent says it tells names apart by case
        std::string oldKey(oldName);
        // (review 20: a parent that cannot say - a share - decides by identity, the twin d is kept)
        CReadingServer asking(parentPath); // feature 559
        int parentCase = SalDirCaseSensitivity(parentPath);
        std::string parentDir(parentPath);
        if (!parentDir.empty() && parentDir.back() != '\\')
            parentDir += '\\';
        std::unordered_map<std::string, bool> sameAsOld;
        auto isOld = [&](const std::string& e)
        {
            size_t sep = e.find('\\');
            int firstLen = (int)(sep == std::string::npos ? e.size() : sep);
            if (firstLen == (int)oldKey.size() && memcmp(e.c_str(), oldKey.c_str(), firstLen) == 0)
                return true;
            if (parentCase == 1 || !SalNameEqualOrdinalCI(e.c_str(), firstLen, oldKey.c_str(), (int)oldKey.size()))
                return false;
            if (parentCase == 0)
                return true;
            // review 21: asked once per spelling (a whole expansion shares it - thousands of network opens)
            std::string first = e.substr(0, firstLen);
            auto known = sameAsOld.find(first);
            if (known == sameAsOld.end())
                known = sameAsOld.emplace(first, SalPathsAreSameFile((parentDir + first).c_str(), (parentDir + oldKey).c_str()) != FALSE).first;
            return known->second;
        };
        rs.Expanded.erase(std::remove_if(rs.Expanded.begin(), rs.Expanded.end(), isOld), rs.Expanded.end());
        std::unordered_set<std::string> have(rs.Expanded.begin(), rs.Expanded.end());
        auto add = [&](const std::string& e)
        {
            if (have.insert(e).second)
                rs.Expanded.push_back(e);
        };
        add(oldName);
        std::vector<std::string> kept = TreeStoredExpansion(st); // review 14: with those kept for a retry
        for (const std::string& e : kept)
            add(std::string(oldName) + "\\" + e);
        rs.Focus = oldName;
    }
    TreeMemoryPut(&st->Memory, rs);
    st->RememberForced = TRUE; // this one step always keeps the old root open (FR-020)
    ChangePathToDisk(HWindow, parentPath, -1, ol > 0 ? oldName : NULL);
    st->RememberForced = FALSE;
    if (!Configuration.TreeRememberExpansion)
        st->Memory.Roots.clear(); // the step's state was for this step only (review 3)
    return TRUE;
}

BOOL CFilesWindow::TreeReturnRoot(const char* path, char* root, int rootSize)
{
    // Back / Forward re-root at their entry (CTreeRerootScope): no return to the root left (review 3)
    if (Is(ptDisk) || !TreeWanted || Tree == NULL || Tree->LeftRoot.empty() || Tree->Rerooting)
        return FALSE;
    std::string rel;
    if (!SalTreeRelOfPath(Tree->LeftRoot.c_str(), path, &rel) || rel.empty())
        return FALSE; // the root itself or outside it: an ordinary change
    if (TreePathThroughTwin(Tree->LeftRoot.c_str(), path))
        return FALSE; // review 10: below the left root's twin - another folder, an ordinary change
    if ((int)Tree->LeftRoot.size() >= rootSize)
        return FALSE;
    lstrcpyn(root, Tree->LeftRoot.c_str(), rootSize);
    return TRUE;
}

// review 18/19: may the listed 'shown' (relative to the root) stand for 'asked', its spelling in
// another case? Yes when their folder says it does not tell names apart by case, or - a share that
// cannot say (review 19) - when both spellings open the same file; a case-sensitive folder's hidden D
// is another file than its shown d (review 18)
static BOOL TreeCaseSpellingIsSame(CFilesWindow* w, const std::string& asked, const char* shown, int shownLen)
{
    std::string root = w->GetPath();
    if (!root.empty() && root.back() != '\\')
        root += '\\';
    int parentLen = SalTreeParentLen(asked.c_str(), (int)asked.size());
    std::string dir = root;
    if (parentLen > 0)
        dir.append(asked, 0, parentLen);
    int cs = SalDirCaseSensitivity(dir.c_str());
    if (cs == 0)
        return TRUE;
    if (cs == 1)
        return FALSE;
    return SalPathsAreSameFile((root + asked).c_str(), (root + std::string(shown, shownLen)).c_str());
}

BOOL CFilesWindow::TreeReveal(const char* path, const char* focusName)
{
    CTreeReadWait::ResetStopped(); // TreeRevealStopped() answers for this reveal only
    // no reveal while the listing on screen is not the tree's state: a tab switch loaded another
    // tab's memory (CurrentRoot cleared) - its location must be read, not revealed in the old rows
    if (!IsTreeActive() || TreeStateOf(this)->Rerooting || Tree->CurrentRoot.empty())
        return FALSE;
    std::string rel;
    if (!SalTreeRelOfPath(GetPath(), path, &rel))
        return FALSE; // outside the root: the caller changes the path (re-roots)
    if (TreePathThroughTwin(GetPath(), path))
        return FALSE; // another folder: the caller changes the path (re-roots there)
    std::string target = rel;
    BOOL named = FALSE; // the target is a name in the folder 'rel' (below the root)
    if (focusName != NULL && focusName[0] != 0 && strchr(focusName, '\\') == NULL)
    {
        named = !rel.empty();
        if (!target.empty())
            target += "\\";
        target += focusName;
    }
    if (target.empty())
        return FALSE; // the root itself: a normal change (a refresh)
    // expand every ancestor (the folders are listed one by one; each must exist as a row). Review 13:
    // one wait for all of them - the reads inside are nested (an Esc between two folders is not
    // dropped, the wait window shows after a second of the whole reveal)
    CTreeReadWait wait(GetPath(), rel.c_str(), (int)rel.size(), TRUE, !TreeStateOf(this)->ExplicitLinks.empty());
    int start = 0;
    while (TRUE)
    {
        if (start > 0 && CTreeReadWait::Cancelled())
        {
            // stopped between two folders: the folder reached keeps the focus, the root stays
            int f = TreeFindItem(this, target.substr(0, start - 1));
            if (f >= 0)
            {
                SetCaretIndex(f, FALSE);
                EnsureItemVisibleTree(f);
            }
            PostMessage(HWindow, WM_USER_TREE_DROPKEYS, 0, 0); // review 14: the Esc that stopped it does nothing else
            return FALSE;
        }
        size_t sep = target.find('\\', start);
        if (sep == std::string::npos)
            break;
        std::string anc = target.substr(0, sep);
        size_t next = sep + 1;
        int it = TreeFindItem(this, anc);
        if (it < 0)
        {
            // the listing spells it differently (case): find it by the file system's rule - only in a
            // folder that says it ignores case (review 18: in a case-sensitive one, with D hidden, "cd
            // D\x" revealed its twin d; the classic change shows the real D)
            int total = Dirs->Count;
            for (int i = 0; i < total; i++)
            {
                CFileData* d = &Dirs->At(i);
                // no byte-length guard (rule 092): a spelling may fold to another UTF-8 length
                if (SalNameEqualOrdinalCI(d->Name, d->NameLen, anc.c_str(), (int)anc.size()) &&
                    TreeCaseSpellingIsSame(this, anc, d->Name, d->NameLen))
                {
                    it = i;
                    target.replace(0, anc.size(), std::string(d->Name, d->NameLen));
                    next = (size_t)d->NameLen + 1; // the separator after the listing's spelling
                    break;
                }
            }
        }
        if (it < 0 || it >= Dirs->Count)
            return FALSE; // not listed (hidden, filtered): a normal change
        BOOL opened = TRUE;
        if (!TreeIsExpanded(&Dirs->At(it)))
        {
            // review 26: the folders are looked into once the reveal ends (the timer), not per level
            CPanelTreeState* defer = TreeStateOf(this);
            defer->ProbeDefer++;
            opened = TreeExpand(it, TRUE, FALSE, TRUE);
            defer->ProbeDefer--;
        }
        if (!opened)
        {
            if (CTreeReadWait::Stopped())
            {
                // the user stopped reading the folder: it gets the focus, the root stays - the
                // caller changes nothing else (review 8: the classic change re-rooted inside it)
                int f = TreeFindItem(this, target.substr(0, next - 1));
                if (f >= 0)
                {
                    SetCaretIndex(f, FALSE);
                    EnsureItemVisibleTree(f);
                }
                PostMessage(HWindow, WM_USER_TREE_DROPKEYS, 0, 0); // review 18: the Esc does nothing else
            }
            return FALSE;
        }
        start = (int)next;
    }
    int item = TreeFindItem(this, target);
    if (item < 0) // review 18/19: as the folders above
    {
        int total = Dirs->Count + Files->Count;
        for (int i = 0; i < total && item < 0; i++)
        {
            CFileData* d = TreeItemAt(i);
            if (SalNameEqualOrdinalCI(d->Name, d->NameLen, target.c_str(), (int)target.size()) &&
                TreeCaseSpellingIsSame(this, target, d->Name, d->NameLen))
                item = i;
        }
    }
    if (item < 0 && named)
    {
        // the name is not listed (gone, hidden, filtered): the folder is shown and its row gets the
        // focus - not a new root there (review 4: Find's Focus on a file deleted since)
        item = TreeFindItem(this, target.substr(0, target.rfind('\\')));
    }
    if (item < 0)
        return FALSE;
    SetCaretIndex(item, FALSE);
    EnsureItemVisibleTree(item);
    IdleRefreshStates = TRUE;
    return TRUE;
}

BOOL CFilesWindow::TreeRevealMissing(HWND parent, const char* path, BOOL showError)
{
    if (!IsTreeActive() || TreeStateOf(this)->Rerooting || Tree->CurrentRoot.empty())
        return FALSE;
    std::string rel;
    if (!SalTreeRelOfPath(GetPath(), path, &rel) || rel.empty())
        return FALSE;
    if (TreePathThroughTwin(GetPath(), path))
        return FALSE; // review 9: below the root's twin - the classic change finds its folder there
    CReadingServer asking(GetPath()); // feature 559
    DWORD rootAttrs = SalGetFileAttributes(GetPath());
    if (CSalAnswering::IsGivenUp())
        return TRUE; // the panel stays as it is
    if (rootAttrs == INVALID_FILE_ATTRIBUTES || !(rootAttrs & FILE_ATTRIBUTE_DIRECTORY))
        return FALSE; // the root itself is gone: the classic change finds an existing folder (review 7)
    DWORD err;
    DWORD attrs = SalGetFileAttributes(path);
    if (CSalAnswering::IsGivenUp())
        return TRUE;
    if (attrs != INVALID_FILE_ATTRIBUTES)
    {
        if (!(attrs & FILE_ATTRIBUTE_DIRECTORY))
            return FALSE; // a file (focused, an archive opened): the caller changes the path as always
        // a folder that exists but cannot be listed: the classic change would list its nearest
        // listable ancestor - a new root below the root (review 7)
        std::string pattern = path;
        if (!pattern.empty() && pattern.back() != '\\')
            pattern += '\\';
        pattern += '*';
        WIN32_FIND_DATAW fd;
        HANDLE find = SalFindFirstFile(pattern.c_str(), &fd);
        if (find != INVALID_HANDLE_VALUE)
        {
            SalFindClose(find);
            if (CSalAnswering::IsGivenUp())
                return TRUE;
            return FALSE; // it can be listed (hidden, filtered...): the caller changes the path as always
        }
        err = GetLastError();
        if (CSalAnswering::IsGivenUp())
            return TRUE;
        if (err != ERROR_ACCESS_DENIED)
            return FALSE;
    }
    else
    {
        err = GetLastError();
        if (err != ERROR_PATH_NOT_FOUND && err != ERROR_FILE_NOT_FOUND && err != ERROR_INVALID_NAME &&
            err != ERROR_BAD_PATHNAME && err != ERROR_DIRECTORY && err != ERROR_ACCESS_DENIED)
            return FALSE; // another error (a drive or share gone): the caller reports it as always
        if (err == ERROR_ACCESS_DENIED)
        {
            // its attributes are refused but it may still be listed (review 8): then the caller
            // changes the path as always
            std::string pattern = path;
            if (!pattern.empty() && pattern.back() != '\\')
                pattern += '\\';
            pattern += '*';
            WIN32_FIND_DATAW fd;
            HANDLE find = SalFindFirstFile(pattern.c_str(), &fd);
            if (find != INVALID_HANDLE_VALUE)
            {
                SalFindClose(find);
                return CSalAnswering::IsGivenUp();
            }
        }
    }
    std::string root = GetPath();
    if (!root.empty() && root.back() != '\\')
        root += '\\';
    // the nearest folder that exists and the tree can show: its ancestors expand, it gets the focus
    // (the path itself when it exists but cannot be listed - its row is shown)
    std::string cut = attrs != INVALID_FILE_ATTRIBUTES ? rel : std::string();
    if (cut.empty())
    {
        cut = rel;
        size_t sep = cut.rfind('\\');
        cut.resize(sep == std::string::npos ? 0 : sep);
    }
    while (!cut.empty())
    {
        DWORD a = SalGetFileAttributes((root + cut).c_str());
        if (a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY) && TreeReveal((root + cut).c_str(), NULL))
            break;
        if (CTreeReadWait::Stopped())
            return TRUE; // the user stopped a read on the way: no box, nothing else (review 8)
        size_t sep = cut.rfind('\\');
        cut.resize(sep == std::string::npos ? 0 : sep);
    }
    // the first missing folder may still be shown (no automatic refresh, a change not reported yet):
    // the listing is read again (review 7) - only when that folder is really gone and its row, in any
    // spelling, is shown (review 8)
    if (attrs == INVALID_FILE_ATTRIBUTES)
    {
        size_t from = cut.empty() ? 0 : cut.size() + 1;
        size_t sep = rel.find('\\', from);
        std::string missing = rel.substr(0, sep == std::string::npos ? rel.size() : sep);
        BOOL shown = FALSE;
        for (int i = 0; i < Dirs->Count && !shown; i++)
        {
            CFileData* d = &Dirs->At(i);
            shown = SalNameEqualOrdinalCI(d->Name, d->NameLen, missing.c_str(), (int)missing.size());
        }
        DWORD gone = shown && SalGetFileAttributes((root + missing).c_str()) == INVALID_FILE_ATTRIBUTES ? GetLastError() : NO_ERROR;
        if (gone == ERROR_FILE_NOT_FOUND || gone == ERROR_PATH_NOT_FOUND) // review 9: not a denied one
        {
            HANDLES(EnterCriticalSection(&TimeCounterSection));
            int t = MyTimeCounter++;
            HANDLES(LeaveCriticalSection(&TimeCounterSection));
            PostMessage(HWindow, WM_USER_REFRESH_DIR, 0, t);
        }
    }
    if (asking.End())
        return TRUE; // the user has given up: no box, as above
    if (showError && !UnattendedClose)
    {
        CSalHeapString errBuf; // feature 525: names the whole path
        errBuf.Printf(LoadStrU8(IDS_PATHERRORFORMAT), path, GetErrorText(err));
        SalMessageBox(parent, SalBuiltMsgText(errBuf), LoadStrU8(IDS_ERRORCHANGINGDIR), MB_OK | MB_ICONEXCLAMATION);
    }
    return TRUE;
}

BOOL CFilesWindow::TreeRevealStopped()
{
    return CTreeReadWait::Stopped();
}

void CFilesWindow::EnsureItemVisibleTree(int item)
{
    if (ListBox != NULL)
        ListBox->EnsureItemVisible(item, FALSE, FALSE);
}

char* CFilesWindow::TreeSerializeMemory(BOOL forRegistry)
{
    if (Tree == NULL)
        return NULL;
    TreeCaptureState();
    if (!Configuration.TreeRememberExpansion || Tree->Memory.Roots.empty())
        return NULL;
    // a tab keeps the whole memory; only the stored value has the registry's cap (review 7: a tab
    // switch cut a large expansion to 32 KiB)
    std::string s = Tree->Memory.Serialize(forRegistry ? SAL_TREE_STATE_MAX : (size_t)-1);
    if (s.size() <= 1)
        return NULL;
    return DupStr(s.c_str());
}

void CFilesWindow::TreeSetChangeCaptured(BOOL on)
{
    if (Tree == NULL)
        return;
    if (on)
        Tree->ChangeCaptured = Tree->CurrentRoot;
    else
        Tree->ChangeCaptured.clear();
}

BOOL CFilesWindow::TreeListingUnread()
{
    return IsTreeActive() && Tree != NULL && Tree->CurrentRoot.empty();
}

BOOL CFilesWindow::TreeSetRerooting(BOOL on)
{
    if (Tree == NULL)
        return FALSE; // never a tree in this panel: nothing to reveal in
    BOOL old = Tree->Rerooting;
    Tree->Rerooting = on;
    return old;
}

void CFilesWindow::TreeLoadMemory(const char* text)
{
    CPanelTreeState* st = TreeStateOf(this);
    st->Memory.Parse(text);
    st->CurrentRoot.clear(); // the next listing takes its root's state from the memory
    st->Expanded.clear();
    st->Retry.clear();
    st->ExplicitLinks.clear();
    st->LeftRoot.clear(); // the root an archive was entered from belongs to the tab that entered it
    TreeGoneNote = tgnNone; // feature 565: so does the note
}

void CFilesWindow::TreeClearMemory()
{
    if (Tree == NULL)
        return;
    Tree->Memory.Clear();
}

// the snooper watches the root recursively while the tree shows nested rows (FR-038, D6)
void CFilesWindow::SnoopTreeWatch()
{
    BOOL want = IsTreeActive() && Tree != NULL && !Tree->Expanded.empty();
    if (want != SnoopRecursive)
    {
        SnoopRecursive = want;
        // a registered watch is replaced now; one that is not (hands off, not monitored) takes the
        // flag when it is registered again
        if (GetMonitorChanges() && AutomaticRefresh)
        {
            // the device registration as AddDirectory makes it (fileswn1.cpp): a USB disk that Windows
            // reports as fixed must stay removable safely (review 3)
            UINT driveType = GetDriveTypeNotAsking(GetPath());
            ChangeDirectory(this, GetPath(), driveType == DRIVE_REMOVABLE || driveType == DRIVE_FIXED);
        }
    }
}

// D2: Tree is a view of a disk - an archive or a plug-in FS shows Detailed while Tree stays chosen
void CFilesWindow::TreeSyncTemplate(BOOL isRefresh)
{
    if (Parent == NULL || ViewTemplate == NULL || ListBox == NULL)
        return;
    // feature 565: another place (a second listing of the same change - the first one failed - is none)
    if (Is(ptDisk) || !isRefresh && TreeGoneNote == tgnShown)
        TreeGoneNote = tgnNone;
    CViewTemplate* treeTemplate = &Parent->ViewTemplates.Items[0];
    CViewTemplate* detailed = &Parent->ViewTemplates.Items[2];
    if (!Is(ptDisk) && ViewTemplate == treeTemplate)
    {
        if (Tree != NULL)
            Tree->LeftRoot = Tree->CurrentRoot; // leaving the archive below it returns there (FR-023)
        TreeLeave();
        TreeWanted = TRUE;
        // feature 565: told in the information line, but not at the start and on a change of tabs
        if (Tree != NULL && MainWindow != NULL && !Tabs.SwitchInProgress &&
            (MainWindow->CanClose || MainWindow->CanCloseButInEndSuspendMode))
            TreeGoneNote = tgnNew;
        ViewTemplate = detailed;
        ListBox->SetMode(vmDetailed, HeaderLineVisible);
        BuildColumnsTemplate();
    }
    else if (Is(ptDisk) && TreeWanted)
    {
        TreeWanted = FALSE;
        if (Tree != NULL)
            Tree->LeftRoot.clear();
        // review 9: also from another view a third-party plug-in chose for its file system (TreeWanted
        // survives only a plug-in's choice; the user's own choice of a view clears it) - the listing is
        // read after this, so the icons come in the tree's size
        if (ViewTemplate != treeTemplate)
        {
            ViewTemplate = treeTemplate;
            ListBox->SetMode(vmDetailed, HeaderLineVisible);
            BuildColumnsTemplate();
        }
    }
}

// leaving the tree (another view, D2): the nested rows go, their state is remembered
void CFilesWindow::TreeLeave()
{
    if (Tree == NULL)
        return;
    if (QuickSearchMode || QFActive)
        TreeEndQuickSearch(); // rule 244
    TreeCaptureState();
    BOOL sleep = UseSystemIcons || UseThumbnails;
    if (sleep)
        SleepIconCacheThread();
    TreeChangingArrays = TRUE;
    std::vector<std::string> tops;
    for (int i = 0; i < Dirs->Count; i++)
    {
        CFileData* d = &Dirs->At(i);
        if (!TreeIsUpDir(d) && SalTreeDepth(d->Name, d->NameLen) == 0 &&
            Tree->Expanded.find(TreeKey(d->Name, d->NameLen)) != Tree->Expanded.end())
            tops.push_back(std::string(d->Name, d->NameLen));
    }
    int oldSel = SelectedCount;
    std::string focusName = TreeFocusName(this);
    int cut = (int)focusName.find('\\');
    if (cut > 0)
        focusName.resize(cut);
    if (!tops.empty())
        TreeRemoveUnder(this, std::string()); // every nested item (one pass)
    Tree->Expanded.clear();
    Tree->Retry.clear();
    Tree->ExplicitLinks.clear();
    Tree->Unreadable.clear();
    Tree->UnreadableWhy.clear();
    Tree->KnownEmpty.clear();
    Tree->Probed.clear();
    Tree->ProbeAllDone = FALSE;
    Tree->ProbedEmpty.clear();
    Tree->ProbeOff = FALSE;
    Tree->ProbeOffCount = 0;
    Tree->ProbeOffMs = 60000;
    Tree->RecheckSlowRounds = 0; // review 35
    Tree->RecheckNext = -1;
    Tree->RecheckHeavyNext = -1; // review 42
    Tree->RecheckHeavyPending = FALSE;
    Tree->ProbeLooksSinceOff = Tree->ProbeSlowSinceOff = 0;
    Tree->ProbeSlow = 0; // review 39
    Tree->RecheckHeavy.clear();
    Tree->ProbeUnsure.clear();
    Tree->ProbeRetried.clear();
    Tree->ProbeCapped.clear();
    Tree->ProbeStopped = FALSE; // review 29: leaving the tree
    Tree->ProbeDrvRoot.clear(); // review 36: the drive's kind again at Alt+1 (a letter mapped again meanwhile)
    Tree->Cycles.clear();
    Tree->CurrentRoot.clear();
    TreeChangingArrays = FALSE;
    if (sleep)
        WakeupIconCacheThread();
    TreeInvalidateRows();
    VisibleItemsArray.InvalidateArr();
    VisibleItemsArraySurround.InvalidateArr();
    if (!tops.empty())
    {
        int focus = TreeFindItem(this, focusName);
        FocusedIndex = focus >= 0 ? focus : 0;
        if (SelectedCount != oldSel)
            PostMessage(HWindow, WM_USER_SELCHANGED, 0, 0);
    }
}

// entering the tree on the panel's flat listing: a remembered expansion of this root is read by a
// refresh (canRefresh FALSE: the listing that follows reads it)
void CFilesWindow::TreeEnter(BOOL canRefresh)
{
    CPanelTreeState* st = TreeStateOf(this);
    st->CurrentRoot.clear(); // the next listing takes the root's state from the memory
    st->Expanded.clear();
    st->Retry.clear();
    TreeInvalidateRows();
    const CSalTreeRootState* rs = Configuration.TreeRememberExpansion ? TreeMemoryFind(&st->Memory, GetPath()) : NULL;
    // the flat listing shows the excluded names too: read it again with the masks (review 3, FR-011)
    if ((rs != NULL && !rs->Expanded.empty() || TreeMasksHide()) && canRefresh)
    {
        // review 12 (FR-022, US3-3): the refresh keeps the flat focus (the top-level folder TreeLeave
        // left it on); while it is still there, the row remembered below it gets the focus back
        if (rs != NULL && !rs->Focus.empty() && rs->Focus.size() < sizeof(NextFocusName))
        {
            std::string flat = TreeFocusName(this);
            size_t cut = rs->Focus.find('\\');
            if (cut != std::string::npos && !flat.empty() && rs->Focus.compare(0, cut, flat) == 0 && flat.size() == cut)
                memcpy(NextFocusName, rs->Focus.c_str(), rs->Focus.size() + 1);
        }
        HANDLES(EnterCriticalSection(&TimeCounterSection));
        int t1 = MyTimeCounter++;
        HANDLES(LeaveCriticalSection(&TimeCounterSection));
        PostMessage(HWindow, WM_USER_REFRESH_DIR, 0, t1);
    }
    else
    {
        st->CurrentRoot = GetPath(); // nothing to read: this listing is the tree
        if (ListBox != NULL)
            InvalidateRect(ListBox->HWindow, NULL, FALSE); // the expanders
        // review 37: not again when SelectViewTemplate looked already (a slice queued or all done)
        if (canRefresh && !(Tree != NULL && (Tree->ProbePosted || Tree->ProbeAllDone)))
            TreeProbeFolders(TRUE, FALSE); // review 27: Alt+1 without a refresh - the folders are looked into here
    }
}

// feature 565: the item the note began at; by name - a refresh or another order gives it another index
static std::string TreeGoneNoteKey(CFilesWindow* w, int item)
{
    if (item < 0 || item >= w->Dirs->Count + w->Files->Count)
        return std::string();
    BOOL dir = item < w->Dirs->Count;
    CFileData* f = dir ? &w->Dirs->At(item) : &w->Files->At(item - w->Dirs->Count);
    return (dir ? "d" : "f") + std::string(f->Name, f->NameLen);
}

void CFilesWindow::TreeGoneNoteSettle()
{
    if (TreeGoneNote != tgnNew || TreeListingDepth != 0)
        return;
    Tree->GoneNoteItem = TreeGoneNoteKey(this, GetCaretIndex());
    TreeGoneNote = tgnShown;
    if (Dirs->Count + Files->Count == 0)
        ShowEmptyInfoLine(); // a plug-in may have chosen its view after the listing
}

const char* CFilesWindow::TreeGoneNoteText(int item)
{
    if (TreeGoneNote == tgnShown && (QuickSearchMode || item != -1 && TreeGoneNoteKey(this, item) != Tree->GoneNoteItem) ||
        !TreeWanted || Is(ptDisk))
        TreeGoneNote = tgnNone;
    if (TreeGoneNote == tgnNone)
        return NULL;
    // a plug-in may have chosen another view than Detailed for its file system
    return LoadStrU8(ViewTemplate == &Parent->ViewTemplates.Items[2] ? IDS_TREE_NOTSUPPORTED_NOTE : IDS_TREE_NOTSUPPORTED);
}

// the information line's text for a folder row that is not expanded for a reason (FR-016: the
// reason on demand - when the row is focused); FALSE = an ordinary row
BOOL CFilesWindow::TreeRowNoteText(int item, char* buf, int bufSize)
{
    if (!IsTreeActive() || Tree == NULL || item < 0 || item >= Dirs->Count || bufSize <= 0)
        return FALSE;
    CFileData* f = &Dirs->At(item);
    if (TreeIsUpDir(f))
        return FALSE;
    std::string key = TreeKey(f->Name, f->NameLen);
    if (Tree->Cycles.find(key) != Tree->Cycles.end())
    {
        lstrcpyn(buf, LoadStrU8(IDS_TREE_CYCLE), bufSize); // the information line takes UTF-8
        return TRUE;
    }
    if (Tree->Unreadable.find(key) == Tree->Unreadable.end())
        return FALSE;
    auto why = Tree->UnreadableWhy.find(key);
    DWORD err = why != Tree->UnreadableWhy.end() ? why->second : ERROR_ACCESS_DENIED;
    if (err == ERROR_FILENAME_EXCED_RANGE)
        lstrcpyn(buf, LoadStrU8(IDS_TREE_TOODEEP), bufSize);
    else
    {
        _snprintf_s(buf, bufSize, _TRUNCATE, LoadStrU8(IDS_TREE_UNREADABLE), GetErrorText(err));
        SalU8TrimIncompleteTail(buf); // only shown: cut at a whole character (review 7)
    }
    return TRUE;
}

// the focused row's folder changed: the strong guide moves (FR-007)
void CFilesWindow::TreeFocusChanged()
{
    if (!IsTreeActive() || !Configuration.TreeIndentGuides || ListBox == NULL)
        return;
    CPanelTreeState* st = TreeStateOf(this);
    CFileData* f = TreeItemAt(FocusedIndex);
    std::string fp;
    if (f != NULL && !TreeIsUpDir(f))
        fp.assign(f->Name, SalTreeParentLen(f->Name, f->NameLen));
    if (fp != st->LastFocusParent)
    {
        st->LastFocusParent = fp;
        InvalidateRect(ListBox->HWindow, &ListBox->FilesRect, FALSE);
    }
}

void CFilesWindow::TreeClearHistory()
{
    TreeClearMemory();
    for (int i = 0; i < Tabs.Count(); i++)
    {
        CPanelTab* tab = Tabs.At(i);
        if (tab != NULL)
        {
            free(tab->TreeState);
            tab->TreeState = NULL;
        }
    }
    for (int i = 0; i < Tabs.Closed.Count; i++) // a reopened closed tab must not bring it back (review 3)
    {
        CPanelTab* tab = Tabs.Closed[i];
        if (tab != NULL)
        {
            free(tab->TreeState);
            tab->TreeState = NULL;
        }
    }
}

#ifdef _DEBUG
//*****************************************************************************
//
// the probe seam (Debug builds only; specs/454-panel-tree-view/contracts/probe-seam.md)
//
// The probe sends RegisterWindowMessage("TandemCommander.TreeProbe454") to a panel window:
//   wParam 0  appends the panel's state to the file TC_PROBE_TREE_DUMP names (UTF-8 lines);
//   wParam 1  the tree's key handler with LOWORD(lParam) = virtual key, HIWORD bits 1 Shift, 2 Ctrl,
//             4 Alt (keys with modifiers - the hidden desktop has no keyboard state);
//   wParam 2  focuses display row lParam;
//   wParam 3  a click on the expander of display row lParam (HIWORD bit 4 = Alt);
//   wParam 5  the Back list's entry lParam of the panel's history (2 = one step back, as Alt+Left);
//   wParam 6  Find's Focus (WM_USER_FOCUSFILE) on the "folder|name" the file TC_PROBE_FOCUS_FILE names;
//   wParam 7  ChangePathToDisk to that folder (the directory history, a plug-in's path change);
//   wParam 8  the program's change notice for that folder, "|1" = with its subfolders;
//   wParam 9  the next lParam tree reads are stopped as by Esc in their wait window (review 8);
//   wParam 10 appends a machine-readable dump (TAB-separated lines, names as hex of their UTF-8
//             bytes): H header, R rows, E/T/U/C/X state keys, M memory, Q CRT heap, G resources;
//   wParam 11 appends "barrier <lParam>" (posted: everything posted before it has been handled).

static void TreeProbeAppend(const std::string& text)
{
    WCHAR file[MAX_PATH];
    DWORD len = GetEnvironmentVariableW(L"TC_PROBE_TREE_DUMP", file, _countof(file));
    if (len == 0 || len >= _countof(file))
        return;
    HANDLE h = CreateFileW(file, FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_ALWAYS,
                           FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE)
        return;
    DWORD written;
    WriteFile(h, text.c_str(), (DWORD)text.size(), &written, NULL);
    CloseHandle(h);
}

// the hex of the bytes of 's' (the machine-readable dump: names of any encoding stay exact)
static void TreeProbeHex(std::string& out, const char* s, size_t len)
{
    static const char digits[] = "0123456789ABCDEF";
    for (size_t i = 0; i < len; i++)
    {
        out += digits[((unsigned char)s[i]) >> 4];
        out += digits[((unsigned char)s[i]) & 15];
    }
}

// op 13: the report hook writes the CRT's heap report to this file without allocating
static HANDLE TreeProbeHeapFile = INVALID_HANDLE_VALUE;
static int __cdecl TreeProbeHeapHook(int reportType, char* message, int* returnValue)
{
    if (TreeProbeHeapFile == INVALID_HANDLE_VALUE || reportType != _CRT_WARN || message == NULL)
        return FALSE;
    DWORD written;
    WriteFile(TreeProbeHeapFile, message, (DWORD)strlen(message), &written, NULL);
    if (returnValue != NULL)
        *returnValue = 0;
    return TRUE;
}

#ifdef HANDLES_ENABLE
// op 13 also writes the Debug handle monitor's table (HANDLES macros): one "HND" line per monitored
// handle - the site that created it, its type, origin and value (the table's members are protected:
// reached through member pointers of a class derived from it, never instantiated)
struct TreeProbeHandlesPeek : public C__Handles
{
    static C_HandlesDataArray C__Handles::*Table() { return &TreeProbeHandlesPeek::Handles; }
#ifdef MULTITHREADED_HANDLES_ENABLE
    static CRITICAL_SECTION C__Handles::*Lock() { return &TreeProbeHandlesPeek::CriticalSection; }
#endif
};
static void TreeProbeDumpHandles(HANDLE file)
{
#ifdef MULTITHREADED_HANDLES_ENABLE
    CRITICAL_SECTION* lock = &(__Handles.*TreeProbeHandlesPeek::Lock());
    EnterCriticalSection(lock);
#endif
    C_HandlesDataArray& table = __Handles.*TreeProbeHandlesPeek::Table();
    char line[MAX_PATH + 200];
    DWORD written;
    _snprintf_s(line, _TRUNCATE, "== HANDLES %d\r\n", table.Count);
    WriteFile(file, line, (DWORD)strlen(line), &written, NULL);
    for (int i = 0; i < table.Count; i++)
    {
        C__HandlesData& d = table[i];
        _snprintf_s(line, _TRUNCATE, "HND\t%s\t%d\t%d\t%d\t%p\r\n", d.File != NULL ? d.File : "<null>", d.Line,
                    (int)d.Handle.Type, (int)d.Handle.Origin, d.Handle.Handle);
        WriteFile(file, line, (DWORD)strlen(line), &written, NULL);
    }
#ifdef MULTITHREADED_HANDLES_ENABLE
    LeaveCriticalSection(lock);
#endif
}
#endif // HANDLES_ENABLE

static const std::string& TreeProbeKeyOf(const std::string& k)
{
    return k;
}

template <class V>
static const std::string& TreeProbeKeyOf(const std::pair<const std::string, V>& kv)
{
    return kv.first;
}

template <class SET>
static void TreeProbeKeys(std::string& out, char tag, const SET& set)
{
    for (auto it = set.begin(); it != set.end(); ++it)
    {
        out += tag;
        out += '\t';
        const std::string& k = TreeProbeKeyOf(*it);
        TreeProbeHex(out, k.c_str(), k.size());
        out += "\r\n";
    }
}

BOOL CFilesWindow::TreeProbeMessage(UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    static UINT probeMsg = RegisterWindowMessageW(L"TandemCommander.TreeProbe454");
    if (uMsg != probeMsg || probeMsg == 0)
        return FALSE;
    if (wParam == 1)
    {
        int mods = HIWORD(lParam);
        TreeOnKeyDown(LOWORD(lParam), (mods & 1) != 0, (mods & 2) != 0, (mods & 4) != 0);
        return TRUE;
    }
    if (wParam == 4)
    {
        // the first press of Shift (as OnSysKeyDown handles VK_SHIFT)
        if (Dirs->Count + Files->Count > 0)
            SelectItems = !GetSel(FocusedIndex);
        TreeShiftPressed();
        return TRUE;
    }
    if (wParam == 2)
    {
        int item = TreeItemOfRow((int)lParam);
        if (item >= 0 && item < Dirs->Count + Files->Count)
            SetCaretIndex(item, FALSE);
        return TRUE;
    }
    if (wParam == 9)
    {
        TreeProbeStopReads = (int)lParam;
        return TRUE;
    }
    if (wParam == 12)
    {
        TreeProbeRefreshBoostMs = (DWORD)lParam;
        return TRUE;
    }
    if (wParam == 13)
    {
        // the CRT debug heap's live normal and client blocks (request number, file(line), size, first
        // bytes) written to the file TC_PROBE_HEAP_DUMP names (_CrtMemDumpAllObjectsSince(NULL) through a
        // report hook that writes without allocating); then "heapdump <lParam>" appended to the dump file
        WCHAR file[MAX_PATH];
        DWORD len = GetEnvironmentVariableW(L"TC_PROBE_HEAP_DUMP", file, _countof(file));
        if (len == 0 || len >= _countof(file))
            return TRUE;
        TreeProbeHeapFile = CreateFileW(file, GENERIC_WRITE, FILE_SHARE_READ, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
        if (TreeProbeHeapFile == INVALID_HANDLE_VALUE)
            return TRUE;
        _CrtSetReportHook2(_CRT_RPTHOOK_INSTALL, TreeProbeHeapHook);
        _CrtMemDumpAllObjectsSince(NULL);
        _CrtSetReportHook2(_CRT_RPTHOOK_REMOVE, TreeProbeHeapHook);
#ifdef HANDLES_ENABLE
        TreeProbeDumpHandles(TreeProbeHeapFile);
#endif
        CloseHandle(TreeProbeHeapFile);
        TreeProbeHeapFile = INVALID_HANDLE_VALUE;
        char b[64];
        _snprintf_s(b, _TRUNCATE, "heapdump %d\r\n", (int)lParam);
        TreeProbeAppend(b);
        return TRUE;
    }
    if (wParam == 14)
    {
        TreeProbeForeground = lParam != 0;
        return TRUE;
    }
    if (wParam == 15)
    {
        TreeProbeLoadFaults(lParam); // (test phase G3) faults in the tree's folder reads
        return TRUE;
    }
    if (wParam == 11)
    {
        char b[64];
        _snprintf_s(b, _TRUNCATE, "barrier %d\r\n", (int)lParam);
        TreeProbeAppend(b);
        return TRUE;
    }
    if (wParam == 10)
    {
        std::string out;
        char num[300];
        out += "H\t";
        TreeProbeHex(out, GetPath(), strlen(GetPath()));
        _snprintf_s(num, _TRUNCATE, "\t%d\t%d\t%d\t%d\t%d\t%d\t%d\t%d\t%d\t%d\t%d\t",
                    TreeRowOfItem(FocusedIndex), SelectedCount, QFActive, Tabs.ActiveIndex, IsTreeActive(),
                    GetViewTemplateIndex(), TreeWanted, Tabs.Count(), QuickSearchMode, Dirs->Count + Files->Count,
                    Is(ptDisk));
        out += num;
        if (Tree != NULL)
            TreeProbeHex(out, Tree->CurrentRoot.c_str(), Tree->CurrentRoot.size());
        out += "\r\n";
        int total = Dirs->Count + Files->Count;
        for (int r = 0; r < total; r++)
        {
            int i = TreeItemOfRow(r);
            CFileData* f = TreeItemAt(i);
            if (f == NULL)
                continue;
            std::string flags;
            if (i == FocusedIndex)
                flags += 'F';
            if (f->Selected)
                flags += 'S';
            if (TreeIsExpanded(f))
                flags += 'E';
            if (TreeIsUnreadable(f))
                flags += 'U';
            if (i < Dirs->Count && !TreeMayExpand(i) && !TreeIsUpDir(f))
                flags += '-';
            if (flags.empty())
                flags = ".";
            _snprintf_s(num, _TRUNCATE, "R\t%d\t%d\t%s\t%s\t", r, TreeDepthOf(i), i < Dirs->Count ? "D" : "F", flags.c_str());
            out += num;
            TreeProbeHex(out, f->Name, f->NameLen);
            out += "\r\n";
        }
        if (Tree != NULL)
        {
            TreeProbeKeys(out, 'E', Tree->Expanded);
            TreeProbeKeys(out, 'T', Tree->Retry);
            TreeProbeKeys(out, 'U', Tree->Unreadable);
            TreeProbeKeys(out, 'C', Tree->Cycles);
            TreeProbeKeys(out, 'X', Tree->ExplicitLinks);
            std::string mem = Tree->Memory.Serialize((size_t)-1);
            out += "M\t";
            TreeProbeHex(out, mem.c_str(), mem.size());
            _snprintf_s(num, _TRUNCATE, "\t%d\r\n", (int)Tree->Memory.Roots.size());
            out += num;
        }
        int crtOk = _CrtCheckMemory() ? 1 : 0;
        _CrtMemState ms;
        _CrtMemCheckpoint(&ms);
        DWORD handles = 0;
        GetProcessHandleCount(GetCurrentProcess(), &handles);
        int side = this == MainWindow->LeftPanel ? 0 : 1;
        _snprintf_s(num, _TRUNCATE, "Q\t%d\t%Iu\t%Iu\r\nG\t%u\t%u\t%u\r\nP\t%u\t%u\t%d\t%d\t%d\r\nEND\r\n", crtOk, ms.lCounts[_NORMAL_BLOCK],
                    ms.lSizes[_NORMAL_BLOCK], GetGuiResources(GetCurrentProcess(), GR_GDIOBJECTS),
                    GetGuiResources(GetCurrentProcess(), GR_USEROBJECTS), handles, TreeProbeRefreshCount[side],
                    TreeProbeRefreshMsSum[side], side, this == MainWindow->GetActivePanel() ? 1 : 0,
                    TreeRefreshTimerSet || InactiveRefreshTimerSet ? 1 : 0);
        // (test phase G3) "A": the tree's folder reads so far (both panels) and each fault's hits; it
        // goes before "END" (the reader waits for that line)
        out += num;
        out.resize(out.size() - 5);
        _snprintf_s(num, _TRUNCATE, "A\t%u", TreeProbeFolderReads);
        out += num;
        for (const CTreeProbeFault& f : TreeProbeFaults)
        {
            _snprintf_s(num, _TRUNCATE, "\t%u", f.Hits);
            out += num;
        }
        out += "\r\nEND\r\n";
        TreeProbeAppend(out);
        return TRUE;
    }
    if (wParam == 5)
    {
        if (PathHistory != NULL)
            PathHistory->Execute((int)lParam, FALSE, this);
        return TRUE;
    }
    if (wParam == 6)
    {
        // Find's Focus: the file TC_PROBE_FOCUS_FILE names holds "folder|name" (UTF-8)
        WCHAR file[MAX_PATH];
        DWORD len = GetEnvironmentVariableW(L"TC_PROBE_FOCUS_FILE", file, _countof(file));
        if (len == 0 || len >= _countof(file))
            return TRUE;
        HANDLE h = CreateFileW(file, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING,
                               FILE_ATTRIBUTE_NORMAL, NULL);
        if (h == INVALID_HANDLE_VALUE)
            return TRUE;
        // test phase G4: a whole long path (a folder name of 255 CJK characters is 765 bytes) - the
        // former 2 * MAX_PATH + 2 bytes cut such a path in the middle of a character (harness defect)
        std::vector<char> bufv(2 * SAL_MAX_PATH_UTF8 + 2);
        char* buf = bufv.data();
        DWORD read = 0;
        BOOL ok = ReadFile(h, buf, (DWORD)bufv.size() - 1, &read, NULL);
        CloseHandle(h);
        if (!ok)
            return TRUE;
        buf[read] = 0;
        char* sep = strchr(buf, '|');
        if (sep == NULL)
            return TRUE;
        *sep = 0;
        SendMessage(HWindow, WM_USER_FOCUSFILE, (WPARAM)(sep + 1), (LPARAM)buf);
        return TRUE;
    }
    if (wParam == 7 || wParam == 8)
    {
        // a direct disk path change (the directory history, a plug-in's ChangePanelPathToDisk) to the
        // folder the file TC_PROBE_FOCUS_FILE names as "folder|name" (the name optional)
        WCHAR file[MAX_PATH];
        DWORD len = GetEnvironmentVariableW(L"TC_PROBE_FOCUS_FILE", file, _countof(file));
        if (len == 0 || len >= _countof(file))
            return TRUE;
        HANDLE h = CreateFileW(file, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING,
                               FILE_ATTRIBUTE_NORMAL, NULL);
        if (h == INVALID_HANDLE_VALUE)
            return TRUE;
        // test phase G4: a whole long path (a folder name of 255 CJK characters is 765 bytes) - the
        // former 2 * MAX_PATH + 2 bytes cut such a path in the middle of a character (harness defect)
        std::vector<char> bufv(2 * SAL_MAX_PATH_UTF8 + 2);
        char* buf = bufv.data();
        DWORD read = 0;
        BOOL ok = ReadFile(h, buf, (DWORD)bufv.size() - 1, &read, NULL);
        CloseHandle(h);
        if (!ok)
            return TRUE;
        buf[read] = 0;
        char* sep = strchr(buf, '|');
        if (sep != NULL)
            *sep++ = 0;
        if (wParam == 8)
            MainWindow->PostChangeOnPathNotification(buf, sep != NULL && *sep == '1');
        else
            ChangePathToDisk(HWindow, buf, -1, sep != NULL && *sep != 0 ? sep : NULL);
        return TRUE;
    }
    if (wParam == 3)
    {
        int item = TreeItemOfRow(LOWORD(lParam));
        if (item >= 0 && item < Dirs->Count)
        {
            SetCaretIndex(item, FALSE);
            int x = ListBox->FilesRect.left - ListBox->XOffset + TreeDepthOf(item) * TreeIndentPx() + 2;
            TreeOnClick(item, x, (HIWORD(lParam) & 4) != 0);
        }
        return TRUE;
    }
    CSalHeapArray<char, 2 * SAL_MAX_PATH_UTF8 + 200> lineBuf;
    char* line = lineBuf.Get();
    if (line == NULL)
        return TRUE;
    std::string out;
    _snprintf_s(line, lineBuf.Size(), _TRUNCATE, "== panel=%s path=%s tmpl=%d tree=%d wanted=%d focus=%d sel=%d top=%d snoopRec=%d qf=%d indent=%d tabs=%d tab=%d nameW=%d boxW=%d narrowed=%d xoff=%d itemW=%d\r\n",
                this == MainWindow->LeftPanel ? "L" : "R", GetPath(), GetViewTemplateIndex(), IsTreeActive(),
                TreeWanted, TreeRowOfItem(FocusedIndex), SelectedCount, ListBox != NULL ? ListBox->GetTopIndex() : -1,
                SnoopRecursive, QFActive, TreeIndentPx(), Tabs.Count(), Tabs.ActiveIndex,
                Columns.Count > 0 ? (int)Columns[0].Width : -1,
                ListBox != NULL ? (int)(ListBox->FilesRect.right - ListBox->FilesRect.left) : -1, NarrowedNameColumn,
                ListBox != NULL ? ListBox->GetXOffset() : -1, ListBox != NULL ? ListBox->GetItemWidth() : -1);
    out += line;
    if (Tree != NULL)
    {
        _snprintf_s(line, lineBuf.Size(), _TRUNCATE, "   root=%s expanded=%d memory=%d\r\n", Tree->CurrentRoot.c_str(),
                    (int)Tree->Expanded.size(), (int)Tree->Memory.Roots.size());
        out += line;
    }
#ifdef _DEBUG
    if (StatusLine != NULL && StatusLine->GetTextForProbe() != NULL)
    {
        out += "   info=";
        out += StatusLine->GetTextForProbe();
        out += "\r\n";
    }
#endif
    int total = Dirs->Count + Files->Count;
    for (int r = 0; r < total; r++)
    {
        int i = TreeItemOfRow(r);
        CFileData* f = TreeItemAt(i);
        if (f == NULL)
            continue;
        _snprintf_s(line, lineBuf.Size(), _TRUNCATE, "row %d item=%d d=%d %s %s%s%s%s%s%s pfx=%d\r\n", r, i, TreeDepthOf(i), i < Dirs->Count ? "D" : "F",
                    f->Name, i == FocusedIndex ? " [F]" : "", f->Selected ? " [S]" : "", TreeIsExpanded(f) ? " [E]" : "",
                    TreeIsUnreadable(f) ? " [U]" : "", (i < Dirs->Count && !TreeMayExpand(i) && !TreeIsUpDir(f)) ? " [-]" : "",
                    TreePrefixWidth(i));
        out += line;
    }
    if (Tree != NULL)
    {
        std::string mem = Tree->Memory.Serialize();
        for (size_t k = 0; k < mem.size(); k++)
            if (mem[k] == SAL_TREE_STATE_FIELD)
                mem[k] = '>';
        out += "   memory=" + mem + "\r\n";
    }
    TreeProbeAppend(out);
    return TRUE;
}
#endif // _DEBUG

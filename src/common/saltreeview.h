// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

//*****************************************************************************
//
// saltreeview.h
//
// Feature 454 (the panel's Tree view, Alt+1): the pure rules of the tree,
// header-only, checked by saltests (TestTreeView454).
//
// A tree row is an ordinary panel item whose name is its path relative to the
// tree's root ("src\app\main.cpp"; separator '\', never a leading, trailing or
// doubled one). Depth, parent and the last component are derived from that
// name. Names are WTF-8 (feature 066); "the same name" is the file system's
// rule (feature 092) - compared component by component with
// SalNameOrderEqualCI, never by a byte-length guard.
//
//*****************************************************************************

#include <string>
#include <vector>
#include <unordered_map>
#include <algorithm>

#include "salnameorder.h"

#define SAL_TREE_INDENT_MIN 1
#define SAL_TREE_INDENT_MAX 12
#define SAL_TREE_INDENT_DEFAULT 4
#define SAL_TREE_LIMIT_MIN 100
#define SAL_TREE_LIMIT_MAX 100000
#define SAL_TREE_LIMIT_DEFAULT 5000
#define SAL_TREE_ROOTS_MAX 10        // roots remembered per tab (FR-022)
#define SAL_TREE_STATE_MAX 32768     // bytes of one stored "Tree State" value
#define SAL_TREE_STATE_LOAD_MAX 1048576 // longest value read (the portable edition expands $(PortableDir))
#define SAL_TREE_STATE_RECORD '|'    // separates root records (never in a file name)
#define SAL_TREE_STATE_FIELD '\x1F'  // separates fields of a record (never in a file name)
#define SAL_TREE_CFG_PAGE_INSERTED 14 // index of the Tree View configuration page

// number of '\' in a relative name = its depth (0 = a child of the root)
inline int SalTreeDepth(const char* rel, int len)
{
    int d = 0;
    for (int i = 0; i < len; i++)
        if (rel[i] == '\\')
            d++;
    return d;
}

// length of the parent part of a relative name (without the separator); 0 = the root
inline int SalTreeParentLen(const char* rel, int len)
{
    for (int i = len - 1; i >= 0; i--)
        if (rel[i] == '\\')
            return i;
    return 0;
}

// the last component of a relative name; '*compLen' receives its length
inline const char* SalTreeLastComponent(const char* rel, int len, int* compLen)
{
    int start = 0;
    for (int i = len - 1; i >= 0; i--)
    {
        if (rel[i] == '\\')
        {
            start = i + 1;
            break;
        }
    }
    if (compLen != NULL)
        *compLen = len - start;
    return rel + start;
}

// pixels of one indentation level: 'chars' average characters of the panel font,
// never narrower than a small icon + 2 px (FR-006); 'chars' is clamped to 1..12
inline int SalTreeIndentPx(int chars, int avgCharW, int smallIcon)
{
    if (chars < SAL_TREE_INDENT_MIN)
        chars = SAL_TREE_INDENT_MIN;
    if (chars > SAL_TREE_INDENT_MAX)
        chars = SAL_TREE_INDENT_MAX;
    int px = chars * (avgCharW > 0 ? avgCharW : 1);
    int floorPx = smallIcon + 2;
    return px < floorPx ? floorPx : px;
}

inline int SalTreeClampIndent(int chars)
{
    return chars < SAL_TREE_INDENT_MIN ? SAL_TREE_INDENT_DEFAULT : chars > SAL_TREE_INDENT_MAX ? SAL_TREE_INDENT_MAX
                                                                                              : chars;
}

inline int SalTreeClampLimit(int limit)
{
    return limit < SAL_TREE_LIMIT_MIN ? SAL_TREE_LIMIT_MIN : limit > SAL_TREE_LIMIT_MAX ? SAL_TREE_LIMIT_MAX
                                                                                        : limit;
}

// The view template stored for a panel or a tab: Tree is stored as "View Type" 2 (Detailed, what
// 0.4.0 and older understand) plus "Tree" 1. An older version that changed the view rewrites
// "View Type" but leaves "Tree" as it was, so "Tree" 1 counts only with "View Type" 2.
inline DWORD SalTreeStoredView(DWORD viewType, BOOL treeFound, DWORD treeValue)
{
    return treeFound && treeValue == 1 && viewType == 2 ? 0 : viewType;
}

// How long a panel waits after its last refresh before it refreshes for a change the snooper reported
// (ms). A tree watches its whole subtree and is told about every write below its root; its refresh
// re-reads every expanded folder, so a busy subtree must not keep the panel reading: at least
// 'treePause' and twice the last refresh's duration, at most 'maxPause' (reviews 3, 4: the panel
// waits, not the snooper - the snooper's pause would stop the other panel's watch too). Without a
// subtree watch: 'basePause'.
inline DWORD SalTreeRefreshPause(BOOL treeWatch, DWORD refreshMs, DWORD basePause, DWORD treePause, DWORD maxPause)
{
    if (!treeWatch)
        return basePause;
    DWORD pause = refreshMs > maxPause / 2 ? maxPause : 2 * refreshMs;
    if (pause < treePause)
        pause = treePause;
    return pause > maxPause ? maxPause : pause;
}

// Review 18/19: the pause follows the shorter of the tree's last two refreshes - one that hung on a
// share for a moment does not hold the next change back for minutes; the first refresh after a path
// change has no earlier one (SAL_TREE_NO_REFRESH) and is followed alone.
#define SAL_TREE_NO_REFRESH 0xFFFFFFFFu
inline DWORD SalTreeRefreshBasis(DWORD lastMs, DWORD prevMs)
{
    return prevMs < lastMs ? prevMs : lastMs;
}

// The remembered roots of a panel or tab ("Tree State") are written to the configuration only with
// both *Save history* and *Remember expanded folders* on (FR-042, PRIVACY.md); otherwise none is.
inline BOOL SalTreeStoresState(BOOL saveHistory, BOOL rememberExpansion)
{
    return saveHistory && rememberExpansion;
}

// TRUE when 'rel' lies strictly under 'folder' ("a\b" is under "a"; "ab" is not);
// an empty 'folder' is the root: every non-empty name is under it
inline BOOL SalTreeIsUnder(const char* rel, int relLen, const char* folder, int folderLen)
{
    if (folderLen == 0)
        return relLen > 0;
    if (relLen <= folderLen || rel[folderLen] != '\\')
        return FALSE;
    // the names of one panel listing spell a parent the same way: byte equality is
    // the identity here (both come from the same folder's listing)
    return memcmp(rel, folder, folderLen) == 0;
}

// TRUE when 'a' and 'b' are items of one folder (the selection rule, FR-032)
inline BOOL SalTreeSameFolder(const char* a, int aLen, const char* b, int bLen)
{
    int pa = SalTreeParentLen(a, aLen);
    int pb = SalTreeParentLen(b, bLen);
    return pa == pb && memcmp(a, b, pa) == 0;
}

// TRUE when 'folder' is the folder row that holds 'rel' itself (one level up, not any ancestor); a
// drop of 'rel' onto it would move it into the folder it is in (review 14)
inline BOOL SalTreeIsParentOf(const char* folder, int folderLen, const char* rel, int relLen)
{
    return folderLen > 0 && SalTreeParentLen(rel, relLen) == folderLen && SalTreeIsUnder(rel, relLen, folder, folderLen);
}

// splits an absolute or relative path into its components (empty ones skipped)
inline void SalTreeSplit(const char* path, std::vector<std::string>* comps)
{
    comps->clear();
    const char* s = path;
    while (*s != 0)
    {
        const char* e = s;
        while (*e != 0 && *e != '\\' && *e != '/')
            e++;
        if (e > s)
            comps->push_back(std::string(s, e - s));
        s = (*e != 0) ? e + 1 : e;
    }
}

// review 9: two roots spelled the same - the volume ("C:", "\\server\share") by the file system's
// name rule (never case-sensitive), every folder below it byte for byte; separators and a trailing
// one do not count
inline BOOL SalTreeRootsSameSpelling(const char* a, const char* b)
{
    std::vector<std::string> x, y;
    SalTreeSplit(a, &x);
    SalTreeSplit(b, &y);
    BOOL uncA = a[0] == '\\' && a[1] == '\\';
    BOOL uncB = b[0] == '\\' && b[1] == '\\';
    if (uncA != uncB || x.size() != y.size() || x.empty())
        return FALSE;
    size_t volume = uncA ? 2 : 1;
    for (size_t i = 0; i < x.size(); i++)
    {
        if (i < volume ? !SalNameOrderEqualCI(x[i].c_str(), (int)x[i].size(), y[i].c_str(), (int)y[i].size())
                       : x[i] != y[i])
            return FALSE;
    }
    return TRUE;
}

// review 20: the folders in which two spellings of one path (equal by the name rule component for
// component) spell a component otherwise - each a folder that, telling names apart by case, may hold
// two of them; from the volume down, in a's spelling ("C:\" for the drive's root). The volume itself
// never counts.
inline void SalTreePartingFolders(const char* a, const char* b, std::vector<std::string>* folders)
{
    folders->clear();
    std::vector<std::string> x, y;
    SalTreeSplit(a, &x);
    SalTreeSplit(b, &y);
    BOOL unc = a[0] == '\\' && a[1] == '\\';
    size_t volume = unc ? 2 : 1;
    std::string cur = unc ? "\\\\" : "";
    for (size_t i = 0; i < x.size() && i < y.size(); i++)
    {
        if (i >= volume && x[i] != y[i])
            folders->push_back(i == volume ? cur + "\\" : cur);
        if (i > 0)
            cur += '\\';
        cur += x[i];
    }
}

// review 8: 'target' lies under 'root' by the file system's name rule (SalTreeRelOfPath) but spells
// a folder below the volume otherwise ("C:\cs\d" for the root "C:\cs\D"): returns TRUE and the
// target's own spelling of the root in '*spelled' - in a case-sensitive folder it may be a twin, which
// the caller tells apart by identity. The volume ("C:", "\\server\share") is never case-sensitive.
inline BOOL SalTreeRootSpelledOtherwise(const char* root, const char* target, std::string* spelled)
{
    spelled->clear();
    std::vector<std::string> r, t;
    SalTreeSplit(root, &r);
    SalTreeSplit(target, &t);
    BOOL unc = root[0] == '\\' && root[1] == '\\';
    size_t volume = unc ? 2 : 1;
    if (t.size() < r.size())
        return FALSE;
    BOOL differs = FALSE;
    for (size_t i = volume; i < r.size() && !differs; i++)
        differs = r[i] != t[i];
    if (!differs)
        return FALSE;
    *spelled = unc ? "\\\\" : "";
    for (size_t i = 0; i < r.size(); i++)
    {
        if (i > 0)
            *spelled += '\\';
        *spelled += t[i];
    }
    return TRUE;
}

// reveal or re-root (FR-021): when 'target' is 'root' or lies under it by whole
// components (the file system's name rule), returns TRUE and the relative path
// in '*rel' (empty = the root itself); otherwise FALSE (the tree re-roots)
inline BOOL SalTreeRelOfPath(const char* root, const char* target, std::string* rel)
{
    rel->clear();
    std::vector<std::string> r, t;
    SalTreeSplit(root, &r);
    SalTreeSplit(target, &t);
    if (r.empty() || t.size() < r.size())
        return FALSE;
    // a UNC root "\\server\share" and a drive "C:" must agree on their kind
    BOOL rUnc = root[0] == '\\' && root[1] == '\\';
    BOOL tUnc = target[0] == '\\' && target[1] == '\\';
    if (rUnc != tUnc)
        return FALSE;
    for (size_t i = 0; i < r.size(); i++)
    {
        if (!SalNameOrderEqualCI(r[i].c_str(), (int)r[i].size(), t[i].c_str(), (int)t[i].size()))
            return FALSE;
    }
    for (size_t i = r.size(); i < t.size(); i++)
    {
        if (t[i] == "." || t[i] == "..")
        {
            rel->clear();
            return FALSE;
        }
        if (!rel->empty())
            rel->push_back('\\');
        rel->append(t[i]);
    }
    return TRUE;
}

// the folder (relative, "" = root) new items go to (FR-033): a focused folder,
// else the focused file's folder, else (nothing focused or "..") the root
inline std::string SalTreeTargetFolder(const char* focusRel, int focusLen, BOOL focusIsDir, BOOL focusIsUpDir)
{
    if (focusRel == NULL || focusLen <= 0 || focusIsUpDir)
        return std::string();
    if (focusIsDir)
        return std::string(focusRel, focusLen);
    return std::string(focusRel, SalTreeParentLen(focusRel, focusLen));
}

// a stored relative name is usable: not empty, not absolute, no empty, "." or ".."
// component, no ':' (drive) and no separator at either end
inline BOOL SalTreeRelValid(const char* rel)
{
    if (rel == NULL || rel[0] == 0 || rel[0] == '\\' || rel[0] == '/')
        return FALSE;
    const char* s = rel;
    while (TRUE)
    {
        const char* e = s;
        while (*e != 0 && *e != '\\')
        {
            if (*e == ':' || *e == '/' || *e == SAL_TREE_STATE_FIELD || *e == SAL_TREE_STATE_RECORD)
                return FALSE;
            e++;
        }
        int n = (int)(e - s);
        if (n == 0 || (n == 1 && s[0] == '.') || (n == 2 && s[0] == '.' && s[1] == '.'))
            return FALSE;
        if (*e == 0)
            return TRUE;
        s = e + 1;
    }
}

//*****************************************************************************
// display order (data-model.md section 3)

struct CSalTreeOrderItem
{
    const char* Name; // relative name
    int Len;
    BOOL IsDir;
    BOOL IsUpDir; // ".." (always first)
};

// 'siblingLess(i, j)' orders two items of the same folder and kind (indexes into
// 'items'); the result 'order' lists item indexes in display order: "..", then
// depth-first per folder: its folders, each followed by its subtree, then its
// files; an item whose parent is not shown is appended at the end
template <class LESS>
void SalTreeBuildOrder(const std::vector<CSalTreeOrderItem>& items, LESS siblingLess, std::vector<int>* order)
{
    order->clear();
    int n = (int)items.size();
    order->reserve(n);
    std::vector<int> idx;
    idx.reserve(n);
    for (int i = 0; i < n; i++)
    {
        if (items[i].IsUpDir)
            order->push_back(i);
        else
            idx.push_back(i);
    }
    // group by parent (bytes), folders before files, then the panel's sibling order
    std::stable_sort(idx.begin(), idx.end(), [&](int a, int b)
                     {
                         const CSalTreeOrderItem& x = items[a];
                         const CSalTreeOrderItem& y = items[b];
                         int px = SalTreeParentLen(x.Name, x.Len);
                         int py = SalTreeParentLen(y.Name, y.Len);
                         int m = px < py ? px : py;
                         int c = memcmp(x.Name, y.Name, m);
                         if (c != 0)
                             return c < 0;
                         if (px != py)
                             return px < py;
                         if (x.IsDir != y.IsDir)
                             return x.IsDir != FALSE;
                         return siblingLess(a, b) ? true : false;
                     });
    // parent -> [first, last) in 'idx'
    std::unordered_map<std::string, std::pair<int, int>> groups;
    for (int k = 0; k < (int)idx.size();)
    {
        const CSalTreeOrderItem& it = items[idx[k]];
        int p = SalTreeParentLen(it.Name, it.Len);
        int e = k + 1;
        while (e < (int)idx.size())
        {
            const CSalTreeOrderItem& it2 = items[idx[e]];
            if (SalTreeParentLen(it2.Name, it2.Len) != p || memcmp(it2.Name, it.Name, p) != 0)
                break;
            e++;
        }
        groups[std::string(it.Name, p)] = std::make_pair(k, e);
        k = e;
    }
    std::vector<char> placed(n, 0);
    for (int i = 0; i < (int)order->size(); i++)
        placed[(*order)[i]] = 1;
    // explicit stack of (group cursor, group end) - deep trees never recurse
    std::vector<std::pair<int, int>> stack;
    auto root = groups.find(std::string());
    if (root != groups.end())
        stack.push_back(root->second);
    while (!stack.empty())
    {
        std::pair<int, int>& top = stack.back();
        if (top.first >= top.second)
        {
            stack.pop_back();
            continue;
        }
        int item = idx[top.first++];
        order->push_back(item);
        placed[item] = 1;
        if (items[item].IsDir)
        {
            auto g = groups.find(std::string(items[item].Name, items[item].Len));
            if (g != groups.end())
                stack.push_back(g->second);
        }
    }
    for (int k = 0; k < (int)idx.size(); k++) // orphans (not expected after a consistent rebuild)
        if (!placed[idx[k]])
            order->push_back(idx[k]);
}

//*****************************************************************************
// the remembered roots of a tab (data-model.md section 5)

struct CSalTreeRootState
{
    std::string Root;                  // absolute path of the root (as the panel shows it)
    std::string Focus;                 // focused relative name ("" = none)
    std::vector<std::string> Expanded; // expanded relative names
};

class CSalTreeStateList
{
public:
    std::vector<CSalTreeRootState> Roots; // newest first, at most SAL_TREE_ROOTS_MAX

    // review 9: the same spelling below the volume - roots D and d of a case-sensitive folder are two
    // records; a record spelled otherwise is found by FindFolded and the caller decides by identity
    static BOOL SameRoot(const std::string& a, const std::string& b)
    {
        return SalTreeRootsSameSpelling(a.c_str(), b.c_str());
    }

    const CSalTreeRootState* Find(const char* root) const
    {
        for (size_t i = 0; i < Roots.size(); i++)
            if (SameRoot(Roots[i].Root, root))
                return &Roots[i];
        return NULL;
    }

    // the index of the newest record of 'root' spelled otherwise (the file system's name rule) from
    // index 'from' on, -1 = none
    int FindFolded(const char* root, int from = 0) const
    {
        for (size_t i = from < 0 ? 0 : (size_t)from; i < Roots.size(); i++)
        {
            std::string rel;
            if (!SameRoot(Roots[i].Root, root) && SalTreeRelOfPath(Roots[i].Root.c_str(), root, &rel) && rel.empty())
                return (int)i;
        }
        return -1;
    }

    void RemoveAt(int i)
    {
        if (i >= 0 && i < (int)Roots.size())
            Roots.erase(Roots.begin() + i);
    }

    // stores 'st' as the newest record (replacing one of the same root), keeps at most 10
    void Put(const CSalTreeRootState& st)
    {
        for (size_t i = 0; i < Roots.size(); i++)
        {
            if (SameRoot(Roots[i].Root, st.Root))
            {
                Roots.erase(Roots.begin() + i);
                break;
            }
        }
        Roots.insert(Roots.begin(), st);
        if (Roots.size() > SAL_TREE_ROOTS_MAX)
            Roots.resize(SAL_TREE_ROOTS_MAX);
    }

    void Clear() { Roots.clear(); }

    // "1|root\x1Ffocus\x1Fexp1\x1Fexp2|root2..." of at most 'cap' bytes: shallow
    // expanded entries first; an entry that does not fit is dropped whole, a root
    // record whose root and focus do not fit is dropped whole (with the older ones)
    std::string Serialize(size_t cap = SAL_TREE_STATE_MAX) const
    {
        std::string out = "1";
        for (size_t i = 0; i < Roots.size(); i++)
        {
            const CSalTreeRootState& st = Roots[i];
            // a root holding a separator (a name made outside Win32) would split its record (review 3)
            if (st.Root.empty() || st.Root.find(SAL_TREE_STATE_FIELD) != std::string::npos ||
                st.Root.find(SAL_TREE_STATE_RECORD) != std::string::npos)
                continue;
            std::string rec;
            rec.push_back(SAL_TREE_STATE_RECORD);
            rec += st.Root;
            rec.push_back(SAL_TREE_STATE_FIELD);
            if (SalTreeRelValid(st.Focus.c_str()))
                rec += st.Focus;
            if (out.size() + rec.size() > cap)
                break;
            // the depth is measured once per entry (review 7: the comparator measured it per compare)
            std::vector<std::pair<int, size_t>> order;
            order.reserve(st.Expanded.size());
            for (size_t k = 0; k < st.Expanded.size(); k++)
                order.push_back(std::make_pair(SalTreeDepth(st.Expanded[k].c_str(), (int)st.Expanded[k].size()), k));
            std::stable_sort(order.begin(), order.end(), [](const std::pair<int, size_t>& a, const std::pair<int, size_t>& b)
                             { return a.first < b.first; });
            for (size_t o = 0; o < order.size(); o++)
            {
                const std::string& e = st.Expanded[order[o].second];
                if (!SalTreeRelValid(e.c_str()))
                    continue;
                if (out.size() + rec.size() + 1 + e.size() > cap)
                    continue; // dropped whole
                rec.push_back(SAL_TREE_STATE_FIELD);
                rec += e;
            }
            out += rec;
        }
        return out;
    }

    // parses a stored value; unknown versions and invalid entries are skipped
    void Parse(const char* s)
    {
        Roots.clear();
        if (s == NULL || s[0] != '1' || (s[1] != 0 && s[1] != SAL_TREE_STATE_RECORD))
            return;
        const char* p = s + 1;
        while (*p == SAL_TREE_STATE_RECORD && Roots.size() < SAL_TREE_ROOTS_MAX)
        {
            p++;
            const char* e = p;
            while (*e != 0 && *e != SAL_TREE_STATE_RECORD)
                e++;
            std::string rec(p, e - p);
            p = e;
            std::vector<std::string> f;
            size_t a = 0;
            while (TRUE)
            {
                size_t b = rec.find(SAL_TREE_STATE_FIELD, a);
                f.push_back(rec.substr(a, b == std::string::npos ? std::string::npos : b - a));
                if (b == std::string::npos)
                    break;
                a = b + 1;
            }
            CSalTreeRootState st;
            st.Root = f[0];
            // an absolute root only: "C:\..." or "\\server\share..." (test phase G4: "C:" and "C:x" are
            // relative to a drive's current folder - never a root the panel had)
            char drive = st.Root.empty() ? 0 : st.Root[0];
            BOOL abs = (st.Root.size() >= 3 && (drive >= 'A' && drive <= 'Z' || drive >= 'a' && drive <= 'z') &&
                        st.Root[1] == ':' && st.Root[2] == '\\') ||
                       (st.Root.size() >= 3 && st.Root[0] == '\\' && st.Root[1] == '\\');
            if (!abs)
                continue;
            if (f.size() > 1 && SalTreeRelValid(f[1].c_str()))
                st.Focus = f[1];
            for (size_t k = 2; k < f.size(); k++)
                if (SalTreeRelValid(f[k].c_str()))
                    st.Expanded.push_back(f[k]);
            BOOL dup = FALSE;
            for (size_t k = 0; k < Roots.size(); k++)
                if (SameRoot(Roots[k].Root, st.Root))
                    dup = TRUE;
            if (!dup)
                Roots.push_back(st);
        }
    }
};

// feature 454: the Tree View page was inserted after Views (index 14); a page index
// a tab's in-memory "Tree State" (no cap - a tab switch keeps the whole expansion, review 7) as the
// value stored in the registry: at most SAL_TREE_STATE_MAX bytes, shallow entries first
inline std::string SalTreeStateForRegistry(const char* s)
{
    CSalTreeStateList list;
    list.Parse(s);
    return list.Serialize(SAL_TREE_STATE_MAX);
}

// remembered by a configuration without the tree values points one page too early
inline int SalCfgPageIndexFrom453(int index)
{
    return index < SAL_TREE_CFG_PAGE_INSERTED ? index : index + 1;
}

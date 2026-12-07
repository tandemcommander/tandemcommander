// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later
//
// salgitpatch.h - feature 449 (Git Client): the unified diff model of the on-request diff window
// (Q041, Q042), side-by-side alignment, intra-line changes, the partial patch builder for hunk and
// line staging (FR-059..FR-062, research D9) and the text encoding choice for display (Q043, D10).
// Pure; bytes are kept exactly (CR, missing final newline): a partial patch changes nothing but
// the selected lines (FR-061, SC-006).

#pragma once

#include <string>
#include <vector>
#include <cstring>
#include <cstdlib>
#include <cstdint>
#include <algorithm>

//*****************************************************************************
//
// model
//

enum CSalGitDiffKind
{
    sgdkModified,
    sgdkAdded,
    sgdkDeleted,
    sgdkRenamed,
    sgdkCopied,
    sgdkModeOnly,
};

struct CSalGitDiffLine
{
    char Op = ' ';               // ' ', '+', '-'
    std::string Bytes;           // the line without its '\n' ('\r' kept)
    bool NoNewlineAtEnd = false; // followed by "\ No newline at end of file"
    int OldNo = 0, NewNo = 0;    // 1-based line numbers (0 = not on that side)
};

struct CSalGitHunk
{
    int OldStart = 0, OldCount = 0, NewStart = 0, NewCount = 0;
    std::string Header; // the text after the closing "@@" (function context)
    std::vector<CSalGitDiffLine> Lines;
};

struct CSalGitDiff
{
    bool Valid = false;
    CSalGitDiffKind Kind = sgdkModified;
    bool Binary = false;
    bool LfsPointer = false; // both sides (or the one side) are Git LFS pointer files
    std::string OldMode, NewMode;
    int Similarity = 0;
    std::string OldPath, NewPath;         // from "rename from/to" or the ---/+++ lines
    std::vector<std::string> HeaderLines; // "diff --git ..." up to (not incl.) the first "@@"
    std::vector<CSalGitHunk> Hunks;
    long long BytesTotal = 0;
    int ChangedLines = 0;
    // 455 (O4): a combined diff ("diff --cc", a conflicted file): shown, never partially applied;
    // each line's Op is '+' / '-' when any parent column says so, its NewNo counts the result
    bool Combined = false;
};

inline bool SalGitPatchStartsWith(const std::string& s, const char* p)
{
    size_t n = strlen(p);
    return s.size() >= n && memcmp(s.data(), p, n) == 0;
}

// "@@ -a,b +c,d @@ header"
inline bool SalGitParseHunkHeader(const std::string& l, CSalGitHunk* h)
{
    if (!SalGitPatchStartsWith(l, "@@ -"))
        return false;
    const char* p = l.c_str() + 4;
    char* e;
    h->OldStart = (int)strtol(p, &e, 10);
    h->OldCount = 1;
    if (*e == ',')
        h->OldCount = (int)strtol(e + 1, &e, 10);
    if (*e != ' ' || e[1] != '+')
        return false;
    h->NewStart = (int)strtol(e + 2, &e, 10);
    h->NewCount = 1;
    if (*e == ',')
        h->NewCount = (int)strtol(e + 1, &e, 10);
    if (strncmp(e, " @@", 3) != 0)
        return false;
    e += 3;
    if (*e == ' ')
        e++;
    h->Header = e;
    while (!h->Header.empty() && h->Header.back() == '\r')
        h->Header.pop_back();
    return true;
}

// "version https://git-lfs.github.com/spec/v1\noid sha256:...\nsize 123\n"
inline bool SalGitIsLfsPointerText(const std::string& text)
{
    return SalGitPatchStartsWith(text, "version https://git-lfs.github.com/spec/") && text.find("\noid sha256:") != std::string::npos &&
           text.size() < 1024;
}

// parses the output of "git diff" for ONE file
inline CSalGitDiff SalGitParseUnifiedDiff(const std::string& out)
{
    CSalGitDiff d;
    d.BytesTotal = (long long)out.size();
    size_t pos = 0;
    CSalGitHunk* cur = NULL;
    int oldNo = 0, newNo = 0;
    bool any = false;
    std::string oldText, newText; // the two sides, for the LFS pointer check
    while (pos < out.size())
    {
        size_t e = out.find('\n', pos);
        std::string line = out.substr(pos, e == std::string::npos ? std::string::npos : e - pos);
        pos = e == std::string::npos ? out.size() : e + 1;
        if (cur == NULL)
        {
            std::string t = line;
            if (!t.empty() && t.back() == '\r')
                t.pop_back();
            CSalGitHunk h;
            if (SalGitParseHunkHeader(t, &h))
            {
                d.Hunks.push_back(h);
                cur = &d.Hunks.back();
                oldNo = h.OldStart;
                newNo = h.NewStart;
                any = true;
                continue;
            }
            if (SalGitPatchStartsWith(t, "diff --git ") && !d.HeaderLines.empty())
                break; // a second file: not expected, stop
            if (SalGitPatchStartsWith(t, "diff --cc ") || SalGitPatchStartsWith(t, "diff --combined "))
            {
                if (!d.HeaderLines.empty())
                    break;
                d.Combined = true;
            }
            if (d.Combined && SalGitPatchStartsWith(t, "@@@"))
            {
                // "@@@ -a,b -c,d +e,f @@@": the result side is the last range
                CSalGitHunk h;
                size_t plus = t.rfind(" +");
                size_t close = t.find(" @@@", 3);
                if (plus != std::string::npos && close != std::string::npos && plus < close)
                {
                    char* e2;
                    h.NewStart = (int)strtol(t.c_str() + plus + 2, &e2, 10);
                    h.NewCount = *e2 == ',' ? (int)strtol(e2 + 1, &e2, 10) : 1;
                    const char* m = t.c_str() + 4;
                    if (*m == '-')
                    {
                        h.OldStart = (int)strtol(m + 1, &e2, 10);
                        h.OldCount = *e2 == ',' ? (int)strtol(e2 + 1, &e2, 10) : 1;
                    }
                    h.Header = t.substr(close + 4);
                    if (!h.Header.empty() && h.Header[0] == ' ')
                        h.Header.erase(0, 1);
                    d.Hunks.push_back(h);
                    cur = &d.Hunks.back();
                    oldNo = h.OldStart;
                    newNo = h.NewStart;
                    any = true;
                    continue;
                }
            }
            d.HeaderLines.push_back(line);
            any = true;
            if (SalGitPatchStartsWith(t, "new file mode "))
            {
                d.Kind = sgdkAdded;
                d.NewMode = t.substr(14);
            }
            else if (SalGitPatchStartsWith(t, "deleted file mode "))
            {
                d.Kind = sgdkDeleted;
                d.OldMode = t.substr(18);
            }
            else if (SalGitPatchStartsWith(t, "old mode "))
                d.OldMode = t.substr(9);
            else if (SalGitPatchStartsWith(t, "new mode "))
                d.NewMode = t.substr(9);
            else if (SalGitPatchStartsWith(t, "similarity index "))
                d.Similarity = atoi(t.c_str() + 17);
            else if (SalGitPatchStartsWith(t, "rename from "))
            {
                d.Kind = sgdkRenamed;
                d.OldPath = t.substr(12);
            }
            else if (SalGitPatchStartsWith(t, "rename to "))
                d.NewPath = t.substr(10);
            else if (SalGitPatchStartsWith(t, "copy from "))
            {
                d.Kind = sgdkCopied;
                d.OldPath = t.substr(10);
            }
            else if (SalGitPatchStartsWith(t, "copy to "))
                d.NewPath = t.substr(8);
            else if (SalGitPatchStartsWith(t, "Binary files ") || t == "GIT binary patch")
                d.Binary = true;
            else if (SalGitPatchStartsWith(t, "--- ") && d.OldPath.empty())
            {
                std::string p = t.substr(4);
                if (SalGitPatchStartsWith(p, "a/"))
                    p = p.substr(2);
                if (p != "/dev/null")
                    d.OldPath = p;
            }
            else if (SalGitPatchStartsWith(t, "+++ ") && d.NewPath.empty())
            {
                std::string p = t.substr(4);
                if (SalGitPatchStartsWith(p, "b/"))
                    p = p.substr(2);
                if (p != "/dev/null")
                    d.NewPath = p;
            }
            continue;
        }
        // inside a hunk
        if (line.empty() && e == std::string::npos)
            break;
        if (d.Combined)
        {
            // two parent columns ("++", " -", "- ", "  "); a new "@@@" starts the next hunk
            std::string t = line;
            if (!t.empty() && t.back() == '\r')
                t.pop_back();
            if (SalGitPatchStartsWith(t, "@@@"))
            {
                size_t plus = t.rfind(" +");
                size_t close = t.find(" @@@", 3);
                CSalGitHunk h;
                if (plus != std::string::npos && close != std::string::npos && plus < close)
                {
                    char* e2;
                    h.NewStart = (int)strtol(t.c_str() + plus + 2, &e2, 10);
                    h.NewCount = *e2 == ',' ? (int)strtol(e2 + 1, &e2, 10) : 1;
                    h.Header = t.substr(close + 4);
                    d.Hunks.push_back(h);
                    cur = &d.Hunks.back();
                    newNo = h.NewStart;
                }
                continue;
            }
            if (line.size() < 2 || line[0] == '\\')
                continue;
            char a = line[0], b = line[1];
            if ((a != ' ' && a != '+' && a != '-') || (b != ' ' && b != '+' && b != '-'))
                continue;
            CSalGitDiffLine dl;
            dl.Op = (a == '-' || b == '-') ? '-' : (a == '+' || b == '+') ? '+' : ' ';
            dl.Bytes = line.substr(2);
            if (dl.Op != '-')
                dl.NewNo = newNo++;
            if (dl.Op != ' ')
                d.ChangedLines++;
            cur->Lines.push_back(dl);
            continue;
        }
        char op = line.empty() ? ' ' : line[0];
        if (op == '\\')
        {
            if (!cur->Lines.empty())
                cur->Lines.back().NoNewlineAtEnd = true;
            continue;
        }
        if (op == '@')
        {
            std::string t = line;
            if (!t.empty() && t.back() == '\r')
                t.pop_back();
            CSalGitHunk h;
            if (SalGitParseHunkHeader(t, &h))
            {
                d.Hunks.push_back(h);
                cur = &d.Hunks.back();
                oldNo = h.OldStart;
                newNo = h.NewStart;
            }
            continue;
        }
        if (op != ' ' && op != '+' && op != '-')
        {
            if (SalGitPatchStartsWith(line, "diff --git "))
                break;
            continue;
        }
        CSalGitDiffLine dl;
        dl.Op = op;
        dl.Bytes = line.empty() ? std::string() : line.substr(1);
        if (op == ' ')
        {
            dl.OldNo = oldNo++;
            dl.NewNo = newNo++;
            if (oldText.size() < 2048)
            {
                oldText += dl.Bytes + "\n";
                newText += dl.Bytes + "\n";
            }
        }
        else if (op == '-')
        {
            dl.OldNo = oldNo++;
            if (oldText.size() < 2048)
                oldText += dl.Bytes + "\n";
            d.ChangedLines++;
        }
        else
        {
            dl.NewNo = newNo++;
            if (newText.size() < 2048)
                newText += dl.Bytes + "\n";
            d.ChangedLines++;
        }
        cur->Lines.push_back(dl);
    }
    if (d.Kind == sgdkModified && !d.OldMode.empty() && !d.NewMode.empty() && d.Hunks.empty() && !d.Binary)
        d.Kind = sgdkModeOnly;
    if (d.ChangedLines > 0 && (oldText.empty() || SalGitIsLfsPointerText(oldText)) &&
        (newText.empty() || SalGitIsLfsPointerText(newText)) && (!oldText.empty() || !newText.empty()))
        d.LfsPointer = true;
    d.Valid = any;
    return d;
}

// diff text exceeding the S44 thresholds is shown only on "Show anyway"
inline bool SalGitDiffTooLarge(long long bytes, int changedLines, long long maxBytes = 2 * 1024 * 1024, int maxLines = 5000)
{
    return bytes > maxBytes || changedLines > maxLines;
}

//*****************************************************************************
//
// side-by-side rows
//

struct CSalGitSideRow
{
    int Hunk = -1;
    int Left = -1;  // index into Hunks[Hunk].Lines, or -1 (padding)
    int Right = -1; // index, or -1
    bool HunkHeader = false;
};

// context lines on both sides; a run of '-' lines followed by a run of '+' lines is paired row by
// row, the shorter side padded
inline std::vector<CSalGitSideRow> SalGitSideBySide(const CSalGitDiff& d)
{
    std::vector<CSalGitSideRow> rows;
    for (int h = 0; h < (int)d.Hunks.size(); h++)
    {
        CSalGitSideRow hr;
        hr.Hunk = h;
        hr.HunkHeader = true;
        rows.push_back(hr);
        const auto& L = d.Hunks[h].Lines;
        int i = 0;
        while (i < (int)L.size())
        {
            if (L[i].Op == ' ')
            {
                rows.push_back({h, i, i, false});
                i++;
                continue;
            }
            std::vector<int> minus, plus;
            while (i < (int)L.size() && L[i].Op == '-')
                minus.push_back(i++);
            while (i < (int)L.size() && L[i].Op == '+')
                plus.push_back(i++);
            size_t n = (std::max)(minus.size(), plus.size());
            for (size_t k = 0; k < n; k++)
                rows.push_back({h, k < minus.size() ? minus[k] : -1, k < plus.size() ? plus[k] : -1, false});
        }
    }
    return rows;
}

//*****************************************************************************
//
// intra-line changes
//

struct CSalGitRange
{
    int Start, Len; // bytes
};

// the start of the UTF-8 character containing byte 'i'
inline int SalGitU8CharStart(const std::string& s, int i)
{
    while (i > 0 && i < (int)s.size() && (((unsigned char)s[i]) & 0xC0) == 0x80)
        i--;
    return i;
}

inline bool SalGitIsWordByte(unsigned char c) { return c >= 0x80 || (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_'; }

inline void SalGitTokens(const std::string& s, std::vector<CSalGitRange>* out)
{
    int i = 0, n = (int)s.size();
    while (i < n)
    {
        int st = i;
        if (SalGitIsWordByte((unsigned char)s[i]))
            while (i < n && SalGitIsWordByte((unsigned char)s[i]))
                i++;
        else
            i++;
        out->push_back({st, i - st});
    }
}

// the changed byte ranges of a paired old/new line: common prefix and suffix are unchanged; the
// middle is refined by a token LCS when both sides have at most 'maxTokens' tokens
inline void SalGitIntraLine(const std::string& a, const std::string& b, std::vector<CSalGitRange>* ra,
                            std::vector<CSalGitRange>* rb, int maxTokens = 512)
{
    ra->clear();
    rb->clear();
    int na = (int)a.size(), nb = (int)b.size();
    int p = 0;
    while (p < na && p < nb && a[p] == b[p])
        p++;
    p = SalGitU8CharStart(a, p);
    int s = 0;
    while (s < na - p && s < nb - p && a[na - 1 - s] == b[nb - 1 - s])
        s++;
    // keep the suffix at a character boundary
    while (s > 0 && na - s < na && (((unsigned char)a[na - s]) & 0xC0) == 0x80)
        s--;
    std::string ma = a.substr(p, na - p - s), mb = b.substr(p, nb - p - s);
    if (ma.empty() && mb.empty())
        return;
    std::vector<CSalGitRange> ta, tb;
    SalGitTokens(ma, &ta);
    SalGitTokens(mb, &tb);
    if (ma.empty() || mb.empty() || (int)ta.size() > maxTokens || (int)tb.size() > maxTokens)
    {
        if (!ma.empty())
            ra->push_back({p, (int)ma.size()});
        if (!mb.empty())
            rb->push_back({p, (int)mb.size()});
        return;
    }
    int A = (int)ta.size(), B = (int)tb.size();
    std::vector<uint16_t> L((size_t)(A + 1) * (B + 1), 0);
    for (int i = A - 1; i >= 0; i--)
        for (int j = B - 1; j >= 0; j--)
        {
            bool eq = ta[i].Len == tb[j].Len && memcmp(ma.data() + ta[i].Start, mb.data() + tb[j].Start, ta[i].Len) == 0;
            L[(size_t)i * (B + 1) + j] = eq ? (uint16_t)(L[(size_t)(i + 1) * (B + 1) + j + 1] + 1)
                                            : (std::max)(L[(size_t)(i + 1) * (B + 1) + j], L[(size_t)i * (B + 1) + j + 1]);
        }
    std::vector<bool> keepA(A, false), keepB(B, false);
    int i = 0, j = 0;
    while (i < A && j < B)
    {
        bool eq = ta[i].Len == tb[j].Len && memcmp(ma.data() + ta[i].Start, mb.data() + tb[j].Start, ta[i].Len) == 0;
        if (eq)
        {
            keepA[i++] = true;
            keepB[j++] = true;
        }
        else if (L[(size_t)(i + 1) * (B + 1) + j] >= L[(size_t)i * (B + 1) + j + 1])
            i++;
        else
            j++;
    }
    auto emit = [&](const std::vector<CSalGitRange>& t, const std::vector<bool>& keep, std::vector<CSalGitRange>* out)
    {
        for (size_t k = 0; k < t.size(); k++)
        {
            if (keep[k])
                continue;
            int st = p + t[k].Start, len = t[k].Len;
            if (!out->empty() && out->back().Start + out->back().Len == st)
                out->back().Len += len;
            else
                out->push_back({st, len});
        }
    };
    emit(ta, keepA, ra);
    emit(tb, keepB, rb);
}

//*****************************************************************************
//
// partial patches (hunk / line staging)
//

enum CSalGitPatchMode
{
    sgpmStage,   // diff = worktree vs index ("git diff"),  applied: git apply --cached
    sgpmUnstage, // diff = index vs HEAD ("git diff --cached"), applied: git apply --cached --reverse
    sgpmDiscard, // diff = worktree vs index ("git diff"), applied: git apply --reverse (worktree)
};

// a selection: per hunk, a flag per line (selected '+' / '-' lines take effect)
typedef std::vector<std::vector<bool>> CSalGitLineSel;

inline CSalGitLineSel SalGitSelectNone(const CSalGitDiff& d)
{
    CSalGitLineSel s(d.Hunks.size());
    for (size_t h = 0; h < d.Hunks.size(); h++)
        s[h].assign(d.Hunks[h].Lines.size(), false);
    return s;
}

inline CSalGitLineSel SalGitSelectHunk(const CSalGitDiff& d, int hunk)
{
    CSalGitLineSel s = SalGitSelectNone(d);
    if (hunk >= 0 && hunk < (int)d.Hunks.size())
        s[hunk].assign(d.Hunks[hunk].Lines.size(), true);
    return s;
}

inline int SalGitSelectedChanges(const CSalGitDiff& d, const CSalGitLineSel& sel)
{
    int n = 0;
    for (size_t h = 0; h < d.Hunks.size() && h < sel.size(); h++)
        for (size_t i = 0; i < d.Hunks[h].Lines.size() && i < sel[h].size(); i++)
            if (sel[h][i] && d.Hunks[h].Lines[i].Op != ' ')
                n++;
    return n;
}

// reason why partial staging is refused for this diff, or NULL (FR-062); 455: 'contextLines' =
// the -U the diff was made with - with 0, `git apply --recount` cannot place a hunk (D4); a
// renamed or copied file's hunks belong to two paths (D8); a combined diff is not a patch (O4)
inline const char* SalGitPartialRefusal(const CSalGitDiff& d, int contextLines = 3)
{
    if (!d.Valid)
        return "nodiff";
    if (d.Combined)
        return "combined";
    if (d.Binary)
        return "binary";
    if (d.LfsPointer)
        return "lfs";
    if (d.Hunks.empty())
        return "nohunks";
    if (d.Kind == sgdkRenamed || d.Kind == sgdkCopied)
        return "rename";
    if (contextLines <= 0)
        return "context";
    return NULL;
}

// Builds the patch bytes for 'git apply' (always with --recount). Unselected changes become
// context or are dropped so that the patch applies to the side it is applied to:
//   stage   (forward, target = index = old side):   '-' unselected -> ' ', '+' unselected -> drop
//   unstage / discard (reverse, target = new side): '+' unselected -> ' ', '-' unselected -> drop
// Returns an empty string when nothing is selected.
inline std::string SalGitBuildPartialPatch(const CSalGitDiff& d, const CSalGitLineSel& sel, CSalGitPatchMode mode)
{
    bool reverse = mode != sgpmStage;
    std::string body;
    int delta = 0; // (new - old) of the hunks emitted so far
    int emitted = 0;
    for (size_t h = 0; h < d.Hunks.size(); h++)
    {
        const CSalGitHunk& hk = d.Hunks[h];
        bool anySel = false;
        for (size_t i = 0; i < hk.Lines.size(); i++)
            if (h < sel.size() && i < sel[h].size() && sel[h][i] && hk.Lines[i].Op != ' ')
                anySel = true;
        if (!anySel)
            continue;
        // the hunk's lines as emitted, with "no newline at the end" per side: an original line's
        // marker belongs to the side(s) it was the last line of
        struct CEmit
        {
            char Op;
            const std::string* Bytes;
            bool OldNoEol, NewNoEol;
        };
        std::vector<CEmit> em;
        for (size_t i = 0; i < hk.Lines.size(); i++)
        {
            const CSalGitDiffLine& l = hk.Lines[i];
            bool s = h < sel.size() && i < sel[h].size() && sel[h][i];
            char op = l.Op;
            if (op != ' ' && !s)
            {
                bool toContext = reverse ? (op == '+') : (op == '-');
                if (!toContext)
                {
                    continue; // dropped
                }
                op = ' ';
            }
            // a line made context keeps its own side's newline state on both sides
            bool noEol = l.NoNewlineAtEnd;
            em.push_back({op, &l.Bytes, noEol && op != '+', noEol && op != '-'});
        }
        // review round 4 (C-F1): a side's line without a newline must be that side's last line in
        // the emitted hunk - a line made context (or a selected line) followed by more lines of the
        // same side got the marker and `git apply` joined it with the next line ("b" + "B" = "bB",
        // in the index or, for Discard, in the user's file); such a line gets its newline
        int lastOld = -1, lastNew = -1;
        for (int k = 0; k < (int)em.size(); k++)
        {
            if (em[k].Op != '+')
                lastOld = k;
            if (em[k].Op != '-')
                lastNew = k;
        }
        std::string lines;
        int oldCount = 0, newCount = 0;
        auto put = [&](char op, const std::string& bytes, bool marker)
        {
            lines.push_back(op);
            lines.append(bytes);
            lines.push_back('\n');
            if (marker)
                lines.append("\\ No newline at end of file\n");
        };
        for (int k = 0; k < (int)em.size(); k++)
        {
            const CEmit& e = em[k];
            bool oldNo = e.OldNoEol && k == lastOld && e.Op != '+';
            bool newNo = e.NewNoEol && k == lastNew && e.Op != '-';
            if (e.Op == ' ')
            {
                oldCount++;
                newCount++;
                if (oldNo == newNo)
                    put(' ', *e.Bytes, oldNo);
                else
                {
                    // the newline differs between the sides: the line as a removal and an addition
                    put('-', *e.Bytes, oldNo);
                    put('+', *e.Bytes, newNo);
                }
            }
            else if (e.Op == '-')
            {
                oldCount++;
                put('-', *e.Bytes, oldNo);
            }
            else
            {
                newCount++;
                put('+', *e.Bytes, newNo);
            }
        }
        int oldStart, newStart;
        if (!reverse)
        {
            oldStart = hk.OldStart;
            newStart = hk.OldStart + delta;
        }
        else
        {
            newStart = hk.NewStart;
            oldStart = hk.NewStart - delta;
        }
        delta += newCount - oldCount;
        char hdr[96];
        snprintf(hdr, sizeof(hdr), "@@ -%d,%d +%d,%d @@\n", oldStart, oldCount, newStart, newCount);
        body += hdr;
        body += lines;
        emitted++;
    }
    if (emitted == 0)
        return std::string();
    std::string head;
    for (const std::string& hl : d.HeaderLines)
    {
        head += hl;
        head += '\n';
    }
    return head + body;
}

//*****************************************************************************
//
// text encoding for display (Q043, D10)
//

enum CSalGitTextEncoding
{
    sgteUtf8,
    sgteUtf8Bom,
    sgteUtf16LE,
    sgteUtf16BE,
    sgteCodePage, // the system ANSI code page or the one chosen in the options
};

inline bool SalGitIsValidUtf8(const char* p, size_t n)
{
    size_t i = 0;
    while (i < n)
    {
        unsigned char c = (unsigned char)p[i];
        if (c < 0x80)
        {
            i++;
            continue;
        }
        int len = (c & 0xE0) == 0xC0 ? 2 : (c & 0xF0) == 0xE0 ? 3
                                       : (c & 0xF8) == 0xF0   ? 4
                                                              : 0;
        if (len == 0 || (len == 2 && c < 0xC2) || (len == 4 && c > 0xF4))
            return false;
        if (i + len > n)
            return false;
        for (int k = 1; k < len; k++)
            if ((((unsigned char)p[i + k]) & 0xC0) != 0x80)
                return false;
        i += len;
    }
    return true;
}

inline CSalGitTextEncoding SalGitDetectEncoding(const std::string& bytes)
{
    if (bytes.size() >= 3 && (unsigned char)bytes[0] == 0xEF && (unsigned char)bytes[1] == 0xBB && (unsigned char)bytes[2] == 0xBF)
        return sgteUtf8Bom;
    if (bytes.size() >= 2 && (unsigned char)bytes[0] == 0xFF && (unsigned char)bytes[1] == 0xFE)
        return sgteUtf16LE;
    if (bytes.size() >= 2 && (unsigned char)bytes[0] == 0xFE && (unsigned char)bytes[1] == 0xFF)
        return sgteUtf16BE;
    return SalGitIsValidUtf8(bytes.data(), bytes.size()) ? sgteUtf8 : sgteCodePage;
}

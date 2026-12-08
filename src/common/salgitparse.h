// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later
//
// salgitparse.h - feature 449 (Git Client): pure parsers of Git's machine-readable output and
// the small text rules around them (argument quoting, URL password redaction, ref badges).
// Header-only so the gitclient plug-in and saltests compile the same code; no Windows calls
// except the types. Contract: specs/449-git-client-plugin/contracts/git-invocation.md.
//
// Strings are bytes as Git wrote them (UTF-8 with core.quotePath=false; kept as WTF-8 by the
// caller). Nothing here cuts a path: a record that does not parse is skipped whole.

#pragma once

#include <string>
#include <algorithm>
#include <vector>
#include <cstring>
#include <cstdlib>
#include <cstdint>

//*****************************************************************************
//
// command line quoting (the rules CommandLineToArgvW and the MSVC CRT use)
//

inline std::wstring SalGitQuoteArg(const std::wstring& a)
{
    if (!a.empty() && a.find_first_of(L" \t\n\v\"") == std::wstring::npos)
        return a;
    std::wstring r = L"\"";
    for (size_t i = 0;; ++i)
    {
        size_t bs = 0;
        while (i < a.size() && a[i] == L'\\')
        {
            ++i;
            ++bs;
        }
        if (i == a.size())
        {
            r.append(bs * 2, L'\\'); // backslashes before the closing quote are doubled
            break;
        }
        if (a[i] == L'"')
        {
            r.append(bs * 2 + 1, L'\\');
            r.push_back(L'"');
        }
        else
        {
            r.append(bs, L'\\');
            r.push_back(a[i]);
        }
    }
    r.push_back(L'"');
    return r;
}

//*****************************************************************************
//
// small helpers
//

inline bool SalGitStartsWith(const std::string& s, const char* prefix)
{
    size_t n = strlen(prefix);
    return s.size() >= n && memcmp(s.data(), prefix, n) == 0;
}

// review round 4 of the Git Client (C-F2): a diff of more lines than this is shown as too large
// (the byte cap alone let millions of short lines through - about 850 MB of parsed and painted rows)
#define SALGIT_DIFF_MAX_LINES 500000

// whether 'text' has more than 'maxLines' lines (counted by '\n', stops early)
inline bool SalGitTooManyLines(const std::string& text, size_t maxLines)
{
    size_t n = 0;
    for (size_t p = text.find('\n'); p != std::string::npos; p = text.find('\n', p + 1))
        if (++n > maxLines)
            return true;
    return false;
}

inline std::string SalGitTrimEol(const std::string& s)
{
    size_t e = s.size();
    while (e > 0 && (s[e - 1] == '\n' || s[e - 1] == '\r'))
        e--;
    return s.substr(0, e);
}

// splits 'data' at 'sep' (the separator is not part of the pieces); a trailing separator does not
// make an empty last piece
inline std::vector<std::string> SalGitSplit(const std::string& data, char sep)
{
    std::vector<std::string> out;
    size_t start = 0;
    while (start < data.size())
    {
        size_t e = data.find(sep, start);
        if (e == std::string::npos)
        {
            out.push_back(data.substr(start));
            break;
        }
        out.push_back(data.substr(start, e - start));
        start = e + 1;
    }
    return out;
}

// splits text into lines (LF or CRLF), the last line kept even without an end of line
inline std::vector<std::string> SalGitLines(const std::string& data)
{
    std::vector<std::string> out = SalGitSplit(data, '\n');
    for (auto& l : out)
        if (!l.empty() && l.back() == '\r')
            l.pop_back();
    return out;
}

inline bool SalGitIsHexOid(const std::string& s)
{
    if (s.size() != 40 && s.size() != 64)
        return false;
    for (char c : s)
        if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f')))
            return false;
    return true;
}

inline bool SalGitIsZeroOid(const std::string& s)
{
    if (s.empty())
        return false;
    for (char c : s)
        if (c != '0')
            return false;
    return true;
}

//*****************************************************************************
//
// versions
//

struct CSalGitVersion
{
    bool Valid = false;
    int Major = 0, Minor = 0, Patch = 0;
    std::string Text; // the whole version text, e.g. "2.51.1.windows.1"
};

// "git version 2.51.1.windows.1" -> 2.51.1; "git-lfs/3.7.1 (GitHub; ...)" -> 3.7.1
inline CSalGitVersion SalGitParseVersionText(const std::string& out, const char* prefix)
{
    CSalGitVersion v;
    std::string s = SalGitTrimEol(out);
    size_t p = s.find(prefix);
    if (p == std::string::npos)
        return v;
    p += strlen(prefix);
    size_t e = s.find_first_of(" \t\r\n", p);
    v.Text = s.substr(p, e == std::string::npos ? std::string::npos : e - p);
    int parts[3] = {0, 0, 0};
    int n = 0;
    size_t i = 0;
    while (n < 3 && i < v.Text.size() && v.Text[i] >= '0' && v.Text[i] <= '9')
    {
        long x = 0;
        while (i < v.Text.size() && v.Text[i] >= '0' && v.Text[i] <= '9' && x < 100000)
            x = x * 10 + (v.Text[i++] - '0');
        parts[n++] = (int)x;
        if (i < v.Text.size() && v.Text[i] == '.')
            i++;
        else
            break;
    }
    if (n >= 2)
    {
        v.Valid = true;
        v.Major = parts[0];
        v.Minor = parts[1];
        v.Patch = parts[2];
    }
    return v;
}

inline CSalGitVersion SalGitParseVersion(const std::string& out) { return SalGitParseVersionText(out, "git version "); }
inline CSalGitVersion SalGitParseLfsVersion(const std::string& out) { return SalGitParseVersionText(out, "git-lfs/"); }

inline bool SalGitVersionAtLeast(const CSalGitVersion& v, int major, int minor, int patch)
{
    if (!v.Valid)
        return false;
    if (v.Major != major)
        return v.Major > major;
    if (v.Minor != minor)
        return v.Minor > minor;
    return v.Patch >= patch;
}

// feature 449 Q076: minimum 2.41 (refused below), security floor 2.45.1 (warned below)
#define SALGIT_MIN_MAJOR 2
#define SALGIT_MIN_MINOR 41
#define SALGIT_SAFE_MAJOR 2
#define SALGIT_SAFE_MINOR 45
#define SALGIT_SAFE_PATCH 1

//*****************************************************************************
//
// repository discovery (rev-parse)
//

struct CSalGitRevParse
{
    bool Valid = false;
    std::string GitDir, CommonDir;
    bool InsideWorkTree = false, InsideGitDir = false, Bare = false, Shallow = false;
    std::string TopLevel;     // empty unless inside a work tree
    std::string SuperProject; // the containing repository of a submodule, or empty
};

// 'first' = output of: rev-parse --path-format=absolute --git-dir --git-common-dir
//   --is-inside-work-tree --is-inside-git-dir --is-bare-repository --is-shallow-repository
// 'second' = output of: rev-parse --path-format=absolute --show-toplevel
//   --show-superproject-working-tree (only run inside a work tree; may be empty otherwise)
inline CSalGitRevParse SalGitParseRevParse(const std::string& first, const std::string& second)
{
    CSalGitRevParse r;
    std::vector<std::string> a = SalGitLines(first);
    while (!a.empty() && a.back().empty())
        a.pop_back();
    if (a.size() != 6)
        return r;
    auto isTrue = [](const std::string& s)
    { return s == "true"; };
    auto isBool = [](const std::string& s)
    { return s == "true" || s == "false"; };
    for (int i = 2; i < 6; i++)
        if (!isBool(a[i]))
            return r;
    if (a[0].empty() || a[1].empty())
        return r;
    r.GitDir = a[0];
    r.CommonDir = a[1];
    r.InsideWorkTree = isTrue(a[2]);
    r.InsideGitDir = isTrue(a[3]);
    r.Bare = isTrue(a[4]);
    r.Shallow = isTrue(a[5]);
    if (r.InsideWorkTree)
    {
        std::vector<std::string> b = SalGitLines(second);
        while (!b.empty() && b.back().empty())
            b.pop_back();
        if (b.empty() || b[0].empty())
            return r; // a work tree without a top level is not usable
        r.TopLevel = b[0];
        if (b.size() >= 2)
            r.SuperProject = b[1];
    }
    r.Valid = true;
    return r;
}

// Git prints absolute paths with forward slashes ("C:/dir/repo"); Windows wants backslashes.
inline std::string SalGitToWindowsPath(const std::string& p)
{
    std::string r = p;
    for (auto& c : r)
        if (c == '/')
            c = '\\';
    // "//server/share" -> "\\server\share" (already done); a drive root keeps its backslash
    return r;
}

// a path for safe.directory: forward slashes (Git compares its own spelling)
inline std::string SalGitToGitPath(const std::string& p)
{
    std::string r = p;
    for (auto& c : r)
        if (c == '\\')
            c = '/';
    return r;
}

//*****************************************************************************
//
// configuration (git config --list -z)
//

struct CSalGitConfigEntry
{
    std::string Key, Value;
    bool HasValue = true;
};

// -z output: "key\nvalue\0" per entry; a key without a value is "key\0"
// (458 review round 4, note a: the entries are made in place, in a vector reserved once - a listing's
// values may hold a secret, and every split copy or moved block was freed unwiped; the caller wipes the
// entries it no longer needs)
inline std::vector<CSalGitConfigEntry> SalGitParseConfigZ(const std::string& out)
{
    std::vector<CSalGitConfigEntry> r;
    size_t count = 1;
    for (char c : out)
        count += c == '\0' ? 1 : 0;
    r.reserve(count);
    size_t p = 0;
    while (p < out.size())
    {
        size_t e = out.find('\0', p);
        if (e == std::string::npos)
            e = out.size();
        if (e > p)
        {
            r.emplace_back();
            CSalGitConfigEntry& x = r.back();
            size_t nl = out.find('\n', p);
            if (nl == std::string::npos || nl >= e)
            {
                x.Key.assign(out, p, e - p);
                x.HasValue = false;
            }
            else
            {
                x.Key.assign(out, p, nl - p);
                x.Value.assign(out, nl + 1, e - nl - 1);
            }
        }
        p = e + 1;
    }
    return r;
}

//*****************************************************************************
//
// refs (for-each-ref)
//

// the format the plug-in asks for; fields separated by NUL, records by RS (0x1e)
#define SALGIT_REFS_FORMAT "%(objectname)%00%(refname)%00%(objecttype)%00%(*objectname)%00%(upstream)%00%(HEAD)%00%(upstream:track,nobracket)%00%(symref)%00%(push)%00%(push:remotename)%1e"

enum CSalGitRefKind
{
    sgrkLocal,
    sgrkRemote,
    sgrkTag,
    sgrkStash,
    sgrkOther,
};

struct CSalGitRef
{
    CSalGitRefKind Kind = sgrkOther;
    std::string FullName; // refs/heads/main
    std::string Name;     // main, origin/main, v1.0
    std::string Oid;      // the object the ref points to
    std::string Target;   // the commit (peeled oid for an annotated tag, else Oid)
    bool Annotated = false;
    bool IsHead = false;       // the checked-out branch
    std::string Upstream;      // refs/remotes/origin/main (local branches)
    int Ahead = 0, Behind = 0; // relative to the upstream
    bool UpstreamGone = false;
    std::string SymRef;     // refs/remotes/origin/HEAD -> refs/remotes/origin/main
    std::string Push;       // where a push that names nothing goes: refs/remotes/fork/main (local branches;
                            // branch.<b>.pushRemote, remote.pushDefault, push.default - feature 451)
    std::string PushRemote; // the remote such a push goes to (%(push:remotename); "" = none)
};

// "ahead 2, behind 1" / "ahead 3" / "behind 4" / "gone" / ""
inline void SalGitParseTrack(const std::string& t, int* ahead, int* behind, bool* gone)
{
    *ahead = *behind = 0;
    *gone = t == "gone";
    size_t p = t.find("ahead ");
    if (p != std::string::npos)
        *ahead = atoi(t.c_str() + p + 6);
    p = t.find("behind ");
    if (p != std::string::npos)
        *behind = atoi(t.c_str() + p + 7);
}

inline std::vector<CSalGitRef> SalGitParseRefs(const std::string& out)
{
    std::vector<CSalGitRef> r;
    for (std::string rec : SalGitSplit(out, '\x1e'))
    {
        while (!rec.empty() && (rec[0] == '\n' || rec[0] == '\r'))
            rec.erase(0, 1);
        if (rec.empty())
            continue;
        std::vector<std::string> f = SalGitSplit(rec + '\0', '\0');
        while (f.size() < 10)
            f.push_back("");
        CSalGitRef ref;
        ref.Oid = f[0];
        ref.FullName = f[1];
        if (!SalGitIsHexOid(ref.Oid) || ref.FullName.empty())
            continue;
        ref.Annotated = f[2] == "tag";
        ref.Target = (ref.Annotated && SalGitIsHexOid(f[3])) ? f[3] : ref.Oid;
        ref.Upstream = f[4];
        ref.IsHead = f[5] == "*";
        SalGitParseTrack(f[6], &ref.Ahead, &ref.Behind, &ref.UpstreamGone);
        ref.SymRef = f[7];
        ref.Push = f[8];
        ref.PushRemote = f[9];
        if (SalGitStartsWith(ref.FullName, "refs/heads/"))
        {
            ref.Kind = sgrkLocal;
            ref.Name = ref.FullName.substr(11);
        }
        else if (SalGitStartsWith(ref.FullName, "refs/remotes/"))
        {
            ref.Kind = sgrkRemote;
            ref.Name = ref.FullName.substr(13);
        }
        else if (SalGitStartsWith(ref.FullName, "refs/tags/"))
        {
            ref.Kind = sgrkTag;
            ref.Name = ref.FullName.substr(10);
        }
        else if (ref.FullName == "refs/stash")
        {
            ref.Kind = sgrkStash;
            ref.Name = "stash";
        }
        else
        {
            ref.Kind = sgrkOther;
            ref.Name = ref.FullName;
        }
        // feature 449 Q054: the plug-in's private safety refs are never listed
        if (SalGitStartsWith(ref.FullName, "refs/tandem/"))
            continue;
        r.push_back(ref);
    }
    return r;
}

// a remote-tracking ref "origin/HEAD" (symbolic) is never shown (Q033)
inline bool SalGitIsRemoteHeadRef(const CSalGitRef& r)
{
    if (r.Kind != sgrkRemote)
        return false;
    size_t s = r.Name.rfind('/');
    return s != std::string::npos && r.Name.compare(s + 1, std::string::npos, "HEAD") == 0;
}

//*****************************************************************************
//
// stash list (git stash list --format=%H%x00%gd%x00%ct%x00%gs%x1e)
//

struct CSalGitStash
{
    std::string Oid;
    std::string Ref; // stash@{0}
    long long Time = 0;
    std::string Message;
    int Index = -1;
};

// 455 (O5): `stash list -z --format=SALGIT_STASH_FORMAT` - four NUL-terminated fields per entry
// (a message may hold any byte but NUL, the RS byte too)
#define SALGIT_STASH_FORMAT "%H%x00%gd%x00%ct%x00%gs"

inline std::vector<CSalGitStash> SalGitParseStashList(const std::string& out)
{
    std::vector<CSalGitStash> r;
    std::vector<std::string> f = SalGitSplit(out, '\0');
    if (!f.empty() && f.back().empty())
        f.pop_back(); // after the last terminator
    for (size_t i = 0; i + 4 <= f.size(); i += 4)
    {
        std::string oid = f[i];
        while (!oid.empty() && (oid[0] == '\n' || oid[0] == '\r'))
            oid.erase(0, 1);
        if (!SalGitIsHexOid(oid))
            continue;
        CSalGitStash s;
        s.Oid = oid;
        s.Ref = f[i + 1];
        s.Time = atoll(f[i + 2].c_str());
        s.Message = f[i + 3];
        size_t b = s.Ref.find("@{");
        if (b != std::string::npos)
            s.Index = atoi(s.Ref.c_str() + b + 2);
        r.push_back(s);
    }
    return r;
}

//*****************************************************************************
//
// status --porcelain=v2 -z --branch
//

enum CSalGitStatusKind
{
    sgskOrdinary,
    sgskRenamed, // also copied (IndexState 'C')
    sgskUnmerged,
    sgskUntracked,
    sgskIgnored,
};

struct CSalGitStatusEntry
{
    CSalGitStatusKind Kind = sgskOrdinary;
    char IndexState = '.';    // X: . M T A D R C U
    char WorktreeState = '.'; // Y
    std::string Sub;          // "N..." or "S<c><m><u>"
    std::string ModeHead, ModeIndex, ModeWorktree;
    std::string Path;
    std::string OrigPath; // renamed / copied from
    int Score = 0;        // rename / copy similarity
    std::string Conflict; // "UU", "AA", "DU", ... for unmerged entries

    bool IsStaged() const { return Kind != sgskUntracked && Kind != sgskIgnored && Kind != sgskUnmerged && IndexState != '.'; }
    bool IsUnstaged() const { return Kind == sgskUntracked || (Kind != sgskIgnored && Kind != sgskUnmerged && WorktreeState != '.'); }
    bool IsSubmodule() const { return !Sub.empty() && Sub[0] == 'S'; }
};

struct CSalGitStatus
{
    bool Valid = false;
    std::string BranchOid;  // "(initial)" for an unborn branch
    std::string BranchHead; // "(detached)" when detached
    std::string Upstream;
    bool HasAb = false;
    int Ahead = 0, Behind = 0;
    std::vector<CSalGitStatusEntry> Entries;
};

// takes 'n' space-separated fields from 's' starting at '*pos'; the rest stays for the path
inline bool SalGitTakeFields(const std::string& s, size_t* pos, int n, std::vector<std::string>* out)
{
    for (int i = 0; i < n; i++)
    {
        size_t e = s.find(' ', *pos);
        if (e == std::string::npos)
            return false;
        out->push_back(s.substr(*pos, e - *pos));
        *pos = e + 1;
    }
    return true;
}

inline CSalGitStatus SalGitParseStatusV2(const std::string& out)
{
    CSalGitStatus st;
    std::vector<std::string> recs = SalGitSplit(out, '\0');
    for (size_t i = 0; i < recs.size(); i++)
    {
        const std::string& r = recs[i];
        if (r.empty())
            continue;
        if (r[0] == '#')
        {
            if (SalGitStartsWith(r, "# branch.oid "))
                st.BranchOid = r.substr(13);
            else if (SalGitStartsWith(r, "# branch.head "))
                st.BranchHead = r.substr(14);
            else if (SalGitStartsWith(r, "# branch.upstream "))
                st.Upstream = r.substr(18);
            else if (SalGitStartsWith(r, "# branch.ab "))
            {
                st.HasAb = true;
                const char* p = r.c_str() + 12;
                if (*p == '+')
                    st.Ahead = atoi(p + 1);
                const char* m = strchr(p, '-');
                if (m != NULL)
                    st.Behind = atoi(m + 1);
            }
            continue;
        }
        if (r.size() < 3 || r[1] != ' ')
            continue; // unknown record - skipped whole
        CSalGitStatusEntry e;
        size_t pos = 2;
        std::vector<std::string> f;
        switch (r[0])
        {
        case '1': // 1 XY sub mH mI mW hH hI path
            if (!SalGitTakeFields(r, &pos, 7, &f) || f[0].size() != 2)
                continue;
            e.Kind = sgskOrdinary;
            e.IndexState = f[0][0];
            e.WorktreeState = f[0][1];
            e.Sub = f[1];
            e.ModeHead = f[2];
            e.ModeIndex = f[3];
            e.ModeWorktree = f[4];
            e.Path = r.substr(pos);
            break;
        case '2': // 2 XY sub mH mI mW hH hI Xscore path \0 origPath
            if (!SalGitTakeFields(r, &pos, 8, &f) || f[0].size() != 2 || i + 1 >= recs.size())
                continue;
            e.Kind = sgskRenamed;
            e.IndexState = f[0][0];
            e.WorktreeState = f[0][1];
            e.Sub = f[1];
            e.ModeHead = f[2];
            e.ModeIndex = f[3];
            e.ModeWorktree = f[4];
            e.Score = f[7].size() > 1 ? atoi(f[7].c_str() + 1) : 0;
            e.Path = r.substr(pos);
            e.OrigPath = recs[++i];
            break;
        case 'u': // u XY sub m1 m2 m3 mW h1 h2 h3 path
            if (!SalGitTakeFields(r, &pos, 9, &f) || f[0].size() != 2)
                continue;
            e.Kind = sgskUnmerged;
            e.IndexState = f[0][0];
            e.WorktreeState = f[0][1];
            e.Conflict = f[0];
            e.Sub = f[1];
            e.ModeWorktree = f[5];
            e.Path = r.substr(pos);
            break;
        case '?':
            e.Kind = sgskUntracked;
            e.WorktreeState = '?';
            e.Path = r.substr(2);
            break;
        case '!':
            e.Kind = sgskIgnored;
            e.WorktreeState = '!';
            e.Path = r.substr(2);
            break;
        default:
            continue;
        }
        if (e.Path.empty())
            continue;
        st.Entries.push_back(e);
    }
    st.Valid = true;
    return st;
}

//*****************************************************************************
//
// rev-list --left-right --count a...b  ->  "<left>\t<right>"
//

inline bool SalGitParseLeftRight(const std::string& out, int* left, int* right)
{
    std::string s = SalGitTrimEol(out);
    size_t t = s.find_first_of("\t ");
    if (t == std::string::npos || s.empty() || s[0] < '0' || s[0] > '9')
        return false;
    *left = atoi(s.c_str());
    *right = atoi(s.c_str() + t + 1);
    return true;
}

//*****************************************************************************
//
// log records
//

// fields: %H %P %aN %aE %at %cN %cE %ct %D %s, NUL separated; `git log -z` ends each record with
// NUL too (455 O5: a record is exactly SALGIT_LOG_FIELDS NUL-terminated fields - no byte of a name
// or a subject can end or drop a record; the RS byte of 449 could)
#define SALGIT_LOG_FORMAT "%H%x00%P%x00%aN%x00%aE%x00%at%x00%cN%x00%cE%x00%ct%x00%D%x00%s"
#define SALGIT_LOG_FIELDS 10

struct CSalGitLogRecord
{
    std::string Oid;
    std::vector<std::string> Parents;
    std::string AuthorName, AuthorEmail;
    long long AuthorTime = 0;
    std::string CommitterName, CommitterEmail;
    long long CommitTime = 0;
    std::string Decorations; // %D with --decorate=full
    std::string Subject;
};

// parses one record (without the RS); leading line breaks (git's record separator after a
// tformat record) are skipped; FALSE for a malformed record
inline bool SalGitParseLogRecord(const char* p, size_t len, CSalGitLogRecord* rec)
{
    while (len > 0 && (*p == '\n' || *p == '\r'))
    {
        p++;
        len--;
    }
    const char* f[10];
    size_t fl[10];
    int n = 0;
    size_t start = 0;
    for (size_t i = 0; i <= len && n < 10; i++)
    {
        if (i == len || p[i] == '\0')
        {
            if (n == 9 && i != len)
                continue; // the subject is the rest (it cannot contain NUL anyway)
            f[n] = p + start;
            fl[n] = i - start;
            n++;
            start = i + 1;
        }
    }
    if (n != 10)
        return false;
    rec->Oid.assign(f[0], fl[0]);
    if (!SalGitIsHexOid(rec->Oid))
        return false;
    rec->Parents.clear();
    std::string parents(f[1], fl[1]);
    for (const std::string& s : SalGitSplit(parents, ' '))
        if (SalGitIsHexOid(s))
            rec->Parents.push_back(s);
    rec->AuthorName.assign(f[2], fl[2]);
    rec->AuthorEmail.assign(f[3], fl[3]);
    rec->AuthorTime = atoll(std::string(f[4], fl[4]).c_str());
    rec->CommitterName.assign(f[5], fl[5]);
    rec->CommitterEmail.assign(f[6], fl[6]);
    rec->CommitTime = atoll(std::string(f[7], fl[7]).c_str());
    rec->Decorations.assign(f[8], fl[8]);
    rec->Subject.assign(f[9], fl[9]);
    while (!rec->Subject.empty() && (rec->Subject.back() == '\n' || rec->Subject.back() == '\r'))
        rec->Subject.pop_back();
    return true;
}

// Incremental splitter of streamed `git log -z` output: feed chunks, take complete records (455
// O5: SALGIT_LOG_FIELDS NUL-terminated fields each).
class CSalGitLogSplitter
{
public:
    void Feed(const char* data, size_t len) { Buf.append(data, len); }

    // takes the next complete record into 'rec'; FALSE when none is complete yet; malformed
    // records are counted in 'Bad' and skipped
    bool Next(CSalGitLogRecord* rec)
    {
        for (;;)
        {
            while (Scan < Buf.size() && Nuls < SALGIT_LOG_FIELDS)
            {
                const void* z = memchr(Buf.data() + Scan, '\0', Buf.size() - Scan);
                if (z == NULL)
                {
                    Scan = Buf.size();
                    break;
                }
                Scan = (size_t)((const char*)z - Buf.data()) + 1;
                Nuls++;
            }
            if (Nuls < SALGIT_LOG_FIELDS)
            {
                if (Pos > 0 && Pos > Buf.size() / 2)
                {
                    Buf.erase(0, Pos);
                    Scan -= Pos;
                    Pos = 0;
                }
                return false;
            }
            // the record is Buf[Pos, Scan - 1): its last terminator left out
            bool ok = SalGitParseLogRecord(Buf.data() + Pos, Scan - 1 - Pos, rec);
            Pos = Scan;
            Nuls = 0;
            if (ok)
                return true;
            Bad++;
        }
    }
    // the end of the output: a last record Git did not terminate (never expected) is taken too
    bool Finish(CSalGitLogRecord* rec)
    {
        if (Nuls == SALGIT_LOG_FIELDS - 1 && Scan == Buf.size() && Pos < Buf.size())
        {
            Buf.push_back('\0');
            return Next(rec);
        }
        return false;
    }
    int Bad = 0;

private:
    std::string Buf;
    size_t Pos = 0;  // start of the record being collected
    size_t Scan = 0; // where the NUL count continues
    int Nuls = 0;    // NULs of the record being collected
};

//*****************************************************************************
//
// decorations (%D with --decorate=full) -> ref badges
//

enum CSalGitBadgeKind
{
    sgbkHeadBranch, // the checked-out branch (filled blue)
    sgbkLocal,      // a local branch (blue outline)
    sgbkRemote,     // a remote-tracking branch (grey, cloud)
    sgbkTag,        // a tag (yellow)
    sgbkStash,      // the stash (purple)
    sgbkDetached,   // detached HEAD (red)
};

struct CSalGitBadge
{
    CSalGitBadgeKind Kind;
    std::string Text;
    bool Synced = false; // a local branch with its upstream at the same commit (Q034: one badge, cloud)
};

struct CSalGitDecoration
{
    bool Head = false;             // "HEAD" or "HEAD -> ..."
    std::string HeadBranch;        // refs/heads/x when "HEAD -> refs/heads/x"
    std::vector<std::string> Refs; // full ref names
};

inline CSalGitDecoration SalGitParseDecorations(const std::string& d)
{
    CSalGitDecoration r;
    size_t pos = 0;
    while (pos < d.size())
    {
        size_t e = d.find(", ", pos);
        std::string item = d.substr(pos, e == std::string::npos ? std::string::npos : e - pos);
        pos = e == std::string::npos ? d.size() : e + 2;
        if (item.empty())
            continue;
        if (item == "HEAD")
        {
            r.Head = true;
            continue;
        }
        if (SalGitStartsWith(item, "HEAD -> "))
        {
            r.Head = true;
            r.HeadBranch = item.substr(8);
            r.Refs.push_back(r.HeadBranch);
            continue;
        }
        if (SalGitStartsWith(item, "tag: "))
            item = item.substr(5);
        r.Refs.push_back(item);
    }
    return r;
}

// Builds the badges of one commit (Q033, Q034). 'upstreams' maps a local branch full name to its
// upstream full name (pairs). Order: HEAD / current branch first, then local, remote, tags, stash.
inline std::vector<CSalGitBadge> SalGitBadges(const CSalGitDecoration& d,
                                              const std::vector<std::pair<std::string, std::string>>& upstreams)
{
    std::vector<CSalGitBadge> out;
    std::vector<std::string> remotesShown;
    auto upstreamOf = [&](const std::string& local) -> std::string
    {
        for (auto& u : upstreams)
            if (u.first == local)
                return u.second;
        return std::string();
    };
    auto has = [&](const std::string& full)
    {
        for (auto& x : d.Refs)
            if (x == full)
                return true;
        return false;
    };
    std::vector<std::string> mergedRemotes;
    auto addLocal = [&](const std::string& full, bool head)
    {
        CSalGitBadge b;
        b.Kind = head ? sgbkHeadBranch : sgbkLocal;
        b.Text = full.substr(11);
        std::string up = upstreamOf(full);
        if (!up.empty() && has(up))
        {
            b.Synced = true;
            mergedRemotes.push_back(up);
        }
        out.push_back(b);
    };
    if (d.Head && d.HeadBranch.empty())
        out.push_back({sgbkDetached, "HEAD", false});
    if (!d.HeadBranch.empty() && SalGitStartsWith(d.HeadBranch, "refs/heads/"))
        addLocal(d.HeadBranch, true);
    for (auto& r : d.Refs)
        if (r != d.HeadBranch && SalGitStartsWith(r, "refs/heads/"))
            addLocal(r, false);
    for (auto& r : d.Refs)
    {
        if (!SalGitStartsWith(r, "refs/remotes/"))
            continue;
        std::string name = r.substr(13);
        size_t s = name.rfind('/');
        if (s != std::string::npos && name.compare(s + 1, std::string::npos, "HEAD") == 0)
            continue; // origin/HEAD hidden
        bool merged = false;
        for (auto& m : mergedRemotes)
            if (m == r)
                merged = true;
        if (!merged)
            out.push_back({sgbkRemote, name, false});
    }
    for (auto& r : d.Refs)
        if (SalGitStartsWith(r, "refs/tags/"))
            out.push_back({sgbkTag, r.substr(10), false});
    for (auto& r : d.Refs)
        if (r == "refs/stash")
            out.push_back({sgbkStash, "stash", false});
    return out;
}

//*****************************************************************************
//
// commit details (show -s --format=%H%x00%P%x00%aN%x00%aE%x00%aI%x00%cN%x00%cE%x00%cI%x00%D%x00%B)
//

struct CSalGitShowRecord
{
    std::string Oid;
    std::vector<std::string> Parents;
    std::string AuthorName, AuthorEmail, AuthorDate;
    std::string CommitterName, CommitterEmail, CommitterDate;
    std::string Decorations;
    std::string Body;
};

inline bool SalGitParseShowRecord(const std::string& out, CSalGitShowRecord* r)
{
    std::vector<std::string> f;
    size_t pos = 0;
    for (int i = 0; i < 9; i++)
    {
        size_t e = out.find('\0', pos);
        if (e == std::string::npos)
            return false;
        f.push_back(out.substr(pos, e - pos));
        pos = e + 1;
    }
    r->Oid = SalGitTrimEol(f[0]);
    if (!r->Oid.empty() && (r->Oid[0] == '\n'))
        r->Oid.erase(0, 1);
    if (!SalGitIsHexOid(r->Oid))
        return false;
    r->Parents.clear();
    for (const std::string& s : SalGitSplit(f[1], ' '))
        if (SalGitIsHexOid(s))
            r->Parents.push_back(s);
    r->AuthorName = f[2];
    r->AuthorEmail = f[3];
    r->AuthorDate = f[4];
    r->CommitterName = f[5];
    r->CommitterEmail = f[6];
    r->CommitterDate = f[7];
    r->Decorations = f[8];
    r->Body = out.substr(pos);
    while (!r->Body.empty() && (r->Body.back() == '\n' || r->Body.back() == '\r'))
        r->Body.pop_back();
    return true;
}

//*****************************************************************************
//
// changed files (diff-tree / diff --name-status -z)
//

struct CSalGitChange
{
    char Status = 'M'; // A C D M R T U X
    int Score = 0;
    std::string Path;
    std::string OrigPath; // R / C
};

inline std::vector<CSalGitChange> SalGitParseNameStatusZ(const std::string& out)
{
    std::vector<CSalGitChange> r;
    std::vector<std::string> t = SalGitSplit(out, '\0');
    size_t i = 0;
    // diff-tree without --no-commit-id prints the commit id first; skip a leading oid line
    if (i < t.size() && SalGitIsHexOid(SalGitTrimEol(t[i])))
        i++;
    while (i < t.size())
    {
        std::string s = t[i++];
        while (!s.empty() && (s[0] == '\n' || s[0] == '\r'))
            s.erase(0, 1);
        if (s.empty())
            continue;
        char c = s[0];
        if (strchr("ACDMRTUXB", c) == NULL)
            continue;
        CSalGitChange ch;
        ch.Status = c;
        ch.Score = s.size() > 1 ? atoi(s.c_str() + 1) : 0;
        if (c == 'R' || c == 'C')
        {
            if (i + 1 >= t.size())
                break; // a rename needs two names; a cut record is dropped whole
            ch.OrigPath = t[i++];
            ch.Path = t[i++];
        }
        else
        {
            if (i >= t.size())
                break;
            ch.Path = t[i++];
        }
        if (!ch.Path.empty())
            r.push_back(ch);
    }
    return r;
}

//*****************************************************************************
//
// progress lines of fetch / push / clone (stderr, '\r' or '\n' separated)
//

struct CSalGitProgress
{
    bool Valid = false;
    std::string Phase;  // "Receiving objects"
    int Percent = -1;   // 0..100 or -1
    std::string Detail; // the text after the percent ("(450/1000), 1.20 MiB | 2.00 MiB/s")
};

inline CSalGitProgress SalGitParseProgress(const std::string& lineIn)
{
    CSalGitProgress p;
    std::string line = lineIn;
    if (SalGitStartsWith(line, "remote: "))
        line = line.substr(8);
    size_t colon = line.find(": ");
    if (colon == std::string::npos || colon == 0)
        return p;
    p.Phase = line.substr(0, colon);
    std::string rest = line.substr(colon + 2);
    size_t i = 0;
    while (i < rest.size() && rest[i] == ' ')
        i++;
    size_t j = i;
    while (j < rest.size() && rest[j] >= '0' && rest[j] <= '9')
        j++;
    if (j > i && j < rest.size() && rest[j] == '%')
    {
        p.Percent = atoi(rest.c_str() + i);
        if (p.Percent > 100)
            p.Percent = 100;
        size_t k = j + 1;
        while (k < rest.size() && rest[k] == ' ')
            k++;
        p.Detail = rest.substr(k);
    }
    else
        p.Detail = rest.substr(i);
    while (!p.Detail.empty() && (p.Detail.back() == ' ' || p.Detail.back() == '\r'))
        p.Detail.pop_back();
    // ", done." endings are kept in Detail
    p.Valid = true;
    return p;
}

//*****************************************************************************
//
// 455 (S1): gitlinks (submodules) of the index - `git ls-files -s -z`
// ("<mode> <oid> <stage>\t<path>\0"); each path once
//

inline std::vector<std::string> SalGitParseGitlinks(const std::string& out)
{
    std::vector<std::string> r;
    for (const std::string& rec : SalGitSplit(out, '\0'))
    {
        size_t tab = rec.find('\t');
        if (tab == std::string::npos || rec.compare(0, 7, "160000 ") != 0)
            continue;
        std::string path = rec.substr(tab + 1);
        if (!path.empty() && std::find(r.begin(), r.end(), path) == r.end())
            r.push_back(path);
    }
    return r;
}

//*****************************************************************************
//
// credentials in URLs (Q087): never stored, never shown
//

// TRUE when 'url' carries a password: scheme://user:password@host...
inline bool SalGitUrlHasPassword(const std::string& url)
{
    size_t s = url.find("://");
    if (s == std::string::npos)
        return false;
    size_t hostStart = s + 3;
    size_t slash = url.find('/', hostStart);
    std::string auth = url.substr(hostStart, slash == std::string::npos ? std::string::npos : slash - hostStart);
    size_t at = auth.rfind('@');
    if (at == std::string::npos)
        return false;
    return auth.find(':') < at;
}

// the URL without its password ("https://user@host/x"); other URLs unchanged
inline std::string SalGitUrlWithoutPassword(const std::string& url)
{
    if (!SalGitUrlHasPassword(url))
        return url;
    size_t s = url.find("://") + 3;
    size_t slash = url.find('/', s);
    std::string auth = url.substr(s, slash == std::string::npos ? std::string::npos : slash - s);
    size_t at = auth.rfind('@');
    size_t colon = auth.find(':');
    std::string user = auth.substr(0, colon);
    return url.substr(0, s) + user + auth.substr(at) + (slash == std::string::npos ? "" : url.substr(slash));
}

// 457 (security round 1, F8): the value of a credential-protocol secret line ("password=...",
// "oauth_refresh_token=...", "credential=...", at the start of a line) becomes "***"
inline std::string SalGitRedactSecretLines(const std::string& text)
{
    static const char* keys[] = {"password=", "oauth_refresh_token=", "credential="};
    std::string r;
    size_t p = 0;
    while (p < text.size())
    {
        size_t e = text.find_first_of("\r\n", p);
        size_t lineEnd = e == std::string::npos ? text.size() : e;
        size_t k = p;
        while (k < lineEnd && (text[k] == ' ' || text[k] == '\t'))
            k++;
        bool secret = false;
        for (const char* key : keys)
        {
            size_t n = strlen(key);
            if (text.compare(k, n, key) == 0)
            {
                r.append(text, p, k + n - p);
                r.append("***");
                secret = true;
                break;
            }
        }
        if (!secret)
            r.append(text, p, lineEnd - p);
        if (e == std::string::npos)
            break;
        r += text[e];
        p = e + 1;
        // (a secret value cannot hold CR or LF: Git's protocol refuses it)
    }
    return r;
}

// 458 review round 12: the most lines of a configured command the redaction of its echo hides around the line
// that names it - the earlier lines of a command the shell printed whole (SalGitRedactCommandEchoes,
// CSalGitOutputBuffer) and the lines of a command Git quoted over several lines (CSalGitEchoState). A
// configuration value of more lines is not written by hand; the cap keeps a false match from hiding all later
// output and keeps the work linear in the text
#define SALGIT_ECHO_MAX_LINES 64

// 458 review round 11 (S1): a part of a shell's error message after its echo marker that says only what
// went wrong ("command not found", "No such file or directory", "syntax error", ...) - never a word of the
// command. Anything else there (a program's name, a file, a token, the quoted command line) is hidden
inline bool SalGitShellErrorKind(std::string_view s)
{
    static const std::string_view kinds[] = {"command not found",
                                             "not found",
                                             "No such file or directory",
                                             "Permission denied",
                                             "Is a directory",
                                             "Not a directory",
                                             "syntax error",
                                             "Syntax error",
                                             "unexpected end of file",
                                             "bad substitution",
                                             "Bad substitution",
                                             "ambiguous redirect",
                                             "unbound variable",
                                             "parameter not set",
                                             "parameter null or not set",
                                             "not a valid identifier",
                                             "Bad file descriptor",
                                             "cannot execute binary file",
                                             "cannot execute",
                                             "Exec format error",
                                             "too many arguments",
                                             "integer expression expected",
                                             "unary operator expected",
                                             "binary operator expected",
                                             "numeric argument required",
                                             "readonly variable",
                                             "event not found",
                                             "Operation not permitted",
                                             "Text file busy",
                                             "File exists",
                                             "Argument list too long",
                                             "invalid option",
                                             "restricted",
                                             "Read-only file system",
                                             "Input/output error",
                                             "Broken pipe",
                                             "cannot open",
                                             "cannot create",
                                             "cannot overwrite existing file",
                                             "required file not found"};
    if (s.size() < 9 || s.size() > 30)
        return false; // (458 review round 12: none is shorter or longer - the common case answered at once)
    for (const std::string_view& k : kinds)
        if (s == k)
            return true;
    return false;
}

// 458 review round 11 (S1): the position of a shell's echo marker in 'line' - bash (the shell of Git for
// Windows) prints "<$0>: line <n>: <message>" and, for a syntax error, "<$0>: -c: line <n>: <message>";
// dash / ash print "<$0>: <n>: <message>" (taken only before a known kind of error, SalGitShellErrorKind).
// Git runs a configured command (a credential helper, core.sshCommand, a filter, an editor, ...) as
// "sh -c '<command> \"$@\"' '<command>' ...": $0 IS the command text. 'start' gets the position of the
// marker's ": ", 'lineNo' (when given) the line number <n>, the result the position after the marker; npos
// when the line holds none. 458 review round 12: a server's line ("remote: <hook>: line 3: jq: command not
// found") holds no configured command of the user's: none (SHOULD 6); linear in the line - bash's first
// marker is taken, of dash's form at most 8 candidates, each tested right after its marker (SHOULD 3: every
// ": <n>: " rescanned the rest of the line, 64 KiB took 26 s)
inline size_t SalGitShellEchoMarker(std::string_view line, size_t& start, size_t* lineNo = nullptr)
{
    if (line.compare(0, 8, "remote: ") == 0)
        return std::string_view::npos;
    auto digitsAt = [&](size_t p) -> size_t
    {
        size_t q = p;
        size_t n = 0;
        while (q < line.size() && line[q] >= '0' && line[q] <= '9')
        {
            if (n < 1000000000)
                n = n * 10 + (line[q] - '0');
            q++;
        }
        if (q > p && lineNo != nullptr)
            *lineNo = n;
        return q > p && line.compare(q, 2, ": ") == 0 ? q + 2 : std::string_view::npos;
    };
    for (size_t p = line.find(": line "); p != std::string_view::npos; p = line.find(": line ", p + 1))
    {
        size_t end = digitsAt(p + 7);
        if (end == std::string_view::npos)
            continue;
        start = p >= 4 && line.compare(p - 4, 4, ": -c") == 0 ? p - 4 : p;
        return end;
    }
    // dash / ash: "<$0>: <n>: <message>" - not a line of Git's own
    for (const char* own : {"fatal: ", "error: ", "warning: ", "hint: "})
        if (line.compare(0, strlen(own), own) == 0)
            return std::string_view::npos;
    int candidates = 0;
    for (size_t p = line.find(": "); p != std::string_view::npos && candidates < 8; p = line.find(": ", p + 1))
    {
        size_t end = digitsAt(p + 2);
        if (end == std::string_view::npos)
            continue;
        candidates++;
        // the kind of error is the first part after the marker ("Syntax error: ...", "cannot open <x>: ...") or
        // the second ("<word>: not found")
        std::string_view rest = line.substr(end);
        size_t b = rest.find(": ");
        std::string_view first = rest.substr(0, b);
        bool kind = SalGitShellErrorKind(first) || first.compare(0, 12, "Syntax error") == 0 ||
                    first.compare(0, 12, "cannot open ") == 0 || first.compare(0, 14, "cannot create ") == 0;
        if (!kind && b != std::string_view::npos)
        {
            size_t c = rest.find(": ", b + 2);
            kind = SalGitShellErrorKind(rest.substr(b + 2, c == std::string_view::npos ? std::string_view::npos : c - b - 2));
        }
        if (kind)
        {
            start = p;
            return end;
        }
    }
    return std::string_view::npos;
}

// 458 review round 11 (S1): a line of Git's own output, never a line of a command's text - Git's message
// prefixes ("fatal: ", "error: ", "warning: ", "hint: ", "remote: "), "Cloning into ", a progress line
// ("Receiving objects:  50% (1/2)") or a line already hidden ("***..."). 458 review round 12 (SHOULD 1): and
// "From <url>" / "To <url>", a ref's update
// ("   1111111..2222222  main -> origin/main", " * [new branch] ...", " ! [rejected] ..."), a merge's lines
// ("Updating 1111111..2222222", "Fast-forward", " src/a.c | 2 +-", " 1 file changed, ...", "Auto-merging ",
// "CONFLICT (") - the hiding of an echoed command's earlier lines stops there; 458 review round 14 (1): and
// "Executing: " (the sequencer's line before an exec command runs). 458 review round 13 (7): not
// "> " - Git never prints it, a command's line may start so ("> /dev/null; curl -u b:S x"); the progress
// window's own command line is a line of its own kind there (CSalGitOutputBuffer)
inline bool SalGitLineIsGitOwn(std::string_view s)
{
    static const std::string_view own[] = {"fatal: ",
                                           "error: ",
                                           "warning: ",
                                           "hint: ",
                                           "remote: ",
                                           "Cloning into ",
                                           "Entering '",
                                           "***",
                                           "From ",
                                           "To ",
                                           "Updating ",
                                           "Fast-forward",
                                           "Already up to date",
                                           "Auto-merging ",
                                           "CONFLICT (",
                                           "Automatic merge failed",
                                           "Merge made by",
                                           "Switched to ",
                                           "Your branch ",
                                           "HEAD is now at ",
                                           "Successfully rebased",
                                           "Rebasing (",
                                           "Total ",
                                           "Executing: ",
                                           "failed to run command '"};
    for (const std::string_view& o : own)
        if (s.size() >= o.size() && s.compare(0, o.size(), o) == 0)
            return true;
    if (!s.empty() && s[0] == ' ')
    {
        size_t t = s.find_first_not_of(' ');
        if (t != std::string_view::npos && t <= 3)
        {
            std::string_view r = s.substr(t);
            // " * [new branch]", " + 1a2b..3c4d", " ! [rejected]", " = [up to date]", " - [deleted]", " t [tag update]"
            if (r.size() >= 3 && strchr("*+-!=t", r[0]) != nullptr && r[1] == ' ' &&
                (r[2] == '[' || (r[2] >= '0' && r[2] <= '9') || (r[2] >= 'a' && r[2] <= 'f')))
                return true;
            // "1111111..2222222  main -> origin/main"
            size_t h = 0;
            while (h < r.size() && ((r[h] >= '0' && r[h] <= '9') || (r[h] >= 'a' && r[h] <= 'f')))
                h++;
            if (h >= 4 && r.compare(h, 2, "..") == 0)
                return true;
            // a diffstat line " src/a.c | 2 +-", " img.png | Bin 0 -> 12 bytes"
            size_t bar = r.find(" | ");
            if (bar != std::string_view::npos)
            {
                size_t d = r.find_first_not_of(' ', bar + 3);
                if (d != std::string_view::npos && ((r[d] >= '0' && r[d] <= '9') || r.compare(d, 4, "Bin ") == 0))
                    return true;
            }
            for (const char* m : {"create mode ", "delete mode ", "mode change ", "rename "})
                if (r.compare(0, strlen(m), m) == 0)
                    return true;
            if (r.find(" file changed") != std::string_view::npos || r.find(" files changed") != std::string_view::npos)
                return true;
        }
    }
    size_t pc = s.find("% (");
    return pc != std::string_view::npos && pc > 0 && s[pc - 1] >= '0' && s[pc - 1] <= '9' && s.find(": ") < pc;
}

// 458 review round 12 (SHOULD 1): 'path' looks like a file's path - a folder in it ('/' or '\'), only
// characters of a path: a space is allowed but no option word after it (" -x"; "OneDrive - Contoso" is a
// folder), a ':' only after a drive
// letter, no character of shell syntax (; | & < > ( ) $ ` ' " = * ? [ ] { } # ! %), no control character and
// no '-' first. 'rooted' = it starts at a root ("/", "X:/", "X:\", "./", "../", ".\", "~/", ".git/"),
// 'spaces' = it holds a space; 'parens' = '(' and ')' are allowed ("C:/Users/x (old)/.ssh/config")
inline bool SalGitEchoPathLike(std::string_view path, bool& rooted, bool& spaces, bool parens = false)
{
    rooted = spaces = false;
    if (path.empty() || path[0] == '-' || path.find_first_of("/\\") == std::string_view::npos)
        return false;
    bool drive = path.size() >= 3 && ((path[0] >= 'A' && path[0] <= 'Z') || (path[0] >= 'a' && path[0] <= 'z')) && path[1] == ':' &&
                 (path[2] == '/' || path[2] == '\\');
    rooted = drive || path[0] == '/';
    for (const char* r : {"./", "../", ".\\", "..\\", "~/", ".git/"})
        if (path.compare(0, strlen(r), r) == 0)
            rooted = true;
    for (size_t i = 0; i < path.size(); i++)
    {
        unsigned char c = (unsigned char)path[i];
        if (c == ' ')
        {
            spaces = true;
            if (i + 2 < path.size() && path[i + 1] == '-' && path[i + 2] != ' ')
                return false; // (an option: a program's command line)
            continue;
        }
        if (parens && (c == '(' || c == ')'))
            continue;
        if (c < 0x20 || c == 0x7f || (c == ':' && !(drive && i == 1)) || (c < 0x80 && strchr(";|&<>()$`'\"=*?[]{}#!%", c) != nullptr))
            return false;
    }
    return true;
}

// 458 review round 13 (3): a path whose parentheses can only be a folder's or a file's name ("Program Files
// (x86)", "project (1)", "check (1).sh") - balanced, not nested, not first, something inside and no folder
// separator inside. Unquoted, such a word is a syntax error for bash (always the "-c:" form of its marker),
// so a path like this before a marker without "-c" is a script file's name, not a command
inline bool SalGitEchoParensAreNames(std::string_view path)
{
    bool open = false;
    for (size_t i = 0; i < path.size(); i++)
    {
        char c = path[i];
        if (c == '(')
        {
            if (open || i == 0 || i + 1 >= path.size() || path[i + 1] == ')')
                return false;
            open = true;
        }
        else if (c == ')')
        {
            if (!open)
                return false;
            open = false;
        }
        else if (open && (c == '/' || c == '\\'))
            return false;
    }
    return !open;
}

// 458 review round 13 (3): 'path' is a file's path for SalGitEchoIsScript / SalGitEchoIsHook - path-like
// (SalGitEchoPathLike; parentheses of names allowed: SalGitEchoParensAreNames), a space only from a root
inline bool SalGitEchoFileLike(std::string_view path)
{
    bool rooted, spaces;
    return SalGitEchoPathLike(path, rooted, spaces, true) && (!spaces || rooted) && SalGitEchoParensAreNames(path);
}

// 458 review round 13 (2): one word of a line of a shell command as bash runs it (SalGitEchoBashWords);
// 'Command' = it stands where bash takes a command's name
struct CSalGitBashWord
{
    std::string Text;
    bool Command = false;
    bool File = false; // (458 review round 14: the file of a redirection - "< /nonexistent/in")
};

// 458 review round 13 (2): the words of one line of a shell command as bash runs them - quotes removed, a
// backslash keeps the next character ("C:/Program\ Files/x" is one word with a space, "C:\x\y" becomes
// "C:xy"), an unquoted blank or operator (; | & ( ) < >) ends a word; a word is in a command's position when
// it is the first, follows an operator, a keyword (if then else elif do while until time ! { }) or the
// NAME=value assignments before a command; the word after a redirection is a file. At most 'maxWords'
// words; linear in the line
inline std::vector<CSalGitBashWord> SalGitEchoBashWords(std::string_view s, size_t maxWords = 64)
{
    std::vector<CSalGitBashWord> words;
    bool cmdPos = true, redirect = false;
    size_t i = 0;
    while (i < s.size() && words.size() < maxWords)
    {
        char c = s[i];
        if (c == ' ' || c == '\t')
        {
            i++;
            continue;
        }
        if (strchr(";|&()<>", c) != nullptr)
        {
            if (c == '<' || c == '>')
                redirect = true;
            else
                cmdPos = true;
            i++;
            continue;
        }
        CSalGitBashWord w;
        bool quoted = false;
        while (i < s.size())
        {
            char d = s[i];
            if (d == ' ' || d == '\t' || strchr(";|&()<>", d) != nullptr)
                break;
            if (d == '\\')
            {
                if (i + 1 < s.size())
                    w.Text += s[i + 1];
                i += 2;
                continue;
            }
            if (d == '\'')
            {
                size_t e = s.find('\'', i + 1);
                if (e == std::string_view::npos)
                    e = s.size();
                w.Text.append(s.substr(i + 1, e - i - 1));
                i = e + 1;
                quoted = true;
                continue;
            }
            if (d == '"')
            {
                for (i++; i < s.size() && s[i] != '"'; i++)
                {
                    if (s[i] == '\\' && i + 1 < s.size() && strchr("$`\"\\", s[i + 1]) != nullptr)
                        i++;
                    w.Text += s[i];
                }
                i++;
                quoted = true;
                continue;
            }
            w.Text += d;
            i++;
        }
        if (redirect)
        {
            redirect = false; // (a file: the position stays)
            w.File = true;
            words.push_back(std::move(w));
            continue;
        }
        w.Command = cmdPos;
        if (cmdPos)
        {
            size_t eq = w.Text.find('=');
            bool assign = !quoted && eq != std::string::npos && eq > 0 && !(w.Text[0] >= '0' && w.Text[0] <= '9');
            for (size_t k = 0; assign && k < eq; k++)
            {
                char ch = w.Text[k];
                assign = (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9') || ch == '_';
            }
            bool keyword = false;
            for (const char* kw : {"if", "then", "else", "elif", "do", "while", "until", "time", "!", "{", "}"})
                if (!quoted && w.Text == kw)
                    keyword = true;
            if (assign || keyword)
                w.Command = false;
            else
                cmdPos = false;
        }
        words.push_back(std::move(w));
    }
    return words;
}

// 458 review round 13 (2): 'word' (SalGitEchoBashWords) is the word bash names in its message ('subject') -
// the same text, or "~/<rest>" whose expansion bash printed ("/home/x/<rest>")
inline bool SalGitEchoWordIs(const std::string& word, std::string_view subject)
{
    if (!word.empty() && subject == word)
        return true;
    size_t r = word.size() - 1; // (the length of "/<rest>")
    return word.size() > 2 && word.compare(0, 2, "~/") == 0 && subject.size() > r &&
           subject.compare(subject.size() - r, r, std::string_view(word).substr(1)) == 0;
}

// 458 review round 13 (1, 2): the word bash failed to run ('subject') is a command's name on $0's last line
// ('zero') - bash's reading of it (SalGitEchoBashWords, SalGitEchoWordIs)
inline bool SalGitEchoIsCommandWord(std::string_view zero, std::string_view subject)
{
    for (const CSalGitBashWord& w : SalGitEchoBashWords(zero))
        if (w.Command && SalGitEchoWordIs(w.Text, subject))
            return true;
    return false;
}

// 458 review round 14 (3): the word bash names in a runtime error ('subject': the command it failed to run, or
// the file of a redirection it failed to open) is a command's name or a redirection's file on 'line' as bash
// reads it - the line of the command bash reports the error for
inline bool SalGitEchoLineHoldsWord(std::string_view line, std::string_view subject)
{
    if (subject.empty())
        return false;
    for (const CSalGitBashWord& w : SalGitEchoBashWords(line))
        if ((w.Command || w.File) && SalGitEchoWordIs(w.Text, subject))
            return true;
    return false;
}

// 458 review round 11 (S1) / 12 (SHOULD 1): $0 of a shell's echo is a script file's path, not a configured
// command - what follows comes from the file, and a path holds no argument: a path (SalGitEchoPathLike; with
// a space only from a root: "C:/Users/John Doe/my repo/scripts/check.sh", "/c/Users/John Doe/.ssh/config"),
// not a shell's own name ("/usr/bin/bash: line 1: ..." of a "bash -c <command>": that command's words follow;
// "environment" is bash's name for a function's line) and not a program with arguments whose first word the
// shell failed to run ("/opt/helper store S: line 1: /opt/helper: No such file or directory" - 'subject' is
// the part after the marker; bash drops the backslashes of an unquoted word: "C:\tools\helper.exe S" fails as
// "C:toolshelper.exe"), nor the program the shell failed to run itself ("<lines>\n/opt/helper: line 2:
// /opt/helper: No such file or directory": the last line of a command of several lines - a script's own error
// never names the script)
inline bool SalGitEchoIsScript(std::string_view path, std::string_view subject)
{
    if (!SalGitEchoFileLike(path))
        return false;
    size_t slash = path.find_last_of("/\\");
    std::string_view name = slash == std::string_view::npos ? path : path.substr(slash + 1);
    for (const char* shell : {"sh", "bash", "dash", "ash", "zsh", "ksh", "sh.exe", "bash.exe", "environment"})
        if (name == shell)
            return false;
    if (subject == path)
        return false;
    // 458 review round 13 (2): bash's reading of the first word - "~/bin/x S" fails as "/home/u/bin/x",
    // "C:/Program\ Files/x.exe S" as "C:/Program Files/x.exe", "C:\x\y.exe" as "C:xy.exe"
    std::vector<CSalGitBashWord> first = SalGitEchoBashWords(path, 1);
    return first.empty() || !SalGitEchoWordIs(first[0].Text, subject);
}

// 458 review round 12 (SHOULD 2): ssh's own message about its configuration file - "<file>: line <n>: Bad
// configuration option: <word>" has the form of bash's echo marker (Windows OpenSSH writes the file as
// "C:\\Users\\x/.ssh/config"); the file and the option are no configured command. 'rest' = the text after the
// marker; the file must have no character of shell syntax and no option word (SalGitEchoPathLike's rules;
// parentheses allowed when both the message and the file's name are ssh's)
inline bool SalGitEchoIsSshConfig(std::string_view file, std::string_view rest)
{
    static const char* msgs[] = {"Bad configuration option", "Missing argument", "keyword ", "garbage at end of line",
                                 "Unsupported option", "Deprecated option", "Bad key types", "Bad yes/no", "Bad number",
                                 "Bad SSH2 ", "Bad protocol", "Bad escape character", "Bad forwarding", "Bad Match "};
    bool msg = false;
    for (const char* m : msgs)
        if (rest.compare(0, strlen(m), m) == 0)
            msg = true;
    bool name = false;
    for (const char* n : {"/.ssh/config", "\\.ssh\\config", "\\.ssh/config", "/ssh_config", "\\ssh_config"})
    {
        size_t k = strlen(n);
        if (file.size() >= k)
        {
            name = true;
            for (size_t i = 0; i < k && name; i++)
            {
                char c = file[file.size() - k + i];
                name = (c >= 'A' && c <= 'Z' ? c - 'A' + 'a' : c) == n[i];
            }
            if (name)
                break;
        }
    }
    if (!msg && !name)
        return false;
    // (458 review round 13, 3: parentheses of a folder's name - SalGitEchoParensAreNames - whenever one of them
    // holds: Windows OpenSSH's doubled backslashes are not the file's name above)
    bool rooted, spaces;
    return SalGitEchoPathLike(file, rooted, spaces, true) && ((msg && name) || SalGitEchoParensAreNames(file));
}

// 458 review round 12 (SHOULD 1): a line of a command that goes on in the next line - it ends with a line
// continuation, a pipe, "&&" / "||" or an open brace / parenthesis
inline bool SalGitEchoContinues(std::string_view s)
{
    size_t t = s.find_last_not_of(" \t");
    return t != std::string_view::npos && strchr("\\|&{(", s[t]) != nullptr;
}

// 458 review round 12 (SHOULD 6): the program of "cannot spawn <program>: <error>" is a hook ("cannot spawn
// .git/hooks/pre-commit: No such file or directory", a file of core.hooksPath) - Git runs a hook by its file's
// name, no configured command line
inline bool SalGitEchoIsHook(std::string_view path)
{
    static const char* hooks[] = {"applypatch-msg", "pre-applypatch", "post-applypatch", "pre-commit", "pre-merge-commit",
                                  "prepare-commit-msg", "commit-msg", "post-commit", "pre-rebase", "post-checkout",
                                  "post-merge", "pre-push", "pre-receive", "update", "proc-receive", "post-receive",
                                  "post-update", "reference-transaction", "push-to-checkout", "pre-auto-gc", "post-rewrite",
                                  "sendemail-validate", "fsmonitor-watchman", "p4-changelist", "p4-prepare-changelist",
                                  "p4-post-changelist", "p4-pre-submit", "post-index-change"};
    if (!SalGitEchoFileLike(path))
        return false;
    std::string_view name = path.substr(path.find_last_of("/\\") + 1);
    for (const char* h : hooks)
        if (name == h)
            return true;
    return false;
}

// 458 review round 12 (SHOULD 6): "git <command> [-<option>]... <object id>" - Git's own command for a
// submodule's update ("Execution of 'git checkout -q 1234abcd' failed in submodule path 'sub'"), no
// configured command: a lower-case command and options of letters and '-' only, then the object id
inline bool SalGitEchoIsBuiltinGit(std::string_view c)
{
    if (c.compare(0, 4, "git ") != 0)
        return false;
    std::vector<std::string_view> words;
    for (size_t p = 4; p < c.size();)
    {
        size_t e = c.find(' ', p);
        if (e == std::string_view::npos)
            e = c.size();
        if (e == p)
            return false;
        words.push_back(c.substr(p, e - p));
        p = e + 1;
        if (words.size() > 8)
            return false;
    }
    if (words.size() < 2)
        return false;
    for (size_t i = 0; i + 1 < words.size(); i++)
    {
        std::string_view w = words[i];
        if ((i == 0) == (w[0] == '-') || (i > 0 && w.size() < 2))
            return false;
        for (char ch : w)
            if (!((ch >= 'a' && ch <= 'z') || ch == '-'))
                return false;
    }
    std::string_view id = words.back();
    if (id.size() < 7 || id.size() > 64)
        return false;
    for (char ch : id)
        if (!((ch >= '0' && ch <= '9') || (ch >= 'a' && ch <= 'f')))
            return false;
    return true;
}

// 458 review round 11 (S1) / 12 (SHOULD 4, 5): a message of Git's own that names a configured command - the
// text before it, Git's own texts after it (from Git 2.51's message catalogue: the format strings of git.exe
// that print a filter / helper / subprocess / textconv / editor / pager / askpass / fsmonitor / trailer /
// submodule / proxy / gpg / bisect command) and how it ends
#define SALGIT_PH_EOL 1   // a quote that ends the line ends it too ("cannot fork to run external filter '%s'")
#define SALGIT_PH_LINE 2  // its end is on the same line or it is not this message ("unable to start '%s' filter")
#define SALGIT_PH_ONE 4   // never goes on over lines: without its end the rest of the line is the command
#define SALGIT_PH_REST 8  // the rest of the line is the command ("Executing: %s")
#define SALGIT_PH_LAST 16 // its last end on the line (": " of "cannot spawn %s: %s")
#define SALGIT_PH_GIT 32  // Git's own "git <command> ... <id>" stays (SalGitEchoIsBuiltinGit)
#define SALGIT_PH_HOOK 64 // a hook's file stays (SalGitEchoIsHook)
// 458 review round 14 (2): a phrase goes on over lines only from a line of Git's message - "error: ", "fatal: ",
// "warning: " first (every such phrase of Git 2.51 comes from error() / die() / die_message() / warning(): the
// sources, scratch impl/R14/gitsrc) or the phrase itself first for one Git prints bare (git.c's fprintf of
// "failed to run command '%s': %s")
#define SALGIT_PH_BARE 128
// 458 review round 14 (5): the command comes after "<alias>': '" ("while expanding alias '%s': '%s': <error>")
#define SALGIT_PH_ALIAS 256
struct CSalGitEchoPhrase
{
    const char* Start;   // the text before the command
    const char* Ends[3]; // Git's texts after it (nullptr = no more)
    int How;             // SALGIT_PH_*
};
inline const CSalGitEchoPhrase* SalGitEchoPhrases(size_t& count)
{
    static const CSalGitEchoPhrase phrases[] = {
        {"credential helper '", {"' told us to quit"}, 0},
        {"cannot fork to run external filter '", {}, SALGIT_PH_EOL},
        {"cannot feed the input to external filter '", {}, SALGIT_PH_EOL},
        {"external filter '", {"' failed", "' is not available anymore", "' signaled that '"}, 0},
        {"cannot fork to run subprocess '", {}, SALGIT_PH_EOL},
        {"initialization for subprocess '", {"' failed"}, 0},
        {"subprocess '", {"' requested unsupported capability '"}, 0},
        {"textconv command '", {}, SALGIT_PH_EOL},
        {"problem with the editor '", {}, SALGIT_PH_EOL},
        {"unable to start editor '", {}, SALGIT_PH_EOL},
        {"unable to execute pager '", {}, SALGIT_PH_EOL},
        {"askpass response from '", {}, SALGIT_PH_EOL},
        {"fsmonitor process '", {"' returned "}, SALGIT_PH_EOL},
        {"running trailer command '", {"' failed"}, 0},
        {"Execution of '", {"' failed in submodule path '"}, SALGIT_PH_GIT},
        {"failed to run command '", {"': "}, SALGIT_PH_BARE},
        {"failed to exec '", {}, SALGIT_PH_EOL},
        {"unable to start '", {"' filter"}, SALGIT_PH_LINE},
        {"cannot spawn ", {": "}, SALGIT_PH_ONE | SALGIT_PH_LAST | SALGIT_PH_HOOK},
        {"while expanding alias '", {"': "}, SALGIT_PH_LAST | SALGIT_PH_ALIAS},
        {"cannot start proxy ", {}, SALGIT_PH_REST},
        {"Executing: ", {}, SALGIT_PH_REST},
        {"execution failed: ", {}, SALGIT_PH_REST},
        {"execution succeeded: ", {}, SALGIT_PH_REST},
        {"gpg.ssh.defaultKeyCommand failed: ", {}, SALGIT_PH_REST},
        {"gpg.ssh.defaultKeyCommand succeeded but returned no keys: ", {}, SALGIT_PH_REST},
        {"bisect run failed: exit code ", {}, SALGIT_PH_REST},
    };
    count = sizeof(phrases) / sizeof(phrases[0]);
    return phrases;
}

// 458 review round 12 (SHOULD 4): where the command of 'ph' ends in 's' from 'from' (npos: not on this line).
// An end is taken only after an even number of "'" of the command ('odd' = its text on earlier lines held an
// odd number): a quote of the command's own ("sh -c 'cat >/dev/null'") is not Git's closing quote. The first
// such end wins (SALGIT_PH_LAST: the last). Linear in the line
inline size_t SalGitEchoPhraseEnd(const std::string& s, size_t from, const CSalGitEchoPhrase& ph, bool odd)
{
    size_t best = std::string::npos;
    for (const char* e : ph.Ends)
    {
        if (e == nullptr)
            break;
        bool o = odd;
        size_t counted = from;
        for (size_t q = s.find(e, from); q != std::string::npos; q = s.find(e, q + 1))
        {
            if (!(ph.How & SALGIT_PH_LAST) && q >= best)
                break;
            for (; counted < q; counted++)
                if (s[counted] == '\'')
                    o = !o;
            if (!o)
            {
                if (!(ph.How & SALGIT_PH_LAST))
                {
                    best = q;
                    break;
                }
                if (best == std::string::npos || q > best)
                    best = q;
            }
        }
    }
    if ((ph.How & SALGIT_PH_EOL) != 0)
    {
        size_t t = s.find_last_not_of(" \t");
        if (t != std::string::npos && t >= from && s[t] == '\'' && (best == std::string::npos || t < best))
        {
            bool o = odd;
            for (size_t i = from; i < t; i++)
                if (s[i] == '\'')
                    o = !o;
            if (!o)
                best = t;
        }
    }
    return best;
}

// the state of SalGitRedactEchoLine between the lines of one stream: a command Git quoted that goes on over
// the next lines (its message, the parity of its quotes so far, the lines of it hidden)
// (458 review round 13, 6 / 14, 2: a message that goes on began a line of Git's own - "error: ", "fatal: ",
// "warning: " or a bare phrase, SALGIT_PH_BARE -: its command goes on to Git's text after it, a line of Git's own
// or a shell's echo marker, without a cap of lines)
struct CSalGitEchoState
{
    const CSalGitEchoPhrase* Pending = nullptr;
    bool OddQuotes = false;
};

// 458 review round 13: what SalGitRedactEchoLine tells its caller about the lines before an echo of the shell
// - which of them may be the earlier lines of the command (bash prints $0 whole, its last line before the marker)
struct CSalGitEchoBack
{
    bool Marker = false;    // the line held a shell's echo marker (rewritten or kept)
    size_t Must = 0;        // that many lines before are the command's for sure (bash's line number: hidden
                            // whatever they look like, up to an earlier echo or the step's start)
    bool Unbounded = false; // the line is surely a command's echo: the hiding after 'Must' has no cap of lines
    std::string Zero;       // $0's last line (the text before the marker) - an earlier echo of the same $0 (kept
                            // as a script's error, or with fewer lines known) is hidden with its lines too
    // 458 review round 14 (3): a runtime error of the command (not a syntax error, not a shell's or a placeholder's
    // own name): the word bash names, its line number and whether $0's last line holds the word - the line of $0
    // that failed is then found among the lines before, and how many there are is known (SalGitEchoScanBack)
    bool Runtime = false;
    bool OnLast = false;
    size_t LineNo = 0;
    std::string Subject;
};

// 458 review round 14: what the hiding of a command's earlier lines (SalGitEchoScanBack) knows of one line of a
// text (SalGitRedactCommandEchoes) or of the progress window (CSalGitOutputBuffer)
struct CSalGitEchoMeta
{
    std::string Raw;        // the line as it came (before the echo rules)
    std::string Zero;       // a shell's echo: $0's last line (empty: none, or a shell's own name)
    std::string Snap;       // the text before a scan back hid it (for an undo)
    size_t Seq = 0;         // the line's number in the text / the window
    size_t By = (size_t)-1; // the echo (its Seq) whose scan hid it
    signed char Kind = 1;   // 0 stdout, 1 stderr, 2 the window's command line (a step's start)
    bool Marker = false;    // a shell's echo (rewritten or kept)
    bool Kept = false;      // a shell's echo kept as a script's error
    bool SnapKept = false;  // (Kept before the scan back hid it)
    bool Hidden = false;    // hidden by a scan back
};

// 458 review round 13: the hidden form of a shell's echo line - $0 (the text before the marker at 'mStart')
// becomes "***", of the text after the marker ('mEnd') only the kinds of error stay (SalGitShellErrorKind)
inline void SalGitHideEchoMarker(std::string& s, size_t mStart, size_t mEnd)
{
    std::string_view after = std::string_view(s).substr(mEnd);
    std::string tail;
    for (size_t a = 0; a <= after.size();)
    {
        size_t b = after.find(": ", a);
        std::string_view part = after.substr(a, b == std::string_view::npos ? std::string_view::npos : b - a);
        if (a > 0)
            tail += ": ";
        if (SalGitShellErrorKind(part))
            tail += part;
        else if (part.compare(0, 34, "syntax error near unexpected token") == 0)
            tail += "syntax error near unexpected token ***";
        else if (part.compare(0, 41, "unexpected EOF while looking for matching") == 0)
            tail += "unexpected EOF while looking for matching ***";
        else if (!part.empty())
            tail += "***";
        a = b == std::string_view::npos ? after.size() + 1 : b + 2;
    }
    s = (mStart > 0 ? "***" : "") + s.substr(mStart, mEnd - mStart) + tail;
}

// 458 review round 11 (S1): one line of Git's output (without its line end) with an echo of a configured
// command hidden - the command may hold a password ("!f() { echo password=S; }; f", "sshpass -p S ssh",
// "curl -u bob:S"), and Git's stderr reaches the command log (SalGitLogExcerpt), the message a failed run
// shows (SalGitRunMessage) and the progress window (CSalGitOutputBuffer). Measured with Git 2.51.1
// (specs/458-git-credential-security-audit/probe/r11/measure.sh):
// - the shell's echo of $0 (SalGitShellEchoMarker): the text before the marker is the command ("***"); after
//   it only the kinds of error stay (SalGitShellErrorKind: "***: -c: line 1: syntax error near unexpected
//   token ***", "***: line 1: ***: command not found"), the quoted command line of a syntax error is hidden.
//   Readable (review round 12, SHOULD 1, 2): a script file's own error ($0 its path, SalGitEchoIsScript - a
//   space in it allowed) and ssh's message about its configuration file (SalGitEchoIsSshConfig);
// - Git's own messages that name the command (CSalGitEchoPhrase): the command becomes "***" up to Git's text
//   after it; one that goes on over lines is hidden until that text ('st'), a line of Git's own
//   (SalGitLineIsGitOwn) or SALGIT_ECHO_MAX_LINES lines (review round 12, SHOULD 4, 5).
// Returns 0 when the line stays, 1 when it was rewritten, 2 when it was rewritten and a command of several
// lines may have its earlier lines before it (bash prints $0 whole): $0's last line shows the shell syntax of a
// command's end (; | & ( ) { } ` or a quote), the error is on a line after the first (bash counts the lines of
// the command), or the word that failed is not on this line - the caller hides the lines before it
// (SalGitRedactCommandEchoes); 3 when it was rewritten and only earlier lines that go on into the next
// (SalGitEchoContinues) can be the command's. Hidden on the safe side: a false match only shows "***" in a
// message. Not recognised: what a configured program prints itself ("cat: /path/S: No such file or
// directory" - its own output). 458 review round 13: 'back' (when given) gets how far back the command's lines
// may reach (CSalGitEchoBack): a "-c:" marker is always a command's (a script never prints it: 1), the word
// that failed is compared with bash's reading of the last line's command words (SalGitEchoIsCommandWord: 1, 2),
// bash's line number makes that many earlier lines the command's for sure (6)
inline int SalGitRedactEchoLine(std::string& s, CSalGitEchoState& st, CSalGitEchoBack* back = nullptr)
{
    CSalGitEchoBack local;
    CSalGitEchoBack& bk = back != nullptr ? *back : local;
    bk = CSalGitEchoBack();
    size_t mStart = 0, lineNo = 0;
    size_t mEnd = SalGitShellEchoMarker(s, mStart, &lineNo);
    if (st.Pending != nullptr)
    {
        // (458 review round 14, 2: a shell's echo marker always ends it - the line is then read as a marker; a line
        // like one of Git's own no longer does - the message began on a line of Git's own, so its text after the
        // command comes, and a command's line may look like Git's: "fatal: ...", "From ...", "Executing: ..." of a
        // here-document, measured)
        if (mEnd != std::string::npos)
            st = CSalGitEchoState(); // (it ended without Git's text after it: this line is another one)
        else
        {
            size_t q = SalGitEchoPhraseEnd(s, 0, *st.Pending, st.OddQuotes);
            if (q == std::string::npos)
            {
                for (char c : s)
                    if (c == '\'')
                        st.OddQuotes = !st.OddQuotes;
                if (!s.empty())
                    s = "***";
                return 1;
            }
            s = "***" + s.substr(q);
            st = CSalGitEchoState();
            return 1;
        }
    }
    if (mEnd != std::string::npos)
    {
        bk.Marker = true;
        std::string_view zero = std::string_view(s).substr(0, mStart), after = std::string_view(s).substr(mEnd);
        std::string_view subject = after.substr(0, after.find(": "));
        bool dashC = s.compare(mStart, 4, ": -c") == 0;
        bk.Zero = std::string(zero);
        if (!dashC && (SalGitEchoIsScript(zero, subject) || SalGitEchoIsSshConfig(zero, after)))
            return 0;
        // may the lines before be the earlier lines of the command?
        int scan = 3;
        size_t slash = zero.find_last_of("/\\");
        std::string_view name = slash == std::string_view::npos ? zero : zero.substr(slash + 1);
        bool shell = zero.empty() || zero == "***";
        for (const char* sh : {"sh", "bash", "dash", "ash", "zsh", "ksh", "sh.exe", "bash.exe", "environment"})
            if (name == sh)
                shell = true;
        bool kind = subject.empty() || SalGitShellErrorKind(subject) || subject.compare(0, 12, "syntax error") == 0 ||
                    subject.compare(0, 12, "Syntax error") == 0;
        // (458 review round 14, 4: a placeholder for $0 - "bash -c '<cmd>' -- <args>" of pre-commit, "xargs sh -c
        // '<cmd>' _" - is no command text either; a command of several lines whose last line is such a word and
        // fails there still hides back below: "nosuch S<LF>_" fails as "_: line 2: _: command not found")
        bool placeholder = zero == "--" || zero == "-" || zero == "_";
        bool onLast = !kind && SalGitEchoIsCommandWord(zero, subject);
        if (shell)
        {
            scan = 1; // (no command text before: the shell's own name, or a line hidden already)
            bk.Zero.clear();
        }
        else if (placeholder && !dashC && !(lineNo > 1 && onLast))
            scan = 1; // (its $0 kept: a later echo of the same placeholder may prove it a command's last line)
        else if (dashC)
        {
            // (458 review round 13, 1: bash's syntax error in its -c command - a script file's never has "-c:";
            // "unexpected end of file" is counted on the line after the command's last)
            scan = 2;
            bk.Unbounded = true;
            bool eof = after.find("unexpected end of file") != std::string_view::npos;
            bk.Must = lineNo > (eof ? 2u : 1u) ? lineNo - (eof ? 2 : 1) : 0;
        }
        else if (lineNo > 1 && onLast)
        {
            // (458 review round 13, 6: the command that failed on line <n> is on $0's last line - the n - 1 lines
            // before are the command's; more may be when the last line repeats it)
            scan = 2;
            bk.Must = lineNo - 1;
        }
        else if (zero.find_first_of(";|&(){}'\"`") != std::string_view::npos || lineNo > 1)
            scan = 2;
        else if (!kind && !onLast)
            scan = 2; // (the word that failed is on an earlier line of the command - 458 review round 13, 1: whatever
                      // characters it holds, as bash read it)
        // (458 review round 14, 3: a runtime error - the line of $0 that failed holds the word, SalGitEchoScanBack)
        bk.Runtime = scan >= 2 && !kind && !dashC && !placeholder;
        bk.OnLast = SalGitEchoLineHoldsWord(zero, subject);
        bk.LineNo = lineNo;
        bk.Subject = std::string(subject);
        SalGitHideEchoMarker(s, mStart, mEnd);
        return scan;
    }
    // Git's own messages: the phrases found on the line, the earliest first (each phrase's text holds a "'" or a
    // ':', or is "cannot start proxy ")
    if (s.find_first_of("':") == std::string::npos && s.find("cannot start proxy ") == std::string::npos)
        return 0;
    size_t count = 0;
    const CSalGitEchoPhrase* phrases = SalGitEchoPhrases(count);
    std::pair<size_t, const CSalGitEchoPhrase*> found[32];
    size_t nFound = 0;
    for (size_t i = 0; i < count && nFound < 32; i++)
    {
        size_t q = s.find(phrases[i].Start);
        if (q == std::string::npos)
            continue;
        size_t k = nFound++;
        for (; k > 0 && found[k - 1].first > q; k--) // (sorted by position)
            found[k] = found[k - 1];
        found[k] = {q, &phrases[i]};
    }
    // (458 review round 14, 2: a message goes on over lines only from a line of Git's message - any other line's
    // phrase is a command's text or a program's output: its rest of the line is hidden, never the lines after)
    bool gitLine = s.compare(0, 7, "error: ") == 0 || s.compare(0, 7, "fatal: ") == 0 || s.compare(0, 9, "warning: ") == 0;
    for (size_t fi = 0; fi < nFound; fi++)
    {
        const CSalGitEchoPhrase& ph = *found[fi].second;
        size_t from = found[fi].first + strlen(ph.Start);
        if (ph.How & SALGIT_PH_ALIAS)
        {
            size_t a = s.find("': '", from); // (the alias' name, then its value)
            if (a == std::string::npos)
                continue;
            from = a + 4;
        }
        size_t q = (ph.How & SALGIT_PH_REST) ? s.size() : SalGitEchoPhraseEnd(s, from, ph, false);
        if (q == std::string::npos && (ph.How & SALGIT_PH_LINE))
            continue; // (another message: "unable to start 'show' for object '<id>'")
        if (q == std::string::npos && ((ph.How & SALGIT_PH_ONE) || !(gitLine || ((ph.How & SALGIT_PH_BARE) && found[fi].first == 0))))
            q = s.size();
        if (q != std::string::npos)
        {
            std::string_view cmd = std::string_view(s).substr(from, q - from);
            if (((ph.How & SALGIT_PH_GIT) && SalGitEchoIsBuiltinGit(cmd)) || ((ph.How & SALGIT_PH_HOOK) && SalGitEchoIsHook(cmd)))
                return 0;
            if (q > from)
                s = s.substr(0, from) + "***" + s.substr(q);
            return 1;
        }
        // the command goes on over the next lines
        bool odd = false;
        for (size_t i = from; i < s.size(); i++)
            if (s[i] == '\'')
                odd = !odd;
        s = s.substr(0, from) + (from < s.size() ? "***" : "");
        st.Pending = &ph;
        st.OddQuotes = odd;
        return 1;
    }
    return 0;
}

// 458 review round 14: the hiding of the earlier lines of a command the shell echoed whole, when line 'i' of
// 'text' ('meta' beside it: a std::vector or std::deque of each) is a shell's echo that SalGitRedactEchoLine
// answered with 'scan' >= 2 and 'back'. Shared by a text (SalGitRedactCommandEchoes) and the progress window
// (CSalGitOutputBuffer): only lines of the echo's stream count, a step's start (Kind 2) ends every scan. In order:
// - the pair (458 review round 14, 3 a): bash printed $0 whole twice - the same $0's last line on the stream's
//   previous echo, and the lines between it and this one are, text for text, the lines before it (bash's syntax
//   error and then its quoted line; the same command failing twice): $0 has exactly that many earlier lines - the
//   earlier echo's scan is undone past them (a program's own diagnostic before it is readable again), both hide
//   exactly them;
// - the line that failed (458 review round 14, 3 b): a runtime error names the word bash failed on; when exactly
//   one line - $0's last or one before it, up to bash's line number + SALGIT_ECHO_MAX_LINES lines back - holds it
//   as a command's name or a redirection's file (SalGitEchoLineHoldsWord), that line is line <n> of $0 and the
//   lines before the echo that are the command's are known: exactly they are hidden;
// - else as review round 13: CSalGitEchoBack::Must lines whatever they look like - up to another shell's echo or
//   a line hidden already (458 review round 14, 1: a line a phrase of Git's rewrote is no end there), then up to a
//   line of Git's own, an empty line, SALGIT_ECHO_MAX_LINES lines (no cap when Unbounded); an earlier echo of the
//   same $0 is crossed (hidden when kept as a script's error) and its own lines hidden too.
// Linear: a line is hidden once; another echo or a hidden line ends every scan; an undo restores only the lines
// the previous echo hid, once
template <class T, class M>
void SalGitEchoScanBack(T& text, M& meta, size_t i, int scan, const CSalGitEchoBack& back)
{
    const size_t none = (size_t)-1;
    const signed char kind = meta[i].Kind;
    const size_t seq = meta[i].Seq;
    auto prev = [&](size_t j) -> size_t
    {
        while (j-- > 0)
        {
            if (meta[j].Kind == 2)
                return none; // (the step's start)
            if (meta[j].Kind == kind)
                return j;
        }
        return none;
    };
    auto hide = [&](size_t j, size_t by)
    {
        CSalGitEchoMeta& m = meta[j];
        if (m.Hidden)
            return;
        m.Snap = text[j];
        m.SnapKept = m.Kept;
        m.By = by;
        m.Hidden = true;
        if (m.Marker)
        {
            size_t ms = 0, me = m.Kept ? SalGitShellEchoMarker(text[j], ms) : std::string::npos;
            if (me != std::string::npos)
                SalGitHideEchoMarker(text[j], ms, me);
            m.Kept = false;
        }
        else if (!text[j].empty())
            text[j] = "***";
    };
    // the pair
    if (!back.Zero.empty())
    {
        std::vector<size_t> mid; // (the lines between, the nearest first)
        size_t p = none;
        for (size_t j = prev(i); j != none; j = prev(j))
        {
            if (meta[j].Marker)
            {
                if (meta[j].Zero == back.Zero)
                    p = j;
                break;
            }
            mid.push_back(j);
        }
        if (p != none)
        {
            const size_t ps = meta[p].Seq;
            std::vector<size_t> before;
            size_t j = p;
            bool same = true;
            for (size_t t = 0; t < mid.size() && same; t++)
            {
                j = prev(j);
                same = j != none && !meta[j].Marker && (!meta[j].Hidden || meta[j].By == ps) && meta[j].Raw == meta[mid[t]].Raw;
                before.push_back(j);
            }
            if (same)
            {
                for (size_t r = prev(j); r != none && meta[r].By == ps; r = prev(r))
                {
                    CSalGitEchoMeta& m = meta[r]; // (the earlier echo's scan undone past its lines)
                    text[r] = m.Snap;
                    m.Kept = m.SnapKept;
                    m.Hidden = false;
                    m.By = none;
                    m.Snap.clear();
                }
                for (size_t b : before)
                    hide(b, ps);
                if (meta[p].Kept)
                {
                    size_t ms = 0, me = SalGitShellEchoMarker(text[p], ms);
                    if (me != std::string::npos)
                        SalGitHideEchoMarker(text[p], ms, me);
                    meta[p].Kept = false;
                }
                for (size_t b : mid)
                    hide(b, seq);
                return;
            }
        }
    }
    // the line that failed
    if (back.Runtime && back.LineNo >= 1)
    {
        size_t cands = back.OnLast ? 1 : 0, anchor = 0, dist = 0;
        const size_t limit = back.LineNo - 1 + SALGIT_ECHO_MAX_LINES;
        bool cont = back.OnLast; // (the lines that go on into the line that failed are its command's: bash counts
                                 // the command from its first line - "printf S |<LF>nosuch" fails on line 1)
        for (size_t j = prev(i); j != none && cands < 2 && dist < limit; j = prev(j))
        {
            if (meta[j].Marker || meta[j].Hidden)
                break;
            dist++;
            if (SalGitEchoLineHoldsWord(meta[j].Raw, back.Subject))
            {
                cands++;
                anchor = dist;
                cont = true;
            }
            else if (cont && SalGitEchoContinues(meta[j].Raw) && strchr("\\|&", meta[j].Raw[meta[j].Raw.find_last_not_of(" \t")]) != nullptr)
                anchor = dist; // (not "{" / "(": a group's lines have numbers of their own)
            else
                cont = false;
        }
        if (cands == 1)
        {
            size_t x = back.LineNo - 1 + anchor, n = 0;
            for (size_t j = prev(i); j != none && n < x; j = prev(j))
            {
                if (meta[j].Marker || meta[j].Hidden)
                    break;
                hide(j, seq);
                n++;
            }
            return;
        }
    }
    // as review round 13
    size_t n = 0, free = 0; // (lines of this command hidden; of them after 'Must')
    for (size_t j = prev(i); j != none; j = prev(j))
    {
        CSalGitEchoMeta& m = meta[j];
        if (m.Hidden)
            break;
        if (m.Marker)
        {
            if (back.Zero.empty() || m.Zero != back.Zero)
                break;
            hide(j, seq); // (an earlier echo of the same $0, crossed once: a later scan stops at it)
            n = free = 0;
            continue;
        }
        if (n < back.Must)
            ; // (the command's for sure)
        else if (text[j].empty() || SalGitLineIsGitOwn(text[j]) || (scan == 3 && !SalGitEchoContinues(text[j])) ||
                 (!back.Unbounded && free >= SALGIT_ECHO_MAX_LINES))
            break;
        else
            free++;
        hide(j, seq);
        n++;
    }
}

// 458 review round 11 (S1): a text of Git's output with every echo of a configured command hidden
// (SalGitRedactEchoLine for each line; the earlier lines of a command of several lines that the shell
// printed whole are hidden too: SalGitEchoScanBack - review rounds 12, 13, 14)
inline std::string SalGitRedactCommandEchoes(const std::string& text)
{
    if (text.find_first_of("':") == std::string::npos && text.find("cannot start proxy ") == std::string::npos)
        return text; // (no marker and no phrase can be in it)
    std::vector<std::string> lines, eols;
    std::vector<CSalGitEchoMeta> meta;
    for (size_t p = 0; p < text.size();)
    {
        size_t e = text.find_first_of("\r\n", p);
        lines.push_back(text.substr(p, (e == std::string::npos ? text.size() : e) - p));
        std::string eol;
        if (e != std::string::npos)
            eol = text[e] == '\r' && e + 1 < text.size() && text[e + 1] == '\n' ? "\r\n" : std::string(1, text[e]);
        p = e == std::string::npos ? text.size() : e + eol.size();
        eols.push_back(std::move(eol));
    }
    meta.resize(lines.size());
    CSalGitEchoState st;
    for (size_t i = 0; i < lines.size(); i++)
    {
        CSalGitEchoMeta& m = meta[i];
        m.Raw = lines[i];
        m.Seq = i;
        CSalGitEchoBack back;
        int k = SalGitRedactEchoLine(lines[i], st, &back);
        m.Marker = back.Marker;
        if (back.Marker)
            m.Zero = back.Zero;
        m.Kept = back.Marker && k == 0;
        if (k >= 2)
            SalGitEchoScanBack(lines, meta, i, k, back);
    }
    std::string r;
    r.reserve(text.size());
    for (size_t i = 0; i < lines.size(); i++)
    {
        r += lines[i];
        r += eols[i];
    }
    return r;
}

// replaces every "scheme://user:password@" in a text (a command line, Git's message) by
// "scheme://user:***@"; 455 (S5): the whole user-info of an http(s) address ("https://token@")
// is a secret too - "https://***@"; 457: and the value of a secret line (SalGitRedactSecretLines);
// 458 review round 11 (S1): and every echo of a configured command in Git's output
// (SalGitRedactCommandEchoes)
inline std::string SalGitRedactUrls(const std::string& text);
inline std::string SalGitRedact(const std::string& text)
{
    return SalGitRedactCommandEchoes(SalGitRedactSecretLines(SalGitRedactUrls(text)));
}
inline std::string SalGitRedactUrls(const std::string& text)
{
    std::string r;
    size_t pos = 0;
    for (;;)
    {
        size_t s = text.find("://", pos);
        if (s == std::string::npos)
        {
            r.append(text, pos, std::string::npos);
            break;
        }
        size_t hostStart = s + 3;
        size_t end = hostStart;
        while (end < text.size() && text[end] != '/' && text[end] != ' ' && text[end] != '\t' &&
               text[end] != '\n' && text[end] != '\r' && text[end] != '"' && text[end] != '\'')
            end++;
        std::string auth = text.substr(hostStart, end - hostStart);
        size_t at = auth.rfind('@');
        size_t colon = auth.find(':');
        r.append(text, pos, hostStart - pos);
        // the letters before "://" (case folded; 458 review round 12, SHOULD 3: taken at once - a letter put
        // in front one by one made a long run of letters quadratic)
        size_t b = s;
        while (b > pos)
        {
            char c = text[b - 1];
            if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '+' || c == '-' || c == '.'))
                break;
            b--;
        }
        std::string scheme = text.substr(b, s - b);
        for (char& c : scheme)
            if (c >= 'A' && c <= 'Z')
                c = (char)(c - 'A' + 'a');
        auto endsWith = [&scheme](const char* x)
        {
            size_t n = strlen(x);
            return scheme.size() >= n && scheme.compare(scheme.size() - n, n, x) == 0;
        };
        // (458 review round 2, V2-1: a configuration key holds an address after a '.', which the scheme's
        // letters may contain - "url.https://tok@h/.insteadof", "http.https://tok@h/.sslverify" - it is
        // http(s) as well; its bare token was left in the command log)
        bool http = scheme == "http" || scheme == "https" || endsWith("+http") || endsWith("+https") || endsWith(".http") ||
                    endsWith(".https");
        if (http && at != std::string::npos)
        {
            r.append("***");
            r.append(auth, at, std::string::npos);
        }
        else if (at != std::string::npos && colon < at)
        {
            r.append(auth, 0, colon);
            r.append(":***");
            r.append(auth, at, std::string::npos);
        }
        else
            r.append(auth);
        pos = end;
    }
    return r;
}

// 458 review round 9 (R8-S1): a configuration key whose value is a command or a program line - an alias
// ("!docker login -u bob -p ..."), an ssh / askpass / editor / pager / gpg program, a tool's or a driver's
// command (*.cmd, *.command, *.program, *.textconv, merge.*.driver, filter.*.clean / smudge / process, a
// hook's command), a remote's receive-pack / upload-pack program. Its WHOLE value is hidden in the command
// log by the key's name: the forms of a secret on a command line cannot be listed (each review round found
// new ones). A false positive only shows "***" in the log, it never changes what runs. 'key' as Git prints
// it (the section and the name in any case); an address (url.*.insteadOf, remote.*.url), a path
// (include.path, *.path) and a tool's name (merge.tool) are not commands
inline bool SalGitConfigKeyHoldsCommand(const std::string& key)
{
    std::string k = key;
    for (char& c : k)
        if (c >= 'A' && c <= 'Z')
            c = (char)(c - 'A' + 'a');
    size_t first = k.find('.');
    size_t dot = k.rfind('.');
    if (first == std::string::npos)
        return false;
    std::string section = k.substr(0, first);
    std::string last = k.substr(dot + 1);
    auto ends = [&last](const char* s)
    {
        size_t n = strlen(s);
        return last.size() >= n && last.compare(last.size() - n, n, s) == 0;
    };
    // alias.*, pager.<command> (core.pager below)
    if (section == "alias" || section == "pager")
        return true;
    if (k == "core.pager" || k == "diff.external" || k == "core.gitproxy" || k == "core.fsmonitor")
        return true;
    // core.editor, sequence.editor, core.askPass, diff.<driver>.textconv, merge.<driver>.driver,
    // credential.helper, lfs.customtransfer.<name>.args, remote.<name>.receivepack / uploadpack / vcs,
    // interactive.diffFilter
    if (last == "editor" || last == "askpass" || last == "textconv" || last == "driver" || last == "helper" || last == "args" ||
        last == "receivepack" || last == "uploadpack" || last == "vcs" || last == "difffilter")
        return true;
    // core.sshCommand, difftool / mergetool / browser / guitool / trailer .<name>.cmd, diff.<driver>.command,
    // hook.<name>.command, sendemail.toCmd / ccCmd / headerCmd / sendmailCmd, gpg.ssh.defaultKeyCommand,
    // core.alternateRefsCommand, gpg.program, gpg.<format>.program, uploadpack.packObjectsHook
    if (ends("cmd") || ends("command") || ends("program") || ends("hook"))
        return true;
    // filter.<driver>.clean / smudge / process, lfs.extension.<name>.clean / smudge
    if ((section == "filter" || section == "lfs") && (last == "clean" || last == "smudge" || last == "process"))
        return true;
    // (review round 10: the rest of the keys whose value Git runs, from Git 2.51's key list and documentation -
    // the list is in the 458 fix-log, Round 10) imap.tunnel, instaweb.httpd, git-svn's svn.authorsProg /
    // svn-remote.<name>.authorsProg
    if (last == "tunnel" || last == "httpd" || ends("prog"))
        return true;
    // submodule.<name>.update ("!<command>" runs the command; checkout / rebase / merge / none hidden too)
    if (section == "submodule" && last == "update")
        return true;
    // sendemail[.<identity>].smtpServer (a sendmail program when it is a path) and .smtpServerOption (its
    // options) - decided hidden: a false positive only shows "***"
    if (section == "sendemail" && (last == "smtpserver" || last == "smtpserveroption"))
        return true;
    // a tool's program: browser / difftool / mergetool / man .<tool>.path, lfs.customtransfer.<name>.path
    // (include.path, includeIf.<condition>.path, core.hooksPath stay readable: Git reads a file / a folder)
    if (last == "path" && first != dot &&
        (section == "browser" || section == "difftool" || section == "mergetool" || section == "man" ||
         k.compare(0, 19, "lfs.customtransfer.") == 0))
        return true;
    return false;
}

// 458 review round 1 (N6): a configuration key whose value may hold a secret - any credential.* key (an
// inline helper "!f() { echo password=...; }; f", a user name), an http[.<url>].extraHeader (an
// "Authorization: Bearer ..." header), and a key whose last part names a password, a token or a secret
// (sendemail.smtpPass, ...); review round 2 (V2-1): or an API key, a private key or a personal access token
// ("pat" as the whole last part: foo.apiKey, azure.pat). 'key' as Git prints it (the section and the name in
// any case)
inline bool SalGitConfigKeyMayHoldSecret(const std::string& key)
{
    std::string k = key;
    for (char& c : k)
        if (c >= 'A' && c <= 'Z')
            c = (char)(c - 'A' + 'a');
    if (k.compare(0, 11, "credential.") == 0)
        return true;
    size_t dot = k.rfind('.');
    std::string last = dot == std::string::npos ? k : k.substr(dot + 1);
    if (k.compare(0, 5, "http.") == 0 && last == "extraheader")
        return true;
    // (review round 9, R8-S1: the whole value of a key that holds a command)
    if (SalGitConfigKeyHoldsCommand(key))
        return true;
    // (review round 4, V3-2: and "pwd" - foo.pwd -, an auth key - deepl.authKey)
    // (review round 10, N1: the last part without '-' and '_' - "api-key", "client_secret" -, and a last part
    // that is or ends in "key" (openai.key, foo.accessKey - user.signingKey and http.sslKey, a key's id and a
    // key file's path, are hidden too: a false positive only shows "***"), "auth" (foo.auth, foo.basicAuth,
    // sendemail.smtpAuth), "cookie" / "cookies", "session"; or holds "credential" (foo.credentials),
    // "authorization", "bearer", "sessionid")
    std::string n;
    for (char c : last)
        if (c != '-' && c != '_')
            n += c;
    auto has = [&n](const char* s)
    { return n.find(s) != std::string::npos; };
    auto ends = [&n](const char* s)
    {
        size_t len = strlen(s);
        return n.size() >= len && n.compare(n.size() - len, len, s) == 0;
    };
    return has("pass") || has("token") || has("secret") || has("apikey") || has("privatekey") || n == "pat" || has("pwd") ||
           has("authkey") || has("credential") || has("authorization") || has("bearer") || has("sessionid") || ends("key") ||
           ends("auth") || ends("cookie") || ends("cookies") || ends("session");
}

// 458 review round 4 (V3-2): a value that holds a secret whatever its key - an HTTP header with a token
// ("Authorization: ...", "PRIVATE-TOKEN: ..." - an alias that runs curl, a header of another tool) and an
// sshpass command ("sshpass -p <password> ssh" in core.sshCommand or an alias); any case. Read in place.
// Review round 5 (V4-1): also a "password=" / "pass=" / "passwd=" / "token=" anywhere (an alias's inline
// credential helper: "... echo password=...; ..."), "--password", plink's "-pw <password>" and curl's /
// wget's "-u <user>:<password>" / "--user <user>:<password>" (attached, after a space or '='); hiding a value
// that only looks like one costs a "***" in the log.
// Review round 8: also the headers "X-Api-Key:" / "Api-Key:" / "ApiKey:", "Cookie:", any "...-Token:"
// ("X-Auth-Token:", "Private-Token:") and a "Bearer " anywhere; npm's "_authToken" / "_auth"; an option word
// whose name holds a token, a secret, a password, a passphrase, an API key or a bearer ("--token X",
// "--access-token X", "--api-key=X", "--oauth2-bearer X") followed by a value; curl's "--proxy-user" / "-U
// <user>:<password>"; and a "-p" with a value glued to it (mysql's "-p<password>"): "-p" alone, "-p 22" and
// "-P3306" stay readable, "ssh -p2222" is hidden too - a false positive only hides a value in the log, it
// never changes what runs
inline bool SalGitConfigValueMayHoldSecret(std::string_view value)
{
    auto lower = [](char c)
    { return c >= 'A' && c <= 'Z' ? (char)(c - 'A' + 'a') : c; };
    auto at = [&](size_t i, const char* m) -> bool
    {
        size_t n = strlen(m);
        if (i + n > value.size())
            return false;
        for (size_t j = 0; j < n; j++)
            if (lower(value[i + j]) != m[j])
                return false;
        return true;
    };
    auto space = [](char c)
    { return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\'' || c == '"'; };
    static const char* marks[] = {"authorization:", "private-token:", "sshpass", "password=", "pass=", "passwd=", "token=", "--password",
                                  // (review round 8)
                                  "api-key:", "apikey:", "api_key:", "cookie:", "token:", "bearer ", "bearer\t", "_authtoken"};
    // (review round 8: the parts of an option's name that make its value a secret)
    static const char* secretWords[] = {"token", "secret", "passw", "passphrase", "apikey", "api-key", "api_key", "bearer", "authkey", "auth-key"};
    auto word = [](char c)
    { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_'; };
    for (size_t i = 0; i < value.size(); i++)
    {
        for (const char* m : marks)
            if (at(i, m))
                return true;
        // (review round 8: npm's "_auth" as a whole name - not "$GIT_AUTHOR_NAME")
        if (at(i, "_auth") && (i + 5 == value.size() || !word(value[i + 5])))
            return true;
        if (i > 0 && !space(value[i - 1]))
            continue; // (the options below are whole words)
        if (at(i, "-pw") && (i + 3 == value.size() || space(value[i + 3])))
            return true;
        // (review round 8: "-p<password>" - a lower-case "-p" with a value glued to it; "-P" is a port's)
        if (i + 2 < value.size() && value[i] == '-' && value[i + 1] == 'p' && !space(value[i + 2]) && value[i + 2] != '=')
            return true;
        // (review round 8: an option word whose name names a secret, followed by a value - attached by '=' or
        // after spaces)
        if (value[i] == '-')
        {
            size_t w = i;
            while (w < value.size() && !space(value[w]) && value[w] != '=')
                w++;
            std::string name;
            for (size_t j = i; j < w; j++)
                name += lower(value[j]);
            bool secretName = name == "--pass";
            for (const char* s : secretWords)
                secretName = secretName || name.find(s) != std::string::npos;
            if (secretName && w < value.size())
            {
                size_t v = w + 1;
                while (v < value.size() && space(value[v]))
                    v++;
                if (v < value.size() && !space(value[v]))
                    return true;
            }
        }
        size_t o = at(i, "--proxy-user") ? i + 12 : at(i, "--user") ? i + 6
                                                : at(i, "-u")       ? i + 2
                                                                    : std::string_view::npos;
        if (o == std::string_view::npos)
            continue;
        if (o < value.size() && (value[o] == '=' || space(value[o])))
            while (o < value.size() && (value[o] == '=' || space(value[o])))
                o++;
        else if (o - i > 2)
            continue; // ("--username", "--users", "--proxy-users": another option)
        size_t e = o;
        while (e < value.size() && !space(value[e]))
            e++;
        size_t colon = value.find(':', o);
        if (colon != std::string_view::npos && colon > o && colon + 1 < e)
            return true; // (a "user:password" argument)
    }
    return false;
}

// 458 review round 4 (V3-2): the value of a configuration key as the command log keeps it - "***" for a key
// that may hold a secret (SalGitConfigKeyMayHoldSecret) or a value that does (SalGitConfigValueMayHoldSecret);
// a proxy's address (a key whose last part is "proxy": http.proxy, http.<url>.proxy, remote.<name>.proxy)
// written without a scheme - "user:password@host:port", which SalGitRedactUrls never sees - loses its
// user-info ("***@host:port": the proxy's host stays visible); any other value as it is
inline std::string SalGitRedactConfigValue(const std::string& key, std::string_view value)
{
    if (value.empty())
        return std::string();
    if (SalGitConfigKeyMayHoldSecret(key) || SalGitConfigValueMayHoldSecret(value))
        return "***";
    size_t dot = key.rfind('.');
    std::string last = dot == std::string::npos ? key : key.substr(dot + 1);
    for (char& c : last)
        if (c >= 'A' && c <= 'Z')
            c = (char)(c - 'A' + 'a');
    if (last == "proxy" && value.find("://") == std::string_view::npos)
    {
        // (review round 5, V4-1: a password may hold a '/' - "alice:pa/ss@proxy": a ':' before the first '/')
        size_t at = value.rfind('@');
        size_t slash = value.find('/');
        size_t colon = value.find(':');
        if (at != std::string_view::npos && (slash == std::string_view::npos || slash > at || colon < slash))
            return "***" + std::string(value.substr(at));
    }
    return std::string(value);
}

// 458 review round 1 (N6): the output of "git config --list / --get-regexp" as the command log keeps it -
// the value of every key SalGitConfigKeyMayHoldSecret names becomes "***". 'z': the output of -z
// ("key\nvalue" entries ended by NUL; a --show-scope / --show-origin entry before them has no line
// break and stays); else one entry per line, "key=value" (--list) or "key value" (--get-regexp). The
// 455 pull read "config -z --list" and logged an inline helper's password (only URLs and the
// credential protocol's own lines were redacted). Review round 10: 'sep' - the line form's separator when
// the caller knows it: '=' (--list, config list), ' ' (--get-regexp, a --get-urlmatch / config get --url of a
// section, config get --show-names); 0 - not known (the first '=' or ' ')
inline std::string SalGitRedactConfigOutput(const std::string& out, bool z, char sep = 0)
{
    std::string r;
    r.reserve(out.size());
    char end = z ? '\0' : '\n';
    // (review round 9, R8-S1: in the line form a value with a line break goes on over the next lines - a
    // line that does not start with a key as Git prints it ("section[.subsection].name", the name a letter
    // then letters, digits and '-') after a hidden value is part of it and hidden whole)
    auto looksLikeKey = [](std::string_view key)
    {
        size_t tab = key.rfind('\t'); // (--show-scope / --show-origin: "<scope>\t<origin>\t<key>=<value>")
        if (tab != std::string_view::npos)
            key = key.substr(tab + 1);
        size_t first = key.find('.'), last = key.rfind('.');
        if (first == std::string_view::npos || first == 0 || last + 1 >= key.size())
            return false;
        auto letter = [](char c)
        { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); };
        auto digitOrDash = [](char c)
        { return (c >= '0' && c <= '9') || c == '-'; };
        for (size_t i = 0; i < first; i++)
            if (!letter(key[i]) && !digitOrDash(key[i]))
                return false;
        if (!letter(key[last + 1]))
            return false;
        for (size_t i = last + 2; i < key.size(); i++)
            if (!letter(key[i]) && !digitOrDash(key[i]))
                return false;
        return true;
    };
    // (review round 10, N2: a hidden value goes on while its text is open as a shell reads it - an unclosed
    // '{' or '(', an unclosed quote, a '\' at the end of a line: "!f() {\nfoo.bar -u bob -p S\n}; f" - and
    // after it closes, the next entry must start with a key followed by the separator - '=' when the caller
    // does not know it. The safe side: a hidden value that is not shell text and holds an odd quote ("pa'ss")
    // hides the rest of the listing. Limit: the line form cannot tell the next line of a closed value from an
    // entry when that line looks like one ("alias.x=!echo a\nfoo.bar=b") - Git's documentation recommends -z,
    // and the Git Client lists only with -z)
    int depth = 0;
    bool single = false, dbl = false, backslash = false;
    auto feed = [&](std::string_view text, bool newLine)
    {
        if (newLine)
            backslash = false; // (a '\' before the line break went on to this line)
        bool wordStart = true;
        for (size_t i = 0; i < text.size(); i++)
        {
            char c = text[i];
            if (c == '\r' && i + 1 == text.size())
                break;
            if (backslash)
            {
                backslash = false;
                wordStart = false;
                continue;
            }
            if (single)
                single = c != '\'';
            else if (dbl)
            {
                if (c == '\\')
                    backslash = true;
                else if (c == '"')
                    dbl = false;
            }
            else if (c == '\\')
                backslash = true;
            else if (c == '\'')
                single = true;
            else if (c == '"')
                dbl = true;
            else if (c == '{' || c == '(')
                depth++;
            else if ((c == '}' || c == ')') && depth > 0)
                depth--;
            else if (c == '#' && wordStart)
                break; // (a comment to the end of the line)
            wordStart = c == ' ' || c == '\t' || c == ';' || c == '|' || c == '&';
        }
    };
    auto open = [&]()
    { return depth > 0 || single || dbl || backslash; };
    auto isSep = [sep](char c)
    { return sep == 0 ? c == '=' || c == ' ' : c == sep; };
    bool hidden = false; // (the line form: the last entry's value was hidden)
    size_t p = 0;
    while (p < out.size())
    {
        size_t e = out.find(end, p);
        size_t stop = e == std::string::npos ? out.size() : e;
        // the key ends at the line break (-z), else at the first separator ('=' or ' ' when not known)
        size_t k = z ? out.find('\n', p) : sep == '=' ? out.find('=', p)
                                       : sep == ' '   ? out.find(' ', p)
                                                      : out.find_first_of("= ", p);
        bool entry = k != std::string::npos && k < stop;
        // (review round 10: after a hidden value the next entry's key is followed by the known separator, or by
        // '=' when it is not known)
        bool nextEntry = entry && !open() && (sep != 0 || out[k] == '=') &&
                         looksLikeKey(std::string_view(out).substr(p, k - p));
        if (!z && hidden && !nextEntry)
        {
            // (a line of the hidden value)
            size_t lineEnd = stop > p && out[stop - 1] == '\r' ? stop - 1 : stop;
            if (lineEnd > p)
                r.append("***");
            r.append(out, lineEnd, stop - lineEnd);
            feed(std::string_view(out).substr(p, stop - p), true);
        }
        else if (entry)
        {
            size_t valueEnd = stop;
            if (!z && valueEnd > k + 1 && out[valueEnd - 1] == '\r')
                valueEnd--; // (the CR of a CRLF line stays)
            // (review round 9: the line form of --show-scope / --show-origin puts "<scope>\t<origin>\t" before
            // the key)
            size_t keyStart = p;
            if (!z)
            {
                size_t tab = out.rfind('\t', k);
                if (tab != std::string::npos && tab >= p)
                    keyStart = tab + 1;
            }
            // (review round 4, V3-2: the value by SalGitRedactConfigValue - a secret value under any key, a
            // proxy's user-info)
            std::string_view value = std::string_view(out).substr(k + 1, valueEnd - k - 1);
            std::string kept = SalGitRedactConfigValue(out.substr(keyStart, k - keyStart), value);
            if (!z && kept == value)
            {
                // (review round 10: a subsection may hold the separator - "diff.my drv.textconv cmd" in the
                // "key value" form, "filter.a=b.process=cmd" in "key=value", either when it is not known: a
                // later separator ends the key when the text before it is a key that holds a command or a
                // secret. The name before such a separator is letters, digits and '-' after a '.', so only
                // those separators are tried, within the first 4096 bytes of the line)
                auto nameBefore = [&](size_t q)
                {
                    size_t b = q;
                    while (b > keyStart && ((out[b - 1] >= 'a' && out[b - 1] <= 'z') || (out[b - 1] >= 'A' && out[b - 1] <= 'Z') ||
                                            (out[b - 1] >= '0' && out[b - 1] <= '9') || out[b - 1] == '-'))
                        b--;
                    return b < q && b > keyStart && out[b - 1] == '.';
                };
                for (size_t q = k + 1; q < valueEnd && q - keyStart <= 4096; q++)
                    if (isSep(out[q]) && nameBefore(q) && looksLikeKey(std::string_view(out).substr(keyStart, q - keyStart)) &&
                        SalGitConfigKeyMayHoldSecret(out.substr(keyStart, q - keyStart)))
                    {
                        k = q;
                        value = std::string_view(out).substr(k + 1, valueEnd - k - 1);
                        kept = value.empty() ? std::string() : "***";
                        break;
                    }
            }
            r.append(out, p, k + 1 - p);
            hidden = kept != value;
            if (hidden)
            {
                depth = 0, single = dbl = backslash = false;
                feed(value, false);
            }
            r.append(kept);
            r.append(out, valueEnd, stop - valueEnd);
        }
        else
        {
            r.append(out, p, stop - p);
            hidden = false;
        }
        if (e == std::string::npos)
            break;
        r += end;
        p = e + 1;
    }
    return r;
}

// 458 review round 10: the index of the command in a Git command line - after Git's own options (git.c
// handle_options; those that take the next argument skipped with it). 'args' without "git" itself
inline size_t SalGitCommandIndex(const std::vector<std::string>& args)
{
    size_t i = 0;
    while (i < args.size() && !args[i].empty() && args[i][0] == '-')
    {
        const std::string& a = args[i];
        if (a == "-c" || a == "-C" || a == "--git-dir" || a == "--work-tree" || a == "--namespace" || a == "--config-env" ||
            a == "--super-prefix")
            i += 2;
        else
            i++;
    }
    return i;
}

// 458 review round 10 (N3): an option of a Git command whose value is a command or a program Git runs - the
// values SalGitConfigKeyHoldsCommand hides under a key, given on the command line: clone / fetch / pull /
// ls-remote --upload-pack (clone's -u), push / send-pack --receive-pack / --exec, archive --exec, rebase
// -x / --exec, difftool -x / --extcmd, filter-branch --<name>-filter. 'cmd' the command, 'opt' the option as
// written without a value ("-x", "--exec")
inline bool SalGitOptionTakesCommand(const std::string& cmd, const std::string& opt)
{
    if (opt == "--upload-pack")
        return cmd == "clone" || cmd == "fetch" || cmd == "pull" || cmd == "ls-remote" || cmd == "fetch-pack";
    if (opt == "-u")
        return cmd == "clone";
    if (opt == "--receive-pack")
        return cmd == "push" || cmd == "send-pack";
    if (opt == "--exec")
        return cmd == "push" || cmd == "send-pack" || cmd == "archive" || cmd == "rebase";
    if (opt == "-x")
        return cmd == "rebase" || cmd == "difftool";
    if (opt == "--extcmd")
        return cmd == "difftool";
    return cmd == "filter-branch" && opt.size() > 9 && opt.compare(0, 2, "--") == 0 &&
           opt.compare(opt.size() - 7, 7, "-filter") == 0;
}

// 458 review round 9 (R8-S1): the arguments of a Git command line as the command log (and a progress step)
// shows them - the value of each "-c <key>=<value>" before the command and the values after the key of a
// "git config [<options>] [<subcommand>] <key> <value>..." by SalGitRedactConfigValue (a key that holds a
// command or a secret, a secret value: "-c core.sshCommand=***", "config alias.x ***"); every other argument
// as it is. 'args' without "git" itself, UTF-8. Review round 10 (N3): also a "-c<key>=<value>" glued (Git
// refuses it; the log still shows what was run), clone's "-c" / "--config <key>=<value>" / "--config=<key>=
// <value>" (the new repository's configuration), the value of an option that takes a command
// (SalGitOptionTakesCommand: "rebase -x ***", "clone --upload-pack=***") and the command of "submodule
// foreach" / "bisect run" ("***" for each of its words). "--config-env <key>=<variable>" names a variable,
// not its value, and stays. Review round 11: a short option in a cluster ("clone -qc <key>=<value>", "rebase
// -ix <command>"), and config's "--default" / "--value" (a value or a value pattern of the key - by
// SalGitRedactConfigValue under the key) and "--comment" (free text: always hidden), separate or after '='
inline std::vector<std::string> SalGitRedactConfigArgs(std::vector<std::string> args)
{
    auto redactPair = [](std::string& kv)
    {
        size_t eq = kv.find('=');
        if (eq != std::string::npos && eq > 0)
            kv = kv.substr(0, eq + 1) + SalGitRedactConfigValue(kv.substr(0, eq), std::string_view(kv).substr(eq + 1));
    };
    auto hide = [](std::string& a)
    {
        if (!a.empty())
            a = "***";
    };
    size_t i = 0;
    // Git's options before the command (git.c handle_options): those that take the next argument
    while (i < args.size() && !args[i].empty() && args[i][0] == '-')
    {
        std::string& a = args[i];
        if (a == "-c")
        {
            if (i + 1 < args.size())
                redactPair(args[i + 1]);
            i += 2;
        }
        else if (a.size() > 2 && a[1] == 'c')
        {
            std::string kv = a.substr(2); // ("-c<key>=<value>")
            redactPair(kv);
            a = "-c" + kv;
            i++;
        }
        else if (a == "-C" || a == "--git-dir" || a == "--work-tree" || a == "--namespace" || a == "--config-env" ||
                 a == "--super-prefix")
            i += 2;
        else
            i++;
    }
    if (i >= args.size())
        return args;
    const std::string cmd = args[i];
    if (cmd != "config")
    {
        bool runs = false; // (the rest is the command of "submodule foreach" / "bisect run")
        for (size_t j = i + 1; j < args.size(); j++)
        {
            std::string& a = args[j];
            if (runs)
            {
                hide(a);
                continue;
            }
            if (a == "--")
                break;
            if ((cmd == "submodule" && a == "foreach") || (cmd == "bisect" && a == "run"))
            {
                // (submodule foreach's own options before its command: --recursive, -q / --quiet)
                while (cmd == "submodule" && j + 1 < args.size() &&
                       (args[j + 1] == "--recursive" || args[j + 1] == "-q" || args[j + 1] == "--quiet"))
                    j++;
                runs = true;
                continue;
            }
            if (a.size() < 2 || a[0] != '-')
                continue;
            // review round 11 (4): a short option of clone / rebase / difftool, alone or in a cluster - Git's
            // parse-options reads the letters in turn; the first one that takes a value takes the rest of the
            // word ("-qcalias.x=...", "-x<command>") or, when nothing follows it, the next argument ("-qc
            // <key>=<value>", "-ix <command>")
            if (a[1] != '-' && (cmd == "clone" || cmd == "rebase" || cmd == "difftool"))
            {
                const char* takes = cmd == "clone" ? "jobuc" : cmd == "rebase" ? "CsXx"
                                                                               : "tx";
                const char* glued = cmd == "rebase" ? "Sr" : ""; // (an optional value: only in the same word)
                for (size_t k = 1; k < a.size(); k++)
                {
                    if (strchr(glued, a[k]) != nullptr)
                        break;
                    if (strchr(takes, a[k]) == nullptr)
                        continue;
                    bool config = cmd == "clone" && a[k] == 'c';
                    bool command = SalGitOptionTakesCommand(cmd, std::string("-") + a[k]);
                    if (k + 1 < a.size())
                    {
                        std::string v = a.substr(k + 1);
                        if (config)
                            redactPair(v);
                        else if (command)
                            v = "***";
                        a = a.substr(0, k + 1) + v;
                    }
                    else if (j + 1 < args.size())
                    {
                        if (config)
                            redactPair(args[j + 1]);
                        else if (command)
                            hide(args[j + 1]);
                        j++;
                    }
                    break;
                }
                continue;
            }
            if (cmd == "clone" && (a == "-c" || a == "--config"))
            {
                if (j + 1 < args.size())
                    redactPair(args[j + 1]);
                j++;
            }
            else if (cmd == "clone" && a.compare(0, 9, "--config=") == 0)
            {
                std::string kv = a.substr(9);
                redactPair(kv);
                a = "--config=" + kv;
            }
            else if (SalGitOptionTakesCommand(cmd, a))
            {
                if (j + 1 < args.size())
                    hide(args[j + 1]);
                j++;
            }
            else if (a.compare(0, 2, "--") == 0 && a.find('=') != std::string::npos)
            {
                size_t eq = a.find('=');
                if (SalGitOptionTakesCommand(cmd, a.substr(0, eq)) && eq + 1 < a.size())
                    a = a.substr(0, eq + 1) + "***";
            }
        }
        return args;
    }
    std::string key;
    bool options = true, first = true;
    // review round 11 (N1): the values of --default / --value (redacted under the key, once it is known) and
    // --comment (hidden): the argument's index and where its value starts in it
    struct Later
    {
        size_t Index, From;
        bool Comment;
    };
    std::vector<Later> later;
    for (size_t j = i + 1; j < args.size(); j++)
    {
        const std::string& a = args[j];
        if (options && (a == "--end-of-options" || a == "--"))
        {
            options = false;
            continue;
        }
        if (options && !a.empty() && a[0] == '-')
        {
            bool comment = a == "--comment" || a.compare(0, 10, "--comment=") == 0;
            if (a == "--default" || a == "--value" || a == "--comment")
            {
                if (j + 1 < args.size())
                    later.push_back({j + 1, 0, comment});
                j++;
            }
            else if (a.compare(0, 10, "--default=") == 0 || a.compare(0, 8, "--value=") == 0 || comment)
                later.push_back({j, a.find('=') + 1, comment});
            else if (a == "--file" || a == "-f" || a == "--blob" || a == "--type" || a == "-t" || a == "--url")
                j++; // (the option's value is no key)
            continue;
        }
        // (Git 2.46's subcommands: "config set <key> <value>", "config get <key>")
        if (first && (a == "set" || a == "get" || a == "unset" || a == "list" || a == "edit" || a == "rename-section" ||
                      a == "remove-section"))
        {
            first = false;
            continue;
        }
        first = false;
        if (key.empty())
            key = a;
        else
            args[j] = SalGitRedactConfigValue(key, args[j]);
    }
    for (const Later& l : later)
    {
        std::string& a = args[l.Index];
        std::string_view v = std::string_view(a).substr(l.From);
        if (!v.empty())
            a = a.substr(0, l.From) + (l.Comment || key.empty() ? std::string("***") : SalGitRedactConfigValue(key, v));
    }
    return args;
}

// 458 review round 10 (N4): what a "git config" command prints - the classic options (--list, --get,
// --get-all, --get-regexp, --get-urlmatch) and Git 2.46's subcommands (config list, config get [--all]
// [--regexp] [--url=<url>] [--show-names]); --name-only, -z, --show-origin / --show-scope (a prefix the
// listing's redaction finds)
struct SalGitConfigRead
{
    bool Config = false;      // a "git config" command
    bool Z = false;           // -z / --null
    char Listing = 0;         // the output names its keys: '=' "key=value" (--list, config list), ' ' "key value"
                              // (--get-regexp, --get-urlmatch / config get --url=<url> of a section, config get
                              // --show-names); 0: values only
    bool NamesOnly = false;   // --name-only: keys without values
    bool UnknownKeys = false; // values of the keys a pattern matched (config get --regexp without --show-names)
    std::string Key;          // the first key (or pattern) named on the command line
    bool SecretKey = false;   // a name on the command line may hold a command or a secret
};

// 'args' without "git" itself, UTF-8
inline SalGitConfigRead SalGitClassifyConfigArgs(const std::vector<std::string>& args)
{
    SalGitConfigRead c;
    size_t i = SalGitCommandIndex(args);
    if (i >= args.size() || args[i] != "config")
        return c;
    c.Config = true;
    bool options = true, first = true, get = false, regexp = false, showNames = false, url = false, urlmatch = false;
    for (size_t j = i + 1; j < args.size(); j++)
    {
        const std::string& a = args[j];
        if (options && (a == "--end-of-options" || a == "--"))
        {
            options = false;
            continue;
        }
        if (options && a.size() > 1 && a[0] == '-')
        {
            if (a == "-z" || a == "--null")
                c.Z = true;
            else if (a == "--list" || a == "-l")
                c.Listing = '=';
            else if (a == "--get-regexp")
                c.Listing = ' ';
            else if (a == "--get-urlmatch")
                urlmatch = true;
            else if (a == "--name-only")
                c.NamesOnly = true;
            else if (a == "--show-names")
                showNames = true;
            else if (a == "--regexp")
                regexp = true;
            else if (a.compare(0, 6, "--url=") == 0)
                url = true;
            else if (a == "--url")
                url = true, j++;
            else if (a == "--file" || a == "-f" || a == "--blob" || a == "--type" || a == "-t" || a == "--default" ||
                     a == "--comment" || a == "--value")
                j++; // (the option's value is no key)
            continue;
        }
        if (first && (a == "list" || a == "get" || a == "set" || a == "unset" || a == "edit" || a == "rename-section" ||
                      a == "remove-section"))
        {
            first = false;
            if (a == "list")
                c.Listing = '=';
            get = a == "get";
            continue;
        }
        first = false;
        if (c.Key.empty())
            c.Key = a;
        if (SalGitConfigKeyMayHoldSecret(a))
            c.SecretKey = true;
    }
    // a URL match prints "key value" for a section, the values of a key (builtin/config.c get_urlmatch)
    bool section = c.Key.find('.') == std::string::npos;
    if (urlmatch || (get && url))
    {
        if (section)
            c.Listing = ' ';
    }
    else if (get && regexp)
    {
        if (showNames)
            c.Listing = ' ';
        else
            c.UnknownKeys = true;
    }
    else if (get && showNames)
        c.Listing = ' ';
    return c;
}

// 458 review round 1 (N6): what the command log keeps of a "git config" read - a listing (--list,
// --get-regexp, --get-urlmatch of a section, config list, config get --show-names) with the value of every
// key that may hold a secret replaced (SalGitRedactConfigOutput: an inline helper's password, an
// Authorization header), nothing of a --get / --get-all of such a key, each value of another key by
// SalGitRedactConfigValue (a secret value, a proxy's user-info). Review round 10 (N4): the classification
// by SalGitClassifyConfigArgs - Git 2.46's "config list" was read as a --get of a key named "list"; the
// values of "config get --regexp" (no key to judge them by) are hidden each. 'args' without "git" itself
inline std::string SalGitConfigLogOutput(const std::vector<std::string>& args, const std::string& out)
{
    SalGitConfigRead c = SalGitClassifyConfigArgs(args);
    if (!c.Config || out.empty() || c.NamesOnly)
        return out;
    if (c.Listing != 0)
        return SalGitRedactConfigOutput(out, c.Z, c.Listing);
    if (c.SecretKey)
        return "***";
    // review round 4 (V3-2): each value of a --get / --get-all as a listing's (a secret value under any key,
    // a proxy's user-info)
    std::string r;
    size_t p = 0;
    while (p < out.size())
    {
        size_t e = out.find_first_of(std::string("\n\0", 2), p);
        size_t stop = e == std::string::npos ? out.size() : e;
        std::string_view v = std::string_view(out).substr(p, stop - p);
        r += c.UnknownKeys ? (v.empty() ? std::string() : std::string("***")) : SalGitRedactConfigValue(c.Key, v);
        if (e == std::string::npos)
            break;
        r += out[e];
        p = e + 1;
    }
    return r;
}

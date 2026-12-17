// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later
//
// salgitprogress.h - feature 451: pure rules of the Git Client's progress window (header only,
// saltests in src/saltests/git451_tests.inc):
//   - SalGitProgressClassify: which stderr piece of Git is progress (phase, percent, counts,
//     amount, rate) and which is output - a hint, a warning or an error never becomes the phase;
//   - CSalGitOutputBuffer: the last lines of a run's output ('\r' pieces replace the line,
//     credentials redacted, "a message worth reading was seen");
//   - SalGitFormatElapsed: m:ss / h:mm:ss;
//   - the timing decisions of the window and the strip (no clock inside: the caller passes ticks);
//   - SalGitPullPlan: whether a pull runs as two steps (fetch + merge / rebase) or as one pull.

#pragma once

#include <string>
#include <vector>
#include <deque>
#include <cstring>
#include <cstdlib>
#include <cstdint>

#include "salgitparse.h" // SalGitStartsWith, SalGitRedact

//*****************************************************************************
//
// progress lines
//

enum CSalGitPhase
{
    sgphNone,     // not progress
    sgphUnknown,  // progress of a phase this table does not name (shown as Git printed it)
    sgphEnumerating,
    sgphCounting,
    sgphCompressing,
    sgphWriting,   // push: the objects go up
    sgphReceiving, // fetch / clone: the objects come down
    sgphResolving,
    sgphUnpacking,
    sgphChecking, // checking connectivity / objects
    sgphUpdating, // updating files (checkout)
    sgphFiltering,
    sgphLfsUpload,
    sgphLfsDownload,
    sgphRefreshing, // refresh index
    sgphRebasing,   // "Rebasing (3/12)"
    sgphLfsCheckout, // 510: Git LFS's "Checking out LFS objects" (appended: no other phase's value moves)
    sgphCount
};

struct CSalGitProgressLine
{
    bool IsProgress = false;
    bool Server = false; // "remote: ..."
    CSalGitPhase Phase = sgphNone;
    std::string Name;    // the phase as Git printed it ("Receiving objects")
    int Percent = -1;    // 0..100 or -1
    long long Done = -1; // the count done, -1 = none
    long long Total = -1;
    std::string Amount; // "1.20 MiB"
    std::string Rate;   // "2.00 MiB/s"
    bool Finished = false; // ", done." / "completed with ..."
};

inline CSalGitPhase SalGitPhaseOf(const std::string& name)
{
    static const struct
    {
        const char* Name;
        CSalGitPhase Phase;
    } table[] = {
        {"Enumerating objects", sgphEnumerating},
        {"Counting objects", sgphCounting},
        {"Compressing objects", sgphCompressing},
        {"Writing objects", sgphWriting},
        {"Receiving objects", sgphReceiving},
        {"Resolving deltas", sgphResolving},
        {"Unpacking objects", sgphUnpacking},
        {"Checking connectivity", sgphChecking},
        {"Checking objects", sgphChecking},
        {"Updating files", sgphUpdating},
        {"Filtering content", sgphFiltering},
        {"Uploading LFS objects", sgphLfsUpload},
        {"Downloading LFS objects", sgphLfsDownload},
        {"Checking out LFS objects", sgphLfsCheckout}, // 510
        {"Refresh index", sgphRefreshing},
        {"Refreshing index", sgphRefreshing},
        {"Rebasing", sgphRebasing},
    };
    for (auto& t : table)
        if (name == t.Name)
            return t.Phase;
    return sgphUnknown;
}

// a run of decimal digits at s[i] (thousands separators of Git never occur: it prints plain digits)
inline bool SalGitReadNumber(const std::string& s, size_t& i, long long* v)
{
    size_t j = i;
    long long n = 0;
    while (j < s.size() && s[j] >= '0' && s[j] <= '9')
    {
        if (n < 100000000000000LL)
            n = n * 10 + (s[j] - '0');
        j++;
    }
    if (j == i)
        return false;
    *v = n;
    i = j;
    return true;
}

inline void SalGitSkipSpaces(const std::string& s, size_t& i)
{
    while (i < s.size() && s[i] == ' ')
        i++;
}

// one stderr piece (without its '\r' / '\n'); Git prints progress as "<Name>: <counter>":
//   "Receiving objects:  45% (450/1000), 1.20 MiB | 2.00 MiB/s"
//   "remote: Counting objects: 100% (12/12), done."
//   "Enumerating objects: 1503, done."        "Checking connectivity: 1503"
//   "Resolving deltas: 100% (1/1), completed with 1 local object."
//   "Rebasing (3/12)"
// The name must start with an upper-case letter and hold only letters and spaces, and the rest
// must have the counter's shape - so "hint: ...", "error: ...", "CONFLICT (content): ..." and
// "warning: ..." are output, never a phase.
inline CSalGitProgressLine SalGitProgressClassify(const std::string& pieceIn)
{
    CSalGitProgressLine p;
    std::string s = pieceIn;
    while (!s.empty() && (s.back() == ' ' || s.back() == '\r' || s.back() == '\n' || s.back() == '\t'))
        s.pop_back();
    if (SalGitStartsWith(s, "remote: "))
    {
        p.Server = true;
        size_t t = s.find_first_not_of(' ', 8); // (458 review round 12: not one erase per space - quadratic)
        s = t == std::string::npos ? std::string() : s.substr(t);
    }
    // "Rebasing (3/12)"
    if (SalGitStartsWith(s, "Rebasing ("))
    {
        size_t i = 10;
        long long a, b;
        if (SalGitReadNumber(s, i, &a) && i < s.size() && s[i] == '/' && (++i, SalGitReadNumber(s, i, &b)) && i < s.size() && s[i] == ')' &&
            b > 0 && a <= b)
        {
            p.IsProgress = true;
            p.Phase = sgphRebasing;
            p.Name = "Rebasing";
            p.Done = a;
            p.Total = b;
            p.Percent = (int)(a * 100 / b);
            return p;
        }
        return CSalGitProgressLine();
    }
    size_t colon = s.find(": ");
    if (colon == std::string::npos || colon == 0 || colon > 48)
        return CSalGitProgressLine();
    std::string name = s.substr(0, colon);
    if (!(name[0] >= 'A' && name[0] <= 'Z'))
        return CSalGitProgressLine();
    for (char c : name)
        if (!((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c == ' '))
            return CSalGitProgressLine();
    std::string rest = s.substr(colon + 2);
    size_t i = 0;
    SalGitSkipSpaces(rest, i);
    long long a = -1, b = -1;
    if (!SalGitReadNumber(rest, i, &a))
        return CSalGitProgressLine();
    if (i < rest.size() && rest[i] == '%')
    {
        // "45% (450/1000)"
        i++;
        p.Percent = a > 100 ? 100 : (int)a;
        SalGitSkipSpaces(rest, i);
        if (i < rest.size() && rest[i] == '(')
        {
            i++;
            if (!SalGitReadNumber(rest, i, &a) || i >= rest.size() || rest[i] != '/')
                return CSalGitProgressLine();
            i++;
            if (!SalGitReadNumber(rest, i, &b) || i >= rest.size() || rest[i] != ')')
                return CSalGitProgressLine();
            i++;
            p.Done = a;
            p.Total = b;
        }
    }
    else
        p.Done = a; // a counter without a total ("Enumerating objects: 1503")
    // the tail: ", <amount> | <rate>", ", done.", ", completed with ..."
    std::string tail = rest.substr(i);
    if (!tail.empty() && !(tail[0] == ','))
        return CSalGitProgressLine(); // "Name: 12 files were ..." is a sentence, not a counter
    // (458 review round 12: walked by position - the rest of the tail copied for each item was quadratic)
    for (size_t at = 0; at < tail.size();)
    {
        // one ", item"
        size_t k = at;
        while (k < tail.size() && (tail[k] == ',' || tail[k] == ' '))
            k++;
        size_t e = tail.find(", ", k);
        std::string item = tail.substr(k, e == std::string::npos ? std::string::npos : e - k);
        at = e == std::string::npos ? tail.size() : e;
        if (item.empty())
            continue;
        if (item == "done." || item == "done" || SalGitStartsWith(item, "completed with"))
        {
            p.Finished = true;
            continue;
        }
        size_t bar = item.find(" | ");
        if (bar != std::string::npos)
        {
            p.Amount = item.substr(0, bar);
            p.Rate = item.substr(bar + 3);
        }
        else if (p.Amount.empty())
            p.Amount = item;
    }
    p.IsProgress = true;
    p.Name = name;
    p.Phase = SalGitPhaseOf(name);
    return p;
}

// 458 review round 16 (met on the way): the progress window's status line (phase, amount, rate) takes a stderr
// piece only in Git's exact progress form (SalGitLineIsGitProgress) - SalGitProgressClassify's wider reading put
// any text after a comma into Amount, so an echoed command's line "Token: 5, <secret>" reached the status line
// unredacted while the output hid it
inline CSalGitProgressLine SalGitProgressForStatus(const std::string& piece)
{
    if (!SalGitLineIsGitProgress(piece))
        return CSalGitProgressLine();
    return SalGitProgressClassify(piece);
}

// 510: one of Git LFS's own meters (git-lfs prints them on stdout)
inline bool SalGitPhaseIsLfs(CSalGitPhase ph)
{
    return ph == sgphLfsDownload || ph == sgphLfsUpload || ph == sgphLfsCheckout;
}

// 510: the status line from a piece of either stream of a running step. stderr: exactly
// SalGitProgressForStatus (458 round 16). stdout carries the command's own output - free data such as a
// commit subject "Fix: 12" has the exact form too - so a stdout piece counts only as one of Git LFS's
// meters, which git-lfs prints there ("Downloading LFS objects:  33% (1/3), 5.5 MB | 2.5 MB/s" during
// `git lfs fetch`, "Checking out LFS objects: ..." during `git lfs checkout`, "Uploading LFS objects: ..."
// from the pre-push hook of `git push`; measured with git-lfs 3.7.1), in Git's exact form and without a
// "remote: " prefix (a server's line comes on stderr)
inline CSalGitProgressLine SalGitProgressForStatusStream(const std::string& piece, bool err)
{
    CSalGitProgressLine p = SalGitProgressForStatus(piece);
    if (!err && p.IsProgress && (p.Server || !SalGitPhaseIsLfs(p.Phase)))
        return CSalGitProgressLine();
    return p;
}

// 455 (O1): the message of a failed command - every line of Git's output that is not progress
// (449 dropped any line with ": " in it, "fatal: ..." and "error: ..." among them); empty lines
// are dropped, CR-ended progress pieces too; capped at 'maxBytes' at a whole UTF-8 character
inline std::string SalGitErrorMessage(const std::string& text, size_t maxBytes = 64 * 1024)
{
    std::string clean;
    size_t p = 0;
    while (p < text.size())
    {
        size_t e = text.find_first_of("\r\n", p);
        std::string line = text.substr(p, e == std::string::npos ? std::string::npos : e - p);
        p = e == std::string::npos ? text.size() : e + 1;
        std::string t = line;
        while (!t.empty() && (t.back() == ' ' || t.back() == '\t'))
            t.pop_back();
        if (t.empty())
            continue;
        if (SalGitProgressClassify(t).IsProgress)
            continue;
        clean += t + "\n";
    }
    while (!clean.empty() && clean.back() == '\n')
        clean.pop_back();
    if (clean.size() > maxBytes)
    {
        size_t n = maxBytes;
        while (n > 0 && ((unsigned char)clean[n] & 0xC0) == 0x80)
            n--; // never inside a character
        clean.resize(n);
    }
    return clean;
}

// 455 (P9): the pending part of a stream split at line ends - a line without an end (a program
// printing without newlines) never grows past 'max': the rest of such a line is dropped
class CSalGitLineBuffer
{
public:
    explicit CSalGitLineBuffer(size_t max = 64 * 1024) : Max(max) {}
    // appends a piece; complete lines go to 'onLine(line, endedWithCr)'. 458 review round 15 (3): a CR directly
    // before ": " is no line end (SalGitCrInLine - bash's echo of a command whose lines end in CR: "nosuch x\r:
    // line 2: ..."); a CR is held until the next two characters show it, across pieces - 458 review round 16: but
    // one after a progress line of Git's exact form ends it at once (SalGitLineIsGitProgress)
    template <class F> void Feed(const char* data, size_t len, F onLine)
    {
        for (size_t i = 0; i < len; i++)
            Put(data[i], onLine);
    }
    // the line without an end so far (a CR held at the end of the stream stays in it: "<line>\r")
    std::string Rest() const { return Held == 0 ? Pending : Pending + (Held == 1 ? "\r" : "\r:"); }
    bool Dropped() const { return Dropping; }
    void Clear()
    {
        Pending.clear();
        Dropping = false;
        Held = 0;
    }

private:
    void Append(char c)
    {
        if (Pending.size() < Max)
            Pending.push_back(c);
        else
            Dropping = true;
    }
    template <class F> void Put(char c, F onLine)
    {
        if (Held > 0)
        {
            if (c == (Held == 1 ? ':' : ' '))
            {
                if (Held++ == 1)
                    return;
                Append('\r'); // (CR + ": ": the line goes on)
                Append(':');
                Append(' ');
                Held = 0;
                return;
            }
            bool colon = Held == 2;
            Held = 0;
            onLine(Pending, true); // (the CR ended the line)
            Pending.clear();
            Dropping = false;
            if (colon)
                Append(':');
            Put(c, onLine);
            return;
        }
        if (c == '\r')
        {
            // (458 review round 16, NOTE: a progress line of Git's exact form goes on at once - held, it showed only
            // with the next byte, late during a stall; it holds no part of a command, SalGitLineIsGitProgress, and an
            // echo whose marker follows hides the lines before it all the same)
            if (!Dropping && SalGitLineIsGitProgress(Pending))
            {
                onLine(Pending, true);
                Pending.clear();
                return;
            }
            Held = 1;
            return;
        }
        if (c == '\n')
        {
            onLine(Pending, false);
            Pending.clear();
            Dropping = false;
            return;
        }
        Append(c);
    }
    size_t Max;
    std::string Pending;
    bool Dropping = false;
    int Held = 0; // 1: a CR read, 2: a CR and ':' read (458 review round 15, 3)
};

// 455 (G2, G3): the arguments after `pull <mode>` for a pull from the Pull dialog: none (Git's
// own pull of the upstream) when the chosen remote and branch are the upstream's or the upstream
// is a local branch (remote "."), else the remote and the full branch name - never a short name
// a tag of the same name would win
inline std::vector<std::string> SalGitDialogPullTarget(const std::string& upstreamRemote, const std::string& upstreamBranch,
                                                       const std::string& remote, const std::string& branch)
{
    if (upstreamRemote == "." && remote.empty())
        return {};
    if (!upstreamRemote.empty() && remote == upstreamRemote && (branch.empty() || branch == upstreamBranch))
        return {};
    if (remote.empty())
        return {};
    if (branch.empty())
        return {remote};
    std::string full = branch.compare(0, 5, "refs/") == 0 ? branch : "refs/heads/" + branch;
    return {remote, full};
}

//*****************************************************************************
//
// the output of a run
//

#define SALGIT_OUTPUT_LINES 500
// 458 review round 17 (MUST 1): a piece this long may be the start of a longer line (the plug-in's readers pass at
// most 64 KiB of a line: CSalGitLineBuffer's limit, gcprocess.cpp's stdout parts) - CSalGitOutputBuffer::Add
#define SALGIT_WINDOW_CUT_LINE (64 * 1024)

class CSalGitOutputBuffer
{
public:
    explicit CSalGitOutputBuffer(size_t maxLines = SALGIT_OUTPUT_LINES) : Max(maxLines) {}

    // 'piece' = one piece of Git's output without its separator; 'cr' = it ended with '\r' (a
    // progress line: the next piece replaces it); 'err' = stderr; 'errIsMessage' = every stderr
    // line of this step is worth reading (a commit: only hooks and warnings print there)
    void Add(const std::string& piece, bool cr, bool err, bool errIsMessage = false)
    {
        // (458 review round 12: the address and secret-line rules of SalGitRedact here, its echo rules below with
        // this stream's state - a piece is one line)
        std::string line = SalGitRedactSecretLines(SalGitRedactUrls(piece));
        while (!line.empty() && (line.back() == '\r' || line.back() == '\n'))
            line.pop_back();
        // a line is left open by one stream only: the other stream's line never replaces it, and
        // each stream's "\r\n" is its own (review 451: a stdout line overwrote a hook's stderr
        // line ended by '\r')
        int k = err ? 1 : 0;
        // 458 review round 11 (S1): a command Git quoted over several pieces stays hidden to its end; the
        // earlier lines of a command the shell echoed whole are hidden when its last line comes. 458 review
        // round 12 (SHOULD 1): only lines of this stream since the step began (SalGitRedactCommandEchoes' rules).
        // 458 review round 13 (4): the other stream's lines between are stepped over, not hidden (its reader
        // thread puts its lines in when they come: "export T=S" / stdout "Updating ..." / "x: line 2: ..."). 458
        // review round 14: the rules of a text, shared (SalGitEchoScanBack). 458 review round 15: security before
        // readability - an echo hides every earlier line of its stream since the step began but Git's own; 458 review
        // round 16: every echo, whatever its $0 (the final rule, SalGitEchoScanBack)
        CSalGitEchoBack back;
        CSalGitEchoMeta meta;
        meta.Kind = (signed char)k;
        // (458 review round 15, 3: a CR before ": " is the line's own - SalGitCrInLine; a piece of several lines is
        // redacted as a text)
        int echo = SalGitLineEnd(line, 0) != std::string::npos ? (line = SalGitRedact(line), 0) : SalGitRedactEchoLine(line, Echo[k], &back);
        meta.Marker = back.Marker;
        meta.Kept = back.Kept;
        meta.Ssh = back.Ssh;
        if (LastOpen && LastErr != err)
            LastOpen = false;
        LastErr = err;
        if (line.empty())
        {
            // "\r\n": the '\n' after a '\r' ends the line the '\r' left open (a hook printing
            // Windows line ends must not overwrite its own lines); a bare '\r' changes nothing;
            // "\n\n" is an empty line
            if (cr)
                return;
            if (CrPending[k])
            {
                CrPending[k] = false;
                LastOpen = false;
                return;
            }
            Push(line, meta);
            return;
        }
        if (LastOpen && !Lines.empty())
        {
            Lines.back() = line;
            Meta.back() = meta;
        }
        else
            Push(line, meta);
        // 458 review round 17 (MUST 1): a piece of the reader's whole line length (CSalGitLineBuffer passes at most
        // 64 KiB of a line, the plug-in's stdout reader a longer line in such parts) may be a cut line - its marker in
        // the dropped rest ("export T=S" / "<70,000 bytes>: line 2: ..." showed the secret): it ends as if a shell's
        // echo marker followed it - hidden unless of Git's own form, the lines before it too (SalGitEchoScanBack)
        if (echo != 2 && piece.size() >= SALGIT_WINDOW_CUT_LINE)
        {
            if (!SalGitLineIsGitOwn(Lines.back()))
                Lines.back() = "***";
            Meta.back().Marker = true;
            echo = 2;
        }
        if (echo == 2)
            SalGitEchoScanBack(Lines, Meta, Lines.size() - 1);
        LastOpen = cr;
        CrPending[k] = cr;
        if (err && IsMessage(line, errIsMessage))
        {
            if (!HasMessage)
                FirstMessage = Total - 1;
            HasMessage = true;
        }
    }
    // a line of the window's own ("> git push ..."), always on a new line
    // (458 review round 12, SHOULD 5: a step begins - a quoted command of the step before never goes on into it)
    void AddCommand(const std::string& text)
    {
        LastOpen = false;
        Echo[0] = Echo[1] = CSalGitEchoState();
        CSalGitEchoMeta meta;
        meta.Kind = 2;
        Push(SalGitRedact(text), meta);
    }
    void Clear()
    {
        Lines.clear();
        Meta.clear();
        LastOpen = false;
        CrPending[0] = CrPending[1] = false;
        Echo[0] = Echo[1] = CSalGitEchoState();
        HasMessage = false;
        Total = 0;
        FirstMessage = 0;
    }
    const std::deque<std::string>& Get() const { return Lines; }
    // the whole text, lines joined with "\r\n" (an edit control's line break)
    std::string Text() const
    {
        std::string t;
        for (size_t i = 0; i < Lines.size(); i++)
        {
            if (i > 0)
                t += "\r\n";
            t += Lines[i];
        }
        return t;
    }
    // the index in Get() of the first message line (-1 when it was dropped or there is none)
    long long FirstMessageIndex() const
    {
        if (!HasMessage)
            return -1;
        long long dropped = (long long)Total - (long long)Lines.size();
        long long idx = (long long)FirstMessage - dropped;
        return idx >= 0 ? idx : -1;
    }
    bool HasMessage = false;

    // a line worth reading after a success: what the server said ("remote: Create a pull request
    // for ..."), Git's hints and warnings; not the server's progress or its totals
    static bool IsMessage(const std::string& line, bool errIsMessage)
    {
        if (line.empty())
            return false;
        if (SalGitStartsWith(line, "remote: "))
        {
            size_t t = line.find_first_not_of(" \t", 8); // (458 review round 12: linear)
            std::string r = t == std::string::npos ? std::string() : line.substr(t);
            if (r.empty() || SalGitProgressClassify(line).IsProgress || SalGitStartsWith(r, "Total ") ||
                SalGitStartsWith(r, "Enumerating objects") || SalGitStartsWith(r, "Counting objects") ||
                SalGitStartsWith(r, "Compressing objects"))
                return false;
            return true;
        }
        if (SalGitStartsWith(line, "hint: ") || SalGitStartsWith(line, "warning: "))
        {
            // the line-ending conversion notes of core.autocrlf come with every add of a text file:
            // routine, never a reason to keep a band or a window (probe 451, QUICK)
            if (line.find(" will be replaced by ") != std::string::npos &&
                (line.find("LF will be replaced by CRLF") != std::string::npos || line.find("CRLF will be replaced by LF") != std::string::npos))
                return false;
            return true;
        }
        if (errIsMessage && !SalGitProgressClassify(line).IsProgress)
            return true;
        return false;
    }

private:
    void Push(const std::string& line, const CSalGitEchoMeta& meta)
    {
        Lines.push_back(line);
        Meta.push_back(meta);
        Total++;
        while (Lines.size() > Max)
        {
            Lines.pop_front();
            Meta.pop_front();
        }
    }
    std::deque<std::string> Lines;
    // per line (458 review round 12 / 13 / 14): its stream (0 stdout, 1 stderr, 2 the window's command line), a
    // shell's echo, what the hiding of a command's lines needs (SalGitEchoScanBack)
    std::deque<CSalGitEchoMeta> Meta;
    size_t Max;
    bool LastOpen = false;
    bool LastErr = false;                     // the stream of the last piece
    bool CrPending[2] = {false, false};       // stdout / stderr: its last line ended with '\r'
    // stdout / stderr: a quoted command goes on (458 review round 11)
    CSalGitEchoState Echo[2];
    size_t Total = 0;        // lines ever pushed
    size_t FirstMessage = 0; // Total index of the first message line
};

//*****************************************************************************
//
// time
//

// "0:07", "12:30", "1:02:03"
inline std::string SalGitFormatElapsed(unsigned long long ms)
{
    unsigned long long s = ms / 1000;
    unsigned long long h = s / 3600, m = (s / 60) % 60, sec = s % 60;
    char buf[48];
    if (h > 0)
        snprintf(buf, sizeof(buf), "%llu:%02llu:%02llu", h, m, sec);
    else
        snprintf(buf, sizeof(buf), "%llu:%02llu", s / 60, sec);
    return buf;
}

#define SALGIT_STRIP_DELAY_MS 300        // the strip appears after (451 FR-002: 400; 503: with the window)
#define SALGIT_WINDOW_DELAY_MS 300       // 461 FR-002: the window and the veil appear after (451: 1500)
#define SALGIT_DONE_NOTE_MS 4000         // 461 FR-025: the status bar's "<op> finished." after an auto-close
#define SALGIT_SILENCE_MS 15000          // "No output from Git for ..." (FR-014)
#define SALGIT_WAITWINDOW_SILENT_MS 1000 // a silent step starts looking for a window of Git's (D8)

enum CSalGitRunState
{
    sgrsRunning,
    sgrsStopping, // a cancel was requested, Git still runs
    sgrsSucceeded,
    sgrsFailed,
    sgrsCancelled
};

inline bool SalGitRunEnded(CSalGitRunState s) { return s == sgrsSucceeded || s == sgrsFailed || s == sgrsCancelled; }

// 461 (specs/461-git-progress-autoclose, contracts/progress-window-461.md): the window shows
// every operation from 0.3 s; its end is decided by the outcome, a question, a message and the
// option only - never by the pointer, the focus, scrolling, the output shown or the time it was
// visible (FR-005; 451's Interacted / Hover / Run in Background are gone)
struct CSalGitWindowInputs
{
    unsigned long long Now = 0, Start = 0;
    unsigned long long End = 0; // 0 = still running
    CSalGitRunState State = sgrsRunning;
    bool Kept = false;         // a success that stays (SalGitSuccessKept, decided at the end)
    bool TabActive = true;     // the run's tab is the active one (a clone: always)
    bool Acknowledged = false; // the user closed the end state (or the auto-close did)
};

// does a success keep its window (FR-004, FR-007, FR-008, FR-013)? 'autoClose' = the option at
// the end; 'asked' = a question for the person during the run; 'hasMessage' = the output holds a
// message worth reading; 'ranLong' = the run lasted SALGIT_WINDOW_DELAY_MS or more (with the option
// off a quicker run had nothing on screen to keep - FR-002 wins, plan R2)
inline bool SalGitSuccessKept(bool autoClose, bool asked, bool hasMessage, bool ranLong)
{
    return asked || hasMessage || (!autoClose && ranLong);
}

inline bool SalGitRanLong(unsigned long long start, unsigned long long end)
{
    return end >= start && end - start >= SALGIT_WINDOW_DELAY_MS;
}

// should the progress window be visible now (461 FR-002 - FR-009, FR-020)?
inline bool SalGitWindowWanted(const CSalGitWindowInputs& in)
{
    if (!in.TabActive || in.Acknowledged)
        return false;
    switch (in.State)
    {
    case sgrsRunning:
    case sgrsStopping:
        return in.Now >= in.Start && in.Now - in.Start >= SALGIT_WINDOW_DELAY_MS;
    case sgrsFailed:
    case sgrsCancelled:
        return true; // until the user closes it (FR-006, FR-009)
    case sgrsSucceeded:
        return in.Kept; // a clean success is acknowledged at its end (FR-004)
    }
    return false;
}

// what the strip shows now
enum CSalGitStripKind
{
    sgskNone,
    sgskRunning,
    sgskSucceeded, // (451; not shown since 461: the status bar's note says it)
    sgskCancelled, // (451; not shown since 461: the window says it)
    sgskFailed     // the error panel until acknowledged
};

inline CSalGitStripKind SalGitStripWanted(const CSalGitWindowInputs& in)
{
    if (in.Acknowledged)
        return sgskNone;
    switch (in.State)
    {
    case sgrsRunning:
    case sgrsStopping:
        return in.Now >= in.Start && in.Now - in.Start >= SALGIT_STRIP_DELAY_MS ? sgskRunning : sgskNone;
    case sgrsFailed:
        return sgskFailed;
    default:
        return sgskNone;
    }
}

// is the repository of a tab locked (461 FR-018, FR-021)? From the operation's start until its
// result is closed; a clean success: until its end
inline bool SalGitRunLocks(bool busy, bool hasRun, bool acknowledged)
{
    return busy || (hasRun && !acknowledged);
}

// is the veil over the tab's views wanted now (461 FR-002, FR-019)? Not for the first 0.3 s of a
// running operation (a quick one shows nothing); at once for an ended or held run (a question)
inline bool SalGitVeilWanted(bool locked, bool tabActive, bool iconic, bool ended, bool held, unsigned long long now,
                             unsigned long long start)
{
    if (!locked || !tabActive || iconic)
        return false;
    return ended || held || (now >= start && now - start >= SALGIT_WINDOW_DELAY_MS);
}

// the status bar's success note (461 FR-025): 4 s after a run the auto-close ended
inline bool SalGitDoneNoteWanted(bool autoClosed, bool tabActive, unsigned long long now, unsigned long long end)
{
    return autoClosed && tabActive && now >= end && now - end < SALGIT_DONE_NOTE_MS;
}

// "No output from Git for ..." (FR-014): the silent time to show, 0 = no note
inline unsigned long long SalGitSilence(unsigned long long now, unsigned long long lastOutput, CSalGitRunState s)
{
    if (s != sgrsRunning || lastOutput == 0 || now < lastOutput)
        return 0;
    unsigned long long q = now - lastOutput;
    return q >= SALGIT_SILENCE_MS ? q : 0;
}

//*****************************************************************************
//
// 503 (specs/503-git-ui-smooth): a calm feedback - texts at a readable pace, one bar that never
// goes back within a step, nothing on screen for less than a second
//

#define SALGIT_MIN_SHOWN_MS 1000     // an element once shown (window, veil, strip, locked look) stays at least
#define SALGIT_PHASE_DWELL_MS 800    // a phase name stays at least
#define SALGIT_NUMBER_PACE_MS 250    // the percent and the detail change at most four times a second
#define SALGIT_VEIL_FADE_IN_MS 150   // the veil's opacity comes in
#define SALGIT_VEIL_FADE_OUT_MS 200  // ... and goes in

// a value shown at a pace: a new value replaces the shown one only when 'minMs' passed since the
// shown one came, or when it is urgent (a state the person must see now); the first value at once
template <class T>
struct CSalGitPaced
{
    T Shown{};
    unsigned long long Since = 0;
    bool Has = false;
    // true = 'Shown' changed
    bool Feed(const T& want, unsigned long long now, unsigned long long minMs, bool urgent = false)
    {
        if (Has && want == Shown)
            return false;
        if (!Has || urgent || now < Since || now - Since >= minMs)
        {
            Shown = want;
            Since = now;
            Has = true;
            return true;
        }
        return false;
    }
    void Reset() { *this = CSalGitPaced(); }
};

// the band of the step's bar a phase of Git owns (0..100): one bar across Git's phases, each phase's
// 0-100 % mapped into it; a phase this table does not order owns the whole bar
inline void SalGitPhaseBand(CSalGitPhase ph, bool server, int* lo, int* hi)
{
    switch (ph)
    {
    case sgphEnumerating:
        *lo = 0, *hi = 2;
        return;
    case sgphCounting:
        *lo = 2, *hi = 5;
        return;
    case sgphCompressing:
        *lo = 5, *hi = 10;
        return;
    case sgphWriting: // push: the objects go up, then the server resolves them
        *lo = 10, *hi = 90;
        return;
    case sgphReceiving:
    case sgphUnpacking:
        *lo = 10, *hi = 80;
        return;
    case sgphResolving:
        if (server)
            *lo = 90, *hi = 100;
        else
            *lo = 80, *hi = 90;
        return;
    case sgphChecking:
        *lo = 90, *hi = 92;
        return;
    case sgphUpdating:
        *lo = 92, *hi = 100;
        return;
    default:
        *lo = 0, *hi = 100;
        return;
    }
}

// Git's percent of a phase as the step's overall percent; -1 when Git gave none
inline int SalGitOverallPercent(CSalGitPhase ph, bool server, int pct)
{
    if (pct < 0)
        return -1;
    if (pct > 100)
        pct = 100;
    int lo, hi;
    SalGitPhaseBand(ph, server, &lo, &hi);
    return lo + (hi - lo) * pct / 100;
}

// a phase of Git's pack transfer, ordered by SalGitPhaseBand (enumerating ... updating files)
inline bool SalGitPhaseOrdered(CSalGitPhase ph)
{
    return ph >= sgphEnumerating && ph <= sgphUpdating;
}

// the step's bar: an activity bar (-1) until Git gives a percent in the step, then a value that never
// decreases within one activity of the step - no jump back to 0 % between Git's phases, no switch back
// to the activity bar (only stopping shows it, the value is kept); a new step starts again.
// One activity = Git's ordered pack phases from the first one seen (503 review 2: a branch switch
// prints only "Updating files" - it fills the whole bar, not 92 - 100 %); a pack sequence starting
// again (`fetch --all`, the next remote) and each other activity (LFS transfer, filtering, rebasing,
// refreshing the index) start the bar again from 0 % (never the activity bar). A phase the table does
// not know moves the bar only when it is the step's first.
struct CSalGitBarPace
{
    int Step = -2;
    int Value = -1;
    CSalGitPhase Cur = sgphNone; // the activity's current phase (sgphNone: none yet in the step)
    bool CurServer = false;
    int SegLo = 0;      // the band start of the activity's first phase: shown as 0 %
    bool SegOwn = true; // the phase drives the bar (false: an unknown phase inside an activity)
    // 'step' = the current step; 'pct' = Git's percent of 'ph' (-1 = none); returns the bar (-1 = activity)
    int Feed(int step, CSalGitPhase ph, bool server, int pct, bool stopping)
    {
        if (step != Step)
        {
            Step = step;
            Value = -1;
            Cur = sgphNone;
            SegLo = 0;
            SegOwn = true;
        }
        if (ph != sgphNone && ph != sgphUnknown && (ph != Cur || server != CurServer))
        {
            bool restart = Cur == sgphNone || Cur == sgphUnknown || !SalGitPhaseOrdered(ph) || !SalGitPhaseOrdered(Cur);
            if (!restart)
            {
                int lo, hi, clo, chi;
                SalGitPhaseBand(ph, server, &lo, &hi);
                SalGitPhaseBand(Cur, CurServer, &clo, &chi);
                restart = lo < clo; // an earlier phase again: the next pack sequence
            }
            if (restart)
            {
                int lo = 0, hi = 100;
                if (SalGitPhaseOrdered(ph))
                    SalGitPhaseBand(ph, server, &lo, &hi);
                SegLo = lo;
                if (Value >= 0 && Cur != sgphNone)
                    Value = 0;
            }
            Cur = ph;
            CurServer = server;
        }
        if (ph != sgphNone && ph != sgphUnknown)
            SegOwn = true;
        else if (ph == sgphUnknown)
        {
            if (Cur == sgphNone)
            {
                Cur = sgphUnknown;
                SegLo = 0;
            }
            SegOwn = Cur == sgphUnknown;
        }
        int o = -1;
        if (pct >= 0 && (SegOwn || ph == sgphNone))
        {
            // the phase's band within the activity: from SegLo (0 %) to 100 %
            int lo, hi;
            SalGitPhaseBand(ph, server, &lo, &hi);
            if (lo < SegLo)
                lo = SegLo;
            if (hi < lo)
                hi = lo;
            int p = pct > 100 ? 100 : pct;
            o = SegLo >= 100 ? 100 : ((lo - SegLo) * 100 + (hi - lo) * p) / (100 - SegLo);
            if (o > 100)
                o = 100;
        }
        if (o > Value)
            Value = o;
        return stopping ? -1 : Value;
    }
};

// an element shown at least SALGIT_MIN_SHOWN_MS: Step(wanted) answers whether it is on screen now
struct CSalGitShowHold
{
    unsigned long long ShownAt = 0; // 0 = not shown
    bool Step(bool wanted, unsigned long long now)
    {
        if (wanted)
        {
            if (ShownAt == 0)
                ShownAt = now != 0 ? now : 1;
            return true;
        }
        if (ShownAt != 0 && now >= ShownAt && now - ShownAt < SALGIT_MIN_SHOWN_MS)
            return true; // held
        ShownAt = 0;
        return false;
    }
    // shown, but only because of the hold (not wanted any more)
    bool Holding(bool wanted, unsigned long long now) const
    {
        return !wanted && ShownAt != 0 && now >= ShownAt && now - ShownAt < SALGIT_MIN_SHOWN_MS;
    }
    void Reset() { ShownAt = 0; }
};

// how long a window shown at 'shownAt' still stays at 'now' (its minimum time); 0 = none
inline unsigned long long SalGitLingerMs(unsigned long long shownAt, unsigned long long now)
{
    if (shownAt == 0 || now < shownAt || now - shownAt >= SALGIT_MIN_SHOWN_MS)
        return 0;
    return SALGIT_MIN_SHOWN_MS - (now - shownAt);
}

// a fade's opacity 'elapsedMs' after it began, from 'from' to 'to' in 'durationMs' (linear, ends at 'to')
inline int SalGitFadeAlpha(int from, int to, unsigned long long elapsedMs, unsigned long long durationMs)
{
    if (durationMs == 0 || elapsedMs >= durationMs)
        return to;
    return from + (int)((long long)(to - from) * (long long)elapsedMs / (long long)durationMs);
}

//*****************************************************************************
//
// the steps of an operation (contracts/git-steps.md): what a step is, whether it may be cancelled
//

enum CSalGitStepKind
{
    sgstOther,
    sgstStashPush,
    sgstStashPop, // also "stash apply"
    sgstFetch,
    sgstPull, // one "git pull" (the fallback): never cancelled (FR-017)
    sgstPush,
    sgstCommit,
    sgstAdd,
    sgstCheckout, // checkout / switch
    sgstMerge,
    sgstRebase,
    sgstCherryPick,
    sgstRevert,
    sgstReset,
    sgstLfsFetch,
    sgstLfsPull,
    sgstLfsPush,
    sgstLfsPrune,
    sgstLfsOther,
    sgstSubmoduleUpdate,
    sgstClone,
};

// 'args' = the arguments after Git's global options (the subcommand first)
inline CSalGitStepKind SalGitStepKindOf(const std::vector<std::string>& args)
{
    size_t i = 0;
    while (i < args.size() && !args[i].empty() && args[i][0] == '-')
        i += args[i] == "-c" || args[i] == "-C" ? 2 : 1; // 455: a global option with its value ("-c k=v")
    if (i >= args.size())
        return sgstOther;
    const std::string& c = args[i];
    std::string sub;
    for (size_t k = i + 1; k < args.size(); k++)
        if (!args[k].empty() && args[k][0] != '-')
        {
            sub = args[k];
            break;
        }
    if (c == "stash")
    {
        if (sub == "push" || sub == "save" || sub.empty())
            return sgstStashPush;
        if (sub == "pop" || sub == "apply")
            return sgstStashPop;
        return sgstOther;
    }
    if (c == "lfs")
    {
        if (sub == "fetch")
            return sgstLfsFetch;
        if (sub == "pull")
            return sgstLfsPull;
        if (sub == "push")
            return sgstLfsPush;
        if (sub == "prune")
            return sgstLfsPrune;
        return sgstLfsOther;
    }
    if (c == "submodule")
        return sub == "update" ? sgstSubmoduleUpdate : sgstOther;
    static const struct
    {
        const char* Name;
        CSalGitStepKind Kind;
    } table[] = {{"fetch", sgstFetch},   {"pull", sgstPull},         {"push", sgstPush},     {"commit", sgstCommit},
                 {"add", sgstAdd},       {"checkout", sgstCheckout}, {"switch", sgstCheckout}, {"merge", sgstMerge},
                 {"rebase", sgstRebase}, {"cherry-pick", sgstCherryPick}, {"revert", sgstRevert}, {"reset", sgstReset},
                 {"clone", sgstClone}};
    for (auto& t : table)
        if (c == t.Name)
            return t.Kind;
    return sgstOther;
}

// a step that only talks to a remote (and writes nothing the user made): it may be cancelled
// (D3: everything else of a job is a local write and is never killed); "git pull" is not one
// (it merges or rebases after the fetch - FR-017)
inline bool SalGitStepIsNetwork(CSalGitStepKind k)
{
    // ("lfs pull" checks files out: a write - the plug-in runs it as "lfs fetch" + "lfs checkout",
    // review 451)
    return k == sgstFetch || k == sgstPush || k == sgstClone || k == sgstLfsFetch || k == sgstLfsPush || k == sgstSubmoduleUpdate;
}

// the hooks a step may run (S17: "Running the repository's hooks..." when one exists)
inline std::vector<const char*> SalGitStepHooks(CSalGitStepKind k)
{
    switch (k)
    {
    case sgstCommit:
        return {"pre-commit", "prepare-commit-msg", "commit-msg", "post-commit"};
    case sgstPush:
        return {"pre-push"};
    case sgstCheckout:
        return {"post-checkout"};
    case sgstMerge:
    case sgstPull:
        return {"pre-merge-commit", "prepare-commit-msg", "commit-msg", "post-merge"};
    case sgstRebase:
        return {"pre-rebase", "post-rewrite", "post-checkout"};
    case sgstCherryPick:
    case sgstRevert:
        return {"prepare-commit-msg", "commit-msg", "post-commit"};
    default:
        return {};
    }
}

//*****************************************************************************
//
// the two-step pull (Q2, clarify 2026-12-04): fetch + merge / rebase, or one pull
//

// the host of a remote's address for "Contacting %s..." (review N9): "https://user:pw@host:443/x"
// -> "host", "git@host:x.git" -> "host"; a local path or "file://" -> "" (nothing is contacted)
inline std::string SalGitUrlHost(const std::string& url)
{
    std::string u = url;
    // "<transport>::<address>" (a remote helper): the address's host when it is a URL, else none
    // ("ext::<command>" is no host - probe 451 showed "Contacting ext...")
    size_t helper = u.find("::");
    if (helper != std::string::npos && helper > 0 && u.find_first_of("/\\:") == helper)
    {
        std::string address = u.substr(helper + 2);
        return address.find("://") != std::string::npos ? SalGitUrlHost(address) : std::string();
    }
    size_t scheme = u.find("://");
    if (scheme != std::string::npos)
    {
        std::string s = u.substr(0, scheme);
        for (char& ch : s)
            ch = (char)((ch >= 'A' && ch <= 'Z') ? ch + 32 : ch);
        if (s == "file")
            return std::string();
        u = u.substr(scheme + 3);
        size_t slash = u.find('/');
        if (slash != std::string::npos)
            u = u.substr(0, slash);
        size_t at = u.rfind('@');
        if (at != std::string::npos)
            u = u.substr(at + 1); // never the user name or a password
        if (!u.empty() && u[0] == '[')
        {
            size_t close = u.find(']');
            return close == std::string::npos ? std::string() : u.substr(1, close - 1);
        }
        size_t colon = u.find(':');
        return colon == std::string::npos ? u : u.substr(0, colon);
    }
    // scp-like "[user@]host:path": a colon before any slash, not a drive letter
    size_t colon = u.find(':');
    size_t slash = u.find_first_of("/\\");
    if (colon == std::string::npos || (slash != std::string::npos && slash < colon) || colon <= 1)
        return std::string();
    u = u.substr(0, colon);
    size_t at = u.rfind('@');
    return at == std::string::npos ? u : u.substr(at + 1);
}

// what the pull is asked to do: the flag it would get (contracts/git-steps.md §5)
enum CSalGitPullAsk
{
    sgpaConfig,  // no --rebase / --no-rebase / --ff-only: the configuration decides
    sgpaRebase,  // --rebase
    sgpaMerge,   // --no-rebase
    sgpaFfOnly,  // --ff-only
};

// the configuration and the state a pull depends on (git config -z --list; the state from the
// caller); missing values are empty
struct CSalGitPullConfig
{
    std::string Branch; // the current branch's short name ("" = detached HEAD)
    bool Unborn = false;
    std::string PullRebase;             // pull.rebase
    std::string BranchRebase;           // branch.<name>.rebase
    std::string PullFf;                 // pull.ff
    std::string PullAutoStash;          // pull.autostash
    std::string RebaseAutoStash;        // rebase.autostash
    std::vector<std::string> MergeRefs; // branch.<name>.merge (all values)
    std::string BranchRemote;           // branch.<name>.remote
    std::string SubmoduleRecurse;       // submodule.recurse
    std::vector<std::pair<std::string, std::string>> RemoteFetch; // remote.<name>.fetch: (name, value), all
    // the caller's part
    std::string Upstream; // the branch's upstream, full name ("refs/remotes/origin/main"; "" = none)
    bool InProgress = false;   // MERGE_HEAD, CHERRY_PICK_HEAD, REVERT_HEAD, rebase-merge/, rebase-apply/ or unmerged entries
    bool DirtyTracked = false; // tracked changes in the work tree or the index when the pull starts
};

// how the pull runs (Q2, research/pull-two-step.md): two steps that are exactly the children
// "git pull" runs, or one "git pull" that is not cancelled
struct CSalGitPullPlan
{
    bool TwoSteps = false;
    std::string Why;          // one pull: the setting that makes it one (IDS_PW_NOCANCEL_PULL), "" = none to name
    std::string FetchRemote;  // step A's remote (the explicit one, or branch.<name>.remote)
    std::string FetchBranch;  // step A's branch ("" = the configured merge refs)
    std::string ForkRef;      // the rebase path: the ref of "merge-base --fork-point <ref> <branch>", read before step A
    bool RebasePath = false;  // step B rebases (or fast-forwards on the rebase path)
    std::string RebaseKind;   // "--rebase-merges" or ""
    bool FfOnly = false;      // only a fast-forward is allowed
    std::string MergeFf;      // the merge path's flag: "--ff-only", "--ff", "--no-ff" or ""
    std::string AsRebase;     // the rebase path: "--autostash" / "--no-autostash" (always explicit)
    std::string AsMerge;      // the merge path: "--autostash" / "--no-autostash" / "" (merge.autostash decides)
};

// Git's boolean: 1 = true, 0 = false, -1 = not a boolean ("merges", "interactive", ...)
inline int SalGitConfigBool(const std::string& v)
{
    std::string l;
    for (char c : v)
        l += (char)((c >= 'A' && c <= 'Z') ? c + 32 : c);
    if (l == "true" || l == "yes" || l == "on" || l == "1")
        return 1;
    if (l == "false" || l == "no" || l == "off" || l == "0" || l.empty())
        return 0;
    // an integer, as git_parse_maybe_bool reads it (strtoimax base 0, a unit k / m / g, within
    // int): only the plain decimal form is taken - an optional sign, digits without a leading
    // zero, the unit, at most 2147483647 (2147483648 negative); anything else (" 1", 0x10, 08,
    // 2g) is -1, "not known", and the plan then runs one pull (review 451 rounds 1-2)
    size_t i = 0;
    bool neg = l[0] == '-';
    if (l[0] == '+' || l[0] == '-')
        i++;
    size_t d = i;
    unsigned long long n = 0;
    for (; i < l.size() && l[i] >= '0' && l[i] <= '9'; i++)
    {
        n = n * 10 + (unsigned)(l[i] - '0');
        if (n > 2147483648ULL)
            return -1;
    }
    if (i == d || (l[d] == '0' && i - d > 1))
        return -1;
    if (i < l.size() && (l[i] == 'k' || l[i] == 'm' || l[i] == 'g'))
    {
        n *= l[i] == 'k' ? 1024ULL : l[i] == 'm' ? 1048576ULL : 1073741824ULL;
        i++;
    }
    if (i != l.size() || n > (neg ? 2147483648ULL : 2147483647ULL))
        return -1;
    return n != 0 ? 1 : 0;
}

// a branch name the pull's two steps take as written: not a refspec (main:main, +main, a pattern),
// not a revision expression (review 451: "main:main" made the fetch move the checked-out branch)
inline bool SalGitPullPlainBranch(const std::string& b)
{
    if (b.empty() || b[0] == '-' || b[0] == '+' || b[0] == '.' || b.back() == '/' || b.back() == '.')
        return false;
    for (size_t i = 0; i < b.size(); i++)
    {
        unsigned char c = (unsigned char)b[i];
        if (c <= ' ' || c == 0x7f || c == ':' || c == '*' || c == '?' || c == '[' || c == '\\' || c == '^' || c == '~')
            return false;
        if (i + 1 < b.size() && ((c == '.' && b[i + 1] == '.') || (c == '@' && b[i + 1] == '{') || (c == '/' && b[i + 1] == '/')))
            return false;
    }
    return b != "@" && (b.size() < 5 || b.compare(b.size() - 5, 5, ".lock") != 0);
}

// FETCH_HEAD's commits to merge, as pull reads them: the lines not marked "not-for-merge"
// ("<oid>\t\t<description>"); the merge / rebase step takes the first and only one (review 451)
inline std::vector<std::string> SalGitFetchHeadMergeOids(const std::string& content)
{
    std::vector<std::string> oids;
    size_t i = 0;
    while (i < content.size())
    {
        size_t e = content.find('\n', i);
        if (e == std::string::npos)
            e = content.size();
        std::string line = content.substr(i, e - i);
        i = e + 1;
        size_t t = line.find('\t');
        if (t != std::string::npos && t > 0 && t + 1 < line.size() && line[t + 1] == '\t')
            oids.push_back(line.substr(0, t));
    }
    return oids;
}

// the values of 'git config -z --list' a pull depends on, for the current branch 'branch'
// (sections and keys come lowercased from Git, a subsection keeps its case; the last value wins,
// branch.<name>.merge and remote.<name>.fetch keep every value)
// the key z[pos, pos + n) is one SalGitPullConfigFromList uses ('bp': "branch.<name>.", "branch.." for none)
inline bool SalGitPullConfigKeyUsed(const std::string& z, size_t pos, size_t n, const std::string& bp)
{
    auto is = [&](const char* k)
    { return strlen(k) == n && z.compare(pos, n, k) == 0; };
    if (is("pull.rebase") || is("pull.ff") || is("pull.autostash") || is("rebase.autostash") || is("submodule.recurse"))
        return true;
    if (n > 13 && z.compare(pos, 7, "remote.") == 0 && z.compare(pos + n - 6, 6, ".fetch") == 0)
        return true;
    return bp != "branch.." && n > bp.size() && z.compare(pos, bp.size(), bp) == 0;
}

inline CSalGitPullConfig SalGitPullConfigFromList(const std::string& z, const std::string& branch)
{
    CSalGitPullConfig c;
    c.Branch = branch;
    std::string bp = "branch." + branch + ".";
    size_t i = 0;
    while (i < z.size())
    {
        size_t e = z.find('\0', i);
        if (e == std::string::npos)
            e = z.size();
        // (458 review round 2, V2-6: only the keys and values the pull uses are copied - the listing holds
        // every value of the configuration, an inline helper's password and a token in an address too, and
        // copies would be freed unwiped)
        size_t nl = z.find('\n', i);
        if (nl > e)
            nl = std::string::npos;
        size_t keyEnd = nl == std::string::npos ? e : nl;
        size_t entryStart = i;
        i = e + 1;
        if (!SalGitPullConfigKeyUsed(z, entryStart, keyEnd - entryStart, bp))
            continue;
        std::string key = z.substr(entryStart, keyEnd - entryStart);
        std::string value = nl == std::string::npos ? std::string("true") : z.substr(nl + 1, e - nl - 1);
        // a boolean key set to nothing ("pull.ff =") is false for Git, never "unset" (review 451)
        bool boolish = key == "pull.rebase" || key == "pull.ff" || key == "pull.autostash" || key == "rebase.autostash" ||
                       key == "submodule.recurse" || (!branch.empty() && key == "branch." + branch + ".rebase");
        if (boolish && value.empty())
            value = "false";
        if (key == "pull.rebase")
            c.PullRebase = value;
        else if (key == "pull.ff")
            c.PullFf = value;
        else if (key == "pull.autostash")
            c.PullAutoStash = value;
        else if (key == "rebase.autostash")
            c.RebaseAutoStash = value;
        else if (key == "submodule.recurse")
            c.SubmoduleRecurse = value;
        else if (key.size() > 13 && key.compare(0, 7, "remote.") == 0 && key.compare(key.size() - 6, 6, ".fetch") == 0)
            c.RemoteFetch.push_back({key.substr(7, key.size() - 13), value});
        else if (!branch.empty() && key.size() > bp.size() && key.compare(0, bp.size(), bp) == 0)
        {
            std::string k = key.substr(bp.size());
            if (k == "rebase")
                c.BranchRebase = value;
            else if (k == "merge")
                c.MergeRefs.push_back(value);
            else if (k == "remote")
                c.BranchRemote = value;
        }
    }
    return c;
}

// how a pull runs (Q2, clarify 2026-12-04; the rules of research/pull-two-step.md §1 and §3,
// measured on git 2.51.1): as pull's own fetch child (cancellable) and its merge / rebase child,
// or - where two steps would not be the same as the pull - as one "git pull" that is not
// cancelled. 'remote' / 'branch' = the pull's explicit arguments ("" = the branch's upstream).
inline CSalGitPullPlan SalGitPullPlan(const CSalGitPullConfig& c, CSalGitPullAsk ask, const std::string& remote, const std::string& branch)
{
    CSalGitPullPlan p;
    std::string bk = "branch." + c.Branch + ".";
    // the pull's own paths: a detached HEAD, an unborn branch, a state it refuses before fetching
    if (c.Branch.empty() || c.Unborn || c.InProgress)
        return p;
    if (!c.SubmoduleRecurse.empty() && SalGitConfigBool(c.SubmoduleRecurse) != 0) // (unknown counts as on)
    {
        p.Why = "submodule.recurse"; // the pull also updates the submodules afterwards
        return p;
    }
    std::string fetchRemote = remote.empty() ? c.BranchRemote : remote;
    if (fetchRemote.empty())
        return p;
    // a fetch that could move the checked-out branch: the pull updates the work tree itself
    for (const auto& rf : c.RemoteFetch)
    {
        if (rf.first != fetchRemote || (!rf.second.empty() && rf.second[0] == '^'))
            continue;
        size_t colon = rf.second.find(':');
        if (colon == std::string::npos || rf.second.compare(colon + 1, 13, "refs/remotes/") != 0)
        {
            p.Why = "remote." + fetchRemote + ".fetch";
            return p;
        }
    }
    if (branch.empty())
    {
        if (!remote.empty() && remote != c.BranchRemote)
            return p; // the pull: "did not specify a branch"
        if (c.MergeRefs.size() != 1)
        {
            p.Why = c.MergeRefs.size() > 1 ? bk + "merge" : std::string(); // several: an octopus or a refusal
            return p;
        }
    }
    else if (branch == "HEAD" || branch.compare(0, 5, "refs/") == 0 || branch.compare(0, 6, "heads/") == 0 ||
             branch.compare(0, 5, "tags/") == 0 || branch.compare(0, 8, "remotes/") == 0 || !SalGitPullPlainBranch(branch))
        return p;
    // the values Git accepts; anything else is left to the pull itself
    auto isBool = [](const std::string& v)
    { return v.empty() || SalGitConfigBool(v) != -1; };
    std::string rebaseCfg = ask == sgpaRebase ? std::string("true") : ask == sgpaMerge ? std::string("false")
                                                                    : (!c.BranchRebase.empty() ? c.BranchRebase : c.PullRebase);
    if (!isBool(rebaseCfg) && rebaseCfg != "merges" && rebaseCfg != "m")
    {
        p.Why = !c.BranchRebase.empty() ? bk + "rebase" : "pull.rebase"; // interactive: the pull's own editor
        return p;
    }
    if (!isBool(c.PullFf) && c.PullFf != "only")
    {
        p.Why = "pull.ff";
        return p;
    }
    if (!isBool(c.PullAutoStash))
    {
        p.Why = "pull.autostash";
        return p;
    }
    if (!isBool(c.RebaseAutoStash))
    {
        p.Why = "rebase.autostash";
        return p;
    }
    if (ask == sgpaConfig && rebaseCfg.empty() && c.PullFf.empty())
    {
        p.Why = "pull.rebase"; // Git asks how to reconcile divergent branches itself
        return p;
    }
    p.RebasePath = SalGitConfigBool(rebaseCfg) == 1 || rebaseCfg == "merges" || rebaseCfg == "m";
    p.RebaseKind = ask != sgpaRebase && (rebaseCfg == "merges" || rebaseCfg == "m") ? "--rebase-merges" : "";
    p.FfOnly = ask == sgpaFfOnly || (ask == sgpaConfig && c.PullFf == "only");
    int ff = c.PullFf == "only" ? 2 : c.PullFf.empty() ? -2 : SalGitConfigBool(c.PullFf);
    p.MergeFf = ask == sgpaFfOnly ? "--ff-only" : ff == 2 ? (ask == sgpaMerge ? "--ff" : "--ff-only") : ff == 0 ? "--no-ff" : ff == 1 ? "--ff" : "";
    if (!c.PullAutoStash.empty())
        p.AsRebase = p.AsMerge = SalGitConfigBool(c.PullAutoStash) == 1 ? "--autostash" : "--no-autostash";
    else
        p.AsRebase = SalGitConfigBool(c.RebaseAutoStash) == 1 ? "--autostash" : "--no-autostash";
    // a rebase of a dirty tree without an autostash: the pull refuses before it fetches
    if (p.RebasePath && p.AsRebase == "--no-autostash" && c.DirtyTracked)
    {
        p = CSalGitPullPlan();
        return p;
    }
    p.TwoSteps = true;
    p.FetchRemote = fetchRemote;
    p.FetchBranch = branch;
    if (p.RebasePath)
        p.ForkRef = !branch.empty() ? "refs/remotes/" + fetchRemote + "/" + branch : c.Upstream;
    return p;
}

// GIT_REFLOG_ACTION of both steps: what the pull would write ("pull " + its arguments)
inline std::string SalGitPullReflogAction(const std::vector<std::string>& pullArgs)
{
    std::string a = "pull";
    for (size_t i = 1; i < pullArgs.size(); i++)
        a += " " + pullArgs[i];
    return a;
}

// step A: pull's own fetch child
inline std::vector<std::string> SalGitPullStepA(const CSalGitPullPlan& p)
{
    std::vector<std::string> a = {"fetch", "--update-head-ok", "--progress", "--end-of-options", p.FetchRemote};
    if (!p.FetchBranch.empty())
        a.push_back(p.FetchBranch);
    return a;
}

// step B after the fetch: 'mh' = FETCH_HEAD's commit, 'canFf' = HEAD is an ancestor of it,
// 'forkPoint' = the fork point read before step A ("" = none), 'forkInMh' = it is an ancestor of
// 'mh'. A fast-forward-only pull of diverged branches runs the merge too: it fails as the pull
// does (the only difference: the merge writes ORIG_HEAD, research §1 (*)).
inline std::vector<std::string> SalGitPullStepB(const CSalGitPullPlan& p, const std::string& mh, bool canFf, const std::string& forkPoint, bool forkInMh)
{
    std::vector<std::string> a;
    auto add = [&](const std::string& s)
    {
        if (!s.empty())
            a.push_back(s);
    };
    if (p.RebasePath && !(p.FfOnly || canFf))
    {
        add("rebase");
        add(p.RebaseKind);
        add(p.AsRebase);
        add("--onto");
        add(mh);
        add(!forkPoint.empty() && !forkInMh ? forkPoint : mh);
        return a;
    }
    add("merge");
    add("--progress");
    add("--no-edit");
    if (p.RebasePath)
    {
        add("--ff-only");
        add(p.AsRebase);
    }
    else
    {
        add(p.MergeFf);
        add(p.AsMerge);
    }
    add("FETCH_HEAD");
    return a;
}

// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later
//
// gcprogress.cpp - feature 451: the run of an operation, its progress window, the strip at the
// bottom of the Git window and the taskbar button (contracts/progress-window.md,
// contracts/git-steps.md).

#include "precomp.h"
#include "gcsignin.h"
#include "gcframe.h"
#include "gccmds.h"
#include "gcops.h"
#include "gcprogress.h"
#include <oleacc.h>
#include <uxtheme.h>
#include <vssym32.h>
#include <shobjidl.h>

// ---------------------------------------------------------------------------
// CGcOpRun

void CGcOpRun::SetSteps(const std::vector<CGcRunStep>& steps)
{
    std::lock_guard<std::mutex> g(Lock);
    Snap.Steps = steps;
    ErrIsMessage.clear();
    for (const CGcRunStep& s : steps)
        ErrIsMessage.push_back(s.ErrIsMessage);
    Snap.Gen++;
}

void CGcOpRun::BeginStep(int step, const std::string& command)
{
    std::lock_guard<std::mutex> g(Lock);
    if (step < 0 || step >= (int)Snap.Steps.size())
        return;
    Snap.Current = step;
    Snap.Steps[step].State = gssRunning;
    Snap.Line = CSalGitProgressLine();
    Snap.LastOutput = 0;
    Snap.StepStart = GetTickCount64();
    // a series of write steps counts as one for the note (review 451 round 3: it went away and came
    // back between a merge and the stash pop)
    if (Snap.Steps[step].Class != gccWrite)
        Snap.WriteSince = 0;
    else if (Snap.WriteSince == 0)
        Snap.WriteSince = Snap.StepStart;
    Snap.HooksExist = false;
    Out.AddCommand("> " + command);
    Snap.OutGen++;
    Snap.Gen++;
}

void CGcOpRun::EndStep(int step, CGcStepState state)
{
    std::lock_guard<std::mutex> g(Lock);
    if (step < 0 || step >= (int)Snap.Steps.size())
        return;
    Snap.Steps[step].State = state;
    Snap.Next = (std::max)(Snap.Next, step + 1); // every step ends here, run or not
    Snap.Gen++;
}

void CGcOpRun::SetHooksExist(bool e)
{
    std::lock_guard<std::mutex> g(Lock);
    Snap.HooksExist = e;
    Snap.Gen++;
}

void CGcOpRun::Output(const std::string& piece, bool cr, bool err)
{
    // 457 (FR-001): a line about the plug-in's internal programs never reaches the output or Copy
    if (SalGitIsInternalLine(piece))
        return;
    std::lock_guard<std::mutex> g(Lock);
    bool errIsMessage = Snap.Current >= 0 && Snap.Current < (int)ErrIsMessage.size() && ErrIsMessage[Snap.Current];
    Out.Add(piece, cr, err, errIsMessage);
    Snap.LastOutput = GetTickCount64();
    // (458 review round 16: Git's exact form only; 510: Git LFS's meters come on stdout - the only stdout
    // lines that count)
    CSalGitProgressLine p = SalGitProgressForStatusStream(piece, err);
    if (p.IsProgress)
        Snap.Line = p;
    Snap.OutGen++;
    Snap.Gen++;
}

void CGcOpRun::Attach(CGcRun& run, int step)
{
    CGcClass cls = gccWrite;
    {
        std::lock_guard<std::mutex> g(Lock);
        if (step >= 0 && step < (int)Snap.Steps.size())
            cls = Snap.Steps[step].Class;
    }
    run.Cancel = cls == gccWrite ? nullptr : Cancel.get(); // D3: a local write is never killed
    run.Watch = Watch;
    CGcOpRun* self = this; // the worker keeps the run alive while GcRun runs
    run.OnOutput = [self](const std::string& piece, bool cr, bool err)
    { self->Output(piece, cr, err); };
}

CGcRunSnap CGcOpRun::Read() const
{
    std::lock_guard<std::mutex> g(Lock);
    return Snap;
}

std::vector<std::string> CGcOpRun::OutputLines(long long* firstMessage, bool* hasMessage) const
{
    std::lock_guard<std::mutex> g(Lock);
    if (firstMessage != nullptr)
        *firstMessage = Out.FirstMessageIndex();
    if (hasMessage != nullptr)
        *hasMessage = Out.HasMessage;
    return std::vector<std::string>(Out.Get().begin(), Out.Get().end());
}

std::string CGcOpRun::OutputText() const
{
    std::lock_guard<std::mutex> g(Lock);
    return Out.Text();
}

unsigned CGcOpRun::OutputGen() const
{
    std::lock_guard<std::mutex> g(Lock);
    return Snap.OutGen;
}

bool CGcOpRun::CanCancel() const
{
    if (State != sgrsRunning || Cancel->IsCancelled())
        return false;
    std::lock_guard<std::mutex> g(Lock);
    // between two steps the next one decides: a write step about to start is not cancelled (review
    // 451: Cancel stayed on after the fetch while step B was prepared, then the merge ran anyway);
    // the next is the one after the last ended step - a failed Prepare or a skipped step never
    // became Current (review 451 round 2, N9)
    int i = Snap.Current;
    if (i < 0 || i >= (int)Snap.Steps.size() || Snap.Steps[i].State != gssRunning)
        i = Snap.Next;
    return i < (int)Snap.Steps.size() && Snap.Steps[i].Class != gccWrite;
}

// ---------------------------------------------------------------------------
// steps, icons, names

static std::wstring GcPwArgAfterEnd(const std::vector<std::wstring>& args, int n)
{
    // the n-th argument after "--end-of-options", else the n-th argument that is no option
    // after the subcommand (or its sub-subcommand)
    for (size_t i = 0; i < args.size(); i++)
        if (args[i] == L"--end-of-options")
            return i + 1 + n < args.size() ? args[i + 1 + n] : std::wstring();
    int k = -1;
    for (size_t i = 1; i < args.size(); i++)
        if (!args[i].empty() && args[i][0] != L'-')
            if (++k == n)
                return args[i];
    return std::wstring();
}

static std::wstring GcPwShortRef(const std::string& ref)
{
    static const char* pre[] = {"refs/heads/", "refs/remotes/", "refs/tags/"};
    for (const char* p : pre)
        if (ref.compare(0, strlen(p), p) == 0)
            return GcW(ref.substr(strlen(p)));
    return GcW(ref);
}

CGcRunStep GcMakeRunStep(const std::vector<std::wstring>& args, CGcClass jobClass, const CGcTabRepo* repo, int opId)
{
    CGcRunStep s;
    std::vector<std::string> u8;
    for (const std::wstring& a : args)
        u8.push_back(GcU8(a));
    s.Kind = SalGitStepKindOf(u8);
    if (jobClass == gccWrite)
        s.Class = gccWrite;
    else if (jobClass == gccRead)
        s.Class = gccRead;
    else
        s.Class = SalGitStepIsNetwork(s.Kind) ? gccNetwork : gccWrite;
    std::wstring head = repo != nullptr && !repo->HeadBranch.empty() ? GcW(repo->HeadBranch) : L"HEAD";
    std::wstring upstream = repo != nullptr && !repo->Upstream.empty() ? GcPwShortRef(repo->Upstream) : std::wstring();
    switch (s.Kind)
    {
    case sgstStashPush:
        s.Title = GcStr(IDS_PW_ST_STASH);
        break;
    case sgstStashPop:
        s.Title = GcStr(IDS_PW_ST_UNSTASH);
        break;
    case sgstFetch:
    {
        bool all = std::find(args.begin(), args.end(), L"--all") != args.end();
        std::wstring remote = all ? GcStr(IDS_PW_ALLREMOTES) : GcPwArgAfterEnd(args, 0);
        if (remote.empty())
            remote = upstream.empty() ? L"origin" : upstream.substr(0, upstream.find(L'/'));
        s.Title = GcFormatStr(opId == IDS_OP_PULL ? IDS_PW_ST_DOWNLOAD : IDS_PW_ST_FETCH, remote.c_str());
        s.Remote = remote;
        if (!all)
            s.Target = GcPwArgAfterEnd(args, 1); // the branch fetched (a pull's step A), "" = the default
        break;
    }
    case sgstPull:
    {
        // the remote and branch the pull names, else the upstream (UX review 451 round 3: a pull from
        // the Pull dialog's other remote was shown as the upstream's)
        std::wstring remote = GcPwArgAfterEnd(args, 0), branch = GcPwArgAfterEnd(args, 1);
        std::wstring from = upstream.empty() ? std::wstring(L"origin") : upstream;
        if (!remote.empty())
        {
            from = !branch.empty() ? remote + L"/" + branch : upstream.compare(0, remote.size() + 1, remote + L"/") == 0 ? upstream
                                                                                                                         : remote;
            s.Remote = remote;
            s.Target = branch;
        }
        s.Title = GcFormatStr(IDS_PW_ST_PULL1, from.c_str(), head.c_str());
        break;
    }
    case sgstPush:
    {
        std::wstring remote = GcPwArgAfterEnd(args, 0), what = GcPwArgAfterEnd(args, 1);
        // the subject's parts (round 3: a tag push was shown as the branch's); a push that names no
        // remote goes where Git pushes it, and NewRun keeps that subject (rounds 4-5)
        s.Remote = remote;
        if (!what.empty())
            s.Target = what;
        if (remote.empty())
        {
            // where Git pushes (pushRemote / pushDefault / push.default - review 451 rounds 5-6)
            std::string pr, pb;
            if (repo != nullptr && SalGitPushDest(repo->HeadBranch, repo->Push, repo->PushRemote, &pr, &pb))
                remote = GcW(pr);
            else
                remote = upstream.find(L'/') != std::wstring::npos ? upstream.substr(0, upstream.find(L'/')) : std::wstring(L"origin");
        }
        // the title in short names (round 5: "Push refs/heads/main:refs/heads/main", a delete
        // ":refs/tags/v1" read as a push)
        std::wstring src = what, dst;
        if (!src.empty() && src[0] == L'+')
            src.erase(0, 1);
        size_t colon = src.find(L':');
        if (colon != std::wstring::npos)
        {
            dst = GcPwShortRef(GcU8(src.substr(colon + 1)));
            src = src.substr(0, colon);
        }
        if (colon != std::wstring::npos && src.empty() && !dst.empty())
        {
            s.Title = GcFormatStr(IDS_PW_ST_PUSHDELETE, dst.c_str(), remote.c_str());
            break;
        }
        src = src.empty() ? head : GcPwShortRef(GcU8(src));
        std::wstring to = !dst.empty() && dst != src ? remote + L"/" + dst : remote;
        s.Title = GcFormatStr(IDS_PW_ST_PUSH, src.c_str(), to.c_str());
        break;
    }
    case sgstCommit:
        s.Title = GcFormatStr(IDS_PW_ST_COMMIT, head.c_str());
        s.ErrIsMessage = true; // only hooks and warnings print to stderr
        break;
    case sgstAdd:
        s.Title = GcStr(IDS_PW_ST_STAGE);
        break;
    case sgstCheckout:
    {
        std::wstring to = GcPwArgAfterEnd(args, 0);
        for (size_t i = args.size(); i-- > 1;)
            if (!args[i].empty() && args[i][0] != L'-')
            {
                to = args[i];
                break;
            }
        s.Target = to;
        s.Title = GcFormatStr(IDS_PW_ST_CHECKOUT, to.c_str());
        break;
    }
    case sgstMerge:
    {
        std::wstring what = args.empty() ? std::wstring() : args.back();
        bool ffOnly = std::find(args.begin(), args.end(), L"--ff-only") != args.end();
        s.Title = ffOnly ? GcFormatStr(IDS_PW_ST_FF, head.c_str(), what.c_str()) : GcFormatStr(IDS_PW_ST_MERGE, what.c_str(), head.c_str());
        break;
    }
    case sgstRebase:
    {
        std::wstring onto = args.empty() ? std::wstring() : args.back();
        s.Title = GcFormatStr(IDS_PW_ST_REBASE, head.c_str(), onto.c_str());
        break;
    }
    case sgstLfsFetch:
    case sgstLfsPull:
        s.Title = GcStr(IDS_PW_ST_LFSDOWN);
        break;
    case sgstLfsPush:
        s.Title = GcStr(IDS_PW_ST_LFSUP);
        break;
    case sgstLfsPrune:
        s.Title = GcStr(IDS_PW_ST_LFSPRUNE);
        break;
    case sgstSubmoduleUpdate:
        s.Title = GcStr(IDS_PW_ST_SUBMOD);
        break;
    case sgstClone:
        s.Title = GcFormatStr(IDS_PW_ST_CLONE, (args.empty() ? std::wstring() : args.back()).c_str());
        break;
    default:
    {
        std::wstring sub;
        for (const std::wstring& a : args)
            if (!a.empty() && a[0] != L'-')
            {
                sub = a;
                break;
            }
        s.Title = GcFormatStr(IDS_PW_ST_GIT, sub.c_str());
        break;
    }
    }
    return s;
}

int GcOpIcon(int opId)
{
    switch (opId)
    {
    case IDS_OP_FETCH:
        return IDR_GCI_FETCH;
    case IDS_OP_PULL:
    case IDS_OP_LFS:
        return IDR_GCI_PULL;
    case IDS_OP_PUSH:
    case IDS_OP_DELETEBRANCH:
        return IDR_GCI_PUSH;
    case IDS_OP_COMMIT:
        return IDR_GCI_COMMIT;
    case IDS_OP_CHECKOUT:
        return IDR_GCI_CHECKOUT;
    case IDS_OP_STASH:
    case IDS_OP_STASHAPPLY:
    case IDS_OP_STASHDROP:
        return IDR_GCI_STASH;
    case IDS_OP_TAG:
    case IDS_OP_DELETETAG:
        return IDR_GCI_TAG;
    case IDS_OP_BRANCH:
    case IDS_OP_RENAMEBRANCH:
        return IDR_GCI_BRANCH;
    case IDS_OP_MERGE:
    case IDS_OP_REBASE:
    case IDS_OP_CHERRYPICK:
    case IDS_OP_REVERT:
    case IDS_OP_CONTINUE:
    case IDS_OP_ABORT:
    case IDS_OP_RESOLVE:
        return IDR_GCI_MERGE;
    case IDS_OP_REFRESH:
        return IDR_GCI_REFRESH;
    case IDS_OP_UNDO:
        return IDR_GCI_HISTORY;
    }
    return IDR_GCI_REPO;
}

std::wstring GcOpHeading(int opId)
{
    return GcStr(opId);
}

// the phase line of a progress line of Git (D7)
static std::wstring GcPwPhaseText(const CSalGitProgressLine& l)
{
    int id = 0;
    switch (l.Phase)
    {
    case sgphEnumerating:
        id = IDS_PW_PH_ENUM;
        break;
    case sgphCounting:
        id = IDS_PW_PH_COUNT;
        break;
    case sgphCompressing:
        id = IDS_PW_PH_COMPRESS;
        break;
    case sgphWriting:
        id = IDS_PW_PH_UPLOAD;
        break;
    case sgphReceiving:
        id = IDS_PW_PH_DOWNLOAD;
        break;
    case sgphResolving:
        id = IDS_PW_PH_RESOLVE;
        break;
    case sgphUnpacking:
        id = IDS_PW_PH_UNPACK;
        break;
    case sgphChecking:
        id = IDS_PW_PH_CHECK;
        break;
    case sgphUpdating:
        id = IDS_PW_PH_UPDATE;
        break;
    case sgphFiltering:
        id = IDS_PW_PH_FILTER;
        break;
    case sgphLfsUpload:
        id = IDS_PW_PH_LFSUP;
        break;
    case sgphLfsDownload:
        id = IDS_PW_PH_LFSDOWN;
        break;
    case sgphLfsCheckout:
        id = IDS_PW_PH_LFSCHECKOUT;
        break;
    case sgphRefreshing:
        id = IDS_PW_PH_REFRESH;
        break;
    case sgphRebasing:
        id = IDS_PW_PH_REBASECOMMITS;
        break;
    default:
        break;
    }
    std::wstring name = id != 0 ? GcStr(id) : GcW(l.Name);
    return l.Server ? GcFormatStr(IDS_PW_SERVER, name.c_str()) : name;
}

// a count with the user's digit grouping ("1,503")
static std::wstring GcPwNumber(long long v)
{
    std::wstring digits = std::to_wstring(v < 0 ? 0 : v);
    WCHAR sep[8] = L",";
    GetLocaleInfoEx(LOCALE_NAME_USER_DEFAULT, LOCALE_STHOUSAND, sep, 8);
    std::wstring r;
    int n = (int)digits.size();
    for (int i = 0; i < n; i++)
    {
        r += digits[i];
        if ((n - i - 1) % 3 == 0 && i + 1 < n)
            r += sep;
    }
    return r;
}

static std::wstring GcPwElapsed(unsigned long long ms)
{
    return GcW(SalGitFormatElapsed(ms));
}

// the phase line while the run runs (D7, S5, S17)
static std::wstring GcPwPhase(const CGcOpRun& run, const CGcRunSnap& s, HWND waitWindow, unsigned long long now, int* percent)
{
    *percent = -1;
    int cur = s.Current;
    const CGcRunStep* st = cur >= 0 && cur < (int)s.Steps.size() ? &s.Steps[cur] : nullptr;
    if (run.State == sgrsStopping)
    {
        if (now - run.StopTick >= 5000)
            return GcStr(IDS_PW_NOTSTOPPED);
        if (st != nullptr && st->Restores)
            return GcStr(IDS_PW_RESTORING);
        return GcStr(IDS_PW_STOPPING);
    }
    if (waitWindow != NULL)
        return GcStr(IDS_PW_WAITWND);
    if (run.WaitingBg) // 461 FR-024: the tab's background fetch ends first
        return GcStr(IDS_PW_WAITBG);
    if (s.Line.IsProgress)
    {
        *percent = s.Line.Percent;
        return GcPwPhaseText(s.Line);
    }
    if (st == nullptr)
        return GcStr(IDS_PW_PH_WORKING);
    // a pull in one step (not cancelled: a write step) contacts the remote first too - "Merging..."
    // before Git said anything was wrong (probe 451, PULL-ONE-STEP)
    if (st->Class != gccWrite || (st->Kind == sgstPull && s.LastOutput == 0))
        // no host or remote name known (a remote helper's address): no name is made up (UX review 451)
        return run.Contact.empty() ? GcStr(IDS_PW_CONTACT_ANY) : GcFormatStr(IDS_PW_CONTACT, run.Contact.c_str());
    unsigned long long quiet = now - (s.LastOutput != 0 ? s.LastOutput : s.StepStart);
    if (s.HooksExist && quiet >= 1000)
        return GcStr(IDS_PW_PH_HOOKS);
    switch (st->Kind)
    {
    case sgstCommit:
        return GcStr(IDS_PW_PH_COMMITTING);
    case sgstCheckout:
        return GcFormatStr(IDS_PW_PH_CHECKINGOUT, st->Target.c_str());
    case sgstMerge:
    case sgstPull:
        return GcStr(IDS_PW_PH_MERGING);
    case sgstRebase:
        return GcStr(IDS_PW_PH_REBASING);
    case sgstStashPush:
        return GcStr(IDS_PW_PH_STASHING);
    case sgstStashPop:
        return GcStr(IDS_PW_PH_UNSTASHING);
    default:
        return GcStr(IDS_PW_PH_WORKING);
    }
}

// the detail line: counts, amount, speed - or the silence note (M2)
static std::wstring GcPwDetail(const CGcOpRun& run, const CGcRunSnap& s, unsigned long long now)
{
    unsigned long long last = s.LastOutput != 0 ? s.LastOutput : s.StepStart;
    unsigned long long quiet = SalGitSilence(now, last, run.State);
    if (quiet != 0)
        return GcFormatStr(IDS_PW_SILENT, GcPwElapsed(quiet).c_str());
    if (!s.Line.IsProgress)
        return std::wstring();
    std::wstring d;
    if (s.Line.Done >= 0 && s.Line.Total >= 0)
        d = GcFormatStr(IDS_PW_COUNT, GcPwNumber(s.Line.Done).c_str(), GcPwNumber(s.Line.Total).c_str());
    else if (s.Line.Done >= 0)
        d = GcPwNumber(s.Line.Done);
    if (!s.Line.Amount.empty())
        d += (d.empty() ? L"" : L" \x00B7 ") + GcW(s.Line.Amount);
    if (!s.Line.Rate.empty())
        d += (d.empty() ? L"" : L" \x00B7 ") + GcW(s.Line.Rate);
    return d;
}

// 503 (FR-004 - FR-006): the run's phase, bar and detail at a readable pace - one value for the
// window, the strip and the taskbar: a phase stays 0.8 s, the numbers change four times a second at
// most, the bar never goes back within a step; stopping and a wait at once
void GcRunPace(CGcOpRun& r, unsigned long long now)
{
    if (SalGitRunEnded(r.State))
        return;
    CGcRunSnap s = r.Read();
    HWND wait = r.Wnd != nullptr ? r.Wnd->WaitWindow : NULL;
    int pct = -1;
    std::wstring phase = GcPwPhase(r, s, wait, now, &pct);
    bool stopping = r.State == sgrsStopping;
    bool urgent = stopping || wait != NULL || r.WaitingBg;
    int bar = r.Bar.Feed(s.Current, s.Line.IsProgress ? s.Line.Phase : sgphNone, s.Line.Server, pct, stopping);
    r.ShownPhase.Feed(phase, now, SALGIT_PHASE_DWELL_MS, urgent);
    // (the bar's mode - activity or a value - changes at once: only a new step or stopping does it)
    bool mode = r.ShownPct.Has && (bar < 0) != (r.ShownPct.Shown < 0);
    r.ShownPct.Feed(bar, now, SALGIT_NUMBER_PACE_MS, urgent || mode);
    r.ShownDetail.Feed(GcPwDetail(r, s, now), now, SALGIT_NUMBER_PACE_MS, urgent);
}

static std::wstring GcPwStateWord(CGcStepState s)
{
    switch (s)
    {
    case gssDone:
        return GcStr(IDS_PW_SW_DONE);
    case gssRunning:
        return GcStr(IDS_PW_SW_RUNNING);
    case gssFailed:
        return GcStr(IDS_PW_SW_FAILED);
    case gssSkipped:
        return GcStr(IDS_PW_SW_SKIPPED);
    case gssStopped:
        return GcStr(IDS_PW_SW_STOPPED);
    default:
        return GcStr(IDS_PW_SW_PENDING);
    }
}

// what the end left (IDS_PW_OUT_*): a cancelled run's outcome, a failed clone's removed folder (458
// review round 3, B: the clone's question was cancelled, the run failed - the outcome was shown only
// for a cancelled run); "" = none
static std::wstring GcPwOutcome(const CGcOpRun& run)
{
    if ((run.State != sgrsCancelled && run.State != sgrsFailed) || run.OutcomeId == 0)
        return std::wstring();
    return GcFormatStr(run.OutcomeId, run.OutcomeArg.c_str()) + (run.OutcomeRestored ? L"\r\n" + GcStr(IDS_PW_OUT_RESTORED) : std::wstring());
}

// the note line: why Cancel is off while running; the kept stash or the outcome after the end;
// '*warnAt' (optional): where the part marked with the Warning icon starts (npos = none)
static std::wstring GcPwNote(const CGcOpRun& run, const CGcRunSnap& s, int* icon, size_t* warnAt = nullptr)
{
    *icon = IDR_GCI_INFO;
    if (warnAt != nullptr)
        *warnAt = std::wstring::npos;
    if (!SalGitRunEnded(run.State))
    {
        if (run.State != sgrsRunning)
            return std::wstring();
        // the step Cancel decides by (CanCancel): the running one, else the next (review 451 round 3:
        // the note stayed while Cancel was on again for the coming fetch)
        int cur = s.Current;
        if (cur < 0 || cur >= (int)s.Steps.size() || s.Steps[cur].State != gssRunning)
            cur = s.Next;
        if (cur >= (int)s.Steps.size() || s.Steps[cur].Class != gccWrite)
            return std::wstring();
        const CGcRunStep& st = s.Steps[cur];
        // only writing that lasts: a quick fast-forward's note would flash, and a band kept empty for
        // it looked unfinished (UX review 451 R2); a series of write steps counts as one
        if (s.WriteSince == 0 || GetTickCount64() - s.WriteSince < 1000)
            return std::wstring();
        if (st.NoCancelId != 0)
            return GcFormatStr(st.NoCancelId, st.NoCancelArg.c_str());
        return GcStr(s.Steps.size() >= 2 ? IDS_PW_NOCANCEL : IDS_PW_NOCANCEL1);
    }
    // a failure: its reason in the text colour, under the heading's Error icon (no second one,
    // UX review 451 R1); the context stays on the sub-line; a kept stash follows on its own line,
    // which WM_DRAWITEM marks with the Warning icon
    std::wstring kept = run.StashKept.empty() ? std::wstring() : GcFormatStr(IDS_PW_STASHKEPT, run.StashKept.c_str());
    // 458 (R2-5): a password the user asked to remember (or a refused mark) the store did not take
    if (!run.NotRemembered.empty())
        kept = run.NotRemembered + (kept.empty() ? std::wstring() : L"\r\n" + kept);
    std::wstring outcome = GcPwOutcome(run);
    // 507: the tags a push with the branch's tags created - the first ten by name, the rest counted
    std::wstring tags;
    if (!run.TagsPushed.empty())
    {
        size_t n = run.TagsPushed.size(), shown = (std::min)(n, (size_t)10);
        std::wstring list;
        for (size_t i = 0; i < shown; i++)
            list += (i > 0 ? L", " : L"") + run.TagsPushed[i];
        if (n > shown)
            list = GcFormatStr(IDS_PW_TAGSMORE, list.c_str(), (int)(n - shown));
        tags = GcFormatStr(IDS_PW_TAGSPUSHED, list.c_str());
    }
    if (run.State == sgrsFailed && !run.Headline.empty())
    {
        *icon = 0;
        // (review 507 S2: what did land follows the reason the push failed)
        std::wstring note = run.Headline + (tags.empty() ? std::wstring() : L"\r\n" + tags) +
                            (outcome.empty() ? std::wstring() : L"\r\n" + outcome);
        if (!kept.empty())
        {
            note += L"\r\n";
            if (warnAt != nullptr)
                *warnAt = note.size();
            note += kept;
        }
        return note;
    }
    if (run.State != sgrsSucceeded)
        tags.clear(); // (a failure without a headline: the note stays as before 507)
    // (review 507 round 2 S1: the tags a success pushed lead with the outcome, also above a kept note)
    if (!tags.empty())
        outcome = outcome.empty() ? tags : outcome + L"\r\n" + tags;
    if (!kept.empty())
    {
        if (outcome.empty())
        {
            *icon = IDR_GCI_WARNING;
            return kept;
        }
        // (review round 3: the outcome under the Info icon, the kept stash under the Warning icon)
        std::wstring note = outcome + L"\r\n";
        if (warnAt != nullptr)
            *warnAt = note.size();
        return note + kept;
    }
    // an outcome of the operation itself wins over the message note as before 507; only the tags
    // (when they are all of 'outcome') are followed by it
    if (!outcome.empty() && outcome != tags)
        return outcome;
    if (run.State == sgrsSucceeded && run.HasMessage)
    {
        // a local operation has no remote: only a hook can have sent it
        bool network = false;
        for (const CGcRunStep& st : s.Steps)
            network = network || st.Class == gccNetwork;
        std::wstring msg = GcStr(network ? IDS_PW_MESSAGE : IDS_PW_MESSAGE_HOOK);
        return tags.empty() ? msg : tags + L"\r\n" + msg;
    }
    if (!tags.empty())
        return tags;
    // 461 FR-014: why a success stayed open
    if (run.State == sgrsSucceeded && run.Kept)
        return GcStr(run.Asked ? IDS_PW_KEPT_ASKED : IDS_PW_KEPT_OPTION);
    return std::wstring();
}

static std::wstring GcPwHeading(const CGcOpRun& run)
{
    switch (run.State)
    {
    case sgrsStopping:
        return GcStr(IDS_PW_CANCELLING);
    case sgrsSucceeded:
        return GcFormatStr(IDS_PW_DONE, run.Name.c_str());
    case sgrsCancelled:
        return GcFormatStr(IDS_P_CANCELLED, run.Name.c_str());
    case sgrsFailed:
        return GcFormatStr(IDS_P_FAILED, run.Name.c_str());
    default:
        return GcFormatStr(IDS_ST_RUNNING, run.Name.c_str());
    }
}

static int GcPwHeadingIcon(const CGcOpRun& run)
{
    switch (run.State)
    {
    case sgrsSucceeded:
        return IDR_GCI_SUCCESS;
    case sgrsFailed:
        return IDR_GCI_ERROR;
    default: // (a cancelled run keeps the operation's icon, painted in Text2: the Info icon is the note's)
        return run.IconId != 0 ? run.IconId : IDR_GCI_REPO;
    }
}

// the context line: "work · main → origin"; a clone: the folder it creates, its end kept by the
// path ellipsis (UX review 451 R3: "address → folder" lost the folder to the ellipsis; the address
// is the output's first line); the whole text is the line's tooltip
static std::wstring GcPwSubLine(const CGcOpRun& run)
{
    if (run.TabId == 0 && !run.Target.empty())
        return run.Target;
    return run.Repo + (run.Subject.empty() ? std::wstring() : L" \x00B7 " + run.Subject);
}

// a status icon as the strip and the tab mark paint it: tinted in the banner's colour (UX review
// 451 R7: one failure looked different in the window and in the strip)
static void GcPwDrawStatusIcon(HDC dc, int icon, int x, int y, int sz)
{
    const CGcPalette& p = GcPal();
    if (p.HC())
    {
        GcDrawIconTinted(dc, icon, x, y, sz, GetSysColor(COLOR_BTNTEXT));
        return;
    }
    int kind = icon == IDR_GCI_ERROR ? gbkError : icon == IDR_GCI_WARNING ? gbkWarning
                                              : icon == IDR_GCI_SUCCESS   ? gbkSuccess
                                              : icon == IDR_GCI_INFO      ? gbkInfo
                                                                          : -1;
    if (kind < 0)
        GcDrawIcon(dc, icon, x, y, sz);
    else
        GcDrawIconTinted(dc, icon, x, y, sz, p.BannerIcon[kind]);
}

// ---------------------------------------------------------------------------
// screen readers: a notification of UI Automation (M1; the text is announced, the control keeps
// its own short text); loaded on use - Windows 10 1709 and later have it

typedef HRESULT(WINAPI* FUiaHostProviderFromHwnd)(HWND, IUnknown**);
typedef HRESULT(WINAPI* FUiaRaiseNotificationEvent)(IUnknown*, int, int, BSTR, BSTR);
typedef LRESULT(WINAPI* FUiaReturnRawElementProvider)(HWND, WPARAM, LPARAM, IUnknown*);

static void GcPwNotify(HWND hwnd, const std::wstring& text, bool end)
{
    static HMODULE uia = LoadLibraryExW(L"uiautomationcore.dll", NULL, LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (uia == NULL || hwnd == NULL || text.empty())
        return;
    auto host = (FUiaHostProviderFromHwnd)GetProcAddress(uia, "UiaHostProviderFromHwnd");
    auto raise = (FUiaRaiseNotificationEvent)GetProcAddress(uia, "UiaRaiseNotificationEvent");
    if (host == NULL || raise == NULL)
        return;
    IUnknown* provider = NULL;
    if (FAILED(host(hwnd, &provider)) || provider == NULL)
        return;
    BSTR t = SysAllocString(text.c_str());
    BSTR id = SysAllocString(L"TandemCommander.GitProgress");
    // NotificationKind_ActionCompleted (2) / _Other (4); NotificationProcessing_ImportantMostRecent (1) / _MostRecent (3)
    raise(provider, end ? 2 : 4, end ? 1 : 3, t, id);
    SysFreeString(t);
    SysFreeString(id);
    provider->Release();
}

// ---------------------------------------------------------------------------
// CGcProgressWnd

static void GcPwAppendString(std::vector<WORD>& t, const wchar_t* s)
{
    do
        t.push_back((WORD)*s);
    while (*s++ != 0);
}

CGcProgressWnd* CGcProgressWnd::Create(CGcFrame* frame, std::shared_ptr<CGcOpRun> run)
{
    std::vector<WORD> t;
    t.resize(sizeof(DLGTEMPLATE) / sizeof(WORD), 0);
    DLGTEMPLATE* d = (DLGTEMPLATE*)t.data();
    // 457 (US2): WS_CLIPCHILDREN - the window's own painting (the heading icon, the output's
    // frame) never paints over its controls, which then painted again: the failure window flickered
    d->style = DS_SETFONT | WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_THICKFRAME | WS_CLIPCHILDREN;
    d->dwExtendedStyle = WS_EX_DLGMODALFRAME | WS_EX_CONTROLPARENT;
    d->cx = 300;
    d->cy = 100;
    t.push_back(0); // menu
    t.push_back(0); // class
    GcPwAppendString(t, L"");
    t.push_back((WORD)SalUiDialogPoints(SalUiDpi(frame->HWindow))); // feature 570: the text size of Windows
    GcPwAppendString(t, SAL_UI_FACE);
    if (t.size() % 2)
        t.push_back(0);
    CGcProgressWnd* w = new CGcProgressWnd;
    w->Frame = frame;
    w->Run = run;
    // ui font: the points are those of the text size, the controls get theirs in Layout
    HWND h = CreateDialogIndirectParamW(DLLInstance, (DLGTEMPLATE*)t.data(), frame->HWindow, DlgProc, (LPARAM)w);
    if (h == NULL)
    {
        delete w;
        return nullptr;
    }
    run->Wnd = w;
    return w;
}

static LRESULT CALLBACK GcPwOutputSubclass(HWND h, UINT msg, WPARAM wParam, LPARAM lParam, UINT_PTR, DWORD_PTR)
{
    if (msg == WM_GETDLGCODE)
        return DLGC_WANTARROWS | DLGC_HASSETSEL | DLGC_WANTCHARS; // not DLGC_WANTALLKEYS: Tab, Enter, Esc go to the dialog
    // (its context menu is counted as a modal loop by GcCreateEdit, rule 143)
    if (msg == WM_NCDESTROY)
        RemoveWindowSubclass(h, GcPwOutputSubclass, 1);
    return DefSubclassProc(h, msg, wParam, lParam);
}

// 503 probe seam (contracts/smooth-feedback.md): the paints of the window and its controls
// (TcGit.PwPaint) and those made straight to the screen, not through an off-screen buffer
// (TcGit.PwScreen) - counted on the dialog
static void GcPwCountPaint(HWND dlg, bool screen)
{
    if (dlg == NULL)
        return;
    SetPropW(dlg, L"TcGit.PwPaint", (HANDLE)((INT_PTR)GetPropW(dlg, L"TcGit.PwPaint") + 1));
    if (screen)
        SetPropW(dlg, L"TcGit.PwScreen", (HANDLE)((INT_PTR)GetPropW(dlg, L"TcGit.PwScreen") + 1));
}

// a control painting itself on the screen (the buttons, the output; 503: every control before)
static LRESULT CALLBACK GcPwCountSubclass(HWND h, UINT msg, WPARAM wParam, LPARAM lParam, UINT_PTR, DWORD_PTR)
{
    if (msg == WM_PAINT)
        GcPwCountPaint(GetParent(h), true);
    else if (msg == WM_NCDESTROY)
        RemoveWindowSubclass(h, GcPwCountSubclass, 503);
    return DefSubclassProc(h, msg, wParam, lParam);
}

// 503 (FR-001): a static of the window (a text, a step row, the note) painted off the screen and
// copied whole - it was filled with the background and drawn again straight on the screen, so a text
// changing ten times a second blinked. Its own paint runs into the buffer (WM_PRINTCLIENT: the text,
// or the window's WM_DRAWITEM for an owner-drawn row)
static LRESULT CALLBACK GcPwStaticSubclass(HWND h, UINT msg, WPARAM wParam, LPARAM lParam, UINT_PTR, DWORD_PTR)
{
    switch (msg)
    {
    case WM_ERASEBKGND:
        return 1; // (painted whole in WM_PAINT)
    case WM_PAINT:
    {
        HWND dlg = GetParent(h);
        GcPwCountPaint(dlg, false);
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(h, &ps);
        RECT rc;
        GetClientRect(h, &rc);
        if (rc.right > rc.left && rc.bottom > rc.top)
        {
            CGcBuffer b(h, dc, rc);
            HDC mem = b.DC();
            HBRUSH bg = (HBRUSH)SendMessageW(dlg, WM_CTLCOLORSTATIC, (WPARAM)mem, (LPARAM)h);
            FillRect(mem, &rc, bg != NULL ? bg : GetSysColorBrush(COLOR_BTNFACE));
            DefSubclassProc(h, WM_PRINTCLIENT, (WPARAM)mem, PRF_CLIENT);
        }
        EndPaint(h, &ps);
        return 0;
    }
    case WM_SETTEXT:
    {
        // a static paints its new text at once, straight on the screen: held, the paint is left to
        // WM_PAINT (SetText invalidates it)
        bool vis = (GetWindowLongPtrW(h, GWL_STYLE) & WS_VISIBLE) != 0;
        if (vis)
            DefSubclassProc(h, WM_SETREDRAW, FALSE, 0);
        LRESULT r = DefSubclassProc(h, msg, wParam, lParam);
        if (vis)
        {
            DefSubclassProc(h, WM_SETREDRAW, TRUE, 0);
            InvalidateRect(h, NULL, FALSE);
        }
        return r;
    }
    case WM_NCDESTROY:
        RemoveWindowSubclass(h, GcPwStaticSubclass, 503);
        break;
    }
    return DefSubclassProc(h, msg, wParam, lParam);
}

// the bar stays a progress control (screen readers read its value) but is painted as the strip's
// bar: the accent on the Line track in every theme (UX review 451: the themed bar was green in
// Light and #264F78 on #1A1A1A - about 2:1 - in Dark, unlike the strip's)
static LRESULT CALLBACK GcPwBarSubclass(HWND h, UINT msg, WPARAM wParam, LPARAM lParam, UINT_PTR, DWORD_PTR)
{
    switch (msg)
    {
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT:
    {
        PAINTSTRUCT ps;
        HDC target = BeginPaint(h, &ps);
        RECT rc;
        GetClientRect(h, &rc);
        HWND parent = GetParent(h);
        GcPwCountPaint(parent, false);
        // 503 (FR-001, FR-002): off the screen, copied whole (the track was seen without its fill)
        std::unique_ptr<CGcBuffer> buf(rc.right > rc.left && rc.bottom > rc.top ? new CGcBuffer(h, target, rc) : nullptr);
        HDC dc = buf ? buf->DC() : target;
        HBRUSH bg = (HBRUSH)SendMessageW(parent, WM_CTLCOLORDLG, (WPARAM)dc, (LPARAM)parent);
        FillRect(dc, &rc, bg != NULL ? bg : GetSysColorBrush(COLOR_BTNFACE));
        const CGcPalette& p = GcPal();
        COLORREF track = p.HC() ? p.Text2 : p.Line;
        COLORREF fill = p.HC() ? p.SelFocusBg : p.Accent;
        int rad = (rc.bottom - rc.top) / 2;
        GcRoundRect(dc, rc, rad, track, track, false);
        int w = rc.right - rc.left;
        RECT fr = rc;
        if ((GetWindowLongPtrW(h, GWL_STYLE) & PBS_MARQUEE) != 0)
        {
            int seg = w / 3;
            int pos = (int)((GetTickCount64() / 12) % (unsigned long long)(w + seg)) - seg;
            fr.left = rc.left + (std::max)(0, pos);
            fr.right = rc.left + (std::min)(w, pos + seg);
        }
        else
        {
            int lo = (int)SendMessageW(h, PBM_GETRANGE, TRUE, 0), hi = (int)SendMessageW(h, PBM_GETRANGE, FALSE, 0);
            int pos = (int)SendMessageW(h, PBM_GETPOS, 0, 0);
            fr.right = hi > lo ? rc.left + MulDiv(w, (std::min)((std::max)(pos - lo, 0), hi - lo), hi - lo) : rc.left;
        }
        if (fr.right > fr.left)
            GcRoundRect(dc, fr, rad, fill, fill, false);
        buf.reset(); // (copied to the screen before EndPaint)
        EndPaint(h, &ps);
        return 0;
    }
    case WM_NCDESTROY:
        RemoveWindowSubclass(h, GcPwBarSubclass, 1);
        break;
    }
    return DefSubclassProc(h, msg, wParam, lParam);
}

int CGcProgressWnd::DlgDip(int v) const
{
    // feature 570: like a dialog of a template the window grows whole with its text
    const CGcFonts& f = GcFonts(Dpi, Points);
    return MulDiv(MulDiv(v, (int)Dpi, 96), f.Size, f.Size100);
}

void CGcProgressWnd::CreateControls()
{
    auto make = [&](const wchar_t* cls, DWORD style, int id, DWORD ex = 0)
    {
        return CreateWindowExW(ex, cls, L"", WS_CHILD | WS_VISIBLE | style, 0, 0, 10, 10, Hwnd, (HMENU)(INT_PTR)id, DLLInstance, NULL);
    };
    make(L"STATIC", SS_LEFT | SS_NOPREFIX | SS_ENDELLIPSIS, GC_PW_HEADING);
    make(L"STATIC", SS_LEFT | SS_NOPREFIX | SS_NOTIFY | SS_EDITCONTROL, GC_PW_SUB); // SS_NOTIFY: its tooltip
    for (int i = 0; i < GC_PW_MAXROWS; i++)
        make(L"STATIC", SS_OWNERDRAW | SS_NOPREFIX, GC_PW_STEP0 + i);
    make(L"STATIC", SS_LEFT | SS_NOPREFIX | SS_ENDELLIPSIS, GC_PW_PHASE);
    make(L"STATIC", SS_RIGHT | SS_NOPREFIX, GC_PW_PHASE + 6); // the percent (4518)
    if (HWND bar = make(PROGRESS_CLASSW, PBS_SMOOTH, GC_PW_BAR))
    {
        SetWindowSubclass(bar, GcPwBarSubclass, 1, 0);
        SendMessageW(bar, PBM_SETRANGE32, 0, 100); // (503: once - each set painted the bar again)
    }
    make(L"STATIC", SS_LEFT | SS_NOPREFIX | SS_ENDELLIPSIS, GC_PW_DETAIL);
    make(L"STATIC", SS_RIGHT | SS_NOPREFIX, GC_PW_ELAPSED);
    make(L"STATIC", SS_OWNERDRAW | SS_NOPREFIX, GC_PW_NOTE);
    HWND out = GcCreateEdit(Hwnd, GC_PW_OUTPUT, true, true, std::wstring());
    if (out != NULL)
    {
        // Enter and Esc stay the window's (its default button, Run in Background / Close)
        SetWindowLongPtrW(out, GWL_STYLE, (GetWindowLongPtrW(out, GWL_STYLE) | WS_VSCROLL | ES_AUTOVSCROLL | WS_TABSTOP) & ~(LONG_PTR)ES_WANTRETURN);
        SetWindowSubclass(out, GcPwOutputSubclass, 1, 0);
        ShowWindow(out, SW_HIDE);
    }
    make(L"BUTTON", BS_PUSHBUTTON | WS_TABSTOP, GC_PW_BTN_OUTPUT);
    make(L"BUTTON", BS_PUSHBUTTON | WS_TABSTOP, GC_PW_BTN_COPY);
    make(L"BUTTON", BS_PUSHBUTTON | WS_TABSTOP, GC_PW_BTN_GOTO);
    make(L"BUTTON", BS_DEFPUSHBUTTON | WS_TABSTOP, GC_PW_BTN_CANCEL); // 461: no Run in Background (FR-020)
    make(L"BUTTON", BS_PUSHBUTTON | WS_TABSTOP, GC_PW_BTN_CLOSE);
    make(L"BUTTON", BS_PUSHBUTTON | WS_TABSTOP, GC_PW_BTN_SIGNIN);
    /* read by tools/translate/menukeys.py: the access keys of these buttons must differ (549);
   keep synchronized with the texts below and in SetText()
MENU_TEMPLATE_ITEM ProgressButtons[] =
{
  {MNTT_PB, 0
  {MNTT_IT, IDS_PW_BTN_SHOWOUT
  {MNTT_IT, IDS_PW_BTN_HIDEOUT
  {MNTT_IT, IDS_PW_BTN_COPYOUT
  {MNTT_IT, IDS_PW_BTN_GOTO
  {MNTT_IT, IDS_PW_BTN_SIGNIN
  {MNTT_IT, IDS_PW_BTN_CANCEL
  {MNTT_IT, IDS_PW_BTN_CLOSE
  {MNTT_PE, 0
};
*/
    SetWindowTextW(GetDlgItem(Hwnd, GC_PW_BTN_SIGNIN), GcStr(IDS_PW_BTN_SIGNIN).c_str());
    SetWindowTextW(GetDlgItem(Hwnd, GC_PW_BTN_OUTPUT), GcStr(IDS_PW_BTN_SHOWOUT).c_str());
    SetWindowTextW(GetDlgItem(Hwnd, GC_PW_BTN_COPY), GcStr(IDS_PW_BTN_COPYOUT).c_str());
    SetWindowTextW(GetDlgItem(Hwnd, GC_PW_BTN_GOTO), GcStr(IDS_PW_BTN_GOTO).c_str());
    SetWindowTextW(GetDlgItem(Hwnd, GC_PW_BTN_CANCEL), GcStr(IDS_PW_BTN_CANCEL).c_str());
    SetWindowTextW(GetDlgItem(Hwnd, GC_PW_BTN_CLOSE), GcStr(IDS_PW_BTN_CLOSE).c_str());
    // the tip is owned by the window and destroyed with it
    if (HWND tip = GcCreateTooltip(Hwnd))
    {
        Tip = tip;
        TTTOOLINFOW ti = {sizeof(ti)};
        ti.uFlags = TTF_IDISHWND | TTF_SUBCLASS;
        ti.hwnd = Hwnd;
        // the sub-line's whole text (an ellipsis may hide the end of a long branch, UX review 451 R5)
        ti.uId = (UINT_PTR)GetDlgItem(Hwnd, GC_PW_SUB);
        ti.lpszText = (LPWSTR)L"";
        SendMessageW(tip, TTM_ADDTOOLW, 0, (LPARAM)&ti);
        SendMessageW(tip, TTM_SETMAXTIPWIDTH, 0, DlgDip(480));
    }
    // 503 (FR-001): the statics paint off the screen; the buttons and the output paint themselves
    // (counted for the probe seam - they change rarely: a state, a text, the output)
    for (HWND c = GetWindow(Hwnd, GW_CHILD); c != NULL; c = GetWindow(c, GW_HWNDNEXT))
    {
        WCHAR cls[16];
        if (GetClassNameW(c, cls, 16) > 0 && _wcsicmp(cls, L"Static") == 0)
            SetWindowSubclass(c, GcPwStaticSubclass, 503, 0);
        else if (GetDlgCtrlID(c) != GC_PW_BAR)
            SetWindowSubclass(c, GcPwCountSubclass, 503, 0);
    }
    // the bar is not a tab stop; the tab order: output -> left buttons -> right buttons (N11)
    HWND after = HWND_TOP;
    for (int id : {GC_PW_OUTPUT, GC_PW_BTN_OUTPUT, GC_PW_BTN_COPY, GC_PW_BTN_GOTO, GC_PW_BTN_CANCEL, GC_PW_BTN_CLOSE, GC_PW_BTN_SIGNIN})
    {
        HWND c = GetDlgItem(Hwnd, id);
        if (c != NULL)
        {
            SetWindowPos(c, after, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
            after = c;
        }
    }
}

void CGcProgressWnd::SetText(int id, const std::wstring& text)
{
    auto it = Texts.find(id);
    if (it != Texts.end() && it->second == text)
        return;
    Texts[id] = text;
    HWND c = GetDlgItem(Hwnd, id);
    if (c != NULL)
    {
        SetWindowTextW(c, text.c_str());
        InvalidateRect(c, NULL, TRUE);
    }
}

void CGcProgressWnd::Layout()
{
    if (Hwnd == NULL)
        return;
    Dpi = GetDpiForWindow(Hwnd);
    int want = SalUiDialogPoints((int)Dpi);
    if (Points == 0 || want != WantPoints || Dpi != PointsDpi)
        Points = WantPoints = want, PointsDpi = Dpi;
    RECT work;
    BOOL knownWork = SalUiWorkArea(Hwnd, &work);
    const CGcFonts& f = GcFonts(Dpi, Points);
    CGcRunSnap s = Run->Read();
    bool ended = SalGitRunEnded(Run->State);
    int n = (int)s.Steps.size();
    RowCount = n >= 2 ? (std::min)(n, GC_PW_MAXROWS) : 0;
    int m = DlgDip(12);
    int width = DlgDip(520);
    int cw = width - 2 * m;
    int y = m;
    HDC dc = GetDC(Hwnd);
    auto setFont = [&](int id, HFONT font)
    {
        HWND c = GetDlgItem(Hwnd, id);
        if (c != NULL)
            SendMessageW(c, WM_SETFONT, (WPARAM)font, FALSE);
    };
    bool moved = false; // 457 (US2): something moved, appeared or went - the window paints again
    std::vector<HWND> movedCtl; // 503: ... only what moved or appeared (and the window's background)
    auto place = [&](int id, int x, int yy, int w, int h, bool show)
    {
        HWND c = GetDlgItem(Hwnd, id);
        if (c == NULL)
            return;
        RECT nr = {x, yy, x + w, yy + h};
        auto it = Placed.find(id);
        bool vis = (GetWindowLongPtrW(c, GWL_STYLE) & WS_VISIBLE) != 0; // (its own state: the window may be hidden)
        if (it == Placed.end() || !EqualRect(&it->second, &nr) || vis != show)
        {
            moved = true;
            if (show)
                movedCtl.push_back(c);
            Placed[id] = nr;
            MoveWindow(c, x, yy, w, h, FALSE);
            ShowWindow(c, show ? SW_SHOWNA : SW_HIDE);
        }
    };
    int lineH = f.NormalH + DlgDip(4);
    // heading: the icon (painted) and the bold text
    setFont(GC_PW_HEADING, f.Bold);
    place(GC_PW_HEADING, m + DlgDip(24), y, cw - DlgDip(24), lineH + DlgDip(2), true);
    y += lineH + DlgDip(4);
    // the sub-line: always one line with an ellipsis - a clone's keeps the folder's end (path
    // ellipsis); the whole text is in the output and the copied text (UX review 451: a wrapped
    // address broke inside its words; the failure's reason is the note's now)
    setFont(GC_PW_SUB, f.Normal);
    int subH = lineH;
    if (HWND sh = GetDlgItem(Hwnd, GC_PW_SUB))
    {
        LONG_PTR st = GetWindowLongPtrW(sh, GWL_STYLE) & ~(LONG_PTR)(SS_EDITCONTROL | SS_ELLIPSISMASK);
        SetWindowLongPtrW(sh, GWL_STYLE, st | (Run->TabId == 0 && !Run->Target.empty() ? SS_PATHELLIPSIS : SS_ENDELLIPSIS));
    }
    place(GC_PW_SUB, m + DlgDip(24), y, cw - DlgDip(24), subH, true);
    y += subH + DlgDip(8);
    // the step rows
    for (int i = 0; i < GC_PW_MAXROWS; i++)
    {
        setFont(GC_PW_STEP0 + i, f.Normal);
        place(GC_PW_STEP0 + i, m, y + i * DlgDip(22), cw, DlgDip(22), i < RowCount);
    }
    if (RowCount > 0)
        y += RowCount * DlgDip(22) + DlgDip(8);
    // running: the phase, the bar, the detail; the end: none of them
    int pctW = DlgDip(48);
    setFont(GC_PW_PHASE, f.Normal);
    setFont(GC_PW_PHASE + 6, f.Normal);
    setFont(GC_PW_DETAIL, f.Normal);
    setFont(GC_PW_ELAPSED, f.Normal);
    place(GC_PW_PHASE, m, y, cw - pctW, lineH, !ended);
    place(GC_PW_PHASE + 6, m + cw - pctW, y, pctW, lineH, !ended);
    if (!ended)
        y += lineH + DlgDip(2);
    place(GC_PW_BAR, m, y, cw, DlgDip(6), !ended);
    if (!ended)
        y += DlgDip(6) + DlgDip(6);
    int elW = DlgDip(110);
    place(GC_PW_DETAIL, m, y, cw - elW, lineH, !ended);
    place(GC_PW_ELAPSED, m + cw - elW, y, elW, lineH, !ended);
    if (!ended)
        y += lineH + DlgDip(6);
    // the note: the height of the text it shows now, measured whole (a long path is broken, never
    // cut: DT_EDITCONTROL, UX review 451 R6); Update lays out again when the text changes (a write
    // step's note appears after 1 s, R2)
    setFont(GC_PW_NOTE, f.Normal);
    int noteH = 0;
    {
        int icon;
        LaidNote = GcPwNote(*Run, s, &icon);
        HGDIOBJ of = SelectObject(dc, f.Normal);
        if (!LaidNote.empty())
        {
            RECT tr = {0, 0, cw - DlgDip(24), 0};
            DrawTextW(dc, LaidNote.c_str(), (int)LaidNote.size(), &tr, DT_CALCRECT | DT_WORDBREAK | DT_EDITCONTROL | DT_NOPREFIX);
            noteH = (std::max)(lineH, (int)(tr.bottom - tr.top) + DlgDip(2));
        }
        SelectObject(dc, of);
        // 503 (FR-007): while a run with a write step runs, its note's line is kept from the start -
        // the window never grows when "Cancel is off while ..." comes after 1 s
        if (!ended)
            for (const CGcRunStep& st : s.Steps)
                if (st.Class == gccWrite)
                {
                    noteH = (std::max)(noteH, lineH);
                    break;
                }
    }
    place(GC_PW_NOTE, m, y, cw, noteH, noteH > 0);
    if (noteH > 0)
        y += noteH + DlgDip(6);
    // the output
    HWND out = GetDlgItem(Hwnd, GC_PW_OUTPUT);
    if (out != NULL)
        SendMessageW(out, WM_SETFONT, (WPARAM)f.Mono, FALSE);
    RECT cr;
    GetClientRect(Hwnd, &cr);
    // whole lines of the mono font inside a 1 px frame (painted in WM_PAINT, as the Command Log's
    // output): the last line is never cut in half (UX review 451)
    int monoH = (std::max)(1, f.MonoH);
    int outH = (std::max)(3, (DlgDip(OutputLinesDip) - 2) / monoH) * monoH + 2;
    if (Expanded && knownWork)
    {
        // feature 570: with a large text the output gets fewer lines, the buttons stay on the screen
        RECT fr = {0, 0, 0, 0};
        AdjustWindowRectExForDpi(&fr, (DWORD)GetWindowLongPtrW(Hwnd, GWL_STYLE), FALSE, (DWORD)GetWindowLongPtrW(Hwnd, GWL_EXSTYLE), Dpi);
        int room = (work.bottom - work.top) - (fr.bottom - fr.top) - (y + DlgDip(2) + DlgDip(16) + DlgDip(26) + m);
        outH = (std::min)(outH, (std::max)(3, (room - 2) / monoH) * monoH + 2);
    }
    if (Expanded)
    {
        y += DlgDip(2);
        place(GC_PW_OUTPUT, m + 1, y + 1, cw - 2, outH - 2, true);
        y += outH;
    }
    else if (out != NULL)
        ShowWindow(out, SW_HIDE);
    // the buttons (house style: 26 DIP high, at least 88 DIP wide, the default at the right group's left)
    y += DlgDip(16);
    int bh = DlgDip(26);
    HGDIOBJ of = SelectObject(dc, f.Normal);
    auto bw = [&](std::initializer_list<int> ids)
    {
        int w = DlgDip(88);
        for (int id : ids)
        {
            std::wstring t = GcNoMnemonic(GcStr(id));
            SIZE sz;
            GetTextExtentPoint32W(dc, t.c_str(), (int)t.size(), &sz);
            w = (std::max)(w, (int)sz.cx + DlgDip(24));
        }
        return w;
    };
    int wOut = bw({IDS_PW_BTN_SHOWOUT, IDS_PW_BTN_HIDEOUT});
    int wCopy = bw({IDS_PW_BTN_COPYOUT});
    int wGoto = bw({IDS_PW_BTN_GOTO});
    int wCancel = bw({IDS_PW_BTN_CANCEL, IDS_PW_CANCELLING}); // sized for both texts (M3)
    int wClose = bw({IDS_PW_BTN_CLOSE});
    int wSignIn = bw({IDS_PW_BTN_SIGNIN});
    SelectObject(dc, of);
    for (int id : {GC_PW_BTN_OUTPUT, GC_PW_BTN_COPY, GC_PW_BTN_GOTO, GC_PW_BTN_CANCEL, GC_PW_BTN_CLOSE, GC_PW_BTN_SIGNIN})
        setFont(id, f.Normal);
    int lx = m;
    place(GC_PW_BTN_OUTPUT, lx, y, wOut, bh, true);
    lx += wOut + DlgDip(8);
    place(GC_PW_BTN_COPY, lx, y, wCopy, bh, ended);
    if (ended)
        lx += wCopy + DlgDip(8);
    place(GC_PW_BTN_GOTO, lx, y, wGoto, bh, !ended && WaitWindow != NULL);
    // 457: a sign-in failure of a repository's run offers its Sign-In dialog
    bool signIn = ended && Run->State == sgrsFailed && Run->SignInButton && Run->TabId != 0;
    place(GC_PW_BTN_SIGNIN, lx, y, wSignIn, bh, signIn);
    int rx = m + cw;
    if (ended)
    {
        place(GC_PW_BTN_CLOSE, rx - wClose, y, wClose, bh, true);
        place(GC_PW_BTN_CANCEL, 0, 0, 0, 0, false);
        SendMessageW(Hwnd, DM_SETDEFID, GC_PW_BTN_CLOSE, 0);
    }
    else
    {
        // 461 FR-020: the window stays while the operation runs - Cancel is its default (Enter
        // cancels only what may be cancelled, OnCommand), the close box is off
        place(GC_PW_BTN_CANCEL, rx - wCancel, y, wCancel, bh, true);
        place(GC_PW_BTN_CLOSE, 0, 0, 0, 0, false);
        SendMessageW(Hwnd, DM_SETDEFID, GC_PW_BTN_CANCEL, 0);
    }
    if (HMENU sys = GetSystemMenu(Hwnd, FALSE))
        EnableMenuItem(sys, SC_CLOSE, MF_BYCOMMAND | (ended ? MF_ENABLED : MF_GRAYED));
    y += bh + m;
    ReleaseDC(Hwnd, dc);
    // the frame around the client size; the width stays, the height follows the content
    RECT wr = {0, 0, width, y};
    AdjustWindowRectExForDpi(&wr, (DWORD)GetWindowLongPtrW(Hwnd, GWL_STYLE), FALSE, (DWORD)GetWindowLongPtrW(Hwnd, GWL_EXSTYLE), Dpi);
    // (WM_GETMINMAXINFO answers with this height: it pinned the old one and the window never shrank
    // at the end - probe 451)
    WantW = wr.right - wr.left;
    WantH = wr.bottom - wr.top;
    FixedH = WantH - (Expanded ? outH : 0); // the window without its output (the minimum when shown, review 451 N2)
    if (knownWork && Points > SAL_UI_POINTS_MIN && (WantH > work.bottom - work.top || WantW > work.right - work.left))
    {
        Points = SalUiNextPoints(Points, (int)Dpi); // feature 570: each time smaller, so this ends
        Layout();
        return;
    }
    SetWindowPos(Hwnd, NULL, 0, 0, wr.right - wr.left, wr.bottom - wr.top, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
    if (!Laid)
    {
        // centred over the Git window on its monitor; the clone's next to a tab's (S8)
        SalamanderGeneral->MultiMonCenterWindow(Hwnd, Frame->HWindow, TRUE);
        if (Run->TabId == 0)
        {
            CGcTabRepo* r = Frame->Repo();
            if (r != nullptr && r->Run && r->Run->Wnd != nullptr && r->Run->Wnd->IsVisible())
            {
                RECT pr;
                GetWindowRect(Hwnd, &pr);
                SetWindowPos(Hwnd, NULL, pr.left + DlgDip(24), pr.top + DlgDip(24), 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
            }
        }
        Laid = true;
    }
    // (WS_CLIPCHILDREN: the window's own invalidation no longer reaches its controls - a control
    // moved inside it is painted again too, review 457 #7)
    // 503: only what moved or appeared, and the window's background between the controls (buffered)
    if (moved)
    {
        InvalidateRect(Hwnd, NULL, FALSE);
        for (HWND c : movedCtl)
            InvalidateRect(c, NULL, TRUE);
    }
}

void CGcProgressWnd::SetOutputText()
{
    HWND out = GetDlgItem(Hwnd, GC_PW_OUTPUT);
    if (out == NULL || !Expanded)
        return;
    unsigned gen = Run->OutputGen();
    if (gen == ShownOutGen)
        return;
    ShownOutGen = gen;
    // the user scrolled up: the text is not replaced under their eyes
    SCROLLINFO si = {sizeof(si), SIF_ALL};
    GetScrollInfo(out, SB_VERT, &si);
    bool atEnd = si.nMax <= 0 || si.nPos + (int)si.nPage >= si.nMax;
    if (!atEnd && UserScrolled)
        return;
    std::wstring t = GcW(Run->OutputText());
    SetWindowTextW(out, t.c_str());
    SendMessageW(out, EM_SETSEL, (WPARAM)t.size(), (LPARAM)t.size());
    SendMessageW(out, EM_SCROLLCARET, 0, 0);
    UserScrolled = false;
}

void CGcProgressWnd::ExpandOutputAtMessage()
{
    if (!Expanded)
    {
        Expanded = true;
        SetText(GC_PW_BTN_OUTPUT, GcStr(IDS_PW_BTN_HIDEOUT));
        Layout();
    }
    ShownOutGen = (unsigned)-1;
    UserScrolled = false;
    SetOutputText();
    long long first = -1;
    std::vector<std::string> lines = Run->OutputLines(&first, nullptr);
    HWND out = GetDlgItem(Hwnd, GC_PW_OUTPUT);
    if (out != NULL && first >= 0 && first < (long long)lines.size())
    {
        // the character where the message's line starts (the text is the lines joined by CR LF);
        // the edit wraps long lines, so its own line numbers are not the buffer's (review 451 N8)
        size_t ch = 0;
        for (long long i = 0; i < first; i++)
            ch += GcW(lines[(size_t)i]).size() + 2;
        SendMessageW(out, EM_SETSEL, (WPARAM)ch, (LPARAM)ch);
        int vline = (int)SendMessageW(out, EM_LINEFROMCHAR, (WPARAM)ch, 0);
        int top = (int)SendMessageW(out, EM_GETFIRSTVISIBLELINE, 0, 0);
        SendMessageW(out, EM_LINESCROLL, 0, (LPARAM)(vline - top));
        UserScrolled = true;
    }
}

void CGcProgressWnd::Announce(const std::wstring& text)
{
    HWND phase = GetDlgItem(Hwnd, GC_PW_PHASE);
    GcPwNotify(phase != NULL && IsWindowVisible(phase) ? phase : Hwnd, text, SalGitRunEnded(Run->State));
}

void CGcProgressWnd::Update()
{
    if (Hwnd == NULL || Lingering) // (503: a finished window staying its second shows what Linger set)
        return;
    CGcOpRun& r = *Run;
    CGcRunSnap s = r.Read();
    unsigned long long now = GetTickCount64();
    bool ended = SalGitRunEnded(r.State);
    if (ended != Ended)
    {
        Ended = ended;
        Layout();
        // the focus inside the window moves to Close, the default button of the end (UX review 451
        // round 3: it stayed on Show Output, so Enter opened the output instead of closing)
        // round 5: when the window is not active now, once at its next activation by the keyboard
        // or a caption click (never under a click on a button - the click would be lost)
        HWND focus = GetFocus();
        HWND close = GetDlgItem(Hwnd, GC_PW_BTN_CLOSE);
        if (ended && close != NULL && focus != NULL && (focus == Hwnd || IsChild(Hwnd, focus)))
            SendMessageW(Hwnd, WM_NEXTDLGCTL, (WPARAM)close, TRUE);
        else if (ended)
            CloseFocusPending = true;
        // FR-021 / US2: a failure, or a success with a message of the remote or a hook, opens the
        // output at the first message (probe 451: "It is shown below" with the output closed)
        if (ended && (r.State == sgrsFailed || (r.State == sgrsSucceeded && r.HasMessage)))
            ExpandOutputAtMessage();
    }
    if (!Laid)
        Layout();
    else
    {
        int icon;
        if (GcPwNote(r, s, &icon) != LaidNote) // the note appeared, changed or went (R2)
            Layout();
    }
    std::wstring title = GcFormatStr(IDS_PW_TITLE, r.Repo.c_str(), r.Name.c_str());
    if (title != Title) // (each set repaints the caption and tells a screen reader, review 451 N7)
    {
        Title = title;
        SplSetWindowTitleW(Hwnd, title.c_str());
    }
    SetText(GC_PW_HEADING, GcPwHeading(r));
    std::wstring sub = GcPwSubLine(r);
    if (Tip != NULL && Texts[GC_PW_SUB] != sub)
    {
        TTTOOLINFOW ti = {sizeof(ti)};
        ti.hwnd = Hwnd;
        ti.uId = (UINT_PTR)GetDlgItem(Hwnd, GC_PW_SUB);
        ti.lpszText = (LPWSTR)sub.c_str();
        SendMessageW(Tip, TTM_UPDATETIPTEXTW, 0, (LPARAM)&ti);
    }
    SetText(GC_PW_SUB, sub);
    // steps: at most GC_PW_MAXROWS rows; leading done rows folded (N5)
    int n = (int)s.Steps.size();
    if (RowCount > 0)
    {
        int first = 0, start = 0; // start: the first step shown when there is no fold row
        if (n > RowCount)
        {
            int cur = s.Current >= 0 ? s.Current : 0;
            // row 0 folds steps 0..first, rows 1.. show first+1..: the last step is in the last row
            // at most (review 451 N10: one too many folded, a blank last row)
            first = (std::min)((std::max)(0, cur - (RowCount - 3)), n - RowCount);
            // the folded row says "done": it folds only steps that are done
            for (int k = 0; k <= first && k < n; k++)
                if (s.Steps[k].State != gssDone)
                {
                    first = k - 1;
                    break;
                }
            if (first < 0)
                first = 0;
            // a step not done before it limits the fold: the current step must still be shown, so
            // the rows then start later without a fold row (review 451 round 3)
            if (cur > (first > 0 ? first + RowCount - 1 : RowCount - 1))
            {
                first = 0;
                start = (std::max)(0, (std::min)(cur - (RowCount - 2), n - RowCount));
            }
        }
        RowStep.assign(RowCount, -1);
        RowState.assign(RowCount, gssPending);
        for (int i = 0; i < RowCount; i++)
        {
            int step;
            std::wstring text;
            if (first > 0 && i == 0)
            {
                step = -1;
                text = GcFormatStr(IDS_PW_STEPSDONE, first + 1);
                RowState[i] = gssDone;
            }
            else
            {
                step = first > 0 ? first + i : start + i;
                if (step >= n)
                    break;
                RowState[i] = s.Steps[step].State;
                // the accessible name carries the state in words (M8)
                text = GcFormatStr(IDS_PW_STEPACC, step + 1, n, GcPwStateWord(s.Steps[step].State).c_str(), s.Steps[step].Title.c_str());
            }
            RowStep[i] = step;
            SetText(GC_PW_STEP0 + i, text);
        }
    }
    // the phase, the bar, the detail, the time - 503 (FR-004 - FR-006): at the run's pace, the bar's
    // value and its percent the same everywhere
    if (!ended)
        GcRunPace(r, now);
    int pct = ended || !r.ShownPct.Has ? -1 : r.ShownPct.Shown;
    std::wstring phase = ended ? std::wstring() : r.ShownPhase.Shown;
    SetText(GC_PW_PHASE, phase);
    SetText(GC_PW_PHASE + 6, pct >= 0 ? GcFormatStr(IDS_PW_PERCENT, pct) : std::wstring());
    HWND bar = GetDlgItem(Hwnd, GC_PW_BAR);
    if (bar != NULL && !ended)
    {
        bool marquee = pct < 0; // (stopping: the pace gives the activity bar)
        LONG_PTR style = GetWindowLongPtrW(bar, GWL_STYLE);
        if (marquee != ((style & PBS_MARQUEE) != 0))
        {
            SetWindowLongPtrW(bar, GWL_STYLE, marquee ? (style | PBS_MARQUEE) : (style & ~PBS_MARQUEE));
            SendMessageW(bar, PBM_SETMARQUEE, marquee, 30);
            InvalidateRect(bar, NULL, FALSE);
        }
        // (503 FR-002: the position only when it changed - each set painted the bar)
        int want = marquee ? -1 : pct;
        if (!marquee && want != BarShown)
            SendMessageW(bar, PBM_SETPOS, pct, 0);
        BarShown = want;
    }
    else if (bar != NULL && (GetWindowLongPtrW(bar, GWL_STYLE) & PBS_MARQUEE) != 0)
        SendMessageW(bar, PBM_SETMARQUEE, FALSE, 0); // the hidden bar's marquee timer stops at the end
    SetText(GC_PW_DETAIL, ended ? std::wstring() : r.ShownDetail.Shown);
    unsigned long long el = (ended ? r.EndTick : now) - r.StartTick;
    SetText(GC_PW_ELAPSED, GcFormatStr(IDS_PW_ELAPSED, GcPwElapsed(el).c_str()));
    int icon;
    std::wstring note = GcPwNote(r, s, &icon);
    if (Texts[GC_PW_NOTE + 1000] != std::to_wstring(icon))
    {
        Texts[GC_PW_NOTE + 1000] = std::to_wstring(icon);
        InvalidateRect(GetDlgItem(Hwnd, GC_PW_NOTE), NULL, TRUE);
    }
    if (ended && Texts[GC_PW_NOTE] != note)
    {
        SetText(GC_PW_NOTE, note);
        Layout();
    }
    else
        SetText(GC_PW_NOTE, note);
    // the buttons
    HWND cancel = GetDlgItem(Hwnd, GC_PW_BTN_CANCEL);
    if (cancel != NULL && !ended)
    {
        bool can = r.CanCancel();
        SetText(GC_PW_BTN_CANCEL, r.State == sgrsStopping ? GcStr(IDS_PW_CANCELLING) : GcStr(IDS_PW_BTN_CANCEL));
        if ((IsWindowEnabled(cancel) != FALSE) != can)
        {
            if (!can && GetFocus() == cancel)
                SendMessageW(Hwnd, WM_NEXTDLGCTL, (WPARAM)GetDlgItem(Hwnd, GC_PW_BTN_OUTPUT), TRUE);
            EnableWindow(cancel, can);
        }
    }
    HWND go = GetDlgItem(Hwnd, GC_PW_BTN_GOTO);
    if (go != NULL && !ended && (IsWindowVisible(go) != FALSE) != (WaitWindow != NULL))
        Layout();
    SetOutputText();
    // the screen reader (M1): a step change, the end, a phase that lasted 2 s (at most every 3 s)
    std::wstring stepTitle = s.Current >= 0 && s.Current < n ? s.Steps[s.Current].Title : std::wstring();
    std::wstring key = phase;
    if (key != r.PhaseKey)
    {
        r.PhaseKey = key;
        r.PhaseSince = now;
    }
    std::wstring announce;
    std::wstring stepKey = std::to_wstring(s.Current) + L"|" + std::to_wstring((int)r.State);
    if (ended)
    {
        if (r.AnnouncedKey != L"end")
        {
            r.AnnouncedKey = L"end";
            std::wstring sub = GcPwSubLine(r);
            announce = GcPwHeading(r) + L" " + sub;
            if (!note.empty())
                announce += L" " + note;
            if (GetForegroundWindow() != Hwnd)
                announce += L" " + GcStr(IDS_PW_F6HINT);
        }
    }
    else if (n >= 2 && r.AnnouncedKey.compare(0, stepKey.size() + 1, stepKey + L"#") != 0)
    {
        r.AnnouncedKey = stepKey + L"#" + phase;
        announce = GcFormatStr(IDS_PW_STEPOF, s.Current + 1, n) + L": " + stepTitle + L". " + phase;
        r.LastAnnounce = now;
    }
    else if (!phase.empty() && now - r.PhaseSince >= 2000 && now - r.LastAnnounce >= 3000 &&
             r.AnnouncedKey != stepKey + L"#" + phase)
    {
        r.AnnouncedKey = stepKey + L"#" + phase;
        announce = phase;
        r.LastAnnounce = now;
    }
    if (!announce.empty() && IsVisible())
        Announce(announce);
    // the heading's icon: painted again only when it changes (457, US2: the whole window was
    // invalidated ten times a second, and its controls painted over again - the flicker)
    int iconKey = GcPwHeadingIcon(r) * 2 + (r.State == sgrsCancelled ? 1 : 0);
    if (iconKey != IconKey)
    {
        IconKey = iconKey;
        HWND h = GetDlgItem(Hwnd, GC_PW_HEADING);
        if (h != NULL)
        {
            RECT hr;
            GetWindowRect(h, &hr);
            MapWindowPoints(NULL, Hwnd, (POINT*)&hr, 2);
            RECT ir = {hr.left - DlgDip(24), hr.top, hr.left, hr.bottom};
            InvalidateRect(Hwnd, &ir, TRUE);
        }
    }
}

void CGcProgressWnd::ShowNoActivate()
{
    if (Hwnd == NULL || IsWindowVisible(Hwnd))
        return;
    Update();
    // never above another application (S10): placed just above its owner when the Git window is
    // not in the foreground
    HWND fg = GetForegroundWindow();
    bool ours = fg != NULL && GetWindowThreadProcessId(fg, NULL) == GetCurrentThreadId();
    if (!ours)
    {
        // just above the Git window in the z-order: under the other application's windows
        HWND above = GetWindow(Frame->HWindow, GW_HWNDPREV);
        SetWindowPos(Hwnd, above != NULL && above != Hwnd ? above : HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    }
    ShowWindow(Hwnd, SW_SHOWNOACTIVATE);
    if (Run->ShownAt == 0)
        Run->ShownAt = GetTickCount64(); // 503 (FR-008): its minimum second starts
}

void CGcProgressWnd::Linger()
{
    // 503 (FR-008): a clean success ended before the window's minimum second - it stays "finished"
    // for the rest of it: the success heading and its icon, the bar full, the same layout (no
    // relayout at the end), no input; the Git window destroys it (CGcFrame::EndLingers)
    if (Hwnd == NULL)
        return;
    Lingering = true;
    SetText(GC_PW_HEADING, GcPwHeading(*Run));
    SetText(GC_PW_PHASE, std::wstring());
    SetText(GC_PW_PHASE + 6, std::wstring());
    SetText(GC_PW_DETAIL, std::wstring());
    HWND bar = GetDlgItem(Hwnd, GC_PW_BAR);
    if (bar != NULL)
    {
        LONG_PTR style = GetWindowLongPtrW(bar, GWL_STYLE);
        if ((style & PBS_MARQUEE) != 0)
        {
            SendMessageW(bar, PBM_SETMARQUEE, FALSE, 0);
            SetWindowLongPtrW(bar, GWL_STYLE, style & ~PBS_MARQUEE);
        }
        SendMessageW(bar, PBM_SETPOS, 100, 0);
        InvalidateRect(bar, NULL, FALSE);
        BarShown = 100;
    }
    int iconKey = GcPwHeadingIcon(*Run) * 2;
    if (iconKey != IconKey)
    {
        IconKey = iconKey;
        HWND h = GetDlgItem(Hwnd, GC_PW_HEADING);
        if (h != NULL)
        {
            RECT hr;
            GetWindowRect(h, &hr);
            MapWindowPoints(NULL, Hwnd, (POINT*)&hr, 2);
            RECT ir = {hr.left - DlgDip(24), hr.top, hr.left, hr.bottom};
            InvalidateRect(Hwnd, &ir, FALSE);
        }
    }
    // (503 review 1: the buttons look as they are - unavailable; a disabled dialog alone keeps
    // its buttons drawn as if they could be pressed)
    for (HWND c = GetWindow(Hwnd, GW_CHILD); c != NULL; c = GetWindow(c, GW_HWNDNEXT))
    {
        wchar_t cls[16];
        if (GetClassNameW(c, cls, _countof(cls)) > 0 && lstrcmpiW(cls, L"Button") == 0 && IsWindowEnabled(c))
            EnableWindow(c, FALSE);
    }
    EnableWindow(Hwnd, FALSE);
}

void CGcProgressWnd::Hide()
{
    if (Hwnd == NULL || !IsWindowVisible(Hwnd))
        return;
    bool hadFocus = GetActiveWindow() == Hwnd;
    ShowWindow(Hwnd, SW_HIDE);
    if (hadFocus)
    {
        SetActiveWindow(Frame->HWindow);
        if (Frame->LastFocus != NULL && IsWindow(Frame->LastFocus) && IsWindowVisible(Frame->LastFocus))
            SetFocus(Frame->LastFocus);
    }
}

void CGcProgressWnd::Activate()
{
    if (Hwnd == NULL)
        return;
    Update();
    ShowWindow(Hwnd, SW_SHOW);
    SetActiveWindow(Hwnd);
    if (Run->ShownAt == 0)
        Run->ShownAt = GetTickCount64(); // 503 (FR-008)
    HWND def = GetDlgItem(Hwnd, SalGitRunEnded(Run->State) ? GC_PW_BTN_CLOSE : Run->CanCancel() ? GC_PW_BTN_CANCEL
                                                                                                : GC_PW_BTN_OUTPUT);
    if (def != NULL)
        SendMessageW(Hwnd, WM_NEXTDLGCTL, (WPARAM)def, TRUE);
}

void CGcProgressWnd::OnThemeChanged()
{
    if (Hwnd == NULL)
        return;
    SalamanderGeneral->ThemeApplyToDialog(Hwnd);
    Layout();
    RedrawWindow(Hwnd, NULL, NULL, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN | RDW_FRAME);
}

void CGcProgressWnd::PaintStepGlyph(HDC dc, const RECT& r, CGcStepState s)
{
    const CGcPalette& p = GcPal();
    int sz = DlgDip(16);
    int x = r.left, y = (r.top + r.bottom - sz) / 2;
    COLORREF text2 = p.HC() ? GetSysColor(COLOR_BTNTEXT) : p.Text2;
    switch (s)
    {
    case gssDone:
        if (p.HC())
            GcDrawIconTinted(dc, IDR_GCI_SUCCESS, x, y, sz, GetSysColor(COLOR_BTNTEXT));
        else
            GcDrawIcon(dc, IDR_GCI_SUCCESS, x, y, sz);
        break;
    case gssFailed:
        if (p.HC())
            GcDrawIconTinted(dc, IDR_GCI_ERROR, x, y, sz, GetSysColor(COLOR_BTNTEXT));
        else
            GcDrawIcon(dc, IDR_GCI_ERROR, x, y, sz);
        break;
    case gssSkipped:
    case gssStopped:
    {
        RECT d = {x + DlgDip(4), y + sz / 2 - DlgDip(1), x + sz - DlgDip(4), y + sz / 2 + DlgDip(1)};
        GcFill(dc, d, text2);
        break;
    }
    default:
    {
        // a solid dot: the running step's 8 DIP in the accent, a waiting step's 6 DIP in Text2 - no
        // ring (UX review 451: ring + dot read as the Pull dialog's radio buttons)
        COLORREF c = s == gssRunning ? (p.HC() ? GetSysColor(COLOR_HIGHLIGHT) : p.Accent) : text2;
        int d = DlgDip(s == gssRunning ? 8 : 6);
        int ox = x + (sz - d) / 2, oy = y + (sz - d) / 2;
        RECT dr = {ox, oy, ox + d, oy + d};
        GcRoundRect(dc, dr, d / 2, c, c, false); // anti-aliased (GDI's Ellipse is an octagon at 8 px)
        break;
    }
    }
}

void CGcProgressWnd::OnCommand(int id)
{
    CGcOpRun& r = *Run;
    bool ended = SalGitRunEnded(r.State);
    switch (id)
    {
    case GC_PW_BTN_OUTPUT:
        Expanded = !Expanded;
        SetText(GC_PW_BTN_OUTPUT, GcStr(Expanded ? IDS_PW_BTN_HIDEOUT : IDS_PW_BTN_SHOWOUT));
        Layout();
        ShownOutGen = (unsigned)-1;
        UserScrolled = false;
        SetOutputText();
        return;
    case GC_PW_BTN_COPY:
    {
        CGcRunSnap s = r.Read();
        int icon;
        std::wstring t = GcPwHeading(r) + L"\r\n" + GcPwSubLine(r) + L"\r\n";
        std::wstring note = GcPwNote(r, s, &icon);
        if (!note.empty())
            t += note + L"\r\n";
        if (r.State == sgrsFailed && !r.Message.empty())
            t += L"\r\n" + r.Message + L"\r\n";
        t += L"\r\n" + GcW(r.OutputText());
        GcCopyText(Hwnd, t);
        return;
    }
    case GC_PW_BTN_SIGNIN:
        // the window stays: the person returns to it (or runs the operation again)
        GcSignInDialog(Frame, r.TabId, r.SignInUrl);
        return;
    case GC_PW_BTN_GOTO:
        if (WaitWindow != NULL && IsWindow(WaitWindow))
        {
            if (IsIconic(WaitWindow))
                ShowWindow(WaitWindow, SW_RESTORE);
            SetForegroundWindow(WaitWindow);
        }
        return;
    case GC_PW_BTN_CANCEL:
        Frame->CancelRun(Run); // (the window stays to say what the cancel left, FR-009)
        return;
    case IDCANCEL:
    case GC_PW_BTN_CLOSE:
        // 461 FR-020: Esc and the close box do nothing while the operation runs
        if (ended)
            Frame->AckRun(Run); // destroys this window
        return;
    case IDOK:
        if (ended)
            OnCommand(GC_PW_BTN_CLOSE);
        else if (r.CanCancel() && r.State == sgrsRunning)
            OnCommand(GC_PW_BTN_CANCEL);
        return;
    }
}

INT_PTR CALLBACK CGcProgressWnd::DlgProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    CGcProgressWnd* w = (CGcProgressWnd*)GetWindowLongPtrW(hwnd, DWLP_USER);
    if (msg == WM_INITDIALOG)
    {
        w = (CGcProgressWnd*)lParam;
        SetWindowLongPtrW(hwnd, DWLP_USER, (LONG_PTR)w);
        w->Hwnd = hwnd;
    }
    if (w == nullptr)
        return FALSE;
    INT_PTR r = w->Proc(msg, wParam, lParam);
    if (msg == WM_NCDESTROY)
    {
        for (const wchar_t* prop : {L"TcGit.Progress", L"TcGit.PwPaint", L"TcGit.PwScreen"})
            RemovePropW(hwnd, prop);
        for (; w->Loops > 0; w->Loops--) // (a loop never left: the count stays balanced)
            GcModalLeave();
        SetWindowLongPtrW(hwnd, DWLP_USER, 0);
        if (w->Run && w->Run->Wnd == w)
            w->Run->Wnd = nullptr;
        delete w;
    }
    return r;
}

INT_PTR CGcProgressWnd::Proc(UINT msg, WPARAM wParam, LPARAM lParam)
{
    switch (msg)
    {
    case WM_INITDIALOG:
        Dpi = GetDpiForWindow(Hwnd);
        SetPropW(Hwnd, L"TcGit.Progress", (HANDLE)1);
        CreateControls();
        Layout();
        SalamanderGeneral->ThemeApplyToDialog(Hwnd);
        Update();
        return FALSE;
    case WM_COMMAND:
    {
        int id = LOWORD(wParam), code = HIWORD(wParam);
        if (id == GC_PW_OUTPUT)
        {
            if (code == EN_VSCROLL)
                UserScrolled = true; // (461: scrolling never keeps the window, FR-005)
            return TRUE;
        }
        if (code == BN_CLICKED || id == IDCANCEL || id == IDOK)
            OnCommand(id);
        return TRUE;
    }
    case WM_CLOSE:
        OnCommand(IDCANCEL);
        return TRUE;
    case WM_ACTIVATE:
        if (LOWORD(wParam) != WA_INACTIVE)
        {
            // an ended view activated later (a caption click, Alt+Tab): once, the focus goes to Close
            // unless it is on a control still shown - not Show Output (the first tab stop) nor a
            // hidden Cancel (UX review 451 rounds 4-5; the dialog sets its saved focus after this
            // message: posted)
            if (SalGitRunEnded(Run->State) && CloseFocusPending)
                PostMessageW(Hwnd, WM_APP + 451, 0, 0);
            // 503 (FR-012): coming back to the operation's window counts as coming back to the Git window
            if (Frame != nullptr)
                Frame->RefreshStaleOnActivate();
        }
        return FALSE;
    case WM_APP + 451:
    {
        // a click activated it: the clicked control takes the focus and the click (round 5: moving
        // the focus under a pressed button lost its click); the user chose, nothing is moved
        // (a control of the window holds the capture; a caption click's move loop captures the window
        // itself and gets the focus moved - round 6)
        HWND cap = GetCapture();
        bool clicking = cap != NULL && cap != Hwnd && IsChild(Hwnd, cap);
        if (!CloseFocusPending || clicking)
        {
            CloseFocusPending = false;
            return TRUE;
        }
        CloseFocusPending = false;
        HWND focus = GetFocus(), close = GetDlgItem(Hwnd, GC_PW_BTN_CLOSE);
        bool kept = focus != NULL && IsChild(Hwnd, focus) && IsWindowVisible(focus) && IsWindowEnabled(focus) &&
                    focus != GetDlgItem(Hwnd, GC_PW_BTN_OUTPUT);
        if (!kept && close != NULL && GetActiveWindow() == Hwnd && SalGitRunEnded(Run->State))
            SendMessageW(Hwnd, WM_NEXTDLGCTL, (WPARAM)close, TRUE);
        return TRUE;
    }
    case WM_ENTERSIZEMOVE:
        // (461: a move never keeps the window, FR-005 - an auto-close during the move waits for its
        // end, AckRun) the window's own modal loops (a move, a size, the system menu) are counted: no unattended
        // close or unload inside them (rule 143, review 451 N5)
        GcModalEnter();
        Loops++;
        return FALSE;
    case WM_EXITSIZEMOVE:
    case WM_EXITMENULOOP:
        if (Loops > 0)
        {
            Loops--;
            GcModalLeave();
        }
        return FALSE;
    case WM_ENTERMENULOOP:
        GcModalEnter();
        Loops++;
        return FALSE;
    case WM_GETMINMAXINFO:
    {
        // the width is fixed; the height only grows with the output shown
        MINMAXINFO* mm = (MINMAXINFO*)lParam;
        RECT wr;
        GetWindowRect(Hwnd, &wr);
        if (Laid && WantH > 0)
        {
            mm->ptMinTrackSize.x = mm->ptMaxTrackSize.x = WantW > 0 ? WantW : wr.right - wr.left;
            if (!Expanded)
                mm->ptMinTrackSize.y = mm->ptMaxTrackSize.y = WantH;
            else
                mm->ptMinTrackSize.y = FixedH + DlgDip(80);
        }
        return TRUE;
    }
    case WM_SIZE:
        if (Laid && Expanded)
        {
            // the output takes the height the user gives the window
            HWND out = GetDlgItem(Hwnd, GC_PW_OUTPUT);
            RECT cr, orc;
            GetClientRect(Hwnd, &cr);
            GetWindowRect(out, &orc);
            MapWindowPoints(NULL, Hwnd, (POINT*)&orc, 2);
            int bh = DlgDip(26), m = DlgDip(12);
            int bottomOfOut = cr.bottom - m - bh - DlgDip(16) - 1;
            if (bottomOfOut > orc.top + DlgDip(40))
            {
                int monoH = (std::max)(1, GcFonts(Dpi, Points).MonoH);
                int inner = (bottomOfOut - orc.top) / monoH * monoH; // whole lines
                MoveWindow(out, orc.left, orc.top, orc.right - orc.left, inner, TRUE);
                InvalidateRect(Hwnd, NULL, TRUE); // the frame around it
                // (458 R8-6: the Sign In button of 457 is one of the row - it stayed where it was)
                for (int id : {GC_PW_BTN_OUTPUT, GC_PW_BTN_COPY, GC_PW_BTN_GOTO, GC_PW_BTN_CANCEL, GC_PW_BTN_CLOSE, GC_PW_BTN_SIGNIN})
                {
                    HWND b = GetDlgItem(Hwnd, id);
                    RECT br;
                    GetWindowRect(b, &br);
                    MapWindowPoints(NULL, Hwnd, (POINT*)&br, 2);
                    MoveWindow(b, br.left, cr.bottom - m - bh, br.right - br.left, bh, TRUE);
                }
                // the framed height Layout gives back: the lines + the frame, half a line spare
                // against rounding through DIP (review 451 N1: each Layout lost one line)
                OutputLinesDip = MulDiv(inner + 2 + monoH / 2, 960, (std::max)(1, DlgDip(960)));
            }
        }
        return FALSE;
    case WM_DPICHANGED:
    {
        RECT* nr = (RECT*)lParam;
        SetWindowPos(Hwnd, NULL, nr->left, nr->top, 0, 0, SWP_NOZORDER | SWP_NOSIZE | SWP_NOACTIVATE);
        Layout();
        return TRUE;
    }
    case WM_ERASEBKGND:
        // 503 (FR-001): the background is painted with the rest in WM_PAINT, off the screen
        SetWindowLongPtrW(Hwnd, DWLP_MSGRESULT, 1);
        return TRUE;
    case WM_PAINT:
    {
        GcPwCountPaint(Hwnd, false);
        PAINTSTRUCT ps;
        HDC target = BeginPaint(Hwnd, &ps);
        std::unique_ptr<CGcBuffer> buf;
        if (ps.rcPaint.right > ps.rcPaint.left && ps.rcPaint.bottom > ps.rcPaint.top)
            buf.reset(new CGcBuffer(Hwnd, target, ps.rcPaint));
        HDC dc = buf ? buf->DC() : target;
        {
            HBRUSH bg = (HBRUSH)SendMessageW(Hwnd, WM_CTLCOLORDLG, (WPARAM)dc, (LPARAM)Hwnd);
            FillRect(dc, &ps.rcPaint, bg != NULL ? bg : GetSysColorBrush(COLOR_BTNFACE));
        }
        HWND h = GetDlgItem(Hwnd, GC_PW_HEADING);
        if (h != NULL)
        {
            RECT hr;
            GetWindowRect(h, &hr);
            MapWindowPoints(NULL, Hwnd, (POINT*)&hr, 2);
            int sz = DlgDip(16);
            int x = hr.left - DlgDip(24), y = hr.top + (hr.bottom - hr.top - sz) / 2;
            int icon = GcPwHeadingIcon(*Run);
            if (!GcPal().HC() && Run->State == sgrsCancelled)
                GcDrawIconTinted(dc, icon, x, y, sz, GcPal().Text2); // the operation's icon, quiet
            else
                GcPwDrawStatusIcon(dc, icon, x, y, sz);
        }
        // the output's frame
        HWND out = GetDlgItem(Hwnd, GC_PW_OUTPUT);
        if (Expanded && out != NULL && IsWindowVisible(out))
        {
            RECT orc;
            GetWindowRect(out, &orc);
            MapWindowPoints(NULL, Hwnd, (POINT*)&orc, 2);
            InflateRect(&orc, 1, 1);
            HBRUSH b = CreateSolidBrush(GcPal().HC() ? GetSysColor(COLOR_BTNTEXT) : GcPal().Line);
            FrameRect(dc, &orc, b);
            DeleteObject(b);
        }
        buf.reset(); // (copied to the screen before EndPaint; WS_CLIPCHILDREN keeps the controls)
        EndPaint(Hwnd, &ps);
        return TRUE;
    }
    case WM_DRAWITEM:
    {
        DRAWITEMSTRUCT* di = (DRAWITEMSTRUCT*)lParam;
        HDC dc = di->hDC;
        RECT rc = di->rcItem;
        HBRUSH bg = (HBRUSH)SendMessageW(Hwnd, WM_CTLCOLORDLG, (WPARAM)dc, (LPARAM)Hwnd);
        if (bg == NULL)
            bg = GetSysColorBrush(COLOR_BTNFACE);
        FillRect(dc, &rc, bg);
        SendMessageW(Hwnd, WM_CTLCOLORSTATIC, (WPARAM)dc, (LPARAM)di->hwndItem);
        COLORREF text = GetTextColor(dc);
        const CGcPalette& p = GcPal();
        COLORREF text2 = p.HC() ? text : p.Text2;
        const CGcFonts& f = GcFonts(Dpi, Points);
        int id = (int)di->CtlID;
        if (id >= GC_PW_STEP0 && id < GC_PW_STEP0 + GC_PW_MAXROWS)
        {
            int row = id - GC_PW_STEP0;
            if (row >= (int)RowStep.size())
                return TRUE;
            CGcStepState st = RowState[row];
            PaintStepGlyph(dc, rc, st);
            CGcRunSnap s = Run->Read();
            int step = RowStep[row];
            std::wstring title = step < 0 ? Texts[id] : s.Steps[step].Title;
            std::wstring word = step < 0 || st == gssPending ? std::wstring() : GcPwStateWord(st);
            int ww = word.empty() ? 0 : GcTextWidth(dc, word, f.Normal);
            RECT tr = {rc.left + DlgDip(24), rc.top, rc.right - ww - DlgDip(8), rc.bottom};
            GcText(dc, title, tr, st == gssPending || st == gssSkipped || st == gssStopped ? text2 : text, st == gssRunning ? f.Bold : f.Normal,
                   DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
            if (!word.empty())
            {
                RECT wr = {rc.right - ww, rc.top, rc.right, rc.bottom};
                GcText(dc, word, wr, text2, f.Normal, DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
            }
            return TRUE;
        }
        if (id == GC_PW_NOTE)
        {
            int icon;
            size_t warnAt;
            CGcRunSnap s = Run->Read();
            std::wstring note = GcPwNote(*Run, s, &icon, &warnAt);
            if (note.empty())
                return TRUE;
            int sz = DlgDip(16);
            if (icon != 0)
                GcPwDrawStatusIcon(dc, icon, rc.left, rc.top + DlgDip(1), sz);
            RECT tr = {rc.left + DlgDip(24), rc.top, rc.right, rc.bottom};
            GcText(dc, note, tr, text, f.Normal, DT_LEFT | DT_WORDBREAK | DT_EDITCONTROL | DT_NOPREFIX);
            // a kept stash (a password not remembered): its own line, with the Warning icon (R1); the
            // lines before it measured (458 review round 3: a failure's outcome may stand between)
            if (warnAt != std::wstring::npos && warnAt >= 2)
            {
                RECT hr = {0, 0, tr.right - tr.left, 0};
                HGDIOBJ of = SelectObject(dc, f.Normal);
                DrawTextW(dc, note.c_str(), (int)(warnAt - 2), &hr, DT_CALCRECT | DT_WORDBREAK | DT_EDITCONTROL | DT_NOPREFIX);
                SelectObject(dc, of);
                GcPwDrawStatusIcon(dc, IDR_GCI_WARNING, rc.left, rc.top + (hr.bottom - hr.top) + DlgDip(1), sz);
            }
            return TRUE;
        }
        return FALSE;
    }
    case WM_NOTIFY:
        if (((NMHDR*)lParam)->code == NM_CUSTOMDRAW && GcPal().Dark())
        {
            // Dark: a disabled push button's label drawn again in the disabled colour (as in
            // gcform.cpp, V2-05) - Cancel is disabled during a local write
            NMCUSTOMDRAW* cd = (NMCUSTOMDRAW*)lParam;
            HWND b = cd->hdr.hwndFrom;
            WCHAR cls[16];
            if (cd->dwDrawStage == CDDS_PREPAINT && !IsWindowEnabled(b) && GetClassNameW(b, cls, 16) > 0 && _wcsicmp(cls, L"Button") == 0)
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
                SetWindowLongPtrW(Hwnd, DWLP_MSGRESULT, CDRF_SKIPDEFAULT);
                return TRUE;
            }
        }
        return FALSE;
    case WM_CTLCOLORDLG:
    case WM_CTLCOLORSTATIC:
    case WM_CTLCOLOREDIT:
    case WM_CTLCOLORBTN:
    {
        INT_PTR res = 0;
        BOOL handled = SalamanderGeneral->ThemeHandleCtlColor(msg, wParam, lParam, &res);
        if (msg == WM_CTLCOLORSTATIC)
        {
            int id = GetDlgCtrlID((HWND)lParam);
            if (id == GC_PW_SUB || id == GC_PW_DETAIL || id == GC_PW_ELAPSED || id == GC_PW_PHASE + 6)
            {
                const CGcPalette& p = GcPal();
                if (!p.HC())
                    SetTextColor((HDC)wParam, p.Text2);
                if (!handled)
                {
                    SetBkMode((HDC)wParam, TRANSPARENT);
                    return (INT_PTR)GetSysColorBrush(COLOR_BTNFACE);
                }
            }
        }
        if (handled)
            return res;
        return FALSE;
    }
    case WM_KEYDOWN:
        return FALSE;
    }
    return FALSE;
}

// ---------------------------------------------------------------------------
// the frame's side

thread_local CGcOpRun* GcAskingRun = nullptr;
thread_local int GcFollowUpTab = 0;

void GcNoteQuestion()
{
    if (GcAskingRun != nullptr)
    {
        GcAskingRun->Asked = true; // 461 FR-007: its result stays shown
        // S20: the question never opens under the operation's live window (503: hidden now, not at
        // the hold - HoldRun)
        if (GcAskingRun->Held && GcAskingRun->Wnd != nullptr)
            GcAskingRun->Wnd->Hide();
    }
}

void GcProgressShowRun(CGcFrame* f, const std::shared_ptr<CGcOpRun>& run, bool activate)
{
    if (!run || run->Acknowledged)
        return;
    if (run->Wnd == nullptr)
        CGcProgressWnd::Create(f, run);
    if (run->Wnd == nullptr)
        return;
    if (activate)
        run->Wnd->Activate();
    else
        run->Wnd->ShowNoActivate();
    f->TickRuns();
}

std::shared_ptr<CGcOpRun> CGcFrame::NewRun(CGcTabRepo* repo, int opId, const std::vector<CGcRunStep>& steps, const std::wstring& name)
{
    auto run = std::make_shared<CGcOpRun>();
    run->TabId = repo != nullptr ? repo->Id : 0;
    run->OpId = opId;
    run->Name = name.empty() ? GcOpHeading(opId) : name;
    run->Repo = repo != nullptr ? repo->Title() : std::wstring();
    run->IconId = GcOpIcon(opId);
    // a push that names nothing goes where Git pushes (pushRemote, pushDefault, push.default), not
    // always to the upstream (review 451 rounds 5-6)
    std::string pushRemote, pushBranch;
    if (repo != nullptr && opId == IDS_OP_PUSH && SalGitPushDest(repo->HeadBranch, repo->Push, repo->PushRemote, &pushRemote, &pushBranch))
    {
        run->Contact = GcW(pushRemote);
        run->Subject = GcW(repo->HeadBranch) + L" \x2192 " + GcW(pushBranch == repo->HeadBranch ? pushRemote : pushRemote + "/" + pushBranch);
    }
    else if (repo != nullptr && repo->Upstream.compare(0, 13, "refs/remotes/") == 0)
    {
        std::string up = repo->Upstream.substr(13);
        std::string remote = up.substr(0, up.find('/'));
        run->Contact = GcW(remote);
        // the remote's name alone when the branch there has the local name: "main → origin" (UX
        // review 451 R5: an end ellipsis cut a long "feature/x → origin/feature/x" at the target)
        std::string there = up.find('/') == std::string::npos ? up : up.substr(up.find('/') + 1);
        std::wstring farEnd = GcW(there == repo->HeadBranch ? remote : up);
        if (opId == IDS_OP_PULL)
            run->Subject = farEnd + L" \x2192 " + GcW(repo->HeadBranch);
        else if (opId == IDS_OP_PUSH)
            run->Subject = GcW(repo->HeadBranch) + L" \x2192 " + farEnd;
    }
    else if (repo != nullptr && !repo->Remotes.empty())
        run->Contact = GcW(repo->Remotes[0]);
    if (repo != nullptr && opId == IDS_OP_COMMIT && !repo->HeadBranch.empty())
        run->Subject = GcW(repo->HeadBranch); // "work · main" (N4)
    std::vector<CGcRunStep> st = steps;
    if (st.empty())
    {
        CGcRunStep one;
        one.Title = run->Name;
        one.Class = gccWrite;
        st.push_back(one);
    }
    // the remote and branches the steps really name, not HEAD's upstream (UX review 451 round 3: a
    // pull or push from its dialog's other remote, a tag push, said "main -> origin" and "Contacting
    // origin..." under a step naming another remote)
    if (repo != nullptr)
    {
        std::wstring head = GcW(repo->HeadBranch), upRemote, upBranch;
        if (repo->Upstream.compare(0, 13, "refs/remotes/") == 0)
        {
            std::wstring up = GcW(repo->Upstream.substr(13));
            size_t sl = up.find(L'/');
            if (sl != std::wstring::npos)
                upRemote = up.substr(0, sl), upBranch = up.substr(sl + 1);
        }
        // "origin" when the branch there has the local name (R5), else "origin/feature"
        auto farEnd = [&](const std::wstring& remote, std::wstring branch)
        {
            if (branch.empty() && remote == upRemote)
                branch = upBranch;
            return branch.empty() || branch == head ? remote : remote + L"/" + branch;
        };
        for (const CGcRunStep& s : st)
        {
            if (s.Remote.empty())
                continue;
            if (s.Class == gccNetwork)
                run->Contact = s.Remote;
            if (opId == IDS_OP_PULL && (s.Kind == sgstFetch || s.Kind == sgstPull) && !head.empty())
                run->Subject = farEnd(s.Remote, s.Target) + L" \x2192 " + head;
            else if (opId == IDS_OP_PUSH && s.Kind == sgstPush)
            {
                // "src:dst" (the Push dialog's refs/heads/main:refs/heads/main, round 4) is shortened:
                // "main -> origin" when both sides are the same, else "main -> origin/dst"
                std::wstring what = s.Target, dst;
                if (!what.empty() && what[0] == L'+')
                    what.erase(0, 1);
                size_t colon = what.find(L':');
                if (colon != std::wstring::npos)
                {
                    dst = GcPwShortRef(GcU8(what.substr(colon + 1)));
                    what = what.substr(0, colon);
                }
                std::wstring shortWhat = what.empty() ? head : GcPwShortRef(GcU8(what));
                std::wstring to;
                if (!dst.empty() && dst != shortWhat)
                    to = s.Remote + L"/" + dst;
                else
                    to = shortWhat == head ? farEnd(s.Remote, dst) : s.Remote;
                run->Subject = shortWhat + L" \x2192 " + to;
            }
            break; // the first step that names a remote
        }
    }
    // a fetch changes no branch of the user's: its subject is the remote it contacts (data-model:
    // "origin"), never "origin/main -> main" (probe 451)
    if (opId == IDS_OP_FETCH && !st.empty() && !st[0].Remote.empty())
    {
        run->Subject = st[0].Remote;
        run->Contact = st[0].Remote;
    }
    run->SetSteps(st);
    run->StartTick = GetTickCount64();
    if (!RunTimer || RunTimerMs != 100)
    {
        SetTimer(HWindow, GC_TIMER_PROGRESS, 100, NULL);
        RunTimer = true;
        RunTimerMs = 100;
    }
    return run;
}

void CGcFrame::CancelRun(const std::shared_ptr<CGcOpRun>& run)
{
    if (!run || !run->CanCancel())
        return;
    run->Cancel->Cancel();
    run->State = sgrsStopping;
    run->StopTick = GetTickCount64();
    if (run->Wnd != nullptr)
        run->Wnd->Update();
    TickRuns();
}

void CGcFrame::AckRun(const std::shared_ptr<CGcOpRun>& run)
{
    if (!run)
        return;
    run->Acknowledged = true;
    if (run->Wnd != nullptr && GcModalDepth > 0)
    {
        // 461: closed (an auto-close) while a menu, a box or a loop of this thread is open - its own
        // move or system menu, its output's context menu (rule 143): hidden now, destroyed by
        // TickRuns once nothing is open
        HWND h = run->Wnd->Hwnd;
        bool hadFocus = GetActiveWindow() == h;
        run->Wnd = nullptr;
        ShowWindow(h, SW_HIDE);
        PwDestroyLater.push_back(h);
        if (hadFocus && IsWindowVisible(HWindow) && IsWindowEnabled(HWindow))
            SetActiveWindow(HWindow);
    }
    if (run->Wnd != nullptr)
    {
        HWND h = run->Wnd->Hwnd;
        bool hadFocus = GetActiveWindow() == h;
        // 503 (FR-008): a quick success's window stays its minimum second, "finished" and disabled
        // (the lock ends now all the same, 461 FR-021)
        unsigned long long now = GetTickCount64();
        unsigned long long left = run->AutoClosed && run->Wnd->IsVisible() && !IsIconic(HWindow) ? SalGitLingerMs(run->ShownAt, now) : 0;
        if (left > 0)
        {
            CGcPwLinger l;
            l.Hwnd = h;
            l.Until = now + left;
            l.TabId = run->TabId;
            PwLinger.push_back(l);
            if (hadFocus)
                SetActiveWindow(HWindow); // (before it is disabled: the focus goes back to the Git window)
            run->Wnd->Linger();
            run->Wnd = nullptr; // (destroyed by EndLingers)
            if (hadFocus && LastFocus != NULL && IsWindow(LastFocus) && IsWindowVisible(LastFocus))
                SetFocus(LastFocus);
            TickRuns();
            UpdateTabs();
            return;
        }
        run->Wnd = nullptr; // (the window deletes itself)
        DestroyWindow(h);
        if (hadFocus && IsWindowVisible(HWindow))
        {
            SetActiveWindow(HWindow);
            if (LastFocus != NULL && IsWindow(LastFocus) && IsWindowVisible(LastFocus))
                SetFocus(LastFocus);
        }
    }
    TickRuns();
    UpdateTabs();
}

void CGcFrame::HoldRun(const std::shared_ptr<CGcOpRun>& run)
{
    // S20: a follow-up question of the operation never opens under a live window
    if (!run)
        return;
    run->Held = true;
    if (run->Wnd != nullptr)
    {
        // the window had the focus: it gets it back when it shows again (review 451 N12)
        HWND fg = GetForegroundWindow();
        run->Refocus = run->Wnd->IsVisible() && fg != NULL && fg == run->Wnd->Hwnd;
        // 503 (FR-008): hidden when a question opens (GcNoteQuestion) - a follow-up asking nothing
        // leaves it on the screen, a quick success's window then stays its minimum second (it was
        // hidden here and seen for 0.6 s)
    }
}

void CGcFrame::FinishRun(const std::shared_ptr<CGcOpRun>& run, const CGcResult& r, bool handled, const std::wstring& message)
{
    if (!run)
        return;
    run->Held = false;
    run->EndTick = GetTickCount64();
    if (run->NotRemembered.empty())
        run->NotRemembered = GcSignInNotRemembered(r.SignIn); // 458 (R2-5)
    // 458 (R3-4): a network run of the tab that worked in the foreground lifts its paused background fetch
    CGcRunSnap snap = r.Ok() && run->TabId != 0 ? run->Read() : CGcRunSnap();
    if (r.Ok() && run->TabId != 0)
        for (const CGcRunStep& s : snap.Steps)
            if (s.Class == gccNetwork)
            {
                CGcTabRepo* t = TabById(run->TabId);
                if (t != nullptr)
                    t->BgPaused = false;
                break;
            }
    bool has = false;
    run->OutputLines(nullptr, &has);
    run->HasMessage = has;
    if (r.Cancelled)
        run->State = sgrsCancelled;
    else if (!r.Ok())
    {
        run->State = sgrsFailed;
        if (handled)
            AckRun(run); // the operation's own question or message said it (FR-023); 461: its window goes too
        else
        {
            run->Message = message.empty() ? r.Message() : message;
            CSalGitFailure why = SalGitFailureHeadline(GcU8(run->Message));
            // 457: what happened, in words (FR-001) - unless Git named something more precise that
            // proves the sign-in worked: a rejected push, a hook's refusal (review 457 #4)
            if (!run->SignInText.empty() && why.Kind != sgfPushStale && why.Kind != sgfPushBehind && why.Kind != sgfRemoteRefused &&
                why.Kind != sgfTagExists)
                why.Kind = sgfLine, why.Text = GcU8(run->SignInText);
            switch (why.Kind)
            {
            case sgfPushStale:
                run->Headline = GcStr(IDS_E_PUSHSTALE);
                break;
            case sgfPushBehind:
                run->Headline = GcStr(IDS_E_PUSHBEHIND);
                break;
            case sgfRemoteRefused:
                run->Headline = GcFormatStr(IDS_E_PUSHREFUSED, GcW(why.Text).c_str());
                break;
            case sgfTagExists: // 507: a tag the remote has for another object, in words
                run->Headline = GcFormatStr(IDS_E_PUSHTAGEXISTS, GcW(why.Text).c_str());
                break;
            default:
                run->Headline = GcW(why.Text);
            }
        }
    }
    else
        run->State = sgrsSucceeded;
    // 507: a push with the branch's tags names the tags it created (Git's own "[new tag]" lines); the
    // window stays for them as for a message (the note names them)
    // (review 507 S2: a failed push names them too - the branch or another tag can have been refused
    // while these landed)
    run->TagsPushed.clear();
    if (run->State == sgrsSucceeded || run->State == sgrsFailed)
    {
        bool reports = false;
        for (const CGcRunStep& s : run->Read().Steps)
            reports = reports || s.ReportsTags;
        if (reports)
            for (const std::string& t : SalGitPushNewTags(r.Out + "\n" + r.Err))
                run->TagsPushed.push_back(GcW(t));
    }
    // 461 (FR-004 - FR-008, FR-013): a success stays only after a question, with a message or with the
    // option off (a run that was on screen); any other success is closed at its end - on an inactive
    // tab too (FR-015), whatever the pointer, the focus, the output or the window's place (FR-005)
    if (run->State == sgrsSucceeded)
    {
        run->Kept = SalGitSuccessKept(GcConfigGet().Options.AutoCloseProgress != FALSE, run->Asked,
                                      run->HasMessage || !run->TagsPushed.empty(), SalGitRanLong(run->StartTick, run->EndTick));
        if (!run->Kept && !run->Acknowledged)
        {
            run->AutoClosed = true; // the status bar says it for 4 s (FR-025)
            AckRun(run);            // the window goes, the lock ends (FR-021)
            return;
        }
    }
    if (run->Wnd != nullptr)
        run->Wnd->Update();
    TickRuns();
    UpdateTabs();
}

std::shared_ptr<CGcOpRun> CGcFrame::ShownRun()
{
    CGcTabRepo* repo = Repo();
    if (repo != nullptr && repo->Run && !repo->Run->Acknowledged)
        return repo->Run;
    if (CloneRun && !CloneRun->Acknowledged)
        return CloneRun;
    return nullptr;
}

static CSalGitWindowInputs GcPwInputs(const CGcOpRun& r, bool tabActive, unsigned long long now)
{
    CSalGitWindowInputs in;
    in.Now = now;
    in.Start = r.StartTick;
    in.End = r.EndTick;
    in.State = r.State;
    in.Kept = r.Kept;
    in.TabActive = tabActive;
    in.Acknowledged = r.Acknowledged;
    return in;
}

// a window of the job's processes the user must answer (D8): visible, enabled, top-level
struct CGcPwFind
{
    std::vector<DWORD> Pids;
    HWND Found = NULL;
};

static BOOL CALLBACK GcPwFindWindow(HWND h, LPARAM lp)
{
    CGcPwFind* f = (CGcPwFind*)lp;
    if (!IsWindowVisible(h) || !IsWindowEnabled(h))
        return TRUE;
    DWORD pid = 0;
    GetWindowThreadProcessId(h, &pid);
    if (std::find(f->Pids.begin(), f->Pids.end(), pid) == f->Pids.end())
        return TRUE;
    RECT r;
    GetWindowRect(h, &r);
    if (r.right - r.left < 8 || r.bottom - r.top < 8)
        return TRUE;
    f->Found = h;
    return FALSE;
}

void CGcFrame::EndLingers(bool all)
{
    if (PwLinger.empty())
        return;
    unsigned long long now = GetTickCount64();
    CGcTabRepo* active = Repo();
    bool iconic = IsIconic(HWindow) != FALSE;
    std::vector<CGcPwLinger> keep;
    for (const CGcPwLinger& l : PwLinger)
    {
        if (!IsWindow(l.Hwnd))
            continue;
        // its time passed, its tab is not the active one any more, the Git window was minimised
        bool tabGone = l.TabId != 0 && (active == nullptr || active->Id != l.TabId);
        if (!all && !iconic && !tabGone && now < l.Until)
        {
            keep.push_back(l);
            continue;
        }
        if (GcModalDepth > 0)
        {
            // (rule 143: never destroyed inside a menu, a box or a loop of this thread)
            ShowWindow(l.Hwnd, SW_HIDE);
            PwDestroyLater.push_back(l.Hwnd);
        }
        else
            DestroyWindow(l.Hwnd);
    }
    PwLinger.swap(keep);
}

void CGcFrame::TickRuns()
{
    unsigned long long now = GetTickCount64();
    HWND fgw = GetForegroundWindow();
    bool fg = fgw != NULL && GetWindowThreadProcessId(fgw, NULL) == GetCurrentThreadId();
    bool iconic = IsIconic(HWindow) != FALSE;
    bool need = false;
    bool fast = false; // something moves: a run, a window owed; else a kept result waits (1 s)
    // 503 (FR-008): a quick success's window whose second passed goes
    EndLingers(false);
    if (!PwLinger.empty())
        need = fast = true;
    HWND shownHwnd = NULL;
    std::vector<std::shared_ptr<CGcOpRun>> lost; // an ended result whose window could not be made
    auto tick = [&](const std::shared_ptr<CGcOpRun>& run, bool tabActive)
    {
        if (!run)
            return;
        CGcOpRun& r = *run;
        bool ended = SalGitRunEnded(r.State);
        if (!ended)
            need = fast = true;
        else if (!r.Acknowledged)
            need = true; // a kept result: its window follows the tab
        // the end of a run while the Git window is not in front (S9) - also when it is minimised or
        // no window was ever shown (review 451: the flash came after the early returns below)
        if (ended && !r.Flashed)
        {
            r.Flashed = true;
            if (!fg && (r.State == sgrsFailed || (r.State == sgrsSucceeded && r.EndTick - r.StartTick >= 10000)))
            {
                FLASHWINFO fi = {sizeof(fi), HWindow, FLASHW_TRAY | FLASHW_TIMERNOFG, 0, 0};
                FlashWindowEx(&fi);
            }
        }
        if (r.State == sgrsRunning && r.Cancel->IsCancelled())
        {
            r.State = sgrsStopping;
            r.StopTick = now;
        }
        if (!ended && tabActive && now - r.StartTick >= SALGIT_STRIP_DELAY_MS)
            r.StripShown = true;
        // a window of Git's processes waits for the user (D8): looked for once a second, shown or
        // not - it is a question of the run, which keeps its result (461 FR-007)
        bool searched = false;
        HWND waitWnd = NULL;
        if (!ended && !r.Held)
        {
            CGcRunSnap s = r.Read();
            unsigned long long quiet = now - (s.LastOutput != 0 ? s.LastOutput : s.StepStart);
            if (quiet >= SALGIT_WAITWINDOW_SILENT_MS && s.Current >= 0 && (now / 100) % 10 == 0)
            {
                CGcPwFind f;
                f.Pids = r.Watch->Processes();
                if (!f.Pids.empty())
                    EnumWindows(GcPwFindWindow, (LPARAM)&f);
                waitWnd = f.Found;
                searched = true;
                if (waitWnd != NULL)
                    r.Asked = true;
            }
            else if (quiet < SALGIT_WAITWINDOW_SILENT_MS)
                searched = true;
        }
        else
            searched = true;
        if (r.Wnd != nullptr && searched)
            r.Wnd->WaitWindow = waitWnd;
        CSalGitWindowInputs in = GcPwInputs(r, tabActive, now);
        bool wanted = !r.Held && SalGitWindowWanted(in);
        if (iconic)
            return; // the owner is minimised: the system hides the window
        bool onScreen = r.Wnd != nullptr && r.Wnd->IsVisible();
        if (wanted && !onScreen && GcModalDepth > 0)
        {
            // 461 FR-011: never appears over a box, a dialog or a menu of this thread - when it closes
            fast = true;
            return;
        }
        if (wanted && r.Wnd == nullptr)
        {
            EndLingers(true); // 503: a new window never stands beside a finished one
            CGcProgressWnd::Create(this, run);
            if (r.Wnd != nullptr)
                r.Wnd->WaitWindow = waitWnd;
        }
        if (r.Wnd == nullptr)
        {
            // (no window could be made: an ended result must not lock its tab for good, FR-021)
            if (wanted && ended)
                lost.push_back(run);
            return;
        }
        if (wanted)
        {
            // it takes the focus back only from this program's own windows, never from another
            // application (S10; review 451 round 3)
            HWND fgn = GetForegroundWindow();
            bool ours = fgn != NULL && GetWindowThreadProcessId(fgn, NULL) == GetCurrentThreadId();
            bool refocus = r.Refocus && ours;
            r.Refocus = false; // used once: shown again, with the focus or without
            if (refocus)
                r.Wnd->Activate();
            else
                r.Wnd->ShowNoActivate();
            if (r.State == sgrsFailed && !r.Sounded)
            {
                // the error view appears without the focus: the sound and the announcement (M5)
                r.Sounded = true;
                MessageBeep(MB_ICONEXCLAMATION);
            }
        }
        else if (r.Wnd->IsVisible())
            r.Wnd->Hide(); // its tab is not active, a question of the run is open (S20), or closed
        if (r.Wnd->IsVisible())
        {
            r.Wnd->Update();
            if (tabActive)
                shownHwnd = shownHwnd == NULL ? r.Wnd->Hwnd : shownHwnd;
        }
    };
    for (auto& t : Tabs)
        tick(t->Run, t.get() == Repo());
    tick(CloneRun, true);
    for (auto& run : lost)
        AckRun(run); // (calls TickRuns again)
    if (!lost.empty())
        return;
    // 461: windows closed inside a menu, a box or a loop go once none is open (rule 143)
    if (!PwDestroyLater.empty())
    {
        if (GcModalDepth == 0)
        {
            std::vector<HWND> later;
            later.swap(PwDestroyLater);
            for (HWND h : later)
                if (IsWindow(h))
                    DestroyWindow(h);
        }
        else
            need = fast = true;
    }
    // (503: a finished window staying its minimum second is on the screen too)
    for (const CGcPwLinger& l : PwLinger)
        if (shownHwnd == NULL && IsWindow(l.Hwnd) && IsWindowVisible(l.Hwnd))
            shownHwnd = l.Hwnd;
    SetPropW(HWindow, L"TcGit.ProgressHwnd", (HANDLE)shownHwnd);
    UpdateProgressStrip();
    if (StripHolding)
        need = fast = true; // 503: the strip's hold ends
    UpdateTaskbar();
    // 461: the lock, the veil and the status bar's note follow the runs
    if (UpdateLock(now))
        need = true, fast = true;
    UINT ms = fast ? 100 : 1000;
    if (!need && RunTimer)
    {
        KillTimer(HWindow, GC_TIMER_PROGRESS);
        RunTimer = false;
        RunTimerMs = 0;
    }
    else if (need && (!RunTimer || RunTimerMs != ms))
    {
        SetTimer(HWindow, GC_TIMER_PROGRESS, ms, NULL);
        RunTimer = true;
        RunTimerMs = ms;
    }
}

void CGcFrame::UpdateProgressStrip()
{
    const CGcPalette& p = GcPal();
    std::vector<CGcBandItem> items;
    std::wstring sig;
    unsigned long long now = GetTickCount64();
    std::shared_ptr<CGcOpRun> run = ShownRun();
    CSalGitStripKind kind = sgskNone;
    if (run)
    {
        kind = SalGitStripWanted(GcPwInputs(*run, true, now));
        if (kind == sgskNone && run == (Repo() != nullptr ? Repo()->Run : nullptr) && CloneRun && !CloneRun->Acknowledged)
        {
            // the active tab's run says nothing now: the clone's may
            run = CloneRun;
            kind = SalGitStripWanted(GcPwInputs(*run, true, now));
        }
    }
    StripRun = kind != sgskNone ? run : nullptr;
    // 503 (FR-011): shown, the strip stays its minimum second - of the active tab (another tab
    // starts again)
    int stripTab = Repo() != nullptr ? Repo()->Id : 0;
    if (stripTab != StripTab)
    {
        StripTab = stripTab;
        StripHold.Reset();
        StripLastRun = nullptr;
    }
    bool stripWanted = ErrorShown || StripRun != nullptr || FreeProgress;
    bool wasVisible = IsWindowVisible(ProgressBar.HWindow) != FALSE;
    bool stripOn = StripHold.Step(stripWanted, now);
    StripHolding = stripOn && !stripWanted;
    if (StripRun)
        StripLastRun = StripRun;
    // the probe seam: what the strip shows (1 running, 2 done, 3 cancelled, 4 failed, 5 the window's
    // own error, 6 a progress that is no run, 0 nothing)
    SetPropW(HWindow, L"TcGit.StripKind", (HANDLE)(INT_PTR)(ErrorShown ? 5 : StripRun   ? (int)kind
                                                                         : FreeProgress ? 6
                                                                                        : 0));
    int barPct = -2; // -2 = no bar
    if (ErrorShown)
    {
        // a message of the window's own (not an operation's run): as in 449
        StripRun = nullptr;
        CGcBandItem icon;
        icon.Kind = gbiIcon;
        icon.IconId = IDR_GCI_ERROR;
        icon.Color = p.BannerIcon[gbkError];
        items.push_back(icon);
        CGcBandItem t;
        t.Kind = gbiLabel;
        t.Text = ErrorLine;
        t.Tooltip = ErrorText;
        items.push_back(t);
        sig = L"E" + ErrorLine;
    }
    else if (StripRun && kind == sgskRunning)
    {
        CGcOpRun& r = *StripRun;
        CGcRunSnap s = r.Read();
        CGcBandItem icon;
        icon.Kind = gbiIcon;
        icon.IconId = r.IconId;
        items.push_back(icon);
        // 503 (FR-005, FR-006): the run's pace - the window's phase, bar and percent
        GcRunPace(r, now);
        int pct = r.ShownPct.Has ? r.ShownPct.Shown : -1;
        std::wstring phase = r.ShownPhase.Has ? r.ShownPhase.Shown : std::wstring();
        // "Fetch · Contacting origin...": one ellipsis (the operation's only without a phase, UX review 451)
        // a clone names its folder: "Clone c1 · Downloading objects" (UX review 451 R4: "Clone: Clone")
        std::wstring name = r.TabId == 0 && !r.Repo.empty() ? r.Name + L" " + r.Repo : r.Name;
        std::wstring label = r.State == sgrsStopping ? GcStr(IDS_PW_CANCELLING) : phase.empty() ? GcFormatStr(IDS_ST_RUNNING, name.c_str())
                                                                                                : name;
        if (s.Steps.size() >= 2 && s.Current >= 0)
            label += L" \x00B7 " + GcFormatStr(IDS_PW_STEPOF, s.Current + 1, (int)s.Steps.size());
        if (!phase.empty())
            label += L" \x00B7 " + phase;
        if (pct >= 0)
            label += L" " + GcFormatStr(IDS_PW_PERCENT, pct);
        CGcBandItem t;
        t.Kind = gbiLabel;
        t.Text = label;
        t.Tooltip = label;
        items.push_back(t);
        barPct = pct; // (stopping: the pace gives the activity bar)
        sig = L"R" + label;
    }
    else if (StripRun && kind == sgskFailed)
    {
        CGcOpRun& r = *StripRun;
        CGcBandItem icon;
        icon.Kind = gbiIcon;
        icon.IconId = IDR_GCI_ERROR;
        icon.Color = p.BannerIcon[gbkError];
        items.push_back(icon);
        CGcBandItem t;
        t.Kind = gbiLabel;
        t.Text = GcFormatStr(IDS_P_FAILED, r.Name.c_str()) + (r.Headline.empty() ? std::wstring() : L" " + r.Headline);
        // 458 review round 3 (B): what the end left (a failed clone's removed folder) before Git's message
        std::wstring outcome = GcPwOutcome(r);
        t.Tooltip = outcome.empty() ? r.Message : outcome + (r.Message.empty() ? std::wstring() : L"\r\n\r\n" + r.Message);
        items.push_back(t);
        sig = L"F" + t.Text;
    }
    else if (StripRun && (kind == sgskSucceeded || kind == sgskCancelled))
    {
        CGcOpRun& r = *StripRun;
        CGcBandItem icon;
        icon.Kind = gbiIcon;
        icon.IconId = kind == sgskSucceeded ? IDR_GCI_SUCCESS : IDR_GCI_INFO;
        icon.Color = p.BannerIcon[kind == sgskSucceeded ? gbkSuccess : gbkInfo];
        items.push_back(icon);
        CGcBandItem t;
        t.Kind = gbiLabel;
        t.Text = kind == sgskSucceeded ? GcFormatStr(IDS_PW_DONE, r.Name.c_str()) : GcFormatStr(IDS_P_CANCELLED, r.Name.c_str());
        if (kind == sgskCancelled)
            t.Tooltip = GcPwOutcome(r);
        items.push_back(t);
        sig = L"S" + t.Text + (r.HasMessage ? L"m" : L"");
    }
    else if (FreeProgress)
    {
        CGcBandItem t;
        t.Kind = gbiLabel;
        std::wstring s = GcFormatStr(IDS_ST_RUNNING, GcStr(FreeProgressOp).c_str());
        if (!FreeProgressText.empty())
            s += L"  " + FreeProgressText;
        if (FreeProgressPercent >= 0)
            s += L"  " + GcFormatStr(IDS_PW_PERCENT, FreeProgressPercent);
        t.Text = s;
        items.push_back(t);
        sig = L"P" + s;
    }
    else if (stripOn && wasVisible && StripLastRun && StripLastRun->State == sgrsSucceeded && !StripSig.empty() &&
             (StripSig[0] == L'R' || StripSig[0] == L'S' || StripSig[0] == L'H'))
    {
        // 503 (FR-011): held after a success it showed - "finished", as its window says. A failure,
        // a cancel or the window's own error closed by the user goes at once (review 1: a held
        // failure kept its buttons with nothing behind them)
        CGcBandItem icon;
        icon.Kind = gbiIcon;
        icon.IconId = IDR_GCI_SUCCESS;
        icon.Color = p.BannerIcon[gbkSuccess];
        items.push_back(icon);
        CGcBandItem t;
        t.Kind = gbiLabel;
        t.Text = GcFormatStr(IDS_PW_DONE, StripLastRun->Name.c_str());
        items.push_back(t);
        sig = L"H" + t.Text;
    }
    else
    {
        StripHold.Reset();
        StripHolding = false;
        StripLastRun = nullptr;
        if (IsWindowVisible(ProgressBar.HWindow))
        {
            ShowWindow(ProgressBar.HWindow, SW_HIDE);
            StripOverlay = false;
            Layout();
        }
        StripSig.clear();
        return;
    }
    CGcBandItem sp;
    sp.Kind = gbiSpacer;
    items.push_back(sp);
    // the right-hand group stays in place (S19): [bar][elapsed][Cancel][Details] / the end's buttons
    std::wstring elapsed;
    if (StripRun && kind == sgskRunning)
    {
        CGcOpRun& r = *StripRun;
        CGcBandItem bar;
        bar.Kind = gbiBar;
        bar.Percent = barPct;
        bar.MinWidthDip = 120;
        items.push_back(bar);
        CGcBandItem el;
        el.Kind = gbiCounter;
        elapsed = GcPwElapsed(now - r.StartTick);
        el.Text = elapsed;
        el.MinWidthDip = 40;
        items.push_back(el);
        CGcBandItem c;
        c.Kind = gbiButton;
        c.Id = CM_B_CANCEL;
        c.Text = GcStr(IDS_P_CANCEL);
        c.Enabled = r.CanCancel();
        if (!c.Enabled && r.State == sgrsRunning)
        {
            int icon;
            c.Tooltip = GcPwNote(r, r.Read(), &icon);
        }
        items.push_back(c);
        CGcBandItem d;
        d.Kind = gbiButton;
        d.Id = CM_B_DETAILS;
        d.Text = GcStr(IDS_P_DETAILS);
        items.push_back(d);
        sig += L"|" + std::to_wstring(barPct) + L"|" + elapsed + (c.Enabled ? L"1" : L"0") + c.Tooltip;
    }
    else if ((StripRun && kind == sgskFailed) || ErrorShown)
    {
        CGcBandItem d;
        d.Kind = gbiButton;
        d.Id = CM_B_DETAILS;
        d.Text = GcStr(IDS_P_DETAILS);
        items.push_back(d);
        CGcBandItem cp;
        cp.Kind = gbiButton;
        cp.Id = CM_B_COPYERROR;
        cp.Text = GcStr(IDS_P_COPY);
        items.push_back(cp);
    }
    if (ErrorShown || (StripRun && kind != sgskRunning))
    {
        CGcBandItem cl;
        cl.Kind = gbiButton;
        cl.Id = CM_B_CLOSEPANEL;
        cl.IconId = IDR_GCI_CLOSE;
        cl.Tooltip = GcStr(IDS_P_CLOSE);
        items.push_back(cl);
    }
    // the band's colours
    COLORREF bg = CLR_INVALID, fgc = CLR_INVALID;
    if (ErrorShown || kind == sgskFailed)
        bg = p.BannerBg[gbkError], fgc = p.BannerText;
    else if (StripRun && kind == sgskSucceeded)
        bg = p.BannerBg[gbkSuccess], fgc = p.BannerText;
    else if (StripRun && kind == sgskCancelled)
        bg = p.BannerBg[gbkInfo], fgc = p.BannerText;
    sig += L"#" + std::to_wstring(bg);
    if (sig != StripSig)
    {
        StripSig = sig;
        ProgressBar.Bg = bg;
        ProgressBar.Fg = fgc;
        ProgressBar.TopLine = true;
        ProgressBar.SetItems(items);
    }
    else if (barPct == -1)
        InvalidateRect(ProgressBar.HWindow, NULL, FALSE); // the moving part of an activity bar
    // 503 (FR-011): the strip of the active tab's operation lies over the views - they do not move
    // when it comes or goes (decided when it comes: the tab locked; kept while it shows that tab's run)
    CGcTabRepo* a = Repo();
    std::shared_ptr<CGcOpRun> sr = StripRun ? StripRun : StripLastRun;
    bool activeRun = a != nullptr && sr && sr == a->Run && !ErrorShown && !(FreeProgress && !StripRun);
    bool overlay = activeRun && (wasVisible ? StripOverlay : RepoLocked(a));
    if (!IsWindowVisible(ProgressBar.HWindow))
    {
        StripOverlay = overlay;
        ShowWindow(ProgressBar.HWindow, SW_SHOWNA);
        Layout();
    }
    else if (overlay != StripOverlay)
    {
        StripOverlay = overlay;
        Layout();
    }
}

void CGcFrame::UpdateTaskbar()
{
    // S9: an unacknowledged failure on any tab first; else the active tab's run; else the clone's
    int state = 0, value = 0;
    for (auto& t : Tabs)
        if (t->Run && t->Run->State == sgrsFailed && !t->Run->Acknowledged)
            state = 3, value = 100;
    if (state == 0)
    {
        std::shared_ptr<CGcOpRun> r;
        CGcTabRepo* repo = Repo();
        if (repo != nullptr && repo->Run && !SalGitRunEnded(repo->Run->State))
            r = repo->Run;
        else if (CloneRun && !SalGitRunEnded(CloneRun->State))
            r = CloneRun;
        if (r)
        {
            // 503 (FR-006): the bar's value - the window's and the strip's
            GcRunPace(*r, GetTickCount64());
            int pct = r->ShownPct.Has ? r->ShownPct.Shown : -1;
            if (r->State == sgrsRunning && pct >= 0)
                state = 1, value = pct;
            else
                state = 2;
        }
        else if (CloneRun && CloneRun->State == sgrsFailed && !CloneRun->Acknowledged)
            state = 3, value = 100;
    }
    if (state == TaskbarState && value == TaskbarValue)
        return;
    TaskbarState = state;
    TaskbarValue = value;
    SetPropW(HWindow, L"TcGit.TaskbarState", (HANDLE)(INT_PTR)state);
    if (Taskbar == nullptr)
    {
        ITaskbarList3* tb = nullptr;
        if (SUCCEEDED(CoCreateInstance(__uuidof(TaskbarList), NULL, CLSCTX_INPROC_SERVER, __uuidof(ITaskbarList3), (void**)&tb)) && tb != nullptr)
        {
            if (SUCCEEDED(tb->HrInit()))
                Taskbar = tb;
            else
                tb->Release();
        }
    }
    if (Taskbar == nullptr)
        return;
    static const TBPFLAG flags[] = {TBPF_NOPROGRESS, TBPF_NORMAL, TBPF_INDETERMINATE, TBPF_ERROR};
    Taskbar->SetProgressState(HWindow, flags[state]);
    if (state == 1 || state == 3)
        Taskbar->SetProgressValue(HWindow, (ULONGLONG)value, 100);
}

void CGcFrame::ReleaseRuns()
{
    if (Taskbar != nullptr)
    {
        Taskbar->SetProgressState(HWindow, TBPF_NOPROGRESS);
        Taskbar->Release();
        Taskbar = nullptr;
    }
}

bool CGcFrame::ProgressDialogMessage(MSG* msg)
{
    // the progress windows are modeless dialogs of this thread: Tab, Enter, Esc and mnemonics
    HWND w = msg->hwnd;
    while (w != NULL && GetPropW(w, L"TcGit.Progress") == NULL)
        w = (GetWindowLongPtrW(w, GWL_STYLE) & WS_CHILD) ? GetParent(w) : NULL;
    if (w == NULL)
        return false;
    if (msg->message == WM_KEYDOWN)
    {
        bool ctrl = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
        if (msg->wParam == VK_F6)
        {
            // F6 leaves the window for the Git window's panes (FR-026)
            FocusNextPane((GetKeyState(VK_SHIFT) & 0x8000) != 0);
            return true;
        }
        if (ctrl && msg->wParam == VK_TAB && Accel != NULL)
        {
            // Ctrl+Tab switches the tab; the window follows its tab (N13)
            MSG m = *msg;
            m.hwnd = HWindow;
            if (TranslateAcceleratorW(HWindow, Accel, &m))
                return true;
        }
    }
    return IsDialogMessageW(w, msg) != FALSE;
}

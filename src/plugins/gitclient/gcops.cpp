// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later
//
// gcops.cpp - safety snapshots, the operation journal, Undo, drafts and the command log (gcops.h).

#include "precomp.h"
#include "gcframe.h"
#include "gccmds.h"
#include "gcops.h"
#include "gcform.h"

// identity for the snapshot commits (they are never pushed; the user's identity may be unset)
static void GcSnapshotEnv(CGcRun* run)
{
    run->Env.push_back({L"GIT_AUTHOR_NAME", L"Tandem Commander"});
    run->Env.push_back({L"GIT_AUTHOR_EMAIL", L"git-client@tandemcommander.invalid"});
    run->Env.push_back({L"GIT_COMMITTER_NAME", L"Tandem Commander"});
    run->Env.push_back({L"GIT_COMMITTER_EMAIL", L"git-client@tandemcommander.invalid"});
}

std::string GcWriteIndexTree(const CGcRepoCtx& ctx)
{
    CGcResult r = GcRun(ctx.Make({L"write-tree"}));
    return r.Ok() ? SalGitTrimEol(r.Out) : std::string();
}

std::string GcRevParse(const CGcRepoCtx& ctx, const std::string& rev)
{
    CGcResult r = GcRun(ctx.Make({L"rev-parse", L"--verify", L"--quiet", L"--end-of-options", GcW(rev)}));
    return r.Ok() ? SalGitTrimEol(r.Out) : std::string();
}

static std::atomic<int> GcSnapshotCounter{0};

std::string GcMakeSnapshot(const CGcRepoCtx& ctx, const std::vector<std::string>& pathsIn, const std::string& op, std::wstring* err)
{
    // only files that exist (a deleted file has nothing to keep)
    std::vector<std::string> paths;
    std::wstring top = ctx.Top;
    if (!top.empty() && top.back() != L'\\')
        top += L'\\';
    for (const std::string& p : pathsIn)
    {
        DWORD a = GetFileAttributesW((top + GcW(SalGitToWindowsPath(p))).c_str());
        if (a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY) == 0)
            paths.push_back(p);
    }
    if (paths.empty())
        return std::string();
    // blobs of the files' bytes as they are (no clean filter: exactly what the user has)
    std::string in;
    for (const std::string& p : paths)
        in += p + "\n";
    CGcRun hr = ctx.Make({L"hash-object", L"-w", L"--no-filters", L"--stdin-paths"}, gccWrite);
    hr.HasStdin = true;
    hr.Stdin = in;
    CGcResult h = GcRun(hr);
    std::vector<std::string> oids = SalGitLines(h.Out);
    while (!oids.empty() && oids.back().empty())
        oids.pop_back();
    if (!h.Ok() || oids.size() != paths.size())
    {
        if (err != nullptr)
            *err = h.Message();
        return std::string();
    }
    std::vector<CSalGitTreeEntry> files;
    for (size_t i = 0; i < paths.size(); i++)
        files.push_back({paths[i], "100644", oids[i]});
    std::vector<CSalGitTreeEntry> trees;
    std::string root;
    for (const std::string& d : SalGitMktreeDirs(paths))
    {
        CGcRun mr = ctx.Make({L"mktree", L"-z"}, gccWrite);
        mr.HasStdin = true;
        mr.Stdin = SalGitMktreeInput(d, files, trees);
        CGcResult m = GcRun(mr);
        if (!m.Ok())
        {
            if (err != nullptr)
                *err = m.Message();
            return std::string();
        }
        std::string oid = SalGitTrimEol(m.Out);
        if (d.empty())
            root = oid;
        else
            trees.push_back({d, "040000", oid});
    }
    CGcRun cr = ctx.Make({L"commit-tree", GcW(root), L"-m", L"Tandem Commander snapshot before " + GcW(op)}, gccWrite);
    GcSnapshotEnv(&cr);
    CGcResult c = GcRun(cr);
    if (!c.Ok())
    {
        if (err != nullptr)
            *err = c.Message();
        return std::string();
    }
    std::string commit = SalGitTrimEol(c.Out);
    SYSTEMTIME st;
    GetSystemTime(&st);
    std::string ref = SalGitSnapshotRefName(st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond, ++GcSnapshotCounter);
    CGcResult u = GcRun(ctx.Make({L"update-ref", GcW(ref), GcW(commit)}, gccWrite));
    if (!u.Ok())
    {
        if (err != nullptr)
            *err = u.Message();
        return std::string();
    }
    return ref;
}

void GcPruneSnapshots(const CGcRepoCtx& ctx)
{
    CGcResult r = GcRun(ctx.Make({L"for-each-ref", L"--format=%(refname)%00%(creatordate:unix)", L"refs/tandem/safety"}));
    if (!r.Ok())
        return;
    std::vector<CSalGitSnapshotRef> refs;
    for (const std::string& l : SalGitLines(r.Out))
    {
        size_t z = l.find('\0');
        if (z == std::string::npos)
            continue;
        refs.push_back({l.substr(0, z), _atoi64(l.c_str() + z + 1)});
    }
    CGcConfig cfg = GcConfigGet();
    for (const std::string& name : SalGitSnapshotsToPrune(refs, (long long)time(NULL), cfg.Options.SnapshotDays, cfg.Options.SnapshotKeep))
        GcRun(ctx.Make({L"update-ref", L"-d", GcW(name)}, gccWrite));
}

// ---------------------------------------------------------------------------
// operations: one runner for every write / network operation of a tab

struct CGcRefState
{
    std::map<std::string, std::string> Refs; // refs/heads/*, refs/tags/* -> oid
    std::string HeadSym;                     // "refs/heads/main", "" = detached / none
    std::string HeadOid;
    bool Valid = false;
};

static CGcRefState GcReadRefState(const CGcRepoCtx& ctx)
{
    CGcRefState s;
    CGcResult r = GcRun(ctx.Make({L"for-each-ref", L"--format=%(refname)%00%(objectname)", L"refs/heads", L"refs/tags"}));
    if (!r.Ok())
        return s;
    for (const std::string& l : SalGitLines(r.Out))
    {
        size_t z = l.find('\0');
        if (z != std::string::npos)
            s.Refs[l.substr(0, z)] = l.substr(z + 1);
    }
    CGcResult h = GcRun(ctx.Make({L"symbolic-ref", L"-q", L"HEAD"}));
    if (h.Ok())
        s.HeadSym = SalGitTrimEol(h.Out);
    s.HeadOid = GcRevParse(ctx, "HEAD");
    s.Valid = true;
    return s;
}

// "name:old:new" moves between two states; a HEAD move (checkout) comes first, its old value is
// the branch's short name when HEAD was on a branch
static std::vector<std::string> GcRefMoves(const CGcRefState& a, const CGcRefState& b)
{
    std::vector<std::string> moves;
    if (!a.Valid || !b.Valid)
        return moves;
    bool headMoved = a.HeadSym != b.HeadSym || (a.HeadSym.empty() && a.HeadOid != b.HeadOid);
    if (headMoved && !b.HeadOid.empty())
    {
        std::string old = a.HeadSym.compare(0, 11, "refs/heads/") == 0 ? a.HeadSym.substr(11) : a.HeadOid;
        if (!old.empty())
            moves.push_back("HEAD:" + old + ":" + b.HeadOid);
    }
    for (auto& kv : a.Refs)
    {
        auto it = b.Refs.find(kv.first);
        std::string now = it == b.Refs.end() ? std::string() : it->second;
        if (now != kv.second)
            moves.push_back(kv.first + ":" + kv.second + ":" + now);
    }
    for (auto& kv : b.Refs)
        if (a.Refs.find(kv.first) == a.Refs.end())
            moves.push_back(kv.first + "::" + kv.second);
    return moves;
}

CGcJobStep GcPathStep(std::vector<std::wstring> args, const std::vector<std::string>& paths)
{
    CGcJobStep s;
    args.push_back(L"--pathspec-from-file=-");
    args.push_back(L"--pathspec-file-nul");
    s.Args = args;
    s.HasStdin = true;
    for (const std::string& p : paths)
        s.Stdin += p + std::string(1, '\0');
    return s;
}

static bool GcIsAuthError(const std::string& err)
{
    std::string e = SalGitLower(err);
    return e.find("authentication failed") != std::string::npos || e.find("could not read username") != std::string::npos ||
           e.find("could not read password") != std::string::npos || e.find("permission denied (publickey") != std::string::npos ||
           e.find("terminal prompts disabled") != std::string::npos;
}

bool GcRunJob(CGcFrame* f, CGcJob job)
{
    CGcTabRepo* repo = f->Repo();
    if (!f->BeginOp(repo, job.OpId))
        return false;
    int id = repo->Id;
    CGcRepoCtx ctx = repo->Ctx();
    std::shared_ptr<CGcCancel> cancel = repo->OpCancel;
    HWND hwnd = f->HWindow;
    struct COut
    {
        CGcResult Res;
        CSalGitJournalEntry Entry;
        std::wstring SnapshotError;
        std::string Helper;
    };
    auto out = std::make_shared<COut>();
    auto shared = std::make_shared<CGcJob>(std::move(job));
    GcAsync(
        hwnd,
        [ctx, cancel, out, shared, hwnd, id, f]()
        {
            const CGcJob& j = *shared;
            bool journal = !j.Op.empty();
            CGcRefState before;
            if (journal)
            {
                before = GcReadRefState(ctx);
                out->Entry.IndexBefore = GcWriteIndexTree(ctx);
            }
            if (!j.SnapshotPaths.empty())
            {
                out->Entry.Snapshot = GcMakeSnapshot(ctx, j.SnapshotPaths, j.Op, &out->SnapshotError);
                if (out->Entry.Snapshot.empty() && !out->SnapshotError.empty())
                    return; // nothing is thrown away without its snapshot
                out->Entry.Files = (int)j.SnapshotPaths.size();
            }
            if (!j.Snapshot.empty())
                out->Entry.Snapshot = j.Snapshot;
            out->Res.Started = true;
            for (const CGcJobStep& st : j.Steps)
            {
                CGcRun run = ctx.Make(st.Args, j.Class);
                run.Cancel = j.Class == gccWrite ? nullptr : cancel.get();
                run.HasStdin = st.HasStdin;
                run.Stdin = st.Stdin;
                run.Env = st.Env;
                if (j.Class == gccNetwork)
                {
                    run.OnProgress = [hwnd, id, f](const std::string& line)
                    {
                        CSalGitProgress p = SalGitParseProgress(line);
                        if (!p.Valid)
                            return;
                        std::wstring text = GcW(p.Phase);
                        int pct = p.Percent;
                        auto* fn = new std::function<void()>([f, id, text, pct]()
                                                             {
                            CGcTabRepo* r = f->TabById(id);
                            if (r != nullptr && r->BusyOp != 0 && r == f->Repo())
                                f->Progress(r->BusyOp, text, pct); });
                        if (!PostMessageW(hwnd, WM_GC_ASYNC, 0, (LPARAM)fn))
                            delete fn;
                    };
                }
                CGcResult r = GcRun(run);
                if (!r.Ok() && st.MayFail && !r.Cancelled)
                    continue;
                out->Res = r;
                if (!r.Ok())
                    break;
            }
            if (!out->Res.Ok() && GcIsAuthError(out->Res.Err))
                out->Helper = GcReadConfigValue(ctx, L"credential.helper");
            if (journal)
            {
                out->Entry.IndexAfter = GcWriteIndexTree(ctx);
                out->Entry.RefMoves = GcRefMoves(before, GcReadRefState(ctx));
            }
            if (!j.SnapshotPaths.empty())
                GcPruneSnapshots(ctx);
        },
        [f, id, out, shared]()
        {
            CGcTabRepo* repo = f->TabById(id);
            if (repo == nullptr)
                return;
            const CGcJob& j = *shared;
            f->EndOp(repo);
            CGcResult& r = out->Res;
            if (!out->SnapshotError.empty())
                r.Err = GcU8(out->SnapshotError), r.Exit = 1;
            if (!j.Op.empty() && r.Started)
            {
                CSalGitJournalEntry e = out->Entry;
                e.Time = GcJournalTime();
                e.Op = j.Op;
                e.Summary = j.Summary;
                e.Result = r.Ok() ? "ok" : "failed";
                GcJournalAdd(repo, e);
            }
            bool handled = false;
            if (j.After)
                handled = j.After(r);
            if (!handled)
            {
                if (r.Cancelled)
                    f->ShowInfo(GcFormatStr(IDS_P_CANCELLED, GcStr(j.OpId).c_str()));
                else if (!out->Helper.empty() || (!r.Ok() && GcIsAuthError(r.Err)))
                    f->ShowError(j.OpId, GcFormatStr(IDS_E_AUTH, GcW(out->Helper.empty() ? "?" : out->Helper).c_str()) + L"\n\n" + r.Message());
                else if (!r.Ok())
                    f->ShowError(j.OpId, !out->SnapshotError.empty() ? out->SnapshotError : r.Message());
            }
            GcPostMainRequest(gmrPanelRefresh, repo->Paths.TopLevel);
            f->Refresh(repo, j.RefreshHistory);
        });
    return true;
}

// ---------------------------------------------------------------------------
// journal

std::string GcJournalTime()
{
    SYSTEMTIME st;
    GetSystemTime(&st);
    char buf[40];
    sprintf_s(buf, "%04d-%02d-%02dT%02d:%02d:%02dZ", st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond);
    return buf;
}

static std::wstring GcJournalFile(CGcTabRepo* repo)
{
    std::wstring dir = GcRepoDataFolder(repo->Paths.Identity);
    return dir.empty() ? std::wstring() : dir + L"\\journal.log";
}

static void GcAppendFile(const std::wstring& file, const std::string& line)
{
    if (file.empty())
        return;
    HANDLE h = CreateFileW(file.c_str(), FILE_APPEND_DATA, FILE_SHARE_READ, NULL, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE)
        return;
    DWORD w;
    WriteFile(h, line.data(), (DWORD)line.size(), &w, NULL);
    CloseHandle(h);
}

void GcJournalAdd(CGcTabRepo* repo, const CSalGitJournalEntry& e)
{
    repo->LastOp = e;
    repo->LastOpValid = e.Result == "ok";
    GcAppendFile(GcJournalFile(repo), SalGitJournalFormat(e) + "\n");
}

static int GcOpNameId(const std::string& op)
{
    static const struct
    {
        const char* Op;
        int Id;
    } names[] = {
        {"stage", IDS_OP_STAGE},
        {"unstage", IDS_OP_UNSTAGE},
        {"discard", IDS_OP_DISCARD},
        {"commit", IDS_OP_COMMIT},
        {"amend", IDS_OP_COMMIT},
        {"checkout", IDS_OP_CHECKOUT},
        {"branch-create", IDS_OP_BRANCH},
        {"branch-delete", IDS_OP_DELETEBRANCH},
        {"tag-create", IDS_OP_TAG},
        {"tag-delete", IDS_OP_DELETETAG},
        {"merge", IDS_OP_MERGE},
        {"reset", IDS_OP_RESET},
        {"stash-drop", IDS_OP_STASHDROP},
        {"cherry-pick", IDS_OP_CHERRYPICK},
        {"revert", IDS_OP_REVERT},
        {"pull", IDS_OP_PULL},
        {"resolve", IDS_OP_RESOLVE},
        {"stop-tracking", IDS_OP_REMOVE},
        {"remove", IDS_OP_REMOVE},
        {"rebase", IDS_OP_REBASE},
    };
    for (auto& n : names)
        if (op == n.Op)
            return n.Id;
    return 0;
}

bool GcCanUndo(CGcTabRepo* repo, std::wstring* name)
{
    if (repo == nullptr || !repo->LastOpValid)
        return false;
    int id = GcOpNameId(repo->LastOp.Op);
    if (id == 0)
        return false;
    if (name != nullptr)
        *name = GcStr(id);
    return true;
}

// the undo of one journal entry (worker); returns an error text, "" on success
static std::wstring GcUndoEntry(const CGcRepoCtx& ctx, const CSalGitJournalEntry& e, const std::string& headBranch)
{
    auto changed = [&]()
    {
        int id = GcOpNameId(e.Op);
        return GcFormatStr(IDS_E_UNDO_CHANGED, id != 0 ? GcStr(id).c_str() : L"", GcStr(IDS_L_UNDO_MOVED).c_str());
    };
    auto run = [&](std::initializer_list<std::wstring> args)
    {
        CGcResult r = GcRun(ctx.Make(args, gccWrite));
        return r.Ok() ? std::wstring() : r.Message();
    };
    auto indexBack = [&]() -> std::wstring
    {
        if (e.IndexBefore.empty())
            return std::wstring();
        if (!e.IndexAfter.empty() && GcWriteIndexTree(ctx) != e.IndexAfter)
            return changed();
        return run({L"read-tree", GcW(e.IndexBefore)});
    };
    auto snapshotBack = [&]() -> std::wstring
    {
        if (e.Snapshot.empty())
            return std::wstring();
        // exactly the snapshot's files (a pathspec of the whole tree would delete the others)
        CGcResult ls = GcRun(ctx.Make({L"ls-tree", L"-r", L"-z", L"--name-only", L"--full-tree", GcW(e.Snapshot)}));
        if (!ls.Ok())
            return ls.Message();
        if (ls.Out.empty())
            return std::wstring();
        CGcRun rr = ctx.Make({L"restore", L"--source=" + GcW(e.Snapshot), L"--worktree", L"--pathspec-from-file=-", L"--pathspec-file-nul"}, gccWrite);
        rr.HasStdin = true;
        // the paths are literal: every command runs with --literal-pathspecs
        for (const std::string& p : SalGitSplit(ls.Out, '\0'))
            if (!p.empty())
                rr.Stdin += p + std::string(1, '\0');
        CGcResult r = GcRun(rr);
        return r.Ok() ? std::wstring() : r.Message();
    };
    std::wstring err;
    if (e.Op == "stage" || e.Op == "unstage" || e.Op == "stop-tracking")
    {
        err = indexBack();
        return err;
    }
    if (e.Op == "discard" || e.Op == "remove" || e.Op == "resolve")
    {
        err = snapshotBack();
        if (err.empty())
            err = indexBack();
        return err;
    }
    for (const std::string& m : e.RefMoves)
    {
        std::string name, oldOid, newOid;
        if (!SalGitSplitRefMove(m, &name, &oldOid, &newOid))
            continue;
        if (name == "HEAD")
        {
            // a checkout: back to the previous branch / commit when HEAD is still where it went
            std::string cur = GcRevParse(ctx, "HEAD");
            std::string want = GcRevParse(ctx, newOid);
            if (!want.empty() && cur != want)
                return changed();
            err = run({L"checkout", L"--end-of-options", GcW(oldOid)});
            if (!err.empty())
                return err;
            continue;
        }
        bool isHeadBranch = !headBranch.empty() && name == "refs/heads/" + headBranch;
        std::string cur = GcRevParse(ctx, name);
        if (newOid.empty() || SalGitIsZeroOid(newOid))
        {
            // the ref was deleted: create it again (only when nothing took its name)
            if (!cur.empty())
                return changed();
            err = run({L"update-ref", GcW(name), GcW(oldOid), L""});
        }
        else if (oldOid.empty() || SalGitIsZeroOid(oldOid))
        {
            // the ref was created: delete it when it did not move since
            if (cur != newOid)
                return changed();
            err = run({L"update-ref", L"-d", GcW(name), GcW(newOid)});
        }
        else if (isHeadBranch)
        {
            if (cur != newOid)
                return changed();
            // a commit is undone softly (its changes return to the index); the rest keeps local changes
            bool soft = e.Op == "commit" || e.Op == "amend";
            err = run({L"reset", soft ? L"--soft" : L"--keep", GcW(oldOid)});
        }
        else
            err = run({L"update-ref", GcW(name), GcW(oldOid), GcW(newOid)});
        if (!err.empty())
            return err;
    }
    if (e.Op == "stash-drop" && !e.Snapshot.empty())
        return run({L"stash", L"store", L"-m", GcW(e.Summary), GcW(e.Snapshot)});
    if (!e.Snapshot.empty())
        err = snapshotBack();
    if (err.empty() && e.Op == "reset")
        err = indexBack();
    return err;
}

void GcUndoLast(CGcFrame* f)
{
    CGcTabRepo* repo = f->Repo();
    std::wstring name;
    if (!GcCanUndo(repo, &name))
    {
        f->ShowInfo(GcStr(IDS_E_UNDO_NONE));
        return;
    }
    if (f->Box(GcFormatStr(IDS_Q_UNDO, name.c_str()), MB_YESNO | MB_ICONQUESTION) != IDYES)
        return;
    CSalGitJournalEntry e = repo->LastOp;
    std::string headBranch = repo->HeadBranch;
    if (!f->BeginOp(repo, IDS_OP_UNDO))
        return;
    int id = repo->Id;
    CGcRepoCtx ctx = repo->Ctx();
    auto err = std::make_shared<std::wstring>();
    GcAsync(
        f->HWindow, [ctx, e, headBranch, err]()
        { *err = GcUndoEntry(ctx, e, headBranch); },
        [f, id, err, e]()
        {
            CGcTabRepo* repo = f->TabById(id);
            if (repo == nullptr)
                return;
            f->EndOp(repo);
            if (!err->empty())
                f->ShowError(IDS_OP_UNDO, *err);
            else
            {
                CSalGitJournalEntry u;
                u.Time = GcJournalTime();
                u.Op = "undo";
                u.Result = "ok";
                u.Summary = e.Op;
                GcJournalAdd(repo, u);
                repo->LastOpValid = false; // one level: an undo is not undone
            }
            GcPostMainRequest(gmrPanelRefresh, repo->Paths.TopLevel);
            f->Refresh(repo, true);
        });
}

// ---------------------------------------------------------------------------
// drafts

void GcSaveDraft(CGcTabRepo* repo)
{
    std::wstring dir = GcRepoDataFolder(repo->Paths.Identity);
    if (dir.empty())
        return;
    std::wstring file = dir + L"\\draft.txt";
    if (repo->DraftMessage.empty() || !GcSaveHistoryAllowed())
    {
        DeleteFileW(file.c_str());
        return;
    }
    std::string u8 = GcU8(repo->DraftMessage);
    std::wstring tmp = file + L".tmp";
    HANDLE h = CreateFileW(tmp.c_str(), GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE)
        return;
    DWORD w;
    BOOL ok = WriteFile(h, u8.data(), (DWORD)u8.size(), &w, NULL) && w == u8.size();
    CloseHandle(h);
    if (ok)
        MoveFileExW(tmp.c_str(), file.c_str(), MOVEFILE_REPLACE_EXISTING);
    else
        DeleteFileW(tmp.c_str());
}

std::wstring GcLoadDraft(CGcTabRepo* repo)
{
    std::wstring dir = GcRepoDataFolder(repo->Paths.Identity);
    if (dir.empty())
        return std::wstring();
    HANDLE h = CreateFileW((dir + L"\\draft.txt").c_str(), GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (h == INVALID_HANDLE_VALUE)
        return std::wstring();
    LARGE_INTEGER sz;
    std::string data;
    if (GetFileSizeEx(h, &sz) && sz.QuadPart > 0 && sz.QuadPart < 4 * 1024 * 1024)
    {
        data.resize((size_t)sz.QuadPart);
        DWORD r = 0;
        if (!ReadFile(h, &data[0], (DWORD)data.size(), &r, NULL))
            data.clear();
        data.resize(r);
    }
    CloseHandle(h);
    return GcW(data);
}

// ---------------------------------------------------------------------------
// the command log: what the window ran, with exit codes and Git's output (FR-101)

void GcShowCommandLog(CGcFrame* f)
{
    CGcTabRepo* repo = f->Repo();
    std::vector<CGcLogEntry> entries;
    if (repo != nullptr)
        entries = repo->Log.Get();
    std::vector<std::wstring> items;
    for (auto it = entries.rbegin(); it != entries.rend(); ++it)
    {
        WCHAR t[32];
        swprintf_s(t, L"%02d:%02d:%02d", it->Time.wHour, it->Time.wMinute, it->Time.wSecond);
        std::wstring line = std::wstring(t) + L"  " + GcFormatStr(IDS_L_LOGEXIT, (int)it->Exit, (int)it->Ms) + L"  " + GcW(it->Command);
        items.push_back(line);
    }
    CGcForm form;
    form.Title = GcStr(IDS_L_LOGTITLE);
    form.WidthDip = 760;
    int list = form.AddList(std::wstring(), items, 12);
    int detail = form.AddMultiEdit(std::wstring(), std::wstring(), 10);
    form.Fields[detail].Mono = true;
    form.AddButton(IDOK, GcStr(IDS_P_CLOSE));
    form.AddButton(100, GcStr(IDS_P_COPY));
    form.AddButton(101, GcStr(IDS_L_CLEAR));
    auto detailOf = [entries](int sel)
    {
        if (sel < 0 || sel >= (int)entries.size())
            return std::wstring();
        const CGcLogEntry& e = entries[entries.size() - 1 - sel];
        std::string t = "$ git " + e.Command + "\n";
        if (!e.Out.empty())
            t += e.Out + (e.Out.back() == '\n' ? "" : "\n");
        if (!e.Err.empty())
            t += e.Err;
        std::wstring w = GcW(t), out;
        for (wchar_t c : w)
        {
            if (c == L'\n')
                out += L"\r\n";
            else if (c != L'\r')
                out += c;
        }
        return out;
    };
    form.OnChange = [&](CGcForm& fm, int field)
    {
        if (field == list)
            fm.SetValue(detail, detailOf(fm.Sel(list)));
    };
    form.Validate = [&](CGcForm& fm, int button)
    {
        if (button == 100)
        {
            std::wstring all;
            for (int i = 0; i < (int)entries.size(); i++)
                all += detailOf(i) + L"\r\n";
            GcCopyText(fm.Hwnd, all);
            return false;
        }
        if (button == 101 && repo != nullptr)
        {
            repo->Log.Clear();
            SendMessageW(fm.Fields[list].Ctl, LB_RESETCONTENT, 0, 0);
            fm.SetValue(detail, std::wstring());
            entries.clear();
            return false;
        }
        return true;
    };
    form.Show(f->HWindow);
}

void GcLogWindowClose()
{
}

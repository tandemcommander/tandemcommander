// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

#include "salgitrules.h"

// feature 545: the plug-ins act on exactly the chosen item - the wide variants of the exact path rules.

static BOOL ExactIs545(const WCHAR* path, const WCHAR* expected)
{
    WCHAR* p = SalExactPathWAlloc(path);
    BOOL ok = p != NULL && wcscmp(p, expected) == 0;
    if (p != NULL && !ok)
        printf("    exact form: '%ls', expected '%ls'\n", p, expected);
    free(p);
    return ok;
}

static void TestExactWide545()
{
    // the rule: the same answers as the UTF-8 variant
    static const struct
    {
        const char* U8;
        const WCHAR* W;
        BOOL Alters;
    } names[] = {
        {"C:\\T\\twin", L"C:\\T\\twin", FALSE},
        {"C:\\T\\twin.", L"C:\\T\\twin.", TRUE},
        {"C:\\T\\gap ", L"C:\\T\\gap ", TRUE},
        {"C:\\dir.\\x", L"C:\\dir.\\x", TRUE},
        {"C:\\T\\...", L"C:\\T\\...", TRUE},
        {"C:\\T\\.git", L"C:\\T\\.git", FALSE},
        {"C:\\T\\a.b", L"C:\\T\\a.b", FALSE},
        {"C:\\T\\con", L"C:\\T\\con", TRUE},
        {"C:\\T\\NUL.txt", L"C:\\T\\NUL.txt", FALSE},
        {"C:\\aux\\x", L"C:\\aux\\x", TRUE},
        {"C:\\T\\COM1", L"C:\\T\\COM1", TRUE},
        {"C:\\T\\COM0", L"C:\\T\\COM0", FALSE},
        {"C:\\T\\LPT9", L"C:\\T\\LPT9", TRUE},
        {"C:\\T\\COM\xC2\xB2", L"C:\\T\\COM\x00B2", TRUE},
        {"C:\\T\\COM\xC2\xB5", L"C:\\T\\COM\x00B5", FALSE},
        {"C:\\", L"C:\\", FALSE},
        {"\\\\srv.\\share.\\a", L"\\\\srv.\\share.\\a", FALSE},
        {"\\\\srv\\share\\a.\\b", L"\\\\srv\\share\\a.\\b", TRUE},
        {"\\\\srv\\share", L"\\\\srv\\share", FALSE},
        {"", L"", FALSE},
    };
    for (int i = 0; i < _countof(names); i++)
    {
        CHECK(SalPathWin32Alters(names[i].U8) == names[i].Alters);
        CHECK(SalPathWin32AltersW(names[i].W) == names[i].Alters);
    }
    CHECK(!SalPathWin32AltersW(NULL));
    // the wide variant looks behind the prefix, knows '/' and the steps
    CHECK(SalPathWin32AltersW(L"\\\\?\\C:\\T\\twin."));
    CHECK(!SalPathWin32AltersW(L"\\\\?\\C:\\T\\twin"));
    CHECK(SalPathWin32AltersW(L"\\\\?\\UNC\\srv\\share\\d.\\x"));
    CHECK(!SalPathWin32AltersW(L"\\\\?\\UNC\\srv.\\share.\\d\\x"));
    CHECK(!SalPathWin32AltersW(L"\\\\?\\Volume{1}\\a"));
    CHECK(SalPathWin32AltersW(L"\\\\?\\Volume{1}\\a."));
    CHECK(SalPathWin32AltersW(L"C:/T/dir./x"));
    CHECK(!SalPathWin32AltersW(L"C:\\T\\..\\.\\x"));
    CHECK(SalPathWin32AltersW(L"twin."));
    CHECK(SalPathWin32AltersW(L"..\\twin."));
    CHECK(!SalPathWin32AltersW(L"..\\twin"));
    CHECK(SalPathWin32AltersW(L"C:twin."));

    // the exact form
    CHECK(SalExactPathWAlloc(NULL) == NULL);
    CHECK(ExactIs545(L"C:\\T\\twin.", L"\\\\?\\C:\\T\\twin."));
    CHECK(ExactIs545(L"C:\\T\\twin", L"\\\\?\\C:\\T\\twin"));
    CHECK(ExactIs545(L"C:\\", L"\\\\?\\C:\\"));
    CHECK(ExactIs545(L"C:\\T\\", L"\\\\?\\C:\\T\\"));
    CHECK(ExactIs545(L"C:\\T\\*", L"\\\\?\\C:\\T\\*"));
    CHECK(ExactIs545(L"\\\\srv\\share\\gap ", L"\\\\?\\UNC\\srv\\share\\gap "));
    CHECK(ExactIs545(L"\\\\srv\\share", L"\\\\?\\UNC\\srv\\share"));
    CHECK(ExactIs545(L"//srv/share/a", L"\\\\?\\UNC\\srv\\share\\a"));
    CHECK(ExactIs545(L"C:/T/a b/c.", L"\\\\?\\C:\\T\\a b\\c."));
    // steps and doubled separators, as Windows resolves them - but no name loses its ending
    CHECK(ExactIs545(L"C:\\T\\.\\a", L"\\\\?\\C:\\T\\a"));
    CHECK(ExactIs545(L"C:\\T\\b.\\..\\a.", L"\\\\?\\C:\\T\\a."));
    CHECK(ExactIs545(L"C:\\..\\..\\a", L"\\\\?\\C:\\a"));
    CHECK(ExactIs545(L"\\\\srv\\share\\..\\a", L"\\\\?\\UNC\\srv\\share\\a"));
    CHECK(ExactIs545(L"C:\\T\\\\a\\\\b", L"\\\\?\\C:\\T\\a\\b"));
    CHECK(ExactIs545(L"C:\\T\\...\\a", L"\\\\?\\C:\\T\\...\\a"));
    // copied as they are
    CHECK(ExactIs545(L"\\\\?\\C:\\T\\twin.", L"\\\\?\\C:\\T\\twin."));
    CHECK(ExactIs545(L"\\\\.\\C:", L"\\\\.\\C:"));
    CHECK(ExactIs545(L"\\\\.\\pipe\\x", L"\\\\.\\pipe\\x"));
    CHECK(ExactIs545(L"a\\b.", L"a\\b."));
    CHECK(ExactIs545(L"C:a", L"C:a"));
    CHECK(ExactIs545(L"", L""));
    // there and back
    WCHAR* e = SalExactPathWAlloc(L"\\\\srv\\share\\d.\\x");
    CHECK(PlainIs542(e, L"\\\\srv\\share\\d.\\x"));
    free(e);
}

static bool NewNameIs545(const WCHAR* path, const WCHAR* want)
{
    WCHAR b[100];
    wcscpy_s(b, path);
    BOOL changed = SalNewNameLikeWindowsW(b);
    return wcscmp(b, want) == 0 && (changed != FALSE) == (wcscmp(path, want) != 0);
}

static void TestNewName545()
{
    CHECK(NewNameIs545(L"\\\\?\\C:\\dir.\\key.reg ", L"\\\\?\\C:\\dir.\\key.reg"));
    CHECK(NewNameIs545(L"\\\\?\\C:\\dir.\\key.reg. .", L"\\\\?\\C:\\dir.\\key.reg"));
    CHECK(NewNameIs545(L"\\\\?\\C:\\dir.\\key.reg", L"\\\\?\\C:\\dir.\\key.reg"));
    CHECK(NewNameIs545(L"\\\\?\\C:\\dir.\\...", L"\\\\?\\C:\\dir.\\")); // (a folder: refused by the caller)
    CHECK(NewNameIs545(L"", L"") && !SalNewNameLikeWindowsW(NULL));
}

// feature 545: which run of Git would touch another file than the one it names
static std::string AlteredOf545(std::vector<std::string> args, const std::string& input = std::string())
{
    return SalGitAlteredNameOf(args, input);
}

// the states a run compares, as "from>to" joined by blanks; "*" = every name of the index, "+" = the state
// files of Git, "[a..b]" = these commits done again, "-" = nothing moves
static std::string MoveOf545(const std::vector<std::string>& args)
{
    CSalGitMove m = SalGitMoveOf(SalGitCommandArgs(args));
    if (!m.Moves)
        return "-";
    std::string s = std::string(m.AnyName ? "*" : "") + (m.Resume ? "+" : "");
    for (const auto& p : m.Pairs)
        s += (s.empty() ? "" : " ") + p.first + ">" + p.second;
    for (const std::string& r : m.Replays)
        s += " [" + r + "]";
    return s;
}

static void TestGitMoves545()
{
    CHECK(MoveOf545({"switch", "--progress", "--no-guess", "--end-of-options", "b"}) == ">refs/heads/b >b");
    CHECK(MoveOf545({"switch", "-c", "new", "--track", "--end-of-options", "origin/x"}) == ">refs/heads/origin/x >origin/x");
    CHECK(MoveOf545({"switch", "-c", "new"}) == "-");
    CHECK(MoveOf545({"checkout", "main"}) == ">refs/heads/main >main");
    CHECK(MoveOf545({"checkout", "--no-recurse-submodules", "-m", "--pathspec-from-file=-", "--pathspec-file-nul"}) == "-");
    CHECK(MoveOf545({"checkout", "--ours", "--", "a"}) == "-");
    CHECK(MoveOf545({"reset", "--no-recurse-submodules", "--hard", "abc"}) == ">abc");
    CHECK(MoveOf545({"reset", "--hard"}) == ">HEAD");
    CHECK(MoveOf545({"reset", "--soft", "abc"}) == "-");
    CHECK(MoveOf545({"reset", "-q", "--", "."}) == "-");
    CHECK(MoveOf545({"merge", "--no-edit", "--autostash", "--end-of-options", "x"}) == ">x");
    CHECK(MoveOf545({"merge", "-m", "text", "x"}) == ">x");
    CHECK(MoveOf545({"merge", "--quit"}) == "-");
    CHECK(MoveOf545({"rebase", "--autostash", "--end-of-options", "x"}) == ">x [x..HEAD]");
    CHECK(MoveOf545({"rebase", "x", "b"}) == ">x >b [x..b]");
    CHECK(MoveOf545({"rebase", "--onto", "a", "b"}) == ">a [b..HEAD]");
    CHECK(MoveOf545({"rebase", "--onto", "a", "b", "c"}) == ">a >c [b..c]");
    CHECK(MoveOf545({"rebase"}) == "*");
    CHECK(MoveOf545({"rebase", "--continue"}) == "*+ >HEAD MERGE_AUTOSTASH^>MERGE_AUTOSTASH");
    CHECK(MoveOf545({"rebase", "--quit"}) == "-");
    CHECK(MoveOf545({"cherry-pick", "--skip"}) == "*+ >HEAD MERGE_AUTOSTASH^>MERGE_AUTOSTASH");
    CHECK(MoveOf545({"-c", "submodule.recurse=false", "merge", "--abort"}) == "*+ >HEAD MERGE_AUTOSTASH^>MERGE_AUTOSTASH");
    CHECK(MoveOf545({"cherry-pick", "-m", "1", "x", "y"}) == "x^1>x y^1>y");
    CHECK(MoveOf545({"cherry-pick", "a..b"}) == "* [a..b]");
    CHECK(MoveOf545({"revert", "--no-edit", "-m", "2", "x"}) == "x^2>x");
    CHECK(MoveOf545({"revert", "--no-edit", "x"}) == "x^>x");
    CHECK(MoveOf545({"stash", "pop"}) == "stash@{0}^>stash@{0}");
    CHECK(MoveOf545({"stash", "apply", "stash@{2}"}) == "stash@{2}^>stash@{2}");
    CHECK(MoveOf545({"stash", "drop", "stash@{2}"}) == "-");
    CHECK(MoveOf545({"stash", "push", "-m", "x"}) == "-");
    CHECK(MoveOf545({"pull", "--progress", "--no-edit"}) == ">FETCH_HEAD [FETCH_HEAD..HEAD]");
    CHECK(MoveOf545({"fetch", "origin"}) == "-");
    CHECK(MoveOf545({"commit", "-F", "-"}) == "MERGE_AUTOSTASH^>MERGE_AUTOSTASH");
    CHECK(MoveOf545({}) == "-");

    // the same file in the index and in a commit gives the same text
    std::string z(1, '\0');
    std::string index = "H 100644 aaa 0\ttwin." + z + "100644 bbb 0\tone.txt" + z + "100644 ccc 0\tdir./x" + z;
    std::string tree = "100644 blob aaa\ttwin." + z + "100644 blob ddd\tdir./x" + z + "100644 blob eee\tnew " + z;
    std::map<std::string, std::string> i = SalGitAlteredEntries(index), t = SalGitAlteredEntries(tree);
    CHECK(i.size() == 2 && t.size() == 3);
    CHECK(i["twin."] == t["twin."] && !i["twin."].empty());
    std::vector<std::string> d = SalGitAlteredChanged(i, t);
    CHECK(d.size() == 2 && d[0] == "dir./x" && d[1] == "new ");
    CHECK(SalGitAlteredChanged(i, i).empty());
    CHECK(SalGitAlteredChanged(i, {}).size() == 2);
    CHECK(SalGitAlteredEntries("100644 a 1\ttwin.") != SalGitAlteredEntries("100644 a 0\ttwin.")); // a conflict
    CHECK(SalGitAlteredEntries("").empty());
    // what Git was told not to look at in the work tree
    std::set<std::string> alone;
    i = SalGitAlteredEntries("S 100644 aaa 0\ta." + z + "h 100644 aaa 0\tb." + z + "H 100644 aaa 0\tc." + z + "S 100644 aaa 0\td" + z, &alone);
    CHECK(i.size() == 3 && i["a."] == i["c."] && i["a."] == t["twin."]);
    CHECK(alone.size() == 2 && alone.count("a.") == 1 && alone.count("b.") == 1);

    CHECK(SalGitMayEnterSubmodules({"switch", "--no-guess", "--end-of-options", "x"}));
    CHECK(SalGitMayEnterSubmodules({"pull", "--progress"}) && SalGitMayEnterSubmodules({"reset", "--hard"}));
    CHECK(!SalGitMayEnterSubmodules({"reset", "--no-recurse-submodules", "--hard", "x"}));
    CHECK(!SalGitMayEnterSubmodules({"reset", "-q", "--", "."}) && !SalGitMayEnterSubmodules({"merge", "x"}));
    CHECK(!SalGitMayEnterSubmodules({"rebase", "x"}) && !SalGitMayEnterSubmodules({}));

    CHECK(SalGitRunSweepsTracked({"lfs", "checkout"}) && SalGitRunSweepsTracked({"lfs", "pull"}));
    CHECK(!SalGitRunSweepsTracked({"lfs", "fetch"}) && !SalGitRunSweepsTracked({"lfs"}));

    // a change that may follow a rename of the current branch
    CHECK(SalGitChangeMayFollowRename("a.txt" + z, "one" + z + "twin." + z));
    CHECK(!SalGitChangeMayFollowRename("one" + z, "one" + z + "twin." + z));
    CHECK(SalGitChangeMayFollowRename("one" + z + "a.txt", "one" + z));
    CHECK(!SalGitChangeMayFollowRename("", "one" + z) && !SalGitChangeMayFollowRename("", ""));

    // the queue of a stopped rebase or cherry-pick
    CHECK(SalGitTodoCommits("pick 0123abcd first\nfixup -C 0123abce x\r\nmerge -C 0123abcf side # t\np 0123abd0") ==
          "0123abcd\n0123abce\n0123abcf\n0123abd0\n");
    CHECK(SalGitTodoCommits("# pick 0123abcd\n\nexec 0123abcd\nlabel 0123abcd\nreset 0123abcd\nbreak\nnoop\nedit xyz1\nmerge side").empty());
    CHECK(SalGitTodoCommits("").empty());

    // putting the changes aside is a stash
    CHECK(SalGitRunSweepsTracked({"merge", "--no-edit", "--autostash", "--end-of-options", "x"}));
    CHECK(SalGitRunSweepsTracked({"rebase", "--autostash", "--end-of-options", "x"}));
    CHECK(!SalGitRunSweepsTracked({"rebase", "--no-autostash", "x"}));
    CHECK(SalGitAutostashSettings({"merge", "x"}) == std::vector<std::string>({"merge.autoStash"}));
    CHECK(SalGitAutostashSettings({"rebase", "x"}) == std::vector<std::string>({"rebase.autoStash"}));
    CHECK(SalGitAutostashSettings({"pull", "--progress"}).size() == 2);
    CHECK(SalGitAutostashSettings({"rebase", "--no-autostash", "x"}).empty());
    CHECK(SalGitAutostashSettings({"rebase", "--continue"}).empty());
    CHECK(SalGitAutostashSettings({"switch", "x"}).empty() && SalGitAutostashSettings({}).empty());
}

static void TestGitNames545()
{
    CHECK(SalGitNameAltered("twin."));
    CHECK(SalGitNameAltered("dir./x"));
    CHECK(SalGitNameAltered("a/gap /b"));
    CHECK(SalGitNameAltered("rep./")); // a folder Git lists whole
    CHECK(SalGitNameAltered("a/con"));
    CHECK(!SalGitNameAltered("twin"));
    CHECK(!SalGitNameAltered("a/b/"));
    CHECK(!SalGitNameAltered("./a/../b"));
    CHECK(!SalGitNameAltered(".gitignore"));
    CHECK(!SalGitNameAltered(""));
    CHECK(SalGitNameAltered("C:\\repos\\rep."));
    CHECK(!SalGitNameAltered("C:\\repos\\rep"));
    CHECK(SalGitFirstAltered(std::string("a\0b/c.\0d.\0", 9)) == "b/c.");
    CHECK(SalGitFirstAltered(std::string("a\0d.", 4)) == "d.");
    CHECK(SalGitFirstAltered(std::string("a\0b\0", 4)).empty());
    CHECK(SalGitFirstAltered(std::string()).empty());

    // the commands that take every untracked file
    CHECK(SalGitRunSweepsUntracked({"add", "-A"}));
    CHECK(SalGitRunSweepsUntracked({"stash", "push", "--include-untracked", "-m", "x"}));
    CHECK(SalGitRunSweepsUntracked({"stash", "push", "--keep-index", "-u"}));
    CHECK(SalGitRunSweepsUntracked({"clean", "-f"}));
    CHECK(!SalGitRunSweepsUntracked({"stash", "push", "-m", "x"}));
    CHECK(!SalGitRunSweepsUntracked({"stash", "pop"}));
    CHECK(!SalGitRunSweepsUntracked({"add", "--", "-A"}));
    CHECK(!SalGitRunSweepsUntracked({"add", "--pathspec-from-file=-"}));
    CHECK(!SalGitRunSweepsUntracked({"commit", "-F", "-"}));
    CHECK(!SalGitRunSweepsUntracked({}));

    // the commands that read or write every file of the index
    CHECK(SalGitRunSweepsTracked({"add", "-A"}));
    CHECK(SalGitRunSweepsTracked({"add", "-u"}));
    CHECK(SalGitRunSweepsTracked({"commit", "-a", "-m", "x"}));
    CHECK(SalGitRunSweepsTracked({"stash"}));
    CHECK(SalGitRunSweepsTracked({"stash", "push", "-m", "x"}));
    CHECK(SalGitRunSweepsTracked({"stash", "-u"}));
    CHECK(SalGitRunSweepsTracked({"reset", "--no-recurse-submodules", "--hard", "abc"}));
    CHECK(SalGitRunSweepsTracked({"reset", "--keep", "abc"}));
    CHECK(SalGitRunSweepsTracked({"checkout", "--force", "main"}));
    CHECK(!SalGitRunSweepsTracked({"reset", "--soft", "abc"}));
    CHECK(!SalGitRunSweepsTracked({"reset", "-q", "--", "."}));
    CHECK(!SalGitRunSweepsTracked({"stash", "list"}));
    CHECK(!SalGitRunSweepsTracked({"stash", "pop"}));
    CHECK(!SalGitRunSweepsTracked({"stash", "store", "-m", "x", "abc"}));
    CHECK(!SalGitRunSweepsTracked({"commit", "-F", "-"}));
    CHECK(!SalGitRunSweepsTracked({"add", "--", "-A"}));
    CHECK(!SalGitRunSweepsTracked({"checkout", "main"})); // (judged by the names that differ, below)
    CHECK(!SalGitRunSweepsTracked({}));
    TestGitMoves545();
    TestNewName545();
    // the names are asked for by patterns; a stash with untracked files needs Git's own ':/'
    CHECK(!SalGitLiteralPathspecsFor(SalGitAlteredTrackedArgs()));
    CHECK(!SalGitLiteralPathspecsFor(SalGitAlteredTouchedArgs("a..b")));
    CHECK(!SalGitLiteralPathspecsFor(SalGitAlteredTouchedArgs("")));
    CHECK(SalGitLiteralPathspecsFor({"log", "-z", "--stat", "abc", "--", "*."}));
    CHECK(SalGitLiteralPathspecsFor({"log"}) && SalGitLiteralPathspecsFor({"ls-files"}));
    CHECK(SalGitLiteralPathspecsFor({"ls-files", "-z", "--", "*."}));
    CHECK(!SalGitLiteralPathspecsFor({"stash", "push", "--include-untracked", "-m", "x"}));
    CHECK(SalGitLiteralPathspecsFor({"stash", "push", "-m", "x"}));
    CHECK(SalGitLiteralPathspecsFor({"stash", "push", "-u", "--", "a*"}));
    CHECK(SalGitLiteralPathspecsFor({"add", "-A"}));

    const std::string in("plain\0dir./x\0", 13);
    // the work tree is read, written or cleaned
    CHECK(AlteredOf545({"add", "--pathspec-from-file=-", "--pathspec-file-nul"}, in) == "dir./x");
    CHECK(AlteredOf545({"add", "-f", "--", "a", "twin."}) == "twin.");
    CHECK(AlteredOf545({"rm", "-r", "-f", "--quiet", "--pathspec-from-file=-", "--pathspec-file-nul"}, in) == "dir./x");
    CHECK(AlteredOf545({"restore", "--no-recurse-submodules", "--worktree", "--pathspec-from-file=-"}, in) == "dir./x");
    CHECK(AlteredOf545({"restore", "--source=HEAD", "--staged", "--worktree", "--pathspec-from-file=-"}, in) == "dir./x");
    CHECK(AlteredOf545({"restore", "--pathspec-from-file=-"}, in) == "dir./x");
    CHECK(AlteredOf545({"checkout", "--ours", "--pathspec-from-file=-"}, in) == "dir./x");
    CHECK(AlteredOf545({"mergetool", "--no-prompt", "--", "a", "gap "}) == "gap ");
    CHECK(AlteredOf545({"hash-object", "-w", "--no-filters", "--stdin-paths"}, "a\ntwin.\nb\n") == "twin.");
    CHECK(AlteredOf545({"diff", "--no-index", "--", "/dev/null", "twin."}) == "twin.");
    CHECK(AlteredOf545({"diff", "-U3", "--", "twin."}) == "twin.");
    CHECK(AlteredOf545({"diff", "HEAD", "--", "twin."}) == "twin.");
    CHECK(AlteredOf545({"lfs", "track", "--filename", "twin."}) == "twin.");
    CHECK(AlteredOf545({"clone", "--progress", "--end-of-options", "https://h/r", "C:\\a\\rep."}) == "C:\\a\\rep.");
    CHECK(AlteredOf545({"clone", "--end-of-options", "C:\\a\\rep.", "C:\\b\\rep"}) == "C:\\a\\rep.");
    CHECK(AlteredOf545({"clone", "--end-of-options", "file:///C:/a/rep.", "C:\\b\\rep"}) == "C:/a/rep.");
    CHECK(AlteredOf545({"clone", "--end-of-options", "\\\\srv\\share\\rep.", "C:\\b\\rep"}) == "\\\\srv\\share\\rep.");
    CHECK(AlteredOf545({"clone", "--end-of-options", "C:/a/rep", "C:\\b\\rep"}).empty());
    CHECK(AlteredOf545({"clone", "--end-of-options", "https://h./r.", "C:\\b\\rep"}).empty()); // an address
    CHECK(AlteredOf545({"clone", "--end-of-options", "git@h:a/r.", "C:\\b\\rep"}).empty());
    CHECK(AlteredOf545({"apply", "--reverse", "-"}, "diff --git a/dir./x b/dir./x\n--- a/dir./x\n+++ b/dir./x\n@@ -1 +1 @@\n-a\n+b\n") == "dir./x");
    CHECK(AlteredOf545({"apply", "-"}, "--- /dev/null\r\n+++ \"b/twin.\"\r\n@@ -0,0 +1 @@\n+b\n") == "twin.");
    // only the index or the history: any name may be given
    CHECK(AlteredOf545({"rm", "--cached", "-r", "--quiet", "--pathspec-from-file=-"}, in).empty());
    CHECK(AlteredOf545({"restore", "--staged", "--pathspec-from-file=-"}, in).empty());
    CHECK(AlteredOf545({"reset", "-q", "--", "twin."}).empty());
    CHECK(AlteredOf545({"diff", "--cached", "--", "twin."}).empty());
    CHECK(AlteredOf545({"diff", "abc", "def", "--", "twin."}).empty());
    CHECK(AlteredOf545({"show", "abc", "--", "twin."}).empty());
    CHECK(AlteredOf545({"ls-files", "-z", "--", "twin."}).empty());
    CHECK(AlteredOf545({"apply", "--cached", "-"}, "--- a/twin.\n+++ b/twin.\n@@ -1 +1 @@\n").empty());
    CHECK(AlteredOf545({"apply", "-"}, "--- a/x\n+++ b/x\n@@ -1,2 +1,2 @@\n--- a/twin.\n+++ b/twin.\n").empty()); // the text of a hunk
    // ordinary names, no names
    CHECK(AlteredOf545({"add", "--pathspec-from-file=-"}, std::string("a\0b/c\0", 6)).empty());
    CHECK(AlteredOf545({"clone", "--", "https://h/r", "C:\\a\\rep"}).empty());
    CHECK(AlteredOf545({"commit", "-F", "-"}, "a message about dir./x\n").empty());
    CHECK(AlteredOf545({"status"}).empty());
    CHECK(AlteredOf545({}).empty());
}

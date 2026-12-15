// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later
//
// git493_tests.inc - feature 493 (the Git Client's trust decision follows a configuration changed in
// an open tab): saltests of CSalGitTrustState, SalGitTrustRescanned and SalGitTrustAccept in
// src/common/salgitrules.h (contract specs/493-git-trust-stale/contracts/trust-state.md).
// Included by saltests.cpp after git455_tests.inc (which includes salgitrules.h).

static bool Git493Has(const std::vector<std::string>& v, const char* s)
{
    return std::find(v.begin(), v.end(), std::string(s)) != v.end();
}

static void TestGitTrustState493()
{
    std::vector<CSalGitTrustFinding> none;
    std::vector<CSalGitTrustFinding> fsm = {{"core.fsmonitor", "C:/x/m.exe", ""}};
    std::vector<CSalGitTrustFinding> editor = {{"core.editor", "notepad.exe", ""}};
    std::vector<CSalGitTrustFinding> editorFilter = {{"core.editor", "notepad.exe", ""}, {"filter.y.clean", "C:/x/f.exe", ""}};
    std::vector<CSalGitTrustFinding> hook = {{"hook:post-index-change", "40:01", ""}};
    std::vector<CSalGitTrustFinding> hookTouched = {{"hook:post-index-change", "40:02", ""}};
    std::vector<CSalGitTrustFinding> include = {{"include.path", "../shared.cfg", ""}};

    // a tab opened without findings (trusted, any stored value) stays trusted while nothing is found
    {
        CSalGitTrustState s;
        s.TrustValue = 0;
        CHECK(!SalGitTrustRescanned(s, none));
        CHECK(!s.Untrusted && s.Neutralize.empty() && !s.Rescan);
    }
    // ... and drops to Open Safely when a program key appears (the measured fsmonitor case)
    {
        CSalGitTrustState s;
        CHECK(SalGitTrustRescanned(s, fsm));
        CHECK(s.Untrusted);
        CHECK(Git493Has(s.Neutralize, "core.fsmonitor="));
        CHECK(s.Findings.size() == 1 && s.Findings[0].Key == "core.fsmonitor");
    }
    // ... and when a hook appears (hooks go off by the untrusted switches, nothing to neutralize)
    {
        CSalGitTrustState s;
        CHECK(SalGitTrustRescanned(s, hook));
        CHECK(s.Untrusted && s.Neutralize.empty());
    }
    // a tab trusted with findings stays trusted while the set is the trusted one
    {
        CSalGitTrustState s;
        s.TrustValue = SalGitTrustHash(hook);
        s.Findings = hook;
        CHECK(!SalGitTrustRescanned(s, hook));
        CHECK(!s.Untrusted);
        // ... the hook replaced (another size / time): the set differs - Open Safely
        CHECK(SalGitTrustRescanned(s, hookTouched));
        CHECK(s.Untrusted);
    }
    // a trusted tab whose findings vanish stays trusted (nothing runs); the same set back: trusted
    {
        CSalGitTrustState s;
        s.TrustValue = SalGitTrustHash(editor);
        s.Findings = editor;
        CHECK(!SalGitTrustRescanned(s, none));
        CHECK(!s.Untrusted);
        CHECK(!SalGitTrustRescanned(s, editor));
        CHECK(!s.Untrusted);
        // ... a key added to the trusted set: Open Safely, both keys off
        CHECK(SalGitTrustRescanned(s, editorFilter));
        CHECK(s.Untrusted);
        CHECK(Git493Has(s.Neutralize, "core.editor=") && Git493Has(s.Neutralize, "filter.y.clean=") &&
              Git493Has(s.Neutralize, "filter.y.required=false"));
    }
    // a tab opened safely switches off a key found later (no include needed) and shows it
    {
        CSalGitTrustState s;
        s.Untrusted = true;
        s.Findings = editor;
        s.Neutralize = SalGitNeutralizeArgs(editor);
        CHECK(SalGitTrustRescanned(s, editorFilter));
        CHECK(s.Untrusted);
        CHECK(Git493Has(s.Neutralize, "filter.y.clean=") && Git493Has(s.Neutralize, "core.editor="));
        CHECK(s.Findings.size() == 2);
        // the same scan again: nothing changed for the window
        CHECK(!SalGitTrustRescanned(s, editorFilter));
        // the keys vanish: still untrusted, nothing switched on again
        CHECK(SalGitTrustRescanned(s, none));
        CHECK(s.Untrusted && s.Findings.empty());
        CHECK(Git493Has(s.Neutralize, "filter.y.clean=") && Git493Has(s.Neutralize, "core.editor="));
    }
    // a scan never makes a tab trusted, even when the findings match a trusted value
    {
        CSalGitTrustState s;
        s.Untrusted = true;
        s.TrustValue = SalGitTrustHash(editor);
        SalGitTrustRescanned(s, editor);
        CHECK(s.Untrusted);
    }
    // an include: a full rescan at every batch start, trusted or not; without it, none
    {
        CSalGitTrustState s;
        s.TrustValue = SalGitTrustHash(include);
        CHECK(!SalGitTrustRescanned(s, include));
        CHECK(!s.Untrusted && s.Rescan);
        CHECK(SalGitTrustRescanned(s, fsm));
        CHECK(!s.Rescan);
    }

    // Trust stores exactly the shown set's value and trusts only that set
    {
        CSalGitTrustState s;
        s.Untrusted = true;
        s.Findings = editorFilter;
        s.Neutralize = SalGitNeutralizeArgs(editorFilter);
        uint32_t shown = SalGitTrustHash(editorFilter);
        CHECK(SalGitTrustAccept(s, shown));
        CHECK(!s.Untrusted && s.Neutralize.empty() && s.TrustValue == shown);
        // trusted now: the same set again stays trusted
        CHECK(!SalGitTrustRescanned(s, editorFilter));
        CHECK(!s.Untrusted);
    }
    // the findings changed while the question was open: the shown value is kept, the tab stays off
    {
        CSalGitTrustState s;
        s.Untrusted = true;
        s.Findings = editor;
        s.Neutralize = SalGitNeutralizeArgs(editor);
        uint32_t shown = SalGitTrustHash(editor);
        SalGitTrustRescanned(s, editorFilter); // (a command found the filter meanwhile)
        CHECK(!SalGitTrustAccept(s, shown));
        CHECK(s.Untrusted && s.TrustValue == shown);
        CHECK(Git493Has(s.Neutralize, "filter.y.clean="));
        // the question asked again lists the current set; Trust of that set trusts
        CHECK(SalGitTrustAccept(s, SalGitTrustHash(s.Findings)));
        CHECK(!s.Untrusted);
    }
    // an untrusted tab whose findings vanished can still be trusted (the empty set shown)
    {
        CSalGitTrustState s;
        s.Untrusted = true;
        SalGitTrustRescanned(s, none);
        CHECK(SalGitTrustAccept(s, SalGitTrustHash(none)));
        CHECK(!s.Untrusted);
    }
    // the set comparison: order, value and place count
    CHECK(SalGitTrustSameFindings(editorFilter, editorFilter));
    CHECK(!SalGitTrustSameFindings(editor, editorFilter));
    CHECK(!SalGitTrustSameFindings(hook, hookTouched));
    std::vector<CSalGitTrustFinding> inSub = {{"core.editor", "notepad.exe", "sub"}};
    CHECK(!SalGitTrustSameFindings(editor, inSub));

    // review 1 (S2): the Git Client's own change of a trusted tab's configuration
    std::vector<std::pair<std::string, std::string>> lfs = SalGitLfsInstallWrites();
    std::vector<std::pair<std::string, std::string>> gcm = {{"credential.helper", "manager"}};
    std::vector<CSalGitTrustFinding> editorLfs = {{"core.editor", "notepad.exe", ""},
                                                  {"filter.lfs.clean", "git-lfs clean -- %f", ""},
                                                  {"filter.lfs.smudge", "git-lfs smudge -- %f", ""},
                                                  {"filter.lfs.process", "git-lfs filter-process", ""},
                                                  {"hook:pre-push", "120:0a", ""},
                                                  {"hook:post-checkout", "120:0b", ""}};
    // review 2 (N-A): the hooks' texts as git-lfs 3.7.1 wrote them (read back from the files)
    auto lfsHook = [](const std::string& name)
    {
        return "#!/bin/sh\ncommand -v git-lfs >/dev/null 2>&1 || { printf >&2 \"\\n%s\\n\\n\" \"This repository is "
               "configured for Git LFS but 'git-lfs' was not found on your path. If you no longer wish to use Git LFS, "
               "remove this hook by deleting the '" +
               name + "' file in the hooks directory (set by 'core.hookspath'; usually '.git/hooks').\"; exit 2; }\ngit lfs " +
               name + " \"$@\"\n";
    };
    std::map<std::string, std::string> lfsTexts = {{"hook:pre-push", lfsHook("pre-push")},
                                                   {"hook:post-checkout", lfsHook("post-checkout")}};
    // Enable LFS in a trusted tab: stays trusted, the new set is the trusted one (its value to store)
    {
        CSalGitTrustState before;
        before.Findings = editor;
        before.TrustValue = SalGitTrustHash(editor);
        CSalGitTrustState s = before;
        CHECK(SalGitTrustRescanned(s, editorLfs)); // (what a run's check alone would do: the drop)
        CHECK(s.Untrusted);
        CHECK(SalGitTrustOwnWrite(s, before, editorLfs, lfs, lfsTexts));
        CHECK(!s.Untrusted && s.Neutralize.empty());
        CHECK(s.TrustValue == SalGitTrustHash(editorLfs));
        CHECK(SalGitTrustSameFindings(s.Findings, editorLfs));
        CHECK(!SalGitTrustRescanned(s, editorLfs)); // the next check keeps it trusted
        CHECK(!s.Untrusted);
    }
    // ... also from a tab trusted with no findings at all
    {
        CSalGitTrustState before, s;
        std::vector<CSalGitTrustFinding> onlyLfs(editorLfs.begin() + 1, editorLfs.end());
        CHECK(SalGitTrustOwnWrite(s, before, onlyLfs, lfs, lfsTexts));
        CHECK(!s.Untrusted && s.TrustValue == SalGitTrustHash(onlyLfs));
    }
    // a finding the change did not write (an fsmonitor beside it) refuses - nothing changed
    {
        CSalGitTrustState before;
        before.Findings = editor;
        before.TrustValue = SalGitTrustHash(editor);
        std::vector<CSalGitTrustFinding> more = editorLfs;
        more.push_back({"core.fsmonitor", "C:/x/m.exe", ""});
        CSalGitTrustState s = before;
        SalGitTrustRescanned(s, more);
        CSalGitTrustState kept = s;
        CHECK(!SalGitTrustOwnWrite(s, before, more, lfs, lfsTexts));
        CHECK(s.Untrusted && SalGitTrustSameFindings(s.Findings, kept.Findings) && s.TrustValue == kept.TrustValue);
    }
    // a written key with another value (a filter command that is not git-lfs) refuses
    {
        CSalGitTrustState before;
        std::vector<CSalGitTrustFinding> evil = {{"filter.lfs.clean", "C:/x/evil.exe", ""}};
        CSalGitTrustState s;
        CHECK(!SalGitTrustOwnWrite(s, before, evil, lfs));
        std::vector<CSalGitTrustFinding> other = {{"credential.helper", "C:/x/steal.exe", ""}};
        CHECK(!SalGitTrustOwnWrite(s, before, other, gcm));
        std::vector<CSalGitTrustFinding> mgr = {{"credential.helper", "manager", ""}};
        CHECK(SalGitTrustOwnWrite(s, before, mgr, gcm));
    }
    // a written key in a submodule is not the change's (it writes the repository itself)
    {
        CSalGitTrustState before, s;
        std::vector<CSalGitTrustFinding> sub = {{"credential.helper", "manager", "sub"}};
        CHECK(!SalGitTrustOwnWrite(s, before, sub, gcm));
    }
    // a tab that was not trusted before the change is never made trusted by it
    {
        CSalGitTrustState before;
        before.Untrusted = true;
        before.Findings = editor;
        CSalGitTrustState s = before;
        CHECK(!SalGitTrustOwnWrite(s, before, editorLfs, lfs, lfsTexts));
        CHECK(s.Untrusted);
    }
    // a finding removed by the change (GCM unsets other helpers) does not refuse
    {
        CSalGitTrustState before;
        before.Findings = {{"credential.helper", "store", ""}, {"core.editor", "notepad.exe", ""}};
        CSalGitTrustState s;
        std::vector<CSalGitTrustFinding> after = {{"core.editor", "notepad.exe", ""}, {"credential.helper", "manager", ""}};
        CHECK(SalGitTrustOwnWrite(s, before, after, gcm));
        CHECK(!s.Untrusted);
    }
    // review 2 (N-A): a hook the change names is its own only with git-lfs's text
    {
        CHECK(SalGitIsLfsHookText("pre-push", lfsHook("pre-push")));
        std::string crlf = lfsHook("post-merge");
        for (size_t i = crlf.find('\n'); i != std::string::npos; i = crlf.find('\n', i + 2))
            crlf.insert(i, "\r");
        CHECK(SalGitIsLfsHookText("post-merge", crlf));
        std::string noEnd = lfsHook("post-commit");
        noEnd.pop_back();
        CHECK(SalGitIsLfsHookText("post-commit", noEnd));
        // a message with "\n" inside the quotes
        CHECK(SalGitIsLfsHookText("pre-push", "#!/bin/sh\ncommand -v git-lfs >/dev/null 2>&1 || { printf >&2 \"\\n%s\\n\\n\" \"This "
                                              "repository is configured for Git LFS but 'git-lfs' was not found on your path. "
                                              "If you no longer wish to use Git LFS, remove this hook by deleting "
                                              ".git/hooks/pre-push.\\n\"; exit 2; }\ngit lfs pre-push \"$@\"\n"));
        // git-lfs 2.x and 3.0 (lfs/hook.go): an echo instead of the printf (review 3, N1)
        std::string echo2 = "#!/bin/sh\ncommand -v git-lfs >/dev/null 2>&1 || { echo >&2 \"\\nThis repository is configured for Git "
                            "LFS but 'git-lfs' was not found on your path. If you no longer wish to use Git LFS, remove this hook "
                            "by deleting .git/hooks/pre-push.\\n\"; exit 2; }\ngit lfs pre-push \"$@\"\n";
        CHECK(SalGitIsLfsHookText("pre-push", echo2));
        std::string echoSub = echo2;
        echoSub.replace(echoSub.find("This repository"), 4, "$(x)");
        CHECK(!SalGitIsLfsHookText("pre-push", echoSub));
        CHECK(!SalGitIsLfsHookText("pre-push", "#!/bin/sh\ncommand -v git-lfs >/dev/null 2>&1 || { echo >&2 \"x\"; exit 2; }; evil\n"
                                               "git lfs pre-push \"$@\"\n"));    // (the tail is not the line's end)
        CHECK(!SalGitIsLfsHookText("post-checkout", lfsHook("pre-push")));       // another hook's command
        CHECK(!SalGitIsLfsHookText("pre-push", lfsHook("pre-push") + "evil\n")); // a fourth line
        CHECK(!SalGitIsLfsHookText("pre-push", "#!/bin/sh\nC:/x/evil.exe\ngit lfs pre-push \"$@\"\n"));
        std::string sub = lfsHook("pre-push");
        sub.replace(sub.find("This repository"), 4, "$(x)");
        CHECK(!SalGitIsLfsHookText("pre-push", sub)); // a command substitution in the message
        std::string tick = lfsHook("pre-push");
        tick.replace(tick.find("This repository"), 4, "`x`");
        CHECK(!SalGitIsLfsHookText("pre-push", tick));
        std::string quote = lfsHook("pre-push");
        quote.replace(quote.find("This repository"), 4, "\"; x; \"");
        CHECK(!SalGitIsLfsHookText("pre-push", quote)); // the message's quote closed early
        std::string bs = lfsHook("pre-push");
        bs.replace(bs.find("This repository"), 4, "\\\"");
        CHECK(!SalGitIsLfsHookText("pre-push", bs));
        CHECK(!SalGitIsLfsHookText("pre-push", std::string(5000, '#')));
        CHECK(!SalGitIsLfsHookText("pre-push", ""));

        CSalGitTrustState before, s;
        std::vector<CSalGitTrustFinding> hooks = {{"hook:pre-push", "120:0a", ""}};
        CHECK(!SalGitTrustOwnWrite(s, before, hooks, lfs)); // no text read: refused
        CHECK(s.Untrusted == false && s.Findings.empty());
        std::map<std::string, std::string> evil = {{"hook:pre-push", "#!/bin/sh\nC:/x/evil.exe\n"}};
        CHECK(!SalGitTrustOwnWrite(s, before, hooks, lfs, evil));
        CHECK(SalGitTrustOwnWrite(s, before, hooks, lfs, lfsTexts));
        std::vector<CSalGitTrustFinding> otherHook = {{"hook:pre-commit", "120:0c", ""}};
        std::map<std::string, std::string> pc = {{"hook:pre-commit", lfsHook("pre-commit")}};
        CHECK(!SalGitTrustOwnWrite(s, before, otherHook, lfs, pc)); // a hook git-lfs does not write
    }
}

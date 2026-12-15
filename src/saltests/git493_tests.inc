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
}

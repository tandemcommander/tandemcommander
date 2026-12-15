// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later
//
// webprocfail497_tests.inc - feature 497 (a WebView2 helper-process exit no longer closes the web
// viewers or drops the keeper): saltests of src/common/salwebprocfail.h (contract
// specs/497-webview-helper-exit/contracts/webhost-process-failed.md). Included by saltests.cpp.

#include "salwebprocfail.h"

static void TestWebProcFail497()
{
    // the non-fatal kinds: the viewer ignores them, the budget is not touched, the keeper stays
    const int ignorable[] = {SAL_WEB_PF_UTILITY_EXITED, SAL_WEB_PF_SANDBOX_HELPER_EXITED, SAL_WEB_PF_GPU_EXITED,
                             SAL_WEB_PF_PPAPI_PLUGIN_EXITED, SAL_WEB_PF_PPAPI_BROKER_EXITED,
                             SAL_WEB_PF_UNKNOWN_PROCESS_EXITED};
    for (int k : ignorable)
    {
        SalWebReloadBudget b;
        for (int i = 0; i < 10; i++) // as often as it comes: never a reload, never a failure
            CHECK(SalWebViewerProcFailDecide(k, b, 1000 + i) == SWPF_IGNORE);
        CHECK(b.Reloads == 0);
        CHECK(SalWebKeeperProcFailDecide(k) == SWKF_STAY);
    }

    // fatal and unknown kinds: the viewer fails (as before 497), the keeper disarms
    const int fatal[] = {SAL_WEB_PF_BROWSER_EXITED, SAL_WEB_PF_UNREADABLE, 10, 11, 100, -2, 0x7FFFFFFF};
    for (int k : fatal)
    {
        SalWebReloadBudget b;
        CHECK(SalWebViewerProcFailDecide(k, b, 5000) == SWPF_FAIL);
        CHECK(b.Reloads == 0);
        CHECK(SalWebKeeperProcFailDecide(k) == SWKF_DISARM);
    }

    // the keeper: its own renderer's exit disarms; unresponsive and a sub-frame exit do not
    CHECK(SalWebKeeperProcFailDecide(SAL_WEB_PF_RENDER_EXITED) == SWKF_DISARM);
    CHECK(SalWebKeeperProcFailDecide(SAL_WEB_PF_RENDER_UNRESPONSIVE) == SWKF_STAY);
    CHECK(SalWebKeeperProcFailDecide(SAL_WEB_PF_FRAME_RENDER_EXITED) == SWKF_STAY);

    // the renderer kinds reload, two times in a streak, the third fails
    const int renderer[] = {SAL_WEB_PF_RENDER_EXITED, SAL_WEB_PF_RENDER_UNRESPONSIVE, SAL_WEB_PF_FRAME_RENDER_EXITED};
    for (int k : renderer)
    {
        SalWebReloadBudget b;
        CHECK(SalWebViewerProcFailDecide(k, b, 10000) == SWPF_RELOAD);
        CHECK(b.Reloads == 1 && b.LastFailure == 10000);
        CHECK(SalWebViewerProcFailDecide(k, b, 25000) == SWPF_RELOAD);
        CHECK(b.Reloads == 2 && b.LastFailure == 25000);
        CHECK(SalWebViewerProcFailDecide(k, b, 40000) == SWPF_FAIL);
        CHECK(b.Reloads == 2 && b.LastFailure == 40000); // a failure also continues the streak
        CHECK(SalWebViewerProcFailDecide(k, b, 99999) == SWPF_FAIL); // 59.999 s after the previous failure
        // a non-fatal kind in between changes nothing
        CHECK(SalWebViewerProcFailDecide(SAL_WEB_PF_GPU_EXITED, b, 100000) == SWPF_IGNORE);
        CHECK(b.Reloads == 2 && b.LastFailure == 99999);
        // 60 s quiet after the previous failure: a new streak starts with this reload
        CHECK(SalWebViewerProcFailDecide(k, b, 159999) == SWPF_RELOAD);
        CHECK(b.Reloads == 1 && b.LastFailure == 159999);
    }

    // review 1: a page that dies 31 s after every load - the third failure fails (a window counted
    // from its first reload restarted at 62 s and reloaded forever)
    {
        SalWebReloadBudget b;
        CHECK(SalWebViewerProcFailDecide(SAL_WEB_PF_RENDER_EXITED, b, 0) == SWPF_RELOAD);
        CHECK(SalWebViewerProcFailDecide(SAL_WEB_PF_RENDER_EXITED, b, 31000) == SWPF_RELOAD);
        CHECK(SalWebViewerProcFailDecide(SAL_WEB_PF_RENDER_EXITED, b, 62000) == SWPF_FAIL);
        // any spacing under 60 s, however long the run: never a third reload in a row
        SalWebReloadBudget c;
        int reloads = 0, fails = 0;
        for (unsigned long long t = 0; t < 3600000; t += 59000)
            (SalWebViewerProcFailDecide(SAL_WEB_PF_RENDER_EXITED, c, t) == SWPF_RELOAD ? reloads : fails)++;
        CHECK(reloads == 2);
        CHECK(fails > 0);
    }

    // review 1: a burst across 60 s - at 0, 59, 60, 61 s - reloads twice, then fails
    {
        SalWebReloadBudget b;
        CHECK(SalWebViewerProcFailDecide(SAL_WEB_PF_RENDER_EXITED, b, 0) == SWPF_RELOAD);
        CHECK(SalWebViewerProcFailDecide(SAL_WEB_PF_RENDER_EXITED, b, 59000) == SWPF_RELOAD);
        CHECK(SalWebViewerProcFailDecide(SAL_WEB_PF_RENDER_EXITED, b, 60000) == SWPF_FAIL);
        CHECK(SalWebViewerProcFailDecide(SAL_WEB_PF_RENDER_EXITED, b, 61000) == SWPF_FAIL);
    }

    // failures a minute or more apart are each a new streak: the page is reloaded every time
    {
        SalWebReloadBudget b;
        for (unsigned long long t = 0; t < 600000; t += 60000)
            CHECK(SalWebViewerProcFailDecide(SAL_WEB_PF_RENDER_EXITED, b, t) == SWPF_RELOAD);
    }

    // an unresponsive renderer reported every 15 s: reload, reload, then the viewer gives up
    // (it never loops), within about 30 s
    {
        SalWebReloadBudget b;
        unsigned long long t = 1000000;
        CHECK(SalWebViewerProcFailDecide(SAL_WEB_PF_RENDER_UNRESPONSIVE, b, t) == SWPF_RELOAD);
        CHECK(SalWebViewerProcFailDecide(SAL_WEB_PF_RENDER_UNRESPONSIVE, b, t + 15000) == SWPF_RELOAD);
        CHECK(SalWebViewerProcFailDecide(SAL_WEB_PF_RENDER_UNRESPONSIVE, b, t + 30000) == SWPF_FAIL);
    }

    // mixed renderer kinds share one budget
    {
        SalWebReloadBudget b;
        CHECK(SalWebViewerProcFailDecide(SAL_WEB_PF_RENDER_EXITED, b, 0) == SWPF_RELOAD);
        CHECK(SalWebViewerProcFailDecide(SAL_WEB_PF_FRAME_RENDER_EXITED, b, 1) == SWPF_RELOAD);
        CHECK(SalWebViewerProcFailDecide(SAL_WEB_PF_RENDER_UNRESPONSIVE, b, 2) == SWPF_FAIL);
    }

    // a failure at tick 0 and a clock that seems to go back: both start a new streak rather than
    // failing or wrapping
    {
        SalWebReloadBudget b;
        CHECK(SalWebViewerProcFailDecide(SAL_WEB_PF_RENDER_EXITED, b, 0) == SWPF_RELOAD);
        CHECK(b.LastFailure == 0 && b.Reloads == 1);
        SalWebReloadBudget c;
        c.LastFailure = 90000;
        c.Reloads = 2;
        CHECK(SalWebViewerProcFailDecide(SAL_WEB_PF_RENDER_EXITED, c, 80000) == SWPF_RELOAD);
        CHECK(c.LastFailure == 80000 && c.Reloads == 1);
    }

    // the limits the spec states (FR-004)
    CHECK(SAL_WEB_RELOADS_PER_WINDOW == 2);
    CHECK(SAL_WEB_RELOAD_WINDOW_MS == 60000ULL);
}

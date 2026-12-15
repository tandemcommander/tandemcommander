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

    // the renderer kinds reload, two times within the window, the third fails
    const int renderer[] = {SAL_WEB_PF_RENDER_EXITED, SAL_WEB_PF_RENDER_UNRESPONSIVE, SAL_WEB_PF_FRAME_RENDER_EXITED};
    for (int k : renderer)
    {
        SalWebReloadBudget b;
        CHECK(SalWebViewerProcFailDecide(k, b, 10000) == SWPF_RELOAD);
        CHECK(b.Reloads == 1 && b.WindowStart == 10000);
        CHECK(SalWebViewerProcFailDecide(k, b, 25000) == SWPF_RELOAD);
        CHECK(b.Reloads == 2 && b.WindowStart == 10000);
        CHECK(SalWebViewerProcFailDecide(k, b, 40000) == SWPF_FAIL);
        CHECK(SalWebViewerProcFailDecide(k, b, 69999) == SWPF_FAIL); // still inside the window
        // a non-fatal kind in between changes nothing
        CHECK(SalWebViewerProcFailDecide(SAL_WEB_PF_GPU_EXITED, b, 50000) == SWPF_IGNORE);
        CHECK(b.Reloads == 2 && b.WindowStart == 10000);
        // the window has passed: a new one starts with this reload
        CHECK(SalWebViewerProcFailDecide(k, b, 70000) == SWPF_RELOAD);
        CHECK(b.Reloads == 1 && b.WindowStart == 70000);
    }

    // an unresponsive renderer reported every 15 s: reload, reload, then the viewer gives up
    // (it never loops), within about 45 s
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

    // a failure at tick 0 (a fresh budget whose window would start at 0) and a clock that seems
    // to go back: both start a new window rather than failing or wrapping
    {
        SalWebReloadBudget b;
        CHECK(SalWebViewerProcFailDecide(SAL_WEB_PF_RENDER_EXITED, b, 0) == SWPF_RELOAD);
        CHECK(b.WindowStart == 0 && b.Reloads == 1);
        SalWebReloadBudget c;
        c.WindowStart = 90000;
        c.Reloads = 2;
        CHECK(SalWebViewerProcFailDecide(SAL_WEB_PF_RENDER_EXITED, c, 80000) == SWPF_RELOAD);
        CHECK(c.WindowStart == 80000 && c.Reloads == 1);
    }

    // the limits the spec states (FR-004)
    CHECK(SAL_WEB_RELOADS_PER_WINDOW == 2);
    CHECK(SAL_WEB_RELOAD_WINDOW_MS == 60000ULL);
}

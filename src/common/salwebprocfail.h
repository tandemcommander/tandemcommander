// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

//*****************************************************************************
//
// salwebprocfail.h
//
// What the shared WebView2 host and the keeper do when a process of the engine
// fails (feature 497). Until 497 both treated every ProcessFailed event as the
// death of the engine: an exit of the GPU process or of a utility process -
// which the runtime restarts by itself - closed every open Code / Markdown
// Viewer with "engine unavailable" and disarmed the keeper.
//
// The kinds are WebView2's COREWEBVIEW2_PROCESS_FAILED_KIND values as ints
// (webhost.cpp asserts at compile time that they match the SDK); -1 = the kind
// could not be read. Microsoft's guidance (process-related events): GPU,
// utility, sandbox-helper, PPAPI and unknown-process exits are not fatal; a
// renderer exit leaves an error page - reload; an unresponsive renderer is
// reported again (about every 15 s) while it hangs - the app picks the
// threshold; a browser exit closes every control.
//
// Viewer: ignore the non-fatal kinds; reload the page for a renderer kind, at
// most SAL_WEB_RELOADS_PER_WINDOW times in a row - a renderer failure less than
// SAL_WEB_RELOAD_WINDOW_MS after the previous one continues the streak, a longer
// quiet time ends it (review 1: a window counted from its first reload let a
// page that dies 31 s after every load reload forever, and a burst across the
// window's end reload 4 times in 61 s); beyond that the page cannot be kept:
// fail. Fail on a browser exit and on any kind this build does not know (the
// behaviour before 497 - conservative).
// Keeper: disarm on a browser exit, on its own renderer's exit and on an
// unknown kind; stay armed otherwise (it never shows a page, never takes input).
//
// Header-only, no globals; saltests checks it (TestWebProcFail497).
//
//*****************************************************************************

#define SAL_WEB_PF_BROWSER_EXITED 0
#define SAL_WEB_PF_RENDER_EXITED 1
#define SAL_WEB_PF_RENDER_UNRESPONSIVE 2
#define SAL_WEB_PF_FRAME_RENDER_EXITED 3
#define SAL_WEB_PF_UTILITY_EXITED 4
#define SAL_WEB_PF_SANDBOX_HELPER_EXITED 5
#define SAL_WEB_PF_GPU_EXITED 6
#define SAL_WEB_PF_PPAPI_PLUGIN_EXITED 7
#define SAL_WEB_PF_PPAPI_BROKER_EXITED 8
#define SAL_WEB_PF_UNKNOWN_PROCESS_EXITED 9
#define SAL_WEB_PF_UNREADABLE (-1)

#define SAL_WEB_RELOAD_WINDOW_MS 60000ULL // a failure this soon after the previous one continues the streak
#define SAL_WEB_RELOADS_PER_WINDOW 2      // reloads granted in one streak

enum SalWebViewerProcFailAction
{
    SWPF_IGNORE, // nothing to do: the runtime restarts the process; the page is intact
    SWPF_RELOAD, // reload the viewer's page
    SWPF_FAIL,   // the engine cannot keep this view: report it and close (as before 497)
};

enum SalWebKeeperProcFailAction
{
    SWKF_STAY,   // stay armed
    SWKF_DISARM, // disarm; the next view arms a fresh keeper
};

// Per viewer page host: the current streak of reloads.
struct SalWebReloadBudget
{
    unsigned long long LastFailure = 0; // tick (ms) of the streak's last renderer failure; meaningful when Reloads > 0
    int Reloads = 0;                    // reloads granted in the streak
};

// The kind's class, shared by both decisions: 0 = not fatal, 1 = the page's renderer, 2 = fatal / unknown.
inline int SalWebProcFailClass(int kind)
{
    switch (kind)
    {
    case SAL_WEB_PF_UTILITY_EXITED:
    case SAL_WEB_PF_SANDBOX_HELPER_EXITED:
    case SAL_WEB_PF_GPU_EXITED:
    case SAL_WEB_PF_PPAPI_PLUGIN_EXITED:
    case SAL_WEB_PF_PPAPI_BROKER_EXITED:
    case SAL_WEB_PF_UNKNOWN_PROCESS_EXITED:
        return 0;
    case SAL_WEB_PF_RENDER_EXITED:
    case SAL_WEB_PF_RENDER_UNRESPONSIVE:
    case SAL_WEB_PF_FRAME_RENDER_EXITED:
        return 1;
    default: // SAL_WEB_PF_BROWSER_EXITED, SAL_WEB_PF_UNREADABLE, a kind newer than this build
        return 2;
    }
}

// A viewer's page got ProcessFailed of 'kind' at tick 'nowMs'. A reload is granted (and counted
// in 'budget') only while the streak allows; a renderer failure beyond it fails.
inline SalWebViewerProcFailAction SalWebViewerProcFailDecide(int kind, SalWebReloadBudget& budget,
                                                             unsigned long long nowMs)
{
    switch (SalWebProcFailClass(kind))
    {
    case 0:
        return SWPF_IGNORE;
    case 1:
        if (budget.Reloads > 0 && (nowMs < budget.LastFailure || nowMs - budget.LastFailure >= SAL_WEB_RELOAD_WINDOW_MS))
            budget.Reloads = 0; // quiet long enough since the last failure (or a clock that went back): a new streak
        budget.LastFailure = nowMs;
        if (budget.Reloads >= SAL_WEB_RELOADS_PER_WINDOW)
            return SWPF_FAIL;
        budget.Reloads++;
        return SWPF_RELOAD;
    default:
        return SWPF_FAIL;
    }
}

// The keeper's web view got ProcessFailed of 'kind'. (The environment's BrowserProcessExited event
// always disarms; it exists only for the browser process.)
inline SalWebKeeperProcFailAction SalWebKeeperProcFailDecide(int kind)
{
    if (kind == SAL_WEB_PF_RENDER_EXITED) // its own renderer: the event reaches only the web view it served
        return SWKF_DISARM;
    return SalWebProcFailClass(kind) == 2 ? SWKF_DISARM : SWKF_STAY;
}

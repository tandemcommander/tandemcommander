// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later
//
// webhost.cpp - the product's shared WebView2 host. See webhost.h for why this
// lives in src/common and what a plugin may and may not configure.
//
// Every setting applied in ApplyControllerReady() below is an INVARIANT of the
// product's rendering lockdown except the two flags TcWebHostConfig exposes.
// Adding a relaxation here relaxes it for every WebView2 consumer at once --
// which is exactly why it is centralised.

#include "precomp.h"

// WRL's implements.h (pulled in by <wrl.h> and WebView2EnvironmentOptions.h) is
// incompatible with the debug leak-tracking "new" macro. Suspend it across
// these headers, then restore it. This file and webkeeper.cpp are the only two
// in the product that include them at all (feature 081).
#pragma push_macro("new")
#undef new
#include <wrl.h>
#include <shlwapi.h>
#include "WebView2.h"
#include "WebView2EnvironmentOptions.h"
#pragma pop_macro("new")

#include "webhost.h"
#include "webenvopts.h"    // feature 085
#include "../saldpirect.h" // feature 424
#include "../salviewrefresh.h" // feature 430: SalSameDocumentAddress
#include "../salwebprocfail.h"  // feature 497: what a failed engine process means for a view

#include <map>
#include <memory>

using namespace Microsoft::WRL;

// ==========================================================================
// DPI mode of the WebView2 surfaces (feature 424, see webhost.h)
// ==========================================================================

CTcWebPerMonitorDpiScope::CTcWebPerMonitorDpiScope()
{
    // NULL when the context cannot be set: the destructor then restores nothing
    Old = SetThreadDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
}

CTcWebPerMonitorDpiScope::~CTcWebPerMonitorDpiScope()
{
    if (Old != NULL)
        SetThreadDpiAwarenessContext(Old);
}

void TcWebEnterPerMonitorDpiThread()
{
    if (SetThreadDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2) == NULL)
        TRACE_E("webhost: per-monitor DPI context refused, error " << GetLastError());
}

RECT TcWebSystemRectToPerMonitor(const RECT& rc)
{
    // The same monitor seen from both modes; HMONITOR handles do not depend on
    // the DPI mode, the rectangles GetMonitorInfo reports do.
    MONITORINFO sys = {sizeof(sys)};
    MONITORINFO phy = {sizeof(phy)};
    HMONITOR mon = NULL;
    DPI_AWARENESS_CONTEXT old = SetThreadDpiAwarenessContext(DPI_AWARENESS_CONTEXT_SYSTEM_AWARE);
    if (old != NULL)
    {
        mon = MonitorFromRect(&rc, MONITOR_DEFAULTTONEAREST);
        BOOL ok = mon != NULL && GetMonitorInfoW(mon, &sys);
        SetThreadDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
        ok = ok && GetMonitorInfoW(mon, &phy);
        SetThreadDpiAwarenessContext(old);
        if (ok)
            return SalDpiMapRect(rc, sys.rcMonitor, phy.rcMonitor);
    }
    return rc; // unknown mapping: unchanged (the window still opens, maybe off its place)
}

void TcWebApplyDpiChanged(HWND hwnd, LPARAM lParam)
{
    const RECT* s = (const RECT*)lParam;
    if (s != NULL)
        SetWindowPos(hwnd, NULL, s->left, s->top, s->right - s->left, s->bottom - s->top,
                     SWP_NOZORDER | SWP_NOACTIVATE);
}

// ==========================================================================
// the one browser-arguments set (contract S2.2)
// ==========================================================================
//
// AdditionalBrowserArguments apply only when the shared browser process
// STARTS; arguments passed by environments created afterwards are silently
// ignored. Extending this set is a coordinated change here, never a per-plugin
// override -- an override would take effect or not depending on which plugin
// happened to start the tree first.
//
// This is the ONE definition in the product (feature 081), and no plugin may
// carry a literal of its own. Since feature 085 the keeper does not even build
// its own options object: TcWebBuildEnvOptions() below serves both.
const wchar_t* TcWebBrowserArguments()
{
    return L"--disable-background-networking --disable-sync --disable-component-update "
           L"--disable-features=msWebOOUI,msPdfOOUI";
}

// The ONE environment-options builder (feature 085): the viewers' host below
// and the keeper (webkeeper.cpp) both create their environment from it, so the
// two can never differ - environments sharing a user data folder must match,
// or the later one fails with ERROR_INVALID_STATE (Microsoft's
// CreateCoreWebView2EnvironmentWithOptions reference). Declared in the internal
// webenvopts.h, because the options object is a WRL type.
//
// IsCustomCrashReportingEnabled (feature 085, privacy defect F4): by default the
// engine sends its crash dumps to Microsoft (respecting the OS consent); with
// TRUE, "Windows won't send crash data to Microsoft endpoint" (where the engine
// then keeps them locally is its own business, not measured). The program
// promises to send nothing by itself; the viewer engine now keeps that promise too.
ComPtr<CoreWebView2EnvironmentOptions> TcWebBuildEnvOptions()
{
    auto options = Make<CoreWebView2EnvironmentOptions>();
    options->put_AdditionalBrowserArguments(TcWebBrowserArguments());
    options->put_IsCustomCrashReportingEnabled(TRUE);
    return options;
}

// The ONE place of the per-controller settings that act on the whole engine data folder
// (feature 450, GitHub #38; contract specs/450-prohlizec-souboru-pomaly/contracts/
// webhost-datafolder-settings.md). Every creator of a controller calls it - the viewers' host
// in ApplyControllerReady() below and the keeper in CTcWebKeeper::ControllerReady() - and
// tools/check_webview_settings.py fails the build when a creator does not.
//
// Reputation checking (SmartScreen): the API sets it per controller, but the engine applies it
// to every web view of the data folder as soon as one of them leaves it on (measured in 450:
// with the keeper's controller at its default TRUE, every viewer navigation waited on a name
// lookup of the made-up host - cut at 2 s - and sent the address to Microsoft; with the keeper
// off, none did). Off since the lockdown of feature 021; PRIVACY.md (083) says SmartScreen checks are off.
// Returns true when the setting is in force (read back); false on a runtime without
// ICoreWebView2Settings8 - the view goes on, there is no other way to switch it off.
bool TcWebApplyDataFolderSettings(ICoreWebView2* webview)
{
    if (webview == NULL)
        return false;
    ComPtr<ICoreWebView2Settings> st;
    if (FAILED(webview->get_Settings(&st)) || !st)
        return false;
    ComPtr<ICoreWebView2Settings8> st8;
    if (FAILED(st.As(&st8)) || !st8)
        return false;
    st8->put_IsReputationCheckingRequired(FALSE);
    BOOL required = TRUE;
    if (FAILED(st8->get_IsReputationCheckingRequired(&required)) || required)
    {
        TRACE_E("TcWebApplyDataFolderSettings: reputation checking is still required");
        return false;
    }
    return true;
}

static std::wstring TcWebUserDataFolderFromProgram; // feature 428 (TcWebSetUserDataFolder)

static bool TcWebUserDataFolderIsRefused = false;

void TcWebSetUserDataFolder(const wchar_t* folder)
{
    TcWebUserDataFolderFromProgram = folder != NULL ? folder : L"";
}

void TcWebRefuseUserDataFolder()
{
    TcWebUserDataFolderIsRefused = true;
}

bool TcWebUserDataFolderRefused()
{
    return TcWebUserDataFolderIsRefused;
}

std::wstring TcWebUserDataFolder()
{
    // feature 428: the program's answer wins - the portable edition never uses the profile
    if (!TcWebUserDataFolderFromProgram.empty())
        return TcWebUserDataFolderFromProgram;
    wchar_t path[MAX_PATH] = {0};
    if (SUCCEEDED(SHGetFolderPathW(NULL, CSIDL_LOCAL_APPDATA, NULL, 0, path)))
    {
        // App-neutral, NOT per-plugin: the warm browser tree is shared by user
        // data folder, so every consumer must name the same one.
        std::wstring p = path;
        p += L"\\Tandem Commander\\WebView2";
        return p;
    }
    return std::wstring();
}

// ==========================================================================
// Impl
// ==========================================================================

struct CTcWebHostImpl
{
    HWND parent = NULL;
    CTcWebHost::Callbacks cb;
    TcWebHostConfig cfg;
    ComPtr<ICoreWebView2Environment> env;
    ComPtr<ICoreWebView2Controller> controller;
    ComPtr<ICoreWebView2> webview;
    EventRegistrationToken navTok{}, newWinTok{}, resTok{}, procTok{}, accelTok{}, zoomTok{},
        navDoneTok{}, msgTok{}, dlTok{}, permTok{};
    bool ready = false;
    bool comInit = false;
    COREWEBVIEW2_COLOR bgColor{};
    bool bgColorSet = false;
    std::wstring userDataFolder;
    std::wstring baseUrl;      // https://<host>/<document>
    std::wstring originPrefix; // https://<host>/
    int pendingZoom = 100;
    // Liveness token for the ASYNC creation callbacks. Environment and
    // controller creation complete on this thread's message pump, which keeps
    // dispatching posted messages after DestroyWindow and before the loop
    // exits -- so a window closed during a cold engine start can free this
    // impl while a completion is still queued. The callbacks capture a COPY of
    // this shared_ptr (it therefore outlives the impl) and return early once
    // Destroy() clears the flag.
    std::shared_ptr<bool> alive = std::make_shared<bool>(true);
    // Last size requested via Resize(). The controller is created
    // asynchronously, so a plugin whose surface is NOT the whole client area
    // (codeview: client minus status bar) has always called Resize() before
    // the controller exists; falling back to GetClientRect here would size the
    // surface over the plugin's other children until the next WM_SIZE.
    int pendingCx = -1, pendingCy = -1; // -1 = never requested
    // feature 430 (review 1): a NavigationCompleted is the "latest" one when the address of ITS
    // navigation (looked up by navigation id, recorded at NavigationStarting) is the address
    // Navigate() was asked for last - never by the order of the events (SalSameDocumentAddress)
    std::wstring lastNavigateUrl;
    std::map<UINT64, std::wstring> ownNavUris; // navigation id -> address, until it completes
    SalWebReloadBudget reloadBudget;           // feature 497: reloads after a renderer failure
};

// feature 497: probe seam of Debug builds (specs/497-webview-helper-exit/probe): when the
// variable TC_WEBHOST_PROBE_LOG names a file, one ASCII line per process failure, completed
// navigation and web message is appended to it, so a probe can tell what the host decided and that
// the reloaded page is the document. Release builds compile nothing of it: the macro drops the
// call with its arguments (review 1: a function with an empty body still built the strings).
#ifdef _DEBUG
static void HostProbeSeam(const std::string& line)
{
    wchar_t path[MAX_PATH];
    DWORD n = GetEnvironmentVariableW(L"TC_WEBHOST_PROBE_LOG", path, _countof(path));
    if (n == 0 || n >= _countof(path)) // unset, or longer than the buffer: never a cut path
        return;
    // plain path: the log of a test in a debug build
    HANDLE h = CreateFileW(path, FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_ALWAYS,
                           FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE)
        return;
    std::string l = line + "\r\n";
    DWORD wr = 0;
    WriteFile(h, l.data(), (DWORD)l.size(), &wr, NULL);
    CloseHandle(h);
}
#define HOST_PROBE_SEAM(line) HostProbeSeam(line)
#else
#define HOST_PROBE_SEAM(line) ((void)0)
#endif

// feature 497: the pure rule takes the SDK's kinds as ints - they must be the same values
static_assert(SAL_WEB_PF_BROWSER_EXITED == COREWEBVIEW2_PROCESS_FAILED_KIND_BROWSER_PROCESS_EXITED, "497");
static_assert(SAL_WEB_PF_RENDER_EXITED == COREWEBVIEW2_PROCESS_FAILED_KIND_RENDER_PROCESS_EXITED, "497");
static_assert(SAL_WEB_PF_RENDER_UNRESPONSIVE == COREWEBVIEW2_PROCESS_FAILED_KIND_RENDER_PROCESS_UNRESPONSIVE, "497");
static_assert(SAL_WEB_PF_FRAME_RENDER_EXITED == COREWEBVIEW2_PROCESS_FAILED_KIND_FRAME_RENDER_PROCESS_EXITED, "497");
static_assert(SAL_WEB_PF_UTILITY_EXITED == COREWEBVIEW2_PROCESS_FAILED_KIND_UTILITY_PROCESS_EXITED, "497");
static_assert(SAL_WEB_PF_SANDBOX_HELPER_EXITED == COREWEBVIEW2_PROCESS_FAILED_KIND_SANDBOX_HELPER_PROCESS_EXITED, "497");
static_assert(SAL_WEB_PF_GPU_EXITED == COREWEBVIEW2_PROCESS_FAILED_KIND_GPU_PROCESS_EXITED, "497");
static_assert(SAL_WEB_PF_PPAPI_PLUGIN_EXITED == COREWEBVIEW2_PROCESS_FAILED_KIND_PPAPI_PLUGIN_PROCESS_EXITED, "497");
static_assert(SAL_WEB_PF_PPAPI_BROKER_EXITED == COREWEBVIEW2_PROCESS_FAILED_KIND_PPAPI_BROKER_PROCESS_EXITED, "497");
static_assert(SAL_WEB_PF_UNKNOWN_PROCESS_EXITED == COREWEBVIEW2_PROCESS_FAILED_KIND_UNKNOWN_PROCESS_EXITED, "497");

static std::wstring PathOnly(const std::wstring& u)
{
    size_t q = u.find_first_of(L"?#");
    return q == std::wstring::npos ? u : u.substr(0, q);
}

static void MakeAndSetResponse(CTcWebHostImpl* impl, ICoreWebView2WebResourceRequestedEventArgs* args,
                               const BYTE* data, size_t n, int status, const wchar_t* reason,
                               const std::wstring& headers)
{
    IStream* stream = NULL;
    if (data != NULL && n > 0)
        stream = SHCreateMemStream(data, (UINT)n);
    ComPtr<ICoreWebView2WebResourceResponse> resp;
    if (SUCCEEDED(impl->env->CreateWebResourceResponse(stream, status, reason, headers.c_str(), &resp)) && resp)
        args->put_Response(resp.Get());
    if (stream)
        stream->Release();
}

// The Content-Security-Policy is applied by the HOST, not by a <meta> tag in
// the page: a header is enforced before parsing and cannot be displaced by
// document content. 'default-src none' plus an explicit allow-list means a
// bug in the page cannot open a channel the interceptor does not see.
// ('wasm-unsafe-eval' is needed by the Oniguruma tokenizer, which instantiates
//  an inlined WASM binary -- specs/070-.../spike-results.md S2.)
static const wchar_t* kCspScripted =
    L"Content-Security-Policy: default-src 'none'; script-src 'self' 'wasm-unsafe-eval'; "
    L"style-src 'self'; connect-src 'self'; img-src 'none'; object-src 'none'; "
    L"worker-src 'self'; base-uri 'none'; form-action 'none'; frame-ancestors 'none'";
static const wchar_t* kCspStatic =
    L"Content-Security-Policy: default-src 'none'; style-src 'self' 'unsafe-inline'; "
    L"img-src 'self' data:; object-src 'none'; base-uri 'none'; form-action 'none'; "
    L"frame-ancestors 'none'";

static void ServeRequest(CTcWebHostImpl* impl, ICoreWebView2WebResourceRequestedEventArgs* args)
{
    ComPtr<ICoreWebView2WebResourceRequest> req;
    if (FAILED(args->get_Request(&req)) || !req)
        return;
    LPWSTR uriRaw = NULL;
    req->get_Uri(&uriRaw);
    std::wstring u = uriRaw ? uriRaw : L"";
    if (uriRaw)
        CoTaskMemFree(uriRaw);

    std::wstring path = PathOnly(u);
    bool ours = path.compare(0, impl->originPrefix.size(), impl->originPrefix) == 0;
    if (ours && impl->cfg.Serve)
    {
        std::wstring rel = path.substr(impl->originPrefix.size());
        TcWebResponse r;
        if (impl->cfg.Serve(rel, r))
        {
            std::wstring headers = L"Content-Type: " + r.ContentType;
            if (rel == impl->cfg.DocumentPath)
            {
                headers += L"\r\n";
                headers += impl->cfg.ScriptsEnabled ? kCspScripted : kCspStatic;
            }
            if (!r.ExtraHeaders.empty())
            {
                headers += L"\r\n";
                headers += r.ExtraHeaders;
            }
            MakeAndSetResponse(impl, args, r.Data, r.Size, r.Status, r.Reason, headers);
            return;
        }
    }
    // Default-deny. This is an invariant: a plugin can only ADD answers, never
    // widen what happens to everything else.
    MakeAndSetResponse(impl, args, NULL, 0, 403, L"Forbidden", L"");
}

static void ApplyBackgroundColor(CTcWebHostImpl* impl)
{
    if (!impl->bgColorSet || !impl->controller)
        return;
    ComPtr<ICoreWebView2Controller2> ctl2;
    if (SUCCEEDED(impl->controller.As(&ctl2)) && ctl2)
        ctl2->put_DefaultBackgroundColor(impl->bgColor);
}

// Reads every locked-down setting back and complains loudly in a debug build.
// A single regressed setting is otherwise invisible until it matters
// (contracts/rendering-lockdown.md S5 item 2).
static void AssertLockdown(CTcWebHostImpl* impl, ICoreWebView2Settings* st)
{
#ifdef _DEBUG
    BOOL b = TRUE;
    auto check = [&](const char* what, HRESULT hr, BOOL value, BOOL expected)
    {
        if (SUCCEEDED(hr) && value != expected)
            TRACE_E(impl->cfg.TraceName << ": lockdown regression, " << what << " is not "
                                        << (expected ? "TRUE" : "FALSE"));
    };
    check("IsScriptEnabled", st->get_IsScriptEnabled(&b), b, impl->cfg.ScriptsEnabled ? TRUE : FALSE);
    check("IsWebMessageEnabled", st->get_IsWebMessageEnabled(&b), b, impl->cfg.WebMessagesEnabled ? TRUE : FALSE);
    check("AreDefaultContextMenusEnabled", st->get_AreDefaultContextMenusEnabled(&b), b, FALSE);
    check("AreDevToolsEnabled", st->get_AreDevToolsEnabled(&b), b, FALSE);
    check("IsStatusBarEnabled", st->get_IsStatusBarEnabled(&b), b, FALSE);
    check("IsBuiltInErrorPageEnabled", st->get_IsBuiltInErrorPageEnabled(&b), b, FALSE);
    check("AreHostObjectsAllowed", st->get_AreHostObjectsAllowed(&b), b, FALSE);
    check("AreDefaultScriptDialogsEnabled", st->get_AreDefaultScriptDialogsEnabled(&b), b, FALSE);
#else
    (void)impl;
    (void)st;
#endif
}

static void ApplyControllerReady(CTcWebHostImpl* impl, ICoreWebView2Controller* ctl)
{
    impl->controller = ctl;
    if (FAILED(ctl->get_CoreWebView2(&impl->webview)) || !impl->webview)
    {
        if (impl->cb.OnInitFailed)
            impl->cb.OnInitFailed();
        return;
    }
    ICoreWebView2* wv = impl->webview.Get();

    // --- settings lockdown ---
    ComPtr<ICoreWebView2Settings> st;
    if (SUCCEEDED(wv->get_Settings(&st)) && st)
    {
        st->put_IsScriptEnabled(impl->cfg.ScriptsEnabled ? TRUE : FALSE);
        st->put_IsWebMessageEnabled(impl->cfg.WebMessagesEnabled ? TRUE : FALSE);
        st->put_AreDefaultContextMenusEnabled(FALSE);
        st->put_AreDevToolsEnabled(FALSE);
        st->put_IsStatusBarEnabled(FALSE);
        st->put_IsBuiltInErrorPageEnabled(FALSE);
        st->put_AreDefaultScriptDialogsEnabled(FALSE); // no alert()/confirm() from content
        st->put_IsZoomControlEnabled(TRUE);            // engine owns Ctrl+wheel; synced back
        st->put_AreHostObjectsAllowed(FALSE);
        ComPtr<ICoreWebView2Settings3> st3;
        if (SUCCEEDED(st.As(&st3)) && st3)
            st3->put_AreBrowserAcceleratorKeysEnabled(FALSE);
        ComPtr<ICoreWebView2Settings4> st4;
        if (SUCCEEDED(st.As(&st4)) && st4)
        {
            st4->put_IsGeneralAutofillEnabled(FALSE);
            st4->put_IsPasswordAutosaveEnabled(FALSE);
        }
        ComPtr<ICoreWebView2Settings5> st5;
        if (SUCCEEDED(st.As(&st5)) && st5)
            st5->put_IsPinchZoomEnabled(FALSE);
        ComPtr<ICoreWebView2Settings6> st6;
        if (SUCCEEDED(st.As(&st6)) && st6)
            st6->put_IsSwipeNavigationEnabled(FALSE);
        // Reputation (SmartScreen) checking acts on the whole engine data folder: the one shared
        // rule below, also called by the keeper (feature 450, GitHub #38).
        if (!TcWebApplyDataFolderSettings(wv))
            TRACE_I(impl->cfg.TraceName << ": the data-folder settings are not all in force (older runtime?)");
        AssertLockdown(impl, st.Get());
    }

    // --- navigation gate (cancel everything but our own document) ---
    wv->add_NavigationStarting(
        Callback<ICoreWebView2NavigationStartingEventHandler>(
            [impl](ICoreWebView2*, ICoreWebView2NavigationStartingEventArgs* args) -> HRESULT
            {
                LPWSTR uri = NULL;
                args->get_Uri(&uri);
                std::wstring u = uri ? uri : L"";
                if (uri)
                    CoTaskMemFree(uri);
                if (u.rfind(impl->baseUrl, 0) == 0)
                {
                    // feature 430: remember its address - OnNavigationCompleted compares it
                    UINT64 id = 0;
                    if (SUCCEEDED(args->get_NavigationId(&id)))
                    {
                        if (impl->ownNavUris.size() >= 64) // a start without a completion: bounded
                            impl->ownNavUris.clear();
                        impl->ownNavUris[id] = u;
                    }
                    return S_OK; // our document + #fragments
                }
                args->put_Cancel(TRUE);
                // Feature 085 (F3): only a navigation the USER started (a click, or
                // Enter on a focused link) becomes a link activation. A document can
                // navigate by itself - <meta http-equiv="refresh">, a script, a
                // redirect - and before this check that opened the default browser
                // at an address of the document's choosing (or spawned viewer
                // windows / message boxes for local targets) without any action.
                // Such navigations are still cancelled; they just do nothing.
                // A failed query counts as "not the user" (fail closed).
                BOOL user = FALSE;
                if (FAILED(args->get_IsUserInitiated(&user)))
                    user = FALSE;
                if (user && impl->cb.OnActivateLink)
                    impl->cb.OnActivateLink(u);
                return S_OK;
            })
            .Get(),
        &impl->navTok);

    wv->add_NewWindowRequested(
        Callback<ICoreWebView2NewWindowRequestedEventHandler>(
            [impl](ICoreWebView2*, ICoreWebView2NewWindowRequestedEventArgs* args) -> HRESULT
            {
                args->put_Handled(TRUE);
                LPWSTR uri = NULL;
                args->get_Uri(&uri);
                std::wstring u = uri ? uri : L"";
                if (uri)
                    CoTaskMemFree(uri);
                // feature 085 (F3): the same rule as the navigation gate above -
                // a target="_blank" click opens the link, a window.open() the
                // document made by itself does not
                BOOL user = FALSE;
                if (FAILED(args->get_IsUserInitiated(&user)))
                    user = FALSE;
                if (user && impl->cb.OnActivateLink)
                    impl->cb.OnActivateLink(u);
                return S_OK;
            })
            .Get(),
        &impl->newWinTok);

    // --- offline content serving + default-deny net ---
    wv->add_WebResourceRequested(
        Callback<ICoreWebView2WebResourceRequestedEventHandler>(
            [impl](ICoreWebView2*, ICoreWebView2WebResourceRequestedEventArgs* args) -> HRESULT
            {
                ServeRequest(impl, args);
                return S_OK;
            })
            .Get(),
        &impl->resTok);
    // The deprecated filter raises WebResourceRequested only for requests
    // issued by DOCUMENTS. A module worker's imports (codeview's tokenizer:
    // shiki/engine.js, grammar and theme .mjs) come from the WORKER source
    // kind and would bypass the interceptor entirely -- they'd hit the real
    // network as https://<host>.invalid/..., fail, and kill the worker. Ask
    // for all source kinds where the runtime can (111+); fall back for older.
    {
        ComPtr<ICoreWebView2_22> wv22;
        HRESULT hrFilter = E_NOINTERFACE;
        if (SUCCEEDED(wv->QueryInterface(IID_PPV_ARGS(&wv22))) && wv22)
            hrFilter = wv22->AddWebResourceRequestedFilterWithRequestSourceKinds(
                L"*", COREWEBVIEW2_WEB_RESOURCE_CONTEXT_ALL,
                COREWEBVIEW2_WEB_RESOURCE_REQUEST_SOURCE_KINDS_ALL);
        if (FAILED(hrFilter))
        {
            TRACE_I(impl->cfg.TraceName << ": worker-request interception unavailable, document-only filter");
            wv->AddWebResourceRequestedFilter(L"*", COREWEBVIEW2_WEB_RESOURCE_CONTEXT_ALL);
        }
    }

    // --- newer-interface lockdowns: cancel anything that would take the user
    //     out of the viewer. Each is a QueryInterface, silently skipped on an
    //     older runtime (contracts/webview-host-sharing.md S2). ---
    ComPtr<ICoreWebView2_4> wv4;
    if (SUCCEEDED(wv->QueryInterface(IID_PPV_ARGS(&wv4))) && wv4)
    {
        wv4->add_DownloadStarting(
            Callback<ICoreWebView2DownloadStartingEventHandler>(
                [](ICoreWebView2*, ICoreWebView2DownloadStartingEventArgs* args) -> HRESULT
                {
                    args->put_Cancel(TRUE);
                    args->put_Handled(TRUE);
                    return S_OK;
                })
                .Get(),
            &impl->dlTok);
    }
    wv->add_PermissionRequested(
        Callback<ICoreWebView2PermissionRequestedEventHandler>(
            [](ICoreWebView2*, ICoreWebView2PermissionRequestedEventArgs* args) -> HRESULT
            {
                // Deny is the whole answer here: this args type has put_State
                // but no put_Handled (unlike the download/new-window ones).
                args->put_State(COREWEBVIEW2_PERMISSION_STATE_DENY);
                return S_OK;
            })
            .Get(),
        &impl->permTok);

    // feature 497: which process failed decides - until 497 every kind closed the view, so a GPU or
    // utility process the runtime restarts by itself (sleep/resume, docking, RDP, a driver reset)
    // closed every open viewer. The rule and its reasons: src/common/salwebprocfail.h.
    wv->add_ProcessFailed(
        Callback<ICoreWebView2ProcessFailedEventHandler>(
            [impl](ICoreWebView2* sender, ICoreWebView2ProcessFailedEventArgs* args) -> HRESULT
            {
                COREWEBVIEW2_PROCESS_FAILED_KIND k;
                int kind = SAL_WEB_PF_UNREADABLE;
                if (args != NULL && SUCCEEDED(args->get_ProcessFailedKind(&k)))
                    kind = (int)k;
                SalWebViewerProcFailAction act = SalWebViewerProcFailDecide(kind, impl->reloadBudget, GetTickCount64());
                const char* actName = act == SWPF_IGNORE ? "ignore" : act == SWPF_RELOAD ? "reload" : "fail";
                TRACE_I(impl->cfg.TraceName << ": process failed, kind " << kind << " -> " << actName);
                HOST_PROBE_SEAM(impl->cfg.TraceName + " failed kind=" + std::to_string(kind) + " action=" + actName);
                if (act == SWPF_IGNORE)
                    return S_OK;
                if (act == SWPF_RELOAD)
                {
                    // review 2: Reload() reloads what the web view shows - before our document ever
                    // loaded that is about:blank, which the gate would cancel silently (a blank view,
                    // the Code Viewer waiting for "ready" for ever). Then the document asked for last
                    // is navigated to instead; nothing asked for yet = nothing to reload (the
                    // plugin's first Navigate() starts a renderer of its own).
                    LPWSTR src = NULL;
                    bool shown = sender != NULL && SUCCEEDED(sender->get_Source(&src)) && src != NULL &&
                                 std::wstring(src).rfind(impl->baseUrl, 0) == 0;
                    if (src != NULL)
                        CoTaskMemFree(src);
                    if (!shown && impl->lastNavigateUrl.empty())
                    {
                        HOST_PROBE_SEAM(impl->cfg.TraceName + " nothing to reload");
                        return S_OK;
                    }
                    HRESULT hrReload = E_FAIL;
                    if (sender != NULL)
                        hrReload = shown ? sender->Reload() : sender->Navigate(impl->lastNavigateUrl.c_str());
                    if (SUCCEEDED(hrReload))
                    {
                        HOST_PROBE_SEAM(impl->cfg.TraceName + " reloading");
                        if (impl->cb.OnPageReloading)
                            impl->cb.OnPageReloading();
                        return S_OK;
                    }
                    TRACE_I(impl->cfg.TraceName << ": the reload was refused");
                }
                if (impl->cb.OnProcessFailed)
                    impl->cb.OnProcessFailed();
                return S_OK;
            })
            .Get(),
        &impl->procTok);

    // --- focus the content once each navigation completes (arrows/PgUp work
    //     immediately after F3, without a mouse click) ---
    wv->add_NavigationCompleted(
        Callback<ICoreWebView2NavigationCompletedEventHandler>(
            [impl](ICoreWebView2*, ICoreWebView2NavigationCompletedEventArgs* args) -> HRESULT
            {
                TRACE_I(impl->cfg.TraceName << ": navigation completed (t=" << GetTickCount64() << " ms)");
                // feature 430 (review 2): only while the viewer is the foreground window - an
                // automatic reload in a background viewer must not take the keyboard from the
                // editor the user types in; both viewers forward WM_SETFOCUS to the page, so the
                // focus lands there when the user comes back
                if (impl->controller && GetForegroundWindow() == GetAncestor(impl->parent, GA_ROOT))
                    impl->controller->MoveFocus(COREWEBVIEW2_MOVE_FOCUS_REASON_PROGRAMMATIC);
                // feature 430: an unknown id (not our document's, or a same-document jump that
                // raised no NavigationStarting) is never the latest
                UINT64 id = 0;
                bool latest = false;
                if (SUCCEEDED(args->get_NavigationId(&id)))
                {
                    auto it = impl->ownNavUris.find(id);
                    if (it != impl->ownNavUris.end())
                    {
                        latest = SalSameDocumentAddress(it->second.c_str(), impl->lastNavigateUrl.c_str());
                        impl->ownNavUris.erase(it);
                    }
                }
                BOOL ok = FALSE;
                if (FAILED(args->get_IsSuccess(&ok)))
                    ok = FALSE;
                HOST_PROBE_SEAM(impl->cfg.TraceName + " completed latest=" + (latest ? "1" : "0") + " ok=" + (ok ? "1" : "0"));
                if (impl->cb.OnNavigationCompleted)
                    impl->cb.OnNavigationCompleted(latest, ok != FALSE);
                return S_OK;
            })
            .Get(),
        &impl->navDoneTok);

    if (impl->cfg.WebMessagesEnabled)
    {
        wv->add_WebMessageReceived(
            Callback<ICoreWebView2WebMessageReceivedEventHandler>(
                [impl](ICoreWebView2*, ICoreWebView2WebMessageReceivedEventArgs* args) -> HRESULT
                {
                    // Only messages from our own origin are even considered; the
                    // plugin still validates the payload (schema, bounds).
                    LPWSTR src = NULL;
                    args->get_Source(&src);
                    std::wstring s = src ? src : L"";
                    if (src)
                        CoTaskMemFree(src);
                    if (s.rfind(impl->originPrefix, 0) != 0)
                        return S_OK;
                    HOST_PROBE_SEAM(impl->cfg.TraceName + " message"); // feature 497: the page's script runs
                    LPWSTR json = NULL;
                    if (SUCCEEDED(args->get_WebMessageAsJson(&json)) && json)
                    {
                        if (impl->cb.OnWebMessage)
                            impl->cb.OnWebMessage(json);
                        CoTaskMemFree(json);
                    }
                    return S_OK;
                })
                .Get(),
            &impl->msgTok);
    }

    // --- keep persisted zoom in sync with engine-driven zoom ---
    ctl->add_ZoomFactorChanged(
        Callback<ICoreWebView2ZoomFactorChangedEventHandler>(
            [impl](ICoreWebView2Controller* sender, IUnknown*) -> HRESULT
            {
                double f = 1.0;
                if (SUCCEEDED(sender->get_ZoomFactor(&f)) && impl->cb.OnZoomChanged)
                    impl->cb.OnZoomChanged((int)(f * 100.0 + 0.5));
                return S_OK;
            })
            .Get(),
        &impl->zoomTok);

    // --- accelerator routing (focus lives inside the WebView2 HWND) ---
    ctl->add_AcceleratorKeyPressed(
        Callback<ICoreWebView2AcceleratorKeyPressedEventHandler>(
            [impl](ICoreWebView2Controller*, ICoreWebView2AcceleratorKeyPressedEventArgs* args) -> HRESULT
            {
                COREWEBVIEW2_KEY_EVENT_KIND kind;
                if (FAILED(args->get_KeyEventKind(&kind)))
                    return S_OK;
                if (kind != COREWEBVIEW2_KEY_EVENT_KIND_KEY_DOWN &&
                    kind != COREWEBVIEW2_KEY_EVENT_KIND_SYSTEM_KEY_DOWN)
                    return S_OK;
                UINT vk = 0;
                args->get_VirtualKey(&vk);
                bool ctrl = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
                bool shift = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
                int cmd = impl->cfg.Accelerator ? impl->cfg.Accelerator(vk, ctrl, shift) : 0;
                if (cmd)
                {
                    args->put_Handled(TRUE);
                    PostMessage(impl->parent, WM_COMMAND, MAKEWPARAM(cmd, 0), 0);
                }
                return S_OK;
            })
            .Get(),
        &impl->accelTok);

    RECT rc;
    if (impl->pendingCx >= 0)
        rc = {0, 0, impl->pendingCx, impl->pendingCy}; // the plugin's layout, not ours
    else
        GetClientRect(impl->parent, &rc);
    ctl->put_Bounds(rc);
    ctl->put_ZoomFactor(impl->pendingZoom / 100.0);
    ApplyBackgroundColor(impl); // must precede visibility: no white blip
    ctl->put_IsVisible(TRUE);
    ctl->MoveFocus(COREWEBVIEW2_MOVE_FOCUS_REASON_PROGRAMMATIC);

    impl->ready = true;
    TRACE_I(impl->cfg.TraceName << ": controller ready (t=" << GetTickCount64() << " ms)");
    if (impl->cb.OnReady)
        impl->cb.OnReady();
}

// ==========================================================================
// CTcWebHost
// ==========================================================================

CTcWebHost::CTcWebHost() : p(new CTcWebHostImpl()) {}
CTcWebHost::~CTcWebHost()
{
    Destroy();
    delete p;
}

bool CTcWebHost::RuntimeAvailable()
{
    LPWSTR v = NULL;
    HRESULT hr = GetAvailableCoreWebView2BrowserVersionString(NULL, &v);
    bool ok = SUCCEEDED(hr) && v != NULL && v[0] != 0;
    if (v)
        CoTaskMemFree(v);
    return ok;
}

bool CTcWebHost::Create(HWND parent, const std::wstring& userDataFolder,
                        const TcWebHostConfig& config, const Callbacks& cb)
{
    p->parent = parent;
    p->cb = cb;
    p->cfg = config;
    p->userDataFolder = userDataFolder;
    p->originPrefix = L"https://" + config.VirtualHost + L"/";
    p->baseUrl = p->originPrefix + config.DocumentPath;
    if (TcWebUserDataFolderRefused()) // feature 428: no folder the portable edition may use
        return false;

    HRESULT hrco = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    if (SUCCEEDED(hrco))
        p->comInit = true; // S_OK or S_FALSE -> balance in Destroy

    auto options = TcWebBuildEnvOptions();

    CTcWebHostImpl* impl = p;
    p->alive = std::make_shared<bool>(true);
    std::shared_ptr<bool> alive = p->alive; // copied into the callbacks, outlives impl
    // feature 424: the browser takes this thread's DPI mode at this call - per-monitor v2,
    // as the keeper's (webkeeper.cpp); a viewer thread is per-monitor already
    CTcWebPerMonitorDpiScope dpiScope;
    // plain path: the program's own data folder (TcWebUserDataFolder)
    HRESULT hr = CreateCoreWebView2EnvironmentWithOptions(
        NULL, userDataFolder.empty() ? NULL : userDataFolder.c_str(), options.Get(),
        Callback<ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler>(
            [impl, alive](HRESULT r, ICoreWebView2Environment* env) -> HRESULT
            {
                if (!*alive)
                    return S_OK; // the host was destroyed while we were starting
                if (FAILED(r) || !env)
                {
                    if (impl->cb.OnInitFailed)
                        impl->cb.OnInitFailed();
                    return S_OK;
                }
                impl->env = env;
                HRESULT r2 = env->CreateCoreWebView2Controller(
                    impl->parent,
                    Callback<ICoreWebView2CreateCoreWebView2ControllerCompletedHandler>(
                        [impl, alive](HRESULT rc, ICoreWebView2Controller* ctl) -> HRESULT
                        {
                            if (!*alive)
                            {
                                if (ctl != NULL)
                                    ctl->Close(); // nobody left to own it
                                return S_OK;
                            }
                            if (FAILED(rc) || !ctl)
                            {
                                if (impl->cb.OnInitFailed)
                                    impl->cb.OnInitFailed();
                                return S_OK;
                            }
                            ApplyControllerReady(impl, ctl);
                            return S_OK;
                        })
                        .Get());
                if (FAILED(r2) && impl->cb.OnInitFailed)
                    impl->cb.OnInitFailed();
                return S_OK;
            })
            .Get());

    if (FAILED(hr))
    {
        if (cb.OnInitFailed)
            cb.OnInitFailed();
        return false;
    }
    return true;
}

bool CTcWebHost::IsReady() const { return p->ready; }

void CTcWebHost::Resize(int cx, int cy)
{
    p->pendingCx = cx; // remembered: the controller may not exist yet
    p->pendingCy = cy;
    if (p->controller)
    {
        RECT rc = {0, 0, cx, cy};
        p->controller->put_Bounds(rc);
    }
}

void CTcWebHost::SetZoomPercent(int pct)
{
    p->pendingZoom = pct;
    if (p->controller)
        p->controller->put_ZoomFactor(pct / 100.0);
}

void CTcWebHost::SetBackgroundColor(COLORREF color)
{
    // no GetGValue/GetBValue: their (WORD) cast trips /RTCc in debug builds
    p->bgColor = {0xFF, (BYTE)(color & 0xFF), (BYTE)((color >> 8) & 0xFF), (BYTE)((color >> 16) & 0xFF)};
    p->bgColorSet = true;
    ApplyBackgroundColor(p);
}

void CTcWebHost::Navigate(int version, const std::wstring& fragment)
{
    if (!p->webview)
        return;
    std::wstring url = p->baseUrl;
    url += L"?v=";
    wchar_t num[16];
    _itow_s(version, num, 10);
    url += num;
    if (!fragment.empty())
    {
        url += L"#";
        url += fragment;
    }
    p->lastNavigateUrl = url; // feature 430: the address a "latest" completion must have
    p->webview->Navigate(url.c_str());
}

void CTcWebHost::PostWebMessageJson(const std::wstring& json)
{
    if (p->webview && p->cfg.WebMessagesEnabled)
        p->webview->PostWebMessageAsJson(json.c_str());
}

// feature 430: a host script (contracts/webhost-script.md). ExecuteScript runs even while the
// document's scripts are off (Microsoft's IsScriptEnabled reference: "This only affects scripts in
// the document. Scripts injected with ExecuteScript runs even if script is disabled.") - measured
// in specs/430-mdview-reload/fix-log.md before mdview relied on it.
bool CTcWebHost::ExecuteScript(const std::wstring& script,
                               std::function<void(bool ok, const std::wstring& resultJson)> done)
{
    if (!p->webview)
        return false;
    std::shared_ptr<bool> alive = p->alive; // the completion may be queued past Destroy()
    HRESULT hr = p->webview->ExecuteScript(
        script.c_str(),
        Callback<ICoreWebView2ExecuteScriptCompletedHandler>(
            [alive, done](HRESULT r, LPCWSTR json) -> HRESULT
            {
                if (!*alive || !done)
                    return S_OK;
                done(SUCCEEDED(r), json != NULL ? std::wstring(json) : std::wstring());
                return S_OK;
            })
            .Get());
    return SUCCEEDED(hr);
}

void CTcWebHost::Focus()
{
    if (p->controller)
        p->controller->MoveFocus(COREWEBVIEW2_MOVE_FOCUS_REASON_PROGRAMMATIC);
}

void CTcWebHost::Destroy()
{
    if (p->alive)
        *p->alive = false; // in-flight creation completions become no-ops
    if (p->controller)
    {
        p->controller->Close();
        p->controller.Reset();
    }
    p->webview.Reset();
    p->env.Reset();
    p->ready = false;
    if (p->comInit)
    {
        CoUninitialize();
        p->comInit = false;
    }
}

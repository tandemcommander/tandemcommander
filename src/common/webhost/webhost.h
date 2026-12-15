// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later
//
// webhost.h - CTcWebHost: the product's shared, locked-down WebView2 hosting
// surface.
//
// Lifted out of src/plugins/mdview/webview.cpp by feature 070 because the
// shared-engine contract requires the second WebView2 consumer to move the
// common code here instead of copying it
// (architecture/11-webview2-integration.md S2.5,
//  specs/070-source-viewer-plugin/contracts/webview-host-sharing.md).
//
// What is shared: environment options (the ONE browser-arguments set), the
// canonical user data folder, the availability gate, environment/controller
// creation, the whole settings lockdown, navigation/new-window/resource
// interception, accelerator routing, zoom and background colour.
//
// What stays per-plugin: everything in TcWebHostConfig below -- the virtual
// host name, whether scripts and web messages are enabled, what the
// interceptor serves, and which keys map to which command.
//
// This header is COM-free on purpose so plugin code can hold a host by
// pointer without dragging WRL into its translation units.

#pragma once

#include <windows.h>
#include <string>
#include <vector>
#include <functional>

struct CTcWebHostImpl;

// One answer from a plugin's resource interceptor.
struct TcWebResponse
{
    const BYTE* Data = nullptr;   // borrowed; must outlive the call
    size_t Size = 0;
    std::wstring ContentType;     // e.g. L"text/html; charset=utf-8"
    std::wstring ExtraHeaders;    // additional headers, CRLF-separated, no trailing CRLF
    int Status = 200;
    const wchar_t* Reason = L"OK";
};

// Per-plugin configuration. Anything not here is an invariant of the shared
// lockdown and cannot be relaxed by a plugin.
struct TcWebHostConfig
{
    // Private origin, host part only (e.g. L"codeview.invalid"). The document
    // is always <https://host/DocumentPath>.
    std::wstring VirtualHost;
    std::wstring DocumentPath = L"doc.html";

    // mdview keeps both FALSE (feature 021 lockdown). codeview enables both:
    // its highlighting engine is bundled script and it needs a small typed
    // message channel (spec clarification 2026-08-26, FR-030..033).
    bool ScriptsEnabled = false;
    bool WebMessagesEnabled = false;

    // Answer a request for 'path' (the URL path, query and fragment stripped,
    // WITHOUT the leading slash). Return false to deny -- the host then serves
    // 403 (default-deny is the invariant, not the plugin's choice).
    std::function<bool(const std::wstring& path, TcWebResponse& out)> Serve;

    // Map a key to a plugin command id, or return 0 to let the engine have it.
    std::function<int(UINT vk, bool ctrl, bool shift)> Accelerator;

    // Diagnostics prefix for TRACE lines (e.g. L"codeview").
    std::string TraceName = "webhost";
};

class CTcWebHost
{
public:
    struct Callbacks
    {
        std::function<void()> OnReady;                            // controller ready
        std::function<void(const std::wstring&)> OnActivateLink;  // a USER-initiated navigation was refused (085)
        std::function<void()> OnInitFailed;                       // env/controller failure
        // feature 497: the engine cannot keep this view (its browser process exited, its page's
        // renderer failed beyond the reload budget, a kind this build does not know) - the viewer
        // reports and closes. A helper-process exit (GPU, utility, ...) never calls it; a renderer
        // failure first reloads the page (src/common/salwebprocfail.h, contract
        // specs/497-webview-helper-exit/contracts/webhost-process-failed.md).
        std::function<void()> OnProcessFailed;
        // feature 497 (optional): the host reloads the page after its renderer failed; the
        // viewer's per-page state starts over (the reloaded page raises the usual navigation
        // events). Called on the viewer's thread, after Reload() was accepted.
        std::function<void()> OnPageReloading;
        std::function<void(int)> OnZoomChanged;                   // engine-driven zoom, percent
        std::function<void(const std::wstring&)> OnWebMessage;    // only when WebMessagesEnabled
        // feature 430: every NavigationCompleted, after the host's own focus handling. 'latest' =
        // it is the last navigation of the plugin's own document the navigation gate let start
        // (a rebuild during a load completes the superseded one first); 'success' = IsSuccess.
        std::function<void(bool latest, bool success)> OnNavigationCompleted;
    };

    CTcWebHost();
    ~CTcWebHost();

    bool Create(HWND parent, const std::wstring& userDataFolder,
                const TcWebHostConfig& config, const Callbacks& cb);
    bool IsReady() const;
    void Resize(int cx, int cy);
    void SetZoomPercent(int pct);
    void Focus();

    // Surface colour shown before/between navigations (kills the white flash).
    // Callable before the controller exists; applied when it becomes ready.
    void SetBackgroundColor(COLORREF color);

    // Navigates to the configured document. 'version' cache-busts the URL when
    // the served content changed; 'fragment' scrolls within the same document.
    void Navigate(int version, const std::wstring& fragment = std::wstring());

    // Sends a JSON string to the page (no-op unless WebMessagesEnabled).
    void PostWebMessageJson(const std::wstring& json);

    // feature 430 (specs/430-mdview-reload/contracts/webhost-script.md): runs a HOST script in the
    // current top-level document - also while the document's own scripts are off; it switches no
    // setting of the lockdown. Pass only the plugin's own constant text (plus numbers it formatted
    // itself), never text from the document or the file. Returns false, and never calls 'done',
    // when there is no web view or the engine refused the call; otherwise 'done' (may be empty)
    // runs once on this thread with the result as JSON - never after Destroy().
    bool ExecuteScript(const std::wstring& script,
                       std::function<void(bool ok, const std::wstring& resultJson)> done);

    void Destroy();

    static bool RuntimeAvailable();

private:
    CTcWebHostImpl* p;
    CTcWebHost(const CTcWebHost&) = delete;
    CTcWebHost& operator=(const CTcWebHost&) = delete;
};

// --- shared-engine contract helpers ---------------------------------------
//
// architecture/11-webview2-integration.md S2.1: every WebView2 environment in
// the product uses this one folder. A different folder spawns a second, cold
// browser tree and gains nothing from any keeper.
std::wstring TcWebUserDataFolder();

// feature 428: the folder the program names for this process (CSalamanderGeneralAbstract::
// GetUserDataFolderW(SALUSERDATA_WEBVIEW2), interface 109) - set once at the plugin's entry,
// before any viewer or keeper creates an environment; TcWebUserDataFolder() then returns it. In the
// portable edition it is the copy's session folder in %TEMP% (removed at exit), never the profile.
void TcWebSetUserDataFolder(const wchar_t* folder);
// feature 428 (review): the portable edition got no folder from the program - no environment is
// created at all (never the profile's folder, never one next to the executable)
void TcWebRefuseUserDataFolder();
bool TcWebUserDataFolderRefused();

// architecture/11-webview2-integration.md S2.2: THE browser-arguments set.
// AdditionalBrowserArguments take effect only for the environment that STARTS
// the shared browser process; every later environment's arguments are silently
// ignored, so two definitions that drift apart would make the product behave
// differently depending on which plugin the user opened first. Every
// environment -- each plugin's viewer surfaces and each plugin's keeper --
// passes exactly this string; extending the set is a coordinated change here
// and nowhere else. Contract:
// specs/081-mdview-shared-webhost/contracts/browser-arguments-single-source.md.
const wchar_t* TcWebBrowserArguments();

// --- DPI mode of the WebView2 surfaces (feature 424, GitHub #29) ------------
//
// The program is system DPI aware; a system-aware process fixes its scaling at
// its OWN start. WebView2 gives the browser process the DPI mode of the thread
// that creates the environment (--embedded-browser-webview-dpi-awareness), so a
// system-aware browser started after a display-scaling change worked in other
// coordinates than the program: the page came out larger, offset and cut off.
// Contract: specs/424-webview-dpi-awareness/contracts/webhost-dpi.md.
//
// 1. Every environment is created inside this scope (CTcWebHost::Create and
//    CTcWebKeeper::Arm do it), so the browser runs per-monitor v2 aware.
// 2. A window hosting a CTcWebHost runs per-monitor v2 aware: its thread calls
//    TcWebEnterPerMonitorDpiThread() before creating it.
// 3. A rectangle from the core (system coordinates) goes through
//    TcWebSystemRectToPerMonitor() before a window is created at it.
// 4. WM_DPICHANGED: TcWebApplyDpiChanged(), then re-derive the window's own
//    DPI-dependent metrics.
class CTcWebPerMonitorDpiScope
{
public:
    CTcWebPerMonitorDpiScope();
    ~CTcWebPerMonitorDpiScope();

private:
    DPI_AWARENESS_CONTEXT Old;
    CTcWebPerMonitorDpiScope(const CTcWebPerMonitorDpiScope&) = delete;
    CTcWebPerMonitorDpiScope& operator=(const CTcWebPerMonitorDpiScope&) = delete;
};

// Per-monitor v2 for the rest of the calling thread (a viewer thread, at its
// start): code outside the window procedure then sees the window's coordinates.
void TcWebEnterPerMonitorDpiThread();

// 'rc' given in the program's system coordinates, in per-monitor (physical)
// coordinates: mapped through the monitor nearest to it (src/common/saldpirect.h).
// The identity at an unchanged display scaling.
RECT TcWebSystemRectToPerMonitor(const RECT& rc);

// WM_DPICHANGED: moves 'hwnd' to the rectangle Windows suggests (lParam).
void TcWebApplyDpiChanged(HWND hwnd, LPARAM lParam);

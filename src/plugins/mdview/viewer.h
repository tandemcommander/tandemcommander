// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later
//
// viewer.h - the mdview viewer window (WebView2 host).

#pragma once

#include "render.h"
#include "htmlgen.h"
#include "../../common/salviewrefresh.h" // feature 430: scroll keep, reload wait
#include <string>
#include <vector>

class CTcWebHost;
struct CMdFileWatch; // feature 430: the watch of the open file (viewer.cpp)

class CViewerWindow : public CWindow
{
public:
    HANDLE Lock;     // signaled once the (possibly temp) source file may be released
    char* Name;      // full UTF-8 path (heap; may exceed MAX_PATH) or NULL
    CTcWebHost* Web; // the shared WebView2 rendering surface (src/common/webhost/)

    HMENU HSchemeMenu; // the "Color Scheme" submenu (for radio/checkmark updates)
    HMENU HWidthMenu;  // the "Page Width" submenu (feature 314)

    HBRUSH BgBrush; // scheme docBg fill for WM_ERASEBKGND - the shared winliblt
                    // class brush is white and would flash before WebView2 paints

    const MdTheme* Theme;
    MdHtmlResult Html;        // current generated document (served by the host)
    std::wstring DecodedText; // decoded source (UTF-16); kept for re-render/find
    std::wstring FilePathW;   // display path (no \\?\)
    std::wstring DocDir;      // directory of the file (image resolution)
    MdEncoding Encoding;
    wchar_t FindText[256];
    int FindIndex;      // current match for find next/prev
    int DocVersion;     // bumped whenever Html is regenerated; Navigate(DocVersion, ...)
                        // makes that a fresh URL (full reload with the new marks),
                        // while a fragment at the SAME version is a same-document
                        // scroll. Owned here since feature 081 -- the shared host
                        // takes the version from its caller.
    bool RemoteAllowed; // per-document remote-image consent (D2)
    bool RenderPending; // set before the controller is ready
    bool SourceMode;    // "View Source" (Ctrl+U): raw text instead of rendered
    bool DarkMenus;     // IsDarkThemeActive() snapshot at creation; owner-drawn
                        // dark menu when set (036 convention: reopen adopts)
    int PageWidth;      // MdPageWidth of THIS window's page (feature 314): taken from
                        // g_pageWidth at creation; a choice sets both, and only this
                        // window is rebuilt (the rebuild keeps the scroll offset, 430)

    // Feature 408: the code block copy controls
    // (specs/408-mdview-code-copy/contracts/copy-address.md).
    std::wstring CopyToken; // 32 hex digits of SalGenRandom, made once per window;
                            // empty when the generator failed -> no controls
    unsigned CopySerial;    // counts the rendered (non-source) rebuilds; part of the
                            // address so a click on a replaced page copies nothing
    std::wstring CopyBase;  // the address prefix of the controls in Html ("" = none)
    HWND CopyTip;           // the native "Copied" notice (a tracking tooltip), made on
                            // the first copy; outside the page, so the page's CSS can
                            // neither hide nor fake it (review 1, M1)

    // Feature 430 (specs/430-mdview-reload/data-model.md): every rebuild keeps the scroll offset;
    // View > Refresh and Automatic refresh read the file again.
    CSalScrollKeep ScrollKeep;   // read the offset -> navigate -> restore at the latest completion
    std::wstring PendingFragment; // the fragment of the newest page (navigated after a read)
    CSalReloadWait ReloadWait;   // the automatic reload: 300 ms wait, 3 retries, one error box
    CMdFileWatch* Watch;         // non-NULL while g_autoRefresh and a file is shown
    bool ErrorBoxOpen;           // this window shows its "could not be read" box

    int EnumFilesSourceUID;
    int EnumFilesCurrentIndex;

public:
    CViewerWindow(int enumFilesSourceUID, int enumFilesCurrentIndex);
    ~CViewerWindow();

    HANDLE GetLock();
    void OpenViewedFile(const char* name, BOOL setLock = TRUE);

protected:
    virtual LRESULT WindowProc(UINT uMsg, WPARAM wParam, LPARAM lParam);

    void BuildMenu();
    void RefreshSchemeChecks();
    const MdTheme* EffectiveTheme();
    void RebuildHtml();                                               // (re)generate Html only
    void ShowDocument(const std::wstring& fragment = std::wstring()); // serve + navigate
    void Regenerate(const std::wstring& fragment = std::wstring());   // RebuildHtml + ShowDocument
    void RenderDocument();
    void SetZoom(int pct);
    void SelectScheme(int idx);
    void CycleScheme(int dir);
    void SelectPageWidth(int level);
    void DoFind(BOOL forward, BOOL prompt);
    void ActivateLink(const std::wstring& uri);
    void CopyCodeBlock(size_t index); // feature 408
    void ShowCopyNotice(const std::wstring& text);
    void HideCopyNotice();
    void UpdateTitle();
    void EngineFailed();

    // feature 430
    void NavigateKept(const std::wstring& fragment); // a new page of DocVersion, offset kept
    void NavigateNewest();
    void OnNavigationCompleted(bool latest, bool success);
    bool ReadSource(std::vector<BYTE>& bytes, bool& tooLarge, DWORD& err);
    void Reload(bool automatic);
    void ShowReloadError(DWORD err);
    void DoReloadWait(CSalReloadWaitAction action);
    void UpdateWatch(); // start or stop the watch to match g_autoRefresh
    void StopWatch();
    void OnWatchSignaled();
    void SeamLog(const std::wstring& line); // Debug probe seam TC_MDVIEW_PROBE_SCROLL_LOG
};

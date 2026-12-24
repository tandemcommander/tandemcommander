// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

#include "precomp.h"

#include "mainwnd.h"
#include "cfgdlg.h"
#include "dialogs.h"
#include "gui.h"
#include "brand.h"
#include "upddlg.h"

HWND UpdateAboutWindow = NULL;

static HWND UpdateNoticeWindow = NULL;     // this instance's notification
static CSalUpdVersion UpdateNoticeVersion; // the version it announces (valid while the window exists)
static CUpdateNoticeForm UpdateNoticeForm = unfClassic; // feature 420: its form (valid while the window exists)
static CSalUpdRelease UpdateNoticeShownRelease;         // feature 420: its release (valid while the window exists)
static BOOL UpdateManualWaiting = FALSE;
static BOOL UpdateNoticeAttached = FALSE; // the dialog object got its window (it then deletes itself)

// how long the wait dialog of a manual check stays hidden, and when the caller gives up
#define UPDATEMANUAL_QUIET_MS 500
#define UPDATEMANUAL_GIVEUP_MS 15000
#define IDT_UPDATECHECKING 1
#define IDT_UPDN_PROGRESS 2 // feature 421: the notification shows the progress of Download & Install
#define UPDN_PROGRESS_MS 250
#define IDT_UPDN_LEVEL 3 // feature 421 review S2: a level stepped to with the list closed is applied after a pause
#define UPDN_LEVEL_SETTLE_MS 1000

//
// ****************************************************************************
// CUpdateLink
//

LRESULT
CUpdateLink::WindowProc(UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    if (uMsg == WM_GETDLGCODE)
    {
        LRESULT code = CHyperLink::WindowProc(uMsg, wParam, lParam);
        MSG* msg = (MSG*)lParam;
        if (msg != NULL && msg->message == WM_KEYDOWN && msg->wParam == VK_RETURN)
            code |= DLGC_WANTMESSAGE; // Enter is ours, not the default button's
        return code;
    }
    if (uMsg == WM_KEYDOWN && wParam == VK_RETURN)
    {
        ExecuteIt();
        return 0;
    }
    return CHyperLink::WindowProc(uMsg, wParam, lParam);
}

//
// ****************************************************************************
// opening an address
//

BOOL UpdateCheck_OpenUrl(HWND parent, const char* url)
{
    CALL_STACK_MESSAGE1("UpdateCheck_OpenUrl()");
    WCHAR urlW[SALUPD_URL_MAX];
    int i = 0;
    for (; url[i] != 0 && i < _countof(urlW) - 1; i++)
        urlW[i] = (WCHAR)(unsigned char)url[i]; // constructed addresses are ASCII
    urlW[i] = 0;

    BOOL ok;
#ifdef _DEBUG
    // test seam, Debug builds only: a probe records what would be opened instead of starting a browser
    WCHAR logName[MAX_PATH];
    DWORD len = GetEnvironmentVariableW(L"TC_UPDATECHECK_OPENLOG", logName, _countof(logName));
    if (len > 0 && len < _countof(logName))
    {
        HANDLE file = NOHANDLES(CreateFileW(logName, FILE_APPEND_DATA, FILE_SHARE_READ, NULL, OPEN_ALWAYS,
                                            FILE_ATTRIBUTE_NORMAL, NULL));
        ok = file != INVALID_HANDLE_VALUE;
        if (ok)
        {
            DWORD written;
            WriteFile(file, url, (DWORD)strlen(url), &written, NULL);
            WriteFile(file, "\r\n", 2, &written, NULL);
            NOHANDLES(CloseHandle(file));
        }
    }
    else
#endif // _DEBUG
        ok = (INT_PTR)ShellExecuteW(parent, L"open", urlW, NULL, NULL, SW_SHOWNORMAL) > 32;

    if (!ok)
    {
        char text[SALUPD_URL_MAX + 500];
        _snprintf_s(text, _TRUNCATE, LoadStrU8(IDS_UPDATE_ERR_BROWSER), url);
        char title[200];
        lstrcpyn(title, LoadStrU8(IDS_UPDATE_TITLE), _countof(title));
        if (SalMessageBox(parent, text, title, MB_YESNO | MB_ICONEXCLAMATION) == IDYES)
            CopyTextToClipboardU8Report(parent, url);
    }
    return ok;
}

//
// ****************************************************************************
// CUpdateNoticeDialog - the notification about a new version
//
// Modeless and owned by the main window: it does not block the program at
// start-up, an installer's close request finds the main window enabled, and
// it can be shown without taking the keyboard. It holds nothing to lose, so
// it declares itself closable for an unattended close (feature 088).
//

class CUpdateNoticeDialog : public CCommonDialog
{
public:
    CUpdateNoticeDialog(HWND parent, const CSalUpdRelease& release, BOOL activate, CUpdateNoticeForm form);
    ~CUpdateNoticeDialog();

protected:
    virtual INT_PTR DialogProc(UINT uMsg, WPARAM wParam, LPARAM lParam);

    void PaintHeader();              // (re)paints the header band into HeaderBitmap
    void FitVersionFont(int ctrlID); // the largest of the three faces in which the control's text fits
    void DrawArrow(DRAWITEMSTRUCT* dis);
    void ApplyForm(); // feature 420: the buttons and the hint of the form, laid out left to right
    // feature 421: the level choice (stored level; enabled for an installed copy with the check on)
    void SetDefaultLater(BOOL redraw); // feature 534
    void RefreshLevel();
    // feature 421: the window shows (TRUE) or leaves (FALSE) the download of Download & Install
    void SetDownloading(BOOL on);
    void ShowProgress();
    // feature 421: stores the level chosen in the drop-down and lets the main window act on it
    void ApplyLevelChoice();

    CSalUpdRelease Release;
    BOOL Activate; // FALSE: the window must not take the activation or the keyboard when it appears
    CUpdateNoticeForm Form;
    BOOL Eligible;    // feature 421: the copy was installed by the installer
    BOOL DliOffered;  // feature 421: the classic form offers Download & Install
    BOOL NotifyOnly;  // feature 534: updates are the administrator's, no download is offered
    BOOL Downloading; // feature 421: Download & Install waits for its download
    BOOL LevelPending; // feature 421 review S2: a level stepped to with the closed list waits to be applied
    CBitmap* HeaderBitmap;
    RECT WordmarkR;
    RECT LogoR;
    int AccentY;
    int BandBottom; // first row below the header band
    HFONT HTitleFont;
    HFONT HVersionFont;
};

CUpdateNoticeDialog::CUpdateNoticeDialog(HWND parent, const CSalUpdRelease& release, BOOL activate,
                                         CUpdateNoticeForm form)
    : CCommonDialog(HLanguage, IDD_UPDATENOTICE, parent, ooStandard)
{
    Release = release;
    Activate = activate;
    Form = form;
    Eligible = FALSE;
    DliOffered = FALSE;
    NotifyOnly = FALSE;
    Downloading = FALSE;
    LevelPending = FALSE;
    HeaderBitmap = NULL;
    memset(&WordmarkR, 0, sizeof(WordmarkR));
    memset(&LogoR, 0, sizeof(LogoR));
    AccentY = 0;
    BandBottom = 0;
    HTitleFont = NULL;
    HVersionFont = NULL;
}

CUpdateNoticeDialog::~CUpdateNoticeDialog()
{
    if (HeaderBitmap != NULL)
        delete HeaderBitmap;
    if (HTitleFont != NULL)
        HANDLES(DeleteObject(HTitleFont));
    if (HVersionFont != NULL)
        HANDLES(DeleteObject(HVersionFont));
}

void CUpdateNoticeDialog::PaintHeader()
{
    RECT client;
    GetClientRect(HWindow, &client);
    if (HeaderBitmap != NULL)
    {
        delete HeaderBitmap;
        HeaderBitmap = NULL;
    }
    // the accent line is a few pixels high; the bitmap is cut to the band once its height is known
    int maxBandH = AccentY + 40;
    CBitmap* bitmap = new CBitmap();
    HDC hDC = HANDLES(GetDC(NULL));
    BOOL ok = bitmap->CreateBmp(hDC, client.right, maxBandH);
    HANDLES(ReleaseDC(NULL, hDC));
    if (!ok)
    {
        delete bitmap;
        BandBottom = AccentY;
        return;
    }
    RECT band = {0, 0, client.right, maxBandH};
    BandBottom = TCPaintBrandHeader(bitmap->HMemDC, &band, &WordmarkR, &LogoR, AccentY);
    HeaderBitmap = bitmap;
}

void CUpdateNoticeDialog::FitVersionFont(int ctrlID)
{
    HWND hCtrl = GetDlgItem(HWindow, ctrlID);
    if (hCtrl == NULL)
        return;
    WCHAR text[SALUPD_VERSION_TEXT_MAX];
    int len = GetWindowTextW(hCtrl, text, _countof(text));
    RECT r;
    GetClientRect(hCtrl, &r);
    HFONT fonts[3] = {HVersionFont, HTitleFont, (HFONT)SendMessage(HWindow, WM_GETFONT, 0, 0)};
    HDC hDC = HANDLES(GetDC(hCtrl));
    for (int i = 0; i < 3; i++)
    {
        if (fonts[i] == NULL)
            continue;
        HFONT hOld = (HFONT)SelectObject(hDC, fonts[i]);
        SIZE size = {0, 0};
        GetTextExtentPoint32W(hDC, text, len, &size);
        SelectObject(hDC, hOld);
        if (size.cx <= r.right || i == 2)
        {
            SendMessage(hCtrl, WM_SETFONT, (WPARAM)fonts[i], FALSE);
            break;
        }
    }
    HANDLES(ReleaseDC(hCtrl, hDC));
}

void CUpdateNoticeDialog::ApplyForm()
{
#ifdef TC_PORTABLE
    // feature 428 (contracts/update-check-portable.md): no level list - the portable edition never
    // downloads or installs, so "When a new version is found" means nothing there (the identity of
    // the General page, which hides it too). The buttons take the list's place and the window
    // gets shorter by as much; this runs once, before the buttons are laid out (they keep their top).
    HWND levelLabel = GetDlgItem(HWindow, IDC_UPDN_LEVELLABEL);
    HWND levelList = GetDlgItem(HWindow, IDC_UPDN_LEVEL);
    HWND okBtn = GetDlgItem(HWindow, IDOK);
    if (levelLabel != NULL && levelList != NULL && okBtn != NULL && (GetWindowLong(levelLabel, GWL_STYLE) & WS_VISIBLE) != 0)
    {
        RECT lr, br;
        GetWindowRect(levelLabel, &lr);
        GetWindowRect(okBtn, &br);
        int delta = br.top - lr.top;
        ShowWindow(levelLabel, SW_HIDE);
        ShowWindow(levelList, SW_HIDE);
        if (delta > 0)
        {
            static const int buttons[] = {IDC_UPDN_DLINSTALL, IDOK, IDCANCEL, IDC_UPDN_SKIP};
            for (int i = 0; i < (int)_countof(buttons); i++)
            {
                HWND h = GetDlgItem(HWindow, buttons[i]);
                RECT r;
                if (h != NULL && GetWindowRect(h, &r))
                {
                    MapWindowPoints(NULL, HWindow, (POINT*)&r, 2);
                    SetWindowPos(h, NULL, r.left, r.top - delta, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
                }
            }
            RECT wr;
            GetWindowRect(HWindow, &wr);
            SetWindowPos(HWindow, NULL, 0, 0, wr.right - wr.left, wr.bottom - wr.top - delta,
                         SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
        }
    }
#endif
    // feature 421: what this copy and this release allow
    Eligible = UpdInstall_IsEligible(NULL);
    DliOffered = Form == unfClassic && UpdInstall_DownloadInstallOffered(Release);
    NotifyOnly = UpdInstall_IsNotifyOnly(); // feature 534

    // the texts of the form (the classic form keeps the dialog's own texts, except the hint)
    if (Form == unfOffer)
    {
        SetDlgItemTextW(HWindow, IDOK, LoadStrW(IDS_UPDATE_BTN_INSTALLNOW));
        SetDlgItemTextW(HWindow, IDC_UPDN_HINT, LoadStrW(IDS_UPDATE_HINT_OFFER));
    }
    else if (DliOffered) // feature 421: Download & Install first, Download (browser) second
    {
        SetDlgItemTextW(HWindow, IDC_UPDN_DLINSTALL, LoadStrW(IDS_UPDATE_BTN_DLINSTALL));
        SetDlgItemTextW(HWindow, IDC_UPDN_HINT, LoadStrW(IDS_UPDATE_HINT_DLI));
    }
    else if (NotifyOnly) // feature 534: the administrator installs it - nothing to download here
    {
        SetDlgItemTextW(HWindow, IDC_UPDN_HINT, LoadStrW(IDS_UPDATE_HINT_NOTIFYONLY));
        HWND download = GetDlgItem(HWindow, IDOK);
        if (download != NULL)
        {
            ShowWindow(download, SW_HIDE);
            EnableWindow(download, FALSE);
        }
    }
    else if (!Eligible) // feature 421: say why this copy offers only the browser download
#ifdef TC_PORTABLE // feature 428: how a portable copy is updated
        SetDlgItemTextW(HWindow, IDC_UPDN_HINT, LoadStrW(IDS_UPDATE_HINT_PORTABLE_EDITION));
#else
        SetDlgItemTextW(HWindow, IDC_UPDN_HINT, LoadStrW(IDS_UPDATE_HINT_PORTABLE));
#endif
    // feature 422: no "Install When I Close" - nothing is installed when the program closes
    HWND dlInstall = GetDlgItem(HWindow, IDC_UPDN_DLINSTALL);
    if (dlInstall != NULL && !DliOffered)
    {
        ShowWindow(dlInstall, SW_HIDE);
        EnableWindow(dlInstall, FALSE);
    }
    if (DliOffered) // clarification: Download & Install is the default button, as Install Now is on the offer
    {
        SendDlgItemMessage(HWindow, IDOK, BM_SETSTYLE, BS_PUSHBUTTON, FALSE);
        SendDlgItemMessage(HWindow, IDC_UPDN_DLINSTALL, BM_SETSTYLE, BS_DEFPUSHBUTTON, FALSE);
        SendMessage(HWindow, DM_SETDEFID, IDC_UPDN_DLINSTALL, 0);
    }

    if (NotifyOnly) // feature 534: Remind Me Later is the default
        SetDefaultLater(FALSE);

    // the visible buttons left to right, each at least as wide as in the template and wide enough
    // for its text (translations); the window grows when they do not fit; feature 421: Download &
    // Install (first in the template, the first tab stop) is also the first from the left
    static const int ids[4] = {IDC_UPDN_DLINSTALL, IDOK, IDCANCEL, IDC_UPDN_SKIP};
    const int idCount = (int)_countof(ids);
    RECT gapR = {0, 0, 6, 0}; // the gap between buttons, in dialog units
    RECT padR = {0, 0, 8, 0}; // the margin left and right of a button's text
    MapDialogRect(HWindow, &gapR);
    MapDialogRect(HWindow, &padR);
    int gap = gapR.right;
    int margin = padR.right;
    RECT first;
    HWND hFirst = GetDlgItem(HWindow, IDOK);
    if (hFirst == NULL)
        return;
    GetWindowRect(hFirst, &first);
    MapWindowPoints(NULL, HWindow, (POINT*)&first, 2);
    int x = first.left;
    HFONT font = (HFONT)SendMessage(HWindow, WM_GETFONT, 0, 0);
    HDC hDC = HANDLES(GetDC(HWindow));
    HFONT oldFont = font != NULL ? (HFONT)SelectObject(hDC, font) : NULL;
    for (int i = 0; i < idCount; i++)
    {
        HWND h = GetDlgItem(HWindow, ids[i]);
        if (h == NULL || (GetWindowLong(h, GWL_STYLE) & WS_VISIBLE) == 0) // the dialog itself is not shown yet
            continue;
        RECT r;
        GetWindowRect(h, &r);
        MapWindowPoints(NULL, HWindow, (POINT*)&r, 2);
        WCHAR text[200];
        int len = GetWindowTextW(h, text, _countof(text));
        RECT tr = {0, 0, 0, 0};
        DrawTextW(hDC, text, len, &tr, DT_CALCRECT | DT_SINGLELINE); // '&' is measured as the underline
        int textW = tr.right - tr.left;
        if (ids[i] == IDC_UPDN_DLINSTALL) // feature 421: also wide enough for "Cancel Download" (no relayout later)
        {
            const WCHAR* cancel = LoadStrW(IDS_UPDATE_BTN_CANCELDL);
            RECT cr = {0, 0, 0, 0};
            DrawTextW(hDC, cancel, (int)wcslen(cancel), &cr, DT_CALCRECT | DT_SINGLELINE);
            textW = max(textW, (int)(cr.right - cr.left));
        }
        int w = max(r.right - r.left, textW + 2 * margin);
        SetWindowPos(h, NULL, x, r.top, w, r.bottom - r.top, SWP_NOZORDER | SWP_NOACTIVATE);
        x += w + gap;
    }
    if (oldFont != NULL)
        SelectObject(hDC, oldFont);
    HANDLES(ReleaseDC(HWindow, hDC));
    RECT client;
    GetClientRect(HWindow, &client);
    int need = x - gap + first.left; // the same margin on the right as on the left
    if (need > client.right)
    {
        // UX test 8: the window grows - the artwork keeps its place at the right edge and the texts
        // below the band use the new width
        int grow = need - client.right;
        RECT wr;
        GetWindowRect(HWindow, &wr);
        SetWindowPos(HWindow, NULL, 0, 0, wr.right - wr.left + grow, wr.bottom - wr.top,
                     SWP_NOZORDER | SWP_NOMOVE | SWP_NOACTIVATE);
        HWND logo = GetDlgItem(HWindow, IDC_UPDN_LOGO); // a placeholder: its rectangle is read later
        RECT lr;
        if (logo != NULL && GetWindowRect(logo, &lr))
        {
            MapWindowPoints(NULL, HWindow, (POINT*)&lr, 2);
            SetWindowPos(logo, NULL, lr.left + grow, lr.top, 0, 0, SWP_NOZORDER | SWP_NOSIZE | SWP_NOACTIVATE);
        }
    }
    else if (need < client.right)
    {
        // UX test 8: fewer or narrower buttons share the row out to the right margin (as 123's form)
        int count = 0;
        for (int i = 0; i < idCount; i++)
        {
            HWND h = GetDlgItem(HWindow, ids[i]);
            if (h != NULL && (GetWindowLong(h, GWL_STYLE) & WS_VISIBLE) != 0)
                count++;
        }
        int extra = client.right - need;
        int pos = first.left;
        for (int i = 0, k = 0; i < idCount && count > 0; i++)
        {
            HWND h = GetDlgItem(HWindow, ids[i]);
            if (h == NULL || (GetWindowLong(h, GWL_STYLE) & WS_VISIBLE) == 0)
                continue;
            RECT r;
            GetWindowRect(h, &r);
            MapWindowPoints(NULL, HWindow, (POINT*)&r, 2);
            int add = extra / count + (k < extra % count ? 1 : 0);
            k++;
            int w = r.right - r.left + add;
            SetWindowPos(h, NULL, pos, r.top, w, r.bottom - r.top, SWP_NOZORDER | SWP_NOACTIVATE);
            pos += w + gap;
        }
    }

    // UX test 1 / 2: the texts below the band span exactly the row of buttons (the same margins) -
    // also when the window grew, and whatever width a translation's layout gave them
    GetClientRect(HWindow, &client);
    static const int texts[] = {IDC_UPDN_HINT, IDC_UPDN_ATSTARTUP, IDC_UPDN_RELEASED, IDC_UPDN_NOTES,
                                IDC_UPDN_LEVELLABEL, IDC_UPDN_LEVEL};
    for (int i = 0; i < (int)_countof(texts); i++)
    {
        HWND h = GetDlgItem(HWindow, texts[i]);
        RECT r;
        if (h != NULL && GetWindowRect(h, &r))
        {
            MapWindowPoints(NULL, HWindow, (POINT*)&r, 2);
            int height = r.bottom - r.top;
            RECT dropped;
            // feature 421: a drop-down list's height includes its list - keep it, or the list cannot open
            if (texts[i] == IDC_UPDN_LEVEL && SendMessage(h, CB_GETDROPPEDCONTROLRECT, 0, (LPARAM)&dropped))
                height = max(height, (int)(dropped.bottom - dropped.top));
            SetWindowPos(h, NULL, first.left, r.top, client.right - 2 * first.left, height,
                         SWP_NOZORDER | SWP_NOACTIVATE);
        }
    }
    HWND accent = GetDlgItem(HWindow, IDC_UPDN_ACCENT); // a placeholder spanning the window
    RECT ar;
    if (accent != NULL && GetWindowRect(accent, &ar))
    {
        MapWindowPoints(NULL, HWindow, (POINT*)&ar, 2);
        SetWindowPos(accent, NULL, 0, ar.top, client.right, ar.bottom - ar.top, SWP_NOZORDER | SWP_NOACTIVATE);
    }
}

void CUpdateNoticeDialog::SetDefaultLater(BOOL redraw)
{
    SendDlgItemMessage(HWindow, IDOK, BM_SETSTYLE, BS_PUSHBUTTON, redraw);
    SendDlgItemMessage(HWindow, IDCANCEL, BM_SETSTYLE, BS_DEFPUSHBUTTON, redraw);
    SendMessage(HWindow, DM_SETDEFID, IDCANCEL, 0);
}

void CUpdateNoticeDialog::RefreshLevel()
{
    HWND hLevel = GetDlgItem(HWindow, IDC_UPDN_LEVEL);
    if (hLevel == NULL)
        return;
    if (SendMessageW(hLevel, CB_GETCOUNT, 0, 0) != 3)
    {
        SendMessageW(hLevel, CB_RESETCONTENT, 0, 0);
        SendMessageW(hLevel, CB_ADDSTRING, 0, (LPARAM)LoadStrW(IDS_UPDATE_LEVEL_NOTIFY));
        SendMessageW(hLevel, CB_ADDSTRING, 0, (LPARAM)LoadStrW(IDS_UPDATE_LEVEL_OFFER));
        SendMessageW(hLevel, CB_ADDSTRING, 0, (LPARAM)LoadStrW(IDS_UPDATE_LEVEL_AUTO));
    }
    // never under the user's open list, nor over a choice that waits to be applied
    if (SendMessageW(hLevel, CB_GETDROPPEDSTATE, 0, 0) == 0 && !LevelPending)
        SendMessageW(hLevel, CB_SETCURSEL, (WPARAM)(int)UpdInstall_GetLevel(), 0);
    // as on Configuration > General: the level means something only while the check is on, and only
    // for a copy installed by the installer (a portable copy is told why, ApplyForm)
    BOOL enable = SalUpdLevelChoiceEnabled(IsDlgButtonChecked(HWindow, IDC_UPDN_ATSTARTUP) == BST_CHECKED, Eligible); // 442: one rule
    EnableWindow(hLevel, enable);
    EnableWindow(GetDlgItem(HWindow, IDC_UPDN_LEVELLABEL), enable);
}

void CUpdateNoticeDialog::ApplyLevelChoice()
{
    LevelPending = FALSE;
    KillTimer(HWindow, IDT_UPDN_LEVEL);
    int level = (int)SendDlgItemMessageW(HWindow, IDC_UPDN_LEVEL, CB_GETCURSEL, 0, 0);
    if (level >= (int)sulNotify && level <= (int)sulAutomatic && level != (int)UpdInstall_GetLevel())
    {
        UpdInstall_SetLevel((CSalUpdLevel)level);
        UpdInstall_OnSettingsChanged(); // a lowered level drops an automatic arm (420)
        // the main window applies it to this window (it may replace or close it)
        PostMessage(::GetParent(HWindow), WM_USER_UPDATENOTICE_LEVEL, (WPARAM)level, 0);
    }
}

void CUpdateNoticeDialog::ShowProgress()
{
    ULONGLONG received = 0, total = 0;
    UpdInstall_GetDownloadProgress(Release.Version, &received, &total);
    unsigned percent = total > 0 ? (unsigned)min((ULONGLONG)100, received * 100 / total) : 0;
    WCHAR version[SALUPD_VERSION_TEXT_MAX];
    char versionA[SALUPD_VERSION_TEXT_MAX];
    SalUpdFormatVersion(Release.Version, versionA, sizeof(versionA));
    int i = 0;
    for (; versionA[i] != 0 && i < _countof(version) - 1; i++)
        version[i] = (WCHAR)(unsigned char)versionA[i]; // a formatted version is ASCII
    version[i] = 0;
    WCHAR text[400];
    _snwprintf_s(text, _TRUNCATE, LoadStrW(IDS_UPDATE_DLI_PROGRESS), version, percent);
    SetDlgItemTextW(HWindow, IDC_UPDN_HINT, text);
}

void CUpdateNoticeDialog::SetDownloading(BOOL on)
{
    Downloading = on;
    SetDlgItemTextW(HWindow, IDC_UPDN_DLINSTALL, LoadStrW(on ? IDS_UPDATE_BTN_CANCELDL : IDS_UPDATE_BTN_DLINSTALL));
    if (on)
    {
        ShowProgress();
        SetTimer(HWindow, IDT_UPDN_PROGRESS, UPDN_PROGRESS_MS, NULL);
    }
    else
    {
        KillTimer(HWindow, IDT_UPDN_PROGRESS);
        SetDlgItemTextW(HWindow, IDC_UPDN_HINT, LoadStrW(IDS_UPDATE_HINT_DLI));
    }
}

void CUpdateNoticeDialog::DrawArrow(DRAWITEMSTRUCT* dis)
{
    // drawn, so that it does not depend on a glyph of the dialog font
    HDC hDC = dis->hDC;
    RECT r = dis->rcItem;
    FillRect(hDC, &r, ThemeSysColorBrush(COLOR_BTNFACE));
    int h = r.bottom - r.top;
    int w = r.right - r.left;
    int midY = r.top + h / 2;
    int thick = max(1, h / 9);
    int head = max(3, h / 3);
    HPEN hPen = HANDLES(CreatePen(PS_SOLID, thick, ThemeSysColor(COLOR_GRAYTEXT)));
    HPEN hOldPen = (HPEN)SelectObject(hDC, hPen);
    int x1 = r.left + w / 8;
    int x2 = r.right - w / 8;
    MoveToEx(hDC, x1, midY, NULL);
    LineTo(hDC, x2, midY);
    MoveToEx(hDC, x2 - head, midY - head, NULL);
    LineTo(hDC, x2, midY);
    LineTo(hDC, x2 - head - 1, midY + head + 1);
    SelectObject(hDC, hOldPen);
    HANDLES(DeleteObject(hPen));
}

INT_PTR
CUpdateNoticeDialog::DialogProc(UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    CALL_STACK_MESSAGE4("CUpdateNoticeDialog::DialogProc(0x%X, 0x%IX, 0x%IX)", uMsg, wParam, lParam);

    switch (uMsg)
    {
    case WM_INITDIALOG:
    {
        UpdateNoticeWindow = HWindow;
        UpdateNoticeVersion = Release.Version;
        UpdateNoticeForm = Form;
        UpdateNoticeShownRelease = Release;
        UpdateNoticeAttached = TRUE;
        ApplyForm(); // feature 420: first - the window may grow, and the header band follows its width
        SetPropW(HWindow, UPDATENOTICE_WINDOW_PROP, (HANDLE)(INT_PTR)1);
        // nothing to lose here: an installer may close the program while this window is open
        SetPropA(HWindow, SALCLOSEAPP_WINDOW_PROP, (HANDLE)(INT_PTR)1);

        // the placeholders give the layout of the painted header band
        RECT accentR;
        GetDlgItemRectAndDestroy(HWindow, IDC_UPDN_WORDMARK, &WordmarkR);
        GetDlgItemRectAndDestroy(HWindow, IDC_UPDN_LOGO, &LogoR);
        GetDlgItemRectAndDestroy(HWindow, IDC_UPDN_ACCENT, &accentR);
        AccentY = accentR.top;
        PaintHeader();

        // the heading and the two versions use the dialog's own font, larger and bold
        HFONT hFont = (HFONT)SendMessage(HWindow, WM_GETFONT, 0, 0);
        LOGFONT lf;
        if (hFont != NULL && GetObject(hFont, sizeof(lf), &lf) != 0)
        {
            LONG baseHeight = lf.lfHeight;
            lf.lfWeight = FW_BOLD;
            lf.lfHeight = MulDiv(baseHeight, 14, 10);
            HTitleFont = HANDLES(CreateFontIndirect(&lf));
            lf.lfHeight = MulDiv(baseHeight, 21, 10);
            HVersionFont = HANDLES(CreateFontIndirect(&lf));
        }
        if (HTitleFont != NULL)
            SendDlgItemMessage(HWindow, IDC_UPDN_TITLE, WM_SETFONT, (WPARAM)HTitleFont, FALSE);
        if (HVersionFont != NULL)
        {
            SendDlgItemMessage(HWindow, IDC_UPDN_INSTVER, WM_SETFONT, (WPARAM)HVersionFont, FALSE);
            SendDlgItemMessage(HWindow, IDC_UPDN_NEWVER, WM_SETFONT, (WPARAM)HVersionFont, FALSE);
        }

        // both versions are printed from parsed numbers
        char version[SALUPD_VERSION_TEXT_MAX];
        CSalUpdVersion installed;
        UpdateCheck_GetInstalledVersion(&installed);
        SalUpdFormatVersion(installed, version, sizeof(version));
        SalSetDlgItemTextU8(HWindow, IDC_UPDN_INSTVER, version);
        SalUpdFormatVersion(Release.Version, version, sizeof(version));
        SalSetDlgItemTextU8(HWindow, IDC_UPDN_NEWVER, version);
        // a version number is never cut: one that does not fit its place in the large face
        // (up to "99999.99999.99999" is valid) is shown in the next smaller one
        FitVersionFont(IDC_UPDN_INSTVER);
        FitVersionFont(IDC_UPDN_NEWVER);

        WCHAR date[100];
        if (UpdateTestMode) // feature 420: the release is announced because of the test, not because it is newer
            SetDlgItemTextW(HWindow, IDC_UPDN_RELEASED, LoadStrW(IDS_UPDATE_TESTMODE));
        else if (UpdateCheck_FormatDate(Release.PublishedUtc, date, _countof(date)))
        {
            WCHAR released[200];
            _snwprintf_s(released, _TRUNCATE, LoadStrW(IDS_UPDATE_RELEASED), date);
            SetDlgItemTextW(HWindow, IDC_UPDN_RELEASED, released);
        }

        CUpdateLink* notes = new CUpdateLink(HWindow, IDC_UPDN_NOTES);
        if (notes != NULL)
        {
            notes->SetText(LoadStrU8(IDS_UPDATE_NOTESLINK));
            notes->SetActionPostCommand(IDC_UPDN_NOTESCMD);
        }

        CUpdateState state;
        UpdateCheck_LoadState(&state);
        CheckDlgButton(HWindow, IDC_UPDN_ATSTARTUP, state.CheckAtStartup ? BST_CHECKED : BST_UNCHECKED);
        RefreshLevel(); // feature 421

        CCommonDialog::DialogProc(uMsg, wParam, lParam); // centres the window on its owner
        if (DliOffered)
        {
            // feature 421 (as 420's UX test 2 for the automatic form): Download & Install is the default
            // also in its drawing - set again after the base initialisation, which leaves the
            // template's DEFPUSHBUTTON (Download) styled
            SendDlgItemMessage(HWindow, IDOK, BM_SETSTYLE, BS_PUSHBUTTON, TRUE);
            SendDlgItemMessage(HWindow, IDC_UPDN_DLINSTALL, BM_SETSTYLE, BS_DEFPUSHBUTTON, TRUE);
            SendMessage(HWindow, DM_SETDEFID, IDC_UPDN_DLINSTALL, 0);
            // shown again (another form, a reshow) while its download runs: the download state again
            if (UpdInstall_IsInstallRequested(Release.Version))
                SetDownloading(TRUE);
        }
        if (NotifyOnly) // feature 534: again after the base initialisation, as above
            SetDefaultLater(TRUE);
        // TRUE lets the dialog manager give the keyboard focus to the first control - and with it
        // the activation, even for a window that is not visible yet. A notification that arrives
        // while the user works must take neither (contracts/ui.md, "Showing").
        return Activate;
    }

    case WM_ACTIVATE:
    {
        if (LOWORD(wParam) != WA_INACTIVE) // the option may have been changed in the configuration meanwhile
        {
            CUpdateState state;
            UpdateCheck_LoadState(&state);
            CheckDlgButton(HWindow, IDC_UPDN_ATSTARTUP, state.CheckAtStartup ? BST_CHECKED : BST_UNCHECKED);
            RefreshLevel(); // feature 421: also the level
            // Round 3 (420): never move the focus by a posted message here - it cancelled the click
            // that activated the window.
        }
        break;
    }

    case WM_TIMER:
    {
        if (wParam == IDT_UPDN_LEVEL) // feature 421 review S2: the stepped level settled
        {
            ApplyLevelChoice();
            return TRUE;
        }
        if (wParam == IDT_UPDN_PROGRESS) // feature 421
        {
            // the request ended: the main window took it (the installer starts, or the failure was
            // reported), or it was dropped - the window offers its first state again
            if (!UpdInstall_IsInstallRequested(Release.Version))
                SetDownloading(FALSE);
            else
                ShowProgress();
            return TRUE;
        }
        break;
    }

    case WM_THEMECHANGED:
    case WM_SYSCOLORCHANGE:
    {
        PaintHeader(); // the band follows the application theme
        InvalidateRect(HWindow, NULL, TRUE);
        break;
    }

    case WM_ERASEBKGND:
    {
        HDC hDC = (HDC)wParam;
        RECT client;
        GetClientRect(HWindow, &client);
        RECT body = client;
        body.top = BandBottom;
        FillRect(hDC, &body, ThemeSysColorBrush(COLOR_BTNFACE));
        if (HeaderBitmap != NULL)
            BitBlt(hDC, 0, 0, client.right, BandBottom, HeaderBitmap->HMemDC, 0, 0, SRCCOPY);
        else
        {
            RECT band = client;
            band.bottom = BandBottom;
            FillRect(hDC, &band, ThemeSysColorBrush(COLOR_BTNFACE));
        }
        SetWindowLongPtr(HWindow, DWLP_MSGRESULT, TRUE);
        return TRUE;
    }

    case WM_CTLCOLORSTATIC:
    {
        HDC hDC = (HDC)wParam;
        BOOL dark = IsDarkThemeActive();
        int id = GetWindowLong((HWND)lParam, GWL_ID);
        if (id == IDC_UPDN_TITLE) // stands on the painted band
        {
            SetTextColor(hDC, dark ? TC_COLOR_TEXT_DARKBG : TC_COLOR_TEXT_LIGHTBG);
            SetBkMode(hDC, TRANSPARENT);
            return (INT_PTR)GetStockObject(NULL_BRUSH);
        }
        COLORREF text = ThemeSysColor(COLOR_BTNTEXT);
        switch (id)
        {
        case IDC_UPDN_NEWVER: // the dominant element
            text = dark ? TC_COLOR_ORANGE_DARKBG : TC_COLOR_ORANGE_LIGHTBG;
            break;
        case IDC_UPDN_INSTVER:
        case IDC_UPDN_INSTLABEL:
        case IDC_UPDN_NEWLABEL:
            text = ThemeSysColor(COLOR_GRAYTEXT);
            break;
        }
        SetTextColor(hDC, text);
        SetBkColor(hDC, ThemeSysColor(COLOR_BTNFACE));
        return (INT_PTR)ThemeSysColorBrush(COLOR_BTNFACE);
    }

    case WM_DRAWITEM:
    {
        DRAWITEMSTRUCT* dis = (DRAWITEMSTRUCT*)lParam;
        if (dis != NULL && dis->CtlID == IDC_UPDN_ARROW)
        {
            DrawArrow(dis);
            SetWindowLongPtr(HWindow, DWLP_MSGRESULT, TRUE);
            return TRUE;
        }
        break;
    }

    case WM_COMMAND:
    {
        switch (LOWORD(wParam))
        {
        case IDOK: // Download: the installer of the new version, in the default browser
        {
            if (NotifyOnly) // feature 534: the button is hidden; no other way may start it
                return TRUE;
            if (Form != unfClassic) // feature 420: Install Now - the installer closes the program
            {
                // round 5 NOTE: InstallNow may show a message box, and while it is up this window can be
                // replaced (destroyed with its object) - nothing of the object is used after the call
                CSalUpdRelease release = Release;
                HWND self = HWindow;
                HWND parent = ::GetParent(HWindow);
                int res = UpdInstall_InstallNow(self, release);
                if (!IsWindow(self))
                    return TRUE;
                if (res == UPDNOW_STARTED)
                    DestroyWindow(self);
                else if (res == UPDNOW_DAMAGED) // UX test 5: the browser download is all that is left
                    PostMessage(parent, WM_USER_UPDATENOTICE_FORM, unfClassic, 0);
                return TRUE; // otherwise the user was told; the window stays
            }
            char url[SALUPD_URL_MAX];
#ifdef TC_PORTABLE // feature 428 (FR-017): the release page, where the portable archive is - never the installer
            if (SalUpdReleaseNotesUrl(Release.Version, url, sizeof(url)) && UpdateCheck_OpenUrl(HWindow, url))
#else
            if (SalUpdInstallerUrl(Release.Version, url, sizeof(url)) && UpdateCheck_OpenUrl(HWindow, url))
#endif
                DestroyWindow(HWindow);
            return TRUE; // on failure the window stays (the user was told and offered the address)
        }

        case IDC_UPDN_NOTESCMD: // the link: the release notes of that version
        {
            char url[SALUPD_URL_MAX];
            if (SalUpdReleaseNotesUrl(Release.Version, url, sizeof(url)))
                UpdateCheck_OpenUrl(HWindow, url);
            return TRUE;
        }

        case IDC_UPDN_DLINSTALL: // feature 421: Download & Install / Cancel Download
        {
            if (!DliOffered)
                return TRUE;
            if (Downloading)
            {
                UpdInstall_CancelDownloadAndInstall(); // stops the download when the click started it
                // review 2 S-A: "not now" also for a background download that keeps running - the
                // automatic level must not install this version silently seconds later
                if (MainWindow != NULL)
                    MainWindow->OnUpdateDownloadCancelled(Release.Version);
                SetDownloading(FALSE);
                return TRUE;
            }
            // a message box inside may outlive this window (420 round 5 NOTE): nothing of the object
            // is used after the call unless the window still exists
            CSalUpdRelease release = Release;
            HWND self = HWindow;
            HWND mainWnd = ::GetParent(HWindow);
            int res = UpdInstall_DownloadAndInstall(self, mainWnd, release);
            if (!IsWindow(self))
                return TRUE;
            if (res == UPDDLI_STARTED)
                DestroyWindow(self); // the installer closes the program
            else if (res == UPDDLI_DOWNLOADING)
                SetDownloading(TRUE);
            return TRUE; // UPDDLI_FAILED: the user was told; the window stays
        }

        case IDC_UPDN_LEVEL: // feature 421: the same setting as Configuration > General, written at once
        {
            // review S2: with the list closed, an arrow key or the wheel steps through the levels - each
            // step must not act (one Down on the offer form would plan the silent install and close the
            // window); the choice is applied after a pause, when the list closes, or when it loses focus
            switch (HIWORD(wParam))
            {
            case CBN_SELCHANGE:
                if (SendDlgItemMessageW(HWindow, IDC_UPDN_LEVEL, CB_GETDROPPEDSTATE, 0, 0) == 0)
                {
                    LevelPending = TRUE;
                    SetTimer(HWindow, IDT_UPDN_LEVEL, UPDN_LEVEL_SETTLE_MS, NULL);
                }
                break; // with the list open, its closing applies it
            case CBN_CLOSEUP:
                ApplyLevelChoice();
                break;
            case CBN_KILLFOCUS:
                if (LevelPending)
                    ApplyLevelChoice();
                break;
            }
            return TRUE;
        }

        case IDC_UPDN_SKIP: // this version is not offered at start-up any more; a newer one is
        {
            UpdInstall_CancelDownloadAndInstall(); // feature 421: a Download & Install of it stops
            if (!UpdateTestMode) // feature 420: a test writes none of 123's stored state
                UpdateCheck_SetSkippedVersion(Release.Version);
            UpdInstall_SkipVersion(Release.Version); // feature 420: no arm, no installer of it any more
            UpdInstall_NoteSkipClick(Release.Version); // round 4: also not the one downloading now
            DestroyWindow(HWindow);
            return TRUE;
        }

        case IDC_UPDN_ATSTARTUP: // the same setting as Configuration > General, written at once
        {
            if (HIWORD(wParam) == BN_CLICKED)
            {
                BOOL on = IsDlgButtonChecked(HWindow, IDC_UPDN_ATSTARTUP) == BST_CHECKED;
                UpdateCheck_SetCheckAtStartup(on);
                UpdInstall_OnSettingsChanged(); // feature 420: an automatic arm needs the check on
                RefreshLevel();                 // feature 421: the level choice follows the check box
            }
            return TRUE;
        }

            // IDCANCEL (Remind Me Later, Esc, the close button): CDialog destroys the window
        }
        break;
    }

    case WM_DESTROY:
    {
        RemovePropW(HWindow, UPDATENOTICE_WINDOW_PROP);
        RemovePropA(HWindow, SALCLOSEAPP_WINDOW_PROP);
        KillTimer(HWindow, IDT_UPDN_PROGRESS);
        if (LevelPending) // review S2: a stepped level is stored also when the window closes before the pause ends
            ApplyLevelChoice();
        // feature 421: closing the window (Remind Me Later, Esc, Download, a replacement by another
        // version) drops a Download & Install still waiting for its download - the user can no longer
        // see or cancel it; a request the main window already took is not affected
        if (Downloading && UpdInstall_IsInstallRequested(Release.Version))
            UpdInstall_CancelDownloadAndInstall();
        if (UpdateNoticeWindow == HWindow)
            UpdateNoticeWindow = NULL;
        break;
    }
    }
    return CCommonDialog::DialogProc(uMsg, wParam, lParam);
}

HWND UpdateNotice_GetWindow()
{
    return UpdateNoticeWindow;
}

BOOL UpdateNotice_GetRelease(CSalUpdRelease* release)
{
    if (UpdateNoticeWindow == NULL || !IsWindow(UpdateNoticeWindow))
        return FALSE;
    *release = UpdateNoticeShownRelease;
    return TRUE;
}

static BOOL CALLBACK UpdateNoticeEnumProc(HWND hwnd, LPARAM lParam)
{
    if (GetPropW(hwnd, UPDATENOTICE_WINDOW_PROP) != NULL)
    {
        *(HWND*)lParam = hwnd;
        return FALSE;
    }
    return TRUE;
}

HWND UpdateNotice_FindAny()
{
    if (UpdateNoticeWindow != NULL && IsWindow(UpdateNoticeWindow))
        return UpdateNoticeWindow;
    HWND found = NULL;
    EnumWindows(UpdateNoticeEnumProc, (LPARAM)&found);
    return found;
}

CUpdateNoticeForm UpdateNotice_GetForm()
{
    return UpdateNoticeForm;
}

void UpdateNotice_Reshow(HWND mainWindow, CUpdateNoticeForm form, BOOL force)
{
    if (UpdateNoticeWindow == NULL || !IsWindow(UpdateNoticeWindow) || (UpdateNoticeForm == form && !force))
        return;
    CSalUpdRelease release = UpdateNoticeShownRelease;
    BOOL active = GetForegroundWindow() == UpdateNoticeWindow; // the user works with it: it stays in front
    if (UpdateNoticeForm == form) // forced: UpdateNotice_Show replaces only another version or form
        UpdateNotice_Close();
    UpdateNotice_Show(mainWindow, release, active, form);
}

void UpdateNotice_Show(HWND mainWindow, const CSalUpdRelease& release, BOOL activate, CUpdateNoticeForm form)
{
    CALL_STACK_MESSAGE3("UpdateNotice_Show(, , %d, %d)", activate, (int)form);
    // our own window announcing another version than the one just found is replaced (a check on
    // demand found a newer release while the notification was open); feature 420: also one of
    // another form (the installer finished downloading while the classic form was open)
    if (UpdateNoticeWindow != NULL && IsWindow(UpdateNoticeWindow) &&
        (SalUpdVersionCompare(UpdateNoticeVersion, release.Version) != 0 || UpdateNoticeForm != form))
    {
        // review NOTE: the replacement does not take the keyboard by itself - an Enter meant for the
        // classic form's Download must not land on Install Now
        UpdateNotice_Close();
    }

    HWND existing = UpdateNotice_FindAny();
    if (existing != NULL) // one notification per user
    {
        if (activate)
        {
            if (IsIconic(existing))
                ShowWindow(existing, SW_RESTORE);
            SetForegroundWindow(existing);
        }
        return;
    }

    CUpdateNoticeDialog* dlg = new CUpdateNoticeDialog(mainWindow, release, activate, form);
    if (dlg == NULL)
        return;
    UpdateNoticeAttached = FALSE;
    HWND hDlg = dlg->Create(); // the object is released when the window is destroyed
    if (hDlg == NULL)
    {
        TRACE_E("UpdateNotice_Show(): unable to create the notification window.");
        if (!UpdateNoticeAttached)
            delete dlg; // the window was never created, so nobody else releases the object
        return;
    }
    ShowWindow(hDlg, activate ? SW_SHOW : SW_SHOWNOACTIVATE);
    if (activate)
        SetForegroundWindow(hDlg);
}

void UpdateNotice_Close()
{
    if (UpdateNoticeWindow != NULL && IsWindow(UpdateNoticeWindow))
        DestroyWindow(UpdateNoticeWindow);
    UpdateNoticeWindow = NULL;
}

//
// ****************************************************************************
// CUpdateCheckingDialog - shown while a check the user asked for takes longer
// than a moment; Cancel aborts the request
//

class CUpdateCheckingDialog : public CCommonDialog
{
public:
    CUpdateCheckingDialog(HWND parent, DWORD startTick)
        : CCommonDialog(HLanguage, IDD_UPDATECHECKING, parent)
    {
        StartTick = startTick;
        GaveUp = FALSE;
    }

protected:
    virtual INT_PTR DialogProc(UINT uMsg, WPARAM wParam, LPARAM lParam);

    DWORD StartTick;
    BOOL GaveUp;
};

INT_PTR
CUpdateCheckingDialog::DialogProc(UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    switch (uMsg)
    {
    case WM_INITDIALOG:
    {
        SetTimer(HWindow, IDT_UPDATECHECKING, 50, NULL);
        break;
    }

    case WM_TIMER:
    {
        if (wParam == IDT_UPDATECHECKING)
        {
            if (!UpdateCheck_IsRunning())
            {
                KillTimer(HWindow, IDT_UPDATECHECKING);
                EndDialog(HWindow, IDOK);
            }
            else if (!GaveUp && GetTickCount() - StartTick >= UPDATEMANUAL_GIVEUP_MS)
            {
                GaveUp = TRUE; // the answer of a manual check is bounded (SC-006)
                UpdateCheck_Cancel(TRUE);
            }
            return TRUE;
        }
        break;
    }

    case WM_COMMAND:
    {
        if (LOWORD(wParam) == IDCANCEL)
        {
            UpdateCheck_Cancel(FALSE); // returns at once; the check is no longer "running"
            KillTimer(HWindow, IDT_UPDATECHECKING);
            EndDialog(HWindow, IDCANCEL);
            return TRUE;
        }
        break;
    }

    case WM_DESTROY:
    {
        KillTimer(HWindow, IDT_UPDATECHECKING);
        break;
    }
    }
    return CCommonDialog::DialogProc(uMsg, wParam, lParam);
}

BOOL UpdateCheck_ManualUIWaiting()
{
    return UpdateManualWaiting;
}

static void UpdateCheck_ShowAnswer(HWND parent, int textID, UINT icon, const char* arg)
{
    char text[1000];
    if (arg != NULL)
        _snprintf_s(text, _TRUNCATE, LoadStrU8(textID), arg);
    else
        lstrcpyn(text, LoadStrU8(textID), _countof(text));
    char title[200];
    lstrcpyn(title, LoadStrU8(IDS_UPDATE_TITLE), _countof(title));
    SalMessageBox(parent, text, title, MB_OK | icon);
}

BOOL UpdateCheck_RunManualUI(HWND parent, CUpdateCheckDone* done)
{
    CALL_STACK_MESSAGE1("UpdateCheck_RunManualUI()");
    if (UpdateManualWaiting)
        return FALSE; // already asked (the command came twice)

    HWND mainWnd = MainWindow != NULL ? MainWindow->HWindow : parent;
    DWORD startTick = GetTickCount();
    if (!UpdateCheck_StartManual(mainWnd))
    {
        UpdateCheck_ShowAnswer(parent, IDS_UPDATE_ERR_START, MB_ICONEXCLAMATION, NULL);
        return FALSE;
    }

    UpdateManualWaiting = TRUE;
    // most answers arrive within a moment: no dialog flashes for them
    while (UpdateCheck_IsRunning() && GetTickCount() - startTick < UPDATEMANUAL_QUIET_MS)
        Sleep(15);
    if (UpdateCheck_IsRunning())
        CUpdateCheckingDialog(parent, startTick).Execute();
    // the result is announced in the same step in which the check stops being "running"
    BOOL has = UpdateCheck_TakeResult(done);
    UpdateManualWaiting = FALSE;
    if (!has)
        return FALSE; // taken elsewhere, or the program is closing

    // the About dialog (when it is not the caller) shows the new state too
    if (UpdateAboutWindow != NULL && UpdateAboutWindow != parent)
        PostMessage(UpdateAboutWindow, WM_USER_UPDATECHECK_DONE, 0, 0);

    switch (done->Result)
    {
    case surNewer:
        return TRUE;

    case surUpToDate:
    {
        // the installed version, printed from numbers
        char version[SALUPD_VERSION_TEXT_MAX];
        CSalUpdVersion installed;
        UpdateCheck_GetInstalledVersion(&installed);
        SalUpdFormatVersion(installed, version, sizeof(version));
        UpdateCheck_ShowAnswer(parent, IDS_UPDATE_UPTODATE, MB_ICONINFORMATION, version);
        break;
    }

    case surUnreachable:
        UpdateCheck_ShowAnswer(parent, IDS_UPDATE_ERR_UNREACHABLE, MB_ICONEXCLAMATION, NULL);
        break;

    case surRefused:
        UpdateCheck_ShowAnswer(parent, IDS_UPDATE_ERR_REFUSED, MB_ICONEXCLAMATION, NULL);
        break;

    case surUnexpected:
        UpdateCheck_ShowAnswer(parent, IDS_UPDATE_ERR_UNEXPECTED, MB_ICONEXCLAMATION, NULL);
        break;

    case surCancelled:
        break; // the user cancelled: nothing is shown
    }
    return FALSE;
}

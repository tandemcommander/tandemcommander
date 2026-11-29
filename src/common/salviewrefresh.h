// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later
//
// salviewrefresh.h - feature 430: the pure rules of the Markdown Viewer's refresh
// (specs/430-mdview-reload/data-model.md). Header-only: the mdview plug-in includes it, saltests
// tests it (TestViewRefresh430).
//
//  - SalParseScrollOffset / SalFormatScrollOffset: the page's vertical scroll offset as the
//    engine reports it (the JSON result of a host script) and as the viewer writes it back;
//  - CSalScrollKeep: which step a rebuild of the page takes so that the new page ends at the
//    offset of the old one (read it first, navigate, restore at the latest completed navigation);
//  - CSalReloadWait: the automatic reload - 300 ms after the last change notification, 3 retries
//    300 ms apart for a file that cannot be read, then one error report.

#pragma once

#include <wchar.h>

// The largest offset accepted (CSS px). A page that long does not exist; anything larger is
// treated as a value that is not an offset.
#define SAL_SCROLL_OFFSET_MAX 100000000.0

// The JSON result of "window.scrollY": a JSON number, finite, >= 0 and <= SAL_SCROLL_OFFSET_MAX,
// with nothing else around it but blanks. Anything else (null, a string, NaN written as null,
// "-0.5", "1e3x", an empty text) -> false and *out unchanged: nothing is restored.
inline bool SalParseScrollOffset(const wchar_t* json, double* out)
{
    if (json == NULL || out == NULL)
        return false;
    const wchar_t* s = json;
    while (*s == L' ' || *s == L'\t' || *s == L'\r' || *s == L'\n')
        s++;
    // JSON number grammar: -? (0 | [1-9][0-9]*) (. [0-9]+)? ([eE] [+-]? [0-9]+)?
    bool neg = false;
    if (*s == L'-')
    {
        neg = true;
        s++;
    }
    if (*s < L'0' || *s > L'9')
        return false;
    double v = 0;
    if (*s == L'0')
        s++;
    else
        while (*s >= L'0' && *s <= L'9')
        {
            v = v * 10 + (*s - L'0');
            if (v > 1e300)
                return false;
            s++;
        }
    if (*s == L'.')
    {
        s++;
        if (*s < L'0' || *s > L'9')
            return false;
        double scale = 0.1;
        while (*s >= L'0' && *s <= L'9')
        {
            v += (*s - L'0') * scale;
            scale /= 10;
            s++;
        }
    }
    if (*s == L'e' || *s == L'E')
    {
        s++;
        bool eneg = false;
        if (*s == L'+' || *s == L'-')
        {
            eneg = *s == L'-';
            s++;
        }
        if (*s < L'0' || *s > L'9')
            return false;
        int e = 0;
        while (*s >= L'0' && *s <= L'9')
        {
            if (e < 1000)
                e = e * 10 + (*s - L'0');
            s++;
        }
        for (int i = 0; i < e && v != 0; i++)
        {
            v = eneg ? v / 10 : v * 10;
            if (v > 1e300)
                return false;
        }
    }
    while (*s == L' ' || *s == L'\t' || *s == L'\r' || *s == L'\n')
        s++;
    if (*s != 0)
        return false;
    if (neg && v != 0)
        return false; // a negative offset is not an offset ("-0" is 0)
    if (!(v >= 0) || v > SAL_SCROLL_OFFSET_MAX)
        return false;
    *out = v;
    return true;
}

// The offset as the viewer writes it into "window.scrollTo(0,<text>)": digits, a point and two
// decimals, independent of any locale (never a comma). A value outside 0..SAL_SCROLL_OFFSET_MAX
// (or NaN) is written as 0. 'buf' takes at least 16 characters.
inline void SalFormatScrollOffset(double y, wchar_t* buf, size_t bufLen)
{
    if (buf == NULL || bufLen == 0)
        return;
    if (!(y >= 0) || y > SAL_SCROLL_OFFSET_MAX)
        y = 0;
    unsigned long long c = (unsigned long long)(y * 100.0 + 0.5); // hundredths, rounded
    unsigned long long whole = c / 100, frac = c % 100;
    wchar_t tmp[32];
    int n = 0;
    do
    {
        tmp[n++] = (wchar_t)(L'0' + whole % 10);
        whole /= 10;
    } while (whole != 0 && n < 24);
    size_t i = 0;
    while (n > 0 && i + 1 < bufLen)
        buf[i++] = tmp[--n];
    const wchar_t tail[3] = {L'.', (wchar_t)(L'0' + frac / 10), (wchar_t)(L'0' + frac % 10)};
    for (int k = 0; k < 3 && i + 1 < bufLen; k++)
        buf[i++] = tail[k];
    buf[i] = 0;
}

// --- which navigation completed (review 1 of feature 430) ----------------------------------
//
// The shared host reports a completed navigation as the "latest" one only when its address is
// the address the plug-in navigated to last - compared without the fragment (a find match's jump
// in the same page is the same document). Order is not enough: the cancelled completion of a page
// that a newer rebuild replaced can come BEFORE the newer navigation's NavigationStarting
// (measured: 14 of 40 quick scheme-change pairs lost the offset). NULL is no address.
inline bool SalSameDocumentAddress(const wchar_t* a, const wchar_t* b)
{
    if (a == NULL || b == NULL)
        return false;
    while (*a != 0 && *a != L'#' && *b != 0 && *b != L'#')
    {
        if (*a != *b)
            return false;
        a++;
        b++;
    }
    bool endA = *a == 0 || *a == L'#';
    bool endB = *b == 0 || *b == L'#';
    return endA && endB;
}

// --- the scroll-keep sequence --------------------------------------------------------------

enum CSalScrollKeepAction
{
    SSK_NONE,               // nothing to do now
    SSK_READ_THEN_NAVIGATE, // read the offset of the page shown, then call ReadDone, then navigate
    SSK_NAVIGATE,           // navigate to the newest page now
    SSK_RESTORE,            // set the offset returned in *y on the page that just loaded
};

class CSalScrollKeep
{
public:
    enum State
    {
        Idle,    // no navigation of ours in flight
        Reading, // the offset of the page shown is being read; the newest page waits for it
        Loading, // the newest page is loading; Target is set on it when it completed
    };

    CSalScrollKeep() { Reset(); }

    // The engine is gone or the window starts over: no page, no target.
    void Reset()
    {
        St = Idle;
        HasTarget = false;
        Target = 0;
        PageShown = false;
        PendingFragment = false;
    }

    // A rebuild of the page is requested. 'fragment': the new page jumps to a fragment (a find
    // match) - the jump is its own position, no offset is restored over it.
    CSalScrollKeepAction Rebuild(bool fragment)
    {
        switch (St)
        {
        case Idle:
            if (!PageShown || fragment)
            {
                St = Loading;
                HasTarget = false;
                return SSK_NAVIGATE;
            }
            St = Reading;
            PendingFragment = false;
            return SSK_READ_THEN_NAVIGATE;
        case Reading:
            PendingFragment = fragment; // the newest page decides when the read ends
            return SSK_NONE;
        default: // Loading: the page being loaded never showed the user's offset - keep the target
            if (fragment)
                HasTarget = false;
            return SSK_NAVIGATE;
        }
    }

    // The read of SSK_READ_THEN_NAVIGATE finished ('ok' = a valid offset in 'y').
    CSalScrollKeepAction ReadDone(bool ok, double y)
    {
        if (St != Reading)
            return SSK_NONE; // stale
        St = Loading;
        HasTarget = ok && !PendingFragment;
        Target = HasTarget ? y : 0;
        PendingFragment = false;
        return SSK_NAVIGATE;
    }

    // A navigation completed. Only the latest one counts; a successful one shows a page.
    CSalScrollKeepAction NavigationCompleted(bool latest, bool success, double* y)
    {
        if (!latest)
            return SSK_NONE;
        if (success)
            PageShown = true;
        if (St != Loading)
            return SSK_NONE; // e.g. a fragment-only jump of Find Next, or one that came while reading
        St = Idle;
        bool restore = success && HasTarget;
        HasTarget = false;
        if (!restore)
            return SSK_NONE;
        if (y != NULL)
            *y = Target;
        return SSK_RESTORE;
    }

    State GetState() const { return St; }
    bool GetPageShown() const { return PageShown; }

private:
    State St;
    bool HasTarget;
    double Target;
    bool PageShown;
    bool PendingFragment;
};

// --- the automatic reload wait -------------------------------------------------------------

#define SAL_RELOAD_WAIT_MS 300 // after the last change notification; also between retries
#define SAL_RELOAD_RETRIES 3   // retries after a failed read before the error is reported

enum CSalReloadWaitAction
{
    SRW_NONE,
    SRW_START_TIMER, // (re)start the one-shot timer of SAL_RELOAD_WAIT_MS
    SRW_READ,        // read the file now and report the result with ReadResult
    SRW_REPORT,      // show the error; call BoxClosed when it is closed
};

class CSalReloadWait
{
public:
    CSalReloadWait() { Stop(); }

    void Stop()
    {
        Waiting = false;
        Failures = 0;
        BoxOpen = false;
        ChangedWhileBox = false;
    }

    // A change notification for the file.
    CSalReloadWaitAction Changed()
    {
        if (BoxOpen)
        {
            ChangedWhileBox = true;
            return SRW_NONE;
        }
        Waiting = true;
        Failures = 0;
        return SRW_START_TIMER;
    }

    // The timer fired (the viewer kills it: one-shot).
    CSalReloadWaitAction TimerFired()
    {
        if (!Waiting || BoxOpen)
            return SRW_NONE;
        Waiting = false;
        return SRW_READ;
    }

    // The result of the read of SRW_READ.
    CSalReloadWaitAction ReadResult(bool ok)
    {
        if (ok)
        {
            Failures = 0;
            return SRW_NONE;
        }
        if (++Failures <= SAL_RELOAD_RETRIES)
        {
            Waiting = true;
            return SRW_START_TIMER;
        }
        Failures = 0;
        BoxOpen = true;
        ChangedWhileBox = false;
        return SRW_REPORT;
    }

    // The error of SRW_REPORT was closed: a change that came meanwhile is waited for now.
    CSalReloadWaitAction BoxClosed()
    {
        BoxOpen = false;
        if (!ChangedWhileBox)
            return SRW_NONE;
        ChangedWhileBox = false;
        return Changed();
    }

    bool IsWaiting() const { return Waiting; }
    int GetFailures() const { return Failures; }
    bool IsBoxOpen() const { return BoxOpen; }

private:
    bool Waiting;
    int Failures;
    bool BoxOpen;
    bool ChangedWhileBox;
};

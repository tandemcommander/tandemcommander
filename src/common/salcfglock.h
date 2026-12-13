// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

//*****************************************************************************
//
// salcfglock.h
//
// Feature 473: the objects every copy of one user shares - the configuration
// lock, the first-instance mark, the legacy-configuration session mark - were
// mutexes Global\TandemCommander<Name>_<SID> with an Everyone descriptor. Any
// user of a shared host could create them first: holding the lock hung the
// victim's start for ever, a faked first-instance mark hid the TEMP clean-up,
// a faked legacy mark sent a fresh profile to the 0.1.x registry root. They
// now live in a private namespace whose boundary is the user's SID (Windows
// refuses a boundary SID the caller's token lacks), and the lock's wait is
// bounded: after SAL_CFGLOCK_ASK_MS the waiting thread asks Retry / Cancel.
//
// This header holds the pure rules (names, the wait / ask / leave decisions);
// the kernel calls are in salamdr6.cpp and dialogs4.cpp.
// Contract: specs/473-user-namespace-mutexes/contracts/user-namespace.md.
// Header-only, covered by saltests (cfglock473_tests.inc).
//
//*****************************************************************************

#include <windows.h>

// the private namespace: boundary name + the user's SID, alias
#define SAL_USERNS_BOUNDARY L"TandemCommanderUser"
#define SAL_USERNS_ALIAS L"TandemCommander"

// the first wait of a thread before the user is asked, and the silent wait after "Cancel"
#define SAL_CFGLOCK_ASK_MS 20000
#define SAL_CFGLOCK_DEGRADED_MS 1000

// "<prefix>\<base>" into 'buf' (wide, the base is ASCII / UTF-8 of ASCII); FALSE (and an empty
// buffer) when 'base' has a non-ASCII byte or the name does not fit - a name is never cut
inline BOOL SalUserNsObjectNameW(WCHAR* buf, int size, const WCHAR* prefix, const char* base)
{
    if (buf == NULL || size <= 0)
        return FALSE;
    buf[0] = 0;
    if (prefix == NULL || base == NULL)
        return FALSE;
    int n = 0;
    for (const WCHAR* p = prefix; *p != 0; p++)
    {
        if (n + 1 >= size)
        {
            buf[0] = 0;
            return FALSE;
        }
        buf[n++] = *p;
    }
    if (n + 1 >= size)
    {
        buf[0] = 0;
        return FALSE;
    }
    buf[n++] = L'\\';
    for (const char* b = base; *b != 0; b++)
    {
        if ((unsigned char)*b >= 0x80 || n + 1 >= size)
        {
            buf[0] = 0;
            return FALSE;
        }
        buf[n++] = (WCHAR)(unsigned char)*b;
    }
    buf[n] = 0;
    return TRUE;
}

// the configuration lock's state of one thread
struct CSalCfgLockThread
{
    int Depth;   // entries of this thread not yet left
    BOOL Owned;  // this thread owns the kernel mutex (released when Depth returns to 0)
    BOOL Asking; // this thread shows the Retry / Cancel box
};

// TRUE = this entry must wait for the kernel mutex (the thread's outermost entry);
// FALSE = nested, or the thread is asking (a message handled inside the box): enter at once
inline BOOL SalCfgLockMustWait(const CSalCfgLockThread* t)
{
    return t->Depth <= 0 && !t->Asking;
}

// how long the outermost entry waits before the next decision
inline DWORD SalCfgLockWaitMs(BOOL degraded)
{
    return degraded ? SAL_CFGLOCK_DEGRADED_MS : SAL_CFGLOCK_ASK_MS;
}

enum ESalCfgLockWait
{
    sclwAcquired, // WAIT_OBJECT_0 or WAIT_ABANDONED (the holder ended without releasing)
    sclwTimeout,
    sclwFailed, // WAIT_FAILED
};

enum ESalCfgLockNext
{
    sclnEnterOwned,   // enter, the thread owns the mutex
    sclnEnterUnowned, // enter without the mutex
    sclnAsk,          // show the box
    sclnWaitAgain,
};

// the step after one wait of the outermost entry; 'canAsk' = a box may be shown (not during an
// unattended close)
inline ESalCfgLockNext SalCfgLockAfterWait(ESalCfgLockWait result, BOOL degraded, BOOL canAsk)
{
    switch (result)
    {
    case sclwAcquired:
        return sclnEnterOwned;
    case sclwTimeout:
        if (degraded)
            return sclnEnterUnowned; // the user chose to continue: silent
        return canAsk ? sclnAsk : sclnWaitAgain;
    default:
        return sclnEnterUnowned; // the old code continued after a failed wait too
    }
}

// the step after the box: Retry = wait again, Cancel = continue without the lock (and degrade)
inline ESalCfgLockNext SalCfgLockAfterAnswer(BOOL retry)
{
    return retry ? sclnWaitAgain : sclnEnterUnowned;
}

// the degraded state after a step: obtaining the lock ends it, Cancel starts it
inline BOOL SalCfgLockDegradedAfter(ESalCfgLockNext step, BOOL fromAnswer, BOOL degraded)
{
    if (step == sclnEnterOwned)
        return FALSE;
    if (fromAnswer && step == sclnEnterUnowned)
        return TRUE;
    return degraded;
}

// review 2 of 473: a "Save In Progress" mark found while this thread entered WITHOUT the lock (the
// user chose Cancel, so another process holds it) is that process's save running now, not an
// interrupted save: never a reason to rename or offer to remove the configuration.
// 'lockSkipped' = an inter-process lock exists and this thread's section does not own it.
inline BOOL SalCfgLockSaveMarkMeansDamaged(BOOL lockSkipped)
{
    return !lockSkipped;
}

// TRUE = an inter-process lock exists and the thread's open section entered without it
inline BOOL SalCfgLockSkippedByThread(const CSalCfgLockThread* t, BOOL haveMutex)
{
    return haveMutex && t->Depth > 0 && !t->Owned;
}

// review 3 of 473: a read of the configuration this thread made WITHOUT the lock may have seen
// another process's save half-done (its sections are cleared before they are written again). Such
// a read makes the whole session read-only: it never writes the configuration back - a save would
// store the half-read sections over the complete ones. The flag is set once and never cleared.
inline BOOL SalCfgReadMakesSessionReadOnly(BOOL lockSkipped)
{
    return lockSkipped;
}

// TRUE = the session may write its configuration (the main one and the plug-ins')
inline BOOL SalCfgSessionMaySave(BOOL sessionReadOnly)
{
    return !sessionReadOnly;
}

// records an entry ('owned' only for the outermost entry that obtained the mutex)
inline void SalCfgLockEntered(CSalCfgLockThread* t, BOOL owned)
{
    t->Depth++;
    if (owned)
        t->Owned = TRUE;
}

// records a leave; FALSE = no entry to leave (unbalanced, nothing changed); '*release' = the
// thread must release the kernel mutex now
inline BOOL SalCfgLockLeave(CSalCfgLockThread* t, BOOL* release)
{
    *release = FALSE;
    if (t->Depth <= 0)
        return FALSE;
    t->Depth--;
    if (t->Depth == 0)
    {
        *release = t->Owned;
        t->Owned = FALSE;
    }
    return TRUE;
}

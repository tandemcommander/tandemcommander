// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later
//
// cfglock473_tests.inc - feature 473 (the user namespace and the bounded configuration lock):
// saltests of src/common/salcfglock.h (contract specs/473-user-namespace-mutexes/contracts/
// user-namespace.md). Included by saltests.cpp.

#include "salcfglock.h"

static void TestCfgLock473()
{
    // names: "<prefix>\<base>", never cut, ASCII bases only
    WCHAR name[64];
    CHECK(SalUserNsObjectNameW(name, 64, SAL_USERNS_ALIAS, "TandemCommanderLoadSaveRegistry"));
    CHECK(wcscmp(name, L"TandemCommander\\TandemCommanderLoadSaveRegistry") == 0);
    CHECK(SalUserNsObjectNameW(name, 64, L"Local", "TandemCommanderLegacyCfgSession"));
    CHECK(wcscmp(name, L"Local\\TandemCommanderLegacyCfgSession") == 0);
    // exactly fits: "A\B" needs 4 characters with the terminator
    CHECK(SalUserNsObjectNameW(name, 4, L"A", "B") && wcscmp(name, L"A\\B") == 0);
    CHECK(!SalUserNsObjectNameW(name, 3, L"A", "B") && name[0] == 0);
    CHECK(!SalUserNsObjectNameW(name, 1, L"A", "B") && name[0] == 0);
    CHECK(!SalUserNsObjectNameW(name, 64, L"A", "B\xC3\xA9") && name[0] == 0); // non-ASCII refused
    CHECK(!SalUserNsObjectNameW(name, 64, NULL, "B") && name[0] == 0);
    CHECK(!SalUserNsObjectNameW(name, 64, L"A", NULL) && name[0] == 0);
    CHECK(!SalUserNsObjectNameW(NULL, 64, L"A", "B"));
    // the portable copy's scoped base keeps its suffix
    CHECK(SalUserNsObjectNameW(name, 64, SAL_USERNS_ALIAS, "TandemCommanderLoadSaveRegistry_p1A2B"));
    CHECK(wcscmp(name, L"TandemCommander\\TandemCommanderLoadSaveRegistry_p1A2B") == 0);

    // wait lengths
    CHECK(SalCfgLockWaitMs(FALSE) == 20000);
    CHECK(SalCfgLockWaitMs(TRUE) == 1000);

    // after a wait
    CHECK(SalCfgLockAfterWait(sclwAcquired, FALSE, TRUE) == sclnEnterOwned);
    CHECK(SalCfgLockAfterWait(sclwAcquired, TRUE, FALSE) == sclnEnterOwned);
    CHECK(SalCfgLockAfterWait(sclwTimeout, FALSE, TRUE) == sclnAsk);
    CHECK(SalCfgLockAfterWait(sclwTimeout, FALSE, FALSE) == sclnWaitAgain);  // unattended close: no box
    CHECK(SalCfgLockAfterWait(sclwTimeout, TRUE, TRUE) == sclnEnterUnowned); // degraded: silent
    CHECK(SalCfgLockAfterWait(sclwTimeout, TRUE, FALSE) == sclnEnterUnowned);
    CHECK(SalCfgLockAfterWait(sclwFailed, FALSE, TRUE) == sclnEnterUnowned);
    // after the box
    CHECK(SalCfgLockAfterAnswer(TRUE) == sclnWaitAgain);
    CHECK(SalCfgLockAfterAnswer(FALSE) == sclnEnterUnowned);
    // degraded state
    CHECK(SalCfgLockDegradedAfter(sclnEnterUnowned, TRUE, FALSE) == TRUE);   // Cancel starts it
    CHECK(SalCfgLockDegradedAfter(sclnEnterOwned, FALSE, TRUE) == FALSE);    // obtaining ends it
    CHECK(SalCfgLockDegradedAfter(sclnEnterUnowned, FALSE, TRUE) == TRUE);   // a silent skip keeps it
    CHECK(SalCfgLockDegradedAfter(sclnEnterUnowned, FALSE, FALSE) == FALSE); // a failed wait does not start it
    CHECK(SalCfgLockDegradedAfter(sclnWaitAgain, TRUE, FALSE) == FALSE);     // Retry does not start it

    // per-thread bookkeeping: outermost waits, nested does not, release at the outermost leave
    CSalCfgLockThread t = {0, FALSE, FALSE};
    BOOL release = TRUE;
    CHECK(SalCfgLockMustWait(&t));
    SalCfgLockEntered(&t, TRUE);
    CHECK(!SalCfgLockMustWait(&t));
    SalCfgLockEntered(&t, FALSE); // nested
    CHECK(t.Depth == 2 && t.Owned);
    CHECK(SalCfgLockLeave(&t, &release) && !release && t.Depth == 1);
    CHECK(SalCfgLockLeave(&t, &release) && release && t.Depth == 0 && !t.Owned);
    // unbalanced leave: refused, nothing changes
    CHECK(!SalCfgLockLeave(&t, &release) && !release && t.Depth == 0);
    // entered without the mutex: never released
    SalCfgLockEntered(&t, FALSE);
    CHECK(SalCfgLockLeave(&t, &release) && !release && t.Depth == 0);
    // an entry while the thread asks (a message inside the box): no wait; its leave releases nothing
    t.Asking = TRUE;
    CHECK(!SalCfgLockMustWait(&t));
    SalCfgLockEntered(&t, FALSE);
    CHECK(SalCfgLockLeave(&t, &release) && !release);
    // ... and one left open across the box: the outer entry obtains the mutex later, release at 0
    SalCfgLockEntered(&t, FALSE);
    t.Asking = FALSE;
    SalCfgLockEntered(&t, TRUE);
    CHECK(t.Depth == 2 && t.Owned);
    CHECK(SalCfgLockLeave(&t, &release) && !release);
    CHECK(SalCfgLockLeave(&t, &release) && release && !t.Owned);

    // review 2: a "Save In Progress" mark is damage only when this thread holds the lock
    CSalCfgLockThread s = {0, FALSE, FALSE};
    CHECK(!SalCfgLockSkippedByThread(&s, TRUE)); // no open section
    SalCfgLockEntered(&s, TRUE);
    CHECK(!SalCfgLockSkippedByThread(&s, TRUE)); // owned
    CHECK(SalCfgLockLeave(&s, &release) && release);
    SalCfgLockEntered(&s, FALSE);
    CHECK(SalCfgLockSkippedByThread(&s, TRUE));   // entered without the lock (Cancel)
    CHECK(!SalCfgLockSkippedByThread(&s, FALSE)); // no inter-process lock at all: the old rule
    CHECK(SalCfgLockLeave(&s, &release) && !release);
    CHECK(SalCfgLockSaveMarkMeansDamaged(FALSE));
    CHECK(!SalCfgLockSaveMarkMeansDamaged(TRUE));

    // review 3: a read without the lock makes the session read-only; a read with it does not
    CHECK(SalCfgReadMakesSessionReadOnly(TRUE));
    CHECK(!SalCfgReadMakesSessionReadOnly(FALSE));
    CHECK(SalCfgSessionMaySave(FALSE));
    CHECK(!SalCfgSessionMaySave(TRUE));
    BOOL readOnly = FALSE; // the process's flag: set by the first read without the lock, never cleared
    SalCfgLockEntered(&s, FALSE);
    if (SalCfgReadMakesSessionReadOnly(SalCfgLockSkippedByThread(&s, TRUE)))
        readOnly = TRUE;
    CHECK(SalCfgLockLeave(&s, &release) && !release);
    SalCfgLockEntered(&s, TRUE); // a later read with the lock does not clear it
    if (SalCfgReadMakesSessionReadOnly(SalCfgLockSkippedByThread(&s, TRUE)))
        readOnly = TRUE;
    CHECK(SalCfgLockLeave(&s, &release) && release);
    CHECK(!SalCfgSessionMaySave(readOnly));
    CSalCfgLockThread n = {0, FALSE, FALSE}; // no inter-process lock (a start without the namespace's lock): never read-only
    SalCfgLockEntered(&n, FALSE);
    CHECK(!SalCfgReadMakesSessionReadOnly(SalCfgLockSkippedByThread(&n, FALSE)));
    CHECK(SalCfgLockLeave(&n, &release) && !release);
}

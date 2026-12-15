// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later
//
// ipcobj495_tests.inc - feature 495 (session IPC objects of one class: the process list and the
// copy-hook memory): saltests of src/common/salipcobj.h (contract specs/495-session-ipc-trust/
// contracts/session-ipc.md). Included by saltests.cpp.

#include "salipcobj.h"

static void TestIpcObj495()
{
    // names: "<base>_<sid>_<rid hex>", never cut, printable ASCII without a backslash
    WCHAR name[SAL_IPC_NAME_MAX];
    CHECK(SalIpcScopedNameW(name, SAL_IPC_NAME_MAX, "TandemCommander01ProcessList", "S-1-5-21-1-2-3-1001", 0x2000));
    CHECK(wcscmp(name, L"TandemCommander01ProcessList_S-1-5-21-1-2-3-1001_2000") == 0);
    CHECK(SalIpcScopedNameW(name, SAL_IPC_NAME_MAX, "TCExten_SharedMem1", "S-1-5-21-9", 0x3000));
    CHECK(wcscmp(name, L"TCExten_SharedMem1_S-1-5-21-9_3000") == 0);
    CHECK(SalIpcScopedNameW(name, SAL_IPC_NAME_MAX, "B", "S-1", 0) && wcscmp(name, L"B_S-1_0") == 0);
    CHECK(SalIpcScopedNameW(name, SAL_IPC_NAME_MAX, "B", "S-1", 0x2100) && wcscmp(name, L"B_S-1_2100") == 0);
    CHECK(SalIpcScopedNameW(name, SAL_IPC_NAME_MAX, "B", "S-1", 0xFFFFFFFF) && wcscmp(name, L"B_S-1_FFFFFFFF") == 0);
    // the portable copy's scoped base keeps its suffix
    CHECK(SalIpcScopedNameW(name, SAL_IPC_NAME_MAX, "TCExten_SharedMem1_P1A2B", "S-1-5-18", 0x4000));
    CHECK(wcscmp(name, L"TCExten_SharedMem1_P1A2B_S-1-5-18_4000") == 0);
    // exactly fits: "B_S-1_1" needs 8 characters with the terminator
    CHECK(SalIpcScopedNameW(name, 8, "B", "S-1", 1) && wcscmp(name, L"B_S-1_1") == 0);
    CHECK(!SalIpcScopedNameW(name, 7, "B", "S-1", 1) && name[0] == 0);
    CHECK(!SalIpcScopedNameW(name, 1, "B", "S-1", 1) && name[0] == 0);
    // refused parts
    CHECK(!SalIpcScopedNameW(name, SAL_IPC_NAME_MAX, "", "S-1", 1) && name[0] == 0);
    CHECK(!SalIpcScopedNameW(name, SAL_IPC_NAME_MAX, "B", "", 1) && name[0] == 0);
    CHECK(!SalIpcScopedNameW(name, SAL_IPC_NAME_MAX, NULL, "S-1", 1) && name[0] == 0);
    CHECK(!SalIpcScopedNameW(name, SAL_IPC_NAME_MAX, "B", NULL, 1) && name[0] == 0);
    CHECK(!SalIpcScopedNameW(name, SAL_IPC_NAME_MAX, "Global\\B", "S-1", 1) && name[0] == 0); // namespace escape
    CHECK(!SalIpcScopedNameW(name, SAL_IPC_NAME_MAX, "B", "S-1\\x", 1) && name[0] == 0);
    CHECK(!SalIpcScopedNameW(name, SAL_IPC_NAME_MAX, "B C", "S-1", 1) && name[0] == 0);
    CHECK(!SalIpcScopedNameW(name, SAL_IPC_NAME_MAX, "B\xC3\xA9", "S-1", 1) && name[0] == 0); // non-ASCII
    CHECK(!SalIpcScopedNameW(name, SAL_IPC_NAME_MAX, "B", "S", 1) && name[0] == 0);           // not a SID text
    CHECK(!SalIpcScopedNameW(name, SAL_IPC_NAME_MAX, "B", "S-", 1) && name[0] == 0);
    CHECK(!SalIpcScopedNameW(name, SAL_IPC_NAME_MAX, "B", "S-1-x", 1) && name[0] == 0);
    CHECK(!SalIpcScopedNameW(NULL, SAL_IPC_NAME_MAX, "B", "S-1", 1));

    // the descriptor: user + SYSTEM, label at the level, no write / read / execute up
    WCHAR sddl[SAL_IPC_SDDL_MAX];
    CHECK(SalIpcSddlW(sddl, SAL_IPC_SDDL_MAX, "S-1-5-21-1-2-3-1001", 0x2000));
    CHECK(wcscmp(sddl, L"D:P(A;;GA;;;S-1-5-21-1-2-3-1001)(A;;GA;;;SY)S:(ML;;NWNRNX;;;S-1-16-8192)") == 0);
    CHECK(SalIpcSddlW(sddl, SAL_IPC_SDDL_MAX, "S-1-5-21-1", 0x3000));
    CHECK(wcscmp(sddl, L"D:P(A;;GA;;;S-1-5-21-1)(A;;GA;;;SY)S:(ML;;NWNRNX;;;S-1-16-12288)") == 0);
    CHECK(SalIpcSddlW(sddl, SAL_IPC_SDDL_MAX, "S-1", 0) && wcscmp(sddl, L"D:P(A;;GA;;;S-1)(A;;GA;;;SY)S:(ML;;NWNRNX;;;S-1-16-0)") == 0);
    CHECK(!SalIpcSddlW(sddl, SAL_IPC_SDDL_MAX, "S-1)(A;;GA;;;WD", 0x2000) && sddl[0] == 0); // cannot add an ACE
    CHECK(!SalIpcSddlW(sddl, SAL_IPC_SDDL_MAX, "", 0x2000) && sddl[0] == 0);
    CHECK(!SalIpcSddlW(sddl, SAL_IPC_SDDL_MAX, NULL, 0x2000) && sddl[0] == 0);
    CHECK(!SalIpcSddlW(sddl, 20, "S-1-5-21-1", 0x2000) && sddl[0] == 0); // never cut

    // the count bound
    CHECK(SalIpcClampCount(0, 500) == 0);
    CHECK(SalIpcClampCount(1, 500) == 1);
    CHECK(SalIpcClampCount(499, 500) == 499);
    CHECK(SalIpcClampCount(500, 500) == 500);
    CHECK(SalIpcClampCount(501, 500) == 500);
    CHECK(SalIpcClampCount(600, 500) == 500);
    CHECK(SalIpcClampCount(0x80000000, 500) == 500);
    CHECK(SalIpcClampCount(0xFFFFFFFF, 500) == 500);
    // the clamped count as the loops use it (an int): never negative, never above the capacity
    CHECK((int)SalIpcClampCount(0xFFFFFFFF, 500) == 500);

    // the view
    CHECK(SalIpcViewHolds(32768, 29876));
    CHECK(SalIpcViewHolds(29876, 29876));
    CHECK(!SalIpcViewHolds(29875, 29876));
    CHECK(!SalIpcViewHolds(4096, 29876));
    CHECK(!SalIpcViewHolds(0, 29876));
    CHECK(!SalIpcViewHolds(4096, 0));

    // trust of an object found existing: owner x label
    CHECK(SalIpcObjectTrusted(TRUE, FALSE, TRUE, 0x2000, 0x2000));   // own class
    CHECK(SalIpcObjectTrusted(FALSE, TRUE, TRUE, 0x3000, 0x3000));   // elevated: owned by Administrators
    CHECK(SalIpcObjectTrusted(TRUE, TRUE, TRUE, 0x4000, 0x3000));    // a label above ours
    CHECK(SalIpcObjectTrusted(TRUE, FALSE, FALSE, 0, 0x2000));       // no label = Medium, a Medium copy
    CHECK(!SalIpcObjectTrusted(TRUE, FALSE, FALSE, 0, 0x3000));      // no label against an elevated copy
    CHECK(!SalIpcObjectTrusted(TRUE, FALSE, TRUE, 0x2000, 0x3000));  // a Medium squatter of an elevated copy
    CHECK(!SalIpcObjectTrusted(TRUE, FALSE, TRUE, 0x1000, 0x2000));  // a Low label against a Medium copy
    CHECK(!SalIpcObjectTrusted(TRUE, FALSE, TRUE, 0x0000, 0x1000));  // untrusted level
    CHECK(!SalIpcObjectTrusted(FALSE, FALSE, TRUE, 0x4000, 0x2000)); // another account, whatever its label
    CHECK(!SalIpcObjectTrusted(FALSE, FALSE, FALSE, 0, 0x2000));

    // text fields end inside their field
    char field[8];
    memset(field, 'A', sizeof(field));
    SalIpcForceNul(field, sizeof(field));
    CHECK(field[7] == 0 && strlen(field) == 7);
    char shortText[8] = "ab";
    SalIpcForceNul(shortText, sizeof(shortText));
    CHECK(strcmp(shortText, "ab") == 0);
    SalIpcForceNul(NULL, 8); // no crash
    SalIpcForceNul(field, 0);
}

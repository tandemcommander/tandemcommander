// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later
//
// sshhostkey487_tests.inc - feature 487 (SFTP: the host key the user approved is the only key a
// later round of the same connect accepts): saltests of src/common/salsshhostkey.h (contract
// specs/487-sftp-hostkey-approval/contracts/hostkey-approval.md). Included by saltests.cpp.

#include "salsshhostkey.h"

// negative control: the rule before 487 - a plain "the user accepted a key" flag covered any key
static BOOL SshHostKeyCoversBefore487(const char* approvedHost, int approvedPort, const char* approvedKeyB64,
                                      const char* host, int port, const char* keyB64)
{
    (void)approvedPort, (void)host, (void)port, (void)keyB64;
    return approvedHost != NULL && approvedKeyB64 != NULL; // "TrustHostKeyOnce == TRUE"
}

typedef BOOL (*SshHostKeyCoversFn487)(const char*, int, const char*, const char*, int, const char*);

// the cases where an approval must NOT cover the presented key; returns how many the rule got right
static int SshHostKeyRefusals487(SshHostKeyCoversFn487 covers)
{
    const char* a = "AAAAE2VjZHNhLXNoYTItbmlzdHAyNTYAAAAIbmlzdHAyNTYAAABBBKeyA";
    const char* b = "AAAAE2VjZHNhLXNoYTItbmlzdHAyNTYAAAAIbmlzdHAyNTYAAABBBKeyB";
    int right = 0;
    right += !covers("srv.example", 22, a, "srv.example", 22, b);                                   // another key (the MITM)
    right += !covers("srv.example", 22, a, "srv.example", 2222, a);                                 // another port
    right += !covers("srv.example", 22, a, "other.example", 22, a);                                 // another host
    right += !covers("srv.example", 22, a, "SRV.example", 22, a);                                   // another spelling
    right += !covers("srv.example", 22, "AAAAE2Vj", "srv.example", 22, a);                          // the approval is a prefix
    right += !covers("srv.example", 22, a, "srv.example", 22, "AAAAE2Vj");                          // the key is a prefix
    right += !covers("srv.example", 22, a, "srv.example", 22, "AAAAE2VjZHNhLXNoYTItbmlzdHAyNTYAAAAIbmlzdHAyNTYAAABBBKeyAx"); // longer
    right += !covers("srv.example", 22, "", "srv.example", 22, "");                                 // an empty approval
    right += !covers("", 22, a, "", 22, a);                                                         // an empty host
    right += !covers("srv.example", 22, a, "srv.example", 22, NULL);                                // no key
    return right;
}

static void TestSshHostKey487()
{
    const char* a = "AAAAE2VjZHNhLXNoYTItbmlzdHAyNTYAAAAIbmlzdHAyNTYAAABBBKeyA";

    // the approved key itself, at the same host and port, is covered
    CHECK(SalSshHostKeyApprovalCovers("srv.example", 22, a, "srv.example", 22, a));
    CHECK(SalSshHostKeyApprovalCovers("10.0.0.5", 2222, a, "10.0.0.5", 2222, a));
    // a copy in another buffer (compared by content, not by pointer)
    char copy[128];
    strcpy_s(copy, a);
    CHECK(SalSshHostKeyApprovalCovers("srv.example", 22, a, "srv.example", 22, copy));

    // no approval
    CHECK(!SalSshHostKeyApprovalCovers(NULL, 22, NULL, "srv.example", 22, a));
    CHECK(!SalSshHostKeyApprovalCovers(NULL, 22, a, "srv.example", 22, a));
    CHECK(!SalSshHostKeyApprovalCovers("srv.example", 22, NULL, "srv.example", 22, a));
    CHECK(!SalSshHostKeyApprovalCovers("srv.example", 22, a, NULL, 22, a));

    // every refusal case
    CHECK(SshHostKeyRefusals487(SalSshHostKeyApprovalCovers) == 10);
    // negative control: the flag rule before 487 covered the man-in-the-middle's key and the rest
    CHECK(SshHostKeyRefusals487(SshHostKeyCoversBefore487) < 10);
    CHECK(SshHostKeyCoversBefore487("srv.example", 22, a, "srv.example", 22, "AAAAkeyB"));

    // the warning variant of the question
    CHECK(!SalSshHostKeyAskAsChanged(FALSE, FALSE)); // unknown host, nothing approved: "unknown server"
    CHECK(SalSshHostKeyAskAsChanged(TRUE, FALSE));   // the store holds another key
    CHECK(SalSshHostKeyAskAsChanged(FALSE, TRUE));   // the user approved another key seconds ago
    CHECK(SalSshHostKeyAskAsChanged(TRUE, TRUE));
}

// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

//*****************************************************************************
//
// salsshhostkey.h
//
// Feature 487: the SSH host key the user approved during one SFTP connect.
// Header-only, no globals (the SFTP plug-in compiles no .cpp of src/common);
// saltests checks it (sshhostkey487_tests.inc).
//
// The SFTP plug-in's connect is a series of rounds, each a new TCP + SSH
// connection (the host-key question, passphrase retries, the password
// fallback). After the user answered the host-key question with "Trust" or
// "Once", a plain flag made every later round accept ANY key the trust store
// did not hold: a man-in-the-middle could relay the first round to the real
// server and present its own key in the next one, which then received the
// password. Now the approval is the exact key the user was shown.
//
//*****************************************************************************

#include <windows.h>
#include <string.h>

// Does the user's approval during this connect cover the key a later round presents?
// TRUE only when the approval exists (its host and key are non-empty), the ports are
// equal, the hosts are equal byte for byte (the connect's own Params.Host, never another
// spelling) and the base64 key blobs are equal byte for byte. A fingerprint is never
// the identity: it is derived from the blob.
inline BOOL SalSshHostKeyApprovalCovers(const char* approvedHost, int approvedPort,
                                        const char* approvedKeyB64, const char* host, int port,
                                        const char* keyB64)
{
    if (approvedHost == NULL || approvedKeyB64 == NULL || host == NULL || keyB64 == NULL)
        return FALSE;
    if (approvedHost[0] == 0 || approvedKeyB64[0] == 0)
        return FALSE;
    if (approvedPort != port)
        return FALSE;
    if (strcmp(approvedHost, host) != 0)
        return FALSE;
    return strcmp(approvedKeyB64, keyB64) == 0;
}

// Is a key that neither the trust store nor the approval covers asked about with the
// warning ("host key has changed") variant of the dialog? Yes when the store holds
// another key for the host, and also when the user approved another key during this
// same connect - the server's key changed within seconds.
inline BOOL SalSshHostKeyAskAsChanged(BOOL storeHoldsOtherKey, BOOL approvalExists)
{
    return storeHoldsOtherKey || approvalExists;
}

// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

// ****************************************************************************
// The SSH algorithms the plug-in offers, for the plug-in and for its test client
// (test\hostile_packets.c), which must not offer anything else. Plain C (feature 564).
// ****************************************************************************

#include <libssh2.h>

// CF-4: pin modern algorithms so deprecated ones (arcfour/RC4, 3des-cbc,
// diffie-hellman-group1-sha1, hmac-md5, hmac-sha1, ssh-rsa/SHA-1, ssh-dss) are
// never negotiated - even against a server that only offers them. Each list
// keeps the interoperability floor (curve25519/ecdh + DH group14/16/18,
// chacha20/AES-GCM/AES-CTR, HMAC-SHA2, ecdsa/rsa-sha2/ed25519).
// Returns 0 when a list was not taken (out of memory): the session would offer what
// the library has by default, so it must not be used (feature 572).
static int SftpOfferAlgorithms(LIBSSH2_SESSION* ssh)
{
    int rc = 0;
    rc |= libssh2_session_method_pref(ssh, LIBSSH2_METHOD_KEX,
                                      "curve25519-sha256,curve25519-sha256@libssh.org,"
                                      "ecdh-sha2-nistp256,ecdh-sha2-nistp384,ecdh-sha2-nistp521,"
                                      "diffie-hellman-group-exchange-sha256,"
                                      "diffie-hellman-group16-sha512,diffie-hellman-group18-sha512,"
                                      "diffie-hellman-group14-sha256");
    const char* ciphers = "chacha20-poly1305@openssh.com,aes256-gcm@openssh.com,aes128-gcm@openssh.com,"
                          "aes256-ctr,aes192-ctr,aes128-ctr";
    rc |= libssh2_session_method_pref(ssh, LIBSSH2_METHOD_CRYPT_CS, ciphers);
    rc |= libssh2_session_method_pref(ssh, LIBSSH2_METHOD_CRYPT_SC, ciphers);
    // feature 564 (GitHub issue #46): encrypt-then-MAC comes last, so a server that has one of the
    // first two agrees on the same as before. chacha20-poly1305 and AES-GCM need a common MAC as
    // well: libssh2 wants one although these ciphers do not use it.
    const char* macs = "hmac-sha2-256,hmac-sha2-512,"
                       "hmac-sha2-256-etm@openssh.com,hmac-sha2-512-etm@openssh.com";
    rc |= libssh2_session_method_pref(ssh, LIBSSH2_METHOD_MAC_CS, macs);
    rc |= libssh2_session_method_pref(ssh, LIBSSH2_METHOD_MAC_SC, macs);
    // feature 572: ssh-ed25519 comes last although it is the best one. Versions up to 0.8.0 had no Ed25519 and
    // stored the ECDSA or RSA key of a server: a server that has such a key as well must go on showing it, else
    // every one of them would be reported as changed.
    rc |= libssh2_session_method_pref(ssh, LIBSSH2_METHOD_HOSTKEY,
                                      "ecdsa-sha2-nistp256,ecdsa-sha2-nistp384,ecdsa-sha2-nistp521,"
                                      "rsa-sha2-256,rsa-sha2-512,ssh-ed25519");
    return rc == 0;
}

// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

// ****************************************************************************
// The SSH algorithms the plug-in offers, the best of each kind first (sshlink.cpp).
//
// CF-4: the lists are fixed here, so old ones (arcfour, 3des-cbc, diffie-hellman-group1-sha1,
// hmac-md5, hmac-sha1, ssh-rsa with SHA-1, ssh-dss) are never agreed on, not even with a server
// that has nothing else.
// ****************************************************************************

// feature 573: ML-KEM first. It is a post-quantum method joined with X25519: who records a connection today cannot
// open it with a quantum computer later. The host key and the login are as before. The other post-quantum methods of
// the library (sntrup761x25519-sha512, ML-KEM with NIST curves) are not offered.
#define SFTP_KEX_METHODS "mlkem768x25519-sha256,"                                 \
                         "curve25519-sha256,curve25519-sha256@libssh.org,"        \
                         "ecdh-sha2-nistp256,ecdh-sha2-nistp384,ecdh-sha2-nistp521," \
                         "diffie-hellman-group-exchange-sha256,"                  \
                         "diffie-hellman-group16-sha512,diffie-hellman-group18-sha512," \
                         "diffie-hellman-group14-sha256"

#define SFTP_CIPHERS "chacha20-poly1305@openssh.com,aes256-gcm@openssh.com,aes128-gcm@openssh.com," \
                     "aes256-ctr,aes192-ctr,aes128-ctr"

// feature 564 (GitHub issue #46): encrypt-then-MAC comes last, so a server that has one of the first two agrees on
// the same as before.
#define SFTP_MACS "hmac-sha2-256,hmac-sha2-512," \
                  "hmac-sha2-256-etm@openssh.com,hmac-sha2-512-etm@openssh.com"

// feature 572: ssh-ed25519 comes last although it is the best one. Versions up to 0.8.0 had no Ed25519 and stored the
// ECDSA or RSA key of a server: a server that has such a key as well must go on showing it, else every one of them
// would be reported as changed.
#define SFTP_HOST_KEYS "ecdsa-sha2-nistp256,ecdsa-sha2-nistp384,ecdsa-sha2-nistp521," \
                       "rsa-sha2-256,rsa-sha2-512,ssh-ed25519"

// the signatures of a login key
#define SFTP_LOGIN_KEYS "ssh-ed25519,ecdsa-sha2-nistp256,ecdsa-sha2-nistp384,ecdsa-sha2-nistp521," \
                        "rsa-sha2-512,rsa-sha2-256"

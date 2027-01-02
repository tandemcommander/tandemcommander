// SPDX-FileCopyrightText: 2027 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

/* Tandem Commander, feature 573: libssh's config.h, written by hand for MSVC x64 instead of the one its CMake makes (the template is
   config.h.cmake of the release). What is not named here is off; the switches that are off on purpose are listed below.
   A new release: compare its config.h.cmake with this file (readme.txt). */
#pragma once

#define PACKAGE "libssh"
#define VERSION "0.12.2"

/* no file of this computer is read: no file can have a name with '*' */
#define SYSCONFDIR "*none"
#define GLOBAL_CONF_DIR "*none"
#define GLOBAL_BIND_CONFIG "*none"
#define GLOBAL_CLIENT_CONFIG "*none"

/* the compiler and its library */
#define HAVE_IO_H 1
#define HAVE_STDINT_H 1
#define HAVE_SYS_UTIME_H 1
#define HAVE_SNPRINTF 1
#define HAVE__SNPRINTF_S 1
#define HAVE_VSNPRINTF 1
#define HAVE__VSNPRINTF_S 1
#define HAVE_ISBLANK 1
#define HAVE_STRNCPY 1
#define HAVE_STRTOULL 1
#define HAVE__STRTOUI64 1
#define HAVE_COMPILER__FUNC__ 1
#define HAVE_COMPILER__FUNCTION__ 1
#define HAVE_MSC_THREAD_LOCAL_STORAGE 1

/* Windows */
#define HAVE_GETADDRINFO 1
#define HAVE_SELECT 1
#define HAVE_NTOHLL 1
#define HAVE_HTONLL 1
#define HAVE_SECURE_ZERO_MEMORY 1

/* src/common/dep/openssl; its ChaCha20 and Poly1305 are switched off, libssh has its own (HAVE_OPENSSL_EVP_CHACHA20 stays undefined) */
#define HAVE_LIBCRYPTO 1
#define HAVE_OPENSSL_AES_H 1
#define HAVE_OPENSSL_DES_H 1
#define HAVE_OPENSSL_EC_H 1
#define HAVE_OPENSSL_ECDH_H 1
#define HAVE_OPENSSL_ECDSA_H 1
#define HAVE_OPENSSL_ECC 1
#define HAVE_ECC 1
#define HAVE_OPENSSL_EVP_KDF_CTX 1
#define HAVE_OPENSSL_RAND_PRIV_BYTES 1
#define HAVE_OPENSSL_MLKEM 1
#define HAVE_MLKEM1024 1

#define WITH_GEX 1
#define WITHOUT_USER_FILES 1 /* ours (patches\05-no-files.patch): known_hosts and the keys in the user's folder are not looked at */
#define MAX_BUF_SIZE 65536   /* ours: what one read from the server takes. With the 4096 of priv.h a fast line loses 15 % of its speed (feature 575) */

/* Off on purpose:
   WITH_SERVER            the plug-in is a client; the code of a server is not in the program
   WITH_EXEC              nothing a configuration or a server says can start a program
   WITH_ZLIB              compression before the login was the way into several libraries; no compression was offered before either
   WITH_GSSAPI, WITH_FIDO2, WITH_PKCS11_URI, WITH_PKCS11_PROVIDER    need other libraries or modules loaded at run time
   WITH_INSECURE_NONE, WITH_BLOWFISH_CIPHER    no or weak encryption
   WITH_PCAP, DEBUG_CRYPTO, DEBUG_PACKET, DEBUG_CALLTRACE    would write the traffic or keys to a file or the console */

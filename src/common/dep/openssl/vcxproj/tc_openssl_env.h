// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

/* Tandem Commander, feature 572: the OpenSSL linked into the SFTP plug-in reads nothing from the environment (OPENSSL_CONF,
   OPENSSL_ia32cap, RANDFILE, OPENSSL_TRACE, ...). The project puts this header in front of every source that would
   (the list is made by tools\openssl\import_openssl.py), so a call finds no variable. */
#pragma once

#include <stdlib.h>
#include <windows.h>

#undef getenv
#define getenv(name) ((char*)((void)(name), NULL))
#undef GetEnvironmentVariableW
#define GetEnvironmentVariableW(name, buffer, size) ((void)(name), (void)(buffer), (void)(size), (DWORD)0)
#undef GetEnvironmentVariableA
#define GetEnvironmentVariableA(name, buffer, size) ((void)(name), (void)(buffer), (void)(size), (DWORD)0)

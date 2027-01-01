// SPDX-FileCopyrightText: 2027 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

/* Tandem Commander, feature 573: in front of every source of the libssh that is linked into the SFTP plug-in (libssh.vcxproj).
   - The environment is not read (HOME, SSH_AUTH_SOCK, SSH_ASKPASS, LIBSSH_...): a call finds no variable.
   - Its memory comes from tc_libssh_memory.c, which clears a block before it is freed: passwords, keys and decrypted packets do not stay
     in the heap of the program. The test programs put functions of their own there (a guarded heap, memory that is refused). */
#pragma once

#include <winsock2.h> /* before windows.h */
#include <ws2tcpip.h>
#include <windows.h>
#undef small /* rpcndr.h: char; external\sntrup761.c has a type of this name */
#include <stdlib.h>
#include <string.h>

void* tc_libssh_malloc(size_t size);
void* tc_libssh_calloc(size_t count, size_t size);
void* tc_libssh_realloc(void* block, size_t size);
void tc_libssh_free(void* block);
char* tc_libssh_strdup(const char* text);

#undef getenv
#define getenv(name) ((char*)((void)(name), NULL))
#undef malloc
#define malloc(size) tc_libssh_malloc(size)
#undef calloc
#define calloc(count, size) tc_libssh_calloc((count), (size))
#undef realloc
#define realloc(block, size) tc_libssh_realloc((block), (size))
#undef free
#define free(block) tc_libssh_free(block)
#undef strdup
#define strdup(text) tc_libssh_strdup(text)

// SPDX-FileCopyrightText: 2027 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

/* The memory of libssh, see tc_libssh_env.h. Nothing else may be in this file: a test program that defines these functions itself must
   not get this object from the library. */

#include <windows.h>
#include <malloc.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

void* tc_libssh_malloc(size_t size)
{
    return malloc(size);
}

void* tc_libssh_calloc(size_t count, size_t size)
{
    return calloc(count, size);
}

void tc_libssh_free(void* block)
{
    if (block != NULL)
    {
        SecureZeroMemory(block, _msize(block));
        free(block);
    }
}

void* tc_libssh_realloc(void* block, size_t size)
{
    size_t old = block != NULL ? _msize(block) : 0;
    void* moved;

    if (block != NULL && size != 0 && size <= old)
        return block; /* the library only lets its buffers grow */
    moved = malloc(size);
    if (moved != NULL && block != NULL)
    {
        memcpy(moved, block, old < size ? old : size);
        tc_libssh_free(block);
    }
    return moved;
}

char* tc_libssh_strdup(const char* text)
{
    size_t size = strlen(text) + 1;
    char* copy = malloc(size);

    if (copy != NULL)
        memcpy(copy, text, size);
    return copy;
}

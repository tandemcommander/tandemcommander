/* SPDX-License-Identifier: GPL-2.0-or-later
 *
 * Regression client for CVE-2026-66032 (GHSA-83r8-6c29-8gwr): libssh2's
 * sftp_open() freed a STATUS (FX_OK) reply, then waited for a HANDLE; when
 * that wait failed with anything but EAGAIN / BUFFER_TOO_SMALL the stale
 * pointer was freed a second time (reproduced by the server's okbad row: an
 * invalid SFTP header right behind the FX_OK). Compiled together with the vendored libssh2 sources
 * (run_hostile_open.cmd) and driven by hostile_open_server.py, which answers
 * OPEN / OPENDIR the way the scenario asks.
 *
 * The session uses a tracking allocator: every block libssh2 frees must be a
 * live block it allocated. A free of anything else (a double free) is
 * reported and NOT passed to the CRT, so the defect shows as a clean FAIL line
 * instead of a heap assertion. Dev-only; not shipped.
 *
 * Usage: hostile_open <port> <opendir|open> <expect: fail|ok>
 * Exit:  0 = the call behaved as expected and the heap stayed sound
 *        1 = a double free, a foreign free, or the wrong result
 *        2 = setup failed (connect, handshake, login, SFTP init)
 */

#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <crtdbg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <libssh2.h>
#include <openssl/crypto.h>
#include <libssh2_sftp.h>

#define MAX_LIVE 65536
static void* g_live[MAX_LIVE];
static int g_liveCount;
static int g_badFrees;

static int live_index(void* p)
{
    for (int i = 0; i < g_liveCount; i++)
        if (g_live[i] == p)
            return i;
    return -1;
}

static void live_add(void* p)
{
    if (p == NULL)
        return;
    if (g_liveCount >= MAX_LIVE)
    {
        printf("[FAIL] tracker full\n");
        exit(2);
    }
    g_live[g_liveCount++] = p;
}

/* TRUE when p was live (and is now forgotten) */
static int live_remove(void* p)
{
    int i = live_index(p);
    if (i < 0)
        return 0;
    g_live[i] = g_live[--g_liveCount];
    return 1;
}

static void* track_alloc(size_t count, void** abstract)
{
    (void)abstract;
    void* p = malloc(count ? count : 1);
    live_add(p);
    return p;
}

static void track_free(void* ptr, void** abstract)
{
    (void)abstract;
    if (ptr == NULL)
        return; /* free(NULL) is legal */
    if (!live_remove(ptr))
    {
        g_badFrees++;
        printf("[FAIL] double-free: libssh2 freed %p, which is not a live block of this session\n", ptr);
        return; /* never hand it to the CRT: that is the heap corruption */
    }
    free(ptr);
}

static void* track_realloc(void* ptr, size_t count, void** abstract)
{
    (void)abstract;
    if (ptr != NULL && live_index(ptr) < 0)
    {
        g_badFrees++;
        printf("[FAIL] realloc of %p, which is not a live block of this session\n", ptr);
        return NULL;
    }
    void* p = realloc(ptr, count ? count : 1);
    if (p != NULL)
    {
        if (ptr != NULL)
            live_remove(ptr);
        live_add(p);
    }
    return p;
}

static const char* last_error(LIBSSH2_SESSION* ses, int* code)
{
    char* m = NULL;
    int l = 0;
    *code = libssh2_session_last_error(ses, &m, &l, 0);
    return m ? m : "?";
}

int main(int argc, char** argv)
{
    setvbuf(stdout, NULL, _IONBF, 0);
    if (argc < 4)
    {
        printf("usage: %s port opendir|open fail|ok\n", argv[0]);
        return 2;
    }
    const char* port = argv[1];
    const char* op = argv[2];
    int expectOk = strcmp(argv[3], "ok") == 0;

    WSADATA wsa;
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0)
        return 2;
    if (libssh2_init(0) != 0)
        return 2;

    struct addrinfo hints, *ai = NULL;
    memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    if (getaddrinfo("127.0.0.1", port, &hints, &ai) != 0 || !ai)
        return 2;
    SOCKET s = socket(ai->ai_family, ai->ai_socktype, ai->ai_protocol);
    if (connect(s, ai->ai_addr, (int)ai->ai_addrlen) != 0)
    {
        printf("[setup] connect failed (%d)\n", WSAGetLastError());
        return 2;
    }
    freeaddrinfo(ai);

    /* the product passes NULL allocators (session.cpp); the tracker wraps the
       same CRT malloc/free and only adds the bookkeeping */
    LIBSSH2_SESSION* ses = libssh2_session_init_ex(track_alloc, track_free, track_realloc, NULL);
    if (!ses)
        return 2;
    libssh2_session_set_blocking(ses, 1);
    libssh2_session_set_timeout(ses, 15000);
    int code;
    if (libssh2_session_handshake(ses, s) != 0)
    {
        printf("[setup] handshake: %s\n", last_error(ses, &code));
        return 2;
    }
    if (libssh2_userauth_password(ses, "tctest", "tandem123") != 0)
    {
        printf("[setup] login: %s\n", last_error(ses, &code));
        return 2;
    }
    LIBSSH2_SFTP* sftp = libssh2_sftp_init(ses);
    if (!sftp)
    {
        printf("[setup] sftp init: %s\n", last_error(ses, &code));
        return 2;
    }
    printf("[ok] SFTP session open\n");

    LIBSSH2_SFTP_HANDLE* h;
    DWORD t0 = GetTickCount();
    if (strcmp(op, "opendir") == 0)
        h = libssh2_sftp_opendir(sftp, "/dir");
    else
        h = libssh2_sftp_open(sftp, "/file.txt", LIBSSH2_FXF_READ, 0);

    int result = 0;
    if (h)
    {
        printf("[info] %s returned a handle\n", op);
        if (!expectOk)
        {
            printf("[FAIL] %s succeeded, a failure was expected\n", op);
            result = 1;
        }
        libssh2_sftp_close_handle(h);
    }
    else
    {
        const char* msg = last_error(ses, &code);
        printf("[info] %s failed after %lu ms: rc %d \"%s\", sftp errno %lu, WSA %d\n", op,
               (unsigned long)(GetTickCount() - t0), code, msg, libssh2_sftp_last_error(sftp),
               WSAGetLastError());
        if (expectOk)
        {
            printf("[FAIL] %s failed, a handle was expected\n", op);
            result = 1;
        }
    }

    libssh2_sftp_shutdown(sftp);
    libssh2_session_disconnect(ses, "bye");
    libssh2_session_free(ses);
    closesocket(s);
    libssh2_exit();
    OPENSSL_cleanup(); /* as the plug-in when it is unloaded */
    WSACleanup();

    if (g_badFrees)
        result = 1;
    if (g_liveCount != 0)
    {
        printf("[FAIL] %d block(s) of the session were never freed\n", g_liveCount);
        result = 1;
    }
    if (!_CrtCheckMemory())
    {
        printf("[FAIL] the CRT heap check failed\n");
        result = 1;
    }
    printf("%s %s expect=%s double-frees=%d\n", result ? "FAIL" : "PASS", op, expectOk ? "ok" : "fail",
           g_badFrees);
    return result;
}

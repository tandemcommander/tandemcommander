/* SPDX-License-Identifier: GPL-2.0-or-later
 *
 * Regression client for the libssh2 fixes made after 1.11.1 (feature 538): one connection to
 * hostile_packets_server.py, one operation, and a verdict about the heap. Compiled together with
 * the vendored libssh2 sources (run_hostile_packets.cmd). Dev-only; not shipped.
 *
 * The session's allocator gives every block pages of its own, the block at the very end of them
 * and an inaccessible page behind: a read or write past a block, and any use of a freed one,
 * is an access violation at once. A free of something that is not a live block is reported and
 * not done; a block of more than 32 MB (a length the server chose) is reported and refused.
 *
 * Usage: hostile_packets <port> <operation>[:option...] [key file [passphrase]]
 *        options: "ka=<s>" - a keepalive message every s seconds from the SFTP start on, as in the plug-in;
 *                 "rt"     - the library's own limit for one answer (60 s) is 2 s;
 *                 "bye"    - the time-out of the disconnecting is 2 s, as in the plug-in;
 *                 "late"   - one receive that found nothing is followed by 2.2 s in which the client does nothing;
 *                 "nomac"  - the MAC of the first packet that arrives after the SFTP start cannot be computed,
 *                 "nomac-send" - of the first one that is sent;
 *                 "refuse=<n>" - the n-th block of memory libssh2 asks for after the SFTP start is refused;
 *                 "macs=<list>" - offers these MACs instead of the plug-in's (feature 564)
 * Prints "AGREED ..." with the algorithms agreed on (feature 564), "STAGE <name> ok" or "STAGE <name> fail <rc> <ms> <message>" and "CPU <name> <ms>" per step,
 * then "HEAP ..."
 * Exit:  0 = the heap is sound (the runner judges the stages), 1 = it is not, 2 = setup failed,
 *        3 = crashed, 4 = hung
 */

#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <crtdbg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <openssl/crypto.h>
#include <libssh2.h>
#include <libssh2_sftp.h>
#include "../sshalgs.h" /* what the plug-in offers */

#ifndef WATCHDOG_MS /* a build for bigger transfers sets both on the command line */
#define WATCHDOG_MS 12000
#endif
#define TIMEOUT_MS 4000
#define MAX_BLOCK (32u * 1024 * 1024)
#define PAGE 4096

typedef struct
{
    unsigned char* p;    /* what libssh2 got */
    unsigned char* base; /* what VirtualAlloc gave */
    size_t size;
} Block;

static Block g_live[65536];
static int g_liveCount, g_badFrees, g_bigBlocks;
static int g_refuse; /* counts down to the block that is refused */
static const char* volatile g_stage = "start";

static int find(const void* p)
{
    for (int i = g_liveCount - 1; i >= 0; i--)
        if (g_live[i].p == p)
            return i;
    return -1;
}

static void* guard_alloc(size_t count, void** abstract)
{
    (void)abstract;
    if (count > MAX_BLOCK)
    {
        g_bigBlocks++;
        printf("[BAD] a block of %zu bytes was asked for\n", count);
        return NULL;
    }
    if (g_refuse > 0 && --g_refuse == 0)
    {
        printf("REFUSED\n");
        return NULL;
    }
    size_t size = count ? count : 1;
    size_t pages = (size + PAGE - 1) / PAGE * PAGE;
    if (g_liveCount >= (int)(sizeof(g_live) / sizeof(g_live[0])))
        return NULL;
    unsigned char* base = VirtualAlloc(NULL, pages + PAGE, MEM_RESERVE, PAGE_NOACCESS);
    if (base == NULL || VirtualAlloc(base, pages, MEM_COMMIT, PAGE_READWRITE) == NULL)
        return NULL;
    memset(base, 0xCD, pages); /* uninitialized memory is never zero by luck */
    Block* b = &g_live[g_liveCount++];
    b->base = base;
    b->p = base + pages - size;
    b->size = size;
    return b->p;
}

static void guard_free(void* ptr, void** abstract)
{
    (void)abstract;
    if (ptr == NULL)
        return;
    int i = find(ptr);
    if (i < 0)
    {
        g_badFrees++;
        printf("[BAD] free of %p, which is not a live block\n", ptr);
        return;
    }
    VirtualFree(g_live[i].base, 0, MEM_RELEASE);
    g_live[i] = g_live[--g_liveCount];
}

static void* guard_realloc(void* ptr, size_t count, void** abstract)
{
    if (ptr == NULL)
        return guard_alloc(count, abstract);
    int i = find(ptr);
    if (i < 0)
    {
        g_badFrees++;
        printf("[BAD] realloc of %p, which is not a live block\n", ptr);
        return NULL;
    }
    size_t old = g_live[i].size;
    void* p = guard_alloc(count, abstract);
    if (p != NULL)
    {
        memcpy(p, ptr, old < count ? old : count);
        guard_free(ptr, abstract);
    }
    return p;
}

static LONG WINAPI on_crash(EXCEPTION_POINTERS* e)
{
    printf("[CRASH] exception %08lX at stage %s\n", e->ExceptionRecord->ExceptionCode, g_stage);
    fflush(stdout);
    TerminateProcess(GetCurrentProcess(), 3);
    return EXCEPTION_EXECUTE_HANDLER;
}

static DWORD WINAPI watchdog(void* unused)
{
    (void)unused;
    Sleep(WATCHDOG_MS);
    printf("[HANG] still at stage %s after %d ms\n", g_stage, WATCHDOG_MS);
    fflush(stdout);
    TerminateProcess(GetCurrentProcess(), 4);
    return 0;
}

static LIBSSH2_SESSION* g_ses;
static DWORD g_t0, g_cpu0;

/* processor time of the process in ms */
static DWORD cpu(void)
{
    FILETIME c, e, k, u;
    GetProcessTimes(GetCurrentProcess(), &c, &e, &k, &u);
    return (DWORD)(((((ULONGLONG)k.dwHighDateTime << 32) | k.dwLowDateTime) +
                    (((ULONGLONG)u.dwHighDateTime << 32) | u.dwLowDateTime)) / 10000);
}

static void begin(const char* name)
{
    g_stage = name;
    g_t0 = GetTickCount();
    g_cpu0 = cpu();
}

/* prints the result of the step; returns ok */
static int end(int ok, int rc)
{
    if (ok)
        printf("STAGE %s ok\n", g_stage);
    else
    {
        char* m = NULL;
        int last = libssh2_session_last_error(g_ses, &m, NULL, 0);
        printf("STAGE %s fail %d %lu %s (last %d)\n", g_stage, rc ? rc : last,
               (unsigned long)(GetTickCount() - g_t0), m ? m : "?", last);
    }
    printf("CPU %s %lu\n", g_stage, (unsigned long)(cpu() - g_cpu0));
    return ok;
}

static char* read_file(const char* name, size_t* len)
{
    FILE* f = fopen(name, "rb");
    if (f == NULL)
        return NULL;
    char* buf = malloc(65536);
    *len = buf ? fread(buf, 1, 65536, f) : 0;
    fclose(f);
    return buf;
}

static void kbd(const char* name, int name_len, const char* instruction, int instruction_len, int num_prompts,
                const LIBSSH2_USERAUTH_KBDINT_PROMPT* prompts, LIBSSH2_USERAUTH_KBDINT_RESPONSE* responses,
                void** abstract)
{
    (void)name;
    (void)name_len;
    (void)instruction;
    (void)instruction_len;
    for (int i = 0; i < num_prompts; i++)
    {
        printf("prompt %u bytes\n", (unsigned)prompts[i].length);
        responses[i].text = guard_alloc(9, abstract);
        memcpy(responses[i].text, "tandem123", 9);
        responses[i].length = 9;
    }
}

/* the file of the transfers; the server's pattern() is the same */
#ifndef TRANSFER_SIZE
#define TRANSFER_SIZE 1000000
#endif
#define TRANSFER_BYTE(i) ((char)((i) * 7 + ((i) >> 8)))

static void sftp_op(LIBSSH2_SFTP* sftp, const char* op)
{
    LIBSSH2_SFTP_HANDLE* h;
    LIBSSH2_SFTP_ATTRIBUTES at;
    char buf[1000], longentry[512];
    int rc;
    if (!strcmp(op, "readlink") || !strcmp(op, "realpath"))
    {
        /* the target buffer is guarded too */
        char* target = guard_alloc(1000, NULL);
        begin(op);
        rc = libssh2_sftp_symlink_ex(sftp, "/link", 5, target, 1000,
                                     op[4] == 'l' ? LIBSSH2_SFTP_READLINK : LIBSSH2_SFTP_REALPATH);
        end(rc >= 0, rc);
        if (rc >= 0)
            printf("TARGET %d %.*s\n", rc, rc, target);
        guard_free(target, NULL);
    }
    else if (!strcmp(op, "symlink"))
    {
        begin(op);
        rc = libssh2_sftp_symlink_ex(sftp, "/link", 5, "target", 6, LIBSSH2_SFTP_SYMLINK);
        end(rc == 0, rc);
    }
    else if (!strcmp(op, "stat"))
    {
        begin(op);
        rc = libssh2_sftp_stat_ex(sftp, "/file", 5, LIBSSH2_SFTP_LSTAT, &at);
        end(rc == 0, rc);
    }
    else if (!strcmp(op, "mkdir"))
    {
        begin(op);
        rc = libssh2_sftp_mkdir_ex(sftp, "/new", 4, 0755);
        end(rc == 0, rc);
    }
    else if (!strcmp(op, "rename"))
    {
        begin(op);
        rc = libssh2_sftp_posix_rename_ex(sftp, "/a", 2, "/b", 2);
        end(rc == 0, rc);
    }
    else if (!strcmp(op, "readdir"))
    {
        begin("opendir");
        h = libssh2_sftp_opendir(sftp, "/dir");
        if (!end(h != NULL, 0))
            return;
        begin("readdir");
        int count = 0;
        while ((rc = libssh2_sftp_readdir_ex(h, buf, sizeof(buf) - 1, longentry, sizeof(longentry) - 1, &at)) > 0)
            count++;
        end(rc == 0, rc);
        printf("ENTRIES %d\n", count);
        begin("closedir");
        rc = libssh2_sftp_closedir(h);
        end(rc == 0, rc);
    }
    else if (!strcmp(op, "read"))
    {
        begin("open");
        h = libssh2_sftp_open(sftp, "/file", LIBSSH2_FXF_READ, 0);
        if (!end(h != NULL, 0))
            return;
        begin("read");
        size_t total = 0;
        while ((rc = (int)libssh2_sftp_read(h, buf, sizeof(buf))) > 0)
            total += rc;
        end(rc == 0, rc);
        printf("BYTES %zu\n", total);
        begin("close");
        rc = libssh2_sftp_close_handle(h);
        end(rc == 0, rc);
    }
    else if (!strncmp(op, "download", 8) || !strncmp(op, "upload", 6))
    {
        int up = op[0] == 'u';
        char* data = malloc(TRANSFER_SIZE);
        size_t total = 0, bad = 0;
        if (data == NULL)
            return;
        for (size_t i = 0; i < TRANSFER_SIZE; i++)
            data[i] = TRANSFER_BYTE(i);
        begin("open");
        h = libssh2_sftp_open(sftp, "/file", up ? LIBSSH2_FXF_WRITE | LIBSSH2_FXF_CREAT : LIBSSH2_FXF_READ, 0644);
        if (!end(h != NULL, 0))
        {
            free(data);
            return;
        }
        begin(up ? "upload" : "download");
        if (up)
        {
            rc = 1;
            while (total < TRANSFER_SIZE &&
                   (rc = (int)libssh2_sftp_write(h, data + total, min(TRANSFER_SIZE - total, 200000))) > 0)
                total += rc;
        }
        else
        {
            char* got = malloc(100000);
            while (got != NULL && (rc = (int)libssh2_sftp_read(h, got, 100000)) > 0)
            {
                if (total + rc > TRANSFER_SIZE || memcmp(got, data + total, rc) != 0)
                    bad++;
                total += rc;
            }
            free(got);
        }
        end(rc >= 0 && total == TRANSFER_SIZE && bad == 0, rc < 0 ? rc : 0);
        printf("BYTES %zu, bad reads %zu\n", total, bad);
        begin("close");
        rc = libssh2_sftp_close_handle(h);
        end(rc == 0, rc);
        free(data);
    }
}

/* passes the first send on and refuses the second one once, as a full socket does; with g_reset the
   connection is lost from the third one on */
static int g_sends, g_reset;
static LIBSSH2_SEND_FUNC(send_refused_once)
{
    (void)abstract;
    if (++g_sends == 2)
        return -EAGAIN;
    if (g_sends > 2 && g_reset)
        return -ECONNRESET;
    int n = send(socket, (const char*)buffer, (int)length, flags);
    return n >= 0 ? n : WSAGetLastError() == WSAEWOULDBLOCK ? -EAGAIN : -EIO;
}

/* what arrives after a receive that found nothing, but before the wait: the first such receive later
   than 0.2 s after the start sleeps, so the rest of a key exchange is there when the keepalive message is due */
static ULONGLONG g_lateFrom;
static LIBSSH2_RECV_FUNC(recv_late)
{
    (void)abstract;
    int n = recv(socket, (char*)buffer, (int)length, flags);
    if (n >= 0)
        return n;
    if (WSAGetLastError() != WSAEWOULDBLOCK)
        return -EIO;
    if (g_lateFrom != 0 && GetTickCount64() >= g_lateFrom)
    {
        g_lateFrom = 0;
        Sleep(2200);
    }
    return -EAGAIN;
}

/* feature 564: no memory for the MAC of a received packet. OpenSSL names the source file that asks for memory
   (feature 572): the first block hmac_prov.c asks for after data have arrived is refused. */
static int g_noMac, g_noMacDone;
static LIBSSH2_RECV_FUNC(recv_before_no_mac)
{
    (void)abstract;
    int n = recv(socket, (char*)buffer, (int)length, flags);
    if (n > 0 && !g_noMacDone)
        g_noMac = 1;
    return n >= 0 ? n : WSAGetLastError() == WSAEWOULDBLOCK ? -EAGAIN : -EIO;
}

static int mac_refused(const char* file)
{
    if (!g_noMac || file == NULL || strstr(file, "hmac_prov.c") == NULL)
        return FALSE;
    g_noMac = 0;
    g_noMacDone = 1;
    return TRUE;
}

static volatile LONG g_osslLive; /* blocks OpenSSL holds; after OPENSSL_cleanup() there is none */

static void* ossl_malloc(size_t size, const char* file, int line)
{
    (void)line;
    void* p = mac_refused(file) ? NULL : malloc(size);
    if (p != NULL)
        InterlockedIncrement(&g_osslLive);
    return p;
}

static void* ossl_realloc(void* p, size_t size, const char* file, int line)
{
    (void)file, (void)line;
    void* n = realloc(p, size);
    if (p == NULL && n != NULL)
        InterlockedIncrement(&g_osslLive);
    return n;
}

static void ossl_free(void* p, const char* file, int line)
{
    (void)file, (void)line;
    if (p != NULL)
        InterlockedDecrement(&g_osslLive);
    free(p);
}

static void prepare_no_mac(LIBSSH2_SESSION* ses, int sending)
{
    g_noMac = sending;
    if (!sending)
        libssh2_session_callback_set2(ses, LIBSSH2_CALLBACK_RECV, (libssh2_cb_generic*)recv_before_no_mac);
}

int main(int argc, char** argv)
{
    setvbuf(stdout, NULL, _IONBF, 0);
    if (argc < 3)
    {
        printf("usage: %s port operation [keyfile [passphrase]]\n", argv[0]);
        return 2;
    }
    char* op = argv[2];
    char* options = strchr(op, ':');
    if (options != NULL)
        *options++ = 0;
    else
        options = "";
    /* no box may ever appear: this runs unattended */
    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX);
    SetUnhandledExceptionFilter(on_crash);
    _set_error_mode(_OUT_TO_STDERR);
    _set_abort_behavior(0, _WRITE_ABORT_MSG | _CALL_REPORTFAULT);
    for (int i = 0; i < _CRT_ERRCNT; i++)
    {
        _CrtSetReportMode(i, _CRTDBG_MODE_FILE);
        _CrtSetReportFile(i, _CRTDBG_FILE_STDOUT);
    }
    CloseHandle(CreateThread(NULL, 0, watchdog, NULL, 0, NULL));

    WSADATA wsa;
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0 || CRYPTO_set_mem_functions(ossl_malloc, ossl_realloc, ossl_free) != 1 ||
        libssh2_init(0) != 0)
        return 2;
    struct sockaddr_in a;
    memset(&a, 0, sizeof(a));
    a.sin_family = AF_INET;
    a.sin_port = htons((u_short)atoi(argv[1]));
    a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    SOCKET s = socket(AF_INET, SOCK_STREAM, 0);
    if (connect(s, (struct sockaddr*)&a, sizeof(a)) != 0)
    {
        printf("[setup] connect failed (%d)\n", WSAGetLastError());
        return 2;
    }

    if (!strncmp(op, "upload", 6) || !strncmp(op, "download", 8))
    {
        int size = 2048; /* the sends of the client itself have to wait */
        setsockopt(s, SOL_SOCKET, SO_SNDBUF, (char*)&size, sizeof(size));
        setsockopt(s, SOL_SOCKET, SO_RCVBUF, (char*)&size, sizeof(size));
    }

    LIBSSH2_SESSION* ses = g_ses = libssh2_session_init_ex(guard_alloc, guard_free, guard_realloc, NULL);
    if (!ses)
        return 2;
    libssh2_session_set_blocking(ses, 1);
    libssh2_session_set_timeout(ses, TIMEOUT_MS);
    if (strstr(op, "load-keepalive")) /* the plug-in sets it as well */
        libssh2_keepalive_config(ses, 1, 1);
    if (!SftpOfferAlgorithms(ses))
        return 2;
    if (strstr(options, "macs="))
    {
        char macs[300];
        strcpy_s(macs, sizeof(macs), strstr(options, "macs=") + 5);
        if (strchr(macs, ':'))
            *strchr(macs, ':') = 0;
        libssh2_session_method_pref(ses, LIBSSH2_METHOD_MAC_CS, macs);
        libssh2_session_method_pref(ses, LIBSSH2_METHOD_MAC_SC, macs);
    }

    begin("handshake");
    int rc = libssh2_session_handshake(ses, s);
    int ok = end(rc == 0, rc);
    if (ok)
        printf("AGREED kex=%s hostkey=%s cipher=%s/%s mac=%s/%s\n", libssh2_session_methods(ses, LIBSSH2_METHOD_KEX),
               libssh2_session_methods(ses, LIBSSH2_METHOD_HOSTKEY),
               libssh2_session_methods(ses, LIBSSH2_METHOD_CRYPT_CS),
               libssh2_session_methods(ses, LIBSSH2_METHOD_CRYPT_SC),
               libssh2_session_methods(ses, LIBSSH2_METHOD_MAC_CS), libssh2_session_methods(ses, LIBSSH2_METHOD_MAC_SC));
    if (ok && strcmp(op, "handshake") != 0)
    {
        begin("login");
        if (!strcmp(op, "list"))
        {
            char* list = libssh2_userauth_list(ses, "tctest", 6);
            ok = end(list != NULL, 0);
        }
        else if (!strcmp(op, "kbdint"))
        {
            rc = libssh2_userauth_keyboard_interactive(ses, "tctest", kbd);
            ok = end(rc == 0, rc);
        }
        else if (argc > 3) /* a key file: "key" ends after the login, any other operation goes on */
        {
            size_t len = 0;
            char* key = argc > 3 ? read_file(argv[3], &len) : NULL;
            if (key == NULL)
                return 2;
            rc = libssh2_userauth_publickey_frommemory(ses, "tctest", 6, NULL, 0, key, len,
                                                       argc > 4 ? argv[4] : NULL);
            ok = end(rc == 0, rc);
            if (!ok)
                printf("SHA1 %s\n", libssh2_userauth_publickey_sha2_refused(ses) ? "maybe" : "no");
            free(key);
        }
        else
        {
            rc = libssh2_userauth_password(ses, "tctest", "tandem123");
            ok = end(rc == 0, rc);
        }
        if (ok && strcmp(op, "list") != 0 && strcmp(op, "kbdint") != 0 && strcmp(op, "key") != 0 &&
            strcmp(op, "login") != 0)
        {
            begin("sftp");
            LIBSSH2_SFTP* sftp = libssh2_sftp_init(ses);
            if (end(sftp != NULL, 0))
            {
                if (!strcmp(op, "mkdir-keepalive") || !strcmp(op, "readdir-keepalive-reset"))
                {
                    /* the first message is due at once: the request goes out, the message waits */
                    libssh2_keepalive_config(ses, 1, 1);
                    libssh2_session_callback_set2(ses, LIBSSH2_CALLBACK_SEND, (libssh2_cb_generic*)send_refused_once);
                    g_reset = strstr(op, "-reset") != NULL;
                    op = g_reset ? "readdir" : "mkdir";
                }
                if (strstr(options, "ka="))
                    libssh2_keepalive_config(ses, 1, atoi(strstr(options, "ka=") + 3));
                if (strstr(options, "rt"))
                    libssh2_session_set_read_timeout(ses, 2);
                if (strstr(options, "late"))
                {
                    g_lateFrom = GetTickCount64() + 200;
                    libssh2_session_callback_set2(ses, LIBSSH2_CALLBACK_RECV, (libssh2_cb_generic*)recv_late);
                }
                if (strstr(options, "nomac"))
                    prepare_no_mac(ses, strstr(options, "nomac-send") != NULL);
                if (strstr(options, "refuse="))
                    g_refuse = atoi(strstr(options, "refuse=") + 7);
                sftp_op(sftp, op);
                if (strstr(options, "nomac"))
                    printf("NOMAC %d\n", g_noMacDone);
                begin("shutdown");
                if (strstr(options, "bye"))
                    libssh2_session_set_timeout(ses, 2000);
                rc = libssh2_sftp_shutdown(sftp);
                if (rc != 0 && options[0])
                {
                    end(FALSE, rc); /* as the plug-in: the connection is ended and the step repeated */
                    shutdown(s, SD_BOTH);
                    libssh2_sftp_shutdown(sftp);
                }
            }
        }
    }
    begin("free");
    libssh2_session_disconnect(ses, "bye");
    while (libssh2_session_free(ses) == LIBSSH2_ERROR_EAGAIN)
        Sleep(10);
    closesocket(s);
    libssh2_exit();
    OPENSSL_cleanup(); /* as the plug-in when it is unloaded */
    WSACleanup();

    int crt = _CrtCheckMemory();
    size_t leaked = 0;
    for (int i = 0; i < g_liveCount; i++)
    {
        leaked += g_live[i].size;
        if (i < 5)
            printf("[BAD] a block of %zu bytes was never freed\n", g_live[i].size);
    }
    printf("HEAP bad-frees=%d never-freed=%d (%zu bytes) big-blocks=%d openssl=%ld crt=%s\n", g_badFrees,
           g_liveCount, leaked, g_bigBlocks, g_osslLive, crt ? "sound" : "DAMAGED");
    fflush(stdout);
    /* not a return: a damaged CRT heap must not turn the verdict into a crash */
    TerminateProcess(GetCurrentProcess(), (g_badFrees || g_liveCount || g_bigBlocks || g_osslLive || !crt) ? 1 : 0);
    return 1;
}

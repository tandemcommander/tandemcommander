// SPDX-License-Identifier: GPL-2.0-or-later
//
// The client of the hostile server (features 538, 564, 572; on libssh since 573): one connection to
// hostile_packets_server.py, one operation, and a verdict about the heap. It runs the code of the plug-in itself,
// sshlink.cpp and sshkey.cpp, with the library build.cmd builds (run_hostile_packets.cmd). Dev-only; not shipped.
//
// The memory of the library and of that code gives every block pages of its own, the block at the very end of them and
// an inaccessible page behind: a read or write past a block, and any use of a freed one, is an access violation at
// once. A free of something that is not a live block is reported and not done; a block of more than 32 MB (a length the
// server chose) is reported and refused.
//
// Usage: hostile_packets <port> <operation>[:option...] [key file [passphrase]]
//        options: "ka=<s>" - a keepalive message every s seconds from the SFTP start on, as in the plug-in;
//                 "late"   - the wait for an answer is once interrupted by 2.2 s in which the client does nothing;
//                 "nomac"  - the MAC of the first packet that arrives after the SFTP start cannot be computed,
//                 "nomac-send" - of the first one that is sent;
//                 "refuse=<n>" - the n-th block of memory the library asks for after the SFTP start is refused;
//                 "no-memory=<n>", "no-openssl-memory=<n>" - the n-th block from the first message on is refused, to the library or
//                 to OpenSSL;
//                 "stop=<ms>" - the user stops the operation so long after its start;
//                 "macs=<list>" - offers these MACs instead of the plug-in's (feature 564)
// Prints "AGREED ..." with the algorithms agreed on, "STAGE <name> ok" or "STAGE <name> fail <rc> <ms> <message>" and
// "CPU <name> <ms>" per step, then "HEAP ..."
// Exit:  0 = the heap is sound (the runner judges the stages), 1 = it is not, 2 = setup failed, 3 = crashed, 4 = hung

#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <crtdbg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <openssl/crypto.h>
#include <openssl/rand.h>
#include <libssh/libssh.h>
#include "../sshlink.h"
#include "../sshkey.h"

#ifndef WATCHDOG_MS // a build for bigger transfers sets both on the command line
#define WATCHDOG_MS 12000
#endif
#define TIMEOUT_MS 4000
#define MAX_BLOCK (32u * 1024 * 1024)
#define PAGE 4096

// what the login says, as the program before had it: the rows and other scripts know these numbers
#define RC_KEY_FILE (-16)
#define RC_KEY_LOCKED (-48)
#define RC_REFUSED (-18)
#define RC_PARTIAL (-19)
#define RC_SHA1_ONLY (-51)

struct Block
{
    unsigned char* p;    // what the library got
    unsigned char* base; // what VirtualAlloc gave
    size_t size;
};

static Block g_live[65536];
static int g_liveCount, g_badFrees, g_bigBlocks;
static int g_refuse; // counts down to the block that is refused
static const char* volatile g_stage = "start";

// where the refused block was asked for, as places in the program: "STACK <rva> ..." (the map file names them)
static void tell_stack()
{
    void* frames[12];
    int count = CaptureStackBackTrace(1, _countof(frames), frames, NULL);
    printf("STACK");
    for (int i = 0; i < count; i++)
        printf(" %llx", (unsigned long long)((char*)frames[i] - (char*)GetModuleHandle(NULL)));
    printf("\n");
}

static int find(const void* p)
{
    for (int i = g_liveCount - 1; i >= 0; i--)
        if (g_live[i].p == p)
            return i;
    return -1;
}

// these five are the ones of tc_libssh_memory.c: defined here, the library's own are not linked
extern "C" void* tc_libssh_malloc(size_t count)
{
    if (count > MAX_BLOCK)
    {
        g_bigBlocks++;
        printf("[BAD] a block of %zu bytes was asked for\n", count);
        return NULL;
    }
    if (g_refuse > 0 && --g_refuse == 0)
    {
        printf("REFUSED\n");
        tell_stack();
        return NULL;
    }
    size_t size = count ? count : 1;
    size_t pages = (size + PAGE - 1) / PAGE * PAGE;
    if (g_liveCount >= _countof(g_live))
        return NULL;
    unsigned char* base = (unsigned char*)VirtualAlloc(NULL, pages + PAGE, MEM_RESERVE, PAGE_NOACCESS);
    if (base == NULL || VirtualAlloc(base, pages, MEM_COMMIT, PAGE_READWRITE) == NULL)
        return NULL;
    memset(base, 0xCD, pages); // uninitialized memory is never zero by luck
    Block* b = &g_live[g_liveCount++];
    b->base = base;
    b->p = base + pages - size;
    b->size = size;
    return b->p;
}

extern "C" void* tc_libssh_calloc(size_t count, size_t size)
{
    if (size != 0 && count > MAX_BLOCK / size)
        return tc_libssh_malloc(MAX_BLOCK + 1);
    void* p = tc_libssh_malloc(count * size);
    if (p != NULL)
        memset(p, 0, count * size);
    return p;
}

extern "C" void tc_libssh_free(void* ptr)
{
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

extern "C" void* tc_libssh_realloc(void* ptr, size_t count)
{
    if (ptr == NULL)
        return tc_libssh_malloc(count);
    int i = find(ptr);
    if (i < 0)
    {
        g_badFrees++;
        printf("[BAD] realloc of %p, which is not a live block\n", ptr);
        return NULL;
    }
    size_t old = g_live[i].size;
    void* p = tc_libssh_malloc(count);
    if (p != NULL)
    {
        memcpy(p, ptr, old < count ? old : count);
        tc_libssh_free(ptr);
    }
    return p;
}

extern "C" char* tc_libssh_strdup(const char* text)
{
    size_t size = strlen(text) + 1;
    char* copy = (char*)tc_libssh_malloc(size);
    if (copy != NULL)
        memcpy(copy, text, size);
    return copy;
}

static LONG WINAPI on_crash(EXCEPTION_POINTERS* e)
{
    printf("[CRASH] exception %08lX at stage %s, %p (base %p)\n", e->ExceptionRecord->ExceptionCode, g_stage,
           e->ExceptionRecord->ExceptionAddress, GetModuleHandle(NULL));
    fflush(stdout);
    TerminateProcess(GetCurrentProcess(), 3);
    return EXCEPTION_EXECUTE_HANDLER;
}

static DWORD WINAPI watchdog(void*)
{
    Sleep(WATCHDOG_MS);
    printf("[HANG] still at stage %s after %d ms\n", g_stage, WATCHDOG_MS);
    fflush(stdout);
    TerminateProcess(GetCurrentProcess(), 4);
    return 0;
}

// ---- no memory for the MAC of a packet (feature 564): OpenSSL names the source file that asks for memory

static int g_noMac, g_noMacDone, g_noMacWait;

static int mac_refused(const char* file)
{
    if (!g_noMac || file == NULL || strstr(file, "hmac_prov.c") == NULL)
        return FALSE;
    g_noMac = 0;
    g_noMacDone = 1;
    return TRUE;
}

static int g_osslRefuse; // counts down to the block of OpenSSL that is refused

static int no_openssl_memory()
{
    if (g_osslRefuse == 0 || --g_osslRefuse > 0)
        return FALSE;
    tell_stack();
    return TRUE;
}

static volatile LONG g_osslLive; // blocks OpenSSL holds; after OPENSSL_cleanup() there is none

static void* ossl_malloc(size_t size, const char* file, int)
{
    void* p = mac_refused(file) || no_openssl_memory() ? NULL : malloc(size);
    if (p != NULL)
        InterlockedIncrement(&g_osslLive);
    return p;
}

static void* ossl_realloc(void* p, size_t size, const char*, int)
{
    void* n = no_openssl_memory() ? NULL : realloc(p, size);
    if (p == NULL && n != NULL)
        InterlockedIncrement(&g_osslLive);
    return n;
}

static void ossl_free(void* p, const char*, int)
{
    if (p != NULL)
        InterlockedDecrement(&g_osslLive);
    free(p);
}

// ---- the link, and what its stop function does: it is called while the link waits for the server

static CSshLink g_link;
static ULONGLONG g_lateFrom, g_stopFrom;
static int g_keepalive;

static BOOL stopped(void*)
{
    if (g_lateFrom != 0 && GetTickCount64() >= g_lateFrom)
    {
        g_lateFrom = 0;
        Sleep(2200);
    }
    if (g_noMacWait) // the request is out: the next MAC is the one of its answer
    {
        g_noMacWait = 0;
        g_noMac = 1;
    }
    return g_stopFrom != 0 && GetTickCount64() >= g_stopFrom;
}

static DWORD g_t0, g_cpu0;

// processor time of the process in ms
static DWORD cpu()
{
    FILETIME c, e, k, u;
    GetProcessTimes(GetCurrentProcess(), &c, &e, &k, &u);
    return (DWORD)(((((ULONGLONG)k.dwHighDateTime << 32) | k.dwLowDateTime) +
                    (((ULONGLONG)u.dwHighDateTime << 32) | u.dwLowDateTime)) /
                   10000);
}

static void begin(const char* name)
{
    g_stage = name;
    g_t0 = GetTickCount();
    g_cpu0 = cpu();
}

// prints the result of the step; returns ok. 'rc' 0 = the error of the link
static BOOL end(BOOL ok, int rc = 0, const char* text = NULL)
{
    if (ok)
        printf("STAGE %s ok\n", g_stage);
    else
        printf("STAGE %s fail %d %lu %s (last %d, status %lu)\n", g_stage, rc ? rc : g_link.GetError(),
               (unsigned long)(GetTickCount() - g_t0), text ? text : g_link.GetErrorText(), g_link.GetError(),
               g_link.GetStatus());
    printf("CPU %s %lu\n", g_stage, (unsigned long)(cpu() - g_cpu0));
    return ok;
}

// what the timer of the plug-in does between the operations
static void keepalive()
{
    if (g_keepalive > 0)
        g_link.Keepalive(g_keepalive);
}

static char* read_file(const char* name, int* len)
{
    FILE* f = fopen(name, "rb");
    if (f == NULL)
        return NULL;
    char* buf = (char*)malloc(65536);
    *len = buf ? (int)fread(buf, 1, 65536, f) : 0;
    fclose(f);
    return buf;
}

// the file of the transfers; the server's pattern() is the same
#ifndef TRANSFER_SIZE
#define TRANSFER_SIZE 1000000
#endif
#define TRANSFER_BYTE(i) ((char)(((i) * 7 + ((i) >> 8)) & 0xFF))

static void transfer(BOOL up)
{
    char* data = (char*)malloc(TRANSFER_SIZE);
    char* got = (char*)malloc(100000);
    if (data == NULL || got == NULL)
        return;
    for (int i = 0; i < TRANSFER_SIZE; i++)
        data[i] = TRANSFER_BYTE(i);
    CSftpFile* f;
    begin("open");
    if (end(g_link.Open("/file", up ? SFTP_OPEN_WRITE | SFTP_OPEN_CREATE : SFTP_OPEN_READ, 0644, &f) == sleNone))
    {
        begin(up ? "upload" : "download");
        int total = 0, bad = 0, rc = 1;
        while (rc > 0 && (!up || total < TRANSFER_SIZE))
        {
            keepalive();
            rc = up ? g_link.Write(f, data + total, min(TRANSFER_SIZE - total, 200000)) : g_link.Read(f, got, 100000);
            if (rc > 0 && !up && (total + rc > TRANSFER_SIZE || memcmp(got, data + total, rc) != 0))
                bad++;
            if (rc > 0)
                total += rc;
        }
        BOOL ok = rc >= 0 && total == TRANSFER_SIZE && bad == 0;
        // the writes are confirmed by the close, so it belongs to them
        if (ok && up)
        {
            rc = g_link.CloseFile(f);
            end(rc == sleNone, rc);
        }
        else
            end(ok, rc < 0 ? rc : 0);
        printf("BYTES %d, bad reads %d\n", total, bad);
        if (!ok || !up)
        {
            begin("close");
            rc = g_link.CloseFile(f);
            end(rc == sleNone, rc);
        }
    }
    free(data);
    free(got);
}

static void sftp_op(const char* op)
{
    CSftpFile* f;
    CSftpAttrs at;
    char buf[1000], longName[512];
    int rc;
    keepalive();
    if (!strcmp(op, "readlink") || !strcmp(op, "realpath"))
    {
        char* target = (char*)tc_libssh_malloc(1000); // guarded too
        begin(op);
        rc = op[4] == 'l' ? g_link.ReadLink("/link", target, 1000) : g_link.RealPath("/link", target, 1000);
        end(rc >= 0, rc);
        if (rc >= 0)
            printf("TARGET %d %s\n", rc, target);
        tc_libssh_free(target);
    }
    else if (!strcmp(op, "symlink"))
    {
        begin(op);
        end(g_link.Symlink("target", "/link") == sleNone);
    }
    else if (!strcmp(op, "stat"))
    {
        begin(op);
        end(g_link.Stat("/file", FALSE, &at) == sleNone);
    }
    else if (!strcmp(op, "mkdir"))
    {
        begin(op);
        end(g_link.Mkdir("/new", 0755) == sleNone);
    }
    else if (!strcmp(op, "mkdir-twice")) // the link goes on after an answer that came late
    {
        begin("mkdir");
        end(g_link.Mkdir("/new", 0755) == sleNone);
        g_stopFrom = 0;
        begin("again");
        end(g_link.Mkdir("/new", 0755) == sleNone);
    }
    else if (!strcmp(op, "rename"))
    {
        begin(op);
        end(g_link.PosixRename("/a", "/b") == sleNone);
    }
    else if (!strcmp(op, "readdir"))
    {
        begin("opendir");
        if (!end(g_link.Open("/dir", SFTP_OPEN_DIRECTORY, 0, &f) == sleNone))
            return;
        begin("readdir");
        int count = 0;
        while ((rc = g_link.ReadDir(f, buf, sizeof(buf), longName, sizeof(longName), &at)) > 0)
        {
            count++;
            keepalive();
        }
        end(rc == 0, rc);
        printf("ENTRIES %d\n", count);
        begin("closedir");
        end(g_link.CloseFile(f) == sleNone);
    }
    else if (!strcmp(op, "read"))
    {
        begin("open");
        if (!end(g_link.Open("/file", SFTP_OPEN_READ, 0, &f) == sleNone))
            return;
        begin("read");
        size_t total = 0;
        while ((rc = g_link.Read(f, buf, sizeof(buf))) > 0)
        {
            total += rc;
            keepalive();
        }
        end(rc == 0, rc);
        printf("BYTES %zu\n", total);
        begin("close");
        end(g_link.CloseFile(f) == sleNone);
    }
    else if (!strcmp(op, "download") || !strcmp(op, "upload"))
        transfer(op[0] == 'u');
}

// the end of a login step as one number
static BOOL login_end(CSshLoginResult result)
{
    switch (result)
    {
    case slrOk:
        return end(TRUE);
    case slrPartial:
        return end(FALSE, RC_PARTIAL, "the server wants another step");
    case slrRefused:
        return end(FALSE, RC_REFUSED, "refused");
    case slrSha1Only:
        return end(FALSE, RC_SHA1_ONLY, "no signature algorithm in common");
    }
    return end(FALSE);
}

static BOOL questions()
{
    CSshLoginResult result = g_link.LoginQuestions("tctest");
    for (int round = 0; result == slrQuestions && round < 50; round++)
    {
        for (int i = 0; i < g_link.GetQuestionCount(); i++)
        {
            BOOL echo;
            printf("prompt %u bytes\n", (unsigned)strlen(g_link.GetQuestion(i, &echo)));
            g_link.SetAnswer(i, "tandem123");
        }
        result = g_link.SendAnswers();
    }
    return login_end(result);
}

static BOOL login_key(const char* file, const char* passphrase)
{
    int len = 0;
    char* data = read_file(file, &len);
    if (data == NULL)
    {
        printf("[setup] no key file\n");
        return FALSE;
    }
    ssh_key_struct* key;
    CSshKeyResult loaded = SshLoadKey(data, len, passphrase, &key);
    free(data);
    if (loaded == skrLocked)
        return end(FALSE, RC_KEY_LOCKED, "wrong passphrase");
    if (loaded != skrOk)
        return end(FALSE, RC_KEY_FILE, "no key");
    BOOL guessed = FALSE;
    CSshLoginResult result = g_link.LoginKey("tctest", key, &guessed);
    SshFreeKey(key);
    BOOL ok = login_end(result);
    if (!ok)
        printf("SHA1 %s\n", guessed ? "maybe" : "no");
    return ok;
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
    const char* options = "";
    char* colon = strchr(op, ':');
    if (colon != NULL)
    {
        *colon = 0;
        options = colon + 1;
    }
    // no box may ever appear: this runs unattended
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
        ssh_init() != 0)
        return 2;
    // OpenSSL makes itself ready, its random numbers too: without memory for that it does not work at all
    unsigned char random[8];
    if (RAND_bytes(random, sizeof(random)) != 1 || RAND_priv_bytes(random, sizeof(random)) != 1)
        return 2;
    sockaddr_in a;
    memset(&a, 0, sizeof(a));
    a.sin_family = AF_INET;
    a.sin_port = htons((u_short)atoi(argv[1]));
    a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    SOCKET s = socket(AF_INET, SOCK_STREAM, 0);
    if (connect(s, (sockaddr*)&a, sizeof(a)) != 0)
    {
        printf("[setup] connect failed (%d)\n", WSAGetLastError());
        return 2;
    }
    static const char* const operations[] = {"handshake", "login", "list", "kbdint", "key", "readlink", "realpath", "symlink", "stat",
                                             "mkdir", "mkdir-twice", "rename", "readdir", "read", "download", "upload"};
    int known = 0;
    while (known < _countof(operations) && strcmp(op, operations[known]) != 0)
        known++;
    if (known == _countof(operations)) // a row with a mistake must not pass
    {
        printf("[setup] no such operation\n");
        return 2;
    }
    u_long on = 1;
    ioctlsocket(s, FIONBIO, &on); // as the plug-in
    if (!strcmp(op, "upload") || !strcmp(op, "download"))
    {
        int size = 2048; // the sends of the client itself have to wait
        setsockopt(s, SOL_SOCKET, SO_SNDBUF, (char*)&size, sizeof(size));
        setsockopt(s, SOL_SOCKET, SO_RCVBUF, (char*)&size, sizeof(size));
    }

    char macs[300];
    CSshLink::CParams params;
    memset(&params, 0, sizeof(params));
    params.Socket = s;
    params.TimeoutMs = TIMEOUT_MS;
    params.Stop = stopped;
    if (strstr(options, "macs="))
    {
        strcpy_s(macs, strstr(options, "macs=") + 5);
        if (strchr(macs, ':'))
            *strchr(macs, ':') = 0;
        params.Macs = macs;
    }

    if (strstr(options, "no-memory="))
        g_refuse = atoi(strstr(options, "no-memory=") + 10);
    if (strstr(options, "no-openssl-memory="))
        g_osslRefuse = atoi(strstr(options, "no-openssl-memory=") + 18);
    if (strstr(options, "stop-login="))
        g_stopFrom = GetTickCount64() + atoi(strstr(options, "stop-login=") + 11);
    begin("handshake");
    BOOL ok = end(g_link.Connect(&params));
    if (ok)
    {
        char agreed[400], *key;
        const char* type = "?";
        unsigned char hash[32];
        g_link.GetAgreed(agreed, sizeof(agreed));
        if (!g_link.GetHostKey(&key, hash, &type) && !strstr(options, "memory="))
            printf("[BAD] no host key\n");
        free(key);
        const char* rest = strchr(agreed, ' ');
        printf("AGREED %.*s hostkey=%s%s\n", (int)(rest ? rest - agreed : 0), agreed, type, rest ? rest : "");
    }
    if (ok && strcmp(op, "handshake") != 0)
    {
        begin("login");
        if (!strcmp(op, "list"))
        {
            CSshLoginResult result = g_link.LoginStart("tctest");
            ok = end((result == slrRefused || result == slrOk) && g_link.GetLoginMethods() != 0);
        }
        else if (!strcmp(op, "kbdint"))
            ok = questions();
        else if (argc > 3) // a key file: "key" ends after the login, any other operation goes on
            ok = login_key(argv[3], argc > 4 ? argv[4] : NULL);
        else
            ok = login_end(g_link.LoginPassword("tctest", "tandem123"));
        if (ok && strcmp(op, "list") != 0 && strcmp(op, "kbdint") != 0 && strcmp(op, "key") != 0 &&
            strcmp(op, "login") != 0)
        {
            begin("sftp");
            if (end(g_link.StartSftp() == sleNone))
            {
                if (strstr(options, "ka="))
                    g_keepalive = atoi(strstr(options, "ka=") + 3);
                if (strstr(options, "late"))
                    g_lateFrom = GetTickCount64() + 200;
                if (strstr(options, "nomac-send"))
                    g_noMac = 1;
                else if (strstr(options, "nomac"))
                    g_noMacWait = 1;
                if (strstr(options, "refuse="))
                    g_refuse = atoi(strstr(options, "refuse=") + 7);
                if (strstr(options, "stop="))
                    g_stopFrom = GetTickCount64() + atoi(strstr(options, "stop=") + 5);
                sftp_op(op);
                if (strstr(options, "nomac"))
                    printf("NOMAC %d\n", g_noMacDone);
            }
        }
    }
    printf("LEFT %d %d\n", g_refuse, g_osslRefuse);
    g_refuse = g_osslRefuse = 0;
    begin("free");
    g_link.Close();
    if (GetTickCount() - g_t0 > 200) // it never waits for the server
        end(FALSE, -1, "the goodbye took too long");
    ssh_finalize();
    OPENSSL_cleanup(); // as the plug-in when it is unloaded
    WSACleanup();

    int crt = _CrtCheckMemory();
    size_t leaked = 0;
    for (int i = 0; i < g_liveCount; i++)
    {
        leaked += g_live[i].size;
        if (i < 5)
            printf("[BAD] a block of %zu bytes was never freed\n", g_live[i].size);
    }
    printf("HEAP bad-frees=%d never-freed=%d (%zu bytes) big-blocks=%d openssl=%ld crt=%s\n", g_badFrees, g_liveCount,
           leaked, g_bigBlocks, g_osslLive, crt ? "sound" : "DAMAGED");
    fflush(stdout);
    // not a return: a damaged CRT heap must not turn the verdict into a crash
    TerminateProcess(GetCurrentProcess(), (g_badFrees || g_liveCount || g_bigBlocks || g_osslLive || !crt) ? 1 : 0);
    return 1;
}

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
//                 "stop=<ms>" - the user stops the operation so long after its start; with "keeps" a transfer ends
//                 well then, its close too, and the link has to work after it;
//                 "macs=<list>" - offers these MACs instead of the plug-in's (feature 564);
//                 since feature 575: "timeout=<ms>" - the time-out of the link;
//                 "time" - an upload gives the file a date;
//                 "now" - "read" asks about the file when it opens it, and tells the answer;
//                 "rekey-data=<n>" - the client renews the keys after so many bytes;
//                 "key-memory=<n>", "key-openssl-memory=<n>" - as "no-memory", counted from the reading of the key file on;
//                 "wipes" - the memory of OpenSSL is wiped as in the plug-in;
//                 since feature 576: "up=<n>" - "download-upload" (a download, then an upload) sends so many bytes only;
//                 "login-questions" is an operation: a password, and the questions of the server when it has expired
// The variable TC575_SECRETS has byte strings in hex, separated by commas: none may be in a block OpenSSL gives back.
// The variable TC573_WATCH names a file: each file, folder, variable, registry key and program this process asks for is
// written there (library573.py).
// Prints "AGREED ..." with the algorithms agreed on, "STAGE <name> ok" or "STAGE <name> fail <rc> <ms> <message>" and
// "CPU <name> <ms>" per step, then "HEAP ..."
// Exit:  0 = the heap is sound (the runner judges the stages), 1 = it is not, 2 = setup failed, 3 = crashed, 4 = hung

#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <shlobj.h>
#include <crtdbg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <io.h>
#include <direct.h>
#include <sys/stat.h>
#include <openssl/crypto.h>
#include <openssl/rand.h>
#include <libssh/libssh.h>
#define private public // "rekey-data" and nothing else
#include "../sshlink.h"
#undef private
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
#define RC_KEY_MISMATCH (-52)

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

static int no_openssl_memory(const char* file, int line)
{
    if (g_osslRefuse == 0 || --g_osslRefuse > 0)
        return FALSE;
    printf("REFUSED %s:%d\n", file ? file : "?", line);
    tell_stack();
    return TRUE;
}

static volatile LONG g_osslLive; // blocks OpenSSL holds; after OPENSSL_cleanup() there is none

static void* ossl_malloc(size_t size, const char* file, int line)
{
    void* p = mac_refused(file) || no_openssl_memory(file, line) ? NULL : malloc(size);
    if (p != NULL)
        InterlockedIncrement(&g_osslLive);
    return p;
}

static void* ossl_realloc(void* p, size_t size, const char* file, int line)
{
    void* n = no_openssl_memory(file, line) ? NULL : realloc(p, size);
    if (p == NULL && n != NULL)
        InterlockedIncrement(&g_osslLive);
    return n;
}

static struct
{
    unsigned char Bytes[600];
    size_t Size;
} g_secrets[8];
static int g_secretCount, g_secretsSeen, g_wipes;

static void ossl_free(void* p, const char* file, int line)
{
    if (p != NULL)
        InterlockedDecrement(&g_osslLive);
    if (g_wipes)
        SshWipeBlock(p); // as the plug-in
    size_t size = p != NULL && g_secretCount > 0 ? _msize(p) : 0;
    for (int i = 0; i < g_secretCount; i++)
        for (size_t at = 0; at + g_secrets[i].Size <= size; at++)
            if (memcmp((char*)p + at, g_secrets[i].Bytes, g_secrets[i].Size) == 0)
            {
                if (g_secretsSeen++ < 5)
                    printf("[BAD] secret %d is in a block given back by %s:%d\n", i, file ? file : "?", line);
                break;
            }
    free(p);
}

// ---- the link, and what its stop function does: it is called while the link waits for the server

static CSshLink g_link;
static ULONGLONG g_lateFrom, g_stopFrom;
static BOOL g_keeps;
static BOOL g_now;
static int g_keepalive;
static int g_up; // "up="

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

static BOOL g_time;

static void transfer(BOOL up, int size = TRANSFER_SIZE)
{
    char* data = (char*)malloc(TRANSFER_SIZE);
    char* got = (char*)malloc(100000);
    if (data == NULL || got == NULL)
        return;
    for (int i = 0; i < TRANSFER_SIZE; i++)
        data[i] = TRANSFER_BYTE(i);
    CSftpFile* f;
    BOOL keeps = g_keeps;
    begin("open");
    if (end(g_link.Open("/file", up ? SFTP_OPEN_WRITE | SFTP_OPEN_CREATE : SFTP_OPEN_READ, 0644, &f) == sleNone))
    {
        begin(up ? "upload" : "download");
        int total = 0, bad = 0, rc = 1;
        if (g_time)
            g_link.SetTime(f, 1234567890);
        while (rc > 0 && (!up || total < size) && !(keeps && stopped(NULL))) // the program asks between two parts
        {
            keepalive();
            rc = up ? g_link.Write(f, data + total, min(size - total, 200000)) : g_link.Read(f, got, 100000);
            if (rc > 0 && !up && (total + rc > size || memcmp(got, data + total, rc) != 0))
                bad++;
            if (rc > 0)
                total += rc;
        }
        BOOL ok = rc >= 0 && bad == 0 && (keeps ? total < size : total == size);
        // the writes are confirmed by the close, so it belongs to them
        if (ok && up && !keeps)
        {
            rc = g_link.CloseFile(f);
            end(rc == sleNone, rc);
        }
        else
            end(ok, rc < 0 ? rc : 0);
        printf("BYTES %d, bad reads %d\n", total, bad);
        if (up && !keeps && g_link.TimeRefused())
            printf("TIME refused\n");
        if (!ok || !up || keeps)
        {
            begin("close");
            rc = g_link.CloseFile(f);
            end(rc == sleNone, rc);
        }
        if (keeps)
        {
            g_stopFrom = 0;
            begin("again");
            end(g_link.Mkdir("/new", 0755) == sleNone);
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
    else if (!strcmp(op, "mkdir-many")) // what follows a stop (close, delete of the rest) has one limit for all of it
    {
        begin(op);
        BOOL ok = TRUE;
        for (int i = 0; ok && i < 6; i++)
            ok = g_link.Mkdir("/new", 0755) == sleNone;
        end(ok);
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
        const char* first;
        int left = g_link.GetBadNames(&first);
        if (left > 0)
            printf("LEFT OUT %d: %s\n", left, first);
        begin("closedir");
        end(g_link.CloseFile(f) == sleNone);
    }
    else if (!strcmp(op, "read"))
    {
        begin("open");
        CSftpAttrs now;
        if (!end(g_link.Open("/file", SFTP_OPEN_READ, 0, &f, g_now ? &now : NULL) == sleNone))
            return;
        if (g_now)
            printf("NOW %lu %I64u %lu\n", now.flags, now.filesize, now.mtime);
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
        transfer(op[0] == 'u', op[0] == 'u' && g_up > 0 && g_up < TRANSFER_SIZE ? g_up : TRANSFER_SIZE);
    else if (!strcmp(op, "download-upload"))
    {
        transfer(FALSE);
        transfer(TRUE, g_up > 0 && g_up < TRANSFER_SIZE ? g_up : TRANSFER_SIZE);
    }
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

static int g_keyRefuse, g_keyOsslRefuse;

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
    if (g_keyRefuse > 0)
        g_refuse = g_keyRefuse;
    if (g_keyOsslRefuse > 0)
        g_osslRefuse = g_keyOsslRefuse;
    CSshKeyResult loaded = SshLoadKey(data, len, passphrase, &key);
    free(data);
    if (loaded == skrMismatch)
        return end(FALSE, RC_KEY_MISMATCH, "the halves of the key do not belong together");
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

// ---- what the process asks Windows and the C library for (TC573_WATCH): the import table of the client points here
static char g_watch[MAX_PATH];

static void touched(const char* what, const char* name)
{
    DWORD written;
    char line[1200];
    int n = _snprintf_s(line, _TRUNCATE, "%s %s\r\n", what, name != NULL ? name : "-");
    HANDLE f = CreateFileA(g_watch, FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_ALWAYS, 0, NULL);
    if (f == INVALID_HANDLE_VALUE)
        return;
    WriteFile(f, line, n > 0 ? n : (DWORD)strlen(line), &written, NULL);
    CloseHandle(f);
}

static void touched_w(const char* what, const wchar_t* name)
{
    char text[1000] = "-";
    if (name != NULL)
        WideCharToMultiByte(CP_UTF8, 0, name, -1, text, sizeof(text), NULL, NULL);
    touched(what, text);
}

static void* g_real[16]; // as the table had them: a call by name would come back here
static FILE* w_fopen(const char* name, const char* mode) { touched("fopen", name); return ((decltype(&fopen))g_real[0])(name, mode); }
static FILE* w_wfopen(const wchar_t* name, const wchar_t* mode) { touched_w("_wfopen", name); return ((decltype(&_wfopen))g_real[1])(name, mode); }
static int w_open(const char* name, int flags, int mode) { touched("_open", name); return ((int (*)(const char*, int, int))g_real[2])(name, flags, mode); }
static int w_stat(const char* name, struct _stat64i32* s) { touched("_stat", name); return ((decltype(&_stat64i32))g_real[3])(name, s); }
static int w_access(const char* name, int mode) { touched("_access", name); return ((decltype(&_access))g_real[4])(name, mode); }
static int w_mkdir(const char* name) { touched("_mkdir", name); return ((decltype(&_mkdir))g_real[5])(name); }
static char* w_getenv(const char* name) { touched("getenv", name); return ((decltype(&getenv))g_real[6])(name); }
static wchar_t* w_wgetenv(const wchar_t* name) { touched_w("_wgetenv", name); return ((decltype(&_wgetenv))g_real[7])(name); }
static HANDLE WINAPI w_CreateFileW(LPCWSTR n, DWORD a, DWORD s, LPSECURITY_ATTRIBUTES p, DWORD c, DWORD f, HANDLE t) { touched_w("CreateFileW", n); return ((decltype(&CreateFileW))g_real[8])(n, a, s, p, c, f, t); }
static DWORD WINAPI w_EnvW(LPCWSTR n, LPWSTR v, DWORD s) { touched_w("GetEnvironmentVariableW", n); return ((decltype(&GetEnvironmentVariableW))g_real[9])(n, v, s); }
static DWORD WINAPI w_EnvA(LPCSTR n, LPSTR v, DWORD s) { touched("GetEnvironmentVariableA", n); return ((decltype(&GetEnvironmentVariableA))g_real[10])(n, v, s); }
static BOOL WINAPI w_Folder(HWND h, LPSTR p, int c, BOOL m) { touched("SHGetSpecialFolderPathA", NULL); return ((decltype(&SHGetSpecialFolderPathA))g_real[11])(h, p, c, m); }
static BOOL WINAPI w_User(LPSTR b, LPDWORD s) { touched("GetUserNameA", NULL); return ((decltype(&GetUserNameA))g_real[12])(b, s); }
static HANDLE WINAPI w_Find(LPCWSTR n, LPWIN32_FIND_DATAW d) { touched_w("FindFirstFileW", n); return ((decltype(&FindFirstFileW))g_real[13])(n, d); }
static LSTATUS WINAPI w_RegA(HKEY k, LPCSTR n, DWORD o, REGSAM s, PHKEY r) { touched("RegOpenKeyExA", n); return ((decltype(&RegOpenKeyExA))g_real[14])(k, n, o, s, r); }
static LSTATUS WINAPI w_RegW(HKEY k, LPCWSTR n, DWORD o, REGSAM s, PHKEY r) { touched_w("RegOpenKeyExW", n); return ((decltype(&RegOpenKeyExW))g_real[15])(k, n, o, s, r); }

static void watch()
{
    static const struct
    {
        const char* name;
        void* mine;
    } list[] = {{"fopen", w_fopen}, {"_wfopen", w_wfopen}, {"_open", w_open}, {"_stat64i32", w_stat}, {"_access", w_access}, {"_mkdir", w_mkdir}, {"getenv", w_getenv}, {"_wgetenv", w_wgetenv}, {"CreateFileW", w_CreateFileW}, {"GetEnvironmentVariableW", w_EnvW}, {"GetEnvironmentVariableA", w_EnvA}, {"SHGetSpecialFolderPathA", w_Folder}, {"GetUserNameA", w_User}, {"FindFirstFileW", w_Find}, {"RegOpenKeyExA", w_RegA}, {"RegOpenKeyExW", w_RegW}};
    if (GetEnvironmentVariableA("TC573_WATCH", g_watch, sizeof(g_watch)) == 0)
        return;
    BYTE* base = (BYTE*)GetModuleHandleW(NULL);
    IMAGE_NT_HEADERS* nt = (IMAGE_NT_HEADERS*)(base + ((IMAGE_DOS_HEADER*)base)->e_lfanew);
    IMAGE_IMPORT_DESCRIPTOR* dll = (IMAGE_IMPORT_DESCRIPTOR*)(base + nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT].VirtualAddress);
    for (; dll->Name != 0; dll++)
    {
        IMAGE_THUNK_DATA* name = (IMAGE_THUNK_DATA*)(base + dll->OriginalFirstThunk);
        IMAGE_THUNK_DATA* slot = (IMAGE_THUNK_DATA*)(base + dll->FirstThunk);
        for (; name->u1.AddressOfData != 0; name++, slot++)
        {
            if (IMAGE_SNAP_BY_ORDINAL(name->u1.Ordinal))
                continue;
            const char* text = (const char*)((IMAGE_IMPORT_BY_NAME*)(base + name->u1.AddressOfData))->Name;
            for (int i = 0; i < _countof(list); i++)
            {
                DWORD old;
                if (strcmp(text, list[i].name) == 0 && VirtualProtect(slot, sizeof(*slot), PAGE_READWRITE, &old))
                {
                    printf("WATCH %s\n", text);
                    g_real[i] = (void*)slot->u1.Function;
                    slot->u1.Function = (ULONGLONG)list[i].mine;
                    VirtualProtect(slot, sizeof(*slot), old, &old);
                }
            }
        }
    }
}

int main(int argc, char** argv)
{
    setvbuf(stdout, NULL, _IONBF, 0);
    watch();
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
    static const char* const operations[] = {"handshake", "login", "login-questions", "list", "kbdint", "key", "readlink", "realpath", "symlink", "stat",
                                             "mkdir", "mkdir-twice", "mkdir-many", "rename", "readdir", "read", "download", "upload", "download-upload"};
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
    if (!strcmp(op, "upload") || !strncmp(op, "download", 8))
    {
        int size = 2048; // the sends of the client itself have to wait
        setsockopt(s, SOL_SOCKET, SO_SNDBUF, (char*)&size, sizeof(size));
        setsockopt(s, SOL_SOCKET, SO_RCVBUF, (char*)&size, sizeof(size));
    }

    char macs[300];
    CSshLink::CParams params;
    memset(&params, 0, sizeof(params));
    params.Socket = s;
    params.TimeoutMs = strstr(options, "timeout=") ? atoi(strstr(options, "timeout=") + 8) : TIMEOUT_MS;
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
    if (strstr(options, "key-memory="))
        g_keyRefuse = atoi(strstr(options, "key-memory=") + 11);
    if (strstr(options, "key-openssl-memory="))
        g_keyOsslRefuse = atoi(strstr(options, "key-openssl-memory=") + 19);
    g_wipes = strstr(options, "wipes") != NULL;
    char secrets[8000];
    if (GetEnvironmentVariableA("TC575_SECRETS", secrets, sizeof(secrets)) != 0)
        for (const char* p = secrets; *p != 0 && g_secretCount < _countof(g_secrets); p += *p == ',')
        {
            size_t* size = &g_secrets[g_secretCount].Size;
            unsigned value;
            while (*p != 0 && *p != ',' && *size < sizeof(g_secrets[0].Bytes) && sscanf(p, "%2x", &value) == 1)
            {
                g_secrets[g_secretCount].Bytes[(*size)++] = (unsigned char)value;
                p += 2;
            }
            g_secretCount++;
        }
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
    if (ok && strstr(options, "rekey-data="))
    {
        uint64_t bytes = atoi(strstr(options, "rekey-data=") + 11);
        ssh_options_set(g_link.Session, SSH_OPTIONS_REKEY_DATA, &bytes);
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
        {
            CSshLoginResult result = g_link.LoginPassword("tctest", "tandem123");
            if (g_link.PasswordExpired())
                printf("EXPIRED\n");
            ok = strcmp(op, "login-questions") == 0 && result == slrRefused ? questions() : login_end(result);
        }
        if (ok && strcmp(op, "list") != 0 && strcmp(op, "kbdint") != 0 && strcmp(op, "key") != 0 &&
            strncmp(op, "login", 5) != 0)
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
                g_time = strstr(options, "time") != NULL && strstr(options, "timeout") == NULL;
                g_keeps = strstr(options, "keeps") != NULL;
                if (strstr(options, "up="))
                    g_up = atoi(strstr(options, "up=") + 3);
                g_now = strstr(options, "now") != NULL;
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
    TerminateProcess(GetCurrentProcess(), (g_badFrees || g_liveCount || g_bigBlocks || g_osslLive || g_secretsSeen || !crt) ? 1 : 0);
    return 1;
}

// SPDX-FileCopyrightText: 2027 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

// ****************************************************************************
// link_load - many connections of the plug-in's own connection layer (..\sshlink.cpp) at the same time, against a
// real server (feature 573).
//
//   link_load <port> <mode> <threads> <rounds> <kB> [key file [passphrase]]
//
//   connect   every round: a new connection, the key exchange, the host key; nothing else
//   work      every round: a new connection, the login with every step the server wants (key, password, questions),
//             a file of <kB> written, read back and compared, the folder listed, the file renamed and deleted
//   stop      as work, but the user "stops" at a random moment, or the link is closed with everything open
//   speed     one connection per thread: <kB> written and read <rounds> times, MB/s of each direction
//
// The server is 127.0.0.1, the user tctest / tandem123. Prints the result and, at the end, whether the heap is sound
// and every block was freed (Debug). Exit: 0 = everything as it should be.
// ****************************************************************************

#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <crtdbg.h>
#include <process.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <libssh/libssh.h>
#include <openssl/crypto.h>

#include "../sshlink.h"
#include "../sshkey.h"

static int g_port, g_threads, g_rounds, g_kB;
static const char* g_mode;
static const char* g_keyFile;
static const char* g_passphrase;
static volatile LONG g_done, g_bad, g_stopped, g_ahead;
static CRITICAL_SECTION g_print;
static double g_up, g_down; // seconds of all threads

struct CWorker
{
    int Number;
    unsigned Random;
    ULONGLONG StopAt; // 0 = never
    unsigned char* Data;
    unsigned char* Back;
    char Agreed[300];

    unsigned Next(unsigned below)
    {
        Random = Random * 1103515245 + 12345;
        return (Random >> 8) % below;
    }
};

static BOOL stopped(void* context)
{
    CWorker* w = (CWorker*)context;
    return w->StopAt != 0 && GetTickCount64() >= w->StopAt;
}

static BOOL bad(CWorker* w, CSshLink* link, const char* step)
{
    if (link->GetError() == sleCancelled || w->StopAt != 0)
    {
        InterlockedIncrement(&g_stopped);
        return FALSE;
    }
    InterlockedIncrement(&g_bad);
    EnterCriticalSection(&g_print);
    printf("FAIL thread %d, %s: %d, status %lu, %s\n", w->Number, step, link->GetError(), link->GetStatus(), link->GetErrorText());
    LeaveCriticalSection(&g_print);
    return FALSE;
}

static BOOL login(CWorker* w, CSshLink* link)
{
    CSshLoginResult got = link->LoginStart("tctest");
    BOOL keyDone = g_keyFile == NULL;
    for (int step = 0; step < 8 && (got == slrRefused || got == slrPartial); step++)
    {
        int methods = link->GetLoginMethods();
        if (!keyDone && (methods & SSH_LOGIN_KEY))
        {
            keyDone = TRUE;
            char data[20000];
            FILE* f = fopen(g_keyFile, "rb");
            int size = f == NULL ? 0 : (int)fread(data, 1, sizeof(data), f);
            if (f != NULL)
                fclose(f);
            ssh_key_struct* key = NULL;
            if (SshLoadKey(data, size, g_passphrase, &key) != skrOk)
                return bad(w, link, "the key file");
            got = link->LoginKey("tctest", key, NULL);
            SshFreeKey(key);
        }
        else if (methods & SSH_LOGIN_PASSWORD)
            got = link->LoginPassword("tctest", "tandem123");
        else if (methods & SSH_LOGIN_QUESTIONS)
        {
            got = link->LoginQuestions("tctest");
            while (got == slrQuestions)
            {
                for (int i = 0; i < link->GetQuestionCount(); i++)
                    link->SetAnswer(i, "tandem123");
                got = link->SendAnswers();
            }
        }
        else
            break;
    }
    return got == slrOk || bad(w, link, "the login");
}

static BOOL transfer(CWorker* w, CSshLink* link, const char* name, double* up, double* down)
{
    LARGE_INTEGER f, a, b, c;
    QueryPerformanceFrequency(&f);
    QueryPerformanceCounter(&a);
    int size = g_kB * 1024;
    CSftpFile* file;
    if (link->Open(name, SFTP_OPEN_WRITE | SFTP_OPEN_CREATE | SFTP_OPEN_TRUNCATE, 0644, &file) != sleNone)
        return bad(w, link, "open for writing");
    for (int at = 0; at < size;)
    {
        int part = min(size - at, 256 * 1024); // as the copy loop of the plug-in
        if (stopped(w) || link->Write(file, w->Data + at, part) != part) // the program asks between the parts too
        {
            if (w->Next(2)) // else the link frees it
                link->CloseFile(file);
            return bad(w, link, "write");
        }
        at += part;
    }
    if (link->CloseFile(file) != sleNone)
        return bad(w, link, "close after writing");
    QueryPerformanceCounter(&b);
    if (link->Open(name, SFTP_OPEN_READ, 0, &file) != sleNone)
        return bad(w, link, "open for reading");
    int got = 0, n;
    while (!stopped(w) && got < size + 1 && (n = link->Read(file, w->Back + got, min(size + 1 - got, 256 * 1024))) > 0)
        got += n;
    if (link->GetError() != sleNone || got != size || memcmp(w->Data, w->Back, size) != 0)
        return bad(w, link, got == size ? "the data read are other data" : "read");
    if (link->CloseFile(file) != sleNone)
        return bad(w, link, "close after reading");
    QueryPerformanceCounter(&c);
    *up += (double)(b.QuadPart - a.QuadPart) / f.QuadPart;
    *down += (double)(c.QuadPart - b.QuadPart) / f.QuadPart;
    return TRUE;
}

static BOOL listed(CWorker* w, CSshLink* link, const char* wanted)
{
    CSftpFile* dir;
    char name[600], line[600];
    CSftpAttrs attrs;
    if (link->Open(".", SFTP_OPEN_DIRECTORY, 0, &dir) != sleNone)
        return bad(w, link, "open the folder");
    int n, found = 0;
    while ((n = link->ReadDir(dir, name, sizeof(name), line, sizeof(line), &attrs)) == 1)
        found += strcmp(name, wanted) == 0 && attrs.filesize == (unsigned)g_kB * 1024;
    if (n != 0 || link->CloseFile(dir) != sleNone)
        return bad(w, link, "list");
    return found == 1 || bad(w, link, "the file is not in the listing");
}

static BOOL work(CWorker* w, CSshLink* link, int round)
{
    char name[100], other[100];
    sprintf_s(name, "load-%d-%d-%d.bin", (int)GetCurrentProcessId(), w->Number, round);
    sprintf_s(other, "%s.renamed", name);
    double up = 0, down = 0;
    for (int i = 0; i < g_kB * 1024; i += 1 + w->Next(50))
        w->Data[i] = (unsigned char)w->Next(256);
    int speed = !strcmp(g_mode, "speed");
    for (int i = 0; i < (speed ? g_rounds : 1); i++)
        if (!transfer(w, link, name, &up, &down))
            return FALSE;
    EnterCriticalSection(&g_print);
    g_up += up;
    g_down += down;
    LeaveCriticalSection(&g_print);
    return listed(w, link, name) && (link->Rename(name, other) == sleNone || bad(w, link, "rename")) &&
           (link->Unlink(other) == sleNone || bad(w, link, "delete"));
}

static unsigned __stdcall thread(void* context)
{
    CWorker* w = (CWorker*)context;
    int speed = !strcmp(g_mode, "speed"), stop = !strcmp(g_mode, "stop");
    for (int round = 0; round < (speed ? 1 : g_rounds); round++)
    {
        sockaddr_in a;
        memset(&a, 0, sizeof(a));
        a.sin_family = AF_INET;
        a.sin_port = htons((u_short)g_port);
        a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        SOCKET s = socket(AF_INET, SOCK_STREAM, 0);
        if (connect(s, (sockaddr*)&a, sizeof(a)) != 0)
        {
            InterlockedIncrement(&g_bad);
            printf("FAIL thread %d: no connection (%d)\n", w->Number, WSAGetLastError());
            closesocket(s);
            continue;
        }
        u_long on = 1;
        ioctlsocket(s, FIONBIO, &on);
        CSshLink::CParams params;
        memset(&params, 0, sizeof(params));
        params.Socket = s;
        params.TimeoutMs = 30000;
        params.Stop = stopped;
        params.StopContext = w;
        w->StopAt = stop ? GetTickCount64() + 1 + w->Next(700) : 0;
        CSshLink link;
        unsigned char hash[32];
        const char* type;
        char* key = NULL;
        BOOL ok = (link.Connect(&params) || bad(w, &link, "the key exchange")) &&
                  (link.GetHostKey(&key, hash, &type) || bad(w, &link, "the host key"));
        free(key);
        if (ok)
        {
            link.GetAgreed(w->Agreed, sizeof(w->Agreed));
            if (strcmp(g_mode, "connect") != 0)
                ok = login(w, &link) && (link.StartSftp() == sleNone || bad(w, &link, "SFTP")) && work(w, &link, round);
        }
        link.Close();
        if (ok)
            InterlockedIncrement(&g_done);
    }
    OPENSSL_thread_stop(); // as the threads of the plug-in
    return 0;
}

int main(int argc, char** argv)
{
    if (argc < 6)
    {
        printf("usage: link_load port connect|work|stop|speed threads rounds kB [keyfile [passphrase]]\n");
        return 2;
    }
    g_port = atoi(argv[1]);
    g_mode = argv[2];
    g_threads = min(max(atoi(argv[3]), 1), 60);
    g_rounds = atoi(argv[4]);
    g_kB = atoi(argv[5]);
    g_keyFile = argc > 6 ? argv[6] : NULL;
    g_passphrase = argc > 7 ? argv[7] : NULL;
    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX);
    _set_error_mode(_OUT_TO_STDERR);
    for (int i = 0; i < _CRT_ERRCNT; i++)
    {
        _CrtSetReportMode(i, _CRTDBG_MODE_FILE);
        _CrtSetReportFile(i, _CRTDBG_FILE_STDOUT);
    }
    InitializeCriticalSection(&g_print);
    WSADATA wsa;
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0 || OPENSSL_init_crypto(0, NULL) != 1)
        return 2;
    CWorker* workers = (CWorker*)calloc(g_threads, sizeof(CWorker));
    HANDLE handles[60];
    for (int i = 0; i < g_threads; i++)
    {
        workers[i].Number = i;
        workers[i].Random = 1000 * i + 7;
        workers[i].Data = (unsigned char*)calloc(g_kB + 1, 1024);
        workers[i].Back = (unsigned char*)malloc((g_kB + 1) * 1024);
    }

#ifdef _DEBUG
    _CrtMemState before, after, difference;
    _CrtMemCheckpoint(&before);
#endif
    if (ssh_init() != 0)
        return 2;
    DWORD t0 = GetTickCount();
    for (int i = 0; i < g_threads; i++)
        handles[i] = (HANDLE)_beginthreadex(NULL, 0, thread, &workers[i], 0, NULL);
    WaitForMultipleObjects(g_threads, handles, TRUE, INFINITE);
    DWORD ms = GetTickCount() - t0;
    for (int i = 0; i < g_threads; i++)
        CloseHandle(handles[i]);
    ssh_finalize();

    printf("AGREED %s\n", workers[0].Agreed);
    printf("%s: %ld rounds done, %ld stopped, %ld failed, %lu ms\n", g_mode, g_done, g_stopped, g_bad, ms);
    if (!strcmp(g_mode, "speed") && g_up > 0 && g_down > 0)
        printf("SPEED up %.1f MB/s, down %.1f MB/s\n", g_kB / 1024.0 * g_rounds * g_threads / g_up,
               g_kB / 1024.0 * g_rounds * g_threads / g_down);
    BOOL leak = FALSE, sound = TRUE;
#ifdef _DEBUG
    OPENSSL_cleanup(); // it keeps what it made for itself until here
    _CrtMemCheckpoint(&after);
    // OpenSSL made blocks before the first checkpoint and has freed them now, so only a growth counts
    leak = _CrtMemDifference(&difference, &before, &after) && (long long)difference.lCounts[_NORMAL_BLOCK] > 0;
    sound = _CrtCheckMemory();
    printf("HEAP %s, %lld blocks more than at the start\n", sound ? "sound" : "DAMAGED", (long long)difference.lCounts[_NORMAL_BLOCK]);
    if (leak)
        _CrtMemDumpAllObjectsSince(&before);
#endif
    fflush(stdout);
    TerminateProcess(GetCurrentProcess(), g_bad != 0 || leak || !sound);
    return 1;
}

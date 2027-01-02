// SPDX-FileCopyrightText: 2027 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

// See sshlink.h. Compiled without the precompiled header of the plug-in: the test programs take this file as it is.

#include <winsock2.h>
#include <ws2tcpip.h>
#include <mstcpip.h>
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <libssh/libssh.h>
#include <libssh/callbacks.h>

#include "sshalgs.h"
#include "sshlink.h"

#include "../../common/salnocpcalls.h" // the last one

// of the library, not in its public headers (libssh/channels.h, libssh/pki.h)
extern "C" int ssh_global_request(ssh_session session, const char* request, ssh_buffer buffer, int reply);
extern "C" int ssh_handle_packets(ssh_session session, int timeout);
extern "C" const char* ssh_key_get_signature_algorithm(ssh_session session, enum ssh_keytypes_e type);
extern "C" void ssh_reset_error(void* session);

// The memory of the library (src\common\dep\libssh\vcxproj\tc_libssh_memory.c): wiped when it is freed, and the test
// programs put their own functions there, so they watch over this file too.
extern "C" void* tc_libssh_malloc(size_t size);
extern "C" void* tc_libssh_realloc(void* block, size_t size);
extern "C" void tc_libssh_free(void* block);

enum
{
    FXP_INIT = 1,
    FXP_VERSION = 2,
    FXP_OPEN = 3,
    FXP_CLOSE = 4,
    FXP_READ = 5,
    FXP_WRITE = 6,
    FXP_LSTAT = 7,
    FXP_SETSTAT = 9,
    FXP_FSETSTAT = 10,
    FXP_OPENDIR = 11,
    FXP_READDIR = 12,
    FXP_REMOVE = 13,
    FXP_MKDIR = 14,
    FXP_RMDIR = 15,
    FXP_REALPATH = 16,
    FXP_STAT = 17,
    FXP_RENAME = 18,
    FXP_READLINK = 19,
    FXP_SYMLINK = 20,
    FXP_STATUS = 101,
    FXP_HANDLE = 102,
    FXP_DATA = 103,
    FXP_NAME = 104,
    FXP_ATTRS = 105,
    FXP_EXTENDED = 200,
};

#define MAX_ANSWER (256 * 1024 + 1024) // no answer of a server is longer
#define MAX_FORGOTTEN 4096              // requests nobody waits for any more; one file leaves 56 at most
#define DATA_SIZE 32000                // of one read or write: with its header it fits one packet of SSH
#define AHEAD_MIN 2                    // data requests on their way at once: the number follows the speed of the line, see NoteSpeed
#define AHEAD_START 2
#define AHEAD_MAX 56 // 1.8 MB, less than the window of a channel (2 MB)
#define FILL_TIME 20 // ms, how long a read goes on after the first data to fill the buffer
#define TAKEN_POLL 50        // ms between two questions to Windows how much the server has taken
#define ONE_MESSAGE 33000    // so much one message of SSH brings at most: an answer of DATA_SIZE, or a part of a longer one
#define TAKEN_MOST (4 * DATA_SIZE) // so much counts because the server has taken it, until it confirms a write
#define NAME_MOST (16 * 1024) // what counts of an answer with one name
#define ENTRY_MOST 4096       // ... and of one with many, for each of them
#define OTHER_MOST 4096       // ... and of any other answer

static DWORD GetNumber(const BYTE* p)
{
    return (DWORD)p[0] << 24 | (DWORD)p[1] << 16 | (DWORD)p[2] << 8 | p[3];
}

// ---------------------------------------------------------------------------
// one SFTP message that is being made
// ---------------------------------------------------------------------------

class CSftpOut
{
public:
    BYTE* Data;
    int Length;
    BOOL Good; // FALSE = no memory

    // room for 'extra' bytes besides the fixed parts is asked for at once
    CSftpOut(int type, size_t extra = 0)
    {
        Size = 64 + extra;
        Data = (BYTE*)tc_libssh_malloc(Size);
        Length = 9; // length, type, request number: filled by Finish
        Good = Data != NULL;
        if (Good)
            Data[4] = (BYTE)type;
    }
    ~CSftpOut() { tc_libssh_free(Data); }

    static void Put(BYTE* at, DWORD value)
    {
        for (int i = 0; i < 4; i++)
            at[i] = (BYTE)((value >> (24 - 8 * i)) & 0xFF); // (masked: the Debug build checks such a conversion)
    }

    void Number(DWORD value)
    {
        BYTE b[4];
        Put(b, value);
        Bytes(b, 4);
    }
    void Number64(unsigned __int64 value)
    {
        Number((DWORD)(value >> 32));
        Number((DWORD)(value & 0xFFFFFFFF));
    }
    void String(const void* data, size_t size)
    {
        Number((DWORD)size);
        Bytes(data, size);
    }
    void Text(const char* text) { String(text, strlen(text)); }
    void Attrs(const CSftpAttrs* a)
    {
        Number(a->flags);
        if (a->flags & SFTP_ATTR_SIZE)
            Number64(a->filesize);
        if (a->flags & SFTP_ATTR_UIDGID)
        {
            Number(a->uid);
            Number(a->gid);
        }
        if (a->flags & SFTP_ATTR_PERMISSIONS)
            Number(a->permissions);
        if (a->flags & SFTP_ATTR_ACMODTIME)
        {
            Number(a->atime);
            Number(a->mtime);
        }
    }
    // 'id' < 0: a message without a number (INIT)
    void Finish(__int64 id)
    {
        if (!Good)
            return;
        if (id < 0)
        {
            memmove(Data + 5, Data + 9, Length - 9);
            Length -= 4;
        }
        Put(Data, (DWORD)(Length - 4));
        if (id >= 0)
            Put(Data + 5, (DWORD)id);
    }

private:
    size_t Size;

    void Bytes(const void* data, size_t size)
    {
        if (!Good)
            return;
        if (size > Size - Length)
        {
            size_t newSize = Length + size + 256;
            BYTE* d = (BYTE*)tc_libssh_realloc(Data, newSize);
            if (d == NULL)
            {
                Good = FALSE;
                return;
            }
            Data = d;
            Size = newSize;
        }
        memcpy(Data + Length, data, size);
        Length += (int)size;
    }

    CSftpOut(const CSftpOut&);
    CSftpOut& operator=(const CSftpOut&);
};

// ---------------------------------------------------------------------------
// one answer that is being read; Good = FALSE once it was shorter than it says
// ---------------------------------------------------------------------------

struct CSftpIn
{
    const BYTE* P;
    DWORD Left;
    BOOL Good;

    CSftpIn(const BYTE* data, DWORD size)
    {
        P = data;
        Left = size;
        Good = TRUE;
    }
    const BYTE* Bytes(DWORD size)
    {
        if (!Good || size > Left)
        {
            Good = FALSE;
            return NULL;
        }
        const BYTE* p = P;
        P += size;
        Left -= size;
        return p;
    }
    DWORD Number()
    {
        const BYTE* p = Bytes(4);
        return p != NULL ? GetNumber(p) : 0;
    }
    unsigned __int64 Number64()
    {
        unsigned __int64 high = Number();
        return high << 32 | Number();
    }
    const BYTE* String(DWORD* size)
    {
        *size = Number();
        const BYTE* p = Bytes(*size);
        if (p == NULL)
            *size = 0;
        return p;
    }
    void Attrs(CSftpAttrs* a)
    {
        memset(a, 0, sizeof(*a));
        DWORD flags = Number();
        if (flags & SFTP_ATTR_SIZE)
            a->filesize = Number64();
        if (flags & SFTP_ATTR_UIDGID)
        {
            a->uid = Number();
            a->gid = Number();
        }
        if (flags & SFTP_ATTR_PERMISSIONS)
            a->permissions = Number();
        if (flags & SFTP_ATTR_ACMODTIME)
        {
            a->atime = Number();
            a->mtime = Number();
        }
        if (flags & 0x80000000) // values only some servers know, each a name and a text
        {
            DWORD size;
            for (DWORD count = Number(); Good && count > 0; count--)
            {
                String(&size);
                String(&size);
            }
        }
        a->flags = flags & (SFTP_ATTR_SIZE | SFTP_ATTR_UIDGID | SFTP_ATTR_PERMISSIONS | SFTP_ATTR_ACMODTIME);
    }
};

// A request lives in CSshLink::Waiting until its answer comes. Who asked owns it from then on; a request nobody wants
// any more (Forgotten) is freed when its answer comes, or with the link.
struct CSftpRequest
{
    DWORD Id;
    int Type;
    BOOL Forgotten;
    unsigned __int64 Offset; // of a data request
    int Size;                // ... of its data
    ULONGLONG SentAt;
    BYTE* Answer; // without the length; NULL = on its way
    DWORD AnswerSize;
    int Used; // bytes of the data given to the caller already
    CSftpRequest* NextWaiting;
    CSftpRequest* NextOfFile;
};

struct CSftpFile
{
    BYTE Handle[256]; // the protocol allows no longer one
    int HandleSize;
    BOOL IsDirectory;
    unsigned __int64 Offset; // of the next data request
    BOOL AtEnd;              // the server said so
    CSftpRequest* First;     // the data requests, by offset; of a folder the answer with the names that is being read
    CSftpRequest* Last;
    int Count;          // of these
    int Ramp;           // how many this file may have on its way: a small file is not asked for fifty times
    CSftpIn* Names;     // of a folder: the rest of First->Answer
    DWORD NamesLeft;    // the names in it
    DWORD Entries;      // what the server has listed so far, also what is not given to the caller
    unsigned __int64 EntryBytes;
    BOOL HasTime;       // SetTime
    unsigned long Time;
    ULONGLONG WaitMs;   // see CSshLink::Crumbs
    unsigned __int64 WaitBytes;
    int WriteError;     // what came back for a write already told as done
    unsigned long WriteStatus;
    CSftpFile* Next;
};

static void FreeRequest(CSftpRequest* r)
{
    if (r != NULL)
    {
        tc_libssh_free(r->Answer);
        tc_libssh_free(r);
    }
}

// ---------------------------------------------------------------------------
// the link
// ---------------------------------------------------------------------------

CSshLink::CSshLink()
{
    Session = NULL;
    Channel = NULL;
    Ready = FALSE;
    Socket = INVALID_SOCKET;
    Waited = FALSE;
    memset(&Params, 0, sizeof(Params));
    Dead = TRUE; // until Connect
    PosixRenameKnown = FALSE;
    Expired = FALSE;
    TimeNotSet = FALSE;
    BadNames = 0;
    BadName[0] = 0;
    LookedAt = WaitMs = 0;
    LineAt = WaitBytes = 0;
    WaitFile = NULL;
    memset(Line, 0, sizeof(Line));
    ClearStream();
    Error = sleNone;
    ErrorText[0] = 0;
    Status = 0;
    Started = Deadline = 0;
    Progress = 0;
    StopSeen = StopAsked = AnswerAt = 0;
    StopReason = sleNone;
    NextId = 1;
    Waiting = NULL;
    ForgottenCount = 0;
    Files = NULL;
    Ahead = AHEAD_START;
    BestAnswer = MAXDWORD;
    KeepaliveAt = 0;
    Written = NULL;
    WrittenContext = NULL;
    Callbacks = NULL;
}

BOOL CSshLink::Stopping()
{
    ULONGLONG now = GetTickCount64();
    if (Params.Stop != NULL && now - StopAsked >= STOP_POLL)
    {
        StopAsked = now;
        if (!Params.Stop(Params.StopContext))
            StopSeen = 0;
        else if (StopSeen == 0)
            StopSeen = now;
    }
    return StopSeen != 0;
}

// 'size' bytes the call wanted have come, or were taken by the server
void CSshLink::Brought(unsigned __int64 size)
{
    WaitBytes += size;
    if (WaitFile != NULL)
        WaitFile->WaitBytes = WaitBytes;
}

void CSshLink::ClearStream()
{
    memset(Raw, 0, sizeof(Raw));
    memset(Payload, 0, sizeof(Payload));
    TakenKnown = FALSE;
    TakenBase = TakenAt = 0;
    TakenAskedAt = 0;
    TakenData = DataSent = DataEnd = 0;
    NotData = 0;
    Held = FALSE;
    TakenCounted = 0;
    MessagesIn = MessageAt = 0;
    Here = 0;
    AnswerLength = AnswerMay = 0;
}

// feature 576: how many bytes the other side has confirmed on this socket since it was connected ('sent': or has still to)
static BOOL AskTaken(SOCKET socket, unsigned __int64* bytes, BOOL sent = FALSE)
{
    DWORD version = 0, size;
    TCP_INFO_v0 info;
    if (socket == INVALID_SOCKET ||
        WSAIoctl(socket, SIO_TCP_INFO, &version, sizeof(version), &info, sizeof(info), &size, NULL, NULL) != 0 || size < sizeof(info))
        return FALSE;
    unsigned __int64 open = (unsigned __int64)(sent ? 0 : info.BytesInFlight) + info.BytesRetrans; // (what was sent twice is in BytesOut twice)
    *bytes = info.BytesOut > open ? info.BytesOut - open : 0;
    return TRUE;
}

// Windows takes 32 kB at once from us and is silent until they have left: on a slow line nothing seems to happen for seconds,
// and the answers come later still. So Windows is asked what the server has taken. That is a sign of life, and while writes
// are not answered their data count as brought - up to TAKEN_MOST since the last answer to one, else a server that takes
// everything and confirms nothing would hold an upload for hours. In doubt it counts: a healthy slow line comes before a
// server that wastes time, which the user can stop at any moment.
void CSshLink::LookAtTaken(ULONGLONG now)
{
    if (!Ready || !TakenKnown || now - TakenAskedAt < TAKEN_POLL)
        return;
    TakenAskedAt = now;
    // where the last data of the channel end: what lies behind (our answers to messages without content) is no sign of life.
    // While the library still holds some of them, the difference is smaller than it was; the end moves once more when they have left
    // (during a renewal of the keys nothing follows that would move it)
    __int64 notData = (__int64)(Line[1] - Payload[1]);
    if (Payload[1] != DataSent || notData < NotData || Held)
        DataEnd = Line[1];
    Held = notData < NotData;
    DataSent = Payload[1];
    NotData = max(NotData, notData);
    unsigned __int64 taken;
    if (TakenAt >= DataEnd || !AskTaken(ssh_get_fd(Session), &taken) || taken <= TakenBase)
        return;
    taken = min(taken - TakenBase, DataEnd);
    if (taken <= TakenAt)
        return;
    Deadline = now + Params.TimeoutMs;
    TakenAt = taken;
    __int64 data = (__int64)taken - NotData; // the data of the channel in it, or less
    if (data <= (__int64)TakenData)
        return;
    CSftpRequest* r = Waiting;
    while (r != NULL && r->Type != FXP_WRITE)
        r = r->NextWaiting;
    if (WaitFile != NULL && r != NULL)
    {
        DWORD counts = (DWORD)min((unsigned __int64)data - TakenData, (unsigned __int64)(TAKEN_MOST - TakenCounted));
        TakenCounted += counts;
        Brought(counts);
    }
    TakenData = (unsigned __int64)data;
}

// What has come and cannot be judged yet: a message that is not whole, and what lies in the channel unread. At most what the
// requests for data that are open may bring.
unsigned __int64 CSshLink::UnderWay()
{
    unsigned __int64 may = AnswerMay;
    for (CSftpRequest* r = Waiting; r != NULL && may < ONE_MESSAGE; r = r->NextWaiting)
        if (r->Type == FXP_READ)
            may += r->Size;
        else if (r->Type == FXP_READDIR)
            may = ONE_MESSAGE;
    return min(min(may, ONE_MESSAGE), Line[0] - MessageAt + Here);
}

BOOL CSshLink::Crumbs(ULONGLONG now)
{
    // (a sleep, see OnWait, counts as one look: not as silence, and a computer that sleeps again and again does not wait for ever)
    WaitMs += now - LookedAt > LOOK_MOST ? LOOK_SLEEP : now - LookedAt;
    LookedAt = now;
    if (WaitFile != NULL)
        WaitFile->WaitMs = WaitMs;
    else if (!Ready) // before SFTP: whatever is on the line
        WaitBytes = Line[0] + Line[1] - LineAt;
    if (WaitMs <= (ULONGLONG)CRUMBS_AFTER * Params.TimeoutMs)
        return FALSE;
    if (WaitBytes * 1000 < CRUMBS_LEAST * WaitMs)
        // one long answer over a slow line: judged again when it is whole, then only what it has brought counts
        return (WaitBytes + UnderWay()) * 1000 < CRUMBS_LEAST * WaitMs;
    // enough has come: counted from here again, else a quick beginning would pay for hours of crumbs
    WaitMs = WaitBytes = 0;
    LineAt = Line[0] + Line[1];
    if (WaitFile != NULL)
        WaitFile->WaitMs = WaitFile->WaitBytes = 0;
    return FALSE;
}

// called by the library before it waits and at least every 100 ms while it does; not 0 = the session is over
int CSshLink::OnWait(ssh_session_struct* session, void* context)
{
    CSshLink* link = (CSshLink*)context;
    link->Waited = TRUE;
    ULONGLONG now = GetTickCount64();
    if (link->Stopping())
    {
        // The next request of a stopped operation (the close of its file) has the same time again. On a slow line the
        // answers to the data on their way come one after another: as long as they do, the connection is worth waiting
        // for, up to CANCEL_MOST. While connecting there is nothing an answer could save.
        ULONGLONG end = max(link->StopSeen, link->Started) + CANCEL_GRACE;
        if (link->AnswerAt >= link->StopSeen)
            end = max(end, min(link->AnswerAt + CANCEL_GRACE, link->StopSeen + CANCEL_MOST));
        end = min(end, link->StopSeen + CANCEL_ALL);
        if (!link->Ready || now >= end)
        {
            link->StopReason = sleCancelled;
            return 1;
        }
    }
    // feature 577: the library calls every 100 ms. A longer time between two looks is a sleep of the computer, or the program was
    // stopped: nobody has looked at the line, so that is no silence of the server, and what was left of the time-out is left still
    if (now - link->LookedAt > LOOK_MOST)
        link->Deadline += now - link->LookedAt;
    unsigned __int64 progress = ssh_get_progress(session);
    if (progress != link->Progress)
    {
        link->Progress = progress;
        link->Deadline = now + link->Params.TimeoutMs;
    }
    if (link->Raw[2] != link->MessagesIn) // a message is whole
    {
        link->MessagesIn = link->Raw[2];
        link->MessageAt = link->Line[0];
    }
    link->LookAtTaken(now);
    if (link->Crumbs(now) || now >= link->Deadline)
    {
        link->StopReason = sleTimeout;
        return 1;
    }
    return 0;
}

// the start of every public call that talks to the server; FALSE = the link is dead, its reason stays
BOOL CSshLink::Begin(CSftpFile* file)
{
    if (Dead)
        return FALSE;
    Error = sleNone;
    ErrorText[0] = 0;
    Status = 0;
    Started = GetTickCount64();
    Deadline = Started + Params.TimeoutMs;
    Progress = ssh_get_progress(Session);
    LookedAt = Started;
    LineAt = Line[0] + Line[1];
    WaitFile = file;
    WaitMs = file != NULL ? file->WaitMs : 0;
    WaitBytes = file != NULL ? file->WaitBytes : 0;
    return TRUE;
}

// a failure the link survives; always FALSE
BOOL CSshLink::Fail(int error, const char* text)
{
    Error = error;
    _snprintf_s(ErrorText, _TRUNCATE, "%s", text);
    return FALSE;
}

void CSshLink::Kill(int error, const char* text)
{
    if (Dead)
        return; // the first reason counts
    Fail(error, text);
    Status = 0;
    Dead = TRUE;
}

BOOL CSshLink::LibraryDead()
{
    return StopReason != sleNone || (ssh_get_status(Session) & (SSH_CLOSED | SSH_CLOSED_ERROR)) != 0;
}

BOOL CSshLink::LibraryFailed()
{
    // what the library calls the kinds of algorithms, and how it is said here. Its own text holds the lists of the server.
    static const struct
    {
        const char* Library;
        const char* Text;
    } kinds[] = {
        {"kex algos", "key exchange method"},
        {"server host key algo", "host key type"},
        {"encryption ", "cipher"},
        {"mac algo ", "message authentication code (MAC)"},
        {"compression algo ", "compression method"},
    };
    static const char noMatch[] = "kex error : no match for method ";

    const char* text = ssh_get_error(Session);
    if (StopReason == sleTimeout)
        Kill(sleTimeout, "The server did not answer in time");
    else if (StopReason == sleCancelled)
        Kill(sleCancelled, "Stopped by the user");
    else if (strncmp(text, noMatch, sizeof(noMatch) - 1) == 0)
    {
        const char* kind = "algorithm";
        for (int i = 0; i < _countof(kinds); i++)
            if (strncmp(text + sizeof(noMatch) - 1, kinds[i].Library, strlen(kinds[i].Library)) == 0)
                kind = kinds[i].Text;
        char buf[200];
        _snprintf_s(buf, _TRUNCATE, "The server offers no %s this program supports", kind);
        Kill(sleNoCommonMethod, buf);
    }
    else if (strstr(text, ": Out of memory") != NULL)
        Kill(sleMemory, "Not enough memory");
    else
        Kill(sleLost, text[0] != 0 && strstr(text, "No error") == NULL ? text : "The connection ended");
    return FALSE;
}

// what the server writes to the error output of its SFTP program is thrown away as it comes: nobody reads it, and it
// would use up the window of the channel
int CSshLink::OnChannelData(ssh_session_struct*, ssh_channel_struct*, void*, unsigned int size, int isStderr, void* context)
{
    if (!isStderr)
        ((CSshLink*)context)->Here = (int)size; // everything that lies there unread
    return isStderr ? (int)size : 0;
}

BOOL CSshLink::Connect(const CParams* params)
{
    Close();
    Params = *params;
    Socket = params->Socket;
    Dead = FALSE;
    Error = sleNone;
    ErrorText[0] = 0;
    StopReason = sleNone;
    StopSeen = StopAsked = AnswerAt = 0;
    Session = ssh_new();
    if (Session == NULL)
    {
        Kill(sleMemory, "Not enough memory");
        return FALSE;
    }
    BOOL on = TRUE; // a small request must not wait for the answer of the one before
    setsockopt(Socket, IPPROTO_TCP, TCP_NODELAY, (const char*)&on, sizeof(on));

    // Nothing of this computer is read: no configuration, no list of known hosts, no folder of the user. The names of
    // the server and of the user would be used for that only (and the library refuses some good ones), so they are not
    // given here; the login functions get the user.
    bool config = false;
    int noLog = SSH_LOG_NOLOG;
    const char* kex = Params.Kex != NULL ? Params.Kex : SFTP_KEX_METHODS;
    const char* macs = Params.Macs != NULL ? Params.Macs : SFTP_MACS;
    int rc = ssh_options_set(Session, SSH_OPTIONS_PROCESS_CONFIG, &config);
    rc |= ssh_options_set(Session, SSH_OPTIONS_LOG_VERBOSITY, &noLog);
    rc |= ssh_options_set(Session, SSH_OPTIONS_HOST, "server");
    rc |= ssh_options_set(Session, SSH_OPTIONS_USER, "user");
    rc |= ssh_options_set(Session, SSH_OPTIONS_SSH_DIR, "*none");
    rc |= ssh_options_set(Session, SSH_OPTIONS_KNOWNHOSTS, "*none");
    rc |= ssh_options_set(Session, SSH_OPTIONS_GLOBAL_KNOWNHOSTS, "*none");
    rc |= ssh_options_set(Session, SSH_OPTIONS_FD, &Socket);
    rc |= ssh_options_set(Session, SSH_OPTIONS_KEY_EXCHANGE, kex);
    rc |= ssh_options_set(Session, SSH_OPTIONS_CIPHERS_C_S, SFTP_CIPHERS);
    rc |= ssh_options_set(Session, SSH_OPTIONS_CIPHERS_S_C, SFTP_CIPHERS);
    rc |= ssh_options_set(Session, SSH_OPTIONS_HMAC_C_S, macs);
    rc |= ssh_options_set(Session, SSH_OPTIONS_HMAC_S_C, macs);
    rc |= ssh_options_set(Session, SSH_OPTIONS_HOSTKEYS, SFTP_HOST_KEYS);
    rc |= ssh_options_set(Session, SSH_OPTIONS_PUBLICKEY_ACCEPTED_TYPES, SFTP_LOGIN_KEYS);
    if (rc != 0) // the library would offer its own lists
        return LibraryFailed();

    ssh_set_blocking(Session, 1);
    ssh_set_wait_callback(Session, OnWait, this);
    static_assert(sizeof(ssh_counter_struct) == sizeof(Line), "Line");
    memset(Line, 0, sizeof(Line));
    ClearStream();
    ssh_set_counters(Session, (ssh_counter)Line, (ssh_counter)Raw);
    TakenKnown = AskTaken(Socket, &TakenBase, TRUE);
    Begin();
    Waited = FALSE;
    rc = ssh_connect(Session);
    if (Waited || ssh_get_fd(Session) == Socket)
    {
        // The library has the socket now, or has closed it already after an error. Exactly one of us may close it: a
        // number closed twice can be the socket of another connection by then.
        Socket = INVALID_SOCKET;
        if (rc == SSH_OK) // else ssh_disconnect() would leave it open; after an error only ssh_free() comes
        {
            ssh_options_set(Session, SSH_OPTIONS_FD, &Socket);
            ssh_reset_error(Session); // the library notes "Invalid argument"; a later failure without a text would show it
        }
    }
    // the login is asked for at once: its answer comes behind what the server announces (the signatures it knows), so
    // the first login step sees that already
    if (rc != SSH_OK || ssh_service_request(Session, "ssh-userauth") != SSH_OK)
        return LibraryFailed();
    KeepaliveAt = GetTickCount64();
    return TRUE;
}

void CSshLink::Close()
{
    while (Files != NULL)
        FreeFile(Files);
    while (Waiting != NULL)
    {
        CSftpRequest* next = Waiting->NextWaiting;
        FreeRequest(Waiting);
        Waiting = next;
    }
    ForgottenCount = 0;
    if (Session != NULL)
    {
        ssh_set_wait_callback(Session, NULL, NULL);
        ssh_set_blocking(Session, 0); // nothing below may wait
        if (Channel != NULL)
        {
            if (Callbacks != NULL)
                ssh_remove_channel_callbacks(Channel, (ssh_channel_callbacks)Callbacks);
            ssh_channel_free(Channel);
        }
        if (!Dead)
            ssh_disconnect(Session); // says goodbye
        ssh_free(Session);           // closes the socket
    }
    if (Socket != INVALID_SOCKET) // the library never took it
        closesocket(Socket);
    tc_libssh_free(Callbacks);
    Callbacks = NULL;
    Channel = NULL;
    Ready = FALSE;
    Session = NULL;
    Socket = INVALID_SOCKET;
    PosixRenameKnown = FALSE;
    Ahead = AHEAD_START;
    BestAnswer = MAXDWORD;
    Kill(sleLost, "The connection is closed");
}

BOOL CSshLink::GetHostKey(char** base64, unsigned char* sha256, const char** type)
{
    *base64 = NULL;
    if (Dead)
        return FALSE;
    ssh_key key = NULL;
    char* text = NULL;
    unsigned char* hash = NULL;
    size_t hashSize = 0;
    if (ssh_get_server_publickey(Session, &key) == SSH_OK &&
        ssh_pki_export_pubkey_base64(key, &text) == SSH_OK &&
        ssh_get_publickey_hash(key, SSH_PUBLICKEY_HASH_SHA256, &hash, &hashSize) == 0 && hashSize == 32)
    {
        *base64 = _strdup(text);
        memcpy(sha256, hash, 32);
        *type = ssh_key_type_to_char(ssh_key_type(key));
    }
    ssh_clean_pubkey_hash(&hash);
    ssh_string_free_char(text);
    ssh_key_free(key);
    return *base64 != NULL;
}

void CSshLink::GetAgreed(char* text, int textSize)
{
    text[0] = 0;
    if (Dead)
        return;
    const char* names[5] = {ssh_get_kex_algo(Session), ssh_get_cipher_out(Session), ssh_get_cipher_in(Session),
                            ssh_get_hmac_out(Session), ssh_get_hmac_in(Session)};
    for (int i = 0; i < _countof(names); i++)
        if (names[i] == NULL)
            names[i] = "?";
    _snprintf_s(text, textSize, _TRUNCATE, "kex=%s cipher=%s/%s mac=%s/%s", names[0], names[1], names[2], names[3], names[4]);
}

// ---------------------------------------------------------------------------
// the login
// ---------------------------------------------------------------------------

CSshLoginResult CSshLink::LoginAnswer(int rc)
{
    switch (rc)
    {
    case SSH_AUTH_SUCCESS:
        return slrOk;
    case SSH_AUTH_PARTIAL:
        return slrPartial;
    case SSH_AUTH_INFO:
        return slrQuestions;
    }
    // a request to change the password is a refusal too, the connection goes on: PasswordExpired()
    if (LibraryDead() || rc != SSH_AUTH_DENIED && strstr(ssh_get_error(Session), ": Out of memory") != NULL)
    {
        LibraryFailed();
        return slrFailed;
    }
    return slrRefused;
}

CSshLoginResult CSshLink::LoginStart(const char* user)
{
    return Begin() ? LoginAnswer(ssh_userauth_none(Session, user)) : slrFailed;
}

int CSshLink::GetLoginMethods()
{
    int library = Dead ? 0 : ssh_userauth_list(Session, NULL);
    return (library & SSH_AUTH_METHOD_PASSWORD ? SSH_LOGIN_PASSWORD : 0) |
           (library & SSH_AUTH_METHOD_INTERACTIVE ? SSH_LOGIN_QUESTIONS : 0) |
           (library & SSH_AUTH_METHOD_PUBLICKEY ? SSH_LOGIN_KEY : 0);
}

CSshLoginResult CSshLink::LoginPassword(const char* user, const char* password)
{
    Expired = FALSE;
    if (!Begin())
        return slrFailed;
    CSshLoginResult res = LoginAnswer(ssh_userauth_password(Session, user, password));
    Expired = res == slrRefused && ssh_userauth_password_expired(Session);
    return res;
}

CSshLoginResult CSshLink::LoginKey(const char* user, ssh_key_struct* key, BOOL* guessed)
{
    if (guessed != NULL)
        *guessed = FALSE;
    if (!Begin())
        return slrFailed;
    BOOL guess = FALSE;
    if (ssh_key_type(key) == SSH_KEYTYPE_RSA)
    {
        ssh_set_rsa_sha256(Session, 0);
        const char* algorithm = ssh_key_get_signature_algorithm(Session, SSH_KEYTYPE_RSA);
        if (algorithm == NULL || strcmp(algorithm, "ssh-rsa") == 0)
        {
            if (guessed != NULL)
                *guessed = ssh_get_sig_algs_known(Session) != 2;
            return slrSha1Only;
        }
        guess = !ssh_get_sig_algs_known(Session);
    }
    CSshLoginResult res = LoginAnswer(ssh_userauth_publickey(Session, user, key));
    if (res == slrRefused && guess && (GetLoginMethods() & SSH_LOGIN_KEY))
    {
        // the server did not say what it knows; some know only the other one
        ssh_set_rsa_sha256(Session, 1);
        Begin();
        res = LoginAnswer(ssh_userauth_publickey(Session, user, key));
        if (guessed != NULL)
            *guessed = res == slrRefused;
    }
    return res;
}

CSshLoginResult CSshLink::LoginQuestions(const char* user)
{
    return Begin() ? LoginAnswer(ssh_userauth_kbdint(Session, user, NULL)) : slrFailed;
}

CSshLoginResult CSshLink::SendAnswers()
{
    return LoginQuestions(NULL); // the library knows that it has asked; the user is not sent again
}

int CSshLink::GetQuestionCount()
{
    int count = Dead ? 0 : ssh_userauth_kbdint_getnprompts(Session);
    return max(count, 0);
}

static const char* TextOf(const char* text)
{
    return text != NULL ? text : "";
}

const char* CSshLink::GetQuestionsName()
{
    return TextOf(Dead ? NULL : ssh_userauth_kbdint_getname(Session));
}

const char* CSshLink::GetQuestionsText()
{
    return TextOf(Dead ? NULL : ssh_userauth_kbdint_getinstruction(Session));
}

const char* CSshLink::GetQuestion(int index, BOOL* echo)
{
    char e = 0;
    const char* text = Dead ? NULL : ssh_userauth_kbdint_getprompt(Session, index, &e);
    *echo = e != 0;
    return TextOf(text);
}

BOOL CSshLink::SetAnswer(int index, const char* answer)
{
    return !Dead && ssh_userauth_kbdint_setanswer(Session, index, answer) == 0;
}

// ---------------------------------------------------------------------------
// SFTP: requests and answers
// ---------------------------------------------------------------------------

// 'dataSize': of a read or write. Sends the request and puts it among the waiting ones ('request', may be NULL for INIT, gets it). FALSE = the link is dead.
BOOL CSshLink::Send(CSftpOut* out, int kind, CSftpRequest** request, int dataSize)
{
    CSftpRequest* r = NULL;
    if (ForgottenCount > MAX_FORGOTTEN) // a server that answers only what it likes would fill the memory
    {
        Kill(sleLost, "The server leaves requests without an answer");
        return FALSE;
    }
    if (request != NULL)
    {
        *request = NULL;
        r = (CSftpRequest*)tc_libssh_malloc(sizeof(CSftpRequest));
        if (r == NULL)
            out->Good = FALSE;
        else
        {
            memset(r, 0, sizeof(*r));
            r->Id = NextId++;
            r->Type = kind;
        }
    }
    out->Finish(r != NULL ? (__int64)r->Id : -1);
    if (!out->Good)
    {
        tc_libssh_free(r);
        Kill(sleMemory, "Not enough memory");
        return FALSE;
    }
    if (r != NULL)
    {
        r->Size = dataSize;
        r->SentAt = GetTickCount64();
        r->NextWaiting = Waiting;
        Waiting = r;
    }
    if (ssh_channel_write(Channel, out->Data, (uint32_t)out->Length) != out->Length)
    {
        if (!LibraryDead() && (ssh_channel_is_closed(Channel) || ssh_channel_is_eof(Channel)))
            Kill(sleLost, "The server ended SFTP");
        else
            LibraryFailed();
        return FALSE; // 'r' goes with the link
    }
    if (request != NULL)
        *request = r;
    return TRUE;
}

BOOL CSshLink::ReadAll(void* buf, int size)
{
    for (int got = 0; got < size;)
    {
        int n = ssh_channel_read_timeout(Channel, (BYTE*)buf + got, size - got, 0, -1);
        if (n == 0 || n < 0 && !LibraryDead() && ssh_channel_is_closed(Channel))
        {
            Kill(sleLost, "The server ended SFTP");
            return FALSE;
        }
        if (n < 0)
            return LibraryFailed();
        got += n;
        Here = max(Here - n, 0);
        DWORD counts = min((DWORD)n, AnswerMay); // at once: a long answer takes longer than a time-out on a slow line
        if (counts > 0)
        {
            AnswerMay -= counts;
            Brought(counts);
        }
    }
    return TRUE;
}

// the length in front of an answer, once
BOOL CSshLink::ReadLength()
{
    BYTE head[4];
    if (AnswerLength != 0)
        return TRUE;
    if (!ReadAll(head, 4))
        return FALSE;
    DWORD size = GetNumber(head);
    if (size < 5 || size > MAX_ANSWER)
    {
        Kill(sleLost, "The server sent something that is not SFTP");
        return FALSE;
    }
    AnswerLength = size;
    return TRUE;
}

// is there a whole answer that Receive takes without waiting? (FALSE also when the link has died)
BOOL CSshLink::AnswerIsHere()
{
    int here = ssh_channel_poll(Channel, 0);
    if (AnswerLength == 0)
    {
        if (here < 4 || !ReadLength())
            return FALSE;
        here -= 4;
    }
    return here >= (int)AnswerLength;
}

// Reads one answer and gives it to its request.
BOOL CSshLink::Receive()
{
    if (!ReadLength())
        return FALSE;
    DWORD size = AnswerLength;
    BYTE* answer = (BYTE*)tc_libssh_malloc(size);
    if (answer == NULL)
    {
        Kill(sleMemory, "Not enough memory");
        return FALSE;
    }
    DWORD got = 5; // the type and the number of the request: what may come depends on them
    if (!ReadAll(answer, got))
    {
        tc_libssh_free(answer);
        return FALSE;
    }
    DWORD id = GetNumber(answer + 1);
    CSftpRequest** p = &Waiting;
    while (*p != NULL && (*p)->Id != id)
        p = &(*p)->NextWaiting;
    CSftpRequest* r = *p;
    if (r == NULL)
    {
        tc_libssh_free(answer);
        Kill(sleLost, "The server answered a request that was not sent");
        return FALSE;
    }
    // what of it counts: no more than it may have. Of data only what it says itself, not what stands behind it
    BOOL good = TRUE;
    DWORD may = OTHER_MOST;
    if (r->Type == FXP_WRITE)
        may = 0; // (its data count, below)
    else if (answer[0] == FXP_NAME)
    {
        may = NAME_MOST;
        if (r->Type == FXP_READDIR && size >= got + 4)
        {
            good = ReadAll(answer + got, 4);
            may = good ? min(GetNumber(answer + got), (DWORD)MAX_ANSWER / ENTRY_MOST) * ENTRY_MOST : 0;
            got += 4;
        }
    }
    else if (answer[0] == FXP_DATA)
    {
        may = 0;
        if (r->Type == FXP_READ && size >= got + 4)
        {
            good = ReadAll(answer + got, 4);
            may = good ? min(GetNumber(answer + got), (DWORD)r->Size) : 0;
            got += 4;
        }
    }
    AnswerMay = may;
    if (!good || !ReadAll(answer + got, (int)(size - got)))
    {
        tc_libssh_free(answer);
        return FALSE;
    }
    AnswerMay = AnswerLength = 0;
    *p = r->NextWaiting;
    r->NextWaiting = NULL;
    r->Answer = answer;
    r->AnswerSize = size;
    AnswerAt = GetTickCount64();
    if (r->Type == FXP_WRITE) // (in whatever order they are confirmed)
    {
        TakenCounted = 0;
        if (answer[0] == FXP_STATUS && size >= 9 && GetNumber(answer + 5) == SFTP_FX_OK)
            Brought((unsigned __int64)r->Size);
    }
    if (r->Type == FXP_READ || r->Type == FXP_WRITE)
        NoteSpeed(r);
    if (r->Forgotten)
    {
        ForgottenCount--;
        FreeRequest(r);
    }
    return TRUE;
}

BOOL CSshLink::Wait(CSftpRequest* request)
{
    while (request->Answer == NULL)
        if (!Receive())
            return FALSE;
    return TRUE;
}

// gives an owned request back: freed now, or when its answer comes
void CSshLink::Forget(CSftpRequest* request)
{
    if (request == NULL)
        return;
    if (request->Answer != NULL)
        FreeRequest(request);
    else
    {
        request->Forgotten = TRUE;
        ForgottenCount++;
    }
}

// As many data requests are on their way as the line carries in about a third of a second more than its own delay: a
// fast line is full, and on a slow one the answer to what follows a cancel does not have to wait behind megabytes.
void CSshLink::NoteSpeed(CSftpRequest* request)
{
    ULONGLONG ms = GetTickCount64() - request->SentAt;
    if (ms < BestAnswer)
        BestAnswer = ms;
    if (ms > BestAnswer + 300)
        Ahead = max(Ahead - 1, AHEAD_MIN);
    else if (ms < BestAnswer + 150)
        Ahead = min(Ahead + 1, AHEAD_MAX);
}

// The status in the answer: sleNone for OK, sleServer with GetStatus() for a refusal; an answer that is no status
// kills the link (so does OK where it says nothing: 'okIsWrong').
int CSshLink::StatusOf(CSftpRequest* request, BOOL okIsWrong)
{
    CSftpIn in(request->Answer + 5, request->AnswerSize - 5);
    DWORD code = in.Number();
    if (request->Answer[0] != FXP_STATUS || !in.Good || code == SFTP_FX_OK && okIsWrong)
    {
        Kill(sleLost, "The server sent an answer that makes no sense");
        return Error;
    }
    if (code == SFTP_FX_OK)
        return sleNone;
    Fail(sleServer, "The server refused the request");
    Status = code;
    return sleServer;
}

// sends the request and waits for the answer, which the caller frees
int CSshLink::Ask(CSftpOut* out, CSftpRequest** answer)
{
    CSftpRequest* r;
    *answer = NULL;
    if (!Send(out, out->Data != NULL ? out->Data[4] : 0, &r))
        return Error;
    if (!Wait(r))
        return Error; // it is among the waiting ones and goes with the link
    *answer = r;
    return sleNone;
}

int CSshLink::AskStatus(CSftpOut* out)
{
    CSftpRequest* r;
    if (Ask(out, &r) != sleNone)
        return Error;
    int rc = StatusOf(r, FALSE);
    FreeRequest(r);
    return rc;
}

int CSshLink::StartSftp()
{
    if (!Begin())
        return Error;
    Channel = ssh_channel_new(Session);
    Callbacks = tc_libssh_malloc(sizeof(ssh_channel_callbacks_struct));
    if (Channel == NULL || Callbacks == NULL)
    {
        Kill(sleMemory, "Not enough memory");
        return Error;
    }
    ssh_channel_callbacks_struct* cb = (ssh_channel_callbacks_struct*)Callbacks;
    memset(cb, 0, sizeof(*cb));
    cb->channel_data_function = OnChannelData;
    cb->userdata = this;
    ssh_channel_set_counter(Channel, (ssh_counter)Payload);
    ssh_callbacks_init(cb);
    if (ssh_set_channel_callbacks(Channel, cb) != SSH_OK || ssh_channel_open_session(Channel) != SSH_OK ||
        ssh_channel_request_subsystem(Channel, "sftp") != SSH_OK)
    {
        LibraryFailed();
        return Error;
    }
    CSftpOut out(FXP_INIT);
    out.Number(3);
    BYTE head[5];
    if (!Send(&out, FXP_INIT, NULL) || !ReadAll(head, 5))
        return Error;
    DWORD size = GetNumber(head);
    if (size < 5 || size > MAX_ANSWER || head[4] != FXP_VERSION)
    {
        Kill(sleLost, "The server sent something that is not SFTP");
        return Error;
    }
    size--; // the type
    BYTE* answer = (BYTE*)tc_libssh_malloc(size);
    if (answer == NULL)
    {
        Kill(sleMemory, "Not enough memory");
        return Error;
    }
    if (ReadAll(answer, size))
    {
        CSftpIn in(answer, size);
        DWORD version = in.Number();
        while (in.Good && in.Left > 0)
        {
            DWORD nameSize, valueSize;
            const BYTE* name = in.String(&nameSize);
            const BYTE* value = in.String(&valueSize);
            static const char posixRename[] = "posix-rename@openssh.com";
            if (in.Good && nameSize == sizeof(posixRename) - 1 && memcmp(name, posixRename, nameSize) == 0 &&
                valueSize == 1 && value[0] == '1')
                PosixRenameKnown = TRUE;
        }
        // a higher version than asked for is none; the lower ones have the same messages, only with less in them
        if (!in.Good || version < 1)
            Kill(sleLost, "The server sent something that is not SFTP");
        else
            Ready = TRUE;
    }
    tc_libssh_free(answer);
    return Error;
}

// REALPATH and READLINK: one name
int CSshLink::AskPath(int type, const char* path, char* text, int textSize)
{
    if (!Begin())
        return Error;
    CSftpOut out(type, strlen(path));
    out.Text(path);
    CSftpRequest* r;
    if (Ask(&out, &r) != sleNone)
        return Error;
    int rc;
    if (r->Answer[0] != FXP_NAME)
        rc = StatusOf(r, TRUE);
    else
    {
        CSftpIn in(r->Answer + 5, r->AnswerSize - 5);
        DWORD count = in.Number(), size;
        const BYTE* name = in.String(&size);
        if (!in.Good || count != 1)
        {
            Kill(sleLost, "The server sent an answer that makes no sense");
            rc = Error;
        }
        else if (size >= (DWORD)textSize || memchr(name, 0, size) != NULL)
        {
            Fail(sleTooLong, "The path is too long");
            rc = Error;
        }
        else
        {
            memcpy(text, name, size);
            text[size] = 0;
            rc = (int)size;
        }
    }
    FreeRequest(r);
    return rc;
}

int CSshLink::RealPath(const char* path, char* out, int outSize)
{
    return AskPath(FXP_REALPATH, path, out, outSize);
}

int CSshLink::ReadLink(const char* path, char* out, int outSize)
{
    return AskPath(FXP_READLINK, path, out, outSize);
}

int CSshLink::Stat(const char* path, BOOL followLink, CSftpAttrs* attrs)
{
    memset(attrs, 0, sizeof(*attrs));
    if (!Begin())
        return Error;
    CSftpOut out(followLink ? FXP_STAT : FXP_LSTAT, strlen(path));
    out.Text(path);
    CSftpRequest* r;
    if (Ask(&out, &r) != sleNone)
        return Error;
    int rc = sleNone;
    if (r->Answer[0] != FXP_ATTRS)
        rc = StatusOf(r, TRUE);
    else
    {
        CSftpIn in(r->Answer + 5, r->AnswerSize - 5);
        in.Attrs(attrs);
        if (!in.Good)
        {
            memset(attrs, 0, sizeof(*attrs));
            Kill(sleLost, "The server sent an answer that makes no sense");
            rc = Error;
        }
    }
    FreeRequest(r);
    return rc;
}

int CSshLink::SetStat(const char* path, const CSftpAttrs* attrs)
{
    if (!Begin())
        return Error;
    CSftpOut out(FXP_SETSTAT, strlen(path));
    out.Text(path);
    out.Attrs(attrs);
    return AskStatus(&out);
}

int CSshLink::Mkdir(const char* path, unsigned long mode)
{
    if (!Begin())
        return Error;
    CSftpAttrs attrs;
    memset(&attrs, 0, sizeof(attrs));
    attrs.flags = SFTP_ATTR_PERMISSIONS;
    attrs.permissions = mode;
    CSftpOut out(FXP_MKDIR, strlen(path));
    out.Text(path);
    out.Attrs(&attrs);
    return AskStatus(&out);
}

int CSshLink::Rmdir(const char* path)
{
    if (!Begin())
        return Error;
    CSftpOut out(FXP_RMDIR, strlen(path));
    out.Text(path);
    return AskStatus(&out);
}

int CSshLink::Unlink(const char* path)
{
    if (!Begin())
        return Error;
    CSftpOut out(FXP_REMOVE, strlen(path));
    out.Text(path);
    return AskStatus(&out);
}

int CSshLink::Rename(const char* from, const char* to)
{
    if (!Begin())
        return Error;
    CSftpOut out(FXP_RENAME, strlen(from) + strlen(to));
    out.Text(from);
    out.Text(to);
    return AskStatus(&out);
}

int CSshLink::PosixRename(const char* from, const char* to)
{
    if (!Begin())
        return Error;
    if (!PosixRenameKnown)
    {
        Fail(sleServer, "The server cannot do it");
        Status = SFTP_FX_OP_UNSUPPORTED;
        return Error;
    }
    CSftpOut out(FXP_EXTENDED, strlen(from) + strlen(to) + 40);
    out.Text("posix-rename@openssh.com");
    out.Text(from);
    out.Text(to);
    return AskStatus(&out);
}

int CSshLink::Symlink(const char* target, const char* linkPath)
{
    if (!Begin())
        return Error;
    // the target first: OpenSSH has it that way round, against the draft, and every server followed
    CSftpOut out(FXP_SYMLINK, strlen(target) + strlen(linkPath));
    out.Text(target);
    out.Text(linkPath);
    return AskStatus(&out);
}

// ---------------------------------------------------------------------------
// SFTP: files and folders
// ---------------------------------------------------------------------------

int CSshLink::Open(const char* path, unsigned long flags, unsigned long mode, CSftpFile** file, CSftpAttrs* now)
{
    *file = NULL;
    if (now != NULL)
        memset(now, 0, sizeof(*now));
    if (!Begin())
        return Error;
    BOOL directory = (flags & SFTP_OPEN_DIRECTORY) != 0;
    if (directory)
        BadNames = 0;
    CSftpOut out(directory ? FXP_OPENDIR : FXP_OPEN, strlen(path));
    out.Text(path);
    if (!directory)
    {
        CSftpAttrs attrs;
        memset(&attrs, 0, sizeof(attrs));
        if (flags & SFTP_OPEN_CREATE)
        {
            attrs.flags = SFTP_ATTR_PERMISSIONS;
            attrs.permissions = mode;
        }
        out.Number(flags);
        out.Attrs(&attrs);
    }
    CSftpFile* f = (CSftpFile*)tc_libssh_malloc(sizeof(CSftpFile));
    if (f == NULL)
    {
        Kill(sleMemory, "Not enough memory");
        return Error;
    }
    memset(f, 0, sizeof(*f));
    f->IsDirectory = directory;
    f->Ramp = AHEAD_START;
    CSftpRequest* r;
    CSftpRequest* about = NULL;
    if (now != NULL)
    {
        // in front of the open: a file that changes in between looks older than it is, never newer than what is read
        CSftpOut question(FXP_STAT, strlen(path));
        question.Text(path);
        if (!Send(&question, FXP_STAT, &about))
        {
            tc_libssh_free(f);
            return Error;
        }
    }
    int rc = Ask(&out, &r);
    if (rc == sleNone && about != NULL && about->Answer != NULL && about->Answer[0] == FXP_ATTRS)
    {
        CSftpIn in(about->Answer + 5, about->AnswerSize - 5);
        in.Attrs(now);
        if (!in.Good)
            memset(now, 0, sizeof(*now));
    }
    Forget(about); // (a server that answers the open first is not waited for)
    if (rc == sleNone)
    {
        if (r->Answer[0] != FXP_HANDLE)
            rc = StatusOf(r, TRUE);
        else
        {
            CSftpIn in(r->Answer + 5, r->AnswerSize - 5);
            DWORD size;
            const BYTE* handle = in.String(&size);
            if (!in.Good || size > sizeof(f->Handle))
            {
                Kill(sleLost, "The server sent an answer that makes no sense");
                rc = Error;
            }
            else
            {
                memcpy(f->Handle, handle, size);
                f->HandleSize = (int)size;
                f->Next = Files;
                Files = f;
                *file = f;
            }
        }
        FreeRequest(r);
    }
    if (*file == NULL)
        tc_libssh_free(f);
    return rc;
}

void CSshLink::FreeFile(CSftpFile* file)
{
    for (CSftpFile** p = &Files; *p != NULL; p = &(*p)->Next)
        if (*p == file)
        {
            *p = file->Next;
            break;
        }
    if (WaitFile == file)
        WaitFile = NULL;
    while (file->First != NULL)
    {
        CSftpRequest* next = file->First->NextOfFile;
        Forget(file->First);
        file->First = next;
    }
    tc_libssh_free(file->Names);
    tc_libssh_free(file);
}

int CSshLink::ReadDir(CSftpFile* dir, char* name, int nameSize, char* longName, int longNameSize, CSftpAttrs* attrs)
{
    name[0] = longName[0] = 0;
    memset(attrs, 0, sizeof(*attrs));
    if (!Begin(dir))
        return Error;
    if (!dir->IsDirectory)
    {
        Fail(sleBadUse, "Not a folder");
        return Error;
    }
    while (!dir->AtEnd)
    {
        if (dir->NamesLeft == 0) // the next part of the listing
        {
            FreeRequest(dir->First);
            dir->First = NULL;
            CSftpOut out(FXP_READDIR, dir->HandleSize);
            out.String(dir->Handle, dir->HandleSize);
            if (dir->Names == NULL)
                dir->Names = (CSftpIn*)tc_libssh_malloc(sizeof(CSftpIn));
            if (dir->Names == NULL)
            {
                Kill(sleMemory, "Not enough memory");
                return Error;
            }
            if (Ask(&out, &dir->First) != sleNone)
                return Error;
            if (dir->First->Answer[0] != FXP_NAME)
            {
                int rc = StatusOf(dir->First, TRUE);
                if (rc != sleServer || Status != SFTP_FX_EOF)
                    return rc;
                Begin(); // not an error
                dir->AtEnd = TRUE;
                break;
            }
            *dir->Names = CSftpIn(dir->First->Answer + 5, dir->First->AnswerSize - 5);
            dir->NamesLeft = dir->Names->Number();
            if (dir->NamesLeft == 0 && dir->Names->Good) // some servers end a listing so
            {
                dir->AtEnd = TRUE;
                break;
            }
        }
        DWORD size, longSize;
        const BYTE* n = dir->Names->String(&size);
        const BYTE* l = dir->Names->String(&longSize);
        dir->Names->Attrs(attrs);
        if (!dir->Names->Good)
        {
            Kill(sleLost, "The server sent an answer that makes no sense");
            return Error;
        }
        dir->NamesLeft--;
        dir->Entries++;
        dir->EntryBytes += (unsigned __int64)size + longSize;
        if (dir->Entries > LISTING_MOST || dir->EntryBytes > LISTING_MOST_BYTES)
        {
            Fail(sleNoEnd, "The listing of the folder has no end");
            return Error;
        }
        if (size == 0)
            continue; // an entry without a name is none
        if (memchr(n, '/', size) != NULL) // "../other": every operation with it would reach another place of the server
        {
            if (BadNames++ == 0)
            {
                DWORD shown = min(size, (DWORD)sizeof(BadName) - 1);
                memcpy(BadName, n, shown);
                BadName[shown] = 0;
            }
            continue;
        }
        if (size >= (DWORD)nameSize || memchr(n, 0, size) != NULL)
        {
            Fail(sleTooLong, "The name of a file is too long");
            return Error;
        }
        memcpy(name, n, size);
        name[size] = 0;
        longSize = min(longSize, (DWORD)longNameSize - 1); // only its first fields are used
        memcpy(longName, l, longSize);
        longName[longSize] = 0;
        return 1;
    }
    return 0;
}

void CSshLink::Seek(CSftpFile* file, unsigned __int64 offset)
{
    if (file->First == NULL)
        file->Offset = offset;
}

BOOL CSshLink::AskData(CSftpFile* file, unsigned __int64 offset, int size, CSftpRequest** request)
{
    CSftpOut out(FXP_READ, file->HandleSize);
    out.String(file->Handle, file->HandleSize);
    out.Number64(offset);
    out.Number((DWORD)size);
    if (!Send(&out, FXP_READ, request, size))
        return FALSE;
    (*request)->Offset = offset;
    return TRUE;
}

// fills the line with requests for the data that follow
BOOL CSshLink::AskAhead(CSftpFile* file)
{
    while (!file->AtEnd && file->Count < min(Ahead, file->Ramp))
    {
        CSftpRequest* r;
        if (!AskData(file, file->Offset, DATA_SIZE, &r))
            return FALSE;
        if (file->Last != NULL)
            file->Last->NextOfFile = r;
        else
            file->First = r;
        file->Last = r;
        file->Count++;
        file->Offset += DATA_SIZE;
    }
    return TRUE;
}

int CSshLink::Read(CSftpFile* file, void* buf, int size)
{
    if (!Begin(file))
        return Error;
    int got = 0;
    while (got < size)
    {
        CSftpRequest* r = file->First;
        if (r == NULL || r->Answer == NULL)
        {
            // while the answers come quickly they fill 'buf': each part is a write to the disk for the caller. A slow
            // line gives what there is, so that a cancel between two calls finds the connection whole
            if (got > 0 && (GetTickCount64() - Started >= FILL_TIME || Stopping()))
                break;
            // (nothing more is asked for once the user stops: the close would have to wait for it)
            if ((file->First == NULL || !Stopping()) && !AskAhead(file))
                return got > 0 ? got : Error;
            r = file->First;
            if (r == NULL)
                return got; // 0 = the end
            if (!Wait(r))
                return got > 0 ? got : Error; // (a dead link says so at the next call)
        }
        if (r->Answer[0] != FXP_DATA)
        {
            int rc = StatusOf(r, TRUE);
            if (rc != sleServer)
                return rc;
            if (Status != SFTP_FX_EOF)
            {
                if (got == 0)
                    return rc;
                Begin(file); // the data before the refusal first, the refusal stays for the next call
                break;
            }
            // nothing is behind the end: the requests for it are given up
            Begin(file);
            file->AtEnd = TRUE;
            while (file->First != NULL)
            {
                CSftpRequest* next = file->First->NextOfFile;
                Forget(file->First);
                file->First = next;
            }
            file->Last = NULL;
            file->Count = 0;
            break;
        }
        CSftpIn in(r->Answer + 5, r->AnswerSize - 5);
        DWORD dataSize;
        const BYTE* data = in.String(&dataSize);
        if (!in.Good || dataSize == 0 || dataSize > (DWORD)r->Size)
        {
            Kill(sleLost, "The server sent an answer that makes no sense");
            return Error;
        }
        int n = min(size - got, (int)dataSize - r->Used);
        memcpy((BYTE*)buf + got, data + r->Used, n);
        got += n;
        r->Used += n;
        if (r->Used < (int)dataSize)
            break; // 'buf' is full
        CSftpRequest* follows = r->NextOfFile;
        CSftpRequest* rest = NULL;
        if ((int)dataSize < r->Size)
        {
            // less than asked for: the rest is asked for again, in front of what was asked for already
            if (!AskData(file, r->Offset + dataSize, r->Size - (int)dataSize, &rest))
                return Error;
            rest->NextOfFile = follows;
            follows = rest;
        }
        else
            file->Ramp = min(file->Ramp + 1, AHEAD_MAX);
        file->First = follows;
        if (file->Last == r)
            file->Last = rest;
        if (rest == NULL)
            file->Count--;
        FreeRequest(r);
    }
    if (!Stopping() && !AskAhead(file) && got == 0)
        return Error;
    return got; // (a link that died with the last request says so at the next call)
}

// the answers to writes that have come; sleNone = all of them were good
int CSshLink::TakeWrites(CSftpFile* file)
{
    while (file->First != NULL && file->First->Answer != NULL)
    {
        CSftpRequest* r = file->First;
        int rc = StatusOf(r, FALSE);
        if (rc == sleNone && Written != NULL)
            Written(WrittenContext, r->Size);
        file->First = r->NextOfFile;
        if (file->First == NULL)
            file->Last = NULL;
        file->Count--;
        FreeRequest(r);
        if (rc == sleServer)
        {
            if (file->WriteError == sleNone)
            {
                file->WriteError = rc;
                file->WriteStatus = Status;
            }
        }
        else if (rc != sleNone)
            return rc;
    }
    if (file->WriteError != sleNone)
    {
        Fail(file->WriteError, "The server refused to write");
        Status = file->WriteStatus;
    }
    return file->WriteError;
}

int CSshLink::Write(CSftpFile* file, const void* buf, int size)
{
    if (!Begin(file))
        return Error;
    for (int done = 0; done < size;)
    {
        for (;;)
        {
            while (AnswerIsHere()) // so the writes that are confirmed are known as such, however many may be on their way
                if (!Receive())
                    return Error;
            if (Dead)
                return Error;
            if (TakeWrites(file) != sleNone)
                return Error;
            if (Stopping())
                return done; // what is on its way is answered before the close
            if (file->Count < Ahead)
                break;
            if (!Receive())
                return Error;
        }
        int n = min(size - done, DATA_SIZE);
        CSftpOut out(FXP_WRITE, file->HandleSize + n);
        out.String(file->Handle, file->HandleSize);
        out.Number64(file->Offset);
        out.String((const BYTE*)buf + done, n);
        CSftpRequest* r;
        if (!Send(&out, FXP_WRITE, &r, n))
            return Error;
        if (file->Last != NULL)
            file->Last->NextOfFile = r;
        else
            file->First = r;
        file->Last = r;
        file->Count++;
        file->Offset += n;
        done += n;
    }
    return size;
}

void CSshLink::SetTime(CSftpFile* file, unsigned long mtime)
{
    file->HasTime = TRUE;
    file->Time = mtime;
}

int CSshLink::CloseFile(CSftpFile* file)
{
    TimeNotSet = FALSE;
    if (!Begin(file))
    {
        FreeFile(file);
        return Error;
    }
    CSftpRequest* setTime = NULL;
    if (file->HasTime)
    {
        CSftpOut times(FXP_FSETSTAT, file->HandleSize);
        CSftpAttrs attrs;
        memset(&attrs, 0, sizeof(attrs));
        attrs.flags = SFTP_ATTR_ACMODTIME;
        attrs.atime = (unsigned long)min(_time64(NULL), (__time64_t)MAXDWORD); // read just now
        attrs.mtime = file->Time;
        times.String(file->Handle, file->HandleSize);
        times.Attrs(&attrs);
        if (!Send(&times, FXP_FSETSTAT, &setTime))
        {
            FreeFile(file);
            return Error;
        }
    }
    // the close goes out behind the writes at once: the server takes the requests in their order
    CSftpOut out(FXP_CLOSE, file->HandleSize);
    out.String(file->Handle, file->HandleSize);
    BOOL written = file->First != NULL && file->First->Type == FXP_WRITE;
    CSftpRequest* close = NULL;
    int rc = Send(&out, FXP_CLOSE, &close) ? sleNone : Error;
    BOOL taken = written || file->WriteError != sleNone;
    while (rc == sleNone || rc == sleServer) // (a refused write: the close is answered all the same)
    {
        if (taken) // while the close is waited for: on a slow line what comes is the data of this file, not nothing
            rc = TakeWrites(file);
        else
            while (file->First != NULL && file->First->Answer != NULL) // data asked ahead that nobody reads: the line works
            {
                CSftpRequest* next = file->First->NextOfFile;
                FreeRequest(file->First);
                file->First = next;
            }
        if (Dead || close->Answer != NULL && (!taken || file->First == NULL))
            break;
        if (!Receive())
            rc = Error;
    }
    if (close != NULL && close->Answer != NULL)
    {
        if (setTime != NULL && setTime->Answer != NULL) // (it comes before the one of the close; a server that owes it is not waited for)
        {
            CSftpIn in(setTime->Answer + 5, setTime->AnswerSize - 5);
            TimeNotSet = setTime->Answer[0] != FXP_STATUS || in.Number() != SFTP_FX_OK || !in.Good;
        }
        if (rc == sleNone)
            rc = StatusOf(close, FALSE);
    }
    Forget(close);
    Forget(setTime);
    FreeFile(file);
    return rc;
}

int CSshLink::Keepalive(int intervalSec)
{
    if (Dead || intervalSec <= 0)
        return intervalSec;
    ULONGLONG now = GetTickCount64();
    ULONGLONG interval = (ULONGLONG)intervalSec * 1000;
    if (now - KeepaliveAt < interval)
        return (int)((interval - (now - KeepaliveAt) + 999) / 1000);
    KeepaliveAt = now;
    Begin();
    // without an answer: the line carries the message, that is all it is for
    int rc = ssh_global_request(Session, "keepalive@openssh.com", NULL, 0);
    if (rc != SSH_ERROR)
        rc = ssh_handle_packets(Session, 0);
    if (rc == SSH_ERROR || LibraryDead())
        LibraryFailed();
    else if (Channel != NULL && (ssh_channel_is_closed(Channel) || ssh_channel_is_eof(Channel)))
        Kill(sleLost, "The server ended SFTP");
    return intervalSec;
}

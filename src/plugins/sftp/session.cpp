// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

#include "precomp.h"
#include "sftp.h"
#include "sftputils.h"
#include "logs.h"
#include "hostkeys.h"
#include "dialogs.h"
#include "keyload.h"
#include "session.h"
#include "sshkey.h"
#include <openssl/crypto.h>

#include <libssh/libssh.h> // only ssh_init, ssh_finalize; everything else is in sshlink.cpp and sshkey.cpp

#include "../../common/salsshhostkey.h" // feature 487
#include "../../common/salsshkbdint.h"  // feature 531

// ---------------------------------------------------------------------------
// process-wide lifecycle of the SSH library and of OpenSSL
// ---------------------------------------------------------------------------

static BOOL SSHInitialized = FALSE;
static BOOL WinsockInitialized = FALSE;

BOOL InitSSH()
{
    WSADATA wsa;
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0)
        return FALSE;
    WinsockInitialized = TRUE;

    // feature 572: after OPENSSL_cleanup() this fails until the module is loaded again
    if (!SshWipeOpenSSLMemory() || OPENSSL_init_crypto(0, NULL) != 1 || ssh_init() != 0)
    {
        OPENSSL_cleanup(); // the plug-in is not loaded, what was made so far goes with it
        WSACleanup();
        WinsockInitialized = FALSE;
        return FALSE;
    }
    SSHInitialized = TRUE;
    return TRUE;
}

void ReleaseSSH()
{
    if (SSHInitialized)
    {
        ssh_finalize();
        // feature 572: frees all that OpenSSL holds; the library has no exit handler of its own (built
        // with no-atexit), so nothing of it runs in DllMain. The sessions and the connect threads are
        // gone here, the plug-in is unloaded next.
        OPENSSL_cleanup();
        SSHInitialized = FALSE;
    }
    if (WinsockInitialized)
    {
        WSACleanup();
        WinsockInitialized = FALSE;
    }
}

// ---------------------------------------------------------------------------
// CSFTPDirEntry
// ---------------------------------------------------------------------------

CSFTPDirEntry::CSFTPDirEntry()
{
    Name = NULL;
    Mode = 0;
    Size = 0;
    Uid = Gid = 0;
    Mtime = 0;
    Owner = NULL;
    Group = NULL;
    HasMode = HasSize = HasMtime = FALSE;
}

CSFTPDirEntry::~CSFTPDirEntry()
{
    if (Name != NULL)
        free(Name);
    if (Owner != NULL)
        free(Owner);
    if (Group != NULL)
        free(Group);
}

// ---------------------------------------------------------------------------
// keyboard-interactive: the server's questions (feature 531)
// ---------------------------------------------------------------------------

// The server's text cleaned for showing ('maxUnits' at most); NULL = no memory, freed with free
static WCHAR* CleanServerText(const char* text, int maxUnits)
{
    size_t length = strlen(text); // (the library ends a text at a zero, feature 573)
    if (length > 64 * 1024)
        length = 64 * 1024;
    char* copy = (char*)malloc(length + 1);
    if (copy == NULL)
        return NULL;
    if (length > 0)
        memcpy(copy, text, length);
    copy[length] = 0;
    // (not CSFTPMsgText: SalSshKbdCleanText drops what cannot be seen itself, and it needs the ends of lines: "Password:\n" is
    // the question for the password, with a mark in place of the end of the line it is not)
    char* text8 = SplLegacyToU8Alloc(copy);
    free(copy);
    WCHAR* w = text8 != NULL ? SplU8ToWAlloc(text8) : NULL;
    free(text8);
    WCHAR* out = w != NULL ? (WCHAR*)malloc((maxUnits + 1) * sizeof(WCHAR)) : NULL;
    if (out != NULL)
        SalSshKbdCleanText(w, out, maxUnits);
    free(w);
    return out;
}

// Answers every question of one round; FALSE = one was not answered (Cancel, or nobody to ask): the login ends and the
// server gets no answer at all
BOOL CSFTPSession::AnswerKbdQuestions()
{
    int count = Link.GetQuestionCount();
    if (count <= 0)
        return TRUE; // information only: nothing is asked, an empty answer goes back
    const char* name = Link.GetQuestionsName();
    const char* instruction = Link.GetQuestionsText();
    WCHAR* wName = CleanServerText(name, 200);
    WCHAR* wInstruction = CleanServerText(instruction, 3000);
    WCHAR* wUser = SplU8ToWAlloc(Params.User);
    BOOL ok = wName != NULL && wInstruction != NULL && wUser != NULL;
    for (int i = 0; ok && i < count; i++)
    {
        BOOL echo = FALSE;
        const char* text = Link.GetQuestion(i, &echo);
        WCHAR* wPrompt = CleanServerText(text, 1000);
        if (wPrompt == NULL)
            ok = FALSE;
        else if (SalSshKbdAnswerWithPassword(count, echo, wPrompt, wUser, Params.Password[0] != 0, KbdPasswordUsed))
        {
            KbdPasswordUsed = TRUE;
            ok = Link.SetAnswer(i, Params.Password);
        }
        else
        {
            CSFTPKbdQuestion q;
            q.Name = wName;
            q.Instruction = wInstruction;
            q.Prompt = wPrompt;
            q.PasswordFor = NULL;
            q.Echo = echo;
            ok = AskUser(&q) && Link.SetAnswer(i, q.Answer);
            SecureZeroMemory(q.Answer, sizeof(q.Answer));
        }
        free(wPrompt);
    }
    free(wName);
    free(wInstruction);
    free(wUser);
    return ok;
}

// Asks the user from inside the attempt: on the connect worker the question is handed to the UI
// thread, which waits for the attempt (RunConnectAttemptOnWorker). The time the user takes does not
// count into the operation timeout: nothing waits for the server meanwhile.
BOOL CSFTPSession::AskUser(CSFTPKbdQuestion* q)
{
    q->Answer[0] = 0;
    if (UserParent == NULL || IsCancelRequested())
    {
        Log("The server asks a question and there is no window to show it in.");
        return FALSE;
    }
    Log("The server asks a question - waiting for the user's answer."); // never the text or the answer
    BOOL answered = FALSE;
    if (AskEvent != NULL && GetCurrentThreadId() != UserThreadID)
    {
        Question = q;
        QuestionAnswered = FALSE;
        SetEvent(AskEvent);
        WaitForSingleObject(AnswerEvent, INFINITE); // the UI thread always answers, it waits for this thread
        Question = NULL;
        answered = QuestionAnswered;
    }
    else
        answered = ShowKbdQuestion(UserParent, Params.Host, Params.User, q);
    UserAsked = TRUE;
    if (!answered)
    {
        Log("The question was cancelled by the user.");
        RequestCancel();
    }
    return answered;
}

// ---------------------------------------------------------------------------
// CSFTPSession
// ---------------------------------------------------------------------------

CSFTPSession::CSFTPSession()
{
    SftpStarted = FALSE;
    Connected = FALSE;
    LogUID = -1;
    LastErrorText[0] = 0;
    LastSftpStatus = 0;
    AtomicRename = FALSE;
    Prompt = cpNone;
    memset(&HostKeyInfo, 0, sizeof(HostKeyInfo));
    ApprovedHostKeyB64 = NULL;
    ApprovedHost = NULL;
    ApprovedPort = 0;
    ApprovedHostKeyFingerprint[0] = 0;
    PendingHostKeyB64 = NULL;
    ServerOffersPassword = FALSE;
    TellKeyError = FALSE;
    CancelRequested = 0;
    LeftTempCount = 0;
    UserParent = NULL;
    UserThreadID = 0;
    AskEvent = AnswerEvent = NULL;
    Question = NULL;
    QuestionAnswered = FALSE;
    KbdPasswordUsed = KbdStopped = UserAsked = ConnectRunning = FALSE;
    Transfer = NULL;
    OwnerThreadID = 0;
    WorkerWaits = FALSE;
}

CSFTPSession::~CSFTPSession()
{
    Disconnect();
    Params.WipeSecrets();
    ClearHostKeyApproval();
    for (int i = 0; i < LeftTempCount; i++)
        free(LeftTemps[i]);
}

BOOL CSFTPSession::NoteLeftTemp(const char* path)
{
    static_assert(sizeof(LeftTemps) / sizeof(LeftTemps[0]) == MAX_LEFT_TEMPS, "LeftTemps");
    if (path == NULL)
        return FALSE;
    for (int i = 0; i < LeftTempCount; i++)
        if (strcmp(LeftTemps[i], path) == 0) // (byte for byte: a server path)
            return TRUE;
    if (LeftTempCount >= MAX_LEFT_TEMPS)
        return FALSE;
    char* copy = _strdup(path);
    if (copy == NULL)
        return FALSE;
    LeftTemps[LeftTempCount++] = copy;
    return TRUE;
}

int CSFTPSession::TakeLeftTemps(char** paths)
{
    int n = LeftTempCount;
    for (int i = 0; i < n; i++)
        paths[i] = LeftTemps[i];
    LeftTempCount = 0;
    return n;
}

void CSFTPSession::Log(const char* text)
{
    if (LogUID >= 0)
        Logs.Append(LogUID, text);
}

void CSFTPSession::LogFmt(const char* fmt, ...)
{
    if (LogUID < 0)
        return;
    char buf[1024];
    va_list args;
    va_start(args, fmt);
    int len = _vscprintf(fmt, args);
    va_end(args);
    // feature 528: a line with a long path whole
    char* line = len >= (int)sizeof(buf) ? (char*)malloc((size_t)len + 1) : NULL;
    va_start(args, fmt);
    int written = line != NULL ? _vsnprintf_s(line, (size_t)len + 1, _TRUNCATE, fmt, args)
                               : _vsnprintf_s(buf, _TRUNCATE, fmt, args);
    va_end(args);
    if (written < 0 && line == NULL)
        SplU8TrimTornTail(buf); // feature 130: a cut inside a character would make the line invalid
    Log(line != NULL ? line : buf);
    free(line);
}

void CSFTPSession::SetLastErrorFromLink(const char* prefix)
{
    const char* msg = Link.GetErrorText();
    // feature 130: 'prefix' is UTF-8 (LoadStrU8) or ASCII; the link's text (it can be the server's) is made UTF-8
    if (Link.GetError() == sleCancelled)
        SplU8CopyTrunc(LastErrorText, sizeof(LastErrorText), LoadStrU8(IDS_CANCELLED));
    else if (Link.GetError() == sleTooLong)
        SplU8CopyTrunc(LastErrorText, sizeof(LastErrorText), LoadStrU8(IDS_TOOLONGPATH));
    else if (Link.GetError() == sleNoEnd)
        SplU8CopyTrunc(LastErrorText, sizeof(LastErrorText), LoadStrU8(IDS_WHY_LISTNOEND));
    else
        _snprintf_s(LastErrorText, _TRUNCATE, "%s%s%s", prefix != NULL ? prefix : "",
                    (prefix != NULL && prefix[0]) ? ": " : "",
                    msg[0] != 0 ? CSFTPMsgText(msg).Get() : LoadStrU8(IDS_ERR_UNKNOWN)); // feature 133: also for an empty text
    SplU8TrimTornTail(LastErrorText);
}

// feature 131: why the server refused is in the status code of the SFTP layer. The reason is a
// text of the plug-in where one says it, else "SFTP error <code>: <name>". Any other failure
// (transport, timeout, memory) keeps the link's text. UTF-8 like every writer of LastErrorText
// (feature 130).
void CSFTPSession::SetLastErrorFromSftp(const char* prefix)
{
    unsigned long code = Link.GetStatus();
    LastSftpStatus = code; // feature 139: 0 = the server did not answer with a status
    if (code == SFTP_FX_OK) // not a status of the server
    {
        SetLastErrorFromLink(prefix);
        return;
    }
    int resID = 0;
    switch (code)
    {
    case SFTP_FX_PERMISSION_DENIED:
    case SFTP_FX_WRITE_PROTECT:
        resID = IDS_ERR_PERMDENIED;
        break;
    case SFTP_FX_NO_SPACE_ON_FILESYSTEM:
    case SFTP_FX_QUOTA_EXCEEDED:
        resID = IDS_ERR_DISKFULL;
        break;
    case SFTP_FX_NOT_A_DIRECTORY:
        resID = IDS_ERR_NOTADIR;
        break;
    }
    char reason[400];
    if (resID != 0)
        SplU8CopyTrunc(reason, sizeof(reason), LoadStrU8(resID));
    else
    {
        if (_snprintf_s(reason, _TRUNCATE, LoadStrU8(IDS_ERR_GENERIC), (int)code,
                        LoadStrU8(IDS_SFTPSTATUS + SftpStatusIndex(code))) < 0)
            SplU8TrimTornTail(reason);
    }
    if (_snprintf_s(LastErrorText, _TRUNCATE, "%s%s%s", prefix != NULL ? prefix : "",
                    (prefix != NULL && prefix[0]) ? ": " : "", reason) < 0)
        SplU8TrimTornTail(LastErrorText);
}

BOOL CSFTPSession::SetLastErrorNotConnected()
{
    SplU8CopyTrunc(LastErrorText, sizeof(LastErrorText), LoadStrU8(IDS_ERR_NOTCONNECTED));
    LastSftpStatus = 0;
    return FALSE;
}

BOOL CSFTPSession::SetLastErrorLost(const char* detail)
{
    char lost[300];
    SplU8CopyTrunc(lost, sizeof(lost), LoadStrU8(IDS_ERR_CONNLOST));
    if (detail != NULL && detail[0] != 0)
    {
        char copy[sizeof(LastErrorText)]; // 'detail' may be LastErrorText itself
        SplU8CopyTrunc(copy, sizeof(copy), detail);
        if (_snprintf_s(LastErrorText, _TRUNCATE, "%s (%s)", lost, copy) < 0)
            SplU8TrimTornTail(LastErrorText);
    }
    else
        SplU8CopyTrunc(LastErrorText, sizeof(LastErrorText), lost);
    LastSftpStatus = 0;
    return FALSE;
}

void CSFTPSession::SetTransfer(CSFTPTransfer* transfer, DWORD threadID)
{
    if (transfer == NULL || Transfer == NULL) // the end, the start
        InterlockedExchange(&CancelRequested, 0);
    OwnerThreadID = threadID;
    Transfer = transfer;
}

BOOL CSFTPSession::NoRequest(BOOL quiet)
{
    if (UsedByOther()) // feature 574: nothing is touched, the worker may be reading the error text
        return TRUE;
    if (SftpStarted && Connected)
        return FALSE;
    if (!quiet)
    {
        if (!SftpStarted)
            SetLastErrorNotConnected();
        else
            SetLastErrorLost(NULL);
    }
    return TRUE;
}

// feature 528: the paths of one request are longer than a server has to take in one message
// (draft-ietf-secsh-filexfer-02: 34,000 bytes): it would end the session
BOOL CSFTPSession::PathTooLong(const char* path, const char* path2, BOOL quiet)
{
    size_t len = (path != NULL ? strlen(path) : 0) + (path2 != NULL ? strlen(path2) : 0);
    if (len <= SFTP_REMOTE_PATH_MAX)
        return FALSE;
    if (!quiet)
    {
        SplU8CopyTrunc(LastErrorText, sizeof(LastErrorText), LoadStrU8(IDS_TOOLONGPATH));
        LastSftpStatus = 0;
    }
    return TRUE;
}

// feature 140: called after a request failed. When the failure ended the link, the session is
// lost: nothing more is sent, and the reason is the lost connection, the rest is detail - the text this
// failure left ('textIsSet') or the link's own.
void CSFTPSession::NoteFailure(BOOL textIsSet)
{
    if (!Connected || !Link.IsDead())
        return; // the session lives: the failure is the server's answer (or a local one)
    LogFmt("Connection to the server was lost (error %d: %s).", Link.GetError(), CSFTPMsgText(Link.GetErrorText()).Get());
    Connected = FALSE; // EnsureConnected() will offer to reconnect
    if (!textIsSet)
        SetLastErrorFromLink(NULL);
    SetLastErrorLost(LastErrorText);
}

BOOL CSFTPSession::RequestFailed(const char* prefix)
{
    SetLastErrorFromSftp(prefix); // the reason and the server's status (if it sent one)
    NoteFailure(TRUE);
    return FALSE;
}

#ifdef _DEBUG
// feature 140, probe seam (debug builds only): TC_SFTP_PROBE_TIMEOUT_AT = "<path suffix>". The
// FIRST Stat / StatEx / OpenRead / Unlink of this process whose path ends with the suffix is
// not sent to the server and ends as a request whose answer timed out: the link ends and the
// session is marked lost through the same code as after a real one.
static BOOL ProbeTimeoutAt(const char* path)
{
    static int armed = -1; // -1 = the variable was not read yet; 0 = not set, or it has fired
    static char suffix[200];
    if (armed == -1)
    {
        DWORD n = GetEnvironmentVariableA("TC_SFTP_PROBE_TIMEOUT_AT", suffix, sizeof(suffix));
        armed = (n > 0 && n < sizeof(suffix)) ? 1 : 0;
    }
    if (armed != 1 || path == NULL)
        return FALSE;
    size_t pl = strlen(path), sl = strlen(suffix);
    if (pl < sl || strcmp(path + pl - sl, suffix) != 0)
        return FALSE;
    armed = 0; // once per process
    return TRUE;
}

void CSFTPSession::ProbeTimedOut()
{
    LogFmt("Probe seam: this request is taken for timed out.");
    Link.Kill(sleTimeout, "The server did not answer in time"); // the text of a real one
    LastSftpStatus = 0;
    NoteFailure(FALSE);
}
#endif // _DEBUG

// feature 573: the addresses of 'host', found in a way that can be given up: a name server that does
// not answer held the program for some ten seconds, whatever the user pressed. NULL = none found,
// or the user cancelled. Freed with FreeAddrInfoExW.
ADDRINFOEXW* CSFTPSession::FindAddresses()
{
    WCHAR port[16];
    _snwprintf_s(port, _TRUNCATE, L"%d", Params.Port);
    ADDRINFOEXW hints;
    memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_protocol = IPPROTO_TCP;

    OVERLAPPED overlapped;
    memset(&overlapped, 0, sizeof(overlapped));
    overlapped.hEvent = CreateEventW(NULL, TRUE, FALSE, NULL);
    WCHAR* host = SplU8ToWAlloc(Params.Host);
    ADDRINFOEXW* found = NULL;
    if (overlapped.hEvent != NULL && host != NULL)
    {
        HANDLE search = NULL;
        int err = GetAddrInfoExW(host, port, NS_ALL, NULL, &hints, &found, NULL, &overlapped, NULL, &search);
        if (err == WSA_IO_PENDING)
        {
            while (WaitForSingleObject(overlapped.hEvent, 100) == WAIT_TIMEOUT)
                if (IsCancelRequested())
                {
                    GetAddrInfoExCancel(&search);
                    WaitForSingleObject(overlapped.hEvent, INFINITE); // it is over at once now, and writes here until then
                    break;
                }
            err = GetAddrInfoExOverlappedResult(&overlapped);
        }
        if (err != NO_ERROR && found != NULL)
        {
            FreeAddrInfoExW(found);
            found = NULL;
        }
    }
    free(host);
    if (overlapped.hEvent != NULL)
        ::CloseHandle(overlapped.hEvent);
    return found;
}

// 'connected' = a socket connected to the server, not blocking; the caller closes it
BOOL CSFTPSession::OpenSocket(SOCKET* connected, CSFTPConnectResult* result)
{
    *connected = INVALID_SOCKET;
    ADDRINFOEXW* ai = FindAddresses();
    if (IsCancelRequested())
    {
        if (ai != NULL)
            FreeAddrInfoExW(ai);
        SplU8CopyTrunc(LastErrorText, sizeof(LastErrorText), LoadStrU8(IDS_CANCELLED));
        if (result != NULL)
            *result = crCancelled;
        return FALSE;
    }
    if (ai == NULL)
    {
        // feature 130: LastErrorText is UTF-8 (the host is; a code-page template made a mix)
        _snprintf_s(LastErrorText, _TRUNCATE, LoadStrU8(IDS_ERR_RESOLVE), Params.Host);
        SplU8TrimTornTail(LastErrorText);
        if (result != NULL)
            *result = crResolveFailed;
        return FALSE;
    }

    // feature 051 (U4): the connect timeout is a budget for the WHOLE candidate
    // list, not per address - a dual-stack host with several dead addresses used
    // to cost ConnectTimeoutSec each. The wait is sliced so a user cancel is
    // noticed promptly instead of after the full timeout (SC-004).
    //
    // feature 054: the candidates are now attempted with OVERLAP instead of
    // strictly one after another. The old loop waited on the current address
    // until the shared budget ran out and then abandoned the whole list, so a
    // single silently-dropped address (no RST, just nothing) made the host
    // unreachable even when a later address was answering immediately - the
    // reported "localhost times out but 127.0.0.1 connects" case, where the
    // IPv6 address is black-holed. Each candidate is now started a short delay
    // after the previous one WITHOUT giving up on it, every pending socket is
    // waited on together, and the first to complete wins (RFC 8305 "Happy
    // Eyeballs", which is what browsers do with dual-stack hosts). The budget
    // is still shared, so a host where every address is dead fails in the same
    // bounded time as before.
    const DWORD wholeMs = (DWORD)(Params.ConnectTimeoutSec > 0 ? Params.ConnectTimeoutSec : 20) * 1000;
    const DWORD totalBudgetMs = Params.Hurry ? min(wholeMs, (DWORD)CSFTPConnectParams::HURRY_MS) : wholeMs;
    const DWORD sliceMs = 250;   // also the cancel-poll cadence (see below)
    const DWORD staggerMs = 250; // delay before bringing the next candidate in
    const DWORD startTick = GetTickCount();

    // Pending candidates. FD_SETSIZE caps what one select() can watch; a host
    // with more addresses than that simply gets them in waves as earlier ones
    // drop out, which is still strictly better than the old behaviour.
    struct CCandidate
    {
        SOCKET Socket;
        const ADDRINFOEXW* Addr;
    };
    CCandidate pending[FD_SETSIZE];
    int pendingCount = 0;

    SOCKET s = INVALID_SOCKET;
    const ADDRINFOEXW* winner = NULL;
    ADDRINFOEXW* next = ai; // the next candidate not yet started
    BOOL cancelled = FALSE;
    BOOL timedOut = FALSE;
    BOOL anyRefused = FALSE; // at least one candidate answered with an error
    DWORD lastStartTick = 0;

    while (s == INVALID_SOCKET && !cancelled && !timedOut)
    {
        DWORD now = GetTickCount();

        // (1) start the next candidate when it is due: immediately if nothing is
        //     pending (so a healthy host is as fast as it ever was), otherwise
        //     once the stagger has elapsed
        while (next != NULL && pendingCount < FD_SETSIZE &&
               (pendingCount == 0 || now - lastStartTick >= staggerMs))
        {
            ADDRINFOEXW* p = next;
            next = next->ai_next;
            SOCKET cand = socket(p->ai_family, p->ai_socktype, p->ai_protocol);
            if (cand == INVALID_SOCKET)
                continue;
            u_long nonblock = 1;
            ioctlsocket(cand, FIONBIO, &nonblock);
            lastStartTick = now;
            int cr = connect(cand, p->ai_addr, (int)p->ai_addrlen);
            if (cr == 0) // connected straight away
            {
                s = cand;
                winner = p;
                break;
            }
            if (WSAGetLastError() != WSAEWOULDBLOCK)
            {
                closesocket(cand); // refused or unusable - not worth waiting on
                anyRefused = TRUE;
                continue;
            }
            pending[pendingCount].Socket = cand;
            pending[pendingCount].Addr = p;
            pendingCount++;
        }
        if (s != INVALID_SOCKET)
            break;

        if (pendingCount == 0 && next == NULL)
            break; // every candidate has been tried and none is still pending

        // (2) wait on ALL pending candidates at once, in short slices. The slice
        //     is what keeps cancellation prompt: a cancel is only a flag.
        if (IsCancelRequested())
        {
            cancelled = TRUE;
            break;
        }
        DWORD elapsed = GetTickCount() - startTick;
        if (elapsed >= totalBudgetMs)
        {
            timedOut = TRUE;
            break;
        }
        DWORD remaining = totalBudgetMs - elapsed;
        DWORD waitMs = remaining < sliceMs ? remaining : sliceMs;
        if (next != NULL && waitMs > staggerMs)
            waitMs = staggerMs; // wake up in time to start the next candidate

        fd_set wfds, efds;
        FD_ZERO(&wfds);
        FD_ZERO(&efds);
        for (int i = 0; i < pendingCount; i++)
        {
            FD_SET(pending[i].Socket, &wfds);
            FD_SET(pending[i].Socket, &efds);
        }
        struct timeval tv;
        tv.tv_sec = (long)(waitMs / 1000);
        tv.tv_usec = (long)((waitMs % 1000) * 1000);
        int sel = select(0, NULL, &wfds, &efds, &tv);
        if (sel <= 0)
            continue; // slice expired (or select failed) - keep waiting / start the next

        // (3) collect the results: the first candidate that reports success wins,
        //     the ones that report an error are dropped from the pending set
        for (int i = 0; i < pendingCount;)
        {
            SOCKET cand = pending[i].Socket;
            if (!FD_ISSET(cand, &wfds) && !FD_ISSET(cand, &efds))
            {
                i++;
                continue;
            }
            int soErr = 0;
            int soLen = sizeof(soErr);
            getsockopt(cand, SOL_SOCKET, SO_ERROR, (char*)&soErr, &soLen);
            if (soErr == 0 && s == INVALID_SOCKET)
            {
                s = cand;
                winner = pending[i].Addr;
            }
            else
            {
                closesocket(cand);
                anyRefused = TRUE;
            }
            pending[i] = pending[--pendingCount]; // drop it from the pending set
        }
    }

    // Close every candidate that lost the race - nothing else will collect them
    // (Disconnect only ever closes the session's own socket).
    for (int i = 0; i < pendingCount; i++)
    {
        if (pending[i].Socket != s)
            closesocket(pending[i].Socket);
    }
    pendingCount = 0;

    if (s != INVALID_SOCKET && winner != NULL)
    {
        // The address that answered is worth recording: this loop used to log
        // nothing, which is why a host whose first address was black-holed
        // looked like a plain timeout.
        char addrText[NI_MAXHOST] = "";
        if (getnameinfo(winner->ai_addr, (socklen_t)winner->ai_addrlen, addrText,
                        sizeof(addrText), NULL, 0, NI_NUMERICHOST) != 0)
            addrText[0] = 0;
        LogFmt("Connected to %s:%d", addrText[0] != 0 ? addrText : Params.Host, Params.Port);
    }

    // feature 051 (D4/F3): the winning socket deliberately STAYS non-blocking: the
    // link waits for it in short pieces, so that the time-out and a cancel count.

    // FreeAddrInfoExW only after the loop is done with the addresses: a pending
    // candidate holds a pointer into this list for the whole wait.
    FreeAddrInfoExW(ai);
    winner = NULL; // dangling past FreeAddrInfoExW - do not use below

    if (s == INVALID_SOCKET)
    {
        if (cancelled)
        {
            SplU8CopyTrunc(LastErrorText, sizeof(LastErrorText), LoadStrU8(IDS_CANCELLED));
            if (result != NULL)
                *result = crCancelled;
            return FALSE;
        }
        // feature 054: a budget that ran out is only a timeout when nothing ever
        // answered. If some address did answer - with a refusal - that is the more
        // useful thing to tell the user, even if a different address was still
        // being waited on when the budget expired.
        if (timedOut && !anyRefused)
        {
            SplU8CopyTrunc(LastErrorText, sizeof(LastErrorText), LoadStrU8(IDS_ERR_TIMEOUT));
            if (result != NULL)
                *result = crTimeout;
            return FALSE;
        }
        _snprintf_s(LastErrorText, _TRUNCATE, LoadStrU8(IDS_ERR_CONNECT), Params.Host, Params.Port);
        SplU8TrimTornTail(LastErrorText);
        if (result != NULL)
            *result = crConnectFailed;
        return FALSE;
    }
    *connected = s;
    return TRUE;
}

// feature 051 (FR-003/SC-004), feature 573: only a flag. Whoever waits for the server asks for it
// some ten times a second (StopWaiting); nobody touches the socket of a link that is in use.
void CSFTPSession::RequestCancel()
{
    InterlockedExchange(&CancelRequested, 1);
}

// Asked by the link while it waits for the server, on the thread that waits: does the user want to
// stop? In an operation it is the Close button of the wait window of the main program (FALSE when this
// thread has shown none); reading it changes nothing, the operation asks for it again itself.
BOOL CSFTPSession::StopWaiting(void* context)
{
    return ((CSFTPSession*)context)->IsCancelRequested() || SalamanderGeneral->GetSafeWaitWindowClosePressed();
}

// feature 487: see the members' comment in session.h
void CSFTPSession::ClearHostKeyApproval()
{
    free(ApprovedHostKeyB64);
    ApprovedHostKeyB64 = NULL;
    free(ApprovedHost);
    ApprovedHost = NULL;
    ApprovedPort = 0;
    ApprovedHostKeyFingerprint[0] = 0;
    free(PendingHostKeyB64);
    PendingHostKeyB64 = NULL;
}

BOOL CSFTPSession::EvaluateHostKey(CSFTPHostKeyList* trustStore, CSFTPConnectResult* result)
{
    char* keyB64 = NULL;
    unsigned char sha[32];
    const char* typeName = NULL;
    if (!Link.GetHostKey(&keyB64, sha, &typeName))
    {
        SplU8CopyTrunc(LastErrorText, sizeof(LastErrorText), LoadStrU8(IDS_ERR_NOHOSTKEY));
        if (result != NULL)
            *result = crHostKeyRejected;
        return FALSE;
    }
    char fingerprint[128];
    FormatSHA256Fingerprint(sha, fingerprint, sizeof(fingerprint));

    char storedFp[128];
    storedFp[0] = 0;
    CSFTPHostKeyMatch m = trustStore->Match(Params.Host, Params.Port, keyB64, storedFp, sizeof(storedFp));

    BOOL ok = FALSE;
    if (m == hkmMatch)
    {
        LogFmt("Host key verified (%s %s).", typeName, fingerprint);
        ok = TRUE;
    }
    else
    {
        if (SalSshHostKeyApprovalCovers(ApprovedHost, ApprovedPort, ApprovedHostKeyB64,
                                        Params.Host, Params.Port, keyB64))
        {
            // The user already confirmed exactly this key on the UI thread for the current
            // connect (feature 051: the worker re-runs the attempt afterwards; feature 487:
            // the approval is the key itself, never "any key").
            LogFmt("Host key %s (%s) accepted by the user.", typeName, fingerprint);
            ok = TRUE;
        }
        else
        {
            // feature 051 (D4): no dialogs on the worker thread - hand the decision
            // to the UI thread, which prompts and retries the attempt. Nothing is sent
            // on this connection: authentication is never reached.
            BOOL approved = (ApprovedHostKeyB64 != NULL);
            if (approved) // feature 487: the key changed between two rounds of one connect
                LogFmt("Host key %s (%s) differs from the key accepted for this connection (%s) - "
                       "asking again.",
                       typeName, fingerprint, ApprovedHostKeyFingerprint);
            HostKeyInfo.Changed = SalSshHostKeyAskAsChanged(m == hkmMismatch, approved);
            lstrcpynA(HostKeyInfo.TypeName, typeName, sizeof(HostKeyInfo.TypeName));
            lstrcpynA(HostKeyInfo.Fingerprint, fingerprint, sizeof(HostKeyInfo.Fingerprint));
            lstrcpynA(HostKeyInfo.StoredFingerprint,
                      approved ? ApprovedHostKeyFingerprint : ((m == hkmMismatch) ? storedFp : ""),
                      sizeof(HostKeyInfo.StoredFingerprint));
            // the whole blob (not a copy cut to a buffer): what Trust stores and the approval holds
            free(PendingHostKeyB64);
            PendingHostKeyB64 = keyB64;
            keyB64 = NULL;
            Prompt = cpHostKey;
            SplU8CopyTrunc(LastErrorText, sizeof(LastErrorText), LoadStrU8(IDS_ERR_HOSTKEYDECLINED));
            if (result != NULL)
                *result = crHostKeyRejected;
        }
    }
    free(keyB64);
    return ok;
}

// CF-9: read a whole file (given a UTF-8 path) into a heap buffer via the W file
// API, so non-ASCII / long private-key paths work. Returns TRUE with *data/*len set;
// the caller frees *data (and should wipe it - it holds private-key bytes).
static BOOL ReadKeyFileU8(const char* u8path, char** data, DWORD* len)
{
    *data = NULL;
    *len = 0;
    WCHAR* w = SplU8ToWExtAlloc(u8path);
    if (w == NULL)
        return FALSE;
    HANDLE h = CreateFileW(w, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING,
                           FILE_ATTRIBUTE_NORMAL, NULL);
    free(w);
    if (h == INVALID_HANDLE_VALUE)
        return FALSE;
    LARGE_INTEGER size;
    // feature 572: a key is a few kB
    if (!GetFileSizeEx(h, &size) || size.QuadPart <= 0 || size.QuadPart > 256 * 1024)
    {
        CloseHandle(h);
        return FALSE;
    }
    DWORD n = (DWORD)size.QuadPart;
    char* buf = (char*)malloc(n);
    if (buf == NULL)
    {
        CloseHandle(h);
        return FALSE;
    }
    DWORD got = 0;
    BOOL ok = ReadFile(h, buf, n, &got, NULL) && got == n;
    CloseHandle(h);
    if (!ok)
    {
        // CF-14 / feature 051 (U9): the buffer may already hold part of the
        // private key - wipe before releasing it, like the success path does.
        SecureZeroMemory(buf, n);
        free(buf);
        return FALSE;
    }
    *data = buf;
    *len = n;
    return TRUE;
}

// feature 573: the link ended during the login - 'refused' FALSE: nothing was refused, the line or the server is the
// trouble. TRUE: a secret was sent, and a server that only closes the connection then does not take it.
BOOL CSFTPSession::LoginLost(CSFTPConnectResult* result, BOOL refused)
{
    if (refused && Link.GetError() == sleLost)
    {
        SplU8CopyTrunc(LastErrorText, sizeof(LastErrorText), LoadStrU8(IDS_ERR_AUTHPASSWORD));
        if (result != NULL)
            *result = crAuthPassword;
        return FALSE;
    }
    SetLastErrorFromLink(NULL);
    SetLastErrorLost(LastErrorText);
    if (result != NULL)
        *result = crTimeout;
    return FALSE;
}

BOOL CSFTPSession::Authenticate(CSFTPConnectResult* result)
{
    KbdPasswordUsed = KbdStopped = UserAsked = FALSE;
    BOOL ok = AuthenticateSteps(result);
    if (!ok && KbdStopped)
    {
        Link.Kill(sleCancelled, "Stopped by the user"); // not even a goodbye goes to the server
        if (!IsCancelRequested())
        {
            SplU8CopyTrunc(LastErrorText, sizeof(LastErrorText), LoadStrU8(IDS_ERR_LOGINREFUSED));
            if (result != NULL)
                *result = crAuthFailed;
        }
    }
    return ok;
}

BOOL CSFTPSession::AuthenticateSteps(CSFTPConnectResult* result)
{
    // discover which methods the server offers
    CSshLoginResult got = Link.LoginStart(Params.User);
    if (got == slrFailed)
        return LoginLost(result, FALSE);
    if (got == slrOk)
    {
        Log("The server lets this user in without a login.");
        return TRUE;
    }
    int methods = Link.GetLoginMethods(); // SSH_LOGIN_...
    BOOL stepAccepted = FALSE; // feature 531: the server accepted a first step and wants another one

    if (Params.AuthMethod == saPrivateKey)
    {
        if ((methods & SSH_LOGIN_KEY) == 0)
        {
            SplU8CopyTrunc(LastErrorText, sizeof(LastErrorText), LoadStrU8(IDS_ERR_NOAUTHMETHOD));
            if (result != NULL)
                *result = crNoAuthMethod;
            return FALSE;
        }
        // CF-9: the key path is UTF-8; check existence via the W API (the ANSI
        // one mangles non-ACP paths and would falsely report "not found").
        WCHAR* wKeyFile = SplU8ToWExtAlloc(Params.KeyFile);
        BOOL keyExists = wKeyFile != NULL && GetFileAttributesW(wKeyFile) != INVALID_FILE_ATTRIBUTES;
        free(wKeyFile);
        if (!keyExists)
        {
            _snprintf_s(LastErrorText, _TRUNCATE, LoadStrU8(IDS_ERR_KEYFILEMISSING), Params.KeyFile);
            SplU8TrimTornTail(LastErrorText);
            if (result != NULL)
                *result = crKeyFileMissing;
            return FALSE;
        }
        // feature 017 (K1) / feature 051 (FR-007): reject a key file this build
        // cannot use up front - format AND, for OpenSSH containers, the algorithm
        // inside - with a text that says what is wrong with it.
        int keyReason = 0;
        char keyType[64] = "";
        if (!KeyFileSupported(Params.KeyFile, &keyReason, keyType, sizeof(keyType)))
        {
            if (keyReason == IDS_ERR_KEYTYPEUNSUP && keyType[0] != 0)
                _snprintf_s(LastErrorText, _TRUNCATE, LoadStrU8(keyReason), keyType); // keyType: ASCII, from the key file's header
            else
                SplU8CopyTrunc(LastErrorText, sizeof(LastErrorText),
                               LoadStrU8(keyReason != 0 ? keyReason : IDS_ERR_KEYUNUSABLE));
            if (result != NULL)
                *result = crAuthKey;
            return FALSE;
        }
        // CF-9: load the key bytes via the W API so non-ASCII / long key paths work
        char* keyData = NULL;
        DWORD keyDataLen = 0;
        if (!ReadKeyFileU8(Params.KeyFile, &keyData, &keyDataLen))
        {
            SplU8CopyTrunc(LastErrorText, sizeof(LastErrorText), LoadStrU8(IDS_ERR_KEYUNUSABLE)); // the server was not asked
            if (result != NULL)
                *result = crAuthKey;
            return FALSE;
        }

        ssh_key_struct* key = NULL;
        CSshKeyResult loaded = SshLoadKey(keyData, (int)keyDataLen, Params.Passphrase, &key);
        SecureZeroMemory(keyData, keyDataLen); // wipe private-key bytes
        free(keyData);
        if (loaded != skrOk)
        {
            // FR-005: a key that cannot be decrypted is not a rejected key. Feature 572: nor is its
            // passphrase wrong when it is of a kind or an encryption nobody here can read.
            // feature 051: this runs on the connect worker, so it never prompts - it tells the UI
            // thread what to ask for (D5); only when the passphrase is the trouble (feature 572).
            Log("Private key could not be loaded or unlocked.");
            SplU8CopyTrunc(LastErrorText, sizeof(LastErrorText),
                           loaded == skrMemory ? LOW_MEMORY : LoadStrU8(loaded == skrUnusable   ? IDS_ERR_KEYUNUSABLE
                                                                      : loaded == skrMismatch ? IDS_ERR_KEYMISMATCH
                                                                                              : IDS_ERR_KEYUNLOCK));
            if (result != NULL)
                *result = crKeyUnlock;
            if (loaded == skrLocked)
                Prompt = cpPassphrase; // ask for the passphrase and retry
            return FALSE;
        }

        // feature 572: 'maybeSha1Only' - a server that does not say which signatures it knows was asked with both
        // SHA-2 ones, or it says that it knows none for an RSA key
        BOOL maybeSha1Only = FALSE;
        got = Link.LoginKey(Params.User, key, &maybeSha1Only);
        SshFreeKey(key);
        if (got == slrOk)
        {
            Log("Authenticated with private key.");
            return TRUE;
        }
        if (got == slrFailed)
            return LoginLost(result, FALSE);

        // feature 531: a server that wants a second step answers an accepted key with a "failure"
        // too: with its flag of a partial success, or only by naming the key no more
        int left = got == slrSha1Only ? methods : Link.GetLoginMethods(); // (the key was not sent: nothing was accepted or refused)
        if (got == slrPartial || (left & SSH_LOGIN_KEY) == 0)
        {
            Log("The server accepted the private key and asks for another step.");
            methods = left;
            stepAccepted = TRUE;
        }
        else
        {
            // FR-006: the server refused the key. When it also offers password
            // authentication, the UI thread offers that instead of sending the user
            // back into the connection profile.
            int reason = maybeSha1Only ? IDS_ERR_KEYSHA1MAYBE : got == slrSha1Only ? IDS_ERR_KEYSHA1
                                                                                   : IDS_ERR_AUTHKEY;
            Log(got == slrSha1Only ? "The server announces no SHA-2 signature for an RSA key, and SHA-1 is not used."
                                   : "Server rejected the private key.");
            SplU8CopyTrunc(LastErrorText, sizeof(LastErrorText), LoadStrU8(reason));
            TellKeyError = reason != IDS_ERR_AUTHKEY;
            if (result != NULL)
                *result = crAuthKey;
            if (methods & SSH_LOGIN_PASSWORD)
            {
                ServerOffersPassword = TRUE;
                Prompt = cpPassword;
            }
            return FALSE;
        }
    }

    // The steps in the order the server allows: the plain password, then keyboard-interactive. Each
    // answer of the server names what is left (feature 531): a method that disappeared was accepted,
    // also when the server does not set its flag of a partial success. Each method is used once. After
    // a key the questions of the server come first - they say what is wanted.
    BOOL passwordDone = FALSE, kbdDone = FALSE;
    BOOL expired = FALSE; // feature 575: the server takes the password no more, it wants a new one
    for (;;)
    {
        BOOL usePassword = !passwordDone && (methods & SSH_LOGIN_PASSWORD);
        BOOL useKbd = !kbdDone && (methods & SSH_LOGIN_QUESTIONS);
        if (usePassword && useKbd && Params.Password[0] == 0)
            usePassword = FALSE;
        if (!usePassword && !useKbd)
            break;
        if (usePassword)
        {
            passwordDone = TRUE;
            if (Params.Password[0] == 0 && stepAccepted)
            {
                // the password as the second step: known to nobody yet, used for this login only
                CSFTPKbdQuestion q;
                q.Name = q.Instruction = q.Prompt = L"";
                q.PasswordFor = Params.User;
                q.Echo = FALSE;
                BOOL answered = AskUser(&q);
                if (answered)
                    got = Link.LoginPassword(Params.User, q.Answer);
                SecureZeroMemory(q.Answer, sizeof(q.Answer));
                if (!answered)
                {
                    KbdStopped = TRUE;
                    return FALSE;
                }
            }
            else
                got = Link.LoginPassword(Params.User, Params.Password);
            if (Link.PasswordExpired())
            {
                // (the questions of the server, when it offers them, are the way to set a new one)
                Log("The server says that the password has expired and has to be changed.");
                expired = TRUE;
            }
        }
        else
        {
            kbdDone = TRUE;
            const int MAX_KBD_ROUNDS = 50; // a server that asks for ever; also rounds without a question count
            got = Link.LoginQuestions(Params.User);
            for (int round = 0; got == slrQuestions; round++)
            {
                if (round == MAX_KBD_ROUNDS)
                {
                    Log("The server asks without an end.");
                    Link.Kill(sleLost, "The server asks without an end");
                    return LoginLost(result, FALSE);
                }
                if (!AnswerKbdQuestions())
                {
                    KbdStopped = TRUE;
                    return FALSE;
                }
                got = Link.SendAnswers();
            }
        }
        if (got == slrOk)
        {
            Log(usePassword ? "Authenticated with password." : "Authenticated with keyboard-interactive.");
            return TRUE;
        }
        if (got == slrFailed && expired && !IsCancelRequested()) // (many servers close then)
            break;
        if (got == slrFailed) // after an answer of the user: the server did not wait for it (a login time limit)
            return LoginLost(result, !UserAsked && Params.Password[0] != 0);
        int left = Link.GetLoginMethods();
        if (got == slrPartial || (left & (usePassword ? SSH_LOGIN_PASSWORD : SSH_LOGIN_QUESTIONS)) == 0)
        {
            Log("The server accepted this step and asks for another one.");
            stepAccepted = TRUE;
        }
        methods = left;
    }

    // a refused answer or a step this program cannot do is not a wrong password
    BOOL refused = UserAsked || stepAccepted || expired;
    SplU8CopyTrunc(LastErrorText, sizeof(LastErrorText),
                   LoadStrU8(expired ? IDS_ERR_PASSWORDEXPIRED : refused ? IDS_ERR_LOGINREFUSED
                                                                         : IDS_ERR_AUTHPASSWORD));
    if (result != NULL)
        *result = refused ? crAuthFailed : crAuthPassword;
    return FALSE;
}

// feature 051 (D4): one complete NON-INTERACTIVE connect attempt. Runs on the
// connect worker thread, so it must never show UI: when the user has to decide
// something it stops and sets 'Prompt', and the UI thread retries the attempt
// with the answer applied.
BOOL CSFTPSession::ConnectAttempt(CSFTPHostKeyList* trustStore, CSFTPConnectResult* result)
{
    if (result != NULL)
        *result = crOk;
    Prompt = cpNone;
    ServerOffersPassword = FALSE;
    TellKeyError = FALSE;

    LogFmt("Connecting to %s:%d as %s ...", Params.Host, Params.Port, Params.User);

    SOCKET s;
    if (!OpenSocket(&s, result))
    {
        Log(LastErrorText);
        return FALSE;
    }

    // (the setting for compression changes nothing, as before feature 573: compression has never been built in)
    CSshLink::CParams link;
    memset(&link, 0, sizeof(link));
    link.Socket = s; // it is the link's from here on, also after a failure
    const int timeoutMs = (Params.OperationTimeoutSec > 0 ? Params.OperationTimeoutSec : 30) * 1000;
    link.TimeoutMs = Params.Hurry ? min(timeoutMs, (int)CSFTPConnectParams::HURRY_MS) : timeoutMs;
    link.Stop = StopWaiting;
    link.StopContext = this;
    if (!Link.Connect(&link))
    {
        SetLastErrorFromLink(LoadStrU8(IDS_ERR_HANDSHAKE));
        Log(LastErrorText);
        if (result != NULL)
            *result = crHandshakeFailed;
        Disconnect();
        return FALSE;
    }
    Link.SetTimeout(timeoutMs); // the server lives
    char agreed[300];
    Link.GetAgreed(agreed, sizeof(agreed));
    LogFmt("Agreed with the server: %s", agreed);

    if (!EvaluateHostKey(trustStore, result))
    {
        Log(LastErrorText);
        Disconnect();
        return FALSE;
    }

    if (!Authenticate(result))
    {
        Log(LastErrorText);
        Disconnect();
        return FALSE;
    }

    if (Link.StartSftp() != sleNone)
    {
        SetLastErrorFromLink(LoadStrU8(IDS_ERR_SFTPINIT));
        Log(LastErrorText);
        if (result != NULL)
            *result = crSFTPInitFailed;
        Disconnect();
        return FALSE;
    }

    SftpStarted = TRUE;
    Connected = TRUE;
    Log("SFTP session established.");
    return TRUE;
}

// ---------------------------------------------------------------------------
// feature 051 (D4): connect on a worker thread, prompt+decide on the UI thread
// ---------------------------------------------------------------------------

struct CSFTPConnectThreadCtx
{
    CSFTPSession* Session;
    CSFTPHostKeyList* TrustStore;
    CSFTPConnectResult Result;
    BOOL Ok;
};

unsigned __stdcall SFTPConnectThreadProc(void* param)
{
    CSFTPConnectThreadCtx* ctx = (CSFTPConnectThreadCtx*)param;
    CALL_STACK_MESSAGE_NONE
    ctx->Ok = ctx->Session->ConnectAttempt(ctx->TrustStore, &ctx->Result);
    OPENSSL_thread_stop(); // feature 572: what OpenSSL keeps for this thread; the library has no DllMain that would do it
    return 0;
}

// Runs one attempt on a worker thread. The UI thread shows the plugin's standard
// wait window and polls its Close button; pressing it sets a flag the worker looks
// at while it waits, so a stalled server can no longer freeze the app (FR-002) and
// cancel takes effect in about a second (SC-004).
BOOL CSFTPSession::RunConnectAttemptOnWorker(HWND parent, CSFTPHostKeyList* trustStore,
                                             CSFTPConnectResult* result)
{
    InterlockedExchange(&CancelRequested, 0);

    // feature 531: how a question of the server gets from the worker to the user (AskUser)
    UserParent = parent;
    UserThreadID = GetCurrentThreadId();
    AskEvent = CreateEventW(NULL, FALSE, FALSE, NULL);
    AnswerEvent = CreateEventW(NULL, FALSE, FALSE, NULL);
    if (AskEvent == NULL || AnswerEvent == NULL)
        UserParent = NULL; // nothing can be asked; a login without questions still works

    CSFTPConnectThreadCtx ctx;
    ctx.Session = this;
    ctx.TrustStore = trustStore;
    ctx.Result = crOk;
    ctx.Ok = FALSE;

    uintptr_t th = _beginthreadex(NULL, 0, SFTPConnectThreadProc, &ctx, 0, NULL);
    if (th == 0)
    {
        // cannot spawn the worker - fall back to a direct attempt so the feature
        // still works (it is then as blocking as it was before this change)
        BOOL direct = ConnectAttempt(trustStore, result);
        ForgetUser();
        if (!direct && IsCancelRequested() && result != NULL)
            *result = crCancelled; // a question was cancelled
        return direct;
    }

    HANDLE hThread = (HANDLE)th;
    char waitText[512];
    _snprintf_s(waitText, _TRUNCATE, LoadStrU8(IDS_CONNECTING), Params.Host); // feature 130: UTF-8 like the host
    SplU8TrimTornTail(waitText);
    SalamanderGeneral->CreateSafeWaitWindow(waitText, LoadStrU8(IDS_PLUGINNAME), 500, TRUE,
                                            SalamanderGeneral->GetMainWindowHWND());
    HANDLE waitFor[2] = {hThread, AskEvent};
    for (;;)
    {
        DWORD w = WaitForMultipleObjects(UserParent != NULL ? 2 : 1, waitFor, FALSE, 100);
        if (w == WAIT_OBJECT_0)
            break;
        if (w == WAIT_OBJECT_0 + 1)
        {
            // feature 531: the worker waits for the answer; the wait window would lie over the dialog
            BOOL closePressed = SalamanderGeneral->GetSafeWaitWindowClosePressed();
            SalamanderGeneral->DestroySafeWaitWindow();
            QuestionAnswered = !closePressed && !IsCancelRequested() &&
                               ShowKbdQuestion(UserParent, Params.Host, Params.User, Question);
            SetEvent(AnswerEvent);
            SalamanderGeneral->CreateSafeWaitWindow(waitText, LoadStrU8(IDS_PLUGINNAME), 500, TRUE,
                                                    SalamanderGeneral->GetMainWindowHWND());
            continue;
        }
        if (SalamanderGeneral->GetSafeWaitWindowClosePressed())
        {
            if (!IsCancelRequested())
                Log("Connect cancelled by the user.");
            RequestCancel();
        }
    }
    SalamanderGeneral->DestroySafeWaitWindow();
    ::CloseHandle(hThread); // the Win32 one - CSFTPSession has its own CloseHandle
    ForgetUser();

    if (result != NULL)
        *result = ctx.Result;
    if (IsCancelRequested())
    {
        if (ctx.Ok) // feature 573: pressed while the last step succeeded; kept, the flag would end the next request
            Disconnect();
        ctx.Ok = FALSE;
        SplU8CopyTrunc(LastErrorText, sizeof(LastErrorText), LoadStrU8(IDS_CANCELLED));
        if (result != NULL)
            *result = crCancelled;
    }
    return ctx.Ok;
}

void CSFTPSession::ForgetUser()
{
    UserParent = NULL;
    if (AskEvent != NULL)
        ::CloseHandle(AskEvent);
    if (AnswerEvent != NULL)
        ::CloseHandle(AnswerEvent);
    AskEvent = AnswerEvent = NULL;
}

// UI-side orchestrator: repeats the non-interactive attempt, servicing whatever
// the previous one asked the user for (host key, passphrase, password fallback).
// Every dialog is shown here, on the UI thread; the worker never prompts.
BOOL CSFTPSession::Connect(HWND parent, const CSFTPConnectParams* params,
                           CSFTPHostKeyList* trustStore, CSFTPConnectResult* result)
{
    // feature 531: a question of the server is shown while the worker is inside the SSH library; a
    // message handled meanwhile must not start another connect on the same session
    if (ConnectRunning || Transfer != NULL) // (feature 574: nor during a transfer)
    {
        TRACE_E("CSFTPSession::Connect(): the session is just being connected");
        SplU8CopyTrunc(LastErrorText, sizeof(LastErrorText), LoadStrU8(IDS_ERR_NOTCONNECTED));
        if (result != NULL)
            *result = crCancelled;
        return FALSE;
    }
    ConnectRunning = TRUE;
    BOOL ok = ConnectRounds(parent, params, trustStore, result);
    ConnectRunning = FALSE;
    return ok;
}

BOOL CSFTPSession::ConnectRounds(HWND parent, const CSFTPConnectParams* params,
                                 CSFTPHostKeyList* trustStore, CSFTPConnectResult* result)
{
    if (params != NULL && params != &Params)
        Params = *params;

    ClearHostKeyApproval(); // feature 487: an approval lasts one connect
    const int MAX_ROUNDS = 5; // host key + passphrase retries + password fallback
    for (int round = 0; round < MAX_ROUNDS; round++)
    {
        CSFTPConnectResult res = crOk;
        if (RunConnectAttemptOnWorker(parent, trustStore, &res))
        {
            if (result != NULL)
                *result = crOk;
            return TRUE;
        }
        if (result != NULL)
            *result = res;
        // feature 572: after the last round an answer would not be used any more, so nothing is asked
        if (res == crCancelled || Prompt == cpNone || parent == NULL || round == MAX_ROUNDS - 1)
            return FALSE;

        if (Prompt == cpHostKey)
        {
            if (PendingHostKeyB64 == NULL) // cannot happen (EvaluateHostKey keeps it); fail closed
            {
                if (result != NULL)
                    *result = crHostKeyRejected;
                return FALSE;
            }
            int choice = ShowHostKeyDialog(parent, HostKeyInfo.Changed, Params.Host, Params.Port,
                                           HostKeyInfo.TypeName, HostKeyInfo.Fingerprint,
                                           HostKeyInfo.Changed ? HostKeyInfo.StoredFingerprint : NULL);
            if (choice == IDB_HOSTKEY_TRUST)
            {
                BOOL stored = trustStore->Trust(Params.Host, Params.Port, HostKeyInfo.TypeName,
                                                PendingHostKeyB64, HostKeyInfo.Fingerprint);
                LogFmt(stored ? "Host key %s (%s) accepted and stored." : "Host key %s (%s) accepted, but it could not be stored.",
                       HostKeyInfo.TypeName, HostKeyInfo.Fingerprint);
                if (!stored) // feature 575: it was told as stored
                    SalamanderGeneral->SalMessageBox(parent, LoadStrU8(IDS_HOSTKEY_NOTSTORED), LoadStrU8(IDS_SFTPERRORTITLE),
                                                     MB_OK | MB_ICONWARNING);
            }
            else if (choice != IDB_HOSTKEY_ONCE)
            {
                Log("Host key rejected by user - connection aborted.");
                SplU8CopyTrunc(LastErrorText, sizeof(LastErrorText), LoadStrU8(IDS_ERR_HOSTKEYDECLINED));
                if (result != NULL)
                    *result = crHostKeyRejected;
                return FALSE;
            }
            // feature 487: accepted for the remainder of this connect - exactly this key, host
            // and port (also after Trust: a store that could not record it changes nothing)
            char* key = PendingHostKeyB64;
            PendingHostKeyB64 = NULL;
            ClearHostKeyApproval();
            ApprovedHostKeyB64 = key;
            ApprovedHost = _strdup(Params.Host); // NULL on no memory: the approval covers nothing
            ApprovedPort = Params.Port;
            lstrcpynA(ApprovedHostKeyFingerprint, HostKeyInfo.Fingerprint, sizeof(ApprovedHostKeyFingerprint));
            continue;
        }

        if (Prompt == cpPassphrase)
        {
            // FR-005: the key could not be unlocked - ask again and retry.
            char prompt[1024];
            _snprintf_s(prompt, _TRUNCATE,
                        LoadStrU8(Params.Passphrase[0] ? IDS_ENTERPASSPHRASE_RETRY : IDS_ENTERPASSPHRASE),
                        Params.KeyFile);
            SplU8TrimTornTail(prompt);
            SecureZeroMemory(Params.Passphrase, sizeof(Params.Passphrase));
            if (!ShowPasswordPrompt(parent, prompt, Params.Passphrase, sizeof(Params.Passphrase)))
                return FALSE; // cancelled: keep the key-unlock error
            continue;
        }

        if (Prompt == cpPassword)
        {
            // FR-006: the server refused the key but offers password auth.
            // feature 572: a key that worked before is refused because of SHA-1 - say so, the question
            // for a password alone would not
            if (TellKeyError)
                SalamanderGeneral->SalMessageBox(parent, LastErrorText, LoadStrU8(IDS_SFTPERRORTITLE), MB_OK | MB_ICONWARNING);
            char prompt[512];
            _snprintf_s(prompt, _TRUNCATE, LoadStrU8(IDS_ENTERPASSWORD), Params.User);
            SplU8TrimTornTail(prompt);
            SecureZeroMemory(Params.Password, sizeof(Params.Password));
            if (!ShowPasswordPrompt(parent, prompt, Params.Password, sizeof(Params.Password)))
            {
                if (TellKeyError && result != NULL)
                    *result = crCancelled; // the key error was shown above
                return FALSE; // declined: the attempt ends with the key error
            }
            Params.AuthMethod = saPassword;
            continue;
        }
        return FALSE;
    }
    return FALSE;
}

BOOL CSFTPSession::Reconnect(HWND parent, CSFTPHostKeyList* trustStore, CSFTPConnectResult* result)
{
    if (!ConnectRunning)
        Disconnect();
    LogFmt(LoadStrU8(IDS_RECONNECTING), Params.Host); // feature 130: the log is one UTF-8 text
    return Connect(parent, &Params, trustStore, result);
}

void CSFTPSession::Disconnect()
{
    if (UsedByOther()) // feature 574: the worker's connection is not taken away (CSFTPTransfer::EndNow ends it)
        return;
    // feature 573: says goodbye when the connection lives and never waits for the server, so closing a
    // panel takes no time even when the server is gone (051, 220). Everything of the connection is freed,
    // the files left open on it too.
    Link.Close();
    Connected = SftpStarted = FALSE;
}

BOOL CSFTPSession::RealPath(const char* path, char* absPath, int absPathSize)
{
    if (NoRequest(TRUE) || PathTooLong(path, NULL, TRUE)) // feature 140: nothing is sent on a dead session
        return FALSE;
    if (Link.RealPath(path, absPath, absPathSize) > 0)
        return TRUE;
    NoteFailure(FALSE); // feature 140: a timed-out request ends the session (the caller asks IsConnected())
    // fall back to the requested path
    lstrcpynA(absPath, (path != NULL && path[0]) ? path : "/", absPathSize);
    return path != NULL && path[0] != 0;
}

char* CSFTPSession::RealPathAlloc(const char* path)
{
    if (NoRequest(TRUE) || PathTooLong(path, NULL, TRUE))
        return NULL;
    const int size = SFTP_REMOTE_PATH_MAX + 1;
    char* buf = (char*)malloc(size);
    int len = buf != NULL ? Link.RealPath(path, buf, size) : 0;
    if (len > 0)
    {
        char* real = (char*)realloc(buf, (size_t)len + 1); // (smaller)
        return real != NULL ? real : buf;
    }
    free(buf);
    if (len < 0)
        NoteFailure(FALSE);
    return NULL;
}

#ifdef _DEBUG
// feature 133, probe seam (debug builds only): TC_SFTP_PROBE_LIST_FAIL = "<suffix>;<entry>;<times>"
// makes the read of the <entry>-th name (counted without "." and "..") of a directory whose
// path ends with <suffix> fail, for the first <times> listings of such a directory in this
// process. Returns the entry number to fail at, or 0.
static int ProbeListFailAt(const char* path)
{
    static int timesLeft = -1; // -1 = the variable was not read yet
    static char suffix[200];
    static int entry = 0;
    if (timesLeft == -1)
    {
        char buf[300];
        timesLeft = 0;
        DWORD n = GetEnvironmentVariableA("TC_SFTP_PROBE_LIST_FAIL", buf, sizeof(buf));
        if (n > 0 && n < sizeof(buf))
        {
            char* s1 = strchr(buf, ';');
            char* s2 = s1 != NULL ? strchr(s1 + 1, ';') : NULL;
            if (s2 != NULL && (size_t)(s1 - buf) < sizeof(suffix))
            {
                *s1 = 0;
                lstrcpynA(suffix, buf, sizeof(suffix));
                entry = atoi(s1 + 1);
                timesLeft = atoi(s2 + 1);
            }
        }
    }
    if (timesLeft <= 0 || entry <= 0)
        return 0;
    size_t pl = strlen(path), sl = strlen(suffix);
    if (pl < sl || strcmp(path + pl - sl, suffix) != 0)
        return 0;
    timesLeft--;
    return entry;
}
#endif // _DEBUG

BOOL CSFTPSession::ListDir(const char* path, TIndirectArray<CSFTPDirEntry>* entries, volatile BOOL* cancel)
{
    if (NoRequest() || PathTooLong(path)) // feature 140
        return FALSE;
#ifdef _DEBUG
    int probeFailAt = ProbeListFailAt(path);
    int probeRead = 0;
#endif

    CSftpFile* dir;
    if (Link.Open(path, SFTP_OPEN_DIRECTORY, 0, &dir) != sleNone)
    {
        RequestFailed("opendir");
        if (Link.GetError() != sleCancelled || cancel == NULL)
            return FALSE;
        *cancel = TRUE; // the server did not answer after the user's stop
        return TRUE;
    }

    char nameBuf[2048];
    char longEntry[2048];
    CSftpAttrs attrs;
    // feature 133: the listing is complete only when the server said "no more entries". A
    // failed read and low memory used to leave the loop like the end of the directory did -
    // the part read so far was returned as the whole directory. A stop asked by the user
    // stays what it was: TRUE with the caller's 'cancel' set (every caller looks at it).
    BOOL complete = FALSE;
    BOOL stopped = FALSE;
    for (;;)
    {
        if (cancel != NULL && *cancel)
        {
            stopped = TRUE;
            break;
        }
        // also honor the safe-wait-window Close button so huge listings can be
        // aborted (GetSafeWaitWindowClosePressed is FALSE when no window is up)
        if (IsCancelRequested() || SalamanderGeneral->GetSafeWaitWindowClosePressed()) // (feature 574: a transfer)
        {
            if (cancel != NULL)
                *cancel = TRUE;
            stopped = TRUE;
            break;
        }
        int rc = Link.ReadDir(dir, nameBuf, sizeof(nameBuf), longEntry, sizeof(longEntry), &attrs); // a name is never cut
        BOOL probeFailed = FALSE;
#ifdef _DEBUG
        if (rc > 0 && probeFailAt > 0 && !IsDotOrDotDot(nameBuf) && ++probeRead == probeFailAt)
        {
            rc = sleTimeout; // the seam: this read "failed", on a session that lives
            probeFailed = TRUE;
        }
#endif
        CSftpReadDirStep step = SftpReadDirStep(rc);
        if (step == rdsEnd)
        {
            complete = TRUE;
            break;
        }
        if (step == rdsError)
        {
            if (probeFailed)
            {
                _snprintf_s(LastErrorText, _TRUNCATE, "readdir: error %d", rc);
                break;
            }
            RequestFailed("readdir"); // feature 140: a read that timed out or broke ends the session
            if (rc == sleCancelled && cancel != NULL)
            {
                *cancel = TRUE;
                stopped = TRUE;
            }
            break;
        }

        if (IsDotOrDotDot(nameBuf))
            continue;

        CSFTPDirEntry* e = new CSFTPDirEntry;
        if (e == NULL)
        {
            SplU8CopyTrunc(LastErrorText, sizeof(LastErrorText), LOW_MEMORY);
            break;
        }
        e->Name = _strdup(nameBuf);
        if (e->Name == NULL) // CF-19: e->Name is dereferenced when building paths
        {
            delete e;
            SplU8CopyTrunc(LastErrorText, sizeof(LastErrorText), LOW_MEMORY);
            break;
        }
        if (attrs.flags & SFTP_ATTR_PERMISSIONS)
        {
            e->Mode = attrs.permissions;
            e->HasMode = TRUE;
        }
        if (attrs.flags & SFTP_ATTR_SIZE)
        {
            e->Size = attrs.filesize;
            e->HasSize = TRUE;
        }
        if (attrs.flags & SFTP_ATTR_UIDGID)
        {
            e->Uid = attrs.uid;
            e->Gid = attrs.gid;
        }
        if (attrs.flags & SFTP_ATTR_ACMODTIME)
        {
            e->Mtime = (__int64)attrs.mtime;
            e->HasMtime = TRUE;
        }
        // parse owner/group text from the long listing entry (v3 style:
        // "perms links owner group size date name")
        if (longEntry[0] != 0)
        {
            char* tok = longEntry;
            char* fields[8];
            int nf = 0;
            while (nf < 8)
            {
                while (*tok == ' ' || *tok == '\t')
                    tok++;
                if (*tok == 0)
                    break;
                fields[nf++] = tok;
                while (*tok != 0 && *tok != ' ' && *tok != '\t')
                    tok++;
                if (*tok != 0)
                    *tok++ = 0;
            }
            if (nf >= 4)
            {
                e->Owner = _strdup(fields[2]);
                e->Group = _strdup(fields[3]);
            }
        }
        entries->Add(e);
        if (!entries->IsGood())
        {
            entries->ResetState();
            delete e;
            SplU8CopyTrunc(LastErrorText, sizeof(LastErrorText), LOW_MEMORY);
            break;
        }
    }
    const char* firstBad;
    int badNames = Link.GetBadNames(&firstBad);
    if (badNames > 0) // feature 575: such a name would lead out of the folder
        LogFmt("%d names with a slash in them were left out of the listing of %s; the first one: %s", badNames,
               CSFTPMsgText(path).Get(), CSFTPMsgText(firstBad).Get());
    // A close that fails changes nothing about the listing - the server has said "no more entries" -
    // but when it is the transport that failed, the session ends here and the caller's next request is
    // not sent (feature 140). A failed listing keeps the reason of its own failure.
    if (Connected && Link.CloseFile(dir) != sleNone)
        NoteFailure(!(complete || stopped));
    return complete || stopped;
}

BOOL CSFTPSession::Stat(const char* path, BOOL followSymlink, CSftpAttrs* attrs)
{
    memset(attrs, 0, sizeof(*attrs));
    if (NoRequest(TRUE) || PathTooLong(path, NULL, TRUE)) // feature 140: nothing is sent on a dead session
        return FALSE;
#ifdef _DEBUG
    if (ProbeTimeoutAt(path))
    {
        ProbeTimedOut();
        return FALSE;
    }
#endif
    if (Link.Stat(path, followSymlink, attrs) == sleNone)
        return TRUE;
    // (the error text is left alone, except when this request ended the session - feature 140)
    NoteFailure(FALSE);
    return FALSE;
}

CSFTPStatResult CSFTPSession::StatEx(const char* path, BOOL followSymlink, CSftpAttrs* attrs)
{
    memset(attrs, 0, sizeof(*attrs));
    if (NoRequest() || PathTooLong(path)) // feature 140: also a dead session - sxError, never "not found"
        return sxError;
#ifdef _DEBUG
    if (ProbeTimeoutAt(path))
    {
        ProbeTimedOut();
        return sxError;
    }
#endif
    if (Link.Stat(path, followSymlink, attrs) == sleNone)
        return sxFound;
    RequestFailed(NULL); // (a dead transport: the status is 0 - sxError)
    return SftpStatusIsNotFound(LastSftpStatus) ? sxNotFound : sxError;
}

BOOL CSFTPSession::ReadLink(const char* path, char* target, int targetSize)
{
    if (NoRequest(TRUE) || PathTooLong(path, NULL, TRUE)) // feature 140
        return FALSE;
    int len = Link.ReadLink(path, target, targetSize);
    if (len < 0)
        NoteFailure(FALSE); // feature 140
    return len > 0;
}

BOOL CSFTPSession::Mkdir(const char* path, long mode)
{
    // feature 131: every failure leaves its own reason (the message of the caller showed the
    // text of an earlier failure, or none)
    // feature 140: every request below - not sent on a dead session (NoRequest); a failure
    // that is a dead transport ends the session (RequestFailed)
    if (NoRequest() || PathTooLong(path))
        return FALSE;
    return Link.Mkdir(path, mode) == sleNone || RequestFailed(NULL);
}

BOOL CSFTPSession::Rmdir(const char* path)
{
    if (NoRequest() || PathTooLong(path))
        return FALSE;
    return Link.Rmdir(path) == sleNone || RequestFailed(NULL);
}

BOOL CSFTPSession::Unlink(const char* path)
{
    if (NoRequest() || PathTooLong(path))
        return FALSE;
#ifdef _DEBUG
    if (ProbeTimeoutAt(path))
    {
        ProbeTimedOut();
        return FALSE;
    }
#endif
    return Link.Unlink(path) == sleNone || RequestFailed(NULL);
}

BOOL CSFTPSession::Rename(const char* from, const char* to, BOOL replace)
{
    if (NoRequest() || PathTooLong(from, to))
        return FALSE;
    LogFmt("Rename %s -> %s", from, to);
    // Two requests exist, and they differ in what happens to an existing target:
    //  - posix-rename@openssh.com (an extension OpenSSH and most servers advertise) is
    //    rename(2): atomic, and it REPLACES an existing target without a word;
    //  - the standard SSH_FXP_RENAME. In version 3 of SFTP (the link speaks no other) it has no
    //    way to ask for an overwrite, and the server refuses an existing target (OpenSSH:
    //    SSH_FX_FAILURE).
    // feature 139: the posix-rename extension is used only with 'replace' (the caller asked the
    // user). Without it only the standard request is sent.
    // The plain request follows the extension ONLY when the server does not know it. Any other
    // failure is the answer: the plain request's FAILURE - "the target exists" - would hide a
    // PERMISSION_DENIED from the caller. The plain request cannot replace; the caller copes.
    BOOL known = replace && Link.HasPosixRename();
    int rc = known ? Link.PosixRename(from, to) : Link.Rename(from, to);
    AtomicRename = known && !(rc == sleServer && Link.GetStatus() == SFTP_FX_OP_UNSUPPORTED);
    if (known && !AtomicRename)
        rc = Link.Rename(from, to);
    if (rc != sleNone)
    {
        RequestFailed(NULL); // feature 131: the server's status is the reason
        Log(LastErrorText);
    }
    return rc == sleNone;
}

BOOL CSFTPSession::Symlink(const char* target, const char* linkPath)
{
    if (NoRequest() || PathTooLong(target, linkPath))
        return FALSE;
    return Link.Symlink(target, linkPath) == sleNone || RequestFailed(NULL);
}

BOOL CSFTPSession::Chmod(const char* path, unsigned long mode)
{
    if (NoRequest() || PathTooLong(path))
        return FALSE;
    CSftpAttrs attrs;
    memset(&attrs, 0, sizeof(attrs));
    attrs.flags = SFTP_ATTR_PERMISSIONS;
    attrs.permissions = mode;
    return Link.SetStat(path, &attrs) == sleNone || RequestFailed(NULL);
}

BOOL CSFTPSession::Chown(const char* path, unsigned long uid, unsigned long gid,
                         BOOL setUid, BOOL setGid)
{
    // feature 018: change owner/group via SFTP setstat with UID/GID. An unset
    // field is left intact by first reading the current attrs and only
    // overriding the requested one(s).
    if (NoRequest() || PathTooLong(path))
        return FALSE;
    if (!setUid && !setGid) // nothing to change (the dialog refuses it before)
    {
        SplU8CopyTrunc(LastErrorText, sizeof(LastErrorText), LoadStrU8(IDS_OG_NEEDFIELD));
        LastSftpStatus = 0;
        return FALSE;
    }
    CSftpAttrs attrs;
    memset(&attrs, 0, sizeof(attrs));
    if (!setUid || !setGid)
    {
        // start from the current uid/gid so a "leave unchanged" field keeps its value.
        // feature 140: when they cannot be read, nothing is changed. A failed read used to be
        // taken for "both are 0": the field that was to stay became 0 (root) where the server
        // let it - and after a timeout the second request went out on a dead session.
        if (Link.Stat(path, TRUE, &attrs) != sleNone)
            return RequestFailed(NULL);
        if ((attrs.flags & SFTP_ATTR_UIDGID) == 0)
        {
            SplU8CopyTrunc(LastErrorText, sizeof(LastErrorText), LoadStrU8(IDS_WHY_OWNERNOTREPORTED));
            LastSftpStatus = 0;
            return FALSE;
        }
    }
    attrs.flags = SFTP_ATTR_UIDGID;
    if (setUid)
        attrs.uid = uid;
    if (setGid)
        attrs.gid = gid;
    return Link.SetStat(path, &attrs) == sleNone || RequestFailed(NULL);
}

BOOL CSFTPSession::SetMTime(const char* path, __int64 mtime)
{
    if (NoRequest() || PathTooLong(path))
        return FALSE;
    if (!TimeFits(mtime)) // feature 575: it was cut to 32 bits, another date
    {
        SplU8CopyTrunc(LastErrorText, sizeof(LastErrorText), LoadStrU8(IDS_WHY_TIMERANGE));
        LastSftpStatus = 0;
        return FALSE;
    }
    CSftpAttrs attrs;
    memset(&attrs, 0, sizeof(attrs));
    attrs.flags = SFTP_ATTR_ACMODTIME;
    attrs.mtime = (unsigned long)mtime;
    attrs.atime = (unsigned long)mtime;
    return Link.SetStat(path, &attrs) == sleNone || RequestFailed(NULL);
}

void CSFTPSession::SetTime(CSftpFile* h, __int64 mtime)
{
    if (h != NULL && TimeFits(mtime) && !NoRequest(TRUE))
        Link.SetTime(h, (unsigned long)mtime);
}

CSftpFile* CSFTPSession::OpenRead(const char* path, CSftpAttrs* now)
{
    if (now != NULL)
        memset(now, 0, sizeof(*now));
    if (NoRequest() || PathTooLong(path))
        return NULL;
#ifdef _DEBUG
    if (ProbeTimeoutAt(path))
    {
        ProbeTimedOut();
        return NULL;
    }
#endif
    CSftpFile* h;
    if (Link.Open(path, SFTP_OPEN_READ, 0, &h, now) != sleNone)
        RequestFailed(NULL); // feature 131: the reason shown by "Cannot download ..."
    return h;
}

CSftpFile* CSFTPSession::OpenWrite(const char* path, long mode, BOOL append)
{
    if (NoRequest() || PathTooLong(path))
        return NULL;
    CSftpFile* h;
    if (Link.Open(path, SFTP_OPEN_WRITE | SFTP_OPEN_CREATE | (append ? SFTP_OPEN_APPEND : SFTP_OPEN_TRUNCATE), mode, &h) != sleNone)
        RequestFailed(NULL); // feature 131: the reason shown by "Cannot upload ..."
    return h;
}

CSftpFile* CSFTPSession::OpenWriteNew(const char* path, long mode, BOOL truncate)
{
    if (NoRequest() || PathTooLong(path))
        return NULL;
    // feature 139: EXCL - the server creates the file or fails; an existing file is not
    // opened, a symbolic link of that name is not followed
    // feature 258: 'truncate' adds TRUNC - nothing on a server that keeps EXCL; on one that
    // ignores it, the file then holds exactly what is written (not the new data over an old tail)
    CSftpFile* h;
    if (Link.Open(path, SFTP_OPEN_WRITE | SFTP_OPEN_CREATE | SFTP_OPEN_NEW | (truncate ? SFTP_OPEN_TRUNCATE : 0), mode, &h) != sleNone)
        RequestFailed(NULL);
    return h;
}

void CSFTPSession::SeekWrite(CSftpFile* h, unsigned __int64 offset)
{
    // (talks to nobody: only where the next write goes)
    if (h != NULL && !NoRequest(TRUE))
        Link.Seek(h, offset);
}

__int64 CSFTPSession::Read(CSftpFile* h, char* buf, int len)
{
    if (h == NULL)
        return -1;
    if (NoRequest()) // feature 140: a read on a dead session would hand out the late answer of an earlier request
        return -1;
    int n = Link.Read(h, buf, len);
    if (n < 0)
        RequestFailed(NULL); // feature 051 (U7): notice a dropped transport
    return n;
}

__int64 CSFTPSession::Write(CSftpFile* h, const char* buf, int len)
{
    if (h == NULL)
        return -1;
    if (NoRequest()) // feature 140
        return -1;
    // (sent, not confirmed yet: a refusal comes with a later write or with CloseHandleChecked)
    int n = Link.Write(h, buf, len);
    if (n < 0)
        RequestFailed(NULL);
    return n;
}

void CSFTPSession::CloseHandle(CSftpFile* h)
{
    if (h == NULL)
        return;
    // feature 140: on a dead (or freed) session the handle is not touched: the link frees it, or has done so
    if (NoRequest(TRUE))
        return;
    if (Link.CloseFile(h) != sleNone)
        NoteFailure(FALSE); // a close that timed out ends the session like any other request
}

BOOL CSFTPSession::CloseHandleChecked(CSftpFile* h)
{
    if (h == NULL)
        return TRUE; // nothing was open
    if (NoRequest()) // feature 140: not closed, so not confirmed
        return FALSE;
    return Link.CloseFile(h) == sleNone || RequestFailed("close");
}

void CSFTPSession::Keepalive(int* secondsToNext)
{
    int next = 0;
    if ((!UsedByOther() || WorkerWaits) && Connected) // feature 140: nothing is sent on a session marked dead
    {
        // feature 051 (U3): runs on the UI thread from the FS timer, so it never waits for the server
        next = Link.Keepalive(Params.KeepAliveSec);
        NoteFailure(FALSE); // a dead transport must not look alive
    }
    if (secondsToNext != NULL)
        *secondsToNext = next;
}

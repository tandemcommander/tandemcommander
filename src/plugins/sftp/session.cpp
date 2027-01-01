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
#include "sshalgs.h"
#include <openssl/crypto.h>
#include "../../common/salsshhostkey.h" // feature 487
#include "../../common/salsshkbdint.h"  // feature 531

// ---------------------------------------------------------------------------
// process-wide libssh2 lifecycle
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
    if (OPENSSL_init_crypto(0, NULL) != 1 || libssh2_init(0) != 0)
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
        libssh2_exit();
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
// feature 531: memory of the SSH library, wiped when released - its packets hold the password
// and the answers typed by the user. malloc underneath: the library releases the answers the
// callback below allocates.
// ---------------------------------------------------------------------------

static void* WipingAlloc(size_t count, void** abstract)
{
    (void)abstract;
    return malloc(count);
}

static void WipingFree(void* ptr, void** abstract)
{
    (void)abstract;
    if (ptr != NULL)
    {
        SecureZeroMemory(ptr, _msize(ptr));
        free(ptr);
    }
}

static void* WipingRealloc(void* ptr, size_t count, void** abstract)
{
    if (ptr == NULL)
        return malloc(count);
    if (count == 0)
    {
        WipingFree(ptr, abstract);
        return NULL;
    }
    void* mem = malloc(count);
    if (mem == NULL)
        return NULL; // 'ptr' stays valid, as with realloc
    memcpy(mem, ptr, min(count, _msize(ptr)));
    WipingFree(ptr, abstract);
    return mem;
}

// ---------------------------------------------------------------------------
// keyboard-interactive: the server's questions (feature 531)
// ---------------------------------------------------------------------------

// The server's text cleaned for showing ('maxUnits' at most); NULL = no memory, freed with free
static WCHAR* CleanServerText(const void* text, size_t length, int maxUnits)
{
    if (length > 64 * 1024)
        length = 64 * 1024;
    char* copy = (char*)malloc(length + 1);
    if (copy == NULL)
        return NULL;
    if (length > 0)
        memcpy(copy, text, length);
    copy[length] = 0;
    for (size_t i = 0; i < length; i++)
        if (copy[i] == 0)
            copy[i] = ' '; // the text behind a zero belongs to the question too
    WCHAR* w = SplU8ToWAlloc(CSFTPMsgText(copy).Get());
    free(copy);
    WCHAR* out = w != NULL ? (WCHAR*)malloc((maxUnits + 1) * sizeof(WCHAR)) : NULL;
    if (out != NULL)
        SalSshKbdCleanText(w, out, maxUnits);
    free(w);
    return out;
}

static BOOL SetKbdAnswer(LIBSSH2_USERAUTH_KBDINT_RESPONSE* response, const char* answer)
{
    size_t len = strlen(answer);
    response->text = (char*)malloc(len + 1); // released (and wiped) by the library
    if (response->text == NULL)
        return FALSE;
    memcpy(response->text, answer, len + 1);
    response->length = (unsigned int)len;
    return TRUE;
}

extern "C" void kbd_callback(const char* name, int name_len,
                             const char* instruction, int instruction_len,
                             int num_prompts,
                             const LIBSSH2_USERAUTH_KBDINT_PROMPT* prompts,
                             LIBSSH2_USERAUTH_KBDINT_RESPONSE* responses,
                             void** abstract)
{
    CSFTPSession* session = (CSFTPSession*)*abstract;
    session->AnswerKbdQuestions(name, name_len, instruction, instruction_len, num_prompts, prompts, responses);
}

void CSFTPSession::AnswerKbdQuestions(const char* name, int nameLen, const char* instruction, int instructionLen,
                                      int count, const LIBSSH2_USERAUTH_KBDINT_PROMPT* prompts,
                                      LIBSSH2_USERAUTH_KBDINT_RESPONSE* responses)
{
    if (count <= 0)
        return; // information only: nothing is asked, an empty answer goes back
    if (KbdStopped)
        return; // the socket is shut down already
    WCHAR* wName = CleanServerText(name, nameLen > 0 ? nameLen : 0, 200);
    WCHAR* wInstruction = CleanServerText(instruction, instructionLen > 0 ? instructionLen : 0, 3000);
    WCHAR* wUser = SplU8ToWAlloc(Params.User);
    BOOL ok = wName != NULL && wInstruction != NULL && wUser != NULL;
    for (int i = 0; ok && i < count; i++)
    {
        WCHAR* wPrompt = CleanServerText(prompts[i].text, prompts[i].length, 1000);
        if (wPrompt == NULL)
            ok = FALSE;
        else if (SalSshKbdAnswerWithPassword(count, prompts[i].echo != 0, wPrompt, wUser, Params.Password[0] != 0, KbdPasswordUsed))
        {
            KbdPasswordUsed = TRUE;
            ok = SetKbdAnswer(&responses[i], Params.Password);
        }
        else
        {
            CSFTPKbdQuestion q;
            q.Name = wName;
            q.Instruction = wInstruction;
            q.Prompt = wPrompt;
            q.PasswordFor = NULL;
            q.Echo = prompts[i].echo != 0;
            ok = AskUser(&q) && SetKbdAnswer(&responses[i], q.Answer);
            SecureZeroMemory(q.Answer, sizeof(q.Answer));
        }
        free(wPrompt);
    }
    free(wName);
    free(wInstruction);
    free(wUser);
    if (!ok)
    {
        // Cancel, or nobody to ask: the library sends what is in 'responses' in any case, so the
        // socket is shut down first - the server gets no answer at all
        KbdStopped = TRUE;
        EnterCriticalSection(&SocketLock);
        if (Socket != INVALID_SOCKET)
            shutdown(Socket, SD_BOTH);
        LeaveCriticalSection(&SocketLock);
    }
}

// Asks the user from inside the attempt: on the connect worker the question is handed to the UI
// thread, which waits for the attempt (RunConnectAttemptOnWorker). The time the user takes does not
// count into the operation timeout: the library measures it from the start of the authentication call.
BOOL CSFTPSession::AskUser(CSFTPKbdQuestion* q)
{
    q->Answer[0] = 0;
    if (UserParent == NULL || IsCancelRequested())
    {
        Log("The server asks a question and there is no window to show it in.");
        return FALSE;
    }
    Log("The server asks a question - waiting for the user's answer."); // never the text or the answer
    ULONGLONG start = GetTickCount64();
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
    ULONGLONG spent = GetTickCount64() - start;
    if (Ssh != NULL)
    {
        long t = libssh2_session_get_timeout(Ssh);
        if (t > 0)
            libssh2_session_set_timeout(Ssh, (long)min((ULONGLONG)LONG_MAX, (ULONGLONG)t + spent));
    }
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
    Socket = INVALID_SOCKET;
    Ssh = NULL;
    Sftp = NULL;
    Connected = FALSE;
    LogUID = -1;
    LastErrorText[0] = 0;
    LastSftpStatus = 0;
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
    InitializeCriticalSection(&SocketLock);
    LeftTempCount = 0;
    UserParent = NULL;
    UserThreadID = 0;
    AskEvent = AnswerEvent = NULL;
    Question = NULL;
    QuestionAnswered = FALSE;
    KbdPasswordUsed = KbdStopped = UserAsked = ConnectRunning = FALSE;
}

CSFTPSession::~CSFTPSession()
{
    Disconnect();
    Params.WipeSecrets();
    ClearHostKeyApproval();
    DeleteCriticalSection(&SocketLock);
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

void CSFTPSession::SetLastErrorFromSsh(const char* prefix)
{
    char* msg = NULL;
    int len = 0;
    if (Ssh != NULL)
        libssh2_session_last_error(Ssh, &msg, &len, 0);
    // feature 130: 'prefix' is UTF-8 (LoadStrU8) or ASCII; the library's text is made UTF-8
    _snprintf_s(LastErrorText, _TRUNCATE, "%s%s%s", prefix != NULL ? prefix : "",
                (prefix != NULL && prefix[0]) ? ": " : "",
                (msg != NULL && msg[0] != 0) ? CSFTPMsgText(msg).Get() : LoadStrU8(IDS_ERR_UNKNOWN)); // feature 133: also for an empty text
    SplU8TrimTornTail(LastErrorText);
    // feature 051 (U7): every failure funnels through here, so this is the one
    // place that reliably notices the transport died (Connect's own failures run
    // before Connected is set, so they cannot be misread as a lost session).
    NoteTransportError(0);
}

// feature 131: libssh2 reports every refusal by the server as one session error ("SFTP
// Protocol Error", "Failed opening remote file"); why the server refused is in the status
// code of the SFTP layer. The reason is a text of the plug-in where one says it, else
// "SFTP error <code>: <name>". Any other failure (transport, timeout, memory) keeps the
// session's text. UTF-8 like every writer of LastErrorText (feature 130).
void CSFTPSession::SetLastErrorFromSftp(const char* prefix)
{
    unsigned long code = LIBSSH2_FX_OK;
    if (Ssh != NULL && Sftp != NULL && libssh2_session_last_errno(Ssh) == LIBSSH2_ERROR_SFTP_PROTOCOL)
        code = libssh2_sftp_last_error(Sftp);
    LastSftpStatus = code; // feature 139: 0 = the server did not answer with a status
    if (code == LIBSSH2_FX_OK) // not a status of the server
    {
        SetLastErrorFromSsh(prefix);
        return;
    }
    int resID = 0;
    switch (code)
    {
    case LIBSSH2_FX_PERMISSION_DENIED:
    case LIBSSH2_FX_WRITE_PROTECT:
        resID = IDS_ERR_PERMDENIED;
        break;
    case LIBSSH2_FX_NO_SPACE_ON_FILESYSTEM:
    case LIBSSH2_FX_QUOTA_EXCEEDED:
        resID = IDS_ERR_DISKFULL;
        break;
    case LIBSSH2_FX_NOT_A_DIRECTORY:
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

// feature 140: SftpRcIsDeadTransport / SftpErrnoIsDeadTransport (sftputils.cpp, compiled without
// the library's headers) hold the library's numbers - they must be these
static_assert(LIBSSH2_ERROR_SFTP_PROTOCOL == -31 && LIBSSH2_ERROR_BUFFER_TOO_SMALL == -38 && LIBSSH2_ERROR_BAD_USE == -39 &&
                  LIBSSH2_ERROR_TIMEOUT == -9 && LIBSSH2_ERROR_SOCKET_TIMEOUT == -30 && LIBSSH2_ERROR_SOCKET_SEND == -7 &&
                  LIBSSH2_ERROR_SOCKET_RECV == -43 && LIBSSH2_ERROR_SOCKET_DISCONNECT == -13 &&
                  LIBSSH2_ERROR_EAGAIN == -37 && LIBSSH2_ERROR_ALLOC == -6 &&
                  LIBSSH2_ERROR_KEX_FAILURE == -5 && LIBSSH2_ERROR_KEY_EXCHANGE_FAILURE == -8,
              "SftpRcIsDeadTransport: the numbers of libssh2's error codes have changed");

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

BOOL CSFTPSession::NoRequest(BOOL quiet)
{
    if (Sftp != NULL && Connected)
        return FALSE;
    if (!quiet)
    {
        if (Sftp == NULL)
            SetLastErrorNotConnected();
        else
            SetLastErrorLost(NULL);
    }
    return TRUE;
}

// feature 528: the paths of one request are longer than the library can send: a longer request
// would go out in part, the server would wait for the rest and the session would be lost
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

void CSFTPSession::NoteFailure(int rc, BOOL textIsSet)
{
    NoteTransportError(rc);
    if (Sftp == NULL || Connected)
        return; // the session lives: the failure is the server's answer (or a local one)
    // this failure ended the session: the reason is the lost connection, the rest is detail
    if (textIsSet)
        SetLastErrorLost(LastErrorText);
    else
    {
        char* msg = NULL;
        int len = 0;
        if (Ssh != NULL)
            libssh2_session_last_error(Ssh, &msg, &len, 0);
        SetLastErrorLost((msg != NULL && msg[0] != 0) ? CSFTPMsgText(msg).Get() : NULL);
    }
}

// feature 140: the code of a call that returns a pointer and has just returned NULL. For such a
// call the session's last error IS its own failure (every NULL path of the library records
// one; the blocking wrapper leaves only with a code other than EAGAIN, or after the wait has
// recorded its own). EAGAIN is still never taken from there: 0 = "not known".
int CSFTPSession::FailedPointerCallCode()
{
    int code = Ssh != NULL ? libssh2_session_last_errno(Ssh) : 0;
    return code == LIBSSH2_ERROR_EAGAIN ? 0 : code;
}

BOOL CSFTPSession::RequestFailed(int rc, const char* prefix)
{
    SetLastErrorFromSftp(prefix); // the reason and the server's status (if it sent one)
    NoteFailure(rc, TRUE);
    return FALSE;
}

#ifdef _DEBUG
// feature 140, probe seam (debug builds only): TC_SFTP_PROBE_TIMEOUT_AT = "<path suffix>". The
// FIRST Stat / StatEx / OpenRead / Unlink of this process whose path ends with the suffix is
// not sent to the server and ends as a request whose answer timed out (LIBSSH2_ERROR_TIMEOUT):
// the session is marked dead through the same code as after a real one.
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
    SplU8CopyTrunc(LastErrorText, sizeof(LastErrorText), "API timeout expired"); // the library's text of a real one
    LastSftpStatus = 0;
    NoteFailure(LIBSSH2_ERROR_TIMEOUT, TRUE);
}
#endif // _DEBUG

BOOL CSFTPSession::OpenSocket(CSFTPConnectResult* result)
{
    char portStr[16];
    _snprintf_s(portStr, _TRUNCATE, "%d", Params.Port);

    struct addrinfo hints;
    memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_protocol = IPPROTO_TCP;

    struct addrinfo* ai = NULL;
    if (getaddrinfo(Params.Host, portStr, &hints, &ai) != 0 || ai == NULL)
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
    const DWORD totalBudgetMs = (DWORD)(Params.ConnectTimeoutSec > 0 ? Params.ConnectTimeoutSec : 20) * 1000;
    const DWORD sliceMs = 250;   // also the cancel-poll cadence (see below)
    const DWORD staggerMs = 250; // delay before bringing the next candidate in
    const DWORD startTick = GetTickCount();

    // Pending candidates. FD_SETSIZE caps what one select() can watch; a host
    // with more addresses than that simply gets them in waves as earlier ones
    // drop out, which is still strictly better than the old behaviour.
    struct CCandidate
    {
        SOCKET Socket;
        const struct addrinfo* Addr;
    };
    CCandidate pending[FD_SETSIZE];
    int pendingCount = 0;

    SOCKET s = INVALID_SOCKET;
    const struct addrinfo* winner = NULL;
    struct addrinfo* next = ai; // the next candidate not yet started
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
            struct addrinfo* p = next;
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
        //     is what keeps cancellation prompt: RequestCancel can only shut
        //     down the session's member socket, which does not exist yet here,
        //     so polling is the only way a cancel is noticed during connect.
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

    // feature 051 (D4/F3): the winning socket deliberately STAYS non-blocking.
    // With a blocking OS socket, libssh2's blocking API never enters
    // _libssh2_wait_socket, so libssh2_session_set_timeout is not enforced and
    // recv() can block forever on a black-holed connection. Keeping the socket
    // non-blocking makes every later libssh2 call honour that timeout.

    // freeaddrinfo only after the loop is done with the addresses: a pending
    // candidate holds a pointer into this list for the whole wait.
    freeaddrinfo(ai);
    winner = NULL; // dangling past freeaddrinfo - do not use below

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
    EnterCriticalSection(&SocketLock);
    Socket = s;
    LeaveCriticalSection(&SocketLock);
    // A cancel that arrived while the socket was being created would have found
    // no socket to shut down - honour it here instead of starting the handshake.
    if (IsCancelRequested())
    {
        SplU8CopyTrunc(LastErrorText, sizeof(LastErrorText), LoadStrU8(IDS_CANCELLED));
        if (result != NULL)
            *result = crCancelled;
        return FALSE;
    }
    return TRUE;
}

// feature 051 (FR-003/SC-004): abort whatever the session is waiting for.
// Closing the socket is the only reliable way to make an in-flight libssh2
// blocking call return at once; the worker then unwinds through its normal
// error paths.
void CSFTPSession::RequestCancel()
{
    InterlockedExchange(&CancelRequested, 1);
    EnterCriticalSection(&SocketLock);
    if (Socket != INVALID_SOCKET)
        shutdown(Socket, SD_BOTH); // wakes a pending recv/send; handle stays valid
    LeaveCriticalSection(&SocketLock);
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
    size_t keyLen = 0;
    int keyType = 0;
    const char* keyBlob = libssh2_session_hostkey(Ssh, &keyLen, &keyType);
    if (keyBlob == NULL || keyLen == 0)
    {
        SplU8CopyTrunc(LastErrorText, sizeof(LastErrorText), LoadStrU8(IDS_ERR_NOHOSTKEY));
        if (result != NULL)
            *result = crHostKeyRejected;
        return FALSE;
    }

    const char* typeName = "ssh-unknown";
    switch (keyType)
    {
    case LIBSSH2_HOSTKEY_TYPE_RSA:
        typeName = "ssh-rsa";
        break;
    case LIBSSH2_HOSTKEY_TYPE_DSS:
        typeName = "ssh-dss";
        break;
    case LIBSSH2_HOSTKEY_TYPE_ECDSA_256:
        typeName = "ecdsa-sha2-nistp256";
        break;
    case LIBSSH2_HOSTKEY_TYPE_ECDSA_384:
        typeName = "ecdsa-sha2-nistp384";
        break;
    case LIBSSH2_HOSTKEY_TYPE_ECDSA_521:
        typeName = "ecdsa-sha2-nistp521";
        break;
    case LIBSSH2_HOSTKEY_TYPE_ED25519:
        typeName = "ssh-ed25519";
        break;
    }

    char* keyB64 = Base64Encode((const unsigned char*)keyBlob, (int)keyLen);
    if (keyB64 == NULL)
    {
        if (result != NULL)
            *result = crHostKeyRejected;
        return FALSE;
    }

    char fingerprint[128];
    BOOL haveFingerprint = FALSE;
    const char* sha = libssh2_hostkey_hash(Ssh, LIBSSH2_HOSTKEY_HASH_SHA256);
    if (sha != NULL)
    {
        FormatSHA256Fingerprint((const unsigned char*)sha, fingerprint, sizeof(fingerprint));
        haveFingerprint = TRUE;
    }
    else
        lstrcpynA(fingerprint, "SHA256:?", sizeof(fingerprint));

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
        // CF-21: an unknown or changed key must be verifiable out-of-band by the
        // user. If no SHA-256 fingerprint could be computed, fail closed instead
        // of asking the user to trust "SHA256:?". (An exact blob match above needs
        // no fingerprint, so this only blocks the interactive trust path.)
        if (!haveFingerprint)
        {
            SplU8CopyTrunc(LastErrorText, sizeof(LastErrorText), LoadStrU8(IDS_ERR_NOFINGERPRINT));
            if (result != NULL)
                *result = crHostKeyRejected;
            free(keyB64);
            return FALSE;
        }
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
// API, so non-ASCII / long private-key paths work (libssh2's *_fromfile opens
// via the ANSI CRT, which mangles such paths). Returns TRUE with *data/*len set;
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
    // feature 572: a key is a few kB; the library joins the lines one by one, a file of megabytes took minutes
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

// feature 051 (U8): classify an authentication failure by the libssh2 error
// CODE, not by substring-matching the message. The old heuristics were
// case-sensitive ("unable to" never matched libssh2's "Unable to ..."), so a
// key that could not be loaded was reported as "server rejected the key".
enum CSFTPAuthFailure
{
    afKeySide,    // key could not be read/parsed/decrypted - our side
    afServerSide, // the key was sent and the server refused it
    afTransport,  // connection-level problem
    afSha1Only,   // feature 572: an RSA key and a server that knows no SHA-2 signature; nothing was sent
};

// feature 564: the keys could not be renewed during the login - the session is over, nothing was refused
static BOOL IsKeyExchangeFailure(int lastErrno)
{
    return lastErrno == LIBSSH2_ERROR_KEX_FAILURE || lastErrno == LIBSSH2_ERROR_KEY_EXCHANGE_FAILURE;
}

static CSFTPAuthFailure ClassifyAuthFailure(int rc, int lastErrno)
{
    if (IsKeyExchangeFailure(lastErrno))
        return afTransport;
    int code = (rc != 0) ? rc : lastErrno;
    switch (code)
    {
    case LIBSSH2_ERROR_FILE:
    case LIBSSH2_ERROR_KEYFILE_AUTH_FAILED:
    case LIBSSH2_ERROR_METHOD_NOT_SUPPORTED:
    case LIBSSH2_ERROR_DECRYPT:
    case LIBSSH2_ERROR_ALLOC:
    case LIBSSH2_ERROR_METHOD_NONE: // a key of a type the library does not know
        return afKeySide;
    case LIBSSH2_ERROR_ALGO_UNSUPPORTED:
        return afSha1Only;
    case LIBSSH2_ERROR_SOCKET_SEND:
    case LIBSSH2_ERROR_SOCKET_RECV:
    case LIBSSH2_ERROR_SOCKET_TIMEOUT:
    case LIBSSH2_ERROR_SOCKET_DISCONNECT:
    case LIBSSH2_ERROR_TIMEOUT:
        return afTransport;
    case LIBSSH2_ERROR_AUTHENTICATION_FAILED:
    case LIBSSH2_ERROR_PUBLICKEY_UNVERIFIED:
    default:
        return afServerSide;
    }
}

// feature 531: the methods the server names now; Known = FALSE: it named none (the connection is gone)
struct CSFTPAuthMethods
{
    BOOL Known;
    BOOL Password;
    BOOL Kbd;
    BOOL PublicKey;
};

static BOOL AuthListHas(const char* list, const char* method)
{
    size_t len = strlen(method);
    for (const char* s = list; s != NULL; s = strchr(s, ','))
    {
        if (*s == ',')
            s++;
        if (strncmp(s, method, len) == 0 && (s[len] == 0 || s[len] == ','))
            return TRUE;
    }
    return FALSE;
}

static void QueryAuthMethods(LIBSSH2_SESSION* ssh, const char* user, CSFTPAuthMethods* m)
{
    const char* list = libssh2_userauth_list(ssh, user, (unsigned int)strlen(user));
    m->Known = list != NULL;
    m->Password = AuthListHas(list, "password");
    m->Kbd = AuthListHas(list, "keyboard-interactive");
    m->PublicKey = AuthListHas(list, "publickey");
}

BOOL CSFTPSession::Authenticate(CSFTPConnectResult* result)
{
    KbdPasswordUsed = KbdStopped = UserAsked = FALSE;
    long timeout = libssh2_session_get_timeout(Ssh);
    BOOL ok = AuthenticateSteps(result);
    libssh2_session_set_timeout(Ssh, timeout); // AskUser makes it longer
    if (!ok && KbdStopped && !IsCancelRequested())
    {
        SplU8CopyTrunc(LastErrorText, sizeof(LastErrorText), LoadStrU8(IDS_ERR_LOGINREFUSED));
        if (result != NULL)
            *result = crAuthFailed;
    }
    return ok;
}

BOOL CSFTPSession::AuthenticateSteps(CSFTPConnectResult* result)
{
    // discover which methods the server offers
    CSFTPAuthMethods methods;
    QueryAuthMethods(Ssh, Params.User, &methods);
    BOOL stepAccepted = FALSE; // feature 531: the server accepted a first step and wants another one

    if (Params.AuthMethod == saPrivateKey)
    {
        if (!methods.PublicKey && methods.Known)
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
        // inside - instead of handing it to libssh2 and surfacing a cryptic
        // low-level error (or, before the pem.c fix, hanging on it).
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
        // CF-9: load the key bytes via the W API and authenticate from memory so
        // non-ASCII / long key paths work (libssh2's *_fromfile uses ACP fopen).
        // libssh2 derives the public key from the private key (pubkey data NULL).
        char* keyData = NULL;
        DWORD keyDataLen = 0;
        if (!ReadKeyFileU8(Params.KeyFile, &keyData, &keyDataLen))
        {
            SplU8CopyTrunc(LastErrorText, sizeof(LastErrorText), LoadStrU8(IDS_ERR_KEYUNUSABLE)); // the server was not asked
            if (result != NULL)
                *result = crAuthKey;
            return FALSE;
        }

        int rc = libssh2_userauth_publickey_frommemory(
            Ssh, Params.User, strlen(Params.User), NULL, 0, keyData, keyDataLen,
            Params.Passphrase[0] ? Params.Passphrase : NULL);
        SecureZeroMemory(keyData, keyDataLen); // wipe private-key bytes
        free(keyData);
        if (rc == 0)
        {
            Log("Authenticated with private key.");
            return TRUE;
        }

        // feature 572: a server that does not say which signatures it knows was asked with both SHA-2 ones,
        // or it says that it knows none for an RSA key
        BOOL maybeSha1Only = libssh2_userauth_publickey_sha2_refused(Ssh) != 0;

        // feature 051: this runs on the connect worker, so it never prompts - it
        // classifies the failure and tells the UI thread what to ask for (D5).
        CSFTPAuthFailure failure = ClassifyAuthFailure(rc, libssh2_session_last_errno(Ssh));
        if (failure == afKeySide)
        {
            // FR-005: a key that cannot be decrypted is not a rejected key. Feature 572: nor is its
            // passphrase wrong when it is of a kind or an encryption nobody here can read.
            Log("Private key could not be loaded or unlocked.");
            SplU8CopyTrunc(LastErrorText, sizeof(LastErrorText), LoadStrU8(rc == LIBSSH2_ERROR_FILE ? IDS_ERR_KEYUNUSABLE : IDS_ERR_KEYUNLOCK));
            if (result != NULL)
                *result = crKeyUnlock;
            // feature 572: only when the passphrase is the trouble; an encrypted key of a kind that
            // cannot be used was asked about again and again
            if (rc == LIBSSH2_ERROR_KEYFILE_AUTH_FAILED && KeyFileLooksEncrypted(Params.KeyFile))
                Prompt = cpPassphrase; // ask for the passphrase and retry
            return FALSE;
        }
        if (failure == afTransport)
        {
            SplU8CopyTrunc(LastErrorText, sizeof(LastErrorText), LoadStrU8(IDS_ERR_CONNLOST));
            if (result != NULL)
                *result = crTimeout;
            return FALSE;
        }

        // feature 531: a server that wants a second step answers an accepted key with a "failure"
        // too and names the methods that are left: the key is not among them any more
        CSFTPAuthMethods left;
        if (failure == afSha1Only)
            left = methods; // the key was not sent: nothing was accepted or refused
        else
            QueryAuthMethods(Ssh, Params.User, &left);
        if (left.Known && !left.PublicKey)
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
            int reason = maybeSha1Only ? IDS_ERR_KEYSHA1MAYBE : failure == afSha1Only ? IDS_ERR_KEYSHA1
                                                                                      : IDS_ERR_AUTHKEY;
            Log(failure == afSha1Only ? "The server announces no SHA-2 signature for an RSA key, and SHA-1 is not used."
                                      : "Server rejected the private key.");
            SplU8CopyTrunc(LastErrorText, sizeof(LastErrorText), LoadStrU8(reason));
            TellKeyError = reason != IDS_ERR_AUTHKEY;
            if (result != NULL)
                *result = crAuthKey;
            if (methods.Password)
            {
                ServerOffersPassword = TRUE;
                Prompt = cpPassword;
            }
            return FALSE;
        }
    }

    // The steps in the order the server allows: the plain password, then keyboard-interactive. After
    // each one that did not finish the login the server is asked what is left (feature 531): a
    // method that disappeared was accepted. Each method is used once. After a key the questions of
    // the server come first - they say what is wanted.
    BOOL passwordDone = FALSE, kbdDone = FALSE;
    for (;;)
    {
        BOOL usePassword = !passwordDone && (methods.Password || !methods.Known && !stepAccepted);
        BOOL useKbd = !kbdDone && methods.Kbd;
        if (usePassword && useKbd && Params.Password[0] == 0)
            usePassword = FALSE;
        if (!usePassword && !useKbd)
            break;
        int rc;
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
                rc = !answered ? LIBSSH2_ERROR_AUTHENTICATION_FAILED
                               : libssh2_userauth_password_ex(Ssh, Params.User, (unsigned int)strlen(Params.User),
                                                              q.Answer, (unsigned int)strlen(q.Answer), NULL);
                SecureZeroMemory(q.Answer, sizeof(q.Answer));
                if (!answered)
                {
                    KbdStopped = TRUE;
                    return FALSE;
                }
            }
            else
                rc = libssh2_userauth_password_ex(Ssh, Params.User, (unsigned int)strlen(Params.User),
                                                  Params.Password, (unsigned int)strlen(Params.Password), NULL);
            if (rc == 0)
            {
                Log("Authenticated with password.");
                return TRUE;
            }
        }
        else
        {
            kbdDone = TRUE;
            rc = libssh2_userauth_keyboard_interactive_ex(Ssh, Params.User,
                                                          (unsigned int)strlen(Params.User), &kbd_callback);
            if (rc == 0 && !KbdStopped)
            {
                Log("Authenticated with keyboard-interactive.");
                return TRUE;
            }
            if (KbdStopped)
                return FALSE;
        }
        int lastErrno = libssh2_session_last_errno(Ssh);
        BOOL lost = IsKeyExchangeFailure(lastErrno) || UserAsked && ClassifyAuthFailure(rc, lastErrno) == afTransport;
        CSFTPAuthMethods left = {FALSE, FALSE, FALSE, FALSE};
        if (!lost)
        {
            // a refused password goes on to the questions the server named already without asking it
            // again: that would count as one more failed attempt there (MaxAuthTries)
            if (usePassword && useKbd)
                continue;
            QueryAuthMethods(Ssh, Params.User, &left);
            lost = UserAsked && !left.Known; // the library reports a connection closed meanwhile as a refusal
        }
        if (lost)
        {
            // the server did not wait for the answer (a login time limit), nothing was refused
            SplU8CopyTrunc(LastErrorText, sizeof(LastErrorText), LoadStrU8(IDS_ERR_CONNLOST));
            if (result != NULL)
                *result = crTimeout;
            return FALSE;
        }
        if (!left.Known)
            break;
        if (usePassword ? !left.Password : !left.Kbd)
        {
            Log("The server accepted this step and asks for another one.");
            stepAccepted = TRUE;
        }
        methods = left;
    }

    // a refused answer or a step this program cannot do is not a wrong password
    BOOL refused = UserAsked || stepAccepted;
    SplU8CopyTrunc(LastErrorText, sizeof(LastErrorText), LoadStrU8(refused ? IDS_ERR_LOGINREFUSED : IDS_ERR_AUTHPASSWORD));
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

    if (!OpenSocket(result))
    {
        Log(LastErrorText);
        return FALSE;
    }

    Ssh = libssh2_session_init_ex(WipingAlloc, WipingFree, WipingRealloc, this); // feature 531
    if (Ssh == NULL)
    {
        SplU8CopyTrunc(LastErrorText, sizeof(LastErrorText), LoadStrU8(IDS_ERR_SSHSESSION));
        Disconnect();
        return FALSE;
    }
    libssh2_session_set_blocking(Ssh, 1);
    long timeoutMs = (Params.OperationTimeoutSec > 0 ? Params.OperationTimeoutSec : 30) * 1000L;
    libssh2_session_set_timeout(Ssh, timeoutMs);

    if (!SftpOfferAlgorithms(Ssh)) // sshalgs.h
    {
        SplU8CopyTrunc(LastErrorText, sizeof(LastErrorText), LoadStrU8(IDS_ERR_SSHSESSION));
        Disconnect();
        return FALSE;
    }

    // CF-27: honor the user's compression setting (previously a dead option -
    // the flag was never applied). Must be set before the handshake.
    if (Params.UseCompression)
        libssh2_session_flag(Ssh, LIBSSH2_FLAG_COMPRESS, 1);

    if (libssh2_session_handshake(Ssh, Socket) != 0)
    {
        SetLastErrorFromSsh(LoadStrU8(IDS_ERR_HANDSHAKE));
        Log(LastErrorText);
        if (result != NULL)
            *result = crHandshakeFailed;
        Disconnect();
        return FALSE;
    }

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

    Sftp = libssh2_sftp_init(Ssh);
    if (Sftp == NULL)
    {
        SetLastErrorFromSsh(LoadStrU8(IDS_ERR_SFTPINIT));
        Log(LastErrorText);
        if (result != NULL)
            *result = crSFTPInitFailed;
        Disconnect();
        return FALSE;
    }

    if (Params.KeepAliveSec > 0)
        libssh2_keepalive_config(Ssh, 1, Params.KeepAliveSec);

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
// wait window and polls its Close button; pressing it cancels the attempt by
// shutting the socket down, so a stalled server can no longer freeze the app
// (FR-002) and cancel takes effect in about a second (SC-004).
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
            // Re-issued every poll: the socket may not have existed yet when the
            // first cancel arrived (worker still resolving/connecting).
            RequestCancel();
        }
    }
    SalamanderGeneral->DestroySafeWaitWindow();
    ::CloseHandle(hThread); // the Win32 one - CSFTPSession has its own CloseHandle
    ForgetUser();

    if (result != NULL)
        *result = ctx.Result;
    if (!ctx.Ok && IsCancelRequested())
    {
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
    if (ConnectRunning)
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
                trustStore->Trust(Params.Host, Params.Port, HostKeyInfo.TypeName,
                                  PendingHostKeyB64, HostKeyInfo.Fingerprint);
                LogFmt("Host key %s (%s) accepted and stored.", HostKeyInfo.TypeName,
                       HostKeyInfo.Fingerprint);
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

// feature 220: see Disconnect
void CSFTPSession::ShutDownSocketForTeardown()
{
    EnterCriticalSection(&SocketLock);
    if (Socket != INVALID_SOCKET)
        shutdown(Socket, SD_BOTH);
    LeaveCriticalSection(&SocketLock);
}

void CSFTPSession::Disconnect()
{
    // feature 051 (U5): tearing a session down talks to the server three times
    // (sftp_shutdown, session_disconnect, session_free). On a host that went
    // silent each of those used to wait out the full operation timeout, so
    // closing a panel could stall for a minute and a half. Give teardown a short
    // deadline - and none at all once the session is known dead or cancelled.
    if (Ssh != NULL)
    {
        long teardownMs = (Connected && !IsCancelRequested()) ? 2000L : 1L;
        libssh2_session_set_timeout(Ssh, teardownMs);
    }
    // feature 220: a step that ran out of its deadline (the server did not answer the channel's
    // close) freed nothing - the SFTP structure, the channel and the whole session stayed allocated
    // (the Debug build's leak report at exit). Then the socket is shut down - its handle stays
    // valid, so libssh2 never reaches another connection that might reuse a closed handle - and
    // the step is repeated: a read then fails at once and the channel and the SFTP structure are
    // freed. Not covered (libssh2): a partly sent packet of an earlier request (a new packet is
    // refused) and SFTP handles left open on a dead session.
    BOOL socketShut = FALSE;
    if (Sftp != NULL)
    {
        if (libssh2_sftp_shutdown(Sftp) != 0)
        {
            ShutDownSocketForTeardown();
            socketShut = TRUE;
            if (libssh2_sftp_shutdown(Sftp) != 0)
                Log("SFTP teardown: the SFTP subsystem could not be released.");
        }
        Sftp = NULL;
    }
    if (Ssh != NULL)
    {
        if (!socketShut)
            libssh2_session_disconnect(Ssh, "Bye");
        if (libssh2_session_free(Ssh) != 0)
        {
            if (!socketShut)
                ShutDownSocketForTeardown();
            if (libssh2_session_free(Ssh) != 0)
                Log("SFTP teardown: the SSH session could not be released.");
        }
        Ssh = NULL;
    }
    EnterCriticalSection(&SocketLock);
    if (Socket != INVALID_SOCKET)
    {
        closesocket(Socket);
        Socket = INVALID_SOCKET;
    }
    LeaveCriticalSection(&SocketLock);
    Connected = FALSE;
}

BOOL CSFTPSession::RealPath(const char* path, char* absPath, int absPathSize)
{
    if (NoRequest(TRUE) || PathTooLong(path, NULL, TRUE)) // feature 140: nothing is sent on a dead session
        return FALSE;
    // libssh2 does not NUL-terminate; reserve a byte and always terminate
    int rc = libssh2_sftp_realpath(Sftp, path, absPath, absPathSize - 1);
    if (rc <= 0)
    {
        if (rc < 0)
            NoteFailure(rc, FALSE); // feature 140: a timed-out request ends the session (the caller asks IsConnected())
        // fall back to the requested path
        lstrcpynA(absPath, (path != NULL && path[0]) ? path : "/", absPathSize);
        return path != NULL && path[0] != 0;
    }
    if (rc >= absPathSize)
        rc = absPathSize - 1;
    absPath[rc] = 0;
    return TRUE;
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

    LIBSSH2_SFTP_HANDLE* dir = libssh2_sftp_opendir(Sftp, path);
    if (dir == NULL)
        return RequestFailed(FailedPointerCallCode(), "opendir");

    char nameBuf[2048];
    char longEntry[2048];
    LIBSSH2_SFTP_ATTRIBUTES attrs;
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
        if (SalamanderGeneral->GetSafeWaitWindowClosePressed())
        {
            if (cancel != NULL)
                *cancel = TRUE;
            stopped = TRUE;
            break;
        }
        memset(&attrs, 0, sizeof(attrs));
        // CF-13: readdir_ex returns the NAME length only, not the longentry
        // length, and libssh2 does not NUL-terminate longentry. Zero the whole
        // buffer first so a terminator always follows the copied bytes (and a
        // missing longname does not reuse the previous entry's owner/group).
        memset(longEntry, 0, sizeof(longEntry));
        int rc = libssh2_sftp_readdir_ex(dir, nameBuf, sizeof(nameBuf) - 1, longEntry, sizeof(longEntry) - 1, &attrs);
        BOOL probeFailed = FALSE;
#ifdef _DEBUG
        if (rc > 0 && probeFailAt > 0 && !(rc <= 2 && nameBuf[0] == '.' && (rc == 1 || nameBuf[1] == '.')) &&
            ++probeRead == probeFailAt)
        {
            rc = LIBSSH2_ERROR_SOCKET_TIMEOUT; // the seam: this read "failed"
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
            // the reason, before closedir replaces the session's status. The library does not
            // record an error for every failure of this call (a name that does not fit the
            // buffer returns its code and leaves the session's last error as it was - the text
            // of some earlier failure), so the session's text is used only when it belongs to
            // this code.
            if (Ssh != NULL && libssh2_session_last_errno(Ssh) == rc)
                SetLastErrorFromSftp("readdir");
            else if (rc == LIBSSH2_ERROR_BUFFER_TOO_SMALL)
                SplU8CopyTrunc(LastErrorText, sizeof(LastErrorText), LoadStrU8(IDS_TOOLONGPATH));
            else
                _snprintf_s(LastErrorText, _TRUNCATE, "readdir: libssh2 error %d", rc);
            // feature 140: a read that timed out or broke ends the session (it only failed the
            // listing before, and the next request went out on the same connection). Not for
            // the seam of feature 133: its rows are a listing that fails on a LIVE session.
            if (!probeFailed)
                NoteFailure(rc, TRUE);
            break;
        }
        nameBuf[rc] = 0;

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
        if (attrs.flags & LIBSSH2_SFTP_ATTR_PERMISSIONS)
        {
            e->Mode = attrs.permissions;
            e->HasMode = TRUE;
        }
        if (attrs.flags & LIBSSH2_SFTP_ATTR_SIZE)
        {
            e->Size = attrs.filesize;
            e->HasSize = TRUE;
        }
        if (attrs.flags & LIBSSH2_SFTP_ATTR_UIDGID)
        {
            e->Uid = attrs.uid;
            e->Gid = attrs.gid;
        }
        if (attrs.flags & LIBSSH2_SFTP_ATTR_ACMODTIME)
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
    // feature 140: the handle of a dead session is not closed through the library (see
    // CloseHandle). A close that fails changes nothing about the listing - the server has said
    // "no more entries" - but when it is the transport that failed, the session ends here and
    // the caller's next request is not sent.
    if (Connected)
    {
        int closeRc = libssh2_sftp_closedir(dir);
        if (closeRc != 0)
            NoteFailure(closeRc, !(complete || stopped)); // (a failed listing keeps the reason of its own failure)
    }
    return complete || stopped;
}

BOOL CSFTPSession::Stat(const char* path, BOOL followSymlink, LIBSSH2_SFTP_ATTRIBUTES* attrs)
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
    int rc = libssh2_sftp_stat_ex(Sftp, path, (unsigned int)strlen(path),
                                  followSymlink ? LIBSSH2_SFTP_STAT : LIBSSH2_SFTP_LSTAT, attrs);
    // feature 139: a timed-out or broken request marks the session dead like every other
    // request does. Otherwise the library keeps the half-done request and gives its late
    // answer to the NEXT stat. (The error text is left alone, as before - feature 140: except
    // when this request ended the session; then it says so.)
    if (rc != 0)
        NoteFailure(rc, FALSE);
    return rc == 0;
}

CSFTPStatResult CSFTPSession::StatEx(const char* path, BOOL followSymlink, LIBSSH2_SFTP_ATTRIBUTES* attrs)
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
    int rc = libssh2_sftp_stat_ex(Sftp, path, (unsigned int)strlen(path),
                                  followSymlink ? LIBSSH2_SFTP_STAT : LIBSSH2_SFTP_LSTAT, attrs);
    if (rc == 0)
        return sxFound;
    RequestFailed(rc, NULL); // (a dead transport: the status is 0 - sxError)
    return SftpStatusIsNotFound(LastSftpStatus) ? sxNotFound : sxError;
}

BOOL CSFTPSession::ReadLink(const char* path, char* target, int targetSize)
{
    if (NoRequest(TRUE) || PathTooLong(path, NULL, TRUE)) // feature 140
        return FALSE;
    int rc = libssh2_sftp_symlink_ex(Sftp, path, (unsigned int)strlen(path), target, targetSize - 1,
                                     LIBSSH2_SFTP_READLINK);
    if (rc <= 0)
    {
        if (rc < 0)
            NoteFailure(rc, FALSE); // feature 140
        return FALSE;
    }
    target[rc] = 0;
    return TRUE;
}

BOOL CSFTPSession::Mkdir(const char* path, long mode)
{
    // feature 131: every failure leaves its own reason (the message of the caller showed the
    // text of an earlier failure, or none)
    // feature 140: every request below - not sent on a dead session (NoRequest); a failure
    // that is a dead transport ends the session (RequestFailed)
    if (NoRequest() || PathTooLong(path))
        return FALSE;
    int rc = libssh2_sftp_mkdir_ex(Sftp, path, (unsigned int)strlen(path), mode);
    if (rc != 0)
        return RequestFailed(rc, NULL);
    return TRUE;
}

BOOL CSFTPSession::Rmdir(const char* path)
{
    if (NoRequest() || PathTooLong(path))
        return FALSE;
    int rc = libssh2_sftp_rmdir_ex(Sftp, path, (unsigned int)strlen(path));
    if (rc != 0)
        return RequestFailed(rc, NULL);
    return TRUE;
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
    int rc = libssh2_sftp_unlink_ex(Sftp, path, (unsigned int)strlen(path));
    if (rc != 0)
        return RequestFailed(rc, NULL);
    return TRUE;
}

BOOL CSFTPSession::Rename(const char* from, const char* to, BOOL replace)
{
    if (NoRequest() || PathTooLong(from, to))
        return FALSE;
    LogFmt("Rename %s -> %s", from, to);
    // Two requests exist, and they differ in what happens to an existing target:
    //  - posix-rename@openssh.com (an extension OpenSSH and most servers advertise) is
    //    rename(2): atomic, and it REPLACES an existing target without a word;
    //  - the standard SSH_FXP_RENAME. libssh2 negotiates SFTP version 3 at most
    //    (LIBSSH2_SFTP_VERSION 3; a higher version offered by the server is lowered to it),
    //    and for a version below 5 it does not send the flags at all (sftp.c, sftp_rename:
    //    the flags word is stored only when version >= 5) - in version 3 the request has no
    //    way to ask for an overwrite, and the server refuses an existing target (OpenSSH:
    //    SSH_FX_FAILURE).
    // feature 139: the posix-rename extension used to be tried first for every rename, so
    // Quick Rename onto an existing name replaced that other file silently. It is now used
    // only with 'replace' (the caller asked the user). Without it only the standard request
    // is sent, and without the OVERWRITE flag - so that it could not replace anything even
    // if a later library negotiated version 5 (ATOMIC and NATIVE are the library's own
    // defaults next to OVERWRITE; they only say how, not whether an existing target goes).
    int rc;
    if (replace)
    {
        rc = libssh2_sftp_posix_rename_ex(Sftp, from, (unsigned int)strlen(from),
                                          to, (unsigned int)strlen(to));
        // The plain request follows ONLY when the extension is not there: the library answers
        // LIBSSH2_FX_OP_UNSUPPORTED itself, without sending anything, when the server did not
        // advertise it (sftp.c, sftp_posix_rename), or the server says so. Any other failure
        // is the answer (it used to be followed by the plain request, whose FAILURE - "the
        // target exists" - then hid a PERMISSION_DENIED from the caller, and a timed-out
        // request was followed by another on a dead session). The plain request cannot
        // replace on a version 3 server; the caller copes.
        BOOL noExtension = rc == LIBSSH2_FX_OP_UNSUPPORTED ||
                           (rc == LIBSSH2_ERROR_SFTP_PROTOCOL && libssh2_sftp_last_error(Sftp) == LIBSSH2_FX_OP_UNSUPPORTED);
        // feature 140: (and only on a session that lives - 'noExtension' is an answer of the
        // server or of the library itself, so this is a guard)
        if (noExtension && Connected)
            rc = libssh2_sftp_rename_ex(Sftp, from, (unsigned int)strlen(from),
                                        to, (unsigned int)strlen(to),
                                        LIBSSH2_SFTP_RENAME_OVERWRITE);
    }
    else
    {
        rc = libssh2_sftp_rename_ex(Sftp, from, (unsigned int)strlen(from),
                                    to, (unsigned int)strlen(to),
                                    LIBSSH2_SFTP_RENAME_ATOMIC | LIBSSH2_SFTP_RENAME_NATIVE);
    }
    if (rc != 0)
    {
        // capture the real libssh2 error - Rename previously returned FALSE
        // without setting LastErrorText, so "Cannot rename ..." showed no reason.
        // feature 131: the server's status, not only "SFTP Protocol Error"
        // (LIBSSH2_FX_OP_UNSUPPORTED from the library itself is a positive number: not a transport code)
        RequestFailed(rc, NULL);
        Log(LastErrorText);
    }
    return rc == 0;
}

BOOL CSFTPSession::Symlink(const char* target, const char* linkPath)
{
    if (NoRequest() || PathTooLong(target, linkPath))
        return FALSE;
    // libssh2_sftp_symlink(sftp, orig, linkpath): create 'linkpath' pointing to 'orig'
    int rc = libssh2_sftp_symlink_ex(Sftp, target, (unsigned int)strlen(target),
                                     (char*)linkPath, (unsigned int)strlen(linkPath), LIBSSH2_SFTP_SYMLINK);
    if (rc != 0)
        return RequestFailed(rc, NULL);
    return TRUE;
}

BOOL CSFTPSession::Chmod(const char* path, unsigned long mode)
{
    if (NoRequest() || PathTooLong(path))
        return FALSE;
    LIBSSH2_SFTP_ATTRIBUTES attrs;
    memset(&attrs, 0, sizeof(attrs));
    attrs.flags = LIBSSH2_SFTP_ATTR_PERMISSIONS;
    attrs.permissions = mode;
    int rc = libssh2_sftp_stat_ex(Sftp, path, (unsigned int)strlen(path), LIBSSH2_SFTP_SETSTAT, &attrs);
    if (rc != 0)
        return RequestFailed(rc, NULL);
    return TRUE;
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
    LIBSSH2_SFTP_ATTRIBUTES attrs;
    memset(&attrs, 0, sizeof(attrs));
    int rc;
    if (!setUid || !setGid)
    {
        // start from the current uid/gid so a "leave unchanged" field keeps its value.
        // feature 140: when they cannot be read, nothing is changed. A failed read used to be
        // taken for "both are 0": the field that was to stay became 0 (root) where the server
        // let it - and after a timeout the second request went out on a dead session.
        rc = libssh2_sftp_stat_ex(Sftp, path, (unsigned int)strlen(path), LIBSSH2_SFTP_STAT, &attrs);
        if (rc != 0)
            return RequestFailed(rc, NULL);
        if ((attrs.flags & LIBSSH2_SFTP_ATTR_UIDGID) == 0)
        {
            SplU8CopyTrunc(LastErrorText, sizeof(LastErrorText), LoadStrU8(IDS_WHY_OWNERNOTREPORTED));
            LastSftpStatus = 0;
            return FALSE;
        }
    }
    attrs.flags = LIBSSH2_SFTP_ATTR_UIDGID;
    if (setUid)
        attrs.uid = uid;
    if (setGid)
        attrs.gid = gid;
    rc = libssh2_sftp_stat_ex(Sftp, path, (unsigned int)strlen(path), LIBSSH2_SFTP_SETSTAT, &attrs);
    if (rc != 0)
        return RequestFailed(rc, NULL);
    return TRUE;
}

BOOL CSFTPSession::SetMTime(const char* path, __int64 mtime)
{
    if (NoRequest() || PathTooLong(path))
        return FALSE;
    LIBSSH2_SFTP_ATTRIBUTES attrs;
    memset(&attrs, 0, sizeof(attrs));
    attrs.flags = LIBSSH2_SFTP_ATTR_ACMODTIME;
    attrs.mtime = (unsigned long)mtime;
    attrs.atime = (unsigned long)mtime;
    int rc = libssh2_sftp_stat_ex(Sftp, path, (unsigned int)strlen(path), LIBSSH2_SFTP_SETSTAT, &attrs);
    if (rc != 0)
        return RequestFailed(rc, NULL);
    return TRUE;
}

LIBSSH2_SFTP_HANDLE* CSFTPSession::OpenRead(const char* path)
{
    if (NoRequest() || PathTooLong(path))
        return NULL;
#ifdef _DEBUG
    if (ProbeTimeoutAt(path))
    {
        ProbeTimedOut();
        return NULL;
    }
#endif
    LIBSSH2_SFTP_HANDLE* h = libssh2_sftp_open_ex(Sftp, path, (unsigned int)strlen(path), LIBSSH2_FXF_READ, 0, LIBSSH2_SFTP_OPENFILE);
    if (h == NULL)
        RequestFailed(FailedPointerCallCode(), NULL); // feature 131: the reason shown by "Cannot download ..."
    return h;
}

LIBSSH2_SFTP_HANDLE* CSFTPSession::OpenWrite(const char* path, long mode, BOOL append)
{
    if (NoRequest() || PathTooLong(path))
        return NULL;
    unsigned long flags = LIBSSH2_FXF_WRITE | LIBSSH2_FXF_CREAT;
    if (append)
        flags |= LIBSSH2_FXF_APPEND;
    else
        flags |= LIBSSH2_FXF_TRUNC;
    LIBSSH2_SFTP_HANDLE* h = libssh2_sftp_open_ex(Sftp, path, (unsigned int)strlen(path), flags, mode, LIBSSH2_SFTP_OPENFILE);
    if (h == NULL)
        RequestFailed(FailedPointerCallCode(), NULL); // feature 131: the reason shown by "Cannot upload ..."
    return h;
}

LIBSSH2_SFTP_HANDLE* CSFTPSession::OpenWriteNew(const char* path, long mode, BOOL truncate)
{
    if (NoRequest() || PathTooLong(path))
        return NULL;
    // feature 139: EXCL - the server creates the file or fails; an existing file is not
    // opened, a symbolic link of that name is not followed
    // feature 258: 'truncate' adds TRUNC - nothing on a server that keeps EXCL; on one that
    // ignores it, the file then holds exactly what is written (not the new data over an old tail)
    unsigned long flags = LIBSSH2_FXF_WRITE | LIBSSH2_FXF_CREAT | LIBSSH2_FXF_EXCL | (truncate ? LIBSSH2_FXF_TRUNC : 0);
    LIBSSH2_SFTP_HANDLE* h = libssh2_sftp_open_ex(Sftp, path, (unsigned int)strlen(path), flags, mode, LIBSSH2_SFTP_OPENFILE);
    if (h == NULL)
        RequestFailed(FailedPointerCallCode(), NULL);
    return h;
}

void CSFTPSession::SeekWrite(LIBSSH2_SFTP_HANDLE* h, unsigned __int64 offset)
{
    // (talks to nobody: libssh2_sftp_seek64 only sets the offset of the next read / write and
    // drops what the handle has buffered - nothing to gate)
    if (h != NULL)
        libssh2_sftp_seek64(h, offset);
}

__int64 CSFTPSession::Read(LIBSSH2_SFTP_HANDLE* h, char* buf, int len)
{
    if (h == NULL)
        return -1;
    if (NoRequest()) // feature 140: a read on a dead session would hand out the late answer of an earlier request
        return -1;
    __int64 n = libssh2_sftp_read(h, buf, len);
    if (n < 0)
        NoteFailure((int)n, FALSE); // feature 051 (U7): notice a dropped transport
    return n;
}

__int64 CSFTPSession::Write(LIBSSH2_SFTP_HANDLE* h, const char* buf, int len)
{
    if (h == NULL)
        return -1;
    if (NoRequest()) // feature 140
        return -1;
    // libssh2_sftp_write may accept only part of the buffer; caller loops
    __int64 n = libssh2_sftp_write(h, buf, len);
    if (n < 0)
        NoteFailure((int)n, FALSE);
    return n;
}

void CSFTPSession::CloseHandle(LIBSSH2_SFTP_HANDLE* h)
{
    if (h == NULL)
        return;
    // feature 140: not through the library on a dead (or freed) session - see session.h. The
    // handle is then never touched again: nothing can free it twice.
    if (NoRequest(TRUE))
        return;
    int rc = libssh2_sftp_close_handle(h);
    if (rc != 0)
        NoteFailure(rc, FALSE); // a close that timed out ends the session like any other request
}

BOOL CSFTPSession::CloseHandleChecked(LIBSSH2_SFTP_HANDLE* h)
{
    if (h == NULL)
        return TRUE; // nothing was open
    if (NoRequest()) // feature 140: not closed, so not confirmed
        return FALSE;
    // (sftp.c, sftp_close_handle: the handle is freed once the server answered or the request
    // could not be sent. When the wait for the answer times out, the blocking wrapper returns
    // with the handle still allocated and its close half done; it is not used again here -
    // the session is dead from then on.)
    int rc = libssh2_sftp_close_handle(h);
    if (rc != 0)
        return RequestFailed(rc, "close");
    return TRUE;
}

void CSFTPSession::Keepalive(int* secondsToNext)
{
    int next = 0;
    if (Ssh != NULL && Connected) // feature 140: nothing is sent on a session marked dead
    {
        // feature 051 (U3): the keepalive runs on the UI thread from the FS timer.
        // On a peer that vanished silently the send used to stall for the whole
        // operation timeout, once per tick. Bound it tightly - a keepalive is
        // worth at most a moment, and losing one tick is harmless.
        long saved = (Params.OperationTimeoutSec > 0 ? Params.OperationTimeoutSec : 30) * 1000L;
        libssh2_session_set_timeout(Ssh, 2000);
        int rc = libssh2_keepalive_send(Ssh, &next);
        libssh2_session_set_timeout(Ssh, saved);
        if (rc != 0)
            NoteTransportError(rc); // a dead transport must not look alive
    }
    if (secondsToNext != NULL)
        *secondsToNext = next;
}

// feature 051 (U7): mark the session dead when a libssh2 call reports a
// transport-level failure. 'Connected' used to be cleared only by Disconnect(),
// so after a cable pull or server restart IsConnected() kept returning TRUE,
// EnsureConnected() short-circuited, and every following operation failed with a
// raw libssh2 error and no way to recover short of closing the panel.
void CSFTPSession::NoteTransportError(int rc)
{
    // feature 140: a code a call RETURNED is judged by SftpRcIsDeadTransport (every negative
    // code but three). With 0 the session's last error is looked at - the library does not
    // clear it on success (EAGAIN stays there after a read that succeeded), so only the codes
    // that are beyond doubt count on that route (SftpErrnoIsDeadTransport, the list of 051).
    int code = rc;
    BOOL dead;
    if (code != 0)
        dead = SftpRcIsDeadTransport(code);
    else
    {
        code = Ssh != NULL ? libssh2_session_last_errno(Ssh) : 0;
        dead = SftpErrnoIsDeadTransport(code);
    }
    if (dead && Connected)
    {
        LogFmt("Connection to the server was lost (libssh2 error %d).", code);
        Connected = FALSE; // EnsureConnected() will offer to reconnect
    }
}

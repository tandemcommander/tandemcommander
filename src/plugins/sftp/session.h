// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#include "sshlink.h"

class CSFTPHostKeyList;
class CSFTPTransfer; // feature 574 (transfer.h)

// one entry returned by a directory listing
struct CSFTPDirEntry
{
    char* Name;         // heap UTF-8 name (single path component)
    unsigned long Mode; // permissions incl. type bits (0 if unknown)
    unsigned __int64 Size;
    unsigned long Uid;
    unsigned long Gid;
    __int64 Mtime; // seconds since Unix epoch
    char* Owner;   // heap owner name or NULL (numeric fallback)
    char* Group;   // heap group name or NULL
    BOOL HasMode;
    BOOL HasSize;
    BOOL HasMtime;

    CSFTPDirEntry();
    ~CSFTPDirEntry();
};

// result of the host-key verification step
enum CSFTPHostKeyResult
{
    hkOk = 0,      // key trusted (known match or user accepted)
    hkAborted = 1, // user aborted / declined
    hkError = 2,   // could not obtain key
};

// how the connection ended up (for error reporting, FR-024)
enum CSFTPConnectResult
{
    crOk = 0,
    crResolveFailed,
    crConnectFailed,
    crHandshakeFailed,
    crHostKeyRejected,
    crAuthFailed,
    crAuthPassword,
    crAuthKey,
    crKeyUnlock,
    crKeyFileMissing,
    crNoAuthMethod,
    crSFTPInitFailed,
    crCancelled,
    crTimeout,
};

// feature 139: what CSFTPSession::StatEx found out
enum CSFTPStatResult
{
    sxFound = 0,    // the attributes were read
    sxNotFound = 1, // the server said: no such file / no such path
    sxError = 2,    // anything else - it is NOT known whether the item exists
};

// parameters needed to (re)establish a connection
struct CSFTPConnectParams
{
    char Host[256];
    int Port;
    char User[256];
    int AuthMethod;     // CSFTPAuthMethod
    char Password[SFTP_SECRET_BUF]; // decrypted, in-memory only
    char KeyFile[MAX_PATH];
    char Passphrase[SFTP_SECRET_BUF]; // decrypted, in-memory only
    BOOL UseCompression;
    int ConnectTimeoutSec;
    int OperationTimeoutSec;
    int KeepAliveSec;
    // feature 573: the user has just waited out the time-out at this server; connecting again may take HURRY_MS
    // until the server answers, not the whole time again
    BOOL Hurry;
    enum
    {
        HURRY_MS = 1500
    };

    CSFTPConnectParams()
    {
        memset(this, 0, sizeof(*this));
        Port = 22;
    }
    void WipeSecrets()
    {
        SecureZeroMemory(Password, sizeof(Password));
        SecureZeroMemory(Passphrase, sizeof(Passphrase));
    }
};

// feature 051: what a non-interactive connect attempt needs from the user
// before it can be retried. Every dialog lives on the UI thread, so the connect
// worker never prompts - it stops and reports one of these instead (D4/D5).
enum CSFTPConnectPrompt
{
    cpNone = 0,
    cpHostKey,    // host key unknown or changed: user must confirm
    cpPassphrase, // the private key could not be unlocked
    cpPassword,   // server refused the key but offers password authentication
};

// Data the UI thread needs to render the host-key dialog for cpHostKey.
struct CSFTPHostKeyPrompt
{
    BOOL Changed; // TRUE = stored key differs (warning variant)
    char TypeName[64];
    char Fingerprint[128];
    char StoredFingerprint[128]; // the stored key's, or (feature 487) the key approved during this connect
};

// feature 531: one question of the server for the user (texts cleaned by salsshkbdint.h)
struct CSFTPKbdQuestion
{
    const WCHAR* Name;
    const WCHAR* Instruction;
    const WCHAR* Prompt;
    const char* PasswordFor; // not NULL: no text of the server - the password of this user is wanted
    BOOL Echo;               // TRUE = the answer may be shown while it is typed
    char Answer[SFTP_SECRET_BUF]; // UTF-8; wiped by the one who asks
};

// ****************************************************************************
// CSFTPSession - one connection to a server (CSshLink, sshlink.h) as the plug-in uses it.
// One session belongs to one panel FS or one operation worker; not shared
// across threads. The connect sequence runs on a worker thread (feature 051)
// so a stalled server can no longer freeze the application.
// ****************************************************************************

class CSFTPSession
{
protected:
    CSshLink Link;
    BOOL SftpStarted; // the connection was established whole
    BOOL Connected;   // ... and it lives

    CSFTPConnectParams Params;
    int LogUID; // session log id, -1 = none

    char LastErrorText[512]; // human-readable last error
    // feature 139: the SFTP status (SSH_FX_*) of the last failed request when the SERVER
    // answered with one; 0 when the failure was not a status (transport, timeout, memory,
    // not connected). Written wherever LastErrorText is written by an SFTP request.
    unsigned long LastSftpStatus;
    BOOL AtomicRename; // RenameWasAtomic()

    // feature 051 connect state (worker thread <-> UI thread)
    CSFTPConnectPrompt Prompt;      // what the last attempt needs from the user
    CSFTPHostKeyPrompt HostKeyInfo; // valid when Prompt == cpHostKey
    // feature 487: the key the user approved during the current Connect (Trust or Once) - the whole
    // base64 blob, the host and the port they were shown. A later round of the same connect accepts
    // a key the trust store does not hold only when it is exactly this one (SalSshHostKeyApprovalCovers);
    // before, a plain flag accepted ANY key, so a man-in-the-middle could present its own key in the
    // round that sends the password. Cleared at the start of every Connect.
    char* ApprovedHostKeyB64;              // owned; NULL = nothing approved
    char* ApprovedHost;                    // owned
    int ApprovedPort;
    char ApprovedHostKeyFingerprint[128];  // for the log and the warning variant of the question
    char* PendingHostKeyB64;               // owned: the whole blob the last cpHostKey prompt is about
    BOOL ServerOffersPassword;      // password auth available as a fallback
    BOOL TellKeyError; // feature 572: LastErrorText says why a key that worked before is refused; shown before the question for a password
    volatile LONG CancelRequested;  // set by the UI thread; polled by waits

    // feature 258: temporary files of uploads (".tcpart-*", full server paths, malloc) that could
    // not be removed because this session had lost its connection; offered for deletion at the
    // next upload. Memory only; kept by Disconnect (a reconnect reuses this object).
    char* LeftTemps[16]; // (MAX_LEFT_TEMPS)
    int LeftTempCount;

    // feature 531: questions of the server during the login. Valid while one attempt runs.
    HWND UserParent;         // NULL = nobody to ask
    DWORD UserThreadID;      // the thread that shows the dialogs
    HANDLE AskEvent;         // worker -> UI: 'Question' waits
    HANDLE AnswerEvent;      // UI -> worker: 'QuestionAnswered' is set
    CSFTPKbdQuestion* Question;
    BOOL QuestionAnswered;
    BOOL KbdPasswordUsed;    // the known password answered a question of this login already
    BOOL KbdStopped;         // a question was not answered: the login ends
    BOOL UserAsked;          // the user was asked in this login
    BOOL ConnectRunning;     // Connect is on the stack

    CSFTPTransfer* Transfer; // feature 574: the copy or move that runs on a thread of its own, NULL = none
    BOOL WorkerWaits;        // ... its worker waits for an answer: only the timer may keep the connection alive
    DWORD OwnerThreadID;     // ... and the only thread that may use the connection meanwhile

public:
    CSFTPSession();
    ~CSFTPSession();

    void SetLogUID(int uid) { LogUID = uid; }
    int GetLogUID() const { return LogUID; }

    BOOL IsConnected() const { return Connected; }

    // feature 574: while a transfer runs, the connection belongs to its thread ('threadID'). A request of any other thread
    // is refused and leaves the session as it is, the error text too. NULL = the transfer is over: a cancel is forgotten.
    void SetTransfer(CSFTPTransfer* transfer, DWORD threadID);
    CSFTPTransfer* GetTransfer() const { return Transfer; }
    BOOL UsedByOther() const { return Transfer != NULL && OwnerThreadID != GetCurrentThreadId(); }
    void SetWorkerWaits(BOOL waits) { WorkerWaits = waits; } // main thread: a question of the transfer is open
    // who is told of the bytes the server has confirmed (CSshLink::TellWritten)
    void TellWritten(CSshLink::CWrittenFunction told, void* context) { Link.TellWritten(told, context); }
    const char* GetLastErrorText() const { return LastErrorText; }
    // feature 139: see LastSftpStatus (valid after a request that reported a failure through
    // GetLastErrorText(); plain Stat does not set it - StatEx does)
    unsigned long GetLastSftpStatus() const { return LastSftpStatus; }

    // Establishes the transport, verifies the host key (via 'trustStore' and,
    // when interaction is needed, prompting through 'parent'), authenticates,
    // and starts the SFTP subsystem. 'result' receives a precise outcome.
    // Returns TRUE only on a fully usable SFTP session.
    BOOL Connect(HWND parent, const CSFTPConnectParams* params,
                 CSFTPHostKeyList* trustStore, CSFTPConnectResult* result);

    // Re-establishes a dropped session using the stored params (FR-023).
    BOOL Reconnect(HWND parent, CSFTPHostKeyList* trustStore, CSFTPConnectResult* result);

    void Disconnect();

    enum { MAX_LEFT_TEMPS = 16 }; // feature 258: the size of LeftTemps
    // feature 258: remembers 'path' (see LeftTemps); FALSE = not remembered (full, a copy cannot
    // be made, or it is there already - TRUE then)
    BOOL NoteLeftTemp(const char* path);
    // feature 258: hands the remembered paths to the caller (each to be freed with free) and
    // forgets them; returns their number (0..MAX_LEFT_TEMPS), 'paths' has MAX_LEFT_TEMPS slots
    int TakeLeftTemps(char** paths);

    // Resolves the server's home / a relative path to an absolute one.
    BOOL RealPath(const char* path, char* absPath, int absPathSize);
    // feature 575: only what the server says, never the path as it was given; free() it, NULL = not known
    char* RealPathAlloc(const char* path);

    // Lists 'path'. Appends heap-owned CSFTPDirEntry* to 'entries'. 'cancel'
    // (if not NULL) is polled to allow the caller to abort a huge listing.
    BOOL ListDir(const char* path, TIndirectArray<CSFTPDirEntry>* entries,
                 volatile BOOL* cancel);

    // stat/lstat: fills a single entry's attributes. Leaves the error text alone - except
    // when the connection is lost by (or before) this request (feature 140): FALSE then
    // means "not known", never "no such file" - a caller that acts on FALSE asks IsConnected().
    BOOL Stat(const char* path, BOOL followSymlink, CSftpAttrs* attrs);
    // feature 139: stat/lstat that tells "nothing of that name" from "could not be found out".
    // sxError sets GetLastErrorText() / GetLastSftpStatus(); a caller that is about to write
    // must not take it for "nothing there".
    CSFTPStatResult StatEx(const char* path, BOOL followSymlink, CSftpAttrs* attrs);
    BOOL ReadLink(const char* path, char* target, int targetSize);

    BOOL Mkdir(const char* path, long mode);
    BOOL Rmdir(const char* path);
    BOOL Unlink(const char* path);
    // feature 139: 'replace' TRUE = an existing target is replaced where the server can do it
    // (the caller has the user's consent); FALSE = the request can never replace anything -
    // the server refuses an existing target (Quick Rename, a new file put in place)
    BOOL Rename(const char* from, const char* to, BOOL replace);
    // feature 575: the last Rename was refused by the request that replaces in one step: nothing has changed on the server,
    // and the old file need not go to make room
    BOOL RenameWasAtomic() const { return AtomicRename; }
    BOOL Symlink(const char* target, const char* linkPath);
    BOOL Chmod(const char* path, unsigned long mode);
    // feature 018: change owner (uid) and/or group (gid); an unset field is kept
    BOOL Chown(const char* path, unsigned long uid, unsigned long gid, BOOL setUid, BOOL setGid);
    BOOL SetMTime(const char* path, __int64 mtime); // FALSE also for a date the protocol cannot carry
    // feature 575: can the protocol carry the date? (seconds in 32 bits: 1970 to 2106)
    static BOOL TimeFits(__int64 mtime) { return mtime >= 0 && mtime <= 0xFFFFFFFFLL; }
    // feature 575: the date a written file gets when it is closed (CSshLink::SetTime); one that does not fit is left out
    void SetTime(CSftpFile* h, __int64 mtime);
    BOOL TimeRefused() const { return Link.TimeRefused(); } // after the close

    // File transfer primitives (blocking). Handles are opaque.
    // 'now' (may be NULL): what Stat would say just before the file is opened, flags 0 = the server did not tell
    CSftpFile* OpenRead(const char* path, CSftpAttrs* now = NULL);
    CSftpFile* OpenWrite(const char* path, long mode, BOOL append);
    // feature 139: creates a NEW file for writing (WRITE | CREAT | EXCL): fails when anything
    // of that name exists - nothing is followed, nothing is truncated
    // feature 258: 'truncate' = also TRUNC (see session.cpp)
    CSftpFile* OpenWriteNew(const char* path, long mode, BOOL truncate = FALSE);
    void SeekWrite(CSftpFile* h, unsigned __int64 offset);
    __int64 Read(CSftpFile* h, char* buf, int len);
    __int64 Write(CSftpFile* h, const char* buf, int len);
    void CloseHandle(CSftpFile* h);
    // feature 139: the close of a written file can report that the data did not get to the
    // disk; FALSE = the server (or the transport) reported an error - GetLastErrorText() says
    // which. The handle must not be used again either way.
    // feature 140: on a session that is dead (or gone) neither close asks the server; the handle
    // is freed with the connection (CSshLink::Close). CloseHandleChecked then returns FALSE.
    BOOL CloseHandleChecked(CSftpFile* h);

    // Sends a keepalive if due; returns seconds until the next one is needed.
    void Keepalive(int* secondsToNext);

    // feature 051 (FR-003/SC-004): abort an in-progress connect. Called from the UI thread while a
    // worker waits for the server; the wait ends within a second. Safe to call when nothing is in flight.
    void RequestCancel();
    BOOL IsCancelRequested() const { return CancelRequested != 0; }

    // feature 573: TRUE = the session ended because the user closed the wait window while a request had
    // no answer. No failure to show: the operation ends without a box, except for one that names what stays.
    BOOL StoppedByUser() const { return !Connected && Link.IsDead() && Link.GetError() == sleCancelled; }
    // did a request end the session by waiting out the time-out? (the server is silent)
    BOOL TimedOut() const { return !Connected && Link.IsDead() && Link.GetError() == sleTimeout; }

protected:
    static BOOL StopWaiting(void* context); // CSshLink::CStopFunction
    ADDRINFOEXW* FindAddresses();
    BOOL OpenSocket(SOCKET* connected, CSFTPConnectResult* result);
    // Non-interactive host-key check: verifies against the trust store and, when
    // the user must decide, fills 'HostKeyInfo' and sets Prompt = cpHostKey.
    BOOL EvaluateHostKey(CSFTPHostKeyList* trustStore, CSFTPConnectResult* result);
    void ClearHostKeyApproval(); // feature 487: forget the approval (and the pending key)
    BOOL Authenticate(CSFTPConnectResult* result);
    BOOL AuthenticateSteps(CSFTPConnectResult* result);
    BOOL LoginLost(CSFTPConnectResult* result, BOOL refused);
    BOOL AnswerKbdQuestions(); // feature 531: of one round; FALSE = no answer, the attempt ends
    BOOL AskUser(CSFTPKbdQuestion* q); // feature 531; FALSE = no answer, the attempt ends
    void ForgetUser();
    BOOL ConnectRounds(HWND parent, const CSFTPConnectParams* params,
                       CSFTPHostKeyList* trustStore, CSFTPConnectResult* result);
    // One complete non-interactive connect attempt (socket, handshake, host key,
    // auth, the start of SFTP). Runs on the connect worker thread; never shows UI itself (the
    // questions of the server go through AskUser, feature 531).
    BOOL ConnectAttempt(CSFTPHostKeyList* trustStore, CSFTPConnectResult* result);
    // Runs ConnectAttempt on a worker thread while the UI thread waits with a
    // cancellable wait window (feature 051, D4).
    BOOL RunConnectAttemptOnWorker(HWND parent, CSFTPHostKeyList* trustStore,
                                   CSFTPConnectResult* result);
    void SetLastErrorFromLink(const char* prefix);
    // feature 131: the reason of a failed SFTP request (the server's status code where
    // there is one, else the session's error text); every SFTP operation that fails
    // calls it, so GetLastErrorText() never holds the text of an earlier failure
    void SetLastErrorFromSftp(const char* prefix);
    // feature 131: "not connected" as the reason; returns FALSE for 'return' statements
    BOOL SetLastErrorNotConnected();
    // feature 140: "The connection to the server was lost." as the reason ('detail', may be
    // NULL, follows in brackets); clears the SFTP status; returns FALSE for 'return' statements
    BOOL SetLastErrorLost(const char* detail);
    // feature 140, the gate of every request: TRUE = nothing may be sent - the session was
    // never established ("not connected") or it was marked dead (Connected FALSE: "the
    // connection was lost"). 'quiet': the error text and
    // the status are left alone (plain Stat, ReadLink, RealPath).
    BOOL NoRequest(BOOL quiet = FALSE);
    // feature 528: the paths of one request ('path2' may be NULL) pass SFTP_REMOTE_PATH_MAX
    // together - nothing is sent, the session stays alive; 'quiet' as above
    BOOL PathTooLong(const char* path, const char* path2 = NULL, BOOL quiet = FALSE);
    // feature 140: called after a request failed. Marks the session dead when the link has ended; then
    // the error text says that the connection was lost, with the text this failure left ('textIsSet')
    // or the link's own text as the detail.
    void NoteFailure(BOOL textIsSet);
    // feature 140: SetLastErrorFromSftp + NoteFailure; returns FALSE for 'return' statements
    BOOL RequestFailed(const char* prefix);
#ifdef _DEBUG
    // feature 140, probe seam: the request "timed out" (see ProbeTimeoutAt in session.cpp)
    void ProbeTimedOut();
#endif
    void Log(const char* text);
    void LogFmt(const char* fmt, ...);

    friend unsigned __stdcall SFTPConnectThreadProc(void* param);
};

// process-wide init / shutdown of the SSH library (called from the plugin entry/release)
BOOL InitSSH();
void ReleaseSSH();

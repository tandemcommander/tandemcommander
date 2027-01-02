// SPDX-FileCopyrightText: 2027 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

// ****************************************************************************
// CSshLink - one connection to an SSH server over libssh, and SFTP on it (feature 573).
//
// Everything of the plug-in that touches the library is here and in sshkey.cpp; the session (session.cpp)
// knows neither its types nor its error numbers. Only Windows and the library are needed, so the test
// programs (test\) run this very code.
//
// The SFTP part is our own and not the library's sftp.c: that one gives wrong data after a short answer
// when requests are sent ahead, asks for memory of the size the server says, loses the server's reason of
// a refused mkdir, and cannot forget a request whose answer nobody wants any more
// (specs\573-sftp-libssh\research.md).
//
// Waiting: every public call has the time-out of the link for itself. It starts again whenever the exchange
// goes on (data come, or the server takes ours, also when only Windows knows it: LookAtTaken). Crumbs end it too: each
// CRUMBS_AFTER time-outs of waiting (of a file: all its waits together) must bring CRUMBS_LEAST bytes a second. What counts there:
// the data of an answer we have asked for, as they come; the data of a write when the server has confirmed them, and TAKEN_MOST when it has only taken them. Messages
// that say nothing do not count; one that is not whole yet only puts the decision off (UnderWay). A sleep of the computer
// does not count as silence. A cancel gives the
// server CANCEL_GRACE ms to answer, whatever it sends (none while connecting); then the link is dead. After one such end nothing
// waits any more: every call on a dead link fails at once, so a silent server costs one time-out, never two.
//
// One link is used by one thread at a time. The stop function is called from inside a wait, on that thread.
// ****************************************************************************

struct ssh_session_struct;
struct ssh_channel_struct;
struct ssh_key_struct;

// What ended a call. The numbers are shown in the log and are the ones earlier versions wrote there.
enum CSshLinkError
{
    sleNone = 0,
    sleNoCommonMethod = -5, // the key exchange: nothing in common with the server (also when the keys are renewed)
    sleMemory = -6,
    sleTimeout = -9,
    sleLost = -13,      // the server or the line ended the connection, or the server sent something impossible
    sleServer = -31,    // the SERVER refused, see GetStatus(); the link lives
    sleTooLong = -38,   // the answer does not fit the caller's buffer; the link lives
    sleNoEnd = -40,     // feature 575: a listing without an end was given up; the link lives
    sleBadUse = -39,    // wrong arguments, nothing was sent; the link lives
    sleCancelled = -44, // the stop function said so and the server did not answer in time
};

enum CSshLoginResult
{
    slrOk,        // logged in
    slrPartial,   // this step was accepted, the server wants another one: GetLoginMethods()
    slrRefused,   // GetLoginMethods() are the ones that are left
    slrQuestions, // the server asks: GetQuestion..., SetAnswer, SendAnswers
    slrSha1Only,  // nothing was sent: an RSA key, and a server that announces no SHA-2 signature
    slrFailed,    // the link is dead
};

enum
{
    SSH_LOGIN_PASSWORD = 1,
    SSH_LOGIN_QUESTIONS = 2, // keyboard-interactive
    SSH_LOGIN_KEY = 4,
};

// the status of an SFTP answer (the names of draft-ietf-secsh-filexfer, the ones the plug-in asks about)
enum
{
    SFTP_FX_OK = 0,
    SFTP_FX_EOF = 1,
    SFTP_FX_NO_SUCH_FILE = 2,
    SFTP_FX_PERMISSION_DENIED = 3,
    SFTP_FX_FAILURE = 4,
    SFTP_FX_OP_UNSUPPORTED = 8,
    SFTP_FX_NO_SUCH_PATH = 10,
    SFTP_FX_WRITE_PROTECT = 12,
    SFTP_FX_NO_SPACE_ON_FILESYSTEM = 14,
    SFTP_FX_QUOTA_EXCEEDED = 15,
    SFTP_FX_NOT_A_DIRECTORY = 19,
};

// CSftpAttrs::flags: which of the values the server sent (or is to set)
enum
{
    SFTP_ATTR_SIZE = 1,
    SFTP_ATTR_UIDGID = 2,
    SFTP_ATTR_PERMISSIONS = 4,
    SFTP_ATTR_ACMODTIME = 8,
};

struct CSftpAttrs
{
    unsigned long flags;
    unsigned __int64 filesize;
    unsigned long uid, gid;
    unsigned long permissions; // with the bits of the type
    unsigned long atime, mtime;
};

enum
{
    SFTP_OPEN_READ = 1,
    SFTP_OPEN_WRITE = 2,
    SFTP_OPEN_APPEND = 4,
    SFTP_OPEN_CREATE = 8,
    SFTP_OPEN_TRUNCATE = 16,
    SFTP_OPEN_NEW = 32,        // with CREATE: fails when anything of that name exists
    SFTP_OPEN_DIRECTORY = 256, // a listing; nothing else with it
};

struct CSftpFile;    // an open file or folder of the server
struct CSftpRequest; // one request on its way (sshlink.cpp)
class CSftpOut;

class CSshLink
{
public:
    // TRUE = the user wants to stop; asked at most every STOP_POLL ms, while the link waits and between two requests of a transfer
    typedef BOOL (*CStopFunction)(void* context);

    struct CParams
    {
        SOCKET Socket; // connected and non-blocking; the link closes it, also when Connect fails
        int TimeoutMs;
        CStopFunction Stop; // may be NULL
        void* StopContext;
        const char* Kex;  // for the tests: other lists than those of sshalgs.h; NULL = these
        const char* Macs; // the same
    };

    CSshLink();
    ~CSshLink() { Close(); }

    // ---- the connection; FALSE = the link is dead, GetError() / GetErrorText() say why
    BOOL Connect(const CParams* params);
    // Says goodbye when the link lives, closes the socket and frees everything, open files too. Never waits.
    void Close();
    BOOL IsDead() const { return Dead; }
    // feature 574: told of every write the server has confirmed, in Write and in CloseFile ('bytes': how many); NULL = nobody
    typedef void (*CWrittenFunction)(void* context, int bytes);
    void TellWritten(CWrittenFunction told, void* context)
    {
        Written = told;
        WrittenContext = context;
    }
    void SetTimeout(int ms) { Params.TimeoutMs = ms; } // from the next call on

    // The server's key: 'base64' (free() it) is its public part as known_hosts has it, 'sha256' its 32 bytes of
    // fingerprint, 'type' its name ("ssh-ed25519", "ecdsa-sha2-nistp256", "ssh-rsa" for every RSA key)
    BOOL GetHostKey(char** base64, unsigned char* sha256, const char** type);
    // "kex=... cipher=.../... mac=.../..." (sent/received)
    void GetAgreed(char* text, int textSize);

    // ---- the login
    CSshLoginResult LoginStart(const char* user); // asks for the methods ("none"); slrOk = the server wants no login
    int GetLoginMethods();                        // SSH_LOGIN_...
    CSshLoginResult LoginPassword(const char* user, const char* password);
    // the last LoginPassword was refused because the server wants the password to be changed; other methods may follow
    BOOL PasswordExpired() const { return Expired; }
    // RSA signs with SHA-2 only. 'guessed' (may be NULL): SHA-1 is perhaps the trouble - the server did not say which
    // signatures it knows and refused both, or what it said names none for RSA
    CSshLoginResult LoginKey(const char* user, ssh_key_struct* key, BOOL* guessed);
    CSshLoginResult LoginQuestions(const char* user); // slrQuestions: answer all of them, then SendAnswers
    CSshLoginResult SendAnswers();
    int GetQuestionCount();
    const char* GetQuestionsName();
    const char* GetQuestionsText();
    const char* GetQuestion(int index, BOOL* echo);
    BOOL SetAnswer(int index, const char* answer);

    // ---- SFTP. A number: 0 (sleNone) or what is said at the function, else CSshLinkError
    int StartSftp();
    int RealPath(const char* path, char* out, int outSize); // the length
    int ReadLink(const char* path, char* out, int outSize); // the length
    int Stat(const char* path, BOOL followLink, CSftpAttrs* attrs);
    int SetStat(const char* path, const CSftpAttrs* attrs);
    int Mkdir(const char* path, unsigned long mode);
    int Rmdir(const char* path);
    int Unlink(const char* path);
    int Rename(const char* from, const char* to); // the plain request: version 3 knows no "replace"
    // rename(2): an existing target is REPLACED. Only when the server announced it: HasPosixRename()
    int PosixRename(const char* from, const char* to);
    BOOL HasPosixRename() const { return PosixRenameKnown; }
    int Symlink(const char* target, const char* linkPath);

    // 'now' (may be NULL) is what Stat would say just before (flags 0: the server did not tell); it is asked together with the
    // open, so it costs no time
    int Open(const char* path, unsigned long flags, unsigned long mode, CSftpFile** file, CSftpAttrs* now = NULL);
    // 1 = an entry, 0 = the end. 'longName' is the line of "ls -l" the server sent, or "". An entry whose name has a slash in
    // it is not given: it would lead out of the folder (feature 575); GetBadNames() says how many there were
    int ReadDir(CSftpFile* dir, char* name, int nameSize, char* longName, int longNameSize, CSftpAttrs* attrs);
    int GetBadNames(const char** first) const // since the last Open of a folder
    {
        *first = BadName;
        return BadNames;
    }
    // Bytes, 0 = the end of the file. Asks ahead, so the line is used although every request waits for its answer.
    int Read(CSftpFile* file, void* buf, int size);
    // 'size', less (also 0) when the user stops, or an error. The data are on their way then; a refusal of the server comes with a later Write or with Close.
    int Write(CSftpFile* file, const void* buf, int size);
    void Seek(CSftpFile* file, unsigned __int64 offset); // before the first Read / Write
    // The file gets this date when it is closed: the request goes out in front of the close and is answered with it, so it
    // costs no time. A refusal is no error of the close; TimeRefused() says so afterwards.
    void SetTime(CSftpFile* file, unsigned long mtime);
    BOOL TimeRefused() const { return TimeNotSet; }
    // Waits for the answers of all writes and of the close: 0 only when the server confirmed every one. 'file' is
    // gone in every case.
    int CloseFile(CSftpFile* file);

    // Sends a message when 'intervalSec' have gone by since the last one, takes what the server has sent
    // meanwhile; never waits. Returns the seconds to the next one; the link may be dead then.
    int Keepalive(int intervalSec);

    // ---- of the last call
    int GetError() const { return Error; }
    const char* GetErrorText() const { return ErrorText; } // ASCII or what the server sent, never NULL
    unsigned long GetStatus() const { return Status; }     // SFTP_FX_... of the server when GetError() is sleServer, else 0

    // ends the link as if 'error' had happened (the test seams of the session; a login that is given up)
    void Kill(int error, const char* text);

    enum
    {
        CANCEL_GRACE = 700, // ms the server has for its answer after a cancel
        CANCEL_MOST = 1300, // ms after the cancel: so long a server that goes on answering may take to answer what is on its way
        CANCEL_ALL = 2000,  // ms after the cancel: the most for everything that is cleaned up, however many requests it takes
        STOP_POLL = 50,     // ms between two questions to the stop function
        LOOK_MOST = 1000,   // ms between two looks at the line; more = the program did not run (feature 577)
        LOOK_SLEEP = 100,   // ... and that counts as so much
        CRUMBS_AFTER = 4,   // feature 575: see "Waiting" above
        CRUMBS_LEAST = 100, // (a line of 4 kB/s is forty times above it)
        LISTING_MOST = 5000000,          // entries of one folder, feature 575: a server can go on for ever
        LISTING_MOST_BYTES = 0x7FFFFFFF, // ... and their names
    };

private:
    ssh_session_struct* Session;
    ssh_channel_struct* Channel;
    BOOL Ready;            // SFTP is running
    SOCKET Socket; // until the library has taken it
    BOOL Waited;   // the library has waited for the socket, so it has it
    CParams Params;
    BOOL Dead;
    BOOL PosixRenameKnown;
    BOOL Expired;
    BOOL TimeNotSet;
    int BadNames;
    char BadName[200]; // the beginning of the first one

    int Error;
    char ErrorText[300];
    unsigned long Status;

    // one call
    ULONGLONG Started;
    ULONGLONG Deadline;
    unsigned __int64 Progress; // of the library, as it was when Deadline was set
    ULONGLONG StopSeen;        // when the stop function said TRUE first, 0 = it does not
    ULONGLONG StopAsked;
    ULONGLONG AnswerAt; // when the last answer of SFTP came
    ULONGLONG LookedAt;          // the last OnWait
    unsigned __int64 LineAt;     // what was on the line when this call began, both ways
    ULONGLONG WaitMs;            // how long this call (a file: all calls with it) has waited
    unsigned __int64 WaitBytes;  // and what it has got: of a file its data, of anything else the bytes of the answers
    CSftpFile* WaitFile;         // the two belong to this file, NULL = to the call
    unsigned __int64 Line[4];    // ssh_counter_struct: bytes in, out, packets in, out
    // feature 576: where the exchange stands in the stream of bytes
    unsigned __int64 Raw[4];     // ssh_counter_struct: [2] = the whole messages that have come
    unsigned __int64 Payload[4]; // the same of the channel: [1] = the bytes of SFTP that were sent
    BOOL TakenKnown;             // Windows tells what the server has taken
    unsigned __int64 TakenBase;  // ... and had told so much when the library got the socket
    unsigned __int64 TakenAt;    // of Line[1]: so much the server has taken, seen last
    unsigned __int64 TakenData;  // ... and of Payload[1]
    unsigned __int64 DataSent;   // Payload[1] as it was seen last
    unsigned __int64 DataEnd;    // of Line[1]: where the last data of the channel end
    DWORD TakenCounted;          // what was taken and has counted since the last answer to a write
    ULONGLONG TakenAskedAt;
    BOOL Held;                   // the library still held some of them at the last look
    __int64 NotData;             // of Line[1]: what is no data of the channel
    unsigned __int64 MessagesIn; // Raw[2] as it was seen last
    unsigned __int64 MessageAt;  // Line[0] then
    int Here;                    // bytes that lie in the channel unread
    DWORD AnswerLength;          // of the answer that is being read, 0 = its length was not read yet
    DWORD AnswerMay;             // so many bytes of it may still count
    int StopReason; // sleTimeout or sleCancelled once the library was told to end the wait

    // SFTP
    unsigned long NextId;
    CSftpRequest* Waiting; // the requests without an answer
    int ForgottenCount;    // those of them nobody waits for
    CSftpFile* Files;      // the open ones
    int Ahead;             // how many data requests may be on their way
    ULONGLONG BestAnswer;  // ms, the fastest answer to a data request
    ULONGLONG KeepaliveAt;
    CWrittenFunction Written; // feature 574
    void* WrittenContext;

    void* Callbacks; // ssh_channel_callbacks_struct

    static int OnWait(ssh_session_struct* session, void* context);
    BOOL Stopping(); // does the user want to stop?
    BOOL Begin(CSftpFile* file = NULL);
    static int OnChannelData(ssh_session_struct* session, ssh_channel_struct* channel, void* data, unsigned int size, int isStderr, void* context);
    void ClearStream();
    void LookAtTaken(ULONGLONG now);
    unsigned __int64 UnderWay();
    BOOL Crumbs(ULONGLONG now); // has the exchange brought so little that it does not count?
    void Brought(unsigned __int64 size);
    BOOL Fail(int error, const char* text);
    BOOL LibraryFailed(); // kills the link with the library's reason; always FALSE
    BOOL LibraryDead();
    CSshLoginResult LoginAnswer(int rc);

    BOOL Send(CSftpOut* out, int kind, CSftpRequest** request, int dataSize = 0);
    BOOL ReadAll(void* buf, int size);
    BOOL ReadLength();
    BOOL AnswerIsHere();
    BOOL Receive(); // one answer
    BOOL Wait(CSftpRequest* request);
    int Ask(CSftpOut* out, CSftpRequest** answer);
    int AskStatus(CSftpOut* out);
    int AskPath(int type, const char* path, char* out, int outSize);
    int StatusOf(CSftpRequest* request, BOOL okIsWrong);
    void Forget(CSftpRequest* request);
    void NoteSpeed(CSftpRequest* request);
    BOOL AskAhead(CSftpFile* file);
    BOOL AskData(CSftpFile* file, unsigned __int64 offset, int size, CSftpRequest** request);
    int TakeWrites(CSftpFile* file);
    void FreeFile(CSftpFile* file);

    CSshLink(const CSshLink&);
    CSshLink& operator=(const CSshLink&);
};

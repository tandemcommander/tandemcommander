// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

#include "precomp.h"
#include "sftp.h"
#include "sftputils.h"
#include "session.h"
#include "hostkeys.h"
#include "listing.h"
#include "dialogs.h"
#include "operats.h"
#include "transfer.h"
#include "keyload.h"
#include "logs.h"
#include "fs.h"

#include "../../common/salfspathfits.h" // feature 528: the length of a whole path

CPluginInterfaceForFS InterfaceForFS;

// connection parameters staged by ConnectSFTPServer for the FS that the
// subsequent ChangePanelPathToPluginFS is about to open
static CSFTPConnectParams g_PendingParams;
static BOOL g_HasPending = FALSE;

// feature 131: the one refusal of this file - a remote path that does not fit its buffer is
// not acted upon in a shortened form (the shortened path names another file or directory)
static void ShowTooLongPath(HWND parent)
{
    SalamanderGeneral->SalMessageBox(parent, LoadStrU8(IDS_TOOLONGPATH), LoadStrU8(IDS_SFTPERRORTITLE),
                                     MB_OK | MB_ICONEXCLAMATION);
}

// feature 528: a path buffer could not be allocated
static void ShowLowMemory(HWND parent)
{
    SalamanderGeneral->SalMessageBox(parent, LOW_MEMORY, LoadStrU8(IDS_SFTPERRORTITLE), MB_OK | MB_ICONEXCLAMATION);
}

// feature 528: a name for the focus - whole, or "" when it does not fit
static void SetFocusName(char* buf, int bufSize, const char* name)
{
    if (bufSize > 0)
        lstrcpynA(buf, strlen(name) < (size_t)bufSize ? name : "", bufSize);
}

// ---------------------------------------------------------------------------
// secret decryption helper
// ---------------------------------------------------------------------------

static void DecryptInto(const BYTE* blob, int blobSize, char* out, int outSize)
{
    out[0] = 0;
    if (blob == NULL || blobSize == 0)
        return;
    CSalamanderPasswordManagerAbstract* pm = SalamanderGeneral->GetSalamanderPasswordManager();
    if (pm == NULL)
        return;
    if (pm->IsPasswordEncrypted(blob, blobSize) && !pm->IsMasterPasswordSet())
    {
        if (!pm->AskForMasterPassword(SalamanderGeneral->GetMainWindowHWND()))
            return;
    }
    char* plain = NULL;
    if (pm->DecryptPassword(blob, blobSize, &plain) && plain != NULL)
    {
        // CF-15: never use a silently truncated secret - a wrong password/
        // passphrase would be sent with no diagnostic. Fail closed (out stays
        // empty) so the caller prompts instead.
        if ((int)strlen(plain) < outSize)
            lstrcpynA(out, plain, outSize);
        else
            out[0] = 0;
        // wipe and free the plugin-manager buffer
        SecureZeroMemory(plain, strlen(plain));
        SalamanderGeneral->Free(plain);
    }
}

// fills connect params (incl. decrypted secrets) from a saved/quick server
static void FillParamsFromServer(const CSFTPServer* srv, CSFTPConnectParams* params)
{
    memset(params, 0, sizeof(*params));
    lstrcpynA(params->Host, srv->Address != NULL ? srv->Address : "", sizeof(params->Host));
    params->Port = srv->Port > 0 ? srv->Port : SFTP_DEFAULT_PORT;
    lstrcpynA(params->User, srv->UserName != NULL ? srv->UserName : "", sizeof(params->User));
    params->AuthMethod = srv->AuthMethod;
    if (srv->KeyFile != NULL)
        lstrcpynA(params->KeyFile, srv->KeyFile, sizeof(params->KeyFile));
    params->UseCompression = srv->UseCompression;
    params->ConnectTimeoutSec = Config.ConnectTimeout;
    params->OperationTimeoutSec = Config.OperationTimeout;
    params->KeepAliveSec = srv->KeepAliveSendEvery > 0 ? srv->KeepAliveSendEvery : Config.KeepAliveSendEvery;

    if (srv->AuthMethod == saPassword && srv->SavePassword)
        DecryptInto(srv->EncryptedPassword, srv->EncryptedPasswordSize, params->Password, sizeof(params->Password));
    if (srv->AuthMethod == saPrivateKey && srv->SavePassphrase)
        DecryptInto(srv->EncryptedPassphrase, srv->EncryptedPassphraseSize, params->Passphrase, sizeof(params->Passphrase));
}

// ---------------------------------------------------------------------------
// ConnectSFTPServer
// ---------------------------------------------------------------------------

void ConnectSFTPServer(HWND parent, int panel)
{
    CSFTPServer srv;
    if (!ShowConnectDialog(parent, FALSE, &srv))
    {
        // CF-14: the dialog may have staged plaintext secrets in these globals
        // before the user cancelled; never leave a decrypted secret in memory.
        SecureZeroMemory(ConnectPlainPassword, sizeof(ConnectPlainPassword));
        SecureZeroMemory(ConnectPlainPassphrase, sizeof(ConnectPlainPassphrase));
        g_PendingParams.WipeSecrets();
        return;
    }

    FillParamsFromServer(&srv, &g_PendingParams);

    // prefer the plaintext secret the dialog just captured (avoids re-prompting
    // when the user typed a password but did not store it)
    if (ConnectPlainPassword[0] != 0)
    {
        lstrcpynA(g_PendingParams.Password, ConnectPlainPassword, sizeof(g_PendingParams.Password));
        SecureZeroMemory(ConnectPlainPassword, sizeof(ConnectPlainPassword));
    }
    if (ConnectPlainPassphrase[0] != 0)
    {
        lstrcpynA(g_PendingParams.Passphrase, ConnectPlainPassphrase, sizeof(g_PendingParams.Passphrase));
        SecureZeroMemory(ConnectPlainPassphrase, sizeof(ConnectPlainPassphrase));
    }

    // prompt for the password now if still missing (password auth only)
    if (g_PendingParams.AuthMethod == saPassword && g_PendingParams.Password[0] == 0)
    {
        char prompt[512];
        _snprintf_s(prompt, _TRUNCATE, LoadStrU8(IDS_ENTERPASSWORD), g_PendingParams.User); // feature 130: UTF-8 like the user name
        SplU8TrimTornTail(prompt);
        if (!ShowPasswordPrompt(parent, prompt, g_PendingParams.Password, sizeof(g_PendingParams.Password)))
        {
            g_PendingParams.WipeSecrets(); // CF-14: do not leave the decrypted secret behind
            return;
        }
    }
    // CF-20: for key auth, prompt for the passphrase up front only when the key
    // is actually encrypted and none was saved, so an encrypted key no longer
    // fails with a cryptic "key could not be unlocked" (and unencrypted keys are
    // not prompted). A cancelled prompt just proceeds with no passphrase.
    else if (g_PendingParams.AuthMethod == saPrivateKey && g_PendingParams.Passphrase[0] == 0 &&
             g_PendingParams.KeyFile[0] != 0 && KeyFileLooksEncrypted(g_PendingParams.KeyFile))
    {
        char prompt[512];
        _snprintf_s(prompt, _TRUNCATE, LoadStrU8(IDS_ENTERPASSPHRASE), g_PendingParams.KeyFile);
        SplU8TrimTornTail(prompt);
        ShowPasswordPrompt(parent, prompt, g_PendingParams.Passphrase, sizeof(g_PendingParams.Passphrase));
    }
    g_HasPending = TRUE;

    CSalMaxPathBuffer userPart; // feature 528
    const char* initPath = (srv.InitialPath != NULL && srv.InitialPath[0]) ? srv.InitialPath : "";
    if (userPart.Get() == NULL)
    {
        ShowLowMemory(parent);
        g_HasPending = FALSE;
        g_PendingParams.WipeSecrets();
        return;
    }
    if (_snprintf_s(userPart.Get(), userPart.Size(), _TRUNCATE, "%s@%s:%d%s%s",
                    g_PendingParams.User, g_PendingParams.Host, g_PendingParams.Port,
                    (initPath[0] && initPath[0] != '/') ? "/" : "", initPath) < 0)
    {
        ShowTooLongPath(parent);
        g_HasPending = FALSE;
        g_PendingParams.WipeSecrets();
        return;
    }

    SalamanderGeneral->ChangePanelPathToPluginFS(panel, AssignedFSName, userPart);
    g_HasPending = FALSE;
    g_PendingParams.WipeSecrets();
}

// ---------------------------------------------------------------------------
// CPluginInterfaceForFS
// ---------------------------------------------------------------------------

CPluginFSInterfaceAbstract* WINAPI CPluginInterfaceForFS::OpenFS(const char* fsName, int fsNameIndex)
{
    ActiveFSCount++;
    return new CPluginFSInterface;
}

void WINAPI CPluginInterfaceForFS::CloseFS(CPluginFSInterfaceAbstract* fs)
{
    if (fs != NULL)
    {
        ActiveFSCount--;
        delete (CPluginFSInterface*)fs;
    }
}

void WINAPI CPluginInterfaceForFS::ExecuteChangeDriveMenuItem(int panel)
{
    ConnectSFTPServer(SalamanderGeneral->GetMsgBoxParent(), panel);
}

BOOL WINAPI CPluginInterfaceForFS::ChangeDriveMenuItemContextMenu(HWND parent, int panel, int x, int y,
                                                                  CPluginFSInterfaceAbstract* pluginFS,
                                                                  const char* pluginFSName, int pluginFSNameIndex,
                                                                  BOOL isDetachedFS, BOOL& refreshMenu,
                                                                  BOOL& closeMenu, int& postCmd, void*& postCmdParam)
{
    closeMenu = FALSE;
    return FALSE;
}

void WINAPI CPluginInterfaceForFS::ExecuteChangeDrivePostCommand(int panel, int postCmd, void* postCmdParam)
{
}

void WINAPI CPluginInterfaceForFS::ExecuteOnFS(int panel, CPluginFSInterfaceAbstract* pluginFS,
                                               const char* pluginFSName, int pluginFSNameIndex,
                                               CFileData& file, int isDir)
{
    CPluginFSInterface* fs = (CPluginFSInterface*)pluginFS;
    if (isDir) // directory or up-dir: change path
    {
        if (isDir == 2) // up-dir: cut the last path component
        {
            CSalMaxPathBuffer curBuf; // feature 528
            char* cur = curBuf.Get();
            if (cur == NULL)
            {
                ShowLowMemory(SalamanderGeneral->GetMsgBoxParent());
                return;
            }
            if (!fs->GetCurrentPathFull(cur, curBuf.Size())) // CF-7: no MAX_PATH truncation
            {
                ShowTooLongPath(SalamanderGeneral->GetMsgBoxParent()); // feature 131: nor any other
                return;
            }
            // strip a trailing slash (only the root user-part "user@host:port/" has one)
            int curLen = (int)strlen(cur);
            if (curLen > 0 && cur[curLen - 1] == '/')
                cur[curLen - 1] = 0;
            char* firstSlash = strchr(cur, '/'); // root slash (the host part has none)
            char* lastSlash = strrchr(cur, '/');
            if (lastSlash != NULL)
            {
                // Remember the sub-directory we are leaving and pass it as the
                // focus name, so the cursor lands on it in the parent instead of
                // the first item - consistent with disk paths and the FTP plugin.
                // Both Enter on ".." and Backspace route here (Execute(0) on "..").
                CSFTPPath focusName; // feature 528: whole (empty = no focus)
                focusName.Copy(lastSlash + 1);
                if (lastSlash == firstSlash)
                    *(lastSlash + 1) = 0; // parent is root: keep "user@host:port/"
                else
                    *lastSlash = 0; // parent sub-dir: NO trailing slash. With one,
                                    // ChangePath's RealPath normalizes it away, so
                                    // Salamander sees a "changed path" and drops the
                                    // focus name (that is why it only worked at root).
                SalamanderGeneral->ChangePanelPathToPluginFS(panel, pluginFSName, cur, NULL, -1,
                                                             focusName.Get()[0] != 0 ? focusName.Get() : NULL);
            }
            else
            {
                SalamanderGeneral->ChangePanelPathToPluginFS(panel, pluginFSName, cur);
            }
        }
        else
        {
            CSalMaxPathBuffer userPart; // feature 528
            CSalMaxPathBuffer full;
            const char* realName = SFTPRealName(&file); // feature 575: NULL = not known, never the shown name instead
            if (userPart.Get() == NULL || full.Get() == NULL || realName == NULL)
            {
                ShowLowMemory(SalamanderGeneral->GetMsgBoxParent());
                return;
            }
            // CF-26: build the path from the real remote name, not the panel's
            // sanitized display name (which '?'-substitutes invalid UTF-8).
            // feature 131: a path that does not fit is refused - cut, it opened another directory
            if (!fs->GetCurrentPathFull(userPart, userPart.Size()) || // CF-7
                _snprintf_s(full.Get(), full.Size(), _TRUNCATE, "%s/%s", userPart.Get(), realName) < 0)
            {
                ShowTooLongPath(SalamanderGeneral->GetMsgBoxParent());
                return;
            }
            SalamanderGeneral->ChangePanelPathToPluginFS(panel, pluginFSName, full);
        }
    }
    else // file: Enter on a file is a no-op in v1 (F3 views via ViewFile)
    {
        SalamanderGeneral->SetUserWorkedOnPanelPath(panel);
    }
}

BOOL WINAPI CPluginInterfaceForFS::DisconnectFS(HWND parent, BOOL isInPanel, int panel,
                                                CPluginFSInterfaceAbstract* pluginFS,
                                                const char* pluginFSName, int pluginFSNameIndex)
{
    if (isInPanel)
    {
        SalamanderGeneral->DisconnectFSFromPanel(parent, panel);
        return TRUE;
    }
    SalamanderGeneral->CloseDetachedFS(parent, pluginFS);
    return TRUE;
}

void WINAPI CPluginInterfaceForFS::ConvertPathToInternal(const char* fsName, int fsNameIndex, char* fsUserPart)
{
}

void WINAPI CPluginInterfaceForFS::ConvertPathToExternal(const char* fsName, int fsNameIndex, char* fsUserPart)
{
}

// ---------------------------------------------------------------------------
// CPluginFSInterface
// ---------------------------------------------------------------------------

CPluginFSInterface::CPluginFSInterface()
{
    Host[0] = 0;
    Port = SFTP_DEFAULT_PORT;
    User[0] = 0;
    lstrcpynA(Path, "/", sizeof(Path));
    LastFailedListPath[0] = 0;
    HasParams = FALSE;
    FatalError = FALSE;
    WasConnected = FALSE;
    PathShown = FALSE;
    GaveUpAt = 0;
    LogUID = -1;
}

CPluginFSInterface::~CPluginFSInterface()
{
    Session.Disconnect();
    Params.WipeSecrets();
}

void CPluginFSInterface::SetConnectParams(const CSFTPConnectParams* params)
{
    Params = *params;
    HasParams = TRUE;
}

// feature 528: "user@host:port" ('buf' of SFTP_SERVERPART_BUF bytes; user and host have 255 at most)
#define SFTP_SERVERPART_BUF 600
static void MakeServerPart(const char* user, const char* host, int port, char* buf)
{
    // bracket IPv6 literal hosts so the "host:port" split round-trips
    BOOL ipv6 = strchr(host, ':') != NULL;
    _snprintf_s(buf, SFTP_SERVERPART_BUF, _TRUNCATE, "%s@%s%s%s:%d", user,
                ipv6 ? "[" : "", host, ipv6 ? "]" : "", port);
}

BOOL CPluginFSInterface::UserPartFits(const char* user, const char* host, int port, const char* path, int bufSize)
{
    char server[SFTP_SERVERPART_BUF];
    MakeServerPart(user, host, port, server);
    if (path == NULL || path[0] == 0)
        path = "/";
    size_t pathLen = strlen(path);
    return pathLen <= SFTP_REMOTE_PATH_MAX && strlen(server) + pathLen < (size_t)bufSize &&
           (int)strlen(AssignedFSName) + 1 + SalUtf16UnitsU8(server) + SalUtf16UnitsU8(path) <= SAL_FSPATH_MAX_UNITS;
}

BOOL CPluginFSInterface::MakeUserPart(const char* path, char* buf, int bufSize)
{
    if (!UserPartFits(User, Host, Port, path, bufSize))
    {
        // feature 131: it does not fit - no cut path leaves this function
        if (bufSize > 0)
            buf[0] = 0;
        return FALSE;
    }
    char server[SFTP_SERVERPART_BUF];
    MakeServerPart(User, Host, Port, server);
    _snprintf_s(buf, bufSize, _TRUNCATE, "%s%s", server, (path != NULL && path[0]) ? path : "/");
    return TRUE;
}

BOOL CPluginFSInterface::ParseUserPart(const char* userPart, char* host, int* port, char* user, const char** path)
{
    // format: [user@]host[:port][/path]
    const char* p = userPart;
    // feature 133: the form with two slashes ("sftp://user@host/path", what people type and
    // paste) used to end with "A host name is missing in the path specified."
    if (p[0] == '/' && p[1] == '/')
        p += 2;
    const char* at = strchr(p, '@');
    const char* slash = strchr(p, '/');
    user[0] = 0;
    if (at != NULL && (slash == NULL || at < slash))
    {
        int n = (int)(at - p);
        if (n > 255) // feature 528: (cut, it was the name of another account)
            return FALSE;
        memcpy(user, p, n);
        user[n] = 0;
        p = at + 1;
    }
    *port = SFTP_DEFAULT_PORT;
    if (*p == '[')
    {
        // IPv6 literal: [::1] or [::1]:port ; store the address without brackets
        const char* close = strchr(p, ']');
        if (close == NULL)
            return FALSE;
        int hn = (int)(close - (p + 1));
        if (hn <= 0 || hn > 255)
            return FALSE;
        memcpy(host, p + 1, hn);
        host[hn] = 0;
        p = close + 1;
        slash = strchr(p, '/');
        if (*p == ':')
        {
            *port = atoi(p + 1);
            if (*port <= 0 || *port > 65535)
                return FALSE;
        }
    }
    else
    {
        // host[:port] - a bare colon is a port only when it precedes the path
        slash = strchr(p, '/');
        const char* hostEnd = slash != NULL ? slash : p + strlen(p);
        const char* colon = NULL;
        for (const char* q = p; q < hostEnd; q++)
            if (*q == ':')
                colon = q;
        const char* he = colon != NULL ? colon : hostEnd;
        int hn = (int)(he - p);
        if (hn <= 0 || hn > 255)
            return FALSE;
        memcpy(host, p, hn);
        host[hn] = 0;
        if (colon != NULL && colon + 1 < hostEnd)
        {
            *port = atoi(colon + 1);
            if (*port <= 0 || *port > 65535)
                return FALSE;
        }
    }
    *path = slash != NULL ? slash : "/"; // feature 528: whole, not copied
    return TRUE;
}

BOOL CPluginFSInterface::EnsureConnected(HWND parent, BOOL hurry)
{
    if (Session.UsedByOther()) // feature 574: a message handled during a transfer started another operation
        return FALSE;
    if (Session.IsConnected())
        return TRUE;
    if (!HasParams)
        return FALSE;
    if (JustGaveUp())
        return GaveUp();

    // feature 051 (U7): a session that was established and then lost its
    // transport comes back here with Connected == FALSE. Tear the dead session
    // down first so the reconnect starts from a clean state (data model I3);
    // this is the path that makes the previously dead Reconnect() reachable.
    if (WasConnected)
    {
        Session.Disconnect();
        if (LogUID >= 0)
            Logs.AppendFmt(LogUID, LoadStrU8(IDS_RECONNECTING), Host); // feature 130: the log is one UTF-8 text
        WasConnected = FALSE;
    }

    Params.ConnectTimeoutSec = Config.ConnectTimeout;
    Params.OperationTimeoutSec = Config.OperationTimeout;
    Params.Hurry = hurry;
    if (Params.KeepAliveSec == 0)
        Params.KeepAliveSec = Config.KeepAliveSendEvery;

    if (LogUID < 0)
    {
        char label[320];
        _snprintf_s(label, _TRUNCATE, "%s@%s:%d", User, Host, Port);
        LogUID = Logs.CreateLog(label);
        Session.SetLogUID(LogUID);
    }

    CSFTPConnectResult result = crOk;
    if (!Session.Connect(parent, &Params, &HostKeys, &result))
    {
        if (result != crHostKeyRejected && result != crCancelled)
            SalamanderGeneral->SalMessageBox(parent, Session.GetLastErrorText(),
                                             LoadStrU8(IDS_SFTPERRORTITLE), MB_OK | MB_ICONEXCLAMATION);
        FatalError = TRUE;
        return GaveUp();
    }
    GaveUpAt = 0;
    FatalError = FALSE;
    WasConnected = TRUE; // feature 051: a later loss of transport means reconnect

    // arm the keepalive timer (FSE_TIMER re-arms it); one tick per keepalive
    // interval keeps idle sessions alive behind NAT/firewalls (FR-022)
    int ka = Config.KeepAliveSendEvery > 0 ? Config.KeepAliveSendEvery : 60;
    SalamanderGeneral->AddPluginFSTimer(ka * 1000, this, 0);
    return TRUE;
}

BOOL WINAPI CPluginFSInterface::GetCurrentPath(char* userPart)
{
    return GetCurrentPathEx(userPart, MAX_PATH);
}

BOOL WINAPI CPluginFSInterface::GetCurrentPathEx(char* userPart, int userPartSize)
{
    // feature 131: no success with a cut path (ChangePathInt keeps the current path within
    // the size it was called for, so this fails only if that rule is ever broken)
    return MakeUserPart(Path, userPart, userPartSize);
}

// CF-7: for the plugin's own navigation (it needs the whole path; GetCurrentPath has
// MAX_PATH bytes only)
BOOL CPluginFSInterface::GetCurrentPathFull(char* buf, int bufSize)
{
    return MakeUserPart(Path, buf, bufSize);
}

BOOL WINAPI CPluginFSInterface::GetFullName(CFileData& file, int isDir, char* buf, int bufSize)
{
    const char* realName = SFTPRealName(&file); // feature 575: NULL = not known
    if (isDir == 2 || realName == NULL && strcmp(file.Name, "..") == 0) // up-dir: current path minus last component
    {
        CSFTPPath parent; // feature 528
        BOOL ok = parent.Copy(Path);
        if (ok)
        {
            char* slash = strrchr(parent.Edit(), '/');
            if (slash != NULL && slash != parent.Edit())
                *slash = 0;
            else
                strcpy(parent.Edit(), "/");
            ok = MakeUserPart(parent.Get(), buf, bufSize);
        }
        else if (bufSize > 0)
            buf[0] = 0;
        return ok;
    }
    CSFTPPath full;
    // CF-26: use the real remote name, not the sanitized panel display name.
    // feature 131: no success with a cut name (the core uses it as a path)
    if (realName == NULL || !full.JoinRemote(Path, realName))
    {
        if (bufSize > 0)
            buf[0] = 0;
        return FALSE;
    }
    return MakeUserPart(full.Get(), buf, bufSize);
}

BOOL WINAPI CPluginFSInterface::GetFullFSPath(HWND parent, const char* fsName, char* path, int pathSize, BOOL& success)
{
    // treat 'path' as a relative or absolute POSIX path on the current server
    // feature 131: a result that does not fit is an error shown here ('success' FALSE), not
    // a cut path the core would then change to; 'path' is written only when all of it fits
    CSFTPPath abs; // feature 528
    CSalMaxPathBuffer userPart;
    if (userPart.Get() == NULL)
    {
        ShowLowMemory(parent);
        success = FALSE;
        return TRUE;
    }
    BOOL fits = path[0] == '/' ? abs.Copy(path) : abs.JoinRemote(Path, path);
    if (fits)
        fits = MakeUserPart(abs.Get(), userPart, userPart.Size());
    if (fits)
        fits = strlen(fsName) + 1 + strlen(userPart) < (size_t)pathSize;
    if (!fits)
    {
        ShowTooLongPath(parent);
        success = FALSE;
        return TRUE;
    }
    _snprintf_s(path, pathSize, _TRUNCATE, "%s:%s", fsName, userPart.Get());
    success = TRUE;
    return TRUE;
}

BOOL WINAPI CPluginFSInterface::GetRootPath(char* userPart)
{
    // feature 131: through MakeUserPart - not cut, and an IPv6 host gets its brackets like
    // every other path of this FS (without them ParseUserPart cannot read the path back)
    return GetRootPathEx(userPart, MAX_PATH);
}

BOOL WINAPI CPluginFSInterface::GetRootPathEx(char* userPart, int userPartSize)
{
    return MakeUserPart("/", userPart, userPartSize);
}

BOOL WINAPI CPluginFSInterface::IsCurrentPath(int currentFSNameIndex, int fsNameIndex, const char* userPart)
{
    char host[256], user[256];
    const char* path;
    int port;
    if (!ParseUserPart(userPart, host, &port, user, &path))
        return FALSE;
    return _stricmp(host, Host) == 0 && port == Port && strcmp(user, User) == 0 &&
           strcmp(path, Path) == 0;
}

BOOL WINAPI CPluginFSInterface::IsOurPath(int currentFSNameIndex, int fsNameIndex, const char* userPart)
{
    char host[256], user[256];
    const char* path;
    int port;
    if (!ParseUserPart(userPart, host, &port, user, &path))
        return FALSE;
    // same server identity => our path
    if (Host[0] == 0)
        return TRUE; // fresh FS, adopt any path
    return _stricmp(host, Host) == 0 && port == Port && strcmp(user, User) == 0;
}

// feature 573: a request that is no part of an operation with a wait window of its own gets one while it
// runs: a server that does not answer can be given up at once, not after the whole time-out. The window
// shows itself after a second.
class CRequestWait
{
public:
    CRequestWait()
    {
        SalamanderGeneral->CreateSafeWaitWindow(LoadStrU8(IDS_PLUGINNAME), LoadStrU8(IDS_PLUGINNAME), 1000, TRUE,
                                                SalamanderGeneral->GetMainWindowHWND());
    }
    ~CRequestWait() { SalamanderGeneral->DestroySafeWaitWindow(); }
};

// feature 140: the session was lost by a request of ChangePath. Connects again - once per
// call ('*reconnected'); TRUE = the caller repeats its requests. FALSE = the change of path
// fails: the reconnect failed or was stopped (EnsureConnected has shown why), or this is the
// second loss in one call (shown here).
// Feature 573: nor does it connect again when the user has waited out the time-out and the
// panel can stay where it is - one time-out is enough, and nothing is lost by it. A refresh
// cannot stay (the core would leave the file system): it connects again, but a server that
// still says nothing gets 1.5 seconds, not the whole time once more.
BOOL CPluginFSInterface::ReconnectLostInChangePath(BOOL* reconnected, int mode)
{
    HWND parent = SalamanderGeneral->GetMsgBoxParent();
    if (Session.StoppedByUser())
        return GaveUp(); // (nothing to say: the user ended it)
    if (*reconnected || Session.TimedOut() && PathShown && mode != 1)
    {
        SalamanderGeneral->SalMessageBox(parent, Session.GetLastErrorText(), LoadStrU8(IDS_SFTPERRORTITLE),
                                         MB_OK | MB_ICONEXCLAMATION);
        return GaveUp();
    }
    *reconnected = TRUE;
    return EnsureConnected(parent, Session.TimedOut());
}

BOOL CPluginFSInterface::StayInPath(int mode, BOOL* pathWasCut, char* cutFileName)
{
    if (!PathShown || mode == 1) // (a refresh: the core has asked for a new listing)
        return FALSE;
    if (pathWasCut != NULL)
        *pathWasCut = TRUE;
    if (cutFileName != NULL)
        cutFileName[0] = 0;
    return TRUE;
}

LONG CPluginFSInterface::ViewGeneration = 0;

void CPluginFSInterface::ForgetViews()
{
    ViewGeneration++;
    char root[MAX_PATH + 600]; // "fs:user@host:port" + the line end of ViewFile's key
    _snprintf_s(root, _TRUNCATE, "%s:%s@%s:%d\n", AssignedFSName, User, Host, Port);
    SalamanderGeneral->RemoveFilesFromCache(root);
}

void CPluginFSInterface::RefreshAfterOperation()
{
    ForgetViews(); // feature 575: also after an operation that did not end whole
    if (!Session.StoppedByUser() && !Session.TimedOut())
        SalamanderGeneral->PostRefreshPanelFS(this, FALSE);
}

BOOL WINAPI CPluginFSInterface::ChangePath(int currentFSNameIndex, char* fsName, int fsNameIndex,
                                           const char* userPart, char* cutFileName, BOOL* pathWasCut,
                                           BOOL forceRefresh, int mode)
{
    return ChangePathInt(userPart, cutFileName, MAX_PATH, pathWasCut, mode, MAX_PATH);
}

BOOL WINAPI CPluginFSInterface::ChangePathEx(int currentFSNameIndex, char* fsName, int fsNameIndex,
                                             const char* userPart, char* cutFileName, int cutFileNameSize,
                                             BOOL* pathWasCut, BOOL forceRefresh, int mode)
{
    return ChangePathInt(userPart, cutFileName, cutFileNameSize, pathWasCut, mode, InterfaceForFS.GetPathBufferSize());
}

BOOL CPluginFSInterface::ChangePathInt(const char* userPart, char* cutFileName, int cutFileNameSize, BOOL* pathWasCut,
                                       int mode, int pathBufSize)
{
    if (pathWasCut != NULL)
        *pathWasCut = FALSE;
    if (cutFileName != NULL)
        cutFileName[0] = 0;

    char host[256], user[256];
    const char* reqPath;
    int port;
    if (!ParseUserPart(userPart, host, &port, user, &reqPath))
    {
        SalamanderGeneral->SalMessageBox(SalamanderGeneral->GetMsgBoxParent(), LoadStrU8(IDS_HOSTNAMEMISSING),
                                         LoadStrU8(IDS_SFTPERRORTITLE), MB_OK | MB_ICONEXCLAMATION);
        return FALSE;
    }

    // feature 528: a path that could not be the current path (GetCurrentPath(Ex)) is never
    // entered: refused when the user asked for it (mode 3), else shortened like one that
    // cannot be opened. Before anything is asked or connected; from here on 'path' fits.
    CSFTPPath path;
    if (!path.Copy(reqPath))
    {
        ShowLowMemory(SalamanderGeneral->GetMsgBoxParent());
        return FALSE;
    }
    BOOL shortened = FALSE;
    while (!UserPartFits(user, host, port, path.Get(), pathBufSize))
    {
        char* p = path.Edit();
        if (strlen(p) > SFTP_REMOTE_PATH_MAX)
            p[SFTP_REMOTE_PATH_MAX + 1] = 0; // (the component cut here goes whole with the slash below)
        char* slash = strrchr(p, '/');
        if (mode == 3 || slash == NULL || (slash == p && slash[1] == 0))
        {
            ShowTooLongPath(SalamanderGeneral->GetMsgBoxParent());
            return FALSE;
        }
        slash[slash == p ? 1 : 0] = 0;
        shortened = TRUE;
    }

    // first open: adopt identity + pending params
    if (Host[0] == 0)
    {
        lstrcpynA(Host, host, sizeof(Host));
        Port = port;
        lstrcpynA(User, user, sizeof(User));
        if (g_HasPending && _stricmp(g_PendingParams.Host, host) == 0 &&
            g_PendingParams.Port == port && strcmp(g_PendingParams.User, user) == 0)
        {
            SetConnectParams(&g_PendingParams);
        }
        else
        {
            // Reconnect from history / command line / Alt+F12 without staged
            // params. feature 051 (U14): reuse the matching bookmark's
            // authentication method first - defaulting to a password prompt made
            // key-only servers (PasswordAuthentication no) impossible to reach
            // this way, and asked for a password nobody had.
            const CSFTPServer* known = NULL;
            for (int i = 0; i < Config.Bookmarks.Count; i++)
            {
                const CSFTPServer* b = Config.Bookmarks[i];
                if (b->Address != NULL && _stricmp(b->Address, host) == 0 &&
                    (b->Port > 0 ? b->Port : SFTP_DEFAULT_PORT) == port &&
                    b->UserName != NULL && strcmp(b->UserName, user) == 0)
                {
                    known = b;
                    break;
                }
            }
            if (known != NULL)
            {
                FillParamsFromServer(known, &Params);
                HasParams = TRUE;
            }
            else
            {
                memset(&Params, 0, sizeof(Params));
                lstrcpynA(Params.Host, host, sizeof(Params.Host));
                Params.Port = port;
                lstrcpynA(Params.User, user, sizeof(Params.User));
                Params.AuthMethod = saPassword;
                HasParams = TRUE;
            }
            // a password is prompted here only when that is the chosen method and
            // none was stored; key auth prompts for a passphrase on demand instead
            if (mode != 1 && Params.AuthMethod == saPassword && Params.Password[0] == 0)
            {
                char prompt[512];
                _snprintf_s(prompt, _TRUNCATE, LoadStrU8(IDS_ENTERPASSWORD), user);
                SplU8TrimTornTail(prompt);
                if (!ShowPasswordPrompt(SalamanderGeneral->GetMsgBoxParent(), prompt,
                                        Params.Password, sizeof(Params.Password)))
                    return FALSE;
            }
        }
    }

    if (!EnsureConnected(SalamanderGeneral->GetMsgBoxParent()))
        return StayInPath(mode, pathWasCut, cutFileName);

    // resolve and verify the requested path exists (and is a directory)
    // feature 140: a request that times out (or breaks the transport) ends the session; what
    // follows is not sent, and a stat that is not answered is not "no such directory" - the
    // loop below used to cut the path down to the root on it. The session is then connected
    // again (EnsureConnected, what the next operation would do anyway) and the path is
    // resolved once more, ONCE: returning FALSE would make the core leave the file system on
    // a refresh. Only when the reconnect fails (it says why itself) or the new connection is
    // lost too (said here) does the change of path fail.
    CSFTPPath absBuf; // feature 528
    char* abs;
    BOOL reconnected = FALSE;
RESOLVE_PATH:
    if (pathWasCut != NULL)
        *pathWasCut = shortened;
    if (cutFileName != NULL)
        cutFileName[0] = 0;
    // (a resolved form longer than the buffer is not taken, see below)
    int absSize = (int)strlen(path.Get()) + 3072;
    abs = absBuf.Reserve(absSize);
    if (abs == NULL)
    {
        ShowLowMemory(SalamanderGeneral->GetMsgBoxParent());
        return FALSE;
    }
    BOOL resolved;
    {
        CRequestWait wait;
        resolved = Session.RealPath(path.Get(), abs, absSize);
    }
    if (!resolved)
        lstrcpynA(abs, path.Get(), absSize); // fits
    if (!Session.IsConnected())
    {
        if (!ReconnectLostInChangePath(&reconnected, mode))
            return StayInPath(mode, pathWasCut, cutFileName);
        goto RESOLVE_PATH;
    }

    // feature 131: the current path must fit what GetCurrentPath(Ex) can return. The server's
    // resolved form can be longer than what was asked for (a symbolic link to a deep
    // directory). Such a resolved form is not adopted - the path stays as requested, which
    // names the same directory and fits.
    if (!UserPartFits(User, Host, Port, abs, pathBufSize))
        lstrcpynA(abs, path.Get(), absSize);

    // try to list to confirm the path; on failure, cut the last component
    for (;;)
    {
        // loop-breaker: if this is exactly the path ListCurrentPath just failed
        // to list (e.g. permission denied), do not re-offer it - shorten it, so
        // Salamander does not call ListCurrentPath on it again and again
        if (LastFailedListPath[0] != 0 && strcmp(abs, LastFailedListPath) == 0)
        {
            char* slash = strrchr(abs, '/');
            if (slash == NULL || (slash == abs && abs[1] == 0))
                return FALSE; // even the root failed - fall back to a fixed drive
            if (slash == abs)
                abs[1] = 0; // cut "/x" -> "/"
            else
                *slash = 0;
            if (pathWasCut != NULL)
                *pathWasCut = TRUE;
            continue;
        }

        CSftpAttrs attrs;
        BOOL found;
        {
            CRequestWait wait;
            found = Session.Stat(abs, TRUE, &attrs);
        }
        if (found)
        {
            if ((attrs.flags & SFTP_ATTR_PERMISSIONS) && !SFTP_S_ISDIR(attrs.permissions))
            {
                // it's a file: cut to parent, optionally return the file name
                char* slash = strrchr(abs, '/');
                if (slash != NULL && mode == 3 && cutFileName != NULL)
                    SetFocusName(cutFileName, cutFileNameSize, slash + 1);
                if (slash != NULL && slash != abs)
                    *slash = 0;
                else
                    strcpy(abs, "/");
                if (pathWasCut != NULL)
                    *pathWasCut = TRUE;
                continue;
            }
            break; // directory ok
        }
        if (!Session.IsConnected()) // feature 140: not answered - not "does not exist" (see above)
        {
            if (!ReconnectLostInChangePath(&reconnected, mode))
                return StayInPath(mode, pathWasCut, cutFileName);
            goto RESOLVE_PATH;
        }
        // path does not exist: cut last component and retry (modes 1/2/3)
        char* slash = strrchr(abs, '/');
        if (slash == NULL || slash == abs)
        {
            strcpy(abs, "/");
            break;
        }
        *slash = 0;
        if (pathWasCut != NULL)
            *pathWasCut = TRUE;
    }

    // feature 131: a guard ('abs' only got shorter) - the current path of this FS is never one
    // that gets cut
    if (!UserPartFits(User, Host, Port, abs, pathBufSize))
    {
        ShowTooLongPath(SalamanderGeneral->GetMsgBoxParent());
        return FALSE;
    }
    if (strcmp(Path, abs) != 0)
        PathShown = FALSE;
    lstrcpynA(Path, abs, sizeof(Path));
    return TRUE;
}

BOOL WINAPI CPluginFSInterface::ListCurrentPath(CSalamanderDirectoryAbstract* dir,
                                                CPluginDataInterfaceAbstract*& pluginData,
                                                int& iconsType, BOOL forceRefresh)
{
    PathShown = FALSE;
    if (!EnsureConnected(SalamanderGeneral->GetMsgBoxParent()))
        return FALSE;

    CSFTPListingData* listing = new CSFTPListingData;
    if (listing == NULL)
        return FALSE;

    dir->SetValidData(VALID_DATA_SIZE | VALID_DATA_DATE | VALID_DATA_TIME |
                      VALID_DATA_ATTRIBUTES | VALID_DATA_HIDDEN | VALID_DATA_ISLINK | VALID_DATA_EXTENSION);
    // feature 252: an SFTP server tells "a.txt" and "A.txt" apart (as FTP's listings declare) -
    // the panel's name lists (Reselect, Restore Selection, Hide Selected Names) never take one
    // for the other
    dir->SetFlags(SALDIRFLAG_CASESENSITIVE | SALDIRFLAG_IGNOREDUPDIRS);

    TIndirectArray<CSFTPDirEntry> entries(128, 128);
    volatile BOOL cancel = FALSE;
    SalamanderGeneral->CreateSafeWaitWindow(LoadStrU8(IDS_PLUGINNAME), LoadStrU8(IDS_PLUGINNAME), 1000, TRUE,
                                            SalamanderGeneral->GetMainWindowHWND());
    BOOL listed = Session.ListDir(Path, &entries, &cancel);
    SalamanderGeneral->DestroySafeWaitWindow();

    if (!listed)
    {
        // remember which path failed so the follow-up ChangePath shortens it
        // (SDK: after ListCurrentPath returns FALSE, ChangePath must change the
        // path) - this is what stops the error dialog from repeating forever
        lstrcpynA(LastFailedListPath, Path, sizeof(LastFailedListPath));
        if (!cancel && !Session.StoppedByUser()) // a user-cancelled listing is not an error worth a dialog
        {
            SFTPShowPathError(SalamanderGeneral->GetMsgBoxParent(), IDS_ERR_LISTDIR, Path, Session.GetLastErrorText());
        }
        delete listing;
        return Session.StoppedByUser() || Session.TimedOut() ? GaveUp() : FALSE;
    }
    LastFailedListPath[0] = 0; // this path listed fine

    dir->SetApproximateCount(entries.Count + 1, 4);
    if (forceRefresh)
        ForgetViews(); // feature 575: after a refresh F3 reads the file again

    BOOL whole = TRUE; // feature 575: a listing with an item missing is no listing (a mirror would delete by it)
    // add the up-dir ".." (unless at the root) so the user can go up a level;
    // Salamander recognizes a directory named ".." as the up-dir and enables
    // Backspace / the up-dir symbol at the top of the panel
    if (strcmp(Path, "/") != 0)
    {
        CFileData up;
        memset(&up, 0, sizeof(up));
        up.Name = (char*)SalamanderGeneral->Alloc(3);
        if (up.Name != NULL)
        {
            strcpy(up.Name, "..");
            up.NameLen = 2;
            up.Ext = up.Name + 2;
            up.Attr = FILE_ATTRIBUTE_DIRECTORY;
            up.PluginData = 0; // no per-row data for the up-dir
            if (!dir->AddDir(NULL, up, NULL))
            {
                SalamanderGeneral->Free(up.Name);
                whole = FALSE;
            }
        }
        else
            whole = FALSE;
    }

    CRequestWait linksWait; // feature 573: two requests for every link
    for (int i = 0; whole && i < entries.Count; i++)
    {
        CSFTPDirEntry* e = entries[i];
        CFileData fd;
        BOOL isDir = FALSE;
        if (!CSFTPListingData::FillFileData(fd, e, &isDir))
        {
            whole = FALSE;
            break;
        }
        // fill link target for symlinks (for Info line / navigation)
        if (fd.IsLink && !cancel)
            cancel = SalamanderGeneral->GetSafeWaitWindowClosePressed(); // the links without their targets then
        if (fd.IsLink && !cancel)
        {
            char target[2048]; // (shown only; a longer one is not shown)
            CSFTPPath linkPath; // feature 528
            if (linkPath.JoinRemote(Path, e->Name) && // (does not fit: no target shown)
                Session.ReadLink(linkPath.Get(), target, sizeof(target)))
            {
                CSFTPItemData* d = (CSFTPItemData*)fd.PluginData;
                if (d != NULL)
                {
                    d->LinkTarget = SalRemoteTextAlloc(target); // feature 575: only shown (NULL = not shown)
                    CSftpAttrs ta;
                    if (Session.Stat(linkPath.Get(), TRUE, &ta) && (ta.flags & SFTP_ATTR_PERMISSIONS))
                        d->LinkIsDir = SFTP_S_ISDIR(ta.permissions);
                    else if (Session.IsConnected()) // feature 140: a stat that ended the session says nothing about the link
                        d->LinkBroken = TRUE;
                }
            }
        }
        // per-entry pluginData is NULL for FS (the panel's data interface is the
        // one returned via 'pluginData' below); passing 'listing' here would make
        // Salamander release each row's PluginData twice -> double free
        BOOL added;
        if (isDir)
            added = dir->AddDir(NULL, fd, NULL);
        else
            added = dir->AddFile(NULL, fd, NULL);
        if (!added)
        {
            DWORD err = GetLastError();
            CSFTPListingData::FreeItemData(fd);
            if (fd.Name != NULL)
                SalamanderGeneral->Free(fd.Name);
            whole = err == ERROR_FILENAME_EXCED_RANGE; // (that one is left out by the contract of AddFile)
        }
    }
    if (!whole)
    {
        dir->Clear(listing); // (the data of the rows go too)
        delete listing;
        lstrcpynA(LastFailedListPath, Path, sizeof(LastFailedListPath)); // as above
        SFTPShowPathError(SalamanderGeneral->GetMsgBoxParent(), IDS_ERR_LISTDIR, Path, LOW_MEMORY);
        return FALSE;
    }

    pluginData = listing;
    iconsType = pitFromRegistry;
    PathShown = TRUE;
    return TRUE;
}

BOOL WINAPI CPluginFSInterface::TryCloseOrDetach(BOOL forceClose, BOOL canDetach, BOOL& detach, int reason)
{
    detach = FALSE; // do not keep detached sessions in v1
    return forceClose || Session.GetTransfer() == NULL; // feature 574: not under a transfer that is running
}

void WINAPI CPluginFSInterface::Event(int event, DWORD param)
{
    if (event == FSE_TIMER)
    {
        if (Session.UsedByOther() || Session.IsConnected()) // (feature 574: a worker is not disturbed, the timer goes on)
        {
            int next = 0;
            Session.Keepalive(&next);
            // re-arm for the next interval
            int ka = Config.KeepAliveSendEvery > 0 ? Config.KeepAliveSendEvery : 60;
            SalamanderGeneral->AddPluginFSTimer(ka * 1000, this, 0);
        }
    }
}

void WINAPI CPluginFSInterface::ReleaseObject(HWND parent)
{
    SalamanderGeneral->KillPluginFSTimer(this, TRUE, 0); // no timer must fire on a dead FS
    if (Session.GetTransfer() != NULL) // feature 574: closed by force
        Session.GetTransfer()->EndNow();
    Session.Disconnect();
}

DWORD WINAPI CPluginFSInterface::GetSupportedServices()
{
    return FS_SERVICE_COPYFROMFS | FS_SERVICE_MOVEFROMFS |
           FS_SERVICE_COPYFROMDISKTOFS | FS_SERVICE_MOVEFROMDISKTOFS |
           FS_SERVICE_DELETE | FS_SERVICE_QUICKRENAME | FS_SERVICE_CREATEDIR |
           FS_SERVICE_CHANGEATTRS | FS_SERVICE_VIEWFILE |
           FS_SERVICE_GETCHANGEDRIVEORDISCONNECTITEM | FS_SERVICE_GETFSICON |
           FS_SERVICE_GETNEXTDIRLINEHOTPATH | FS_SERVICE_GETPATHFORMAINWNDTITLE |
           FS_SERVICE_ACCEPTSCHANGENOTIF | FS_SERVICE_COMMANDLINE |
           FS_SERVICE_CONTEXTMENU; // feature 018: right-click file/dir menu (its absence is why right-click did nothing)
}

BOOL WINAPI CPluginFSInterface::GetChangeDriveOrDisconnectItem(const char* fsName, char*& title, HICON& icon, BOOL& destroyIcon)
{
    // Put the connection text in the wide "name" column (leading TAB = empty
    // drive-letter column), mirroring the FTP plugin. Otherwise the long
    // "user@host:port" sits in the narrow first column, whose width is the max
    // across all drive rows, and stretches the whole Change-Drive panel.
    char buf[512];
    _snprintf_s(buf, _TRUNCATE, "\t%s@%s:%d", User, Host, Port);
    title = SalamanderGeneral->DupStr(buf);
    icon = NULL; // the FS icon is supplied separately via GetFSIcon
    destroyIcon = FALSE;
    return TRUE;
}

HICON WINAPI CPluginFSInterface::GetFSIcon(BOOL& destroyIcon)
{
    destroyIcon = FALSE;
    return SFTPIcon;
}

void WINAPI CPluginFSInterface::GetDropEffect(const char* srcFSPath, const char* tgtFSPath,
                                              DWORD allowedEffects, DWORD keyState, DWORD* dropEffect)
{
}

void WINAPI CPluginFSInterface::GetFSFreeSpace(CQuadWord* retValue)
{
    *retValue = CQuadWord(0xFFFFFFFF, 0xFFFFFFFF); // free space unknown
}

BOOL WINAPI CPluginFSInterface::GetNextDirectoryLineHotPath(const char* text, int pathLen, int& offset)
{
    // find the next '/' after 'offset' within the path portion
    const char* colon = strchr(text, ':');
    int start = colon != NULL ? (int)(colon - text) + 1 : 0;
    if (offset < start)
        offset = start;
    for (int i = offset + 1; i < pathLen; i++)
    {
        if (text[i] == '/')
        {
            offset = i;
            return TRUE;
        }
    }
    return FALSE;
}

void WINAPI CPluginFSInterface::CompleteDirectoryLineHotPath(char* path, int pathBufSize)
{
}

BOOL WINAPI CPluginFSInterface::GetPathForMainWindowTitle(const char* fsName, int mode, char* buf, int bufSize)
{
    if (mode == 1) // directory name only
    {
        const char* base = PosixBaseName(Path);
        SplU8CopyTrunc(buf, bufSize, (base[0] != 0) ? base : "/"); // shown only: cut at a whole character
        return TRUE;
    }
    return FALSE;
}

void WINAPI CPluginFSInterface::ShowInfoDialog(const char* fsName, HWND parent)
{
    char server[600];
    _snprintf_s(server, _TRUNCATE, "Server: %s\nPort: %d\nUser: %s", Host, Port, User);
    char* msg = SftpFormatMsgAlloc("%s\nPath: %s", server, Path); // feature 528: the whole path
    SalamanderGeneral->SalMessageBox(parent, msg != NULL ? msg : LOW_MEMORY, LoadStrU8(IDS_PLUGINNAME), MB_OK | MB_ICONINFORMATION);
    free(msg);
}

// deferred "cd" target, filled by ExecuteCommandLine and consumed by
// ExecuteDeferredCd (via PostMenuExtCommand) so the path change happens OUTSIDE
// any FS-interface method (calling ChangePanelPathToPluginFS from within one is
// forbidden - it can free 'this')
static CSFTPPath g_DeferredCdUserPart; // feature 528

void ExecuteDeferredCd()
{
    if (g_DeferredCdUserPart.Get()[0] == 0)
        return;
    CSFTPPath up;
    BOOL ok = up.Copy(g_DeferredCdUserPart.Get());
    g_DeferredCdUserPart.Clear();
    if (ok)
        SalamanderGeneral->ChangePanelPathToPluginFS(PANEL_SOURCE, AssignedFSName, up.Get());
}

BOOL WINAPI CPluginFSInterface::ExecuteCommandLine(HWND parent, char* command, int& selFrom, int& selTo)
{
    // support a simple "cd <path>" - the actual path change is DEFERRED (posted)
    // because ChangePanelPathToPluginFS must not run inside an FS-interface method
    while (*command == ' ')
        command++;
    if (_strnicmp(command, "cd ", 3) == 0)
    {
        // feature 131: a target that does not fit is refused, not cut (MakeUserPart leaves
        // the deferred path empty then, and nothing is posted)
        const char* target = command + 3;
        CSFTPPath abs; // feature 528
        BOOL fits = target[0] == '/' ? abs.Copy(target) : abs.JoinRemote(Path, target);
        char* up = fits ? g_DeferredCdUserPart.Reserve(SAL_MAX_PATH_UTF8) : NULL;
        fits = up != NULL && MakeUserPart(abs.Get(), up, SAL_MAX_PATH_UTF8);
        if (fits)
            SalamanderGeneral->PostMenuExtCommand(SFTPCMD_DEFERREDCD, TRUE);
        else
        {
            g_DeferredCdUserPart.Clear();
            ShowTooLongPath(parent);
        }
    }
    command[0] = 0;
    selFrom = selTo = 0;
    return TRUE;
}

// feature 139: do two names of one directory differ only in the case of letters (and are not
// byte-equal)? Compared as UTF-16 by the ordinal rule; a name that cannot be converted or does
// not fit answers FALSE (it is then handled as another name).
static BOOL QuickRenameOnlyCaseDiffers(const char* oldName, const char* newName)
{
    if (strcmp(oldName, newName) == 0)
        return FALSE;
    WCHAR wOld[1024], wNew[1024];
    if (SplU8ToW(oldName, wOld, _countof(wOld)) <= 0 || SplU8ToW(newName, wNew, _countof(wNew)) <= 0)
        return FALSE;
    return CompareStringOrdinal(wOld, -1, wNew, -1, TRUE) == CSTR_EQUAL;
}

BOOL WINAPI CPluginFSInterface::QuickRename(const char* fsName, int mode, HWND parent, CFileData& file,
                                            BOOL isDir, char* newName, BOOL& cancel)
{
    return QuickRenameEx(fsName, mode, parent, file, isDir, newName, MAX_PATH, cancel);
}

// ('newName' is only read: the typed name is also the name for the focus)
BOOL WINAPI CPluginFSInterface::QuickRenameEx(const char* fsName, int mode, HWND parent, CFileData& file,
                                              BOOL isDir, char* newName, int newNameSize, BOOL& cancel)
{
    cancel = FALSE;
    if (mode == 1)
        return FALSE; // use the standard rename dialog

    // mode == 2: newName holds the new name
    if (!EnsureConnected(parent))
        return FALSE;
    const char* oldName = SFTPRealName(&file); // real (unsanitized) remote name; feature 575: NULL = not known
    if (oldName == NULL)
    {
        ShowLowMemory(parent);
        return FALSE;
    }
    CSFTPPath fromPath, toPath; // feature 528
    // feature 131: a cut 'from' renamed another item, a cut 'to' gave it another name
    if (!fromPath.JoinRemote(Path, oldName) ||
        !toPath.JoinRemote(Path, newName))
    {
        ShowTooLongPath(parent);
        return FALSE;
    }
    const char* from = fromPath.Get();
    const char* to = toPath.Get();
    if (strcmp(from, to) == 0)
        return TRUE; // the same name: nothing to do
    // feature 139: a name that exists already is refused - the rename used to go through the
    // replacing posix-rename extension and the other file was gone without a word. The link
    // itself is asked about (lstat): a dangling link holds the name too. The check is ours:
    // that a plain rename request refuses an existing target is what OpenSSH does, not a
    // promise of every server - so an lstat that could not tell (any failure other than "no
    // such file") refuses the rename as well.
    CSftpAttrs targetAttrs;
    CSFTPStatResult target;
    {
        CRequestWait wait;
        target = Session.StatEx(to, FALSE, &targetAttrs);
    }
    if (target == sxError)
    {
        if (Session.StoppedByUser())
        {
            cancel = TRUE;
            return FALSE;
        }
        SFTPShowPathError(parent, IDS_ERR_RENAME, file.Name, Session.GetLastErrorText());
        return FALSE;
    }
    BOOL replace = FALSE;
    if (target == sxFound)
    {
        // A name that differs only in the case of letters: on a case-insensitive server the
        // name found is this very item, on a case-sensitive one it is another file. The
        // directory's listing tells: another file has an entry spelled exactly like the new
        // name. Without such an entry the replacing request is the right one (it "replaces"
        // the item by itself and so changes the case); a listing that fails or is not
        // complete refuses the rename.
        BOOL sameItem = FALSE;
        if (QuickRenameOnlyCaseDiffers(oldName, newName))
        {
            TIndirectArray<CSFTPDirEntry> entries(64, 64);
            volatile BOOL stopped = FALSE;
            BOOL listed;
            {
                CRequestWait wait;
                listed = Session.ListDir(Path, &entries, &stopped);
            }
            if (!listed || stopped)
            {
                if (Session.StoppedByUser())
                {
                    cancel = TRUE;
                    return FALSE;
                }
                SFTPShowPathError(parent, IDS_ERR_RENAME, file.Name,
                                  stopped ? LoadStrU8(IDS_WHY_DIRNOTREAD) : Session.GetLastErrorText());
                return FALSE;
            }
            // (second review) not only an entry spelled exactly like the new name: ANY entry
            // other than the renamed item that equals the new name up to case may be what the
            // server would replace (a server that folds case and still lists two spellings).
            // Only when the old name is the sole such entry is the name found the item itself.
            sameItem = TRUE;
            for (int i = 0; i < entries.Count; i++)
            {
                const char* entryName = entries[i]->Name;
                if (strcmp(entryName, oldName) == 0)
                    continue;
                if (strcmp(entryName, newName) == 0 || QuickRenameOnlyCaseDiffers(entryName, newName))
                {
                    sameItem = FALSE;
                    break;
                }
            }
        }
        if (!sameItem)
        {
            SFTPShowPathError(parent, IDS_ERR_RENAME, file.Name, LoadStrU8(IDS_WHY_NAMEEXISTS));
            return FALSE;
        }
        replace = TRUE;
    }
    BOOL renamed;
    {
        CRequestWait wait;
        renamed = Session.Rename(from, to, replace);
    }
    if (!renamed)
    {
        if (Session.StoppedByUser()) // not known whether the server did it: the next listing tells
        {
            cancel = TRUE;
            return FALSE;
        }
        SFTPShowPathError(parent, IDS_ERR_RENAME, file.Name, Session.GetLastErrorText());
        return FALSE;
    }
    RefreshAfterOperation();
    return TRUE;
}

void WINAPI CPluginFSInterface::AcceptChangeOnPathNotification(const char* fsName, const char* path, BOOL includingSubdirs)
{
}

BOOL WINAPI CPluginFSInterface::CreateDir(const char* fsName, int mode, HWND parent, char* newName, BOOL& cancel)
{
    return CreateDirEx(fsName, mode, parent, newName, 2 * MAX_PATH, cancel);
}

BOOL WINAPI CPluginFSInterface::CreateDirEx(const char* fsName, int mode, HWND parent, char* newName, int newNameSize,
                                            BOOL& cancel)
{
    cancel = FALSE;
    if (mode == 1)
        return FALSE; // use the standard dialog

    if (!EnsureConnected(parent))
        return FALSE;
    CSFTPPath full; // feature 528
    // feature 131: a cut path created a directory of another name
    BOOL fits = newName[0] == '/' ? strlen(newName) <= SFTP_REMOTE_PATH_MAX && full.Copy(newName)
                                  : full.JoinRemote(Path, newName);
    if (!fits)
    {
        ShowTooLongPath(parent);
        return FALSE;
    }
    BOOL made;
    {
        CRequestWait wait;
        made = Session.Mkdir(full.Get(), 0755);
    }
    if (!made)
    {
        if (Session.StoppedByUser()) // (as QuickRenameEx)
        {
            cancel = TRUE;
            return FALSE;
        }
        SFTPShowPathError(parent, IDS_ERR_MKDIR, newName, Session.GetLastErrorText());
        return FALSE;
    }
    RefreshAfterOperation();
    SetFocusName(newName, newNameSize, PosixBaseName(full.Get()));
    return TRUE;
}

void WINAPI CPluginFSInterface::ViewFile(const char* fsName, HWND parent,
                                         CSalamanderForViewFileOnFSAbstract* salamander, CFileData& file)
{
    if (!EnsureConnected(parent))
        return;

    CSFTPPath remotePath; // feature 528
    CSalMaxPathBuffer uniqueNameBuf;
    char* uniqueName = uniqueNameBuf.Get();
    const char* realName = SFTPRealName(&file); // feature 575: NULL = not known
    if (uniqueName == NULL || realName == NULL)
    {
        ShowLowMemory(parent);
        return;
    }
    if (!remotePath.JoinRemote(Path, realName)) // feature 131: a cut remote path showed another file
    {
        ShowTooLongPath(parent);
        return;
    }
    const char* remote = remotePath.Get();

    // feature 140: only a regular file is read (see DownloadOneFileImpl in operats.cpp): the
    // view of a device or a FIFO - also behind a link - filled the cache without an end.
    // feature 575: asked about every time - the copy in the cache is the file as it is now only when the server says so
    CSftpAttrs viewAttrs;
    memset(&viewAttrs, 0, sizeof(viewAttrs));
    BOOL known;
    {
        {
            CRequestWait wait;
            known = Session.Stat(remote, TRUE, &viewAttrs);
        }
        if (!Session.IsConnected()) // the request ended the session: nothing more is sent
        {
            if (!Session.StoppedByUser())
                SFTPShowPathError(parent, IDS_ERR_DOWNLOAD, file.Name, Session.GetLastErrorText());
            return;
        }
        if (known && SftpDownloadKind((viewAttrs.flags & SFTP_ATTR_PERMISSIONS) != 0, viewAttrs.permissions) == sdkSpecial)
        {
            SFTPShowPathError(parent, IDS_ERR_DOWNLOAD, file.Name, LoadStrU8(IDS_WHY_NOTREGULAR));
            return;
        }
    }
    BOOL sizeKnown = known && (viewAttrs.flags & SFTP_ATTR_SIZE) != 0;
    BOOL timeKnown = known && (viewAttrs.flags & SFTP_ATTR_ACMODTIME) != 0;
    if (!sizeKnown || !timeKnown)
        ForgetViews();
    // feature 575: the key of the copy holds the size, the date and a number that every change made here raises: a changed
    // file gets a new copy, also while a viewer still has the old one open.
    // feature 131: a cut unique name is the cache key of another file (its cached copy would be shown)
    if (_snprintf_s(uniqueName, uniqueNameBuf.Size(), _TRUNCATE, "%s:%s@%s:%d\n%ld,%llu,%lld\n%s", AssignedFSName, User, Host, Port,
                    ViewGeneration, (unsigned long long)viewAttrs.filesize, (long long)viewAttrs.mtime, remote) < 0)
    {
        ShowTooLongPath(parent);
        return;
    }

    // feature 477: the copy's name in the disk cache is the remote name made one safe local name
    // (the download rule): a hostile server's "x\..\..\Startup\run.bat" - legal on a POSIX server -
    // was joined to the cache folder as it was, and the content written (and later deleted)
    // outside the cache. The remote path, the cache key and the messages keep the real name.
    char cacheFileName[1024]; // feature 528: a name of 255 UTF-16 units has up to 765 bytes
    char* name8 = SplLegacyToU8Alloc(realName); // feature 575: a name that is no UTF-8 would be no path
    BOOL nameFits = name8 != NULL && SalRemoteNameToLocal(name8, cacheFileName, sizeof(cacheFileName));
    free(name8);
    if (!nameFits)
    {
        ShowTooLongPath(parent);
        return;
    }
    BOOL fileExists = FALSE;
    const char* cacheName = salamander->AllocFileNameInCache(parent, uniqueName, cacheFileName, NULL, fileExists);
    if (cacheName == NULL)
        return;

    BOOL newFileOK = FALSE;
    CQuadWord newFileSize(0, 0);
    if (!fileExists)
    {
        // download into the cache path
        // feature 131: (WTF-8 like the core's names) a failed conversion is an empty path;
        // CreateFileW then fails and FreeFileNameInCache below still runs
        WCHAR* wpath = SplU8ToWExtAlloc(cacheName); // feature 528; 545: exactly the name the viewer opens
        HANDLE lf = CreateFileW(wpath != NULL ? wpath : L"", GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
        DWORD openErr = GetLastError();
        free(wpath);
        // feature 220: every failure is said (F3 on a file the server does not let us read showed
        // nothing at all); a cancel by the user is not a failure
        BOOL cancelled = FALSE;
        DWORD writeErr = NO_ERROR;
        int why = 0; // feature 575: the reason of this program itself
        const unsigned __int64 most = SftpMostOfFile(sizeKnown, viewAttrs.filesize);
        if (lf == INVALID_HANDLE_VALUE)
        {
            SFTPShowPathError(parent, IDS_ERR_DOWNLOAD, file.Name, CSFTPMsgText(SalamanderGeneral->GetErrorText(openErr), TRUE).Get());
        }
        else
        {
            CSftpFile* h;
            {
                CRequestWait wait;
                h = Session.OpenRead(remote);
            }
            if (h == NULL)
            {
                if (!Session.StoppedByUser())
                    SFTPShowPathError(parent, IDS_ERR_DOWNLOAD, file.Name, Session.GetLastErrorText());
            }
            else
            {
                char buf[64 * 1024]; // CF-23: call-local; a static I/O buffer is a re-entrancy hazard
                __int64 total = 0;
                BOOL ok = TRUE;
                // feature 051 (F7): viewing a large or slow remote file used to run
                // to completion with no way out - no wait window, no cancel test.
                // The total time is bounded only by size/bandwidth, so the user
                // must be able to abort it like any other transfer.
                char waitText[512];
                _snprintf_s(waitText, _TRUNCATE, LoadStrU8(IDS_DOWNLOADINGFILE), file.Name); // feature 130: UTF-8 like the name
                SplU8TrimTornTail(waitText);
                SalamanderGeneral->CreateSafeWaitWindow(waitText, LoadStrU8(IDS_PLUGINNAME), 500, TRUE,
                                                        SalamanderGeneral->GetMainWindowHWND());
                for (;;)
                {
                    if (SalamanderGeneral->GetSafeWaitWindowClosePressed())
                    {
                        ok = FALSE; // '!newFileOK' below removes the partial cache entry
                        cancelled = TRUE;
                        break;
                    }
                    __int64 n = Session.Read(h, buf, sizeof(buf));
                    if (n < 0)
                    {
                        ok = FALSE;
                        cancelled = Session.StoppedByUser();
                        break;
                    }
                    if (n == 0)
                        break;
                    DWORD w = 0;
                    BOOL written = WriteFile(lf, buf, (DWORD)n, &w, NULL);
                    if (!written || w != (DWORD)n)
                    {
                        writeErr = written ? ERROR_DISK_FULL : GetLastError(); // a short write sets no error
                        if (writeErr == NO_ERROR)
                            writeErr = ERROR_DISK_FULL;
                        ok = FALSE; // disk full - do not register a truncated cache copy as valid
                        break;
                    }
                    total += n;
                    if ((unsigned __int64)total > most) // feature 575: a file without an end
                    {
                        why = IDS_WHY_FILENOEND;
                        ok = FALSE;
                        break;
                    }
                }
                // feature 575: the server ended before the size it told: whole only when it tells the smaller size now
                if (ok && sizeKnown && (unsigned __int64)total < viewAttrs.filesize)
                {
                    CSftpAttrs now;
                    BOOL nowKnown = Session.Stat(remote, TRUE, &now) && (now.flags & SFTP_ATTR_SIZE) != 0;
                    if (!SftpDownloadWhole((unsigned __int64)total, viewAttrs.filesize, nowKnown, nowKnown ? now.filesize : 0))
                    {
                        ok = FALSE;
                        cancelled = Session.StoppedByUser();
                        why = IDS_WHY_UPLOADNOTCONFIRMED;
                    }
                }
                if (ok || cancelled)
                {
                    Session.CloseHandle(h); // feature 573: while the window is there, so that a cancel ends this wait too
                    h = NULL;
                }
                SalamanderGeneral->DestroySafeWaitWindow();
                if (!ok && !cancelled) // a read or a write failed - before the handle is closed (its error)
                {
                    if (writeErr != NO_ERROR)
                        SFTPShowPathError(parent, IDS_ERR_DOWNLOAD, file.Name, CSFTPMsgText(SalamanderGeneral->GetErrorText(writeErr), TRUE).Get());
                    else if (Session.IsConnected() && why != 0)
                        SFTPShowPathError(parent, IDS_ERR_DOWNLOAD, file.Name, LoadStrU8(why));
                    else if (!Session.IsConnected()) // the session's reason (as the download, operats.cpp)
                        SFTPShowPathError(parent, IDS_ERR_DOWNLOAD, file.Name, Session.GetLastErrorText());
                    else // a live session keeps no reason of a read
                        SalamanderGeneral->SalMessageBox(parent, LoadStrU8(IDS_ERR_READREMOTE),
                                                         LoadStrU8(IDS_SFTPERRORTITLE), MB_OK | MB_ICONEXCLAMATION);
                }
                if (h != NULL)
                    Session.CloseHandle(h);
                newFileOK = ok;
                newFileSize.SetUI64((unsigned __int64)total);
            }
            CloseHandle(lf);
        }
    }

    HANDLE fileLock = NULL;
    BOOL fileLockOwner = FALSE;
    if (fileExists || newFileOK)
        salamander->OpenViewer(parent, cacheName, &fileLock, &fileLockOwner);
    salamander->FreeFileNameInCache(uniqueName, fileExists, newFileOK, newFileSize, fileLock, fileLockOwner, !newFileOK);
}

BOOL WINAPI CPluginFSInterface::Delete(const char* fsName, int mode, HWND parent, int panel,
                                       int selectedFiles, int selectedDirs, BOOL& cancelOrError)
{
    cancelOrError = FALSE;
    if (mode == 1)
        return FALSE; // let Salamander show the standard confirmation

    if (!EnsureConnected(parent))
    {
        cancelOrError = TRUE;
        return TRUE;
    }
    if (!SFTPDeleteFromPanel(parent, &Session, panel, Path))
        cancelOrError = TRUE;
    RefreshAfterOperation();
    return TRUE;
}

BOOL WINAPI CPluginFSInterface::CopyOrMoveFromFS(BOOL copy, int mode, const char* fsName, HWND parent,
                                                 int panel, int selectedFiles, int selectedDirs,
                                                 char* targetPath, BOOL& operationMask,
                                                 BOOL& cancelOrHandlePath, HWND dropTarget)
{
    return CopyOrMoveFromFSEx(copy, mode, fsName, parent, panel, selectedFiles, selectedDirs, targetPath,
                              2 * MAX_PATH, operationMask, cancelOrHandlePath, dropTarget);
}

BOOL WINAPI CPluginFSInterface::CopyOrMoveFromFSEx(BOOL copy, int mode, const char* fsName, HWND parent,
                                                   int panel, int selectedFiles, int selectedDirs,
                                                   char* targetPath, int targetPathSize, BOOL& operationMask,
                                                   BOOL& cancelOrHandlePath, HWND dropTarget)
{
    operationMask = FALSE;
    cancelOrHandlePath = FALSE;

    if (mode == 1)
    {
        // suggest the other panel's path if it is a windows path
        return FALSE; // use the standard dialog with the suggested target
    }
    if (mode == 2)
    {
        // feature 575: the core checks the typed text and calls again with mode 3, or after an error, told by it, with 4. It was
        // used as it is: a relative name meant some folder of the process, a path of a panel a folder of that name.
        // A name without a mask is a folder here: with the end of a folder the core offers to make a missing one.
        size_t len = strlen(targetPath);
        if (len > 2 && len + 1 < (size_t)targetPathSize && strpbrk(targetPath, "*?") == NULL &&
            (targetPath[1] == ':' || (targetPath[0] == '\\' || targetPath[0] == '/') && (targetPath[1] == '\\' || targetPath[1] == '/')) &&
            targetPath[len - 1] != '\\' && targetPath[len - 1] != '/')
            strcpy(targetPath + len, "\\");
        cancelOrHandlePath = TRUE;
        return FALSE;
    }
    if (mode != 3 && mode != 5) // 4: the core has told what is wrong - the dialog again, with the text
        return FALSE;

    if (!EnsureConnected(parent))
    {
        cancelOrHandlePath = TRUE;
        return TRUE;
    }

    // only windows target paths are supported for download; mode 3 passes
    // "path\0mask\0" - the double-NUL leaves the directory part in 'targetPath'
    BOOL done = SFTPDownloadFromPanel(parent, &Session, panel, Path, targetPath, !copy, dropTarget);
    // feature 138: a move removes sources from the server also when it does not end whole - the
    // panel is refreshed either way (it kept showing items that were gone)
    if (!copy)
        RefreshAfterOperation();
    if (!done)
        cancelOrHandlePath = TRUE;
    return TRUE;
}

BOOL WINAPI CPluginFSInterface::CopyOrMoveFromDiskToFS(BOOL copy, int mode, const char* fsName, HWND parent,
                                                       const char* sourcePath, SalEnumSelection2 next,
                                                       void* nextParam, int sourceFiles, int sourceDirs,
                                                       char* targetPath, BOOL* invalidPathOrCancel)
{
    return CopyOrMoveFromDiskToFSEx(copy, mode, fsName, parent, sourcePath, next, nextParam, sourceFiles,
                                    sourceDirs, targetPath, 2 * MAX_PATH, invalidPathOrCancel);
}

BOOL WINAPI CPluginFSInterface::CopyOrMoveFromDiskToFSEx(BOOL copy, int mode, const char* fsName, HWND parent,
                                                         const char* sourcePath, SalEnumSelection2 next,
                                                         void* nextParam, int sourceFiles, int sourceDirs,
                                                         char* targetPath, int targetPathSize, BOOL* invalidPathOrCancel)
{
    if (invalidPathOrCancel != NULL)
        *invalidPathOrCancel = FALSE;

    if (mode == 1)
    {
        // provide the current FS path (WITH the fs-name prefix) as the suggested
        // target for the standard Copy dialog - "user@host:.." alone is not a
        // valid FS path and the default target would be rejected
        // feature 131: a target that does not fit is not offered cut - the dialog then opens
        // with an empty target (FALSE in mode 1)
        int prefixLen = (int)strlen(fsName) + 1;
        if (prefixLen >= targetPathSize ||
            !MakeUserPart(Path, targetPath + prefixLen, targetPathSize - prefixLen)) // feature 528
        {
            targetPath[0] = 0;
            return FALSE;
        }
        memcpy(targetPath, fsName, prefixLen - 1);
        targetPath[prefixLen - 1] = ':';
        return TRUE;
    }

    // feature 573: TRUE with TRUE in 'invalidPathOrCancel' is "ended before it was whole"; FALSE would say "the
    // path is wrong" and the core would show the Copy dialog again after a Cancel, ready to start from the beginning
    if (!EnsureConnected(parent))
    {
        if (invalidPathOrCancel != NULL)
            *invalidPathOrCancel = TRUE;
        return TRUE;
    }

    // parse the target FS path -> remote directory on THIS server
    char host[256], user[256];
    const char* rpath;
    int port;
    const char* up = targetPath;
    const char* colon = strchr(targetPath, ':');
    if (colon != NULL)
        up = colon + 1;
    if (!ParseUserPart(up, host, &port, user, &rpath) ||
        _stricmp(host, Host) != 0 || port != Port || strcmp(user, User) != 0)
    {
        // CF-12: different server OR different user - do not silently run the
        // upload over this session under the wrong identity (mirror IsOurPath,
        // which also compares the user).
        return FALSE;
    }

    BOOL done = SFTPUploadToFS(parent, &Session, sourcePath, next, nextParam, rpath, !copy);
    // feature 139: an upload that did not end whole has put files on the server too - the
    // panel is refreshed either way (it showed nothing of them)
    RefreshAfterOperation();
    if (!done && invalidPathOrCancel != NULL)
        *invalidPathOrCancel = TRUE;
    return TRUE;
}

BOOL WINAPI CPluginFSInterface::ChangeAttributes(const char* fsName, HWND parent, int panel,
                                                 int selectedFiles, int selectedDirs)
{
    if (!EnsureConnected(parent))
        return FALSE;
    if (!SFTPChangeAttrsFromPanel(parent, &Session, panel, Path))
        return FALSE;
    RefreshAfterOperation();
    return TRUE;
}

void WINAPI CPluginFSInterface::GetAllowedDropEffects(int mode, const char* tgtFSPath, DWORD* allowedEffects)
{
    if (allowedEffects != NULL)
        *allowedEffects &= (DROPEFFECT_COPY | DROPEFFECT_MOVE);
}

// feature 018: private context-menu command ids (kept below the +5000 range
// used for Salamander standard commands so the two never collide)
#define CTXCMD_CHOWN 4001

// feature 527: a menu item with a UTF-8 text (the names of the program's commands are UTF-8)
static void InsertMenuTextU8(HMENU menu, int pos, UINT id, const char* text, UINT state)
{
    WCHAR* textW = SplU8ToWAlloc(text);
    MENUITEMINFOW mi;
    memset(&mi, 0, sizeof(mi));
    mi.cbSize = sizeof(mi);
    mi.fMask = MIIM_FTYPE | MIIM_STRING | MIIM_ID | MIIM_STATE;
    mi.fType = MFT_STRING;
    mi.wID = id;
    mi.dwTypeData = textW != NULL ? textW : const_cast<WCHAR*>(L"");
    mi.fState = state;
    InsertMenuItemW(menu, pos, TRUE, &mi);
    free(textW);
}

void WINAPI CPluginFSInterface::ContextMenu(const char* fsName, HWND parent, int menuX, int menuY, int type,
                                            int panel, int selectedFiles, int selectedDirs)
{
    // feature 018: build a right-click menu for panel items. Mirrors the FTP
    // plugin: enumerate Salamander's standard panel commands (View/Copy/Move/
    // Delete/Rename/Change Attributes/...) with ids shifted by +5000, then append
    // our own "Change Owner/Group" item. Change Attributes appears automatically
    // because FS_SERVICE_CHANGEATTRS is set.
    if (type != fscmItemsInPanel)
        return; // path/panel menus not provided for now

    HMENU menu = CreatePopupMenu();
    if (menu == NULL)
        return;

    MENUITEMINFO mi;
    char nameBuf[SAL_SHORTTEXT_U8];
    BOOL isFocusedDir = FALSE;
    SalamanderGeneral->GetPanelFocusedItem(panel, &isFocusedDir);

    int i = 0;
    int index = 0, salCmd = 0, type2 = sctyUnknown, lastType = sctyUnknown;
    BOOL enabled = FALSE;
    while (SalamanderGeneral->EnumSalamanderCommandsU8(&index, &salCmd, nameBuf, sizeof(nameBuf), &enabled, &type2))
    {
        if (!enabled || salCmd == SALCMD_OPEN || // "open" is not useful here (dirs open by Enter)
            (type2 == sctyForFocusedFile && isFocusedDir) ||
            (type2 != sctyForFocusedFile && type2 != sctyForFocusedFileOrDirectory &&
             type2 != sctyForSelectedFilesAndDirectories))
            continue;
        if (type2 != lastType && lastType != sctyUnknown) // separator between command groups
        {
            memset(&mi, 0, sizeof(mi));
            mi.cbSize = sizeof(mi);
            mi.fMask = MIIM_TYPE;
            mi.fType = MFT_SEPARATOR;
            SalInsertMenuItemInfoU8(menu, i++, TRUE, &mi);
        }
        lastType = type2;
        InsertMenuTextU8(menu, i++, salCmd + 5000, nameBuf, MFS_ENABLED);
    }

    // our own Change Owner/Group item (after a separator)
    if (i > 0)
    {
        memset(&mi, 0, sizeof(mi));
        mi.cbSize = sizeof(mi);
        mi.fMask = MIIM_TYPE;
        mi.fType = MFT_SEPARATOR;
        SalInsertMenuItemInfoU8(menu, i++, TRUE, &mi);
    }
    InsertMenuTextU8(menu, i++, CTXCMD_CHOWN, LoadStrU8(IDS_MENU_CHOWN), MFS_ENABLED);

    DWORD cmd = TrackPopupMenuEx(menu, TPM_RETURNCMD | TPM_LEFTALIGN | TPM_RIGHTBUTTON,
                                 menuX, menuY, parent, NULL);
    DestroyMenu(menu);

    if (cmd >= 5000)
    {
        // a Salamander standard command (incl. Change Attributes) - let the core run it
        SalamanderGeneral->PostSalamanderCommand(cmd - 5000);
    }
    else if (cmd == CTXCMD_CHOWN)
    {
        if (EnsureConnected(parent) && SFTPChangeOwnerFromPanel(parent, &Session, panel, Path))
            RefreshAfterOperation();
    }
}

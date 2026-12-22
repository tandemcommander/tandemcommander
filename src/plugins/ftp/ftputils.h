// SPDX-FileCopyrightText: 2023 Open Salamander Authors
// SPDX-License-Identifier: GPL-2.0-or-later
// CommentsTranslationProject: TRANSLATED

#pragma once

extern const char* FTP_ANONYMOUS; // standard name for an anonymous user
// standard FTP port (21) is defined in the constant: IPPORT_FTP

// path type constants on an FTP server for function GetFTPServerPathType
enum CFTPServerPathType
{
    ftpsptEmpty,   // empty value (has not been evaluated yet at all)
    ftpsptUnknown, // does not match any of the following path types
    ftpsptUnix,    // e.g. /pub/altap/salamand (but also /\dir-with-backslash)
    ftpsptNetware, // e.g. /pub/altap/salamand or \pub\altap\salamand
    ftpsptOpenVMS, // e.g. PUB$DEVICE:[PUB.VMS] or [PUB.VMS] (named "OpenVMS" so it is not confused with "MVS")
    ftpsptMVS,     // e.g. 'VEA0016.MAIN.CLIST'
    ftpsptWindows, // e.g. /pub/altap/salamand or \pub\altap\salamand
    ftpsptIBMz_VM, // e.g. ACADEM:ANONYMOU.PICS or ACADEM:ANONYMOU. (root)
    ftpsptOS2,     // e.g. C:/DIR1/DIR2 or C:\DIR1\DIR2
    ftpsptTandem,  // e.g. \SYSTEM.$VVVVV.SUBVOLUM.FILENAME
    ftpsptAS400,   // e.g. /QSYS.LIB/GARY.LIB (or /QDLS/oetst)
};

// determines the path type on an FTP server; if 'serverFirstReply' is not NULL, it is the first
// reply from the server (often containing the server version); if 'serverSystem' is not NULL, it
// is the FTP server response to the SYST command (our ftpcmdSystem); 'path' is the path on the FTP server; returns the path type
CFTPServerPathType GetFTPServerPathType(const char* serverFirstReply, const char* serverSystem,
                                        const char* path);

// parses the system name from the server response to the SYST command stored in 'serverSystem'
// and stores it into 'sysName' (a buffer of at least 201 characters); if the system name cannot be
// obtained from this response, stores an empty string
void FTPGetServerSystem(const char* serverSystem, char* sysName);

// feature 528: a text buffer on the heap for a server path, a user part or a command (up to about
// 98 KB - never on the stack); starts empty, Get() is NULL when the memory is low
class CFTPHeapBuf
{
private:
    char* Buf;
    int BufSize;

    CFTPHeapBuf(const CFTPHeapBuf&) = delete;
    CFTPHeapBuf& operator=(const CFTPHeapBuf&) = delete;

public:
    explicit CFTPHeapBuf(int size);
    ~CFTPHeapBuf() { free(Buf); }

    char* Get() { return Buf; }
    int Size() const { return BufSize; }
};

// feature 528: copies the whole 'src' to 'dst', or stores "" and returns FALSE when it does not fit
// ('dstSize' 0 = nobody wants the text: TRUE)
BOOL FTPCopyWholeText(char* dst, int dstSize, const char* src);

// feature 528: a path for a message box or a log line: whole up to 1,199 bytes, else its beginning and
// its end with " ... " between, cut at whole characters. For shown texts only
#define FTP_SHOWNPATH_SIZE 1200
struct CFTPShownPath
{
    char Text[FTP_SHOWNPATH_SIZE];

    explicit CFTPShownPath(const char* path);
};

// feature 528: TRUE when the panel can return the server path 'path' of this connection: the whole
// "fsName:userPart" (the user part as CPluginFSInterface::MakeUserPart makes it) is at most 32,767
// UTF-16 units and fits FTP_USERPART_SIZE bytes; a path that does not fit must not become the current one
BOOL FTPServerPathFits(BOOL encryptedControlCon, const char* user, const char* host, int port, const char* path);

// shortens the FTP server path by the last directory/file (directory separators depend on the
// path type - 'type'), 'path' is an in/out buffer (min. size 'pathBufSize' bytes; note that with
// VMS paths it may be necessary to write more characters into 'path' than its length - if there is
// not enough space in 'path', FALSE is returned and 'path' stays); 'cutDir'
// (a buffer of at least 'cutDirBufSize') returns the last directory (the removed part;
// if the string does not fit into the buffer, it is "" - feature 528); if 'fileNameCouldBeCut'
// is not NULL, it returns TRUE when the removed part can be a file name; returns TRUE
// if shortening was performed (it was not a root path and 'type' is a known path type)
BOOL FTPCutDirectory(CFTPServerPathType type, char* path, int pathBufSize,
                     char* cutDir, int cutDirBufSize, BOOL* fileNameCouldBeCut);

// concatenates 'path' and 'name' (file/directory name - 'isDir' is FALSE/TRUE) into 'path',
// performing the concatenation according to the path type - 'type'; 'path' is a buffer of at
// least 'pathSize' characters; returns TRUE if 'name' fits into 'path'; if 'path' or 'name' is
// empty, no concatenation is performed (the path in 'path' may still be adjusted - truncated to
// the minimal length - e.g. "/pub/" + "" = "/pub")
BOOL FTPPathAppend(CFTPServerPathType type, char* path, int pathSize, const char* name, BOOL isDir);

// determines whether the FTP server path (not a user-part path) 'path' is valid and whether it is
// not a root path (detection is based on the path type - 'type'); returns TRUE if 'path' is valid
// and is not a root path
BOOL FTPIsValidAndNotRootPath(CFTPServerPathType type, const char* path);

// converts hex escape sequences (e.g. "%20" = " ") in the string 'txt' to ASCII characters
void FTPConvertHexEscapeSequences(char* txt);
// prepares the text 'txt' so that it survives the subsequent conversion of escape sequences to
// ASCII characters (e.g. "%20" = "%2520"); 'txtSize' is the size of the 'txt' buffer; returns
// FALSE if the buffer is too small for a successful conversion
BOOL FTPAddHexEscapeSequences(char* txt, int txtSize);

// splits the user-part path into individual components (user name, host, port, and path (without
// '/' or '\\' at the beginning)); inserts null terminators into the path string 'p' so each
// component becomes a null-terminated string; if 'firstCharOfPath' is not NULL and the FTP path
// contains a server path ('path' string), 'firstCharOfPath' receives the separator of that path
// ('/' or '\\'); it does not need to return all components ('user', 'host', 'port', and 'path' can
// be NULL); if a particular component cannot be obtained (the path might not contain it), the
// corresponding variable receives NULL; 'user', 'host', and 'port' are returned trimmed of
// whitespace on both sides; 'userLength' is zero if we do not know how long the user name is or if it
// does not contain "forbidden" characters, otherwise it is the expected length of the user name;
// path format: "//user:password@host:port/path" or just "user:password@host:port/path" (and
// "/path" can also be "\path") + "user:password@", ":password", and ":port" can be omitted
void FTPSplitPath(char* p, char** user, char** password, char** host, char** port,
                  char** path, char* firstCharOfPath, int userLength);

// feature 085: removes the password from an address typed into Quick Connect
// ("[ftp:|ftps:][//]user:password@host[:port][/path]", also "name://...") in
// place, for the copy kept in the Address history; returns TRUE when something
// was removed. Never used on the text a connection is made from.
BOOL FTPStripAddressPassword(char* address);

// returns the length of the username for use in the "userLength" parameters (FTPSplitPath,
// FTPFindPath, etc.); for an anonymous user and other usernames without special characters
// ('@', '/', '\\', ':') returns zero; 'user' can also be NULL
int FTPGetUserLength(const char* user);

// returns a pointer to the remote path in an FTP path (a pointer into the 'path' buffer); 'path'
// is in the format "//user:password@host:port/remotepath" or just
// "user:password@host:port/remotepath" ("user:password@", ":password", and ":port" can be
// omitted); 'userLength' is zero if we do not know how long the user name is or if it does not
// contain "forbidden" characters, otherwise it is the expected length of the user name; if the
// remote path is not found, returns a pointer to the end of the 'path' string
const char* FTPFindPath(const char* path, int userLength);

// based on the path type returns a pointer to the remote path in the path (a pointer into the
// 'path' buffer); used to skip/keep the leading slash/backslash in the path; 'path' is of the form
// "/remotepath" or "\remotepath" (the part of the path after the host in the user-part path); 'type' is
// the path type
const char* FTPGetLocalPath(const char* path, CFTPServerPathType type);

// compares two paths on the FTP server (not user-part paths), returns TRUE if they are the same;
// 'type' is the type of at least one of the paths
BOOL FTPIsTheSameServerPath(CFTPServerPathType type, const char* p1, const char* p2);

// determines whether 'prefix' is a prefix of 'path' - both paths are on the FTP server (not
// user-part paths), returns TRUE if it is a prefix; 'type' is the type of at least one of the
// paths; if 'mustBeSame' is TRUE, 'prefix' and 'path' must match, which is equivalent to
// FTPIsTheSameServerPath()
BOOL FTPIsPrefixOfServerPath(CFTPServerPathType type, const char* prefix, const char* path,
                             BOOL mustBeSame = FALSE);

// compares two user-part paths on FTP, returns TRUE if they are the same; if
// 'sameIfPath2IsRelative' is TRUE, returns TRUE even if 'p1' and 'p2' match only in user+host+port
// and 'p2' does not contain a path within the FTP server (e.g. "ftp://petr@localhost"); 'type' is
// 'userLength' is zero if we do not know how long the user name is or if it does not contain "forbidden"
// characters, otherwise it is the expected length of the user name
BOOL FTPIsTheSamePath(CFTPServerPathType type, const char* p1, const char* p2,
                      BOOL sameIfPath2IsRelative, int userLength);

// compares the roots of two user-part FTP paths, returns TRUE if they are the same;
// 'userLength' is zero if we do not know how long the user name is or if it does not contain "forbidden"
// characters, otherwise it is the expected length of the user name
BOOL FTPHasTheSameRootPath(const char* p1, const char* p2, int userLength);

// feature 410: how the roots of two user-part FTP paths relate - SAL_FTP_ROOT_SAME (what
// FTPHasTheSameRootPath calls the same), SAL_FTP_ROOT_OTHER_HOST (same user and port, another
// host name: maybe the same server, feature 341) or SAL_FTP_ROOT_OTHER (src/common/salftproot.h);
// 'userLength' as for FTPHasTheSameRootPath
int FTPRootPathMatch(const char* p1, const char* p2, int userLength);

// returns an error description
char* FTPGetErrorText(int err, char* buf, int bufSize);

// feature 134: a text of unknown encoding - a server reply, a FormatMessage text, a value
// stored by an older version - as UTF-8 in 'buf': valid UTF-8 (ASCII too) is kept, anything
// else is read through the system code page; a text that does not fit is cut at a whole
// character. 'text' and 'buf' must not overlap. For a piece that joins a UTF-8 sentence
// (LoadStrU8) - never for a text that is sent, stored or compared.
inline void FTPTextToU8(const char* text, char* buf, int bufSize)
{
    SplLegacyToU8(text != NULL ? text : "", buf, bufSize);
}

// feature 465: the three-digit attribute field (text[5]) read whole and terminated; TRUE when it holds
// exactly three bytes (the A read left 'text' unterminated under the UTF-8 code page)
inline BOOL FTPGetNumAttrText(HWND dlg, int ctrlID, char* text)
{
    BOOL whole;
    return SalGetDlgItemTextCp(dlg, ctrlID, text, 5, &whole) == 3 && whole;
}

// feature 134: a text that was cut by a byte limit and may be UTF-8 or code page: when it is
// UTF-8 with a torn last character, that character is dropped (otherwise the whole text would
// be read through the code page). A code-page text is left as it is - SplU8TrimTornTail alone
// would take its last accented letter.
inline void FTPTrimTornTailIfU8(char* text)
{
    char* copy = _strdup(text);
    if (copy == NULL)
        return;
    SplU8TrimTornTail(copy);
    if (strlen(copy) != strlen(text))
    {
        WCHAR* w = SplU8ToWAlloc(copy);
        if (w != NULL) // valid UTF-8 without the torn end: it was UTF-8
        {
            text[strlen(copy)] = 0;
            free(w);
        }
    }
    free(copy);
}

// feature 134: the text of a list-view cell for LVN_GETDISPINFOW: 'text' (valid UTF-8, else
// code page) as UTF-16 in 'out' of 'outSize' units, cut to fit at a whole character.
// SplU8ToW into the cell's buffer gives 0 also when the text does not FIT (the list view
// offers 260 units) - a long valid UTF-8 text was then read through the code page, every
// accented letter as two wrong ones.
inline void FTPCellTextToW(const char* text, WCHAR* out, int outSize)
{
    if (out == NULL || outSize <= 0)
        return;
    out[0] = 0;
    if (text == NULL)
        return;
    WCHAR* w = SplU8ToWAlloc(text);
    if (w != NULL)
    {
        int len = lstrlenW(w);
        int n = len < outSize - 1 ? len : outSize - 1;
        if (n < len && n > 0 && w[n - 1] >= 0xD800 && w[n - 1] <= 0xDBFF)
            n--; // not half of a surrogate pair
        memcpy(out, w, n * sizeof(WCHAR));
        out[n] = 0;
        free(w);
    }
    else // not valid UTF-8 (transitional): legacy code-page text
    {
        MultiByteToWideChar(CP_ACP, 0, text, -1, out, outSize);
        out[outSize - 1] = 0;
    }
}

// feature 134: FTPGetErrorText as UTF-8 (FTPGetErrorText itself stays code page - its other
// callers rely on that). Returns 'buf'.
inline char* FTPGetErrorTextU8(int err, char* buf, int bufSize)
{
    char acp[400];
    FTPGetErrorText(err, acp, sizeof(acp));
    FTPTextToU8(acp, buf, bufSize);
    return buf;
}

// feature 134: for a log message that _snprintf_s(buf, _TRUNCATE, ...) had to cut (it returned
// a negative number): the torn character at the end is dropped and the message gets its line
// end back - the log templates end with "\r\n" and the next message would join this one.
inline void FTPLogMsgCutKeepLineEnd(char* buf, int bufSize)
{
    if (buf == NULL || bufSize < 3)
        return;
    int len = (int)strlen(buf);
    if (len >= 2 && buf[len - 2] == '\r' && buf[len - 1] == '\n')
        return; // the cut text ends with a line end by chance
    while (len > 0 && (buf[len - 1] == '\r' || buf[len - 1] == '\n')) // half a line end, or a lone one
        len--;
    if (len > bufSize - 3)
        len = bufSize - 3;
    buf[len] = 0;
    SplU8TrimTornTail(buf);
    len = (int)strlen(buf);
    buf[len] = '\r';
    buf[len + 1] = '\n';
    buf[len + 2] = 0;
}

// feature 134: LB_ADDSTRING / LB_INSERTSTRING / CB_ADDSTRING / CB_INSERTSTRING ('msg') with a
// text that is UTF-8 (a typed name, GetTypeNameForUser) or code page (a LoadStr text, a value
// of an older version): sent wide, so the name is shown right in every language. The A message
// showed a UTF-8 name through the code page. Returns what the message returns.
inline LRESULT FTPSendListTextMsg(HWND ctrl, UINT msg, WPARAM wParam, const char* text)
{
    if (text == NULL)
        text = "";
    WCHAR* textW = SplDisplayTextToWAlloc(text);
    if (textW == NULL) // low memory
        return SendMessageA(ctrl, msg, wParam, (LPARAM)text);
    LRESULT res = SendMessageW(ctrl, msg, wParam, (LPARAM)textW);
    free(textW);
    return res;
}

// feature 131: copies 'src' to 'dst' ('dstSize' bytes) with every '%' doubled - for a text that
// is printed into a buffer which is then used as a printf FORMAT (the connect error texts with
// the host name): a '%' typed in a host name would be read there as a directive. A pair that
// does not fit is left out whole. Returns FALSE when the text was cut.
inline BOOL FTPDoublePercents(char* dst, int dstSize, const char* src)
{
    if (dstSize <= 0)
        return FALSE;
    char* d = dst;
    char* end = dst + dstSize - 1; // room for the terminator
    if (src != NULL)
    {
        while (*src != 0)
        {
            int need = *src == '%' ? 2 : 1;
            if (end - d < need)
                break;
            if (need == 2)
                *d++ = '%';
            *d++ = *src++;
        }
    }
    *d = 0;
    return src == NULL || *src == 0;
}

// feature 131: 'format' was cut by a bounded printf and will be used as a printf format: drops
// the '%' characters at its end, so that it cannot end in half a directive (a whole "%%" pair
// at the end is dropped with them, which only loses one shown '%')
inline void FTPDropCutFormatTail(char* format)
{
    char* s = format + strlen(format);
    while (s > format && *(s - 1) == '%')
        s--;
    *s = 0;
}

// returns, based on the path type, the character used to separate path components (subdirectories)
char FTPGetPathDelimiter(CFTPServerPathType pathType);

// only for the ftpsptIBMz_VM path type: obtains the root path from 'path';
// 'root'+'rootSize' is the output buffer; returns success
BOOL FTPGetIBMz_VMRootPath(char* root, int rootSize, const char* path);

// only for the ftpsptOS2 path type: obtains the root path from 'path';
// 'root'+'rootSize' is the output buffer; returns success
BOOL FTPGetOS2RootPath(char* root, int rootSize, const char* path);

// obtains the numeric value from the UNIX rights string 'rights'; returns the value in 'actAttr'
// (must not be NULL); if it finds rights that cannot be set using "site chmod" ('s', 't', etc.),
// it ORs the corresponding bits into 'attrDiff' (must not be NULL); returns TRUE for UNIX rights
// and FALSE otherwise (unknown rights string or e.g. UNIX ACL rights, such as "drwxrwxr-x+")
BOOL GetAttrsFromUNIXRights(DWORD* actAttr, DWORD* attrDiff, const char* rights);

// converts 'attrs' (numeric rights on UNIX) to a UNIX rights string (without the first letter)
// into the 'buf' buffer of size 'bufSize'
void GetUNIXRightsStr(char* buf, int bufSize, DWORD attrs);

// returns TRUE if 'rights' represents UNIX link rights; UNIX rights = must have 10 characters or 11
// if it ends with '+' (ACL rights); link rights format: 'lrw?rw?rw?' + instead of 'r' and 'w'
// there may be '-'
BOOL IsUNIXLink(const char* rights);

// same function as FTPGetErrorText, only ensures CRLF at the end of the string;
// NOTE: 'bufSize' must be greater than 2
void FTPGetErrorTextForLog(DWORD err, char* errBuf, int bufSize);

// detects whether the buffer 'readBytes' (with 'readBytesCount' valid bytes, starting at
// position 'readBytesOffset') already contains the complete response from the FTP server;
// returns TRUE on success: 'reply' (must not be NULL) receives a pointer to the start of the
// response, 'replySize' (must not be NULL) receives the response length, and 'replyCode'
// (if not NULL) receives the FTP reply code or -1 if the response has no code (does not start
// with a three-digit number); if the response is not complete yet, returns FALSE
BOOL FTPReadFTPReply(char* readBytes, int readBytesCount, int readBytesOffset,
                     char** reply, int* replySize, int* replyCode);

// parses the directory from the string 'reply' (for the rules, see RFC 959, FTP reply code "257");
// does not strictly require "257" at the beginning of the string (if necessary, handle this before calling);
// returns TRUE if the directory was parsed successfully
// can be called from any thread
// feature 288: 'srv' is the server that sent the reply (a path read in the code page is its
// evidence and its remembered text; NULL = none recorded)
struct CFTPServerEnc;
BOOL FTPGetDirectoryFromReply(const char* reply, int replySize, char* dirBuf, int dirBufSize,
                              CFTPServerEnc* srv);

// parses the IP address and port from the string 'reply' of length 'replySize' (-1 == use 'strlen(reply)')
// (returns them in 'ip' and 'port' (must not be NULL); for the rules, see RFC 959, FTP reply code 227);
// does not strictly require "227" at the beginning of the string (if necessary, handle this before calling);
// returns TRUE if the IP address and port were parsed successfully
// can be called from any thread
BOOL FTPGetIPAndPortFromReply(const char* reply, int replySize, DWORD* ip, unsigned short* port);

// parses the data size from the string 'reply' of length 'replySize' and stores it in 'size';
// returns TRUE on success; otherwise returns FALSE and 'size' is set to an arbitrary value
BOOL FTPGetDataSizeInfoFromSrvReply(CQuadWord& size, const char* reply, int replySize);

// creates a VMS directory name (adds ".DIR;1")
void FTPMakeVMSDirName(char* vmsDirNameBuf, int vmsDirNameBufSize, const char* dirName);

// checks whether there is an escape sequence before the character 'checkedChar' in the path
// 'pathBeginning' (e.g. "^." is '.', which VMS does not consider a path or extension separator,
// etc.); returns TRUE if there is an escape sequence before the character (i.e. the character has
// no special meaning)
BOOL FTPIsVMSEscapeSequence(const char* pathBeginning, const char* checkedChar);

// returns TRUE if the path 'path' of type 'type' ends with a path component delimiter
// (e.g. "/pub/dir/" or "PUB$DEVICE:[PUB.VMS.]")
BOOL FTPPathEndsWithDelimiter(CFTPServerPathType type, const char* path);

// shortens an IBM z/VM path on the FTP server by the last two components; 'path' is an in/out
// buffer (minimum size 'pathBufSize' bytes), and 'cutDir' (a buffer of at least
// 'cutDirBufSize' bytes) receives the last two components (the removed part; if the string
// does not fit into the buffer, it is truncated); returns TRUE if the path was shortened
BOOL FTPIBMz_VmCutTwoDirectories(char* path, int pathBufSize, char* cutDir, int cutDirBufSize);

// trims the file version number from an OpenVMS file name (e.g. "a.txt;1" -> "a.txt");
// 'name' is the name; 'nameLen' is the length of 'name' (-1 = length unknown, use strlen(name));
// returns TRUE if trimming occurred
BOOL FTPVMSCutFileVersion(char* name, int nameLen);

// returns TRUE if 'path' is a relative path on a path of type 'pathType';
// NOTE: e.g. "[pub]" on VMS or "/dir" on OS/2 are considered absolute paths for this function,
// even though they need to be completed to a full absolute path
// by calling FTPCompleteAbsolutePath
BOOL FTPIsPathRelative(CFTPServerPathType pathType, const char* path);

// returns the first subdirectory on a relative path and shortens that relative path by it;
// 'path' is a relative path on a path of type 'pathType'; 'cut' is a buffer for
// the removed first subdirectory of size 'cutBufSize'; returns TRUE if the
// trimming succeeded (after trimming the last subdirectory from the path 'path'
// contains an empty string); NOTE: does not handle file names (e.g. VMS: incorrectly
// splits "[.a]b.c;1" into "a", "b", and "c;1")
BOOL FTPCutFirstDirFromRelativePath(CFTPServerPathType pathType, char* path,
                                    char* cut, int cutBufSize);

// completes an absolute path to a full absolute path (for VMS the volume is added - e.g.
// "PUB$DEVICE:", for OS/2 the drive - e.g. "C:"); 'pathType' is the path type; 'path' is an
// absolute path; 'path' (a buffer of at least 'pathBufSize' characters) receives the full
// absolute path (feature 277: lack of space = FALSE, 'path' unchanged - it was cut); 'workPath'
// is the working full absolute path (from which the volume/drive is taken); returns success (even
// if 'path' is already a full absolute path on input - meaning there is nothing to do)
BOOL FTPCompleteAbsolutePath(CFTPServerPathType pathType, char* path, int pathBufSize,
                             const char* workPath);

// removes "." and ".." from the path 'path' of type 'pathType' (applies only to selected path
// types; for example on VMS this function does nothing); returns FALSE only if ".." cannot be
// removed (the path is invalid: e.g. "/..")
BOOL FTPRemovePointsFromPath(char* path, CFTPServerPathType pathType);

// returns TRUE if the file system with path type 'pathType' is case-sensitive (unix),
// otherwise it is case-insensitive (windows)
BOOL FTPIsCaseSensitive(CFTPServerPathType pathType);

// returns TRUE if this is an error response to the LIST command that only indicates the directory
// is empty (that is, it is not actually an error; unfortunately VMS and Z/VM report such
// non-errors this way)
BOOL FTPIsEmptyDirListErrReply(const char* listErrReply);

// returns TRUE if the name 'name' can be the name of a single file/directory ('isDir' is
// FALSE/TRUE) on the path 'path' of type 'pathType'; used only to prevent creating multiple
// subdirectories instead of just one (e.g. "a.b.c" on VMS creates three subdirectories);
// any syntax error in the name is reported only by the server
BOOL FTPMayBeValidNameComponent(const char* name, const char* path, BOOL isDir,
                                CFTPServerPathType pathType);

// for uploading to the server: adds the *.* or * mask to the target path (for later processing of
// the operation mask); 'pathType' is the path type; 'targetPath' is a buffer (of size
// 'targetPathBufSize') containing the target path on input (full, including fs-name)
// and the same path with the mask appended on output; 'noFilesSelected' is TRUE if no files should be uploaded
// (only directories are selected in the panel); returns FALSE when no mask was added: 'targetPath' stays
// (it does not fit - feature 528, or the path is not a valid one of its type)
BOOL FTPAddOperationMask(CFTPServerPathType pathType, char* targetPath, int targetPathBufSize,
                         BOOL noFilesSelected);

// generates a new name for the name 'originalName' (it is a file/directory if 'isDir' is
// FALSE/TRUE) on a path of type 'pathType'; 'phase' is the IN/OUT generation phase (0 = initial
// phase, returns -1 if there is no next phase, otherwise returns the number of the next phase -
// used for possible subsequent calls of this function); 'newName' is the buffer for the generated
// name (buffer size is MAX_PATH); 'index' is the IN/OUT name index within phase 'phase'
// (used for generating additional names in a single phase), zero on the first call within one
// phase; 'alreadyRenamedFile' is TRUE only if it is a file that has most likely
// already been renamed (we ensure "name (2)"->"name (3)" instead of ->"name (2) (2)")
void FTPGenerateNewName(int* phase, char* newName, int* index, const char* originalName,
                        CFTPServerPathType pathType, BOOL isDir, BOOL alreadyRenamedFile);

// for AS/400: if the name is in the form "???1.file/???2.mbr" (both names ???1 and ???2 are the
// same), copies "???2.mbr" into 'mbrName' (a buffer of 'mbrNameSize' bytes), otherwise copies
// "???1.???2.mbr" (or the whole name when it has neither form); feature 277: FALSE (mbrName =
// "") when the result does not fit - it was cut (a target name of another file); the result is
// never longer than 'name'
BOOL FTPAS400CutFileNamePart(char* mbrName, int mbrNameSize, const char* name);

// for AS/400: if the name is in the form "???.mbr", rewrites 'name' (a buffer of size at least
// 2*MAX_PATH) to "???.file/???.mbr" (both names ??? are the same); if the name is in the form
// "???1.???2.mbr", writes "???1.file.???2.mbr" into 'name'
void FTPAS400AddFileNamePart(char* name);

//*****************************************************************************
//
// interface 104: UTF-8 helpers (see splunicode.h and doc\plugin-vnext-migration.md)
//
// Local-disk boundary: every char* path crossing the Salamander plugin
// interface is UTF-8 now, so the raw A file APIs (which use the system ANSI
// code page) would open the wrong - or no - file. These wrappers convert the
// UTF-8 path to an extended-length ("\\?\") wide path and call the W API. The
// handle-returning wrappers register with the plugin HANDLES tracker exactly
// like the original HANDLES_Q(CreateFile(...)) did, so the matching
// HANDLES(CloseHandle(...)) / HANDLES(FindClose(...)) stay balanced.
//

HANDLE FTPCreateFileU8(const char* fileName, DWORD desiredAccess, DWORD shareMode,
                       LPSECURITY_ATTRIBUTES securityAttributes, DWORD creationDisposition,
                       DWORD flagsAndAttributes, HANDLE templateFile);
BOOL FTPDeleteFileU8(const char* fileName);
BOOL FTPSetFileAttributesU8(const char* fileName, DWORD attributes);
BOOL FTPCreateDirectoryU8(const char* pathName, LPSECURITY_ATTRIBUTES securityAttributes);
BOOL FTPRemoveDirectoryU8(const char* pathName);
// enumeration: names come back wide in data->cFileName (transcode via SplWToU8);
// close the returned handle with HANDLES(FindClose(...))
HANDLE FTPFindFirstFileU8(const char* pathName, WIN32_FIND_DATAW* data);

//
// Protocol boundary (server names <-> UTF-8): the FTP plugin carries no
// per-server charset setting, so names are converted heuristically and
// symmetrically. Pure ASCII takes neither branch and is byte-for-byte
// unchanged (the common case keeps the previous behavior exactly). Feature 288:
// the heuristic learns each server's encoding from its listings (CFTPServerEnc).
//

// feature 288: the encoding state of one FTP server (host without ASCII case, port, user with
// anonymous = none - salftpsrvenc.h): the evidence its listings / "257" replies gave and the
// texts they gave in the code page. Lives until the plug-in's release, so a pointer from
// FTPGetServerEnc stays valid; NULL (no host, low memory, more than 1,000 servers) = unknown.
struct CFTPServerEnc;
CFTPServerEnc* FTPGetServerEnc(const char* host, unsigned short port, const char* user);

// feature 288: the server whose listing this thread parses (FTPListingFieldToU8 records its
// evidence there); set around a parse loop, nests. NULL = no server (the server-type test
// dialog): the texts are decoded the same way, nothing is recorded.
class CFTPListingServerScope
{
protected:
    CFTPServerEnc* Prev;

public:
    CFTPListingServerScope(CFTPServerEnc* srv);
    ~CFTPListingServerScope();
};

// Decode 'len' bytes of a raw listing field (in the server's encoding) into a
// newly SalamanderGeneral->Alloc'd, null-terminated UTF-8 string. Valid UTF-8
// (incl. ASCII) is kept verbatim (covers ASCII and UTF-8 servers); other bytes
// are read in the system ANSI code page (legacy servers). Returns NULL on
// allocation failure; free the result with SalamanderGeneral->Free.
// Feature 288: the evidence goes to the server of CFTPListingServerScope; only a name field
// ('nameField') changes the server's state (every field's code-page text is remembered, 224).
char* FTPListingFieldToU8(const char* beg, int len, BOOL nameField);

// Feature 384: the value of a column a listing rule extends (add_string_to_column) when the
// column's listing bytes are not known (SALFTPJOIN_BUILD_DECODED_PARTS - the parser joins the
// bytes and decodes them once when it has them) - 'headU8' ('headLen' bytes) is the column's
// decoded UTF-8 value, 'part' ('partLen' bytes) the appended part of kind 'partKind'
// (SALFTPJOIN_xxx, salftpsrvenc.h): raw listing bytes and the rule's literal are decoded alone as
// a listing field (no state evidence), another column's value is appended as it is - the head is
// never decoded again. The joined value is remembered as a code-page name of the server of
// CFTPListingServerScope when a part came from the code page (SalFtpJoinedFieldIsCodePageName).
// Returns a SalamanderGeneral->Alloc'd, NUL-terminated string, NULL on low memory.
char* FTPListingJoinFieldU8(const char* headU8, int headLen, const char* part, int partLen, int partKind);

// Encode a UTF-8 name/path into the bytes the FTP server 'srv' expects (inverse of
// FTPListingFieldToU8). ASCII passes through; the code page when it can hold the name
// and the name is one 'srv' gave in it (also a component or a leading part, 224) or
// 'srv' speaks only the code page (288, SalFtpNameGoesInCodePage) - exactly, never a
// best-fit look-alike (SalFtpWToCodePageExact); else the UTF-8 bytes are sent verbatim
// and remembered as sent to 'srv' (a listing echoing them is no UTF-8 evidence). 'buf' (size 'bufSize') receives the result; returns 'buf',
// or the original 'u8' when no conversion is needed or on failure.
const char* FTPU8NameToServer(const char* u8, char* buf, int bufSize, CFTPServerEnc* srv);
// feature 224 / 288: frees the servers' states and remembered names (at the plug-in's release)
void FTPFreeServerEncodings();

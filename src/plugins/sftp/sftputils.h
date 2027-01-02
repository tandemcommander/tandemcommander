// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

// ****************************************************************************
// sftputils - protocol-agnostic helpers: Unix mode formatting, path handling,
// UTF-8 sanitation. Kept free of the SSH library so the pure-logic parts
// can be exercised by the dev test harness (test\harness.cpp).
// ****************************************************************************

// POSIX mode bit masks (independent of the host <sys/stat.h>, which is not
// available in a pure-WinAPI build).
#define SFTP_S_IFMT 0170000
#define SFTP_S_IFSOCK 0140000
#define SFTP_S_IFLNK 0120000
#define SFTP_S_IFREG 0100000
#define SFTP_S_IFBLK 0060000
#define SFTP_S_IFDIR 0040000
#define SFTP_S_IFCHR 0020000
#define SFTP_S_IFIFO 0010000
#define SFTP_S_ISUID 0004000
#define SFTP_S_ISGID 0002000
#define SFTP_S_ISVTX 0001000

#define SFTP_S_ISDIR(m) (((m) & SFTP_S_IFMT) == SFTP_S_IFDIR)
#define SFTP_S_ISLNK(m) (((m) & SFTP_S_IFMT) == SFTP_S_IFLNK)
#define SFTP_S_ISREG(m) (((m) & SFTP_S_IFMT) == SFTP_S_IFREG)

// Formats a Unix mode into the classic symbolic 10-character string, e.g.
// "drwxr-xr-x", "-rwsr-xr-t". 'buf' must hold at least 11 bytes. Returns 'buf'.
char* FormatUnixRights(unsigned long mode, char* buf);

// Formats the permission bits (low 12 bits incl. setuid/setgid/sticky) as an
// octal string, e.g. "0755", "4755". 'buf' must hold at least 8 bytes.
char* FormatOctalMode(unsigned long mode, char* buf);

// Parses an octal string ("755", "0644", "4755") into permission bits. Returns
// TRUE and stores the value (only the low 12 bits) in *mode on success.
BOOL ParseOctalMode(const char* text, unsigned long* mode);

// Returns the entry-type character for a Unix mode ('-', 'd', 'l', 'b', 'c',
// 'p', 's', '?').
char UnixTypeChar(unsigned long mode);

// Synthesizes Windows FILE_ATTRIBUTE_* flags from a Unix mode and name so the
// classic Attributes column and hidden-file handling stay meaningful:
//   READONLY when the owner has no write bit, HIDDEN for dotfiles,
//   DIRECTORY for directory modes.
DWORD SynthesizeWinAttributes(unsigned long mode, const char* name);

// Converts a Unix mtime (seconds since 1970-01-01 UTC) to a FILETIME (UTC).
void UnixTimeToFileTime(__int64 unixSeconds, FILETIME* ft);

// Converts a FILETIME (UTC) to a Unix mtime (seconds since 1970-01-01 UTC).
__int64 FileTimeToUnixTime(const FILETIME* ft);

// Returns TRUE if 'name' is "." or "..".
BOOL IsDotOrDotDot(const char* name);

// Validates that a byte string is well-formed UTF-8. Returns TRUE if valid.
BOOL IsValidUTF8(const char* s, int len);

// Copies 'src' into 'dst' (size 'dstSize'), replacing bytes that break UTF-8
// well-formedness with '?', so an invalid remote name never corrupts the panel
// yet stays visibly distinct. Returns 'dst'.
char* SanitizeUTF8(const char* src, char* dst, int dstSize);

// Joins a POSIX directory and a name into 'dst' (size 'dstSize') using '/'.
// Handles the root ("/") and missing trailing slash. Returns 'dst'.
// feature 131: a result that does not fit is NOT cut - 'dst' is then empty and the
// function returns NULL; the caller refuses the operation (a shortened path names
// another file or directory). Every caller checks the result (feature 131).
char* PosixPathAppend(const char* dir, const char* name, char* dst, int dstSize);

// feature 131: joins a Windows directory and a name (or a "*" mask) into 'dst' using
// '\\' (none is added when 'dir' already ends with one). Returns FALSE and leaves
// 'dst' empty when the result does not fit - never a cut path.
BOOL LocalPathAppend(const char* dir, const char* name, char* dst, int dstSize);

// feature 528: the longest remote path (bytes) the plug-in asks a server about. A server has to take
// messages of 34,000 bytes and may end the session on a longer one. A
// longer path is refused before anything is sent (also two paths of a rename together).
#define SFTP_REMOTE_PATH_MAX 32500

// feature 528: one path of any length on the heap, exactly as long as it is. The functions
// return FALSE - and the text is then empty - when the path is over its limit (remote:
// SFTP_REMOTE_PATH_MAX, local: SFTP_LOCAL_PATH_MAX) or memory is low; a path is never cut.
// 'dir' / 'name' may be the text of the object itself.
#define SFTP_LOCAL_PATH_MAX (3 * 32767)
class CSFTPPath
{
public:
    CSFTPPath() { Text = NULL; }
    ~CSFTPPath() { free(Text); }
    const char* Get() const { return Text != NULL ? Text : ""; }
    char* Edit() { return Text; } // for shortening in place; NULL after a failure
    void Clear() { Take(NULL); }
    BOOL Copy(const char* text);       // whole, any length
    char* Reserve(size_t size);        // an empty buffer of 'size' bytes (at least 2), NULL = low memory
    BOOL JoinRemote(const char* dir, const char* name); // PosixPathAppend
    BOOL JoinLocal(const char* dir, const char* name);  // LocalPathAppend
    BOOL TempOf(const char* targetPath, unsigned long random); // SftpTempPath

private:
    void Take(char* text)
    {
        free(Text);
        Text = text;
    }
    CSFTPPath(const CSFTPPath&);
    CSFTPPath& operator=(const CSFTPPath&);
    char* Text;
};

// feature 131: the English name of an SFTP status code (SSH_FX_*) for the "SFTP error %d: %s" reason; ASCII, never NULL.
int SftpStatusIndex(unsigned long code);

// feature 133: what the result of one CSshLink::ReadDir call means for a listing.
// Only "end" completes it: an error in the middle (a name that does not fit the buffer, a
// broken connection, a status of the server) used to be taken for the end of the directory,
// and a part of the directory was then shown, copied and counted as the whole of it.
enum CSftpReadDirStep
{
    rdsEntry, // rc > 0: a name
    rdsEnd,   // rc == 0: the server said "no more entries"
    rdsError, // rc < 0: the listing is NOT complete
};
CSftpReadDirStep SftpReadDirStep(int rc);

// feature 138: may the source of a moved file be removed from the server? Only on facts: the
// transfer ended without an error, the local file's size is known, the size the server
// reports for the source (asked again after the transfer) is known, and the two are equal.
// Anything unknown = no (the source stays; a move fails closed).
BOOL SftpMoveMayRemove(BOOL transferred, BOOL localSizeKnown, unsigned __int64 localSize,
                       BOOL remoteSizeKnown, unsigned __int64 remoteSize);

// feature 577: is 'there' another file than 'made'? Only when the disk tells it: an identity that is not known is no difference.
// On FAT the number belongs to the place in the folder, which a new file can get: there size and date decide too
// (a date of 0 in 'made' is not compared).
struct CSalFileIdentity; // salsamefile.h
BOOL SftpIsOtherFile(const CSalFileIdentity& made, const CSalFileIdentity& there);

// feature 578: what the user has answered about existing files, for one operation. "All" holds for the ordinary files and for
// the kind it was given for: a file of the server that its owner made read-only, or one the server tells nothing about, is
// asked about once more. "Skip All" is the last word: no existing file is replaced after it, whatever was answered before.
enum CSftpOverwriteMode
{
    ovAsk = 0,
    ovAll = 1,
    ovSkipAll = 2,
};

enum CSftpTargetKind
{
    tkPlain = 0,
    tkReadOnly = 1, // its owner may not write it
    tkUnknown = 2,  // the server does not tell its rights
    tkCount = 3
};

class CSftpOverwriteAnswers
{
public:
    CSftpOverwriteAnswers() { SetAll(ovAsk); }
    CSftpOverwriteMode Get(CSftpTargetKind kind) const { return Modes[kind]; }
    void All(CSftpTargetKind kind) { Modes[tkPlain] = Modes[kind] = ovAll; }
    void SkipAll() { SetAll(ovSkipAll); }

private:
    void SetAll(CSftpOverwriteMode mode)
    {
        for (int i = 0; i < tkCount; i++)
            Modes[i] = mode;
    }
    CSftpOverwriteMode Modes[tkCount];
};

// feature 578: 'name' with its letters in one form: an accented letter can be written as one character or as two, and some
// servers (macOS) take both for the same name. NULL = low memory; free() it
char* SftpNameKeyAlloc(const char* name);

// feature 573: has a download that the server ended with "end of file" brought the whole file? 'arrived' bytes are here,
// 'listedSize' is what the listing said; fewer are enough only when the server, asked again, now says so too (the file
// became shorter, or the listing told the length of a link). Not known = no.
BOOL SftpDownloadWhole(unsigned __int64 arrived, unsigned __int64 listedSize, BOOL sizeNowKnown, unsigned __int64 sizeNow);

// feature 575: a file that has no end on the server would fill the disk: more than this is not read. Far above what a real
// one grows meanwhile. 'size' is what the server told, if it did.
unsigned __int64 SftpMostOfFile(BOOL sizeKnown, unsigned __int64 size);

// feature 139: the path of a temporary file in the SAME directory as 'targetPath' (so that the
// last step of an upload is a rename inside one directory): the last component is replaced by
// ".tcpart-XXXXXXXX" (8 lower-case hex digits of 'random'). The name does not depend on the
// target's name - a name of 255 bytes with a suffix would pass the server's name limit.
// Returns FALSE and an empty 'buf' when the result does not fit - never a cut path.
BOOL SftpTempPath(const char* targetPath, unsigned long random, char* buf, int bufSize);

// feature 139: is an upload complete? Only on facts: the server reports a size for the file
// that was written, it equals the number of bytes sent, and that equals the size the local
// file had when it was opened. Anything unknown = no (the old file is not replaced, a moved
// source is not removed).
BOOL SftpUploadConfirmed(BOOL remoteSizeKnown, unsigned __int64 remoteSize, unsigned __int64 bytesSent,
                         unsigned __int64 localSize);

// feature 258: how an upload is confirmed. 'remoteSizeKnown' / 'remoteSize' as above;
// 'sizeRefused': the server answered the size request with a refusal for want of a right
// (an upload-only folder) on a live session. Then the server's acknowledgments are the
// confirmation: every write was answered with success ('bytesSent' counts acknowledged bytes)
// and they cover the whole local file; the caller has seen the close confirmed.
enum CSftpUploadConfirm
{
    ucNo,     // not confirmed: the old file is not replaced, a moved source is not removed
    ucBySize, // the server reports the size and it is right (SftpUploadConfirmed)
    ucByAcks, // the server will not report it; every byte was acknowledged
};
CSftpUploadConfirm SftpUploadConfirmation(BOOL remoteSizeKnown, unsigned __int64 remoteSize, BOOL sizeRefused,
                                          unsigned __int64 bytesSent, unsigned __int64 localSize);

// feature 258: the server refused to say what holds the target's name for want of a right, on a
// live session - an upload-only ("drop") folder: the file may only be CREATED there, never
// opened over something of that name. Any other failure (no status, another status, the
// session dead) is no answer at all.
BOOL SftpTargetStatRefused(BOOL connected, unsigned long status);

// feature 279: a folder of an upload is "unconfirmed" - it may be there from an earlier upload,
// but the server will not show it: its creation was refused with a status that allows "a name is
// there" (FAILURE - what OpenSSH answers for an existing name - or FILE_ALREADY_EXISTS) on a live
// session, AND the following stat was refused for want of a right (SftpTargetStatRefused). Its
// items are tried; a Move removes it only when the server confirmed something of it. Any other
// pair (the creation refused for a right, no space, no status at all, ...) is no folder.
BOOL SftpUnconfirmedDir(BOOL mkdirConnected, unsigned long mkdirStatus, BOOL statConnected, unsigned long statStatus);

// feature 279: an item of an unconfirmed folder with nothing confirmed yet could not be created
// because the folder is not there ("no such file / path" on a live session): the folder ends at
// once, with one box naming it (not one per item). After a confirmed item the folder is known to
// be there and every refusal is the item's own.
BOOL SftpEndsUnconfirmedDir(BOOL connected, unsigned long status, int confirmed);

// feature 279: the end of an unconfirmed folder ('confirmed': its items the server confirmed;
// 'noFolder': SftpEndsUnconfirmedDir stopped it)
enum CSftpUnconfirmedDirVerdict
{
    udConfirmed,        // something of it arrived: the folder is there (a Move removes it when every item was moved)
    udNothingConfirmed, // nothing of it was confirmed: it fails with one box, the local folder stays
    udNotThere,         // an item could not be created in it - it is not there: one box, the local folder stays
};
CSftpUnconfirmedDirVerdict SftpUnconfirmedDirVerdict(int confirmed, BOOL noFolder);

// feature 258: is 'path' the path of an upload's temporary file, as SftpTempPath makes it - its
// last component is exactly ".tcpart-" and 8 lower-case hex digits? (Checked before such a file
// is offered for deletion.)
BOOL SftpIsUploadTempPath(const char* path);

// feature 139: the server's status (SSH_FX_*) says "nothing of that name" - the only answer
// of an lstat after which a writer may take the name for free.
BOOL SftpStatusIsNotFound(unsigned long status);

// feature 139: the server refused for want of a right (permission denied, write protected).
BOOL SftpStatusIsPermission(unsigned long status);

// feature 139: the temporary file of an upload could not be created - what next?
// 'connected': the session is still alive; 'status': the server's status, 0 = it sent none
// (timeout, transport - a later open on the same session must not follow: the library would
// resume the unanswered request and hand back the temporary file's handle).
enum CSftpTempOpenNext
{
    tonFail,      // the item fails, the target is not touched
    tonRetryName, // a file of that name exists: once more with another random name
    tonInPlace,   // no right to create a file there (or no exclusive create): write in place, as before 139
};
CSftpTempOpenNext SftpTempOpenFailureNext(BOOL connected, unsigned long status);

// feature 139: does the new file's owner or group differ from the replaced file's? Only when
// the server reported both pairs; an unknown pair is not a difference.
BOOL SftpOwnerDiffers(BOOL oldKnown, unsigned long oldUid, unsigned long oldGid,
                      BOOL newKnown, unsigned long newUid, unsigned long newGid);

// feature 139: must the permission bits of the new (still empty) file be set to the replaced
// file's? Only the 12 permission bits count, not the type bits. Nothing to keep when the old
// bits are not known; bits the server did not report for the new file count as different.
BOOL SftpModeDiffers(BOOL oldKnown, unsigned long oldMode, BOOL newKnown, unsigned long newMode);

// feature 139: is a local directory with these attributes and this reparse tag (FindFirstFile's
// dwReserved0) a LINK to another place - a junction, a directory symbolic link, a mounted
// volume (the name-surrogate tags)? Such a directory is not entered by an upload. Any other
// reparse tag (cloud files: every OneDrive folder carries one) is an ordinary directory.
BOOL SftpLocalDirIsLink(DWORD attributes, DWORD reparseTag);

// feature 140: what a download is asked to read, by the mode the server reports for the path
// (links followed). Only "special" is refused: reading a device or a FIFO never ends, or the
// open never returns. Unknown (no mode, or no type bits) is read as before.
enum CSftpDownloadKind
{
    sdkRegular,
    sdkDirectory,
    sdkLink,    // (only when the link itself was asked about)
    sdkSpecial, // character device, block device, FIFO, socket
    sdkUnknown, // the server reported no mode, or one without type bits (or with unknown ones)
};
CSftpDownloadKind SftpDownloadKind(BOOL hasMode, unsigned long mode);

// feature 133: a message made of a template with one or two "%s" and its texts, in a buffer of
// exactly the size needed (malloc; NULL = low memory). The messages were composed in 1,200
// bytes: with a long path the path was cut and the reason behind it was lost. 'b' may be
// NULL (taken as ""); a template with one "%s" ignores it.
char* SftpFormatMsgAlloc(const char* fmt, const char* a, const char* b);

// Returns a pointer to the last path component of a POSIX path.
const char* PosixBaseName(const char* path);

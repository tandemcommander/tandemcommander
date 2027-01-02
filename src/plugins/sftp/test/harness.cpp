// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later
//
// Dev-only unit test harness for the SFTP plugin's pure-logic helpers.
// Not shipped, not part of salamand.sln / plugins.cfg. Build & run:
//   see test\build_and_run.cmd  (compiles sftputils.cpp standalone).
// Exits non-zero on the first failed assertion.

#include <winsock2.h>
#include <windows.h>
#include <stdio.h>
#include "sftputils.h"
#include "../../common/salsamefile.h"
#include "keyload.h"
#include "precomp.h" // the resource ids

static int g_fail = 0;
static int g_pass = 0;

#define CHECK(cond) \
    do \
    { \
        if (cond) \
        { \
            g_pass++; \
        } \
        else \
        { \
            g_fail++; \
            printf("FAIL: %s (line %d)\n", #cond, __LINE__); \
        } \
    } while (0)

#define CHECK_STR(a, b) \
    do \
    { \
        if (strcmp((a), (b)) == 0) \
        { \
            g_pass++; \
        } \
        else \
        { \
            g_fail++; \
            printf("FAIL: \"%s\" != \"%s\" (line %d)\n", (a), (b), __LINE__); \
        } \
    } while (0)

static void TestRights()
{
    char buf[16];
    CHECK_STR(FormatUnixRights(SFTP_S_IFDIR | 0755, buf), "drwxr-xr-x");
    CHECK_STR(FormatUnixRights(SFTP_S_IFREG | 0644, buf), "-rw-r--r--");
    CHECK_STR(FormatUnixRights(SFTP_S_IFLNK | 0777, buf), "lrwxrwxrwx");
    CHECK_STR(FormatUnixRights(SFTP_S_IFREG | SFTP_S_ISUID | 0755, buf), "-rwsr-xr-x");
    CHECK_STR(FormatUnixRights(SFTP_S_IFDIR | SFTP_S_ISVTX | 0777, buf), "drwxrwxrwt");
    // setgid without group-execute -> capital S
    CHECK_STR(FormatUnixRights(SFTP_S_IFREG | SFTP_S_ISGID | 0644, buf), "-rw-r-Sr--");
    // sticky without other-execute -> capital T
    CHECK_STR(FormatUnixRights(SFTP_S_IFDIR | SFTP_S_ISVTX | 0770, buf), "drwxrwx--T");
    // block/char/fifo/socket type chars
    CHECK_STR(FormatUnixRights(SFTP_S_IFBLK | 0660, buf), "brw-rw----");
    CHECK_STR(FormatUnixRights(SFTP_S_IFCHR | 0666, buf), "crw-rw-rw-");
    // permission-only mode (server omitted the type bits) -> regular-file dash
    CHECK_STR(FormatUnixRights(0644, buf), "-rw-r--r--");
}

static void TestOctal()
{
    char buf[8];
    CHECK_STR(FormatOctalMode(0755, buf), "0755");
    CHECK_STR(FormatOctalMode(SFTP_S_ISUID | 0755, buf), "4755");
    CHECK_STR(FormatOctalMode(SFTP_S_IFREG | 0644, buf), "0644"); // type bits masked off

    unsigned long m = 0;
    CHECK(ParseOctalMode("755", &m) && m == 0755);
    CHECK(ParseOctalMode("0644", &m) && m == 0644);
    CHECK(ParseOctalMode("4755", &m) && m == (unsigned long)(SFTP_S_ISUID | 0755));
    CHECK(ParseOctalMode("  700  ", &m) && m == 0700);
    CHECK(!ParseOctalMode("abc", &m));
    CHECK(!ParseOctalMode("789", &m)); // 8,9 not octal
    CHECK(!ParseOctalMode("", &m));
}

static void TestUtf8()
{
    CHECK(IsValidUTF8("hello", 5));
    CHECK(IsValidUTF8("\xC3\xA9", 2));     // e-acute
    CHECK(IsValidUTF8("\xE6\x97\xA5", 3)); // CJK
    CHECK(!IsValidUTF8("\xFF", 1));        // invalid lead byte
    CHECK(!IsValidUTF8("\xC3", 1));        // truncated 2-byte
    CHECK(!IsValidUTF8("\xC0\x80", 2));    // overlong NUL

    char buf[64];
    CHECK_STR(SanitizeUTF8("clean", buf, sizeof(buf)), "clean");
    CHECK_STR(SanitizeUTF8("\xC3\xA9.txt", buf, sizeof(buf)), "\xC3\xA9.txt"); // valid preserved
    // invalid byte becomes a single '?'
    SanitizeUTF8("a\xFF"
                 "b",
                 buf, sizeof(buf));
    CHECK_STR(buf, "a?b");
}

static void TestPaths()
{
    char buf[256];
    CHECK_STR(PosixPathAppend("/home/user", "file.txt", buf, sizeof(buf)), "/home/user/file.txt");
    CHECK_STR(PosixPathAppend("/", "etc", buf, sizeof(buf)), "/etc");
    CHECK_STR(PosixPathAppend("/a/", "b", buf, sizeof(buf)), "/a/b");
    CHECK_STR(PosixPathAppend("", "x", buf, sizeof(buf)), "/x");

    // feature 131: a result that does not fit is refused (NULL, empty buffer), never cut
    char tiny[8];
    CHECK(PosixPathAppend("/abc", "de", tiny, sizeof(tiny)) != NULL && strcmp(tiny, "/abc/de") == 0); // 7 + NUL: fits exactly
    tiny[0] = 'z';
    CHECK(PosixPathAppend("/abc", "def", tiny, sizeof(tiny)) == NULL && tiny[0] == 0); // one byte too long
    CHECK(PosixPathAppend("/", "1234567", tiny, sizeof(tiny)) == NULL && tiny[0] == 0);
    CHECK(PosixPathAppend("/", "123456", tiny, sizeof(tiny)) != NULL && strcmp(tiny, "/123456") == 0);
    CHECK(PosixPathAppend("/abcde/", "f", tiny, sizeof(tiny)) == NULL); // the slash is not doubled, still too long
    CHECK(PosixPathAppend("/abcd/", "f", tiny, sizeof(tiny)) != NULL && strcmp(tiny, "/abcd/f") == 0);
    CHECK(PosixPathAppend("/a", "b", tiny, 0) == NULL);

    CHECK(LocalPathAppend("C:\\a", "b", tiny, sizeof(tiny)) && strcmp(tiny, "C:\\a\\b") == 0);
    CHECK(LocalPathAppend("C:\\", "abcd", tiny, sizeof(tiny)) && strcmp(tiny, "C:\\abcd") == 0); // no doubled backslash
    CHECK(LocalPathAppend("C:\\ab", "*", tiny, sizeof(tiny)) && strcmp(tiny, "C:\\ab\\*") == 0);
    tiny[0] = 'z';
    CHECK(!LocalPathAppend("C:\\abc", "*", tiny, sizeof(tiny)) && tiny[0] == 0); // the mask would be cut off
    CHECK(!LocalPathAppend("C:\\a", "bcd", tiny, sizeof(tiny)) && tiny[0] == 0);
    CHECK(!LocalPathAppend("C:\\a", "b", tiny, 0));

    CHECK(SftpStatusIndex(2) == 2);
    CHECK(SftpStatusIndex(3) == 3);
    CHECK(SftpStatusIndex(4) == 4);
    CHECK(SftpStatusIndex(21) == 21);
    CHECK(SftpStatusIndex(22) == 22); // "Unknown status"
    CHECK(SftpStatusIndex(0xFFFFFFFFUL) == 22);

    // feature 138: the source of a moved file is removed only on facts
    CHECK(SftpMoveMayRemove(TRUE, TRUE, 1234, TRUE, 1234));
    CHECK(SftpMoveMayRemove(TRUE, TRUE, 0, TRUE, 0)); // an empty file is complete
    CHECK(!SftpMoveMayRemove(FALSE, TRUE, 1234, TRUE, 1234)); // the transfer failed or was skipped
    CHECK(!SftpMoveMayRemove(TRUE, FALSE, 1234, TRUE, 1234)); // the local file cannot be read
    CHECK(!SftpMoveMayRemove(TRUE, TRUE, 1234, FALSE, 1234)); // the server does not say the size
    CHECK(!SftpMoveMayRemove(TRUE, TRUE, 1233, TRUE, 1234));  // the copy is shorter
    CHECK(!SftpMoveMayRemove(TRUE, TRUE, 1235, TRUE, 1234));  // ... or longer (the source changed)
    CHECK(!SftpMoveMayRemove(TRUE, TRUE, 0x100000000ull, TRUE, 0)); // no 32-bit comparison
    CHECK(SftpMoveMayRemove(TRUE, TRUE, 0x1FFFFFFFFull, TRUE, 0x1FFFFFFFFull));
    CHECK(!SftpMoveMayRemove(TRUE, FALSE, 0, FALSE, 0));

    // feature 577: another file in the place of a downloaded one, only where the disk tells it
    CSalFileIdentity made = {TRUE, TRUE}, there;
    made.Vsn32 = 7;
    made.Index64 = 42;
    made.Size = 1234;
    made.MTime.dwHighDateTime = 31000000;
    CHECK(!SftpIsOtherFile(made, made));
    there = made;
    there.Index64 = 43;
    CHECK(SftpIsOtherFile(made, there));
    there.Index64 = 0; // no number: not known
    CHECK(!SftpIsOtherFile(made, there));
    memset(&there, 0, sizeof(there)); // could not be read
    CHECK(!SftpIsOtherFile(made, there));
    CHECK(!SftpIsOtherFile(there, made));
    there = made;
    there.Size = 1235; // the same number is the same file on NTFS ...
    CHECK(!SftpIsOtherFile(made, there));
    there.WeakIds = TRUE; // ... and the same place in the folder on FAT
    CHECK(SftpIsOtherFile(made, there));
    there.Size = 1234;
    CHECK(!SftpIsOtherFile(made, there));
    there.MTime.dwLowDateTime = 20000000; // 2 s: the steps of FAT
    CHECK(!SftpIsOtherFile(made, there));
    there.MTime.dwLowDateTime = 30000000;
    CHECK(SftpIsOtherFile(made, there));
    CHECK(!SftpIsOtherFile(there, made)); // ('there' decides whether the disk is a FAT one)
    memset(&made.MTime, 0, sizeof(made.MTime)); // its date was not set
    CHECK(!SftpIsOtherFile(made, there));

    // feature 578: what an answer about an existing file holds for
    {
        CSftpOverwriteAnswers o;
        CHECK(o.Get(tkPlain) == ovAsk && o.Get(tkReadOnly) == ovAsk && o.Get(tkUnknown) == ovAsk);
        o.All(tkPlain);
        CHECK(o.Get(tkPlain) == ovAll && o.Get(tkReadOnly) == ovAsk && o.Get(tkUnknown) == ovAsk);
        o.All(tkReadOnly);
        CHECK(o.Get(tkPlain) == ovAll && o.Get(tkReadOnly) == ovAll && o.Get(tkUnknown) == ovAsk);
        o.SkipAll(); // the last word
        CHECK(o.Get(tkPlain) == ovSkipAll && o.Get(tkReadOnly) == ovSkipAll && o.Get(tkUnknown) == ovSkipAll);
    }
    {
        CSftpOverwriteAnswers o;
        o.All(tkUnknown); // a link that leads nowhere came first: it says nothing about the read-only files
        CHECK(o.Get(tkPlain) == ovAll && o.Get(tkReadOnly) == ovAsk && o.Get(tkUnknown) == ovAll);
    }
    {
        // one letter with an accent, or the letter and the accent: one key
        char* one = SftpNameKeyAlloc("\xC3\xA9.txt");
        char* two = SftpNameKeyAlloc("e\xCC\x81.txt");
        char* plain = SftpNameKeyAlloc("e.txt");
        char* other = SftpNameKeyAlloc("\xE9.txt"); // no UTF-8: as it is
        CHECK_STR(one, "\xC3\xA9.txt");
        CHECK_STR(two, "\xC3\xA9.txt");
        CHECK_STR(plain, "e.txt");
        CHECK_STR(other, "\xE9.txt");
        free(one);
        free(two);
        free(plain);
        free(other);
    }

    // feature 573: a download the server ended early does not count as whole
    CHECK(SftpDownloadWhole(1234, 1234, FALSE, 0));
    CHECK(SftpDownloadWhole(0, 0, FALSE, 0));
    CHECK(SftpDownloadWhole(1300, 1234, TRUE, 1400)); // a log that grows while it is read
    CHECK(SftpDownloadWhole(1000, 1234, TRUE, 1000)); // it became shorter
    CHECK(SftpDownloadWhole(5, 20, TRUE, 5));         // the listing told the length of a link
    CHECK(!SftpDownloadWhole(1000, 1234, TRUE, 1234)); // the server ended it early
    CHECK(!SftpDownloadWhole(1000, 1234, TRUE, 1100));
    CHECK(!SftpDownloadWhole(1000, 1234, FALSE, 0)); // it does not say
    CHECK(!SftpDownloadWhole(0, 1, TRUE, 0x100000000ull)); // no 32-bit comparison

    // feature 139: the temporary name of an upload - in the target's own directory, never cut
    {
        char t[64];
        CHECK(SftpTempPath("/a/b.txt", 0x1A2B3C4DUL, t, sizeof(t)));
        CHECK_STR(t, "/a/.tcpart-1a2b3c4d");
        CHECK(SftpTempPath("/b.txt", 0UL, t, sizeof(t))); // the root
        CHECK_STR(t, "/.tcpart-00000000");
        CHECK(SftpTempPath("b.txt", 0xFFFFFFFFUL, t, sizeof(t))); // no directory part
        CHECK_STR(t, ".tcpart-ffffffff");
        CHECK(SftpTempPath("/a/", 0xABCDEF01UL, t, sizeof(t))); // an empty last component
        CHECK_STR(t, "/a/.tcpart-abcdef01");
        CHECK(SftpTempPath("/dir.with.dots/x", 7UL, t, sizeof(t)));
        CHECK_STR(t, "/dir.with.dots/.tcpart-00000007");
        // the name does not depend on the target's name (a 255-byte name stays within the limit)
        char longName[3 + 255 + 1];
        memcpy(longName, "/d/", 3);
        memset(longName + 3, 'n', 255);
        longName[sizeof(longName) - 1] = 0;
        CHECK(SftpTempPath(longName, 0x12345678UL, t, sizeof(t)));
        CHECK_STR(t, "/d/.tcpart-12345678");
        char fit[20]; // "/a/" + 16 + NUL = 20: fits exactly
        CHECK(SftpTempPath("/a/b.txt", 0x00C0FFEEUL, fit, sizeof(fit)));
        CHECK_STR(fit, "/a/.tcpart-00c0ffee");
        fit[0] = 'z';
        CHECK(!SftpTempPath("/ab/b.txt", 1UL, fit, sizeof(fit)) && fit[0] == 0); // one byte over
        fit[0] = 'z';
        CHECK(!SftpTempPath("/a/b.txt", 1UL, fit, 19) && fit[0] == 0);
        CHECK(!SftpTempPath("b", 1UL, fit, 16) && fit[0] == 0); // no room for the terminator
        CHECK(SftpTempPath("b", 1UL, fit, 17) && strcmp(fit, ".tcpart-00000001") == 0);
        CHECK(!SftpTempPath("/a/b", 1UL, fit, 0));
        CHECK(!SftpTempPath("/a/b", 1UL, NULL, 20));
        fit[0] = 'z';
        CHECK(!SftpTempPath(NULL, 1UL, fit, sizeof(fit)) && fit[0] == 0);
    }
    // feature 139: an upload is complete only on facts
    CHECK(SftpUploadConfirmed(TRUE, 1234, 1234, 1234));
    CHECK(SftpUploadConfirmed(TRUE, 0, 0, 0)); // an empty file is complete
    CHECK(!SftpUploadConfirmed(FALSE, 1234, 1234, 1234)); // the server does not say the size
    CHECK(!SftpUploadConfirmed(TRUE, 1233, 1234, 1234));  // the server holds less than was sent
    CHECK(!SftpUploadConfirmed(TRUE, 1235, 1234, 1234));  // ... or more
    CHECK(!SftpUploadConfirmed(TRUE, 1000, 1000, 1234));  // not the whole local file was sent
    CHECK(!SftpUploadConfirmed(TRUE, 1234, 1234, 1000));  // the local file changed
    CHECK(!SftpUploadConfirmed(TRUE, 0, 0x100000000ull, 0x100000000ull)); // no 32-bit comparison
    CHECK(SftpUploadConfirmed(TRUE, 0x1FFFFFFFFull, 0x1FFFFFFFFull, 0x1FFFFFFFFull));
    CHECK(!SftpUploadConfirmed(FALSE, 0, 0, 0));
    // feature 258: the server's acknowledgments confirm an upload only when it refused to report
    // the size; a reported size is always compared
    CHECK(SftpUploadConfirmation(TRUE, 1234, FALSE, 1234, 1234) == ucBySize);
    CHECK(SftpUploadConfirmation(TRUE, 1234, TRUE, 1234, 1234) == ucBySize); // (a size wins)
    CHECK(SftpUploadConfirmation(TRUE, 1233, TRUE, 1234, 1234) == ucNo);     // a wrong size is never outvoted
    CHECK(SftpUploadConfirmation(TRUE, 1234, FALSE, 1234, 1000) == ucNo);
    CHECK(SftpUploadConfirmation(FALSE, 0, TRUE, 1234, 1234) == ucByAcks);
    CHECK(SftpUploadConfirmation(FALSE, 0, TRUE, 0, 0) == ucByAcks);             // an empty file
    CHECK(SftpUploadConfirmation(FALSE, 0, TRUE, 1000, 1234) == ucNo);           // not all acknowledged
    CHECK(SftpUploadConfirmation(FALSE, 0, TRUE, 0x100000000ull, 0) == ucNo);    // no 32-bit comparison
    CHECK(SftpUploadConfirmation(FALSE, 1234, FALSE, 1234, 1234) == ucNo);       // no size, not refused: unknown
    CHECK(SftpUploadConfirmation(FALSE, 0, FALSE, 0, 0) == ucNo);
    // feature 258: the drop route only on a refusal for want of a right, on a live session
    CHECK(SftpTargetStatRefused(TRUE, 3) && SftpTargetStatRefused(TRUE, 12));
    CHECK(!SftpTargetStatRefused(FALSE, 3) && !SftpTargetStatRefused(FALSE, 12));
    CHECK(!SftpTargetStatRefused(TRUE, 0) && !SftpTargetStatRefused(TRUE, 2) && !SftpTargetStatRefused(TRUE, 4) &&
          !SftpTargetStatRefused(TRUE, 7) && !SftpTargetStatRefused(TRUE, 8) && !SftpTargetStatRefused(TRUE, 10));
    // feature 279: a folder is taken as possibly there only when its creation may have met it AND
    // the server refused to show it for want of a right, both on a live session
    CHECK(SftpUnconfirmedDir(TRUE, 4, TRUE, 3) && SftpUnconfirmedDir(TRUE, 11, TRUE, 3) &&
          SftpUnconfirmedDir(TRUE, 4, TRUE, 12) && SftpUnconfirmedDir(TRUE, 11, TRUE, 12));
    {
        const unsigned long notMayExist[] = {0, 2, 3, 7, 8, 10, 12, 14, 15};
        for (unsigned long m : notMayExist)
            CHECK(!SftpUnconfirmedDir(TRUE, m, TRUE, 3)); // refused for a right, no space, no status, ...
        const unsigned long notRefused[] = {0, 2, 4, 7, 8, 10, 11};
        for (unsigned long s : notRefused)
            CHECK(!SftpUnconfirmedDir(TRUE, 4, TRUE, s)); // the stat said something else (or nothing)
    }
    CHECK(!SftpUnconfirmedDir(FALSE, 4, TRUE, 3) && !SftpUnconfirmedDir(TRUE, 4, FALSE, 3) &&
          !SftpUnconfirmedDir(FALSE, 4, FALSE, 3)); // a dead session at either request
    // feature 279: only "no such file / path" ends the folder, and only while nothing is confirmed
    CHECK(SftpEndsUnconfirmedDir(TRUE, 2, 0) && SftpEndsUnconfirmedDir(TRUE, 10, 0));
    CHECK(!SftpEndsUnconfirmedDir(TRUE, 2, 1) && !SftpEndsUnconfirmedDir(TRUE, 10, 5)); // the folder is known to be there
    CHECK(!SftpEndsUnconfirmedDir(FALSE, 2, 0) && !SftpEndsUnconfirmedDir(FALSE, 10, 0));
    CHECK(!SftpEndsUnconfirmedDir(TRUE, 0, 0) && !SftpEndsUnconfirmedDir(TRUE, 3, 0) && !SftpEndsUnconfirmedDir(TRUE, 4, 0) &&
          !SftpEndsUnconfirmedDir(TRUE, 11, 0) && !SftpEndsUnconfirmedDir(TRUE, 12, 0)); // a right, a name there: the item's own
    // feature 279: zero confirmed never lets the folder count as there
    CHECK(SftpUnconfirmedDirVerdict(0, FALSE) == udNothingConfirmed);
    CHECK(SftpUnconfirmedDirVerdict(-1, FALSE) == udNothingConfirmed);
    CHECK(SftpUnconfirmedDirVerdict(1, FALSE) == udConfirmed && SftpUnconfirmedDirVerdict(7, FALSE) == udConfirmed);
    CHECK(SftpUnconfirmedDirVerdict(0, TRUE) == udNotThere && SftpUnconfirmedDirVerdict(3, TRUE) == udNotThere);
    // feature 258: only names SftpTempPath makes are offered for deletion
    {
        char made[64];
        CHECK(SftpTempPath("/up/x.txt", 0xDEADBEEFUL, made, sizeof(made)) && SftpIsUploadTempPath(made));
        CHECK(SftpIsUploadTempPath("/a/.tcpart-0123abcd") && SftpIsUploadTempPath(".tcpart-00000000"));
        CHECK(!SftpIsUploadTempPath("/a/.tcpart-0123ABCD"));  // upper case: not ours
        CHECK(!SftpIsUploadTempPath("/a/.tcpart-0123abc"));   // 7 digits
        CHECK(!SftpIsUploadTempPath("/a/.tcpart-0123abcde")); // 9
        CHECK(!SftpIsUploadTempPath("/a/.tcpart-0123abcg"));
        CHECK(!SftpIsUploadTempPath("/a/tcpart-0123abcd") && !SftpIsUploadTempPath("/a/x.tcpart-0123abcd"));
        CHECK(!SftpIsUploadTempPath("/.tcpart-0123abcd/file")); // the folder's name does not count
        CHECK(!SftpIsUploadTempPath("/a/.tcpart-0123abcd/") && !SftpIsUploadTempPath("") && !SftpIsUploadTempPath(NULL));
    }
    // feature 139 (review): only "no such file / path" frees a name
    CHECK(SftpStatusIsNotFound(2) && SftpStatusIsNotFound(10));
    CHECK(!SftpStatusIsNotFound(0) && !SftpStatusIsNotFound(3) && !SftpStatusIsNotFound(4) && !SftpStatusIsNotFound(7) &&
          !SftpStatusIsNotFound(11));
    CHECK(SftpStatusIsPermission(3) && SftpStatusIsPermission(12));
    CHECK(!SftpStatusIsPermission(0) && !SftpStatusIsPermission(4) && !SftpStatusIsPermission(8) && !SftpStatusIsPermission(14));
    // feature 139 (review): in place only when the server said "no right" on a live session
    CHECK(SftpTempOpenFailureNext(TRUE, 3) == tonInPlace);  // permission denied
    CHECK(SftpTempOpenFailureNext(TRUE, 12) == tonInPlace); // write protected
    CHECK(SftpTempOpenFailureNext(TRUE, 8) == tonInPlace);  // no exclusive create
    CHECK(SftpTempOpenFailureNext(TRUE, 4) == tonRetryName);
    CHECK(SftpTempOpenFailureNext(TRUE, 11) == tonRetryName);
    CHECK(SftpTempOpenFailureNext(TRUE, 0) == tonFail);  // no status: timeout, transport
    CHECK(SftpTempOpenFailureNext(TRUE, 14) == tonFail); // no space
    CHECK(SftpTempOpenFailureNext(TRUE, 15) == tonFail); // quota
    CHECK(SftpTempOpenFailureNext(TRUE, 7) == tonFail);  // connection lost
    CHECK(SftpTempOpenFailureNext(TRUE, 2) == tonFail);  // the directory is gone
    CHECK(SftpTempOpenFailureNext(FALSE, 3) == tonFail && SftpTempOpenFailureNext(FALSE, 4) == tonFail &&
          SftpTempOpenFailureNext(FALSE, 8) == tonFail && SftpTempOpenFailureNext(FALSE, 0) == tonFail);
    // feature 139 (review): the replaced file's owner and group
    CHECK(!SftpOwnerDiffers(TRUE, 1000, 100, TRUE, 1000, 100));
    CHECK(SftpOwnerDiffers(TRUE, 1000, 100, TRUE, 1001, 100));
    CHECK(SftpOwnerDiffers(TRUE, 1000, 100, TRUE, 1000, 33));
    CHECK(SftpOwnerDiffers(TRUE, 0, 0, TRUE, 1000, 1000));
    CHECK(!SftpOwnerDiffers(FALSE, 1, 2, TRUE, 3, 4) && !SftpOwnerDiffers(TRUE, 1, 2, FALSE, 3, 4) &&
          !SftpOwnerDiffers(FALSE, 1, 2, FALSE, 3, 4)); // not reported: not a difference
    // feature 139 (second review): a chmod is sent only when the bits differ
    CHECK(!SftpModeDiffers(TRUE, SFTP_S_IFREG | 0640, TRUE, SFTP_S_IFREG | 0640));
    CHECK(!SftpModeDiffers(TRUE, SFTP_S_IFREG | 0640, TRUE, 0640)); // the type bits do not count
    CHECK(SftpModeDiffers(TRUE, SFTP_S_IFREG | 0640, TRUE, SFTP_S_IFREG | 0600)); // the umask took a bit
    CHECK(SftpModeDiffers(TRUE, SFTP_S_IFREG | SFTP_S_ISVTX | 0644, TRUE, SFTP_S_IFREG | 0644)); // a special bit
    CHECK(SftpModeDiffers(TRUE, 0644, FALSE, 0644));  // not reported for the new file: set them
    CHECK(!SftpModeDiffers(FALSE, 0600, TRUE, 0644)); // nothing known to keep
    CHECK(!SftpModeDiffers(FALSE, 0600, FALSE, 0));
    // feature 139: only links to another place are skipped by an upload
    CHECK(SftpLocalDirIsLink(FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT, IO_REPARSE_TAG_MOUNT_POINT)); // junction, mounted volume
    CHECK(SftpLocalDirIsLink(FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT, IO_REPARSE_TAG_SYMLINK));
    CHECK(SftpLocalDirIsLink(FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT, 0xA000001DUL));  // a WSL symbolic link
    CHECK(!SftpLocalDirIsLink(FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT, 0x9000001AUL)); // cloud files (OneDrive)
    CHECK(!SftpLocalDirIsLink(FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT, 0x9000701AUL)); // cloud files, another variant
    CHECK(!SftpLocalDirIsLink(FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT, 0x80000013UL)); // deduplication
    CHECK(!SftpLocalDirIsLink(FILE_ATTRIBUTE_DIRECTORY, IO_REPARSE_TAG_MOUNT_POINT)); // no reparse point: the tag field means nothing
    CHECK(!SftpLocalDirIsLink(FILE_ATTRIBUTE_DIRECTORY, 0));
    CHECK(!SftpLocalDirIsLink(INVALID_FILE_ATTRIBUTES, IO_REPARSE_TAG_SYMLINK)); // attributes not read
    CHECK((SftpLocalDirIsLink(FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT, IO_REPARSE_TAG_SYMLINK) != FALSE) ==
          (IsReparseTagNameSurrogate(IO_REPARSE_TAG_SYMLINK) != 0)); // the system's own test agrees

    // feature 140: only a regular file (or what cannot be told) is read by a download
    CHECK(SftpDownloadKind(TRUE, SFTP_S_IFREG | 0644) == sdkRegular);
    CHECK(SftpDownloadKind(TRUE, SFTP_S_IFREG) == sdkRegular);
    CHECK(SftpDownloadKind(TRUE, SFTP_S_IFDIR | 0755) == sdkDirectory);
    CHECK(SftpDownloadKind(TRUE, SFTP_S_IFLNK | 0777) == sdkLink);
    CHECK(SftpDownloadKind(TRUE, SFTP_S_IFCHR | 0666) == sdkSpecial); // /dev/zero
    CHECK(SftpDownloadKind(TRUE, SFTP_S_IFBLK | 0660) == sdkSpecial);
    CHECK(SftpDownloadKind(TRUE, SFTP_S_IFIFO | 0644) == sdkSpecial);
    CHECK(SftpDownloadKind(TRUE, SFTP_S_IFSOCK | 0777) == sdkSpecial);
    CHECK(SftpDownloadKind(TRUE, 0644) == sdkUnknown);            // permissions without type bits
    CHECK(SftpDownloadKind(TRUE, 0) == sdkUnknown);
    CHECK(SftpDownloadKind(TRUE, 0150000 | 0644) == sdkUnknown);  // a type nobody defines
    CHECK(SftpDownloadKind(FALSE, SFTP_S_IFCHR | 0666) == sdkUnknown); // not reported: the bits mean nothing
    CHECK(SftpDownloadKind(FALSE, SFTP_S_IFREG | 0644) == sdkUnknown);
    CHECK(SftpDownloadKind(TRUE, SFTP_S_IFCHR | SFTP_S_ISUID | 07777) == sdkSpecial); // only the type bits decide

    // feature 133: only "end" completes a listing
    CHECK(SftpReadDirStep(1) == rdsEntry && SftpReadDirStep(255) == rdsEntry && SftpReadDirStep(2047) == rdsEntry);
    CHECK(SftpReadDirStep(0) == rdsEnd);
    CHECK(SftpReadDirStep(-38) == rdsError); // a name over the buffer
    CHECK(SftpReadDirStep(-30) == rdsError); // any other error
    CHECK(SftpReadDirStep(-31) == rdsError); // the server refused
    CHECK(SftpReadDirStep(-2147483647 - 1) == rdsError);
    // feature 133: a message is never cut - the reason behind a long path stays
    {
        char* m = SftpFormatMsgAlloc("Cannot remove directory \"%s\": %s", "/a/b", "Permission denied.");
        CHECK(m != NULL);
        CHECK_STR(m, "Cannot remove directory \"/a/b\": Permission denied.");
        free(m);
        char longPath[4096];
        memset(longPath, 'e', sizeof(longPath) - 1);
        longPath[0] = '/';
        longPath[sizeof(longPath) - 1] = 0;
        m = SftpFormatMsgAlloc("Cannot remove directory \"%s\": %s", longPath, "SFTP error 4: Failure");
        CHECK(m != NULL && strlen(m) == strlen("Cannot remove directory \"\": ") + 4095 + strlen("SFTP error 4: Failure"));
        CHECK(m != NULL && strcmp(m + strlen(m) - 21, "SFTP error 4: Failure") == 0);
        CHECK(m != NULL && strncmp(m, "Cannot remove directory \"/eee", 29) == 0);
        free(m);
        m = SftpFormatMsgAlloc("Cannot open \"%s\".", "C:\\x", NULL); // one insert, no second text
        CHECK(m != NULL);
        CHECK_STR(m, "Cannot open \"C:\\x\".");
        free(m);
        m = SftpFormatMsgAlloc("%s%s", NULL, NULL);
        CHECK(m != NULL && m[0] == 0);
        free(m);
        CHECK(SftpFormatMsgAlloc(NULL, "a", "b") == NULL);
    }

    // feature 528: one path of any length on the heap - whole or refused
    {
        CSFTPPath p;
        CHECK_STR(p.Get(), "");
        CHECK(p.JoinRemote("/", "a") && strcmp(p.Get(), "/a") == 0);
        CHECK(p.JoinRemote(p.Get(), "b") && strcmp(p.Get(), "/a/b") == 0); // its own text as the folder
        CHECK(p.JoinRemote("", "x") && strcmp(p.Get(), "/x") == 0);
        CHECK(p.JoinLocal("C:\\", "x") && strcmp(p.Get(), "C:\\x") == 0);
        CHECK(p.JoinLocal("C:\\d", "x") && strcmp(p.Get(), "C:\\d\\x") == 0);
        CHECK(!p.JoinLocal("", "x") && p.Get()[0] == 0);
        CHECK(p.TempOf("/d/file", 0x1a2b3c4dUL) && strcmp(p.Get(), "/d/.tcpart-1a2b3c4d") == 0);
        char* big = (char*)malloc(100 * 1024);
        memset(big, 'n', 100 * 1024 - 1);
        big[100 * 1024 - 1] = 0;
        CHECK(!p.JoinRemote("/", big) && p.Get()[0] == 0); // a hostile name of 100 KB
        CHECK(!p.JoinLocal("C:\\", big) && p.Get()[0] == 0);
        CHECK(p.Copy(big) && strlen(p.Get()) == 100 * 1024 - 1);
        big[SFTP_REMOTE_PATH_MAX - 1] = 0;
        CHECK(p.JoinRemote("/", big) && strlen(p.Get()) == SFTP_REMOTE_PATH_MAX); // exactly the limit
        big[SFTP_REMOTE_PATH_MAX - 1] = 'n';
        big[SFTP_REMOTE_PATH_MAX] = 0;
        CHECK(!p.JoinRemote("/", big));
        CHECK(p.Copy("") && p.Edit() != NULL);
        strcpy(p.Edit(), "/"); // the room every object has
        CHECK_STR(p.Get(), "/");
        free(big);
    }

    CHECK_STR(PosixBaseName("/home/user/file.txt"), "file.txt");
    CHECK_STR(PosixBaseName("/"), "");
    CHECK_STR(PosixBaseName("noslash"), "noslash");
    CHECK(IsDotOrDotDot(".") && IsDotOrDotDot("..") && !IsDotOrDotDot(".hidden"));
}

static void TestTime()
{
    // round-trip a known instant
    __int64 t = 1700000000; // 2023-11-14T22:13:20Z
    FILETIME ft;
    UnixTimeToFileTime(t, &ft);
    __int64 back = FileTimeToUnixTime(&ft);
    CHECK(back == t);

    CHECK(UnixTypeChar(SFTP_S_IFDIR | 0755) == 'd');
    CHECK(UnixTypeChar(SFTP_S_IFLNK) == 'l');
    CHECK(UnixTypeChar(SFTP_S_IFREG) == '-');
}

static void TestAttrs()
{
    // read-only synthesized when owner lacks write
    DWORD a = SynthesizeWinAttributes(SFTP_S_IFREG | 0444, "file");
    CHECK((a & FILE_ATTRIBUTE_READONLY) != 0);
    a = SynthesizeWinAttributes(SFTP_S_IFREG | 0644, "file");
    CHECK((a & FILE_ATTRIBUTE_READONLY) == 0);
    // dotfile hidden
    a = SynthesizeWinAttributes(SFTP_S_IFREG | 0644, ".bashrc");
    CHECK((a & FILE_ATTRIBUTE_HIDDEN) != 0);
    // directory bit
    a = SynthesizeWinAttributes(SFTP_S_IFDIR | 0755, "d");
    CHECK((a & FILE_ATTRIBUTE_DIRECTORY) != 0);
}

// feature 051: key-format detection and the capability gate. These fixtures are
// the cheap half of the regression net around the freeze - key_auth.c covers the
// live half. A wrong verdict here is what routed an OpenSSH-container key into
// the SSH library's classic-PEM parser in the first place.
static const char* WriteFixture(const char* leaf, const char* content)
{
    static char path[MAX_PATH];
    char tmp[MAX_PATH];
    GetTempPathA(sizeof(tmp), tmp);
    _snprintf_s(path, sizeof(path), _TRUNCATE, "%s%s", tmp, leaf);
    HANDLE h = CreateFileA(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE)
        return path;
    DWORD w = 0;
    WriteFile(h, content, (DWORD)strlen(content), &w, NULL);
    CloseHandle(h);
    return path;
}

static void TestKeyFormats()
{
    const char* p;
    int reason = 0;

    p = WriteFixture("tc_fx_rsa.pem",
                     "-----BEGIN RSA PRIVATE KEY-----\nMIIB\n-----END RSA PRIVATE KEY-----\n");
    CHECK(DetectKeyFormat(p) == kfPEM);
    CHECK(KeyFormatSupported(kfPEM, &reason));
    CHECK(!KeyFileLooksEncrypted(p));
    DeleteFileA(p);

    p = WriteFixture("tc_fx_rsa_enc.pem",
                     "-----BEGIN RSA PRIVATE KEY-----\nProc-Type: 4,ENCRYPTED\n"
                     "DEK-Info: AES-128-CBC,0102030405060708090A0B0C0D0E0F10\n\nMIIB\n"
                     "-----END RSA PRIVATE KEY-----\n");
    CHECK(DetectKeyFormat(p) == kfPEM);
    CHECK(KeyFileLooksEncrypted(p)); // classic PEM markers
    DeleteFileA(p);

    p = WriteFixture("tc_fx_pkcs8.pem",
                     "-----BEGIN PRIVATE KEY-----\nMIIB\n-----END PRIVATE KEY-----\n");
    CHECK(DetectKeyFormat(p) == kfPKCS8);
    CHECK(KeyFormatSupported(kfPKCS8, &reason)); // feature 572
    CHECK(KeyFileSupported(p, &reason, NULL, 0));
    CHECK(!KeyFileLooksEncrypted(p));
    DeleteFileA(p);

    p = WriteFixture("tc_fx_pkcs8_enc.pem",
                     "-----BEGIN ENCRYPTED PRIVATE KEY-----\nMIIB\n-----END ENCRYPTED PRIVATE KEY-----\n");
    CHECK(DetectKeyFormat(p) == kfPKCS8);
    CHECK(KeyFileSupported(p, &reason, NULL, 0));
    CHECK(KeyFileLooksEncrypted(p)); // leads to the question for the passphrase
    DeleteFileA(p);

    p = WriteFixture("tc_fx_dsa.pem",
                     "-----BEGIN DSA PRIVATE KEY-----\nMIIB\n-----END DSA PRIVATE KEY-----\n");
    {
        char dsaType[64] = "";
        reason = 0;
        CHECK(!KeyFileSupported(p, &reason, dsaType, sizeof(dsaType)));
        CHECK(reason == IDS_ERR_KEYTYPEUNSUP && strcmp(dsaType, "ssh-dss") == 0);
    }
    DeleteFileA(p);

    // the same as PKCS#8 (the first line of a 2048-bit key: all of it that is looked at)
    p = WriteFixture("tc_fx_dsa8.pem",
                     "-----BEGIN PRIVATE KEY-----\nMIICZQIBADCCAjkGByqGSM44BAEwggIsAoIBAQDIr529eEGX\n-----END PRIVATE KEY-----\n");
    {
        char dsaType[64] = "";
        reason = 0;
        CHECK(!KeyFileSupported(p, &reason, dsaType, sizeof(dsaType)));
        CHECK(reason == IDS_ERR_KEYTYPEUNSUP && strcmp(dsaType, "ssh-dss") == 0);
    }
    DeleteFileA(p);

    p = WriteFixture("tc_fx.ppk", "PuTTY-User-Key-File-3: ssh-rsa\nEncryption: none\n");
    CHECK(DetectKeyFormat(p) == kfPuTTY);
    reason = 0;
    CHECK(!KeyFormatSupported(kfPuTTY, &reason));
    CHECK(reason != 0);
    DeleteFileA(p);

    p = WriteFixture("tc_fx_unknown.txt", "hello, not a key at all\n");
    CHECK(DetectKeyFormat(p) == kfUnknown);
    CHECK(!KeyFormatSupported(kfUnknown, &reason));
    CHECK(reason == IDS_ERR_KEYUNUSABLE);
    DeleteFileA(p);

    CHECK(DetectKeyFormat("Z:\\no\\such\\file.key") == kfUnknown);

    // OpenSSH container: base64 of "openssh-key-v1\0" + string "none" (cipher) +
    // string "none" (kdf) + string "" (kdfoptions) + u32 1 + pubkey blob whose
    // first field is the algorithm name. Built here for "ssh-ed25519" (usable since
    // feature 572) and for the types that must be rejected up front.
    const char* types[] = {"ssh-ed25519", "sk-ssh-ed25519@openssh.com", "sk-ecdsa-sha2-nistp256@openssh.com", "ssh-dss"};
    for (const char* type : types)
    {
        unsigned char raw[128];
        int n = 0;
        memcpy(raw + n, "openssh-key-v1", 15);
        n += 15; // includes the NUL
        const char* fields[] = {"none", "none", ""};
        for (int i = 0; i < 3; i++)
        {
            int len = (int)strlen(fields[i]);
            raw[n++] = 0;
            raw[n++] = 0;
            raw[n++] = 0;
            raw[n++] = (unsigned char)len;
            memcpy(raw + n, fields[i], len);
            n += len;
        }
        raw[n++] = 0;
        raw[n++] = 0;
        raw[n++] = 0;
        raw[n++] = 1; // one key
        int tlen = (int)strlen(type);
        int blobLen = 4 + tlen;
        raw[n++] = 0;
        raw[n++] = 0;
        raw[n++] = 0;
        raw[n++] = (unsigned char)blobLen;
        raw[n++] = 0;
        raw[n++] = 0;
        raw[n++] = 0;
        raw[n++] = (unsigned char)tlen;
        memcpy(raw + n, type, tlen);
        n += tlen;

        DWORD b64len = 0;
        CryptBinaryToStringA(raw, n, CRYPT_STRING_BASE64 | CRYPT_STRING_NOCRLF, NULL, &b64len);
        char* b64 = (char*)malloc(b64len + 1);
        char body[1024];
        if (b64 != NULL &&
            CryptBinaryToStringA(raw, n, CRYPT_STRING_BASE64 | CRYPT_STRING_NOCRLF, b64, &b64len))
        {
            b64[b64len] = 0;
            _snprintf_s(body, sizeof(body), _TRUNCATE,
                        "-----BEGIN OPENSSH PRIVATE KEY-----\n%s\n"
                        "-----END OPENSSH PRIVATE KEY-----\n",
                        b64);
            p = WriteFixture("tc_fx_ed25519.key", body);
            CHECK(DetectKeyFormat(p) == kfOpenSSH);
            CHECK(!KeyFileLooksEncrypted(p)); // ciphername is "none"
            char type2[64] = "";
            CHECK(ReadOpenSSHKeyType(p, type2, sizeof(type2)));
            CHECK_STR(type2, type);
            reason = 0;
            char offending[64] = "";
            CHECK(KeyFormatSupported(kfOpenSSH, &reason));
            if (strcmp(type, "ssh-ed25519") == 0)
                CHECK(KeyFileSupported(p, &reason, offending, sizeof(offending)));
            else // format alone is acceptable, the algorithm is not
            {
                CHECK(!KeyFileSupported(p, &reason, offending, sizeof(offending)));
                CHECK(reason == IDS_ERR_KEYTYPEUNSUP);
                CHECK_STR(offending, type);
            }
            DeleteFileA(p);
        }
        if (b64 != NULL)
            free(b64);
    }

    // feature 572: "openssl pkcs12" writes the attributes of the key in front of it
    {
        char body[1200];
        _snprintf_s(body, sizeof(body), _TRUNCATE, "Bag Attributes\n    friendlyName: %0600d\nKey Attributes: <No Attributes>\n%s", 0,
                    "-----BEGIN ENCRYPTED PRIVATE KEY-----\nMIIB\n-----END ENCRYPTED PRIVATE KEY-----\n");
        p = WriteFixture("tc_fx_bag.pem", body);
        CHECK(DetectKeyFormat(p) == kfPKCS8);
        CHECK(KeyFileLooksEncrypted(p));
        DeleteFileA(p);
    }

    // feature 572: an encrypted key larger than the part of it that is read (RSA with 4096 bits) was not
    // recognized as encrypted, so nobody asked for its passphrase
    {
        unsigned char raw[3000] = {};
        static const unsigned char head[] = "openssh-key-v1\0\0\0\0\012aes256-ctr";
        memcpy(raw, head, sizeof(head) - 1);
        char b64[4400];
        DWORD b64len = sizeof(b64);
        CHECK(CryptBinaryToStringA(raw, sizeof(raw), CRYPT_STRING_BASE64, b64, &b64len)); // lines as in a real file
        char body[4600];
        _snprintf_s(body, sizeof(body), _TRUNCATE,
                    "-----BEGIN OPENSSH PRIVATE KEY-----\n%s-----END OPENSSH PRIVATE KEY-----\n", b64);
        p = WriteFixture("tc_fx_big_enc.key", body);
        CHECK(KeyFileLooksEncrypted(p));
        DeleteFileA(p);
    }
}

// feature 575: more than this is not taken from a server (a file without an end filled the disk)
static void TestMostOfFile()
{
    const unsigned __int64 GB = 1024 * 1024 * 1024;
    CHECK(SftpMostOfFile(TRUE, 0) == GB); // files of /proc say 0 and have a content
    CHECK(SftpMostOfFile(TRUE, 1000) == GB + 1000);
    CHECK(SftpMostOfFile(TRUE, GB) == 2 * GB);
    CHECK(SftpMostOfFile(TRUE, 100 * GB) == 200 * GB);
    CHECK(SftpMostOfFile(TRUE, _UI64_MAX) == _UI64_MAX); // no overflow
    CHECK(SftpMostOfFile(TRUE, _UI64_MAX / 2 + 2) == _UI64_MAX);
    CHECK(SftpMostOfFile(FALSE, 5) == 256 * GB); // the server did not tell the size
}

int main()
{
    TestMostOfFile();
    TestRights();
    TestOctal();
    TestUtf8();
    TestPaths();
    TestTime();
    TestAttrs();
    TestKeyFormats();

    printf("\n%d passed, %d failed\n", g_pass, g_fail);
    return g_fail == 0 ? 0 : 1;
}

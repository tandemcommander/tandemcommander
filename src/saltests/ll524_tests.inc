// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

// feature 524: the limits kept in UTF-8 bytes by 097 / 101 follow Windows - the new targets of the
// length rule and the pure decisions of sallonglimits.h.

#include "../common/sallonglimits.h"

#include <string>
#include <vector>

// a folder of 'units' UTF-16 units: "C:\" + 'letter' repeated (letter = one UTF-8 character)
static std::string Path524(int units, const char* letter)
{
    std::string s = "C:\\";
    while ((int)SalUtf16UnitsU8(s.c_str()) < units)
        s += letter;
    return s;
}

static void TestLongLimits524()
{
    const char* cjk = "\xE4\xB8\xAD";
    const char* emoji = "\xF0\x9F\x98\x80";

    // WORKDIR: folder + backslash <= 259 units (R1: 258 without the backslash start, 259 fail)
    CHECK(SalPathFitsU8(Path524(258, "a").c_str(), SAL_PATHFIT_WORKDIR));
    CHECK(!SalPathFitsU8(Path524(259, "a").c_str(), SAL_PATHFIT_WORKDIR));
    CHECK(SalPathFitsU8((Path524(258, "a") + "\\").c_str(), SAL_PATHFIT_WORKDIR)); // 259 with it
    CHECK(!SalPathFitsU8((Path524(259, "a") + "\\").c_str(), SAL_PATHFIT_WORKDIR));
    std::string cjk258 = Path524(258, cjk); // 768 bytes
    CHECK(cjk258.size() > 700 && SalPathFitsU8(cjk258.c_str(), SAL_PATHFIT_WORKDIR));
    CHECK(!SalPathFitsU8(Path524(259, cjk).c_str(), SAL_PATHFIT_WORKDIR));
    CHECK(SalPathFitsU8((Path524(256, "a") + emoji).c_str(), SAL_PATHFIT_WORKDIR));  // 258
    CHECK(!SalPathFitsU8((Path524(257, "a") + emoji).c_str(), SAL_PATHFIT_WORKDIR)); // 259
    CHECK(SalPathFitsU8("C:\\", SAL_PATHFIT_WORKDIR));
    CHECK(!SalPathFitsU8(NULL, SAL_PATHFIT_WORKDIR));

    // CMDLINE: 32,766 units of any characters
    std::string cl(32766, 'a');
    CHECK(SalPathFitsU8(cl.c_str(), SAL_PATHFIT_CMDLINE));
    cl += "a";
    CHECK(!SalPathFitsU8(cl.c_str(), SAL_PATHFIT_CMDLINE));
    std::string clCjk;
    for (int i = 0; i < 32766; i++)
        clCjk += cjk; // 98,298 bytes
    CHECK(SalPathFitsU8(clCjk.c_str(), SAL_PATHFIT_CMDLINE));
    clCjk += cjk;
    CHECK(!SalPathFitsU8(clCjk.c_str(), SAL_PATHFIT_CMDLINE));
    std::string clEmoji;
    for (int i = 0; i < 16383; i++)
        clEmoji += emoji; // 32,766 units
    CHECK(SalPathFitsU8(clEmoji.c_str(), SAL_PATHFIT_CMDLINE));
    CHECK(!SalPathFitsU8((clEmoji + "a").c_str(), SAL_PATHFIT_CMDLINE));

    // external archivers: 7-Zip takes long paths, RAR (and anything else) 259 units
    CHECK(SalExternalArchiverTakesLongPaths(SAL_EXTARC_UID_7ZIP));
    CHECK(!SalExternalArchiverTakesLongPaths(SAL_EXTARC_UID_RAR32));
    CHECK(!SalExternalArchiverTakesLongPaths(0));
    std::string arc300 = Path524(300, cjk) + ".7z";
    CHECK(SalExternalArchiveNameFits(SAL_EXTARC_UID_7ZIP, arc300.c_str()));
    CHECK(!SalExternalArchiveNameFits(SAL_EXTARC_UID_RAR32, arc300.c_str()));
    // RAR: 259 units of CJK (777 bytes) fit - units, not bytes (the 097 cut was 259 bytes)
    std::string rar259 = Path524(259, cjk);
    CHECK(rar259.size() > 259 && SalExternalArchiveNameFits(SAL_EXTARC_UID_RAR32, rar259.c_str()));
    CHECK(!SalExternalArchiveNameFits(SAL_EXTARC_UID_RAR32, Path524(260, "a").c_str()));
    CHECK(SalExternalArchiveNameFits(SAL_EXTARC_UID_7ZIP, Path524(32762, "a").c_str()));
    CHECK(!SalExternalArchiveNameFits(SAL_EXTARC_UID_7ZIP, Path524(32763, "a").c_str()));

    // working folder: the folder, else its short form, else refused
    CHECK(SalWorkingDirChoice(Path524(258, cjk).c_str(), NULL) == SAL_WORKDIR_FOLDER);
    CHECK(SalWorkingDirChoice(Path524(259, cjk).c_str(), "C:\\SHORT~1\\X~1") == SAL_WORKDIR_SHORT);
    CHECK(SalWorkingDirChoice(Path524(600, cjk).c_str(), NULL) == SAL_WORKDIR_REFUSED);
    CHECK(SalWorkingDirChoice(Path524(600, cjk).c_str(), "") == SAL_WORKDIR_REFUSED);
    CHECK(SalWorkingDirChoice(Path524(600, cjk).c_str(), Path524(259, "a").c_str()) == SAL_WORKDIR_REFUSED);
    CHECK(SalWorkingDirChoice(Path524(600, cjk).c_str(), Path524(258, "a").c_str()) == SAL_WORKDIR_SHORT);

    // an older running copy holds 519 bytes per path
    CHECK(SalCmdLinePathFitsOlderCopy(NULL));
    CHECK(SalCmdLinePathFitsOlderCopy(std::string(519, 'a').c_str()));
    CHECK(!SalCmdLinePathFitsOlderCopy(std::string(520, 'a').c_str()));
    CHECK(!SalCmdLinePathFitsOlderCopy(Path524(200, cjk).c_str())); // 200 units, 600 bytes

    // the hand-over content: build and parse round trip
    {
        std::string l = Path524(600, cjk), r = "", a = Path524(300, emoji);
        DWORD need = SalLongPathsBlockSize(l.c_str(), NULL, a.c_str());
        CHECK(need == (DWORD)(l.size() + 1 + 1 + a.size() + 1));
        std::vector<char> buf(need);
        CHECK(SalLongPathsBlockBuild(l.c_str(), NULL, a.c_str(), buf.data(), need - 1) == 0); // too small
        CHECK(SalLongPathsBlockBuild(l.c_str(), NULL, a.c_str(), buf.data(), need) == need);
        const char* parts[3] = {};
        CHECK(SalLongPathsBlockParse(buf.data(), need, parts));
        CHECK(parts[0] != NULL && l == parts[0]);
        CHECK(parts[1] != NULL && parts[1][0] == 0);
        CHECK(parts[2] != NULL && a == parts[2]);
        // a missing third terminator, a short size, extra bytes: refused
        CHECK(!SalLongPathsBlockParse(buf.data(), need - 1, parts));
        std::vector<char> more(buf);
        more.push_back('x');
        CHECK(!SalLongPathsBlockParse(more.data(), (DWORD)more.size(), parts));
        more.back() = 0;
        CHECK(!SalLongPathsBlockParse(more.data(), (DWORD)more.size(), parts)); // a fourth string
        CHECK(!SalLongPathsBlockParse(NULL, need, parts));
        CHECK(!SalLongPathsBlockParse(buf.data(), 2, parts));
        char empty3[3] = {0, 0, 0};
        CHECK(SalLongPathsBlockParse(empty3, 3, parts) && parts[0][0] == 0 && parts[2][0] == 0);
        char noEnd[4] = {'a', 0, 'b', 'c'};
        CHECK(!SalLongPathsBlockParse(noEnd, 4, parts));
        // the largest path: SAL_MAX_PATH_UTF8 - 1 bytes passes, one more does not
        std::string big(SAL_LONGPATHS_MAX_PATH_BYTES - 1, 'a');
        CHECK(SalLongPathsBlockSize(big.c_str(), NULL, NULL) == (DWORD)big.size() + 3);
        std::vector<char> bigBuf(big.size() + 3);
        CHECK(SalLongPathsBlockBuild(big.c_str(), NULL, NULL, bigBuf.data(), (DWORD)bigBuf.size()) == bigBuf.size());
        CHECK(SalLongPathsBlockParse(bigBuf.data(), (DWORD)bigBuf.size(), parts));
        std::string tooBig(SAL_LONGPATHS_MAX_PATH_BYTES, 'a');
        CHECK(SalLongPathsBlockSize(tooBig.c_str(), NULL, NULL) == 0);
        std::vector<char> tbBuf(tooBig.size() + 3);
        CHECK(SalLongPathsBlockBuild(tooBig.c_str(), NULL, NULL, tbBuf.data(), (DWORD)tbBuf.size()) == 0);
        memcpy(tbBuf.data(), tooBig.c_str(), tooBig.size() + 1);
        tbBuf[tooBig.size() + 1] = 0;
        tbBuf[tooBig.size() + 2] = 0;
        CHECK(!SalLongPathsBlockParse(tbBuf.data(), (DWORD)tbBuf.size(), parts));
    }
    // which external archiver a command calls (US4)
    CHECK(SalExternalArchiverUidOfCommand("$(SevenZipExecutable) l -slt -- \"$(ArchiveFullName)\"") == SAL_EXTARC_UID_7ZIP);
    CHECK(SalExternalArchiverUidOfCommand("  \"$(sevenzipexecutable)\" x") == SAL_EXTARC_UID_7ZIP);
    CHECK(SalExternalArchiverUidOfCommand("$(Rar32bitExecutable) a -scul") == SAL_EXTARC_UID_RAR32);
    CHECK(SalExternalArchiverUidOfCommand("$(SevenZipExecutable)") == SAL_EXTARC_UID_7ZIP);
    CHECK(SalExternalArchiverUidOfCommand("C:\\Tools\\7z.exe x") == 0);
    CHECK(SalExternalArchiverUidOfCommand("x $(SevenZipExecutable)") == 0);
    CHECK(SalExternalArchiverUidOfCommand("$(SevenZipExecutabl") == 0);
    CHECK(SalExternalArchiverUidOfCommand("") == 0 && SalExternalArchiverUidOfCommand(NULL) == 0);
    CHECK(SalExternalArchiverTakesLongPaths(SalExternalArchiverUidOfCommand("$(SevenZipExecutable) e")));
    CHECK(!SalExternalArchiverTakesLongPaths(SalExternalArchiverUidOfCommand("$(Rar32bitExecutable) a")));
    // RAR (classic) by units: 259 CJK letters fit, 260 do not; 7-Zip takes 600
    CHECK(SalExternalArchiveNameFits(SAL_EXTARC_UID_RAR32, Path524(259, cjk).c_str()));
    CHECK(!SalExternalArchiveNameFits(SAL_EXTARC_UID_RAR32, Path524(260, cjk).c_str()));
    CHECK(SalExternalArchiveNameFits(SAL_EXTARC_UID_7ZIP, Path524(600, cjk).c_str()));
    CHECK(!SalExternalArchiveNameFits(0, Path524(260, "a").c_str()));

    // the deepest folder a program with absolute paths may run in (US4)
    {
        CHECK(SalWorkingDirAncestorLen("C:\\a\\b") == 6);   // fits itself
        CHECK(SalWorkingDirAncestorLen("C:\\a\\b\\") == 7); // with its backslash
        CHECK(SalWorkingDirAncestorLen("C:\\") == 3);
        CHECK(SalWorkingDirAncestorLen("C:") == 0 && SalWorkingDirAncestorLen("a\\b") == 0);
        CHECK(SalWorkingDirAncestorLen(NULL) == 0 && SalWorkingDirAncestorLen("") == 0);
        CHECK(SalWorkingDirAncestorLen("\\\\?\\C:\\a") == 0);
        // 258 units fit, 259 take the parent
        std::string d258 = Path524(258, "a");
        CHECK(SalWorkingDirAncestorLen(d258.c_str()) == (int)d258.size());
        std::string p = std::string("C:\\") + std::string(200, 'p') + "\\"; // 204 units with the backslash
        std::string deep = p + std::string(100, 'q');                       // 304 units
        CHECK(SalWorkingDirAncestorLen(deep.c_str()) == (int)p.size());
        std::string deeper = deep + "\\" + std::string(100, 'r') + "\\s";
        CHECK(SalWorkingDirAncestorLen(deeper.c_str()) == (int)p.size());
        // the cut is at a backslash, never inside a letter (CJK: 3 bytes per unit)
        std::string pc = std::string("C:\\");
        for (int i = 0; i < 200; i++)
            pc += cjk;
        pc += "\\";
        std::string deepc = pc;
        for (int i = 0; i < 100; i++)
            deepc += cjk;
        int lc = SalWorkingDirAncestorLen(deepc.c_str());
        CHECK(lc == (int)pc.size() && deepc[lc - 1] == '\\');
        // the first folder is already too long: the root
        std::string one = std::string("C:\\") + std::string(300, 'x') + "\\y";
        CHECK(SalWorkingDirAncestorLen(one.c_str()) == 3);
        // UNC: never above \\server\share\ (the root)
        CHECK(SalWorkingDirAncestorLen("\\\\srv\\shr") == 9);
        CHECK(SalWorkingDirAncestorLen("\\\\srv\\shr\\a") == 11);
        std::string unc = std::string("\\\\srv\\shr\\") + std::string(300, 'u');
        CHECK(SalWorkingDirAncestorLen(unc.c_str()) == 10);
        std::string uncBig = std::string("\\\\srv\\") + std::string(300, 'v') + "\\w";
        CHECK(SalWorkingDirAncestorLen(uncBig.c_str()) == 0); // the root itself does not fit
        CHECK(SalWorkingDirAncestorLen("\\\\srv") == 0 && SalWorkingDirAncestorLen("\\\\\\x") == 0);
    }
}

// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later
//
// dosvar561_tests.inc - feature 561 (commands of external archivers without short names): saltests of
// src/common/salarcdosvar.h. Included by saltests.cpp.

#include "../common/salarcdosvar.h"

// 'expected' NULL = nothing to convert
static bool DosVar561(const char* value, const char* expected, bool packing = false, bool inQuotes = false)
{
    char out[1000];
    bool q = inQuotes;
    ESalArcDosVar res = SalConvertArchiverDosVars(value, packing, &q, out, sizeof(out));
    if (expected == NULL)
        return res == sadvNone && out[0] == 0;
    if (res != sadvConverted || strcmp(out, expected) != 0 || strlen(out) >= strlen(value))
        return false;
    // once: the result holds nothing to convert, also after an odd quotation mark
    char again[1000];
    q = inQuotes;
    return SalConvertArchiverDosVars(out, packing, &q, again, sizeof(again)) == sadvNone;
}

static void TestDosVar561()
{
    // each variable
    CHECK(DosVar561("$(ArchiveDOSFullName)", "\"$(ArchiveFullName)\""));
    CHECK(DosVar561("$(ArchiveDOSFileName)", "\"$(ArchiveFileName)\""));
    CHECK(DosVar561("$(ListDOSFullName)", "\"$(ListFullName)\""));
    CHECK(DosVar561("$(TargetDOSPath)", "\"$(TargetPath)\""));
    // several; after '@', '=' and a switch; what stands around stays
    CHECK(DosVar561("x -y  $(ArchiveDOSFullName) @$(ListDOSFullName) -o$(TargetDOSPath)\\ -w=$(TargetDOSPath)\t",
                    "x -y  \"$(ArchiveFullName)\" @\"$(ListFullName)\" -o\"$(TargetPath)\"\\ -w=\"$(TargetPath)\"\t"));
    // in quotation marks already; before and behind them
    CHECK(DosVar561("x \"$(ArchiveDOSFullName)\"", "x \"$(ArchiveFullName)\""));
    CHECK(DosVar561("\"a b\" $(ArchiveDOSFullName) \"c $(ListDOSFullName) d\" $(TargetDOSPath)",
                    "\"a b\" \"$(ArchiveFullName)\" \"c $(ListFullName) d\" \"$(TargetPath)\""));
    CHECK(DosVar561("$(ArchiveDOSFullName)", "$(ArchiveFullName)", false, true)); // opened in the program field
    // the state for the next field
    {
        char out[100];
        bool q = false;
        CHECK(SalConvertArchiverDosVars("cmd /c \"a.exe", false, &q, out, sizeof(out)) == sadvNone && q);
        CHECK(SalConvertArchiverDosVars("$(ListDOSFullName)\" $(ListDOSFullName)", false, &q, out, sizeof(out)) == sadvConverted && !q &&
              strcmp(out, "$(ListFullName)\" \"$(ListFullName)\"") == 0);
    }
    // letter case and width as the expansion takes them
    CHECK(DosVar561("$(archivedosfullname) $(TARGETDOSPATH)", "\"$(ArchiveFullName)\" \"$(TargetPath)\""));
    CHECK(DosVar561("$(ArchiveDOSFullName:20)", "\"$(ArchiveFullName:20)\"") && DosVar561("$(ListDOSFullName:max)", "\"$(ListFullName:max)\""));
    CHECK(DosVar561("$(ArchiveDOSFullName::20)", NULL)); // "::" belongs to the name: another variable
    // a dollar sign, other variables, near misses
    CHECK(DosVar561("$$(ArchiveDOSFullName)", NULL));
    CHECK(DosVar561("$$$(ArchiveDOSFullName)", "$$\"$(ArchiveFullName)\""));
    CHECK(DosVar561("$[ArchiveDOSFullName] $(ArchiveFullName) $(DOSFullName) ArchiveDOSFullName", NULL));
    CHECK(DosVar561("$(ArchiveDOSFullNameX) $( ArchiveDOSFullName) $(ArchiveDOSFullNam)", NULL));
    CHECK(DosVar561("$ $( $(ArchiveDOSFullName", NULL)); // never closed
    CHECK(DosVar561("$x$(ListDOSFullName)$", "$x\"$(ListFullName)\"$"));
    CHECK(DosVar561("$(SevenZipExecutable)", NULL) && DosVar561("C:\\DOS\\arj.exe", NULL) && DosVar561("", NULL) && DosVar561(NULL, NULL));
    // a quotation mark inside a variable is not one of the command
    CHECK(DosVar561("$[A\"B] $(ListDOSFullName)", "$[A\"B] \"$(ListFullName)\""));
    // packing: the target is the folder in the archive
    CHECK(DosVar561("a $(ArchiveDOSFullName) $(TargetDOSPath) @$(ListDOSFullName)", "a \"$(ArchiveFullName)\" $(TargetPath) @\"$(ListFullName)\"", true));
    CHECK(DosVar561("a -ap\"$(TargetDOSPath)\"", "a -ap\"$(TargetPath)\"", true));
    // letters of any language
    CHECK(DosVar561("\xC5\xBE $(ArchiveDOSFullName) \xE4\xB8\xAD", "\xC5\xBE \"$(ArchiveFullName)\" \xE4\xB8\xAD"));
    // whole or not at all: the smallest buffer, one byte less, none
    {
        char out[30];
        bool q = false;
        CHECK(SalConvertArchiverDosVars("$(ArchiveDOSFullName)x", false, &q, out, 22) == sadvConverted && strcmp(out, "\"$(ArchiveFullName)\"x") == 0);
        CHECK(SalConvertArchiverDosVars("$(ArchiveDOSFullName)x", false, &q, out, 21) == sadvRefused && out[0] == 0);
        CHECK(SalConvertArchiverDosVars("$(ArchiveDOSFullName)x", false, &q, NULL, 0) == sadvRefused);
        CHECK(SalConvertArchiverDosVars("a longer text without one", false, &q, out, 3) == sadvNone && out[0] == 0);
    }
}

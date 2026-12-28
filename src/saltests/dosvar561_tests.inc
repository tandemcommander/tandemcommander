// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later
//
// dosvar561_tests.inc - feature 561 (commands of external archivers without short names): saltests of
// src/common/salarcdosvar.h. Included by saltests.cpp.

#include "../common/salarcdosvar.h"

#include <random>
#include <string>
#include <vector>

// 'expected' NULL = nothing to convert
static bool DosVar561(const char* value, const char* expected, bool packing = false, bool inQuotes = false, bool escapes = true)
{
    char out[1000];
    bool q = inQuotes;
    ESalArcDosVar res = SalConvertArchiverDosVars(value, packing, escapes, &q, out, sizeof(out));
    if (expected == NULL)
        return res == sadvNone && out[0] == 0;
    if (res != sadvConverted || strcmp(out, expected) != 0 || strlen(out) >= strlen(value))
        return false;
    // once: the result holds nothing to convert, also after an odd quotation mark
    char again[1000];
    q = inQuotes;
    return SalConvertArchiverDosVars(out, packing, escapes, &q, again, sizeof(again)) == sadvNone;
}

// the arguments a program gets: 'escapes' = by the rules of the C runtime (CommandLineToArgvW), else every
// quotation mark switches (7-Zip, RAR)
static std::vector<std::string> DosVar561Args(const std::string& line, bool escapes)
{
    std::vector<std::string> args;
    if (escapes)
    {
        int n = 0;
        std::wstring w = L"x " + std::wstring(line.begin(), line.end()); // ASCII; the program's name has rules of its own
        WCHAR** v = CommandLineToArgvW(w.c_str(), &n);
        for (int i = 1; v != NULL && i < n; i++)
        {
            std::string a;
            for (const WCHAR* c = v[i]; *c != 0; c++)
                a += (char)*c;
            args.push_back(a);
        }
        LocalFree(v);
        return args;
    }
    bool q = false, any = false;
    std::string a;
    for (char c : line + " ")
    {
        if (c == '"')
            q = !q;
        else if (c != ' ' || q)
            a += c;
        if (c == '"' || c != ' ' || q)
            any = true;
        else if (any)
        {
            args.push_back(a);
            a.clear();
            any = false;
        }
    }
    if (any)
        args.push_back(a);
    return args;
}

static std::string DosVar561Put(std::string s, const char* what, const char* with)
{
    for (size_t at = 0; (at = s.find(what, at)) != std::string::npos; at += strlen(with))
        s.replace(at, strlen(what), with);
    return s;
}

// the values: 'name' stands for the last part, short in the old command and with a space in the new one
static std::string DosVar561Expand(std::string s, const std::string& name)
{
    s = DosVar561Put(s, "$(ArchivePath)", "C:\\Arc\\");
    s = DosVar561Put(s, "$[E]", "D:\\e\\");
    for (const char* v : {"$(ArchiveDOSFullName)", "$(ArchiveFullName)"})
        s = DosVar561Put(s, v, ("C:\\Arc\\" + name).c_str());
    for (const char* v : {"$(ArchiveDOSFileName)", "$(ArchiveFileName)"})
        s = DosVar561Put(s, v, name.c_str());
    for (const char* v : {"$(ListDOSFullName)", "$(ListFullName)"})
        s = DosVar561Put(s, v, ("C:\\T\\" + name).c_str());
    for (const char* v : {"$(TargetDOSPath)", "$(TargetPath)"})
        s = DosVar561Put(s, v, ("C:\\Out\\" + name).c_str());
    return s;
}

// TRUE = the program gets the same arguments as before, only with the long names
static bool DosVar561Same(const std::string& value, bool escapes)
{
    char out[2000];
    bool q = false;
    if (SalConvertArchiverDosVars(value.c_str(), false, escapes, &q, out, sizeof(out)) != sadvConverted)
        return value.find("DOS") == std::string::npos;
    std::vector<std::string> before = DosVar561Args(DosVar561Expand(value, "AB~1"), escapes);
    for (std::string& a : before)
        a = DosVar561Put(a, "AB~1", "A b c");
    bool same = strlen(out) < value.size() && before == DosVar561Args(DosVar561Expand(out, "A b c"), escapes);
    if (!same)
        printf("DosVar561Same(%d): [%s] -> [%s]\n", escapes, value.c_str(), out);
    return same;
}

// commands put together at random; the user's own "" and quotation marks behind a variable that ends with a
// backslash are left out: programs read them in different ways, also before
static void TestDosVar561Random()
{
    static const char* const parts[] = {"$(ArchiveDOSFullName)", "$(ArchiveDOSFileName)", "$(ListDOSFullName)", "$(TargetDOSPath)",
                                        "$(ArchivePath)", "$[E]", "\"", "\"", "\\", "\\\"", " ", " ", " -o", "@", "C:\\d\\", "a", "x y"};
    auto skip = [](const std::string& v)
    {
        for (size_t at = 0; (at = v.find('"', at)) != std::string::npos; at++)
        {
            size_t b = at;
            while (v[b - 1] == '\\') // 'v' begins with x
                b--;
            if (v[at - 1] == '"' || v[b - 1] == ']' || b >= 14 && v.compare(b - 14, 14, "$(ArchivePath)") == 0)
                return true;
        }
        return false;
    };
    std::mt19937 rnd(561);
    int tried = 0, bad = 0;
    for (int n = 0; n < 60000; n++)
    {
        std::string v = "x";
        int count = 1 + rnd() % 9;
        while (count-- > 0)
            v += parts[rnd() % _countof(parts)];
        bool escapes = (rnd() & 1) != 0;
        if (v.find("DOS") == std::string::npos || skip(v))
            continue;
        tried++;
        if (!DosVar561Same(v, escapes) && ++bad == 20)
            break;
    }
    CHECK(tried > 15000 && bad == 0);
}

static void TestDosVar561()
{
    // review 1: \" and "" are ordinary characters for most programs
    CHECK(DosVar561("-xf $(ArchivePath)$(ArchiveDOSFileName) -C $(TargetDOSPath)", "-xf \"$(ArchivePath)$(ArchiveFileName)\" -C \"$(TargetPath)\""));
    CHECK(DosVar561("C:\\B\\$(ArchiveDOSFileName) \\\\$(ArchiveDOSFileName)", "C:\\B\"\\$(ArchiveFileName)\" \"\\\\$(ArchiveFileName)\""));
    CHECK(DosVar561("$(TargetDOSPath)$(ArchiveDOSFileName) $(TargetDOSPath)\\$(ArchiveDOSFileName)\\x",
                    "\"$(TargetPath)$(ArchiveFileName)\" \"$(TargetPath)\\$(ArchiveFileName)\"\\x"));
    CHECK(DosVar561("\"a b\"$(ArchiveDOSFileName)\"c d\" $[E]$(ArchiveDOSFileName)", "\"a b$(ArchiveFileName)c d\" \"$[E]$(ArchiveFileName)\""));
    CHECK(DosVar561("\"C:\\a b\\\\\"$(ArchiveDOSFileName)", "\"C:\\a b\\$(ArchiveFileName)\""));
    CHECK(DosVar561("\"C:\\a b\\\"$(ArchiveDOSFileName)", "\"C:\\a b\\$(ArchiveFileName)\"", false, false, false));
    CHECK(DosVar561("$(SevenZipExecutable)$(ArchiveDOSFileName)", "$(SevenZipExecutable)\"$(ArchiveFileName)\""));
    // a text in quotation marks inside another one; 7-Zip, RAR and cmd.exe take every quotation mark as one
    CHECK(DosVar561("-c \"tar -xf \\\"$(ArchiveDOSFileName)\\\"\"", "-c \"tar -xf \\\"$(ArchiveFileName)\\\"\""));
    CHECK(DosVar561("-o\"C:\\d\\\" $(ArchiveDOSFullName)", "-o\"C:\\d\\\" \"$(ArchiveFullName)\"", false, false, false));
    CHECK(SalArchiverEscapesQuotes(NULL) && SalArchiverEscapesQuotes("") && SalArchiverEscapesQuotes("C:\\Windows\\System32\\tar.exe"));
    CHECK(SalArchiverEscapesQuotes("C:\\7z\\my.exe") && SalArchiverEscapesQuotes("rarx.exe") && SalArchiverEscapesQuotes("\"C:\\a b\\arj32.exe\""));
    CHECK(!SalArchiverEscapesQuotes("$(sevenzipexecutable)") && !SalArchiverEscapesQuotes(" \"$(Rar32bitExecutable)\""));
    CHECK(!SalArchiverEscapesQuotes("C:\\Program Files\\7-Zip\\7z.exe") && !SalArchiverEscapesQuotes("\"C:\\Program Files\\WinRAR\\Rar.exe\" a"));
    CHECK(!SalArchiverEscapesQuotes("CMD") && !SalArchiverEscapesQuotes("cmd /c x"));
    for (const char* v : {"-xf $(ArchivePath)$(ArchiveDOSFileName) -C $(TargetDOSPath)", "C:\\B\\$(ArchiveDOSFileName) x", "-xf \"$(ArchiveDOSFullName)\" y",
                          "$(TargetDOSPath)$(ArchiveDOSFileName) x", "x -o$(TargetDOSPath)\\ $(ArchiveDOSFullName) @$(ListDOSFullName)"})
        CHECK(DosVar561Same(v, true) && DosVar561Same(v, false));
    TestDosVar561Random();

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
        CHECK(SalConvertArchiverDosVars("cmd /c \"a.exe", false, true, &q, out, sizeof(out)) == sadvNone && q);
        CHECK(SalConvertArchiverDosVars("$(ListDOSFullName)\" $(ListDOSFullName)", false, true, &q, out, sizeof(out)) == sadvConverted && !q &&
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
        CHECK(SalConvertArchiverDosVars("$(ArchiveDOSFullName)x", false, true, &q, out, 22) == sadvConverted && strcmp(out, "\"$(ArchiveFullName)\"x") == 0);
        CHECK(SalConvertArchiverDosVars("$(ArchiveDOSFullName)x", false, true, &q, out, 21) == sadvRefused && out[0] == 0);
        CHECK(SalConvertArchiverDosVars("$(ArchiveDOSFullName)x", false, true, &q, NULL, 0) == sadvRefused);
        CHECK(SalConvertArchiverDosVars("a longer text without one", false, true, &q, out, 3) == sadvNone && out[0] == 0);
    }
}

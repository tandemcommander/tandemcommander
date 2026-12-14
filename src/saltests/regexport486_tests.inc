// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later
//
// regexport486_tests.inc - feature 486 (the Registry Editor's Export never loses the file it
// replaces): saltests of src/common/salregexport.h (contract specs/486-regedt-export-safe-replace/
// contracts/regexport-rules.md). Included by saltests.cpp.

#include "salregexport.h"
#include <shellapi.h>
#pragma comment(lib, "shell32.lib")

// negative control: the command line before 486 - the key and the file in quotes, nothing escaped
static std::wstring RegExportCommandBefore486(const WCHAR* sysdir, const WCHAR* key, const WCHAR* file)
{
    WCHAR command[4096];
    _snwprintf_s(command, 4096, _TRUNCATE, L"\"%sreg.exe\" EXPORT \"%s\" \"%s\"", sysdir, key, file);
    return command;
}

// the arguments CommandLineToArgvW reads from 'cmd' ("" when it fails)
static std::vector<std::wstring> RegExportArgv486(const std::wstring& cmd)
{
    std::vector<std::wstring> v;
    int n = 0;
    LPWSTR* a = CommandLineToArgvW(cmd.c_str(), &n);
    if (a == NULL)
        return v;
    for (int i = 0; i < n; i++)
        v.push_back(a[i]);
    LocalFree(a);
    return v;
}

// the entries of an environment block
static std::vector<std::wstring> RegExportEnvEntries486(const std::wstring& block)
{
    std::vector<std::wstring> v;
    const WCHAR* e = block.c_str();
    const WCHAR* end = e + block.size();
    while (e < end && *e != 0)
    {
        v.push_back(e);
        e += wcslen(e) + 1;
    }
    return v;
}

static void TestRegExport486()
{
    const WCHAR* sys = L"C:\\Windows\\System32\\";
    const WCHAR* tmp = L"C:\\Users\\u\\My Exports\\tcr1A2B.tmp";

    // --- one key: the program, EXPORT, the key, the file, /y - five arguments whatever the key holds
    const WCHAR* keys[] = {
        L"HKEY_CURRENT_USER\\Software\\Plain",
        L"HKEY_CURRENT_USER\\Software\\With Space",
        L"HKEY_CURRENT_USER\\Software\\Quote\"Key",
        L"HKEY_CURRENT_USER\\Software\\Inj\" /y \"",
        L"HKEY_CURRENT_USER\\Software\\k\" \"C:\\other.reg",
        L"HKEY_CURRENT_USER\\Software\\Slash/y",
        L"HKEY_CURRENT_USER\\Software\\\"",
        L"HKEY_CURRENT_USER\\Software\\\"\"\"",
        L"HKEY_CURRENT_USER\\Software\\end\\",        // a trailing backslash (never sent, but quoted right)
        L"HKEY_CURRENT_USER\\Software\\two\\\\\"x",   // backslashes before a quote
        L"HKEY_CURRENT_USER\\Software\\\x010D\x4E2D", // non-ASCII
    };
    for (size_t i = 0; i < sizeof(keys) / sizeof(keys[0]); i++)
    {
        std::wstring cmd;
        CHECK(SalRegExportBuildCommand(sys, FALSE, keys[i], tmp, cmd));
        std::vector<std::wstring> a = RegExportArgv486(cmd);
        CHECK(a.size() == 5);
        if (a.size() == 5)
        {
            CHECK(a[0] == L"C:\\Windows\\System32\\reg.exe");
            CHECK(a[1] == L"EXPORT");
            CHECK(a[2] == keys[i]);
            CHECK(a[3] == tmp);
            CHECK(a[4] == L"/y");
        }
    }
    // the negative control: before 486 a quote in the key changed the arguments
    {
        std::vector<std::wstring> a = RegExportArgv486(RegExportCommandBefore486(sys, keys[2], tmp));
        CHECK(!(a.size() == 4 && a[2] == keys[2])); // Quote"Key did not arrive as one argument
        a = RegExportArgv486(RegExportCommandBefore486(sys, keys[3], tmp));
        CHECK(a.size() != 4); // Inj" /y " added arguments
        a = RegExportArgv486(RegExportCommandBefore486(sys, keys[0], tmp));
        CHECK(a.size() == 4 && a[2] == keys[0]); // a plain key was fine
    }

    // exact form of a plain line
    {
        std::wstring cmd;
        CHECK(SalRegExportBuildCommand(L"C:\\Windows\\System32", FALSE, L"HKEY_CURRENT_USER\\a", L"C:\\x\\t.tmp", cmd));
        CHECK(cmd == L"\"C:\\Windows\\System32\\reg.exe\" EXPORT \"HKEY_CURRENT_USER\\a\" \"C:\\x\\t.tmp\" /y");
        CHECK(SalRegExportBuildCommand(L"C:\\Windows\\", TRUE, NULL, L"C:\\x\\t.tmp", cmd));
        CHECK(cmd == L"\"C:\\Windows\\regedit.exe\" /e \"C:\\x\\t.tmp\"");
        std::vector<std::wstring> a = RegExportArgv486(cmd);
        CHECK(a.size() == 3 && a[1] == L"/e" && a[2] == L"C:\\x\\t.tmp");
    }

    // refusals: no tool folder (never a bare program name), no key, no file, too long
    {
        std::wstring cmd = L"junk";
        CHECK(!SalRegExportBuildCommand(L"", FALSE, keys[0], tmp, cmd) && cmd.empty());
        CHECK(!SalRegExportBuildCommand(NULL, TRUE, NULL, tmp, cmd) && cmd.empty());
        CHECK(!SalRegExportBuildCommand(sys, FALSE, L"", tmp, cmd));
        CHECK(!SalRegExportBuildCommand(sys, FALSE, NULL, tmp, cmd));
        CHECK(!SalRegExportBuildCommand(sys, FALSE, keys[0], L"", cmd));
        CHECK(SalRegExportBuildCommand(sys, TRUE, L"", tmp, cmd)); // the key is not used for the whole registry

        std::wstring fixed;
        CHECK(SalRegExportBuildCommand(sys, FALSE, L"K", tmp, fixed));
        size_t room = SAL_REGEXPORT_MAX_CMDLINE - fixed.size(); // characters a key may add
        std::wstring longKey = L"K" + std::wstring(room, L'a');
        CHECK(SalRegExportBuildCommand(sys, FALSE, longKey.c_str(), tmp, cmd) && cmd.size() == SAL_REGEXPORT_MAX_CMDLINE);
        longKey.push_back(L'a');
        CHECK(!SalRegExportBuildCommand(sys, FALSE, longKey.c_str(), tmp, cmd) && cmd.empty()); // refused, never cut
        std::wstring quotes(20000, L'"');                                                         // each becomes \" - doubles
        CHECK(!SalRegExportBuildCommand(sys, FALSE, quotes.c_str(), tmp, cmd));
    }

    // --- the environment of regedit.exe
    {
        static const WCHAR blk[] = L"=C:=C:\\work\0Path=C:\\bin\0__compat_layer=Old\0TEMP=C:\\t\0";
        std::wstring out;
        CHECK(SalRegExportEnvWithVar(blk, L"__COMPAT_LAYER", L"RunAsInvoker", out));
        std::vector<std::wstring> e = RegExportEnvEntries486(out);
        CHECK(e.size() == 4);
        if (e.size() == 4)
        {
            CHECK(e[0] == L"=C:=C:\\work"); // the hidden drive entry kept
            CHECK(e[1] == L"Path=C:\\bin");
            CHECK(e[2] == L"TEMP=C:\\t"); // the old __compat_layer (any case) removed
            CHECK(e[3] == L"__COMPAT_LAYER=RunAsInvoker");
        }
        CHECK(out.size() >= 2 && out[out.size() - 1] == 0 && out[out.size() - 2] == 0); // the block ends with two NULs

        CHECK(SalRegExportEnvWithVar(NULL, L"__COMPAT_LAYER", L"RunAsInvoker", out));
        CHECK(out == std::wstring(L"__COMPAT_LAYER=RunAsInvoker\0\0", 29));

        static const WCHAR blk2[] = L"__COMPAT_LAYERX=1\0X__COMPAT_LAYER=2\0";
        CHECK(SalRegExportEnvWithVar(blk2, L"__COMPAT_LAYER", L"RunAsInvoker", out));
        CHECK(RegExportEnvEntries486(out).size() == 3); // only an exact name is replaced

        CHECK(!SalRegExportEnvWithVar(blk, L"", L"x", out));
        CHECK(!SalRegExportEnvWithVar(blk, L"A=B", L"x", out));
        CHECK(!SalRegExportEnvWithVar(blk, NULL, L"x", out));
    }

    // --- success: exit 0 and a non-empty file (regedit.exe ends with 0 without writing anything)
    CHECK(SalRegExportSucceeded(0, 214));
    CHECK(!SalRegExportSucceeded(0, 0));
    CHECK(!SalRegExportSucceeded(1, 214));
    CHECK(!SalRegExportSucceeded(1, 0));
    CHECK(!SalRegExportSucceeded(STILL_ACTIVE, 214));
}

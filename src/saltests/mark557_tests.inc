// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later
//
// mark557_tests.inc - feature 557 (files of external unpackers get the Mark of the Web away from the main thread and wherever the
// command writes): saltests of src/common/salzonework.h, salzonerun.h and salcmdpaths.h. Included by saltests.cpp.

// what one text names, the forms of a path parted by '|', the paths by a new line
static std::wstring NamedPaths557(const WCHAR* text, const WCHAR* dir = L"D:\\work\\out")
{
    std::vector<CSalCommandPath> paths;
    SalCommandPaths(text, dir, paths);
    std::wstring all;
    for (const CSalCommandPath& path : paths)
    {
        all += all.empty() ? L"" : L"\n";
        for (size_t i = 0; i < path.Forms.size(); i++)
            all += (i > 0 ? L"|" : L"") + path.Forms[i];
    }
    return all;
}

static void TestCommandPaths557()
{
    struct
    {
        const WCHAR* Text;
        const WCHAR* Paths;
    } cases[] = {
        {L"tar -xf \"D:\\a b\\x.tar\" -C \"E:\\out dir\"", L"D:\\a b\\x.tar\nE:\\out dir"},
        {L"cmd /c \"7z x D:\\a.7z -oE:\\my out && echo done\"", L"D:\\a.7z\nE:\\my out && echo done|E:\\my out && echo|E:\\my out &&|E:\\my out &|E:\\my out|E:\\my"},
        {L"cmd /c \"\"C:\\T\\t.exe\" -C \"D:\\o p\"\"", L"C:\\T\\t.exe\nD:\\o p|D:\\o"},
        {L"powershell -Command \"Expand-Archive a.zip 'D:\\out x'; exit\"", L"D:\\out x'; exit|D:\\out x';|D:\\out x'|D:\\out x|D:\\out"},
        {L"cmd /c \"C:\\x y\\un.cmd a b\"", L"C:\\x y\\un.cmd a b|C:\\x y\\un.cmd"},
        {L"p \"unpack C:\\a.zip,D:\\out\"", L"C:\\a.zip,|C:\\a.zip\nD:\\out"},
        {L"p --map=C:\\a.zip=D:\\out", L"C:\\a.zip=\nD:\\out"},
        {L"p \"D:\\out\\pkg_$name\" \"D:\\o2\\p$(Get-Date)\"", L"D:\\out\\pkg_$name|D:\\out\nD:\\o2\\p$(Get-Date)|D:\\o2"},
        {L"7z x -o\"D:\\out\\!sub!\" \"D:\\!new\\x!\"", L"D:\\out\\!sub!|D:\\out\nD:\\!new\\x!"},
        {L"7z x a.7z -o..", L"D:\\work\\out\\.."},
        {L"unrar x -op.. a.rar", L"D:\\work\\out\\.. a.rar|D:\\work\\out\\.."},
        {L"tar -C\\out", L"D:\\out"},
        {L"tar -C/d/out", L"d:\\out"},
        {L"tar -C/mnt/d/out", L"d:\\out"},
        {L"7z x -o.\\..\\out", L"D:\\work\\out\\..\\out"},
        {L"powershell -File .\\un.ps1", L"D:\\work\\out\\un.ps1"},
        {L"\\\\srv\\c$\\out", L"\\\\srv\\c$\\out"},
        {L"7z x -y -oD:\\out a.7z", L"D:\\out a.7z|D:\\out"},
        {L"7z x -y \"-oD:\\my out\" a.7z", L"D:\\my out"},
        {L"7z x -o\"\\\\srv\\share$\\out\" a", L"\\\\srv\\share$\\out"},
        {L"x \"//srv/share/out\"", L"\\\\srv\\share\\out"},
        {L"x \\\\srv", L""},
        {L"tar -C /d/out/sub", L"d:\\out\\sub"},
        {L"wsl tar -C '/mnt/d/my out'", L"d:\\my out"},
        {L"bash -c \"tar -C /cygdrive/e/o\"", L"e:\\o"},
        {L"cmd /c x.cmd /y /D:1", L""},
        {L"curl http://example.invalid/a/b https://example.invalid", L""},
        {L"x D:/fwd/out", L"D:\\fwd\\out"},
        {L"x \"D:\\\\esc\\\\out\"", L"D:\\esc\\out"},
        {L"x '\\\\\\\\srv\\\\share\\\\out'", L"\\\\srv\\share\\out"},
        {L"x \\root\\out", L"D:\\root\\out"},
        {L"x ..\\out", L"D:\\work\\out\\..\\out"},
        {L"x -o..\\out", L"D:\\work\\out\\..\\out"},
        {L"cd ..", L"D:\\work\\out\\.."},
        {L"echo Unpacking... done", L""},
        {L"copy D:\\out\\*.txt", L"D:\\out"},
        {L"x \"D:\\out\\%~n1\"", L"D:\\out\\%~n1|D:\\out"},
        {L"x \"D:\\out\\$name\\y\"", L"D:\\out\\$name\\y|D:\\out"},
        {L"x \"D:\\*\"", L"D:\\"},
        {L"x D:\\my out%n%", L"D:\\my out%n%|D:\\my|D:\\"},
        {L"x \\\\srv\\%n% \\\\srv\\sh\\%n% \\\\srv\\sh%n%", L"\\\\srv\\sh\\%n%|\\\\srv\\sh\n\\\\srv\\sh%n%"},
        {L"x \"-oD:\\100% done\\out\"", L"D:\\100% done\\out|D:\\100%|D:\\"},
        {L"x -oD:\\{a}\\my$b/c d", L"D:\\{a}\\my$b\\c|D:\\"},
        {L"x -destE:\\out \"-outputE:\\my out\"", L"E:\\out\nE:\\my out"},
        {L"powershell \"& {Expand-Archive a.zip D:\\my out}\"", L"D:\\my out}|D:\\my out|D:\\my"},
        {L"x D:\\it's\\out a", L"D:\\it's\\out a|D:\\it's\\out"},
        {L"PATH=C:\\bin;D:\\tools", L"C:\\bin\nD:\\tools"},
        {L"(cd /d D:\\out)", L"D:\\out"},
        {L"C:\\Program Files (x86)\\T\\t.exe x", L"C:\\Program Files (x86)\\T\\t.exe x|C:\\Program Files (x86)\\T\\t.exe|C:\\Program Files|C:\\Program"},
        {L"\\\\?\\D:\\out", L"D:\\out"},
        {L"", L""},
        {L"D:", L""},
        {L"\"", L""},
        {L"\\", L""},
        {L"\\\\", L""},
        {L"D|\\\\/ \\/\\$~~", L"D:\\$~~"}, // no server
        {L"x \\\\my srv\\sh a", L"\\\\my srv\\sh a|\\\\my srv\\sh"},
    };
    for (const auto& c : cases)
    {
        std::wstring got = NamedPaths557(c.Text);
        CHECK(got == c.Paths);
        if (got != c.Paths)
            printf("TestCommandPaths557: '%ls' gives '%ls'\n", c.Text, got.c_str());
    }
    // the same and more, read also as the program gets it: all that is named has to be there, and nothing of what stands behind the "!"
    struct
    {
        const WCHAR* Text;
        const WCHAR* Paths;
    } names[] = {
        {L"7z x -oD:\\Smith,John\\new", L"D:\\Smith,John\\new"},
        {L"7z x -oD:\\R&D\\new;b -y", L"D:\\R&D\\new;b"},
        {L"7z x -oD:\\a)b\\in -oD:\\boys'\\in -o..\\a,b", L"D:\\a)b\\in\nD:\\boys'\\in\nD:\\work\\out\\..\\a,b"},
        {L"cmd /c \"\"C:\\P F\\7z.exe\" x \"a.zip\" -o\"D:\\Smith, John\\new\"\"", L"C:\\P F\\7z.exe\nD:\\Smith, John\\new\n!D:\\Smith"},
        {L"cmd /s/c \"\"C:\\P F\\7z.exe\" x \"-oD:\\R & D; 'x) y\\new\" && echo done\"", L"D:\\R & D; 'x) y\\new\n!D:\\R\n!D:\\R & D"},
        {L"C:\\W\\cmd.exe /d /s /c \"call \"un.cmd\" \"a.zip\" \"D:\\Smith, John\\in\"\"", L"D:\\Smith, John\\in\n!D:\\Smith"},
        {L"start \"\" /wait cmd /v:on /c \"cmd /c \"7z x a -o\"D:\\a, b\"\"\"", L"D:\\a, b"},
        {L"cmd/c 7z x a.zip -oD:\\R^&D\\new & 7z x b \"-oD:\\b&c\"", L"D:\\R&D\\new\nD:\\b&c"},
        {L"cmd /c (7z x a -oE:\\one) & 7z x b -oE:\\t)o>D:\\log.txt", L"E:\\one\nE:\\t)o\nD:\\log.txt"},
        {L"7z x a.7z -oE:", L"E:\\"},
        {L"rar x a.rar E: F:new", L"E:\\\nF:\\new"},
        {L"7z x a.7z -oD:new", L"D:\\work\\out\\new"},
        {L"7z x -y -mx:9 -d:1 /D:1 /y a.7z", L"!D:\\1\n!D:\\\n!Y:\\\n!D:\\y"},
        {L"x \"D:\\env\"\\Tool\\ E:\\\"my new\"\\in -o\"F:\"\"\\my new\"\\in", L"D:\\env\\Tool\\\nE:\\my new\\in\nF:\\my new\\in\n!D:\\env\n!E:\\\n!D:\\Tool"},
        {L"C:\\\"Program Files\"\\7-Zip\\7z.exe x", L"C:\\Program Files\\7-Zip\\7z.exe\n!C:\\"},
        {L"7z x -o\"D:\\new\\\" -y", L"D:\\new\\"},
        {L"7z x -o\\\\?\\UNC\\srv\\share\\new -o\\\\?\\D:\\new", L"\\\\srv\\share\\new\nD:\\new"},
        {L"7z x -oold\\..\\..\\new", L"D:\\work\\out\\old\\..\\..\\new\n!D:\\..\\..\\new"},
        {L"7z x -osub\\dir -osub/d/dir", L"!D:\\dir\n!d:\\dir"},
        {L"D:\\bin\\own.cmd \"D:\\arc\\a.zip\" -oD:\\new\\link \"D:\\new\\stay\"", L"D:\\arc\\a.zip\nD:\\new\\link\nD:\\new\\stay\n!D:\\bin\n!D:\\new"},
        {L"7z x -o/new", L"D:\\new"},
        {L"unrar x a.rar -op\\new", L"D:\\new"},
        {L"x --to=\\new /out:D:\\o /out:..\\o DIR=..\\p --at=\\\\s\\h\\q", L"D:\\new\nD:\\o\nD:\\work\\out\\..\\o\nD:\\work\\out\\..\\p\n\\\\s\\h\\q"},
        {L"tar -C/d/a,b -C /cygdrive/e/c,d", L"d:\\a,b\ne:\\c,d"},
        {L"powershell -NoProfile Expand-Archive a.zip D:\\my` new", L"D:\\my new"},
        {L"powershell.exe -Command \"Expand-Archive a.zip 'D:\\boys'' b\\in'\"", L"D:\\boys' b\\in"},
        {L"pwsh -c \"Expand-Archive \\\"a b.zip\\\" -DestinationPath:\\\"D:\\my, new\\\"; exit\"", L"D:\\my, new\n!D:\\a"},
        {L"powershell -Command \"Expand-Archive a.zip \x201C" L"D:\\it is\\new\x201D\"", L"D:\\it is\\new"},
        {L"powershell -Command \"$p=@{Path='D:\\arc\\a.zip';DestinationPath='D:\\to\\new';Force=$true}; Expand-Archive @p\"", L"D:\\arc\\a.zip\nD:\\to\\new"},
        {L"7z x -o\"D:\\a b\"\\\"my new\"\\in", L"D:\\a b\\my new\\in"},
        {L"7z x -oE:\\\"my new\"\\in", L"E:\\my new\\in"},
        {L"tool \"-xf a.tar -C D:\\new -v\"", L"D:\\new"},
        {L"x -oD:\\a,b\\%NOSUCH557%", L"D:\\a,b\\%NOSUCH557%\nD:\\a,b"},
        {L"x \"D:\\Wow!, new\\*.txt\"", L"D:\\Wow!, new"},
        {L"curl http://example.invalid/a/../b?x=1", L"!D:\\work\\out\\http:\\example.invalid\\a\\..\\b"},
        {L"", L""},
        {L"cmd /c", L""},
        {L"cmd /c \"", L""},
        {L"-o", L""},
        {L"=", L""},
        {L"\\\\?\\", L""},
    };
    for (const auto& c : names)
    {
        std::vector<CSalCommandPath> paths;
        SalCommandNames(c.Text, L"D:\\work\\out", paths);
        const std::wstring want = c.Paths;
        for (size_t i = 0; i < want.size();)
        {
            const size_t end = min(want.find(L'\n', i), want.size());
            const bool no = want[i] == L'!';
            const std::wstring one = want.substr(i + no, end - i - no);
            const bool is = std::any_of(paths.begin(), paths.end(), [&](const CSalCommandPath& path)
                                        { return std::find(path.Forms.begin(), path.Forms.end() - (no && path.Part), one) != path.Forms.end() - (no && path.Part); }); // named whole, for a "!"
            CHECK(is == !no);
            if (is == no)
                printf("TestCommandNames557: '%ls': '%ls' is %s\n", c.Text, one.c_str(), no ? "there" : "missing");
            i = end + 1;
        }
        if (want.empty())
            CHECK(paths.empty());
    }
    CHECK(NamedPaths557(L"x \\root", L"\\\\s\\h\\x") == L"\\\\s\\h\\root" && NamedPaths557(L"x \\root", L"\\\\s\\h") == L"\\\\s\\h\\root");
    std::wstring odd = L"\\/:.\"' D%$~*|\r"; // no order of the signs ends badly
    unsigned seed = 557;
    for (int i = 0; i < 200000; i++)
    {
        std::wstring text;
        for (int j = 0; j < 12; j++)
        {
            seed = seed * 1103515245 + 12345;
            text += odd[(seed >> 16) % odd.size()];
        }
        std::vector<CSalCommandPath> paths;
        SalCommandNames(i % 3 == 0 ? L"cmd /c " + text : SalCommandText(text, i % 2 == 0 ? L"D:\\w" : L""), L"D:\\w", paths, nullptr, i % 5 == 0);
        for (const CSalCommandPath& path : paths)
        {
            for (const std::wstring& form : path.Forms)
            {
                if (form.size() < 3 || form[1] != L':' && form.compare(0, 2, L"\\\\") != 0)
                    CHECK(!"a path without a root");
            }
        }
    }

    SetEnvironmentVariableW(L"TC557DIR", L"D:\\env dir");
    CHECK(SalCommandText(L"x %TC557DIR%\\a %NOSUCH557%", L"") == L"x D:\\env dir\\a %NOSUCH557%");
    CHECK(SalCommandText(L"$env:TC557DIR\\a ${env:TC557DIR}b $env:NOSUCH557", L"") == L"D:\\env dir\\a D:\\env dirb $env:NOSUCH557");
    SetEnvironmentVariableW(L"TC557LIST", L"D:\\a;D:\\b");
    CHECK(SalCommandText(L"set PATH=C:\\t;%TC557LIST%", L"") == L"set PATH=C:\\t;%TC557LIST%"); // no folder to unpack into
    SetEnvironmentVariableW(L"TC557LIST", NULL);
    SetEnvironmentVariableW(L"TC557CUT", L"D:\\dir\\");
    CHECK(SalCommandText(L"%TC557CUT:~0,-1%\\a %TC557CUT:~3% %TC557CUT:~-4,3% %TC557CUT:~99% %TC557CUT:~x%", L"") == L"D:\\dir\\a dir\\ dir %TC557CUT:~99% %TC557CUT:~x%");
    SetEnvironmentVariableW(L"TC557CUT", NULL);
    CHECK(SalCommandText(L"%CD%\\..\\a $PWD\\b $PWDX", L"D:\\w") == L"D:\\w\\..\\a D:\\w\\b $PWDX" && SalCommandText(L"%CD%", L"") == L"%CD%");
    SetEnvironmentVariableW(L"TC557DIR", NULL);
}

// the removal of the temporary folder: what links in it lead to keeps its contents, attributes and times
static void TestZoneRemove557()
{
    WCHAR temp[MAX_PATH];
    CHECK(GetTempPathW(MAX_PATH, temp) != 0);
    const std::wstring plain = std::wstring(temp) + L"saltests557r_" + std::to_wstring(GetCurrentProcessId());
    const std::wstring net = plain[1] == L':' ? std::wstring(L"\\\\?\\UNC\\localhost\\") + plain[0] + L"$" + plain.substr(2) : std::wstring();
    auto put = [](const std::wstring& p, DWORD attributes)
    {
        HANDLE h = CreateFileW(p.c_str(), GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
        DWORD w;
        FILETIME old = {0, 0x01C00000};
        BOOL ok = h != INVALID_HANDLE_VALUE && WriteFile(h, "mine", 4, &w, NULL) && SetFileTime(h, NULL, NULL, &old);
        if (h != INVALID_HANDLE_VALUE)
            CloseHandle(h);
        return ok && SetFileAttributesW(p.c_str(), attributes);
    };
    auto whole = [](const std::wstring& p, DWORD attributes)
    {
        WIN32_FILE_ATTRIBUTE_DATA d;
        return GetFileAttributesExW(p.c_str(), GetFileExInfoStandard, &d) && d.nFileSizeLow == 4 && d.dwFileAttributes == attributes && d.ftLastWriteTime.dwHighDateTime == 0x01C00000;
    };
    auto exists = [](const std::wstring& p)
    { return GetFileAttributesW(p.c_str()) != INVALID_FILE_ATTRIBUTES; };
    for (int where = 0; where < 2; where++)
    {
        const std::wstring dir = L"\\\\?\\" + plain;
        const DWORD hidden = FILE_ATTRIBUTE_READONLY | FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_ARCHIVE;
        CHECK(CreateDirectoryW(dir.c_str(), NULL) && CreateDirectoryW((dir + L"\\mine").c_str(), NULL) && CreateDirectoryW((dir + L"\\mine\\deep").c_str(), NULL));
        CHECK(CreateDirectoryW((dir + L"\\tmp").c_str(), NULL) && CreateDirectoryW((dir + L"\\tmp\\d").c_str(), NULL));
        CHECK(put(dir + L"\\mine\\a.txt", hidden) && put(dir + L"\\mine\\b.txt", hidden) && put(dir + L"\\mine\\deep\\c.txt", FILE_ATTRIBUTE_ARCHIVE));
        CHECK(put(dir + L"\\tmp\\d\\ro.txt", FILE_ATTRIBUTE_READONLY) && put(dir + L"\\tmp\\x.txt", FILE_ATTRIBUTE_NORMAL));
        // another name of the user's file, read-only with it; a link to a file, read-only itself; a link to a folder; a junction
        CHECK(CreateHardLinkW((dir + L"\\tmp\\d\\hard.txt").c_str(), (dir + L"\\mine\\a.txt").c_str(), NULL) || GetLastError() == ERROR_INVALID_FUNCTION);
        BOOL links = CreateSymbolicLinkW((dir + L"\\tmp\\d\\file.lnk").c_str(), (plain + L"\\mine\\b.txt").c_str(), 2) && // unprivileged: in the developer mode
                     CreateSymbolicLinkW((dir + L"\\tmp\\d\\dir.lnk").c_str(), (plain + L"\\mine").c_str(), 2 | SYMBOLIC_LINK_FLAG_DIRECTORY);
        if (links)
        {
            HANDLE h = CreateFileW((dir + L"\\tmp\\d\\file.lnk").c_str(), FILE_WRITE_ATTRIBUTES, 7, NULL, OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT, NULL);
            FILE_BASIC_INFO info = {0};
            info.FileAttributes = FILE_ATTRIBUTE_READONLY;
            CHECK(SetFileInformationByHandle(h, FileBasicInfo, &info, sizeof(info)));
            CloseHandle(h);
        }
        else if (where == 0)
            printf("TestZoneRemove557: symbolic links cannot be made here, only a junction and a second name are tried\n");
        STARTUPINFOW si = {sizeof(si)};
        PROCESS_INFORMATION pi;
        std::wstring cmd = L"cmd.exe /c mklink /J \"" + plain + L"\\tmp\\junc\" \"" + plain + L"\\mine\" >nul";
        CHECK(CreateProcessW(NULL, &cmd[0], NULL, NULL, FALSE, CREATE_NO_WINDOW, NULL, NULL, &si, &pi) && WaitForSingleObject(pi.hProcess, 20000) == WAIT_OBJECT_0);
        CloseHandle(pi.hProcess);
        CloseHandle(pi.hThread);
        CHECK(exists(dir + L"\\tmp\\junc\\deep\\c.txt"));

        bool useNet = where == 1 && !net.empty() && exists(net + L"\\tmp");
        if (where == 1 && !useNet)
            printf("TestZoneRemove557: no network path to %%TEMP%%, that part says nothing\n");
        CSalZoneProgress p;
        SalZoneRemoveFolder(p, (useNet ? net : dir) + L"\\tmp\\");
        CHECK(whole(dir + L"\\mine\\a.txt", hidden) && whole(dir + L"\\mine\\b.txt", hidden) && whole(dir + L"\\mine\\deep\\c.txt", FILE_ATTRIBUTE_ARCHIVE));
        CHECK(!exists(dir + L"\\tmp"));

        // a folder that is a link is not the program's
        CHECK(exists(dir + L"\\tmp") || CreateDirectoryW((dir + L"\\tmp").c_str(), NULL));
        cmd = L"cmd.exe /c rd \"" + plain + L"\\tmp\" & mklink /J \"" + plain + L"\\tmp\" \"" + plain + L"\\mine\" >nul";
        CHECK(CreateProcessW(NULL, &cmd[0], NULL, NULL, FALSE, CREATE_NO_WINDOW, NULL, NULL, &si, &pi) && WaitForSingleObject(pi.hProcess, 20000) == WAIT_OBJECT_0);
        CloseHandle(pi.hProcess);
        CloseHandle(pi.hThread);
        SalZoneRemoveFolder(p, (useNet ? net : dir) + L"\\tmp\\");
        CHECK(whole(dir + L"\\mine\\a.txt", hidden) && whole(dir + L"\\mine\\deep\\c.txt", FILE_ATTRIBUTE_ARCHIVE));
        RemoveDirectoryW((dir + L"\\tmp").c_str());
        SalZoneRemoveFolder(p, dir + L"\\");
        CHECK(!exists(dir));
    }
}

static void TestZoneRun557()
{
    WCHAR temp[MAX_PATH];
    CHECK(GetTempPathW(MAX_PATH, temp) != 0);
    const std::wstring plain = std::wstring(temp) + L"saltests557_" + std::to_wstring(GetCurrentProcessId()), dir = L"\\\\?\\" + plain, S = L":Zone.Identifier";
    std::string plainU8(plain.size() * 3, 0);
    plainU8.resize(WideCharToMultiByte(CP_UTF8, 0, plain.data(), (int)plain.size(), &plainU8[0], (int)plainU8.size(), NULL, NULL));
    auto put = [](const std::wstring& p, const std::string& text, DWORD how = CREATE_ALWAYS)
    {
        HANDLE h = CreateFileW(p.c_str(), GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, how, 0, NULL);
        DWORD w;
        BOOL ok = h != INVALID_HANDLE_VALUE && WriteFile(h, text.data(), (DWORD)text.size(), &w, NULL);
        if (h != INVALID_HANDLE_VALUE)
            CloseHandle(h);
        return ok;
    };
    auto marked = [&](const std::wstring& name)
    { return GetFileAttributesW((dir + name + S).c_str()) != INVALID_FILE_ATTRIBUTES; };
    auto make = [&](const WCHAR* name)
    { return CreateDirectoryW((dir + name).c_str(), NULL); };
    auto folderTime = [&](const WCHAR* name, bool set)
    {
        LARGE_INTEGER t = {0};
        HANDLE h = CreateFileW((dir + name).c_str(), FILE_READ_ATTRIBUTES | FILE_WRITE_ATTRIBUTES, 7, NULL, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, NULL);
        FILETIME old = {0, 0x01C00000};
        if (set)
            SetFileTime(h, NULL, NULL, &old);
        GetFileTime(h, NULL, NULL, (FILETIME*)&t);
        CloseHandle(h);
        return t.QuadPart;
    };
    auto remove = [&]
    {
        CSalZoneProgress p;
        SalZoneRemoveFolder(p, dir + L"\\");
    };

    CHECK(CreateDirectoryW(dir.c_str(), NULL) && make(L"\\arc") && make(L"\\out") && make(L"\\out\\sub") && make(L"\\named") && make(L"\\real") && make(L"\\real\\deep") && make(L"\\bin") && make(L"\\tmp") && make(L"\\tmp\\d"));
    CHECK(put(dir + L"\\arc\\a.zip", "zip") && put(dir + L"\\arc\\mine.txt", "1") && put(dir + L"\\named\\mine.txt", "1") && put(dir + L"\\real\\mine.txt", "1") && put(dir + L"\\real\\deep\\over.txt", "1"));
    if (!put(dir + L"\\arc\\a.zip" + S, "[ZoneTransfer]\r\nZoneId=3\r\n"))
    {
        printf("skipping TestZoneRun557 (%%TEMP%% has no named streams)\n");
        remove();
        return;
    }
    {
        STARTUPINFOW si = {sizeof(si)};
        PROCESS_INFORMATION pi;
        std::wstring cmd = L"cmd.exe /c mklink /J \"" + plain + L"\\out\\sub\\junc\" \"" + plain + L"\\real\" >nul";
        CHECK(CreateProcessW(NULL, &cmd[0], NULL, NULL, FALSE, CREATE_NO_WINDOW, NULL, NULL, &si, &pi) && WaitForSingleObject(pi.hProcess, 20000) == WAIT_OBJECT_0);
        CloseHandle(pi.hProcess);
        CloseHandle(pi.hThread);
    }
    Sleep(50); // the files above are older than the start

    // a command of the user: the target, the archive's folder, a named folder that is there and one that is not, a junction in the target
    {
        CSalZoneRun run;
        run.Archive = dir + L"\\arc\\a.zip";
        run.Mark.Read(run.Archive.c_str());
        run.Target = run.WorkDir = dir + L"\\out";
        run.Command = L"cmd.exe /c " + plain + L"\\bin\\own.cmd \"" + plain + L"\\arc\\a.zip\" -o\"" + plain + L"\\named\" \"" + plain + L"\\later\\in\" >" + plain + L"\\list.txt";
        LONGLONG was = folderTime(L"\\out", true);
        run.Prepare();
        CHECK(run.GetPlaceCount() == 3 && run.GetWatchCount() == 1 && folderTime(L"\\out", false) == was);
        CHECK(put(dir + L"\\out\\new.txt", "x") && put(dir + L"\\arc\\beside.txt", "x") && put(dir + L"\\named\\n.txt", "x"));
        CHECK(make(L"\\later") && make(L"\\later\\in") && put(dir + L"\\later\\in\\l.txt", "x") && put(dir + L"\\list.txt", "x"));
        CHECK(put(dir + L"\\out\\sub\\junc\\j.txt", "x") && put(dir + L"\\real\\deep\\over.txt", "2", OPEN_EXISTING));
        CHECK(put(dir + L"\\bin\\elsewhere.txt", "x")); // nobody named this folder, only the program in it
        run.Finish(false);
        CHECK(run.Progress.GetFailed() == 0 && !run.HasLost());
        for (const WCHAR* f : {L"\\out\\new.txt", L"\\arc\\beside.txt", L"\\named\\n.txt", L"\\later\\in\\l.txt", L"\\list.txt", L"\\real\\j.txt", L"\\real\\deep\\over.txt"})
        {
            CHECK(marked(f));
            if (!marked(f))
                printf("TestZoneRun557: %ls has no mark\n", f);
        }
        for (const WCHAR* f : {L"\\arc\\mine.txt", L"\\named\\mine.txt", L"\\real\\mine.txt", L"\\bin\\elsewhere.txt"})
            CHECK(!marked(f));
    }
    // the programs' data below the archive's folder: left alone, but not a folder in it that the command names
    {
        WCHAR was[MAX_PATH];
        CHECK(GetEnvironmentVariableW(L"APPDATA", was, _countof(was)) != 0 && SetEnvironmentVariableW(L"APPDATA", (plain + L"\\arc\\data").c_str()) && make(L"\\arc\\data"));
        CSalZoneRun run;
        run.Archive = dir + L"\\arc\\a.zip";
        run.Mark.Read(run.Archive.c_str());
        run.Target = run.WorkDir = dir + L"\\out";
        run.Command = L"x -o\"" + plain + L"\\arc\\data\\made\"";
        Sleep(30); // what was changed before counts by its time where a link leads
        run.Prepare();
        CHECK(make(L"\\arc\\data\\made") && put(dir + L"\\arc\\data\\made\\f.txt", "x") && put(dir + L"\\arc\\data\\other.txt", "x"));
        run.Finish(false);
        SetEnvironmentVariableW(L"APPDATA", was);
        CHECK(marked(L"\\arc\\data\\made\\f.txt") && !marked(L"\\arc\\data\\other.txt"));
    }
    // a command that says where to unpack: the temporary folder, the target it runs in, the folder of the archive, and what it names else
    {
        CSalZoneRun run;
        run.Archive = dir + L"\\arc\\a.zip";
        run.Mark.Read(run.Archive.c_str());
        run.Target = run.WorkDir = dir + L"\\out";
        run.TempFolder = dir + L"\\tmp";
        run.Command = L"tar -xf \"" + plain + L"\\arc\\a.zip\" -C \"" + plain + L"\\tmp\" \"" + plain + L"\\named\"";
        Sleep(30); // what was changed before counts by its time where a link leads
        run.Prepare();
        CHECK(run.GetPlaceCount() == 3 && run.Elsewhere != 0);
        CHECK(put(dir + L"\\tmp\\d\\t.txt", "x") && put(dir + L"\\tmp\\t2.txt", "x") && put(dir + L"\\named\\n2.txt", "x") && put(dir + L"\\out\\log.txt", "x") && put(dir + L"\\arc\\list2.txt", "x"));
        run.Finish(true);
        CHECK(run.Progress.GetFailed() == 0 && marked(L"\\tmp\\d\\t.txt") && marked(L"\\tmp\\t2.txt") && marked(L"\\named\\n2.txt") && marked(L"\\out\\log.txt") && marked(L"\\arc\\list2.txt"));
        CHECK(run.Progress.GetMarked() == 5 && run.Elsewhere == 0);
        run.RemoveTemp();
        CHECK(GetFileAttributesW((dir + L"\\tmp").c_str()) == INVALID_FILE_ATTRIBUTES);
    }
    // the temporary folder of an unpack that failed gets nothing; Cancel leaves the rest without the mark
    {
        CHECK(make(L"\\tmp"));
        BOOL ok = TRUE;
        for (int i = 0; i < 500; i++)
            ok &= put(dir + L"\\tmp\\f" + std::to_wstring(i), "x");
        CHECK(ok && put(dir + L"\\bin\\own.cmd.x", "x"));
        Sleep(50);
        for (int how = 0; how < 3; how++)
        {
            CSalZoneRun run;
            run.Archive = dir + L"\\arc\\a.zip";
            run.Mark.Read(run.Archive.c_str());
            run.TempFolder = dir + L"\\tmp";
            run.Target = run.WorkDir = dir + L"\\out";
            run.Command = L"\"" + plain + L"\\bin\\own.cmd.x\" \"" + plain + L"\\arc\\a.zip\" \"" + plain + L"\\tmp\"";
            run.Prepare();
            CHECK(run.Elsewhere != 0); // not known yet
            if (how == 1)
                run.Progress.Cancel();
            run.Finish(how != 0);
            CHECK((run.Elsewhere != 0) == (how == 1)); // stopped before all the other places were looked at
            CHECK(run.Progress.GetFailed() == 0 && run.Progress.GetMarked() == (how == 2 ? 500 : 0) && marked(L"\\tmp\\f7") == (how == 2));
        }
    }
    // Cancel ends a call that waits for a program that does not answer: a server that does not looks the same
    {
        HANDLE held = CreateFileW((dir + L"\\tmp\\stuck" + S).c_str(), GENERIC_READ | GENERIC_WRITE, 7, NULL, OPEN_ALWAYS, FILE_FLAG_OVERLAPPED, NULL);
        OVERLAPPED ov = {0};
        CHECK(!DeviceIoControl(held, FSCTL_REQUEST_BATCH_OPLOCK, NULL, 0, NULL, 0, NULL, &ov) && GetLastError() == ERROR_IO_PENDING);
        CSalZoneRun run;
        run.Archive = dir + L"\\arc\\a.zip";
        run.Mark.Read(run.Archive.c_str());
        run.TempFolder = dir + L"\\tmp";
        std::thread worker([&]
                           { CSalZoneProgress::CThread thread(run.Progress); run.Prepare(); run.Finish(true); });
        Sleep(1000);
        ULONGLONG start = GetTickCount64();
        HANDLE h = (HANDLE)worker.native_handle();
        CHECK(WaitForSingleObject(h, 0) == WAIT_TIMEOUT);
        while (WaitForSingleObject(h, 50) != WAIT_OBJECT_0 && GetTickCount64() - start < 5000)
            run.Progress.Cancel();
        CHECK(GetTickCount64() - start < 2000);
        CloseHandle(held); // ends it in any case
        worker.join();
    }
    // the folder of the program goes, what a link in it leads to stays; read-only files go too
    {
        CHECK(make(L"\\tmp\\deep") && put(dir + L"\\tmp\\deep\\ro.txt", "x") && SetFileAttributesW((dir + L"\\tmp\\deep\\ro.txt").c_str(), FILE_ATTRIBUTE_READONLY));
        CHECK(MoveFileW((dir + L"\\out\\sub\\junc").c_str(), (dir + L"\\tmp\\deep\\junc").c_str()));
        CSalZoneProgress p;
        SalZoneRemoveFolder(p, dir + L"\\tmp\\");
        CHECK(GetFileAttributesW((dir + L"\\tmp").c_str()) == INVALID_FILE_ATTRIBUTES && GetFileAttributesW((dir + L"\\real\\mine.txt").c_str()) != INVALID_FILE_ATTRIBUTES);
    }
    remove();
    CHECK(GetFileAttributesW(dir.c_str()) == INVALID_FILE_ATTRIBUTES);
    CHECK(SalZonePlainPath(L"\\\\?\\UNC\\s\\h\\x") == L"\\\\s\\h\\x" && SalZonePlainPath(L"\\\\?\\D:\\x") == L"D:\\x");
    CHECK(SalZoneExactPath(L"D:\\new\\") == L"\\\\?\\D:\\new" && SalZoneExactPath(L"D:\\") == L"\\\\?\\D:\\" && SalZoneExactPath(L"\\\\s\\h\\x\\\\") == L"\\\\?\\UNC\\s\\h\\x");
    CHECK(SalZoneLiteralPath(L"D:\\a.\\.\\b \\..\\c. ") == L"\\\\?\\D:\\a.\\c. " && SalZoneLiteralPath(L"D:\\..\\..") == L"\\\\?\\D:\\" && SalZoneLiteralPath(L"\\\\s\\h\\..\\x.\\") == L"\\\\?\\UNC\\s\\h\\x.");
    CHECK(SalZoneLiteralPath(L"") == L"" && SalZoneLiteralPath(L"\\\\s") == L"" && SalZoneLiteralPath(L"x\\y") == L"");
    CHECK(SalZoneExactPath(L"\\\\s\\h\\a\\..\\x") == L"\\\\?\\UNC\\s\\h\\x" && SalZoneExactPath(L"D:\\a\\.\\x.") == L"\\\\?\\D:\\a\\x");
    CHECK(SalZoneIsBelow(L"\\\\?\\D:\\A\\b", L"\\\\?\\d:\\a\\") && SalZoneIsBelow(L"\\\\?\\D:\\a", L"\\\\?\\d:\\a\\") && !SalZoneIsBelow(L"\\\\?\\D:\\ab", L"\\\\?\\d:\\a\\") && !SalZoneIsBelow(L"\\\\?\\D:\\", L"\\\\?\\d:\\a\\"));
}

// runs the command by cmd.exe; 'plain' = a path of its own in it, so no output code page matters
static void Cmd557(const std::wstring& what)
{
    STARTUPINFOW si = {sizeof(si)};
    PROCESS_INFORMATION pi;
    std::wstring cmd = L"cmd.exe /c " + what + L" >nul 2>nul";
    CHECK(CreateProcessW(NULL, &cmd[0], NULL, NULL, FALSE, CREATE_NO_WINDOW, NULL, NULL, &si, &pi) && WaitForSingleObject(pi.hProcess, 20000) == WAIT_OBJECT_0);
    CloseHandle(pi.hProcess);
    CloseHandle(pi.hThread);
}

// found by the review of 557: each file once, however the watched folders lie; folders without rights; a target that is exchanged; long lines
static void TestZonePlaces557()
{
    WCHAR temp[MAX_PATH];
    CHECK(GetTempPathW(MAX_PATH, temp) != 0);
    const std::wstring plain = std::wstring(temp) + L"saltests557p_" + std::to_wstring(GetCurrentProcessId()), local = L"\\\\?\\" + plain, S = L":Zone.Identifier";
    const std::wstring plainNet = plain[1] == L':' ? std::wstring(L"\\\\localhost\\") + plain[0] + L"$" + plain.substr(2) : std::wstring();
    auto put = [](const std::wstring& p, const std::string& text = "x")
    {
        HANDLE h = CreateFileW(p.c_str(), GENERIC_WRITE, 7, NULL, CREATE_ALWAYS, 0, NULL);
        DWORD w;
        BOOL ok = h != INVALID_HANDLE_VALUE && WriteFile(h, text.data(), (DWORD)text.size(), &w, NULL);
        if (h != INVALID_HANDLE_VALUE)
            CloseHandle(h);
        return ok;
    };
    auto marked = [&](const std::wstring& p)
    { return GetFileAttributesW((p + S).c_str()) != INVALID_FILE_ATTRIBUTES; };
    CHECK(CreateDirectoryW(local.c_str(), NULL));
    bool streams = put(local + L"\\s.txt") && put(local + L"\\s.txt" + S) && DeleteFileW((local + L"\\s.txt" + S).c_str());
    for (int where = 0; where < 2 && streams; where++)
    {
        const std::wstring base = where == 0 ? plain : plainNet, dir = where == 0 ? local : L"\\\\?\\UNC\\" + (plainNet.empty() ? plainNet : plainNet.substr(2));
        if (where == 1 && (plainNet.empty() || GetFileAttributesW(dir.c_str()) == INVALID_FILE_ATTRIBUTES))
        {
            printf("TestZonePlaces557: no network path to %%TEMP%%, that part says nothing\n");
            break;
        }
        auto begin = [&](CSalZoneRun& run, const std::wstring& arc, const std::wstring& target, const std::wstring& command)
        {
            run.Archive = arc;
            run.Mark.Read(run.Archive.c_str());
            run.Target = run.WorkDir = target;
            run.Command = command;
            Sleep(30); // what was changed before counts by its time where a link leads
            run.Prepare();
        };
        // the archive in the folder above the target, a named folder in the target and one above both, a named file
        CHECK(CreateDirectoryW((dir + L"\\dl").c_str(), NULL) && CreateDirectoryW((dir + L"\\dl\\a").c_str(), NULL) && CreateDirectoryW((dir + L"\\dl\\a\\in").c_str(), NULL));
        CHECK(put(dir + L"\\dl\\a.zip") && put(dir + L"\\dl\\a.zip" + S, "[ZoneTransfer]\r\nZoneId=3\r\n") && put(dir + L"\\dl\\a\\log.txt"));
        Sleep(50);
        for (int above = 0; above < 2; above++)
        {
            CSalZoneRun run;
            begin(run, dir + L"\\dl\\a.zip", dir + L"\\dl\\a", L"x \"" + base + L"\\dl\\a\\in\" \"" + base + L"\\dl\\a\\log.txt\"" + (above ? L" -w\"" + base + L"\"" : L""));
            CHECK(run.GetPlaceCount() == 3 + (size_t)above && run.GetWatchCount() == 1);
            BOOL ok = put(dir + L"\\dl\\a\\log.txt") && put(dir + L"\\dl\\beside.txt");
            for (int i = 0; i < 10; i++)
                ok &= put(dir + L"\\dl\\a\\in\\f" + std::to_wstring(i)) && put(dir + L"\\dl\\a\\g" + std::to_wstring(i));
            run.Finish(false);
            CHECK(ok && run.Progress.GetMarked() == 22 && run.Progress.GetFailed() == 0 && !marked(dir + L"\\s.txt"));
            if (run.Progress.GetMarked() != 22)
                printf("TestZonePlaces557: %d, marked %d\n", where * 10 + above, run.Progress.GetMarked());
            for (const WCHAR* f : {L"\\a\\log.txt", L"\\beside.txt", L"\\a\\in\\f0", L"\\a\\g9"})
                CHECK(marked(dir + L"\\dl" + f) && DeleteFileW((dir + L"\\dl" + f + S).c_str()));
        }
        // moved out of the target one by one, and the target itself moved; another program's file that has the name of one deleted before gets no mark
        CHECK(CreateDirectoryW((dir + L"\\mv").c_str(), NULL) && CreateDirectoryW((dir + L"\\mv\\out").c_str(), NULL) && CreateDirectoryW((dir + L"\\mv\\to").c_str(), NULL) && put(dir + L"\\mv\\out\\mine.txt"));
        {
            CSalZoneRun run;
            begin(run, dir + L"\\dl\\a.zip", dir + L"\\mv\\out", L"");
            BOOL ok = MoveFileW((dir + L"\\mv\\out\\mine.txt").c_str(), (dir + L"\\mv\\to\\mine.txt").c_str());
            for (int i = 0; i < 20; i++)
            {
                const std::wstring name = L"\\f" + std::to_wstring(i);
                ok = ok && put(dir + L"\\mv\\out" + name) && MoveFileW((dir + L"\\mv\\out" + name).c_str(), (dir + L"\\mv\\to" + name).c_str());
            }
            CHECK(ok && put(dir + L"\\mv\\out\\index.js") && DeleteFileW((dir + L"\\mv\\out\\index.js").c_str()));
            Sleep(100); // a server can report it late
            CHECK(put(dir + L"\\mv\\to\\other.txt") && put(dir + L"\\mv\\to\\index.js"));
            CHECK(put(dir + L"\\mv\\out\\stays.txt") && MoveFileW((dir + L"\\mv\\out").c_str(), (dir + L"\\mv\\to\\out").c_str()) && put(dir + L"\\mv\\to\\out\\late.txt"));
            run.Finish(false);
            int n = 0;
            for (int i = 0; i < 20; i++)
                n += marked(dir + L"\\mv\\to\\f" + std::to_wstring(i));
            // the disk is shared with other programs: without the numbers one of their changes can come between the two reports
            CHECK((where == 0 && !CSalZoneWatch::NoNumbers ? n == 20 : n >= 10) || run.HasLost());
            if (n != 20)
                printf("TestZonePlaces557: %d: %d of 20 files moved out have the mark\n", where, n);
            CHECK(!marked(dir + L"\\mv\\to\\mine.txt") && !marked(dir + L"\\mv\\to\\index.js") && !marked(dir + L"\\mv\\to\\other.txt") && run.Progress.GetFailed() == 0);
            CHECK(where == 1 || marked(dir + L"\\mv\\to\\out\\stays.txt") && marked(dir + L"\\mv\\to\\out\\late.txt"));
        }
        // the target is renamed while the program runs and another one made in its place: both have files of it
        {
            CSalZoneRun run;
            begin(run, dir + L"\\dl\\a.zip", dir + L"\\dl\\a\\in", L"");
            Cmd557(L"echo x>\"" + plain + L"\\dl\\a\\in\\before.txt\" & ren \"" + plain + L"\\dl\\a\\in\" old & md \"" + plain + L"\\dl\\a\\in\"");
            // the client of a server can keep a folder open for a moment after the program has closed it (seen with ten tests at once)
            int tries = 0;
            while (GetFileAttributesW((local + L"\\dl\\a\\old").c_str()) == INVALID_FILE_ATTRIBUTES && ++tries <= 100)
            {
                Sleep(50);
                if (MoveFileW((local + L"\\dl\\a\\in").c_str(), (local + L"\\dl\\a\\old").c_str()))
                    CHECK(CreateDirectoryW((local + L"\\dl\\a\\in").c_str(), NULL));
            }
            CHECK(tries == 0 || where == 1 && tries <= 100);
            if (tries != 0)
                printf("TestZonePlaces557: the folder could be renamed after %d ms\n", tries * 50);
            CHECK(put(dir + L"\\dl\\a\\in\\after.txt"));
            run.Finish(false);
            CHECK(run.Progress.GetFailed() == 0 && marked(dir + L"\\dl\\a\\in\\after.txt") && marked(dir + L"\\dl\\a\\old\\before.txt"));
        }
        // the archive in a folder where the user may only read, with files of others in it; a named folder that cannot even be listed
        CHECK(CreateDirectoryW((dir + L"\\ro").c_str(), NULL) && CreateDirectoryW((dir + L"\\ro\\sub").c_str(), NULL) && CreateDirectoryW((dir + L"\\ro\\no").c_str(), NULL) && CreateDirectoryW((dir + L"\\box").c_str(), NULL) &&
              CreateDirectoryW((dir + L"\\t").c_str(), NULL));
        CHECK(put(dir + L"\\ro\\a.zip") && put(dir + L"\\ro\\a.zip" + S, "[ZoneTransfer]\r\nZoneId=3\r\n") && put(dir + L"\\ro\\sub\\theirs.txt") && put(dir + L"\\ro\\sub\\theirs2.txt"));
        Cmd557(L"icacls \"" + plain + L"\\ro\" /deny *S-1-1-0:(OI)(CI)(WD,AD,WA,WEA) & icacls \"" + plain + L"\\ro\\no\" /deny *S-1-1-0:(RD) & icacls \"" + plain + L"\\box\" /deny *S-1-1-0:(RD)");
        CHECK(!put(dir + L"\\ro\\try.txt"));
        for (int box = 0; box < 3; box++) // 0: not named, 1: nothing is written there, 2: a file is
        {
            CSalZoneRun run;
            begin(run, dir + L"\\ro\\a.zip", dir + L"\\t", L"x -l\"" + base + L"\\ro\\no\"" + (box ? L" \"" + base + L"\\box\"" : L""));
            CHECK(put(dir + L"\\t\\1.txt") && put(dir + L"\\t\\2.txt") && (box < 2 || put(dir + L"\\box\\hidden.txt")));
            ULONGLONG start = GetTickCount64();
            run.Finish(false);
            std::wstring first;
            DWORD err = run.Progress.GetFirst(&first);
            // what is written into 'box' is marked, or that is said: a server does not tell of a single file in such a folder
            const int failed = run.Progress.GetFailed();
            const bool ok = run.Progress.GetMarked() == (box == 2 && failed == 0 ? 3 : 2) && (failed == 0 || failed == 1 && box == 2 && where == 1) && GetTickCount64() - start < 5000;
            CHECK(ok);
            if (!ok)
                printf("TestZonePlaces557: %d: failed %d, error %u, %ls\n", where * 10 + box, run.Progress.GetFailed(), err, first.c_str());
            CHECK(DeleteFileW((dir + L"\\t\\1.txt").c_str()) && DeleteFileW((dir + L"\\t\\2.txt").c_str()));
        }
        Cmd557(L"icacls \"" + plain + L"\\box\" /reset & icacls \"" + plain + L"\\ro\\no\" /reset & icacls \"" + plain + L"\\ro\" /reset & icacls \"" + plain + L"\\ro\" /reset /t");
        for (const WCHAR* sub : {L"\\dl", L"\\mv", L"\\ro", L"\\box", L"\\t"})
        {
            CSalZoneProgress p;
            SalZoneRemoveFolder(p, local + sub + L"\\");
            CHECK(GetFileAttributesW((local + sub).c_str()) == INVALID_FILE_ATTRIBUTES);
        }
    }
    // the longest command Windows takes, of nothing but paths: quickly and without much memory
    for (const WCHAR* part : {L"/c/a ", L"..\\b ", L"\\x ", L"%TEMP%\\c ", L"D:\\a&"})
    {
        CSalZoneRun run;
        run.Archive = local + L"\\a.zip";
        run.WorkDir = local;
        while (run.Command.size() < 32700)
            run.Command += part;
        ULONGLONG start = GetTickCount64();
        run.Prepare();
        ULONGLONG took = GetTickCount64() - start;
        CHECK(took < 30000); // 1 to 2 s alone; on a busy machine several times that
        if (took >= 30000)
            printf("TestZonePlaces557: a command of '%ls' was read in %u ms\n", part, (unsigned)took);
    }
    CSalZoneProgress p;
    SalZoneRemoveFolder(p, local + L"\\");
    CHECK(GetFileAttributesW(local.c_str()) == INVALID_FILE_ATTRIBUTES);
}

// the second review of 557: what counts outside of the target, and when Cancel has to say something
static void TestZoneRules557()
{
    WCHAR temp[MAX_PATH], was[MAX_PATH], profile[MAX_PATH];
    CHECK(GetTempPathW(MAX_PATH, temp) != 0);
    const std::wstring plain = std::wstring(temp) + L"saltests557q_" + std::to_wstring(GetCurrentProcessId()), dir = L"\\\\?\\" + plain, S = L":Zone.Identifier";
    auto put = [&](const WCHAR* name, const std::string& text = "x")
    {
        HANDLE h = CreateFileW((dir + name).c_str(), GENERIC_WRITE, 7, NULL, CREATE_ALWAYS, 0, NULL);
        DWORD w;
        BOOL ok = h != INVALID_HANDLE_VALUE && WriteFile(h, text.data(), (DWORD)text.size(), &w, NULL);
        if (h != INVALID_HANDLE_VALUE)
            CloseHandle(h);
        return ok;
    };
    auto make = [&](const WCHAR* name)
    { return CreateDirectoryW((dir + name).c_str(), NULL); };
    auto marked = [&](const WCHAR* name)
    { return GetFileAttributesW((dir + name + S).c_str()) != INVALID_FILE_ATTRIBUTES; };
    auto begin = [&](CSalZoneRun& run, const std::wstring& command, const WCHAR* archive = L"\\arc\\a.zip", const WCHAR* target = L"\\out")
    {
        run.Archive = dir + archive;
        run.Mark.Read((dir + L"\\arc\\a.zip").c_str());
        run.Target = run.WorkDir = dir + target;
        run.Command = command;
        Sleep(30); // what was changed before counts by its time where a link leads
        run.Prepare();
    };
    for (const WCHAR* name : {L"", L"\\arc", L"\\out", L"\\out\\in", L"\\data", L"\\data\\app", L"\\data\\named", L"\\other", L"\\home", L"\\home\\old", L"\\deep", L"\\deep\\old"})
        CHECK(make(name));
    if (!put(L"\\arc\\a.zip") || !put(L"\\arc\\a.zip:Zone.Identifier", "[ZoneTransfer]\r\nZoneId=3\r\n"))
    {
        printf("skipping TestZoneRules557 (%%TEMP%% has no named streams)\n");
        CSalZoneProgress p;
        SalZoneRemoveFolder(p, dir + L"\\");
        return;
    }
    CHECK(put(L"\\other\\over.txt") && put(L"\\other\\kept.txt") && put(L"\\home\\a.zip"));
    Cmd557(L"mklink /J \"" + plain + L"\\out\\toapp\" \"" + plain + L"\\data\\app\" & mklink /J \"" + plain + L"\\out\\toarc\" \"" + plain + L"\\arc\" & mklink /J \"" + plain + L"\\arclink\" \"" + plain + L"\\out\\in\"");
    CHECK(GetEnvironmentVariableW(L"APPDATA", was, _countof(was)) != 0 && GetEnvironmentVariableW(L"USERPROFILE", profile, _countof(profile)) != 0);
    CHECK(SetEnvironmentVariableW(L"APPDATA", (plain + L"\\data").c_str()) && SetEnvironmentVariableW(L"USERPROFILE", (plain + L"\\home").c_str()));
    Sleep(50);

    // a named file counts when it was changed; a junction does not lead back to the programs' data; a folder in them that the command names does
    {
        CSalZoneRun run;
        begin(run, L"x \"" + plain + L"\\other\\over.txt\" \"" + plain + L"\\other\\kept.txt\" \"" + plain + L"\\data\\named\"");
        CHECK(put(L"\\other\\over.txt", "2") && put(L"\\out\\toapp\\theirs.txt") && put(L"\\data\\named\\n.txt") && put(L"\\out\\toarc\\j.txt"));
        run.Finish(false);
        CHECK(marked(L"\\other\\over.txt") && !marked(L"\\other\\kept.txt") && !marked(L"\\data\\app\\theirs.txt") && marked(L"\\data\\named\\n.txt") && marked(L"\\arc\\j.txt"));
        CHECK(run.Progress.GetMarked() == 3 && run.Progress.GetFailed() == 0 && run.Elsewhere == 0);
    }
    // the archive's folder is one in the target, reached by another way: each file once
    {
        CSalZoneRun run;
        begin(run, L"x", L"\\arclink\\a.zip");
        CHECK(run.GetPlaceCount() == 2 && put(L"\\out\\in\\1.txt") && put(L"\\arclink\\2.txt"));
        run.Finish(false);
        CHECK(run.Progress.GetMarked() == 2 && run.Progress.GetFailed() == 0);
    }
    {
        CSalZoneRun run; // and the other way round
        begin(run, L"x \"" + plain + L"\\out\"", L"\\arc\\a.zip", L"\\arclink");
        CHECK(run.GetPlaceCount() == 3 && put(L"\\out\\in\\3.txt") && put(L"\\out\\4.txt"));
        run.Finish(false);
        CHECK(run.Progress.GetMarked() == 2 && run.Progress.GetFailed() == 0);
        CHECK(run.GetShown(dir + L"\\out\\in\\3.txt") == dir + L"\\arclink\\3.txt" && run.GetShown(dir + L"\\out\\4.txt") == dir + L"\\out\\4.txt");
    }
    // the archive in the profile, as in the root of a disk: what is unpacked beside it once more
    {
        CSalZoneRun run;
        begin(run, L"x", L"\\home\\a.zip");
        CHECK(put(L"\\home\\beside.txt") && make(L"\\home\\new") && put(L"\\home\\new\\n.txt") && put(L"\\home\\old\\again.txt"));
        run.Finish(false);
        CHECK(marked(L"\\home\\beside.txt") && marked(L"\\home\\new\\n.txt") && marked(L"\\home\\old\\again.txt") && run.Progress.GetFailed() == 0);
    }
    // the command says only a part of where, in a place everybody writes to: what is made right in it and in new folders
    {
        CSalZoneRun run;
        begin(run, L"x -o\"%USERPROFILE%\\%NOSUCH557%\"");
        CHECK(put(L"\\home\\old\\theirs.txt") && make(L"\\home\\b") && put(L"\\home\\b\\f.txt") && put(L"\\home\\f.txt"));
        run.Finish(false);
        CHECK(marked(L"\\home\\b\\f.txt") && marked(L"\\home\\f.txt") && !marked(L"\\home\\old\\theirs.txt") && run.Progress.GetFailed() == 0);
    }
    // the watch cannot tell (a short name of what is gone): searched
    for (const WCHAR* place : {L"\\deep", L"\\home"})
    {
        const std::wstring in = place;
        CSalZoneRun run;
        begin(run, L"x -o\"" + plain + place + L"\\%NOSUCH557%\"");
        CHECK(put((in + L"\\AB12CD~1.TXT").c_str()) && DeleteFileW((dir + in + L"\\AB12CD~1.TXT").c_str()) && put((in + L"\\old\\late.txt").c_str()));
        run.Finish(false);
        CHECK(run.HasLost() && marked((in + L"\\old\\late.txt").c_str()) && run.Progress.GetFailed() == 0 && run.Elsewhere == 0);
    }
    // the program renames a folder above the target and above a named one, and makes another in its place: nothing stops it, both are looked at
    CHECK(make(L"\\app") && make(L"\\app\\logs") && make(L"\\app\\in") && put(L"\\app\\in\\mine.txt"));
    Sleep(50);
    {
        CSalZoneRun run;
        begin(run, L"x \"" + plain + L"\\app\\logs\"", L"\\arc\\a.zip", L"\\app\\in");
        CHECK(put(L"\\app\\in\\before.txt") && MoveFileW((dir + L"\\app").c_str(), (dir + L"\\app_old").c_str()) && make(L"\\app") && make(L"\\app\\in") && put(L"\\app\\in\\after.txt") &&
              put(L"\\app_old\\in\\later.txt") && make(L"\\app\\logs") && put(L"\\app\\logs\\l.txt"));
        run.Finish(false);
        CHECK(marked(L"\\app\\in\\after.txt") && marked(L"\\app\\logs\\l.txt") && marked(L"\\app_old\\in\\before.txt") && marked(L"\\app_old\\in\\later.txt") && !marked(L"\\app_old\\in\\mine.txt"));
        CHECK(run.Progress.GetFailed() == 0 && !run.HasLost());
    }
    // a folder made elsewhere comes to a name above a place
    CHECK(make(L"\\final") && make(L"\\pre") && make(L"\\pre\\logs") && put(L"\\pre\\logs\\before.txt"));
    Sleep(50);
    {
        CSalZoneRun run;
        begin(run, L"x \"" + plain + L"\\app\\logs\"");
        CHECK(put(L"\\pre\\logs\\during.txt") && put(L"\\pre\\theirs.txt") && MoveFileW((dir + L"\\app").c_str(), (dir + L"\\app_older").c_str()) && MoveFileW((dir + L"\\pre").c_str(), (dir + L"\\app").c_str()));
        CHECK(put(L"\\final\\AB12CD~1.TXT") && DeleteFileW((dir + L"\\final\\AB12CD~1.TXT").c_str())); // a short name where nobody looks
        run.Finish(false);
        CHECK(marked(L"\\app\\logs\\during.txt") && !marked(L"\\app\\logs\\before.txt") && !marked(L"\\app\\theirs.txt") && run.Progress.GetFailed() == 0 && !run.HasLost());
    }
    // written to a named folder and moved out of it; a file only moved out is the user's
    CHECK(put(L"\\deep\\old\\user.txt"));
    Sleep(50);
    {
        CSalZoneRun run;
        begin(run, L"x \"" + plain + L"\\deep\"");
        CHECK(put(L"\\deep\\old\\m.txt") && MoveFileW((dir + L"\\deep\\old\\m.txt").c_str(), (dir + L"\\final\\m.txt").c_str()) &&
              MoveFileW((dir + L"\\deep\\old\\user.txt").c_str(), (dir + L"\\final\\user.txt").c_str()));
        CHECK(make(L"\\deep\\d") && put(L"\\deep\\d\\f.txt") && MoveFileW((dir + L"\\deep\\d").c_str(), (dir + L"\\final\\d").c_str()));
        run.Finish(false);
        CHECK(!marked(L"\\final\\user.txt") && run.Progress.GetFailed() == 0);
        // without the numbers a change of another program on the disk can come between the two reports of the move
        CHECK(!run.HasNumbers() || !run.HasLost() && marked(L"\\final\\m.txt") && marked(L"\\final\\d\\f.txt"));
    }
    // the profile below a folder the command names, or the archive is in: the user's own folders count, those of the programs' data do not
    CHECK(make(L"\\users") && make(L"\\users\\me") && make(L"\\users\\me\\docs") && make(L"\\users\\me\\ad") && put(L"\\users\\a.zip"));
    CHECK(SetEnvironmentVariableW(L"APPDATA", (plain + L"\\users\\me\\ad").c_str()) && SetEnvironmentVariableW(L"USERPROFILE", (plain + L"\\users\\me").c_str()));
    WCHAR local[MAX_PATH];
    CHECK(GetEnvironmentVariableW(L"LOCALAPPDATA", local, _countof(local)) != 0 && make(L"\\users\\me\\lo") && make(L"\\users\\me\\loLow") && SetEnvironmentVariableW(L"LOCALAPPDATA", (plain + L"\\users\\me\\lo").c_str()));
    for (int how = 0; how < 2; how++)
    {
        const std::wstring n = std::to_wstring(how);
        CSalZoneRun run;
        begin(run, how == 0 ? L"x -o\"" + plain + L"\\users\"" : std::wstring(L"x"), how == 0 ? L"\\arc\\a.zip" : L"\\users\\a.zip");
        CHECK(put((L"\\users\\me\\docs\\d" + n).c_str()) && make((L"\\users\\me\\new" + n).c_str()) && put((L"\\users\\me\\new" + n + L"\\f").c_str()) && put((L"\\users\\me\\ad\\theirs" + n).c_str()) && put((L"\\users\\me\\loLow\\theirs" + n).c_str()));
        run.Finish(false);
        CHECK(marked((L"\\users\\me\\docs\\d" + n).c_str()) && marked((L"\\users\\me\\new" + n + L"\\f").c_str()) && !marked((L"\\users\\me\\ad\\theirs" + n).c_str()) && !marked((L"\\users\\me\\loLow\\theirs" + n).c_str()) && run.Progress.GetFailed() == 0);
    }
    CHECK(SetEnvironmentVariableW(L"APPDATA", (plain + L"\\data").c_str()) && SetEnvironmentVariableW(L"USERPROFILE", (plain + L"\\home").c_str()));
    SetEnvironmentVariableW(L"LOCALAPPDATA", local);
    // found by a second opinion. A folder prepared beside the target takes its name after the target has gone elsewhere; the same with a
    // followed file in it, in a place where only new things count; letters in another case; the folders above a place renamed one by one
    for (const WCHAR* name : {L"\\sw", L"\\sw\\a", L"\\sw\\b", L"\\sw\\b\\in", L"\\sw\\t", L"\\sw\\s", L"\\sw\\App", L"\\sw\\App\\In", L"\\sw\\pre", L"\\sw\\pre\\in", L"\\gone"})
        CHECK(make(name));
    Sleep(50);
    {
        auto move = [&](const WCHAR* from, const WCHAR* to)
        { return MoveFileW((dir + from).c_str(), (dir + to).c_str()); };
        CSalZoneProgress progress;
        CSalZoneWatch watch;
        const std::wstring sw = SalZoneRealFolder(dir + L"\\sw\\");
        watch.Start(CSalZoneWatch::GetBase(sw), {{sw + L"a\\", true, true}, {sw + L"t\\", false, false}, {sw + L"App\\In\\", true, false}}, std::vector<std::wstring>(), std::wstring());
        CHECK(put(L"\\sw\\b\\in\\f") && move(L"\\sw\\a", L"\\gone\\x") && move(L"\\sw\\b", L"\\sw\\a"));
        CHECK(put(L"\\sw\\t\\k") && move(L"\\sw\\t\\k", L"\\sw\\s\\k") && put(L"\\sw\\s\\f") && move(L"\\sw\\t", L"\\sw\\t2") && move(L"\\sw\\s", L"\\sw\\t"));
        CHECK(put(L"\\sw\\pre\\in\\f") && put(L"\\sw\\pre\\in\\g") && move(L"\\sw\\App", L"\\sw\\App2") && move(L"\\sw\\pre", L"\\gone\\app") && move(L"\\gone\\app", L"\\sw\\app") && move(L"\\sw\\app\\in\\g", L"\\sw\\App2\\In\\g"));
        watch.Stop(progress);
        std::vector<std::wstring> files, folders;
        watch.Collect(progress, files, folders);
        auto found = [&](const std::wstring& path)
        {
            const std::wstring real = sw + path;
            return std::any_of(files.begin(), files.end(), [&](const std::wstring& file)
                               { return _wcsicmp(file.c_str(), real.c_str()) == 0; }) ||
                   std::any_of(folders.begin(), folders.end(), [&](const std::wstring& folder)
                               { return SalZoneIsBelow(real, folder); });
        };
        CHECK(watch.HasLost() || found(L"a\\in\\f") && found(L"t\\f") && found(L"t\\k") && found(L"app\\in\\f") && found(L"App2\\In\\g"));
        CHECK(!watch.HasLost() || CSalZoneWatch::NoNumbers || !watch.HasNumbers());
    }
    // a place in the target: nothing of the target is left out, also what is in it; a folder with the programs' data in it is renamed
    for (const WCHAR* name : {L"\\all", L"\\all\\me", L"\\all\\me\\data", L"\\deepin", L"\\deepin\\p", L"\\deepin\\p\\data"})
        CHECK(make(name));
    CHECK(put(L"\\all\\me\\a.zip") && put(L"\\deepin\\a.zip"));
    for (int how = 0; how < 2; how++)
    {
        CHECK(SetEnvironmentVariableW(L"APPDATA", (plain + (how == 0 ? L"\\all\\me\\data" : L"\\deepin\\p\\data")).c_str()));
        CSalZoneRun run;
        begin(run, L"", how == 0 ? L"\\all\\me\\a.zip" : L"\\deepin\\a.zip", how == 0 ? L"\\all" : L"\\out");
        if (how == 0)
            CHECK(put(L"\\all\\me\\data\\f"));
        else
            CHECK(put(L"\\deepin\\p\\data\\f") && MoveFileW((dir + L"\\deepin\\p").c_str(), (dir + L"\\deepin\\q").c_str()));
        run.Finish(false);
        CHECK(marked(how == 0 ? L"\\all\\me\\data\\f" : L"\\deepin\\q\\data\\f") && run.Progress.GetFailed() == 0);
    }
    CHECK(SetEnvironmentVariableW(L"APPDATA", (plain + L"\\data").c_str()));
    // another hard link of a file that left the target, written to outside and moved to the target
    CHECK(put(L"\\out\\h1"));
    Sleep(50);
    {
        CSalZoneRun run;
        begin(run, L"");
        if (CreateHardLinkW((dir + L"\\gone\\h2").c_str(), (dir + L"\\out\\h1").c_str(), NULL)) // not on every ReFS
        {
            CHECK(MoveFileW((dir + L"\\out\\h1").c_str(), (dir + L"\\data\\h1").c_str()) && put(L"\\gone\\h2") && MoveFileW((dir + L"\\gone\\h2").c_str(), (dir + L"\\out\\h3").c_str()));
            run.Finish(false);
            CHECK(marked(L"\\out\\h3") && run.Progress.GetFailed() == 0);
        }
        else
            run.Finish(false);
    }
    // 14 folders in each other, a place in the last one, renamed from the last to the first: the names of all of them do not grow without limit
    {
        std::wstring path = dir + L"\\chain";
        CHECK(CreateDirectoryW(path.c_str(), NULL));
        for (int i = 0; i < 14; i++)
            CHECK(CreateDirectoryW((path += L"\\c").c_str(), NULL));
        Sleep(50);
        CSalZoneProgress progress;
        CSalZoneWatch watch;
        const std::wstring in = SalZoneRealFolder(path + L"\\");
        watch.Start(CSalZoneWatch::GetBase(in), {{in, true, false}}, std::vector<std::wstring>(), std::wstring());
        BOOL ok = TRUE;
        for (int i = 0; i < 14; i++, path.resize(path.size() - 2))
            ok = ok && MoveFileW(path.c_str(), (path + L"_").c_str());
        watch.Stop(progress);
        CHECK(ok && watch.HasLost() && watch.GetPlaces().size() <= 1000);
    }
    // the second round of the second opinion. A named path that the program makes a junction to the programs' data, or a folder with a junction in
    // it; a named folder in what a junction of the target leads to; a named file that becomes a folder; a named junction to nowhere
    for (const WCHAR* name : {L"\\o2", L"\\ext1", L"\\ext2", L"\\par", L"\\par\\named", L"\\home\\n1", L"\\cs", L"\\cs\\App", L"\\cs\\App\\logs", L"\\cs\\pre", L"\\cs\\pre\\LOGS", L"\\o2\\sub", L"\\o2\\outer", L"\\o2\\outer\\LongFolderName", L"\\o2\\x", L"\\o2\\x\\LongFolderOther"})
        CHECK(make(name));
    CHECK(put(L"\\o2\\sub\\mine.txt") && put(L"\\turns"));
    const bool fileLink = CreateSymbolicLinkW((dir + L"\\nofile").c_str(), (plain + L"\\madefile").c_str(), 2 /* also without rights, in the developer mode */) != FALSE;
    if (!fileLink)
        printf("TestZoneRules557: no symbolic links here, one to nowhere is not tried\n");
    Cmd557(L"mklink /J \"" + plain + L"\\nowhere\" \"" + plain + L"\\made\"");
    Sleep(50);
    {
        CSalZoneRun run;
        begin(run, L"x \"" + plain + L"\\late1\" \"" + plain + L"\\late2\" \"" + plain + L"\\par\\named\" \"" + plain + L"\\turns\" \"" + plain + L"\\nowhere\" \"" + plain + L"\\nofile\"", L"\\arc\\a.zip", L"\\o2");
        Cmd557(L"mklink /J \"" + plain + L"\\late1\" \"" + plain + L"\\data\" & md \"" + plain + L"\\late2\" & mklink /J \"" + plain + L"\\o2\\j1\" \"" + plain + L"\\late2\" & mklink /J \"" + plain +
               L"\\late2\\j\" \"" + plain + L"\\ext1\" & mklink /J \"" + plain + L"\\o2\\j2\" \"" + plain + L"\\par\" & mklink /J \"" + plain + L"\\par\\named\\j\" \"" + plain + L"\\ext2\"");
        CHECK(put(L"\\late1\\theirs.txt") && put(L"\\late2\\1") && put(L"\\ext1\\1") && put(L"\\ext2\\2") && DeleteFileW((dir + L"\\turns").c_str()) && make(L"\\turns") && put(L"\\turns\\t") && make(L"\\made") &&
              put(L"\\nowhere\\m") && (!fileLink || put(L"\\nofile")));
        run.Finish(false);
        CHECK(!marked(L"\\data\\theirs.txt") && marked(L"\\late2\\1") && marked(L"\\ext1\\1") && marked(L"\\ext2\\2") && marked(L"\\turns\\t") && marked(L"\\made\\m") && (!fileLink || marked(L"\\madefile")) && run.Progress.GetFailed() == 0 && run.Elsewhere == 0);
    }
    // a folder of the target goes to a place where only new things count, and is written to there; a place comes with other letters and is renamed;
    // a folder with one used by its short name in it is renamed and another one takes its name
    {
        CSalZoneRun run;
        begin(run, L"x \"" + plain + L"\\cs\\App\\logs\" \"%USERPROFILE%\\%NOSUCH557%\"", L"\\arc\\a.zip", L"\\o2");
        CHECK(MoveFileW((dir + L"\\o2\\sub").c_str(), (dir + L"\\home\\sub").c_str()) && put(L"\\home\\sub\\evil"));
        CHECK(put(L"\\cs\\pre\\LOGS\\f") && MoveFileW((dir + L"\\cs\\App").c_str(), (dir + L"\\cs\\App0").c_str()) && MoveFileW((dir + L"\\cs\\pre").c_str(), (dir + L"\\cs\\app").c_str()) &&
              MoveFileW((dir + L"\\cs\\app\\LOGS").c_str(), (dir + L"\\cs\\app\\l2").c_str()));
        run.Finish(false);
        CHECK(marked(L"\\home\\sub\\evil") && !marked(L"\\home\\sub\\mine.txt") && marked(L"\\cs\\app\\l2\\f") && run.Progress.GetFailed() == 0);
    }
    WCHAR shortName[MAX_PATH]; // not every disk makes them
    if (GetShortPathNameW((plain + L"\\o2\\outer\\LongFolderName").c_str(), shortName, MAX_PATH) != 0 && wcschr(shortName, L'~') != NULL && _wcsicmp(wcsrchr(shortName, L'\\') + 1, L"LongFolderName") != 0)
    {
        const std::wstring in = std::wstring(L"\\o2\\outer") + wcsrchr(shortName, L'\\');
        CSalZoneRun run;
        begin(run, L"", L"\\arc\\a.zip", L"\\o2");
        CHECK(put((in + L"\\a").c_str()));
        Sleep(300); // the watch asks for the long name
        CHECK(MoveFileW((dir + L"\\o2\\outer").c_str(), (dir + L"\\o2\\outer0").c_str()) && MoveFileW((dir + L"\\o2\\x").c_str(), (dir + L"\\o2\\outer").c_str()) && put((in + L"\\b").c_str()));
        run.Finish(false);
        CHECK(marked(L"\\o2\\outer0\\LongFolderName\\a") && marked(L"\\o2\\outer\\LongFolderOther\\b") && run.Progress.GetFailed() == 0);
    }
    // a followed file gets a name like a short one; what was moved out before the watch could not tell any more
    for (int how = 0; how < 2; how++)
    {
        const std::wstring n = std::to_wstring(how), name = how == 0 ? L"\\other\\PACKAG~1.EXE" : L"\\other\\p1.exe";
        CSalZoneRun run;
        begin(run, L"", L"\\arc\\a.zip", L"\\o2");
        const bool numbers = run.HasNumbers();
        CHECK(put((L"\\o2\\p" + n + L".exe").c_str()) && MoveFileW((dir + L"\\o2\\p" + n + L".exe").c_str(), (dir + L"\\other\\p" + n + L".exe").c_str()));
        if (how == 0)
            CHECK(MoveFileW((dir + L"\\other\\p0.exe").c_str(), (dir + name).c_str()));
        else
            CHECK(put(L"\\o2\\AB12CD~1.TXT") && DeleteFileW((dir + L"\\o2\\AB12CD~1.TXT").c_str()));
        run.Finish(false);
        CHECK(run.HasLost() == (how == 1) && (marked(name.c_str()) || !numbers) && run.Progress.GetFailed() == 0);
    }
    // after a folder was moved the target is searched as well, whatever the watch made of it: here a file it takes for one nobody wrote to (written
    // by another hard link before its name in the target went). Without such a move a file the program only renamed (a backup) has no mark
    for (const WCHAR* name : {L"\\o3", L"\\o3\\d1"})
        CHECK(make(name));
    CHECK(put(L"\\o3\\h") && put(L"\\o3\\kept.txt"));
    const bool links = CreateHardLinkW((dir + L"\\gone\\hl").c_str(), (dir + L"\\o3\\h").c_str(), NULL) != FALSE;
    Sleep(50);
    for (int how = 0; how < 2; how++)
    {
        CSalZoneRun run;
        begin(run, L"", L"\\arc\\a.zip", L"\\o3");
        if (how == 0)
            CHECK(MoveFileW((dir + L"\\o3\\kept.txt").c_str(), (dir + L"\\o3\\kept.bak").c_str()) && put(L"\\o3\\kept.txt"));
        else if (links)
            CHECK(put(L"\\gone\\hl") && DeleteFileW((dir + L"\\o3\\h").c_str()) && CreateHardLinkW((dir + L"\\o3\\final").c_str(), (dir + L"\\gone\\hl").c_str(), NULL) &&
                  MoveFileW((dir + L"\\o3\\d1").c_str(), (dir + L"\\o3\\d2").c_str()));
        run.Finish(false);
        if (how == 0)
            CHECK(marked(L"\\o3\\kept.txt") && !marked(L"\\o3\\kept.bak") && !run.HasLost());
        else
            CHECK(!links || CSalZoneRun::OnlyWatch || marked(L"\\o3\\final"));
    }
    // the tenth review. A named folder that was not there, or a named file, is written to and gets another name; the same where the folder above is made
    // by the program too; what was followed out of the places gets a name in other letters. The review of 557: the same with a backslash after the name of
    // the folder; a folder of the target gets another name as well; the program makes a named folder as a link to the programs' data
    for (int how = 0; how < 4; how++)
    {
        const std::wstring tail = how % 2 == 0 ? L"\"" : L"\\\"", n = std::to_wstring(how), n5 = L"\\n5" + n, n6 = L"\\n6" + n, o4 = L"\\o4" + n, other = L"\\other\\" + n;
        const bool renamed = how >= 2; // then the places are searched too
        auto have = [&](const std::wstring& name)
        { return make(name.c_str()); };
        auto write = [&](const std::wstring& name)
        { return put(name.c_str()); };
        auto has = [&](const std::wstring& name)
        { return marked(name.c_str()); };
        auto move = [&](const std::wstring& from, const std::wstring& to)
        { return MoveFileW((dir + from).c_str(), (dir + to).c_str()); };
        CHECK(have(n5) && have(o4) && have(o4 + L"\\old") && have(L"\\data\\app" + n) && write(n5 + L"\\log.txt") && write(n5 + L"\\same.txt"));
        Sleep(50);
        CSalZoneRun run;
        begin(run, L"x \"" + plain + n5 + L"\\stage" + tail + L" \"" + plain + n6 + L"\\in\\stage" + tail + L" \"" + plain + n5 + L"\\log.txt\" \"" + plain + n5 + L"\\same.txt\" \"" + plain + n5 + L"\\new.txt\" -o" +
                       plain + n5 + L"\\link" + (how % 2 == 0 ? L"" : L"\\") + L" \"" + plain + n5 + L"\\stay" + tail,
              L"\\arc\\a.zip", o4.c_str());
        CHECK(run.GetPlaceCount() == 2 && run.GetWatchCount() == 1);
        CHECK(have(n5 + L"\\stage") && write(n5 + L"\\stage\\app") && move(n5 + L"\\stage", n5 + L"\\Tool") && write(n5 + L"\\Tool\\later"));
        CHECK(have(n6) && have(n6 + L"\\in") && have(n6 + L"\\in\\stage") && write(n6 + L"\\in\\stage\\app") && move(n6 + L"\\in\\stage", n6 + L"\\Tool"));
        CHECK(write(n5 + L"\\log.txt") && move(n5 + L"\\log.txt", n5 + L"\\log.old") && move(n5 + L"\\same.txt", n5 + L"\\same.old") && write(n5 + L"\\new.txt") && move(n5 + L"\\new.txt", n5 + L"\\new2.txt") &&
              write(n5 + L"\\theirs.txt"));
        CHECK(have(n5 + L"\\stay") && write(n5 + L"\\stay\\in") && write(n5 + L"\\stay\\out") && move(n5 + L"\\stay\\out", other + L"out2"));
        CHECK(write(o4 + L"\\F0.exe") && move(o4 + L"\\F0.exe", other + L"F0.exe") && move(other + L"F0.exe", other + L"f0.exe"));
        CHECK(have(o4 + L"\\D0") && write(o4 + L"\\D0\\f") && move(o4 + L"\\D0", other + L"D0") && move(other + L"D0", other + L"d0"));
        Cmd557(L"mklink /J \"" + plain + n5 + L"\\link\" \"" + plain + L"\\data\\app" + n + L"\"");
        CHECK(write(L"\\data\\app" + n + L"\\theirs.txt"));
        if (renamed)
            CHECK(move(o4 + L"\\old", o4 + L"\\older"));
        run.Finish(false);
        CHECK(!has(n5 + L"\\same.old") && !has(n5 + L"\\theirs.txt") && !has(L"\\data\\app" + n + L"\\theirs.txt") && run.Progress.GetFailed() == 0 && run.Elsewhere == 0);
        CHECK(has(n5 + L"\\Tool\\app") && has(n5 + L"\\log.old") && has(n5 + L"\\new2.txt") && has(n5 + L"\\stay\\in"));
        CHECK(!run.HasNumbers() || !run.HasLost() && has(n5 + L"\\Tool\\later") && has(n6 + L"\\Tool\\app") && has(other + L"out2") && has(other + L"f0.exe") && has(other + L"d0\\f"));
    }
    // the second review of 557: the named folders and files are right in the root of a disk
    {
        WCHAR letter[] = L"Z:";
        while (letter[0] > L'F' && GetDriveTypeW((std::wstring(letter) + L"\\").c_str()) != DRIVE_NO_ROOT_DIR)
            letter[0]--;
        CHECK(make(L"\\disk") && make(L"\\disk\\docs") && put(L"\\disk\\log.txt"));
        // the letter stands for a folder of this disk
        CHECK(DefineDosDeviceW(0, letter, (plain + L"\\disk").c_str()));
        const std::wstring disk = std::wstring(L"\\\\?\\") + letter;
        const std::wstring d = letter;
        auto move = [&](const WCHAR* from, const WCHAR* to)
        { return MoveFileW((disk + from).c_str(), (disk + to).c_str()); };
        CSalZoneRun run;
        begin(run, L"cmd /c \"7z x a -o\"" + d + L"\\stage\" & 7z x b -o" + d + L"\\new\\in\\ & x > " + d + L"\\log.txt & y \"" + d + L"\\a, b\"\"");
        CHECK(make(L"\\disk\\stage") && put(L"\\disk\\stage\\app") && move(L"\\stage", L"\\Tool"));
        CHECK(make(L"\\disk\\new") && make(L"\\disk\\new\\in") && put(L"\\disk\\new\\in\\f") && move(L"\\new\\in\\f", L"\\docs\\g") && put(L"\\disk\\new\\in\\h"));
        CHECK(put(L"\\disk\\log.txt") && move(L"\\log.txt", L"\\log.old") && make(L"\\disk\\a, b") && put(L"\\disk\\a, b\\i") && put(L"\\disk\\docs\\theirs"));
        run.Finish(false);
        CHECK(marked(L"\\disk\\Tool\\app") && marked(L"\\disk\\new\\in\\h") && marked(L"\\disk\\log.old") && marked(L"\\disk\\a, b\\i"));
        CHECK((!run.HasNumbers() || marked(L"\\disk\\docs\\g")) && !marked(L"\\disk\\docs\\theirs") && run.Progress.GetFailed() == 0);
        CHECK(DefineDosDeviceW(DDD_REMOVE_DEFINITION | DDD_EXACT_MATCH_ON_REMOVE, letter, (plain + L"\\disk").c_str()));
    }
    // the third review of 557: 7-Zip keeps a dot or a space at the end of a name, Windows takes it away; the program can do either
    for (int how = 0; how < 2; how++)
    {
        const std::wstring d = L"\\dot" + std::to_wstring(how);
        CHECK(make(d.c_str()));
        CSalZoneRun run;
        begin(run, L"7z x a \"-o" + plain + d + L"\\Corp. Inc.\\a\" -o" + plain + d + L"\\new. \"" + plain + d + L"\\sp \" -o\\\\?\\" + plain + d + L"\\x\\..\\y...");
        for (const WCHAR* f : how == 0 ? std::initializer_list<const WCHAR*>{L"\\Corp. Inc.", L"\\Corp. Inc.\\a", L"\\new.", L"\\sp ", L"\\y..."} : std::initializer_list<const WCHAR*>{L"\\Corp. Inc", L"\\Corp. Inc\\a", L"\\new", L"\\sp", L"\\y"})
        {
            CHECK(make((d + f).c_str()));
            if (wcscmp(f + wcslen(f) - 1, L".") != 0 || wcsncmp(f, L"\\Corp", 5) != 0) // the folder above is not named
                CHECK(put((d + f + L"\\f").c_str()));
        }
        run.Finish(false);
        for (const WCHAR* f : how == 0 ? std::initializer_list<const WCHAR*>{L"\\Corp. Inc.\\a", L"\\new.", L"\\sp ", L"\\y..."} : std::initializer_list<const WCHAR*>{L"\\Corp. Inc\\a", L"\\new", L"\\sp", L"\\y"})
            CHECK(marked((d + f + L"\\f").c_str()));
        CHECK(run.Progress.GetFailed() == 0);
    }
    // moved out while other threads write in the target: their changes come between the two reports of a move
    if (!CSalZoneWatch::NoNumbers)
    {
        CHECK(make(L"\\many"));
        CSalZoneRun run;
        begin(run, L"");
        volatile LONG end = 0;
        std::vector<std::thread> writers;
        for (int i = 0; i < 4; i++)
            writers.emplace_back([&, i]
                                 {
                const std::wstring name = L"\\out\\in\\busy" + std::to_wstring(i); // in another folder: the system does not hold them off
                while (!ReadAcquire(&end))
                {
                    put(name.c_str());
                    DeleteFileW((dir + name).c_str());
                } });
        BOOL ok = TRUE;
        for (int i = 0; i < 1500; i++)
        {
            const std::wstring name = L"\\m" + std::to_wstring(i);
            ok = ok && put((L"\\out" + name).c_str()) && MoveFileW((dir + L"\\out" + name).c_str(), (dir + L"\\many" + name).c_str());
        }
        InterlockedExchange(&end, 1);
        for (std::thread& writer : writers)
            writer.join();
        run.Finish(false);
        int n = 0;
        for (int i = 0; i < 1500; i++)
            n += marked((L"\\many\\m" + std::to_wstring(i)).c_str());
        CHECK(ok && (n == 1500 || run.HasLost() || !run.HasNumbers()) && run.Progress.GetFailed() == 0); // ReFS gives no numbers
        if (n != 1500)
            printf("TestZoneRules557: %d of 1500 files moved out have the mark\n", n);
    }
    // what was there before leaves the target, is written to outside and comes back: a folder, one the watch knows something in, a file,
    // each also by way of the programs' data; what only the user has outside stays as it is
    for (const WCHAR* name : {L"\\out\\b0", L"\\out\\b1", L"\\out\\b2", L"\\final\\mine"})
        CHECK(make(name));
    CHECK(put(L"\\out\\b3") && put(L"\\out\\b4") && put(L"\\out\\stays.txt") && put(L"\\final\\mine\\f.txt"));
    Sleep(50);
    {
        CSalZoneRun run;
        begin(run, L"");
        CHECK(put(L"\\out\\b2\\known.txt"));
        for (int i = 0; i < 5; i++)
        {
            const std::wstring in = dir + L"\\out\\b" + std::to_wstring(i), out = dir + (i % 3 == 1 ? L"\\data\\b" : L"\\final\\b") + std::to_wstring(i);
            CHECK(MoveFileW(in.c_str(), out.c_str()) && put((out.substr(dir.size()) + (i < 3 ? L"\\new.exe" : L"")).c_str(), "other") && MoveFileW(out.c_str(), in.c_str()));
        }
        CHECK(put(L"\\final\\mine\\g.txt"));
        run.Finish(false);
        CHECK(marked(L"\\out\\b0\\new.exe") && marked(L"\\out\\b1\\new.exe") && marked(L"\\out\\b2\\new.exe") && marked(L"\\out\\b2\\known.txt") && marked(L"\\out\\b3") && marked(L"\\out\\b4"));
        CHECK(!marked(L"\\out\\stays.txt") && !marked(L"\\final\\mine\\f.txt") && !marked(L"\\final\\mine\\g.txt") && run.Progress.GetFailed() == 0);
    }
    // a folder that was never in the target gets a file of it, others are written there, and it is moved to the target; the same renamed to
    // the name of a named folder; and the target itself, or a folder with it in the archive's one, goes out, is written to and comes back
    CHECK(make(L"\\final\\stage") && make(L"\\up1") && make(L"\\up1\\x") && make(L"\\up1\\x\\out") && put(L"\\up1\\a.zip") && put(L"\\up1\\x\\out\\mine.txt") && make(L"\\up1\\st"));
    Sleep(50);
    {
        CSalZoneRun run;
        begin(run, L"x \"" + plain + L"\\up1\\x\"", L"\\arc\\a.zip");
        CHECK(put(L"\\out\\read.me") && MoveFileW((dir + L"\\out\\read.me").c_str(), (dir + L"\\final\\stage\\read.me").c_str()) && put(L"\\final\\stage\\app.exe") &&
              MoveFileW((dir + L"\\final\\stage").c_str(), (dir + L"\\out\\pkg").c_str()));
        CHECK(put(L"\\out\\read2.me") && MoveFileW((dir + L"\\out\\read2.me").c_str(), (dir + L"\\up1\\st\\read.me").c_str()) && put(L"\\up1\\st\\app.exe") &&
              MoveFileW((dir + L"\\up1\\x").c_str(), (dir + L"\\up1\\x_old").c_str()) && MoveFileW((dir + L"\\up1\\st").c_str(), (dir + L"\\up1\\x").c_str()));
        run.Finish(false);
        CHECK(marked(L"\\out\\pkg\\read.me") && marked(L"\\out\\pkg\\app.exe") && marked(L"\\up1\\x\\read.me") && marked(L"\\up1\\x\\app.exe"));
        CHECK(!marked(L"\\up1\\x_old\\out\\mine.txt") && !marked(L"\\up1\\a.zip") && run.Progress.GetFailed() == 0);
    }
    for (const WCHAR* name : {L"\\up2", L"\\up2\\x", L"\\up2\\x\\out"})
        CHECK(make(name));
    CHECK(put(L"\\up2\\a.zip") && put(L"\\up2\\x\\mine.txt") && put(L"\\up2\\x\\out\\mine.txt"));
    Sleep(50);
    for (int how = 0; how < 3; how++) // the target by way of the programs' data; the folder above it, of the archive's; the same through a plain folder
    {
        const std::wstring what = how == 0 ? L"\\up2\\x\\out" : L"\\up2\\x", out = how == 2 ? L"\\final\\x" : L"\\data\\x", n = L"\\new" + std::to_wstring(how);
        CSalZoneRun run;
        begin(run, L"", L"\\up2\\a.zip", L"\\up2\\x\\out");
        CHECK(MoveFileW((dir + what).c_str(), (dir + out).c_str()) && put((out + n).c_str()) && MoveFileW((dir + out).c_str(), (dir + what).c_str()));
        run.Finish(false);
        CHECK(marked((what + n).c_str()) && !marked(L"\\up2\\x\\mine.txt") && !marked(L"\\up2\\x\\out\\mine.txt") && run.Progress.GetFailed() == 0);
    }
    // moved out and then renamed, itself or a folder above it; deleted there, and another program made a file of that name
    CHECK(make(L"\\final\\up"));
    Sleep(50);
    {
        auto move = [&](const WCHAR* from, const WCHAR* to)
        { return MoveFileW((dir + from).c_str(), (dir + to).c_str()); };
        CSalZoneRun run;
        begin(run, L"x \"" + plain + L"\\deep\"");
        CHECK(put(L"\\deep\\r1.txt") && move(L"\\deep\\r1.txt", L"\\final\\r1.txt") && move(L"\\final\\r1.txt", L"\\final\\r2.txt") && move(L"\\final\\r2.txt", L"\\other\\r2.txt") && move(L"\\other\\r2.txt", L"\\other\\r3.txt"));
        CHECK(make(L"\\deep\\e") && put(L"\\deep\\e\\f.txt") && move(L"\\deep\\e", L"\\final\\e") && move(L"\\final\\e", L"\\final\\e2"));
        CHECK(put(L"\\deep\\u.txt") && move(L"\\deep\\u.txt", L"\\final\\up\\u.txt") && put(L"\\final\\up\\theirs.txt") && move(L"\\final\\up", L"\\final\\up2"));
        CHECK(put(L"\\deep\\g.txt") && move(L"\\deep\\g.txt", L"\\final\\g.txt") && DeleteFileW((dir + L"\\final\\g.txt").c_str()) && put(L"\\final\\g.txt"));
        run.Finish(false);
        CHECK(run.Progress.GetFailed() == 0); // without the numbers the changes of other programs on the disk have a say in the rest
        CHECK(!run.HasNumbers() || !run.HasLost() && !marked(L"\\final\\up2\\theirs.txt") && !marked(L"\\final\\g.txt") && marked(L"\\other\\r3.txt") && marked(L"\\final\\e2\\f.txt") && marked(L"\\final\\up2\\u.txt") && run.Progress.GetMarked() == 3);
    }
    // a folder above a place renamed there and back many times: each place is known once
    CHECK(make(L"\\swing") && make(L"\\swing\\in"));
    {
        CSalZoneProgress progress;
        CSalZoneWatch watch;
        const std::wstring in = SalZoneRealFolder(dir + L"\\swing\\in\\");
        watch.Start(CSalZoneWatch::GetBase(in), {{in, true, false}}, std::vector<std::wstring>(), std::wstring());
        BOOL ok = TRUE;
        for (int i = 0; i < 100; i++)
            ok = ok && MoveFileW((dir + L"\\swing").c_str(), (dir + L"\\swung").c_str()) && MoveFileW((dir + L"\\swung").c_str(), (dir + L"\\swing").c_str());
        CHECK(ok && put(L"\\swing\\in\\s.txt"));
        watch.Stop(progress);
        std::vector<std::wstring> files, folders;
        watch.Collect(progress, files, folders);
        CHECK(!watch.HasLost() && watch.GetPlaces().size() == 2 && files.size() == 1 && files[0] == in + L"s.txt" && folders.size() == 1 && folders[0] == in); // it came back: searched by time
    }
    // nothing above the place may be listed: it is watched itself, and when it is renamed what is there now and what is at its old name count
    {
        CSalZoneProgress progress;
        CSalZoneWatch watch;
        const std::wstring in = SalZoneRealFolder(dir + L"\\swing\\in\\"), to = in.substr(0, in.size() - 1) + L"2\\";
        watch.Start(in, {{in, true, false}}, std::vector<std::wstring>(), std::wstring());
        CHECK(put(L"\\swing\\in\\t.txt") && MoveFileW((dir + L"\\swing\\in").c_str(), (dir + L"\\swing\\in2").c_str()));
        CHECK(make(L"\\swing\\in"));
        watch.Stop(progress);
        CHECK(watch.HasLost() && watch.GetPlaces().size() == 2 && watch.GetPlaces()[0].Dir == in && watch.GetPlaces()[1].Dir == to); // both are searched
    }
    // the same folder: what goes out of it and comes back is not told from a move in it, so it is searched
    {
        CSalZoneProgress progress;
        CSalZoneWatch watch;
        const std::wstring in = SalZoneRealFolder(dir + L"\\swing\\in2\\");
        CHECK(make(L"\\swing\\in2\\sub"));
        watch.Start(in, {{in, true, false}}, std::vector<std::wstring>(), std::wstring());
        CHECK(MoveFileW((dir + L"\\swing\\in2\\sub").c_str(), (dir + L"\\swing\\sub").c_str()) && put(L"\\swing\\sub\\n.txt") && MoveFileW((dir + L"\\swing\\sub").c_str(), (dir + L"\\swing\\in2\\sub").c_str()));
        watch.Stop(progress);
        std::vector<std::wstring> files, folders;
        watch.Collect(progress, files, folders);
        CHECK(!watch.HasLost() && files.empty() && folders.size() == 1 && folders[0] == in + L"sub\\");
    }
    // the temporary folder in the target is not looked at by the watch: its files have their turn at the end, or go
    {
        CSalZoneRun run;
        run.TempFolder = dir + L"\\out\\tmp";
        CHECK(make(L"\\out\\tmp"));
        begin(run, L"");
        CHECK(put(L"\\out\\tmp\\t.txt") && put(L"\\out\\beside.txt"));
        run.Finish(false);
        CHECK(marked(L"\\out\\beside.txt") && !marked(L"\\out\\tmp\\t.txt") && run.Progress.GetMarked() == 1);
        run.RemoveTemp();
    }
    // a program has the file open so that it goes when it is closed, as Word its "~$" files
    {
        CSalZoneRun run;
        begin(run, L"x");
        HANDLE held = CreateFileW((dir + L"\\arc\\~$doc.docx").c_str(), GENERIC_READ | GENERIC_WRITE | DELETE, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, CREATE_ALWAYS, FILE_FLAG_DELETE_ON_CLOSE, NULL);
        DWORD w;
        CHECK(held != INVALID_HANDLE_VALUE && WriteFile(held, "x", 1, &w, NULL));
        run.Finish(false);
        CHECK(run.Progress.GetFailed() == 0 && run.Progress.GetMarked() == 1);
        CloseHandle(held);
    }
    // the programs' data given by a path through a link: a link in the target does not lead there all the same
    {
        Cmd557(L"mklink /J \"" + plain + L"\\datalink\" \"" + plain + L"\\data\"");
        CHECK(SetEnvironmentVariableW(L"APPDATA", (plain + L"\\datalink").c_str()));
        CSalZoneRun run;
        begin(run, L"x");
        CHECK(put(L"\\out\\toapp\\theirs2.txt"));
        run.Finish(false);
        CHECK(!marked(L"\\data\\app\\theirs2.txt") && run.Progress.GetMarked() == 0 && run.Progress.GetFailed() == 0);
        CHECK(run.GetShown(dir + L"\\out\\x") == dir + L"\\out\\x" && SetEnvironmentVariableW(L"APPDATA", (plain + L"\\data").c_str()));
    }
    // a folder that may not be listed and a file in it, both named
    CHECK(make(L"\\shut") && put(L"\\shut\\f.txt"));
    Cmd557(L"icacls \"" + plain + L"\\shut\" /deny *S-1-1-0:(RD)");
    Sleep(50);
    {
        CSalZoneRun run;
        begin(run, L"x \"" + plain + L"\\shut\" \"" + plain + L"\\shut\\f.txt\"");
        CHECK(put(L"\\shut\\f.txt", "2"));
        run.Finish(false);
        CHECK(marked(L"\\shut\\f.txt") && run.Progress.GetFailed() == 0);
    }
    Cmd557(L"icacls \"" + plain + L"\\shut\" /reset");
    // a file of the user that refuses the mark is a failure wherever it is
    {
        CSalZoneRun run;
        begin(run, L"x");
        CHECK(put(L"\\arc\\mine.txt"));
        Cmd557(L"icacls \"" + plain + L"\\arc\\mine.txt\" /deny *S-1-1-0:(WD,AD,WA,WEA)");
        run.Finish(false);
        std::wstring first;
        CHECK(run.Progress.GetFailed() == 1 && run.Progress.GetFirst(&first) == ERROR_ACCESS_DENIED && first == dir + L"\\arc\\mine.txt" && run.Elsewhere != 0);
        CHECK(!SalZoneIsOthers(first) && !SalZoneIsOthers(dir + L"\\arc"));
        Cmd557(L"icacls \"" + plain + L"\\arc\\mine.txt\" /reset");
        WCHAR system[MAX_PATH];
        CHECK(GetSystemDirectoryW(system, MAX_PATH) != 0 && SalZoneIsOthers(std::wstring(L"\\\\?\\") + system + L"\\kernel32.dll"));
    }
    // Cancel before the end: whichever of the other places was not looked at yet, it is said
    for (int what = 0; what < 4; what++)
    {
        const std::wstring made = L"\\later" + std::to_wstring(what);
        CHECK(put(L"\\other\\kept.txt"));
        CSalZoneRun run;
        run.TempFolder = dir + L"\\tmp";
        CHECK(make(L"\\tmp"));
        begin(run, what == 0 ? L"x \"" + plain + L"\\other\\kept.txt\"" : what == 1 ? L"x \"" + plain + made + L"\""
                                                                       : L"x");
        CHECK(put(L"\\tmp\\t.txt") && (what == 0 ? put(L"\\other\\kept.txt", "3") : what == 1 ? make(made.c_str()) && put((made + L"\\f.txt").c_str())
                                                                               : what == 2 ? put(L"\\out\\toarc\\k.txt")
                                                                                           : put(L"\\out\\k.txt")));
        run.Progress.Cancel();
        run.Finish(true);
        CHECK(run.Elsewhere != 0 && !marked(L"\\tmp\\t.txt"));
        run.RemoveTemp();
        CHECK(GetFileAttributesW((dir + L"\\tmp").c_str()) == INVALID_FILE_ATTRIBUTES);
    }
    // the target is deleted and made again
    {
        CSalZoneRun run;
        begin(run, L"", L"\\arc\\a.zip", L"\\deep");
        Cmd557(L"rd /s /q \"" + plain + L"\\deep\" & md \"" + plain + L"\\deep\"");
        CHECK(put(L"\\deep\\again.txt"));
        run.Finish(false);
        CHECK(marked(L"\\deep\\again.txt") && run.Progress.GetFailed() == 0);
    }
    SetEnvironmentVariableW(L"APPDATA", was);
    SetEnvironmentVariableW(L"USERPROFILE", profile);
    CSalZoneProgress p;
    SalZoneRemoveFolder(p, dir + L"\\");
    CHECK(GetFileAttributesW(dir.c_str()) == INVALID_FILE_ATTRIBUTES);
}

// files and folders are made, written to and moved at random between the target, a folder of the user and the programs' data, before the run
// and in it: what was written in the run and lies in the target at the end has the mark, and so has what was written in the target and was
// moved to the user's folder without a stay in the programs' data; what was there and nobody touched has none
static void TestZoneMoves557()
{
    WCHAR temp[MAX_PATH], was[MAX_PATH];
    CHECK(GetTempPathW(MAX_PATH, temp) != 0 && GetEnvironmentVariableW(L"APPDATA", was, _countof(was)) != 0);
    const std::wstring plain = std::wstring(temp) + L"saltests557m_" + std::to_wstring(GetCurrentProcessId()), dir = L"\\\\?\\" + plain;
    struct CFile
    {
        bool Written, Followed, Touched; // in the run; written in the target and never where it is not followed; written or moved in the run
    };
    CHECK(SetEnvironmentVariableW(L"APPDATA", (plain + L"\\data").c_str()));
    int written = 0, followed = 0, missing = 0, missingOut = 0, tooMuch = 0;
    for (int round = 0; round < 45; round++)
    {
        unsigned seed = 1000 + round;
        auto rnd = [&](size_t n)
        { seed = seed * 214013 + 2531011; return (size_t)(seed >> 16 & 0x7FFF) % n; };
        std::map<std::wstring, CFile> files;
        std::vector<std::wstring> dirs = {L"\\out", L"\\own", L"\\data"};
        int number = 0;
        auto put = [&](const std::wstring& name, const std::string& text = "x")
        {
            HANDLE h = CreateFileW((dir + name).c_str(), GENERIC_WRITE, 7, NULL, CREATE_ALWAYS, 0, NULL);
            DWORD w;
            BOOL ok = h != INVALID_HANDLE_VALUE && WriteFile(h, text.data(), (DWORD)text.size(), &w, NULL);
            if (h != INVALID_HANDLE_VALUE)
                CloseHandle(h);
            return ok;
        };
        auto in = [](const std::wstring& name, const WCHAR* folder)
        { return name.compare(0, wcslen(folder), folder) == 0; };
        auto step = [&](bool run)
        {
            const size_t what = rnd(run ? 10 : 4);
            const std::wstring to = dirs[rnd(dirs.size())] + (what >= 6 || what == 2 ? L"\\d" : L"\\f") + std::to_wstring(number++);
            if (what <= 1 || files.empty())
            {
                const std::wstring name = dirs[rnd(dirs.size())] + L"\\n" + std::to_wstring(number);
                CHECK(put(name));
                files[name] = {run, run && in(name, L"\\out\\"), run};
            }
            else if (what == 2)
            {
                CHECK(CreateDirectoryW((dir + to).c_str(), NULL));
                dirs.push_back(to);
            }
            else if (what <= 5)
            {
                auto file = files.begin();
                std::advance(file, rnd(files.size()));
                if (what == 3)
                {
                    CHECK(put(file->first, "again"));
                    file->second.Written |= run;
                    file->second.Touched |= run;
                    file->second.Followed |= run && in(file->first, L"\\out\\");
                    return;
                }
                CHECK(MoveFileW((dir + file->first).c_str(), (dir + to).c_str()));
                CFile moved = {file->second.Written, file->second.Followed && !in(to, L"\\data\\"), true};
                files.erase(file);
                files[to] = moved;
            }
            else if (dirs.size() > 3)
            {
                const std::wstring from = dirs[3 + rnd(dirs.size() - 3)], below = from + L"\\";
                if (in(to, below.c_str()))
                    return;
                CHECK(MoveFileW((dir + from).c_str(), (dir + to).c_str()));
                std::map<std::wstring, CFile> moved;
                for (const auto& file : files)
                {
                    const bool is = in(file.first, below.c_str());
                    moved[is ? to + file.first.substr(from.size()) : file.first] = {file.second.Written, file.second.Followed && !(is && in(to, L"\\data\\")), file.second.Touched || is};
                }
                files.swap(moved);
                for (std::wstring& name : dirs)
                {
                    if (in(name + L"\\", below.c_str()))
                        name = to + name.substr(from.size());
                }
            }
        };
        CHECK(CreateDirectoryW(dir.c_str(), NULL));
        for (const WCHAR* name : {L"\\arc", L"\\out", L"\\own", L"\\data", L"\\own\\old"})
            CHECK(CreateDirectoryW((dir + name).c_str(), NULL));
        for (int i = 0; i < 25; i++)
            step(false);
        // the archive in a folder of its own, or right in the programs' data, where only what is new counts
        const std::wstring archive = round % 3 == 2 ? L"\\data\\a.zip" : L"\\arc\\a.zip";
        const bool can = put(archive) && put(archive + L":Zone.Identifier", "[ZoneTransfer]\r\nZoneId=3\r\n");
        if (can)
        {
            Sleep(40);
            CSalZoneRun run;
            run.Archive = dir + archive;
            run.Mark.Read(run.Archive.c_str());
            run.Target = run.WorkDir = dir + L"\\out";
            for (const std::wstring& name : dirs) // a named folder in the target
            {
                if (round % 3 == 1 && in(name, L"\\out\\"))
                    run.Command = L"x \"" + plain + name + L"\"";
            }
            run.Prepare();
            for (int i = 0; i < 40; i++)
                step(true);
            run.Finish(false);
            CHECK(run.Progress.GetFailed() == 0);
            for (const auto& file : files)
            {
                const bool marked = GetFileAttributesW((dir + file.first + L":Zone.Identifier").c_str()) != INVALID_FILE_ATTRIBUTES;
                if (in(file.first, L"\\out\\"))
                {
                    written += file.second.Written;
                    missing += file.second.Written && !marked;
                }
                else if (in(file.first, L"\\own\\") && file.second.Followed && run.HasNumbers())
                {
                    followed++;
                    missingOut += !marked;
                }
                tooMuch += !file.second.Touched && marked;
            }
        }
        CSalZoneProgress progress;
        SalZoneRemoveFolder(progress, dir + L"\\");
        if (!can)
        {
            printf("skipping TestZoneMoves557 (%%TEMP%% has no named streams)\n");
            break;
        }
    }
    SetEnvironmentVariableW(L"APPDATA", was);
    CHECK(missing == 0 && missingOut == 0 && tooMuch == 0);
    printf("TestZoneMoves557: %d files written and in the target, %d without the mark; %d moved out, %d without; %d not touched and marked\n", written, missing, followed, missingOut, tooMuch);
}

// all of them, as on NTFS and as on ReFS and servers: what the watch alone knows, and with the search after a folder was moved
static void TestZoneRuns557()
{
    for (int how = 0; how < 4; how++)
    {
        CSalZoneWatch::NoNumbers = (how & 1) != 0;
        CSalZoneRun::OnlyWatch = how < 2;
        TestZonePlaces557();
        TestZoneRules557();
        TestZoneMoves557();
    }
    CSalZoneWatch::NoNumbers = CSalZoneRun::OnlyWatch = false;
}

// a folder in the temporary one is exchanged for a junction to the user's files while it is being removed: none of them goes
static void TestZoneRemoveRace557()
{
    WCHAR temp[MAX_PATH];
    CHECK(GetTempPathW(MAX_PATH, temp) != 0);
    const std::wstring plain = std::wstring(temp) + L"saltests557x_" + std::to_wstring(GetCurrentProcessId()), dir = L"\\\\?\\" + plain;
    const int files = 200, folders = 400;
    auto fill = [&](const std::wstring& folder)
    {
        BOOL ok = CreateDirectoryW(folder.c_str(), NULL) || GetLastError() == ERROR_ALREADY_EXISTS;
        for (int i = 0; i < files; i++)
        {
            HANDLE h = CreateFileW((folder + L"\\f" + std::to_wstring(i)).c_str(), GENERIC_WRITE, 7, NULL, CREATE_ALWAYS, 0, NULL);
            ok &= h != INVALID_HANDLE_VALUE;
            CloseHandle(h);
        }
        return ok;
    };
    CHECK(CreateDirectoryW(dir.c_str(), NULL) && fill(dir + L"\\mine"));
    int swaps = 0;
    for (int round = 0; round < 6; round++)
    {
        Cmd557(L"mklink /J \"" + plain + L"\\junc\" \"" + plain + L"\\mine\"");
        CHECK(CreateDirectoryW((dir + L"\\tmp").c_str(), NULL) && fill(dir + L"\\tmp\\d"));
        for (int i = 0; i < folders; i++) // listed after 'd', before the first file is deleted
            CreateDirectoryW((dir + L"\\tmp\\e" + std::to_wstring(i)).c_str(), NULL);
        CSalZoneProgress p;
        volatile LONG end = 0;
        std::thread swapper([&]
                            {
            while (p.GetSteps() < 2 && !ReadAcquire(&end)) // the folder is listed, its files are not deleted yet
                YieldProcessor();
            while (!ReadAcquire(&end))
            {
                if (MoveFileW((dir + L"\\tmp\\d").c_str(), (dir + L"\\kept").c_str())) // not while a file in it is open
                {
                    swaps += MoveFileW((dir + L"\\junc").c_str(), (dir + L"\\tmp\\d").c_str()) && p.GetSteps() < folders;
                    break;
                }
            } });
        SalZoneRemoveFolder(p, dir + L"\\tmp\\");
        InterlockedExchange(&end, 1);
        swapper.join();
        for (const WCHAR* rest : {L"\\junc", L"\\tmp\\d", L"\\tmp"}) // a junction, or an empty folder that came too late
            RemoveDirectoryW((dir + rest).c_str());
        CSalZoneProgress rest;
        SalZoneRemoveFolder(rest, dir + L"\\kept\\");
        SalZoneRemoveFolder(rest, dir + L"\\tmp\\");
    }
    int left = 0;
    for (int i = 0; i < files; i++)
        left += GetFileAttributesW((dir + L"\\mine\\f" + std::to_wstring(i)).c_str()) != INVALID_FILE_ATTRIBUTES;
    printf("TestZoneRemoveRace557: %d of %d files of the user are there after %d of 6 exchanges in time\n", left, files, swaps);
    CHECK(left == files && swaps > 0);
    CSalZoneProgress p;
    SalZoneRemoveFolder(p, dir + L"\\");
    CHECK(GetFileAttributesW(dir.c_str()) == INVALID_FILE_ATTRIBUTES);
}

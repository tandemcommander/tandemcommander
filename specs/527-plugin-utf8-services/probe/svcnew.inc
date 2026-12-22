// Feature 527: the calls of the new services (interface 112), included by svcprobe.cpp under
// SVC_NEW. Each text service is called with a large buffer, with a buffer that fits exactly and with
// one byte less; the byte behind the given size must stay. A rule that does not hold writes a line
// "BAD|<what>|0|"; svc_probe.py check counts them.

static int Bad = 0;

static void Rule(BOOL ok, const char* what)
{
    if (!ok)
    {
        Bad++;
        Line("BAD", what, 0, "");
    }
}

static BOOL ValidU8(const char* text)
{
    return *text == 0 || MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text, -1, NULL, 0) > 0;
}

// 'call(buf, size)' returns TRUE when the text was written
template <class F>
static void TextService(const char* service, const char* args, BOOL mayBeEmpty, F call)
{
    char what[400];
    static __declspec(thread) char big[SAL_SHORTTEXT_U8 + 1];
    static __declspec(thread) char small_[SAL_SHORTTEXT_U8 + 1];
    memset(big, 0x55, sizeof(big));
    BOOL r = call(big, SAL_SHORTTEXT_U8);
    big[SAL_SHORTTEXT_U8] = 0;
    Line(service, args, r, big);
    sprintf_s(what, "%s(%s)", service, args);
    Rule(r && (mayBeEmpty || big[0] != 0), what);
    Rule(ValidU8(big), what);
    // the English texts of the expressions "*" and "a**" hold a '?' of their own ("?+* follows nothing");
    // svc_probe.py check compares them letter by letter
    Rule((strchr(big, '?') == NULL || strchr(args, '*') != NULL) && strstr(big, "\xEF\xBF\xBD") == NULL, what);
    int len = (int)strlen(big);
    memset(small_, 0x55, sizeof(small_));
    Rule(call(small_, len + 1) && strcmp(small_, big) == 0 && small_[len + 1] == 0x55, what);
    if (len > 0)
    {
        memset(small_, 0x55, sizeof(small_));
        call(small_, len);
        Rule(small_[0] == 0 && small_[len] == 0x55, what);
        memset(small_, 0x55, sizeof(small_));
        call(small_, 1);
        Rule(small_[0] == 0 && small_[1] == 0x55, what);
    }
    memset(small_, 0x55, sizeof(small_));
    call(small_, 0);
    Rule(small_[0] == 0x55, what);
    call(small_, -1);
    Rule(small_[0] == 0x55, what);
}

static void NewTexts(const char* prefix)
{
    char args[200];
    char name[100];
    sprintf_s(name, "%sPrintDiskSizeU8", prefix);
    for (int mode = 0; mode <= 4; mode++)
        for (int i = 0; i < _countof(Sizes); i++)
        {
            sprintf_s(args, "%I64u,%d", Sizes[i], mode);
            TextService(name, args, FALSE, [&](char* b, int s)
                        { return Gen->PrintDiskSizeU8(b, s, QW(Sizes[i]), mode); });
        }
    sprintf_s(name, "%sPrintTimeLeftU8", prefix);
    for (int i = 0; i < _countof(Times); i++)
    {
        sprintf_s(args, "%I64u", Times[i]);
        TextService(name, args, FALSE, [&](char* b, int s)
                    { return Gen->PrintTimeLeftU8(b, s, QW(Times[i])); });
    }
    sprintf_s(name, "%sExpandPluralFilesDirsU8", prefix);
    for (int mode = 0; mode <= 2; mode++)
        for (int cap = 0; cap <= 1; cap++)
            for (int i = 0; i < _countof(Counts); i++)
            {
                sprintf_s(args, "%d,%d,%d,%d", Counts[i][0], Counts[i][1], mode, cap);
                TextService(name, args, FALSE, [&](char* b, int s)
                            { int l = Gen->ExpandPluralFilesDirsU8(b, s, Counts[i][0], Counts[i][1], mode, cap);
                              Rule(s <= 0 ? l == 0 : l == (int)strlen(b), "length of ExpandPluralFilesDirsU8");
                              return l > 0; });
            }
    sprintf_s(name, "%sExpandPluralBytesFilesDirsU8", prefix);
    for (int subTexts = 0; subTexts <= 1; subTexts++)
        for (int i = 0; i < _countof(Counts); i++)
        {
            sprintf_s(args, "1234567,%d,%d,%d", Counts[i][0], Counts[i][1], subTexts);
            TextService(name, args, FALSE, [&](char* b, int s)
                        { return Gen->ExpandPluralBytesFilesDirsU8(b, s, QW(1234567), Counts[i][0], Counts[i][1], subTexts) > 0; });
        }
    sprintf_s(name, "%sGetGFNErrorTextU8", prefix);
    for (int gfn = GFN_SERVERNAMEMISSING; gfn <= GFN_PATHISINVALID; gfn++)
    {
        sprintf_s(args, "%d", gfn);
        TextService(name, args, FALSE, [&](char* b, int s)
                    { Rule(Gen->GetGFNErrorTextU8(gfn, b, s) == b, "GetGFNErrorTextU8 returns buf"); return s > 0 && b[0] != 0; });
    }
    // regular expressions
    CSalamanderREGEXPSearchData* re = Gen->AllocSalamanderREGEXPSearchData();
    static const char* const wrong[] = {"(", "a)", "[a", "*", "a**", "\\", "[z-a]", "(a*)*", ""};
    for (int i = 0; i < _countof(wrong); i++)
    {
        BOOL ok = re->Set(wrong[i], SASF_FORWARD);
        sprintf_s(args, "%s", wrong[i]);
        sprintf_s(name, "%sGetLastErrorTextU8", prefix);
        const char* old = re->GetLastErrorText();
        if (!ok)
        {
            char oldText[400];
            char what_[100];
            strcpy_s(oldText, old != NULL ? old : "");
            sprintf_s(what_, "%sGetLastErrorText", prefix);
            Line(what_, args, 0, oldText);
            TextService(name, args, FALSE, [&](char* b, int s)
                        { return re->GetLastErrorTextU8(b, s); });
        }
        else
            Line(name, args, -1, "");
    }
    char b[50];
    Rule(re->Set("abc", SASF_FORWARD), "a right expression");
    memset(b, 0x55, sizeof(b));
    Rule(!re->GetLastErrorTextU8(b, sizeof(b)) && b[0] == 0, "no error after a right expression");
    Gen->FreeSalamanderREGEXPSearchData(re);
    // wrong arguments
    memset(b, 0x55, sizeof(b));
    Rule(!Gen->PrintDiskSizeU8(b, sizeof(b), QW(1), 5) && b[0] == 0, "PrintDiskSizeU8 mode 5");
    memset(b, 0x55, sizeof(b));
    Rule(!Gen->PrintDiskSizeU8(b, sizeof(b), QW(1), -1) && b[0] == 0, "PrintDiskSizeU8 mode -1");
    memset(b, 0x55, sizeof(b));
    Rule(Gen->ExpandPluralFilesDirsU8(b, sizeof(b), 1, 0, 3, FALSE) == 0 && b[0] == 0, "ExpandPluralFilesDirsU8 mode 3");
    memset(b, 0x55, sizeof(b));
    Rule(Gen->GetGFNErrorTextU8(9999, b, sizeof(b)) == b && b[0] == 0, "GetGFNErrorTextU8 unknown");
    Rule(!Gen->PrintDiskSizeU8(NULL, 100, QW(1), 0) && !Gen->PrintTimeLeftU8(NULL, 100, QW(1)) &&
             Gen->ExpandPluralFilesDirsU8(NULL, 100, 1, 0, 0, FALSE) == 0 &&
             Gen->ExpandPluralBytesFilesDirsU8(NULL, 100, QW(1), 1, 0, FALSE) == 0 &&
             Gen->GetGFNErrorTextU8(GFN_TOOLONGPATH, NULL, 100) == NULL,
         "NULL buffers");
}

static unsigned __stdcall NewTextsThread(void*)
{
    NewTexts("thread:");
    return 0;
}

// a name as a version up to 0.6.1 stored it on a system with the code page 'cp'
static void Stored(UINT cp, const char* raw, char* u8, int u8Size)
{
    WCHAR w[300];
    MultiByteToWideChar(cp, 0, raw, -1, w, 300);
    WideCharToMultiByte(CP_UTF8, 0, w, -1, u8, u8Size, NULL, NULL);
}

static void NewServices(HWND parent)
{
    char args[1000];
    NewTexts("");
    HANDLE thread = (HANDLE)_beginthreadex(NULL, 0, NewTextsThread, NULL, 0, NULL);
    if (thread != NULL)
    {
        WaitForSingleObject(thread, INFINITE);
        CloseHandle(thread);
    }

    // conversion tables: the two lists agree; each name is found - as it is, as raw bytes, as stored on any system
    int index = 0, index2 = 0, n = 0;
    const char *name, *table, *name8, *table8;
    char tab[256], got[SAL_SHORTTEXT_U8];
    static const UINT cps[] = {874, 932, 936, 949, 950, 1250, 1251, 1252, 1253, 1254, 1255, 1256, 1257, 1258, 65001};
    int storedCount = 0;
    while (Gen->EnumConversionTables(parent, &index, &name, &table))
    {
        Rule(Gen->EnumConversionTablesU8(parent, &index2, &name8, &table8) && index == index2 && table == table8 &&
                 (name == NULL) == (name8 == NULL),
             "both lists of conversion tables agree");
        sprintf_s(args, "%d", n++);
        Line("EnumConversionTablesU8", args, TableSum(table8), name8);
        if (name == NULL)
            continue;
        Rule(ValidU8(name8) && strstr(name8, "\xEF\xBF\xBD") == NULL, "a UTF-8 name");
        sprintf_s(args, "conversion name %d", n - 1);
        TextService("GetConversionTableU8 name", args, FALSE, [&](char* b, int s)
                    { return Gen->GetConversionTableU8(parent, NULL, name8, b, s); });
        const char* spellings[_countof(cps) + 2] = {name8, name};
        static char stored[_countof(cps)][900];
        for (int c = 0; c < _countof(cps); c++)
        {
            Stored(cps[c], name, stored[c], 900);
            spellings[c + 2] = stored[c];
        }
        for (int c = 0; c < _countof(spellings); c++)
        {
            memset(tab, 0, sizeof(tab));
            BOOL r = Gen->GetConversionTableU8(parent, tab, spellings[c], got, sizeof(got));
            sprintf_s(args, "stored name %d spelling %d", n - 1, c);
            Rule(r && memcmp(tab, table, 256) == 0 && strcmp(got, name8) == 0, args);
            storedCount++;
        }
        // the name written over the asked one
        strcpy_s(got, name8);
        Rule(Gen->GetConversionTableU8(parent, NULL, got, got, sizeof(got)) && strcmp(got, name8) == 0, "the same buffer");
        // refused name: the table is not touched
        memset(tab, 0x33, sizeof(tab));
        Rule(!Gen->GetConversionTableU8(parent, tab, name8, got, 3) && got[0] == 0 && tab[0] == 0x33 && tab[255] == 0x33, "a refused name");
    }
    Rule(!Gen->EnumConversionTablesU8(parent, &index2, &name8, &table8) && name8 == NULL && table8 == NULL, "the end of the list");
    Line("GetConversionTableU8", "spellings asked", storedCount, "");
    index2 = 0;
    Rule(Gen->EnumConversionTablesU8(NULL, &index2, NULL, NULL) && index2 == 1, "a list without a name and a table");
    Rule(!Gen->EnumConversionTablesU8(parent, NULL, &name8, &table8), "no index");
    static const char* const none[] = {"", " - ", "nonsense", "Kamenicti - CP1250", NULL};
    for (int i = 0; i < _countof(none); i++)
        Rule(!Gen->GetConversionTableU8(parent, tab, none[i], got, sizeof(got)) && got[0] == 0, "a name of no table");
    TextService("GetWindowsCodePageU8", "", FALSE, [&](char* b, int s)
                { return Gen->GetWindowsCodePageU8(parent, b, s); });
    static const char* const patterns[] = {"P\xF8\xEDli\x9A \x9Elu\x9Dou\xE8k\xFD k\xF9\xF2 \xFAp\xECl \xEF\xE1" "belsk\xE9 \xF3" "dy\r\n",
                                           "P\xFD" "\xA1li\xE7 \xA7lu\x9Cou\x9Fk\xEC k\x85\xE5 \xA3p\xD8l \xD4\xA0" "belsk\x82 \xA2" "dy\r\n",
                                           "plain text\r\n"};
    for (int i = 0; i < _countof(patterns); i++)
    {
        BOOL isText = FALSE;
        sprintf_s(args, "pattern %d", i);
        TextService("RecognizeFileTypeU8", args, TRUE, [&](char* b, int s)
                    { return Gen->RecognizeFileTypeU8(parent, patterns[i], (int)strlen(patterns[i]), FALSE, &isText, b, s); });
        Rule(isText, "a text");
        isText = FALSE;
        Rule(Gen->RecognizeFileTypeU8(parent, patterns[i], (int)strlen(patterns[i]), FALSE, &isText, NULL, 0) && isText, "no code page wanted");
    }

    // installed modules
    index = 0;
    n = 0;
    static char module[SAL_MAX_PATH_UTF8], version[SAL_SHORTTEXT_U8];
    while (Gen->EnumInstalledModulesU8(&index, module, sizeof(module), version, sizeof(version)))
    {
        const char* base = strrchr(module, '\\');
        WCHAR w[2000];
        Rule(base != NULL && version[0] != 0 && MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, module, -1, w, 2000) > 0 &&
                 GetFileAttributesW(w) != INVALID_FILE_ATTRIBUTES,
             "a module that exists");
        sprintf_s(args, "%d", n++);
        Line("EnumInstalledModulesU8", args, 0, base != NULL ? base + 1 : module);
        int again = index - 1;
        char small_[10], ver2[SAL_SHORTTEXT_U8];
        Rule(Gen->EnumInstalledModulesU8(&again, small_, sizeof(small_), ver2, sizeof(ver2)) && again == index && small_[0] == 0 &&
                 strcmp(ver2, version) == 0,
             "a module name that does not fit");
    }
    Rule(n > 5, "the number of modules");

    // the program's commands
    index = 0;
    int cmd, type;
    BOOL enabled;
    while (TRUE)
    {
        int at = index;
        char nameBuf[SAL_SHORTTEXT_U8];
        if (!Gen->EnumSalamanderCommandsU8(&index, &cmd, nameBuf, sizeof(nameBuf), &enabled, &type))
            break;
        sprintf_s(args, "cmd %d type %d", cmd, type);
        TextService("EnumSalamanderCommandsU8", args, FALSE, [&](char* b, int s)
                    { int j = at; BOOL r = Gen->EnumSalamanderCommandsU8(&j, NULL, b, s, NULL, NULL); return r && s > 0 && b[0] != 0; });
        int type2 = -1;
        BOOL enabled2 = 77;
        TextService("GetSalamanderCommandU8", args, FALSE, [&](char* b, int s)
                    { BOOL r = Gen->GetSalamanderCommandU8(cmd, b, s, &enabled2, &type2); return r && s > 0 && b[0] != 0; });
        Rule(type2 == type && enabled2 != 77 && !enabled2 == !enabled, "the state of a command");
        Rule(Gen->GetSalamanderCommandU8(cmd, NULL, 0, NULL, NULL), "a command without a name");
    }
    Rule(!Gen->GetSalamanderCommandU8(499, got, sizeof(got), &enabled, &type) && got[0] == 0, "an unknown command");

    // the hot key of the plug-in's menu item
    TextService("GetMenuItemHotKeyU8", "", FALSE, [&](char* b, int s)
                { WORD key = 0; BOOL r = Gen->GetMenuItemHotKeyU8(1, &key, b, s); Rule(key != 0, "the key"); return r && s > 0 && b[0] != 0; });
    Rule(Gen->GetMenuItemHotKeyU8(1, NULL, NULL, 0) && !Gen->GetMenuItemHotKeyU8(2, NULL, NULL, 0), "a hot key without a text");

    // the folder picker (Debug seam)
    for (int i = 0; i < _countof(Picks); i++)
    {
        WritePick(Picks[i]);
        static char path[SAL_MAX_PATH_UTF8];
        strcpy_s(path, "C:\\before");
        BOOL r = Gen->GetTargetDirectoryU8(parent, "title", "comment", path, sizeof(path), FALSE, path);
        sprintf_s(args, "pick %d", i);
        Line("GetTargetDirectoryU8", args, r, path);
        Rule(r && strcmp(path, Picks[i]) == 0, "the picked folder");
        memset(path, 0x55, 100);
        r = Gen->GetTargetDirectoryU8(parent, NULL, NULL, path, (int)strlen(Picks[i]) + 1, FALSE, NULL);
        Rule(r && strcmp(path, Picks[i]) == 0 && path[strlen(path) + 1] == 0x55, "a folder that fits exactly");
    }
    Rule(!Gen->GetTargetDirectoryU8(parent, NULL, NULL, NULL, 100, FALSE, NULL), "no path buffer");
    {
        // a folder of 300 letters of 3 bytes: longer than MAX_PATH, picked whole
        static char longPath[1100];
        strcpy_s(longPath, "C:\\");
        for (int i = 0; i < 300; i++)
            strcat_s(longPath, i % 50 == 49 ? "\\" : "\xE4\xB8\xAD");
        strcat_s(longPath, "x");
        WritePick(longPath);
        static char path[SAL_MAX_PATH_UTF8];
        Rule(Gen->GetTargetDirectoryU8(parent, NULL, NULL, path, sizeof(path), FALSE, NULL) && strcmp(path, longPath) == 0, "a long folder");
    }
    SetEnvironmentVariableW(L"TC_PROBE_PICKFOLDER_FILE", NULL);
    Line("RULES", "broken", Bad, "");
}

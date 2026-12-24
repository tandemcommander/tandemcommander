// SPDX-FileCopyrightText: 2023 Open Salamander Authors
// SPDX-License-Identifier: GPL-2.0-or-later
// CommentsTranslationProject: TRANSLATED

#include "precomp.h"

#include "codetbl.h"
#include "cfgdlg.h"
#include "salconvname.h" // feature 527

CCodeTables CodeTables;

//
//*****************************************************************************
// CCodeTable
//

char* ReadTable(const char* fileName, char* table)
{ // reads the 'fileName' file, converts it using 'table'; returns an error message on failure, otherwise NULL
    CALL_STACK_MESSAGE2("ReadTable(%s,)", fileName);
    char* text = NULL;
    // feature 171: fileName is UTF-8 (the program's folder may be outside the code page), opened wide
    HANDLE hFile = SalCreateFile(fileName, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING,
                                 FILE_FLAG_SEQUENTIAL_SCAN, NULL);
    if (hFile != INVALID_HANDLE_VALUE)
    {
        if (GetFileSize(hFile, NULL) == 256)
        {
            char buf[256];
            DWORD read;
            if (ReadFile(hFile, buf, 256, &read, NULL) && read == 256)
            {
                int i;
                for (i = 0; i < 256; i++)
                    table[i] = buf[table[i]];
            }
            else
            {
                text = GetErrorText(GetLastError());
            }
        }
        else
            text = LoadStrU8(IDS_VIEWERBADFILESIZE); // goes into a UTF-8 template (feature 127)
        HANDLES(CloseHandle(hFile));
    }
    else
    {
        text = GetErrorText(GetLastError());
    }
    return text;
}

// feature 127: the paths of this file came from GetModuleFileName (the A function: code page);
// since feature 171 they are UTF-8 (SalGetModuleDirU8) - a full name in convert.cfg may still be one.
// For a message composed with a UTF-8 template the path is given as UTF-8 too - a program
// installed under a folder with accented letters would otherwise garble the whole message.
// Returns 'path' itself when it already is UTF-8 (or cannot be converted). One static buffer:
// the code tables are read by the main thread, one message at a time. (A plain function: the
// callers use __try and may not hold objects with destructors.)
static const char* MsgPath(const char* path)
{
    static char buf[3 * MAX_PATH];
    if (path == NULL || SalU8ToW(path, -1, NULL, 0) != 0)
        return path; // valid UTF-8 (ASCII included), of any length (feature 526)
    WCHAR pathW[MAX_PATH];
    if (SalLegacyToW(path, -1, pathW, _countof(pathW)) == 0 ||
        SalWToU8(pathW, -1, buf, _countof(buf)) == 0)
        return path;
    return buf;
}

#define CODETBL_TEXTBUF_SIZE (MAX_PATH + 500) // size of InitAux's 'textBuf' (feature 127: bounded compositions)

void InitAux(HWND hWindow, TIndirectArray<CCodeTablesData>& Data,
             char* fileMem, DWORD fileSize, char* fileName, char* fileNameEnd, char* textBuf,
             char* winCodePage, DWORD* identifier, char* description)
{
    char* txt = fileMem;
    char nameBuf[200];
    char* name;
    char table[256];

    char convertCfgFileName[SAL_MODULE_PATH_U8]; // for error messages (feature 171: as large as fileName)
    strcpy_s(convertCfgFileName, fileName);

    BOOL comment;
    char* text; // != NULL - means an error message
    char* endTxt = txt + fileSize;
    __try
    {
        while (txt < endTxt)
        {
            comment = FALSE;
            text = NULL;
            name = nameBuf;

            if (endTxt - txt >= 18 && StrNICmp(txt, "WINDOWS_CODE_PAGE=", 18) == 0)
            {
                txt += 18;      // skip "WINDOWS_CODE_PAGE="
                comment = TRUE; // do not process further (treat it as a comment)

                // read the "windows code page" name
                while (txt < endTxt && (*txt == ' ' || *txt == '\t'))
                    txt++; // skip white spaces
                char* beg = txt;
                while (txt < endTxt && *txt != '\r' && *txt != '\n')
                    txt++;
                int l = (int)min(txt - beg, 100);
                memcpy(winCodePage, beg, l);
                while (l > 0 && (winCodePage[l - 1] == ' ' || winCodePage[l - 1] == '\t'))
                    l--; // trim trailing white spaces
                winCodePage[l] = 0;
            }
            else if (endTxt - txt >= 29 && StrNICmp(txt, "WINDOWS_CODE_PAGE_IDENTIFIER=", 29) == 0)
            {
                txt += 29;      // skip "WINDOWS_CODE_PAGE_IDENTIFIER="
                comment = TRUE; // treat the rest as a comment

                // read the identifier
                while (txt < endTxt && (*txt == ' ' || *txt == '\t'))
                    txt++; // skip white spaces
                char* beg = txt;
                while (txt < endTxt && *txt != '\r' && *txt != '\n')
                    txt++;
                int l = (int)min(txt - beg, 100);
                char buff[101];
                memcpy(buff, beg, l);
                while (l > 0 && (identifier[l - 1] == ' ' || identifier[l - 1] == '\t'))
                    l--; // trim trailing white spaces
                buff[l] = 0;
                *identifier = atoi(buff);
            }
            else if (endTxt - txt >= 30 && StrNICmp(txt, "WINDOWS_CODE_PAGE_DESCRIPTION=", 30) == 0)
            {
                txt += 30;      // skip "WINDOWS_CODE_PAGE_DESCRIPTION="
                comment = TRUE; // do not process further (treat it as a comment)

                // read the description
                while (txt < endTxt && (*txt == ' ' || *txt == '\t'))
                    txt++; // skip white spaces
                char* beg = txt;
                while (txt < endTxt && *txt != '\r' && *txt != '\n')
                    txt++;
                int l = (int)min(txt - beg, 100);
                memcpy(description, beg, l);
                while (l > 0 && (description[l - 1] == ' ' || description[l - 1] == '\t'))
                    l--; // trim trailing white spaces
                description[l] = 0;
            }
            else
            {
                if (*txt == '=' && txt + 1 < endTxt && *(txt + 1) == '=') // separator
                {
                    name = NULL;
                }
                else
                {
                    if (*txt == '#') // comment
                    {
                        comment = TRUE;
                    }
                    else // name=files
                    {
                        char* beg = txt;
                        BOOL white = TRUE;
                        while (txt < endTxt && *txt != '=' && *txt != '\r' && *txt != '\n')
                        {
                            if (*txt != ' ' && *txt != '\t')
                                white = FALSE;
                            txt++;
                        }
                        if (txt < endTxt && *txt == '=' && txt > beg)
                        {
                            int l = (int)min(txt - beg, 199);
                            memcpy(name, beg, l);
                            name[l] = 0;

                            int maxFileNameLen = (int)(SAL_MODULE_PATH_U8 - (fileNameEnd - fileName) - 1); // the caller's buffer (feature 171)
                            int i;
                            for (i = 0; i < 256; i++)
                                table[i] = i;
                            do
                            {
                                txt++; // skip '=' or '|'
                                beg = txt;
                                while (txt < endTxt && *txt != '\r' && *txt != '\n' && *txt != '|')
                                    txt++;
                                if (beg < txt) // another encoding file (or ANSI->OEM/OEM->ANSI)
                                {
                                    if (*beg == '\\' || beg + 1 < txt && *(beg + 1) == ':') // full-name (UNC, normal)
                                    {
                                        char fullName[SAL_MODULE_PATH_U8];
                                        // feature 525: one that does not fit is refused (an empty name: the
                                        // error below), never cut = another file
                                        l = txt - beg < _countof(fullName) ? (int)(txt - beg) : 0;
                                        memcpy(fullName, beg, l);
                                        fullName[l] = 0;

                                        text = ReadTable(fullName, table);
                                        if (text != NULL)
                                        {
                                            _snprintf_s(textBuf, CODETBL_TEXTBUF_SIZE, _TRUNCATE, LoadStrU8(IDS_VIEWERERROPENFILE), MsgPath(fullName), text); // UTF-8 template: the composed text is UTF-8 (feature 127)
                                            SalU8TrimIncompleteTail(textBuf); // a cut text ends at a whole character (feature 127)
                                            text = textBuf;
                                        }
                                    }
                                    else
                                    {
                                        if (*beg == ':') // internal variable (ANSI->OEM or OEM->ANSI)
                                        {
                                            char buf[256];
                                            l = (int)min((txt - beg) - 1, 255);
                                            memcpy(buf, beg + 1, l);
                                            buf[l] = 0;
                                            if (StrICmp(buf, "ansi->oem") == 0)
                                            {
                                                CharToOemBuff(table, table, 256);
                                            }
                                            else
                                            {
                                                if (StrICmp(buf, "oem->ansi") == 0)
                                                {
                                                    OemToCharBuff(table, table, 256);
                                                }
                                                else
                                                {
                                                    _snprintf_s(textBuf, CODETBL_TEXTBUF_SIZE, _TRUNCATE, LoadStrU8(IDS_VIEWERBADINTCODING), MsgPath(convertCfgFileName)); // UTF-8 template: the composed text is UTF-8 (feature 127)
                                                    SalU8TrimIncompleteTail(textBuf); // a cut text ends at a whole character (feature 127)
                                                    text = textBuf;
                                                }
                                            }
                                        }
                                        else // relative file name
                                        {
                                            l = txt - beg <= maxFileNameLen ? (int)(txt - beg) : 0; // as the full name above
                                            memcpy(fileNameEnd, beg, l);
                                            fileNameEnd[l] = 0;

                                            text = ReadTable(fileName, table);
                                            if (text != NULL)
                                            {
                                                _snprintf_s(textBuf, CODETBL_TEXTBUF_SIZE, _TRUNCATE, LoadStrU8(IDS_VIEWERERROPENFILE), MsgPath(fileName), text); // UTF-8 template: the composed text is UTF-8 (feature 127)
                                                SalU8TrimIncompleteTail(textBuf); // a cut text ends at a whole character (feature 127)
                                                text = textBuf;
                                            }
                                        }
                                    }
                                }
                            } while (text == NULL && txt < endTxt && *txt != '\r' && *txt != '\n');
                        }
                        else // missing '=' or it's at the start of the line (and not doubled)
                        {
                            if (!white || txt < endTxt && *txt == '=')
                            {
                                _snprintf_s(textBuf, CODETBL_TEXTBUF_SIZE, _TRUNCATE, LoadStrU8(IDS_VIEWERINVALIDLINE), MsgPath(convertCfgFileName)); // UTF-8 template: the composed text is UTF-8 (feature 127)
                                SalU8TrimIncompleteTail(textBuf); // a cut text ends at a whole character (feature 127)
                                text = textBuf;
                            }
                            else
                                comment = TRUE;
                        }
                    }
                }
            }

            if (text == NULL && !comment) // add code to the code table
            {
                CCodeTablesData* code = new CCodeTablesData;
                if (code != NULL)
                {
                    if (name != NULL) // regular entry
                    {
                        code->Name = DupStr(name);
                    }
                    else // separator
                    {
                        code->Name = NULL;
                    }
                    if (name != NULL && code->Name == NULL)
                    {
                        delete code;
                        TRACE_E(LOW_MEMORY);
                    }
                    else
                    {
                        memcpy(code->Table, table, 256);
                        Data.Add(code);
                        if (!Data.IsGood())
                        {
                            Data.ResetState();
                            free(code->Name);
                            delete code;
                        }
                    }
                }
            }

            // move txt behind the first EOL
            while (txt < endTxt && *txt != '\r' && *txt != '\n')
                txt++;
            if (txt < endTxt)
            {
                if (*txt == '\r') // '\r'
                {
                    if (txt + 1 < endTxt && *(txt + 1) == '\n')
                        txt += 2; // '\r\n'
                    else
                        txt++;
                }
                else
                    txt++; // '\n'
            }

            if (text != NULL)
            {
                SalMessageBox(hWindow, text, LoadStrU8(IDS_ERRORTITLE), MB_OK | MB_ICONEXCLAMATION);
            }
        }
        if (winCodePage[0] == 0)
            TRACE_E("File " << fileName << " does not contain assignment to WINDOWS_CODE_PAGE!");
        if (*identifier == 0xffffffff)
            TRACE_E("File " << fileName << " does not contain assignment to WINDOWS_CODE_PAGE_IDENTIFIER!");
        if (description[0] == 0)
            TRACE_E("File " << fileName << " does not contain assignment to WINDOWS_CODE_PAGE_DESCRIPTION!");
    }
    __except (HandleFileException(GetExceptionInformation(), fileMem, fileSize))
    {
        // file error
        char buf[MAX_PATH + 100];
        _snprintf_s(buf, _TRUNCATE, LoadStrU8(IDS_FILEREADERROR), MsgPath(fileName));
        SalU8TrimIncompleteTail(buf);
        SalMessageBox(hWindow, buf, LoadStrU8(IDS_ERRORTITLE), MB_OK | MB_ICONEXCLAMATION);
    }
}

CCodeTable::CCodeTable(HWND hWindow, const char* dirName)
    : Data(10, 5)
{
    WinCodePage[0] = 0;
    WinCodePageU8[0] = 0;
    WinCodePageIdentifier = 0xffffffff; // 0 is unsuitable because GetACP returns 0 for UNICODE-only encodings
    WinCodePageDescription[0] = 0;
    strcpy(DirectoryName, dirName);
    State = ctsDefaultValues;

    // feature 171: UTF-8 and wide (an install folder outside the code page gave '?' through
    // GetModuleFileName A - no conversion table loaded); InitAux takes a SAL_MODULE_PATH_U8 buffer
    char fileName[SAL_MODULE_PATH_U8];
    char* fileNameEnd = NULL;
    HANDLE hFile = INVALID_HANDLE_VALUE;
    if (SalGetModuleDirU8(HInstance, fileName, 3 * MAX_PATH))
    {
        fileNameEnd = fileName + strlen(fileName);
        if (_snprintf_s(fileNameEnd, _countof(fileName) - (fileNameEnd - fileName) - 16, _TRUNCATE, "convert\\%s\\", dirName) >= 0)
        {
            fileNameEnd += strlen(fileNameEnd);
            strcpy(fileNameEnd, "convert.cfg");
            hFile = SalCreateFile(fileName, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING,
                                  FILE_FLAG_SEQUENTIAL_SCAN, NULL);
        }
    }
    if (hFile != INVALID_HANDLE_VALUE)
    {
        char textBuf[CODETBL_TEXTBUF_SIZE];
        DWORD err = NO_ERROR;
        DWORD fileSize = GetFileSize(hFile, NULL);
        if (fileSize != 0xFFFFFFFF)
        {
            HANDLE mFile = HANDLES(CreateFileMapping(hFile, NULL, PAGE_READONLY,
                                                     0, 0, NULL));
            if (mFile != NULL)
            {
                char* fileMem = (char*)HANDLES(MapViewOfFile(mFile, FILE_MAP_READ,
                                                             0, 0, 0));
                if (fileMem != NULL)
                {
                    InitAux(hWindow, Data, fileMem, fileSize, fileName, fileNameEnd,
                            textBuf, WinCodePage, &WinCodePageIdentifier, WinCodePageDescription);
                    State = ctsSuccessfullyLoaded;

                    HANDLES(UnmapViewOfFile(fileMem));
                }
                else
                    err = GetLastError();
                HANDLES(CloseHandle(mFile));
            }
            else
                err = GetLastError();
        }
        else
            err = GetLastError();
        HANDLES(CloseHandle(hFile));

        if (err != NO_ERROR)
        {
            _snprintf_s(textBuf, _TRUNCATE, LoadStrU8(IDS_VIEWERERROPENCODES), MsgPath(fileName), GetErrorText(err));
            SalU8TrimIncompleteTail(textBuf);
            SalMessageBox(hWindow, textBuf, LoadStrU8(IDS_ERRORTITLE), MB_OK | MB_ICONEXCLAMATION);
        }
    }
    else // if convert\\xxx\\convert.cfg is missing, "load" the default configuration
    {
        // code-page text: for the old services of the interface
        lstrcpyn(WinCodePage, LoadStrCodePage(IDS_VIEWERANSICODEPAGE), 101); // "ANSI" code page
        CopyTextOrRefuse(WinCodePageU8, _countof(WinCodePageU8), LoadStrU8(IDS_VIEWERANSICODEPAGE));
        int i;
        for (i = 0; i < 2; i++)
        {
            CCodeTablesData* code = new CCodeTablesData;
            if (code != NULL)
            {
                int k;
                for (k = 0; k < 256; k++)
                    code->Table[k] = k;
                switch (i)
                {
                case 0:
                {
                    // code-page text: for the old services of the interface
                    code->Name = DupStr(LoadStrCodePage(IDS_VIEWEROEM2ANSICODING));
                    code->NameU8 = DupStr(LoadStrU8(IDS_VIEWEROEM2ANSICODING)); // feature 527: not from the code page (its '?')
                    OemToCharBuff(code->Table, code->Table, 256);
                    break;
                }

                case 1:
                {
                    // code-page text: for the old services of the interface
                    code->Name = DupStr(LoadStrCodePage(IDS_VIEWERANSI2OEMCODING));
                    code->NameU8 = DupStr(LoadStrU8(IDS_VIEWERANSI2OEMCODING)); // feature 527: not from the code page (its '?')
                    CharToOemBuff(code->Table, code->Table, 256);
                    break;
                }
                }

                if (code->Name == NULL)
                {
                    free(code->NameU8);
                    delete code;
                    TRACE_E(LOW_MEMORY);
                }
                else
                {
                    Data.Add(code);
                    if (!Data.IsGood())
                    {
                        Data.ResetState();
                        free(code->NameU8);
                        free(code->Name);
                        delete code;
                    }
                }
            }
        }
    }
    MakeU8Names();
}

BOOL CCodeTable::TextToU8(const char* raw, char* u8, int u8Size) const
{
    WCHAR w[SAL_CONVNAME_W];
    char text[SAL_CONVNAME_U8];
    return CopyTextOrRefuse(u8, u8Size, SalConvNameRawToW(raw, WinCodePageIdentifier, w) != 0 && SalWToU8(w, -1, text, _countof(text)) != 0 ? text : NULL);
}

void CCodeTable::MakeU8Names()
{
    if (WinCodePageU8[0] == 0) // the built-in tables have it already
        TextToU8(WinCodePage, WinCodePageU8, _countof(WinCodePageU8));
    for (int i = 0; i < Data.Count; i++)
    {
        CCodeTablesData* data = Data[i];
        if (data->Name != NULL && data->NameU8 == NULL)
        {
            char nameU8[SAL_CONVNAME_U8];
            if (TextToU8(data->Name, nameU8, _countof(nameU8)))
                data->NameU8 = DupStr(nameU8);
            if (data->NameU8 == NULL)
            {
                TRACE_E(LOW_MEMORY);
                free(data->Name);
                Data.Delete(i--); // a table without a name would look like a separator
            }
        }
    }
}

CCodeTable::~CCodeTable()
{
    int i;
    for (i = 0; i < Data.Count; i++)
    {
        if (Data[i]->Name != NULL)
            free(Data[i]->Name);
        if (Data[i]->NameU8 != NULL)
            free(Data[i]->NameU8);
    }
}

//
//*****************************************************************************
// CCodeTables
//

CCodeTables::CCodeTables()
    : Preloaded(1, 5)
{
    Loaded = FALSE;
    HANDLES(InitializeCriticalSection(&LoadCS));
    HANDLES(InitializeCriticalSection(&PreloadCS));
    Table = NULL;
}

CCodeTables::~CCodeTables()
{
    if (Table != NULL)
        delete Table;
    HANDLES(DeleteCriticalSection(&LoadCS));
    HANDLES(DeleteCriticalSection(&PreloadCS));
}

void CCodeTables::PreloadAllConversions()
{
    HANDLES(EnterCriticalSection(&PreloadCS));
    Preloaded.DestroyMembers();

    // feature 171: the convert folder by a UTF-8 path, listed wide (an install folder outside the
    // code page gave '?' through GetModuleFileName A and no table was found)
    char path[SAL_MODULE_PATH_U8];
    WIN32_FIND_DATAW find;
    HANDLE hFind = INVALID_HANDLE_VALUE; // no folder: nothing listed (PreloadCS is left below)
    if (SalGetModuleDirU8(NULL, path, 3 * MAX_PATH))
    {
        strcat_s(path, "convert\\*.*");
        hFind = SalFindFirstFile(path, &find);
    }
    if (hFind != INVALID_HANDLE_VALUE)
    {
        do
        {
            char dirName[SAL_FIND_NAME_U8];
            if ((find.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) &&
                SalWToU8(find.cFileName, -1, dirName, sizeof(dirName)) != 0 &&
                strlen(dirName) < MAX_PATH) // CCodeTable::DirectoryName holds MAX_PATH
            {
                if (dirName[0] != 0 && strcmp(dirName, ".") != 0 && strcmp(dirName, "..") != 0)
                {
                    // try to open the internal convert.cfg file
                    CCodeTable* table = new CCodeTable(NULL, dirName);
                    if (table == NULL)
                    {
                        TRACE_E(LOW_MEMORY);
                        break;
                    }
                    if (table->GetState() == ctsSuccessfullyLoaded)
                    {
                        Preloaded.Add(table);
                        if (!Preloaded.IsGood())
                        {
                            Preloaded.ResetState();
                            delete table;
                            break;
                        }
                    }
                    else
                        delete table; //  we are not interested in the default table -- discard it
                }
            }
        } while (SalFindNextFile(hFind, &find));
        HANDLES(FindClose(hFind));
    }
}

void CCodeTables::FreePreloadedConversions()
{
    Preloaded.DestroyMembers();
    HANDLES(LeaveCriticalSection(&PreloadCS));
}

BOOL CCodeTables::EnumPreloadedConversions(int* index, const char** winCodePage,
                                           DWORD* winCodePageIdentifier,
                                           const char** winCodePageDescription,
                                           const char** dirName)
{
    if (*index < 0 || *index >= Preloaded.Count)
        return FALSE;
    CCodeTable* table = Preloaded[*index];
    *winCodePage = table->WinCodePage;
    *winCodePageIdentifier = table->WinCodePageIdentifier;
    *winCodePageDescription = table->WinCodePageDescription;
    *dirName = table->DirectoryName;
    (*index)++;
    return TRUE;
}

BOOL CCodeTables::GetPreloadedIndex(const char* dirName, int* index)
{
    int i;
    for (i = 0; i < Preloaded.Count; i++)
    {
        CCodeTable* table = Preloaded[i];
        if (stricmp(dirName, table->DirectoryName) == 0)
        {
            *index = i;
            return TRUE;
        }
    }
    return FALSE;
}

void CCodeTables::GetBestPreloadedConversion(const char* cfgDirName, char* dirName)
{
    //  criterion (1): cfgDirName
    int dummy;
    if (cfgDirName[0] != '*' &&
        GetPreloadedIndex(cfgDirName, &dummy))
    {
        strcpy(dirName, cfgDirName);
        return;
    }

    //  criterion (2): item matching the OS code page
    DWORD cp = GetACP();
    int i;
    for (i = 0; i < Preloaded.Count; i++)
    {
        CCodeTable* table = Preloaded[i];
        if (table->WinCodePageIdentifier == cp)
        {
            strcpy(dirName, table->DirectoryName);
            return;
        }
    }

    //  criterion (3): westeuro
    if (GetPreloadedIndex("westeuro", &dummy))
    {
        strcpy(dirName, "westeuro");
        return;
    }

    if (Preloaded.Count > 0)
    {
        //  criterion (4): first in the list
        strcpy(dirName, Preloaded[0]->DirectoryName);
        return;
    }
    else
    {
        //  criterion (5): if there is no item in the list, return an empty string
        dirName[0] = 0;
        return;
    }
}

BOOL CCodeTables::Init(HWND hWindow)
{
    BOOL ret = TRUE;
    CALL_STACK_MESSAGE1("CCodeTables::Init()");
    HANDLES(EnterCriticalSection(&LoadCS));
    if (!Loaded)
    {
        BOOL findBest = FALSE;
        if (Configuration.ConversionTable[0] != '*')
        {
            // if the path to convert.cfg is initialized, try to load it
            Table = new CCodeTable(hWindow, Configuration.ConversionTable);
            if (Table != NULL && Table->GetState() != ctsSuccessfullyLoaded)
            {
                // if the load did not succeed perfectly, give other tables a chance
                findBest = TRUE;
            }
        }
        else
            findBest = TRUE;

        if (findBest)
        {
            if (Table != NULL)
            {
                delete Table;
                Table = NULL;
            }
            PreloadAllConversions();
            char dirName[MAX_PATH];
            GetBestPreloadedConversion(Configuration.ConversionTable, dirName);
            FreePreloadedConversions();
            strcpy(Configuration.ConversionTable, dirName);
            Table = new CCodeTable(hWindow, Configuration.ConversionTable);
            // do not check Table->State anymore -- accept anything
        }
        if (Table == NULL)
            TRACE_E(LOW_MEMORY);
        Loaded = Table != NULL;
        ret = Loaded;
    }
    HANDLES(LeaveCriticalSection(&LoadCS));
    return ret;
}

void CCodeTables::InitMenu(HMENU menu, int& codeType)
{
    CALL_STACK_MESSAGE1("CCodeTables::InitMenu(,)");
    if (!Loaded)
    {
        TRACE_E("CCodeTables::InitMenu: Table is not loaded");
        return;
    }
    MENUITEMINFO mi;
    if (GetMenuItemCount(menu) == 0) // empty menu, needs to be filled
    {
        int count = 0;
        memset(&mi, 0, sizeof(mi));
        mi.cbSize = sizeof(mi);
        mi.fMask = MIIM_TYPE | MIIM_ID;
        mi.fType = MFT_STRING;
        mi.wID = CM_CODING_MIN;
        mi.dwTypeData = LoadStrU8(IDS_VIEWERNONECODING);
        SalInsertMenuItemInfoU8(menu, count++, TRUE, &mi);

        int i;
        for (i = 0; i < Table->Data.Count; i++)
        {
            if (Table->Data[i]->Name == NULL) // separator
            {
                // if nothing follows the separator, do not insert it
                if (i == Table->Data.Count - 1)
                    continue;

                memset(&mi, 0, sizeof(mi));
                mi.cbSize = sizeof(mi);
                mi.fMask = MIIM_TYPE;
                mi.fType = MFT_SEPARATOR;
                SalInsertMenuItemInfoU8(menu, count++, TRUE, &mi);
            }
            else
            {
                memset(&mi, 0, sizeof(mi));
                mi.cbSize = sizeof(mi);
                mi.fMask = MIIM_TYPE | MIIM_ID;
                mi.fType = MFT_STRING;
                mi.wID = CM_CODING_MIN + i + 1; // +1 because of 'None'
                if (mi.wID > CM_CODING_MAX)
                {
                    TRACE_E("mi.wID > CM_CODING_MAX");
                    break;
                }
                // table names are UTF-8 when valid; legacy-encoded names take
                // the ANSI fallback inside the helper (feature 010)
                SalInsertMenuItemU8(menu, count++, TRUE, &mi, Table->Data[i]->Name);
            }
        }
    }

    // set the selected conversion radio
    if (!Valid(codeType))
        codeType = 0;                                             // invalid codeType -> fallback to 'none'
    if (codeType == 0 || Table->Data[codeType - 1]->Name != NULL) // neither "none", nor a separator
        CheckMenuRadioItem(menu, CM_CODING_MIN, CM_CODING_MAX, CM_CODING_MIN + codeType, MF_BYCOMMAND);
}

void CCodeTables::Next(int& codeType)
{
    CALL_STACK_MESSAGE1("CCodeTables::Next()");
    if (!Loaded)
    {
        TRACE_E("CCodeTables::Next: Table is not loaded");
        return;
    }
    int i;
    for (i = codeType + 1; i < Table->Data.Count + 1; i++)
    {
        if (Table->Data[i - 1]->Name != NULL)
        {
            codeType = i;
            return;
        }
    }
    codeType = 0;
}

void CCodeTables::Previous(int& codeType)
{
    CALL_STACK_MESSAGE1("CCodeTables::Previous()");
    if (!Loaded)
    {
        TRACE_E("CCodeTables::Previous: Table is not loaded");
        return;
    }
    if (codeType > Table->Data.Count)
        codeType = Table->Data.Count;
    if (codeType == 0)
        codeType = Table->Data.Count + 1;
    int i;
    for (i = codeType - 1; i > 0; i--)
    {
        if (Table->Data[i - 1]->Name != NULL)
        {
            codeType = i;
            return;
        }
    }
    codeType = 0;
}

BOOL CCodeTables::EnumCodeTables(HWND parent, int* index, const char** name, const char** table, BOOL u8)
{
    CALL_STACK_MESSAGE1("CCodeTables::EnumCodeTables(, , ,)");
    if (name != NULL)
        *name = NULL;
    if (table != NULL)
        *table = NULL;
    if (*index == 0)
    {
        CodeTables.Init(parent);
        if (!Loaded)
        {
            TRACE_E("CCodeTables::EnumCodeTables: Table is not loaded");
            return FALSE;
        }
    }
    if (*index < Table->Data.Count)
    {
        char* n = Table->Data[*index]->Name;
        if (n != NULL)
        {
            if (name != NULL)
                *name = u8 ? Table->Data[*index]->NameU8 : n;
            if (table != NULL)
                *table = Table->Data[*index]->Table;
        }
        (*index)++;
        return TRUE;
    }
    return FALSE;
}

BOOL CCodeTables::GetCode(char* table, int& codeType)
{
    CALL_STACK_MESSAGE1("CCodeTables::GetCode(,)");
    if (!Loaded)
    {
        TRACE_E("CCodeTables::GetCode: Table is not loaded");
        return FALSE;
    }
    if (!Valid(codeType))
        codeType = 0;
    if (codeType == 0)
        return FALSE; // 'none'
    memcpy(table, Table->Data[codeType - 1]->Table, 256);
    return TRUE;
}

// compares a conversion name with a candidate, ignoring spaces, dashes and the
// menu accelerator '&' (extracted unchanged from GetCodeType, feature 069)
static BOOL CodingNameEqual(const char* n, const char* c)
{
    while (1)
    {
        while (*n != 0 && (*n <= ' ' || *n == '-' || *n == '&'))
            n++;
        while (*c != 0 && (*c <= ' ' || *c == '-') || *c == '&')
            c++;
        if (LowerCase[*n] != LowerCase[*c] || *n == 0)
            break;
        n++;
        c++;
    }
    return *n == 0 && *c == 0;
}

BOOL CCodeTables::GetCodeType(const char* coding, int& codeType)
{
    CALL_STACK_MESSAGE2("CCodeTables::GetCode(%s, )", coding);
    if (!Loaded)
    {
        TRACE_E("CCodeTables::GetCodeType: Table is not loaded");
        return FALSE;
    }
    // feature 069 (F-P4-01): the viewer's default conversion was silently lost
    // on every restart whenever its name is not plain ASCII (the eight
    // Kamenicti / KOI-8 CS2 entries of convert\centeuro).  The name is written
    // to the registry as the bytes of convert.cfg - legacy-encoded - and the
    // registry facade stores it as text and hands it back as UTF-8, so this
    // byte comparison could never match again and the default fell back to
    // "none".
    //   The table's own names are deliberately NOT re-encoded: they are handed
    // to plugins by CSalamanderGeneral::EnumConversionTables and are accepted
    // back through GetConversionTable(), and dbviewer and filecomp store them
    // in their own configuration - changing those bytes would break their saved
    // settings and the plugin-facing freeze.  Instead the lookup accepts both
    // spellings of the caller's string, which is purely additive: a name that
    // matched before still matches.
    char legacy[512];
    const char* codingAlt = NULL;
    WCHAR codingW[512];
    if (SalU8ToW(coding, -1, codingW, _countof(codingW)) != 0 &&
        // WC_NO_BEST_FIT_CHARS: no transliteration, so the alternate spelling
        // cannot match a name it only resembles
        WideCharToMultiByte(CP_ACP, WC_NO_BEST_FIT_CHARS, codingW, -1, legacy,
                            _countof(legacy), NULL, NULL) != 0 &&
        strcmp(legacy, coding) != 0) // only when the two spellings really differ
    {
        codingAlt = legacy;
    }
    int i;
    for (i = 0; i < Table->Data.Count; i++)
    {
        const char* n = Table->Data[i]->Name;
        if (n != NULL) // not a separator
        {
            if (CodingNameEqual(n, coding) ||
                (codingAlt != NULL && CodingNameEqual(n, codingAlt)))
            {
                codeType = i + 1;
                return TRUE;
            }
        }
    }
    codeType = 0;
    return FALSE; // not found
}

BOOL CCodeTables::GetCodeTypeU8(const char* coding, int& codeType)
{
    CALL_STACK_MESSAGE2("CCodeTables::GetCodeTypeU8(%s, )", coding);
    codeType = 0;
    if (!Loaded)
    {
        TRACE_E("CCodeTables::GetCodeTypeU8: Table is not loaded");
        return FALSE;
    }
    // the contract's three steps: the UTF-8 name; what GetConversionTable accepts; the names as earlier
    // versions stored them on another system
    WCHAR codingW[SAL_CONVNAME_GIVEN];
    WCHAR key[SAL_CONVNAME_W];
    int keyLen = SalU8ToW(coding, -1, codingW, _countof(codingW)) != 0 ? SalConvNameKey(codingW, key, _countof(key)) : 0;
    WCHAR nameW[SAL_CONVNAME_W];
    int i = SalConvNameFindName(Table->Data.Count, [&](int index) -> const WCHAR*
                                { const char* n = Table->Data[index]->NameU8;
                                  return n != NULL && SalU8ToW(n, -1, nameW, _countof(nameW)) != 0 ? nameW : NULL; }, key, keyLen);
    if (i < 0)
    {
        WCHAR given[SAL_CONVNAME_W];
        // a name in which nothing counts ("", " - ") is no table
        if (keyLen > 0 || SalAcpToWDisplay(coding, -1, given, _countof(given)) != 0 && SalConvNameKey(given, key, _countof(key)) > 0)
        {
            if (GetCodeType(coding, codeType))
                return TRUE;
        }
        i = SalConvNameFindStored(Table->Data.Count, [&](int index) -> const char*
                                  { return Table->Data[index]->Name; }, key, keyLen);
    }
    codeType = i >= 0 ? i + 1 : 0;
    return i >= 0;
}

const char* CCodeTables::GetCodeNameU8(int codeType)
{
    return Loaded && codeType > 0 && Valid(codeType) ? Table->Data[codeType - 1]->NameU8 : NULL;
}

const char* CCodeTables::GetWinCodePageU8()
{
    return Loaded ? Table->WinCodePageU8 : "";
}

BOOL CCodeTables::TextToU8(const char* raw, char* u8, int u8Size)
{
    if (Loaded)
    {
        // the names of the built-in tables come from the language module, not from the code page
        if (strcmp(raw, Table->WinCodePage) == 0)
            return CopyTextOrRefuse(u8, u8Size, Table->WinCodePageU8);
        return Table->TextToU8(raw, u8, u8Size);
    }
    return CopyTextOrRefuse(u8, u8Size, raw[0] == 0 ? "" : NULL);
}

BOOL CCodeTables::Valid(int codeType)
{
    CALL_STACK_MESSAGE2("CCodeTables::Valid(%d)", codeType);
    if (!Loaded)
    {
        TRACE_E("CCodeTables::Valid: Table is not loaded");
        return FALSE;
    }
    return codeType >= 0 && codeType < Table->Data.Count + 1 &&
           (codeType == 0 || Table->Data[codeType - 1]->Name != NULL);
}

BOOL CCodeTables::GetCodeName(int codeType, char* buffer, int bufferLen)
{
    CALL_STACK_MESSAGE3("CCodeTables::GetCodeName(%d, , %d)", codeType, bufferLen);
    if (!Loaded)
    {
        TRACE_E("CCodeTables::GetCodeName: Table is not loaded");
        return FALSE;
    }
    if (bufferLen > 0)
        buffer[0] = 0;
    if (!Valid(codeType))
        return FALSE;
    // feature 075 (D1): one bounded copy straight from the name.  The old code
    // went through a 1024-byte scratch buffer with an unbounded strcpy -- a
    // conversion name in convert.cfg has no length limit -- and then clamped
    // with 'len > bufferLen', so a name of exactly bufferLen bytes wrote
    // buffer[bufferLen], one byte past the caller's storage, and still reported
    // success.  Valid() above guarantees Name != NULL for codeType > 0.
    //   The name's own bytes are copied, never re-encoded: they are handed to
    // plugins by EnumConversionTables, accepted back by GetConversionTable and
    // persisted by dbviewer and filecomp (feature 069, F-P4-01).
    const char* name = codeType == 0 ? LoadStrU8(IDS_VIEWERNONECODING) : Table->Data[codeType - 1]->Name;
    int nameLen = (int)strlen(name);
    if (bufferLen > 0)
        lstrcpyn(buffer, name, bufferLen);
    return nameLen < bufferLen;
}

void CCodeTables::GetWinCodePage(char* buf)
{
    CALL_STACK_MESSAGE1("CCodeTables::GetWinCodePage()");
    if (!Loaded)
    {
        TRACE_E("CCodeTables::GetWinCodePage: Table is not loaded");
        buf[0] = 0;
        return;
    }
    strcpy(buf, Table->WinCodePage);
}

void CCodeTables::RecognizeFileType(const char* pattern, int patternLen, BOOL forceText, BOOL* isText,
                                    char* codePage)
{
    CALL_STACK_MESSAGE3("CCodeTables::RecognizeFileType(, %d, %d, ,)", patternLen, forceText);
    if (!Loaded)
    {
        TRACE_E("CCodeTables::RecognizeFileType: Table is not loaded");
        if (codePage != NULL)
            codePage[0] = 0;
        if (isText != NULL)
            *isText = FALSE;
        return;
    }

    if (isText != NULL)
        *isText = FALSE;
    if (codePage != NULL)
        codePage[0] = 0;
    if (patternLen == 0)
    {
        if (isText != NULL)
            *isText = TRUE;
        return; // nothing to do
    }

    char* buf = (char*)malloc(patternLen);
    const char* testBuf;
    char lastCodePage[101];
    lastCodePage[0] = 0;
    int winCodePageLen = (int)strlen(Table->WinCodePage);
    DWORD bestPenalty = 0xFFFFFFFF;
    if (buf != NULL)
    {
        int i;
        for (i = -1; i < Table->Data.Count; i++)
        {
            const char* n = (i == -1 ? NULL : Table->Data[i]->Name);
            testBuf = NULL;
            if (i == -1) // without changing encoding (text in WinCodePage)
            {
                testBuf = pattern;
                strcpy(lastCodePage, Table->WinCodePage);
            }
            else
            {
                if (n != NULL && winCodePageLen > 0) // not a separator and WinCodePage is loaded
                {
                    // remove '&' characters, they would interfere with comparison
                    char buf3[200];
                    lstrcpyn(buf3, n, 200);
                    RemoveAmpersands(buf3);
                    n = buf3;

                    int nameLen = (int)strlen(n); // check if the "target" conversion is WinCodePage
                    if (nameLen > winCodePageLen && StrICmp(n + nameLen - winCodePageLen, Table->WinCodePage) == 0)
                    {
                        const char* s = n + nameLen - winCodePageLen;
                        while (s > n && (*(s - 1) <= ' ' || *(s - 1) == '-'))
                            s--;
                        int l = (int)min(100, s - n);
                        memcpy(lastCodePage, n, l);
                        lastCodePage[l] = 0;

                        testBuf = buf;
                        const char* src = pattern;
                        const char* end = pattern + patternLen;
                        char* dst = buf;
                        char* table = Table->Data[i]->Table;
                        while (src < end)
                            *dst++ = table[(unsigned char)*src++];
                    }
                }
            }

            if (testBuf != NULL)
            {
#define PENALTY_TWOSAME_ALPHA_NOR_NUM_PENALTY 50  // two identical alpha or numeric characters
#define PENALTY_NOT_ALPHA_NOR_NUM_PENALTY 20      // character is neither alpha nor numeric
#define PENALTY_NOT_ALPHA_NOR_NUM_PENALTY_ADD1 2  // addition: non-alpha/non-numeric character + preceded by alpha/num
#define PENALTY_NOT_ALPHA_NOR_NUM_PENALTY_ADD2 1  // addition: non-alpha/non-numeric character + followed by alpha/num
#define PENALTY_NOT_ALPHA_NOR_NUM_PENALTY_ADD3 50 // addition: at least three identical non-alpha/non-numeric characters + preceded by alpha/num
#define PENALTY_NOT_ALPHA_NOR_NUM_PENALTY_ADD4 50 // addition: at least three identical non-alpha/non-numeric characters + followed by alpha/num
#define PENALTY_UPPER_TO_LOWER 2                  // uppercase letter followed by lowercase
#define PENALTY_LOWER_TO_UPPER 10                 // lowercase letter followed by uppercase
#define PENALTY_CHANGE 1                          // type of adjacent characters differs (type = lower/upper/number)
#define PENALTY_MAYBE_UNKNOWN_CHAR 1              // after five '?' characters - likely unknown characters in the target encoding (standard is to replace unknown character with '?')

                const unsigned char* s = (const unsigned char*)testBuf;
                DWORD penalty = 0;
                const unsigned char* end = s + patternLen;
                int nonAscii = 0; // characters >= 128 (not part of ASCII)
                int binar = 0;
                int minBinar = patternLen / 200;
                int nulls = 0;
                int questions = 0;
                DWORD ignoreChar = -1;
                while (s < end)
                {
                    if (!forceText)
                    {
                        if (*s < ' ' && *s != 0 && *s != '\a' && *s != '\b' && *s != '\r' &&
                            *s != '\f' && *s != '\n' && *s != '\t' && *s != '\v' &&
                            *s != '\x1a' && *s != '\x04')
                        { // disallowed character
                            if (++binar > minBinar)
                                break; // more than 0.5% of disallowed characters
                        }
                        if (*s == 0)
                        {
                            if (++nulls > 10)
                                break; // more than ten NULLs in a row -> likely binary
                        }
                        else
                            nulls = 0;
                    }
                    if (*s >= 128)
                        nonAscii++;
                    if (IsNotAlphaNorNum[*s]) // character is neither alpha nor numeric
                    {
                        if (*s == '?')
                        {
                            if (++questions == 5) // divide by five to weaken this penalty compared to others
                            {
                                penalty += PENALTY_MAYBE_UNKNOWN_CHAR;
                                questions = 0;
                            }
                        }

                        if (*s != ' ' && *s != '\t' && *s != '\r' && *s != '\n')
                        { // spaces, tabs and line ends are ignored
                            BOOL skipChar = FALSE;
                            if (*s >= 128) // ignore one non-ASCII character (used to skip an extra apostrophe '\x92' in ASCII text)
                            {
                                if (ignoreChar != (DWORD)*s)
                                {
                                    if (ignoreChar == -1)
                                    {
                                        ignoreChar = (DWORD)*s;
                                        skipChar = TRUE;
                                    }
                                }
                                else
                                    skipChar = TRUE;
                            }
                            if (!skipChar)
                            {
                                if (s > (const unsigned char*)testBuf && !IsNotAlphaNorNum[*(s - 1)])
                                {
                                    penalty += PENALTY_NOT_ALPHA_NOR_NUM_PENALTY_ADD1;
                                    // at least three identical characters preceded by alpha or num (frame corner is a letter - e.g. CP437 text and tested page in CP852)
                                    if (s + 2 < end && *(s + 2) == *(s + 1) && *(s + 1) == *s)
                                    {
                                        penalty += PENALTY_NOT_ALPHA_NOR_NUM_PENALTY_ADD3;
                                    }
                                }
                                penalty += PENALTY_NOT_ALPHA_NOR_NUM_PENALTY;
                                if (s + 1 < end && !IsNotAlphaNorNum[*(s + 1)])
                                {
                                    penalty += PENALTY_NOT_ALPHA_NOR_NUM_PENALTY_ADD2;
                                    // at least three identical characters followed by alpha or num (frame corner is a letter - e.g. CP437 text and tested page in CP852)
                                    if (s - 2 >= (const unsigned char*)testBuf && *(s - 2) == *(s - 1) && *(s - 1) == *s)
                                    {
                                        penalty += PENALTY_NOT_ALPHA_NOR_NUM_PENALTY_ADD4;
                                    }
                                }
                            }
                        }
                    }
                    else // character is alpha or numeric
                    {
                        if (s + 1 < end && !IsNotAlphaNorNum[*(s + 1)]) // next character is also alpha or numeric
                        {
                            int c1; // current character: 1 - lower, 2 - upper, 3 - digit
                            if (!IsAlpha[*s])
                                c1 = 3;
                            else
                                c1 = UpperCase[*s] == *s ? 2 : 1;
                            int c2; // next character: 1 - lower, 2 - upper, 3 - digit
                            if (!IsAlpha[*(s + 1)])
                                c2 = 3;
                            else
                                c2 = UpperCase[*(s + 1)] == *(s + 1) ? 2 : 1;

                            if (c1 == 2 && c2 == 1)
                            {
                                if (s > (const unsigned char*)testBuf && IsAlpha[*(s - 1)])
                                    penalty += PENALTY_UPPER_TO_LOWER; // the word "Úrok" would otherwise be re-encoded as MACCE (uppercase 'U' changes to lowercase 'r' in MACCE)
                            }
                            else
                            {
                                if (c1 == 1 && c2 == 2)
                                    penalty += PENALTY_LOWER_TO_UPPER;
                                else
                                {
                                    if (c1 != c2)
                                        penalty += PENALTY_CHANGE;
                                    else
                                    {
                                        if (*s == *(s + 1))
                                            penalty += PENALTY_TWOSAME_ALPHA_NOR_NUM_PENALTY;
                                    }
                                }
                            }
                        }
                    }
                    s++;
                }

                if (s == end) // this is a text
                // && penalty / patternLen <= 5)  // and not a totally unreadable mess (Lukas' test:
                // characters 0x04 -> only EBCDIC passed, but ratio was
                // 10 -> unreadable) - WARNING: unusable because
                // configuraiton files and .inf files also look like complete mess based on 'penalty'
                {
                    if (isText != NULL)
                        *isText = TRUE;

                    if (penalty < bestPenalty)
                    {
                        bestPenalty = penalty;
                        if (codePage != NULL)
                            strcpy(codePage, lastCodePage);

                        if (i == -1 && nonAscii * 200 < patternLen)
                            break; // under 0.5% non-ASCII characters -> ASCII, stop searching
                    }
                }
            }
        }
        free(buf);
    }
    else
        TRACE_E(LOW_MEMORY);
}

int CCodeTables::GetConversionToWinCodePage(const char* codePage)
{
    CALL_STACK_MESSAGE2("CCodeTables::GetConversionToWinCodePage(%s)", codePage);

    if (!Loaded)
    {
        TRACE_E("CCodeTables::GetConversionToWinCodePage: Table is not loaded");
        return 0;
    }

    // remove '&' characters; they would interfere with comparison
    char buf2[200];
    lstrcpyn(buf2, codePage, 200);
    RemoveAmpersands(buf2);
    codePage = buf2;

    if (StrICmp(codePage, Table->WinCodePage) == 0)
        return 0; // return "none"
    int winCodePageLen = (int)strlen(Table->WinCodePage);
    if (winCodePageLen > 0) // only if WinCodePage is loaded
    {
        int i;
        for (i = 0; i < Table->Data.Count; i++)
        {
            const char* n = Table->Data[i]->Name;
            if (n != NULL) // not a separator
            {
                // remove '&' characters; they would interfere with comparison
                char buf3[200];
                lstrcpyn(buf3, n, 200);
                RemoveAmpersands(buf3);
                n = buf3;

                int nameLen = (int)strlen(n); // check whether the "target" conversion is WinCodePage
                if (nameLen > winCodePageLen && StrICmp(n + nameLen - winCodePageLen, Table->WinCodePage) == 0)
                {
                    const char* s = n + nameLen - winCodePageLen;
                    while (s > n && (*(s - 1) <= ' ' || *(s - 1) == '-'))
                        s--;
                    int l = (int)min(100, s - n);
                    if (StrNICmp(n, codePage, l) == 0)
                        return i + 1; // found
                }
            }
        }
    }
    return -1; // not found
}
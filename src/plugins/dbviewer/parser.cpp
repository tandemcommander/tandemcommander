// SPDX-FileCopyrightText: 2023 Open Salamander Authors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "precomp.h"

#include "csvlib/csvlib.h"
#include "dbflib/dbflib.h"
#include "../../common/saldbflayout.h" // feature 482: a field must fit the record
#include "parser.h"
#include "data.h"
#include "renderer.h"
#include "dialogs.h"
#include "dbviewer.h"
#include "dbviewer.rh"
#include "dbviewer.rh2"
#include "lang\lang.rh"
#include "splunicode.h"

#define UTF8_DETECT_BUF_SIZE 65536

#define LongSwap(x) ((UINT32)((((UINT32)((x) & 0x000000FFL)) << 24) | \
                              (((UINT32)((x) & 0x0000FF00L)) << 8) | \
                              (((UINT32)((x) & 0x00FF0000L)) >> 8) | \
                              (((UINT32)((x) & 0xFF000000L)) >> 24)))

bool IsUTF8Encoded(const char* s, int cnt)
{
    int nUTF8 = 0;

    while (cnt-- > 0)
    {
        if (*s & 0x80)
        {
            if ((*s & 0xe0) == 0xc0)
            {
                if (!s[1])
                {
                    if (cnt)
                    { // incomplete 2-byte sequence
                        nUTF8 = 0;
                    }
                    break;
                }
                else if ((s[1] & 0xc0) != 0x80)
                {
                    nUTF8 = 0;
                    break; // not in UCS2
                }
                else
                {
                    nUTF8++;
                    s += 2;
                    cnt--;
                }
            }
            else if ((*s & 0xf0) == 0xe0)
            {
                if (!s[1] || !s[2])
                {
                    if (cnt > 1)
                    { // incomplete 3-byte sequence
                        nUTF8 = 0;
                    }
                    break;
                }
                else if ((s[1] & 0xc0) != 0x80 || (s[2] & 0xc0) != 0x80)
                {
                    nUTF8 = 0;
                    break; // not in UCS2
                }
                else
                {
                    nUTF8++;
                    s += 3;
                    cnt -= 2;
                }
            }
            else
            {
                nUTF8 = 0;
                break; // not in UCS2
            }
        }
        else
        {
            s++;
        }
    }

    if (nUTF8 > 0)
    { // At least one UTF-8 sequence of 2 or more bytes found and no invalid sequences found
        return true;
    }
    return false;
}

void CParserInterfaceAbstract::ShowParserError(HWND hParent, CParserStatusEnum status)
{
    if (this != NULL)
    { // this is NULL when called from CDatabase::Open if opening the file failed
        if (bShowingError)
        {
            // Avoid recursive error display on WM_PAINT
            return;
        }
        bShowingError = true;
    }

    int strID = -1;
    const char* text;

    switch (status)
    {
    case psOK:
        return;
    case psOOM:
        strID = IDS_DBFE_OOM;
        break;
    case psUnknownFile:
        strID = IDS_DBFE_NOT_XBASE;
        break;
    case psFileNotFound:
        strID = IDS_DBFE_FILE_NOT_FOUND;
        break;
    case psReadError:
        strID = IDS_DBFE_READ_ERROR;
        break;
    case psWriteError:
        strID = IDS_DBFE_WRITE_ERROR;
        break;
    case psSeekError:
        strID = IDS_DBFE_SEEK_ERROR;
        break;
    case psNoMemoFile:
        strID = IDS_DBFE_NO_MEMO_FILE;
        break;
    case psCorruptedMemo:
        strID = IDS_DBFE_INVALID_BLOCK;
        break;
    }
    if (strID == -1)
    {
        text = "Unknown error"; // default

        if ((status & psMask) == psSystemError)
        {
            // try to get error description from the system

            status = (CParserStatusEnum)(status & ~psMask);
            text = SalGeneral->GetErrorText(status);
        }
    }
    else
    {
        text = LoadStrU8(strID);
    }
    SalGeneral->SalMessageBox(hParent, text, LoadStrU8(IDS_PLUGINNAME), MB_OK | MB_ICONEXCLAMATION);
    if (this != NULL)
        bShowingError = false;
}

//****************************************************************************
//
// CParserInterfaceDBF
//

CParserInterfaceDBF::CParserInterfaceDBF()
{
    Dbf = NULL;
    DbfHdr = NULL;
    DbfFields = NULL;
    Record = NULL;
    FileName = NULL;
}

CParserStatusEnum
CParserInterfaceDBF::OpenDataFile(const char* fileName)
{
    CParserStatusEnum status = psOK;

    if (Dbf != NULL)
        CloseFile();

    // open the file in read-only mode
    Dbf = new cDBF(fileName, TRUE);
    if (Dbf != NULL)
    {
        if (Dbf->GetStatus() == DBFE_OK)
        {
            // populate the column array
            DBF_HEADER* hdr = Dbf->GetHeader();
            DBF_FIELD* field = Dbf->GetFields();

            DbfHdr = hdr;
            DbfFields = field;

            // prepare a buffer for receiving data
            if (Record != NULL)
            {
                free(Record);
                Record = NULL;
            }
            Record = (char*)malloc(hdr->recordSize);
            if (Record == NULL)
            {
                CloseFile();
                status = psOOM;
            }
        }
        else
        {
            status = TranslateDBFStatus(Dbf->GetStatus());
            CloseFile(); // after Close Dbf will be NULL
        }
    }
    else
    {
        status = psOOM;
    }

    if (status == psOK)
    {
        free(FileName);
        FileName = _strdup(fileName); // full path, no MAX_PATH cap (long paths)
        if (FileName == NULL)
        {
            CloseFile();
            status = psOOM;
        }
    }

    return status;
}

void CParserInterfaceDBF::CloseFile()
{
    if (Dbf != NULL)
    {
        delete Dbf;
        Dbf = NULL;
    }
    if (Record != NULL)
    {
        free(Record);
        Record = NULL;
    }
    DbfHdr = NULL;
    DbfFields = NULL;
    free(FileName);
    FileName = NULL;
}

// feature 527: one line "<name>:<tab><value>" of the file properties; the value is UTF-8 and the edit
// control gets the line as UTF-16
static void AddInfoLine(HWND hEdit, int nameID, const char* value)
{
    char line[2000];
    _snprintf_s(line, _TRUNCATE, "%s:\t%s\r\n", LoadStrU8(nameID), value);
    SplU8TrimTornTail(line);
    WCHAR* lineW = SplDisplayTextToWAlloc(line);
    if (lineW != NULL)
        SendMessageW(hEdit, EM_REPLACESEL, FALSE, (LPARAM)lineW);
    free(lineW);
}

static void AddInfoNumber(HWND hEdit, int nameID, DWORD value)
{
    char num[20];
    sprintf_s(num, "%u", value);
    AddInfoLine(hEdit, nameID, num);
}

BOOL CParserInterfaceDBF::GetFileInfo(HWND hEdit)
{
    if (Dbf == NULL)
    {
        TRACE_E("Invalid call to CParserInterfaceDBF::GetFileInfo: Dbf == NULL");
        return FALSE;
    }

    char buff2[1000]; // feature 527: UTF-8

    SalSetWindowTextU8(hEdit, "");
    DWORD tab = 80;
    SendMessage(hEdit, EM_SETTABSTOPS, 1, (LPARAM)&tab);
    // FileName is UTF-8: push it to the edit control as UTF-16 (edit controls are Unicode windows)
    WCHAR* wFileName = SplU8ToWAlloc(FileName);
    if (wFileName != NULL)
        SendMessageW(hEdit, EM_REPLACESEL, FALSE, (LPARAM)wFileName);
    else
        SalSendTextU8(hEdit, EM_REPLACESEL, FALSE, FileName);
    free(wFileName);
    SalSendTextU8(hEdit, EM_REPLACESEL, FALSE, "\r\n\r\n");

    // obtain file information (size, date & time); FileName is UTF-8 -> W API
    WCHAR* wPath = SplU8ToWExtAlloc(FileName);
    HANDLE file = wPath != NULL ? CreateFileW(wPath, GENERIC_READ,
                                              FILE_SHARE_READ | FILE_SHARE_WRITE,
                                              NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL)
                                : INVALID_HANDLE_VALUE;
    free(wPath);
    if (file != INVALID_HANDLE_VALUE)
    {
        FILETIME fileTime;
        CQuadWord fileSize;
        GetFileTime(file, NULL, NULL, &fileTime);
        DWORD err;
        SalGeneral->SalGetFileSize(file, fileSize, err); // ignore errors
        CloseHandle(file);

        SYSTEMTIME st;
        FILETIME ft;
        FileTimeToLocalFileTime(&fileTime, &ft);
        FileTimeToSystemTime(&ft, &st);

        WCHAR dateW[100];
        WCHAR timeW[100];
        WCHAR dateTimeW[210];
        if (GetDateFormatW(LOCALE_USER_DEFAULT, DATE_LONGDATE, &st, NULL, dateW, _countof(dateW)) == 0)
            dateW[0] = 0;
        if (GetTimeFormatW(LOCALE_USER_DEFAULT, LOCALE_NOUSEROVERRIDE, &st, NULL, timeW, _countof(timeW)) == 0)
            timeW[0] = 0;
        swprintf_s(dateTimeW, L"%s, %s", dateW, timeW);
        SplWToU8(dateTimeW, buff2, _countof(buff2));
        AddInfoLine(hEdit, IDS_FINFO_MODIFIED, buff2);

        SalGeneral->PrintDiskSizeU8(buff2, _countof(buff2), fileSize, 1);
        AddInfoLine(hEdit, IDS_FINFO_SIZE, buff2);
    }

    int verStrID;
    switch (DbfHdr->version)
    {
    case DBF_DBASE2:
        verStrID = IDS_FILEVER_DBASE2;
        break;
    case DBF_DBASE3:
        verStrID = IDS_FILEVER_DBASE3;
        break;
    case DBF_DBASE4:
        verStrID = IDS_FILEVER_DBASE4;
        break;
    case DBF_DBASE5:
        verStrID = IDS_FILEVER_DBASE5;
        break;
    case DBF_FOXPRO:
        verStrID = IDS_FILEVER_FOXPRO;
        break;
    case DBF_VISUALDBASE7:
        verStrID = IDS_FILEVER_VISUALDBASE7;
        break;
    default:
        verStrID = IDS_FILEVER_UNKNOWN;
        break;
    }

    AddInfoLine(hEdit, IDS_FINFO_VERSION, LoadStrU8(verStrID));

    AddInfoNumber(hEdit, IDS_FINFO_RECCOUNT, DbfHdr->recordsCnt);

    AddInfoNumber(hEdit, IDS_FINFO_FIELDCOUNT, DbfHdr->fieldsCnt);

    AddInfoNumber(hEdit, IDS_FINFO_MEMOCOUNT, DbfHdr->memoFieldsCnt);

    SalGeneral->PrintDiskSizeU8(buff2, _countof(buff2), CQuadWord(DbfHdr->headerSize, 0), 2);
    AddInfoLine(hEdit, IDS_FINFO_HDRSIZE, buff2);

    SalGeneral->PrintDiskSizeU8(buff2, _countof(buff2), CQuadWord(DbfHdr->recordSize, 0), 2);
    AddInfoLine(hEdit, IDS_FINFO_RECSIZE, buff2);

    AddInfoNumber(hEdit, IDS_FINFO_CODEPAGE, DbfHdr->codePage);

    return TRUE;
}

DWORD
CParserInterfaceDBF::GetRecordCount()
{
    if (Dbf == NULL)
    {
        TRACE_E("Invalid call to CParserInterfaceDBF::GetRecordCount: Dbf == NULL");
        return 0;
    }
    return DbfHdr->recordsCnt;
}

DWORD
CParserInterfaceDBF::GetFieldCount()
{
    if (Dbf == NULL)
    {
        TRACE_E("Invalid call to CParserInterfaceDBF::GetFieldCount: Dbf == NULL");
        return 0;
    }
    return DbfHdr->fieldsCnt;
}

BOOL CParserInterfaceDBF::GetFieldInfo(DWORD index, CFieldInfo* info)
{
    if (Dbf == NULL || info == NULL || index >= DbfHdr->fieldsCnt)
    {
        TRACE_E("Invalid call to CParserInterfaceDBF::GetFieldInfo");
        return FALSE;
    }

    DBF_FIELD* field = DbfFields + index;

    if (info->Name == NULL)
        info->NameMax = (int)strlen((char*)field->name) + 1;
    else
        lstrcpyn(info->Name, (char*)field->name, info->NameMax);
    if (field->type == DBF_FTYPE_NUM ||
        field->type == DBF_FTYPE_DATE ||
        field->type == DBF_FTYPE_FLOAT ||
        field->type == DBF_FTYPE_INT ||
        field->type == DBF_FTYPE_INT_V7 ||
        field->type == DBF_FTYPE_TSTAMP ||
        field->type == DBF_FTYPE_DTIME)
        info->LeftAlign = FALSE;
    else
        info->LeftAlign = TRUE;

    info->TextMax = info->FieldLen = field->len;
    if (field->type == DBF_FTYPE_LOGIC)
    {
        info->TextMax = max(lstrlenW(SalGeneral->LoadStrW(HLanguage, IDS_TRUE)), lstrlenW(SalGeneral->LoadStrW(HLanguage, IDS_FALSE))); // letters, not bytes
    }
    else if (field->type == DBF_FTYPE_DATE)
    {
        info->TextMax += 2; // dd.mm.yyyy
    }
    else if ((field->type == DBF_FTYPE_TSTAMP) || (field->type == DBF_FTYPE_DTIME))
    {
        info->TextMax = 2 + 1 + 2 + 1 + 4 + 1 + 2 + 1 + 2 + 1 + 2; // dd.mm.yyyy hh:mm:ss
    }

    if (info->Type != NULL)
    {
        int textResID;
        switch (field->type)
        {
        case DBF_FTYPE_CHAR:
            textResID = IDS_FTYPE_CHAR;
            break;
        case DBF_FTYPE_NUM:
            textResID = IDS_FTYPE_NUM;
            break;
        case DBF_FTYPE_LOGIC:
            textResID = IDS_FTYPE_LOGICAL;
            break;
        case DBF_FTYPE_DATE:
            textResID = IDS_FTYPE_DATE;
            break;
        case DBF_FTYPE_MEMO:
            textResID = IDS_FTYPE_MEMO;
            break;
        case DBF_FTYPE_FLOAT:
            textResID = IDS_FTYPE_FLOAT;
            break;
        case DBF_FTYPE_BIN:
        {
            if (DbfHdr->version == DBF_FOXPRO)
                textResID = IDS_FTYPE_DOUBLE;
            else
                textResID = IDS_FTYPE_BIN;
            break;
        }
        case DBF_FTYPE_GEN:
            textResID = IDS_FTYPE_GEN;
            break;
        case DBF_FTYPE_PIC:
            textResID = IDS_FTYPE_PIC;
            break;
        case DBF_FTYPE_CUR:
            textResID = IDS_FTYPE_CUR;
            break;
        case DBF_FTYPE_DTIME:
            textResID = IDS_FTYPE_DTIME;
            break;
        case DBF_FTYPE_INT_V7:
        case DBF_FTYPE_INT:
            textResID = IDS_FTYPE_INT;
            break;
        case DBF_FTYPE_DOUBLE:
            textResID = IDS_FTYPE_DOUBLE;
            break;
        case DBF_FTYPE_TSTAMP:
            textResID = IDS_FTYPE_TSTAMP;
            break;
        case DBF_FTYPE_AUTOINC:
            textResID = IDS_FTYPE_AUTOINC;
            break;
        default:
            textResID = IDS_FTYPE_UNKOWN;
            break;
        }
        SplU8CopyTrunc(info->Type, 100, LoadStrU8(textResID));
    }

    if (field->type == DBF_FTYPE_NUM)
        info->Decimals = field->decimals;
    else
        info->Decimals = -1; // show nothing

    return TRUE;
}

CParserStatusEnum
CParserInterfaceDBF::FetchRecord(DWORD index)
{
    if (Dbf == NULL || index >= DbfHdr->recordsCnt)
    {
        TRACE_E("Invalid call to CParserInterfaceDBF::FetchRecord");
        return psCount;
    }

    return TranslateDBFStatus(Dbf->GetRecord(index, Record));
}

char* Int64ToCurrency(char* buffer, __int64 number)
{
    /*
  int DecimalSeparatorLen;
  char DecimalSeparator[5];

  if ((DecimalSeparatorLen = GetLocaleInfo(LOCALE_USER_DEFAULT, LOCALE_SDECIMAL, DecimalSeparator, 5)) == 0 ||
      DecimalSeparatorLen > 5)
  {
    strcpy(DecimalSeparator, ".");
    DecimalSeparatorLen = 1;
  }
  else
  {
    DecimalSeparatorLen--;
    DecimalSeparator[DecimalSeparatorLen] = 0;  // ensure a null terminator at the end
  }
  */
    // other DBF values use '.' as the decimal separator, so we do not use the system one
    int DecimalSeparatorLen = 1;
    char DecimalSeparator[1] = {'.'};

    _i64toa(number, buffer, 10);
    int l = lstrlen(buffer);
    if (l > 4)
    {
        char* s = buffer + l - 4;
        memmove(s + DecimalSeparatorLen, s, 5);
        memcpy(s, DecimalSeparator, DecimalSeparatorLen);
    }
    return buffer;
}

void TimeStampToDate(int jdays, int* pDay, int* pMon, int* pYear, BOOL bJulianDays)
{
    BOOL bLeap;
    int mdays[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};

    *pYear = 1600;
    *pDay = *pMon = 1;
    if (!bJulianDays)
    {
        // According to BCB 5.00 693594 is the number of days between 1/1/1 and 31/12/1899
        jdays -= 693594 - 2 * 100 * 365 - 24 - 25 - 99 * 365 - 24 - 364;
    }
    else
    {
        // Old code assumed this was the number of Julian days (since 1.1.4713 BC).
        // 1.1.1993 is claimed to be Julian Day 2448989.
        // Get the number of days since 1.1.1600 (jday == 1 means 1.1.1600).
        if (jdays < 2448989 - 93 * 365 - 23 - 3 * 100 * 365 - 2 * 24 - 25)
        {
            // Before 1.1.1600. The Julian calendar, introduced around 1584, is not supported.
            return;
        }
        // get the number of days since 1.1.1600 (jday == 1 means 1.1.1600
        jdays -= 2448989 - 1 - 93 * 365 - 23 - 3 * 100 * 365 - 2 * 24 - 25;
    }
    while (jdays > 365 + (bLeap = (!(*pYear % 4) && ((*pYear % 100) || !(*pYear % 400))) ? 1 : 0))
    {
        (*pYear)++;
        jdays -= 365 + bLeap;
    }
    if (bLeap)
    {
        // leap year -> 29 days in February
        mdays[1]++;
    }

    while (jdays > mdays[*pMon - 1])
    {
        jdays -= mdays[(*pMon)++ - 1];
    }
    *pDay = jdays;
} /* TimeStampToDate */

// the text of a logical field's value; 0 = the field has no value
static int LogicFieldTextID(char value)
{
    if (value == 'T' || value == 't' || value == 'Y' || value == 'y')
        return IDS_TRUE;
    if (value == 'F' || value == 'f' || value == 'N' || value == 'n' || value == '0')
        return IDS_FALSE;
    return 0;
}

const char*
CParserInterfaceDBF::GetCellUIText(DWORD index)
{
    if (Dbf == NULL || index >= DbfHdr->fieldsCnt || DbfFields[index].type != DBF_FTYPE_LOGIC)
        return NULL;
    DBF_FIELD* field = DbfFields + index;
    if (Record == NULL || !SalDbfFieldFits(field->posInRecord, field->len, field->type,
                                           DbfHdr->version == DBF_FOXPRO, DbfHdr->recordSize))
        return NULL;
    int textID = LogicFieldTextID(Record[field->posInRecord]);
    return textID != 0 ? LoadStrU8(textID) : NULL;
}

const char*
CParserInterfaceDBF::GetCellText(DWORD index, size_t* textLen)
{
    if (Dbf == NULL || textLen == NULL || index >= DbfHdr->fieldsCnt)
    {
        TRACE_E("Invalid call to CParserInterfaceDBF::GetCellText");
        if (textLen != NULL)
            *textLen = 0;
        return "";
    }

    static char Buffer[100];
    DBF_FIELD* field = DbfFields + index;
    // The bytes read below at Record + posInRecord per type are SalDbfFieldReadBytes (saldbflayout.h) -
    // change both together. cDBF refuses a file whose fields do not fit the record; the check here keeps
    // a field that does not fit from being read at all (feature 482).
    if (Record == NULL || !SalDbfFieldFits(field->posInRecord, field->len, field->type,
                                           DbfHdr->version == DBF_FOXPRO, DbfHdr->recordSize))
    {
        TRACE_E("CParserInterfaceDBF::GetCellText: field " << index << " does not fit the record");
        *textLen = 0;
        return "";
    }
    const char* text = Record + field->posInRecord;
    switch (field->type)
    {
    case DBF_FTYPE_DATE:
    {
        size_t buffLen = 0;
        SYSTEMTIME st;
        ZeroMemory(&st, sizeof(st));
        lstrcpyn(Buffer, text, 5);
        st.wYear = atoi(Buffer);
        lstrcpyn(Buffer, text + 4, 3);
        st.wMonth = atoi(Buffer);
        lstrcpyn(Buffer, text + 6, 3);
        st.wDay = atoi(Buffer);
        if (st.wYear != 0 && st.wMonth != 0 && st.wDay != 0)
        {
#pragma warning(suppress : 4995) // code-page call: a cell of the database, shown and copied as text of the code page
            buffLen = GetDateFormatA(LOCALE_USER_DEFAULT, DATE_SHORTDATE, &st, NULL, Buffer, 99);
            if (buffLen == 0)
            {
                sprintf(Buffer, "%u.%u.%u", st.wDay, st.wMonth, st.wYear);
                buffLen = strlen(Buffer);
            }
            else
                buffLen--;
        }
        *textLen = buffLen;
        return Buffer;
    }

    case DBF_FTYPE_LOGIC:
    {
        // the code-page form, for searching and the clipboard's 8-bit data; the shown one is GetCellUIText
        int textID = LogicFieldTextID(*text);
        Buffer[0] = 0; // Not initialised (default)
        if (textID != 0)
            SalWToCpBuf(CP_ACP, SalGeneral->LoadStrW(HLanguage, textID), -1, Buffer, _countof(Buffer), NULL);
        *textLen = strlen(Buffer);
        return Buffer;
    }

    case DBF_FTYPE_INT:
    {
        // Patera 2003.06.05: Why was this a short int?
        // FoxPro is supposed to use this type as a 32-bit int
        sprintf(Buffer, "%d", *((int*)text));
        *textLen = strlen(Buffer);
        return Buffer;
    }

    case DBF_FTYPE_AUTOINC:
    case DBF_FTYPE_INT_V7:
    { // Used by Visual dBase 7:
        //  The documentation says the leftmost bit is used for the sign; 0 means negative.
        //  Observation: seems to be big-endian.
        //  This is probably for faster string-based comparison (for indexing).
        UINT32 val = LongSwap(*(int*)text);

        sprintf(Buffer, "%u", val ? (val ^ 0x80000000) : 0);
        *textLen = strlen(Buffer);
        return Buffer;
    }

    case DBF_FTYPE_CUR:
    {
        Int64ToCurrency(Buffer, *((__int64*)text));
        *textLen = strlen(Buffer);
        return Buffer;
    }

    case DBF_FTYPE_BIN:
    {
        if (DbfHdr->version == DBF_FOXPRO)
        {
            sprintf(Buffer, "%f", *((double*)text));
            *textLen = strlen(Buffer);
            return Buffer;
        }
        sprintf(Buffer, "memo");
        *textLen = strlen(Buffer);
        return Buffer;
    }

    case DBF_FTYPE_DOUBLE:
    {
        UINT32 tmp[2];
        // convert from big-endian to little-endian and again, as for long & autoinc, flip the sign
        tmp[1] = LongSwap(*(UINT32*)text);
        tmp[0] = LongSwap(((UINT32*)text)[1]);
        if (tmp[0] | tmp[1])
            tmp[1] ^= 0x80000000;
        sprintf(Buffer, "%8.8f", *((double*)tmp));
        *textLen = strlen(Buffer);
        return Buffer;
    }

    case DBF_FTYPE_DTIME:
    { // Visual FoxPro DateTime field: 8-byte value:
        // Lower 4 bytes: Julian day (since 1/1/4713 BC)
        // Upper 4 bytes: time in milliseconds
        int day, mon, year, jd;
        int hour, min, sec;
        __int64 tmp64;

        tmp64 = *(__int64*)text;
        jd = (int)(tmp64 & 0xffffffff);

        TimeStampToDate(jd, &day, &mon, &year, TRUE);

        jd = (int)(tmp64 >> 32);
        hour = jd / (60 * 60 * 1000);
        min = (jd / (60 * 1000)) % 60;
        sec = (jd / 1000) % 60;
        sprintf(Buffer, "%d.%d.%d %2d:%#02d:%#02d", day, mon, year, hour, min, sec);
        *textLen = strlen(Buffer);
        return Buffer;
    }

    case DBF_FTYPE_GEN:
    case DBF_FTYPE_MEMO:
    {
        strcpy(Buffer, "memo");
        *textLen = strlen(Buffer);
        return Buffer;
    }
    case DBF_FTYPE_CHAR:
    {
        const void* zero = memchr(text, 0, field->len);
        // ignore trailing zero bytes
        *textLen = zero ? ((char*)zero - text) : field->len;
        return text;
    }
    case DBF_FTYPE_TSTAMP:
    {
        int day, mon, year, jd;
        int hour, min, sec;
        __int64 tmp64;
        UINT32 tmp[2];

        // According to the dBase documentation, this type consists of two 32-bit values: the number of days since 1/1/4713 BC and milliseconds.
        // VCL treats it as a double whose integer part is the number of milliseconds since 1/1/1.

        // convert from big-endian to little-endian and again, as for long & autoinc, flip the sign
        tmp[1] = LongSwap(*(UINT32*)text);
        tmp[0] = LongSwap(((UINT32*)text)[1]);
        tmp64 = (__int64)(*(double*)tmp);
        jd = (int)(tmp64 / (24 * 60 * 60 * 1000));

        TimeStampToDate(jd, &day, &mon, &year, FALSE);

        jd = (int)(tmp64 % (__int64)(24 * 60 * 60 * 1000));
        hour = jd / (60 * 60 * 1000);
        min = (jd / (60 * 1000)) % 60;
        sec = (jd / 1000) % 60;
        sprintf(Buffer, "%d.%d.%d %2d:%#02d:%#02d", day, mon, year, hour, min, sec);
        *textLen = strlen(Buffer);
        return Buffer;
    }
    }
    *textLen = field->len;
    return text;
}

const wchar_t*
CParserInterfaceDBF::GetCellTextW(DWORD index, size_t* textLen)
{
    TRACE_E("Invalid call to CParserInterfaceDBF::GetCellTextW");
    if (textLen != NULL)
        *textLen = 0;
    return L"";
}

CParserStatusEnum
CParserInterfaceDBF::TranslateDBFStatus(eDBFStatus status)
{
    CParserStatusEnum out = psCount;
    switch (status)
    {
    case DBFE_OK:
        out = psOK;
        break;
    case DBFE_OOM:
        out = psOOM;
        break;
    case DBFE_NOT_XBASE:
        out = psUnknownFile;
        break;
    case DBFE_FILE_NOT_FOUND:
        out = psFileNotFound;
        break;
    case DBFE_READ_ERROR:
        out = psReadError;
        break;
    case DBFE_WRITE_ERROR:
        out = psWriteError;
        break;
    case DBFE_SEEK_ERROR:
        out = psSeekError;
        break;
    case DBFE_NO_MEMO_FILE:
        out = psNoMemoFile;
        break;
    case DBFE_INVALID_BLOCK:
        out = psCorruptedMemo;
        break;
    }
    return out;
}

BOOL CParserInterfaceDBF::IsRecordDeleted()
{
    if (Dbf == NULL)
    {
        TRACE_E("Invalid call to CParserInterfaceDBF::IsRecordDeleted()");
        return FALSE;
    }
    return Record[0] == '*';
}

//****************************************************************************
//
// CParserInterfaceCSV
//

CParserInterfaceCSV::CParserInterfaceCSV(CCSVConfig* config)
{
    Csv = NULL;
    FileName = NULL;
    Config = config;
    IsUTF8 = IsUnicode = FALSE;
}

CParserStatusEnum
CParserInterfaceCSV::OpenDataFile(const char* fileName)
{
    CParserStatusEnum status = psOK;

    if (Csv != NULL)
        CloseFile();

    // open the file
    char separator = ','; // default value if auto-detection fails
    BOOL autoSeparator = FALSE;
    switch (Config->ValueSeparator)
    {
    case 1:
        separator = '\t';
        break;
    case 2:
        separator = ';';
        break;
    case 3:
        separator = ',';
        break;
    case 4:
        separator = ' ';
        break;
    case 5:
        separator = Config->ValueSeparatorChar;
        break;
    default:
        autoSeparator = TRUE;
        break;
    }

    CCSVParserTextQualifier qualifier = CSVTQ_QUOTE; // default value if auto-detection fails
    BOOL autoQualifier = FALSE;
    switch (Config->TextQualifier)
    {
    case 1:
        qualifier = CSVTQ_QUOTE;
        break;
    case 2:
        qualifier = CSVTQ_SINGLEQUOTE;
        break;
    case 3:
        qualifier = CSVTQ_NONE;
        break;
    default:
        autoQualifier = TRUE;
        break;
    }

    BOOL firstRowAsName = FALSE;
    BOOL autoFirstRowAsName = FALSE;
    switch (Config->FirstRowAsName)
    {
    case 1:
        firstRowAsName = TRUE;
        break;
    case 2:
        firstRowAsName = FALSE;
        break;
    default:
        autoFirstRowAsName = TRUE;
        break;
    }

    // fileName is UTF-8 since plugin interface 104 -> open via the W CRT API
    WCHAR* wFileName = SplU8ToWExtAlloc(fileName);
    FILE* f = wFileName != NULL ? _wfopen(wFileName, L"r") : fopen(fileName, "r");
    free(wFileName);
    if (f)
    {
        WORD w;
        fread(&w, 1, 2, f);
        IsUnicode = (w == 0xFEFF) || (w == 0xFFFE); // UTF-16 LE and BE BOMs
        // CP_UTF8
        if (w == 0xBBEF)
        {
            BYTE b;
            fread(&b, 1, 1, f);
            IsUnicode = IsUTF8 = b == 0xBF;
        }
        if (!IsUnicode)
        {
            char* buf = (char*)malloc(UTF8_DETECT_BUF_SIZE);
            if (buf)
            {
                fseek(f, 0, SEEK_SET);
                size_t len = fread(buf, 1, UTF8_DETECT_BUF_SIZE, f);
                if (len > 0)
                    IsUnicode = IsUTF8 = IsUTF8Encoded(buf, (int)len);
                free(buf);
            }
        }
        fclose(f);
    }

    if (!IsUnicode)
        Csv = new CCSVParser<char>(fileName,
                                   autoSeparator, separator,
                                   autoQualifier, qualifier,
                                   autoFirstRowAsName, firstRowAsName);
    else
    {
        WCHAR separatorW = separator;
        MultiByteToWideChar(CP_ACP, 0, &separator, 1, &separatorW, 1);
        if (IsUTF8)
            Csv = new CCSVParserUTF8(fileName,
                                     autoSeparator, separator,
                                     autoQualifier, qualifier,
                                     autoFirstRowAsName, firstRowAsName);
        else
            Csv = new CCSVParser<wchar_t>(fileName,
                                          autoSeparator, separatorW,
                                          autoQualifier, qualifier,
                                          autoFirstRowAsName, firstRowAsName);
    }
    if (Csv != NULL)
    {
        if (Csv->GetStatus() != CSVE_OK)
        {
            status = TranslateCSVStatus(Csv->GetStatus());
            CloseFile(); // po Close bude Csv=NULL
        }
    }
    else
    {
        status = psOOM;
    }

    if (status == psOK)
    {
        free(FileName);
        FileName = _strdup(fileName); // full path, no MAX_PATH cap (long paths)
        if (FileName == NULL)
        {
            CloseFile();
            status = psOOM;
        }
    }

    return status;
}

void CParserInterfaceCSV::CloseFile()
{
    if (Csv != NULL)
    {
        delete Csv;
        Csv = NULL;
    }
    free(FileName);
    FileName = NULL;
}

BOOL CParserInterfaceCSV::GetFileInfo(HWND hEdit)
{
    if (Csv == NULL)
    {
        TRACE_E("Invalid call to CParserInterfaceCSV::GetFileInfo: Csv == NULL");
        return FALSE;
    }

    char buff2[1000]; // feature 527: UTF-8

    SalSetWindowTextU8(hEdit, "");
    DWORD tab = 80;
    SendMessage(hEdit, EM_SETTABSTOPS, 1, (LPARAM)&tab);
    // FileName is UTF-8: push it to the edit control as UTF-16 (edit controls are Unicode windows)
    WCHAR* wFileName = SplU8ToWAlloc(FileName);
    if (wFileName != NULL)
        SendMessageW(hEdit, EM_REPLACESEL, FALSE, (LPARAM)wFileName);
    else
        SalSendTextU8(hEdit, EM_REPLACESEL, FALSE, FileName);
    free(wFileName);
    SalSendTextU8(hEdit, EM_REPLACESEL, FALSE, "\r\n\r\n");

    // obtain file information (size, date & time); FileName is UTF-8 -> W API
    WCHAR* wPath = SplU8ToWExtAlloc(FileName);
    HANDLE file = wPath != NULL ? CreateFileW(wPath, GENERIC_READ,
                                              FILE_SHARE_READ | FILE_SHARE_WRITE,
                                              NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL)
                                : INVALID_HANDLE_VALUE;
    free(wPath);
    if (file != INVALID_HANDLE_VALUE)
    {
        FILETIME fileTime;
        CQuadWord fileSize;
        GetFileTime(file, NULL, NULL, &fileTime);
        DWORD err;
        SalGeneral->SalGetFileSize(file, fileSize, err); // ignore errors
        CloseHandle(file);

        SYSTEMTIME st;
        FILETIME ft;
        FileTimeToLocalFileTime(&fileTime, &ft);
        FileTimeToSystemTime(&ft, &st);

        WCHAR dateW[100];
        WCHAR timeW[100];
        WCHAR dateTimeW[210];
        if (GetDateFormatW(LOCALE_USER_DEFAULT, DATE_LONGDATE, &st, NULL, dateW, _countof(dateW)) == 0)
            dateW[0] = 0;
        if (GetTimeFormatW(LOCALE_USER_DEFAULT, LOCALE_NOUSEROVERRIDE, &st, NULL, timeW, _countof(timeW)) == 0)
            timeW[0] = 0;
        swprintf_s(dateTimeW, L"%s, %s", dateW, timeW);
        SplWToU8(dateTimeW, buff2, _countof(buff2));
        AddInfoLine(hEdit, IDS_FINFO_MODIFIED, buff2);

        SalGeneral->PrintDiskSizeU8(buff2, _countof(buff2), fileSize, 1);
        AddInfoLine(hEdit, IDS_FINFO_SIZE, buff2);
    }

    AddInfoNumber(hEdit, IDS_FINFO_RECCOUNT, GetRecordCount());

    AddInfoNumber(hEdit, IDS_FINFO_FIELDCOUNT, GetFieldCount());

    return TRUE;
}

DWORD
CParserInterfaceCSV::GetRecordCount()
{
    if (Csv == NULL)
    {
        TRACE_E("Invalid call to CParserInterfaceCSV::GetRecordCount: Csv == NULL");
        return 0;
    }
    return Csv->GetRecordsCnt();
}

DWORD
CParserInterfaceCSV::GetFieldCount()
{
    if (Csv == NULL)
    {
        TRACE_E("Invalid call to CParserInterfaceCSV::GetFieldCount: Csv == NULL");
        return 0;
    }

    return Csv->GetColumnsCnt();
}

BOOL CParserInterfaceCSV::GetFieldInfo(DWORD index, CFieldInfo* info)
{
    if (Csv == NULL || index >= Csv->GetColumnsCnt())
    {
        TRACE_E("Invalid call to CParserInterfaceCSV::GetFieldInfo");
        return FALSE;
    }

    char buff[30];
    union
    {
        LPCSTR s;
        LPCWSTR sw;
    } colName;

    colName.s = Csv->GetColumnName(index);

    if (colName.s == NULL)
    {
        if (!IsUnicode)
            sprintf(buff, "%u", index);
        else
            swprintf((LPWSTR)buff, sizeof(buff) / sizeof(WCHAR), L"%d", index);
        colName.s = buff;
    }

    if (!IsUnicode)
    {
        if (info->Name == NULL)
            info->NameMax = (int)strlen(colName.s) + 1;
        else
            lstrcpynA(info->Name, colName.s, info->NameMax);
    }
    else
    {
        if (info->Name == NULL)
            info->NameMax = sizeof(WCHAR) * ((int)wcslen(colName.sw) + 1);
        else
        {
            wcsncpy((LPWSTR)info->Name, colName.sw, info->NameMax / sizeof(WCHAR));
            ((LPWSTR)info->Name)[info->NameMax / sizeof(WCHAR) - 1] = 0;
        }
    }
    info->LeftAlign = TRUE;
    info->TextMax = Csv->GetColumnMaxLen(index);

    if (info->Type != NULL)
        SplU8CopyTrunc(info->Type, 100, LoadStrU8(IDS_FTYPE_CHAR));

    info->FieldLen = info->Decimals = -1;

    return TRUE;
}

CParserStatusEnum
CParserInterfaceCSV::FetchRecord(DWORD index)
{
    if (Csv == NULL || index >= Csv->GetRecordsCnt())
    {
        TRACE_E("Invalid call to CParserInterfaceCSV::FetchRecord");
        return psCount;
    }
    return TranslateCSVStatus(Csv->FetchRecord(index));
}

const char*
CParserInterfaceCSV::GetCellText(DWORD index, size_t* textLen)
{
    if (IsUnicode || Csv == NULL || index >= Csv->GetColumnsCnt())
    {
        TRACE_E("Invalid call to CParserInterfaceCSV::GetCellText");
        *textLen = 0;
        return "";
    }
    return (char*)Csv->GetCellText(index, textLen);
}

const wchar_t*
CParserInterfaceCSV::GetCellTextW(DWORD index, size_t* textLen)
{
    if (!IsUnicode || Csv == NULL || index >= Csv->GetColumnsCnt())
    {
        TRACE_E("Invalid call to CParserInterfaceCSV::GetCellTextW");
        *textLen = 0;
        return L"";
    }
    return (wchar_t*)Csv->GetCellText(index, textLen);
}

CParserStatusEnum
CParserInterfaceCSV::TranslateCSVStatus(CCSVParserStatus status)
{
    CParserStatusEnum out = psCount;

    switch (status)
    {
    case CSVE_OK:
        out = psOK;
        break;
    case CSVE_OOM:
        out = psOOM;
        break;
    case CSVE_NOT_CSV:
        out = psUnknownFile;
        break;
    case CSVE_FILE_NOT_FOUND:
        out = psFileNotFound;
        break;
    case CSVE_READ_ERROR:
        out = psReadError;
        break;
    case CSVE_SEEK_ERROR:
        out = psSeekError;
        break;
    default:
        if ((status & CSVE_MASK) == CSVE_SYSTEM_ERROR)
        {
            // OS error obtained via GetLastError
            out = (CParserStatusEnum)((status & ~CSVE_MASK) | psSystemError);
        }
    }
    return out;
}

BOOL CParserInterfaceCSV::IsRecordDeleted()
{
    // the CSV format does not support this state
    return FALSE;
}

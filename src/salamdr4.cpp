// SPDX-FileCopyrightText: 2023 Open Salamander Authors
// SPDX-License-Identifier: GPL-2.0-or-later
// CommentsTranslationProject: TRANSLATED

#include "precomp.h"

#include "cfgdlg.h"
#include "plugins.h"
#include "fileswnd.h"
#include "mainwnd.h"
#include "salinflt.h"
#include "salmsgwrap.h" // feature 121: SalMenuLabelToTitle
#include "salplural.h"  // feature 549: SalPluralValue

//****************************************************************************
//
// CTruncatedString
//
// documented in Hck
//

CTruncatedString::CTruncatedString()
{
    Text = NULL;
    SubStrIndex = -1;
    SubStrLen = 0;
    TruncatedText = NULL;
}

CTruncatedString::~CTruncatedString()
{
    if (Text != NULL)
        free(Text);
    if (TruncatedText != NULL)
        free(TruncatedText);
};

BOOL CTruncatedString::CopyFrom(const CTruncatedString* src)
{
    if (Text != NULL)
    {
        free(Text);
        Text = NULL;
    }
    if (src->Text != NULL)
    {
        Text = DupStr(src->Text);
        if (Text == NULL)
        {
            TRACE_E(LOW_MEMORY);
            return FALSE;
        }
    }
    SubStrIndex = src->SubStrIndex;
    SubStrLen = src->SubStrLen;
    if (TruncatedText != NULL)
    {
        free(TruncatedText);
        TruncatedText = NULL;
    }
    if (src->TruncatedText != NULL)
    {
        TruncatedText = DupStr(src->TruncatedText);
        if (TruncatedText == NULL)
        {
            TRACE_E(LOW_MEMORY);
            return FALSE;
        }
    }
    return TRUE;
}

BOOL CTruncatedString::Set(const char* str, const char* subStr)
{
    int len = (int)strlen(str);
    int subStrIndex = -1;
    int subStrLen = 0;
    if (subStr != NULL)
    {
        const char* p = str;
        int doubles = 0;
        while (*p != 0)
        {
            if (*p == '%')
            {
                if (*(p + 1) == '%')
                {
                    p++;
                    doubles++; // "%%" will be shortened by sprintf to "%"
                }
                else
                {
                    if (*(p + 1) == 's')
                    {
                        subStrIndex = (int)(p - str - doubles);
                        break;
                    }
                    else
                    {
                        TRACE_E("CTruncatedString::Set: unknown format specifier in str:" << str);
                        break;
                    }
                }
            }
            p++;
        }
        if (subStrIndex == -1)
        {
            TRACE_E("CTruncatedString::Set: %s was not found in str:" << str);
        }
        else
        {
            len -= 2; // subtract the %s that will be removed
            subStrLen = (int)strlen(subStr);
            len += subStrLen;
        }
    }
    char* text = (char*)malloc(len + 1);
    if (text == NULL)
        return FALSE;
    if (Text != NULL)
        free(Text);
    Text = text;
    if (subStrIndex != -1)
    {
        sprintf(Text, str, subStr);
        SubStrIndex = subStrIndex;
        SubStrLen = subStrLen;
    }
    else
    {
        strcpy(Text, str);
        SubStrIndex = -1;
        SubStrLen = 0;
    }

    return TRUE;
}

const char*
CTruncatedString::Get()
{
    if (SubStrIndex == -1 || TruncatedText == NULL)
    {
        if (Text == NULL)
        {
            TRACE_E("Text == NULL");
            return "";
        }
        else
            return Text;
    }
    else
    {
        return TruncatedText;
    }
}

// feature 464: Text (not UTF-8) -> UTF-8, the three parts separately so a UTF-8 name inside a
// code-page format stays itself; SubStrIndex / SubStrLen follow; FALSE = low memory
static char* TruncAuxPartToU8(const char* s, int len)
{
    if (len <= 0)
    {
        char* e = (char*)malloc(1);
        if (e != NULL)
            e[0] = 0;
        return e;
    }
    int lenW = 0;
    WCHAR* w = SalTextToWDisplayAlloc(s, len, &lenW);
    if (w == NULL)
        return NULL;
    char* u8 = lenW > 0 ? SalWToU8Alloc(w, lenW) : NULL;
    free(w);
    if (u8 == NULL && lenW == 0)
        return TruncAuxPartToU8(s, 0);
    return u8;
}

BOOL CTruncatedString::TruncAuxToU8()
{
    int textLen = (int)strlen(Text);
    int head = SubStrIndex < 0 ? textLen : min(SubStrIndex, textLen);
    int sub = SubStrIndex < 0 ? 0 : min(SubStrLen, textLen - head);
    char* p1 = TruncAuxPartToU8(Text, head);
    char* p2 = TruncAuxPartToU8(Text + head, sub);
    char* p3 = TruncAuxPartToU8(Text + head + sub, textLen - head - sub);
    char* u8 = NULL;
    if (p1 != NULL && p2 != NULL && p3 != NULL)
    {
        size_t l1 = strlen(p1), l2 = strlen(p2), l3 = strlen(p3);
        u8 = (char*)malloc(l1 + l2 + l3 + 1);
        if (u8 != NULL)
        {
            memcpy(u8, p1, l1);
            memcpy(u8 + l1, p2, l2);
            memcpy(u8 + l1 + l2, p3, l3 + 1);
            free(Text);
            Text = u8;
            if (SubStrIndex >= 0)
            {
                SubStrIndex = (int)l1;
                SubStrLen = (int)l2;
            }
        }
    }
    free(p1);
    free(p2);
    free(p3);
    return u8 != NULL;
}

BOOL CTruncatedString::TruncateText(HWND hWindow, BOOL forMessageBox)
{
    // if there is nothing to truncate, exit
    if (SubStrIndex == -1)
        return TRUE;

    CSalHeapArray<int, 8000> alpDx; // for measuring widths (feature 525: 32 KB, not on the stack)
    if (alpDx == NULL)
    {
        TRACE_E(LOW_MEMORY);
        return FALSE;
    }

    BOOL ret = TRUE;

    HDC hDC = HANDLES(GetDC(hWindow));
    HFONT hFont = (HFONT)SendMessage(hWindow, WM_GETFONT, 0, 0);
    HFONT hOldFont = (HFONT)SelectObject(hDC, hFont);

    int fitChars;
    int textLen = (int)strlen(Text);

    // feature 464: a text that is not UTF-8 (a LoadStr format in the code page, the inserted name
    // UTF-8 or the code page's) becomes UTF-8 part by part (format head, name, format tail) and is
    // cut by the wide branch below - the old byte-based branch measured it with GDI's code-page
    // functions (wrong under the UTF-8 setting) and could cut inside a DBCS character; every reader
    // of the result takes UTF-8 first (dialogs3.cpp, plugins3.cpp, msgbox.cpp)
    if (textLen > 0 && SalU8ToW(Text, -1, NULL, 0) == 0 && !TruncAuxToU8())
    {
        TRACE_E(LOW_MEMORY);
        SelectObject(hDC, hOldFont);
        HANDLES(ReleaseDC(hWindow, hDC));
        return FALSE;
    }
    textLen = (int)strlen(Text);

    // feature 005: Text carries UTF-8 - measure and truncate on the UTF-16
    // form so a multi-byte sequence is never split (torn UTF-8 would knock
    // the wide display paths back to their mojibake fallback)
    WCHAR* textW = SalU8ToWAlloc(Text);
    int subStrIndexW = SubStrIndex > 0 ? SalU8ToW(Text, SubStrIndex, NULL, 0) - 1 : 0;
    int subStrLenW = SubStrLen > 0 ? SalU8ToW(Text + SubStrIndex, SubStrLen, NULL, 0) - 1 : 0;
    if (textW != NULL && subStrIndexW >= 0 && subStrLenW >= 0)
    {
        int textLenW = (int)wcslen(textW);
        if (textLenW > 7999)
        {
            TRACE_E("Text was truncated (to 7999 characters)");
            textLenW = 7999;
            if (IS_HIGH_SURROGATE(textW[textLenW - 1]))
                textLenW--;
            textW[textLenW] = 0;
            if (subStrIndexW > textLenW)
                subStrIndexW = textLenW;
            if (subStrIndexW + subStrLenW > textLenW)
                subStrLenW = textLenW - subStrIndexW;
        }
        WCHAR* truncatedW = (WCHAR*)malloc((textLenW + 1 + 3) * sizeof(WCHAR));
        char* truncated = (char*)malloc(textLen + 1 + 3); // UTF-8 result: truncation only removes bytes, "..." is ASCII
        if (truncatedW == NULL || truncated == NULL)
        {
            TRACE_E(LOW_MEMORY);
            if (truncatedW != NULL)
                free(truncatedW);
            if (truncated != NULL)
                free(truncated);
            ret = FALSE;
        }
        else
        {
            int keep = -1; // WCHARs kept before the ellipsis; -1 = no truncation needed
            SIZE sz;
            if (forMessageBox)
            {
                // for message boxes -- we just ensure that the substring is not larger than 400 points (so it fits even on 640x480)
                int maxWidth = 400;
                GetTextExtentExPointW(hDC, textW + subStrIndexW, subStrLenW, maxWidth, &fitChars, alpDx, &sz);
                if (fitChars < subStrLenW)
                    keep = subStrIndexW + fitChars;
            }
            else
            {
                // single-line layout for dialogs
                // determine the maximum width we can afford
                RECT r;
                GetClientRect(hWindow, &r);
                int maxWidth = r.right;

                GetTextExtentExPointW(hDC, textW, textLenW, 0, NULL, alpDx, &sz);
                if (sz.cx > maxWidth)
                {
                    int width = sz.cx;

                    GetTextExtentPoint32W(hDC, L"...", 3, &sz);
                    maxWidth -= sz.cx;

                    // we will subtract from the part that can be shortened
                    int index = subStrIndexW + subStrLenW - 1;
                    while (width > maxWidth && index >= subStrIndexW && index > 0)
                    {
                        width -= (alpDx[index] - alpDx[index - 1]);
                        index--;
                    }
                    keep = index;
                }
            }

            if (keep != -1)
            {
                if (keep > 0 && IS_HIGH_SURROGATE(textW[keep - 1]))
                    keep--; // never split a surrogate pair
                memcpy(truncatedW, textW, keep * sizeof(WCHAR));
                memcpy(truncatedW + keep, L"...", 3 * sizeof(WCHAR));
                wcscpy(truncatedW + keep + 3, textW + subStrIndexW + subStrLenW);
            }
            else
                wcscpy(truncatedW, textW);

            if (SalWToU8(truncatedW, -1, truncated, textLen + 1 + 3) != 0)
            {
                if (TruncatedText != NULL)
                    free(TruncatedText);
                TruncatedText = truncated;
            }
            else
            {
                free(truncated); // cannot happen (the result re-encodes original bytes) - stay safe
                ret = FALSE;
            }
            free(truncatedW);
        }
        free(textW);
        SelectObject(hDC, hOldFont);
        HANDLES(ReleaseDC(hWindow, hDC));
        return ret;
    }
    if (textW != NULL)
        free(textW);
    TRACE_E(LOW_MEMORY); // the text is UTF-8 here (feature 464): only a failed allocation gets here
    ret = FALSE;

    SelectObject(hDC, hOldFont);
    HANDLES(ReleaseDC(hWindow, hDC));
    return ret;
}

//****************************************************************************
//
// StrToUInt64
//
// Converts a number (it may begin with a '+' character) to unsigned __int64.
// The len variable specifies the maximum count of processed characters.
// If 'isNum' is not NULL, it returns TRUE when the entire string
// 'str' represents a number.
//

unsigned __int64
StrToUInt64(const char* str, int len, BOOL* isNum)
{
    const char* end = str + len;
    const char* s = str;
    while (s < end && *s <= ' ')
        s++;
    if (s < end && *s == '+')
        s++;

    unsigned __int64 total = 0;
    const char* begNum = s;
    while (s < end && *s >= '0' && *s <= '9')
    {
        unsigned __int64 new_total = total * 10 + (*s - '0');
        if (new_total >= total)
        {
            total = total * 10 + (*s - '0');
            s++;
        }
        else
        {
            total = 0xffffffffffffffff;
            while (s < end && *s >= '0' && *s <= '9')
                s++;
            break;
        }
    }
    BOOL hasDigits = begNum != s;
    while (s < end && *s <= ' ')
        s++;
    if (isNum != NULL)
        *isNum = (hasDigits && s == end);
    return total;
}

//****************************************************************************
//
// ExpandPluralString
//

// !!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!
// WARNING: whenever ExpandPluralString is modified it is also necessary to update
//          ValidatePluralStrings in the TRANSLATOR project
// !!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!

int ExpandPluralString(char* lpOut, int nOutMax, const char* lpFmt, int nParCount,
                       const CQuadWord* lpParArray)
{
    const char* input = lpFmt;
    char* output = lpOut;
    char* outputNullTerm = lpOut + nOutMax - 1;
    int actParIndex = 0;
    BOOL byLastDigits = SalPluralByLastDigits(LanguageID, lpFmt); // feature 549: 21 in Russian and Ukrainian

    struct CAuxParUsed
    {
        BOOL StackArr[20];
        BOOL* Arr;
        CAuxParUsed(int nParCount)
        {
            Arr = nParCount <= sizeof(StackArr) / sizeof(StackArr[0]) ? StackArr : new BOOL[nParCount];
            memset(Arr, 0, nParCount * sizeof(BOOL));
        }
        ~CAuxParUsed()
        {
            if (Arr != StackArr)
                delete[] (Arr);
        }
    } parUsedArr(max(0, nParCount));

    if (nOutMax > 0 && lpOut != NULL)
        *lpOut = 0;

    // check and skip the {!} signature
    if (input != NULL && *input++ == '{' && *input++ == '!' && *input++ == '}' && nOutMax > 0)
    {
        while (*input != 0)
        {
            if (*input == '\\' &&
                (*(input + 1) == '|' || *(input + 1) == '\\' || *(input + 1) == ':' ||
                 *(input + 1) == '{' || *(input + 1) == '}')) // escape sequence
            {
                input++;
                if (output >= outputNullTerm) // the buffer must also fit the terminating zero
                {
                    lpOut[nOutMax - 1] = 0;
                    TRACE_E("ExpandPluralString: truncated output string.");
                    return nOutMax - 1;
                }
                *output++ = *input++;
            }
            else
            {
                if (*input == '{') // perform expansion of the curly brace
                {
                    input++;

                    // fetch the corresponding parameter value from the array
                    unsigned __int64 arg;
                    const char* parInd = input;
                    int parIndVal = 0;
                    while (*parInd >= '0' && *parInd <= '9')
                        parIndVal = 10 * parIndVal + *parInd++ - '0';
                    if (*parInd == ':' && parInd > input) // an index was assigned, use it
                    {
                        if (parIndVal >= 1 && parIndVal <= nParCount)
                        {
                            input = parInd + 1;
                            parUsedArr.Arr[parIndVal - 1] = TRUE;
                            arg = lpParArray[parIndVal - 1].Value;
                        }
                        else
                        {
                            TRACE_E("ExpandPluralString: specified index of parameter is out of range: " << parIndVal);
                            *output = 0;
                            return (int)(output - lpOut);
                        }
                    }
                    else // use the next parameter in order
                    {
                        if (actParIndex < nParCount)
                        {
                            parUsedArr.Arr[actParIndex] = TRUE;
                            arg = lpParArray[actParIndex++].Value;
                        }
                        else
                        {
                            TRACE_E("ExpandPluralString: few parameters in array.");
                            *output = 0;
                            return (int)(output - lpOut);
                        }
                    }

                    arg = SalPluralValue(arg, byLastDigits);

                    while (*input != '}' && *input != 0)
                    {
                        const char* subStr = input;
                        int subStrLen = 0;

                        while (*input != '}' && *input != 0 && *input != '|')
                        {
                            if (*input == '\\' &&
                                (*(input + 1) == '|' || *(input + 1) == '\\' || *(input + 1) == ':' ||
                                 *(input + 1) == '{' || *(input + 1) == '}')) // escape sequence
                                input++;
                            subStrLen++;
                            input++;
                        }

                        if (*input == '|')
                            input++;

                        const char* numStr = input;
                        int numStrLen = 0;

                        while (*input != '}' && *input != 0 && *input != '|')
                        {
                            if (*input == '\\' &&
                                (*(input + 1) == '|' || *(input + 1) == '\\' || *(input + 1) == ':' ||
                                 *(input + 1) == '{' || *(input + 1) == '}')) // escape sequence
                                input++;
                            numStrLen++;
                            input++;
                        }

                        if (*input == '|')
                            input++;

                        if (numStrLen == 0 && *input != '}')
                        {
                            TRACE_E("ExpandPluralString: syntax error: " << lpFmt);
                        }

                        unsigned __int64 num = 0;
                        if (numStrLen > 0)
                        {
                            BOOL isNum;
                            num = StrToUInt64(numStr, numStrLen, &isNum);
                            if (!isNum)
                                TRACE_E("ExpandPluralString: contains limit that is not a number: " << lpFmt);
                        }

                        // if this is the last string without interval limitation,
                        // or the value of arg is less than or equal to the interval boundary
                        if (numStrLen == 0 || arg <= num)
                        {
                            // insert the relevant substring into the output string
                            int i;
                            for (i = 0; i < subStrLen; i++)
                            {
                                if (*subStr == '\\' &&
                                    (*(subStr + 1) == '|' || *(subStr + 1) == '\\' || *(subStr + 1) == ':' ||
                                     *(subStr + 1) == '{' || *(subStr + 1) == '}')) // escape sequence
                                    subStr++;
                                if (output >= outputNullTerm) // the buffer must also fit the terminating zero
                                {
                                    lpOut[nOutMax - 1] = 0;
                                    TRACE_E("ExpandPluralString: truncated output string.");
                                    return nOutMax - 1;
                                }
                                *output++ = *subStr++;
                            }

                            // and stop searching
                            while (*input != '}' && *input != 0)
                            {
                                if (*input == '\\' &&
                                    (*(input + 1) == '|' || *(input + 1) == '\\' || *(input + 1) == ':' ||
                                     *(input + 1) == '{' || *(input + 1) == '}')) // escape sequence
                                    input++;
                                input++;
                            }
                        }
                    }
                    if (*input == '}')
                        input++;
                }
                else
                {
                    if (output >= outputNullTerm) // the buffer must also fit the terminating zero
                    {
                        lpOut[nOutMax - 1] = 0;
                        TRACE_E("ExpandPluralString: truncated output string.");
                        return nOutMax - 1;
                    }
                    *output++ = *input++;
                }
            }
        }
        *output = 0; // insert the terminator
    }
    else
        TRACE_E("ExpandPluralString: format string does not contain {!} signature or output buffer is too short.");

    int i;
    for (i = 0; i < nParCount; i++)
        if (!parUsedArr.Arr[i])
        {
            TRACE_E("ExpandPluralString: warning: some parameters from array were not used, zero-based index "
                    "of first unused parameter is "
                    << i);
            break;
        }

    return (int)(output - lpOut);
}

//****************************************************************************
//
// ExpandPluralFilesDirs
//
// Writes a string to lpOut depending on the values of the variables 'files' and 'dirs':
// files > 0 && dirs == 0  ->  XXX (selected) files
// files == 0 && dirs > 0  ->  YYY (selected) directories
// files > 0 && dirs > 0   ->  XXX (selected) files and YYY directories
//
// where XXX and YYY correspond to the values of the files and dirs variables.
// The selectedForm variable controls inserting the word selected.
//
// forDlgCaption is TRUE/FALSE if the text is/is not meant for a dialog caption
// (initial capital letters are required in English).
//
// Returns the number of copied characters without the terminator.
//

// feature 527: 'whole' = the template is not limited to 200 bytes and nothing is cut; 'lpOut' then has
// PLURAL_WHOLE_SIZE bytes ('nOutMax' is not used)
#define PLURAL_TEMPLATE_SIZE 1500
#define PLURAL_WHOLE_SIZE (PLURAL_TEMPLATE_SIZE + 150) // + the numbers

static int ExpandPluralFilesDirsAux(char* lpOut, int nOutMax, int files, int dirs, int mode, BOOL forDlgCaption, BOOL u8, BOOL whole)
{
    // feature 041: the information line needs the template in UTF-8 (see consts.h)
    char* (*loadStr)(int, HINSTANCE) = u8 ? LoadStrU8 : LoadStrCodePage;
    static int form[2][3][3] =
        {
            {{IDS_PLURAL_X_FILES, IDS_PLURAL_X_DIRS, IDS_PLURAL_X_FILES_Y_DIRS},
             {IDS_PLURAL_X_SEL_FILES, IDS_PLURAL_X_SEL_DIRS, IDS_PLURAL_X_SEL_FILES_Y_SEL_DIRS},
             {IDS_PLURAL_X_HID_FILES, IDS_PLURAL_X_HID_DIRS, IDS_PLURAL_X_HID_FILES_Y_HID_DIRS}},

            {{IDS_DLG_PLURAL_X_FILES, IDS_DLG_PLURAL_X_DIRS, IDS_DLG_PLURAL_X_FILES_Y_DIRS},
             {IDS_DLG_PLURAL_X_SEL_FILES, IDS_DLG_PLURAL_X_SEL_DIRS, IDS_DLG_PLURAL_X_SEL_FILES_Y_SEL_DIRS},
             {IDS_DLG_PLURAL_X_HID_FILES, IDS_DLG_PLURAL_X_HID_DIRS, IDS_DLG_PLURAL_X_HID_FILES_Y_HID_DIRS}},
        };
    int indDlgCaption = forDlgCaption ? 1 : 0;
    char expanded[PLURAL_TEMPLATE_SIZE];
    if (whole)
        nOutMax = _countof(expanded);
    else
    {
        if (nOutMax > (u8 ? _countof(expanded) : 200)) // the old service: at most 200
            nOutMax = u8 ? _countof(expanded) : 200;
        nOutMax -= 20; // make room for the numbers of files and dirs
    }

    int ret;

    if (files > 0 && dirs == 0)
    {
        CQuadWord qwFiles(files, 0);
        ExpandPluralString(expanded, nOutMax, loadStr(form[indDlgCaption][mode][0], NULL), 1, &qwFiles);
        ret = sprintf(lpOut, expanded, files);
    }
    else
    {
        if (files == 0 && dirs > 0)
        {
            CQuadWord qwDirs(dirs, 0);
            ExpandPluralString(expanded, nOutMax, loadStr(form[indDlgCaption][mode][1], NULL), 1, &qwDirs);
            ret = sprintf(lpOut, expanded, dirs);
        }
        else
        {
            CQuadWord qwPars[2] = {CQuadWord(files, 0), CQuadWord(dirs, 0)};
            ExpandPluralString(expanded, nOutMax, loadStr(form[indDlgCaption][mode][2], NULL), 2, qwPars);
            ret = sprintf(lpOut, expanded, files, dirs);
        }
    }
    return ret;
}

int ExpandPluralFilesDirs(char* lpOut, int nOutMax, int files, int dirs, int mode, BOOL forDlgCaption, BOOL u8)
{
    return ExpandPluralFilesDirsAux(lpOut, nOutMax, files, dirs, mode, forDlgCaption, u8, FALSE);
}

int ExpandPluralFilesDirsU8(char* buf, int bufSize, int files, int dirs, int mode, BOOL forDlgCaption)
{
    char text[PLURAL_WHOLE_SIZE];
    text[0] = 0;
    if (mode >= 0 && mode <= 2) // epfdmXXX
        ExpandPluralFilesDirsAux(text, 0, files, dirs, mode, forDlgCaption, TRUE, TRUE);
    else
        TRACE_E("ExpandPluralFilesDirsU8: unknown mode: " << mode);
    return CopyTextOrRefuse(buf, bufSize, text) ? (int)strlen(text) : 0;
}

static int ExpandPluralBytesFilesDirsAux(char* lpOut, int nOutMax, const CQuadWord& selectedBytes, int files, int dirs, BOOL useSubTexts, BOOL u8, BOOL whole)
{
    // feature 041: the information line needs the template in UTF-8 (see consts.h)
    char* (*loadStr)(int, HINSTANCE) = u8 ? LoadStrU8 : LoadStrCodePage;
    char expanded[PLURAL_TEMPLATE_SIZE];
    char number[50];
    if (whole)
        nOutMax = _countof(expanded);
    else
    {
        if (nOutMax > 200)
            nOutMax = 200;
        nOutMax -= 30; // make room for the numbers of files and dirs
    }

    int ret;

    if (files > 0 && dirs == 0)
    {
        CQuadWord qwPars[2] = {selectedBytes, CQuadWord(files, 0)};
        ExpandPluralString(expanded, nOutMax,
                           loadStr(useSubTexts ? IDS_PLURAL_X_BYTES_Y_SEL_FILES2 : IDS_PLURAL_X_BYTES_Y_SEL_FILES, NULL),
                           2, qwPars);
        ret = sprintf(lpOut, expanded, NumberToStr(number, selectedBytes), files);
    }
    else
    {
        if (files == 0 && dirs > 0)
        {
            CQuadWord qwPars[2] = {selectedBytes, CQuadWord(dirs, 0)};
            ExpandPluralString(expanded, nOutMax,
                               loadStr(useSubTexts ? IDS_PLURAL_X_BYTES_Y_SEL_DIRS2 : IDS_PLURAL_X_BYTES_Y_SEL_DIRS, NULL),
                               2, qwPars);
            ret = sprintf(lpOut, expanded, NumberToStr(number, selectedBytes), dirs);
        }
        else
        {
            CQuadWord qwPars[3] = {selectedBytes, CQuadWord(files, 0), CQuadWord(dirs, 0)};
            ExpandPluralString(expanded, nOutMax,
                               loadStr(useSubTexts ? IDS_PLURAL_X_BYTES_Y_SEL_FILES_Z_SEL_DIRS2 : IDS_PLURAL_X_BYTES_Y_SEL_FILES_Z_SEL_DIRS, NULL),
                               3, qwPars);
            ret = sprintf(lpOut, expanded, NumberToStr(number, selectedBytes), files, dirs);
        }
    }
    return ret;
}

int ExpandPluralBytesFilesDirs(char* lpOut, int nOutMax, const CQuadWord& selectedBytes, int files, int dirs, BOOL useSubTexts, BOOL u8)
{
    return ExpandPluralBytesFilesDirsAux(lpOut, nOutMax, selectedBytes, files, dirs, useSubTexts, u8, FALSE);
}

int ExpandPluralBytesFilesDirsU8(char* buf, int bufSize, const CQuadWord& selectedBytes, int files, int dirs, BOOL useSubTexts)
{
    char text[PLURAL_WHOLE_SIZE];
    text[0] = 0;
    ExpandPluralBytesFilesDirsAux(text, 0, selectedBytes, files, dirs, useSubTexts, TRUE, TRUE);
    return CopyTextOrRefuse(buf, bufSize, text) ? (int)strlen(text) : 0;
}

BOOL LookForSubTexts(char* text, DWORD* varPlacements, int* varPlacementsCount)
{
    int maxVars = *varPlacementsCount;
    *varPlacementsCount = 0;

    const char* src = text; // we read characters from this pointer
    char* dst = text;       // we write the result to this pointer
    char* var = NULL;       // pointer to the first character of the variable

    while (*src != 0)
    {
        switch (*src)
        {
        case '\\':
        {
            if (*(src + 1) == '<' || *(src + 1) == '>' || *(src + 1) == '\\')
                src++; // escape sequence
            break;
        }

        case '<':
        {
            if (var != NULL)
            {
                TRACE_E("LookForSubTexts: syntax error in (already changed): " << text);
                return FALSE;
            }
            src++;
            var = dst;
            continue;
        }

        case '>':
        {
            if (var == NULL)
            {
                TRACE_E("LookForSubTexts: syntax error in (already changed): " << text);
                return FALSE;
            }
            if (*varPlacementsCount >= maxVars)
            {
                TRACE_E("LookForSubTexts: too many variables in: " << text);
                return FALSE;
            }
            *varPlacements = MAKELPARAM(var - text, dst - var);
            varPlacements++;
            (*varPlacementsCount)++;
            src++;
            var = NULL;
            continue;
        }
        }

        *dst = *src;
        src++;
        dst++;
    }
    // write the terminator
    *dst = 0;
    if (var != NULL)
    {
        TRACE_E("LookForSubTexts: syntax error in (already changed): " << text);
        return FALSE;
    }

    return TRUE;
}

//****************************************************************************
//
// CViewTemplates
//

const char* SALAMANDER_VIEWTEMPLATE_NAME = "Name";
const char* SALAMANDER_VIEWTEMPLATE_FLAGS = "Flags";
const char* SALAMANDER_VIEWTEMPLATE_COLUMNS = "Columns";
const char* SALAMANDER_VIEWTEMPLATE_LEFTSMARTMODE = "Left Smart Mode";
const char* SALAMANDER_VIEWTEMPLATE_RIGHTSMARTMODE = "Right Smart Mode";

CViewTemplates::CViewTemplates()
{
    // default values
    Set(0, VIEW_MODE_TREE, LoadStrU8(IDS_TREE_VIEW), 0, TRUE, TRUE);
    Set(1, VIEW_MODE_BRIEF, LoadStrU8(IDS_BRIEF_VIEW), 0, TRUE, TRUE);
    Set(2, VIEW_MODE_DETAILED, LoadStrU8(IDS_DETAILED_VIEW), VIEW_SHOW_SIZE | VIEW_SHOW_DATE | VIEW_SHOW_TIME | VIEW_SHOW_ATTRIBUTES, TRUE, TRUE);
    Set(3, VIEW_MODE_ICONS, LoadStrU8(IDS_ICONS_VIEW), 0, TRUE, TRUE);
    Set(4, VIEW_MODE_THUMBNAILS, LoadStrU8(IDS_THUMBNAILS_VIEW), 0, TRUE, TRUE);
    Set(5, VIEW_MODE_TILES, LoadStrU8(IDS_TILES_VIEW), 0, TRUE, TRUE);
    Set(6, VIEW_MODE_DETAILED, LoadStrU8(IDS_TYPES_VIEW), VIEW_SHOW_SIZE | VIEW_SHOW_TYPE | VIEW_SHOW_DATE | VIEW_SHOW_TIME | VIEW_SHOW_ATTRIBUTES, TRUE, TRUE);
    //  Set(4, VIEW_MODE_DETAILED, LoadStr(IDS_DESCRIPTIONS_VIEW), VIEW_SHOW_SIZE | VIEW_SHOW_DESCRIPTION, TRUE, TRUE);
    int i;
    for (i = 7; i < VIEW_TEMPLATES_COUNT; i++)
        Set(i, VIEW_MODE_DETAILED, "", 0, TRUE, TRUE);
    for (i = 0; i < VIEW_TEMPLATES_COUNT; i++)
        ZeroMemory(Items[i].Columns, sizeof(Items[i].Columns));
}

void CViewTemplates::Set(DWORD index, const char* name, DWORD flags, BOOL leftSmartMode, BOOL rightSmartMode)
{
    if (lstrlen(name) >= VIEW_NAME_MAX)
        TRACE_E("String is too long");
    lstrcpyn(Items[index].Name, name, VIEW_NAME_MAX);
    // feature 069 (F-P4-07): VIEW_NAME_MAX is a BYTE limit and the names are
    // UTF-8, so a clamp could leave a torn multi-byte character behind, which
    // would send the whole cell through the legacy draw.  No shipped language
    // comes close (16 bytes is the longest of the eight), but Russian (30) and
    // Ukrainian (38) would - see the language re-enable checklist.
    SalU8TrimIncompleteTail(Items[index].Name);
    Items[index].Flags = flags;
    Items[index].LeftSmartMode = leftSmartMode;
    Items[index].RightSmartMode = rightSmartMode;
}

void CViewTemplates::Set(DWORD index, DWORD viewMode, const char* name, DWORD flags, BOOL leftSmartMode, BOOL rightSmartMode)
{
    Items[index].Mode = viewMode;
    Set(index, name, flags, leftSmartMode, rightSmartMode);
}

BOOL CViewTemplates::SwapItems(int index1, int index2)
{
    if (index1 < 2 || index2 < 2)
    {
        TRACE_E("It is not possible to move first nor second item.");
        return FALSE;
    }

    if (index1 >= VIEW_TEMPLATES_COUNT || index2 >= VIEW_TEMPLATES_COUNT)
    {
        TRACE_E("Index is out of range");
        return FALSE;
    }

    CViewTemplate tmp = Items[index1];
    Items[index1] = Items[index2];
    Items[index2] = tmp;
    return TRUE;
}

BOOL CViewTemplates::CleanName(char* name)
{
    char* start = name;
    char* end = name + strlen(name) - 1;
    while (*start != 0 && *start == ' ')
        start++;
    while (end >= name && *end == ' ')
        end--;
    end++;
    *end = 0;
    if (start > name && start < end)
        memmove(name, start, end - start + 1);
    return strlen(name) > 0;
}

// feature 536: the stored widths are in pixels of SalDpiBase(), the ones in memory of the main window's DPI
static DWORD ColumnWidthToStore(unsigned width, unsigned known)
{
    return (DWORD)SalDpiKnownBase((int)width, GetSystemDPI(), SalDpiBase(), (int)known) & 0xffff;
}

// the stored width; a senseless one is limited to 2000 pixels at 100 %
static int ColumnWidthLimit(DWORD width)
{
    return min((int)(width & 0xffff), max(2000, SalDpiScaleLength(2000, 96, SalDpiBase())));
}

static unsigned ColumnWidthFromStore(DWORD width)
{
    return (unsigned)SalDpiScaleLength(ColumnWidthLimit(width), SalDpiBase(), GetSystemDPI());
}

void CViewTemplates::ScaleColumns(int from, int to)
{
    for (int i = 0; i < VIEW_TEMPLATES_COUNT; i++)
    {
        for (int j = 0; j < STANDARD_COLUMNS_COUNT; j++)
        {
            CColumnConfig* column = &Items[i].Columns[j];
            column->LeftBase = SalDpiKnownBase(column->LeftWidth, from, SalDpiBase(), column->LeftBase);
            column->RightBase = SalDpiKnownBase(column->RightWidth, from, SalDpiBase(), column->RightBase);
            column->LeftWidth = SalDpiScaleLength(column->LeftBase, SalDpiBase(), to);
            column->RightWidth = SalDpiScaleLength(column->RightBase, SalDpiBase(), to);
        }
    }
}

int CViewTemplates::SaveColumns(CColumnConfig* columns, char* buffer)
{
    char* s = buffer;
    int i;
    for (i = 0; i < STANDARD_COLUMNS_COUNT; i++)
    {
        CColumnConfig* column = &columns[i];
        if (i > 0)
        {
            *s = ',';
            s++;
        }
        DWORD data = ColumnWidthToStore(column->LeftWidth, column->LeftBase) | column->LeftFixedWidth << 16;
        s += sprintf(s, "%lx", data);
    }
    *s++ = ',';
    for (i = 0; i < STANDARD_COLUMNS_COUNT; i++)
    {
        CColumnConfig* column = &columns[i];
        if (i > 0)
        {
            *s = ',';
            s++;
        }
        DWORD data = ColumnWidthToStore(column->RightWidth, column->RightBase) | column->RightFixedWidth << 16;
        s += sprintf(s, "%lx", data);
    }
    *s = 0;
    return (int)(s - buffer);
}

void CViewTemplates::LoadColumns(CColumnConfig* columns, char* buffer)
{
    CColumnConfig* firstColumn = columns;
    char* p = strtok(buffer, ",");
    while (p != NULL)
    {
        DWORD data;
        int i = sscanf(p, "%xl", &data);
        columns->LeftWidth = ColumnWidthFromStore(data & 0x0000ffff);
        columns->LeftBase = columns->RightBase = ColumnWidthLimit(data);
        columns->LeftFixedWidth = (data & 0x00010000) >> 16;
        columns->RightWidth = columns->LeftWidth;
        columns->RightFixedWidth = columns->LeftFixedWidth;
        p = strtok(NULL, ",");
        columns++;
        if (columns - firstColumn >= STANDARD_COLUMNS_COUNT)
            break;
    }
    columns = firstColumn;
    while (p != NULL)
    {
        DWORD data;
        int i = sscanf(p, "%xl", &data);
        columns->RightWidth = ColumnWidthFromStore(data & 0x0000ffff);
        columns->RightBase = ColumnWidthLimit(data);
        columns->RightFixedWidth = (data & 0x00010000) >> 16;
        p = strtok(NULL, ",");
        columns++;
        if (columns - firstColumn >= STANDARD_COLUMNS_COUNT)
            break;
    }
}

BOOL CViewTemplates::Save(HKEY hKey)
{
    char buff[512];
    char keyName[5];
    int i;
    for (i = 0; i < VIEW_TEMPLATES_COUNT; i++)
    {
        itoa(i < VIEW_TEMPLATES_COUNT - 1 ? i + 1 : 0, keyName, 10);
        HKEY actKey;
        if (CreateKey(hKey, keyName, actKey))
        {
            SetValue(actKey, SALAMANDER_VIEWTEMPLATE_NAME, REG_SZ, Items[i].Name, -1);
            SetValue(actKey, SALAMANDER_VIEWTEMPLATE_FLAGS, REG_DWORD, &Items[i].Flags, sizeof(DWORD));
            SetValue(actKey, SALAMANDER_VIEWTEMPLATE_COLUMNS, REG_SZ, buff, SaveColumns(Items[i].Columns, buff));
            SetValue(actKey, SALAMANDER_VIEWTEMPLATE_LEFTSMARTMODE, REG_DWORD, &Items[i].LeftSmartMode, sizeof(DWORD));
            SetValue(actKey, SALAMANDER_VIEWTEMPLATE_RIGHTSMARTMODE, REG_DWORD, &Items[i].RightSmartMode, sizeof(DWORD));
            CloseKey(actKey);
        }
    }
    return TRUE;
}

BOOL CViewTemplates::Load(HKEY hKey)
{
    char buff[512];
    char keyName[5];
    int i;
    for (i = 0; i < VIEW_TEMPLATES_COUNT; i++)
    {
        itoa(i < VIEW_TEMPLATES_COUNT - 1 ? i + 1 : 0, keyName, 10);
        if (i == 6 && Configuration.ConfigVersion < 23)
            continue; // for the IDS_TYPES_VIEW view we want default columns
        HKEY actKey;
        if (OpenKey(hKey, keyName, actKey))
        {
            char name[MAX_PATH];
            DWORD flags;
            name[0] = 0;
            flags = 0;
            buff[0] = 0;
            DWORD leftSM = TRUE;
            DWORD rightSM = TRUE;
            GetValue(actKey, SALAMANDER_VIEWTEMPLATE_LEFTSMARTMODE, REG_DWORD, &leftSM, sizeof(DWORD));
            GetValue(actKey, SALAMANDER_VIEWTEMPLATE_RIGHTSMARTMODE, REG_DWORD, &rightSM, sizeof(DWORD));
            if (GetValue(actKey, SALAMANDER_VIEWTEMPLATE_NAME, REG_SZ, name, VIEW_NAME_MAX) &&
                GetValue(actKey, SALAMANDER_VIEWTEMPLATE_FLAGS, REG_DWORD, &flags, sizeof(DWORD)) &&
                GetValue(actKey, SALAMANDER_VIEWTEMPLATE_COLUMNS, REG_SZ, buff, 512))
            {
                LoadColumns(Items[i].Columns, buff);
                CleanName(name);

                // overwrite file names the user could not change anyway
                int resID = -1;
                switch (i)
                {
                case 0:
                    resID = IDS_TREE_VIEW;
                    break;
                case 1:
                    resID = IDS_BRIEF_VIEW;
                    break;
                case 2:
                    resID = IDS_DETAILED_VIEW;
                    break;
                case 3:
                    resID = IDS_ICONS_VIEW;
                    break;
                case 4:
                    resID = IDS_THUMBNAILS_VIEW;
                    break;
                case 5:
                    resID = IDS_TILES_VIEW;
                    break;
                case 6:
                    resID = IDS_TYPES_VIEW;
                    break;
                }
                if (resID != -1)
                    // feature 069 (F-P4-07): the seven built-in names are
                    // re-seeded on every load and are consumed as UTF-8
                    // (dialogs4.cpp SalListViewSetItemTextU8, the view-mode
                    // menu) - the ANSI LoadStr put a "?" in place of every
                    // character the code page could not express, next to
                    // user-defined names that were correct
                    strcpy(name, LoadStrU8(resID));

                Set(i, name, flags, leftSM, rightSM);
            }
            CloseKey(actKey);
        }
    }
    return TRUE;
}

// ****************************************************************************

DWORD AddUnicodeToClipboard(const char* str, int textLen)
{
    DWORD err = ERROR_SUCCESS;
    int unicodeLen = 0;
    if (textLen > 0)
    {
        unicodeLen = MultiByteToWideChar(CP_ACP, 0, str, textLen, NULL, 0);
        if (unicodeLen == 0)
            err = GetLastError();
    }
    if (err == ERROR_SUCCESS)
    {
        HGLOBAL unicode = NOHANDLES(GlobalAlloc(GMEM_MOVEABLE | GMEM_DDESHARE, sizeof(WCHAR) * (unicodeLen + 1)));
        if (unicode != NULL)
        {
            WCHAR* unicodeStr = (WCHAR*)HANDLES(GlobalLock(unicode));
            if (unicodeStr != NULL)
            {
                if (textLen > 0 && MultiByteToWideChar(CP_ACP, 0, str, textLen, unicodeStr, unicodeLen + 1) == 0)
                    err = GetLastError();
                unicodeStr[unicodeLen] = 0; // terminating zero
                HANDLES(GlobalUnlock(unicode));
                if (err == ERROR_SUCCESS && SetClipboardData(CF_UNICODETEXT, unicode) == NULL)
                    err = GetLastError();
            }
            else
                err = GetLastError();
            if (err != ERROR_SUCCESS)
                NOHANDLES(GlobalFree(unicode));
        }
        else
            err = GetLastError();
    }
    if (err != ERROR_SUCCESS)
        TRACE_E("SetClipboardData failed for Unicode version of text. Error: " << GetErrorText(err));
    return err;
}

// ****************************************************************************

DWORD AddMultibyteToClipboard(const wchar_t* str, int textLen)
{
    DWORD err = ERROR_SUCCESS;
    int mbLen = textLen == 0 ? 0 : WideCharToMultiByte(CP_ACP, 0, str, textLen, NULL, 0, NULL, NULL);
    if (mbLen > 0 || textLen == 0)
    {
        HGLOBAL multibyte = NOHANDLES(GlobalAlloc(GMEM_MOVEABLE | GMEM_DDESHARE, mbLen + 1));
        if (multibyte != NULL)
        {
            char* multibyteStr = (char*)HANDLES(GlobalLock(multibyte));
            if (multibyteStr != NULL)
            {
                if (textLen > 0 && WideCharToMultiByte(CP_ACP, 0, str, textLen, multibyteStr, mbLen + 1, NULL, NULL) == 0)
                    err = GetLastError();
                multibyteStr[mbLen] = 0; // terminating zero
                HANDLES(GlobalUnlock(multibyte));
                if (err == ERROR_SUCCESS && SetClipboardData(CF_TEXT, multibyte) == NULL)
                    err = GetLastError();
            }
            else
                err = GetLastError();
            if (err != ERROR_SUCCESS)
                NOHANDLES(GlobalFree(multibyte));
        }
        else
            err = GetLastError();
    }
    else
        err = GetLastError();

    if (err != ERROR_SUCCESS)
        TRACE_E("SetClipboardData failed for multibyte version of text. Error: " << GetErrorText(err));
    return err;
}

// ****************************************************************************

// feature 121: see consts.h; the title is the "Copy To Clipboard" menu label without its
// accelerator mark (the echo of the copy functions used the label as it is: "&Copy To Clipboard")
void ShowClipboardCopyError(HWND hParent, DWORD err)
{
    if (err == ERROR_SUCCESS)
        err = ERROR_GEN_FAILURE;
    char title[200];
    SalMenuLabelToTitle(title, sizeof(title), LoadStrU8(IDS_COPYTOCLIPBOARD));
    // encoding-check: allow missed-twin - the system's text alone, under the copy command's name
    SalMessageBox(hParent, GetErrorText(err), title, MB_OK | MB_ICONEXCLAMATION);
}

// ****************************************************************************

// feature 121: '*taken' (optional) = the clipboard owns 'hGlobalText' now (SetClipboardData took it);
// when it is FALSE the caller still owns the block (it was leaked by CopyTextToClipboardW)
static BOOL CopyHTextToClipboardWEx(HGLOBAL hGlobalText, int textLen, BOOL* taken)
{
    if (taken != NULL)
        *taken = FALSE;
    if (hGlobalText == NULL)
    {
        TRACE_E("hGlobalText == NULL");
        return FALSE;
    }

    DWORD err = ERROR_SUCCESS;

    if (OpenClipboard(NULL))
    {
        if (EmptyClipboard())
        {
            wchar_t* text = (wchar_t*)HANDLES(GlobalLock(hGlobalText));
            if (text != NULL)
            {
                if (textLen == -1)
                    textLen = (int)wcslen(text);
                err = AddMultibyteToClipboard(text, textLen); // store the text in multibyte first
                HANDLES(GlobalUnlock(hGlobalText));
            }
            else
                err = GetLastError();

            if (SetClipboardData(CF_UNICODETEXT, hGlobalText) == NULL) // then store the multibyte text
                err = GetLastError();
            else
            {
                // feature 121 (review NIT 2): the text is on the clipboard (Windows derives the other
                // format from it) - the failure of the extra format is not a failed copy, and a
                // FALSE now always means the caller still owns the block
                if (err != ERROR_SUCCESS)
                    TRACE_E("The second clipboard format could not be stored: " << err);
                err = ERROR_SUCCESS;
                if (taken != NULL)
                    *taken = TRUE;
            }
        }
        else
            err = GetLastError();
        CloseClipboard();

        IdleRefreshStates = TRUE;  // on the next idle force a check of the status variables
        IdleCheckClipboard = TRUE; // also let it check the clipboard
    }
    else
    {
        err = GetLastError();
        TRACE_E("OpenClipboard() has failed!");
    }

    SetLastError(err); // feature 121: the caller can report the reason (a copy command's failure was silent)
    return err == ERROR_SUCCESS;
}

BOOL CopyHTextToClipboardW(HGLOBAL hGlobalText, int textLen)
{
    return CopyHTextToClipboardWEx(hGlobalText, textLen, NULL);
}

// ****************************************************************************

BOOL CopyTextToClipboardW(const wchar_t* text, int textLen, BOOL showEcho, HWND hEchoParent)
{
    if (text == NULL)
    {
        TRACE_E("text == NULL");
        return FALSE;
    }

    DWORD err = ERROR_SUCCESS;

    if (textLen == -1)
        textLen = (int)wcslen(text);

    HGLOBAL hglbCopy = NOHANDLES(GlobalAlloc(GMEM_MOVEABLE | GMEM_DDESHARE, sizeof(wchar_t) * (textLen + 1)));
    if (hglbCopy != NULL)
    {
        wchar_t* lptstrCopy = (wchar_t*)HANDLES(GlobalLock(hglbCopy));
        if (lptstrCopy != NULL)
        {
            memcpy(lptstrCopy, text, sizeof(wchar_t) * textLen);
            lptstrCopy[textLen] = 0;
            HANDLES(GlobalUnlock(hglbCopy));

            BOOL taken;
            if (!CopyHTextToClipboardWEx(hglbCopy, textLen, &taken))
            {
                // feature 121: report it like the other failures (it returned FALSE before the echo,
                // also with showEcho - a clipboard another program held open failed in silence)
                err = GetLastError();
                if (err == ERROR_SUCCESS)
                    err = ERROR_GEN_FAILURE;
                if (!taken)
                    NOHANDLES(GlobalFree(hglbCopy)); // review NIT 4: not the clipboard's - it leaked
                SetLastError(err);
            }
        }
        else
            err = GetLastError();
    }
    else
        err = GetLastError();

    if (showEcho)
    {
        if (err != ERROR_SUCCESS)
            ShowClipboardCopyError(hEchoParent, err); // feature 121: the title without the menu's '&'
        else
            SalMessageBox(hEchoParent, LoadStrU8(IDS_TEXTCOPIED), LoadStrU8(IDS_INFOTITLE),
                          MB_OK | MB_ICONINFORMATION);
    }
    SetLastError(err); // feature 121: the caller can report the reason (a copy command's failure was silent)
    return err == ERROR_SUCCESS;
}

// ****************************************************************************

BOOL CopyTextToClipboardU8(const char* u8Text, int textLen, BOOL showEcho, HWND hEchoParent)
{
    if (u8Text == NULL)
    {
        TRACE_E("u8Text == NULL");
        return FALSE;
    }

    if (textLen == -1)
        textLen = (int)strlen(u8Text);

    if (textLen == 0)
        return CopyTextToClipboardW(L"", 0, showEcho, hEchoParent);

    // input is UTF-8 by contract (feature 063, contract C2); the probe is
    // WTF-8-aware (feature 066) so "copy name/path" places the true units of
    // a surrogate-bearing name on the clipboard; a not-yet-migrated caller
    // passing ANSI degrades to the legacy CP_ACP interpretation instead
    // of corrupting (the SalLegacyToU8Alloc tolerance model)
    BOOL ret = FALSE;
    DWORD err = ERROR_NOT_ENOUGH_MEMORY; // feature 121: the reason when nothing was copied
    int wideLen = SalU8ToW(u8Text, textLen, NULL, 0); // converted units + 1
    if (wideLen > 0)
    {
        wchar_t* wide = (wchar_t*)malloc(sizeof(wchar_t) * wideLen);
        if (wide != NULL)
        {
            if (SalU8ToW(u8Text, textLen, wide, wideLen) > 0)
            {
                ret = CopyTextToClipboardW(wide, wideLen - 1, showEcho, hEchoParent);
                err = GetLastError();
            }
            free(wide);
        }
        else
            TRACE_E(LOW_MEMORY);
    }
    else
    {
        wideLen = MultiByteToWideChar(CP_ACP, 0, u8Text, textLen, NULL, 0);
        if (wideLen > 0)
        {
            wchar_t* wide = (wchar_t*)malloc(sizeof(wchar_t) * wideLen);
            if (wide != NULL)
            {
                if (MultiByteToWideChar(CP_ACP, 0, u8Text, textLen, wide, wideLen) > 0)
                {
                    ret = CopyTextToClipboardW(wide, wideLen, showEcho, hEchoParent);
                    err = GetLastError();
                }
                free(wide);
            }
            else
                TRACE_E(LOW_MEMORY);
        }
        else
            TRACE_E("CopyTextToClipboardU8: text conversion failed");
    }
    SetLastError(ret ? ERROR_SUCCESS : err); // feature 121: kept over free() for CopyTextToClipboardU8Report
    return ret;
}

// ****************************************************************************

BOOL CopyTextToClipboardU8Report(HWND hParent, const char* u8Text, int textLen)
{
    BOOL ret = CopyTextToClipboardU8(u8Text, textLen);
    if (!ret)
        ShowClipboardCopyError(hParent, GetLastError());
    return ret;
}

BOOL CopyTextToClipboardWReport(HWND hParent, const wchar_t* text, int textLen)
{
    BOOL ret = CopyTextToClipboardW(text, textLen);
    if (!ret)
        ShowClipboardCopyError(hParent, GetLastError());
    return ret;
}

// ****************************************************************************

static BOOL CopyHTextToClipboardEx(HGLOBAL hGlobalText, int textLen, BOOL showEcho, HWND hEchoParent, BOOL* taken);

BOOL CopyTextToClipboard(const char* text, int textLen, BOOL showEcho, HWND hEchoParent)
{
    if (text == NULL)
    {
        TRACE_E("text == NULL");
        return FALSE;
    }

    DWORD err = ERROR_SUCCESS;

    if (textLen == -1)
        textLen = lstrlen(text);

    HGLOBAL hglbCopy = NOHANDLES(GlobalAlloc(GMEM_MOVEABLE | GMEM_DDESHARE, textLen + 1));
    if (hglbCopy != NULL)
    {
        char* lptstrCopy = (char*)HANDLES(GlobalLock(hglbCopy));
        if (lptstrCopy != NULL)
        {
            memcpy(lptstrCopy, text, textLen);
            lptstrCopy[textLen] = 0;
            HANDLES(GlobalUnlock(hglbCopy));
            BOOL taken;
            if (!CopyHTextToClipboardEx(hglbCopy, textLen, FALSE, NULL, &taken))
            {
                // feature 121: report it like the other failures (see CopyTextToClipboardW)
                err = GetLastError();
                if (err == ERROR_SUCCESS)
                    err = ERROR_GEN_FAILURE;
                if (!taken)
                    NOHANDLES(GlobalFree(hglbCopy)); // review NIT 4: not the clipboard's - it leaked
            }
        }
        else
            err = GetLastError();
    }
    else
        err = GetLastError();

    if (showEcho)
    {
        if (err != ERROR_SUCCESS)
            ShowClipboardCopyError(hEchoParent, err); // feature 121: the title without the menu's '&'
        else
            SalMessageBox(hEchoParent, LoadStrU8(IDS_TEXTCOPIED), LoadStrU8(IDS_INFOTITLE),
                          MB_OK | MB_ICONINFORMATION);
    }
    SetLastError(err); // feature 121: the caller can report the reason (a copy command's failure was silent)
    return err == ERROR_SUCCESS;
}

// ****************************************************************************

BOOL CopyHTextToClipboard(HGLOBAL hGlobalText, int textLen, BOOL showEcho, HWND hEchoParent)
{
    return CopyHTextToClipboardEx(hGlobalText, textLen, showEcho, hEchoParent, NULL);
}

// feature 121: '*taken' (optional) as in CopyHTextToClipboardWEx
static BOOL CopyHTextToClipboardEx(HGLOBAL hGlobalText, int textLen, BOOL showEcho, HWND hEchoParent, BOOL* taken)
{
    if (taken != NULL)
        *taken = FALSE;
    if (hGlobalText == NULL)
    {
        TRACE_E("hGlobalText == NULL");
        return FALSE;
    }

    DWORD err = ERROR_SUCCESS;

    if (OpenClipboard(NULL))
    {
        if (EmptyClipboard())
        {
            char* text = (char*)HANDLES(GlobalLock(hGlobalText));
            if (text != NULL)
            {
                if (textLen == -1)
                    textLen = lstrlen(text);
                err = AddUnicodeToClipboard(text, textLen); // store the text in Unicode first
                HANDLES(GlobalUnlock(hGlobalText));
            }
            else
                err = GetLastError();

            if (SetClipboardData(CF_TEXT, hGlobalText) == NULL) // then store the multibyte text
                err = GetLastError();
            else
            {
                // feature 121 (review NIT 2): the text is on the clipboard (Windows derives the other
                // format from it) - the failure of the extra format is not a failed copy, and a
                // FALSE now always means the caller still owns the block
                if (err != ERROR_SUCCESS)
                    TRACE_E("The second clipboard format could not be stored: " << err);
                err = ERROR_SUCCESS;
                if (taken != NULL)
                    *taken = TRUE;
            }
        }
        else
            err = GetLastError();
        CloseClipboard();

        IdleRefreshStates = TRUE;  // on the next idle force a check of the status variables
        IdleCheckClipboard = TRUE; // also let it check the clipboard
    }
    else
    {
        err = GetLastError();
        TRACE_E("OpenClipboard() has failed!");
    }

    if (showEcho)
    {
        if (err != ERROR_SUCCESS)
            ShowClipboardCopyError(hEchoParent, err); // feature 121: the title without the menu's '&'
        else
            SalMessageBox(hEchoParent, LoadStrU8(IDS_TEXTCOPIED), LoadStrU8(IDS_INFOTITLE),
                          MB_OK | MB_ICONINFORMATION);
    }
    SetLastError(err); // feature 121: the caller can report the reason (a copy command's failure was silent)
    return err == ERROR_SUCCESS;
}

//****************************************************************************
//
// Internal functions for retrieving column content
//

// initialized in the drawing routine before calling the callback
const CFileData* TransferFileData;
int TransferIsDir;
char TransferBuffer[TRANSFER_BUFFER_MAX];
int TransferLen;
DWORD TransferRowData;
CPluginDataInterfaceAbstract* TransferPluginDataIface;
DWORD TransferActCustomData;

int TransferAssocIndex;

void WINAPI InternalGetDosName()
{
    if (TransferFileData->DosName != NULL)
    {
        TransferLen = lstrlen(TransferFileData->DosName);
        CopyMemory(TransferBuffer, TransferFileData->DosName, TransferLen);
    }
    else
        TransferLen = 0;
}

void WINAPI InternalGetSize()
{
    if (TransferIsDir && !TransferFileData->SizeValid) // only directories without a known size
    {
        memmove(TransferBuffer, DirColumnStr, DirColumnStrLen);
        TransferLen = DirColumnStrLen;
    }
    else
    {
        switch (Configuration.SizeFormat)
        {
        case SIZE_FORMAT_BYTES:
        {
            TransferLen = NumberToStr2(TransferBuffer, TransferFileData->Size);
            break;
        }

        case SIZE_FORMAT_KB: // WARNING: the same code is elsewhere, search for this constant
        {
            PrintDiskSize(TransferBuffer, TransferFileData->Size, 3, TRUE); // UTF-8: the panel draws UTF-8 first (feature 464)
            TransferLen = (int)strlen(TransferBuffer);
            break;
        }

        case SIZE_FORMAT_MIXED:
        {
            PrintDiskSize(TransferBuffer, TransferFileData->Size, 0, TRUE); // UTF-8 (feature 464)
            TransferLen = (int)strlen(TransferBuffer);
            break;
        }
        }
    }
}

// helper globals for InternalGetType()
char* InternalGetTypeAux1;
char* InternalGetTypeAux2;
// worst-case UTF-8 name component + DWORD terminator (feature 031; the former
// MAX_PATH+4 size let a long multi-byte extension overwrite adjacent globals)
char InternalGetTypeAux3[SAL_FIND_NAME_U8 + 4]; // extension in lowercase, aligned to DWORDs
static_assert(sizeof(InternalGetTypeAux3) >= SAL_FIND_NAME_U8 + 4,
              "031: buffer must hold a worst-case UTF-8 name component");

void WINAPI InternalGetType()
{
    if (TransferIsDir) // we will have to handle directories differently
    {
        TransferLen = TransferIsDir == 1 ? FolderTypeNameLen : UpDirTypeNameLen;
        memcpy(TransferBuffer, TransferIsDir == 1 ? FolderTypeName : UpDirTypeName, TransferLen);
    }
    else
    {
        if (TransferAssocIndex == -2) // the extension lookup has not run yet
        {
            if (TransferFileData->Ext[0] != 0)
            {
                InternalGetTypeAux1 = InternalGetTypeAux3;
                InternalGetTypeAux2 = TransferFileData->Ext;
                // bounded: an over-long extension just misses the association
                // lookup and falls back to the common file type (feature 031)
                char* auxEnd = InternalGetTypeAux3 + sizeof(InternalGetTypeAux3) - sizeof(DWORD);
                while (InternalGetTypeAux1 < auxEnd && *InternalGetTypeAux2 != 0)
                    *InternalGetTypeAux1++ = LowerCase[*InternalGetTypeAux2++];
                *((DWORD*)InternalGetTypeAux1) = 0;
                if (!Associations.GetIndex(InternalGetTypeAux3, TransferAssocIndex))
                    TransferAssocIndex = -1; // not found
            }
            else
                TransferAssocIndex = -1; // without an extension -> cannot be in Associations
        }

        if (TransferAssocIndex == -1)
            GetCommonFileTypeStr(TransferBuffer, &TransferLen, TransferFileData->Ext);
        else
        {
            InternalGetTypeAux1 = Associations[TransferAssocIndex].Type;
            if (InternalGetTypeAux1 != NULL) // valid file type
            {
                TransferLen = (int)strlen(InternalGetTypeAux1);
                memcpy(TransferBuffer, InternalGetTypeAux1, TransferLen);
            }
            else
                GetCommonFileTypeStr(TransferBuffer, &TransferLen, TransferFileData->Ext);
        }
    }
}

// we can afford this optimization because we are not called from multiple threads simultaneously
static SYSTEMTIME InternalColumnST;
static FILETIME InternalColumnFT;

void WINAPI InternalGetDate()
{
    if ((TransferRowData & 0x00000001) == 0)
    {
        if (!FileTimeToLocalFileTime(&TransferFileData->LastWrite, &InternalColumnFT) ||
            !FileTimeToSystemTime(&InternalColumnFT, &InternalColumnST))
        {
            TransferLen = sprintf(TransferBuffer, LoadStrU8(IDS_INVALID_DATEORTIME));
            return;
        }
        TransferRowData |= 0x00000001;
    }
    TransferLen = SalGetDateFormatU8(LOCALE_USER_DEFAULT, DATE_SHORTDATE, &InternalColumnST, NULL, TransferBuffer, TRANSFER_BUFFER_MAX) - 1;
    if (TransferLen < 0)
        TransferLen = sprintf(TransferBuffer, "%u.%u.%u", InternalColumnST.wDay, InternalColumnST.wMonth, InternalColumnST.wYear);
}

void WINAPI InternalGetDateOnlyForDisk()
{
    if ((TransferRowData & 0x00000001) == 0)
    {
        if (!FileTimeToLocalFileTime(&TransferFileData->LastWrite, &InternalColumnFT) ||
            !FileTimeToSystemTime(&InternalColumnFT, &InternalColumnST))
        {
            TransferLen = sprintf(TransferBuffer, LoadStrU8(IDS_INVALID_DATEORTIME));
            return;
        }
        TransferRowData |= 0x00000001;
    }
    if (TransferIsDir == 2 /* UP-DIR */ &&
        InternalColumnST.wYear == 1602 && InternalColumnST.wMonth == 1 && InternalColumnST.wDay == 1 &&
        InternalColumnST.wHour == 0 && InternalColumnST.wMinute == 0 && InternalColumnST.wSecond == 0 &&
        InternalColumnST.wMilliseconds == 0)
    {
        TransferLen = 0;
        return;
    }
    TransferLen = SalGetDateFormatU8(LOCALE_USER_DEFAULT, DATE_SHORTDATE, &InternalColumnST, NULL, TransferBuffer, TRANSFER_BUFFER_MAX) - 1;
    if (TransferLen < 0)
        TransferLen = sprintf(TransferBuffer, "%u.%u.%u", InternalColumnST.wDay, InternalColumnST.wMonth, InternalColumnST.wYear);
}

void WINAPI InternalGetTime()
{
    if ((TransferRowData & 0x00000001) == 0)
    {
        if (!FileTimeToLocalFileTime(&TransferFileData->LastWrite, &InternalColumnFT) ||
            !FileTimeToSystemTime(&InternalColumnFT, &InternalColumnST))
        {
            TransferLen = sprintf(TransferBuffer, LoadStrU8(IDS_INVALID_DATEORTIME));
            return;
        }
        TransferRowData |= 0x00000001;
    }
    TransferLen = SalGetTimeFormatU8(LOCALE_USER_DEFAULT, 0, &InternalColumnST, NULL, TransferBuffer, TRANSFER_BUFFER_MAX) - 1;
    if (TransferLen < 0)
        TransferLen = sprintf(TransferBuffer, "%u:%02u:%02u", InternalColumnST.wHour, InternalColumnST.wMinute, InternalColumnST.wSecond);
}

void WINAPI InternalGetTimeOnlyForDisk()
{
    if ((TransferRowData & 0x00000001) == 0)
    {
        if (!FileTimeToLocalFileTime(&TransferFileData->LastWrite, &InternalColumnFT) ||
            !FileTimeToSystemTime(&InternalColumnFT, &InternalColumnST))
        {
            TransferLen = sprintf(TransferBuffer, LoadStrU8(IDS_INVALID_DATEORTIME));
            return;
        }
        TransferRowData |= 0x00000001;
    }
    if (TransferIsDir == 2 /* UP-DIR */ &&
        InternalColumnST.wYear == 1602 && InternalColumnST.wMonth == 1 && InternalColumnST.wDay == 1 &&
        InternalColumnST.wHour == 0 && InternalColumnST.wMinute == 0 && InternalColumnST.wSecond == 0 &&
        InternalColumnST.wMilliseconds == 0)
    {
        TransferLen = 0;
        return;
    }
    TransferLen = SalGetTimeFormatU8(LOCALE_USER_DEFAULT, 0, &InternalColumnST, NULL, TransferBuffer, TRANSFER_BUFFER_MAX) - 1;
    if (TransferLen < 0)
        TransferLen = sprintf(TransferBuffer, "%u:%02u:%02u", InternalColumnST.wHour, InternalColumnST.wMinute, InternalColumnST.wSecond);
}

void WINAPI InternalGetAttr()
{
    TransferLen = 0;
    // WARNING: if we want to display more attributes, we must rework GetAttrsString() and the DISPLAYED_ATTRIBUTES mask!!!
    if (TransferFileData->Attr & FILE_ATTRIBUTE_READONLY)
        TransferBuffer[TransferLen++] = 'R';
    if (TransferFileData->Attr & FILE_ATTRIBUTE_HIDDEN)
        TransferBuffer[TransferLen++] = 'H';
    if (TransferFileData->Attr & FILE_ATTRIBUTE_SYSTEM)
        TransferBuffer[TransferLen++] = 'S';
    if (TransferFileData->Attr & FILE_ATTRIBUTE_ARCHIVE)
        TransferBuffer[TransferLen++] = 'A';
    if (TransferFileData->Attr & FILE_ATTRIBUTE_TEMPORARY)
        TransferBuffer[TransferLen++] = 'T';
    if (TransferFileData->Attr & FILE_ATTRIBUTE_COMPRESSED)
        TransferBuffer[TransferLen++] = 'C';
    if (TransferFileData->Attr & FILE_ATTRIBUTE_ENCRYPTED)
        TransferBuffer[TransferLen++] = 'E';
    if (TransferFileData->Attr & FILE_ATTRIBUTE_OFFLINE)
        TransferBuffer[TransferLen++] = 'O';
}

void WINAPI InternalGetDescr()
{
    TransferLen = 0;
}

//****************************************************************************
//
// Internal function to obtain the index of simple icons for file systems with their own icons (pitFromPlugin)
//

int WINAPI InternalGetPluginIconIndex()
{
    return 0;
}

//*****************************************************************************
//
// CSalamanderView
//

CSalamanderView::CSalamanderView(CFilesWindow* panel) : OldColumns(10, 10)
{
    Panel = panel;
    Panel->GetPluginIconIndex = InternalGetPluginIconIndex;
}

DWORD
CSalamanderView::GetViewMode()
{
    // feature 454 (contract C1): TREE only for a disk tree - a plug-in sees Detailed otherwise
    if (Panel->ViewTemplate->Mode == VIEW_MODE_TREE && !Panel->IsTreeActive())
        return VIEW_MODE_DETAILED;
    return Panel->ViewTemplate->Mode;
}

void CSalamanderView::SetViewMode(DWORD viewMode, DWORD validFileData)
{
    if (viewMode == VIEW_MODE_TREE)
    {
        // feature 454 (FR-004, contract C1): a plug-in never switches a panel into the Tree view;
        // the current view stays (its columns are set up as asked). This runs only for a panel with
        // plug-in data (an archive or a plug-in FS), which never shows the tree (D2): template 0 there
        // means "Tree chosen" and the panel shows Detailed
        TRACE_I("CSalamanderView::SetViewMode(): VIEW_MODE_TREE is refused, the view stays");
        Panel->SelectViewTemplate(Panel->GetViewTemplateIndex() == 0 ? 2 : Panel->GetViewTemplateIndex(),
                                  FALSE, TRUE, validFileData);
        return;
    }
    if (Panel->ViewTemplate->Mode != viewMode)
    {
        int templateIndex;
        switch (viewMode)
        {
        case VIEW_MODE_BRIEF:
            templateIndex = 1;
            break;
        case VIEW_MODE_DETAILED:
            templateIndex = 2;
            break;
        case VIEW_MODE_ICONS:
            templateIndex = 3;
            break;
        case VIEW_MODE_THUMBNAILS:
            templateIndex = 4;
            break;
        case VIEW_MODE_TILES:
            templateIndex = 5;
            break;
        default:
            TRACE_E("Unknown viewMode=" << viewMode);
            templateIndex = 2;
            break;
        }
        Panel->SelectViewTemplate(templateIndex, FALSE, TRUE, validFileData);
    }
    else
        Panel->SelectViewTemplate(Panel->GetViewTemplateIndex(), FALSE, TRUE, validFileData);
}

void CSalamanderView::SetPluginSimpleIconCallback(FGetPluginIconIndex callback)
{
    Panel->GetPluginIconIndex = callback;
}

int CSalamanderView::GetColumnsCount()
{
    return Panel->Columns.Count;
}

BOOL CSalamanderView::OldPlugin()
{
    return Panel->PluginData.NotEmpty() && Panel->PluginData.GetBuiltForVersion() < 113;
}

// the texts of a standard column (UTF-8 since feature 546) in the code page; 'text' may hold two texts one
// after the other (Name + Ext), both are converted
static void ColumnTextToCodePage(char* text, int size)
{
    char src[COLUMN_NAME_MAX + COLUMN_DESCRIPTION_MAX]; // larger than any of the two texts
    if (size > _countof(src))
        return;
    memcpy(src, text, size);
    src[size - 1] = 0;
    const char* s = src;
    int used = 0;
    for (int part = 0; part < 2 && used < size - 1; part++)
    {
        int written = WideCharToMultiByte(CP_ACP, 0, CSalShownText(s).Text, -1, text + used, size - used - 1, NULL, NULL);
        if (written <= 0)
            break; // cannot be longer than in UTF-8
        used += written;
        s += strlen(s) + 1;
        if (s >= src + size || *s == 0)
            break;
    }
    text[used] = 0; // two nulls at the end
}

const CColumn*
CSalamanderView::GetColumn(int index)
{
    if (index < 0 || index >= Panel->Columns.Count)
        return NULL;
    if (!OldPlugin())
        return &Panel->Columns[index];
    // a plug-in built before interface 113 gets the names of the standard columns in the code page, as always
    while (OldColumns.Count > Panel->Columns.Count)
        OldColumns.Delete(OldColumns.Count - 1);
    for (int i = 0; i < Panel->Columns.Count; i++)
    {
        CColumn column = Panel->Columns[i];
        if (column.ID != COLUMN_ID_CUSTOM)
        {
            ColumnTextToCodePage(column.Name, _countof(column.Name));
            ColumnTextToCodePage(column.Description, _countof(column.Description));
        }
        if (i < OldColumns.Count)
            OldColumns[i] = column;
        else
            OldColumns.Add(column);
        if (!OldColumns.IsGood())
        {
            TRACE_E(LOW_MEMORY);
            OldColumns.ResetState();
            return &Panel->Columns[index];
        }
    }
    return &OldColumns[index];
}

BOOL CSalamanderView::InsertColumn(int index, const CColumn* column)
{
    int low = 1;
    if (Panel->Columns.Count > 1 && Panel->Columns[1].ID == COLUMN_ID_EXTENSION)
        low++; // must not let it wedge between Name and Ext
    if (index < low || index > Panel->Columns.Count)
    {
        TRACE_E("CSalamanderView::InsertColumn(): index=" << index << " is incorrect.");
        return FALSE;
    }
    if (column->ID != COLUMN_ID_CUSTOM)
    {
        TRACE_E("CSalamanderView::InsertColumn(): column->ID != COLUMN_ID_CUSTOM.");
        return FALSE;
    }
    Panel->Columns.Insert(index, *column);
    if (!Panel->Columns.IsGood())
    {
        TRACE_E("CSalamanderView::InsertColumn(): Columns.Insert() failed");
        Panel->Columns.ResetState();
        return FALSE;
    }
    return TRUE;
}

BOOL CSalamanderView::InsertStandardColumn(int index, DWORD id)
{
    int low = 1;
    if (Panel->Columns.Count > 1 && Panel->Columns[1].ID == COLUMN_ID_EXTENSION)
        low++; // must not let it wedge between Name and Ext
    if (index < low || index > Panel->Columns.Count ||
        index != 1 && id == COLUMN_ID_EXTENSION)
    {
        TRACE_E("CSalamanderView::InsertStandardColumn(): index=" << index << " is incorrect.");
        return FALSE;
    }
    if (id == COLUMN_ID_NAME || id == COLUMN_ID_CUSTOM)
    {
        TRACE_E("CSalamanderView::InsertStandardColumn(): column->ID == COLUMN_ID_CUSTOM or COLUMN_ID_NAME.");
        return FALSE;
    }

    CColumDataItem* item = NULL;
    int i;
    for (i = 0; i < STANDARD_COLUMNS_COUNT; i++)
    {
        if (GetStdColumn(i, FALSE)->ID == id) // found the requested standard column
        {
            item = GetStdColumn(i, FALSE);
            break;
        }
    }
    if (item != NULL)
    {
        CColumn column;
        column.CustomData = 0;
        SalCopyTextU8(column.Name, _countof(column.Name) - 1, LoadStrU8(item->NameResID));
        SalCopyTextU8(column.Description, _countof(column.Description) - 1, LoadStrU8(item->DescResID));
        column.GetText = item->GetText;
        column.SupportSorting = item->SupportSorting;
        column.LeftAlignment = item->LeftAlignment;
        column.ID = item->ID;
        CColumnConfig* colCfg = Panel->ViewTemplate->Columns;
        BOOL leftPanel = Panel == MainWindow->LeftPanel;
        column.Width = leftPanel ? colCfg[i].LeftWidth : colCfg[i].RightWidth;
        column.FixedWidth = leftPanel ? colCfg[i].LeftFixedWidth : colCfg[i].RightFixedWidth;
        column.MinWidth = 0; // dummy—will be overwritten when sizing HeaderLine

        Panel->Columns.Insert(index, column);
        if (!Panel->Columns.IsGood())
        {
            TRACE_E("CSalamanderView::InsertStandardColumn(): Columns.Insert() failed");
            Panel->Columns.ResetState();
            return FALSE;
        }
        return TRUE;
    }
    else
    {
        TRACE_E("CSalamanderView::InsertStandardColumn(): id=" << id << " is unknown.");
        return FALSE;
    }
}

BOOL CSalamanderView::SetColumnName(int index, const char* name, const char* description)
{
    if (index < 0 || index >= Panel->Columns.Count)
    {
        TRACE_E("CSalamanderView::SetColumnName(): index=" << index << " is out of columns array range.");
        return FALSE;
    }
    if (name == NULL || *name == 0 || description == NULL || *description == 0)
    {
        TRACE_E("CSalamanderView::SetColumnName(): name or description is NULL or empty string.");
        return FALSE;
    }
    if (index == 0 && !Panel->IsExtensionInSeparateColumn() && (Panel->ValidFileData & VALID_DATA_EXTENSION))
    { // check double (twice null-terminated) strings + the non-emptiness of the second one + and their copy
        const char* s = name + strlen(name) + 1;
        const char* beg = s;
        while (s < name + COLUMN_NAME_MAX && *s != 0)
            s++;
        if (s == name + COLUMN_NAME_MAX || beg == s)
        {
            TRACE_E("CSalamanderView::SetColumnName(): name is not double string (names of Name and Ext columns are expected) or second string is empty.");
            return FALSE;
        }
        const char* s2 = description + strlen(description) + 1;
        beg = s2;
        while (s2 < description + COLUMN_DESCRIPTION_MAX && *s2 != 0)
            s2++;
        if (s2 == description + COLUMN_DESCRIPTION_MAX || beg == s2)
        {
            TRACE_E("CSalamanderView::SetColumnName(): description is not double string (descriptions of Name and Ext columns are expected) or second string is empty.");
            return FALSE;
        }
        // copy the double strings
        int l = (int)(s - name);
        if (l >= COLUMN_NAME_MAX)
        {
            TRACE_E("CSalamanderView::SetColumnName(): name is too long! (index=" << index << ")");
            l = COLUMN_NAME_MAX - 1;
        }
        char* txt = Panel->Columns[index].Name;
        memcpy(txt, name, l);
        txt[l] = 0;
        l = (int)(s2 - description);
        if (l >= COLUMN_DESCRIPTION_MAX)
        {
            TRACE_E("CSalamanderView::SetColumnName(): desription is too long! (index=" << index << ")");
            l = COLUMN_DESCRIPTION_MAX - 1;
        }
        txt = Panel->Columns[index].Description;
        memcpy(txt, description, l);
        txt[l] = 0;
    }
    else
    {
        lstrcpyn(Panel->Columns[index].Name, name, COLUMN_NAME_MAX);
        lstrcpyn(Panel->Columns[index].Description, description, COLUMN_DESCRIPTION_MAX);
    }
    return TRUE;
}

BOOL CSalamanderView::DeleteColumn(int index)
{
    if (index < 0 || index >= Panel->Columns.Count)
    {
        TRACE_E("CSalamanderView::DeleteColumn(): index=" << index << " is out of columns array range.");
        return FALSE;
    }
    if (index == 0)
    {
        TRACE_E("CSalamanderView::DeleteColumn(): index=" << index << " Name column can't be deleted.");
        return FALSE;
    }
    Panel->Columns.Delete(index);
    if (!Panel->Columns.IsGood())
        Panel->Columns.ResetState(); // cannot fail; the array just was not shrunk
    return TRUE;
}

//*****************************************************************************
//
// CFileHistoryItem, CFileHistory
//
// Holds a list of files on which the user invoked View or Edit.
//

CFileHistoryItem::CFileHistoryItem(CFileHistoryItemTypeEnum type, DWORD handlerID, const char* fileName)
{
    Type = type;
    HandlerID = handlerID;
    FileName = DupStr(fileName);
    HIcon = NULL;
    if (FileName == NULL)
        return;

    // try to pull the icon from the system
    HIcon = GetFileOrPathIconAux(FileName, FALSE, FALSE);
}

CFileHistoryItem::~CFileHistoryItem()
{
    if (FileName != NULL)
        free(FileName);
    if (HIcon != NULL)
        HANDLES(DestroyIcon(HIcon));
}

BOOL CFileHistoryItem::Equal(CFileHistoryItemTypeEnum type, DWORD handlerID, const char* fileName)
{
    return (Type == type && HandlerID == handlerID && lstrcmp(FileName, fileName) == 0);
}

BOOL CFileHistoryItem::Execute()
{
    CALL_STACK_MESSAGE1("CFileHistoryItem::Execute()");
    CFilesWindow* panel = MainWindow->GetActivePanel();
    switch (Type)
    {
    case fhitView:
        panel->ViewFile(FileName, FALSE, HandlerID, -1, -1);
        break;
    case fhitEdit:
        panel->EditFile(FileName, HandlerID);
        break;
    case fhitOpen:
    {
        CSalHeapString buff; // feature 525: the whole name (one of MAX_PATH bytes or more overran the stack)
        if (!buff.Copy(FileName))
        {
            TRACE_E(LOW_MEMORY);
            break;
        }
        char* ptr = strrchr(buff.Get(), '\\');
        if (ptr != NULL)
        {
            *ptr = 0; // split the path into the path part and the file name
            HCURSOR hOldCur = SetCursor(LoadCursor(NULL, IDC_WAIT));
            MainWindow->SetDefaultDirectories(); // so the starting process inherits the correct current directories
            ExecuteAssociation(panel->GetListBoxHWND(), buff.Get(), ptr + 1);
            SetCursor(hOldCur);
        }
        break;
    }

    default:
        TRACE_E("Unknown Type=" << Type);
    }

    return TRUE;
}

//****************************************************************************
//
// A set of functions for opening associations using SalOpen.exe
//

BOOL SalOpenInit()
{
    // allocate shared space in pagefile.sys
    SalOpenFileMapping = HANDLES(CreateFileMapping(INVALID_HANDLE_VALUE, NULL, PAGE_READWRITE, 0, // FIXME_X64 are we passing x86/x64 incompatible data?
                                                   MAX_PATH + 200, NULL));
    if (SalOpenFileMapping != NULL)
    {
        SalOpenSharedMem = HANDLES(MapViewOfFile(SalOpenFileMapping, FILE_MAP_WRITE, 0, 0, 0)); // FIXME_X64 are we passing x86/x64 incompatible data?
        if (SalOpenSharedMem == NULL)
            TRACE_E("Unable to allocate shared memory (map view of file) for SalOpen.");
        else
            return TRUE;
    }
    else
        TRACE_E("Unable to allocate shared memory (create file mapping) for SalOpen.");
    return FALSE;
}

BOOL SalOpenExecute(HWND hWindow, const char* fileName)
{
    CALL_STACK_MESSAGE2("SalOpenExecute(, %s)", fileName);

    // initialization required for launching SalOpen
    static BOOL initCalled = FALSE;
    if (!initCalled)
    {
        initCalled = TRUE;
        SalOpenInit();
    }

    if (SalOpenSharedMem != NULL)
    {
        // feature 525: salopen.exe works with MAX_PATH buffers - a longer name is opened by the caller's
        // other way, never cut (another file could be opened)
        if (strlen(fileName) >= MAX_PATH)
        {
            TRACE_I("SalOpenExecute(): too long file name for salopen.exe");
            return FALSE;
        }
        strcpy((char*)SalOpenSharedMem, fileName);

        // feature 520: the program's folder as UTF-8 and the wide launch - the code-page pair gave
        // '?' for an install folder outside the code page and salopen.exe never started
        char cmdline[SAL_MODULE_PATH_U8 + 100];
        cmdline[0] = '"';
        if (!SalGetModuleDirU8(NULL, cmdline + 1, SAL_MODULE_PATH_U8))
            return FALSE;
        if (!SalPathAppend(cmdline + 1, "utils\\salopen.exe", SAL_MODULE_PATH_U8))
            return FALSE;
        char add[100];
        RECT r;
        MultiMonGetClipRectByWindow(GetTopVisibleParent(hWindow), &r, NULL);
        sprintf(add, "\" %u %Iu %u", GetCurrentProcessId(), (DWORD_PTR)SalOpenFileMapping, (DWORD)MAKELPARAM(r.left, r.top));
        if (strlen(cmdline) + strlen(add) >= sizeof(cmdline))
            return FALSE;
        strcat(cmdline, add);

        // start the salopen.exe process
        STARTUPINFOA si;
        memset(&si, 0, sizeof(si));
        si.cb = sizeof(si);
        PROCESS_INFORMATION pi;
        {
            CALL_STACK_MESSAGE1("SalOpenExecute::create-process");
            if (!SalCreateProcess(NULL, cmdline, NULL, NULL, FALSE,
                                  CREATE_DEFAULT_ERROR_MODE | NORMAL_PRIORITY_CLASS,
                                  NULL, NULL, &si, &pi))
            {
                DWORD err = GetLastError();
                TRACE_E("SalOpenExecute failed: \"" << cmdline << "\", " << GetErrorText(err));
                return FALSE;
            }
            else
            {
                { // when waiting, DDE associations (.html, .h, .cpp, etc.) do not work
                    //          CALL_STACK_MESSAGE1("SalOpenExecute::wait-for-process");
                    //          WaitForSingleObject(pi.hProcess, INFINITE);
                }
                HANDLES(CloseHandle(pi.hProcess));
                HANDLES(CloseHandle(pi.hThread));
            }
        }

        return TRUE;
    }
    return FALSE;
}

void ReleaseSalOpen()
{
    if (SalOpenSharedMem != NULL)
        HANDLES(UnmapViewOfFile(SalOpenSharedMem));
    if (SalOpenFileMapping != NULL)
        HANDLES(CloseHandle(SalOpenFileMapping));
    SalOpenSharedMem = NULL;
    SalOpenFileMapping = NULL;
}

BOOL IsFileURLPath(const char* path)
{
    if (path == NULL)
        return FALSE;
    // skip whitespaces at the beginning of the string
    const char* s = path;
    while (*s != 0 && *s <= ' ')
        s++;
    // find the FS name
    const char* name = s;
    while (*s != 0 && *s != ':' && s - name < 4)
        s++;
    return *s == ':' && s - name == 4 && StrNICmp(name, "file", 4) == 0;
}

BOOL IsPluginFSPath(char* path, char* fsName, char** userPart)
{
    return IsPluginFSPath((const char*)path, fsName, (const char**)userPart);
}

BOOL IsPluginFSPath(const char* path, char* fsName, const char** userPart)
{
    CALL_STACK_MESSAGE2("IsPluginFSPath(%s, ,)", path);

    if (path == NULL)
        return FALSE;
    const char* start = path;
    // skip whitespaces at the beginning of the string
    while (*start >= 1 && *start <= ' ')
        start++;
    // find the FS name
    const char* name = start;
    while (LowerCase[*name] >= 'a' && LowerCase[*name] <= 'z' ||
           *name >= '0' && *name <= '9' || *name == '_' || *name == '-' || *name == '+')
        name++;
    // test whether the FS name meets all conditions (a ':' follows and length >= 2 characters)
    if (*name == ':' && name - start >= 2 && name - start < MAX_PATH)
    {
        // copy the FS name
        if (fsName != NULL)
        {
            memmove(fsName, start, name - start);
            fsName[name - start] = 0;
        }
        // pointer into 'path' to the first character of the plugin-defined path (after the first ':')
        if (userPart != NULL)
            *userPart = name + 1;
        return TRUE;
    }
    else
        return FALSE;
}

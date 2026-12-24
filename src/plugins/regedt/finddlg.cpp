// SPDX-FileCopyrightText: 2023 Open Salamander Authors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "precomp.h"

LPWSTR PatternHistory[MAX_HISTORY_ENTRIES];
LPWSTR LookInHistory[MAX_HISTORY_ENTRIES];

#ifdef _DEBUG
// statistics of value type frequency
DWORD TypeStat[12];
#endif

//*********************************************************************************
//
// CStatusBar
//

CStatusBar::CStatusBar()
{
    CALL_STACK_MESSAGE_NONE
    //  CALL_STACK_MESSAGE1("CStatusBar::CStatusBar()");
    *Text = L'\0';
    BaseLen = 0;
    Dirty = 0;
    Width = 0;
    TextWidth = 0;
    Height = 0;
    HBitmap = NULL;
    BitmapDark = FALSE;
}

CStatusBar::~CStatusBar()
{
    CALL_STACK_MESSAGE_NONE
    //  CALL_STACK_MESSAGE1("CStatusBar::~CStatusBar()");
    if (HBitmap != NULL)
        DeleteObject(HBitmap);
}

// feature 512 (F-28): the 044 status bar look of the core's status bars in Dark - the face, the
// part edge (ThemeDrawEdge BDR_SUNKENOUTER: COLOR_3DDKSHADOW top / left, COLOR_3DLIGHT bottom /
// right) and the size grip's diagonal COLOR_3DLIGHT / COLOR_BTNSHADOW line pairs
// (ThemeStatusBarSubclassProc); this bar is the plug-in's own window, which the core's status
// bar theming does not reach
static void PaintDarkStatusBarFrame(HDC dc, int width, int height)
{
    RECT r = {0, 0, width, height};
    FillRect(dc, &r, SG->GetThemeSysColorBrush(COLOR_BTNFACE));
    RECT line = {0, 0, width, 1};
    FillRect(dc, &line, SG->GetThemeSysColorBrush(COLOR_3DDKSHADOW)); // top
    line = {0, 0, 1, height};
    FillRect(dc, &line, SG->GetThemeSysColorBrush(COLOR_3DDKSHADOW)); // left
    line = {0, height - 1, width, height};
    FillRect(dc, &line, SG->GetThemeSysColorBrush(COLOR_3DLIGHT)); // bottom
    line = {width - 1, 0, width, height};
    FillRect(dc, &line, SG->GetThemeSysColorBrush(COLOR_3DLIGHT)); // right
    HPEN penLight = CreatePen(PS_SOLID, 1, SG->GetThemeSysColor(COLOR_3DLIGHT));
    HPEN penDark = CreatePen(PS_SOLID, 1, SG->GetThemeSysColor(COLOR_BTNSHADOW));
    if (penLight != NULL && penDark != NULL)
    {
        HPEN hOldPen = (HPEN)SelectObject(dc, penLight);
        int x = width - 1;
        int y = height - 1;
        for (int o = 4; o <= 12; o += 4)
        {
            SelectObject(dc, penLight);
            MoveToEx(dc, x - o - 1, y, NULL);
            LineTo(dc, x + 1, y - o - 2);
            SelectObject(dc, penDark);
            MoveToEx(dc, x - o, y, NULL);
            LineTo(dc, x + 1, y - o - 1);
        }
        SelectObject(dc, hOldPen);
    }
    if (penLight != NULL)
        DeleteObject(penLight);
    if (penDark != NULL)
        DeleteObject(penDark);
}

void CStatusBar::AllocateBitmap()
{
    CALL_STACK_MESSAGE1("CStatusBar::AllocateBitmap()");
    HDC screenDC = GetDC(HWindow);
    if (screenDC != NULL)
    {
        if (HBitmap != NULL)
            DeleteObject(HBitmap);
        HBitmap = (HBITMAP)CreateCompatibleBitmap(screenDC, Width, Height);
        // pre-draw the frame and sizing grip into the bitmap
        HDC dc = CreateCompatibleDC(screenDC);
        if (dc)
        {
            HBITMAP oldBmp = (HBITMAP)SelectObject(dc, HBitmap);
            RECT r;
            SetRect(&r, 0, 0, Width, Height);

            BitmapDark = SG->IsDarkThemeActive();
            if (BitmapDark)
                PaintDarkStatusBarFrame(dc, Width, Height); // feature 512 (F-28)
            else
            {
                DrawEdge(dc, &r, BDR_SUNKENOUTER, BF_RECT);

                r.top++;
                r.bottom--;
                r.left = TextWidth;
                r.right--;

                DrawFrameControl(dc, &r, DFC_SCROLL, DFCS_SCROLLSIZEGRIP);
                HPEN pen = CreatePen(PS_SOLID, 0, GetSysColor(COLOR_BTNFACE));
                HPEN oldPen = (HPEN)SelectObject(dc, pen);
                MoveToEx(dc, r.left + 2, r.bottom, NULL);
                LineTo(dc, r.right, r.bottom);
                LineTo(dc, r.right, r.bottom - GetSystemMetrics(SM_CYVSCROLL) + 3);
                SelectObject(dc, oldPen);
                DeleteObject(pen);
            }

            SelectObject(dc, oldBmp);
            DeleteDC(dc);
        }
        ReleaseDC(HWindow, screenDC);
    }
}

void CStatusBar::SetBase(LPCWSTR text, BOOL updateInIdle)
{
    CALL_STACK_MESSAGE_NONE
    //  CALL_STACK_MESSAGE2("CStatusBar::SetBase(, %d)", updateInIdle);
    Section.Enter();
    lstrcpynW(Text, text, MAX_FULL_KEYNAME + 50);
    BaseLen = (int)wcslen(Text);
    // do not wait for a repaint
    if (!Dirty)
    {
        if (updateInIdle)
            UpdateInIdle = TRUE;
        else
        {
            Dirty = TRUE;
            RECT r;
            SetRect(&r, 1, 1, TextWidth, Height - 1);
            InvalidateRect(HWindow, &r, FALSE);
            PostMessage(HWindow, WM_PAINT, 0, 0);
        }
    }
    Section.Leave();
}

void CStatusBar::Set(LPCWSTR text, BOOL updateInIdle)
{
    CALL_STACK_MESSAGE_NONE
    //  CALL_STACK_MESSAGE2("CStatusBar::Set(, %d)", updateInIdle);
    Section.Enter();
    lstrcpynW(Text + BaseLen, text, MAX_FULL_KEYNAME + 49 - BaseLen);
    // do not wait for a repaint
    if (!Dirty)
    {
        if (updateInIdle)
            UpdateInIdle = TRUE;
        else
        {
            Dirty = TRUE;
            RECT r;
            SetRect(&r, 1, 1, TextWidth, Height - 1);
            InvalidateRect(HWindow, &r, FALSE);
            PostMessage(HWindow, WM_PAINT, 0, 0);
        }
    }
    Section.Leave();
}

void CStatusBar::OnEnterIdle()
{
    CALL_STACK_MESSAGE_NONE
    //  CALL_STACK_MESSAGE1("CStatusBar::OnEnterIdle()");
    Section.Enter();
    // should we perform the update while idle?
    if (UpdateInIdle)
    {
        UpdateInIdle = FALSE;
        // do not wait for a repaint
        if (!Dirty)
        {
            Dirty = TRUE;
            RECT r;
            SetRect(&r, 1, 1, TextWidth, Height - 1);
            InvalidateRect(HWindow, &r, FALSE);
            PostMessage(HWindow, WM_PAINT, 0, 0);
        }
    }
    Section.Leave();
}

LRESULT
CStatusBar::WindowProc(UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    CALL_STACK_MESSAGE4("CStatusBar::WindowProc(0x%X, 0x%IX, 0x%IX)", uMsg, wParam,
                        lParam);
    switch (uMsg)
    {
    case WM_SIZE:
    {
        Width = LOWORD(lParam);
        TextWidth = Width - GetSystemMetrics(SM_CXHSCROLL) + 1;
        Height = HIWORD(lParam);
        AllocateBitmap();
        return 0;
    }

    case WM_NCHITTEST:
    {
        RECT r;
        POINT pt;
        pt.x = TextWidth;
        pt.y = 0; //Height - GetSystemMetrics(SM_CYVSCROLL);
        ClientToScreen(HWindow, &pt);
        ;
        r.left = pt.x;
        r.top = pt.y;
        pt.x = Width;
        pt.y = Height;
        ClientToScreen(HWindow, &pt);
        ;
        r.right = pt.x;
        r.bottom = pt.y;

        pt.x = LOWORD(lParam);
        pt.y = HIWORD(lParam);
        if (PtInRect(&r, pt))
            return HTBOTTOMRIGHT;
        break;
    }

    case WM_ERASEBKGND:
    {
        return TRUE;
    }

    case WM_PAINT:
    {
        // feature 512 (F-28): a bitmap drawn for the other theme is drawn again for this one
        if (HBitmap != NULL && BitmapDark != SG->IsDarkThemeActive())
            AllocateBitmap();
        PAINTSTRUCT ps;
        BeginPaint(HWindow, &ps);
        if (HBitmap)
        {
            HDC dc = CreateCompatibleDC(ps.hdc);
            if (dc)
            {
                HBITMAP oldBmp = (HBITMAP)SelectObject(dc, HBitmap);

                HFONT oldFont = (HFONT)SelectObject(dc, EnvFont);
                SetTextColor(dc, SG->GetThemeSysColor(COLOR_BTNTEXT)); // feature 512 (F-28)
                SetBkColor(dc, SG->GetThemeSysColor(COLOR_BTNFACE));

                Section.Enter();
                RECT r;
                SetRect(&r, 1, 1, TextWidth, Height - 1);
                ExtTextOutW(dc, 2, (r.top + r.bottom - EnvFontHeight) / 2, ETO_OPAQUE | ETO_CLIPPED, &r, Text, (UINT)wcslen(Text), NULL);
                Dirty = FALSE;
                Section.Leave();

                SelectObject(dc, oldFont);

                BitBlt(ps.hdc, 0, 0, Width, Height, dc, 0, 0, SRCCOPY);
                SelectObject(dc, oldBmp);
                DeleteDC(dc);
            }
        }

        EndPaint(HWindow, &ps);

        return 0;
    }
    }
    return CWindow::WindowProc(uMsg, wParam, lParam);
}

//*********************************************************************************
//
// CFoundFilesData
//

LPCWSTR Bin2ASCIIW = L"0123456789abcdef";

void PrintHexValueW(unsigned char* data, int size, LPWSTR buffer, int bufSize)
{
    CALL_STACK_MESSAGE_NONE
    //  CALL_STACK_MESSAGE3("PrintHexValueW(, %d, , %d)", size, bufSize);
    int i;
    for (i = 0; i < min(size, (bufSize) / 3); i++)
    {
        buffer[i * 3] = Bin2ASCIIW[data[i] >> 4];
        buffer[i * 3 + 1] = Bin2ASCIIW[data[i] & 0x0F];
        if (i + 1 < min(size, (bufSize) / 3))
            buffer[i * 3 + 2] = L' ';
    }
    if (i != size)
    {
        // if it does not fit, append an ellipsis
        wcscpy(buffer + bufSize - 4, L"...");
    }
    else
        buffer[i * 3 - 1] = L'\0';
}

CFoundFilesData::CFoundFilesData(LPWSTR name, int root, LPWSTR key, DWORD type,
                                 DWORD size, unsigned char* data,
                                 FILETIME time, BOOL isDir)
{
    CALL_STACK_MESSAGE_NONE
    //  CALL_STACK_MESSAGE5("CFoundFilesData::CFoundFilesData(, %d, , 0x%X, 0x%X, , , "
    //                      "%d)", root, type, size, isDir);
    Name = DupStr(*name == L'\0' ? LoadStrW(IDS_DEFAULTVALUE) : name);
    // feature 528: the root key and the key - with MAX_KEYNAME a deep key was left out and the item said
    // it was found in the root key
    WCHAR path[MAX_FULL_KEYNAME];
    KeyPathAppend(wcscpy(path, PredefinedHKeys[root].KeyName), key, MAX_FULL_KEYNAME);
    Path = DupStr(path);
    Type = type;
    Size = size;
    Data = NULL;
    Allocated = 0;
    Time = time;
    IsDir = isDir;
    Default = *name == L'\0' ? 1 : 0;

    if (!IsDir && data)
    {
        // adjust the data for display
        switch (type)
        {
        case REG_MULTI_SZ:
        {
            // the strings separated by spaces; the NULs at the end are the end (feature 189)
            size = 2 * SalMultiSzToLine((WCHAR*)data, size / 2);
            // keep going
        }
        case REG_EXPAND_SZ:
        case REG_SZ:
        {
            // feature 189: always a terminated copy - a text stored without its terminator (or a
            // list with one NUL, whose NUL the old loop dropped) was read past the end of the copy
            DWORD units = min(size / 2, MAX_DATASIZE);
            if (units > 0)
            {
                WCHAR* copy = (WCHAR*)malloc((units + 1) * sizeof(WCHAR));
                if (copy != NULL)
                {
                    memcpy(copy, data, units * sizeof(WCHAR));
                    copy[units] = L'\0';
                    if (units < size / 2) // cut (units == MAX_DATASIZE): "..." after a whole character
                    {
                        DWORD keep = units - 4;
                        if (keep > 0 && IS_HIGH_SURROGATE(copy[keep - 1]))
                            keep--;
                        wcscpy(copy + keep, L"...");
                    }
                    Allocated = 1;
                    Data = (DWORD_PTR)copy;
                }
            }
            break;
        }

        // feature 192: a number is read only from a value that has its bytes - a shorter one was
        // read past its data (the 0-byte buffer of a key whose values are empty); shown only for
        // the exact size anyway (GetText)
        case REG_QWORD:
            if (size >= 8)
            {
                Allocated = 1;
                Data = (DWORD_PTR)malloc(8);
                if (Data != 0)
                    memcpy((void*)Data, data, 8);
            }
            break;

        case REG_DWORD:
            Data = size >= 4 ? *(LPDWORD)data : 0;
            break;

        case REG_DWORD_BIG_ENDIAN:
            Data = size >= 4 ? (DWORD)data[3] | (data[2] << 8) | (data[1] << 16) | (data[0] << 24) : 0;
            break;

        default:
            if (size > 0)
            {
                Allocated = 1;
                int hexsize = (unsigned char)min(size * 3 - 1, MAX_DATASIZE) + 1;
                Data = (DWORD_PTR)malloc(hexsize * 2);
                PrintHexValueW(data, size, (LPWSTR)Data, hexsize);
            }
        }
    }
}

/*
CFoundFilesData::CFoundFilesData(CFoundFilesData & orig)
{
  Name = orig.Name;
  Path = orig.Path;
  Type = orig.Type;
  Size = orig.Size;
  Data = orig.Data;
  Allocated = orig.Allocated;
  Time = orig.Time;
  IsDir = orig.IsDir;
  orig.Name = NULL;
  orig.Path = NULL;
  orig.Data = 0;
  orig.Data = NULL;
}
*/

/*
BOOL 
|CFoundFilesData::Set(const char * name, const char * volume, const char * path,
                     QWORD size, FILETIME time, DWORD attributes, BOOL isDir)
{
  if ((Name = SG->DupStr(name)) == NULL) return FALSE;
  if ((Volume = SG->DupStr(volume)) == NULL) return FALSE;
  if ((Path = SG->DupStr(path)) == NULL) return FALSE;
  Size = size;
  Time = time;
  Attributes = attributes;
  IsDir = isDir;
  return TRUE;
}
*/

LPWSTR
CFoundFilesData::GetText(int i, LPWSTR buffer)
{
    CALL_STACK_MESSAGE_NONE
    //  CALL_STACK_MESSAGE2("CFoundFilesData::GetText(%d, )", i);
    char buf[100];
    static wchar_t emptyBuffer[] = L"";
    LPWSTR ret = emptyBuffer; //"?";
    switch (i)
    {
    case CI_NAME:
        ret = Name;
        break;
    case CI_PATH:
        ret = Path;
        break;

    case CI_SIZE:
    {
        if (IsDir)
        {
            wcscpy_s(buffer, 100, KeyTextW); // the wide original: KeyText is UTF-8 (feature 124)
            ret = buffer;
        }
        else
        {
            SG->NumberToStr(buf, CQuadWord().Set(Size, 0));
            U8ToWStr(buffer, 100, buf); // the core's number text is UTF-8 (the group separator may not be ASCII)
            ret = buffer;
        }
        break;
    }

    case CI_DATE:
    {
        SYSTEMTIME st;
        FileTimeToSystemTime(&Time, &st);
        SalPrintfW(buffer, 100, L"%u.%u.%u", st.wDay, st.wMonth, st.wYear);
        ret = buffer;
        break;
    }

    case CI_TIME:
    {
        SYSTEMTIME st;
        FileTimeToSystemTime(&Time, &st);
        SalPrintfW(buffer, 100, L"%u:%02u:%02u", st.wHour, st.wMinute, st.wSecond);
        ret = buffer;
        break;
    }

    case CI_TYPE:
    {
        if (!IsDir)
        {
            // if it is a value, output its type
            switch (Type)
            {
            case REG_BINARY:
                StrToWStr(buffer, 100, Str_REG_BINARY);
                break;
            case REG_DWORD:
                StrToWStr(buffer, 100, Str_REG_DWORD);
                break;
            case REG_DWORD_BIG_ENDIAN:
                StrToWStr(buffer, 100, Str_REG_DWORD_BIG_ENDIAN);
                break;
            case REG_QWORD:
                StrToWStr(buffer, 100, Str_REG_QWORD);
                break;
            case REG_EXPAND_SZ:
                StrToWStr(buffer, 100, Str_REG_EXPAND_SZ);
                break;
            case REG_LINK:
                StrToWStr(buffer, 100, Str_REG_LINK);
                break;
            case REG_MULTI_SZ:
                StrToWStr(buffer, 100, Str_REG_MULTI_SZ);
                break;
            case REG_NONE:
                StrToWStr(buffer, 100, Str_REG_NONE);
                break;
            case REG_RESOURCE_LIST:
                StrToWStr(buffer, 100, Str_REG_RESOURCE_LIST);
                break;
            case REG_SZ:
                StrToWStr(buffer, 100, Str_REG_SZ);
                break;
            case REG_FULL_RESOURCE_DESCRIPTOR:
                StrToWStr(buffer, 100, Str_REG_FULL_RESOURCE_DESCRIPTOR);
                break;
            case REG_RESOURCE_REQUIREMENTS_LIST:
                StrToWStr(buffer, 100, Str_REG_RESOURCE_REQUIREMENTS_LIST);
                break;
            default:
                TRACE_E("unknown value type");
                wcscpy(buffer, L"?");
            }
            ret = buffer;
        }
        break;
    }

    case CI_DATA:
    {
        if (!IsDir)
        {
            if (Size > 0)
            {
                switch (Type)
                {
                case REG_MULTI_SZ:
                case REG_EXPAND_SZ:
                case REG_SZ:
                    if (Data)
                        ret = (LPWSTR)Data;
                    break;

                case REG_DWORD_BIG_ENDIAN:
                case REG_DWORD:
                    if (Size == 4)
                    {
                        SalPrintfW(buffer, 100, L"0x%08x (%u)", Data, Data);
                        ret = buffer;
                    }
                    break;

                case REG_QWORD:
                    if (Size == 8)
                    {
                        SalPrintfW(buffer, 100, L"0x%016I64x (%I64u)", *(LPQWORD)Data, *(LPQWORD)Data);
                        ret = buffer;
                    }
                    break;

                default:
                    if (Data)
                        ret = (LPWSTR)Data;
                }
            }
        }
        break;
    }
    }

    return ret;
}

//*********************************************************************************
//
// CFoundFilesListView
//

CFoundFilesListView::CFoundFilesListView(CFindDialog* searchDialog)
    : Data(100, 100)
{
    CALL_STACK_MESSAGE_NONE
    //  CALL_STACK_MESSAGE1("CFoundFilesListView::CFoundFilesListView()");
    SearchDialog = searchDialog;
    SortState = SalFindSortNone(); // feature 407: the search order
}

CFoundFilesListView::~CFoundFilesListView()
{
    CALL_STACK_MESSAGE_NONE
    //  CALL_STACK_MESSAGE1("CFoundFilesListView::~CFoundFilesListView()");
}

void CFoundFilesListView::StoreItemsState()
{
    CALL_STACK_MESSAGE_NONE
    //  CALL_STACK_MESSAGE1("CFoundFilesListView::StoreItemsState()");
    int count = GetCount();
    int i;
    for (i = 0; i < count; i++)
        Data[i]->State = ListView_GetItemState(HWindow, i, LVIS_FOCUSED | LVIS_SELECTED);
}

void CFoundFilesListView::RestoreItemsState()
{
    CALL_STACK_MESSAGE_NONE
    //  CALL_STACK_MESSAGE1("CFoundFilesListView::RestoreItemsState()");
    int count = GetCount();
    int i;
    for (i = 0; i < count; i++)
        ListView_SetItemState(HWindow, i, Data[i]->State, LVIS_FOCUSED | LVIS_SELECTED);
}

int CFoundFilesListView::CompareFunc(CFoundFilesData* f1, CFoundFilesData* f2, int sortBy, BOOL descending)
{
    CALL_STACK_MESSAGE_NONE
    //  CALL_STACK_MESSAGE2("CFoundFilesListView::CompareFunc(, , %d)", sortBy);
    int res;
    int next = 0, sortByIndex;
    static int sortKeys[] = {CI_NAME, CI_PATH, CI_TYPE, CI_TIME, CI_SIZE};
    switch (sortBy)
    {
    case CI_NAME:
        next = 0;
        break;
    case CI_PATH:
        next = 1;
        break;
    case CI_TYPE:
        next = 2;
        break;
    case CI_DATE:
        next = 3;
        break;
    case CI_TIME:
        next = 3;
        break;
    case CI_SIZE:
        next = 4;
        break;
    }
    sortByIndex = next;
    do
    {
        switch (sortKeys[next])
        {
        case CI_NAME:
        {
            if (f1->IsDir == f2->IsDir)
            {
                res = CompareStringW(LOCALE_USER_DEFAULT, NORM_IGNORECASE, f1->Name, -1, f2->Name, -1) - 2;
                if (res == 0)
                    res = CompareStringW(LOCALE_USER_DEFAULT, 0, f1->Name, -1, f2->Name, -1) - 2;
            }
            else
                res = f1->IsDir ? -1 : 1;
            break;
        }

        case CI_PATH:
        {
            res = CompareStringW(LOCALE_USER_DEFAULT, NORM_IGNORECASE, f1->Path, -1, f2->Path, -1) - 2;
            if (res == 0)
                res = CompareStringW(LOCALE_USER_DEFAULT, 0, f1->Path, -1, f2->Path, -1) - 2;
            break;
        }

        case CI_TYPE:
        {
            if (f1->IsDir == f2->IsDir)
            {
                if (f1->IsDir)
                    res = 0;
                else
                {
                    if (f1->Type < f2->Type)
                        res = -1;
                    else
                    {
                        if (f1->Type == f2->Type)
                            res = 0;
                        else
                            res = 1;
                    }
                }
            }
            else
                res = f1->IsDir ? -1 : 1;
            break;
        }

        case CI_SIZE:
        {
            if (f1->IsDir == f2->IsDir)
            {
                if (f1->IsDir)
                    res = 0;
                else
                {
                    if (f1->Size < f2->Size)
                        res = -1;
                    else
                    {
                        if (f1->Size == f2->Size)
                            res = 0;
                        else
                            res = 1;
                    }
                }
            }
            else
                res = f1->IsDir ? -1 : 1;

            break;
        }

        case CI_TIME:
        {
            if (f1->IsDir == f2->IsDir)
                res = CompareFileTime(&f1->Time, &f2->Time);
            else
                res = f1->IsDir ? -1 : 1;
            break;
        }
        }
        if (next == sortByIndex)
        {
            if (sortBy != 0)
                next = 0;
            else
                next = 1;
        }
        else if (next + 1 != sortByIndex)
            next++;
        else
            next += 2;
    } while (res == 0 && next <= 4);

    // feature 407: descending reverses the order; keys stay before values where the ascending
    // order groups them (every column but Path)
    return SalFindSortGroupedDirected(res, f1->IsDir != f2->IsDir, sortBy != CI_PATH, descending != FALSE);
}

void CFoundFilesListView::QuickSort(int left, int right, int sortBy, BOOL descending)
{
    CALL_STACK_MESSAGE_NONE

LABEL_QuickSort:

    //  CALL_STACK_MESSAGE4("CFoundFilesListView::QuickSort(%d, %d, %d)", left,
    //                      right, sortBy);  // Petr: call stack too slow
    int i = left, j = right;
    CFoundFilesData* pivot = Data[(i + j) / 2];

    do
    {
        while (CompareFunc(Data[i], pivot, sortBy, descending) < 0 && i < right)
            i++;
        while (CompareFunc(pivot, Data[j], sortBy, descending) < 0 && j > left)
            j--;

        if (i <= j)
        {
            CFoundFilesData* swap = Data[i];
            Data[i] = Data[j];
            Data[j] = swap;
            i++;
            j--;
        }
    } while (i <= j);

    // the following "nice" code was replaced with one that saves a lot of stack (maximum log(N) recursion depth)
    //  if (left < j) QuickSort(left, j, sortBy, descending);
    //  if (i < right) QuickSort(i, right, sortBy, descending);

    if (left < j)
    {
        if (i < right)
        {
            if (j - left < right - i) // both "halves" must be sorted, so recurse into the smaller one and handle the other via "goto"
            {
                QuickSort(left, j, sortBy, descending);
                left = i;
                goto LABEL_QuickSort;
            }
            else
            {
                QuickSort(i, right, sortBy, descending);
                right = j;
                goto LABEL_QuickSort;
            }
        }
        else
        {
            right = j;
            goto LABEL_QuickSort;
        }
    }
    else
    {
        if (i < right)
        {
            left = i;
            goto LABEL_QuickSort;
        }
    }
}

void CFoundFilesListView::SortItems(int sortBy)
{
    CALL_STACK_MESSAGE2("CFoundFilesListView::SortItems(%d)", sortBy);
    HCURSOR hCursor = SetCursor(LoadCursor(NULL, IDC_WAIT));
    DataCriticalSection.Enter();

    // if we have any items in the data that are not in the list view, transfer them
    SearchDialog->UpdateListViewItems();

    if (Data.Count > 0) // feature 407: an empty list remembers nothing
    {
        // feature 407: the same column again reverses the order, another column starts ascending
        SortState = SalFindSortNext(SortState, sortBy, true);

        // save the state of the selected and focused items
        StoreItemsState();

        // sort the array according to the requested criterion
        QuickSort(0, Data.Count - 1, sortBy, SortState.Descending);

        RestoreItemsState();
        int focusIndex = ListView_GetNextItem(HWindow, -1, LVNI_FOCUSED);
        if (focusIndex != -1)
            ListView_EnsureVisible(HWindow, focusIndex, FALSE);
        ListView_RedrawItems(HWindow, 0, Data.Count - 1);
        UpdateSortArrows();
        UpdateWindow(HWindow);
    }

    DataCriticalSection.Leave();
    SetCursor(hCursor);
}

void CFoundFilesListView::ResetSort()
{
    SortState = SalFindSortNone();
    UpdateSortArrows();
}

void CFoundFilesListView::UpdateSortArrows()
{
    HWND header = ListView_GetHeader(HWindow);
    if (header == NULL)
        return;
    int count = (int)SendMessageW(header, HDM_GETITEMCOUNT, 0, 0);
    for (int i = 0; i < count; i++)
    {
        HDITEMW item;
        ZeroMemory(&item, sizeof(item));
        item.mask = HDI_FORMAT; // the format only: no text crosses here
        if (!SendMessageW(header, HDM_GETITEMW, i, (LPARAM)&item))
            continue;
        int fmt = SalFindSortHeaderFormat(item.fmt, i, SortState);
        if (fmt != item.fmt)
        {
            item.fmt = fmt;
            SendMessageW(header, HDM_SETITEMW, i, (LPARAM)&item);
        }
    }
}

CFoundFilesData*
CFoundFilesListView::At(int index)
{
    CALL_STACK_MESSAGE_NONE
    //  CALL_STACK_MESSAGE2("CFoundFilesListView::At(%d)", index);  // Petr: call stack too slow
    CFoundFilesData* ptr;
    DataCriticalSection.Enter();
    ptr = Data[index];
    DataCriticalSection.Leave();
    return ptr;
}

void CFoundFilesListView::DestroyMembers()
{
    CALL_STACK_MESSAGE_NONE
    //  CALL_STACK_MESSAGE1("CFoundFilesListView::DestroyMembers()");
    //  DataCriticalSection.Enter();
    Data.DestroyMembers();
    //  DataCriticalSection.Leave();
}

int CFoundFilesListView::GetCount()
{
    CALL_STACK_MESSAGE_NONE
    //  CALL_STACK_MESSAGE1("CFoundFilesListView::GetCount()");
    int count;
    DataCriticalSection.Enter();
    count = Data.Count;
    DataCriticalSection.Leave();
    return count;
}

int CFoundFilesListView::Add(CFoundFilesData* item)
{
    CALL_STACK_MESSAGE_NONE
    //  CALL_STACK_MESSAGE1("CFoundFilesListView::Add()"); // Petr: call stack too slow
    int index;
    DataCriticalSection.Enter();
    index = Data.Add(item);
    DataCriticalSection.Leave();
    return index;
}

BOOL CFoundFilesListView::IsGood()
{
    CALL_STACK_MESSAGE_NONE
    //  CALL_STACK_MESSAGE1("CFoundFilesListView::IsGood()");
    BOOL isGood;
    DataCriticalSection.Enter();
    isGood = Data.IsGood();
    DataCriticalSection.Leave();
    return isGood;
}

BOOL CFoundFilesListView::InitColumns()
{
    CALL_STACK_MESSAGE_NONE
    //  CALL_STACK_MESSAGE1("CFoundFilesListView::InitColumns()");

    LV_COLUMN lvc;
    int header[] = {IDS_NAME_COLUMN, IDS_TYPE_COLUMN, IDS_DATA_COLUMN, IDS_PATH_COLUMN,
                    IDS_SIZE_COLUMN, IDS_DATE_COLUMN, IDS_TIME_COLUMN};

    lvc.mask = LVCF_FMT | LVCF_TEXT | LVCF_SUBITEM;
    lvc.fmt = LVCFMT_LEFT;
    int i;
    for (i = 0; i < 7; i++) // create the columns
    {
        lvc.pszText = (LPSTR)LoadStrU8(header[i]);
        lvc.iSubItem = i;
        if (SalListViewInsertColumnU8(HWindow, i, &lvc) == -1)
            return FALSE;
    }

    RECT r;
    GetClientRect(HWindow, &r);
    DWORD cx = r.right - r.left + (1 ? -1 : 1);
    ListView_SetColumnWidth(HWindow, CI_TIME, ListView_GetStringWidth(HWindow, "00:00:00") + 20);
    ListView_SetColumnWidth(HWindow, CI_DATE, ListView_GetStringWidth(HWindow, "00.00.0000") + 20);
    ListView_SetColumnWidth(HWindow, CI_SIZE, ListView_GetStringWidth(HWindow, "000000") + 20);
    ListView_SetColumnWidth(HWindow, CI_PATH, ListView_GetStringWidth(HWindow, "X") * 16 + 20);
    ListView_SetColumnWidth(HWindow, CI_TYPE, ListView_GetStringWidth(HWindow, "EXPAND_SZ") + 20);
    ListView_SetColumnWidth(HWindow, CI_NAME, 20 + ListView_GetStringWidth(HWindow, "X") * 8 + 20);
    cx -= ListView_GetColumnWidth(HWindow, CI_NAME) + ListView_GetColumnWidth(HWindow, CI_TYPE) +
          ListView_GetColumnWidth(HWindow, CI_PATH) // + ListView_GetColumnWidth(HWindow, CI_SIZE) +
          //ListView_GetColumnWidth(HWindow, CI_DATE) + ListView_GetColumnWidth(HWindow, CI_TIME)
          //+ ListView_GetColumnWidth(HWindow, CI_ATTRIBUTES)
          + GetSystemMetrics(SM_CXHSCROLL) - 1;
    ListView_SetColumnWidth(HWindow, CI_DATA, cx);
    ListView_SetImageList(HWindow, ImageList, LVSIL_SMALL);

    return TRUE;
}

void CFoundFilesListView::GetContextMenuPos(POINT* p)
{
    CALL_STACK_MESSAGE1("CFoundFilesListView::GetContextMenuPos()");
    if (ListView_GetItemCount(HWindow) == 0)
    {
        p->x = 0;
        p->y = 0;
        ClientToScreen(HWindow, p);
        return;
    }
    int focIndex = ListView_GetNextItem(HWindow, -1, LVNI_FOCUSED);
    if (focIndex != -1)
    {
        if ((ListView_GetItemState(HWindow, focIndex, LVNI_SELECTED) & LVNI_SELECTED) == 0)
            focIndex = ListView_GetNextItem(HWindow, -1, LVNI_SELECTED);
    }
    RECT cr;
    GetClientRect(HWindow, &cr);
    RECT r;
    ListView_GetItemRect(HWindow, 0, &r, LVIR_LABEL);
    p->x = r.left;
    if (p->x < 0)
        p->x = 0;
    if (focIndex != -1)
        ListView_GetItemRect(HWindow, focIndex, &r, LVIR_BOUNDS);
    if (focIndex == -1 || r.bottom < 0 || r.bottom > cr.bottom)
        r.bottom = 0;
    p->y = r.bottom;
    ClientToScreen(HWindow, p);
}

LRESULT
CFoundFilesListView::WindowProc(UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    SLOW_CALL_STACK_MESSAGE4("CFoundFilesListView::WindowProc(0x%X, 0x%IX, 0x%IX)", uMsg, wParam, lParam);
    switch (uMsg)
    {
    case WM_GETDLGCODE:
    {
        if (lParam != NULL)
        {
            // if it is Enter, we want to process it
            MSG* msg = (LPMSG)lParam;
            if (msg->message == WM_KEYDOWN && msg->wParam == VK_RETURN)
                return DLGC_WANTMESSAGE;
        }
        return DLGC_WANTCHARS | DLGC_WANTARROWS;
    }

    case WM_MOUSEACTIVATE:
    {
        // if Find is inactive and the user wants to drag and drop
        // one of the items, Find must not pop up
        return MA_NOACTIVATE;
    }

    case WM_SETFOCUS:
    {
        SendMessage(GetParent(HWindow), WM_USER_BUTTONS, 0, 1);
        break;
    }

    case WM_KILLFOCUS:
    {
        HWND next = (HWND)wParam;
        BOOL nextIsButton;
        if (next != NULL)
        {
            char className[30];
            WORD wl = LOWORD(GetWindowLong(next, GWL_STYLE)); // jen BS_...
            nextIsButton = (GetClassName(next, className, 30) != 0 &&
                            SG->StrICmp(className, "BUTTON") == 0 &&
                            (wl == BS_PUSHBUTTON || wl == BS_DEFPUSHBUTTON));
        }
        else
            nextIsButton = FALSE;
        SendMessage(GetParent(HWindow), WM_USER_BUTTONS, nextIsButton ? wParam : 0, 0);
        break;
    }
    }
    return CWindow::WindowProc(uMsg, wParam, lParam);
}

/*
//******************************************************************************
//
// CComboboxEdit
//

CComboboxEdit::CComboboxEdit()
 : CWindow(ooAllocated)
{
    SelStart = 0;
    SelEnd = -1;
}

LRESULT
CComboboxEdit::WindowProc(UINT uMsg, WPARAM wParam, LPARAM lParam)
{
  CALL_STACK_MESSAGE4("CComboboxEdit::WindowProc(0x%X, 0x%IX, 0x%IX)", uMsg, wParam, lParam);
  switch (uMsg)
  {
    case WM_KILLFOCUS:
    {
      SendMessage(HWindow, EM_GETSEL, (WPARAM)&SelStart, (LPARAM)&SelEnd);
      break;
    }

    case EM_REPLACESEL:
    {
      LRESULT res = CWindow::WindowProc(uMsg, wParam, lParam);
      SendMessage(HWindow, EM_GETSEL, (WPARAM)&SelStart, (LPARAM)&SelEnd);
      return res;
    }
  }
  return CWindow::WindowProc(uMsg, wParam, lParam);
}

void
CComboboxEdit::GetSel(DWORD *start, DWORD *end)
{
  if (GetFocus() == HWindow)
    SendMessage(HWindow, EM_GETSEL, (WPARAM)start, (LPARAM)end);
  else
  {
    *start = SelStart;
    *end = SelEnd;
  }
}

void
CComboboxEdit::ReplaceText(const char *text)
{
  // we have to revive the selection because the dumb combobox forgot it
  SendMessage(HWindow, EM_SETSEL, SelStart, SelEnd);
  SalSendTextU8(HWindow, EM_REPLACESEL, TRUE, text);
}

  */

//*********************************************************************************
//
// CFindThread
//

BOOL CFindThread::TestTime(FILETIME& ft)
{
    CALL_STACK_MESSAGE_NONE
    //  CALL_STACK_MESSAGE1("CFindThread::TestTime()");  // Petr: call stack too slow

    if (!UseMinTime && !UseMaxTime)
        return TRUE;

    SYSTEMTIME st;
    FileTimeToSystemTime(&ft, &st);
    if (UseMinTime)
    {
        if (st.wYear < MinTime.wYear ||
            st.wYear == MinTime.wYear &&
                (st.wMonth < MinTime.wMonth ||
                 st.wMonth == MinTime.wMonth &&
                     (st.wDay < MinTime.wDay ||
                      st.wDay == MinTime.wDay &&
                          (st.wHour < MinTime.wHour ||
                           st.wHour == MinTime.wHour &&
                               (st.wMinute < MinTime.wMinute ||
                                st.wMinute == MinTime.wMinute &&
                                    (st.wSecond < MinTime.wSecond))))))
        {
            return FALSE;
        }
    }
    if (UseMaxTime)
    {
        if (st.wYear > MaxTime.wYear ||
            st.wYear == MaxTime.wYear &&
                (st.wMonth > MaxTime.wMonth ||
                 st.wMonth == MaxTime.wMonth &&
                     (st.wDay > MaxTime.wDay ||
                      st.wDay == MaxTime.wDay &&
                          (st.wHour > MaxTime.wHour ||
                           st.wHour == MaxTime.wHour &&
                               (st.wMinute > MaxTime.wMinute ||
                                st.wMinute == MaxTime.wMinute &&
                                    (st.wSecond > MaxTime.wSecond))))))
        {
            return FALSE;
        }
    }

    return TRUE;
}

BOOL CFindThread::Test(char* text, int len, BOOL name, DWORD type)
{
    CALL_STACK_MESSAGE_NONE
    //  CALL_STACK_MESSAGE4("CFindThread::Test(, %d, %d, 0x%X)", len, name, type);
    // an empty string is contained in every string
    if (PatternALen == 0 && PatternWLen == 0)
        return TRUE;

    if (RegExp)
    {
        // translate the string to ASCII
        if (name || type == REG_SZ || type == REG_EXPAND_SZ || type == REG_MULTI_SZ)
        {
            if (!name)
            {
                // the text without the NULs at its end, however many there are (feature 189: a
                // fixed 2 or 4 bytes cut the last letter of a text or list stored with fewer)
                int units = max(0, len) / 2;
                while (units > 0 && ((LPWSTR)text)[units - 1] == L'\0')
                    units--;
                len = units * 2;
            }

            len /= 2;

            if (len > 0)
            {
                // feature 278: the space and the searched length are the code-page bytes, not the
                // units (with a multi-byte code page the conversion failed and stale bytes were
                // searched, or the end of the text never was); a failed conversion is no match
                int bytes = SalRegFindTextToCodePage((LPWSTR)text, len, CP_ACP, NULL, 0);
                if (bytes < 0)
                    return FALSE;
                if (!AsciiBuffer.Reserve(bytes))
                {
                    TRACE_E("LOW_MEMORY");
                    return FALSE;
                }
                if (SalRegFindTextToCodePage((LPWSTR)text, len, CP_ACP, AsciiBuffer.Get(), AsciiBuffer.GetSize()) != bytes)
                    return FALSE;
                len = bytes;
                text = AsciiBuffer.Get();
            }
        }

        // parse individual lines and test the regexp
        char* start;
        char* end = text;
        do
        {
            start = end;

            while (end < text + len && *end != '\n' && *end != '\r' && *end != '\0')
                end++;

            // test the line
            SalRegExp->SetLine(start, end);
            int pos = 0;
            do
            {
                int matchLen;
                if ((pos = SalRegExp->SearchForward(pos, matchLen)) != -1)
                {
                    // feature 257: the characters around the match are the line's ('pos' counts
                    // from the line; they were read from the start of the value)
                    if (!WholeWords || SalRegFindWholeWordInLine(start, (int)(end - start), pos, matchLen))
                        return TRUE;
                    pos++; // try a little further; maybe it will work
                }
                else
                    break;
            } while (pos < end - start);

            // for CRLF we must skip two characters
            if (end + 1 < text + len && end[0] == '\r' && end[1] == '\n')
                end++;

            // move to the start of the next line
            end++;
        } while (end < text + len);
    }
    else
    {
        if (name)
        {
            // we search the name only against the Unicode pattern; in a hex
            // search the Unicode pattern is the same as ASCII
            int pos = 0;
            do
            {
                if ((pos = BMForPatternW->SearchForward(text, len, pos)) != -1)
                {
                    if (!WholeWords ||
                        (pos < 2 || iswspace(*(LPWSTR)(text + pos - 2))) &&
                            (pos + PatternWLen > len - 2 || iswspace(*(LPWSTR)(text + pos + PatternWLen))))
                        return TRUE;
                    pos += 2; // try a little further; maybe it will work
                }
                else
                    break;
            } while (pos <= len - PatternWLen);
        }
        else
        {
            switch (type)
            {
            case REG_MULTI_SZ:
            case REG_EXPAND_SZ:
            case REG_SZ:
            {
                // we search SZ only against the Unicode pattern; in a hex
                // search the Unicode pattern is the same as ASCII
                int pos = 0;
                do
                {
                    if ((pos = BMForPatternW->SearchForward(text, len, pos)) != -1)
                    {
                        if (!WholeWords ||
                            (pos < 2 || iswspace(*(LPWSTR)(text + pos - 2))) &&
                                (pos + PatternWLen > len - 2 || iswspace(*(LPWSTR)(text + pos + PatternWLen))))
                            return TRUE;
                        pos += 2; // try a little further; maybe it will work
                    }
                    else
                        break;
                } while (pos <= len - PatternWLen);
                break;
            }

            case REG_DWORD_BIG_ENDIAN:
                // compare numbers with their numeric value (feature 192: a value shorter than the
                // number was compared with the bytes after it - an empty one with the heap's)
                if (UseNumber && len == 4) // (only the exact size: a longer one is shown as invalid)
                    return (DWORD)(text[3] | (text[2] << 8) | (text[1] << 16) | (text[0] << 24)) == Number;
                break;

            case REG_DWORD:
                // compare numbers with their numeric value
                if (UseNumber && len == 4)
                    return *(LPDWORD)text == Number;
                break;

            case REG_QWORD:
                // compare numbers with their numeric value
                if (UseNumber && len == 8)
                    return *(LPQWORD)text == Number;
                break;

            default:
            {
                // in binary values we try to match both the Unicode and ASCII pattern
                int pos = 0;
                do
                {
                    if ((pos = BMForPatternW->SearchForward(text, len, pos)) != -1)
                    {
                        if (!WholeWords ||
                            (pos < 2 || iswspace(*(LPWSTR)(text + pos - 2))) &&
                                (pos + PatternWLen > len - 2 || iswspace(*(LPWSTR)(text + pos + PatternWLen))))
                            return TRUE;
                        pos += 2; // try a little further; maybe it will work
                    }
                    else
                        break;
                } while (pos <= len - PatternWLen);

                if (BMForPatternA != BMForPatternW)
                {
                    // also try the ASCII pattern
                    do
                    {
                        if ((pos = BMForPatternA->SearchForward(text, len, pos)) != -1)
                        {
                            if (!WholeWords ||
                                (pos == 0 || isspace(text[pos - 1])) &&
                                    (pos + PatternALen == len || isspace(text[pos + PatternALen])))
                                return TRUE;
                            pos++; // try a little further; maybe it will work
                        }
                        else
                            break;
                    } while (pos <= len - PatternALen);
                }
                break;
            }
            }
        }
    }
    return FALSE;
}

BOOL CFindThread::ScanKeyAux(int root, LPWSTR key, BOOL& skip, BOOL& skipAllErrors,
                             LPWSTR nameBuffer, TIndirectArray<WCHAR>& stack, CRegWalkChain& walk)
{
    CALL_STACK_MESSAGE_NONE
    //  CALL_STACK_MESSAGE4("CFindThread::ScanKeyAux(%d, , %d, %d, , )", root, skip,
    //                           skipAllErrors);
    // status text
    if ((int)(GetTickCount() - NextStatusUpdate) > 0)
    {
        FindDialog->StatusBar->Set(key);
        NextStatusUpdate = GetTickCount() + 1;
    }

    // check for cancellation by the user
    if (WaitForSingleObject(CancelEvent, 0) == WAIT_OBJECT_0)
        return skip = FALSE;

    HKEY hKey; // currently searched key

    // open the key being searched
    if (!SafeOpenKey(root, key, KEY_READ, hKey, IDS_SEARCHERROR, &skip, &skipAllErrors))
        return FALSE;

    // feature 391: the key was opened by name, which follows a registry link - a link to a searched
    // key, to a key above it, or a cycle of links would search the same tree again and again (the
    // results repeated ~28 times until Windows stopped following links); such a key is not searched
    // (silently: what it holds is already being searched). The level is left on every return below
    CRegWalkLevel walkLevel(walk);
    if (!WalkStarted)
    {
        WalkStarted = TRUE;
        if (!RegWalkEnterTop(walk, hKey, root, key))
        {
            skip = FALSE;
            RegCloseKey(hKey);
            return Error(IDS_LOWMEM);
        }
    }
    else
    {
        while (1)
        {
            BOOL leadsBack;
            int err = RegWalkEnter(walk, hKey, NULL, leadsBack);
            if (err == ERROR_SUCCESS)
            {
                if (!leadsBack)
                    break;
                RegCloseKey(hKey);
                return TRUE; // not searched, no message
            }
            if (!RegOperationError(err, IDS_OPEN, IDS_SEARCHERROR, root, key, &skip, &skipAllErrors))
            {
                RegCloseKey(hKey);
                return FALSE; // not searched (fails closed); Retry reads the identity again
            }
        }
    }

    // test the values
    FILETIME time, localFileTime;
    DWORD maxData;
    void* data = NULL;

    // load the maximum data size and time of the key
    if (!SafeQueryInfoKey(hKey, root, key, NULL, &maxData, &time, IDS_SEARCHERROR, skip, skipAllErrors))
    {
        RegCloseKey(hKey);
        return FALSE;
    }
    FileTimeToLocalFileTime(&time, &localFileTime);

    if (LookAtData)
    {
        // MS sometimes returns half the size (observed on MULTI_SZ in
        // the key HKEY_LOCAL_MACHINE\SYSTEM\ControlSet002\Services\NetBT\Linkage
        maxData *= 2;
        data = malloc(maxData);
        if (!data)
        {
            skip = FALSE;
            RegCloseKey(hKey);
            return Error(IDS_LOWMEM);
        }
    }

    DWORD index = 0;
    LPWSTR name = nameBuffer;
    DWORD type, size;
    BOOL noMore = TRUE;
    BOOL someFileSkipped = FALSE;

    if ((LookAtValues || LookAtData) && TestTime(localFileTime))
    {
        while (SafeEnumValue(hKey, root, key, index, name, type, data, size = maxData,
                             IDS_SEARCHERROR, skip, skipAllErrors, noMore) ||
               skip)
        {
            if (!skip)
            {
                if ((LookAtValues && Test((LPSTR)name, (int)wcslen(name) * 2, TRUE, 0) ||
                     LookAtData && Test((LPSTR)data, size, FALSE, type)))
                {
#ifdef _DEBUG
                    // statistics of value type frequency
                    if (type >= 0 && type < 12) // Petr: I have a value on my machine with type==0x397e7d0 (HKEY_CURRENT_USER\Software\Microsoft\Internet Explorer\Explorer Bars\{32683183-48a0-441b-a342-7c2a440a9478}\BarSize)
                        TypeStat[type]++;
#endif

                    // add the item to the list view

                    CFoundFilesData* fd =
                        new CFoundFilesData(name,
                                            root, key, type, size, (unsigned char*)data,
                                            localFileTime, FALSE);
                    if (!fd || FindDialog->List->Add(fd) == ULONG_MAX)
                    {
                        if (fd)
                            delete fd;
                        if (data)
                            free(data);
                        skip = FALSE;
                        RegCloseKey(hKey);
                        return Error(IDS_LOWMEM);
                    }
                    // every 100 added items ask the list view to repaint
                    if (FindDialog->FoundVisibleCount + 100 < FindDialog->List->GetCount())
                        PostMessage(FindDialog->HWindow, WM_USER_ADDFILE, 0, 0);
                }
            }
            else
                skip = FALSE;

            // check for cancellation by the user
            if (WaitForSingleObject(CancelEvent, 0) == WAIT_OBJECT_0)
            {
                if (data)
                    free(data);
                RegCloseKey(hKey);
                return skip = FALSE;
            }
        }
    }

    if (data)
        free(data);

    if (!noMore)
    {
        RegCloseKey(hKey);
        return FALSE;
    }

    // recursively search the subkeys as well

    // first enumerate all keys onto the stack
    int len = (int)wcslen(key);
    int maxSubkey = MAX_KEYNAME - len - 2;
    index = 0;
    int top = stack.Count; // remember the pointer to the top of the stack
    while (SafeEnumKey(hKey, root, key, index, name, &time,
                       IDS_SEARCHERROR, skip, skipAllErrors, noMore) ||
           skip)
    {
        if (!skip)
        {
            int nameLen = (int)wcslen(name);
            if (nameLen > maxSubkey)
            {
                if (skipAllErrors)
                {
                    someFileSkipped = TRUE;
                    continue;
                }

                char nameA[3 * MAX_KEYNAME]; // UTF-8 name shown in the error dialog
                WStrToU8(nameA, sizeof(nameA), name);

                int res = SG->DialogError(GetParent(), BUTTONS_SKIPCANCEL, nameA, LoadStrU8(IDS_LONGNAME), LoadStrU8(IDS_SEARCHERROR));
                switch (res)
                {
                case DIALOG_SKIPALL:
                    skipAllErrors = TRUE;
                case DIALOG_SKIP:
                    continue;

                default:
                    skip = FALSE;
                    RegCloseKey(hKey);
                    return FALSE; // DIALOG_CANCEL
                }
            }

            FileTimeToLocalFileTime(&time, &localFileTime);
            if (LookAtKeys && TestTime(localFileTime) && Test((LPSTR)name, (int)wcslen(name) * 2, TRUE, 0))
            {
                // add the key to the result
                CFoundFilesData* fd =
                    new CFoundFilesData(name, root, key, 0, 0, NULL, localFileTime, TRUE);
                if (!fd || FindDialog->List->Add(fd) == ULONG_MAX)
                {
                    if (fd)
                        delete fd;
                    skip = FALSE;
                    RegCloseKey(hKey);
                    return Error(IDS_LOWMEM);
                }
                // every 100 added items ask the list view to repaint
                if (FindDialog->FoundVisibleCount + 100 < FindDialog->List->GetCount())
                    PostMessage(FindDialog->HWindow, WM_USER_ADDFILE, 0, 0);
            }

            if (IncludeSubkeys)
            {
                LPWSTR ptr = new WCHAR[nameLen + 1];
                if (!ptr || stack.Add(ptr) == ULONG_MAX)
                {
                    if (ptr)
                        delete[] ptr;
                    skip = FALSE;
                    RegCloseKey(hKey);
                    return Error(IDS_LOWMEM);
                }
                wcscpy(ptr, name);
            }
        }
        else
            skip = FALSE;

        // check for cancellation by the user
        if (WaitForSingleObject(CancelEvent, 0) == WAIT_OBJECT_0)
        {
            RegCloseKey(hKey);
            return skip = FALSE;
        }
    }

    if (!noMore)
    {
        RegCloseKey(hKey);
        return FALSE;
    }

    LPWSTR subkey = key + len;
    if (len > 0)
        *subkey++ = L'\\';

    // search the keys stored on the stack
    int i;
    for (i = stack.Count - 1; i >= top; i--)
    {
        wcscpy(subkey, stack[i]);

        if (!ScanKeyAux(root, key, skip, skipAllErrors, nameBuffer, stack, walk))
        {
            if (!skip)
            {
                RegCloseKey(hKey);
                return FALSE;
            }
        }
        stack.Delete(i);
    }

    if (len > 0)
        *--subkey = L'\0';

    RegCloseKey(hKey);

    return TRUE;
}

BOOL CFindThread::ScanKey(int root, LPWSTR key, BOOL& skip, BOOL& skipAllErrors,
                          LPWSTR nameBuffer, TIndirectArray<WCHAR>& stack)
{
    CALL_STACK_MESSAGE_NONE
    //  CALL_STACK_MESSAGE4("CFindThread::ScanKey(%d, , %d, %d, , )", root, skip,
    //                      skipAllErrors);
    WCHAR base[50 + MAX_PREDEF_KEYNAME];
    SalPrintfW(base, 50, LoadStrW(IDS_SEARCHING), PredefinedHKeys[root].KeyName);
    FindDialog->StatusBar->SetBase(base);
    CRegWalkChain walk; // feature 391: one per searched starting key
    WalkStarted = FALSE;
    return ScanKeyAux(root, key, skip, skipAllErrors, nameBuffer, stack, walk);
}

BOOL CFindThread::ScanRegistry(BOOL& skipAllErrors)
{
    CALL_STACK_MESSAGE2("CFindThread::ScanRegistry(%d)", skipAllErrors);
    BOOL skip = FALSE;
    WCHAR keyBuffer[MAX_KEYNAME];
    WCHAR nameBuffer[MAX_KEYNAME];
    TIndirectArray<WCHAR> stack(100, 100);
    int i = 0;
    while (PredefinedHKeys[i].HKey != NULL)
    {
        if (RegQueryInfoKeyW(PredefinedHKeys[i].HKey, NULL, NULL, NULL, NULL, NULL, NULL,
                             NULL, NULL, NULL, NULL, NULL) == ERROR_SUCCESS)
        {
            *keyBuffer = L'\0';
            if (!ScanKey(i, keyBuffer, skip, skipAllErrors, nameBuffer, stack) && !skip)
                return FALSE;
        }
        i++;
    }
    return TRUE;
}

BOOL CFindThread::Init()
{
    CALL_STACK_MESSAGE1("CFindThread::Init()");
    if (PatternALen || PatternWLen)
    {
        // initialize the search objects
        WORD flags = SASF_FORWARD | (CaseSensitive ? SASF_CASESENSITIVE : 0);
        if (RegExp)
        {
            SalRegExp = SG->AllocSalamanderREGEXPSearchData();
            if (!SalRegExp)
                return Error(IDS_LOWMEM);

            if (!SalRegExp->Set(PatternA, flags))
            {
                char err[SAL_SHORTTEXT_U8];
                if (SalRegExp->GetLastErrorTextU8(err, _countof(err)))
                {
                    // feature 131: the text is an insert, not the printf format (a '%' in it was
                    // read as a directive), and it is shown alone: Error() adds the system's text
                    // for GetLastError(), which has nothing to do with a regular expression
                    HWND parent = GetParent();
                    SetLastError(ERROR_SUCCESS);
                    Error(parent, "%s", err);
                }
                return FALSE;
            }
        }
        else
        {
            BMForPatternA = SG->AllocSalamanderBMSearchData();
            if (!BMForPatternA)
                return Error(IDS_LOWMEM);

            BMForPatternA->Set(PatternA, PatternALen, flags);
            if (!BMForPatternA->IsGood())
                return Error(IDS_LOWMEM);

            if (PatternALen == PatternWLen)
                BMForPatternW = BMForPatternA;
            else
            {
                BMForPatternW = SG->AllocSalamanderBMSearchData();
                if (!BMForPatternW)
                    return Error(IDS_LOWMEM);

                BMForPatternW->Set(PatternW, PatternWLen, flags);
                if (!BMForPatternW->IsGood())
                    return Error(IDS_LOWMEM);
            }
        }
    }
    NextStatusUpdate = GetTickCount();
    return TRUE;
}

unsigned
CFindThread::Body()
{
    CALL_STACK_MESSAGE1("CFindThread::Body()");
    Sleep(50); // until Petr removes the bug in auxtools

    PARENT(FindDialog->HWindow);
    TRACE_I("Starting search for files");

#ifdef _DEBUG
    // statistics of value type frequency
    int i;
    for (i = 0; i < 12; i++)
        TypeStat[i] = 0;
#endif

    if (Init())
    {
        TIndirectArray<WCHAR> stack(100, 100);
        BOOL skipAllErrors = FALSE;
        int root;
        LPWSTR key;
        int j;
        for (j = 0; j < LookIn.Count; j++)
        {
            if (!RemoveFSNameFromPath(LookIn[j]))
            {
                Error(IDS_NOTREGEDTPATH);
                continue;
            }
            if (!ParseFullPath(LookIn[j], key, root))
            {
                Error(IDS_BADPATH);
                continue;
            }

            if (root == -1)
            {
                // search the entire registry
                if (!ScanRegistry(skipAllErrors))
                    break;
            }
            else
            {
                // search the selected key
                BOOL skip = FALSE;
                WCHAR keyBuffer[MAX_KEYNAME];
                WCHAR nameBuffer[MAX_KEYNAME];
                wcscpy(keyBuffer, key);
                if (!ScanKey(root, keyBuffer, skip, skipAllErrors, nameBuffer, stack) && !skip)
                    break;
            }
        }
    }

#ifdef _DEBUG
    // statistics of value type frequency
    for (i = 0; i < 12; i++)
        TRACE_I("Type " << i << " frequency = " << TypeStat[i]);
#endif

    TRACE_I("Ending search for files");

    PostMessage(FindDialog->HWindow, WM_USER_SEARCH_FINISHED, 0, 0);
    return TRUE;
}

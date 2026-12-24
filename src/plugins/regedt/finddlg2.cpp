// SPDX-FileCopyrightText: 2023 Open Salamander Authors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "precomp.h"

int DialogWidth;
int DialogHeight;
BOOL Maximized;

//*********************************************************************************
//
// CFindDialog
//

CFindDialog::CFindDialog(LPWSTR lookInInit)
    : CDialogEx(IDD_SEARCH, IDD_SEARCH, NULL, SG->GetMainWindowHWND()),
      LookInList(4, 4)
{
    CALL_STACK_MESSAGE1("CFindDialog::CFindDialog()");
    LookInInit = lookInInit;
    MinDlgW = 0;
    MinDlgH = 0;
    HMargin = 0;
    VMargin = 0;
    CombosH = 0;
    CombosX = 0;
    FindNowW = 0;
    FindNowY = 0;
    OptionsY = 0;
    OptionsW = 0;
    ResultsY = 0;
    StatusHeight = EnvFontHeight + 5;
    AddY = 0;
    FoundItemsH = 0;
    StatusBar = NULL;

    ZeroOnDestroy = NULL;

    *Pattern = L'\0';
    IncludeSubkeys = TRUE;
    LookAtKeys = TRUE;
    LookAtValues = TRUE;
    LookAtData = TRUE;
    Hex = FALSE;
    CaseSensitive = FALSE;
    WholeWords = FALSE;
    RegExp = FALSE;
    UseMinTime = UseMaxTime = FALSE;

    SearchInProgress = FALSE;
    CloseWhenSearchFinishes = FALSE;
    ShowOptions = FALSE;
}

void CFindDialog::GetLayoutParams()
{
    CALL_STACK_MESSAGE1("CFindDialog::GetLayoutParams()");
    RECT wr;
    GetWindowRect(HWindow, &wr);
    MinDlgW = wr.right - wr.left;
    MinDlgH = wr.bottom - wr.top;

    RECT cr;
    GetClientRect(HWindow, &cr);

    RECT br;
    GetWindowRect(GetDlgItem(HWindow, IDC_RESULTS), &br);
    int windowMargin = ((wr.right - wr.left) - (cr.right)) / 2;
    HMargin = br.left - wr.left - windowMargin;
    int captionH = wr.bottom - wr.top - cr.bottom - windowMargin;
    ResultsY = br.top - wr.top - captionH;

    GetWindowRect(GetDlgItem(HWindow, IDC_PATTERN), &br);
    CombosX = br.left - wr.left - windowMargin;

    GetWindowRect(GetDlgItem(HWindow, IDOK), &br);
    FindNowW = br.right - br.left;
    FindNowY = br.top - wr.top - captionH;
    VMargin = br.top - wr.top - captionH;

    GetWindowRect(GetDlgItem(HWindow, IDHELP), &br);
    AddY = br.top - wr.top - captionH;

    GetWindowRect(GetDlgItem(HWindow, IDC_OPTIONS), &br);
    OptionsY = br.top - wr.top - captionH;
    OptionsH = br.bottom - br.top;
    OptionsW = br.right - br.left;

    GetWindowRect(GetDlgItem(HWindow, IDC_FOUND_FILES), &br);
    FoundItemsH = br.bottom - br.top;

    //GetWindowRect(StatusBar->HWindow, &br);
    //StatusHeight = br.bottom - br.top;
}

void CFindDialog::LayoutControls(BOOL showOrHideControls)
{
    CALL_STACK_MESSAGE2("CFindDialog::LayoutControls(%d)", showOrHideControls);
    if (showOrHideControls)
    {
        int show = ShowOptions ? SW_SHOW : SW_HIDE;
        ShowWindow(GetDlgItem(HWindow, IDC_SUBDIRS), show);
        ShowWindow(GetDlgItem(HWindow, IDS_LOOKAT), show);
        ShowWindow(GetDlgItem(HWindow, IDC_KEYS), show);
        ShowWindow(GetDlgItem(HWindow, IDC_VALUES), show);
        ShowWindow(GetDlgItem(HWindow, IDC_DATA), show);
        ShowWindow(GetDlgItem(HWindow, IDC_HEX), show);
        ShowWindow(GetDlgItem(HWindow, IDC_CASE), show);
        ShowWindow(GetDlgItem(HWindow, IDC_WHOLEWORDS), show);
        ShowWindow(GetDlgItem(HWindow, IDC_REGEXP), show);
        ShowWindow(GetDlgItem(HWindow, IDC_MINTIME), show);
        ShowWindow(GetDlgItem(HWindow, IDC_MAXTIME), show);
        ShowWindow(GetDlgItem(HWindow, IDS_OPTIONS), show);
        ShowWindow(GetDlgItem(HWindow, IDS_NEWER), show);
        ShowWindow(GetDlgItem(HWindow, IDS_OLDER), show);
        ShowWindow(GetDlgItem(HWindow, IDS_FORMAT1), show);
        ShowWindow(GetDlgItem(HWindow, IDS_FORMAT2), show);

        if (ShowOptions && !IsIconic(HWindow) && !IsZoomed(HWindow))
        {
            RECT wr;
            GetWindowRect(HWindow, &wr);
            if (wr.bottom - wr.top < GetMinDlgH())
            {
                SetWindowPos(HWindow, NULL, 0, 0, wr.right - wr.left, GetMinDlgH(),
                             SWP_NOMOVE | SWP_NOZORDER);
            }
        }
    }

    RECT clientRect;

    if (CombosH == 0)
    {
        RECT r;
        GetWindowRect(GetDlgItem(HWindow, IDC_PATTERN), &r);
        if (r.bottom - r.top != 0)
            CombosH = r.bottom - r.top;
    }

    GetClientRect(HWindow, &clientRect);
    clientRect.bottom -= StatusHeight;

    int resultsY = ShowOptions ? ResultsY : (int)(OptionsY + OptionsH * 1.1);

    HDWP hdwp = BeginDeferWindowPos(8);
    if (hdwp != NULL)
    {
        // place the status bar
        hdwp = DeferWindowPos(hdwp, StatusBar->HWindow, NULL,
                              0, clientRect.bottom, clientRect.right, StatusHeight,
                              SWP_NOZORDER);

        // stretch the Search For combo box
        hdwp = DeferWindowPos(hdwp, GetDlgItem(HWindow, IDC_PATTERN), NULL,
                              0, 0, clientRect.right - CombosX - HMargin - FindNowW - HMargin, CombosH,
                              SWP_NOZORDER | SWP_NOMOVE);

        // place the Find Now button
        hdwp = DeferWindowPos(hdwp, GetDlgItem(HWindow, IDOK), NULL, //IDC_FIND_FINDNOW
                              clientRect.right - HMargin - FindNowW, FindNowY, 0, 0,
                              SWP_NOZORDER | SWP_NOSIZE);

        // stretch the Look In combo box
        hdwp = DeferWindowPos(hdwp, GetDlgItem(HWindow, IDC_LOOKIN), NULL,
                              0, 0, clientRect.right - CombosX - HMargin - FindNowW - HMargin, CombosH,
                              SWP_NOZORDER | SWP_NOMOVE);

        // place the Add button
        hdwp = DeferWindowPos(hdwp, GetDlgItem(HWindow, IDHELP), NULL, //IDC_FIND_FINDNOW
                              clientRect.right - HMargin - FindNowW, AddY, 0, 0,
                              SWP_NOZORDER | SWP_NOSIZE);

        // place and stretch the list view
        hdwp = DeferWindowPos(hdwp, GetDlgItem(HWindow, IDC_RESULTS), NULL,
                              HMargin, resultsY, clientRect.right - 2 * HMargin,
                              clientRect.bottom - resultsY - VMargin,
                              SWP_NOZORDER);

        // place the label above the list view
        hdwp = DeferWindowPos(hdwp, GetDlgItem(HWindow, IDC_FOUND_FILES), NULL,
                              HMargin, resultsY - FoundItemsH - 2, 0, 0,
                              SWP_NOZORDER | SWP_NOSIZE);

        // place the Options checkbox
        hdwp = DeferWindowPos(hdwp, GetDlgItem(HWindow, IDC_OPTIONS), NULL,
                              clientRect.right - HMargin - OptionsW, OptionsY, 0, 0,
                              SWP_NOZORDER | SWP_NOSIZE);

        EndDeferWindowPos(hdwp);
    }
}

void CFindDialog::EnableControls(BOOL enable)
{
    CALL_STACK_MESSAGE2("CFindDialog::EnableControls(%d)", enable);
    EnableWindow(GetDlgItem(HWindow, IDC_PATTERN), enable);
    EnableWindow(GetDlgItem(HWindow, IDC_LOOKIN), enable);
    EnableWindow(GetDlgItem(HWindow, IDC_SUBDIRS), enable);
    EnableWindow(GetDlgItem(HWindow, IDC_KEYS), enable);
    EnableWindow(GetDlgItem(HWindow, IDC_VALUES), enable);
    EnableWindow(GetDlgItem(HWindow, IDC_DATA), enable);
    EnableWindow(GetDlgItem(HWindow, IDC_HEX),
                 enable && SendDlgItemMessage(HWindow, IDC_REGEXP, BM_GETCHECK, 0, 0) == BST_UNCHECKED);
    EnableWindow(GetDlgItem(HWindow, IDC_CASE), enable);
    EnableWindow(GetDlgItem(HWindow, IDC_WHOLEWORDS),
                 enable && SendDlgItemMessage(HWindow, IDC_HEX, BM_GETCHECK, 0, 0) == BST_UNCHECKED);
    EnableWindow(GetDlgItem(HWindow, IDC_REGEXP), enable);
    EnableWindow(GetDlgItem(HWindow, IDC_MINTIME), enable);
    EnableWindow(GetDlgItem(HWindow, IDC_MAXTIME), enable);

    if (enable)
        return;

    SetFocus(GetDlgItem(HWindow, IDOK));
    SendMessage(HWindow, DM_SETDEFID, IDOK, 0);
    PostMessage(GetDlgItem(HWindow, IDOK), BM_SETSTYLE, BS_DEFPUSHBUTTON, MAKELPARAM(TRUE, 0));
}

void CFindDialog::UpdateListViewItems()
{
    CALL_STACK_MESSAGE1("CFindDialog::UpdateListViewItems()");
    if (List != NULL)
    {
        int count = List->GetCount();
        // feature 407 (review 2): items found after a sort come unsorted at the end - the arrow
        // would claim an order the list no longer has; the next click sorts ascending again
        if (count > FoundVisibleCount)
            List->ResetSort();

        // tell the list view the new item count
        ListView_SetItemCountEx(List->HWindow, count, LVSICF_NOINVALIDATEALL | LVSICF_NOSCROLL);
        // if this is the first added data, select the first item in the selection
        // and set the focus to the list view
        if (FoundVisibleCount == 0 && count > 0)
        {
            ListView_SetItemState(List->HWindow, 0,
                                  LVIS_FOCUSED | LVIS_SELECTED, LVIS_FOCUSED | LVIS_SELECTED) if (GetFocus() != List->HWindow)
                SendMessage(HWindow, WM_NEXTDLGCTL, (WPARAM)List->HWindow, TRUE);
        }

        // write the item count above the list view
        char buff[50];
        SalPrintf(buff, 50, LoadStrU8(IDS_FOUNDITEMS2), count);
        SalSetWindowTextU8(GetDlgItem(HWindow, IDC_FOUND_FILES), buff);

        /*
    // if we are minimized, display the item count in the caption
    if (IsIconic(HWindow))
    {
      char buf[MAX_PATH+100];
      if (SearchInProgress)
      {
        _snprintf_s(buf, _TRUNCATE, MINIMIZED_FINDING_CAPTION, FoundFilesListView->GetCount(),
                    LoadStrU8(IDS_FF_NAME), LoadStrU8(IDS_FF_NAMED), SearchForData[0]->MasksGroup.GetMasksString());
      }
      else
        lstrcpy(buf, LoadStrU8(IDS_FF_NAME));
      SalSetWindowTextU8(HWindow, buf);
    }
    */

        // used by the search thread so it knows when to notify us next
        FoundVisibleCount = count;
        NextUpdate = GetTickCount() + 500;
    }
}

void CFindDialog::UpdateStatusText(BOOL searchFinished)
{
    CALL_STACK_MESSAGE2("CFindDialog::UpdateStatusText(%d)", searchFinished);
    HWND focus = GetFocus(), lookFor = GetDlgItem(HWindow, IDC_PATTERN);

    if (focus == lookFor || GetParent(focus) == lookFor)
    {
        int id = IDS_SUBSTRINGHELP;
        if (SendDlgItemMessage(HWindow, IDC_REGEXP, BM_GETCHECK, 0, 0) == BST_CHECKED)
        {
            id = IDS_REGEXPHELP;
        }
        else
        {
            if (SendDlgItemMessage(HWindow, IDC_HEX, BM_GETCHECK, 0, 0) == BST_CHECKED)
                id = IDS_HEXHELP;
        }

        StatusBar->SetBase(LoadStrW(id));

        return;
    }

    int index = -1;
    index = ListView_GetNextItem(List->HWindow, index, LVNI_SELECTED);
    if (index != -1)
    {
        CFoundFilesData* file = List->At(index);
        WCHAR fullName[MAX_FULL_KEYNAME];
        KeyPathAppend(lstrcpynW(fullName, file->Path, MAX_FULL_KEYNAME), file->Name, MAX_FULL_KEYNAME);
        StatusBar->SetBase(fullName, TRUE);
    }
    else
    {
        if (List->GetCount() == 0 && searchFinished)
            StatusBar->SetBase(LoadStrW(IDS_NOFILESFOUND), TRUE);
        else
            StatusBar->SetBase(L"", TRUE);
    }
}

void CFindDialog::OnEnterIdle()
{
    CALL_STACK_MESSAGE1("CFindDialog::OnEnterIdle()");
    StatusBar->OnEnterIdle();
}

void CFindDialog::StartSearch()
{
    CALL_STACK_MESSAGE1("CFindDialog::StartSearch()");
    // feature 474: the policy DisableRegistryTools arrived while the Find window is open
    if (RefuseIfRegistryToolsBlocked(HWindow))
        return;
    List->DestroyMembers();
    ListView_SetItemCountEx(List->HWindow, 0, 0);
    List->ResetSort(); // feature 407: the search order again, no sort arrow
    UpdateWindow(List->HWindow);
    SalSetWindowTextU8(GetDlgItem(HWindow, IDC_FOUND_FILES), LoadStrU8(IDS_FOUNDITEMS1));
    FoundVisibleCount = 0;
    NextUpdate = GetTickCount();

    // prepare the pattern for searching
    char patternA[MAX_KEYNAME];
    char patternW[MAX_KEYNAME * 2];
    int patternALen, patternWLen;
    // feature 190: set in every mode - the regular-expression and hex searches passed both
    // uninitialized to the search thread (a Debug run-time check stopped the search)
    BOOL useNumber = FALSE;
    QWORD number = 0;
    if (Hex)
    {
        ConvertHexToString(Pattern, patternA, MAX_KEYNAME, patternALen);
        if (patternALen < 0) // feature 191: does not fit (Validate refuses it first; a backstop)
        {
            SetLastError(ERROR_SUCCESS); // Error() adds the text of the last error
            Error(IDS_LONGDATA);
            return;
        }
        memcpy(patternW, patternA, patternALen);
        patternWLen = patternALen;
    }
    else
    {
        // feature 191: a pattern whose code-page form does not fit MAX_KEYNAME bytes (WStrToStr
        // gives 0) is refused - it went on as length -1 to a memcpy (0 in regexp mode: everything);
        // Validate refuses it first, this is a backstop
        DWORD need = WStrToStr(NULL, 0, Pattern);
        if (need == 0 || need > MAX_KEYNAME)
        {
            SetLastError(ERROR_SUCCESS); // Error() adds the text of the last error
            Error(IDS_LONGDATA);
            return;
        }
        if (RegExp)
        {
            patternALen = WStrToStr(patternA, MAX_KEYNAME, Pattern); // with its NUL (Set reads it)
            if (patternA[0] == 0)
                patternALen = 0; // feature 257: an empty regexp is the empty pattern - everything
            patternWLen = 0;
        }
        else
        {
            patternALen = WStrToStr(patternA, MAX_KEYNAME, Pattern) - 1;
            wcscpy((LPWSTR)patternW, Pattern);
            patternWLen = (int)wcslen(Pattern) * 2;
            // feature 192: "0x" before a hexadecimal number, as the help says (it was rejected)
            char* hexDigits = patternA;
            while (isspace(*hexDigits))
                hexDigits++;
            if (hexDigits[0] == '0' && (hexDigits[1] == 'x' || hexDigits[1] == 'X') && isxdigit(hexDigits[2]))
                hexDigits += 2; // (a digit right after it: "0x 1f" is not a number)
            else
                hexDigits = patternA;
            useNumber = DecStringToNumber(patternA, number) ||
                        HexStringToNumber(hexDigits, number);
        }
    }

    CancelEvent = CreateEvent(NULL, TRUE, FALSE, NULL);

    BOOL ok = FALSE;

    CFindThread* t = new CFindThread(LookInList,
                                     patternA, patternALen, patternW, patternWLen,
                                     IncludeSubkeys, LookAtKeys, LookAtValues,
                                     LookAtData, CaseSensitive, WholeWords, RegExp,
                                     number, useNumber,
                                     UseMinTime, UseMaxTime,
                                     MinTime, MaxTime,
                                     this, CancelEvent);
    if (t)
    {
        // feature 121: withdrawn before the search thread runs (review NIT 3), restored if it does not
        SG->SetWindowClosesUnattended(HWindow, FALSE); // a running search declines an update
        if (!t->Create(ThreadQueue))
        {
            delete t;
            SG->SetWindowClosesUnattended(HWindow, TRUE);
        }
        else
            ok = TRUE;
    }
    else
        Error(IDS_LOWMEM);

    if (ok)
    {
        SearchInProgress = TRUE;
        Stopped = FALSE;
        SalSetWindowTextU8(GetDlgItem(HWindow, IDOK), LoadStrU8(IDS_STOP));
        SetTimer(HWindow, IDT_REFRESH_LISTVIEW, 500, NULL);
        //UpdateStatusText();
        EnableControls(FALSE);
    }
    else
        CloseHandle(CancelEvent);

    /*
  SearchInProgress = FALSE;
  SalSetWindowTextU8(GetDlgItem(HWindow, IDOK), LoadStrU8(IDS_START));
  UpdateListViewItems();
  //UpdateStatusText();
  //EnableControls(TRUE);
  
  if (CloseWhenSearchFinishes) DestroyWindow(HWindow);
  else
  {
    BOOL b = IsIconic(HWindow);
    if (b && MinBeepWhenDone) MessageBeep(0);
  }
  */
}

void CFindDialog::StopSearch()
{
    CALL_STACK_MESSAGE1("CFindDialog::StopSearch()");
    SetEvent(CancelEvent);
    Stopped = TRUE;
}

BOOL ValidateTimeString(char* time)
{
    CALL_STACK_MESSAGE1("ValidateTimeString()");
    char* s = time + strlen(time);

    // trim spaces from the end (feature 191: not before the start - a field of spaces read the
    // bytes in front of the buffer)
    while (s > time && isspace(s[-1]))
        s--;
    *s = 0;

    s = time;

    // read the time
    if (s[1] == ':' || s[2] == ':')
    {
        // hh
        if (!isdigit(*s++))
            return FALSE;
        if (*s != ':' && (!isdigit(*s++) || *s != ':'))
            return FALSE;
        s++;
        // mm
        if (!isdigit(*s++))
            return FALSE;
        if (*s != ':' && (!isdigit(*s++) || *s != ':'))
            return FALSE;
        s++;
        // ss
        if (!isdigit(*s++))
            return FALSE;
        if (!isspace(*s) && (!isdigit(*s++) || *s != ' '))
            return FALSE;
        s++;
    }

    // read the date

    // dd
    if (!isdigit(*s++))
        return FALSE;
    if (*s != '.' && (!isdigit(*s++) || *s != '.'))
        return FALSE;
    s++;
    // mm
    if (!isdigit(*s++))
        return FALSE;
    if (*s != '.' && (!isdigit(*s++) || *s != '.'))
        return FALSE;
    s++;
    // yyyy
    if (!isdigit(*s++))
        return FALSE;
    if (*s != '\0')
    {
        if (!isdigit(*s++))
            return FALSE;
        if (*s != '\0')
        {
            if (!isdigit(*s++))
                return FALSE;
            if (*s != '\0')
            {
                if (!isdigit(*s++))
                    return FALSE;
            }
        }
    }

    if (*s != '\0')
        return FALSE;
    return TRUE;
}

BOOL ParseTimeString(const char* timeString, SYSTEMTIME& st, BOOL maxTime)
{
    CALL_STACK_MESSAGE3("ParseTimeString(%s, , %d)", timeString, maxTime);
    const char* s = timeString;

    memset(&st, 0, sizeof(st));

    // read the time
    if (s[1] == ':' || s[2] == ':')
    {
        // hh
        st.wHour = *s++ - '0';
        if (*s != ':')
            st.wHour = st.wHour * 10 + *s++ - '0';
        s++;
        // mm
        st.wMinute = *s++ - '0';
        if (*s != ':')
            st.wMinute = st.wMinute * 10 + *s++ - '0';
        s++;
        // ss
        st.wSecond = *s++ - '0';
        if (!isspace(*s))
            st.wSecond = st.wSecond * 10 + *s++ - '0';
        s++;
    }
    else
    {
        if (maxTime)
        {
            st.wHour = 23;
            st.wMinute = 59;
            st.wSecond = 59;
        }
    }

    // read the date

    // dd
    st.wDay = st.wDay + *s++ - '0';
    if (*s != '.')
        st.wDay = st.wDay * 10 + *s++ - '0';
    s++;
    // mm
    st.wMonth = *s++ - '0';
    if (*s != '.')
        st.wMonth = st.wMonth * 10 + *s++ - '0';
    s++;
    // yyyy
    st.wYear = *s++ - '0';
    if (*s != '\0')
        st.wYear = st.wYear * 10 + *s++ - '0';
    if (*s != '\0')
        st.wYear = st.wYear * 10 + *s++ - '0';
    if (*s != '\0')
        st.wYear = st.wYear * 10 + *s++ - '0';

    TRACE_I("ParseTimeString: " << st.wHour << " " << st.wMinute << " " << st.wSecond
                                << " " << st.wDay << " " << st.wMonth << " " << st.wYear);

    // verify the correctness of the entered time
    FILETIME ft;
    if (SystemTimeToFileTime(&st, &ft))
        return TRUE;

    return FALSE;
}

void CFindDialog::Validate(CTransferInfoEx& ti)
{
    CALL_STACK_MESSAGE1("CFindDialog::Validate()");
    /*
  WCHAR buffer[MAX_KEYNAME];
  ti.EditLineW(IDC_PATTERN, buffer, MAX_KEYNAME);
  
  if (strlen(buffer) == 0)
  {
    SG->SalMessageBox(HWindow, LoadStrU8(IDS_EMPTY), LoadStrU8(IDS_ERROR), MB_ICONEXCLAMATION);
    ti.ErrorOn(IDC_PATTERN);
  }
  */

    BOOL b;
    ti.CheckBox(IDC_HEX, b);
    if (!b)
    {
        // feature 191: the code-page form of the pattern is what the search keeps (MAX_KEYNAME
        // bytes); a longer one (a UTF-8 or DBCS code page) is refused here, the field focused
        WCHAR buffer[MAX_KEYNAME];
        ti.EditLineW(IDC_PATTERN, buffer, MAX_KEYNAME);
        DWORD need = WStrToStr(NULL, 0, buffer);
        if (need == 0 || need > MAX_KEYNAME)
        {
            SG->SalMessageBox(GetParent(), LoadStrU8(IDS_LONGDATA), LoadStrU8(IDS_ERROR), MB_OK);
            ti.ErrorOn(IDC_PATTERN);
            return;
        }
    }
    if (b)
    {
        WCHAR buffer[MAX_KEYNAME];
        ti.EditLineW(IDC_PATTERN, buffer, MAX_KEYNAME);
        int hexLen;
        if (!ValidateHexString(buffer, &hexLen))
        {
            SG->SalMessageBox(GetParent(), LoadStrU8(IDS_BADHEXSTRING), LoadStrU8(IDS_ERROR), MB_OK);
            ti.ErrorOn(IDC_PATTERN);
            return;
        }
        if (hexLen > MAX_KEYNAME) // feature 191: the bytes the search keeps (a quoted letter makes 2)
        {
            SG->SalMessageBox(GetParent(), LoadStrU8(IDS_LONGDATA), LoadStrU8(IDS_ERROR), MB_OK);
            ti.ErrorOn(IDC_PATTERN);
            return;
        }
    }

    // validujeme casy
    // feature 191: the buffer has the size given to EditLine - it was char[20] read with MAX_KEYNAME
    // (a longer text in a time field overran the stack); a wrong one is refused as a bad format
    char buffer[MAX_KEYNAME];
    ti.EditLine(IDC_MINTIME, buffer, MAX_KEYNAME);
    if (strlen(buffer) && !ValidateTimeString(buffer))
    {
        SG->SalMessageBox(GetParent(), LoadStrU8(IDS_BADTIMEFORMAT), LoadStrU8(IDS_ERROR), MB_OK);
        ti.ErrorOn(IDC_MINTIME);
        return;
    }

    ti.EditLine(IDC_MAXTIME, buffer, MAX_KEYNAME);
    if (strlen(buffer) && !ValidateTimeString(buffer))
    {
        SG->SalMessageBox(GetParent(), LoadStrU8(IDS_BADTIMEFORMAT), LoadStrU8(IDS_ERROR), MB_OK);
        ti.ErrorOn(IDC_MAXTIME);
        return;
    }
}

void CFindDialog::Transfer(CTransferInfoEx& ti)
{
    CALL_STACK_MESSAGE1("CFindDialog::Transfer()");
    ti.CheckBox(IDC_OPTIONS, ShowOptions);
    WCHAR lookIn[1024];
    lookIn[0] = 0;
    HistoryComboBox(ti, IDC_PATTERN, Pattern, MAX_KEYNAME, MAX_HISTORY_ENTRIES, PatternHistory);
    HistoryComboBox(ti, IDC_LOOKIN, lookIn, 1024, MAX_HISTORY_ENTRIES, LookInHistory);
    ti.CheckBox(IDC_SUBDIRS, IncludeSubkeys);
    ti.CheckBox(IDC_KEYS, LookAtKeys);
    ti.CheckBox(IDC_VALUES, LookAtValues);
    ti.CheckBox(IDC_DATA, LookAtData);
    ti.CheckBox(IDC_HEX, Hex);
    ti.CheckBox(IDC_CASE, CaseSensitive);
    ti.CheckBox(IDC_WHOLEWORDS, WholeWords);
    ti.CheckBox(IDC_REGEXP, RegExp);
    if (ti.Type == ttDataToWindow)
    {
        // feature 191: a time is short - a longer text gets the "bad format" box, not the
        // system's "file name too long" one of EditLine
        SendDlgItemMessage(HWindow, IDC_MINTIME, EM_LIMITTEXT, 100, 0);
        SendDlgItemMessage(HWindow, IDC_MAXTIME, EM_LIMITTEXT, 100, 0);
        //SendDlgItemMessage(HWindow, IDC_PATH, CB_SETCURSEL, 0, 0);
        wcscpy(lookIn, LookInInit);
        if (DuplicateChar(L';', lookIn, 1024))
            ti.EditLineW(IDC_LOOKIN, lookIn, 1024);
        else
            Error(IDS_LONGNAME);
    }
    else
    {
        // read individual items from LookIn
        LookInList.DestroyMembers();
        BOOL more = TRUE;
        LPWSTR end = lookIn;
        LPWSTR start;
        while (more)
        {
            start = end;
            while (*end != L'\0')
            {
                if (*end == L';')
                {
                    if (end[1] == L';')
                        end++;
                    else
                        break;
                }
                end++;
            }
            more = *end != '\0';
            *end = '\0';
            if (end > start)
                LookInList.Add(DupStr(UnDuplicateChar(L';', start)));
            end++;
        }

        // read the times
        UseMinTime = UseMaxTime = FALSE; // default values
        char buffer[MAX_KEYNAME];        // feature 191: was char[20] (see Validate)
        ti.EditLine(IDC_MINTIME, buffer, MAX_KEYNAME);
        if (strlen(buffer))
        {
            if (!ValidateTimeString(buffer) || !ParseTimeString(buffer, MinTime, FALSE))
            {
                SG->SalMessageBox(GetParent(), LoadStrU8(IDS_BADTIMEFORMAT), LoadStrU8(IDS_ERROR), MB_OK);
                ti.ErrorOn(IDC_MINTIME);
                return;
            }
            UseMinTime = TRUE;
        }

        ti.EditLine(IDC_MAXTIME, buffer, MAX_KEYNAME);
        if (strlen(buffer))
        {
            if (!ValidateTimeString(buffer) || !ParseTimeString(buffer, MaxTime, TRUE))
            {
                SG->SalMessageBox(GetParent(), LoadStrU8(IDS_BADTIMEFORMAT), LoadStrU8(IDS_ERROR), MB_OK);
                ti.ErrorOn(IDC_MAXTIME);
                return;
            }
            UseMaxTime = TRUE;
        }
    }
}

INT_PTR
CFindDialog::DialogProc(UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    SLOW_CALL_STACK_MESSAGE4("CFindDialog::DialogProc(0x%X, 0x%IX, 0x%IX)", uMsg,
                             wParam, lParam);
    switch (uMsg)
    {
    case WM_INITDIALOG:
    {
        //DialogStackPush(HWindow);

        // feature 121 (interface 107): while it does not search, the Find window holds nothing to
        // lose (the core's own Find window is closed for an update the same way, 080 D5) - an
        // installer's close request need not decline for it; while searching it declines
        SG->SetWindowClosesUnattended(HWindow, TRUE);

        //InstallWordBreakProc(GetDlgItem(HWindow, IDC_PATTERN), TRUE); // install WordBreakProc into the combo box

        // assign an icon to the window
        HICON findIcon = NULL;
        HINSTANCE iconsDLL = NULL;
        if (WindowsVistaAndLater)
            iconsDLL = LoadLibraryExW(L"imageres.dll", NULL, LOAD_LIBRARY_AS_DATAFILE);
        else
            iconsDLL = LoadLibraryExW(L"shell32.dll", NULL, LOAD_LIBRARY_AS_DATAFILE);
        if (iconsDLL != NULL)
        {
            if (WindowsVistaAndLater)
                findIcon = LoadIcon(iconsDLL, MAKEINTRESOURCE(8));
            else
                findIcon = LoadIcon(iconsDLL, MAKEINTRESOURCE(134));
        }
        if (findIcon == NULL)
            findIcon = LoadIcon(DLLInstance, MAKEINTRESOURCE(IDI_FIND));
        SendMessage(HWindow, WM_SETICON, ICON_BIG, (LPARAM)findIcon);
        if (iconsDLL != NULL)
            FreeLibrary(iconsDLL);

        // construct the list view
        List = new CFoundFilesListView(this);
        if (List == NULL)
        {
            TRACE_E("Low memory");
            PostMessage(HWindow, WM_CLOSE, 0, 0);
            break;
        }

        List->AttachToControl(HWindow, IDC_RESULTS);

        // create the status bar
        //StatusBar = CStatusBar::Create(HWindow, IDC_STATUS);
        StatusBar = new CStatusBar();
        if (StatusBar == NULL)
        {
            TRACE_E("Low memory");
            PostMessage(HWindow, WM_CLOSE, 0, 0);
            break;
        }
        StatusBar->CreateEx(0,
                            CWINDOW_CLASSNAME,
                            (LPCTSTR)NULL,
                            WS_CHILD | WS_VISIBLE,
                            0, 0, 0, 0,
                            HWindow,
                            (HMENU)IDC_STATUS,
                            DLLInstance,
                            StatusBar);

        // load the parameters for laying out the window
        GetLayoutParams();

        if (DialogWidth != -1 && DialogHeight != -1)
        {
            SetWindowPos(HWindow, NULL, 0, 0, DialogWidth, DialogHeight, SWP_NOMOVE | SWP_NOZORDER);
            if (Maximized)
                ShowWindow(HWindow, SW_MAXIMIZE);
        }

        LayoutControls(TRUE);
        List->InitColumns();

        ListView_SetItemCount(List->HWindow, 0);

        //CenterWindow(HWindow, SG->GetMainWindowHWND(), TRUE);

        // changing the window position triggers message dispatching, so objects constructed earlier must already exist, otherwise it threw an exception
        if (AlwaysOnTop)
            SetWindowPos(HWindow, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE);

        break;
    }

    case WM_SIZE:
    {
        LayoutControls(FALSE);
        break;
    }

    case WM_GETMINMAXINFO:
    {
        LPMINMAXINFO lpmmi = (LPMINMAXINFO)lParam;
        lpmmi->ptMinTrackSize.x = MinDlgW;
        lpmmi->ptMinTrackSize.y = GetMinDlgH();
        break;
    }

    case WM_COMMAND:
    {
        switch (LOWORD(wParam))
        {
        case IDOK:
        {
            if (SearchInProgress) // is this Stop?
            {
                if (IsIconic(HWindow))
                {
                    if (MinBeepWhenDone)
                        MessageBeep(0);
                }
                StopSearch();
                return TRUE;
            }
            else // no, this is Start
            {
                if (!ValidateData() || !TransferData(ttDataFromWindow))
                    return TRUE;
                StartSearch();
                return TRUE;
            }
        }

        case IDCANCEL:
        {
            if (SearchInProgress)
            {
                StopSearch();
                return TRUE;
            }
            break;
        }

        case IDC_PATTERN:
        {
            if (HIWORD(wParam) == CBN_SETFOCUS || HIWORD(wParam) == CBN_KILLFOCUS)
                UpdateStatusText();
            break;
        }

        case IDC_OPTIONS:
        {
            ShowOptions = SendMessage((HWND)lParam, BM_GETCHECK, 0, 0) == BST_CHECKED;
            LayoutControls(TRUE);
            break;
        }

        case IDC_HEX:
        {
            if (SendMessage((HWND)lParam, BM_GETCHECK, 0, 0) == BST_CHECKED)
            {
                SendDlgItemMessage(HWindow, IDC_CASE, BM_SETCHECK, BST_CHECKED, 0);
                SendDlgItemMessage(HWindow, IDC_WHOLEWORDS, BM_SETCHECK, BST_UNCHECKED, 0);
            }
            EnableControls(TRUE);
            break;
        }

        case IDC_REGEXP:
        {
            if (SendMessage((HWND)lParam, BM_GETCHECK, 0, 0) == BST_CHECKED)
            {
                SendDlgItemMessage(HWindow, IDC_HEX, BM_SETCHECK, BST_UNCHECKED, 0);
            }
            EnableControls(TRUE);
            break;
        }

        case CMD_FINDFOCUS:
        {
            int count = ListView_GetSelectedCount(List->HWindow);
            if (count == 0)
                break;
            // feature 474: no key check and no path change under DisableRegistryTools
            if (RefuseIfRegistryToolsBlocked(HWindow))
                break;

            int index = -1;
            index = ListView_GetNextItem(List->HWindow, index, LVNI_SELECTED);
            if (index != -1)
            {
                CFoundFilesData* data = List->At(index);

                // check whether it exists
                WCHAR pathW[MAX_FULL_KEYNAME + 1] = L"\\";
                wcscpy(pathW + 1, data->Path);
                if (data->IsDir)
                    KeyPathAppend(pathW, data->Name, MAX_FULL_KEYNAME + 1);

                WCHAR* key;
                int root;
                if (ParseFullPath(pathW, key, root))
                {
                    HKEY hKey;
                    int ret = RegOpenKeyExW(PredefinedHKeys[root].HKey, key,
                                            0, KEY_QUERY_VALUE, &hKey);
                    if (ret == ERROR_SUCCESS)
                    {
                        if (!data->IsDir)
                        {
                            DWORD existType;
                            ret = RegQueryValueExW(hKey,
                                                   data->Default ? NULL : data->Name, 0, &existType, NULL, 0);
                        }
                        RegCloseKey(hKey); // feature 494: the key was only opened to test that it exists
                    }

                    if (ret != ERROR_FILE_NOT_FOUND)
                    {
                        // path and focus name are handed to the panel as UTF-8 (interface 104)
                        char path[3 * MAX_FULL_KEYNAME + 1] = "\\";
                        char name[3 * MAX_KEYNAME];
                        // feature 380: a conversion that does not fit is refused, never sent cut
                        if (WStrToU8(path + 1, sizeof(path) - 1, data->Path) == 0 ||
                            WStrToU8(name, sizeof(name), data->Name) == 0)
                        {
                            SetLastError(ERROR_SUCCESS); // Error() adds the text of the last error
                            Error(HWindow, IDS_LONGNAME);
                        }
                        else if (!InterfaceForMenuExt.PostFocusCommand(path, name))
                            SG->SalMessageBox(HWindow, LoadStrU8(IDS_BUSY), LoadStrU8(IDS_PLUGINNAME),
                                              MB_ICONINFORMATION);
                    }
                    else
                    {
                        TRACE_I("RET=" << ret);
                        ErrorL(ret, IDS_OPEN); //TODO
                    }
                }
            }

            break;
        }
        }
    }

    case WM_NOTIFY:
    {
        if (wParam == IDC_RESULTS)
        {
            switch (((LPNMHDR)lParam)->code)
            {
            case NM_DBLCLK:
            {
                PostMessage(HWindow, WM_COMMAND, CMD_FINDFOCUS, 0);
                break;
            }

            case NM_RCLICK:
            {
                DWORD pos = GetMessagePos();
                //OnCtxMenu(GET_X_LPARAM(pos), GET_Y_LPARAM(pos));
                break;
            }

            case LVN_COLUMNCLICK:
            {
                int subItem = ((NM_LISTVIEW*)lParam)->iSubItem;
                if (subItem != CI_DATA && subItem < 7)
                    List->SortItems(subItem);
                break;
            }

            // encoding-check: allow dead-dispinfow - CFindDialog is a CDialogEx created by CreateDialogParamW - a Unicode dialog, so its list view sends W notifications (255)
            case LVN_GETDISPINFOW:
            {
                NMLVDISPINFOW* info = (NMLVDISPINFOW*)lParam;
                CFoundFilesData* item = List->At(info->item.iItem);
                if (info->item.mask & LVIF_IMAGE)
                {
                    if (item->IsDir)
                    {
                        info->item.iImage = 0;
                    }
                    else
                    {
                        switch (item->Type)
                        {
                        case REG_EXPAND_SZ:
                        case REG_MULTI_SZ:
                        case REG_SZ:
                            info->item.iImage = 1;
                            break;

                        case REG_BINARY:
                        case REG_DWORD:
                        case REG_DWORD_BIG_ENDIAN:
                        case REG_QWORD:
                        case REG_LINK:
                        case REG_RESOURCE_LIST:
                        case REG_FULL_RESOURCE_DESCRIPTOR:
                        case REG_RESOURCE_REQUIREMENTS_LIST:
                            info->item.iImage = 2;
                            break;

                        case REG_NONE:
                        default:
                            info->item.iImage = 3;
                        }
                    }
                }
                if (info->item.mask & LVIF_TEXT)
                    info->item.pszText = item->GetText(info->item.iSubItem, LVItemTextBuffer);
                break;
            }

            case LVN_ITEMCHANGED:
            {
                if (!SearchInProgress)
                    UpdateStatusText();
                break;
            }

            case LVN_KEYDOWN:
            {
                NMLVKEYDOWN* kd = (NMLVKEYDOWN*)lParam;
                BOOL controlPressed = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
                BOOL altPressed = (GetKeyState(VK_MENU) & 0x8000) != 0;
                BOOL shiftPressed = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
                DWORD cmd = 0;
                switch (kd->wVKey)
                {
                case VK_RETURN:
                {
                    //if (!controlPressed && !altPressed && !shiftPressed) cmd = CM_OPEN;
                    //if (controlPressed && !altPressed && !shiftPressed) cmd = CM_EXACTSEARCH;
                    break;
                }

                case VK_SPACE:
                {
                    if (!controlPressed && !altPressed && !shiftPressed)
                        cmd = CMD_FINDFOCUS;
                    break;
                }

                case VK_INSERT:
                {
                    //if (!controlPressed && altPressed && !shiftPressed) cmd = CM_COPYFULLNAME;
                    //if (!controlPressed && altPressed && shiftPressed) cmd = CM_COPYFILENAME;
                    //if (controlPressed && altPressed && !shiftPressed) cmd = CM_COPYFULLPATH;
                    break;
                }

                case VK_F10:
                    if (!shiftPressed)
                        break;
                case VK_APPS:
                {
                    POINT pt;
                    List->GetContextMenuPos(&pt);
                    //OnCtxMenu(pt.x, pt.y);
                    break;
                }
                }
                if (cmd != 0)
                    PostMessage(HWindow, WM_COMMAND, cmd, 0);
            }
            }
        }
        break;
    }

    case WM_TIMER:
    {
        if ((int)(GetTickCount() - NextUpdate) > 0 && List->GetCount() > FoundVisibleCount)
        {
            UpdateListViewItems();
        }
        return TRUE;
    }

    case WM_SYSCOLORCHANGE:
    {
        // feature 512: the theme's window colour (the light system colour came back in Dark)
        ListView_SetBkColor(List->HWindow, SG->GetThemeSysColor(COLOR_WINDOW));
        break;
    }

    case WM_USER_THEMECHANGED:
    {
        // feature 512 (F-28): a live theme switch - the dialog's controls (the core's theming,
        // undone in Default), the list's colours and the own status bar follow it
        SG->ThemeApplyToDialog(HWindow);
        if (List != NULL && List->HWindow != NULL)
            ListView_SetBkColor(List->HWindow, SG->GetThemeSysColor(COLOR_WINDOW));
        if (StatusBar != NULL && StatusBar->HWindow != NULL)
            StatusBar->AllocateBitmap();
        RedrawWindow(HWindow, NULL, NULL, RDW_INVALIDATE | RDW_ERASE | RDW_FRAME | RDW_ALLCHILDREN | RDW_UPDATENOW);
        return TRUE;
    }

    case WM_USER_ADDFILE:
    {
        UpdateListViewItems();
        return TRUE;
    }

    case WM_USER_BUTTONS:
    {
        if (lParam)
        {
            PostMessage(GetDlgItem(HWindow, IDOK), BM_SETSTYLE, BS_PUSHBUTTON, MAKELPARAM(TRUE, 0));
        }
        else
        {
            if (wParam)
            {
                //SendMessage(HWindow, DM_SETDEFID, GetDlgCtrlID((HWND)wParam), 0);
                PostMessage((HWND)wParam, BM_SETSTYLE, BS_DEFPUSHBUTTON, MAKELPARAM(TRUE, 0));
            }
            else
            {
                SendMessage(HWindow, DM_SETDEFID, IDOK, 0);
                PostMessage(GetDlgItem(HWindow, IDOK), BM_SETSTYLE, BS_DEFPUSHBUTTON, MAKELPARAM(TRUE, 0));
            }
        }
        return TRUE;
    }

    case WM_USER_SEARCH_FINISHED:
    {
        // the search has finished
        SearchInProgress = FALSE;
        SG->SetWindowClosesUnattended(HWindow, TRUE); // feature 121: see WM_INITDIALOG
        SalSetWindowTextU8(GetDlgItem(HWindow, IDOK), LoadStrU8(IDS_START));
        CloseHandle(CancelEvent); // we will not need it anymore
        UpdateListViewItems();
        //UpdateStatusText();
        EnableControls(TRUE);
        KillTimer(HWindow, IDT_REFRESH_LISTVIEW);

        if (CloseWhenSearchFinishes)
            DestroyWindow(HWindow);
        else
        {
            BOOL b = IsIconic(HWindow);
            if (b && MinBeepWhenDone)
                MessageBeep(0);
            if (Stopped)
                StatusBar->SetBase(LoadStrW(IDS_STOPPED));
            else
                UpdateStatusText(TRUE);
        }
        return TRUE;
    }

        /*
    case WM_USER_CLEARHISTORY:
    {
      char buffer[MAX_PATTERN];
      SendMessage(GetDlgItem(HWindow, IDC_PATTERN), WM_GETTEXT, MAX_PATTERN, (LPARAM)buffer);
      SendMessage(GetDlgItem(HWindow, IDC_PATTERN), CB_RESETCONTENT, 0, 0);
      SalSendTextU8(GetDlgItem(HWindow, IDC_PATTERN), WM_SETTEXT, 0, buffer);
      break;
    }
    */

    case WM_CLOSE:
    {
        if (SearchInProgress)
        {
            StopSearch();
            CloseWhenSearchFinishes = TRUE;
            return TRUE;
        }
        DestroyWindow(HWindow);
        return TRUE;
    }

    case WM_DESTROY:
    {
        if (SearchInProgress)
            TRACE_E("This should not have happened");

        // save the window dimensions
        WINDOWPLACEMENT wndpl;
        wndpl.length = sizeof(WINDOWPLACEMENT);
        if (GetWindowPlacement(HWindow, &wndpl))
        {
            DialogWidth = wndpl.rcNormalPosition.right - wndpl.rcNormalPosition.left;
            DialogHeight = wndpl.rcNormalPosition.bottom - wndpl.rcNormalPosition.top;
            Maximized = wndpl.showCmd == SW_SHOWMAXIMIZED;
        }

        // release the handle; otherwise the ListView would take it to hell with it
        ListView_SetImageList(List->HWindow, NULL, LVSIL_SMALL);

        // free the data before the window closes, otherwise the Salamander thread
        // could take us down before it finishes
        List->DestroyMembers();
        ListView_SetItemCountEx(List->HWindow, 0, 0);

        // DialogStackPop();

        if (ZeroOnDestroy != NULL)
            *ZeroOnDestroy = NULL;
        break;
    }
    }
    return CDialogEx::DialogProc(uMsg, wParam, lParam);
}

unsigned
CFindDialogThread::Body()
{
    CALL_STACK_MESSAGE1("CFindDialogThread::Body()");
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_ABOVE_NORMAL);

    CFindDialog* dlg = new CFindDialog(LookIn);
    if (!dlg)
        return Error(IDS_LOWMEM);

    HWND wnd = dlg->Create();
    if (!wnd)
    {
        TRACE_E("Failed to create CFindDialog");
        delete dlg;
        return 0;
    }
    dlg->SetZeroOnDestroy(&dlg); // the pointer will be cleared during WM_DESTROY
                                 // protection against accessing an invalid pointer
                                 // from the message loop after the window is destroyed

    SetForegroundWindow(wnd);

    if (!WindowQueue.Add(new CWindowQueueItem(wnd)))
    {
        TRACE_E("Low memory");
        DestroyWindow(wnd);
    }

    // feature 104: a wide message loop (the 093 rule): the Find dialog is a Unicode window,
    // but GetMessageA/DispatchMessageA turned a character typed into its fields (the search
    // text, the key path) outside the code page into '?' before the field saw it
    MSG msg;
    BOOL haveMSG = FALSE; // FALSE means GetMessage() should be called in the loop condition
    while (haveMSG || IsWindow(wnd) && GetMessageW(&msg, NULL, 0, 0))
    {
        haveMSG = FALSE;

        if (!IsDialogMessageW(wnd, &msg))
        {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }

        if (PeekMessageW(&msg, NULL, 0, 0, PM_REMOVE))
        {
            if (msg.message == WM_QUIT)
                break;      // equivalent to GetMessage() returning FALSE
            haveMSG = TRUE; // we have a message; process it without calling GetMessage()
        }
        else // if there is no message in the queue, perform idle processing
        {
            if (dlg != NULL)
                dlg->OnEnterIdle();
        }
    }

    WindowQueue.Remove(wnd);

    return 0;
}

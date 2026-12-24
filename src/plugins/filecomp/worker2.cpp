// SPDX-FileCopyrightText: 2023 Open Salamander Authors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "precomp.h"

void CFilecompWorker::CompareBinaryFiles()
{
    CCachedFile cf[2];
    int i;

    for (i = 0; i < 2; i++)
    {
        switch (cf[i].SetFile(Files[i].File))
        {
        case 1:
            CException::Raise(IDS_ACCESFILE, GetLastError(), Files[i].Name);
            break;
        case 2:
            // feature 102: UTF-8 text, and thrown - the object was constructed and dropped, so
            // the comparison went on with a file cache that could not allocate its buffer
            throw CException(LoadStrU8(IDS_LOWMEM));
        }
    }

    // This finds the first difference. The FC window shows empty panes in the meantime. Do we really need this?
    // Can we skip it?
    QWORD changeOffs = 0;
    int ret = CompareBinaryFilesAux(cf, changeOffs);
    if (ret < 0)
    {
        if (ret + 2 < 0)
            throw CAbortByUserException(); // cancel
        CException::Raise(IDS_ACCESFILE, GetLastError(), Files[ret + 2].Name);
    }

    CBinaryCompareResults results(Options);
    for (i = 0; i < 2; i++)
    {
        results.Files[i].Name = Files[i].Name;
        results.Files[i].Size = Files[i].Size;
    }
    results.FirstChange = changeOffs;

    if (ret == 0)
    {
        results.FirstChange = (QWORD)-1;
        SendMessage(MainWindow, WM_USER_WORKERNOTIFIES, WN_BINARY_FILES_DIFFER, (LPARAM)&results);
        throw CFilesDontDifferException();
    }

    if (SendMessage(MainWindow, WM_USER_WORKERNOTIFIES, WN_BINARY_FILES_DIFFER, (LPARAM)&results))
    {
        CBinaryChanges changes;

        TRACE_I("FindingDifferences");
        ret = FindDifferencesBody(cf, changeOffs, changes);
        if (ret == 0)
        {
            HWND comboHWnd = (HWND)SendMessage(MainWindow, WM_USER_WORKERNOTIFIES, WN_SETCHANGES, (LPARAM)&changes);
            if (comboHWnd)
            {
                TRACE_I("Initializing Combo");
                SendMessage(comboHWnd, WM_SETREDRAW, FALSE, 0);
                SendMessage(comboHWnd, CB_RESETCONTENT, 0, 0);
                int digits = ComputeAddressCharWidth(Files[0].Size, Files[1].Size);
                size_t j;
                for (j = 0; j < changes.size(); j++)
                {
                    TCHAR buf1[32], buf2[32], report[500], fmt[400];
                    SG->ExpandPluralString(fmt, SizeOf(fmt), LoadStrU8(IDS_BINREPORT1), 1, &CQuadWord().SetUI64(changes[j].Length));
                    _stprintf(report, fmt, j + 1,
                              _ui64toa(changes[j].Length, buf1, 10),
                              QWord2Ascii(changes[j].Offset, buf2, digits));
                    LRESULT ret2 = SalSendTextU8(comboHWnd, CB_ADDSTRING, 0, report);
                    if (ret2 == CB_ERR || ret2 == CB_ERRSPACE)
                    {
                        TRACE_E("adding a line to the list has failed, j = " << j);
                        break;
                    }
                    if (CancelFlag)
                        throw CAbortByUserException(); // cancel
                }
                SendMessage(comboHWnd, WM_SETREDRAW, TRUE, 0);
                InvalidateRect(comboHWnd, NULL, TRUE);
                UpdateWindow(comboHWnd);

                // feature 102: a UTF-8 template with the UTF-8 names in a buffer of the exact
                // size (two names of 255 Chinese characters overflowed the 720-byte buffer);
                // with the code-page template the title fell back to the code-page call and
                // showed the names garbled in cs/de/fr/hu/sk (069 D04)
                char* buf;
                if (changes.size() < MaxBinChanges)
                {
                    TCHAR fmt[512];
                    CQuadWord qSize((DWORD)changes.size(), 0);
                    SG->ExpandPluralString(fmt, SizeOf(fmt), LoadStrU8(IDS_MAINWNDHEADER), 1, &qSize);
                    buf = SprintfAlloc(fmt, SG->SalPathFindFileName(Files[0].Name), "",
                                       SG->SalPathFindFileName(Files[1].Name), "", changes.size());
                }
                else
                {
                    buf = SprintfAlloc(LoadStrU8(IDS_MAINWNDHEADERTOOMANY),
                                       SG->SalPathFindFileName(Files[0].Name), SG->SalPathFindFileName(Files[1].Name));
                }
                WCHAR* wBuf = buf != NULL ? SplU8ToWAlloc(buf) : NULL;
                if (wBuf != NULL)
                {
                    // feature 100: this is the worker thread - SetWindowTextW sent WM_SETTEXT to the
                    // code-page window, which stored '?' for a name outside the code page; the window's
                    // own thread sets the title exactly (same synchronous send as before)
                    SendMessage(MainWindow, WM_USER_SETTITLEW, 0, (LPARAM)wBuf);
                    free(wBuf);
                }
                else if (buf != NULL)
                    SalSetWindowTextU8(MainWindow, buf); // not UTF-8 (cannot happen since feature 102)
                free(buf);
                PostMessage(MainWindow, WM_USER_WORKERNOTIFIES, WN_CBINIT_FINISHED, 0);
            }
        }
        else
        {
            switch (ret)
            {
            case 1:
            case 2:
                CException::Raise(IDS_ACCESFILE, GetLastError(), Files[ret - 1].Name);
            case 3:
                throw CException(LoadStrU8(IDS_LOWMEM)); // feature 102: UTF-8 (WN_ERROR text)
            case 4:
                throw CAbortByUserException(); // cancel
            }
        }
    }
}

// Finds the first difference. Do we really need this function?
int CFilecompWorker::CompareBinaryFilesAux(CCachedFile (&cf)[2], QWORD& changeOffs)
{
    CALL_STACK_MESSAGE_NONE
    unsigned int blokSize = cf[0].GetMinViewSize();
    DWORD size, tickCount = GetTickCount() - 1000;
    QWORD remain = __min(Files[0].Size, Files[1].Size);
    QWORD offset = 0, totalSize;
    LPBYTE ptr0, ptr1, start, end;
    int ret = 0, pct = 0;

    totalSize = remain;

    while (remain)
    {
        size = (DWORD)__min(blokSize, remain);

        int newPct = (int)((100 * (totalSize - remain)) / totalSize);

        if (pct != newPct)
        {
            if ((GetTickCount() - tickCount) > 500)
            {
                tickCount = GetTickCount();
                pct = newPct;
                SendMessage(MainWindow, WM_USER_WORKERNOTIFIES, WN_SET_PROGRESS, MAKELPARAM(pct, 0));
            }
        }

        ptr0 = cf[0].ReadBuffer(offset, size, CancelFlag);
        if (!ptr0)
            return CancelFlag ? -3 : -2;

        ptr1 = cf[1].ReadBuffer(offset, size, CancelFlag);
        if (!ptr1)
            return CancelFlag ? -3 : -1;

        start = ptr0;
        end = ptr0 + size;
        if (size > sizeof(int) - 1)
        {
            end -= sizeof(int) - 1;
            while (ptr0 < end && *(int*)ptr0 == *(int*)ptr1)
                ptr0 += sizeof(int), ptr1 += sizeof(int);
            end += sizeof(int) - 1;
        }

        while (ptr0 < end && *ptr0 == *ptr1)
            ptr0++, ptr1++;

        if (ptr0 < end)
        {
            ret = 1;
            break;
        }

        remain -= size;
        offset += size;

        if (CancelFlag)
            return -3;
    }

    if (ret)
        changeOffs = ptr0 - start + offset;
    else
    {
        if (Files[0].Size != Files[1].Size)
        {
            changeOffs = __min(Files[0].Size, Files[1].Size);
            ret = 1;
        }
    }

    if (!ret)
    {
        // The files are equal -> set progress to 100%
        SendMessage(MainWindow, WM_USER_WORKERNOTIFIES, WN_SET_PROGRESS, MAKELPARAM(100, 0));
    }
    return ret;
}

int CFilecompWorker::FindDifferencesBody(CCachedFile (&cf)[2], QWORD changeOffs, CBinaryChanges& changes)
{
    CALL_STACK_MESSAGE1("CFilecompWorker::FindDifferencesBody(, , )");

    unsigned int blokSize = cf[0].GetMinViewSize();
    QWORD remain, totalSize;
    QWORD offset = changeOffs;
    LPBYTE ptr0, ptr1, start, end;
    QWORD offsetSave;
    QWORD lenghtSave;
    int pct = 0;
    DWORD lastChangesSize = -1;
    DWORD tickCount = GetTickCount() - 1000;

    totalSize = __min(Files[0].Size, Files[1].Size);

    for (;;)
    {
        // determine the length of the difference
        // offset points to the start of the difference

        offsetSave = offset;
        remain = totalSize - offset;
        while (remain)
        {
            int newPct = (int)((100 * (totalSize - remain)) / totalSize);

            if (pct != newPct || lastChangesSize != changes.size())
            {
                if ((GetTickCount() - tickCount) > 500)
                {
                    tickCount = GetTickCount();
                    pct = newPct;
                    lastChangesSize = (DWORD)changes.size();
                    SendMessage(MainWindow, WM_USER_WORKERNOTIFIES, WN_SET_PROGRESS, MAKELPARAM(pct, lastChangesSize));
                }
            }

            DWORD size = (DWORD)__min(blokSize, remain);

            ptr0 = cf[0].ReadBuffer(offset, size, CancelFlag);
            if (!ptr0)
                return CancelFlag ? 4 : 1;

            ptr1 = cf[1].ReadBuffer(offset, size, CancelFlag);
            if (!ptr1)
                return CancelFlag ? 4 : 2;

            start = ptr0;
            end = ptr0 + size;

            while (ptr0 < end && *ptr0 != *ptr1)
                ptr0++, ptr1++;

            if (ptr0 < end)
                break;

            remain -= size;
            offset += size;

            if (CancelFlag)
                return 4;
        }

        if (remain)
        {
            lenghtSave = (ptr0 - start + offset) - offsetSave;
        }
        else
        {
            if (Files[0].Size != Files[1].Size)
            {
                lenghtSave = __max(Files[0].Size, Files[1].Size) - offsetSave;
            }
            else
            {
                lenghtSave = Files[0].Size - offsetSave;
            }
        }

        if (lenghtSave)
        {
            changes.push_back(CBinaryChange(offsetSave, lenghtSave));
            if (changes.size() == MaxBinChanges)
                break; // stop searching; we already have plenty
            HWND hComboWnd = (HWND)SendMessage(MainWindow, WM_USER_WORKERNOTIFIES, WN_GET_CHANGESCOMBO, NULL);
            if (hComboWnd)
            {
                TCHAR report[500], buf1[32], buf2[32], fmt[400];
                int digits = ComputeAddressCharWidth(Files[0].Size, Files[1].Size);
                SG->ExpandPluralString(fmt, SizeOf(fmt), LoadStrU8(IDS_BINREPORT1), 1, &CQuadWord().SetUI64(lenghtSave));
                _stprintf(report, fmt, changes.size(),
                          _ui64toa(lenghtSave, buf1, 10),
                          QWord2Ascii(offsetSave, buf2, digits));
                if (changes.size() == 1)
                    SendMessage(hComboWnd, CB_RESETCONTENT, 0, 0); // Hack
                LRESULT ret = SalSendTextU8(hComboWnd, CB_ADDSTRING, 0, report);
                if (changes.size() == 1)
                    SendMessage(hComboWnd, CB_SETCURSEL, 0, 0); // Hack
                if (ret == CB_ERR || ret == CB_ERRSPACE)
                {
                    TRACE_E("CB_ADDSTRING has failed");
                    break;
                }
            }
            CBinaryChange* change = &changes.back();
            SendMessage(MainWindow, WM_USER_WORKERNOTIFIES, WN_ADD_CHANGE, (LPARAM)change);
        }
        else
            break;

        // look for the start of the next difference
        offset = changes.back().Offset + changes.back().Length; // starts after the last difference
        if (offset >= totalSize)
            break; // already at the end of the file
        remain = totalSize - offset;

        while (remain)
        {
            int newPct = (int)((100 * (totalSize - remain)) / totalSize);

            if (pct != newPct || lastChangesSize != changes.size())
            {
                if ((GetTickCount() - tickCount) > 500)
                {
                    tickCount = GetTickCount();
                    pct = newPct;
                    lastChangesSize = (DWORD)changes.size();
                    SendMessage(MainWindow, WM_USER_WORKERNOTIFIES, WN_SET_PROGRESS, MAKELPARAM(pct, lastChangesSize));
                }
            }

            // compare data in blocks of the requested size
            DWORD size = (DWORD)__min(blokSize, remain);

            ptr0 = cf[0].ReadBuffer(offset, size, CancelFlag);
            if (!ptr0)
                return CancelFlag ? 4 : 1;

            ptr1 = cf[1].ReadBuffer(offset, size, CancelFlag);
            if (!ptr1)
                return CancelFlag ? 4 : 2;

            start = ptr0;
            end = ptr0 + size;
            if (size > sizeof(int) - 1)
            {
                end -= sizeof(int) - 1;
                while (ptr0 < end && *(int*)ptr0 == *(int*)ptr1)
                    ptr0 += sizeof(int), ptr1 += sizeof(int);
                end += sizeof(int) - 1;
            }

            while (ptr0 < end && *ptr0 == *ptr1)
                ptr0++, ptr1++;

            if (ptr0 < end)
                break;

            remain -= size;
            offset += size;

            if (CancelFlag)
                return 4;
        }

        if (remain)
        {
            offset = ptr0 - start + offset; // offset now points to the start of the next difference
        }
    }

    return 0; // success
}

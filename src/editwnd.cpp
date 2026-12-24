// SPDX-FileCopyrightText: 2023 Open Salamander Authors
// SPDX-License-Identifier: GPL-2.0-or-later
// CommentsTranslationProject: TRANSLATED

#include "precomp.h"

#include "cfgdlg.h"
#include "mainwnd.h"
#include "plugins.h"
#include "fileswnd.h"
#include "editwnd.h"
#include "stswnd.h"
#include "salurlpwd.h" // feature 085
#include "salclip.h"   // feature 516
#include "shellib.h"   // feature 516: SalGetDropFirstPathU8
#include "salcomspec.h" // feature 526
#include "common/salexactpath.h" // feature 542
#include <uxtheme.h>

#include <Shlwapi.h>

//*****************************************************************************
//
// InstallWordBreakProc
//
// ensures the cursor stops at backslashes in paths
//
// Implementation hack to work around stupid Windows behavior.
// Extracted and rewritten in C from IE 5.5 / BROWSEUI.DLL.
//

BOOL IsCharacterDelimiter(char ch)
{
    return ch == ' ' || ch == '/' || ch == '\\' || ch == ';' || ch == ',' || ch == '.';
}

int CALLBACK
EditWordBreakProc(LPTSTR text, int current, int textLen, int code)
{
    CALL_STACK_MESSAGE5("EditWordBreakProc(%s, %d, %d, %d)", text, current, textLen, code);
    if (textLen == 0)
        return 0;
    static BOOL gRightBreak = FALSE;
    BOOL ebp_8 = FALSE;
    char* ebp_10 = NULL;
    char* esi = text + current;
    switch (code)
    {
    case WB_LEFT:
    {
        do
        {
            esi = CharPrev(text, esi);
            if (esi == text)
                break;
            if (!IsCharacterDelimiter(*esi))
            {
                gRightBreak = FALSE;
                ebp_8 = TRUE;
                continue;
            }
            if (gRightBreak)
                break;
            if (ebp_8)
                break;
        } while (1);
        if (esi - text <= 0)
            return 0;
        if (esi - text >= textLen)
            return (int)(esi - text);
        return (int)(esi - text + 1);
    }

    case WB_RIGHT:
    {
        gRightBreak = FALSE;
        BOOL edi = !IsCharacterDelimiter(*esi);
        ebp_10 = text + textLen;
        if (esi == ebp_10)
            return (int)(esi - text);
        do
        {
            esi = CharNext(esi);
            if (esi == ebp_10)
                return (int)(esi - text);

            if (IsCharacterDelimiter(*esi))
                edi = FALSE;
            else if (!edi)
                return (int)(esi - text);
        } while (1);
        return 0;
    }

    case WB_ISDELIMITER:
    {
        gRightBreak = TRUE;
        return IsCharacterDelimiter(text[current]);
    }
    }
    return textLen;
}

// feature 093: word breaking on the UTF-16 text itself; 'current', 'textLen' and
// the result are UTF-16 units, as a comctl32 6 edit control counts them (the
// former conversion to the code page moved every offset behind a character
// outside the BMP). 'rightBreak' is the state between a WB_ISDELIMITER and
// the following WB_LEFT call.
static BOOL IsCharacterDelimiterW(WCHAR ch)
{
    return ch == L' ' || ch == L'/' || ch == L'\\' || ch == L';' || ch == L',' || ch == L'.';
}

static int EditWordBreakW(const WCHAR* text, int current, int textLen, int code, BOOL* rightBreak)
{
    if (textLen == 0)
        return 0;
    BOOL nonDelimSeen = FALSE;
    int pos = current;
    switch (code)
    {
    case WB_LEFT:
    {
        do
        {
            if (pos > 0)
                pos--;
            if (pos == 0)
                break;
            if (!IsCharacterDelimiterW(text[pos]))
            {
                *rightBreak = FALSE;
                nonDelimSeen = TRUE;
                continue;
            }
            if (*rightBreak)
                break;
            if (nonDelimSeen)
                break;
        } while (1);
        if (pos <= 0)
            return 0;
        if (pos >= textLen)
            return pos;
        return pos + 1;
    }

    case WB_RIGHT:
    {
        *rightBreak = FALSE;
        if (pos >= textLen)
            return pos;
        BOOL inWord = !IsCharacterDelimiterW(text[pos]);
        do
        {
            pos++;
            if (pos >= textLen)
                return pos;

            if (IsCharacterDelimiterW(text[pos]))
                inWord = FALSE;
            else if (!inWord)
                return pos;
        } while (1);
        return 0;
    }

    case WB_ISDELIMITER:
    {
        *rightBreak = TRUE;
        return current >= 0 && current < textLen && IsCharacterDelimiterW(text[current]);
    }
    }
    return textLen;
}

int CALLBACK
EditWordBreakProcUNICODE(LPTSTR text, int current, int textLen, int code)
{
    CALL_STACK_MESSAGE4("EditWordBreakProcUNICODE(, %d, %d, %d)", current, textLen, code);
    static BOOL gRightBreak = FALSE;
    return EditWordBreakW((const WCHAR*)text, current, textLen, code, &gRightBreak);
}

const char* BACKSPACE_SUBCLASSPROC = "SALBSSubClass";
int CALLBACK EditWordBreakProc(LPTSTR text, int current, int textLen, int code);

LRESULT CALLBACK
BSHandlerSubclassProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam)
{
    WNDPROC OldWndProc = (WNDPROC)GetProp(hwnd, BACKSPACE_SUBCLASSPROC);
    if (OldWndProc == NULL)
    {
        TRACE_E("BSHandlerSubclassProc: OldWndProc == NULL");
        return 0;
    }
    switch (message)
    {
    case WM_CHAR:
    {
        if (wParam == 127) // discard the "Ctrl+Backspace" character
            return 0;      // we handled it
        break;
    }

    case WM_KEYDOWN:
    {
        // handles Ctrl+Backspace for deleting a word
        if (wParam == VK_BACK)
        {
            BOOL controlPressed = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
            BOOL altPressed = (GetKeyState(VK_MENU) & 0x8000) != 0;
            BOOL shiftPressed = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
            if (controlPressed && !altPressed && !shiftPressed)
            {
                int iStart, iEnd;
                SendMessage(hwnd, EM_GETSEL, (WPARAM)&iStart, (LPARAM)&iEnd);

                // if a selection exists, cancel it and move the cursor to the end
                if (iStart != iEnd)
                {
                    SendMessage(hwnd, EM_SETSEL, iEnd, iEnd);
                    iStart = iEnd;
                }
                if (CCVerMajor >= 6)
                {
                    // feature 093: the control counts UTF-16 units, so the word is
                    // looked up in the wide text (as EditWordBreakProcUNICODE does)
                    WCHAR buffW[10000];
                    if (GetWindowTextLengthW(hwnd) >= 10000 - 1)
                        break;
                    buffW[0] = 0;
                    SendMessageW(hwnd, WM_GETTEXT, 10000, (LPARAM)buffW);
                    BOOL rightBreak = FALSE;
                    iStart = EditWordBreakW(buffW, iStart, iStart + 1, WB_LEFT, &rightBreak);
                    SendMessageW(hwnd, EM_SETSEL, iStart, iEnd);
                    SendMessageW(hwnd, EM_REPLACESEL, TRUE, (LPARAM)L"");
                    return 0; // we handled it
                }
                //          if (iStart == iEnd) // nothing can't be selected
                //          {
                char buff[10000];
                int len = GetWindowTextLength(hwnd);
                if (len >= 10000 - 1)
                    break;
                // code-page text: only the borders of words, the old common controls
                SendMessage(hwnd, WM_GETTEXT, 10000, (LPARAM)buff);

                // delete the word
                iStart = EditWordBreakProc(buff, iStart, iStart + 1, WB_LEFT);
                SendMessage(hwnd, EM_SETSEL, iStart, iEnd);
                SendMessage(hwnd, EM_REPLACESEL, TRUE, (LPARAM) "");
                //          }
                return 0; // we handled it
            }
        }
        break;
    }

    case WM_DESTROY:
    {
        // clean up the stored OldWndProc. feature 015: use the W variant for a
        // Unicode control so it is not flipped to ANSI on the way out.
        if (IsWindowUnicode(hwnd))
            SetWindowLongPtrW(hwnd, GWLP_WNDPROC, (LONG_PTR)OldWndProc);
        else
            // code-page text: the control is a code-page one
            SetWindowLongPtr(hwnd, GWLP_WNDPROC, (LONG_PTR)OldWndProc);

        RemoveProp(hwnd, BACKSPACE_SUBCLASSPROC);
        break;
    }
    }
    // feature 015: forward through the matching (W/A) CallWindowProc so a Unicode
    // control keeps delivering wide text (otherwise its content is down-converted
    // to the ANSI code page and non-ANSI characters become '?')
    return IsWindowUnicode(hwnd) ? CallWindowProcW(OldWndProc, hwnd, message, wParam, lParam)
                                 : CallWindowProc(OldWndProc, hwnd, message, wParam, lParam);
}

// we don't use WinLib's subclass so we don't step on its toes
// (some windows we need to attach may already be or will be under WinLib)
BOOL AttachBackspaceHandler(HWND hwndEdit)
{
    // feature 015: preserve the control's Unicode state. SetWindowLongPtr (ANSI)
    // would flip a Unicode edit (e.g. a combo edit in a Unicode dialog) to ANSI,
    // which down-converts non-ANSI text to '?'. Use the W variants when Unicode.
    BOOL unicode = IsWindowUnicode(hwndEdit);
    WNDPROC oldWndProc = (WNDPROC)(unicode ? GetWindowLongPtrW(hwndEdit, GWLP_WNDPROC)
                                           : GetWindowLongPtr(hwndEdit, GWLP_WNDPROC));
    if (SetProp(hwndEdit, BACKSPACE_SUBCLASSPROC, (HANDLE)oldWndProc))
    {
        if (unicode)
            SetWindowLongPtrW(hwndEdit, GWLP_WNDPROC, (LONG_PTR)BSHandlerSubclassProc);
        else
            // code-page text: the control is a code-page one
            SetWindowLongPtr(hwndEdit, GWLP_WNDPROC, (LONG_PTR)BSHandlerSubclassProc);
        return TRUE;
    }
    return FALSE;
}

BOOL InstallWordBreakProc(HWND hWindow)
{
    CALL_STACK_MESSAGE2("InstallWordBreakProc(0x%p)", hWindow);

    if (hWindow == NULL)
    {
        TRACE_E("InstallWordBreakProc: hWindow == NULL");
        return FALSE;
    }

    char className[31];
    className[0] = 0;
    if (GetClassName(hWindow, className, 30) == 0 || StrICmp(className, "edit") != 0)
    {
        // might be a combobox, so try grabbing its internal edit control
        hWindow = GetWindow(hWindow, GW_CHILD);
        if (hWindow == NULL || GetClassName(hWindow, className, 30) == 0 || StrICmp(className, "edit") != 0)
        {
            TRACE_E("InstallWordBreakProc: edit window was not found ClassName is " << className);
            return FALSE;
        }
    }
    // Under Windows XP and .NET with common controls 6, EditWordBreakProc receives UNICODE text
    if (CCVerMajor >= 6)
        SendMessage(hWindow, EM_SETWORDBREAKPROC, NULL, (LPARAM)EditWordBreakProcUNICODE);
    else
        SendMessage(hWindow, EM_SETWORDBREAKPROC, NULL, (LPARAM)EditWordBreakProc);

    // enable Ctrl+Backspace deletion by words
    if (!AttachBackspaceHandler(hWindow))
        TRACE_E("AttachBackspaceHandler on hWnd=0x" << hWindow);

    return TRUE;
}

// returns TRUE if this is the "cd *" command
BOOL IsChangeDirAttempt(const char* text)
{
    while (*text == ' ')
        text++;
    return StrNICmp(text, "cd ", 3) == 0;
}

// feature 526: the command shell (COMSPEC) in UTF-8, whole, without quotes; an empty 'shell' = COMSPEC
// is not set. FALSE when memory is low. The A call gave another name for a shell in a folder with
// letters outside the code page, and no typed command ran.
static BOOL GetComSpecU8(CSalHeapString& shell)
{
    DWORD size = SalGetEnvVarU8("COMSPEC", NULL, 0); // including the terminator; 0 = not set
    if (size == 0)
        return GetLastError() != ERROR_NOT_ENOUGH_MEMORY && SalShellPathFromComSpec("", shell);
    CSalHeapString value;
    if (!value.Copy("", size))
        return FALSE;
    DWORD len = SalGetEnvVarU8("COMSPEC", value.Get(), (DWORD)value.Size());
    if (len == 0 || len >= (DWORD)value.Size())
        return FALSE; // memory is low (the value was there a moment ago)
    return SalShellPathFromComSpec(value.Get(), shell);
}

int GetCmdLineLimit()
{
    /*
  Measured limits when launching via COMSPEC:
    (4094 + length of the exe string)  W2K (not dependent on COMSPEC length)
    (8190 + length of the exe string)  XP (not dependent on COMSPEC length)
    8156                             Vista + Win7 with COMSPEC=C:\Windows\system32\cmd.exe (depends on COMSPEC lenght: longer COMSPEC = smaller limit)
*/

#if SALCMDLINE_MAXLEN != 8192 // maximum value that GetCmdLineLimit() can return
#pragma message(__FILE__ " ERROR: SALCMDLINE_MAXLEN != 8192. SALCMDLINE_MAXLEN and GetCmdLineLimit() must contain the same maximal value!")
#endif

    if (WindowsXP64AndLater) // XP64 + Vista + Win7 + ...
    {
        CSalHeapString shell; // empty when COMSPEC is not set (running a command is then refused aloud)
        GetComSpecU8(shell);
        return SalShellCommandLimit(shell.Text()); // salcomspec.h: in UTF-16 units
    }
    else
        return 8192; // XP
}

//
// ****************************************************************************
// CEditLine
//

CEditLine::CEditLine()
    : CWindow(ooStatic)
{
    SkipCharacter = FALSE;
    SelChangeDisabled = FALSE;
}

void CEditLine::InsertText(const char* s)
{
    // feature 069 (F-P6-04): 's' is UTF-8 (a panel name or path) and must be
    // converted and sent wide: sent through the ANSI SendMessage its bytes
    // landed in the control as individual code-page characters.
    // feature 093: the control is a Unicode control, so the text arrives as it
    // is, also characters outside the code page; offsets are UTF-16 units.
    SalSendTextU8(HWindow, EM_REPLACESEL, TRUE, s);
}

BOOL SkipNextSysCharacter = FALSE;

LRESULT
CEditLine::WindowProc(UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    SLOW_CALL_STACK_MESSAGE4("CEditLine::WindowProc(0x%X, 0x%IX, 0x%IX)", uMsg, wParam, lParam);
    switch (uMsg)
    {
    case WM_CHAR:
    {
        if (MainWindow->HasLockedUI())
            return 0;
        if (MainWindow->EditWindow->Dropped())
            break;

        if (SkipCharacter)
            return 0;
        // feature 093: wParam is a UTF-16 unit (Unicode control); cut to a byte,
        // U+0109 would be a Tab and U+010D an Enter
        switch (wParam)
        {
        case '\t': // change panel
        {
            MainWindow->ChangePanel();
            return 0;
        }

        case '\r':
        {
            if (SendMessage(HWindow, WM_GETTEXTLENGTH, 0, 0) == 0)
                MainWindow->GetActivePanel()->CtrlPageDnOrEnter(VK_RETURN);
            else
            {
                char cmdLine[SALCMDLINE_MAXLEN + 1];
                // feature 093: a command whose UTF-8 form does not fit the buffer is
                // refused - SalGetWindowTextU8 would cut it and the cut text would run
                BOOL cmdFits = TRUE;
                int cmdUnits = GetWindowTextLengthW(HWindow) + 1;
                WCHAR* cmdLineW = (WCHAR*)malloc(cmdUnits * sizeof(WCHAR));
                if (cmdLineW != NULL)
                {
                    cmdLineW[0] = 0;
                    GetWindowTextW(HWindow, cmdLineW, cmdUnits);
                    cmdFits = SalWToU8(cmdLineW, -1, cmdLine, SALCMDLINE_MAXLEN + 1) != 0;
                    free(cmdLineW);
                }
                else
                    SalGetWindowTextU8(HWindow, cmdLine, SALCMDLINE_MAXLEN + 1); // command line is UTF-8 (feature 005)
                if (!cmdFits)
                {
                    SalMessageBox(HWindow, LoadStrU8(IDS_TOOLONGPATH), LoadStrU8(IDS_ERROREXECCMDLINE),
                                  MB_OK | MB_ICONEXCLAMATION);
                    return 0;
                }

                MainWindow->SetDefaultDirectories();

                char command[SALCMDLINE_MAXLEN + 1];
                command[0] = 0;
                int selFrom = 0;
                int selTo = 0;

                BOOL executed = FALSE;
                CFilesWindow* panel = MainWindow->GetActivePanel();
                if (panel->Is(ptDisk)) // running commands on disk -> executed in DOS Prompt
                {
                    // users coming from TC and other file managers tend to change the panel path via the command line
                    // we'll try to break this habit
                    if (IsChangeDirAttempt(cmdLine))
                    {
                        if (Configuration.CnfrmChangeDirTC)
                        {
                            BOOL dontShow = !Configuration.CnfrmChangeDirTC;

                            MSGBOXEX_PARAMS params;
                            memset(&params, 0, sizeof(params));
                            params.HParent = HWindow;
                            params.Flags = MB_OK | MB_ICONINFORMATION;
                            params.Caption = LoadStrU8(IDS_INFOTITLE);
                            params.Text = LoadStrU8(IDS_CHANGEDIR_TC_HINT);
                            params.CheckBoxText = LoadStrU8(IDS_DONTSHOWAGAIN2);
                            params.CheckBoxValue = &dontShow;
                            SalMessageBoxEx(&params);
                            Configuration.CnfrmChangeDirTC = !dontShow;
                        }
                        // let the command fall through to the shell so the message box text stays simple
                    }

                    if (SalPathWin32Alters(panel->GetPath())) // feature 542: the command would run in another folder ('dir.' -> 'dir')
                    {
                        ShowShellNameRefused(HWindow, panel->GetPath());
                        return 0;
                    }

                    CSalHeapString shell; // feature 526: salcomspec.h
                    if (!GetComSpecU8(shell))
                    {
                        SalMessageBox(HWindow, GetErrorText(ERROR_NOT_ENOUGH_MEMORY),
                                      LoadStrU8(IDS_ERROREXECCMDLINE), MB_OK | MB_ICONEXCLAMATION);
                        return 0;
                    }
                    if (shell.Text()[0] == 0) // it was started as " /C ..." and failed with "parameter is incorrect"
                    {
                        SalMessageBox(HWindow, LoadStrU8(IDS_PACKERR_COMSPEC),
                                      LoadStrU8(IDS_ERROREXECCMDLINE), MB_OK | MB_ICONEXCLAMATION);
                        return 0;
                    }

                    if (SystemPolicies.GetMyRunRestricted() &&
                        (!SystemPolicies.GetMyCanRun(shell.Get()) || !SystemPolicies.GetMyCanRun(cmdLine)))
                    {
                        MSGBOXEX_PARAMS params;
                        memset(&params, 0, sizeof(params));
                        params.HParent = HWindow;
                        params.Flags = MSGBOXEX_OK | MSGBOXEX_HELP | MSGBOXEX_ICONEXCLAMATION;
                        params.Caption = LoadStrU8(IDS_POLICIESRESTRICTION_TITLE);
                        params.Text = LoadStrU8(IDS_POLICIESRESTRICTION);
                        params.ContextHelpId = IDH_GROUPPOLICY;
                        params.HelpCallback = MessageBoxHelpCallback;
                        SalMessageBoxEx(&params);
                        return 0;
                    }

                    panel->UserWorkedOnThisPath = TRUE;

                    BOOL setWait = (GetCursor() != LoadCursor(NULL, IDC_WAIT)); // is it already waiting?
                    HCURSOR oldCur;
                    if (setWait)
                        oldCur = SetCursor(LoadCursor(NULL, IDC_WAIT));

                    // so that the shell closes / stays active
                    BOOL keepOpen = !((Configuration.CloseShell != 0) ^ ((GetKeyState(VK_MENU) & 0x8000) != 0));
                    CSalHeapString cmd;
                    BOOL cmdLowMem = !SalShellCommandLine(shell.Get(), cmdLine, keepOpen, cmd);
                    // the limit of the edit line comes from the COMSPEC of its creation; it may be another now
                    BOOL cmdTooLong = !cmdLowMem && (!SalCommandLineFits(cmd.Get()) ||
                                                     SalUtf16UnitsU8(cmdLine) > SalShellCommandLimit(shell.Get()));

                    STARTUPINFO si;
                    memset(&si, 0, sizeof(STARTUPINFO));
                    si.cb = sizeof(STARTUPINFO);
                    si.lpTitle = LoadStrU8(IDS_COMMANDSHELL);
                    si.dwFlags = STARTF_USESHOWWINDOW;
                    POINT p;
                    if (MultiMonGetDefaultWindowPos(MainWindow->HWindow, &p))
                    {
                        // if the main window is on another monitor, we should open
                        // the created window there as well, ideally at the default position (same as on the primary)
                        si.dwFlags |= STARTF_USEPOSITION;
                        si.dwX = p.x;
                        si.dwY = p.y;
                    }
                    si.wShowWindow = SW_SHOWNORMAL;

                    PROCESS_INFORMATION pi;

                    BOOL proc_ret = FALSE;
                    DWORD err = cmdLowMem ? ERROR_NOT_ENOUGH_MEMORY : 0;
                    if (!cmdTooLong && !cmdLowMem)
                    {
                        CALL_STACK_MESSAGE3("CEditLine::WindowProc::CreateProcess(, %s, , , , , , %s, ,)",
                                            strlen(cmd.Get()) > 300 ? "(very long cmd)" : cmd.Get(),
                                            MainWindow->GetActivePanel()->GetPath());
                        proc_ret = SalCreateProcess(NULL, cmd.Get(), NULL, NULL, FALSE,
                                                    CREATE_DEFAULT_ERROR_MODE | NORMAL_PRIORITY_CLASS,
                                                    NULL, MainWindow->GetActivePanel()->GetPath(), &si, &pi);
                        err = GetLastError();
                    }
                    if (cmdTooLong || !proc_ret)
                    {
                        SalMessageBox(HWindow, cmdTooLong ? LoadStrU8(IDS_TOOLONGPATH) : GetErrorText(err),
                                      LoadStrU8(IDS_ERROREXECCMDLINE), MB_OK | MB_ICONEXCLAMATION);
                    }
                    else
                    {
                        HANDLES(CloseHandle(pi.hProcess));
                        HANDLES(CloseHandle(pi.hThread));
                        executed = TRUE;
                    }
                    if (setWait)
                        SetCursor(oldCur);
                }
                else
                {
                    if (panel->Is(ptPluginFS) && panel->GetPluginFS()->NotEmpty() &&
                        panel->GetPluginFS()->IsServiceSupported(FS_SERVICE_COMMANDLINE))
                    { // executing commands from FS
                        lstrcpyn(command, cmdLine, SALCMDLINE_MAXLEN + 1);

                        panel->UserWorkedOnThisPath = TRUE;

                        // lower the thread priority to "normal" (so the operations do not burden the machine too much)
                        SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_NORMAL);

                        if (panel->GetPluginFS()->ExecuteCommandLine(HWindow, command, selFrom, selTo))
                        {
                            executed = TRUE;
                        }

                        // increase the thread priority again once the operation has finished
                        SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_ABOVE_NORMAL);
                    }
                }

                // also add the command to history
                if (executed)
                {
                    if (Configuration.EnableCmdLineHistory)
                    {
                        char** history = Configuration.EditHistory;
                        int from = EDIT_HISTORY_SIZE - 1;
                        int i;
                        for (i = 0; i < EDIT_HISTORY_SIZE; i++)
                            if (history[i] != NULL)
                                if (strcmp(history[i], cmdLine) == 0)
                                {
                                    from = i;
                                    break;
                                }
                        if (from > 0)
                        {
                            char* text = (char*)malloc(strlen(cmdLine) + 1);
                            if (text != NULL)
                            {
                                free(history[from]);
                                for (i = from - 1; i >= 0; i--)
                                    history[i + 1] = history[i];
                                history[0] = text;
                                strcpy(history[0], cmdLine);
                            }
                        }
                        // feature 085 (F1): the command ran as typed; its history entry
                        // loses the password of every "scheme://user:password@host" in it
                        SalStripHistoryPasswords(history, EDIT_HISTORY_SIZE, SalStripCommandLinePasswords);
                    }
                    MainWindow->EditWindow->FillHistory();

                    int l = (int)strlen(command);
                    if (selFrom < 0)
                        selFrom = 0;
                    if (selFrom > l)
                        selFrom = l;
                    if (selTo < 0)
                        selTo = 0;
                    if (selTo > l)
                        selTo = l;
                    SalSetWindowTextU8(HWindow, command); // command line is UTF-8 (feature 005)
                    // feature 093: the plug-in counts bytes of 'command', the control UTF-16 units
                    int unitFrom = SalU8OffsetToW(command, selFrom);
                    int unitTo = SalU8OffsetToW(command, selTo);
                    if (unitFrom < 0 || unitTo < 0) // legacy code-page text: a byte is a character
                    {
                        unitFrom = selFrom;
                        unitTo = selTo;
                    }
                    SendMessage(HWindow, EM_SETSEL, unitFrom, unitTo);
                }
            }
            return 0;
        }
        }
        break;
    }

    case WM_COPY:
    case WM_CUT:
    case WM_DESTROYCLIPBOARD:
    {
        // clipboard changed -> trigger recalculation of clipboard function enablers
        IdleRefreshStates = TRUE;  // force a status variable check on the next Idle
        IdleCheckClipboard = TRUE; // request clipboard check as well
        break;
    }

    case WM_KILLFOCUS:
    {
        SelChangeDisabled = TRUE;
        LRESULT res = CWindow::WindowProc(uMsg, wParam, lParam);
        SelChangeDisabled = FALSE;
        return res;
    }

    case WM_SETFOCUS:
    {
        SelChangeDisabled = TRUE;
        LRESULT res = CWindow::WindowProc(uMsg, wParam, lParam);
        SelChangeDisabled = FALSE;
        return res;
    }

    case EM_SETSEL:
    {
        if (SelChangeDisabled)
            return 0;
        break;
    }

    case WM_LBUTTONDOWN:
    case WM_RBUTTONDOWN:
    case WM_MBUTTONDOWN:
    case WM_LBUTTONDBLCLK:
    case WM_LBUTTONUP:
    case WM_RBUTTONUP:
    case WM_MBUTTONUP:
    case WM_SETCURSOR:
    {
        if (MainWindow->HasLockedUI())
            return 0;
        break;
    }

    case WM_MOUSEHWHEEL:
    case WM_MOUSEWHEEL:
    {
        if (MainWindow->HasLockedUI())
            return 0;
        // 7.10.2009 - AS253_B1_IB34: Manison reported that horizontal scrolling didn't work under Windows Vista.
        // It worked for me (via this method). After installing IntelliPoint drivers v7 (previously I had no special drivers
        // on Vista x64) WM_MOUSEHWHEEL messages stopped passing through the hook and flowed directly
        // to the focused window; I disabled the hook and now we must catch the messages in windows that may get focus
        // so the forwarding continues.
        // 30.11.2012 - someone on the forum reported that WM_MOUSEHWHEEL no longer flows through the message hook (the same as
        // Manison previously had with WM_MOUSEHWHEEL): https://forum.altap.cz/viewtopic.php?f=24&t=6039
        // so now we also catch the message in each window where it can flow to (depends on focus)
        // and then route it so it reaches the window under the cursor as we've always done

        // if the message arrived "recently" through the other channel, ignore this one
        if (MouseWheelMSGThroughHook && MouseWheelMSGTime != 0 && (GetTickCount() - MouseWheelMSGTime < MOUSEWHEELMSG_VALID))
            return 0;
        MouseWheelMSGThroughHook = FALSE;
        MouseWheelMSGTime = GetTickCount();

        MSG msg;
        DWORD pos = GetMessagePos();
        msg.pt.x = GET_X_LPARAM(pos);
        msg.pt.y = GET_Y_LPARAM(pos);
        msg.lParam = lParam;
        msg.wParam = wParam;
        msg.hwnd = HWindow;
        msg.message = uMsg;
        PostMouseWheelMessage(&msg);
        return 0;
    }

    case WM_USER_MOUSEWHEEL:
    {
        // suppress default processing
        return 0;
    }

    case WM_SYSKEYUP:
    case WM_KEYUP:
    {
        if (MainWindow->HasLockedUI())
            return 0;
        if (MainWindow->EditWindow->Dropped())
            break;
        SkipCharacter = FALSE;
        break;
    }

    case WM_SYSCOMMAND:
    {
        if (MainWindow->HasLockedUI())
            return 0;
        if (MainWindow->EditWindow->Dropped())
            break;
        if (SkipCharacter)
            return 0;
        break;
    }

    case WM_SYSCHAR:
    {
        if (MainWindow->HasLockedUI())
            return 0;
        if (SkipNextSysCharacter)
        {
            SkipNextSysCharacter = FALSE;
            return FALSE;
        }
        return TRUE;
    }

    case WM_SYSKEYDOWN:
    case WM_KEYDOWN:
    {
        if (MainWindow->HasLockedUI())
            return 0;
        SkipCharacter = FALSE;
        BOOL controlPressed = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
        BOOL altPressed = (GetKeyState(VK_MENU) & 0x8000) != 0;
        BOOL shiftPressed = (GetKeyState(VK_SHIFT) & 0x8000) != 0;

        if (!IsWindowEnabled(MainWindow->HWindow))
            return 0;

        // set the panel variable SelectedItems so that selection via Shift+arrows works
        // when the focus is here in the edit line
        CFilesWindow* panel = MainWindow->GetActivePanel();
        BOOL firstPress = (lParam & 0x40000000) == 0;
        // j.r.: Dusek found an issue where UP wasn't paired with DOWN
        // therefore I introduce a check for the first press of the SHIFT key
        if (wParam == VK_SHIFT && firstPress && panel->Dirs->Count + panel->Files->Count > 0)
        {
            panel->SelectItems = !panel->GetSel(panel->FocusedIndex);
            panel->TreeShiftPressed(); // feature 454
        }

        if (MainWindow->EditWindow->Dropped())
            break;
        else
        {
            if (wParam == VK_UP || wParam == VK_DOWN)
            {
                // Alt - let the listbox pop up
                if (!controlPressed && altPressed && !shiftPressed)
                    break;
                // Control - scroll without popping up the listbox
                if (controlPressed && !altPressed && !shiftPressed)
                    break;
            }
        }

        // feature 312: the browser-like tab keys (Ctrl+T, Ctrl+W, Ctrl+Shift+T/W/G) work here too;
        // Page Up / Page Down are forwarded to the panel below, whose handler dispatches them. With
        // the option off nothing changes (Ctrl+T, Ctrl+W, Ctrl+Shift+T and Ctrl+Shift+W did nothing here)
        if (SalTabKeysBrowserLike(Configuration.PanelTabs, Configuration.PanelTabsBrowserKeys) &&
            wParam >= 'A' && wParam <= 'Z')
        {
            int tabCmd = TabKeyCommand(wParam, controlPressed, shiftPressed, altPressed);
            if (tabCmd != 0)
            {
                SkipCharacter = TRUE;
                PostMessage(MainWindow->HWindow, WM_COMMAND, MAKEWPARAM(tabCmd, 0), 0);
                return 0;
            }
        }

        if (altPressed && !controlPressed && !shiftPressed)
        {
            // change panel mode
            if (wParam >= '0' && wParam <= '9')
            {
                int index = (int)(wParam - '0');
                if (index == 0)
                    index = 9;
                else
                    index--;
                if (MainWindow->GetActivePanel()->IsViewTemplateValid(index))
                    MainWindow->GetActivePanel()->SelectViewTemplate(index, TRUE, FALSE);
                SkipNextSysCharacter = TRUE; // prevent a beep
                return TRUE;
            }
        }

        if (controlPressed && !shiftPressed && !altPressed)
        {
            // starting with Windows Vista, SelectAll works natively, so we leave it to them
            if (!WindowsVistaAndLater)
            {
                if (wParam == 'A')
                {
                    SendMessage(HWindow, EM_SETSEL, 0, -1);
                    SkipCharacter = TRUE; // prevent a beep
                    return TRUE;
                }
            }
        }

        /*
      if (shiftPressed && controlPressed && !altPressed)
      {
        if (wParam >= 'A' && wParam <= 'Z')
        {
          SkipCharacter = TRUE;
          MainWindow->HandleCtrlLetter((char)wParam);
          return 0;
        }
      }
*/

        if (wParam >= '0' && wParam <= '9')
        {
            BOOL exit = FALSE;
            // define hot path
            if (shiftPressed && controlPressed && !altPressed)
            {
                if (MainWindow->GetActivePanel()->SetUnescapedHotPath((char)wParam == '0' ? 9 : (char)wParam - '1') &&
                    !Configuration.HotPathAutoConfig)
                {
                    MainWindow->GetActivePanel()->DirectoryLine->FlashText();
                }
                exit = TRUE;
            }

            // go to hot path

            // I cannot type the characters @, L, $, {, [, ], } on the command line in
            // Open Salamander. With my Danish keyboard these characters all require me
            // to press AltGr+<a digit> (= Ctrl+Alt+<digit>), but to Salamander this has a
            // special meaning, which seems to be: "go to hot path in the non-focused
            // panel". I am not interested in this special Alt-Ctrl-functionality in
            // Salamander, I am definitely more interested in being able to type the
            // mentioned characters on the command line.
            if ((controlPressed && !shiftPressed && !altPressed) /* || // Shift+number from the edit line won't work (you need to type '*' and others)
            (Configuration.ShiftForHotPaths && !controlPressed && shiftPressed) */
            )
            {
                MainWindow->GetActivePanel()->GotoHotPath((char)wParam == '0' ? 9 : (char)wParam - '1');
                /*
          if (altPressed)
            MainWindow->GetNonActivePanel()->GotoHotPath((char)wParam == '0' ? 9 : (char)wParam - '1');
          else
            MainWindow->GetActivePanel()->GotoHotPath((char)wParam == '0' ? 9 : (char)wParam - '1');
          */
                exit = TRUE;
            }

            if (exit)
            {
                SkipCharacter = TRUE;
                return 0;
            }
        }

        if (wParam == VK_BACK && (!controlPressed && !altPressed && shiftPressed))
        { // Shift+backspace
            SkipCharacter = TRUE;
            MainWindow->GetActivePanel()->GotoRoot();
            return 0;
        }

        if (controlPressed && !altPressed)
        {
            if (!shiftPressed)
            {
                if (wParam == 0xBF) // Ctrl+'/'
                {
                    SkipCharacter = TRUE;
                    PostMessage(MainWindow->HWindow, WM_COMMAND, CM_DOSSHELL, 0);
                    return 0;
                }

                if (wParam == 0xBB) // Ctrl+'+'
                {
                    SkipCharacter = TRUE;
                    PostMessage(MainWindow->HWindow, WM_COMMAND, CM_ACTIVESELECT, 0);
                    return 0;
                }

                if (wParam == 0xBD) // Ctrl+'-'
                {
                    SkipCharacter = TRUE;
                    PostMessage(MainWindow->HWindow, WM_COMMAND, CM_ACTIVEUNSELECT, 0);
                    return 0;
                }

                if (wParam == VK_BACKSLASH) // Ctrl+'\\'
                {
                    SkipCharacter = TRUE;
                    MainWindow->GetActivePanel()->GotoRoot();
                    return 0;
                }
            }
        }

        switch (wParam)
        {
        case VK_RETURN:
        {
            if (controlPressed && !altPressed) // filename of the selected file to the command line
            {
                SkipCharacter = TRUE;
                // feature 068 (F-P6-05): CFileData::Name is UTF-8 and one NTFS
                // component may need up to 3*255 bytes (spl_com.h:224 - the
                // MAX_PATH-5 cap is gone since plugin interface 104), so the
                // former char[MAX_PATH + 1] was up to 506 bytes short and the
                // copy below overran the stack frame.
                char path[SAL_FIND_NAME_U8 + 16]; // name + ' ' + terminator (feature 454: + a tree row's 8.3 name)
                char treeDosName[SAL_FIND_NAME_U8 + 16];
                const char* s;
                int l;
                CFilesWindow* p = MainWindow->GetActivePanel();
                if (p->FocusedIndex >= 0 &&
                    p->FocusedIndex < p->Files->Count + p->Dirs->Count)
                {
                    CFileData* file = (p->FocusedIndex < p->Dirs->Count) ? &p->Dirs->At(p->FocusedIndex) : &p->Files->At(p->FocusedIndex - p->Dirs->Count);
                    if (shiftPressed) // DOS name
                    {
                        s = (file->DosName == NULL) ? file->Name : file->DosName;
                        // feature 454: a tree row's 8.3 name is of its last component - keep the folder
                        // part relative to the root in front, the way the long name has it
                        int skip = p->TreeNameSkip(file);
                        if (file->DosName != NULL && skip > 0 &&
                            skip + (int)strlen(file->DosName) < (int)sizeof(treeDosName))
                        {
                            memcpy(treeDosName, file->Name, skip);
                            strcpy(treeDosName + skip, file->DosName);
                            s = treeDosName;
                        }
                    }
                    else
                    {
                        s = file->Name; // feature 454: a tree row's path relative to the root, whole
                    }
                }
                else
                    return 0;
                l = (int)strlen(s);
                if (l > (int)sizeof(path) - 2) // defence in depth: unreachable
                {                              // for a well-formed name
                    l = (int)sizeof(path) - 2;
                    while (l > 0 && ((unsigned char)s[l] & 0xC0) == 0x80) // cut
                        l--;                                              // only on a UTF-8 character boundary
                }
                memmove(path, s, l);
                path[l++] = ' ';
                path[l] = 0;
                InsertText(path);
                return 0;
            }
            else
            {
                if (shiftPressed)
                {
                    SkipCharacter = TRUE;
                    MainWindow->GetActivePanel()->CtrlPageDnOrEnter(wParam);
                    return 0;
                }
                else
                {
                    if (altPressed)
                    {
                        SendMessageW(HWindow, WM_CHAR, L'\r', 0);
                        SkipCharacter = TRUE;
                        return 0;
                    }
                }
            }
            break;
        }

        case VK_INSERT:
        {
            if (!shiftPressed && !controlPressed && altPressed ||
                shiftPressed && !controlPressed && altPressed)
            { // clipboard: (full) name of focused item
                CCopyFocusedNameModeEnum mode;
                if (!shiftPressed && !controlPressed && altPressed)
                    mode = cfnmFull;
                else
                    mode = cfnmShort;
                MainWindow->GetActivePanel()->CopyFocusedNameToClipboard(mode);
                return 0;
            }
            if (!shiftPressed && controlPressed && altPressed)
            { // clipboard: current full path
                MainWindow->GetActivePanel()->CopyCurrentPathToClipboard();
                return 0;
            }
            if (shiftPressed && controlPressed && !altPressed)
            { // clipboard: (full) UNC name of focused item
                MainWindow->GetActivePanel()->CopyFocusedNameToClipboard(cfnmUNC);
                return 0;
            }
            if (controlPressed || shiftPressed)
                break;
            MainWindow->GetActivePanel()->SelectFocusedIndex();
            return 0;
        }

        case VK_ESCAPE:
        case VK_TAB:
        {
            if (wParam == VK_ESCAPE || controlPressed)
            {
                if (wParam == VK_ESCAPE)
                {
                    // people want compatibility with WinCmd, NC, FAR -- delete the contents on Escape
                    SalSetWindowTextU8(HWindow, "");
                }
                SkipCharacter = TRUE;
                MainWindow->FocusPanel(MainWindow->GetActivePanel());
                return 0;
            }
            break;
        }

        case VK_LBRACKET:
        case VK_RBRACKET:
        case VK_SPACE:
        {
            if (controlPressed && !altPressed)
            {
                SkipCharacter = TRUE;
                // feature 068 (F-P6-05): GetPath() is a UTF-8 panel path of up
                // to SAL_MAX_PATH_UTF8 bytes (long paths since feature 004), so
                // the former char[MAX_PATH] + strcpy overran the stack frame.
                // CSalPathBuf is the house growable UTF-8 path buffer.
                CSalPathBuf path;
                const char* s;
                switch (wParam)
                {
                case VK_LBRACKET:
                    s = MainWindow->LeftPanel->Is(ptDisk) ? MainWindow->LeftPanel->GetPath() : NULL;
                    break;
                case VK_RBRACKET:
                    s = MainWindow->RightPanel->Is(ptDisk) ? MainWindow->RightPanel->GetPath() : NULL;
                    break;
                default:
                    s = MainWindow->GetActivePanel()->Is(ptDisk) ? MainWindow->GetActivePanel()->GetPath() : NULL;
                    break;
                }
                if (s != NULL)
                {
                    BOOL ok;
                    if (shiftPressed) // DOS path
                    {
                        CSalMaxPathBuffer shortPath; // feature 525: the 8.3 form of a deep folder is long too
                        // feature 069 (F-P1-21): 's' is a UTF-8 panel path, so the ANSI call failed
                        // and the long path was inserted instead
                        if (shortPath.Get() == NULL)
                            ok = FALSE; // low memory: nothing is inserted
                        else if (SalGetShortPathName(s, shortPath, shortPath.Size()))
                            ok = path.Set(shortPath);
                        else
                            ok = path.Set(s);
                    }
                    else
                    {
                        ok = path.Set(s);
                    }
                    // on allocation failure insert nothing rather than the bare
                    // separator AddBackslash() would produce on an empty buffer
                    if (ok)
                    {
                        path.AddBackslash();
                        InsertText(path.Get());
                    }
                }
                return 0;
            }
            break;
        }

        case VK_UP:
        case VK_DOWN:
        case VK_PRIOR:
        case VK_NEXT:
        {
            CFilesWindow* activePanel = MainWindow->GetActivePanel();
            LRESULT dummy;
            activePanel->OnSysKeyDown(WM_SYSKEYDOWN, wParam, lParam, &dummy);
            return 0;
        }
        }

        // give plugins a chance (we do the same in the panels)
        if (Plugins.HandleKeyDown(wParam, lParam, MainWindow->GetActivePanel(), MainWindow->HWindow))
        {
            return 0;
        }

        break;
    }
    }
    return CWindow::WindowProc(uMsg, wParam, lParam);
}

class CEditDropTarget : public IDropTarget
{
private:
    long RefCount;                    // object lifetime
    IDataObject* DataObject;          // IDataObject that entered the drag
    IDataObject* ForbiddenDataObject; // IDataObject we ignore (we are its source)
    BOOL UseUnicode;                  // is Unicode text in DataObject? (otherwise we try ANSI text)
    CEditLine* EditLine;              // edit line we operate on
    int EditWidth;
    int EditHeight;
    WCHAR* TextBuff; // feature 093: the edit line's text and its length in UTF-16 units
    int TextLen;
    int OldIsertMarkX;

public:
    CEditDropTarget(CEditLine* editLine)
    {
        RefCount = 1;
        DataObject = NULL;
        ForbiddenDataObject = NULL;
        EditLine = editLine;
        OldIsertMarkX = -1;
        TextBuff = NULL;
        UseUnicode = TRUE;
    }

    virtual ~CEditDropTarget()
    {
        if (TextBuff != NULL)
        {
            TRACE_E("~CEditDropTarget(): unexpected situation: TextBuff != NULL");
            free(TextBuff);
            TextBuff = NULL;
        }
        if (RefCount != 0)
            TRACE_E("Preliminary destruction of object!");
    }

    void DrawInsertMark(int x)
    {
        HDC hDC = HANDLES(GetDC(EditLine->HWindow));
        int oldRop = SetROP2(hDC, R2_NOT);
        MoveToEx(hDC, x, 0, NULL);
        LineTo(hDC, x, EditHeight);
        MoveToEx(hDC, x - 2, 0, NULL);
        LineTo(hDC, x + 3, 0);
        MoveToEx(hDC, x - 2, EditHeight - 1, NULL);
        LineTo(hDC, x + 3, EditHeight - 1);
        SetROP2(hDC, oldRop);
        HANDLES(ReleaseDC(EditLine->HWindow, hDC));
    }

    void SetInsertMark(int x)
    {
        if (x != OldIsertMarkX)
        {
            if (ImageDragging)
                ImageDragShow(FALSE);
            if (OldIsertMarkX != -1)
                DrawInsertMark(OldIsertMarkX); // erase
            if (x != -1)
                DrawInsertMark(x); // draw
            OldIsertMarkX = x;
            if (ImageDragging)
                ImageDragShow(TRUE);
        }
    }

    BOOL HitTest(POINTL pt, BOOL showInsertMark, int* xPos)
    {
        POINT p;
        p.x = pt.x;
        p.y = pt.y;
        ScreenToClient(EditLine->HWindow, &p);
        if (TextBuff != NULL && p.x >= 0 && p.x <= EditWidth && p.y >= 0 && p.y <= EditHeight)
        {
            // the EM_POSFROMCHAR message is unreliable - work around it
            LRESULT pos = SendMessage(EditLine->HWindow, EM_CHARFROMPOS, 0, MAKELPARAM(p.x, p.y));
            int myPos = *xPos = LOWORD(pos);
            BOOL byPass = FALSE;
            int lastUnits = 1; // the last character: two units when it is a surrogate pair
            if (TextLen > 0 && myPos == TextLen)
            {
                if (TextLen >= 2 && IS_LOW_SURROGATE(TextBuff[TextLen - 1]) && IS_HIGH_SURROGATE(TextBuff[TextLen - 2]))
                    lastUnits = 2;
                myPos -= lastUnits;
                byPass = TRUE;
            }
            pos = SendMessage(EditLine->HWindow, EM_POSFROMCHAR, myPos, 0);
            short x = (short)LOWORD(pos);
            if (x < 0)
                x = 0;
            if (x > EditWidth)
                x = EditWidth;
            if (byPass)
            {
                HFONT hFont = (HFONT)SendMessage(EditLine->HWindow, WM_GETFONT, 0, 0);
                HDC hDC = HANDLES(GetDC(EditLine->HWindow));
                HFONT hOldFont = (HFONT)SelectObject(hDC, hFont);
                SIZE sz;
                GetTextExtentPoint32W(hDC, TextBuff + TextLen - lastUnits, lastUnits, &sz);
                SelectObject(hDC, hOldFont);
                HANDLES(ReleaseDC(EditLine->HWindow, hDC));
                x += (short)sz.cx;
            }
            if (showInsertMark)
                SetInsertMark(x);
            return TRUE;
        }
        return FALSE;
    }

    // feature 093: the text is UTF-16 (the control is a Unicode control); 'xPos'
    // from HitTest is a position in UTF-16 units
    // feature 516: 'wholePath' - the text is a dropped path: it is inserted whole or not at all (an
    // edit inserts only what fits its text limit, the command line's is the system shell's command
    // length) - a path that does not fit is refused with a message after the drop; dropped plain
    // text keeps the older behaviour (cut at 10,000 units)
    BOOL InsertText(POINTL pt, const WCHAR* text, BOOL wholePath = FALSE)
    {
        int xPos;
        if (HitTest(pt, FALSE, &xPos))
        {
            SetInsertMark(-1);
            WCHAR buff[10000];
            WCHAR* copy = NULL; // a dropped path: a heap copy of any length
            WCHAR* work = buff;
            int len;
            if (wholePath)
            {
                len = lstrlenW(text);
                copy = (WCHAR*)malloc(((size_t)len + 1) * sizeof(WCHAR));
                if (copy == NULL)
                {
                    TRACE_E(LOW_MEMORY);
                    return FALSE;
                }
                memcpy(copy, text, ((size_t)len + 1) * sizeof(WCHAR));
                work = copy;
            }
            else
            {
                lstrcpynW(buff, text, 10000);
                len = lstrlenW(buff);
                if (len > 0 && len < lstrlenW(text) && IS_HIGH_SURROGATE(buff[len - 1]))
                    buff[--len] = 0; // the cut went through a surrogate pair
            }
            WCHAR* start = work;
            if ((GetKeyState(VK_MENU) & 0x8000) != 0)
            {
                // we do not want the whole path - trim it
                if (len > 2)
                {
                    if (work[len - 1] == L'\\')
                    {
                        work[len - 1] = 0;
                        len--;
                    }
                    WCHAR* p = work + len - 1;
                    while (p >= work && *p != L'\\')
                        p--;
                    if (p >= work && *p == L'\\')
                        start = p + 1;
                }
            }
            if (wholePath &&
                !SalEditInsertFits(GetWindowTextLengthW(EditLine->HWindow), 0, lstrlenW(start),
                                   (int)SendMessage(EditLine->HWindow, EM_GETLIMITTEXT, 0, 0)))
            {
                free(copy);
                PostMessage(MainWindow->HWindow, WM_USER_DROPTOOLONG, 0, 0); // never a cut path
                return FALSE;
            }
            if (ImageDragging)
                ImageDragShow(FALSE);
            SendMessage(EditLine->HWindow, EM_SETSEL, xPos, xPos);
            SendMessageW(EditLine->HWindow, EM_REPLACESEL, TRUE, (LPARAM)start);
            UpdateWindow(EditLine->HWindow);
            if (ImageDragging)
                ImageDragShow(TRUE);
            free(copy);
            return TRUE;
        }
        return FALSE;
    }

    void SetForbiddenDataObject(IDataObject* forbiddenDataObject)
    {
        ForbiddenDataObject = forbiddenDataObject;
    }

    // returns a directory or a file (there must be exactly one)
    // feature 516: whole - '*path' (may be NULL = only the check; free() it) holds the UTF-8 path in
    // a heap block with room for the root's backslash, SAL_MAX_PATH_UTF8 bytes at least for a plug-in
    // file system path (PluginFSConvertPathToExternal may lengthen it, feature 528). '*tooLong' (may be NULL) is TRUE when the name is
    // refused only for its length: Windows' limit, counted in UTF-16 units. The file list used to be
    // read into MAX_PATH bytes: a path of 260 units or more was ignored and a shorter one whose UTF-8
    // did not fit went through the code page (another name).
    BOOL GetNameFromDataObject(IDataObject* pDataObject, char** path, BOOL* tooLong)
    {
        if (path != NULL)
            *path = NULL;
        if (tooLong != NULL)
            *tooLong = FALSE;

        FORMATETC formatEtc;
        formatEtc.cfFormat = RegisterClipboardFormat(SALCF_FAKE_REALPATH);
        formatEtc.ptd = NULL;
        formatEtc.dwAspect = DVASPECT_CONTENT;
        formatEtc.lindex = -1;
        formatEtc.tymed = TYMED_HGLOBAL;

        STGMEDIUM stgMedium;
        stgMedium.tymed = TYMED_HGLOBAL;
        stgMedium.hGlobal = NULL;
        stgMedium.pUnkForRelease = NULL;

        if (pDataObject->GetData(&formatEtc, &stgMedium) == S_OK)
        {
            BOOL havePath = FALSE;
            if (stgMedium.tymed == TYMED_HGLOBAL && stgMedium.hGlobal != NULL)
            {
                SIZE_T size = GlobalSize(stgMedium.hGlobal);
                char* data = (char*)HANDLES(GlobalLock(stgMedium.hGlobal));
                if (data != NULL)
                {
                    // a type letter and the path (inside an archive or a plug-in file system),
                    // terminated inside the block
                    const char* name = data + 1;
                    size_t l = size >= 2 ? strnlen(name, size - 1) : 0;
                    if (size >= 2 && data[0] != 0 && l > 0 && l < size - 1)
                    {
                        BOOL fsPath = IsPluginFSPath(name);
                        if (fsPath)
                        {
                            havePath = l < SAL_MAX_PATH_UTF8; // feature 528: no plug-in takes a longer one
                            if (!havePath && tooLong != NULL)
                                *tooLong = TRUE;
                        }
                        else
                        {
                            int units = (int)min(l, (size_t)0x7FFFFFFF);
                            units = SalU8ToW(name, units, NULL, 0) - 1; // without the terminator
                            havePath = units > 0 && units < SAL_MAX_PATH_W;
                            if (units >= SAL_MAX_PATH_W && tooLong != NULL)
                                *tooLong = TRUE;
                        }
                        if (havePath && path != NULL)
                        {
                            size_t bufSize = fsPath ? max(SAL_MAX_PATH_UTF8, l + 2) : l + 2;
                            *path = (char*)malloc(bufSize);
                            if (*path != NULL)
                            {
                                memcpy(*path, name, l);
                                (*path)[l] = 0;
                            }
                            else
                            {
                                TRACE_E(LOW_MEMORY);
                                havePath = FALSE;
                            }
                        }
                    }
                    HANDLES(GlobalUnlock(stgMedium.hGlobal));
                }
            }
            ReleaseStgMedium(&stgMedium);
            return havePath;
        }

        char* p;
        int count;
        int res = SalGetDropFirstPathU8(pDataObject, &p, &count);
        if (res == SAL_DROPPATH_TOOLONG)
        {
            if (tooLong != NULL)
                *tooLong = TRUE;
            return FALSE;
        }
        if (res != SAL_DROPPATH_OK)
            return FALSE;
        BOOL ret = FALSE;
        if (count == 1) // exactly one, as before
        {
            ret = TRUE;
            size_t l = strlen(p);
            // a name that reads as a plug-in file system path ("fs:...") is converted by the plug-in in
            // Drop, which may lengthen it: a SAL_MAX_PATH_UTF8
            // block (review of 516: a heap block of the name's size was overrun)
            BOOL fsPath = IsPluginFSPath(p);
            if (fsPath && l >= SAL_MAX_PATH_UTF8) // feature 528: no plug-in takes a longer one
            {
                ret = FALSE;
                if (tooLong != NULL)
                    *tooLong = TRUE;
            }
            if (ret && path != NULL)
            {
                *path = (char*)malloc(fsPath ? SAL_MAX_PATH_UTF8 : l + 2); // room for the root's backslash
                if (*path != NULL)
                    memcpy(*path, p, l + 1);
                else
                {
                    TRACE_E(LOW_MEMORY);
                    ret = FALSE;
                }
            }
        }
        free(p);
        /* removed overly strict check - dropping pagefile.sys failed
      if (ret && path != NULL)
      {
        DWORD attrs = SalGetFileAttributes(path);
        if (attrs == 0xFFFFFFFF)
          ret = FALSE;
      }
*/
        return ret;
    }

    STDMETHOD(QueryInterface)
    (REFIID refiid, void FAR* FAR* ppv)
    {
        if (refiid == IID_IUnknown || refiid == IID_IDropTarget)
        {
            *ppv = this;
            AddRef();
            return NOERROR;
        }
        else
        {
            *ppv = NULL;
            return E_NOINTERFACE;
        }
    }

    STDMETHOD_(ULONG, AddRef)
    (void) { return ++RefCount; }
    STDMETHOD_(ULONG, Release)
    (void)
    {
        if (--RefCount == 0)
        {
            delete this;
            return 0; // must not touch the object, it no longer exists
        }
        return RefCount;
    }

    STDMETHOD(DragEnter)
    (IDataObject* pDataObject, DWORD grfKeyState,
     POINTL pt, DWORD* pdwEffect)
    {
        if (ImageDragging)
            ImageDragEnter(pt.x, pt.y);
        if (DataObject != NULL)
            DataObject->Release();
        DataObject = pDataObject;
        DataObject->AddRef();

        SetInsertMark(-1);

        // if our panel is also the source, disable paste
        if (DataObject == ForbiddenDataObject)
        {
            *pdwEffect = DROPEFFECT_NONE;
            return S_OK;
        }

        RECT r;
        GetClientRect(EditLine->HWindow, &r);
        EditWidth = r.right;
        EditHeight = r.bottom;

        if (TextBuff != NULL)
        {
            TRACE_E("CEditDropTarget::DragEnter: Unexpected situation: TextBuff != NULL");
            free(TextBuff);
        }
        TextLen = GetWindowTextLengthW(EditLine->HWindow);
        TextBuff = (WCHAR*)malloc((TextLen + 1) * sizeof(WCHAR));
        if (TextBuff != NULL)
            TextLen = GetWindowTextW(EditLine->HWindow, TextBuff, TextLen + 1);
        else
            TextLen = 0;

        // check whether there is text on the clipboard
        FORMATETC formatEtc;
        ZeroMemory(&formatEtc, sizeof(formatEtc));
        formatEtc.cfFormat = CF_UNICODETEXT;
        formatEtc.dwAspect = DVASPECT_CONTENT;
        formatEtc.lindex = -1;
        formatEtc.tymed = TYMED_HGLOBAL;
        UseUnicode = TRUE;
        HRESULT textRes;
        if ((textRes = pDataObject->QueryGetData(&formatEtc)) != S_OK)
        {
            formatEtc.cfFormat = CF_TEXT;
            UseUnicode = FALSE;
            textRes = pDataObject->QueryGetData(&formatEtc);
        }
        BOOL nameTooLong; // feature 516: too long - accepted, the drop shows the message
        if (textRes == S_OK || GetNameFromDataObject(DataObject, NULL, &nameTooLong) || nameTooLong)
        {
            *pdwEffect = DROPEFFECT_COPY;
            return S_OK;
        }
        *pdwEffect = DROPEFFECT_NONE;
        return S_OK;
    }

    STDMETHOD(DragOver)
    (DWORD grfKeyState, POINTL pt, DWORD* pdwEffect)
    {
        if (ImageDragging)
            ImageDragMove(pt.x, pt.y);
        if (DataObject != NULL)
        {
            // if our panel is also the source, disable paste
            if (DataObject == ForbiddenDataObject)
            {
                *pdwEffect = DROPEFFECT_NONE;
                return S_OK;
            }
            // check whether there is text on the clipboard
            FORMATETC formatEtc;
            ZeroMemory(&formatEtc, sizeof(formatEtc));
            formatEtc.cfFormat = UseUnicode ? CF_UNICODETEXT : CF_TEXT;
            formatEtc.dwAspect = DVASPECT_CONTENT;
            formatEtc.lindex = -1;
            formatEtc.tymed = TYMED_HGLOBAL;
            BOOL nameTooLong; // feature 516: too long - accepted, the drop shows the message
            if (DataObject->QueryGetData(&formatEtc) == S_OK || GetNameFromDataObject(DataObject, NULL, &nameTooLong) ||
                nameTooLong)
            {
                int xPosDummy;
                if (HitTest(pt, TRUE, &xPosDummy))
                {
                    *pdwEffect = DROPEFFECT_COPY;
                    return S_OK;
                }
            }
        }
        *pdwEffect = DROPEFFECT_NONE;
        return S_OK;
    }

    STDMETHOD(DragLeave)
    ()
    {
        if (ImageDragging)
            ImageDragLeave();
        if (DataObject != NULL)
        {
            DataObject->Release();
            DataObject = NULL;
        }
        SetInsertMark(-1);
        if (TextBuff != NULL)
        {
            free(TextBuff);
            TextBuff = NULL;
        }
        return S_OK;
    }

    STDMETHOD(Drop)
    (IDataObject* pDataObject, DWORD grfKeyState, POINTL pt,
     DWORD* pdwEffect)
    {
        // attempt to extract text from the DataObject
        FORMATETC formatEtc;
        ZeroMemory(&formatEtc, sizeof(formatEtc));
        formatEtc.cfFormat = UseUnicode ? CF_UNICODETEXT : CF_TEXT;
        formatEtc.dwAspect = DVASPECT_CONTENT;
        formatEtc.lindex = -1;
        formatEtc.tymed = TYMED_HGLOBAL;

        STGMEDIUM stgMedium;
        ZeroMemory(&stgMedium, sizeof(stgMedium));
        stgMedium.tymed = TYMED_HGLOBAL;

        if (ImageDragging)
            ImageDragLeave();
        SetInsertMark(-1);

        if (pDataObject->GetData(&formatEtc, &stgMedium) == S_OK)
        {
            // feature 516: the text is read only within its block (a text without a terminator was
            // read past it) and the medium is released (it leaked)
            SIZE_T size = stgMedium.tymed == TYMED_HGLOBAL && stgMedium.hGlobal != NULL ? GlobalSize(stgMedium.hGlobal) : 0;
            void* data = size > 0 ? HANDLES(GlobalLock(stgMedium.hGlobal)) : NULL;
            if (data != NULL)
            {
                // feature 093: Unicode text is inserted as it is (it used to be
                // converted to the code page first); code-page text is converted
                WCHAR* textW = NULL;
                if (UseUnicode)
                {
                    size_t len = wcsnlen((const WCHAR*)data, size / sizeof(WCHAR));
                    textW = (WCHAR*)malloc((len + 1) * sizeof(WCHAR));
                    if (textW != NULL)
                    {
                        memcpy(textW, data, len * sizeof(WCHAR));
                        textW[len] = 0;
                    }
                }
                else
                {
                    size_t len = strnlen((const char*)data, size);
                    textW = len == 0 ? NULL : ConvertAllocA2U((const char*)data, (int)min(len, (size_t)0x7FFFFFFF));
                }
                if (textW != NULL)
                {
                    InsertText(pt, textW);
                    free(textW);
                }
                HANDLES(GlobalUnlock(stgMedium.hGlobal));
            }
            ReleaseStgMedium(&stgMedium);
        }
        else
        {
            char* path;    // feature 516: whole, on the heap (it was cut / refused at MAX_PATH)
            BOOL tooLong;
            if (GetNameFromDataObject(pDataObject, &path, &tooLong))
            {
                // change the path
                BOOL fsPath = IsPluginFSPath(path);
                if (!fsPath)
                {
                    int l = (int)strlen(path);
                    if (l > 0 && path[l - 1] == '\\')
                        path[--l] = 0;             // trailing '\\' is not welcomed
                    if (l == 2 && path[0] != '\\') // a non-UNC root path must end with '\\' (the block has room)
                    {
                        path[l++] = '\\';
                        path[l] = 0;
                    }
                }
                else
                    PluginFSConvertPathToExternal(path, SAL_MAX_PATH_UTF8); // the size of its block (GetNameFromDataObject); too long (528): the text stays

                // feature 069 (F-P6-04): the name is UTF-8; feature 516: a disk or archive path is UTF-8
                // by construction (no code-page fallback); only a plug-in's external form may still be
                // code-page text of an older plug-in
                WCHAR* pathW = SalU8ToWAlloc(path);
                if (pathW == NULL && fsPath)
                    pathW = ConvertAllocA2U(path, -1);
                if (pathW != NULL)
                {
                    InsertText(pt, pathW, TRUE);
                    free(pathW);
                }
                else
                    TRACE_E("CEditDropTarget::Drop(): the dropped name could not be converted");
                free(path);
            }
            else if (tooLong)
                PostMessage(MainWindow->HWindow, WM_USER_DROPTOOLONG, 0, 0); // feature 516: refused aloud
        }

        if (DataObject != NULL)
        {
            DataObject->Release();
            DataObject = NULL;
        }
        *pdwEffect = DROPEFFECT_NONE;
        if (TextBuff != NULL)
        {
            free(TextBuff);
            TextBuff = NULL;
        }
        return S_OK;
    }
};

void CEditLine::RegisterDragDrop()
{
    CALL_STACK_MESSAGE1("CEditLine::RegisterDragDrop()");
    CEditDropTarget* dropTarget = new CEditDropTarget(this);
    if (dropTarget != NULL)
    {
        if (HANDLES(RegisterDragDrop(HWindow, dropTarget)) != S_OK)
        {
            TRACE_E("RegisterDragDrop error.");
        }
        //    else
        //      IDropTargetPtr = dropTarget;
        dropTarget->Release(); // RegisterDragDrop called AddRef()
    }
}

void CEditLine::RevokeDragDrop()
{
    HANDLES(RevokeDragDrop(HWindow));
}

//
// ****************************************************************************
// CInnerText
//

CInnerText::CInnerText(CEditWindow* editWindow)
    : CWindow(ooStatic)
{
    Allocated = 0;
    Message = NULL;
    Width = 0;
    Height = 0;
    EditWindow = editWindow;
}

CInnerText::~CInnerText()
{
    if (Message != NULL)
        free(Message);
}

LRESULT
CInnerText::WindowProc(UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    CALL_STACK_MESSAGE4("CInnerText::WindowProc(0x%X, 0x%IX, 0x%IX)", uMsg, wParam, lParam);
    switch (uMsg)
    {
    case WM_SIZE:
    {
        Width = LOWORD(lParam);
        Height = HIWORD(lParam);
        ItemBitmap.Enlarge(Width, Height); // allocation of bitmap in ItemBitmap.HMemDC
        return 0;
    }

    case WM_PAINT:
    {
        PAINTSTRUCT ps;
        HANDLES(BeginPaint(HWindow, &ps));

        HDC dc = ItemBitmap.HMemDC;

        if (Message != NULL)
        {
            COLORREF sysBkColor = EditWindow->Enabled ? COLOR_WINDOW : COLOR_BTNFACE;
            COLORREF sysTxColor = EditWindow->Enabled ? COLOR_WINDOWTEXT : COLOR_BTNSHADOW;
            int oldColor = SetTextColor(dc, ThemeSysColor(sysTxColor));
            HFONT oldFont = (HFONT)SelectObject(dc, EnvFont);
            RECT r;
            GetClientRect(HWindow, &r);
            FillRect(dc, &r, ThemeSysColorBrush(sysBkColor));
            int oldBkMode = SetBkMode(dc, TRANSPARENT);
            r.right -= TXEL_SPACE - 1; // bold fonts make the text overflow - hence this correction

            // PathCompactPath() works better than combining DT_PATH_ELLIPSIS with DT_END_ELLIPSIS (because the last character misbehaves)
            // the path is UTF-8: compact and render via the W APIs (feature 010);
            // MAX_PATH headroom covers in-place edits done by PathCompactPathW()
            // feature 464: text that is not UTF-8 (transitional) is the code page's, decoded for display
            WCHAR* msgW = SalTextToWDisplayAllocRoom(Message, MAX_PATH);
            if (msgW != NULL)
            {
                PathCompactPathW(dc, msgW, r.right - r.left);
                DrawTextW(dc, msgW, -1, &r,
                          DT_LEFT | DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX);
            }
            if (msgW != NULL)
                free(msgW);
            SetBkMode(dc, oldBkMode);
            SetTextColor(dc, oldColor);
            SelectObject(dc, oldFont);
            BitBlt(ps.hdc, 0, 0, Width, Height, dc, 0, 0, SRCCOPY);
        }

        HANDLES(EndPaint(HWindow, &ps));
        return 0;
    }
    }
    return CWindow::WindowProc(uMsg, wParam, lParam);
}

void CInnerText::UpdateControl()
{
    if (HWindow != NULL)
        InvalidateRect(HWindow, NULL, FALSE);
}

BOOL CInnerText::SetText(const char* txt)
{
    CALL_STACK_MESSAGE2("CInnerText::SetText(%s)", txt);
    if (txt == NULL)
        txt = ">";
    int l = (int)strlen(txt);
    int lm = (Message == NULL) ? 0 : ((int)strlen(Message) - 1);
    if (Allocated < l + 2)
    {
        if (Message != NULL)
            free(Message);
        Message = (char*)malloc(l + 2);
        if (Message == NULL)
        {
            TRACE_E(LOW_MEMORY);
            Allocated = 0;
            return FALSE;
        }
        Allocated = l + 2;
    }
    if (lm == l && strncmp(Message, txt, l) == 0)
        return FALSE;
    memmove(Message, txt, l);
    Message[l] = '>';
    Message[l + 1] = 0;
    return TRUE;
}

int CInnerText::GetNeededWidth()
{
    if (Message == NULL)
        return 0;

    HDC dc = HANDLES(GetDC(NULL));
    if (dc != NULL)
    {
        HFONT old = (HFONT)SelectObject(dc, EnvFont);
        SIZE s;
        // feature 093: the path is UTF-8 and WM_PAINT draws it wide; measured as
        // code-page bytes a path with non-ASCII characters got too much room
        WCHAR* msgW = SalU8ToWAlloc(Message);
        if (msgW != NULL)
        {
            GetTextExtentPoint32W(dc, msgW, lstrlenW(msgW), &s);
            free(msgW);
        }
        else
            SalGetTextExtentPoint32U8(dc, Message, (int)strlen(Message), &s); // feature 464
        SelectObject(dc, old);
        HANDLES(ReleaseDC(NULL, dc));
        return s.cx + TXEL_SPACE;
    }
    return 0;
}

//
// ****************************************************************************
// CEditWindow
//

// feature 093: the combo box and its edit are Unicode controls of comctl32 6;
// a code-page subclass (the default of CWindow) turned each of them into a
// code-page window, so the object is a Unicode one and the edit keeps its kind
CEditWindow::CEditWindow()
    : CWindow(ooStatic, TRUE)
{
    EditLine = new CEditLine();
    Text = new CInnerText(this);
    LastText = NULL;
    Enabled = TRUE;
    Tracking = FALSE;
}

CEditWindow::~CEditWindow()
{
    if (EditLine != NULL)
        delete EditLine;
    if (Text != NULL)
        delete Text;
    ResetStoredContent();
}

BOOL CEditWindow::Create(HWND hParent, int childID)
{
    CALL_STACK_MESSAGE2("CEditWindow::Create(, %d)", childID);
    HWND hWnd = CreateExW(0,
                          L"ComboBox",
                          L"",
                          WS_CHILD | WS_VSCROLL | WS_CLIPSIBLINGS |
                              CBS_AUTOHSCROLL | CBS_HASSTRINGS | CBS_DROPDOWN,
                          0, 0, 0, 0,
                          hParent,
                          (HMENU)(UINT_PTR)childID,
                          HInstance,
                          this);
    if (hWnd != NULL)
    {
        // feature 028: the command line is created after the startup theming
        // pass over the main-window children, so theme it here (its classic
        // light border would otherwise shine through in the Dark theme)
        if (IsDarkThemeActive())
            SetWindowTheme(hWnd, L"DarkMode_CFD", NULL);
        if (EditLine != NULL)
        {
            EditLine->AttachToWindowKeepKind(GetWindow(HWindow, GW_CHILD));
            EditLine->RegisterDragDrop();
            InstallWordBreakProc(EditLine->HWindow);
        }
        if (Text != NULL)
        {
            if (!Text->Create("STATIC",
                              "",
                              WS_VISIBLE | WS_CHILD | SS_RIGHT | SS_NOPREFIX,
                              0, 0, 0, 0,
                              HWindow,
                              (HMENU)IDC_DIRTEXT,
                              HInstance,
                              Text))
            {
                TRACE_E("Unable to create text control.");
            }
        }
    }
    SetFont();
    SendMessage(HWindow, CB_LIMITTEXT, GetCmdLineLimit(), 0);
    FillHistory();
    EnableWindow(HWindow, Enabled);
    return hWnd != NULL;
}

void CEditWindow::FillHistory()
{
    SendMessage(HWindow, CB_RESETCONTENT, 0, 0);
    if (Configuration.EnableCmdLineHistory)
    {
        int i;
        for (i = 0; i < EDIT_HISTORY_SIZE; i++)
            if (Configuration.EditHistory[i] != NULL)
                SalComboAddStringU8(HWindow, Configuration.EditHistory[i]); // history is UTF-8 (feature 005)
    }
}

BOOL CEditWindow::Dropped()
{
    return (BOOL)SendMessage(HWindow, CB_GETDROPPEDSTATE, 0, 0);
}

void CEditWindow::SetFont()
{
    if (EditLine != NULL && EditLine->HWindow != NULL &&
        Text != NULL && Text->HWindow != NULL)
    {
        SendMessage(HWindow, WM_SETFONT, (WPARAM)EnvFont, 0);
        SendMessage(EditLine->HWindow, EM_SETMARGINS, (WPARAM)EC_LEFTMARGIN | EC_RIGHTMARGIN, 0);

        RECT r;
        GetClientRect(HWindow, &r);
        ResizeChilds(r.right - r.left, r.bottom - r.top, FALSE);
        Text->UpdateControl();
    }
}

void CEditWindow::SetDirectory(const char* dir)
{
    if (Text != NULL && !Text->SetText(dir))
        return;
    if (HWindow != NULL)
    {
        RECT r;
        GetClientRect(HWindow, &r);
        ResizeChilds(r.right - r.left, r.bottom - r.top, FALSE);
        if (Text != NULL)
            Text->UpdateControl();
        UpdateWindow(HWindow);
    }
}

#define EL_XBORDER 4
#define EL_YBORDER 1

int CEditWindow::GetNeededHeight()
{
    return 2 * (EL_YBORDER + 3) + EnvFontCharHeight;
}

void CEditWindow::ResizeChilds(int cx, int cy, BOOL repaint)
{
    int textWidth;
    if (Text != NULL && Text->HWindow != NULL)
    {
        textWidth = Text->GetNeededWidth();
        int pulka = (cx - 2 * EL_XBORDER) / 2;
        if (textWidth > pulka)
            textWidth = pulka;
        MoveWindow(Text->HWindow, EL_XBORDER, 4, textWidth,
                   EnvFontCharHeight, repaint);
    }
    else
        textWidth = 0;

    if (EditLine != NULL && EditLine->HWindow != NULL)
        MoveWindow(EditLine->HWindow, EL_XBORDER + textWidth, 4,
                   cx - 2 * EL_XBORDER - textWidth + 1 - SalDpiMetric(SM_CXVSCROLL),
                   EnvFontCharHeight, repaint);
}

LRESULT
CEditWindow::WindowProc(UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    SLOW_CALL_STACK_MESSAGE4("CEditWindow::WindowProc(0x%X, 0x%IX, 0x%IX)", uMsg, wParam, lParam);
    switch (uMsg)
    {
    case WM_SIZE:
    {
        LRESULT result = CWindow::WindowProc(uMsg, wParam, lParam);
        ResizeChilds(LOWORD(lParam), HIWORD(lParam), TRUE);
        return result;
    }

    case WM_DESTROY:
    {
        if (EditLine != NULL)
        {
            EditLine->RevokeDragDrop();
            EditLine->DetachWindow();
        }
        if (Text != NULL)
            Text->DetachWindow();
        break;
    }

    case WM_LBUTTONDOWN:
    {
        int sbWidth = SalDpiMetric(SM_CXVSCROLL);
        RECT cr;
        GetClientRect(HWindow, &cr);
        if (!SendMessage(HWindow, CB_GETDROPPEDSTATE, 0, 0) &&
            LOWORD(lParam) > cr.right - 3 - sbWidth &&
            LOWORD(lParam) < cr.right - 2 &&
            HIWORD(lParam) > cr.top + 1 &&
            HIWORD(lParam) < cr.bottom - 2)
        {
            Tracking = TRUE;
        }
        break;
    }

    case WM_CAPTURECHANGED:
    case WM_LBUTTONUP:
    {
        Tracking = FALSE;
        break;
    }

    case WM_PAINT:
    {
        RECT cr;
        GetClientRect(HWindow, &cr);
        // ensure the 2-pixel frame around the combo is not cleared during painting
        RECT r;
        r.left = 0;
        r.top = 0;
        r.right = cr.right;
        r.bottom = 2;
        ValidateRect(HWindow, &r);
        r.left = 0;
        r.top = cr.bottom - 2;
        r.right = cr.right;
        r.bottom = cr.bottom;
        ValidateRect(HWindow, &r);
        r.left = 0;
        r.top = 2;
        r.right = 2;
        r.bottom = cr.bottom - 2;
        ValidateRect(HWindow, &r);
        r.left = cr.right - 2;
        r.top = 2;
        r.right = cr.right;
        r.bottom = cr.bottom - 2;
        ValidateRect(HWindow, &r);

        // we will draw our own (the outer gray and the inner sunken)
        HDC hDC = HANDLES(GetDC(HWindow));
        HPEN hOldPen = (HPEN)SelectObject(hDC, BtnFacePen);
        SelectObject(hDC, GetStockObject(NULL_BRUSH));
        Rectangle(hDC, cr.left, cr.top, cr.right, cr.bottom);
        SelectObject(hDC, BtnShadowPen);
        MoveToEx(hDC, cr.left + 1, cr.bottom - 2, NULL);
        LineTo(hDC, cr.left + 1, cr.top + 1);
        LineTo(hDC, cr.right - 2, cr.top + 1);
        SelectObject(hDC, BtnHilightPen);
        MoveToEx(hDC, cr.right - 2, cr.top + 1, NULL);
        LineTo(hDC, cr.right - 2, cr.bottom - 2);
        LineTo(hDC, cr.left, cr.bottom - 2);

        if (WindowsVistaAndLater)
        {
            // Vista finally fixed the combobox flickering during resize
            // so we must manually clear the area between child windows and the
            // combobox edge, otherwise garbage remains there
            (HPEN) SelectObject(hDC, WndPen);
            Rectangle(hDC, cr.left + EL_XBORDER - 1, cr.top + 4 - 1,
                      cr.right - SalDpiMetric(SM_CXVSCROLL) - 1, cr.bottom - 4 + 1);
        }

        // if a visual style is active, we won't decorate the button
        if (IsAppThemed())
        {
            SelectObject(hDC, hOldPen);
            HANDLES(ReleaseDC(HWindow, hDC));
            break;
        }

        // ensure the 2-pixel frame around the button is not cleared during painting
        int sbWidth = SalDpiMetric(SM_CXVSCROLL);
        r.left = cr.right - 2 - sbWidth;
        r.top = 2;
        r.right = cr.right - 2;
        r.bottom = 4;
        ValidateRect(HWindow, &r);
        r.left = cr.right - 2 - sbWidth;
        r.top = cr.bottom - 4;
        r.right = cr.right - 2;
        r.bottom = cr.bottom - 2;
        ValidateRect(HWindow, &r);
        r.left = cr.right - 2 - sbWidth;
        r.top = 2;
        r.right = cr.right - 2 - sbWidth + 2;
        r.bottom = cr.bottom - 2;
        ValidateRect(HWindow, &r);
        r.left = cr.right - 4;
        r.top = 2;
        r.right = cr.right - 2;
        r.bottom = cr.bottom - 2;
        ValidateRect(HWindow, &r);

        // draw a custom frame around the button
        HPEN leftTopPen;
        HPEN bottomRightPen;
        POINT pos;
        GetCursorPos(&pos);
        ScreenToClient(HWindow, &pos);
        if (Tracking && pos.x > cr.right - 3 - sbWidth &&
            pos.x < cr.right - 2 &&
            pos.y > cr.top + 1 &&
            pos.y < cr.bottom - 2)
        {
            // draw a sunken frame
            leftTopPen = BtnShadowPen;
            //bottomRightPen = BtnHilightPen;
            bottomRightPen = BtnShadowPen;
        }
        else
        {
            // draw a normal frame
            leftTopPen = BtnHilightPen;
            bottomRightPen = BtnShadowPen;
        }
        SelectObject(hDC, BtnFacePen);
        SelectObject(hDC, GetStockObject(NULL_BRUSH));
        Rectangle(hDC, cr.right - 2 - sbWidth + 1, 3, cr.right - 3, cr.bottom - 3);
        SelectObject(hDC, leftTopPen);
        MoveToEx(hDC, cr.right - 2 - sbWidth, cr.bottom - 4, NULL);
        LineTo(hDC, cr.right - 2 - sbWidth, cr.top + 2);
        LineTo(hDC, cr.right - 3, cr.top + 2);
        SelectObject(hDC, bottomRightPen);
        MoveToEx(hDC, cr.right - 3, cr.top + 2, NULL);
        LineTo(hDC, cr.right - 3, cr.bottom - 3);
        LineTo(hDC, cr.right - 2 - sbWidth - 1, cr.bottom - 3);

        SelectObject(hDC, hOldPen);
        HANDLES(ReleaseDC(HWindow, hDC));
        break;
    }
    }
    return CWindow::WindowProc(uMsg, wParam, lParam);
}

BOOL CEditWindow::HideCaret()
{
    if (EditLine->HWindow == NULL)
        return FALSE;
    if (GetFocus() != EditLine->HWindow)
        return FALSE;
    return ::HideCaret(EditLine->HWindow);
}

void CEditWindow::ShowCaret()
{
    if (EditLine->HWindow != NULL)
        ::ShowCaret(EditLine->HWindow);
}

void CEditWindow::Enable(BOOL enable)
{
    if (Enabled != enable)
    {
        Enabled = enable;
        EnableWindow(HWindow, Enabled);
    }
}

void CEditWindow::StoreContent()
{
    if (HWindow == NULL)
        return;
    ResetStoredContent();
    int textLen = GetWindowTextLengthW(EditLine->HWindow); // UTF-16 units
    if (textLen > 0)
    {
        LastText = (char*)malloc(3 * textLen + 1); // UTF-8 worst case 3 B per WCHAR (feature 005)
        if (LastText != NULL)
        {
            SalGetWindowTextU8(EditLine->HWindow, LastText, 3 * textLen + 1);
            SendMessage(EditLine->HWindow, EM_GETSEL, (WPARAM)&LastSelStart, (LPARAM)&LastSelEnd);
        }
    }
}

void CEditWindow::RestoreContent()
{
    if (Enabled && LastText != NULL)
    {
        // if the old window state (contents and selection) was saved, we restore it
        SalSetWindowTextU8(HWindow, LastText); // command line is UTF-8 (feature 005)
        SendMessage(EditLine->HWindow, EM_SETSEL, (WPARAM)LastSelStart, (LPARAM)LastSelEnd);
    }
}

void CEditWindow::ResetStoredContent()
{
    if (LastText != NULL)
    {
        free(LastText);
        LastText = NULL;
    }
}

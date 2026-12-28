// SPDX-FileCopyrightText: 2023 Open Salamander Authors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "precomp.h"

#include "cfgdlg.h"
#include "menu.h"
#include "mainwnd.h"
#include "plugins.h"
#include "fileswnd.h"
#include "pack.h"
#include "tabwnd.h" // feature 078
#include "salnamerun.h" // feature 261
#include "saltreeview.h" // feature 454
#include "filesbox.h"
#include "stswnd.h"
#include "snooper.h"
#include "shellib.h"
#include "drivelst.h"
extern "C"
{
#include "shexreg.h"
}
#include "salshlib.h"
#include "zip.h"
#include "saluncserver.h" // feature 125
#include "salbkgndcheck.h" // feature 372
#include "viewnext.h" // feature 563

// feature 454 (review 21): a delayed inactive refresh done at once before the viewer enumerates the
// panel's names - the tree's pause must not delay it again (the viewer took the old listing); the
// panel's window, taken once by its own refresh (review 22: not by the other panel's refresh in a nested
// message loop)
static HWND InactiveRefreshForcedWnd = NULL;

// the refresh rules' "is the main window the foreground one?"; Debug builds: probe seam 14 (feature 454)
// makes it TRUE on the hidden desktop, where no window is ever the foreground one
#ifdef _DEBUG
extern BOOL TreeProbeForeground;
extern DWORD TreeProbeRefreshCount[2];
extern DWORD TreeProbeRefreshMsSum[2];
#define SAL_MAIN_IS_FOREGROUND() (TreeProbeForeground || GetForegroundWindow() == MainWindow->HWindow)
#else
#define SAL_MAIN_IS_FOREGROUND() (GetForegroundWindow() == MainWindow->HWindow)
#endif

//****************************************************************************

// definujeme GUID udalosti "Lock Volume" (napr. "chkdsk /f E:", kde E: je USB stick): {50708874-C9AF-11D1-8FEF-00A0C9A06D32}
GUID GUID_IO_LockVolume = {0x50708874, 0xC9AF, 0x11D1, 0x8F, 0xEF, 0x00, 0xA0, 0xC9, 0xA0, 0x6D, 0x32};
//
// v Ioevent.h z DDK je definice teto konstanty (a mnoha dalsich):
//
//  Volume lock event.  This event is signalled when an attempt is made to
//  lock a volume.  There is no additional data.
//
// DEFINE_GUID( GUID_IO_VOLUME_LOCK, 0x50708874L, 0xc9af, 0x11d1, 0x8f, 0xef, 0x00, 0xa0, 0xc9, 0xa0, 0x6d, 0x32 );

BOOL IsCustomEventGUID(LPARAM lParam, REFGUID guidEvent)
{
    BOOL ret = FALSE;
    __try
    {
        DEV_BROADCAST_HDR* data = (DEV_BROADCAST_HDR*)lParam;
        if (data != NULL)
        {
            if (data->dbch_devicetype == DBT_DEVTYP_HANDLE)
            {
                DEV_BROADCAST_HANDLE* d = (DEV_BROADCAST_HANDLE*)data;
                if (IsEqualGUID(d->dbch_eventguid, guidEvent))
                    ret = TRUE;
            }
        }
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
    }
    return ret;
}

//****************************************************************************
//
// WindowProc
//

LRESULT
CFilesWindow::WindowProc(UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    SLOW_CALL_STACK_MESSAGE4("CFilesWindow::WindowProc(0x%X, 0x%IX, 0x%IX)", uMsg, wParam, lParam);
    BOOL setWait;
    BOOL probablyUselessRefresh;
    HCURSOR oldCur;
#ifdef _DEBUG
    if (TreeProbeMessage(uMsg, wParam, lParam)) // feature 454: the probe seam (Debug builds only)
        return 1;
#endif // _DEBUG
    switch (uMsg)
    {
        //---  roztahovani listboxu po celem okne
    case WM_SIZE:
    {
        if (ListBox != NULL && ListBox->HWindow != NULL && StatusLine != NULL && DirectoryLine != NULL)
        {
            int width = LOWORD(lParam);
            int height = HIWORD(lParam);

            int dlHeight = 3;
            int stHeight = 0;
            int tsHeight = 0; // feature 078: the tab strip above the directory line
            int windowsCount = 1;
            if (TabStrip != NULL && TabStrip->HWindow != NULL)
            {
                tsHeight = TabStrip->GetNeededHeight();
                InvalidateRect(TabStrip->HWindow, NULL, FALSE);
                windowsCount++;
            }
            if (DirectoryLine->HWindow != NULL)
            {
                dlHeight = DirectoryLine->GetNeededHeight();
                RECT r;
                GetClientRect(DirectoryLine->HWindow, &r);
                r.left += DirectoryLine->GetToolBarWidth();
                InvalidateRect(DirectoryLine->HWindow, &r, FALSE);
                windowsCount++;
            }
            if (StatusLine->HWindow != NULL)
            {
                stHeight = StatusLine->GetNeededHeight();
                InvalidateRect(StatusLine->HWindow, NULL, FALSE);
                windowsCount++;
            }

            HDWP hdwp = HANDLES(BeginDeferWindowPos(windowsCount));
            if (hdwp != NULL)
            {
                if (tsHeight > 0)
                    hdwp = HANDLES(DeferWindowPos(hdwp, TabStrip->HWindow, NULL,
                                                  0, 0, width, tsHeight,
                                                  SWP_NOACTIVATE | SWP_NOZORDER));

                if (DirectoryLine->HWindow != NULL)
                    hdwp = HANDLES(DeferWindowPos(hdwp, DirectoryLine->HWindow, NULL,
                                                  0, tsHeight, width, dlHeight,
                                                  SWP_NOACTIVATE | SWP_NOZORDER));

                hdwp = HANDLES(DeferWindowPos(hdwp, ListBox->HWindow, NULL,
                                              0, tsHeight + dlHeight, width, height - stHeight - dlHeight - tsHeight,
                                              SWP_NOACTIVATE | SWP_NOZORDER));

                if (StatusLine->HWindow != NULL)
                    hdwp = HANDLES(DeferWindowPos(hdwp, StatusLine->HWindow, NULL,
                                                  0, height - stHeight, width, stHeight,
                                                  SWP_NOACTIVATE | SWP_NOZORDER));

                HANDLES(EndDeferWindowPos(hdwp));
            }
            break;
        }
        break;
    }

    case WM_ERASEBKGND:
    {
        if (ListBox != NULL && ListBox->HWindow != NULL && DirectoryLine != NULL)
        {
            if (DirectoryLine->HWindow == NULL)
            {
                RECT r;
                GetClientRect(HWindow, &r);
                r.top = GetTabStripHeight(); // feature 078: the 3-pixel filler sits under the strip
                r.bottom = r.top + 3;
                FillRect((HDC)wParam, &r, HDialogBrush);
            }
        }
        return TRUE;
    }

    case WM_DEVICECHANGE:
    {
        switch (wParam)
        {
        case 0x8006 /* DBT_CUSTOMEVENT */:
        {
            //          TRACE_I("WM_DEVICECHANGE: DBT_CUSTOMEVENT");

            if (IsCustomEventGUID(lParam, GUID_IO_LockVolume))
            { // chodi na XPckach, kdyz se spusti "chkdsk /f e:" ("e:" je removable USB stick) a bohuzel taky pri otevirani .ifo a .vob souboru (DVD) a pri spousteni Ashampoo Burning Studio 6 -- zadost "lock volume"
                if (UseSystemIcons || UseThumbnails)
                    SleepIconCacheThread();                 // pozastavime cteni ikonek/thumbnailu
                DetachDirectory((CFilesWindow*)this, TRUE); // zavreme change-notifikace + DeviceNotification

                HANDLES(EnterCriticalSection(&TimeCounterSection));
                int t1 = MyTimeCounter++;
                HANDLES(LeaveCriticalSection(&TimeCounterSection));
                BOOL salIsActive = GetForegroundWindow() == MainWindow->HWindow;
                PostMessage(HWindow, WM_USER_REFRESH_DIR_EX, salIsActive, t1); // refresh obnovi cteni ikon/thumbnailu + otevre opet change-notifikace + DeviceNotification; vime, ze jde pravdepodobne o zbytecny refresh
            }
            break;
        }

        case DBT_DEVICEQUERYREMOVE:
        {
            //          TRACE_I("WM_DEVICECHANGE: DBT_DEVICEQUERYREMOVE");
            DetachDirectory((CFilesWindow*)this, TRUE, FALSE); // bez zavreni DeviceNotification
            return TRUE;                                       // povolime odstraneni tohoto device
        }

        case DBT_DEVICEQUERYREMOVEFAILED:
        {
            //          TRACE_I("WM_DEVICECHANGE: DBT_DEVICEQUERYREMOVEFAILED");
            ChangeDirectory(this, GetPath(), GetDriveTypeNotAsking(GetPath()) == DRIVE_REMOVABLE);
            return TRUE;
        }

        case DBT_DEVICEREMOVEPENDING:
        case DBT_DEVICEREMOVECOMPLETE:
        {
            //          if (wParam == DBT_DEVICEREMOVEPENDING) TRACE_I("WM_DEVICECHANGE: DBT_DEVICEREMOVEPENDING");
            //          else TRACE_I("WM_DEVICECHANGE: DBT_DEVICEREMOVECOMPLETE");
            DetachDirectory((CFilesWindow*)this, TRUE); // zavreme DeviceNotification
            if (MainWindow->LeftPanel == this)
            {
                if (!ChangeLeftPanelToFixedWhenIdleInProgress)
                    ChangeLeftPanelToFixedWhenIdle = TRUE;
            }
            else
            {
                if (!ChangeRightPanelToFixedWhenIdleInProgress)
                    ChangeRightPanelToFixedWhenIdle = TRUE;
            }
            return TRUE;
        }

            //        default: TRACE_I("WM_DEVICECHANGE: other message: " << wParam); break;
        }
        break;
    }

    case WM_USER_DROPUNPACK:
    {
        // TRACE_I("WM_USER_DROPUNPACK received!");
        char* tgtPath = (char*)wParam;
        int operation = (int)lParam;
        if (operation == SALSHEXT_COPY) // unpack
        {
            ProgressDialogActivateDrop = LastWndFromGetData;
            UnpackZIPArchive(NULL, FALSE, tgtPath);
            ProgressDialogActivateDrop = NULL; // pro dalsi pouziti progress dialogu musime globalku vycistit
#pragma warning(suppress : 4995) // code-page call: the target path is the code-page text of the shell extension's copy hook; copy-hook-for-drag-out-of-archives
            SHChangeNotify(SHCNE_UPDATEDIR, SHCNF_PATH, tgtPath, NULL);
        }
        free(tgtPath);
        if (MainWindow->GetActivePanel() != this) // feature 244: the drop activated the other panel
            QFEndAtPathChange();
        return 0;
    }

    case WM_USER_DROPFROMFS:
    {
        TRACE_I("WM_USER_DROPFROMFS received: " << (lParam == SALSHEXT_COPY ? "Copy" : (lParam == SALSHEXT_MOVE ? "Move" : "Unknown")));
        char* tgtPath = (char*)wParam;
        int operation = (int)lParam;
        if (Is(ptPluginFS) && GetPluginFS()->NotEmpty() &&
            (operation == SALSHEXT_COPY && GetPluginFS()->IsServiceSupported(FS_SERVICE_COPYFROMFS) ||
             operation == SALSHEXT_MOVE && GetPluginFS()->IsServiceSupported(FS_SERVICE_MOVEFROMFS)) &&
            Dirs->Count + Files->Count > 0)
        {
            int count = GetSelCount();
            if (count > 0 || GetCaretIndex() != 0 ||
                Dirs->Count == 0 || strcmp(Dirs->At(0).Name, "..") != 0) // test jestli se nepracuje jen s ".."
            {
                BeginSuspendMode(); // cmuchal si da pohov
                BeginStopRefresh(); // jen aby se nedistribuovaly zpravy o zmenach na cestach

                UserWorkedOnThisPath = TRUE;
                StoreSelection(); // ulozime selection pro prikaz Restore Selection

                ProgressDialogActivateDrop = LastWndFromGetData;

                int selectedDirs = 0;
                if (count > 0)
                {
                    // spocitame kolik adresaru je oznaceno (zbytek oznacenych polozek jsou soubory)
                    int i;
                    for (i = 0; i < Dirs->Count; i++) // ".." nemuzou byt oznaceny, test by byl zbytecny
                    {
                        if (Dirs->At(i).Selected)
                            selectedDirs++;
                    }
                }
                else
                    count = 0;

                int panel = MainWindow->LeftPanel == this ? PANEL_LEFT : PANEL_RIGHT;
                BOOL copy = (operation == SALSHEXT_COPY);
                BOOL operationMask = FALSE;
                BOOL cancelOrHandlePath = FALSE;
                CFSTargetPathBuf targetPath; // feature 528: any length
                if (targetPath == NULL || strlen(tgtPath) >= SAL_MAX_PATH_UTF8) // the latter cannot happen
                {
                    TRACE_E(LOW_MEMORY);
                    ProgressDialogActivateDrop = NULL;
                    EndStopRefresh();
                    EndSuspendMode();
                    free(tgtPath);
                    return 0;
                }
                strcpy(targetPath, tgtPath);
                if (tgtPath[0] == '\\' && tgtPath[1] == '\\' || // UNC cesta
                    tgtPath[0] != 0 && tgtPath[1] == ':')       // klasicka diskova cesta (C:\path)
                {
                    int l = (int)strlen(targetPath);
                    if (l > 3 && targetPath[l - 1] == '\\')
                        targetPath[l - 1] = 0; // krom "c:\" zrusime koncovy backslash
                }
                targetPath[strlen(targetPath) + 1] = 0; // zajistime dve nuly na konci retezce

                // snizime prioritu threadu na "normal" (aby operace prilis nezatezovaly stroj)
                SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_NORMAL);

                BOOL ret = GetPluginFS()->CopyOrMoveFromFS(copy, 5, GetPluginFS()->GetPluginFSName(),
                                                           HWindow, panel,
                                                           count - selectedDirs, selectedDirs,
                                                           targetPath, targetPath.Size(), operationMask,
                                                           cancelOrHandlePath,
                                                           ProgressDialogActivateDrop);

                // opet zvysime prioritu threadu, operace dobehla
                SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_ABOVE_NORMAL);

                if (ret && !cancelOrHandlePath)
                {
                    if (targetPath[0] != 0) // zmena fokusu na 'targetPath'
                    {
                        SetNextFocusName(targetPath); // feature 528: whole or none
                        // RefreshDirectory nemusi probehnout - zdroj se nemusel zmenit - pro sichr postneme message
                        PostMessage(HWindow, WM_USER_DONEXTFOCUS, 0, 0);
                    }

                    // uspesna operace, ale zdroj neodznacime, protoze jde o drag&drop
                    //            SetSel(FALSE, -1, TRUE);   // explicitni prekresleni
                    //            PostMessage(HWindow, WM_USER_SELCHANGED, 0, 0);  // sel-change notify
                    UpdateWindow(MainWindow->HWindow);
                }

                ProgressDialogActivateDrop = NULL;              // pro dalsi pouziti progress dialogu musime globalku vycistit
                if (tgtPath[0] == '\\' && tgtPath[1] == '\\' || // UNC cesta
                    tgtPath[0] != 0 && tgtPath[1] == ':')       // klasicka diskova cesta (C:\path)
                {
#pragma warning(suppress : 4995) // code-page call: the target path is the code-page text of the shell extension's copy hook; copy-hook-for-drag-out-of-archives
                    SHChangeNotify(SHCNE_UPDATEDIR, SHCNF_PATH, tgtPath, NULL);
                }

                EndStopRefresh();
                EndSuspendMode(); // ted uz zase cmuchal nastartuje
            }
        }
        free(tgtPath);
        if (MainWindow->GetActivePanel() != this) // feature 244: the drop activated the other panel
            QFEndAtPathChange();
        return 0;
    }

    case WM_USER_UPDATEPANEL:
    {
        // nekdo rozdistribuoval zpravy (otevrel se messagebox) a je treba updatnou
        // obsah panelu
        RefreshListBox(0, -1, -1, FALSE, FALSE);
        return 0;
    }

    case WM_USER_ENTERMENULOOP:
    case WM_USER_LEAVEMENULOOP:
    {
        // pouze predame hlavnimu oknu
        return SendMessage(MainWindow->HWindow, uMsg, wParam, lParam);
    }

    case WM_USER_CONTEXTMENU:
    {
        CMenuPopup* popup = (CMenuPopup*)(CGUIMenuPopupAbstract*)wParam;
        // pokud je nad timto panelem otevrene Alt+F1(2) menu a RClick patri jemu,
        // predame mu notifikaci
        if (OpenedDrivesList != NULL && OpenedDrivesList->GetMenuPopup() == popup)
        {
            return OpenedDrivesList->OnContextMenu((BOOL)lParam, -1, PANEL_SOURCE, NULL);
        }
        return FALSE; //p.s. nespoustet prikaz, neotevirat submenu
    }

    case WM_TIMER:
    {
        if (wParam == IDT_TREEPROBE) // feature 454: the next slice of looking into collapsed folders
        {
            TreeProbeContinue();
            return 0;
        }
        if (wParam == IDT_TREEPROBE_EMPTY) // feature 454: the folders answered "empty" looked at again
        {
            TreeProbeRecheck();
            return 0;
        }
        if (wParam == IDT_SM_END_NOTIFY)
        {
            KillTimer(HWindow, IDT_SM_END_NOTIFY);
            if (SmEndNotifyTimerSet) // nejde jen o "zatoulany" WM_TIMER
                PostMessage(HWindow, WM_USER_SM_END_NOTIFY_DELAYED, 0, 0);
            SmEndNotifyTimerSet = FALSE;
            return 0;
        }
        else
        {
            if (wParam == IDT_REFRESH_DIR_EX)
            {
                KillTimer(HWindow, IDT_REFRESH_DIR_EX);
                if (RefreshDirExTimerSet) // nejde jen o "zatoulany" WM_TIMER
                    PostMessage(HWindow, WM_USER_REFRESH_DIR_EX_DELAYED, FALSE, RefreshDirExLParam);
                RefreshDirExTimerSet = FALSE;
                return 0;
            }
            else
            {
                if (wParam == IDT_ICONOVRREFRESH)
                {
                    KillTimer(HWindow, IDT_ICONOVRREFRESH);
                    if (IconOvrRefreshTimerSet && // nejde jen o "zatoulany" WM_TIMER
                        Configuration.EnableCustomIconOverlays && Is(ptDisk) &&
                        (UseSystemIcons || UseThumbnails) && IconCache != NULL)
                    {
                        //              TRACE_I("Timer IDT_ICONOVRREFRESH: refreshing icon overlays");
                        LastIconOvrRefreshTime = GetTickCount();
                        SleepIconCacheThread();
                        WakeupIconCacheThread();
                    }
                    IconOvrRefreshTimerSet = FALSE;
                    return 0;
                }
                else
                {
                    if (wParam == IDT_TREEREFRESH) // feature 454: the delayed refresh of a tree's subtree
                    {
                        KillTimer(HWindow, IDT_TREEREFRESH);
                        if (TreeRefreshTimerSet) // an inactive window: the inactive refresh's own rules (review 5)
                            PostMessage(HWindow, !SAL_MAIN_IS_FOREGROUND() ? WM_USER_INACTREFRESH_DIR : WM_USER_REFRESH_DIR,
                                        FALSE, TreeRefreshLParam);
                        TreeRefreshTimerSet = FALSE;
                        return 0;
                    }
                    if (wParam == IDT_INACTIVEREFRESH)
                    {
                        KillTimer(HWindow, IDT_INACTIVEREFRESH);
                        if (InactiveRefreshTimerSet) // nejde jen o "zatoulany" WM_TIMER
                        {
                            //                TRACE_I("Timer IDT_INACTIVEREFRESH: posting refresh!");
                            PostMessage(HWindow, WM_USER_INACTREFRESH_DIR, FALSE, InactRefreshLParam);
                        }
                        InactiveRefreshTimerSet = FALSE;
                        return 0;
                    }
                    if (wParam == IDT_AUTOREFRESHVERIFY) // feature 372: verify a folder without automatic refresh
                    {
                        KillTimer(HWindow, IDT_AUTOREFRESHVERIFY);
                        if (AutoRefreshVerifyTimerSet && (Is(ptDisk) || Is(ptZIPArchive)) && // not just a stray WM_TIMER
                            !RequestBkgndPathCheck(SAL_BKCHK_VERIFY))
                        {
                            TRACE_E("IDT_AUTOREFRESHVERIFY: the background path check could not be started");
                        }
                        AutoRefreshVerifyTimerSet = FALSE;
                        return 0;
                    }
                }
            }
        }
        break;
    }

    case WM_USER_BKGNDCHECK_DONE: // feature 372: the background path check of this panel finished
    {
        if (lParam != 0)
            OnBkgndPathCheckDone((CBkgndPathCheckData*)lParam); // deletes the data
        return 0;
    }

    case WM_USER_REFRESH_DIR_EX:
    {
        if (!RefreshDirExTimerSet)
        {
            if (SetTimer(HWindow, IDT_REFRESH_DIR_EX, wParam ? 5000 : 200, NULL))
            {
                RefreshDirExTimerSet = TRUE;
                RefreshDirExLParam = lParam;
            }
            else
                PostMessage(HWindow, WM_USER_REFRESH_DIR_EX_DELAYED, FALSE, lParam);
        }
        else // cekame na poslani WM_USER_REFRESH_DIR_EX_DELAYED
        {
            if (RefreshDirExLParam < lParam) // vezmeme "novejsi" cas
                RefreshDirExLParam = lParam;

            KillTimer(HWindow, IDT_REFRESH_DIR_EX); // timer nahodime znovu, aby pomaly byl pomaly (5000ms) a rychly byl rychly (200ms) - zkratka nesmi zalezet na typu predchoziho refreshe
            if (!SetTimer(HWindow, IDT_REFRESH_DIR_EX, wParam ? 5000 : 200, NULL))
            {
                RefreshDirExTimerSet = FALSE;
                PostMessage(HWindow, WM_USER_REFRESH_DIR_EX_DELAYED, FALSE, lParam);
            }
        }
        return 0;
    }

    case WM_USER_SM_END_NOTIFY:
    {
        if (!SmEndNotifyTimerSet)
        {
            if (SetTimer(HWindow, IDT_SM_END_NOTIFY, 200, NULL))
            {
                SmEndNotifyTimerSet = TRUE;
                return 0;
            }
            else
                uMsg = WM_USER_SM_END_NOTIFY_DELAYED;
        }
        else
            return 0;
        // tady break nechybi -- pokud se nepovede zalozit timer, provede se WM_USER_SM_END_NOTIFY_DELAYED hned
    }
        //--- byl ukoncen suspend mode, podivame se, jestli nepotrebujeme refresh
    case WM_USER_SM_END_NOTIFY_DELAYED:
    {
        if (SnooperSuspended || StopRefresh)
            return 0;                        // pockame na dalsi WM_USER_SM_END_NOTIFY_DELAYED
        if (PluginFSNeedRefreshAfterEndOfSM) // ma dojit k refreshi plug-in FS?
        {
            PluginFSNeedRefreshAfterEndOfSM = FALSE;
            PostMessage(HWindow, WM_USER_REFRESH_PLUGINFS, 0, 0); // zkusime ho provest ted
        }

        if (NeedRefreshAfterEndOfSM) // ma dojit k refreshi?
        {
            NeedRefreshAfterEndOfSM = FALSE;
            lParam = RefreshAfterEndOfSMTime;
            wParam = FALSE; // nebudeme nahazovat RefreshFinishedEvent
        }
        else
            return 0;
    }
        //--- v adresari byla zaznamenana zmena obsahu pri suspend modu
    case WM_USER_S_REFRESH_DIR:
    {
        if (uMsg == WM_USER_S_REFRESH_DIR && // zmena obsahu zaznamenana behem suspend modu
            !IconCacheValid && UseSystemIcons && Is(ptDisk) && GetNetworkDrive())
        {
            // TRACE_I("Delaying refresh from suspend mode until all icons are read.");
            NeedRefreshAfterIconsReading = TRUE;
            RefreshAfterIconsReadingTime = max(RefreshAfterIconsReadingTime, (int)lParam);
            if (wParam)
                SetEvent(RefreshFinishedEvent); // nejspis zbytecne, ale je to v popisu WM_USER_S_REFRESH_DIR
            return 0;                           // hlaseni o zmene jsme poznamenali (refresh se postne az se dokonci cteni ikonek), koncime zpracovani
        }

        setWait = FALSE;
        if (lParam >= LastRefreshTime)
        {                                                          // nejde o zbytecny stary refresh
            setWait = (GetCursor() != LoadCursor(NULL, IDC_WAIT)); // ceka uz ?
            if (setWait)
                oldCur = SetCursor(LoadCursor(NULL, IDC_WAIT));
            DWORD err = CheckPath(FALSE, NULL, ERROR_SUCCESS, !SnooperSuspended && !StopRefresh);
            if (err == ERROR_SUCCESS)
            {
                if (GetMonitorChanges()) // snooper ho mozna vykopnul ze seznamu
                    ChangeDirectory(this, GetPath(), GetDriveTypeNotAsking(GetPath()) == DRIVE_REMOVABLE);
            }
            else
            {
                if (err == ERROR_USER_TERMINATED)
                {
                    DetachDirectory(this);
                    ChangeToRescuePathOrFixedDrive(HWindow);
                }
            }
        }
    }
        //--- bylo ukonceno cteni ikonek, podivame se, jestli nepotrebujeme refresh
    case WM_USER_ICONREADING_END:
    {
        //      TRACE_I("WM_USER_ICONREADING_END");
        probablyUselessRefresh = FALSE;
        if (uMsg == WM_USER_ICONREADING_END)
        {
            IconCacheValid = TRUE;
            EndOfIconReadingTime = GetTickCount();
            if (NeedRefreshAfterIconsReading) // ma dojit k refreshi?
            {
                //          TRACE_I("Doing delayed refresh (all icons are read).");
                NeedRefreshAfterIconsReading = FALSE;
                lParam = RefreshAfterIconsReadingTime;
                wParam = FALSE; // nebudeme nahazovat RefreshFinishedEvent
                setWait = FALSE;
                probablyUselessRefresh = TRUE; // nejspis jen refresh vyvolany chybne systemem po nacitani ikonek ze sitoveho drivu
                                               //          TRACE_I("delayed refresh (after reading of all icons): probablyUselessRefresh=TRUE");
            }
            else
            {
                if (NeedIconOvrRefreshAfterIconsReading) // refreshneme icon-overlays
                {
                    NeedIconOvrRefreshAfterIconsReading = FALSE;

                    if (Configuration.EnableCustomIconOverlays && Is(ptDisk) &&
                        (UseSystemIcons || UseThumbnails) && IconCache != NULL)
                    {
                        //              TRACE_I("NeedIconOvrRefreshAfterIconsReading: refreshing icon overlays");
                        LastIconOvrRefreshTime = GetTickCount();
                        SleepIconCacheThread();
                        WakeupIconCacheThread();
                    }
                }
                return 0;
            }
        }
    }
        //--- v adresari byla zaznamenana zmena obsahu
    case WM_USER_REFRESH_DIR:
    case WM_USER_REFRESH_DIR_EX_DELAYED:
    case WM_USER_INACTREFRESH_DIR:
    {
        //      if (uMsg == WM_USER_INACTREFRESH_DIR) TRACE_I("WM_USER_INACTREFRESH_DIR");
        if (uMsg != WM_USER_ICONREADING_END)
        {
            if (GetTickCount() - EndOfIconReadingTime < 1000)
            {
                probablyUselessRefresh = TRUE; // do 1 sekundy po dokonceni cteni ikon jeste ocekavame zbytecny refresh zpusobeny ctenim ikonek
                                               //          TRACE_I("less than second after reading of icons was finished: probablyUselessRefresh=TRUE");
            }
            else
            {
                probablyUselessRefresh = (uMsg == WM_USER_REFRESH_DIR_EX_DELAYED || uMsg == WM_USER_INACTREFRESH_DIR); // jde o odlozeny refresh, ktery muze byt take zbytecny (takhle se zamezi nekonecnemu cyklu pri cteni ikon na sitovem disku, ktere vyvolava dalsi refresh)
                                                                                                                       //          TRACE_I("WM_USER_REFRESH_DIR_EX_DELAYED or WM_USER_INACTREFRESH_DIR: probablyUselessRefresh=" << probablyUselessRefresh);
            }
        }
        if ((uMsg == WM_USER_REFRESH_DIR && wParam || // zmena obsahu hlasena snooperem
             uMsg == WM_USER_ICONREADING_END ||       // nebo hlaseni konce cteni ikonek (muze prijit pozde, uz se zase muzou cist ikonky)
             uMsg == WM_USER_INACTREFRESH_DIR) &&     // nebo odlozeny refresh v neaktivnim okne (jde o refresh vyzadany snooperem nebo pri ukonceni suspend modu)
            !IconCacheValid &&
            UseSystemIcons && Is(ptDisk) && GetNetworkDrive())
        {
            //        TRACE_I("Delaying refresh until all icons are read.");
            NeedRefreshAfterIconsReading = TRUE;
            RefreshAfterIconsReadingTime = max(RefreshAfterIconsReadingTime, (int)lParam);
            // hlaseni o zmene jsme poznamenali (refresh se postne az se dokonci cteni ikonek), koncime zpracovani
        }
        else
        {
            if (SnooperSuspended || StopRefresh)
            { // uz je zapnuty suspend mode (pracuje se nad vnitrnimi daty -> nelze je refreshnout)
                NeedRefreshAfterEndOfSM = TRUE;
                RefreshAfterEndOfSMTime = max(RefreshAfterEndOfSMTime, (int)lParam);
                if ((uMsg == WM_USER_S_REFRESH_DIR || uMsg == WM_USER_SM_END_NOTIFY_DELAYED) && setWait)
                {
                    SetCursor(oldCur);
                }
            }
            else // nejde o refresh v suspend modu
            {
                if (lParam >= LastRefreshTime) // nejde o zbytecny stary refresh
                {
                    BOOL isInactiveRefresh = FALSE;
                    BOOL skipRefresh = FALSE;
                    if ((uMsg == WM_USER_REFRESH_DIR && wParam || // zmena obsahu hlasena snooperem
                         uMsg == WM_USER_ICONREADING_END ||       // nebo hlaseni konce cteni ikonek (odlozeny refresh vyzadany snooperem + po ukonceni suspend modu)
                         uMsg == WM_USER_INACTREFRESH_DIR) &&     // nebo odlozeny refresh v neaktivnim okne (jde o refresh vyzadany snooperem nebo pri ukonceni suspend modu)
                        !SAL_MAIN_IS_FOREGROUND())                // neaktivni hlavni okno Salamandera: pribrzdime refreshe, je-li treba
                    {
                        //              TRACE_I("Refresh from snooper in inactive window");
                        isInactiveRefresh = TRUE;
                        // feature 454 (review 20): a tree watching its subtree waits at least its own
                        // pause (up to 2 min) after its last refresh, active or not - the inactive delay
                        // alone (at most 10 s) re-read a slow tree most of the time in the background
                        BOOL haveLast = LastInactiveRefreshStart != LastInactiveRefreshEnd; // nejaky refresh uz probehl od posledni deaktivace
                        DWORD delay = 0;
                        DWORD lastEnd = LastInactiveRefreshEnd;
                        if (haveLast)
                        {
                            delay = 20 * (LastInactiveRefreshEnd - LastInactiveRefreshStart);
                            //                TRACE_I("Calculated delay between refreshes is " << delay);
                            if (delay < MIN_DELAY_BETWEENINACTIVEREFRESHES)
                                delay = MIN_DELAY_BETWEENINACTIVEREFRESHES;
                            if (delay > MAX_DELAY_BETWEENINACTIVEREFRESHES)
                                delay = MAX_DELAY_BETWEENINACTIVEREFRESHES;
                        }
                        BOOL forced = InactiveRefreshForcedWnd == HWindow;
                        if (forced)
                            InactiveRefreshForcedWnd = NULL; // taken once
                        if (SnoopRecursive && TreeLastRefreshEnd != 0 && !forced)
                        {
                            DWORD treePause = SalTreeRefreshPause(TRUE, SalTreeRefreshBasis(TreeLastRefreshMs, TreePrevRefreshMs),
                                                                  REFRESH_PAUSE, REFRESH_PAUSE_TREE, REFRESH_PAUSE_TREE_MAX);
                            if (treePause > delay)
                                delay = treePause;
                            if (!haveLast || (int)(TreeLastRefreshEnd - lastEnd) > 0)
                                lastEnd = TreeLastRefreshEnd; // the later of the two refreshes
                            haveLast = TRUE;
                        }
                        if (haveLast)
                        {
                            //                TRACE_I("Delay between refreshes is " << delay);
                            DWORD ti = GetTickCount();
                            //                TRACE_I("Last refresh was before " << ti - lastEnd);
                            if (InactiveRefreshTimerSet ||  // timer uz bezi, jen na nej pockame
                                ti - lastEnd + 100 < delay) // +100 aby se timer nenahazoval "zbytecne" (at je odklad refreshe aspon o 100ms)
                            {
                                //                  TRACE_I("Delaying refresh");
                                if (!InactiveRefreshTimerSet) // timer jeste nebezi, zalozime ho
                                {
                                    //                    TRACE_I("Setting timer");
                                    if (SetTimer(HWindow, IDT_INACTIVEREFRESH, max(200, delay - (ti - lastEnd)), NULL))
                                    {
                                        InactiveRefreshTimerSet = TRUE;
                                        InactRefreshLParam = lParam;
                                        skipRefresh = TRUE;
                                    }
                                }
                                else // timer uz bezi, jen na nej pockame
                                {
                                    //                    TRACE_I("Timer already set");
                                    if (lParam > InactRefreshLParam)
                                        InactRefreshLParam = lParam; // prevezmeme novejsi cas do InactRefreshLParam
                                    skipRefresh = TRUE;
                                }
                            }
                        }
                    }
                    if (!skipRefresh && !isInactiveRefresh && uMsg == WM_USER_REFRESH_DIR && wParam && SnoopRecursive)
                    {
                        // feature 454: a tree watching its subtree is told about every write below its
                        // root and re-reads every expanded folder: a change waits until the pause after
                        // its last refresh is over (twice that refresh's duration, 1 s - 2 min) - only this
                        // panel waits, the snooper keeps watching the others (review 3, 4); an inactive
                        // window keeps the inactive delay (20x the duration, at least 2 s) - review 5
                        DWORD ti = GetTickCount();
                        // review 18: the shorter of the last two refreshes - one that hung on a share for
                        // a moment does not hold the next change back for minutes
                        DWORD pause = SalTreeRefreshPause(TRUE, SalTreeRefreshBasis(TreeLastRefreshMs, TreePrevRefreshMs),
                                                          REFRESH_PAUSE, REFRESH_PAUSE_TREE, REFRESH_PAUSE_TREE_MAX);
                        if (TreeRefreshTimerSet)
                        {
                            if (lParam > TreeRefreshLParam)
                                TreeRefreshLParam = lParam;
                            skipRefresh = TRUE;
                        }
                        else if (TreeLastRefreshEnd != 0 && ti - TreeLastRefreshEnd < pause &&
                                 SetTimer(HWindow, IDT_TREEREFRESH, max(100, pause - (ti - TreeLastRefreshEnd)), NULL))
                        {
                            TreeRefreshTimerSet = TRUE;
                            TreeRefreshLParam = lParam;
                            skipRefresh = TRUE;
                        }
                    }
                    if (!skipRefresh)
                    {
                        if (uMsg == WM_USER_REFRESH_DIR || uMsg == WM_USER_REFRESH_DIR_EX_DELAYED ||
                            uMsg == WM_USER_ICONREADING_END || uMsg == WM_USER_INACTREFRESH_DIR)
                        {
                            setWait = (GetCursor() != LoadCursor(NULL, IDC_WAIT)); // ceka uz ?
                            if (setWait)
                                oldCur = SetCursor(LoadCursor(NULL, IDC_WAIT));
                        }
                        CSalHeapString pathBackup; // feature 525: whole (cut at 259 bytes, a longer path looked changed each time)
                        CPanelType typeBackup;
                        if (isInactiveRefresh)
                        {
                            pathBackup.Copy(GetPath(), 0); // zajimaji nas jen diskove cesty a cesty do archivu (u plugin-FS nas snooper o zmenach neinformuje)
                            typeBackup = GetPanelType();
                            LastInactiveRefreshStart = GetTickCount();
                        }

                        HANDLES(EnterCriticalSection(&TimeCounterSection));
                        LastRefreshTime = MyTimeCounter++;
                        HANDLES(LeaveCriticalSection(&TimeCounterSection));

                        BOOL treeTimed = SnoopRecursive; // feature 454: the duration sets the next pause
                        DWORD treeStart = GetTickCount();
                        // the listing below resets both durations (InvalidateChanges...): the one before is
                        // taken now (review 19: it was always 0, so the pause was always 1 s)
                        DWORD treePrevMs = TreeLastRefreshEnd != 0 ? TreeLastRefreshMs : SAL_TREE_NO_REFRESH;
                        std::string treePathBefore;
                        if (treeTimed)
                            treePathBefore = GetPath();
                        RefreshDirectory(probablyUselessRefresh, FALSE, isInactiveRefresh);
#ifdef _DEBUG
                        {
                            int probeSide = this == MainWindow->LeftPanel ? 0 : 1;
                            TreeProbeRefreshCount[probeSide]++;
                            TreeProbeRefreshMsSum[probeSide] += GetTickCount() - treeStart;
                        }
#endif
                        if (treeTimed)
                        {
                            TreeLastRefreshEnd = GetTickCount();
                            // review 20: a refresh that moved the panel elsewhere (the root deleted) has no
                            // earlier refresh of the new path
                            TreePrevRefreshMs = Is(ptDisk) && strcmp(treePathBefore.c_str(), GetPath()) == 0 ? treePrevMs : SAL_TREE_NO_REFRESH;
                            TreeLastRefreshMs = TreeLastRefreshEnd - treeStart;
#ifdef _DEBUG
                            extern DWORD TreeProbeRefreshBoostMs;
                            TreeLastRefreshMs += TreeProbeRefreshBoostMs; // probe seam 12: a slow share
#endif
                            if (TreeLastRefreshEnd == 0)
                                TreeLastRefreshEnd = 1; // 0 = no refresh yet
                        }

                        if (isInactiveRefresh)
                        {
                            if (typeBackup != GetPanelType() || !SalNameEqualOrdinalCI(pathBackup.Text(), -1, GetPath(), -1))
                            { // pokud doslo ke zmene cesty (nejspis nekdo prave smazal adresar zobrazeny v panelu), provedeme pripadny dalsi refresh bez cekani (da se ocekavat, ze smazou i adresar nove zobrazeny v panelu, tak abysme z nej umeli rychle "vycouvat")
                                LastInactiveRefreshEnd = LastInactiveRefreshStart;
                            }
                            else
                            {
                                LastInactiveRefreshEnd = GetTickCount();
                                if ((int)(LastInactiveRefreshEnd - LastInactiveRefreshStart) <= 0)
                                    LastInactiveRefreshEnd = LastInactiveRefreshStart + 1; // nesmi byt shodne (to je stav "zatim zadny refresh")
                            }
                        }
                        /*  // Petr: nevim proc bylo nastaveni LastRefreshTime az zde - logicky pokud dojde ke zmene behem refreshe, je nutne udelat dalsi refresh - sralo se to v Nethoodu, protoze enumeracni thread stihl postnout refresh jeste pred dokoncenim RefreshDirectory, tedy doslo k jeho vyignorovani (je to refresh behem refreshe)
              HANDLES(EnterCriticalSection(&TimeCounterSection));
              LastRefreshTime = MyTimeCounter++;
              HANDLES(LeaveCriticalSection(&TimeCounterSection));
*/
                        if (setWait)
                            SetCursor(oldCur);
                    }
                }
                //          else TRACE_I("Skipping useless refresh (it's time is older than time of last refresh)");
            }
        }
        if (wParam)
            SetEvent(RefreshFinishedEvent);
        return 0;
    }

    case WM_USER_REFRESH_PLUGINFS:
    {
        if (SnooperSuspended || StopRefresh)
        { // uz je zapnuty suspend mode (pracuje se nad vnitrnimi daty -> nelze je refreshnout)
            // navic muzeme byt i uvnitr plug-inu -> vicenasobne volani metod plug-inu nepodporujeme
            PluginFSNeedRefreshAfterEndOfSM = TRUE;
        }
        else
        { // nejsme uvnitr plug-inu
            if (Is(ptPluginFS))
            {
                if (GetPluginFS()->NotEmpty())
                    GetPluginFS()->Event(FSE_ACTIVATEREFRESH, GetPanelCode());
            }
        }
        return 0;
    }

    case WM_USER_REFRESHINDEX:
    case WM_USER_REFRESHINDEX2:
    {
        BOOL isDir = (int)wParam < Dirs->Count;
        CFileData* file = isDir ? &Dirs->At((int)wParam) : (((int)wParam < Dirs->Count + Files->Count) ? &Files->At((int)wParam - Dirs->Count) : NULL);

        if (uMsg == WM_USER_REFRESHINDEX)
        {
            // pokud slo o nacteni "staticke" ikony asociace, ulozime ji do Associations (pocita
            // i s thumbnaily - nedopadne podminka na Flag==1 nebo 2)
            if (file != NULL && !isDir &&                                   // jde o soubor
                (!Is(ptPluginFS) || GetPluginIconsType() != pitFromPlugin)) // nejde o ikonu z plug-inu
            {
                // worst-case UTF-8 name component + DWORD terminator (feature 031)
                char buf[SAL_FIND_NAME_U8 + 4]; // pripona malymi pismeny
                static_assert(sizeof(buf) >= SAL_FIND_NAME_U8 + 4,
                              "031: buffer must hold a worst-case UTF-8 name component");
                char *s1 = buf, *s2 = file->Ext;
                char* s1End = buf + sizeof(buf) - sizeof(DWORD); // bounded copy (feature 031)
                while (s1 < s1End && *s2 != 0)
                    *s1++ = LowerCase[*s2++];
                *((DWORD*)s1) = 0;
                int index;
                CIconSizeEnum iconSize = IconCache->GetIconSize();
                // plugin-supplied names may exceed the disk component bound;
                // skip the icon propagation instead of overflowing (feature 031)
                BOOL nameFits = file->NameLen + sizeof(DWORD) <= sizeof(buf);
                if (nameFits &&
                    Associations.GetIndex(buf, index) &&             // pripona ma ikonku (asociaci)
                    (Associations[index].GetIndex(iconSize) == -1 || // jde o ikonku, ktera se nacita
                     Associations[index].GetIndex(iconSize) == -3))
                {
                    int icon;
                    CIconList* srcIconList;
                    int srcIconListIndex;
                    if (Is(ptPluginFS) && UseThumbnails) // feature 562: the key of the icon is the extension (ReadDirectory)
                    {
                        int extLen = (int)strlen(buf); // shorter than the name, which fits
                        memmove(buf + 1, buf, extLen);
                        buf[0] = '\\';
                        *(DWORD*)(buf + 1 + extLen) = 0;
                    }
                    else
                    {
                        memmove(buf, file->Name, file->NameLen);
                        *(DWORD*)(buf + file->NameLen) = 0;
                    }
                    if (IconCache->GetIndex(buf, icon, NULL, NULL) &&                                 // icon-thread ji nacita
                        (IconCache->At(icon).GetFlag() == 1 || IconCache->At(icon).GetFlag() == 2) && // ikona je nactena nova nebo stara
                        IconCache->GetIcon(IconCache->At(icon).GetIndex(),
                                           &srcIconList, &srcIconListIndex)) // povede se ziskat nactenou ikonku
                    {                                                        // ikonka pro priponu -> icon-thread uz ji nacetl
                        CIconList* dstIconList;
                        int dstIconListIndex;
                        int i = Associations.AllocIcon(&dstIconList, &dstIconListIndex, iconSize);
                        if (i != -1) // ziskali jsme misto pro novou ikonku
                        {            // nakopirujeme si ji z IconCache do Associations
                            Associations[index].SetIndex(i, iconSize);

                            BOOL leaveSection;
                            if (!IconCacheValid)
                            {
                                HANDLES(EnterCriticalSection(&ICSectionUsingIcon));
                                leaveSection = TRUE;
                            }
                            else
                                leaveSection = FALSE;

                            dstIconList->Copy(dstIconListIndex, srcIconList, srcIconListIndex);

                            if (leaveSection)
                            {
                                HANDLES(LeaveCriticalSection(&ICSectionUsingIcon));
                            }

                            if (!StopIconRepaint)
                            {
                                // panely prekreslime pouze pokud odpovidaji velikosti ikon
                                if (iconSize == GetIconSizeForCurrentViewMode())
                                    RepaintIconOnly(-1); // u nas vsechny

                                CFilesWindow* otherPanel = MainWindow->GetOtherPanel(this);
                                if (iconSize == otherPanel->GetIconSizeForCurrentViewMode())
                                    otherPanel->RepaintIconOnly(-1); // a u sousedu vsechny
                            }
                            else
                                PostAllIconsRepaint = TRUE;
                        }
                    }
                }
            }
        }

        // provedeme prekresleni postizeneho indexu
        if (file != NULL) // file se zde pouziva jen pro test na NULL
        {
            if (!StopIconRepaint) // pokud je povoleno prekreslovani ikon
                RepaintIconOnly((int)wParam);
            else
                PostAllIconsRepaint = TRUE;
        }
        return 0;
    }

    case WM_USER_DROPCOPYMOVE:
    {
        CTmpDropData* data = (CTmpDropData*)wParam;
        if (data != NULL)
        {
            FocusFirstNewItem = TRUE;
            DropCopyMove(data->Copy, data->TargetPath, data->Data);
            DestroyCopyMoveData(data->Data);
            delete data;
        }
        return 0;
    }

    case WM_USER_DROPTOARCORFS:
    {
        CTmpDragDropOperData* data = (CTmpDragDropOperData*)wParam;
        if (data != NULL)
        {
            FocusFirstNewItem = TRUE;
            DragDropToArcOrFS(data);
            delete data->Data;
            delete data;
        }
        return 0;
    }

    case WM_USER_EQUIVPAIRNOTICE:
    { // feature 004 (FR-007): the listing found two canonically equivalent but
        // differently stored names; inform the user once (after the listing is done)
        if (GetEquivalentPairNoticeName()[0] != 0)
        {
            char buf[SAL_FIND_NAME_U8 + 1200]; // the sentences take 600 bytes in Russian (feature 549)
            // feature 042: LoadStrU8, not LoadStr. The name is UTF-8; a template
            // in the machine's legacy codepage would make the composed string
            // invalid UTF-8, and CMessageBox accepts its wide drawing path only
            // when the WHOLE body converts. One ANSI ingredient therefore costs
            // the entire notice its wide path: the localized sentences still
            // render (they are legacy bytes drawn as legacy text) but the name
            // becomes mojibake - reported as "ÄŤ-dir" for "č-dir".
            // Note this is invisible in English: English resources are pure
            // ASCII, ASCII is valid UTF-8, so the composed string converts
            // cleanly. Only localized builds show the defect.
            _snprintf_s(buf, _TRUNCATE, LoadStrU8(IDS_EQUIVNAMESPAIR), GetEquivalentPairNoticeName());
            SetEquivalentPairNoticeName(NULL);
            SalMessageBox(HWindow, buf, LoadStrU8(IDS_INFOTITLE), MB_OK | MB_ICONINFORMATION);
        }
        return 0;
    }

    case WM_USER_CHANGEDIR:
    {
        // postprocessing provedeme jen u cest, ktere jsme ziskali jako text (a ne primo dropnutim adresare)
        // (heap buffer: the path may be long - feature 004; this is a window procedure,
        //  so a SAL_MAX_PATH_UTF8-sized stack buffer is not an option)
        if (lParam == 0) // feature 097: the dropped path did not fit and was refused (stswnd.cpp)
        {
            SalMessageBox(HWindow, LoadStrU8(IDS_TOOLONGPATH), LoadStrU8(IDS_ERRORCHANGINGDIR),
                          MB_OK | MB_ICONEXCLAMATION);
            return 0;
        }
        char* buff = (char*)malloc(SAL_MAX_PATH_UTF8);
        if (buff == NULL)
        {
            TRACE_E(LOW_MEMORY);
            return 0;
        }
        lstrcpyn(buff, (char*)lParam, SAL_MAX_PATH_UTF8);
        if (!(BOOL)wParam || PostProcessPathFromUser(HWindow, buff, SAL_MAX_PATH_UTF8))
            ChangeDir(buff, -1, NULL, 3 /*change-dir*/, NULL, (BOOL)wParam);
        free(buff);
        return 0;
    }

    case WM_USER_TREE_DROPKEYS: // feature 454: the Esc that stopped a tree refresh (review 8)
    {
        MSG msg;
        while (PeekMessage(&msg, NULL, WM_KEYFIRST, WM_KEYLAST, PM_REMOVE))
            ;
        return 0;
    }

    case WM_USER_FOCUSFILE:
    {
        // Musime okno vytahnout uz tady, protoze behem volani ChangeDir muze dojit
        // k vyskoceni messageboxu (cesta neexistuje) a ten by zustal pod Findem.
        SetForegroundWindow(MainWindow->HWindow);
        if (IsIconic(MainWindow->HWindow))
        {
            ShowWindow(MainWindow->HWindow, SW_RESTORE);
        }
        QFEndAtPathChange(); // feature 244: the file asked for is shown even when the search hides it
        // feature 454: in a tree a folder below the root is revealed with the file in it (its folder
        // expands, the file gets the focus) - the folder alone would leave the focus on the folder row
        BOOL treeFocus = IsTreeActive() && ((char*)wParam)[0] != 0; // "" = only the folder (cache.cpp)
        // feature 454 test phase (G1 D3): the panel's folder in another spelling is this folder only by
        // identity - in a folder that tells names apart by case "cs\d" is the twin of "cs\D" (its file
        // was focused in the wrong folder); an unknown identity goes through ChangeDir. The same spelling
        // is compared without a trailing backslash (Find passes "C:\foo\", review 23)
        BOOL same = Is(ptDisk) && SalTreeRootsSameSpelling(GetPath(), (char*)lParam);
        if (!same && Is(ptDisk) && SalPathEqualOrdinalCI(GetPath(), (char*)lParam))
        {
            CReadingServer asking(GetPath()); // feature 559
            same = SalPathsAreSameFile(GetPath(), (char*)lParam);
        }
        if (same || ChangeDir((char*)lParam, -1, treeFocus ? (char*)wParam : NULL))
        {
            // feature 454: a tree's rows are named relative to its root - the file's own name alone
            // would focus a same-named file at the root (review 4); a file outside it focuses nothing
            if (IsTreeActive())
            {
                if (((char*)wParam)[0] != 0)
                    TreeSetNextFocusInFolder((char*)lParam, (char*)wParam);
                else
                    NextFocusName[0] = 0;
            }
            else
                strcpy(NextFocusName, (char*)wParam);
            SendMessage(HWindow, WM_USER_DONEXTFOCUS, 0, 0);
            //        SetForegroundWindow(MainWindow->HWindow);  // tady uz je pozde - presunuto nahoru
            UpdateWindow(MainWindow->HWindow);
        }
        return 0;
    }

    case WM_USER_VIEWFILE:
    {
        COpenViewerData* data = (COpenViewerData*)wParam;
        ViewFile(data->FileName, (BOOL)lParam, 0xFFFFFFFF, data->EnumFileNamesSourceUID,
                 data->EnumFileNamesLastFileIndex);
        return 0;
    }

    case WM_USER_EDITFILE:
    {
        EditFile((char*)wParam);
        return 0;
    }

    case WM_USER_VIEWFILEWITH:
    {
        COpenViewerData* data = (COpenViewerData*)wParam;
        ViewFile(data->FileName, FALSE, (DWORD)lParam, data->EnumFileNamesSourceUID, // FIXME_X64 - overit pretypovani na (DWORD)
                 data->EnumFileNamesLastFileIndex);
        return 0;
    }

    case WM_USER_EDITFILEWITH:
    {
        EditFile((char*)wParam, (DWORD)lParam); // FIXME_X64 - overit pretypovani na (DWORD)
        return 0;
    }

        //    case WM_USER_RENAME_NEXT_ITEM:
        //    {
        //      int index = GetCaretIndex();
        //      QuickRenameOnIndex(index + (wParam ? 1 : -1));
        //      return 0;
        //    }

    case WM_USER_DONEXTFOCUS: // pokud to jiz nestihl RefreshDirectory, udelame to tady
    {
        DontClearNextFocusName = FALSE;
        if (NextFocusName[0] != 0) // je-li co fokusit
        {
            int total = Files->Count + Dirs->Count;
            int found = -1;
            int i;
            for (i = 0; i < total; i++)
            {
                CFileData* f = (i < Dirs->Count) ? &Dirs->At(i) : &Files->At(i - Dirs->Count);
                if (SalNameEqualOrdinalCI(f->Name, -1, NextFocusName, -1)) // feature 092: the file system's identity rule, not the code-page byte fold
                {
                    if (strcmp(f->Name, NextFocusName) == 0) // soubor nalezen presne
                    {
                        NextFocusName[0] = 0;
                        SetCaretIndex(i, FALSE);
                        break;
                    }
                    if (found == -1)
                        found = i; // soubor nalezen (ignore-case)
                }
            }
            if (i == total && found != -1)
            {
                NextFocusName[0] = 0;
                SetCaretIndex(found, FALSE);
            }
        }
        return 0;
    }

    case WM_USER_SELCHANGED:
    {
        int count = GetSelCount();
        if (count != 0)
        {
            TreeGoneNote = tgnNone; // feature 565
            CQuadWord selectedSize(0, 0);
            BOOL displaySize = (ValidFileData & (VALID_DATA_SIZE | VALID_DATA_PL_SIZE)) != 0;
            int totalCount = Dirs->Count + Files->Count;
            int files = 0;
            int dirs = 0;

            CQuadWord plSize;
            BOOL plSizeValid = FALSE;
            BOOL testPlSize = (ValidFileData & VALID_DATA_PL_SIZE) && PluginData.NotEmpty();
            BOOL sizeValid = (ValidFileData & VALID_DATA_SIZE) != 0;
            int i;
            for (i = 0; i < totalCount; i++)
            {
                BOOL isDir = i < Dirs->Count;
                CFileData* f = isDir ? &Dirs->At(i) : &Files->At(i - Dirs->Count);
                if (i == 0 && isDir && strcmp(Dirs->At(0).Name, "..") == 0)
                    continue;
                if (f->Selected == 1)
                {
                    if (isDir)
                        dirs++;
                    else
                        files++;
                    plSizeValid = testPlSize && PluginData.GetByteSize(f, isDir, &plSize);
                    if (plSizeValid || sizeValid && (!isDir || f->SizeValid))
                        selectedSize += plSizeValid ? plSize : f->Size;
                    else
                        displaySize = FALSE; // soubor nezname velikosti nebo adresar bez zname/vypocitane velikosti
                }
            }
            if (files > 0 || dirs > 0)
            {
                char buff[1000];
                DWORD varPlacements[100];
                int varPlacementsCount = 100;
                BOOL done = FALSE;
                if (Is(ptZIPArchive) || Is(ptPluginFS))
                {
                    if (PluginData.NotEmpty())
                    {
                        if (PluginData.GetInfoLineContent(MainWindow->LeftPanel == this ? PANEL_LEFT : PANEL_RIGHT,
                                                          NULL, FALSE, files, dirs,
                                                          displaySize, selectedSize, buff,
                                                          varPlacements, varPlacementsCount))
                        {
                            done = TRUE;
                            if (StatusLine->SetText(buff))
                                StatusLine->SetSubTexts(varPlacements, varPlacementsCount);
                        }
                        else
                            varPlacementsCount = 100; // mohlo se poskodit
                    }
                }
                if (!done)
                {
                    char text[200];
                    if (displaySize)
                    {
                        ExpandPluralBytesFilesDirs(text, 200, selectedSize, files, dirs, TRUE, TRUE); // u8: drawn by the information line
                        LookForSubTexts(text, varPlacements, &varPlacementsCount);
                    }
                    else
                        ExpandPluralFilesDirs(text, 200, files, dirs, epfdmSelected, FALSE, TRUE); // u8: drawn by the information line
                    if (StatusLine->SetText(text) && displaySize)
                        StatusLine->SetSubTexts(varPlacements, varPlacementsCount);
                    varPlacementsCount = 100; // mohlo se poskodit
                }
            }
            else
                TRACE_E("Unexpected situation in CFilesWindow::WindowProc(WM_USER_SELCHANGED)");
        }

        if (count == 0)
        {
            LastFocus = INT_MAX;
            int index = GetCaretIndex();
            ItemFocused(index); // pri odznaceni
        }
        // feature 565: posted by the listing, so the change of the path is over; from now on a move ends the note
        // (without items the listing may be the one of a change that is still running: OnEnterIdle ends it)
        if (Dirs->Count + Files->Count > 0)
            TreeGoneNoteSettle();
        QFStatusFallback();       // feature 244
        IdleRefreshStates = TRUE; // pri pristim Idle vynutime kontrolu stavovych promennych
        return 0;
    }

    case WM_CREATE:
    {
        //---  pridani tohoto panelu do pole zdroju pro enumeraci souboru ve viewerech
        EnumFileNamesAddSourceUID(HWindow, &EnumFileNamesSourceUID);

        //---  vytvoreni listboxu se soubory a adresari
        ListBox = new CFilesBox(this);
        if (ListBox == NULL)
        {
            TRACE_E(LOW_MEMORY);
            return -1;
        }
        //---  vytvoreni statusliny s informacemi o akt. souboru
        StatusLine = new CStatusWindow(this, blBottom, ooStatic);
        if (StatusLine == NULL)
        {
            TRACE_E(LOW_MEMORY);
            return -1;
        }
        ToggleStatusLine();
        //---  vytvoreni statusliny s informacemi o akt. adresari
        DirectoryLine = new CStatusWindow(this, blTop, ooStatic);
        if (DirectoryLine == NULL)
        {
            TRACE_E(LOW_MEMORY);
            return -1;
        }
        DirectoryLine->SetLeftPanel(MainWindow->LeftPanel == this);
        ToggleDirectoryLine();
        //---  feature 078: the tab strip object; its window is created by SetTabsEnabled() once the option is known
        TabStrip = new CTabWindow(this);
        if (TabStrip == NULL)
        {
            TRACE_E(LOW_MEMORY);
            return -1;
        }
        //---  nahozeni typu viewu + nacteni obsahu adresare
        SetThumbnailSize(Configuration.ThumbnailSize); // musi existovat ListBox
        if (!ListBox->CreateExW(WS_EX_WINDOWEDGE,
                                CFILESBOX_CLASSNAMEW,
                                L"",
                                WS_BORDER | WS_CHILD | WS_CLIPSIBLINGS | WS_CLIPCHILDREN,
                                0, 0, 0, 0, // dummy
                                HWindow,
                                (HMENU)IDC_FILES,
                                HInstance,
                                ListBox))
        {
            TRACE_E("Unable to create listbox.");
            return -1;
        }
        RegisterDragDrop();

        int index;
        switch (GetViewMode())
        {
            //        case vmThumbnails: index = 0; break;
            //        case vmBrief: index = 1; break;
        case vmDetailed:
            index = 2;
            break;
        default:
        {
            TRACE_E("Unsupported ViewMode=" << GetViewMode());
            index = 2;
        }
        }
        SelectViewTemplate(index, FALSE, FALSE);
        ShowWindow(ListBox->HWindow, SW_SHOW);

        // srovname nastaveni promenne AutomaticRefresh a directory-liny
        SetAutomaticRefresh(AutomaticRefresh, TRUE);

        return 0;
    }

    case WM_DESTROY:
    {
        //---  zruseni tohoto panelu z pole zdroju pro enumeraci souboru ve viewerech
        if (QuickSearchMode && QFMode) // feature 244: the full listing back, no repaint of a closing panel
        {
            QuickSearchMode = FALSE;
            QFMode = FALSE;
            QFEndView(FALSE);
        }
        EnumFileNamesRemoveSourceUID(HWindow);
        CancelUI(); // cancel QuickSearch and QuickEdit
        LastRefreshTime = INT_MAX;
        BeginStopRefresh();
        DetachDirectory(this);
        //---  uvolneni child-oken
        RevokeDragDrop();
        ListBox->DetachWindow();
        delete ListBox;
        ListBox = NULL; // pro jistotu, at se chyby ukazou...

        if (TabStrip != NULL) // feature 078
        {
            TabStrip->DestroyWindow();
            delete TabStrip;
            TabStrip = NULL;
        }

        StatusLine->DestroyWindow();
        delete StatusLine;
        StatusLine = NULL;

        DirectoryLine->DestroyWindow();
        delete DirectoryLine;
        DirectoryLine = NULL; // oprava padacky
                              //---
        return 0;
    }

    case WM_USER_ENUMFILENAMES: // hledani dalsiho/predchoziho jmena pro viewer
    {
        HANDLES(EnterCriticalSection(&FileNamesEnumDataSect));

        if (InactiveRefreshTimerSet) // pokud je zde odlozeny refresh, musime jej provest ihned, jinak budeme enumerovat nad neaktualnim listingem; pokud bude dele trvat nevadi, GetFileNameForViewer si na vysledek pocka...
        {
            //        TRACE_I("Refreshing during enumeration (refresh in inactive window was delayed)");
            KillTimer(HWindow, IDT_INACTIVEREFRESH);
            InactiveRefreshTimerSet = FALSE;
            LastInactiveRefreshEnd = LastInactiveRefreshStart;
            HWND forcedBefore = InactiveRefreshForcedWnd;
            InactiveRefreshForcedWnd = HWindow; // feature 454 (review 21): not delayed again by a tree's pause
            SendMessage(HWindow, WM_USER_INACTREFRESH_DIR, FALSE, InactRefreshLParam);
            InactiveRefreshForcedWnd = forcedBefore;
        }
        if (TreeRefreshTimerSet) // feature 454: the same for a tree's delayed refresh (review 5)
        {
            KillTimer(HWindow, IDT_TREEREFRESH);
            TreeRefreshTimerSet = FALSE;
            SendMessage(HWindow, WM_USER_REFRESH_DIR, FALSE, TreeRefreshLParam);
        }

        if ((int)wParam /* reqUID */ == FileNamesEnumData.RequestUID && // nedoslo k zadani dalsiho pozadaku (tento by pak byl k nicemu)
            EnumFileNamesSourceUID == FileNamesEnumData.SrcUID &&       // nedoslo ke zmene zdroje
            !FileNamesEnumData.TimedOut)                                // na vysledek jeste nekdo ceka
        {
            const BOOL onPluginFS = ViewNextFromPanel(this); // feature 563
            if (Files != NULL && (Is(ptDisk) || onPluginFS))
            {
                FileNamesEnumData.OnPluginFS = onPluginFS;
                BOOL selExists = FALSE;
                if (FileNamesEnumData.PreferSelected) // je-li to treba, zjistime jestli existuje selectiona
                {
                    int i;
                    for (i = 0; i < Files->Count; i++)
                    {
                        if (Files->At(i).Selected)
                        {
                            selExists = TRUE;
                            break;
                        }
                    }
                }

                int index = FileNamesEnumData.LastFileIndex;
                int count = Files->Count;
                BOOL indexNotFound = TRUE;
                const char* lastRel = NULL; // feature 454: the viewed file's name relative to the panel path
                if (index == -1) // hledame od prvniho nebo od posledniho
                {
                    if (FileNamesEnumData.RequestType == fnertFindPrevious)
                        index = count; // hledame predchozi + mame zacit na poslednim
                                       // else  // hledame nasledujici + mame zacit na prvnim
                }
                else
                {
                    if (FileNamesEnumData.LastFileName[0] != 0) // zname plne jmeno souboru na 'index', zkontrolujeme jestli nedoslo k rozesunuti/sesunuti pole + pripadne dohledame novy index
                    {
                        int pathLen = (int)strlen(GetPath());
                        // feature 092: the panel path is the PREFIX of the file's full name; the name starts
                        // at the byte count measured on the full name, not at pathLen
                        int pathBytes = 0;
                        // feature 563: a plug-in's file system: the viewer knows the copy; a name without a path is the panel's
                        const char* fsItem = NULL;
                        if (onPluginFS)
                            fsItem = strchr(FileNamesEnumData.LastFileName, '\\') != NULL ? ViewNextItemOfCopy(FileNamesEnumData.SrcUID, FileNamesEnumData.LastFileName) : FileNamesEnumData.LastFileName;
                        if (onPluginFS ? fsItem != NULL : SalPathHasPrefixOrdinalCI(FileNamesEnumData.LastFileName, GetPath(), pathLen, &pathBytes))
                        { // cesta k souboru se musi shodovat s cestou v panelu ("always true")
                            const char* name = onPluginFS ? fsItem : FileNamesEnumData.LastFileName + pathBytes;
                            if (!onPluginFS && (*name == '\\' || *name == '/'))
                                name++;
                            lastRel = name;

                            CFileData* f = (index >= 0 && index < count) ? &Files->At(index) : NULL;
                            // feature 261: only the byte-identical name - in a case-sensitive folder the twin
                            // "a.txt" of the viewed "A.txt" moved to its index when another program added a file
                            // before it, and next / previous started from the wrong twin
                            int nameLen = (int)strlen(name);
                            BOOL nameIsSame = f != NULL && (int)f->NameLen == nameLen && memcmp(f->Name, name, nameLen) == 0;
                            if (nameIsSame)
                                indexNotFound = FALSE;
                            if (f == NULL || !nameIsSame)
                            { // jmeno na indexu 'index' neni FileNamesEnumData.LastFileName, zkusime najit novy index tohoto jmena
                                // feature 261 (salnamerun.h): the byte-identical file, else the only one of the same
                                // name ignoring case (feature 092: the file system's identity rule), never one of two
                                int i = SalNamePickIndex(count, name, nameLen,
                                                         [this](int k, const char** n, int* len)
                                                         {
                                                             *n = Files->At(k).Name;
                                                             *len = (int)Files->At(k).NameLen;
                                                         });
                                if (i != -1) // novy index nalezen
                                {
                                    indexNotFound = FALSE;
                                    index = i;
                                }
                            }
                        }
                        else
                            TRACE_E("Unexpected situation in WM_USER_ENUMFILENAMES: paths are different!");
                    }
                    if (index >= count)
                    {
                        if (FileNamesEnumData.RequestType == fnertFindNext)
                            index = count - 1;
                        else
                            index = count;
                    }
                    if (index < 0)
                        index = 0;
                }

                int wantedViewerType = 0;
                BOOL onlyAssociatedExtensions = FALSE;
                if (FileNamesEnumData.OnlyAssociatedExtensions) // preje si viewer filtrovani podle asociovanych pripon?
                {
                    if (FileNamesEnumData.Plugin != NULL) // viewer z pluginu
                    {
                        int pluginIndex = Plugins.GetIndex(FileNamesEnumData.Plugin);
                        if (pluginIndex != -1) // "always true"
                        {
                            wantedViewerType = -1 - pluginIndex;
                            onlyAssociatedExtensions = TRUE;
                        }
                    }
                    else // interni viewer
                    {
                        wantedViewerType = VIEWER_INTERNAL;
                        onlyAssociatedExtensions = TRUE;
                    }
                }

                // feature 454 (FR-030): in a tree next / previous walk the files of the viewed file's
                // folder in row order (the panel's item order mixes the folders); 'treeFiles' holds
                // those file indexes in row order, 'treePos' the walk's position in it (next goes on
                // at treePos + 1, previous at treePos - 1)
                BOOL inTree = IsTreeActive();
                int* treeFiles = NULL;
                int treeCount = 0;
                int treePos = -1;
                if (inTree && count > 0 &&
                    (FileNamesEnumData.RequestType == fnertFindNext || FileNamesEnumData.RequestType == fnertFindPrevious))
                {
                    treeFiles = (int*)malloc(count * sizeof(int));
                    if (treeFiles == NULL)
                        TRACE_E(LOW_MEMORY); // nothing is walked (never the mixed order)
                    else
                    {
                        // the folder: of the viewed file, else of the file at 'index', else of the focus
                        const char* ref = lastRel;
                        if (ref == NULL && index >= 0 && index < count)
                            ref = Files->At(index).Name;
                        int refSkip = 0;
                        if (ref != NULL)
                        {
                            const char* bs = strrchr(ref, '\\');
                            refSkip = bs != NULL ? (int)(bs - ref) + 1 : 0;
                        }
                        else
                        {
                            CFileData* focus = TreeItemAt(FocusedIndex);
                            if (focus != NULL)
                            {
                                refSkip = TreeNameSkip(focus);
                                ref = focus->Name;
                            }
                        }
                        // the walk starts at the row of 'index' (-1 = before the first, count = after the last)
                        int refRow = index < 0 ? -1 : (index >= count ? INT_MAX : TreeRowOfItem(Dirs->Count + index));
                        int before = 0;   // files of the folder in rows < refRow
                        int upTo = 0;     // files of the folder in rows <= refRow
                        int total = Dirs->Count + count;
                        for (int r = 0; r < total; r++)
                        {
                            int item = TreeItemOfRow(r);
                            if (item < Dirs->Count || item >= total)
                                continue;
                            CFileData* g = &Files->At(item - Dirs->Count);
                            if (TreeNameSkip(g) != refSkip || (refSkip > 0 && memcmp(g->Name, ref, refSkip) != 0))
                                continue;
                            treeFiles[treeCount++] = item - Dirs->Count;
                            if (r < refRow)
                                before++;
                            if (r <= refRow)
                                upTo++;
                        }
                        treePos = FileNamesEnumData.RequestType == fnertFindPrevious ? before : upTo - 1;
                        if (FileNamesEnumData.PreferSelected) // a selection elsewhere is none here (FR-032)
                        {
                            selExists = FALSE;
                            for (int k = 0; k < treeCount && !selExists; k++)
                                selExists = Files->At(treeFiles[k]).Selected;
                        }
                    }
                }

                BOOL preferSelected = selExists && FileNamesEnumData.PreferSelected;
                // feature 563: without a selected file any file is offered and the viewer then asks whether it is selected -
                // here it would be copied for nothing
                const BOOL noneSelected = onPluginFS && FileNamesEnumData.PreferSelected && !selExists;
                switch (noneSelected ? fnertNone : FileNamesEnumData.RequestType)
                {
                case fnertFindNext: // dalsi
                {
                    CDynString strViewerMasks;
                    if (!onlyAssociatedExtensions || MainWindow->GetViewersAssoc(wantedViewerType, &strViewerMasks))
                    {
                        CMaskGroup masks;
                        int errorPos;
                        if (!onlyAssociatedExtensions || masks.PrepareMasks(errorPos, strViewerMasks.GetString()))
                        {
                            while (inTree ? treePos + 1 < treeCount : index + 1 < count)
                            {
                                if (inTree)
                                    index = treeFiles[++treePos]; // feature 454: the folder's files in row order
                                else
                                    index++;
                                CFileData* f = &(Files->At(index));
                                if (f->Selected || !preferSelected)
                                {
                                    // feature 454: the own name (a tree row's Name is relative to the root)
                                    if (!onlyAssociatedExtensions || masks.AgreeMasks(f->Name + TreeNameSkip(f), f->Ext))
                                    {
                                        FileNamesEnumData.Found = TRUE;
                                        break;
                                    }
                                }
                            }
                        }
                        else
                            TRACE_E("Unexpected situation in WM_USER_ENUMFILENAMES: grouped viewer's masks can't be prepared for use!");
                    }
                    break;
                }

                case fnertFindPrevious: // predchozi
                {
                    CDynString strViewerMasks;
                    if (!onlyAssociatedExtensions || MainWindow->GetViewersAssoc(wantedViewerType, &strViewerMasks))
                    {
                        CMaskGroup masks;
                        int errorPos;
                        if (!onlyAssociatedExtensions || masks.PrepareMasks(errorPos, strViewerMasks.GetString()))
                        {
                            while (inTree ? treePos - 1 >= 0 : index - 1 >= 0)
                            {
                                if (inTree)
                                    index = treeFiles[--treePos]; // feature 454: the folder's files in row order
                                else
                                    index--;
                                CFileData* f = &(Files->At(index));
                                if (f->Selected || !preferSelected)
                                {
                                    // feature 454: the own name (a tree row's Name is relative to the root)
                                    if (!onlyAssociatedExtensions || masks.AgreeMasks(f->Name + TreeNameSkip(f), f->Ext))
                                    {
                                        FileNamesEnumData.Found = TRUE;
                                        break;
                                    }
                                }
                            }
                        }
                        else
                            TRACE_E("Unexpected situation in WM_USER_ENUMFILENAMES: grouped viewer's masks can't be prepared for use!");
                    }
                    break;
                }

                case fnertIsSelected: // zjisteni oznaceni
                {
                    if (!indexNotFound && index >= 0 && index < Files->Count)
                    {
                        FileNamesEnumData.IsFileSelected = Files->At(index).Selected;
                        FileNamesEnumData.Found = TRUE;
                    }
                    break;
                }

                case fnertSetSelection: // nastaveni oznaceni
                {
                    if (!indexNotFound && index >= 0 && index < Files->Count)
                    {
                        SetSel(FileNamesEnumData.Select, Dirs->Count + index, TRUE);
                        PostMessage(HWindow, WM_USER_SELCHANGED, 0, 0);
                        FileNamesEnumData.Found = TRUE;
                    }
                    break;
                }
                }
                if (treeFiles != NULL)
                    free(treeFiles);
                if (FileNamesEnumData.Found)
                {
                    if (onPluginFS)
                        lstrcpyn(FileNamesEnumData.FileName, Files->At(index).Name, SAL_MAX_PATH_UTF8);
                    else
                    {
                        lstrcpyn(FileNamesEnumData.FileName, GetPath(), SAL_MAX_PATH_UTF8);
                        SalPathAppend(FileNamesEnumData.FileName, Files->At(index).Name, SAL_MAX_PATH_UTF8);
                    }
                    FileNamesEnumData.LastFileIndex = index;
                }
                else
                    FileNamesEnumData.NoMoreFiles = TRUE;
            }
            else
                TRACE_E("Unexpected situation in handling of WM_USER_ENUMFILENAMES: srcUID was not changed before changing path from disk or invalidating of listing!");
            SetEvent(FileNamesEnumDone);
        }
        HANDLES(LeaveCriticalSection(&FileNamesEnumDataSect));
        return 0;
    }

    case WM_SETFOCUS:
    {
        SetFocus(ListBox->HWindow);
        break;
    }
    }

    return CWindow::WindowProc(uMsg, wParam, lParam);
}

void CFilesWindow::ClearCutToClipFlag(BOOL repaint)
{
    CALL_STACK_MESSAGE_NONE
    int total = Dirs->Count;
    int i;
    for (i = 0; i < total; i++)
    {
        CFileData* f = &Dirs->At(i);
        if (f->CutToClip != 0)
        {
            f->CutToClip = 0;
            f->Dirty = 1;
        }
    }
    total = Files->Count;
    for (i = 0; i < total; i++)
    {
        CFileData* f = &Files->At(i);
        if (f->CutToClip != 0)
        {
            f->CutToClip = 0;
            f->Dirty = 1;
        }
    }
    CutToClipChanged = FALSE;
    if (repaint)
        RepaintListBox(DRAWFLAG_DIRTY_ONLY | DRAWFLAG_SKIP_VISTEST);
}

int CFilesWindow::PickServerShare(const char* serverPath, char* sharePath, int sharePathSize)
{
    CALL_STACK_MESSAGE2("CFilesWindow::PickServerShare(%s, ,)", serverPath);
    if (sharePath == NULL || sharePathSize <= 0)
        return PSS_NOTHING;
    sharePath[0] = 0;
    char server[MAX_PATH];
    if (!SalUncServerOfPath(serverPath, server, _countof(server)))
        return PSS_NOTHING;

    // feature 285: a list refused for want of a name and password gets Windows' sign-in (as a full
    // "\\server\share" path does) and is then read once more - the sign-in is offered once
    BOOL signInTried = FALSE;
    CUncSharesJob* job;
    int step;
    while (TRUE)
    {
        GetAsyncKeyState(VK_ESCAPE); // init: an ESC pressed before (it closed a menu or a dialog) must not cancel the wait
        job = CUncSharesJob::Start(server);
        if (job == NULL)
            return PSS_NOTHING;

        // the server is asked on a worker thread; a quiet moment first, then the wait window with
        // ESC / Close (the way SalCheckPath waits for a network path)
        BOOL cancelled = FALSE;
        if (WaitForSingleObject(job->Done, 400) == WAIT_TIMEOUT)
        {
            char buf[MAX_PATH + 100];
            _snprintf_s(buf, _TRUNCATE, LoadStrU8(IDS_CHECKINGPATHESC), serverPath);
            SalU8TrimIncompleteTail(buf);
            CreateSafeWaitWindow(buf, NULL, 600, TRUE, NULL);
#ifdef _DEBUG
            // probe seam, Debug builds only (specs/125-unc-server-shares/contracts/probe-seam.md,
            // feature 193): the user gives up waiting - ESC or Close cannot be driven on the hidden desktop
            WCHAR seamCancel[16];
            DWORD seamLen = GetEnvironmentVariableW(L"TC_PROBE_UNC_CANCEL", seamCancel, _countof(seamCancel));
            BOOL seamCancelSet = seamLen > 0 && seamLen < _countof(seamCancel);
            DWORD seamMs = seamCancelSet ? (DWORD)max(0, _wtoi(seamCancel)) : 0;
            DWORD seamStart = GetTickCount();
#endif // _DEBUG
            while (WaitForSingleObject(job->Done, 100) == WAIT_TIMEOUT)
            {
                if (UserWantsToCancelSafeWaitWindow())
                {
                    cancelled = TRUE;
                    break;
                }
#ifdef _DEBUG
                if (seamCancelSet && GetTickCount() - seamStart >= seamMs)
                {
                    cancelled = TRUE;
                    break;
                }
#endif // _DEBUG
            }
            DestroySafeWaitWindow();
            if (cancelled)
            {
                MSG msg; // discard the buffered ESC
                while (PeekMessage(&msg, NULL, WM_KEYFIRST, WM_KEYLAST, PM_REMOVE))
                    ;
            }
        }
        if (cancelled)
        {
            job->Release(); // the worker frees the job when its call returns
            return PSS_CANCELLED;
        }

        step = SalUncShareListStep(job->Count, job->Error, IsLogonFailureErr(job->Error), signInTried);
        if (step != SALUNC_LIST_SIGNIN)
            break;
        signInTried = TRUE;
        char target[MAX_PATH + 16];
        WCHAR* targetW = SalUncSignInTarget(server, target, _countof(target)) ? SalU8ToWAlloc(target) : NULL;
        if (targetW == NULL)
        { // the sign-in target cannot be built (refused, never cut): the list's error is shown
            step = SALUNC_LIST_ERROR;
            break;
        }
        job->Release();
        job = NULL;
        int signIn = SignInToUncServerW(HWindow, targetW);
        free(targetW);
        if (signIn == SIGNIN_CANCELLED)
            return PSS_CANCELLED;
        if (signIn == SIGNIN_ERRORSHOWN)
            return PSS_ERRORSHOWN;
        // signed in: the list once more
    }

    int ret = PSS_NOTHING;
    if (step != SALUNC_LIST_SHOW)
    {
        if (step == SALUNC_LIST_ERROR)
        {
            CSalHeapString errBuf; // feature 525: whole
            errBuf.Printf(LoadStrU8(IDS_PATHERRORFORMAT), serverPath, GetErrorText(job->Error));
            SalMessageBox(HWindow, SalBuiltMsgText(errBuf), LoadStrU8(IDS_ERRORCHANGINGDIR), MB_OK | MB_ICONEXCLAMATION);
            ret = PSS_ERRORSHOWN;
        }
    }
    else
    {
        BeginStopRefresh(); // the snooper takes a rest

        CMenuPopup menu;
        RECT r;
        GetWindowRect(HWindow, &r);
        BOOL exludeRect = FALSE;
        int y = r.top;
        if (DirectoryLine != NULL && DirectoryLine->HWindow != NULL)
        {
            if (DirectoryLine->GetTextFrameRect(&r))
            {
                y = r.bottom;
                exludeRect = TRUE;
                menu.SetMinWidth(r.right - r.left);
            }
        }

        MENU_ITEM_INFO mii;
        BOOL anyVisible = FALSE;
        BOOL separated = FALSE;
        int i;
        for (i = 0; i < job->Count; i++)
        {
            char text[3 * MAX_PATH]; // a share name is at most 80 characters; '&' doubled
            if (!SalUncMenuText(job->Shares[i].Name, text, _countof(text)))
                continue; // does not fit: left out rather than shown cut
            if (!job->Shares[i].Hidden)
                anyVisible = TRUE;
            else if (anyVisible && !separated)
            { // hidden (administrative) shares follow the visible ones, set apart
                mii.Mask = MENU_MASK_TYPE;
                mii.Type = MENU_TYPE_SEPARATOR;
                menu.InsertItem(-1, TRUE, &mii);
                separated = TRUE;
            }
            mii.Mask = MENU_MASK_TYPE | MENU_MASK_ID | MENU_MASK_STRING;
            mii.Type = MENU_TYPE_STRING;
            mii.String = text;
            mii.ID = i + 1;
            menu.InsertItem(-1, TRUE, &mii);
        }
        DWORD cmd = menu.Track(MENU_TRACK_RETURNCMD | MENU_TRACK_VERTICAL, r.left, y, HWindow, exludeRect ? &r : NULL);

        EndStopRefresh();

        if (cmd >= 1 && (int)cmd <= job->Count)
        {
            if (SalUncBuildSharePath(server, job->Shares[cmd - 1].Name, sharePath, sharePathSize))
                ret = PSS_PICKED;
            else
            { // refused, never cut
                CSalHeapString errBuf; // feature 525: whole
                errBuf.Printf(LoadStrU8(IDS_PATHERRORFORMAT), serverPath, LoadStrU8(IDS_TOOLONGPATH));
                SalMessageBox(HWindow, SalBuiltMsgText(errBuf), LoadStrU8(IDS_ERRORCHANGINGDIR), MB_OK | MB_ICONEXCLAMATION);
                ret = PSS_ERRORSHOWN;
            }
        }
        else
            ret = PSS_CANCELLED;
    }
    job->Release();
    return ret;
}

void CFilesWindow::OpenDirHistory()
{
    CALL_STACK_MESSAGE1("CFilesWindow::OpenDirHistory()");
    if (!MainWindow->DirHistory->HasPaths())
        return;

    BeginStopRefresh(); // cmuchal si da pohov

    CMenuPopup menu;

    RECT r;
    GetWindowRect(HWindow, &r);
    BOOL exludeRect = FALSE;
    int y = r.top;
    if (DirectoryLine != NULL && DirectoryLine->HWindow != NULL)
    {
        if (DirectoryLine->GetTextFrameRect(&r))
        {
            y = r.bottom;
            exludeRect = TRUE;
            menu.SetMinWidth(r.right - r.left);
        }
    }

    MainWindow->DirHistory->FillHistoryPopupMenu(&menu, 1, -1, FALSE);
    DWORD cmd = menu.Track(MENU_TRACK_RETURNCMD | MENU_TRACK_VERTICAL, r.left, y, HWindow, exludeRect ? &r : NULL);
    if (cmd != 0)
        MainWindow->DirHistory->Execute(cmd, FALSE, this, TRUE, FALSE);

    EndStopRefresh(); // ted uz zase cmuchal nastartuje
}

void CFilesWindow::OpenStopFilterMenu()
{
    CALL_STACK_MESSAGE1("CFilesWindow::OpenStopFilterMenu()");

    BeginStopRefresh(); // cmuchal si da pohov

    CMenuPopup menu;

    RECT r;
    GetWindowRect(HWindow, &r);
    BOOL exludeRect = FALSE;
    int y = r.top;
    if (DirectoryLine != NULL && DirectoryLine->HWindow != NULL)
    {
        if (DirectoryLine->GetFilterFrameRect(&r))
        {
            y = r.bottom;
            exludeRect = TRUE;
        }
    }

    /* slouzi pro skript export_mnu.py, ktery generuje salmenu.mnu pro Translator
   udrzovat synchronizovane s volanim InsertItem() dole...
MENU_TEMPLATE_ITEM StopFilterMenu[] = 
{
  {MNTT_PB, 0
  {MNTT_IT, IDS_HIDDEN_ATTRIBUTE
  {MNTT_IT, IDS_HIDDEN_FILTER
  {MNTT_IT, IDS_HIDDEN_HIDECMD
  {MNTT_PE, 0
};
*/
    MENU_ITEM_INFO mii;
    mii.Mask = MENU_MASK_TYPE | MENU_MASK_STRING | MENU_MASK_ID | MENU_MASK_STATE;
    mii.Type = MENU_TYPE_STRING;

    mii.String = LoadStrU8(IDS_HIDDEN_ATTRIBUTE);
    mii.ID = 1;
    mii.State = (HiddenDirsFilesReason & HIDDEN_REASON_ATTRIBUTE) ? 0 : MENU_STATE_GRAYED;
    menu.InsertItem(-1, TRUE, &mii);

    mii.String = LoadStrU8(IDS_HIDDEN_FILTER);
    mii.ID = 2;
    mii.State = (HiddenDirsFilesReason & HIDDEN_REASON_FILTER) ? 0 : MENU_STATE_GRAYED;
    menu.InsertItem(-1, TRUE, &mii);

    mii.String = LoadStrU8(IDS_HIDDEN_HIDECMD);
    mii.ID = 3;
    mii.State = (HiddenDirsFilesReason & HIDDEN_REASON_HIDECMD) ? 0 : MENU_STATE_GRAYED;
    menu.InsertItem(-1, TRUE, &mii);

    DWORD cmd = menu.Track(MENU_TRACK_RETURNCMD | MENU_TRACK_VERTICAL, r.left, y, HWindow, exludeRect ? &r : NULL);
    switch (cmd)
    {
    case 1:
    {
        PostMessage(MainWindow->HWindow, WM_COMMAND, CM_TOGGLEHIDDENFILES, 0);
        break;
    }

    case 2:
    {
        ChangeFilter(TRUE);
        break;
    }

    case 3:
    {
        ShowHideNames(0);
        break;
    }
    }

    EndStopRefresh(); // ted uz zase cmuchal nastartuje
}

// na zaklade dostupnych sloupcu naplni popup
BOOL CFilesWindow::FillSortByMenu(CMenuPopup* popup)
{
    CALL_STACK_MESSAGE1("CFilesWindow::FillSortByMenu()");

    // sestrelime existujici polozky
    popup->RemoveAllItems();

    /* slouzi pro skript export_mnu.py, ktery generuje salmenu.mnu pro Translator
   udrzovat synchronizovane s volanim InsertItem() dole...
MENU_TEMPLATE_ITEM SortByMenu[] = 
{
  {MNTT_PB, 0
  {MNTT_IT, IDS_COLUMN_MENU_NAME
  {MNTT_IT, IDS_COLUMN_MENU_EXT
  {MNTT_IT, IDS_COLUMN_MENU_TIME
  {MNTT_IT, IDS_COLUMN_MENU_SIZE
  {MNTT_IT, IDS_COLUMN_MENU_ATTR
  {MNTT_IT, IDS_MENU_LEFT_SORTOPTIONS
  {MNTT_PE, 0
};
*/

    // docasne reseni pro 1.6 beta 6: naleju vzdy (bez ohledu na ValidFileData)
    // polozky Name, Ext, Date, Size
    // poradi musi korespondovat s CSortType enumem
    int textResID[5] = {IDS_COLUMN_MENU_NAME, IDS_COLUMN_MENU_EXT, IDS_COLUMN_MENU_TIME, IDS_COLUMN_MENU_SIZE, IDS_COLUMN_MENU_ATTR};
    int leftCmdID[5] = {CM_LEFTNAME, CM_LEFTEXT, CM_LEFTTIME, CM_LEFTSIZE, CM_LEFTATTR};
    int rightCmdID[5] = {CM_RIGHTNAME, CM_RIGHTEXT, CM_RIGHTTIME, CM_RIGHTSIZE, CM_RIGHTATTR};
    int imgIndex[5] = {IDX_TB_SORTBYNAME, IDX_TB_SORTBYEXT, IDX_TB_SORTBYDATE, IDX_TB_SORTBYSIZE, -1};
    int* cmdID = MainWindow->LeftPanel == this ? leftCmdID : rightCmdID;
    MENU_ITEM_INFO mii;
    int i;
    for (i = 0; i < 5; i++)
    {
        mii.Mask = MENU_MASK_TYPE | MENU_MASK_STRING | MENU_MASK_IMAGEINDEX | MENU_MASK_ID | MENU_MASK_STATE;
        mii.Type = MENU_TYPE_STRING;
        mii.String = LoadStrU8(textResID[i]);
        mii.ImageIndex = imgIndex[i];
        mii.ID = cmdID[i];
        mii.State = 0;
        if (SortType == (CSortType)i)
            mii.State = MENU_STATE_CHECKED;
        popup->InsertItem(-1, TRUE, &mii);
    }
    // separator
    mii.Mask = MENU_MASK_TYPE;
    mii.Type = MENU_TYPE_SEPARATOR;
    popup->InsertItem(-1, TRUE, &mii);
    // options
    mii.Mask = MENU_MASK_TYPE | MENU_MASK_STRING | MENU_MASK_ID;
    mii.Type = MENU_TYPE_STRING;
    mii.String = LoadStrU8(IDS_MENU_LEFT_SORTOPTIONS);
    mii.ID = CM_SORTOPTIONS;
    popup->InsertItem(-1, TRUE, &mii);

    return TRUE;
}

void CFilesWindow::SetThumbnailSize(int size)
{
    if (size < THUMBNAIL_SIZE_MIN || size > THUMBNAIL_SIZE_MAX)
    {
        TRACE_E("size=" << size);
        size = THUMBNAIL_SIZE_DEFAULT;
    }
    if (ListBox == NULL)
    {
        TRACE_E("ListBox == NULL");
    }
    else
    {
        if (size != ListBox->ThumbnailWidth || size != ListBox->ThumbnailHeight)
        {
            // vycisteni icon-cache
            SleepIconCacheThread();
            IconCache->Release();
            EndOfIconReadingTime = GetTickCount() - 10000;

            ListBox->ThumbnailWidth = size;
            ListBox->ThumbnailHeight = size;
        }
    }
}

int CFilesWindow::GetThumbnailSize()
{
    if (ListBox == NULL)
    {
        TRACE_E("ListBox == NULL");
        return THUMBNAIL_SIZE_DEFAULT;
    }
    else
    {
        if (ListBox->ThumbnailWidth != ListBox->ThumbnailHeight)
            TRACE_E("ThumbnailWidth != ThumbnailHeight");
        return ListBox->ThumbnailWidth;
    }
}

void CFilesWindow::RefreshSimplePluginIcons()
{
    if (SimplePluginIcons == NULL || !PluginData.NotEmpty())
        return;
    CIconList* icons = PluginData.GetSimplePluginIcons(GetIconSizeForCurrentViewMode());
    if (icons != NULL)
    {
        delete SimplePluginIcons;
        SimplePluginIcons = icons;
    }
}

void CFilesWindow::ReloadColumnWidths()
{
    BuildColumnsTemplate();
    // the columns shown: only the widths, their set (and the plug-in's own columns) stays
    for (int i = 0; i < Columns.Count; i++)
    {
        for (int j = 0; j < ColumnsTemplate.Count; j++)
        {
            if (Columns[i].ID != COLUMN_ID_CUSTOM && Columns[i].ID == ColumnsTemplate[j].ID && Columns[i].FixedWidth)
                Columns[i].Width = ColumnsTemplate[j].Width;
        }
    }
}

void CFilesWindow::SetFont()
{
    if (TabStrip != NULL) // feature 078
        TabStrip->SetFont();
    if (DirectoryLine != NULL)
        DirectoryLine->SetFont();
    //if (ListBox != NULL)  // toto se nastavi z volani SetFont()
    //  ListBox->SetFont();
    if (StatusLine != NULL)
        StatusLine->SetFont();
}

//****************************************************************************

void CFilesWindow::LockUI(BOOL lock)
{
    if (TabStrip != NULL && TabStrip->HWindow != NULL) // feature 078
        EnableWindow(TabStrip->HWindow, !lock);
    if (DirectoryLine != NULL && DirectoryLine->HWindow != NULL)
        EnableWindow(DirectoryLine->HWindow, !lock);
    if (StatusLine != NULL && StatusLine->HWindow != NULL)
        EnableWindow(StatusLine->HWindow, !lock);
    if (ListBox->HeaderLine.HWindow != NULL)
        EnableWindow(ListBox->HeaderLine.HWindow, !lock);
}

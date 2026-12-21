// SPDX-FileCopyrightText: 2023 Open Salamander Authors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "precomp.h"

#include "mainwnd.h"
#include "usermenu.h"
#include "toolbar.h"
#include "shellib.h"
#include "cfgdlg.h"
#include "execute.h"
#include "plugins.h"
extern "C"
{
#include "shexreg.h"
}
#include "salshlib.h"
#include "salclip.h"    // feature 516
#include "salelbtext.h" // SalElbDisplayCopyU8 (feature 516)
#include "gui.h"        // CopyToolTipAnswer (feature 516)

//****************************************************************************
//
// CUMDropTarget
//

class CUMDropTarget : public IDropTarget
{
private:
    long RefCount;             // zivotnost objektu
    IDataObject* DataObject;   // IDataObject, ktery vstoupil do dragu
    CUserMenuBar* UserMenuBar; // bar, ke kteremu jsme asociovani
    IDropTarget* DropTarget;
    // feature 516: the program name of the button under the cursor and the one the drop target was
    // made for - whole (heap, SAL_MAX_PATH_UTF8 each, allocated once: DragOver runs on every mouse
    // move); NULL on low memory = no button is a drop target
    char* DropTargetFileName;
    char* HitFileName;

public:
    CUMDropTarget(CUserMenuBar* userMenuBar)
    {
        RefCount = 1;
        DataObject = NULL;
        UserMenuBar = userMenuBar;
        DropTarget = NULL;
        DropTargetFileName = (char*)malloc(SAL_MAX_PATH_UTF8);
        HitFileName = (char*)malloc(SAL_MAX_PATH_UTF8);
        if (DropTargetFileName == NULL || HitFileName == NULL)
        {
            TRACE_E(LOW_MEMORY);
            free(DropTargetFileName);
            free(HitFileName);
            DropTargetFileName = HitFileName = NULL;
        }
        else
        {
            DropTargetFileName[0] = 0;
            HitFileName[0] = 0;
        }
    }

    virtual ~CUMDropTarget()
    {
        if (RefCount != 0)
            TRACE_E("Preliminary destruction of this object.");
        free(DropTargetFileName);
        free(HitFileName);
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
            return 0; // nesmime sahnout do objektu, uz neexistuje
        }
        return RefCount;
    }

    // feature 516: the program name of a button under the cursor goes to 'HitFileName' (whole)
    void HitTest(POINTL pt, int& insertIndex, BOOL& after, int& pasteIndex, BOOL insert)
    {
        char* fileName = HitFileName;
        POINT p;
        p.x = pt.x;
        p.y = pt.y;
        ScreenToClient(UserMenuBar->HWindow, &p);

        int total = UserMenuBar->GetItemCount();
        int hitIndex = UserMenuBar->HitTest(p.x, p.y);

        int imIndex;
        int imAfter;
        pasteIndex = -1;
        if (!UserMenuBar->InsertMarkHitTest(p.x, p.y, imIndex, imAfter))
        {
            imIndex = -1;
            if (hitIndex >= 0)
                pasteIndex = hitIndex;
        }
        else
        {
            if (imIndex == -1)
                imIndex = 0;
        }

        if (!insert)
        {
            imIndex = -1;
            imAfter = FALSE;
            if (hitIndex >= 0)
                pasteIndex = hitIndex;
        }

        insertIndex = imIndex;
        after = imAfter;
        if (after)
            insertIndex++;

        if (pasteIndex != -1)
        {
            insertIndex = -1;
            // overim, ze jde o target
            TLBI_ITEM_INFO2 tii;
            tii.Mask = TLBI_MASK_ID;
            if (UserMenuBar->GetItemInfo2(pasteIndex, TRUE, &tii))
            {
                CUserMenuItem* item = MainWindow->UserMenuItems->At(tii.ID - CM_USERMENU_MIN);
                // feature 516: expanded whole (ExpandCommand refuses a name that does not fit, never cuts)
                if (fileName == NULL)
                    pasteIndex = -1;
                else if (ExpandCommand(MainWindow->HWindow, item->UMCommand, fileName, SAL_MAX_PATH_UTF8, TRUE))
                {
                    if (!HasDropTarget(fileName))
                        pasteIndex = -1;
                }
                else // feature 516: no program name - not a target (the stale name of an earlier button was used)
                    pasteIndex = -1;
            }
        }

        UserMenuBar->SetInsertMark(imIndex, imAfter);
        UserMenuBar->SetHotItem(pasteIndex);
    }

    // feature 516: the one dropped file, whole - '*path' (free() it) is the UTF-8 path of a file that
    // exists; FALSE otherwise. '*tooLong' is TRUE for a path of Windows' limit or more (refused with a
    // message at the drop). It copied a narrow name into the caller's char[MAX_PATH] without a check
    // (a longer one overwrote the stack) and converted a wide one that did not fit through the code
    // page (another name).
    BOOL GetPathFromDataObject(IDataObject* pDataObject, char** path, BOOL* tooLong)
    {
        *path = NULL;
        *tooLong = FALSE;
        if (IsFakeDataObject(pDataObject, NULL, NULL, 0))
            return FALSE;

        char* p;
        int count;
        int res = SalGetDropFirstPathU8(pDataObject, &p, &count);
        if (res == SAL_DROPPATH_TOOLONG)
        {
            *tooLong = TRUE;
            return FALSE;
        }
        if (res != SAL_DROPPATH_OK)
            return FALSE;
        if (count != 1 || !FileExists(p)) // exactly one file, as before
        {
            free(p);
            return FALSE;
        }
        *path = p;
        return TRUE;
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

        if (DataObject != NULL)
        {
            // provedeme hittest
            int insertIndex = -1;
            BOOL after;
            int pasteIndex = -1;

            char* buff;
            BOOL tooLong;
            BOOL insert = GetPathFromDataObject(pDataObject, &buff, &tooLong);
            free(buff);
            insert = insert || tooLong; // feature 516: too long - accepted, the drop shows the message

            HitTest(pt, insertIndex, after, pasteIndex, insert);
            const char* fileName = HitFileName; // valid when pasteIndex != -1

            if (insertIndex != -1)
            {
                if (insert)
                    *pdwEffect = DROPEFFECT_LINK;
                else
                    *pdwEffect = DROPEFFECT_NONE;
            }
            else
            {
                if (pasteIndex != -1)
                {
                    if (strcmp(fileName, DropTargetFileName) != 0 &&
                        !IsFakeDataObject(pDataObject, NULL, NULL, 0))
                    {
                        if (DropTarget != NULL)
                        {
                            DropTarget->DragLeave();
                            DropTarget->Release();
                            DropTargetFileName[0] = 0;
                        }
                        DropTarget = CreateIDropTarget(UserMenuBar->HWindow, fileName);
                        if (DropTarget != NULL)
                            strcpy(DropTargetFileName, fileName);
                    }
                    if (DropTarget != NULL)
                    {
                        return DropTarget->DragEnter(pDataObject, grfKeyState, pt, pdwEffect);
                    }
                }
                *pdwEffect = DROPEFFECT_NONE;
            }
        }
        return S_OK;
    }

    STDMETHOD(DragOver)
    (DWORD grfKeyState, POINTL pt, DWORD* pdwEffect)
    {
        if (ImageDragging)
            ImageDragMove(pt.x, pt.y);
        if (DataObject != NULL)
        {
            // provedeme hittest
            int insertIndex = -1;
            BOOL after;
            int pasteIndex = -1;

            char* buff;
            BOOL tooLong;
            BOOL insert = GetPathFromDataObject(DataObject, &buff, &tooLong);
            free(buff);
            insert = insert || tooLong; // feature 516: too long - accepted, the drop shows the message

            HitTest(pt, insertIndex, after, pasteIndex, insert);
            const char* fileName = HitFileName; // valid when pasteIndex != -1

            if (insertIndex != -1)
            {
                if (insert)
                    *pdwEffect = DROPEFFECT_LINK;
                else
                    *pdwEffect = DROPEFFECT_NONE;
            }
            else
            {
                if (pasteIndex != -1)
                {
                    if (strcmp(fileName, DropTargetFileName) != 0 &&
                        !IsFakeDataObject(DataObject, NULL, NULL, 0))
                    {
                        if (DropTarget != NULL)
                        {
                            DropTarget->DragLeave();
                            DropTarget->Release();
                            DropTargetFileName[0] = 0;
                        }
                        DropTarget = CreateIDropTarget(UserMenuBar->HWindow, fileName);
                        if (DropTarget != NULL)
                        {
                            strcpy(DropTargetFileName, fileName);
                            DropTarget->DragEnter(DataObject, grfKeyState, pt, pdwEffect);
                        }
                    }
                    if (DropTarget != NULL)
                    {
                        return DropTarget->DragOver(grfKeyState, pt, pdwEffect);
                    }
                }
                *pdwEffect = DROPEFFECT_NONE;
            }
        }
        return S_OK;
    }

    STDMETHOD(DragLeave)
    ()
    {
        if (ImageDragging)
            ImageDragLeave();
        if (DropTarget != NULL)
        {
            DropTarget->DragLeave();
            DropTarget->Release();
            DropTarget = NULL;
            DropTargetFileName[0] = 0;
        }
        if (DataObject != NULL)
        {
            DataObject->Release();
            DataObject = NULL;
        }

        // sestrelim insert mark
        UserMenuBar->SetInsertMark(-1, FALSE);
        // sestrelim hot item
        UserMenuBar->SetHotItem(-1);

        return E_UNEXPECTED;
    }

    STDMETHOD(Drop)
    (IDataObject* pDataObject, DWORD grfKeyState, POINTL pt,
     DWORD* pdwEffect)
    {
        HRESULT ret = E_UNEXPECTED;
        char* buff = NULL; // feature 516: the dropped path, whole (heap; freed at the end of the drop)

        if (ImageDragging)
            ImageDragLeave();
        if (DataObject != NULL)
        {
            // provedeme hittest
            int insertIndex = -1;
            BOOL after;
            int pasteIndex = -1;

            BOOL tooLong;
            BOOL insert = GetPathFromDataObject(pDataObject, &buff, &tooLong);

            HitTest(pt, insertIndex, after, pasteIndex, insert || tooLong);
            const char* fileName = HitFileName; // valid when pasteIndex != -1

            if (insertIndex != -1)
            {
                // sestrelim insert mark
                UserMenuBar->SetInsertMark(-1, FALSE);

                // feature 516: the name part and the command are held whole (heap): the name was copied
                // into char[MAX_PATH] and every '$' doubled into a MAX_PATH buffer, both without a bound.
                // The user menu keeps, shows and runs them whole (SalUMItemTextFits: Windows' path limit
                // in UTF-16 units); only a path beyond it is refused aloud, never cut
                char* command = NULL;
                const char* name = NULL;
                if (insert && !SalUMDropItemTexts(buff, &command, &name, &tooLong) && !tooLong)
                    TRACE_E(LOW_MEMORY);
                if (tooLong) // refused aloud (after the drop, the source is not held), never cut
                    PostMessage(MainWindow->HWindow, WM_USER_DROPTOOLONG, 0, 0);
                if (command == NULL)
                    *pdwEffect = DROPEFFECT_NONE;
                else
                {
                    *pdwEffect = DROPEFFECT_LINK;
                    BOOL shell = FALSE;

                    // zmenil jsem metodu CMainWindow::UserMenu tak, ze pokud nespousti pres Shell,
                    // vola ShellExecuteEx misto CreateProcess; proto uz nejsou potreba uvozovky
                    // (pokud je v ceste znak $, je nahrazen $$ - SalUMDropItemTexts)

                    static char emptyBuffer[] = "";
                    static char fullPathBuffer[] = "$(FullPath)";
                    CUserMenuItem* item = new CUserMenuItem((char*)name, command, emptyBuffer, fullPathBuffer, emptyBuffer,
                                                            shell, FALSE, FALSE, TRUE, umitItem, NULL);
                    free(command);
                    if (item == NULL || !item->IsGood()) // feature 516: was inserted unchecked (NULL texts)
                    {
                        TRACE_E(LOW_MEMORY);
                        if (item != NULL)
                            delete item;
                        *pdwEffect = DROPEFFECT_NONE;
                    }
                    else
                    {
                        // vyhledame misto, kam je treba polozku vlozit
                        int count = 0;
                        int i;
                        for (i = 0; i < MainWindow->UserMenuItems->Count; i++)
                        {
                            CUserMenuItem* item2 = MainWindow->UserMenuItems->At(i);
                            if (count >= insertIndex)
                                break;

                            if (item2->Type == umitSubmenuBegin)
                            {
                                int endIndex = MainWindow->UserMenuItems->GetSubmenuEndIndex(i);
                                if (endIndex != -1)
                                    i = endIndex;
                            }

                            if (item2->ShowInToolbar)
                                count++;
                        }
                        MainWindow->UserMenuItems->Insert(i, item);

                        if (UserMenuIconBkgndReader.IsReadingIcons()) // probiha nacitani ikon = musime ho nahodit znovu, zmenil se pocet polozek v user menu (jako side-efekt to zahodi prave nactenou ikonu dropleho souboru, ale na to proste kaslu)
                        {
                            CUserMenuIconDataArr* bkgndReaderData = new CUserMenuIconDataArr();
                            for (int i2 = 0; i2 < MainWindow->UserMenuItems->Count; i2++)
                                MainWindow->UserMenuItems->At(i2)->GetIconHandle(bkgndReaderData, FALSE);
                            UserMenuIconBkgndReader.StartBkgndReadingIcons(bkgndReaderData); // POZOR: uvolni 'bkgndReaderData'
                        }

                        MainWindow->UMToolBar->CreateButtons();
                    }
                }
            }
            else
            {
                if (pasteIndex != -1)
                {
                    if (strcmp(fileName, DropTargetFileName) != 0 &&
                        !IsFakeDataObject(pDataObject, NULL, NULL, 0))
                    {
                        if (DropTarget != NULL)
                        {
                            DropTarget->DragLeave();
                            DropTarget->Release();
                            DropTargetFileName[0] = 0;
                        }
                        DropTarget = CreateIDropTarget(UserMenuBar->HWindow, fileName);
                        if (DropTarget != NULL)
                            strcpy(DropTargetFileName, fileName);
                    }
                    if (DropTarget != NULL)
                    {
                        ret = DropTarget->Drop(pDataObject, grfKeyState, pt, pdwEffect);
                    }
                }
            }
        }

        if (DataObject != NULL)
        {
            DataObject->Release();
            DataObject = NULL;
        }

        if (DropTarget != NULL)
        {
            DropTarget->Release();
            DropTarget = NULL;
            DropTargetFileName[0] = 0;
        }

        free(buff);
        return ret;
    }
};

//*****************************************************************************
//
// CUserMenuBar
//

CUserMenuBar::CUserMenuBar(HWND hNotifyWindow, CObjectOrigin origin)
    : CToolBar(hNotifyWindow, origin){
          CALL_STACK_MESSAGE_NONE}

      BOOL CUserMenuBar::CreateButtons()
{
    CALL_STACK_MESSAGE1("CUserMenuBar::CreateButtons()");
    if (HWindow == NULL)
        return FALSE;

    RemoveAllItems();
    SetStyle(TLB_STYLE_IMAGE | (Configuration.UserMenuToolbarLabels ? TLB_STYLE_TEXT : 0));

    // naleju ikonky do vlastni toolbary
    // vlozim pouze itemy a submenu z nejvyssi urovne; ostatni se bude rozbalovat jako submenu
    int level = 0;
    TLBI_ITEM_INFO2 tii;
    int i;
    for (i = 0; i < MainWindow->UserMenuItems->Count; i++)
    {
        CUserMenuItem* item = MainWindow->UserMenuItems->At(i);
        switch (item->Type)
        {
        case umitSubmenuEnd:
        {
            level--;
            break;
        }

        case umitSeparator:
        {
            if (level == 0 && item->ShowInToolbar)
            {
                tii.Mask = TLBI_MASK_STYLE;
                tii.Style = TLBI_STYLE_SEPARATOR;
                InsertItem2(0xFFFFFFFF, TRUE, &tii);
            }
            break;
        }

        case umitItem:
        case umitSubmenuBegin:
        {
            if (level == 0 && item->ShowInToolbar)
            {
                tii.Mask = TLBI_MASK_STYLE | TLBI_MASK_TEXT | TLBI_MASK_ICON |
                           TLBI_MASK_ID | TLBI_MASK_ENABLER;
                tii.Style = TLBI_STYLE_SHOWTEXT | TLBI_STYLE_NOPREFIX;
                if (item->Type == umitSubmenuBegin)
                    tii.Style |= TLBI_STYLE_WHOLEDROPDOWN | TLBI_STYLE_DROPDOWN;
                char buff[80];
                SalElbDisplayCopyU8(buff, 80, item->ItemName); // feature 516: a long name is cut at a whole letter (display only)
                RemoveAmpersands(buff);
                tii.Text = buff;
                tii.HIcon = item->UMIcon;
                tii.ID = CM_USERMENU_MIN + i;
                tii.Enabler = &EnablerOnDisk;
                InsertItem2(0xFFFFFFFF, TRUE, &tii);
            }
            if (item->Type == umitSubmenuBegin)
                level++;
            break;
        }
        }
    }

    UpdateItemsState();

    return TRUE;
}

void CUserMenuBar::ToggleLabels()
{
    CALL_STACK_MESSAGE1("CUserMenuBar::ToggleLabels()");
    // nastvim styl
    DWORD style = GetStyle();
    if (Configuration.UserMenuToolbarLabels)
        style &= ~TLB_STYLE_TEXT;
    else
        style |= TLB_STYLE_TEXT;
    Configuration.UserMenuToolbarLabels = !Configuration.UserMenuToolbarLabels;
    SetStyle(style);
}

int CUserMenuBar::GetNeededHeight()
{
    CALL_STACK_MESSAGE_NONE
    // i v pripade, ze nedrzime zadnou ikonu budeem vracet spravnou vysku
    int height = CToolBar::GetNeededHeight();
    int iconSize = GetIconSizeForSystemDPI(ICONSIZE_16);
    int minH = 3 + iconSize + 3;
    if (height < minH)
        height = minH;
    return height;
}

void CUserMenuBar::Customize()
{
    CALL_STACK_MESSAGE_NONE
    // nechame vybalit stranku UserMenu a rozeditovat polozku index
    PostMessage(MainWindow->HWindow, WM_USER_CONFIGURATION, 2, 0);
}

void CUserMenuBar::SetInsertMark(int index, BOOL after)
{
    CALL_STACK_MESSAGE3("CUserMenuBar::SetInsertMark(%d, %d)", index, after);
    if (InserMarkIndex == index && InserMarkAfter == after)
        return;
    if (ImageDragging)
        ImageDragShow(FALSE);
    CToolBar::SetInsertMark(index, after);
    if (ImageDragging)
        ImageDragShow(TRUE);
}

int CUserMenuBar::SetHotItem(int index)
{
    CALL_STACK_MESSAGE2("CUserMenuBar::SetHotItem(%d)", index);
    if (HotIndex == index)
        return index;

    if (ImageDragging)
        ImageDragShow(FALSE);
    int ret = CToolBar::SetHotItem(index);
    if (ImageDragging)
        ImageDragShow(TRUE);
    return ret;
}

void CUserMenuBar::OnGetToolTip(LPARAM lParam)
{
    CALL_STACK_MESSAGE2("CUserMenuBar::OnGetToolTip(0x%IX)", lParam);
    TOOLBAR_TOOLTIP* tt = (TOOLBAR_TOOLTIP*)lParam;
    if (tt->ID - CM_USERMENU_MIN < (DWORD)MainWindow->UserMenuItems->Count)
    {
        CUserMenuItem* item = MainWindow->UserMenuItems->At(tt->ID - CM_USERMENU_MIN);
        // feature 516: the command is a path of up to SAL_MAX_PATH_W - 1 units and the name can be long:
        // expanded whole, the answer is clamped to the tooltip's buffer at a whole letter (lstrcpy
        // overran TOOLTIP_TEXT_MAX)
        if (Configuration.UserMenuToolbarLabels)
        {
            CSalMaxPathBuffer umCommand;
            if (umCommand.Get() != NULL &&
                ExpandCommand(MainWindow->HWindow, item->UMCommand, umCommand, umCommand.Size(), TRUE))
                CopyToolTipAnswer(umCommand, tt->Buffer);
        }
        else
            CopyToolTipAnswer(item->ItemName != NULL ? item->ItemName : "", tt->Buffer);
    }
}

LRESULT
CUserMenuBar::WindowProc(UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    CALL_STACK_MESSAGE4("CUserMenuBar::WindowProc(0x%X, 0x%IX, 0x%IX)", uMsg, wParam, lParam);
    switch (uMsg)
    {
    case WM_CREATE:
    {
        CUMDropTarget* dropTarget = new CUMDropTarget(this);
        if (dropTarget != NULL)
        {
            if (HANDLES(RegisterDragDrop(HWindow, dropTarget)) != S_OK)
            {
                TRACE_E("RegisterDragDrop error.");
            }
            dropTarget->Release(); // RegisterDragDrop volala AddRef()
        }
        break;
    }

    case WM_DESTROY:
    {
        HANDLES(RevokeDragDrop(HWindow));
        break;
    }
    }
    return CToolBar::WindowProc(uMsg, wParam, lParam);
}

// SPDX-FileCopyrightText: 2023 Open Salamander Authors
// SPDX-License-Identifier: GPL-2.0-or-later
// CommentsTranslationProject: TRANSLATED

#include "precomp.h"

#include "tasklist.h"
#include "mainwnd.h"
#include "edtlbwnd.h"
#include "cfgdlg.h"
#include "dialogs.h"
#include "usermenu.h"
#include "execute.h"
#include "plugins.h"
#include "fileswnd.h"
#include "gui.h"
#include "menu.h"
#include "shellib.h"
#include "saltreeview.h" // feature 454
#include "salwintext.h"
#include "salelbtext.h" // feature 524: SalElbDisplayCopyU8

static CSalHeapString LastSelectedPluginDLLName; // after reopening Plugins Manager, select the last chosen plugin

//
// ****************************************************************************
// CPluginsDlg
//

CPluginsDlg::CPluginsDlg(HWND hParent) : CCommonDialog(HLanguage, IDD_PLUGINS, IDD_PLUGINS, hParent)
{
    HListView = NULL;
    Header = NULL;
    HImageList = NULL;
    RefreshPanels = FALSE;
    DrivesBarChange = FALSE;
    Url = NULL;
    ShowInBarText[0] = 0;
    ShowInChDrvText[0] = 0;
    InstalledPluginsText[0] = 0;
}

void CPluginsDlg::InitColumns()
{
    CALL_STACK_MESSAGE1("CPluginsDlg::InitColumns()");
    LV_COLUMN lvc;
    int header[4] = {IDS_PLUGINS_NAME, IDS_PLUGINS_LOADED, IDS_PLUGINS_VERSION, IDS_PLUGINS_LOCATION};

    lvc.mask = LVCF_FMT | LVCF_TEXT | LVCF_SUBITEM;
    lvc.fmt = LVCFMT_LEFT;
    int i;
    for (i = 0; i < 4; i++) // create columns
    {
        lvc.pszText = LoadStr(header[i]);
        lvc.iSubItem = i;
        ListView_InsertColumn(HListView, i, &lvc);
        //    ListView_SetColumnWidth(HListView, i, LVSCW_AUTOSIZE_USEHEADER);   // widths will be set later in SetColumnWidths()
    }
}

void CPluginsDlg::SetColumnWidths()
{
    // set optimal widths for all columns
    int i;
    for (i = 0; i <= 3; i++)
        ListView_SetColumnWidth(HListView, i, i < 3 ? LVSCW_AUTOSIZE_USEHEADER : LVSCW_AUTOSIZE); // the last column shouldn’t stretch to fill the view; its content is wider than the header.

    // sum the widths of columns we want to show completely (everything after name, which we may shorten)
    int nameWidth = ListView_GetColumnWidth(HListView, 0);
    int otherWidths = 0 + SalDpiMetric(SM_CXHSCROLL);
    for (i = 1; i < 4; i++)
        otherWidths += ListView_GetColumnWidth(HListView, i);

    //  SCROLLBARINFO si; // would need to be loaded dynamically, we won't bother
    //  si.cbSize = sizeof(si);
    //  GetScrollBarInfo(HListView, OBJID_VSCROLL, &si);

    RECT r;
    GetClientRect(HListView, &r);
    int lvWidth = r.right - r.left;
    if (nameWidth + otherWidths < lvWidth + 10 + 10)
    {
        // if space allows, enlarge the Loaded and Version columns by 10px (looks better)
        for (i = 1; i <= 2; i++)
            ListView_SetColumnWidth(HListView, i, ListView_GetColumnWidth(HListView, i) + 10);
        otherWidths += 10 + 10;
    }

    // the supplementary column will be the first one -- Name but only if the total width is not too large
    if (nameWidth + otherWidths < lvWidth)
        ListView_SetColumnWidth(HListView, 0, lvWidth - otherWidths);
}

void CPluginsDlg::RefreshListView(BOOL setOnly, int selIndex, const CPluginData* selectPlugin, BOOL setColumnWidths)
{
    SendMessage(HListView, WM_SETREDRAW, FALSE, 0);

    HIMAGELIST hIcons = Plugins.CreateIconsList(FALSE); // destruction is handled by the listview
    HIMAGELIST hOldIcons = ListView_SetImageList(HListView, hIcons, LVSIL_SMALL);
    if (hOldIcons != NULL)
        ImageList_Destroy(hOldIcons);

    int numOfLoaded = 0;
    Plugins.AddNamesToListView(HListView, setOnly, &numOfLoaded);

    if (Header != NULL)
    {
        char buf[300];
        sprintf(buf, InstalledPluginsText, Plugins.GetCount(), numOfLoaded);
        SendMessage(Header->HWindow, WM_SETREDRAW, FALSE, 0);
        SalSetWindowTextU8(Header->HWindow, buf); // localized text is UTF-8 (feature 010)
        SendMessage(Header->HWindow, WM_SETREDRAW, TRUE, 0);
        InvalidateRect(Header->HWindow, NULL, TRUE);
    }

    if (setColumnWidths)
        SetColumnWidths(); // set column widths

    // Petr: when this line was at the end of the function (which would be more logical)
    // the focused item remained hidden under the bottom scrollbar and was not fully visible,
    // apparently Windows needs a redraw first so the scrollbar is displayed and accounted for
    SendMessage(HListView, WM_SETREDRAW, TRUE, 0);

    if (!setOnly)
    {
        int count = ListView_GetItemCount(HListView);
        if (count > 0)
        {
            if (selectPlugin != NULL)
                selIndex = Plugins.GetPluginOrderIndex(selectPlugin);
            if (selIndex >= count)
                selIndex = count - 1;
            if (selIndex < 0)
                selIndex = 0;
            DWORD state = LVIS_SELECTED | LVIS_FOCUSED;
            ListView_SetItemState(HListView, selIndex, state, state);
            ListView_EnsureVisible(HListView, selIndex, FALSE);
        }
        else
            OnSelChanged(); // force empty items
    }
    else
    {
        int count = ListView_GetItemCount(HListView);
        if (count > 0 && selIndex != -1)
        {
            DWORD state = LVIS_SELECTED | LVIS_FOCUSED;
            ListView_SetItemState(HListView, selIndex, state, state);
            ListView_EnsureVisible(HListView, selIndex, FALSE);
        }
        OnSelChanged(); // force enable state update
    }
}

void CPluginsDlg::EnableButtons(CPluginData* plugin)
{
    HWND focus = GetFocus();
    BOOL changeFocus = FALSE;
    if (GetDlgItem(HWindow, IDB_PLUGINREMOVE) == focus && plugin == NULL)
        changeFocus = TRUE;
    EnableWindow(GetDlgItem(HWindow, IDB_PLUGINREMOVE), plugin != NULL);
    if (GetDlgItem(HWindow, IDB_PLUGINTEST) == focus && plugin == NULL)
        changeFocus = TRUE;
    EnableWindow(GetDlgItem(HWindow, IDB_PLUGINTEST), plugin != NULL);
    if (GetDlgItem(HWindow, IDB_PLUGINTESTALL) == focus && plugin == NULL)
        changeFocus = TRUE;
    EnableWindow(GetDlgItem(HWindow, IDB_PLUGINTESTALL), plugin != NULL);
    if (GetDlgItem(HWindow, IDB_PLUGINABOUT) == focus && plugin == NULL)
        changeFocus = TRUE;
    EnableWindow(GetDlgItem(HWindow, IDB_PLUGINFOCUS), plugin != NULL);
    if (GetDlgItem(HWindow, IDB_PLUGINFOCUS) == focus && plugin == NULL)
        changeFocus = TRUE;
    EnableWindow(GetDlgItem(HWindow, IDB_PLUGINABOUT), plugin != NULL);
    if (GetDlgItem(HWindow, IDB_PLUGINUNLOAD) == focus &&
        (plugin == NULL || !plugin->GetLoaded()))
        changeFocus = TRUE;
    EnableWindow(GetDlgItem(HWindow, IDB_PLUGINUNLOAD), plugin != NULL && plugin->GetLoaded());
    if (GetDlgItem(HWindow, IDB_PLUGINCONFIG) == focus &&
        (plugin == NULL || !plugin->SupportConfiguration))
        changeFocus = TRUE;
    EnableWindow(GetDlgItem(HWindow, IDB_PLUGINCONFIG), plugin != NULL && plugin->SupportConfiguration);
    if (GetDlgItem(HWindow, IDB_PLUGINKEYS) == focus &&
        (plugin == NULL || plugin->MenuItems.Count == 0 && !plugin->SupportDynMenuExt))
        changeFocus = TRUE;
    EnableWindow(GetDlgItem(HWindow, IDB_PLUGINKEYS), plugin != NULL && (plugin->MenuItems.Count > 0 || plugin->SupportDynMenuExt));

    if (changeFocus)
    {
        PostMessage(focus, BM_SETSTYLE, BS_PUSHBUTTON, TRUE);
        focus = GetDlgItem(HWindow, IDOK);
        PostMessage(focus, BM_SETSTYLE, BS_DEFPUSHBUTTON, TRUE);
        SetFocus(focus);
    }
}

void CPluginsDlg::EnableHeader()
{
    DWORD mask = TLBHDRMASK_SORT;
    int index = ListView_GetNextItem(HListView, -1, LVNI_FOCUSED);
    int count = ListView_GetItemCount(HListView);
    if (index > 0)
        mask |= TLBHDRMASK_UP;
    if (index < count - 1)
        mask |= TLBHDRMASK_DOWN;
    Header->EnableToolbar(mask);
}

void CPluginsDlg::OnSelChanged()
{
    CPluginData* p = GetSelectedPlugin();
    HWND showInBar = GetDlgItem(HWindow, IDC_PLUGINSHOWINBAR);
    HWND showInChDrv = GetDlgItem(HWindow, IDC_PLUGINSHOWINCHDRV);
    if (p != NULL)
    {
        if (p->DLLName != NULL)
            LastSelectedPluginDLLName.Copy(p->DLLName);
        else
            LastSelectedPluginDLLName.Free();

        if (!IsWindowVisible(showInBar))
            ShowWindow(showInBar, SW_SHOW);
        if (!IsWindowVisible(showInChDrv))
            ShowWindow(showInChDrv, SW_SHOW);

        // description
        SalSetWindowTextU8(GetDlgItem(HWindow, IDC_PLUGINDESCRIPTION), p->Description); // plugin texts are UTF-8 (feature 010)
        // copyright
        SalSetWindowTextU8(GetDlgItem(HWindow, IDC_PLUGINCOPYRIGHT), p->Copyright);
        // www
        SalSetWindowTextU8(GetDlgItem(HWindow, IDC_PLUGINWWW),
                           p->PluginHomePageURL != NULL ? p->PluginHomePageURL : LoadStr(IDS_PLUGINURLNONE));
        Url->SetActionOpen(p->PluginHomePageURL != NULL ? p->PluginHomePageURL : "");
        // extension
        SalSetWindowTextU8(GetDlgItem(HWindow, IDC_PLUGINEXTENSIONS),
                           p->Extensions[0] == 0 ? LoadStr(IDS_PLUGINEXTNONE) : p->Extensions);
        // FS Name
        char buf[500];
        buf[0] = 0;
        int remainingSize = sizeof(buf); // store the list of FS names in 'buf', names will be separated by ';'
        int i;
        for (i = 0; remainingSize > 1 && i < p->FSNames.Count; i++)
        {
            _snprintf_s(buf + (sizeof(buf) - remainingSize), remainingSize, _TRUNCATE,
                        (i + 1 != p->FSNames.Count) ? "%s;" : "%s", p->FSNames[i]);
            remainingSize = (int)sizeof(buf) - (int)strlen(buf);
        }
        SalSetWindowTextU8(GetDlgItem(HWindow, IDC_PLUGINFSNAME),
                           buf[0] == 0 ? LoadStr(IDS_PLUGINFSNONE) : buf);
        // Functions
        buf[0] = 0;
        if (p->SupportPanelView)
            strcat(buf, LoadStr(IDS_PLUGINFUNCVIEW));
        if (p->SupportPanelEdit)
        {
            if (buf[0] != 0)
                strcat(buf, ",\n");
            strcat(buf, LoadStr(IDS_PLUGINFUNCEDIT));
        }
        if (p->SupportCustomPack)
        {
            if (buf[0] != 0)
                strcat(buf, ",\n");
            strcat(buf, LoadStr(IDS_PLUGINFUNCCUSTPACK));
        }
        if (p->SupportCustomUnpack)
        {
            if (p->SupportCustomPack)
                strcat(buf, ", "); // text of custom packer is shorter - same line
            else
            {
                if (buf[0] != 0)
                    strcat(buf, ",\n");
            }
            strcat(buf, LoadStr(IDS_PLUGINFUNCCUSTUNPACK));
        }
        if (p->SupportViewer)
        {
            if (buf[0] != 0)
                strcat(buf, ",\n");
            strcat(buf, LoadStr(IDS_PLUGINFUNCFILEVIEWER));
        }
        if (p->MenuItems.Count > 0 || p->SupportDynMenuExt)
        {
            if (p->SupportViewer)
                strcat(buf, ", "); // viewer text is shorter - same line
            else
            {
                if (buf[0] != 0)
                    strcat(buf, ",\n");
            }
            strcat(buf, LoadStr(IDS_PLUGINFUNCMENUEXTENSION));
        }

        if (p->SupportFS)
        {
            // viewer+menu text is shorter - same line
            if (p->SupportViewer || p->MenuItems.Count > 0 || p->SupportDynMenuExt)
                strcat(buf, ", ");
            else
            {
                if (buf[0] != 0)
                    strcat(buf, ",\n");
            }
            strcat(buf, LoadStr(IDS_PLUGINFUNCFILESYSTEM));
        }

        // Thumbnails
        if (p->ThumbnailMasks.GetMasksString()[0] != 0)
        {
            if (p->SupportViewer || p->MenuItems.Count > 0 || p->SupportDynMenuExt || p->SupportFS)
                strcat(buf, ", ");
            else
            {
                if (buf[0] != 0)
                    strcat(buf, ",\n");
            }
            strcat(buf, LoadStr(IDS_PLUGINFUNCTHUMBLOADER));
            SalSetWindowTextU8(GetDlgItem(HWindow, IDC_PLUGINTHUMBNAILS), p->ThumbnailMasks.GetMasksString());
        }
        else
            SalSetWindowTextU8(GetDlgItem(HWindow, IDC_PLUGINTHUMBNAILS), LoadStr(IDS_PLUGINTHUMBNONE));

        SalSetWindowTextU8(GetDlgItem(HWindow, IDC_PLUGINFUNCTIONS), buf);

        CSalHeapString buff;
        char pluginName[300];
        lstrcpyn(pluginName, p->Name, 299);
        DuplicateAmpersands(pluginName, 299); // plugin name may contain the '&' character
        buff.Printf(ShowInBarText, pluginName);
        SalSetWindowTextU8(showInBar, buff.Text());

        char fsItemText[200];
        const char* itemText;
        if (p->ChDrvMenuFSItemName != NULL)
        {
            char* s = p->ChDrvMenuFSItemName;
            while (*s != 0 && *s != '\t')
                s++;
            if (*s == 0)
                itemText = p->ChDrvMenuFSItemName;
            else // there is at least one tab character
            {
                lstrcpyn(fsItemText, s + 1, 200);
                itemText = fsItemText;
                s = fsItemText;
                while (*s != 0 && *s != '\t')
                    s++;
                if (*s == '\t')
                    *s = 0;
            }
        }
        else
            itemText = "FS";

        buff.Printf(ShowInChDrvText, itemText);
        SalSetWindowTextU8(showInChDrv, buff.Text());

        int orderIndex = ListView_GetNextItem(HListView, -1, LVIS_FOCUSED);
        if (orderIndex != -1)
        {
            BOOL hasMenu = p->MenuItems.Count > 0 || p->SupportDynMenuExt;
            BOOL showInBar2 = Plugins.GetShowInBar(Plugins.GetIndexByOrder(orderIndex));
            if (!hasMenu)
                showInBar2 = FALSE;
            CheckDlgButton(HWindow, IDC_PLUGINSHOWINBAR, showInBar2 ? BST_CHECKED : BST_UNCHECKED);
            EnableWindow(GetDlgItem(HWindow, IDC_PLUGINSHOWINBAR), hasMenu);

            BOOL hasItem = p->ChDrvMenuFSItemName != NULL;
            BOOL showInChDrv2 = Plugins.GetShowInChDrv(Plugins.GetIndexByOrder(orderIndex));
            if (!hasItem)
                showInChDrv2 = FALSE;
            CheckDlgButton(HWindow, IDC_PLUGINSHOWINCHDRV, showInChDrv2 ? BST_CHECKED : BST_UNCHECKED);
            EnableWindow(GetDlgItem(HWindow, IDC_PLUGINSHOWINCHDRV), hasItem);
        }

        EnableHeader();

        EnableButtons(p);
    }
    else
    {
        SetWindowText(GetDlgItem(HWindow, IDC_PLUGINDESCRIPTION), "");
        SetWindowText(GetDlgItem(HWindow, IDC_PLUGINCOPYRIGHT), "");
        SetWindowText(GetDlgItem(HWindow, IDC_PLUGINWWW), "");
        Url->SetActionOpen("");
        SetWindowText(GetDlgItem(HWindow, IDC_PLUGINEXTENSIONS), "");
        SetWindowText(GetDlgItem(HWindow, IDC_PLUGINFSNAME), "");
        SetWindowText(GetDlgItem(HWindow, IDC_PLUGINTHUMBNAILS), "");
        SetWindowText(GetDlgItem(HWindow, IDC_PLUGINFUNCTIONS), "");
        /*if (IsWindowVisible(showInBar))*/ ShowWindow(showInBar, SW_HIDE);     // condition commented out because it misbehaves during WM_INITDIALOG (the dialog is not visible as a whole -> the check fails)
        /*if (IsWindowVisible(showInChDrv))*/ ShowWindow(showInChDrv, SW_HIDE); // condition commented out because it misbehaves during WM_INITDIALOG (the dialog is not visible as a whole -> the check fails)
        EnableButtons(NULL);
    }
}

CPluginData*
CPluginsDlg::GetSelectedPlugin(int* index, int* lvIndex)
{
    int i = ListView_GetNextItem(HListView, -1, LVIS_FOCUSED);
    if (i == -1)
        return NULL;

    int orderIndex = Plugins.GetIndexByOrder(i);
    CPluginData* plugin = Plugins.Get(orderIndex);
    if (plugin != NULL && index != NULL)
    {
        *index = orderIndex;
        if (lvIndex != NULL)
            *lvIndex = i;
    }
    return plugin;
}

void CPluginsDlg::OnContextMenu(int x, int y)
{
    HWND hListView = HListView;
    DWORD selCount = ListView_GetSelectedCount(hListView);
    if (selCount < 1)
        return;

    // fetch button texts and fill the context menu
    int ids[] = {-2, IDB_PLUGINCONFIG, // -2 -> next item will be default
                 IDB_PLUGINKEYS,
                 IDB_PLUGINABOUT,
                 IDB_PLUGINTEST,
                 IDB_PLUGINUNLOAD,
                 IDB_PLUGINFOCUS,
                 IDB_PLUGINREMOVE,
                 //               -1,                      // -1 -> separator
                 0}; // 0 -> terminator
    CMenuPopup popup;
    FillContextMenuFromButtons(&popup, HWindow, ids);

    DWORD cmd = popup.Track(MENU_TRACK_RETURNCMD | MENU_TRACK_RIGHTBUTTON,
                            x, y, HWindow, NULL);
    if (cmd != 0)
        PostMessage(HWindow, WM_COMMAND, cmd, 0);
}

void CPluginsDlg::OnMove(BOOL up)
{
    int index = ListView_GetNextItem(HListView, -1, LVIS_FOCUSED);
    int newIndex = up ? index - 1 : index + 1;
    if (Plugins.ChangePluginsOrder(index, newIndex))
    {
        if (Configuration.KeepPluginsSorted)
            OnSort();
        Plugins.UpdatePluginsOrder(FALSE);
        RefreshListView(TRUE, newIndex);
    }
}

void CPluginsDlg::OnSort()
{
    Configuration.KeepPluginsSorted = !Configuration.KeepPluginsSorted;
    Header->CheckToolbar(Configuration.KeepPluginsSorted ? TLBHDRMASK_SORT : 0);
    if (Configuration.KeepPluginsSorted)
    {
        CPluginData* selectedPlugin = GetSelectedPlugin();
        Plugins.UpdatePluginsOrder(TRUE);
        RefreshListView(FALSE, -1, selectedPlugin);
    }
}

/*
void
CPluginsDlg::OnDrag()
{
  LVHITTESTINFO ht;
  DWORD pos = GetMessagePos();
  ht.pt.x = GET_X_LPARAM(pos);
  ht.pt.y = GET_Y_LPARAM(pos);
  ScreenToClient(HListView, &ht.pt);
  ListView_HitTest(HListView, &ht);
  int index = ListView_GetNextItem(HListView, -1, LVNI_SELECTED);
  if (ht.iItem != -1 && ht.iItem != index)
  {

  }
}
*/

INT_PTR
CPluginsDlg::DialogProc(UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    SLOW_CALL_STACK_MESSAGE4("CPluginsDlg::DialogProc(0x%X, 0x%IX, 0x%IX)", uMsg, wParam, lParam);
    switch (uMsg)
    {
    case WM_INITDIALOG:
    {
        // copy the Show In Bar checkbox text into our buffer
        // read as UTF-8: the label is later composed with the UTF-8 plugin name
        // (feature 052; the composed text goes to SalSetWindowTextU8)
        SalGetDlgItemTextU8(HWindow, IDC_PLUGINSHOWINBAR, ShowInBarText, 200);

        // copy the Show In Change Drive Menu checkbox text into our buffer
        // read as UTF-8 for the same reason as the sibling above: the label is
        // composed with the UTF-8 ChDrvMenuFSItemName and drawn through
        // SalSetWindowTextU8. Feature 052 converted the plugin-name half and
        // left this one ANSI, which made the composed text invalid UTF-8 and
        // sent the whole line down the legacy path (feature 068, F-P6-02).
        SalGetDlgItemTextU8(HWindow, IDC_PLUGINSHOWINCHDRV, ShowInChDrvText, 200);

        // copy the "Installed Plugins:" text into our buffer
        // feature 465: terminated, whole letters; composed and set as UTF-8 (see above)
        SalGetDlgItemTextU8(HWindow, IDC_PLUGINHEADER, InstalledPluginsText, _countof(InstalledPluginsText));

        // Add will have a drop-down
        // new CButton(HWindow, IDB_PLUGINADD, BTF_DROPDOWN);

        // www will be a hyperlink
        Url = new CHyperLink(HWindow, IDC_PLUGINWWW);
        if (Url == NULL)
            TRACE_E(LOW_MEMORY);

        // listview setup
        HListView = GetDlgItem(HWindow, IDL_PLUGINS);
        ListView_SetExtendedListViewStyleEx(HListView, LVS_EX_FULLROWSELECT, LVS_EX_FULLROWSELECT);

        // header line
        Header = new CToolbarHeader(HWindow, IDC_PLUGINHEADER, HListView,
                                    TLBHDRMASK_SORT | TLBHDRMASK_UP | TLBHDRMASK_DOWN);
        if (Header == NULL)
            TRACE_E(LOW_MEMORY);

        Header->CheckToolbar(Configuration.KeepPluginsSorted ? TLBHDRMASK_SORT : 0);

        // insert columns
        InitColumns();

        // for convenience select the last chosen item (if it exists)
        CPluginData* lastSelectPluginData = NULL;
        int lastSelectedPluginIndex = 0;
        if (Plugins.FindDLL(LastSelectedPluginDLLName.Text(), lastSelectedPluginIndex))
            lastSelectPluginData = Plugins.Get(lastSelectedPluginIndex);

        // insert items
        RefreshListView(FALSE, 0, lastSelectPluginData, TRUE);

        break;
    }

    case WM_DESTROY:
    {
        MainWindow->OnPluginsStateChanged(); // maybe this should have a Dirty flag
        break;
    }

    case WM_NOTIFY:
    {
        if (wParam == IDL_PLUGINS)
        {
            LPNMHDR nmh = (LPNMHDR)lParam;
            switch (nmh->code)
            {
            case NM_DBLCLK:
            {
                PostMessage(HWindow, WM_COMMAND, IDB_PLUGINCONFIG, 0);
                break;
            }

            case NM_RCLICK:
            {
                DWORD pos = GetMessagePos();
                OnContextMenu(GET_X_LPARAM(pos), GET_Y_LPARAM(pos));
                return 0;
            }

            case LVN_KEYDOWN:
            {
                LPNMLVKEYDOWN nmhk = (LPNMLVKEYDOWN)nmh;
                BOOL shiftPressed = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
                if (shiftPressed && nmhk->wVKey == VK_F10 || nmhk->wVKey == VK_APPS)
                {
                    POINT p;
                    GetListViewContextMenuPos(HListView, &p);
                    OnContextMenu(p.x, p.y);
                }
                if (nmhk->wVKey == VK_INSERT)
                    PostMessage(HWindow, WM_COMMAND, IDB_PLUGINADD, 0);
                if (nmhk->wVKey == VK_DELETE)
                    PostMessage(HWindow, WM_COMMAND, IDB_PLUGINREMOVE, 0);
                if ((GetKeyState(VK_MENU) & 0x8000) &&
                    (nmhk->wVKey == VK_UP || nmhk->wVKey == VK_DOWN))
                {
                    OnMove(nmhk->wVKey == VK_UP);
                }
                return 0;
            }

            case LVN_ITEMCHANGED:
            {
                LPNMLISTVIEW nmhi = (LPNMLISTVIEW)nmh;
                if (!(nmhi->uOldState & LVIS_SELECTED) && nmhi->uNewState & LVIS_SELECTED)
                {
                    OnSelChanged();
                }
                return 0;
            }

                //case LVN_BEGINDRAG:
                //{
                //  OnDrag();
                //  return 0;
                //}
            }
        }
        break;
    }

    case WM_COMMAND:
    {
        switch (LOWORD(wParam))
        {
        case IDC_PLUGINHEADER:
        {
            if (GetFocus() != HListView)
                SetFocus(HListView);
            switch (HIWORD(wParam))
            {
            case TLBHDR_UP:
                OnMove(TRUE);
                break;
            case TLBHDR_DOWN:
                OnMove(FALSE);
                break;
            case TLBHDR_SORT:
                if (!Configuration.KeepPluginsSorted)
                    OnSort();
                break;
            }
            break;
        }

        case IDC_PLUGINSHOWINBAR:
        {
            int index = Plugins.GetIndexByOrder(ListView_GetNextItem(HListView, -1, LVIS_FOCUSED));
            if (index != -1)
            {
                BOOL showInBar = IsDlgButtonChecked(HWindow, IDC_PLUGINSHOWINBAR) == BST_CHECKED;
                Plugins.SetShowInBar(index, showInBar);
            }
            break;
        }

        case IDC_PLUGINSHOWINCHDRV:
        {
            int index = Plugins.GetIndexByOrder(ListView_GetNextItem(HListView, -1, LVIS_FOCUSED));
            if (index != -1)
            {
                DrivesBarChange = TRUE;
                BOOL showInChDrv = IsDlgButtonChecked(HWindow, IDC_PLUGINSHOWINCHDRV) == BST_CHECKED;
                Plugins.SetShowInChDrv(index, showInChDrv);
            }
            break;
        }

        case IDB_PLUGINABOUT:
        {
            RefreshPanels = TRUE;
            CPluginData* p = GetSelectedPlugin();
            if (p != NULL)
            {
                p->About(HWindow);
                RefreshListView(); // a DLL was loaded, we have fresher data ...
            }
            return 0;
        }

        case IDB_PLUGINCONFIG:
        {
            RefreshPanels = TRUE;
            CPluginData* p = GetSelectedPlugin();
            if (p != NULL && p->SupportConfiguration)
            {
                p->Configuration(HWindow);
                RefreshListView(); // a DLL was loaded, we have fresher data ...
            }
            return 0;
        }

        case IDB_PLUGINKEYS:
        {
        AGAIN:
            CPluginData* p = GetSelectedPlugin();
            if (p != NULL && (p->MenuItems.Count > 0 || p->SupportDynMenuExt))
            {
                // if the plugin is already loaded, rebuild its menu - if not,
                // the menu will be rebuilt when the plugin loads
                if (p->GetLoaded() && p->SupportDynMenuExt)
                {
                    p->BuildMenu(HWindow, TRUE);
                    p->ReleasePluginDynMenuIcons(); // nobody needs this object (the menu is reloaded when displayed again)
                }
                // load the plugin if needed to get the latest version of the menu
                if (p->InitDLL(HWindow) &&
                    (p->MenuItems.Count > 0 ||
                     p->SupportDynMenuExt && p->GetPluginInterfaceForMenuExt()->NotEmpty()))
                {
                    if (p->MenuItems.Count > 0) // do not open the dialog for an empty dynamic menu (an empty static one fails earlier without a message)
                    {
                        CPluginKeys keys(HWindow, p);
                        if (keys.IsGood())
                        {
                            keys.Execute();
                            if (keys.Reset)
                            {
                                UpdateWindow(HWindow); // let Plugins Manager update so the Shortcut Keys window doesn't remain visible
                                p->Unload(HWindow, FALSE);
                                goto AGAIN;
                            }
                        }
                    }
                    else
                        TRACE_I("Plugin has dynamic menu which is empty (unexpected situation). We will not open Keyboard Shortcuts dialog.");
                }
                RefreshListView(); // a DLL was loaded, we have fresher data ...
            }
            return 0;
        }

        case IDB_PLUGINADD:
        {
            RefreshPanels = TRUE;
            // feature 170: the wide dialog - the chosen names become UTF-8 like every DLLName (the
            // code-page dialog gave names the wide plug-in loader could not open, and its initial
            // folder was '?' under an install folder outside the code page)
            const DWORD nameSizeW = 8000;
            WCHAR* fileNameW = (WCHAR*)malloc(nameSizeW * sizeof(WCHAR));
            if (fileNameW == NULL)
            {
                TRACE_E(LOW_MEMORY);
                return 0;
            }
            fileNameW[0] = 0;
            OPENFILENAMEW ofn;
            memset(&ofn, 0, sizeof(ofn));
            ofn.lStructSize = sizeof(ofn);
            ofn.hwndOwner = HWindow;
            WCHAR filterW[500];
            lstrcpynW(filterW, LoadStrW(IDS_PLUGINFILTER), _countof(filterW));
            for (WCHAR* f = filterW; *f != 0; f++) // creating a double-null terminated list
                if (*f == L'|')
                    *f = 0;
            ofn.lpstrFilter = filterW;
            ofn.lpstrFile = fileNameW;
            ofn.nMaxFile = nameSizeW;
            ofn.lpstrDefExt = L"SPL";

            char buf[SAL_MODULE_PATH_U8]; // the plug-in folder, UTF-8
            WCHAR initDirW[2 * MAX_PATH];
            buf[0] = 0;
            if (SalGetModuleDirU8(HInstance, buf, 3 * MAX_PATH))
            {
                strcat_s(buf, "plugins");
                if (SalU8ToW(buf, -1, initDirW, _countof(initDirW)) != 0)
                    ofn.lpstrInitialDir = initDirW;
            }
            else
                strcpy(buf, "?"); // no folder: no chosen name is taken as relative to it

            WCHAR titleW[300];
            lstrcpynW(titleW, LoadStrW(IDS_PLUGINADDTITLE), _countof(titleW));
            ofn.nFilterIndex = 1;
            ofn.lpstrTitle = titleW;
            ofn.Flags = OFN_ALLOWMULTISELECT | OFN_EXPLORER | OFN_FILEMUSTEXIST |
                        OFN_HIDEREADONLY | OFN_LONGNAMES | OFN_NOCHANGEDIR;

            if (SafeGetOpenFileNameW(&ofn))
            {
                // one name, or the folder followed by the names (double-null terminated)
                const WCHAR* first = fileNameW;
                const WCHAR* cur = first + wcslen(first) + 1;
                BOOL multi = *cur != 0;
                if (!multi)
                    cur = first;

                BOOL pluginAdded = FALSE;
                CPluginData* addedPlugin = NULL;
                while (*cur != 0)
                {
                    // oneName contains the name of the x-th selected plugin (enumeration), UTF-8
                    char oneName[SAL_MODULE_PATH_U8];
                    BOOL nameOk;
                    if (multi)
                    {
                        char dir[SAL_MODULE_PATH_U8];
                        char name1[SAL_FIND_NAME_U8];
                        nameOk = SalWToU8(first, -1, dir, sizeof(dir)) != 0 && SalWToU8(cur, -1, name1, sizeof(name1)) != 0 &&
                                 strlen(dir) + 1 + strlen(name1) < sizeof(oneName);
                        if (nameOk)
                        {
                            strcpy(oneName, dir);
                            if (oneName[0] != 0 && oneName[strlen(oneName) - 1] != '\\') // missing backslash
                                strcat(oneName, "\\");
                            strcat(oneName, name1);
                        }
                    }
                    else
                        nameOk = SalWToU8(cur, -1, oneName, sizeof(oneName)) != 0;

                    char pluginName[SAL_MODULE_PATH_U8]; // feature 525: a folder of any characters (was MAX_PATH bytes)
                    size_t bl = strlen(buf);
                    if (nameOk && StrNICmp(oneName, buf, (int)bl) == 0 && oneName[bl] == '\\' &&
                        strlen(oneName) - bl - 1 < sizeof(pluginName))
                        strcpy(pluginName, oneName + bl + 1);
                    else if (nameOk && strlen(oneName) < sizeof(pluginName))
                        strcpy(pluginName, oneName);
                    else
                        nameOk = FALSE; // does not fit: refused, never cut
                    if (!nameOk)
                    {
                        SalMessageBox(HWindow, LoadStr(IDS_TOOLONGPATH), LoadStr(IDS_ERRORTITLE), MB_OK | MB_ICONEXCLAMATION);
                    }
                    else
                    {
                        BOOL add = TRUE;
                        int index;
                        if (Plugins.FindDLL(pluginName, index))
                        {
                            CSalHeapString buf2;
                            // plugin metadata is UTF-8 (feature 052) - compose with the UTF-8 template
                            BOOL textOK = buf2.Printf(LoadStrU8(IDS_PLUGINEXISTS), Plugins.Get(index)->Name,
                                                      Plugins.Get(index)->DLLName);
                            SalMessageBox(HWindow, textOK ? buf2.Text() : pluginName, LoadStr(IDS_ERRORTITLE), MB_OK | MB_ICONEXCLAMATION);
                            add = FALSE;
                        }
                        if (add && Plugins.AddPlugin(HWindow, pluginName))
                        {
                            pluginAdded = TRUE;
                            int pluginIndex;
                            if (Plugins.FindDLL(pluginName, pluginIndex))
                                addedPlugin = Plugins.Get(pluginIndex);
                        }
                    }

                    if (!multi)
                        break;
                    cur += wcslen(cur) + 1; // finish at the second zero
                }

                if (pluginAdded)
                {
                    if (Configuration.KeepPluginsSorted)
                        Plugins.UpdatePluginsOrder(TRUE);
                    // insert items and select the one that was added
                    RefreshListView(FALSE, -1, addedPlugin);
                }
            }
            free(fileNameW);
            return 0;
        }

        case IDB_PLUGINREMOVE:
        {
            RefreshPanels = TRUE;
            int index, lvIndex;
            CPluginData* p = GetSelectedPlugin(&index, &lvIndex);
            if (p != NULL)
            {
                CSalHeapString buf; // feature 525: a name of any length (was copied unchecked)
                // p->Name is UTF-8 by contract (feature 052) - the 042/043 back-and-forth
                // here is settled by the contract: UTF-8 template around a UTF-8 value
                if (!buf.Printf(LoadStrU8(IDS_PLUGINREMOVEOK), p->Name))
                {
                    TRACE_E(LOW_MEMORY); // nothing is removed without the question
                    return 0;
                }
                if (SalMessageBox(HWindow, buf.Text(), LoadStr(IDS_QUESTION),
                                  MB_YESNO | MB_ICONQUESTION) == IDYES)
                {
                    Plugins.Remove(HWindow, index, TRUE);
                    RefreshListView(FALSE, lvIndex); // a DLL was removed, we have fresher data ...
                }
            }
            return 0;
        }

        case IDB_PLUGINTEST:
        {
            RefreshPanels = TRUE;
            CPluginData* p = GetSelectedPlugin();
            if (p != NULL)
            {
                if (p->InitDLL(HWindow))
                {
                    CSalHeapString buf;
                    // plugin metadata is UTF-8 (feature 052) - compose with the UTF-8 template
                    BOOL textOK = buf.Printf(LoadStrU8(IDS_PLUGINTESTOK), p->Name);
                    SalMessageBox(HWindow, textOK ? buf.Text() : p->Name, LoadStr(IDS_INFOTITLE), MB_OK | MB_ICONINFORMATION);
                }
                RefreshListView(); // a DLL was loaded, we have fresher data ...
            }
            return 0;
        }

        case IDB_PLUGINTESTALL:
        {
            RefreshPanels = TRUE;
            if (Plugins.TestAll(HWindow)) // at least one plugin was loaded, we have fresher data ...
            {
                RefreshListView();
            }
            return 0;
        }

        case IDB_PLUGINFOCUS:
        {
            CPluginData* p = GetSelectedPlugin();
            if (p != NULL)
            {
                // feature 151: built whole in UTF-8 (the panel takes UTF-8 paths) - the code-page
                // GetModuleFileName into MAX_PATH and an unbounded strcat of the DLL name overflowed
                // an install folder near 259 bytes and named a non-ASCII one wrongly
                const char* s = p->DLLName;
                CSalHeapString path;
                BOOL ok;
                if ((*s != '\\' || *(s + 1) != '\\') && // not UNC
                    (*s == 0 || *(s + 1) != ':'))       // not "c:" -> relative path to plugins subdirectory
                {
                    char exe[3 * MAX_PATH]; // GetModuleFileNameU8: a MAX_PATH wide name, 3 bytes per unit
                    DWORD l = GetModuleFileNameU8(HInstance, exe, sizeof(exe));
                    const char* slash = l != 0 && l < sizeof(exe) ? strrchr(exe, '\\') : NULL;
                    ok = slash != NULL && path.Printf("%.*s\\plugins\\%s", (int)(slash - exe), exe, s);
                }
                else
                    ok = path.Copy(s, 0);
                if (ok)
                {
                    FocusPlugin.Swap(path);
                    PostMessage(HWindow, WM_COMMAND, IDOK, 0);
                }
            }
            return 0;
        }

        case IDB_PLUGINUNLOAD:
        {
            RefreshPanels = TRUE;
            CPluginData* p = GetSelectedPlugin();
            if (p != NULL)
            {
                p->Unload(HWindow, TRUE);
                RefreshListView(); // a DLL was loaded, we have fresher data ...
            }
            return 0;
        }
        }
        break;
    }

    case WM_SYSCOLORCHANGE:
    {
        ListView_SetBkColor(HListView, ThemeSysColor(COLOR_WINDOW));
        break;
    }
    }
    return CCommonDialog::DialogProc(uMsg, wParam, lParam);
}

//
// ****************************************************************************
// CPluginKeys
//

void GetKeyName(UINT vk, char* buff)
{
    LONG scan = (LONG)MapVirtualKey(vk, 0) << 16;
    GetKeyNameText(scan, buff, 50);
}

void GetHotKeyText(WORD hotKey, char* buff)
{
    BYTE wVirtKey = LOBYTE(hotKey);
    BYTE wMods = HIBYTE(hotKey);
    buff[0] = 0;
    if (wVirtKey != 0 || wMods != 0)
    {
        const char* plus = "+";
        if (wMods & HOTKEYF_CONTROL)
        {
            GetKeyName(VK_CONTROL, buff);
            lstrcat(buff, plus);
        }
        if (wMods & HOTKEYF_SHIFT)
        {
            GetKeyName(VK_SHIFT, buff + lstrlen(buff));
            lstrcat(buff, plus);
        }
        if (wMods & HOTKEYF_ALT)
        {
            GetKeyName(VK_MENU, buff + lstrlen(buff));
            lstrcat(buff, plus);
        }
        GetKeyName(wVirtKey, buff + lstrlen(buff));
    }
}

BOOL GetHotKeyTextU8(WORD hotKey, char* buf, int bufSize)
{
    BYTE wVirtKey = LOBYTE(hotKey);
    BYTE wMods = HIBYTE(hotKey);
    UINT keys[4];
    int count = 0;
    if (wMods & HOTKEYF_CONTROL)
        keys[count++] = VK_CONTROL;
    if (wMods & HOTKEYF_SHIFT)
        keys[count++] = VK_SHIFT;
    if (wMods & HOTKEYF_ALT)
        keys[count++] = VK_MENU;
    if (wVirtKey != 0 || wMods != 0)
        keys[count++] = wVirtKey;
    WCHAR text[4 * 51];
    text[0] = 0;
    for (int i = 0; i < count; i++)
    {
        WCHAR name[50]; // Windows' names are short; the size of GetHotKeyText
        if (GetKeyNameTextW((LONG)MapVirtualKeyW(keys[i], 0) << 16, name, _countof(name)) == 0)
            name[0] = 0;
        if (i > 0)
            wcscat_s(text, L"+");
        wcscat_s(text, name);
    }
    char textU8[3 * _countof(text)];
    return CopyTextOrRefuse(buf, bufSize, SalWToU8(text, -1, textU8, _countof(textU8)) != 0 ? textU8 : NULL);
}

CPluginKeys::CPluginKeys(HWND hParent, CPluginData* plugin)
    : CCommonDialog(HLanguage, IDD_PLUGINKEYS, IDD_PLUGINKEYS, hParent)
{
    HListView = NULL;
    Header = NULL;
    Plugin = plugin;
    Reset = FALSE;
    HotKeys = (DWORD*)malloc(sizeof(DWORD) * Plugin->MenuItems.Count);
    if (HotKeys == NULL)
        TRACE_E(LOW_MEMORY);
    else
    {
        int i;
        for (i = 0; i < Plugin->MenuItems.Count; i++)
            HotKeys[i] = Plugin->MenuItems[i]->HotKey;
    }
}

CPluginKeys::~CPluginKeys()
{
    if (HotKeys != NULL)
        free(HotKeys);
}

BOOL CPluginKeys::IsGood()
{
    return HotKeys != NULL;
}

void CPluginKeys::Transfer(CTransferInfo& ti)
{
    if (ti.Type == ttDataFromWindow)
    {
        int i;
        for (i = 0; i < Plugin->MenuItems.Count; i++)
        {
            if (HotKeys[i] != 0)
            {
                WORD hotKey = HOTKEY_GET(HotKeys[i]);
                Plugins.RemoveHotKey(hotKey, NULL);        // remove 'hotKey' from all plugins
                Plugin->MenuItems[i]->HotKey = HotKeys[i]; // assign it to us
            }
        }
    }
}

void CPluginKeys::InitColumns()
{
    CALL_STACK_MESSAGE1("CPluginKeys::InitColumns()");
    LV_COLUMN lvc;
    int header[2] = {IDS_PLUGIN_COMMAND, IDS_PLUGIN_KEY};

    lvc.mask = LVCF_FMT | LVCF_TEXT | LVCF_SUBITEM;
    lvc.fmt = LVCFMT_LEFT;
    int i;
    for (i = 0; i < 2; i++) // create columns
    {
        lvc.pszText = LoadStr(header[i]);
        lvc.iSubItem = i;
        ListView_InsertColumn(HListView, i, &lvc);
    }
}

void CPluginKeys::SetColumnWidths()
{
    RECT r;
    GetClientRect(HListView, &r);
    ListView_SetColumnWidth(HListView, 0, (int)((double)r.right * 0.70));
    // the last column will occupy the remaining space
    ListView_SetColumnWidth(HListView, 1, LVSCW_AUTOSIZE_USEHEADER);
}

void CPluginKeys::RefreshListView(BOOL setOnly)
{
    SendMessage(HListView, WM_SETREDRAW, FALSE, 0);

    HIMAGELIST hIcons = ImageList_LoadImageW(HInstance, MAKEINTRESOURCEW(IDB_MENUITEMS), 13, 0, RGB(255, 0, 255), IMAGE_BITMAP, 0); // destruction is handled by the listview
    HIMAGELIST hOldIcons = ListView_SetImageList(HListView, hIcons, LVSIL_SMALL);
    if (hOldIcons != NULL)
        ImageList_Destroy(hOldIcons);

    if (!setOnly)
        ListView_DeleteAllItems(HListView);

    int row = 0;
    int level = 0; // indentation
    int i;
    for (i = 0; i < Plugin->MenuItems.Count; i++)
    {
        CPluginMenuItem* item = Plugin->MenuItems[i];
        if (item->Type == pmitEndSubmenu && level > 0)
            level--;
        if ((item->Type != pmitItemOrSeparator && item->Type != pmitStartSubmenu) || item->Name == NULL)
            continue;

        if (!setOnly)
        {
            LVITEM lvi;
            lvi.mask = LVIF_IMAGE | LVIF_TEXT | LVIF_INDENT | LVIF_PARAM;
            lvi.iImage = item->Type == pmitStartSubmenu ? 1 : 0;
            lvi.iItem = row;
            lvi.iSubItem = 0;
            char pszTextBuff[] = "";
            lvi.pszText = pszTextBuff;
            lvi.iIndent = level;
            lvi.lParam = i; // for identification
            ListView_InsertItem(HListView, &lvi);
        }
        // command name
        char buff[500];
        lstrcpyn(buff, item->Name, 500);
        // feature 069 (F-P2-11): 'Name' is UTF-8 (metadata contract, feature
        // 052) and the clamp above counts bytes, so a cut inside a multi-byte
        // character would make the whole cell fall back to the legacy draw
        SalU8TrimIncompleteTail(buff);
        RemoveAmpersands(buff);

        // remove the hint from the text if present
        if ((item->HotKey & HOTKEY_HINT) != 0)
        {
            char* p = buff;
            while (*p != 0)
            {
                if (*p == '\t')
                {
                    *p = 0;
                    break;
                }
                p++;
            }
        }

        // feature 069 (F-P2-11): the command name is UTF-8, so the ANSI call
        // rendered every accented plugin command as mojibake (cs/de/fr/hu/sk/es
        // .slg).  The shortcut column below stays ANSI: it carries
        // GetKeyNameText output, i.e. the keyboard layout's own ANSI text.
        SalListViewSetItemTextU8(HListView, row, 0, buff);
        // shortcut key
        GetHotKeyText(LOWORD(HotKeys[i]), buff);
        ListView_SetItemText(HListView, row, 1, buff);
        row++;
        if (item->Type == pmitStartSubmenu)
            level++;
    }

    if (!setOnly)
    {
        DWORD state = LVIS_SELECTED | LVIS_FOCUSED;
        ListView_SetItemState(HListView, 0, state, state);
        ListView_EnsureVisible(HListView, 0, FALSE);
    }

    SendMessage(HListView, WM_SETREDRAW, TRUE, 0);
}

CPluginMenuItem*
CPluginKeys::GetItem(int index)
{
    LVITEM lvi;
    lvi.iItem = index;
    lvi.iSubItem = 0;
    lvi.mask = LVIF_PARAM;
    ListView_GetItem(HListView, &lvi);
    int i = (int)lvi.lParam;
    if (i >= 0 && i < Plugin->MenuItems.Count)
        return Plugin->MenuItems[i];
    return NULL;
}

CPluginMenuItem*
CPluginKeys::GetSelectedItem(int* orgIndex)
{
    int index = ListView_GetNextItem(HListView, -1, LVNI_SELECTED);
    if (index == -1)
        return NULL;
    if (orgIndex != NULL)
    {
        LVITEM lvi;
        lvi.iItem = index;
        lvi.iSubItem = 0;
        lvi.mask = LVIF_PARAM;
        ListView_GetItem(HListView, &lvi);
        *orgIndex = (int)lvi.lParam;
    }
    return GetItem(index);
}

WORD CPluginKeys::GetHotKey(BYTE* virtKey, BYTE* mods)
{
    WORD hotKey = (WORD)SendDlgItemMessage(HWindow, IDC_PLUGINKEY, HKM_GETHOTKEY, 0, 0);
    if (virtKey != NULL)
        *virtKey = LOBYTE(hotKey);
    if (mods != NULL)
        *mods = HIBYTE(hotKey);
    return hotKey;
}

void CPluginKeys::EnableButtons()
{
    // get the selected item
    int orgIndex;
    CPluginMenuItem* item = GetSelectedItem(&orgIndex);
    BOOL keyAssigned = ((item != NULL) && (HotKeys[orgIndex] & HOTKEY_MASK) != 0);
    BOOL validItem = ((item != NULL) && (item->Type == pmitItemOrSeparator)); // separators are filtered out

    // get the hotkey
    BYTE virtKey;
    WORD hotKey = GetHotKey(&virtKey, NULL);
    BOOL valiKey = (virtKey != 0) && !IsSalHotKey(hotKey);

    BOOL changeFocus = FALSE;
    HWND focus = GetFocus();

    EnableWindow(GetDlgItem(HWindow, IDC_PLUGINKEY), validItem);
    if (GetDlgItem(HWindow, IDC_ASSIGN) == focus && !(validItem && valiKey))
        changeFocus = TRUE;
    EnableWindow(GetDlgItem(HWindow, IDC_ASSIGN), validItem && valiKey);
    if (GetDlgItem(HWindow, IDC_REMOVE) == focus && !(validItem && keyAssigned))
        changeFocus = TRUE;
    EnableWindow(GetDlgItem(HWindow, IDC_REMOVE), validItem && keyAssigned);

    if (changeFocus)
    {
        PostMessage(focus, BM_SETSTYLE, BS_PUSHBUTTON, TRUE);
        focus = GetDlgItem(HWindow, IDOK);
        PostMessage(focus, BM_SETSTYLE, BS_DEFPUSHBUTTON, TRUE);
        SetFocus(HListView);
    }
}

void CPluginKeys::HandleConflictWarning()
{
    char buff[500];
    buff[0] = 0;

    BYTE virtKey;
    WORD hotKey = GetHotKey(&virtKey);
    if (virtKey != 0)
    {
        // does the hot key belong to Salamander?
        if (IsSalHotKey(hotKey))
        {
            strcpy(buff, LoadStr(IDS_HOTKEY_SAL_CONFLICT));
        }

        // search in ours
        if (buff[0] == 0)
        {
            int i;
            for (i = 0; i < Plugin->MenuItems.Count; i++)
            {
                if (HOTKEY_GET(HotKeys[i]) == hotKey)
                {
                    // plugin metadata is UTF-8 (feature 052) - compose with the UTF-8 template
                    sprintf(buff, LoadStrU8(IDS_HOTKEY_PLUGIN_CONFLICT), Plugin->Name);
                    break;
                }
            }
        }

        // search in other plugins
        if (buff[0] == 0)
        {
            int pluginIndex;
            int menuItemIndex;
            if (Plugins.FindHotKey(hotKey, TRUE, Plugin, &pluginIndex, &menuItemIndex))
            {
                CPluginData* plugin = Plugins.Get(pluginIndex);
                // plugin metadata is UTF-8 (feature 052) - compose with the UTF-8 template
                sprintf(buff, LoadStrU8(IDS_HOTKEY_PLUGIN_CONFLICT), plugin->Name);
            }
        }
    }
    SalSetDlgItemTextU8(HWindow, IDC_CONFLICT_WARNING, buff); // composed with UTF-8 plugin name (feature 010)
}

INT_PTR
CPluginKeys::DialogProc(UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    CALL_STACK_MESSAGE4("CPluginKeys::DialogProc(0x%X, 0x%IX, 0x%IX)", uMsg, wParam, lParam);
    switch (uMsg)
    {
    case WM_INITDIALOG:
    {
        // dialog box title
        char buff[500];
        char buff2[500];
        SalGetWindowTextU8(HWindow, buff, 500); // feature 010: keep the whole title in UTF-8
        sprintf(buff2, buff, Plugin->Name);
        SalSetWindowTextU8(HWindow, buff2);

        // listview setup
        HListView = GetDlgItem(HWindow, IDL_COMMANDS);
        ListView_SetExtendedListViewStyleEx(HListView, LVS_EX_FULLROWSELECT, LVS_EX_FULLROWSELECT);

        // header line
        Header = new CToolbarHeader(HWindow, IDC_PLUGINHEADER, HListView, 0);
        if (Header == NULL)
            TRACE_E(LOW_MEMORY);

        // insert columns
        InitColumns();

        // insert items
        RefreshListView(FALSE);

        // set column widths
        SetColumnWidths();

        EnableButtons();
        HandleConflictWarning();

        break;
    }

    case WM_SYSCOLORCHANGE:
    {
        ListView_SetBkColor(HListView, ThemeSysColor(COLOR_WINDOW));
        break;
    }

    case WM_SYSCOMMAND:
    {
        // suppress the beep when entering keys such as Alt+Shift+Z (for example)
        if (wParam == SC_KEYMENU && GetFocus() == GetDlgItem(HWindow, IDC_PLUGINKEY))
        {
            SetWindowLongPtr(HWindow, DWLP_MSGRESULT, 0);
            return TRUE;
        }
        break;
    }

    case WM_COMMAND:
    {
        switch (LOWORD(wParam))
        {
        case IDC_PLUGINKEY:
        {
            if (HIWORD(wParam) == EN_CHANGE)
            {
                EnableButtons();
                HandleConflictWarning();
            }
            break;
        }

        case IDC_ASSIGN:
        {
            int orgIndex;
            CPluginMenuItem* item = GetSelectedItem(&orgIndex);
            WORD hotKey = GetHotKey();
            // remove redundancies
            int i;
            for (i = 0; i < Plugin->MenuItems.Count; i++)
                if (HOTKEY_GET(HotKeys[i]) == hotKey)
                    HotKeys[i] = 0;
            HotKeys[orgIndex] = (HotKeys[orgIndex] & ~HOTKEY_MASK) | HOTKEY_DIRTY; // protect this change from being overridden by the plugin's Connect()
            HotKeys[orgIndex] |= (DWORD)hotKey;
            SendDlgItemMessage(HWindow, IDC_PLUGINKEY, HKM_SETHOTKEY, 0, 0);
            EnableButtons();
            HandleConflictWarning();
            RefreshListView(TRUE);
            return 0;
        }

        case IDC_REMOVE:
        {
            int orgIndex;
            CPluginMenuItem* item = GetSelectedItem(&orgIndex);
            BOOL keyAssigned = ((item != NULL) && (HotKeys[orgIndex] & HOTKEY_MASK) != 0);
            if (keyAssigned)
            {
                HotKeys[orgIndex] = (HotKeys[orgIndex] & ~HOTKEY_MASK) | HOTKEY_DIRTY; // protect this change from being overridden by the plugin's Connect()
                EnableButtons();
                HandleConflictWarning();
                RefreshListView(TRUE);
            }
            return 0;
        }

        case IDC_RESET:
        {
            CSalHeapString buf;
            // plugin metadata is UTF-8 (feature 052) - compose with the UTF-8 template
            if (!buf.Printf(LoadStrU8(IDS_PLUGINRESETKEYS), Plugin->Name))
            {
                TRACE_E(LOW_MEMORY); // nothing is reset without the question
                return 0;
            }
            if (SalMessageBox(HWindow, buf.Text(), LoadStr(IDS_INFOTITLE), MB_OKCANCEL | MB_ICONQUESTION) == IDOK)
            {
                int i;
                for (i = 0; i < Plugin->MenuItems.Count; i++)
                    Plugin->MenuItems[i]->HotKey = 0; // clear hotkeys, the next Connect() will restore them
                Reset = TRUE;
                PostMessage(HWindow, WM_COMMAND, IDCANCEL, 0);
            }
            return 0;
        }
        }
        break;
    }

    case WM_NOTIFY:
    {
        if (wParam == IDL_COMMANDS)
        {
            switch (((LPNMHDR)lParam)->code)
            {
            case LVN_ITEMCHANGED:
            {
                int i;
                for (i = 0; i < ListView_GetItemCount(HListView); i++)
                {
                    CPluginMenuItem* item = GetItem(i);
                    if (item == NULL || item->Type == pmitStartSubmenu)
                    {
                        // clear SELECTION
                        ListView_SetItemState(HListView, i, 0, LVIS_SELECTED);
                    }
                }

                EnableButtons();
                return 0;
            }
            }
        }
        break;
    }
    }
    return CCommonDialog::DialogProc(uMsg, wParam, lParam);
}

//
// ****************************************************************************
// CArchiveUpdateDlg
//

CArchiveUpdateDlg::CArchiveUpdateDlg(HWND hParent, CFileTimeStamps* fileStamps, CFilesWindow* panel)
    : CCommonDialog(HLanguage, IDD_ARCHIVEUPDATE, IDD_ARCHIVEUPDATE, hParent)
{
    FileStamps = fileStamps;
    Panel = panel;
}

void CArchiveUpdateDlg::EnableButtons()
{
    int sel = (int)SendMessage(GetDlgItem(HWindow, IDL_UPDATEDFILES), LB_GETSELCOUNT, 0, 0);

    HWND focus = GetFocus();
    BOOL changeFocus = FALSE;
    if (GetDlgItem(HWindow, IDB_COPYSELTO) == focus && sel == 0)
        changeFocus = TRUE;
    EnableWindow(GetDlgItem(HWindow, IDB_COPYSELTO), sel != 0);
    if (GetDlgItem(HWindow, IDB_IGNORESEL) == focus && sel == 0)
        changeFocus = TRUE;
    EnableWindow(GetDlgItem(HWindow, IDB_IGNORESEL), sel != 0);
    if (changeFocus)
    {
        PostMessage(focus, BM_SETSTYLE, BS_PUSHBUTTON, TRUE);
        focus = GetDlgItem(HWindow, IDOK);
        PostMessage(focus, BM_SETSTYLE, BS_DEFPUSHBUTTON, TRUE);
        SetFocus(focus);
    }
}

INT_PTR
CArchiveUpdateDlg::DialogProc(UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    CALL_STACK_MESSAGE4("CArchiveUpdateDlg::DialogProc(0x%X, 0x%IX, 0x%IX)", uMsg, wParam, lParam);
    switch (uMsg)
    {
    case WM_INITDIALOG:
    {
        SalSetDlgItemTextU8(HWindow, IDT_ARCHIVENAME, FileStamps->GetZIPFile()); // archive path is UTF-8 (feature 010)
        HWND list = GetDlgItem(HWindow, IDL_UPDATEDFILES);
        FileStamps->AddFilesToListBox(list);
        SendMessage(list, LB_SETSEL, TRUE, -1);
        PostMessage(HWindow, WM_COMMAND, MAKELONG(IDL_UPDATEDFILES, LBN_SELCHANGE), (LPARAM)list);
        break;
    }

    case WM_COMMAND:
    {
        switch (LOWORD(wParam))
        {
        case IDL_UPDATEDFILES:
        {
            if (HIWORD(wParam) == LBN_SELCHANGE)
            {
                EnableButtons();
            }
            break;
        }

        case IDCANCEL:
        {
            if (SendMessage(GetDlgItem(HWindow, IDL_UPDATEDFILES), LB_GETCOUNT, 0, 0) != 0)
            { // only if there are some files in the listbox
                if (SalMessageBox(HWindow, LoadStr(IDS_ARCREALLYIGNOREALL), LoadStr(IDS_QUESTION),
                                  MB_YESNO | MSGBOXEX_ESCAPEENABLED | MB_ICONQUESTION | MB_DEFBUTTON2) != IDYES)
                {
                    return 0; // cancel of cancel
                }
            }
            break;
        }

        case IDB_COPYSELTO:
        {
            HWND list = GetDlgItem(HWindow, IDL_UPDATEDFILES);
            int selCount = (int)SendMessage(list, LB_GETSELCOUNT, 0, 0);
            if (selCount > 0)
            {
                int* indexes = new int[selCount];
                if (indexes != NULL)
                {
                    SendMessage(list, LB_GETSELITEMS, selCount, (LPARAM)indexes);
                    IntSort(indexes, 0, selCount - 1); // indexes may not be sorted, so sort them just in case

                    // feature 097: the archive's folder may be longer than MAX_PATH (was strcpy into
                    // char[MAX_PATH]); feature 524: the folder picker starts in it at any length (it
                    // took a start folder of less than MAX_PATH bytes only)
                    CSalPathBuf path;
                    const char* initPath = NULL;
                    const char* zipFile = FileStamps->GetZIPFile();
                    const char* nameStart = strrchr(zipFile, '\\');
                    if (nameStart != NULL &&
                        path.Set(zipFile, (int)(nameStart - zipFile + (nameStart - zipFile <= 2 ? 1 : 0)))) // "C:\" keeps its backslash
                    {
                        initPath = path.Get();
                    }
                    if (Panel->CheckPath(TRUE, initPath) != ERROR_SUCCESS)
                        initPath = NULL;

                    // let the selected files be copied
                    FileStamps->CopyFilesTo(HWindow, indexes, selCount, initPath);

                    delete indexes;
                }
                else
                    TRACE_E(LOW_MEMORY);
            }
            return 0;
        }

        case IDB_IGNORESEL:
        {
            HWND list = GetDlgItem(HWindow, IDL_UPDATEDFILES);
            int selCount = (int)SendMessage(list, LB_GETSELCOUNT, 0, 0);
            if (selCount > 0)
            {
                if (SalMessageBox(HWindow, LoadStr(IDS_ARCREALLYIGNORESEL), LoadStr(IDS_QUESTION),
                                  MB_YESNO | MSGBOXEX_ESCAPEENABLED | MB_ICONQUESTION | MB_DEFBUTTON2) == IDYES)
                {
                    int* indexes = new int[selCount];
                    if (indexes != NULL)
                    {
                        SendMessage(list, LB_GETSELITEMS, selCount, (LPARAM)indexes);
                        IntSort(indexes, 0, selCount - 1);     // indexes may not be sorted, so sort them just in case
                        FileStamps->Remove(indexes, selCount); // remove selected files

                        // refill the listbox
                        SendMessage(list, LB_RESETCONTENT, 0, 0);
                        FileStamps->AddFilesToListBox(list);
                        PostMessage(HWindow, WM_COMMAND, MAKELONG(IDL_UPDATEDFILES, LBN_SELCHANGE), (LPARAM)list);

                        if (SendMessage(list, LB_GETCOUNT, 0, 0) == 0) // this was "ignore all"
                        {
                            PostMessage(HWindow, WM_COMMAND, IDCANCEL, 0);
                        }

                        delete indexes;
                    }
                    else
                        TRACE_E(LOW_MEMORY);
                }
            }
            return 0;
        }
        }
        break;
    }
    }
    return CCommonDialog::DialogProc(uMsg, wParam, lParam);
}

//
// ****************************************************************************
// CCfgPageConfirmations
//

// used only to suppress quick search in the tree view
class CMyTreeView : public CWindow
{
public:
    CMyTreeView(HWND hDlg, int ctrlID) : CWindow(hDlg, ctrlID) {}

protected:
    virtual LRESULT WindowProc(UINT uMsg, WPARAM wParam, LPARAM lParam)
    {
        if (uMsg == WM_CHAR)
        {
            PostMessage(GetParent(HWindow), WM_USER_CHAR, wParam, lParam);
            return 0;
        }
        return CWindow::WindowProc(uMsg, wParam, lParam);
    }
};

CCfgPageConfirmations::CCfgPageConfirmations()
    : CCommonPropSheetPage(NULL, HLanguage, IDD_CFGPAGE_CONFIRMATIONS, IDD_CFGPAGE_CONFIRMATIONS, PSP_USETITLE, NULL),
      List(20, 5)
{
    HTreeView = NULL;
    DisableNotification = FALSE;
}

void CCfgPageConfirmations::SetItemChecked(HTREEITEM hTreeItem, BOOL checked)
{
    TVITEM item;
    item.mask = TVIF_HANDLE | TVIF_IMAGE | TVIF_SELECTEDIMAGE;
    item.hItem = hTreeItem;
    item.iImage = checked ? 1 : 0;
    item.iSelectedImage = item.iImage;
    TreeView_SetItem(HTreeView, &item);
}

//BOOL
//CCfgPageConfirmations::GetItemChecked(HTREEITEM hTreeItem)
//{
//  TVITEM item;
//  item.mask = TVIF_HANDLE | TVIF_IMAGE;
//  item.hItem = hTreeItem;
//  TreeView_GetItem(HTreeView, &item);
//  return item.iImage = 1;
//}

void CCfgPageConfirmations::Transfer(CTransferInfo& ti)
{
    DisableNotification = TRUE;
    int i;
    for (i = 0; i < List.Count; i++)
    {
        CConfirmationItem* cnfrm = &List[i];
        if (ti.Type == ttDataToWindow)
        {
            cnfrm->Checked = *cnfrm->Variable;
            SetItemChecked(cnfrm->HTreeItem, cnfrm->Checked);
        }
        else
        {
            *cnfrm->Variable = cnfrm->Checked;
        }
    }
    DisableNotification = FALSE;
}

HTREEITEM
CCfgPageConfirmations::AddItem(HTREEITEM hParent, int iImage, int textResID, int* value)
{
    TVINSERTSTRUCT tvis;
    tvis.hParent = hParent;
    tvis.hInsertAfter = TVI_LAST;
    tvis.item.mask = TVIF_TEXT | TVIF_STATE; // | TVIF_PARAM;
    tvis.item.state = 0;
    if (iImage != -1)
    {
        tvis.item.mask |= TVIF_IMAGE | TVIF_SELECTEDIMAGE;
        tvis.item.iImage = iImage;
        tvis.item.iSelectedImage = iImage;
        tvis.item.state |= TVIS_EXPANDED;
    }

    tvis.item.pszText = LoadStr(textResID);
    tvis.item.stateMask = tvis.item.state;

    HTREEITEM ret = TreeView_InsertItem(HTreeView, &tvis);
    if (iImage == -1)
    {
        CConfirmationItem item;
        item.HTreeItem = ret;
        item.Variable = value;
        item.Checked = 0;
        List.Add(item); // put the leaf handles into an array for easy access
    }
    return ret;
}

void CCfgPageConfirmations::InitTree()
{
    // Confirm On
    HConfirmOn = AddItem(NULL, 2, IDS_CNFRM_CONFIRMON, NULL);
    HTREEITEM hFirst = AddItem(HConfirmOn, -1, IDS_CNFRM_FILEDIRDEL, &Configuration.CnfrmFileDirDel);
    AddItem(HConfirmOn, -1, IDS_CNFRM_NEDIRDEL, &Configuration.CnfrmNEDirDel);
    AddItem(HConfirmOn, -1, IDS_CNFRM_FILEOVER, &Configuration.CnfrmFileOver);
    AddItem(HConfirmOn, -1, IDS_CNFRM_SHFILEDEL, &Configuration.CnfrmSHFileDel);
    AddItem(HConfirmOn, -1, IDS_CNFRM_SHDIRDEL, &Configuration.CnfrmSHDirDel);
    AddItem(HConfirmOn, -1, IDS_CNFRM_SHFILEOVER, &Configuration.CnfrmSHFileOver);
    AddItem(HConfirmOn, -1, IDS_CNFRM_DIRALREADYEXISTS, &Configuration.CnfrmDirOver);
    AddItem(HConfirmOn, -1, IDS_CNFRM_NTFSPRESS, &Configuration.CnfrmNTFSPress);
    AddItem(HConfirmOn, -1, IDS_CNFRM_NTFSCRYPT, &Configuration.CnfrmNTFSCrypt);
    AddItem(HConfirmOn, -1, IDS_CNFRM_DAD, &Configuration.CnfrmDragDrop);
    AddItem(HConfirmOn, -1, IDS_CNFRM_UMDIFFDLG, &Configuration.CnfrmShowNamesToCompare);
    AddItem(HConfirmOn, -1, IDS_CNFRM_DSTIGNORED, &Configuration.CnfrmDSTShiftsIgnored);
    AddItem(HConfirmOn, -1, IDS_CNFRM_DSTCANIGN, &Configuration.CnfrmDSTShiftsOccured);

    // Show message
    HShowMessage = AddItem(NULL, 3, IDS_CNFRM_SHOWMESSAGE, NULL);
    AddItem(HShowMessage, -1, IDS_CNFRM_CLOSEARCHIVE, &Configuration.CnfrmCloseArchive);
    AddItem(HShowMessage, -1, IDS_CNFRM_CLOSEFIND, &Configuration.CnfrmCloseFind);
    AddItem(HShowMessage, -1, IDS_CNFRM_STOPFIND, &Configuration.CnfrmStopFind);
    AddItem(HShowMessage, -1, IDS_CNFRM_CREATEPATH, &Configuration.CnfrmCreatePath);
    AddItem(HShowMessage, -1, IDS_CNFRM_ALWAYSONTOP, &Configuration.CnfrmAlwaysOnTop);
    AddItem(HShowMessage, -1, IDS_CNFRM_ONSALCLOSE, &Configuration.CnfrmOnSalClose);
    AddItem(HShowMessage, -1, IDS_CNFRM_ONSENDEMAIL, &Configuration.CnfrmSendEmail);
    AddItem(HShowMessage, -1, IDS_CNFRM_ONADDTOARCHIVE, &Configuration.CnfrmAddToArchive);
    AddItem(HShowMessage, -1, IDS_CNFRM_ONCREATEDIR, &Configuration.CnfrmCreateDir);
    AddItem(HShowMessage, -1, IDS_CNFRM_COPYMOVEOPTNS, &Configuration.CnfrmCopyMoveOptionsNS);

    // select the first usable item
    TreeView_Select(HTreeView, hFirst, TVGN_CARET);
}

HIMAGELIST
CCfgPageConfirmations::CreateImageList()
{
    int iconSize = IconSizes[ICONSIZE_16];
    HIMAGELIST hIL = CreateCheckboxImagelist(iconSize);

    HICON hIcon;
    LoadIconWithScaleDown(NULL, (PCWSTR)IDI_EXCLAMATION, iconSize, iconSize, &hIcon);
    ImageList_AddIcon(hIL, hIcon);
    DestroyIcon(hIcon);

    LoadIconWithScaleDown(NULL, (PCWSTR)IDI_QUESTION, iconSize, iconSize, &hIcon);
    ImageList_AddIcon(hIL, hIcon);
    DestroyIcon(hIcon);

    return hIL;
}

int CCfgPageConfirmations::FindInList(HTREEITEM hTreeItem)
{
    int i;
    for (i = 0; i < List.Count; i++)
    {
        if (List[i].HTreeItem == hTreeItem)
            return i;
    }
    return -1;
}

void CCfgPageConfirmations::ChangeSelected()
{
    HTREEITEM hSelected = TreeView_GetSelection(HTreeView);
    if (hSelected != NULL)
    {
        int index = FindInList(hSelected);
        if (index != -1)
        {
            List[index].Checked = !List[index].Checked;
            SetItemChecked(hSelected, List[index].Checked);
        }
    }
}

INT_PTR
CCfgPageConfirmations::DialogProc(UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    switch (uMsg)
    {
    case WM_INITDIALOG:
    {
        CMyTreeView* treeView = new CMyTreeView(HWindow, IDC_CNFRM_TREE);
        HTreeView = treeView->HWindow;

        // DWORD style = GetWindowLongPtr(HTreeView, GWL_STYLE);
        // style |= TVS_CHECKBOXES;
        // SetWindowLongPtr(HTreeView, GWL_STYLE, style);

        HImageList = CreateImageList();
        TreeView_SetImageList(HTreeView, HImageList, TVSIL_NORMAL);
        InitTree();

        // dialog elements should stretch with the dialog size, set split controls
        ElasticVerticalLayout(1, IDC_CNFRM_TREE);

        break;
    }

    case WM_DESTROY:
    {
        // according to MSDN, TreeView does not destroy the image list, but the W2K checked build complains
        // during the following ImageList_Destroy call, so remove the image list just to be safe
        if (HTreeView != NULL)
            TreeView_SetImageList(HTreeView, NULL, TVSIL_NORMAL);
        if (HImageList != NULL)
        {
            ImageList_Destroy(HImageList);
            HImageList = NULL;
        }
        break;
    }

    // space on the item
    case WM_USER_CHAR:
    {
        if (wParam == ' ')
            ChangeSelected();
        break;
    }

    case WM_NOTIFY:
    {
        if (DisableNotification)
            break;

        if (wParam == IDC_CNFRM_TREE)
        {
            LPNMHDR nmh = (LPNMHDR)lParam;
            switch (nmh->code)
            {
            // mouse click on an unselected item -> toggle checkbox
            case TVN_SELCHANGED:
            {
                LPNMTREEVIEW pnmtv = (LPNMTREEVIEW)lParam;
                if (pnmtv->action == TVC_BYMOUSE)
                    ChangeSelected();
                break;
            }

            // mouse click on a selected item -> toggle checkbox
            case NM_CLICK:
            case NM_DBLCLK:
            {
                HTREEITEM hSelected = TreeView_GetSelection(HTreeView);
                if (hSelected != NULL)
                {
                    DWORD pos = GetMessagePos();
                    TVHITTESTINFO hti;
                    hti.pt.x = GET_X_LPARAM(pos);
                    hti.pt.y = GET_Y_LPARAM(pos);
                    ScreenToClient(HTreeView, &hti.pt);
                    HTREEITEM hHit = TreeView_HitTest(HTreeView, &hti);
                    if (hHit == hSelected && (hti.flags & TVHT_ONITEM) != 0)
                        ChangeSelected();
                }
                break;
            }
            }
        }
        break;
    }
    }
    return CCommonPropSheetPage::DialogProc(uMsg, wParam, lParam);
}

//
// ****************************************************************************
// CCfgPageDrives
//

CCfgPageDrives::CCfgPageDrives(BOOL focusIfPathIsInaccessibleGoTo)
    : CCommonPropSheetPage(NULL, HLanguage, IDD_CFGPAGE_DRIVES, IDD_CFGPAGE_DRIVES, PSP_USETITLE, NULL)
{
    IfPathIsInaccessibleGoToChanged = FALSE;
    FocusIfPathIsInaccessibleGoTo = focusIfPathIsInaccessibleGoTo;
}

void CCfgPageDrives::Validate(CTransferInfo& ti)
{
    // feature 251: an edited path that does not fit is refused, never stored cut; feature 524: a path
    // of any length Windows takes (the field holds SAL_MAX_PATH_W - 1 units; was MAX_PATH bytes)
    if (IfPathIsInaccessibleGoToChanged)
        DlgItemTextFitsU8(HWindow, IDE_DRVSPEC_ONERRGOTO, &ti, SAL_MAX_PATH_UTF8);
}

void CCfgPageDrives::Transfer(CTransferInfo& ti)
{
    ti.CheckBox(IDC_DRVSPEC_FLOPPYMON, Configuration.DrvSpecFloppyMon);
    ti.CheckBox(IDC_DRVSPEC_FLOPPYSIMPLE, Configuration.DrvSpecFloppySimple);
    ti.CheckBox(IDC_DRVSPEC_REMOVABLEMON, Configuration.DrvSpecRemovableMon);
    ti.CheckBox(IDC_DRVSPEC_REMOVABLESIMPLE, Configuration.DrvSpecRemovableSimple);
    ti.CheckBox(IDC_DRVSPEC_FIXEDMON, Configuration.DrvSpecFixedMon);
    ti.CheckBox(IDC_DRVSPEC_FIXEDSIMPLE, Configuration.DrvSpecFixedSimple);
    ti.CheckBox(IDC_DRVSPEC_CDROMMON, Configuration.DrvSpecCDROMMon);
    ti.CheckBox(IDC_DRVSPEC_CDROMSIMPLE, Configuration.DrvSpecCDROMSimple);
    ti.CheckBox(IDC_DRVSPEC_REMOTEMON, Configuration.DrvSpecRemoteMon);
    ti.CheckBox(IDC_DRVSPEC_REMOTESIMPLE, Configuration.DrvSpecRemoteSimple);
    ti.CheckBox(IDC_DRVSPEC_REMOTEACT, Configuration.DrvSpecRemoteDoNotRefreshOnAct);
    // feature 524: the rescue path whole (Documents or a configured path; were MAX_PATH bytes)
    CSalMaxPathBuffer pathBuf, newPathBuf;
    char* path = pathBuf.Get();
    char* newPath = newPathBuf.Get();
    if (path == NULL || newPath == NULL)
    {
        if (ti.Type != ttDataToWindow && IfPathIsInaccessibleGoToChanged)
            ti.ErrorOn(IDE_DRVSPEC_ONERRGOTO); // not stored: low memory (never a cut or empty value)
        return;
    }
    if (ti.Type == ttDataToWindow)
    {
        GetIfPathIsInaccessibleGoTo(path, pathBuf.Size());
        ti.EditLine(IDE_DRVSPEC_ONERRGOTO, path, pathBuf.Size());
        // EditLine limits the field to the buffer's bytes as units: a path as Windows counts it
        SendDlgItemMessageW(HWindow, IDE_DRVSPEC_ONERRGOTO, EM_LIMITTEXT, SAL_MAX_PATH_W - 1, 0);
        IfPathIsInaccessibleGoToChanged = FALSE;
    }
    else
    {
        if (IfPathIsInaccessibleGoToChanged) // change only if the user actually edited the path
        {
            ti.EditLine(IDE_DRVSPEC_ONERRGOTO, newPath, newPathBuf.Size());
            GetIfPathIsInaccessibleGoTo(path, pathBuf.Size(), TRUE);
            if (SalPathEqualOrdinalCI(path, newPath)) // user wants to go to My Documents
            {
                Configuration.IfPathIsInaccessibleGoToIsMyDocs = TRUE;
                Configuration.IfPathIsInaccessibleGoTo[0] = 0;
            }
            else
            {
                Configuration.IfPathIsInaccessibleGoToIsMyDocs = FALSE;
                lstrcpyn(Configuration.IfPathIsInaccessibleGoTo, newPath, SAL_MAX_PATH_UTF8); // fits: Validate
            }
        }
    }
}

INT_PTR
CCfgPageDrives::DialogProc(UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    switch (uMsg)
    {
    case WM_PAINT:
    {
        // Horrible mess - I need a message that arrives
        // after WM_INITDIALOG so we can set the focus
        // hopefully this will survive until the next Salamander version :-)
        if (FocusIfPathIsInaccessibleGoTo)
        {
            SendMessage(HWindow, WM_NEXTDLGCTL, (WPARAM)GetDlgItem(HWindow, IDE_DRVSPEC_ONERRGOTO), TRUE);
            FocusIfPathIsInaccessibleGoTo = FALSE;
        }
        break;
    }

    case WM_COMMAND:
    {
        if (LOWORD(wParam) == IDB_BROWSECOMMAND)
        {
            if (!DlgItemTextFitsU8(HWindow, IDE_DRVSPEC_ONERRGOTO, NULL, SAL_MAX_PATH_UTF8)) // feature 251: never browse from a cut path
                return 0;
            // feature 524: the path whole, the picked folder at any length (were MAX_PATH bytes)
            CSalMaxPathBuffer pathBuf;
            char* path = pathBuf.Get();
            if (path == NULL)
                return 0;
            SalGetDlgItemTextU8(HWindow, IDE_DRVSPEC_ONERRGOTO, path, pathBuf.Size()); // path is UTF-8 (feature 010)
            if (GetTargetDirectory(HWindow, HWindow, LoadStrU8(IDS_BROWSEONERRGOTOTITLE),
                                   LoadStrU8(IDS_BROWSEONERRGOTOTEXT), path, FALSE, path, pathBuf.Size()))
            {
                SalSetDlgItemTextU8(HWindow, IDE_DRVSPEC_ONERRGOTO, path);
            }
        }
        if (HIWORD(wParam) == EN_CHANGE && LOWORD(wParam) == IDE_DRVSPEC_ONERRGOTO)
            IfPathIsInaccessibleGoToChanged = TRUE;
        break;
    }
    }
    return CCommonPropSheetPage::DialogProc(uMsg, wParam, lParam);
}

//
// ****************************************************************************
// CCfgPageViewEdit
//

CCfgPageViewEdit::CCfgPageViewEdit()
    : CCommonPropSheetPage(NULL, HLanguage, IDD_CFGPAGE_VIEWEDIT /*, empty page has no help */, PSP_USETITLE, NULL)
{
}

//
// ****************************************************************************
// CCfgPageViewers
//

CCfgPageViewers::CCfgPageViewers(BOOL alternative)
    : CCommonPropSheetPage(alternative ? LoadStr(IDS_ALTVIEWERS) : NULL, HLanguage,
                           IDD_CFGPAGE_VIEWERS, IDD_CFGPAGE_VIEWERS, PSP_USETITLE, NULL),
      ViewerMasks(10, 5)
{
    Alternative = alternative;
    SourceViewerMasks = Alternative ? MainWindow->AltViewerMasks : MainWindow->ViewerMasks;
    ViewerMasks.Load(*SourceViewerMasks);
    DisableNotification = FALSE;
    EditLB = NULL;
}

void CCfgPageViewers::Transfer(CTransferInfo& ti)
{
    CALL_STACK_MESSAGE1("CCfgPageViewers::Transfer()");
    if (ti.Type == ttDataToWindow)
    {
        Dirty = FALSE;
        // populate the combo box with viewers
        HWND hCombo = GetDlgItem(HWindow, IDC_VIEW_TYPE);
        SalComboAddStringU8(hCombo, LoadStr(IDS_VIEWER_EXTERNAL)); // localized text is UTF-8 (feature 010)
        SalComboAddStringU8(hCombo, LoadStr(IDS_VIEWER_INTERNAL));
        int count = 0;
        int index;
        while ((index = Plugins.GetViewerIndex(count++)) != -1) // while "file viewer" plug-ins exist
        {
            CPluginData* p = Plugins.Get(index);
            if (p != NULL)
            {
                char buf[MAX_PATH];
                p->GetDisplayName(buf, MAX_PATH);
                SalComboAddStringU8(hCombo, buf);
            }
            else
                TRACE_E("Unexpected situation in CCfgPageViewers::Transfer().");
        }

        // populate the list of viewers
        int i;
        for (i = 0; i < ViewerMasks.Count; i++)
            EditLB->AddItem((INT_PTR)ViewerMasks[i]);
        DisableNotification = TRUE;
        EditLB->SetCurSel(0);
        DisableNotification = FALSE;
        LoadControls();
        EnableControls();
    }
    else
    {
        MainWindow->EnterViewerMasksCS();
        SourceViewerMasks->Load(ViewerMasks);
        MainWindow->LeaveViewerMasksCS();
    }
}

// feature 251: the first of a viewer's / editor's Command, Arguments and Initial directory that
// does not fit the buffer they are loaded and run with (MAX_PATH; the item holds the whole typed
// text), 0 when all fit
static int ViewEditTooLongField(const char* command, const char* arguments, const char* initDir)
{
    return !SalU8TextFits(command, MAX_PATH)     ? IDE_COMMAND
           : !SalU8TextFits(arguments, MAX_PATH) ? IDE_ARGUMENTS
           : !SalU8TextFits(initDir, MAX_PATH)   ? IDE_INITDIR
                                                 : 0;
}

// refuses such an item: the item selected, the message, the field marked
static BOOL ViewEditRefuseTooLong(HWND page, CEditListBox* editLB, int index, CTransferInfo& ti, int tooLongID)
{
    if (tooLongID == 0)
        return FALSE;
    editLB->SetCurSel(index);
    SalMessageBox(page, LoadStr(IDS_TOOLONGPATH), LoadStr(IDS_ERRORTITLE), MB_OK | MB_ICONEXCLAMATION);
    ti.ErrorOn(tooLongID);
    return TRUE;
}

void CCfgPageViewers::Validate(CTransferInfo& ti)
{
    CALL_STACK_MESSAGE1("CCfgPageViewers::Validate()");
    if (Dirty)
    {
        int i;
        for (i = 0; i < ViewerMasks.Count; i++)
        {
            if (ViewEditRefuseTooLong(HWindow, EditLB, i, ti, ViewEditTooLongField(ViewerMasks[i]->Command, ViewerMasks[i]->Arguments, ViewerMasks[i]->InitDir)))
                return; // feature 251
            CMaskGroup masks(ViewerMasks[i]->Masks->GetMasksString());
            int errorPos1, errorPos2;
            const char* forbiddenChar = strchr(masks.GetMasksString(), '|');
            if (forbiddenChar != NULL || !masks.PrepareMasks(errorPos1))
            {
                if (forbiddenChar != NULL)
                    errorPos1 = (int)(forbiddenChar - masks.GetMasksString());
                EditLB->SetCurSel(i);
                SalMessageBox(HWindow, LoadStr(IDS_INCORRECTSYNTAX), LoadStr(IDS_ERRORTITLE),
                              MB_OK | MB_ICONEXCLAMATION);
                ti.ErrorOn(IDL_FILEMASKS);
                PostMessage(HWindow, WM_USER_EDIT, errorPos1, errorPos1 + 1);
                return;
            }

            CViewerMasksItem* item = ViewerMasks[i];
            if (item->ViewerType == VIEWER_EXTERNAL)
            {
                if (!ValidateCommandFile(HWindow, item->Command, errorPos1, errorPos2))
                {
                    EditLB->SetCurSel(i);
                    ti.ErrorOn(IDE_COMMAND);
                    PostMessage(GetDlgItem(HWindow, IDE_COMMAND), EM_SETSEL,
                                errorPos1, errorPos2);
                    return;
                }
                if (!ValidateArguments(HWindow, item->Arguments, errorPos1, errorPos2))
                {
                    EditLB->SetCurSel(i);
                    ti.ErrorOn(IDE_ARGUMENTS);
                    PostMessage(GetDlgItem(HWindow, IDE_ARGUMENTS), EM_SETSEL,
                                errorPos1, errorPos2);
                    return;
                }
                if (!ValidateInitDir(HWindow, item->InitDir, errorPos1, errorPos2))
                {
                    EditLB->SetCurSel(i);
                    ti.ErrorOn(IDE_INITDIR);
                    PostMessage(GetDlgItem(HWindow, IDE_INITDIR), EM_SETSEL,
                                errorPos1, errorPos2);
                    return;
                }
            }
        }
    }
}

void CCfgPageViewers::LoadControls()
{
    CALL_STACK_MESSAGE1("CCfgPageViewers::LoadControls()");
    INT_PTR itemID;
    EditLB->GetCurSelItemID(itemID);
    BOOL empty = FALSE;
    if (itemID == -1)
        empty = TRUE;

    CViewerMasksItem* item = NULL;
    if (!empty)
        item = (CViewerMasksItem*)itemID;
    DisableNotification = TRUE;

    int type = item == NULL ? 2 : item->ViewerType;
    int cmbSel = -1;
    switch (type)
    {
    case VIEWER_EXTERNAL:
        cmbSel = 0;
        break;
    case VIEWER_INTERNAL:
        cmbSel = 1;
        break;

    default:
    {
        if (type < 0)
        {
            cmbSel = Plugins.GetViewerCount(-type - 1);
            if (cmbSel != -1)
                cmbSel += 2;
        }
    }
    }
    SendDlgItemMessage(HWindow, IDC_VIEW_TYPE, CB_SETCURSEL, cmbSel, 0);
    SendMessage(GetDlgItem(HWindow, IDE_COMMAND), EM_LIMITTEXT, MAX_PATH - 1, 0);
    SendMessage(GetDlgItem(HWindow, IDE_ARGUMENTS), EM_LIMITTEXT, MAX_PATH - 1, 0);
    SendMessage(GetDlgItem(HWindow, IDE_INITDIR), EM_LIMITTEXT, MAX_PATH - 1, 0);
    // feature 005: command/arguments/init-dir carry UTF-8 paths
    SalSetDlgItemTextU8(HWindow, IDE_COMMAND, empty ? "" : item->Command);
    SalSetDlgItemTextU8(HWindow, IDE_ARGUMENTS, empty ? "" : item->Arguments);
    SendMessage(GetDlgItem(HWindow, IDE_ARGUMENTS), EM_SETSEL, 0, -1); // so the browse overwrites the content
    SalSetDlgItemTextU8(HWindow, IDE_INITDIR, empty ? "" : item->InitDir);
    SendMessage(GetDlgItem(HWindow, IDE_INITDIR), EM_SETSEL, 0, -1); // so the browse overwrites the content
    DisableNotification = FALSE;
}

void CCfgPageViewers::StoreControls()
{
    CALL_STACK_MESSAGE1("CCfgPageViewers::StoreControls()");
    int index;
    EditLB->GetCurSel(index);
    if (!DisableNotification && index >= 0 && index < EditLB->GetCount())
    {
        Dirty = TRUE;
        CViewerMasksItem* item = ViewerMasks[index];

        // feature 005: read UTF-8 paths back from the Unicode controls; feature 251: whole - a
        // text that does not fit is refused by Validate, never stored cut
        char* command = SalGetWindowTextU8Alloc(GetDlgItem(HWindow, IDE_COMMAND));
        char* arguments = SalGetWindowTextU8Alloc(GetDlgItem(HWindow, IDE_ARGUMENTS));
        char* initdir = SalGetWindowTextU8Alloc(GetDlgItem(HWindow, IDE_INITDIR));
        if (command != NULL && arguments != NULL && initdir != NULL)
            item->Set(item->Masks->GetMasksString(), command, arguments, initdir);
        else
            TRACE_E(LOW_MEMORY);
        free(command);
        free(arguments);
        free(initdir);

        int cmbSel = (int)SendDlgItemMessage(HWindow, IDC_VIEW_TYPE, CB_GETCURSEL, 0, 0);
        int type;
        switch (cmbSel)
        {
        case 0:
            type = VIEWER_EXTERNAL;
            break;
        case 1:
            type = VIEWER_INTERNAL;
            break;

        default:
        {
            type = Plugins.GetViewerIndex(cmbSel - 2);
            if (type != -1)
                type = -type - 1;
            else
            {
                TRACE_E("Unexpected situation in CCfgPageViewers::StoreControls().");
                type = VIEWER_INTERNAL;
            }
            break;
        }
        }
        item->ViewerType = type;
    }
}

void CCfgPageViewers::EnableControls()
{
    CALL_STACK_MESSAGE1("CCfgPageViewers::EnableControls()");
    BOOL validItem = TRUE;
    INT_PTR itemID;
    EditLB->GetCurSelItemID(itemID);
    if (itemID == -1)
        validItem = FALSE;

    EnableWindow(GetDlgItem(HWindow, IDC_VIEW_TYPE), validItem);

    int type = (int)SendDlgItemMessage(HWindow, IDC_VIEW_TYPE, CB_GETCURSEL, 0, 0);
    BOOL external = (type == VIEWER_EXTERNAL);
    EnableWindow(GetDlgItem(HWindow, IDE_COMMAND), validItem & external);
    EnableWindow(GetDlgItem(HWindow, IDE_ARGUMENTS), validItem & external);
    EnableWindow(GetDlgItem(HWindow, IDE_INITDIR), validItem & external);

    EnableWindow(GetDlgItem(HWindow, IDB_BROWSECOMMAND), validItem & external);
    EnableWindow(GetDlgItem(HWindow, IDB_BROWSEARGUMENTS), validItem & external);
    EnableWindow(GetDlgItem(HWindow, IDB_BROWSEINITDIR), validItem & external);
}

INT_PTR
CCfgPageViewers::DialogProc(UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    CALL_STACK_MESSAGE4("CCfgPageViewers::DialogProc(0x%X, 0x%IX, 0x%IX)", uMsg, wParam, lParam);

    switch (uMsg)
    {
    case WM_INITDIALOG:
    {
        EditLB = new CEditListBox(HWindow, IDL_FILEMASKS);
        if (EditLB == NULL)
            TRACE_E(LOW_MEMORY);
        else
        {
            EditLB->MakeHeader(IDS_MASKSHDR);
            EditLB->EnableDrag(::GetParent(HWindow));
        }
        ChangeToArrowButton(HWindow, IDB_BROWSECOMMAND);
        ChangeToArrowButton(HWindow, IDB_BROWSEARGUMENTS);
        ChangeToArrowButton(HWindow, IDB_BROWSEINITDIR);

        // dialog elements should stretch with the dialog size, set split controls
        ElasticVerticalLayout(1, IDL_FILEMASKS);

        break;
    }

    case WM_USER_EDIT:
    {
        SetFocus(GetDlgItem(HWindow, IDL_FILEMASKS));
        EditLB->OnBeginEdit((int)wParam, (int)lParam);
        return 0;
    }

    case WM_COMMAND:
    {
        if (HIWORD(wParam) == EN_CHANGE || (LOWORD(wParam) == IDC_VIEW_TYPE && HIWORD(wParam) == CBN_SELCHANGE))
        {
            EnableControls();
            StoreControls();
        }

        if (LOWORD(wParam) == IDL_FILEMASKS && HIWORD(wParam) == LBN_SELCHANGE)
        {
            EditLB->OnSelChanged();
            LoadControls();
            EnableControls();
        }

        switch (LOWORD(wParam))
        {
        case IDB_BROWSECOMMAND:
        {
            TrackExecuteMenu(HWindow, IDB_BROWSECOMMAND, IDE_COMMAND, FALSE,
                             CommandExecutes, IDS_EXEFILTER);
            return 0;
        }

        case IDB_BROWSEARGUMENTS:
        {
            TrackExecuteMenu(HWindow, IDB_BROWSEARGUMENTS, IDE_ARGUMENTS, FALSE,
                             ArgumentsExecutes);
            return 0;
        }

        case IDB_BROWSEINITDIR:
        {
            TrackExecuteMenu(HWindow, IDB_BROWSEINITDIR, IDE_INITDIR, FALSE,
                             InitDirExecutes);
            return 0;
        }
        }
        break;
    }

    case WM_NOTIFY:
    {
        /*
      LRESULT result;
      if (EditLB->OnWMNotify(lParam, result)) 
      {
        SetWindowLongPtr(HWindow, DWLP_MSGRESULT, result);
        return 0;
      }
*/
        NMHDR* nmhdr = (NMHDR*)lParam;
        switch (nmhdr->idFrom)
        {
        case IDL_FILEMASKS:
        {
            switch (nmhdr->code)
            {
            case EDTLBN_GETDISPINFO:
            {
                EDTLB_DISPINFO* dispInfo = (EDTLB_DISPINFO*)lParam;
                if (dispInfo->ToDo == edtlbGetData)
                {
                    // feature 524: whole when it fits the list's buffer, else cut at a whole letter for
                    // display and the in-place edit opens empty (469) - lstrcpyn cut it mid-letter
                    dispInfo->Cut = !SalElbDisplayCopyU8(dispInfo->Buffer, dispInfo->BufferLen + 1, ((CViewerMasksItem*)dispInfo->ItemID)->Masks->GetMasksString());
                    SetWindowLongPtr(HWindow, DWLP_MSGRESULT, FALSE);
                    return TRUE;
                }
                else
                {
                    Dirty = TRUE;
                    CViewerMasksItem* item;
                    if (dispInfo->ItemID == -1)
                    {
                        item = new CViewerMasksItem();
                        if (item == NULL)
                        {
                            TRACE_E(LOW_MEMORY);
                            SetWindowLongPtr(HWindow, DWLP_MSGRESULT, TRUE);
                            return TRUE;
                        }
                        ViewerMasks.Add(item);
                        item->Set(dispInfo->Buffer, item->Command, item->Arguments, item->InitDir);
                        EditLB->SetItemData((INT_PTR)item);
                    }
                    else
                    {
                        item = (CViewerMasksItem*)dispInfo->ItemID;
                        item->Set(dispInfo->Buffer, item->Command, item->Arguments, item->InitDir);
                    }

                    LoadControls();
                    EnableControls();
                    SetWindowLongPtr(HWindow, DWLP_MSGRESULT, TRUE);
                    return TRUE;
                }
                break;
            }
                /*
            case EDTLBN_MOVEITEM:
            {
              EDTLB_DISPINFO *dispInfo = (EDTLB_DISPINFO *)lParam;
              int index;
              EditLB->GetCurSel(index);
              int srcIndex = index;
              int dstIndex = index + (dispInfo->Up ? -1 : 1);

              char buf[sizeof(CViewerMasksItem)];
              memcpy(buf, ViewerMasks[srcIndex], sizeof(CViewerMasksItem));
              memcpy(ViewerMasks[srcIndex], ViewerMasks[dstIndex], sizeof(CViewerMasksItem));
              memcpy(ViewerMasks[dstIndex], buf, sizeof(CViewerMasksItem));

              SetWindowLongPtr(HWindow, DWLP_MSGRESULT, FALSE);  // allow swapping
              return TRUE;
            }
*/
            case EDTLBN_MOVEITEM2:
            {
                EDTLB_DISPINFO* dispInfo = (EDTLB_DISPINFO*)lParam;
                int index;
                EditLB->GetCurSel(index);
                int srcIndex = index;
                int dstIndex = dispInfo->NewIndex;

                char buf[sizeof(CViewerMasksItem)];
                memcpy(buf, ViewerMasks[srcIndex], sizeof(CViewerMasksItem));
                if (srcIndex < dstIndex)
                {
                    int i;
                    for (i = srcIndex; i < dstIndex; i++)
                        memcpy(ViewerMasks[i], ViewerMasks[i + 1], sizeof(CViewerMasksItem));
                }
                else
                {
                    int i;
                    for (i = srcIndex; i > dstIndex; i--)
                        memcpy(ViewerMasks[i], ViewerMasks[i - 1], sizeof(CViewerMasksItem));
                }
                memcpy(ViewerMasks[dstIndex], buf, sizeof(CViewerMasksItem));

                SetWindowLongPtr(HWindow, DWLP_MSGRESULT, FALSE); // allow change
                return TRUE;
            }

            case EDTLBN_DELETEITEM:
            {
                int index;
                EditLB->GetCurSel(index);
                ViewerMasks.Delete(index);
                SetWindowLongPtr(HWindow, DWLP_MSGRESULT, FALSE); // allow deletion
                return TRUE;
            }
            }
            break;
        }
        }
        break;
    }

    case WM_DRAWITEM:
    {
        int idCtrl = (int)wParam;
        if (idCtrl == IDL_FILEMASKS)
        {
            EditLB->OnDrawItem(lParam);
            return TRUE;
        }
        break;
    }
    }
    return CCommonPropSheetPage::DialogProc(uMsg, wParam, lParam);
}

//
// ****************************************************************************
// CCfgPageEditors
//

CCfgPageEditors::CCfgPageEditors()
    : CCommonPropSheetPage(NULL, HLanguage, IDD_CFGPAGE_EDITORS, IDD_CFGPAGE_EDITORS, PSP_USETITLE, NULL),
      EditorMasks(10, 5)
{
    SourceEditorMasks = MainWindow->EditorMasks;
    EditorMasks.Load(*SourceEditorMasks);
    DisableNotification = FALSE;
    EditLB = NULL;
}

void CCfgPageEditors::Transfer(CTransferInfo& ti)
{
    CALL_STACK_MESSAGE1("CCfgPageEditors::Transfer()");
    if (ti.Type == ttDataToWindow)
    {
        Dirty = FALSE;
        int i;
        for (i = 0; i < EditorMasks.Count; i++)
            EditLB->AddItem((INT_PTR)EditorMasks[i]);
        EditLB->SetCurSel(0);
        LoadControls();
        EnableControls();
    }
    else
    {
        SourceEditorMasks->Load(EditorMasks);
    }
}

void CCfgPageEditors::Validate(CTransferInfo& ti)
{
    CALL_STACK_MESSAGE1("CCfgPageEditors::Validate()");
    if (Dirty)
    {
        int i;
        for (i = 0; i < EditorMasks.Count; i++)
        {
            if (ViewEditRefuseTooLong(HWindow, EditLB, i, ti, ViewEditTooLongField(EditorMasks[i]->Command, EditorMasks[i]->Arguments, EditorMasks[i]->InitDir)))
                return; // feature 251
            CMaskGroup masks(EditorMasks[i]->Masks->GetMasksString());
            int errorPos1, errorPos2;
            if (!masks.PrepareMasks(errorPos1))
            {
                EditLB->SetCurSel(i);
                SalMessageBox(HWindow, LoadStr(IDS_INCORRECTSYNTAX), LoadStr(IDS_ERRORTITLE),
                              MB_OK | MB_ICONEXCLAMATION);
                ti.ErrorOn(IDL_FILEMASKS);
                PostMessage(HWindow, WM_USER_EDIT, errorPos1, errorPos1 + 1);
                return;
            }

            CEditorMasksItem* item = EditorMasks[i];
            if (!ValidateCommandFile(HWindow, item->Command, errorPos1, errorPos2))
            {
                EditLB->SetCurSel(i);
                ti.ErrorOn(IDE_COMMAND);
                PostMessage(GetDlgItem(HWindow, IDE_COMMAND), EM_SETSEL,
                            errorPos1, errorPos2);
                return;
            }
            if (!ValidateArguments(HWindow, item->Arguments, errorPos1, errorPos2))
            {
                EditLB->SetCurSel(i);
                ti.ErrorOn(IDE_ARGUMENTS);
                PostMessage(GetDlgItem(HWindow, IDE_ARGUMENTS), EM_SETSEL,
                            errorPos1, errorPos2);
                return;
            }
            if (!ValidateInitDir(HWindow, item->InitDir, errorPos1, errorPos2))
            {
                EditLB->SetCurSel(i);
                ti.ErrorOn(IDE_INITDIR);
                PostMessage(GetDlgItem(HWindow, IDE_INITDIR), EM_SETSEL,
                            errorPos1, errorPos2);
                return;
            }
        }
    }
}

void CCfgPageEditors::LoadControls()
{
    CALL_STACK_MESSAGE1("CCfgPageEditors::LoadControls()");
    INT_PTR itemID;
    EditLB->GetCurSelItemID(itemID);
    BOOL empty = FALSE;
    if (itemID == -1)
        empty = TRUE;

    CEditorMasksItem* item = NULL;
    if (!empty)
        item = (CEditorMasksItem*)itemID;
    DisableNotification = TRUE;
    SendMessage(GetDlgItem(HWindow, IDE_COMMAND), EM_LIMITTEXT, MAX_PATH - 1, 0);
    SendMessage(GetDlgItem(HWindow, IDE_ARGUMENTS), EM_LIMITTEXT, MAX_PATH - 1, 0);
    SendMessage(GetDlgItem(HWindow, IDE_INITDIR), EM_LIMITTEXT, MAX_PATH - 1, 0);
    // feature 005: command/arguments/init-dir carry UTF-8 paths
    SalSetDlgItemTextU8(HWindow, IDE_COMMAND, empty ? "" : item->Command);
    SalSetDlgItemTextU8(HWindow, IDE_ARGUMENTS, empty ? "" : item->Arguments);
    SendMessage(GetDlgItem(HWindow, IDE_ARGUMENTS), EM_SETSEL, 0, -1); // so the browse overwrites the content
    SalSetDlgItemTextU8(HWindow, IDE_INITDIR, empty ? "" : item->InitDir);
    SendMessage(GetDlgItem(HWindow, IDE_INITDIR), EM_SETSEL, 0, -1); // so the browse overwrites the content
    DisableNotification = FALSE;
}

void CCfgPageEditors::StoreControls()
{
    int index;
    EditLB->GetCurSel(index);
    if (!DisableNotification && index >= 0 && index < EditLB->GetCount())
    {
        Dirty = TRUE;
        CEditorMasksItem* item = EditorMasks[index];

        // feature 005: read UTF-8 paths back from the Unicode controls; feature 251: whole - a
        // text that does not fit is refused by Validate, never stored cut
        char* command = SalGetWindowTextU8Alloc(GetDlgItem(HWindow, IDE_COMMAND));
        char* arguments = SalGetWindowTextU8Alloc(GetDlgItem(HWindow, IDE_ARGUMENTS));
        char* initdir = SalGetWindowTextU8Alloc(GetDlgItem(HWindow, IDE_INITDIR));
        if (command != NULL && arguments != NULL && initdir != NULL)
            item->Set(item->Masks->GetMasksString(), command, arguments, initdir);
        else
            TRACE_E(LOW_MEMORY);
        free(command);
        free(arguments);
        free(initdir);
    }
}

void CCfgPageEditors::EnableControls()
{
    CALL_STACK_MESSAGE1("CCfgPageEditors::EnableControls()");
    BOOL validItem = TRUE;
    INT_PTR itemID;
    EditLB->GetCurSelItemID(itemID);
    if (itemID == -1)
        validItem = FALSE;

    EnableWindow(GetDlgItem(HWindow, IDE_COMMAND), validItem);
    EnableWindow(GetDlgItem(HWindow, IDE_ARGUMENTS), validItem);
    EnableWindow(GetDlgItem(HWindow, IDE_INITDIR), validItem);

    EnableWindow(GetDlgItem(HWindow, IDB_BROWSECOMMAND), validItem);
    EnableWindow(GetDlgItem(HWindow, IDB_BROWSEARGUMENTS), validItem);
    EnableWindow(GetDlgItem(HWindow, IDB_BROWSEINITDIR), validItem);
}

INT_PTR
CCfgPageEditors::DialogProc(UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    CALL_STACK_MESSAGE4("CCfgPageEditors::DialogProc(0x%X, 0x%IX, 0x%IX)", uMsg, wParam, lParam);

    switch (uMsg)
    {
    case WM_INITDIALOG:
    {
        EditLB = new CEditListBox(HWindow, IDL_FILEMASKS);
        if (EditLB == NULL)
            TRACE_E(LOW_MEMORY);
        else
        {
            EditLB->MakeHeader(IDS_MASKSHDR);
            EditLB->EnableDrag(::GetParent(HWindow));
        }
        ChangeToArrowButton(HWindow, IDB_BROWSECOMMAND);
        ChangeToArrowButton(HWindow, IDB_BROWSEARGUMENTS);
        ChangeToArrowButton(HWindow, IDB_BROWSEINITDIR);

        // dialog elements should stretch with the dialog size, set split controls
        ElasticVerticalLayout(1, IDL_FILEMASKS);

        break;
    }

    case WM_USER_EDIT:
    {
        SetFocus(GetDlgItem(HWindow, IDL_FILEMASKS));
        EditLB->OnBeginEdit((int)wParam, (int)lParam);
        return 0;
    }

    case WM_COMMAND:
    {
        if (HIWORD(wParam) == EN_CHANGE || HIWORD(wParam) == BN_CLICKED)
        {
            EnableControls();
            StoreControls();
        }

        if (LOWORD(wParam) == IDL_FILEMASKS && HIWORD(wParam) == LBN_SELCHANGE)
        {
            EditLB->OnSelChanged();
            EnableControls();
            LoadControls();
        }

        switch (LOWORD(wParam))
        {
        case IDB_BROWSECOMMAND:
        {
            TrackExecuteMenu(HWindow, IDB_BROWSECOMMAND, IDE_COMMAND, FALSE,
                             CommandExecutes, IDS_EXEFILTER);
            return 0;
        }

        case IDB_BROWSEARGUMENTS:
        {
            TrackExecuteMenu(HWindow, IDB_BROWSEARGUMENTS, IDE_ARGUMENTS, FALSE,
                             ArgumentsExecutes);
            return 0;
        }

        case IDB_BROWSEINITDIR:
        {
            TrackExecuteMenu(HWindow, IDB_BROWSEINITDIR, IDE_INITDIR, FALSE,
                             InitDirExecutes);
            return 0;
        }
        }
        break;
    }

    case WM_NOTIFY:
    {
        /*
      LRESULT result;
      if (EditLB->OnWMNotify(lParam, result)) 
      {
        SetWindowLongPtr(HWindow, DWLP_MSGRESULT, result);
        return 0;
      }
*/
        NMHDR* nmhdr = (NMHDR*)lParam;
        switch (nmhdr->idFrom)
        {
        case IDL_FILEMASKS:
        {
            switch (nmhdr->code)
            {
            case EDTLBN_GETDISPINFO:
            {
                EDTLB_DISPINFO* dispInfo = (EDTLB_DISPINFO*)lParam;
                if (dispInfo->ToDo == edtlbGetData)
                {
                    // feature 524: as the viewers' list above
                    dispInfo->Cut = !SalElbDisplayCopyU8(dispInfo->Buffer, dispInfo->BufferLen + 1, ((CEditorMasksItem*)dispInfo->ItemID)->Masks->GetMasksString());
                    SetWindowLongPtr(HWindow, DWLP_MSGRESULT, FALSE);
                    return TRUE;
                }
                else
                {
                    Dirty = TRUE;
                    CEditorMasksItem* item;
                    if (dispInfo->ItemID == -1)
                    {
                        item = new CEditorMasksItem();
                        if (item == NULL)
                        {
                            TRACE_E(LOW_MEMORY);
                            SetWindowLongPtr(HWindow, DWLP_MSGRESULT, TRUE);
                            return TRUE;
                        }
                        EditorMasks.Add(item);
                        item->Set(dispInfo->Buffer, item->Command, item->Arguments, item->InitDir);
                        EditLB->SetItemData((INT_PTR)item);
                    }
                    else
                    {
                        item = (CEditorMasksItem*)dispInfo->ItemID;
                        item->Set(dispInfo->Buffer, item->Command, item->Arguments, item->InitDir);
                    }

                    EnableControls();
                    LoadControls();
                    SetWindowLongPtr(HWindow, DWLP_MSGRESULT, TRUE);
                    return TRUE;
                }
                break;
            }
                /*
            case EDTLBN_MOVEITEM:
            {
              EDTLB_DISPINFO *dispInfo = (EDTLB_DISPINFO *)lParam;
              int index;
              EditLB->GetCurSel(index);
              int srcIndex = index;
              int dstIndex = index + (dispInfo->Up ? -1 : 1);

              char buf[sizeof(CEditorMasksItem)];
              memcpy(buf, EditorMasks[srcIndex], sizeof(CEditorMasksItem));
              memcpy(EditorMasks[srcIndex], EditorMasks[dstIndex], sizeof(CEditorMasksItem));
              memcpy(EditorMasks[dstIndex], buf, sizeof(CEditorMasksItem));

              SetWindowLongPtr(HWindow, DWLP_MSGRESULT, FALSE);  // allow swapping
              return TRUE;
            }
*/
            case EDTLBN_MOVEITEM2:
            {
                EDTLB_DISPINFO* dispInfo = (EDTLB_DISPINFO*)lParam;
                int index;
                EditLB->GetCurSel(index);
                int srcIndex = index;
                int dstIndex = dispInfo->NewIndex;

                char buf[sizeof(CEditorMasksItem)];
                memcpy(buf, EditorMasks[srcIndex], sizeof(CEditorMasksItem));
                if (srcIndex < dstIndex)
                {
                    int i;
                    for (i = srcIndex; i < dstIndex; i++)
                        memcpy(EditorMasks[i], EditorMasks[i + 1], sizeof(CEditorMasksItem));
                }
                else
                {
                    int i;
                    for (i = srcIndex; i > dstIndex; i--)
                        memcpy(EditorMasks[i], EditorMasks[i - 1], sizeof(CEditorMasksItem));
                }
                memcpy(EditorMasks[dstIndex], buf, sizeof(CEditorMasksItem));

                SetWindowLongPtr(HWindow, DWLP_MSGRESULT, FALSE); // allow change
                return TRUE;
            }

            case EDTLBN_DELETEITEM:
            {
                int index;
                EditLB->GetCurSel(index);
                EditorMasks.Delete(index);
                SetWindowLongPtr(HWindow, DWLP_MSGRESULT, FALSE); // allow deletion
                return TRUE;
            }
            }
            break;
        }
        }
        break;
    }

    case WM_DRAWITEM:
    {
        int idCtrl = (int)wParam;
        if (idCtrl == IDL_FILEMASKS)
        {
            EditLB->OnDrawItem(lParam);
            return TRUE;
        }
        break;
    }
    }
    return CCommonPropSheetPage::DialogProc(uMsg, wParam, lParam);
}

//
// ****************************************************************************
// CCfgPageMainWindow
//

CMainWindowIconItem MainWindowIcons[MAINWINDOWICONS_COUNT] =
    {
        {IDI_SALAMANDER, IDS_SALAMANDERICON_DEFAULT}, // default icon (feature 035: color variants removed)
};

CCfgPageMainWindow::CCfgPageMainWindow()
    : CCommonPropSheetPage(NULL, HLanguage, IDD_CFGPAGE_MAINWINDOW, IDD_CFGPAGE_MAINWINDOW, PSP_USETITLE, NULL)
{
}

void CCfgPageMainWindow::LoadControls()
{
}

void CCfgPageMainWindow::EnableControls()
{
    BOOL usePrefix = IsDlgButtonChecked(HWindow, IDC_TITLEBAR_PREFIX);
    EnableWindow(GetDlgItem(HWindow, IDC_TITLEBAR_PREFIX_TEXT), usePrefix);
}

void CCfgPageMainWindow::Transfer(CTransferInfo& ti)
{
    CALL_STACK_MESSAGE1("CCfgPageMainWindow::Transfer()");

    if (ti.Type == ttDataToWindow)
    {
        int resIDs[3] = {IDS_TITLEBAR_DIRECTORY, IDS_TITLEBAR_COMPOSITE, IDS_TITLEBAR_FULLPATH}; // must correspond with TITLE_BAR_MODE_xxx
        int i;
        for (i = 0; i < 3; i++)
            SalComboAddStringU8(GetDlgItem(HWindow, IDC_TITLEBAR_MODE), LoadStr(resIDs[i])); // localized text is UTF-8 (feature 010)
    }

    ti.CheckBox(IDC_STATUSAREA, Configuration.StatusArea);
    ti.CheckBox(IDC_SPLASHSCREEN, Configuration.ShowSplashScreen);
    ti.CheckBox(IDC_TITLEBAR_PATH, Configuration.TitleBarShowPath);
    if (ti.Type == ttDataToWindow)
        SendDlgItemMessage(HWindow, IDC_TITLEBAR_MODE, CB_SETCURSEL, Configuration.TitleBarMode, 0);
    else
        Configuration.TitleBarMode = (int)SendDlgItemMessage(HWindow, IDC_TITLEBAR_MODE, CB_GETCURSEL, 0, 0);

    // back up data so we can detect change
    BOOL oldUseTitleBarPrefix = Configuration.UseTitleBarPrefix;
    char oldTitleBarPrefix[TITLE_PREFIX_MAX];
    lstrcpyn(oldTitleBarPrefix, Configuration.TitleBarPrefix, TITLE_PREFIX_MAX);

    ti.CheckBox(IDC_TITLEBAR_PREFIX, Configuration.UseTitleBarPrefix);
    ti.EditLine(IDC_TITLEBAR_PREFIX_TEXT, Configuration.TitleBarPrefix, TITLE_PREFIX_MAX);

    if (ti.Type == ttDataFromWindow)
    {
        // if the user changed prefix settings, remove any command line option
        if (Configuration.UseTitleBarPrefix != oldUseTitleBarPrefix ||
            Configuration.UseTitleBarPrefix && strcmp(Configuration.TitleBarPrefix, oldTitleBarPrefix) != 0)
        {
            Configuration.UseTitleBarPrefixForced = FALSE;
            Configuration.TitleBarPrefixForced[0] = 0;
            RegisterRestartForUpdates(); // feature 080: a restart after an update must not bring the dropped prefix back
        }
    }

    if (ti.Type == ttDataToWindow)
    {
        EnableControls();
    }
}

void CCfgPageMainWindow::Validate(CTransferInfo& ti)
{
    // feature 468: Transfer stores the prefix whatever the check box - a prefix whose UTF-8 form
    // does not fit the configuration is refused, never stored cut
    DlgItemTextFitsU8(HWindow, IDC_TITLEBAR_PREFIX_TEXT, &ti, TITLE_PREFIX_MAX, IDS_TEXTTOOLONG);
}

INT_PTR
CCfgPageMainWindow::DialogProc(UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    switch (uMsg)
    {
    case WM_COMMAND:
    {
        if (HIWORD(wParam) == BN_CLICKED)
        {
            EnableControls();
        }
        break;
    }
    }
    return CCommonPropSheetPage::DialogProc(uMsg, wParam, lParam);
}

//
// ****************************************************************************
// CCfgPageAppearance
//

CCfgPageAppearance::CCfgPageAppearance()
    : CCommonPropSheetPage(NULL, HLanguage, IDD_CFGPAGE_APPEARANCE, IDD_CFGPAGE_APPEARANCE, PSP_USETITLE, NULL)
{
    HPanelFont = NULL;
    LocalUseCustomPanelFont = UseCustomPanelFont;
    memcpy(&LocalPanelLogFont, &LogFont, sizeof(LocalPanelLogFont));
    NotificationEnabled = TRUE;
    for (int i = 0; i < SAL_ICONSET_COUNT; i++)
        IconSetPreview[i] = NULL;
}

CCfgPageAppearance::~CCfgPageAppearance()
{
    if (HPanelFont != NULL)
        HANDLES(DeleteObject(HPanelFont));
    ReleaseIconSetPreviews();
}

void CCfgPageAppearance::ReleaseIconSetPreviews()
{
    for (int i = 0; i < SAL_ICONSET_COUNT; i++)
    {
        if (IconSetPreview[i] != NULL)
            ImageList_Destroy(IconSetPreview[i]);
        IconSetPreview[i] = NULL;
    }
}

// feature 416: the 10 preview icons of a set on the toolbar background, as the toolbar draws them
void CCfgPageAppearance::DrawIconSetPreview(const DRAWITEMSTRUCT* dis)
{
    int set = dis->CtlID == IDC_ICONSET_PREVIEW_CLASSIC ? SAL_ICONSET_CLASSIC : SAL_ICONSET_FLUENT;
    HDC hDC = dis->hDC;
    RECT r = dis->rcItem;
    HBRUSH hFace = HANDLES(CreateSolidBrush(ThemeSysColor(COLOR_BTNFACE)));
    FillRect(hDC, &r, hFace);
    HANDLES(DeleteObject(hFace));
    HIMAGELIST list = IconSetPreview[set];
    if (list == NULL)
        return;
    int iconSize = GetIconSizeForSystemDPI(ICONSIZE_16);
    int gap = max(2, iconSize / 4);
    int y = r.top + (r.bottom - r.top - iconSize) / 2;
    int x = r.left + 2;
    for (int i = 0; i < SAL_ICONSET_PREVIEW_COUNT && x + iconSize <= r.right; i++)
    {
        int index = GetToolBarButtonImageIndex(SalIconSetPreviewButton(i));
        if (index >= 0)
            ImageList_Draw(list, index, hDC, x, y, ILD_NORMAL);
        x += iconSize + gap;
    }
}

void CCfgPageAppearance::LoadControls()
{
    CALL_STACK_MESSAGE1("CCfgPageAppearance::LoadControls()");

    LOGFONT logFont;

    if (LocalUseCustomPanelFont)
        logFont = LocalPanelLogFont;
    else
        GetSystemGUIFont(&logFont);
    // feature 536: the user's font is in pixels of SalDpiBase() (ChooseFont gives them), the system's one
    // is for this window
    int fontDpi = LocalUseCustomPanelFont ? SalDpiBase() : GetSystemDPI();

    HWND hEdit = GetDlgItem(HWindow, IDE_PANELFONT);
    int origHeight = logFont.lfHeight;
    logFont.lfHeight = GetWindowFontHeight(hEdit); // use the edit line's font size for font preview
    if (HPanelFont != NULL)
        HANDLES(DeleteObject(HPanelFont));
    HPanelFont = HANDLES(CreateFontIndirect(&logFont));

    SendMessage(hEdit, WM_SETFONT, (WPARAM)HPanelFont, MAKELPARAM(TRUE, 0));
    char buf[LF_FACESIZE + 200];
    _snprintf_s(buf, _TRUNCATE, LoadStr(IDS_FONTDESCRIPTION),
                MulDiv(-origHeight, 72, fontDpi),
                logFont.lfFaceName,
                LoadStr(LocalUseCustomPanelFont ? IDS_FONTDESCRIPTION_CST : IDS_FONTDESCRIPTION_DEF));
    SalSetWindowTextU8(hEdit, buf); // composed with localized UTF-8 text (feature 010)
}

void CCfgPageAppearance::EnableControls()
{
    BOOL pathInTitle = IsDlgButtonChecked(HWindow, IDC_TITLEBAR_PATH);
    EnableWindow(GetDlgItem(HWindow, IDC_TITLEBAR_MODE), pathInTitle);
}

void CCfgPageAppearance::Transfer(CTransferInfo& ti)
{
    CALL_STACK_MESSAGE1("CCfgPageAppearance::Transfer()");

    ti.CheckBox(IDC_FULLROWSELECT, Configuration.FullRowSelect);       // mutually exclusive with FullRowHighlight
    ti.CheckBox(IDC_FULLROWHIGHLIGHT, Configuration.FullRowHighlight); // mutually exclusive with FullRowSelect
    ti.CheckBox(IDC_ICONTINCTURE, Configuration.UseIconTincture);
    ti.CheckBox(IDC_PANELCAPTION, Configuration.ShowPanelCaption);
    ti.CheckBox(IDC_PANELZOOM, Configuration.ShowPanelZoom);
    ti.CheckBox(IDC_SINGLECLICK, Configuration.SingleClick);

    ti.EditLine(IDC_INFOLINECONTENT, Configuration.InfoLineContent, 200);
    // feature 416: the toolbar icon set (applied by RefreshAfterConfiguration after OK)
    int iconSet = GetActiveIconSet();
    ti.RadioButton(IDC_ICONSET_FLUENT, SAL_ICONSET_FLUENT, iconSet);
    ti.RadioButton(IDC_ICONSET_CLASSIC, SAL_ICONSET_CLASSIC, iconSet);
    if (ti.Type == ttDataFromWindow && iconSet != GetActiveIconSet())
        Configuration.ToolbarIconSet = iconSet; // only a change: a stored set of a later version stays as it is
    // feature 423: the panel tab style (applied by RefreshAfterConfiguration after OK), the same rule
    int tabStyle = GetActiveTabStyle();
    ti.RadioButton(IDC_TABSTYLE_SQUARE, SALTAB_STYLE_SQUARE, tabStyle);
    ti.RadioButton(IDC_TABSTYLE_ROUNDED, SALTAB_STYLE_ROUNDED, tabStyle);
    if (ti.Type == ttDataFromWindow && tabStyle != GetActiveTabStyle())
        Configuration.PanelTabStyle = tabStyle;
    ti.EditLine(IDC_THUMBNAILSIZE, Configuration.ThumbnailSize);
    if (ti.Type == ttDataFromWindow)
        Configuration.ThumbnailSize = min(THUMBNAIL_SIZE_MAX, max(THUMBNAIL_SIZE_MIN, Configuration.ThumbnailSize));
    else
        SendDlgItemMessage(HWindow, IDC_THUMBNAILSIZE, EM_LIMITTEXT, 4, 0);

    if (ti.Type == ttDataToWindow)
    {
        EnableControls();
        LoadControls();
    }

    if (ti.Type == ttDataFromWindow)
    {
        UseCustomPanelFont = LocalUseCustomPanelFont;
        memcpy(&LogFont, &LocalPanelLogFont, sizeof(LocalPanelLogFont));
    }
}

void CCfgPageAppearance::Validate(CTransferInfo& ti)
{
    CALL_STACK_MESSAGE1("CCfgPageAppearance::Validate()");
    HWND hWnd;

    if (ti.GetControl(hWnd, IDC_INFOLINECONTENT))
    {
        // feature 465: the whole text (an A read into MAX_PATH bytes was left unterminated under the
        // UTF-8 code page); a template the configuration cannot keep whole is refused, never cut
        char* buff = SalGetWindowTextU8Alloc(hWnd);
        if (buff == NULL || strlen(buff) >= _countof(Configuration.InfoLineContent))
        {
            free(buff);
            SalMessageBox(HWindow, LoadStr(IDS_TEXTTOOLONG), LoadStr(IDS_ERRORTITLE), MB_OK | MB_ICONEXCLAMATION);
            ti.ErrorOn(IDC_INFOLINECONTENT);
            return;
        }
        int errorPos1, errorPos2;
        BOOL valid = ValidateInfoLineItems(HWindow, buff, errorPos1, errorPos2);
        if (!valid)
        {
            // the positions are bytes of the UTF-8 text; the edit selects UTF-16 units (-1 = to the
            // end stays as it is)
            int len = (int)strlen(buff);
            if (errorPos1 > 0)
                errorPos1 = MultiByteToWideChar(CP_UTF8, 0, buff, min(errorPos1, len), NULL, 0);
            if (errorPos2 > 0)
                errorPos2 = MultiByteToWideChar(CP_UTF8, 0, buff, min(errorPos2, len), NULL, 0);
        }
        free(buff);
        if (!valid)
        {
            ti.ErrorOn(IDC_INFOLINECONTENT);
            PostMessage(hWnd, EM_SETSEL, errorPos1, errorPos2);
            return;
        }
    }
}

INT_PTR
CCfgPageAppearance::DialogProc(UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    switch (uMsg)
    {
    case WM_INITDIALOG:
    {
        ChangeToArrowButton(HWindow, IDC_INFOLINEBROWSE);
        new CButton(HWindow, IDB_PANELFONT, BTF_RIGHTARROW);

        // attach the UpDown control to the edit line
        int resID[] = {IDC_THUMBNAILSIZE, -1};
        int upDownID[] = {IDC_THUMBNAILSIZE_UPDOWN};
        int i;
        for (i = 0; resID[i] != -1; i++)
        {
            HWND hEdit = GetDlgItem(HWindow, resID[i]);
            HWND hWnd = CreateUpDownControl(WS_VISIBLE | WS_CHILD | WS_BORDER | UDS_SETBUDDYINT |
                                                UDS_ALIGNRIGHT | UDS_ARROWKEYS | UDS_NOTHOUSANDS,
                                            0, 0, 0, 0, HWindow, upDownID[i], HInstance,
                                            hEdit, THUMBNAIL_SIZE_MAX, THUMBNAIL_SIZE_MIN, 0);
            // move the UpDown control in the z-order right after the edit line; otherwise
            // drawing the dialog on a slow machine looked odd
            // (the UpDown was drawn only after all the other controls)
            SetWindowPos(hWnd, hEdit, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE);
            // feature 512 (F-14): created after the page was themed - theme the spin too (Dark only)
            ThemeApplyToWindowTree(hWnd);
        }

        // feature 416: the previews of both icon sets in the active theme, built by the toolbars' code
        ReleaseIconSetPreviews();
        for (i = 0; i < SAL_ICONSET_COUNT; i++)
            IconSetPreview[i] = CreateIconSetImageList(i);
        break;
    }

    case WM_DRAWITEM:
    {
        const DRAWITEMSTRUCT* dis = (const DRAWITEMSTRUCT*)lParam;
        if (dis != NULL && (dis->CtlID == IDC_ICONSET_PREVIEW_FLUENT || dis->CtlID == IDC_ICONSET_PREVIEW_CLASSIC))
        {
            DrawIconSetPreview(dis);
            return TRUE;
        }
        break;
    }

    case WM_DESTROY:
    {
        ReleaseIconSetPreviews(); // feature 416
        break;
    }

    case WM_COMMAND:
    {
        if (HIWORD(wParam) == BN_CLICKED)
        {
            EnableControls();
        }

        if (NotificationEnabled && HIWORD(wParam) == EN_CHANGE && LOWORD(wParam) == IDC_THUMBNAILSIZE)
        {
            // notification about changes in the edit line
            CTransferInfo ti(HWindow, ttDataFromWindow);
            int value;
            ti.EditLine(IDC_THUMBNAILSIZE, value); // the slider enforces the bounds itself
        }

        switch (LOWORD(wParam))
        {
        case IDC_FULLROWSELECT:
        {
            if (IsDlgButtonChecked(HWindow, IDC_FULLROWSELECT) == BST_CHECKED)
                CheckDlgButton(HWindow, IDC_FULLROWHIGHLIGHT, BST_UNCHECKED);
            return 0;
        }

        case IDC_FULLROWHIGHLIGHT:
        {
            if (IsDlgButtonChecked(HWindow, IDC_FULLROWHIGHLIGHT) == BST_CHECKED)
                CheckDlgButton(HWindow, IDC_FULLROWSELECT, BST_UNCHECKED);
            return 0;
        }

        case IDB_PANELFONT:
        {
            /* used by the export_mnu.py script which generates salmenu.mnu for the Translator
   keep synchronized with the InsertMenu() call below...
MENU_TEMPLATE_ITEM CfgPageAppearanceMenu[] = 
{
  {MNTT_PB, 0
  {MNTT_IT, IDS_USEDEFAULTFONT
  {MNTT_IT, IDS_USECUSTOMFONT
  {MNTT_PE, 0
};
*/
            HMENU hMenu = CreatePopupMenu();
            BOOL cstFont = LocalUseCustomPanelFont;
            InsertMenu(hMenu, 0xFFFFFFFF, cstFont ? 0 : MF_CHECKED | MF_BYCOMMAND | MF_STRING, 1, LoadStr(IDS_USEDEFAULTFONT));
            InsertMenu(hMenu, 0xFFFFFFFF, cstFont ? MF_CHECKED : 0 | MF_BYCOMMAND | MF_STRING, 2, LoadStr(IDS_USECUSTOMFONT));

            TPMPARAMS tpmPar;
            tpmPar.cbSize = sizeof(tpmPar);
            GetWindowRect((HWND)lParam, &tpmPar.rcExclude);
            DWORD cmd = TrackPopupMenuEx(hMenu, TPM_RETURNCMD | TPM_LEFTALIGN | TPM_RIGHTBUTTON, tpmPar.rcExclude.right, tpmPar.rcExclude.top,
                                         HWindow, &tpmPar);
            if (cmd != 0)
            {
                if (cmd == 1) // standard font
                {
                    LocalUseCustomPanelFont = FALSE;
                    LoadControls();
                }
                if (cmd == 2) // custom font
                {
                    CHOOSEFONT cf;
                    memset(&cf, 0, sizeof(CHOOSEFONT));
                    cf.lStructSize = sizeof(CHOOSEFONT);
                    cf.hwndOwner = HWindow;
                    cf.lpLogFont = &LocalPanelLogFont;
                    cf.iPointSize = 10;
                    cf.Flags = CF_NOVERTFONTS | CF_SCREENFONTS | CF_INITTOLOGFONTSTRUCT;
                    if (ChooseFont(&cf) != 0)
                    {
                        LocalUseCustomPanelFont = TRUE;
                        LoadControls();
                    }
                    return 0;
                }
            }
            return 0;
        }

        case IDC_INFOLINEBROWSE:
        {
            TrackExecuteMenu(HWindow, IDC_INFOLINEBROWSE, IDC_INFOLINECONTENT, FALSE,
                             InfoLineContentItems);
            return 0;
        }
        }
        break;
    }
    }
    return CCommonPropSheetPage::DialogProc(uMsg, wParam, lParam);
}

//
// ****************************************************************************
// CCfgPageTabs (feature 312)
//

CCfgPageTabs::CCfgPageTabs()
    : CCommonPropSheetPage(NULL, HLanguage, IDD_CFGPAGE_TABS, IDD_CFGPAGE_TABS, PSP_USETITLE, NULL)
{
}

void CCfgPageTabs::Transfer(CTransferInfo& ti)
{
    CALL_STACK_MESSAGE1("CCfgPageTabs::Transfer()");
    ti.CheckBox(IDC_PANELTABS, Configuration.PanelTabs); // feature 078 (formerly on the Appearance page)
    ti.CheckBox(IDC_TABS_BROWSERKEYS, Configuration.PanelTabsBrowserKeys);
    if (ti.Type == ttDataToWindow)
    {
        EnableControls();
        FillKeyList();
    }
}

void CCfgPageTabs::Validate(CTransferInfo& ti)
{
    CALL_STACK_MESSAGE1("CCfgPageTabs::Validate()");
    // feature 078 (FR-005): turning tabs off closes every background tab - say so first
    if (Configuration.PanelTabs && IsDlgButtonChecked(HWindow, IDC_PANELTABS) != BST_CHECKED &&
        MainWindow != NULL && !MainWindow->ConfirmTabsOff(HWindow))
    {
        ti.ErrorOn(IDC_PANELTABS);
    }
}

void CCfgPageTabs::EnableControls()
{
    // the option is in effect only with tabs on; its value is kept while it is disabled
    BOOL tabsOn = IsDlgButtonChecked(HWindow, IDC_PANELTABS) == BST_CHECKED;
    EnableWindow(GetDlgItem(HWindow, IDC_TABS_BROWSERKEYS), tabsOn);
    EnableWindow(GetDlgItem(HWindow, IDT_TABS_KEYLIST), tabsOn);
    EnableWindow(GetDlgItem(HWindow, IDC_TABS_KEYLIST), tabsOn);
}

// the text of an action in the list: a menu label without its key and without the '&' of
// its access key ("&&" stays one '&'), or a text of its own
static void TabKeyActionText(int action, WCHAR* out, int size)
{
    int resID;
    switch (action)
    {
    case stkaNewTab:
        resID = IDS_MENU_TAB_NEW;
        break;
    case stkaCloseTab:
        resID = IDS_MENU_TAB_CLOSE;
        break;
    case stkaNextTab:
        resID = IDS_MENU_TAB_NEXT;
        break;
    case stkaPrevTab:
        resID = IDS_MENU_TAB_PREVIOUS;
        break;
    case stkaReopenTab:
        resID = IDS_MENU_TAB_REOPEN;
        break;
    case stkaRestoreSel:
        resID = IDS_MENU_EDIT_RESELECT;
        break;
    case stkaGoToShortcut:
        resID = IDS_MENU_CMD_FOCUSLNK;
        break;
    case stkaEnterFocused:
        resID = IDS_TABKEY_ENTER;
        break;
    case stkaParentDir:
        resID = IDS_TABKEY_PARENT;
        break;
    case stkaCommandLine:
        resID = IDS_TABKEY_CMDLINE;
        break;
    default:
        resID = IDS_TABKEY_NONE;
        break;
    }
    const WCHAR* s = LoadStrW(resID);
    int len = 0;
    for (; *s != 0 && *s != L'\t' && len < size - 1; s++)
    {
        if (*s == L'&')
        {
            if (s[1] != L'&')
                continue; // the access key mark
            s++;
        }
        out[len++] = *s;
    }
    out[len] = 0;
}

void CCfgPageTabs::FillKeyList()
{
    CALL_STACK_MESSAGE1("CCfgPageTabs::FillKeyList()");
    HWND list = GetDlgItem(HWindow, IDC_TABS_KEYLIST);
    if (list == NULL)
        return;
    BOOL browserLike = IsDlgButtonChecked(HWindow, IDC_TABS_BROWSERKEYS) == BST_CHECKED;
    CSalTabKeyRow rows[16];
    int count = SalTabKeyRows(browserLike, rows, 16);

    SendMessageW(list, WM_SETREDRAW, FALSE, 0);
    SendMessageW(list, LVM_DELETEALLITEMS, 0, 0);
    for (int i = 0; i < count; i++)
    {
        WCHAR key[64];
        char keyA[64];
        if (rows[i].Vk == 0 || !SalTabKeyText(rows[i].Vk, rows[i].Mods, keyA, sizeof(keyA)) || keyA[0] == 0)
            lstrcpynW(key, LoadStrW(IDS_TABKEY_NONE), _countof(key));
        else
            MultiByteToWideChar(CP_UTF8, 0, keyA, -1, key, _countof(key)); // ASCII key names
        WCHAR action[300];
        TabKeyActionText(rows[i].Action, action, _countof(action));

        LVITEMW lvi;
        memset(&lvi, 0, sizeof(lvi));
        lvi.mask = LVIF_TEXT;
        lvi.iItem = i;
        lvi.pszText = key;
        int index = (int)SendMessageW(list, LVM_INSERTITEMW, 0, (LPARAM)&lvi);
        if (index < 0)
            continue;
        lvi.iItem = index;
        lvi.iSubItem = 1;
        lvi.pszText = action;
        SendMessageW(list, LVM_SETITEMTEXTW, index, (LPARAM)&lvi);
    }
    SendMessageW(list, LVM_SETCOLUMNWIDTH, 0, LVSCW_AUTOSIZE_USEHEADER);
    SendMessageW(list, LVM_SETCOLUMNWIDTH, 1, LVSCW_AUTOSIZE_USEHEADER);
    SendMessageW(list, WM_SETREDRAW, TRUE, 0);
    InvalidateRect(list, NULL, TRUE);
}

INT_PTR
CCfgPageTabs::DialogProc(UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    SLOW_CALL_STACK_MESSAGE4("CCfgPageTabs::DialogProc(0x%X, 0x%IX, 0x%IX)", uMsg, wParam, lParam);
    switch (uMsg)
    {
    case WM_INITDIALOG:
    {
        HWND list = GetDlgItem(HWindow, IDC_TABS_KEYLIST);
        if (list != NULL)
        {
            SendMessageW(list, LVM_SETEXTENDEDLISTVIEWSTYLE, LVS_EX_FULLROWSELECT, LVS_EX_FULLROWSELECT);
            LVCOLUMNW lvc;
            memset(&lvc, 0, sizeof(lvc));
            lvc.mask = LVCF_TEXT | LVCF_SUBITEM;
            lvc.pszText = LoadStrW(IDS_PLUGIN_KEY); // "Shortcut Key", as in Plugins Manager
            lvc.iSubItem = 0;
            SendMessageW(list, LVM_INSERTCOLUMNW, 0, (LPARAM)&lvc);
            lvc.pszText = LoadStrW(IDS_PLUGIN_COMMAND); // "Command"
            lvc.iSubItem = 1;
            SendMessageW(list, LVM_INSERTCOLUMNW, 1, (LPARAM)&lvc);
        }
        break;
    }

    case WM_COMMAND:
    {
        if (HIWORD(wParam) == BN_CLICKED &&
            (LOWORD(wParam) == IDC_PANELTABS || LOWORD(wParam) == IDC_TABS_BROWSERKEYS))
        {
            // the list follows the checkbox at once, before OK
            EnableControls();
            FillKeyList();
        }
        break;
    }
    }
    return CCommonPropSheetPage::DialogProc(uMsg, wParam, lParam);
}

//
// ****************************************************************************
// CCfgPageTreeView (feature 454)
//

CCfgPageTreeView::CCfgPageTreeView()
    : CCommonPropSheetPage(NULL, HLanguage, IDD_CFGPAGE_TREEVIEW, IDD_CFGPAGE_TREEVIEW, PSP_USETITLE, NULL)
{
}

void CCfgPageTreeView::Transfer(CTransferInfo& ti)
{
    CALL_STACK_MESSAGE1("CCfgPageTreeView::Transfer()");
    ti.EditLine(IDC_TREE_INDENT, Configuration.TreeIndentChars);
    ti.CheckBox(IDC_TREE_GUIDES, Configuration.TreeIndentGuides);
    BOOL rememberWas = Configuration.TreeRememberExpansion;
    ti.CheckBox(IDC_TREE_REMEMBER, Configuration.TreeRememberExpansion);
    // turned off: the remembered roots of both panels and all their tabs go now (they are no longer
    // saved, and none comes back when the option is turned on again); what is expanded now stays
    if (ti.Type == ttDataFromWindow && rememberWas && !Configuration.TreeRememberExpansion && MainWindow != NULL)
    {
        if (MainWindow->LeftPanel != NULL)
            MainWindow->LeftPanel->TreeClearHistory();
        if (MainWindow->RightPanel != NULL)
            MainWindow->RightPanel->TreeClearHistory();
    }
    ti.EditLine(IDC_TREE_LIMIT, Configuration.TreeExpandLimit);
    // Validate checked that the masks fit and are well formed
    ti.EditLine(IDC_TREE_EXCLUDE, Configuration.TreeExcludeMasks.GetWritableMasksString(), MAX_PATH);
    if (ti.Type == ttDataFromWindow)
    {
        int errPos;
        if (!Configuration.TreeExcludeMasks.PrepareMasks(errPos))
        {
            Configuration.TreeExcludeMasks.SetMasksString(""); // never reached (Validate), hides nothing
            Configuration.TreeExcludeMasks.PrepareMasks(errPos);
        }
        Configuration.TreeIndentChars = SalTreeClampIndent(Configuration.TreeIndentChars);
        Configuration.TreeExpandLimit = SalTreeClampLimit(Configuration.TreeExpandLimit);
    }
    ti.CheckBox(IDC_TREE_SHOWEXCLUDED, Configuration.TreeShowExcluded);
    if (ti.Type == ttDataToWindow)
    {
        // after ti.EditLine, which sets its own limit (15 characters for a number)
        SendDlgItemMessage(HWindow, IDC_TREE_INDENT, EM_LIMITTEXT, 2, 0);
        SendDlgItemMessage(HWindow, IDC_TREE_LIMIT, EM_LIMITTEXT, 6, 0);
        SendDlgItemMessage(HWindow, IDC_TREE_EXCLUDE, EM_LIMITTEXT, MAX_PATH - 1, 0);
    }
}

void CCfgPageTreeView::Validate(CTransferInfo& ti)
{
    CALL_STACK_MESSAGE1("CCfgPageTreeView::Validate()");
    int value = 0;
    ti.EditLine(IDC_TREE_INDENT, value);
    if (ti.IsGood() && (value < SAL_TREE_INDENT_MIN || value > SAL_TREE_INDENT_MAX))
    {
        SalMessageBox(HWindow, LoadStr(IDS_TREE_BADINDENT), LoadStr(IDS_ERRORTITLE), MB_OK | MB_ICONEXCLAMATION);
        ti.ErrorOn(IDC_TREE_INDENT);
        return;
    }
    value = 0;
    ti.EditLine(IDC_TREE_LIMIT, value);
    if (ti.IsGood() && (value < SAL_TREE_LIMIT_MIN || value > SAL_TREE_LIMIT_MAX))
    {
        SalMessageBox(HWindow, LoadStr(IDS_TREE_BADLIMIT), LoadStr(IDS_ERRORTITLE), MB_OK | MB_ICONEXCLAMATION);
        ti.ErrorOn(IDC_TREE_LIMIT);
        return;
    }
    if (!ti.IsGood())
        return;
    // masks whose UTF-8 form does not fit are refused, never stored cut (feature 291)
    if (!DlgItemTextFitsU8(HWindow, IDC_TREE_EXCLUDE, &ti, MAX_PATH))
        return;
    CMaskGroup check;
    char buf[MAX_PATH];
    ti.EditLine(IDC_TREE_EXCLUDE, buf, MAX_PATH);
    check.SetMasksString(buf);
    int errorPos;
    if (!check.PrepareMasks(errorPos))
    {
        SalMessageBox(HWindow, LoadStr(IDS_INCORRECTSYNTAX), LoadStr(IDS_ERRORTITLE), MB_OK | MB_ICONEXCLAMATION);
        SetFocus(GetDlgItem(HWindow, IDC_TREE_EXCLUDE));
        SendDlgItemMessage(HWindow, IDC_TREE_EXCLUDE, EM_SETSEL, errorPos, errorPos + 1);
        ti.ErrorOn(IDC_TREE_EXCLUDE);
    }
}

//
// ****************************************************************************
// CCfgPageChangeDrive
//

const int DRIVES_COUNT = 'z' - 'a' + 1;
const char FIRST_DRIVE = 'a'; // use 'A' here if uppercase letters are desired

// restrict the listbox so clicks outside existing items have no effect
class CDriveListBox : public CWindow
{
public:
    CDriveListBox(HWND hDlg, int ctrlID) : CWindow(hDlg, ctrlID) {}

protected:
    virtual LRESULT WindowProc(UINT uMsg, WPARAM wParam, LPARAM lParam)
    {
        switch (uMsg)
        {
        case WM_LBUTTONDOWN:
        {
            if (GetFocus() != HWindow)
                SendMessage(GetParent(HWindow), WM_NEXTDLGCTL, (WPARAM)HWindow, TRUE);
            int index = LOWORD(SendMessage(HWindow, LB_ITEMFROMPOINT, 0,
                                           MAKELPARAM(LOWORD(lParam), HIWORD(lParam))));
            if (index < 0 || index >= DRIVES_COUNT)
                return 0; // nonsense, ignore it

            // ignore clicks outside an item
            RECT r;
            SendMessage(HWindow, LB_GETITEMRECT, index, (LPARAM)&r);
            POINT pt;
            pt.x = LOWORD(lParam);
            pt.y = HIWORD(lParam);
            if (!PtInRect(&r, pt))
                return 0;

            break;
        }

        case WM_LBUTTONDBLCLK:
        {
            SendMessage(HWindow, WM_LBUTTONDOWN, wParam, lParam);
            return 0;
        }
        }
        return CWindow::WindowProc(uMsg, wParam, lParam);
    }
};

CCfgPageChangeDrive::CCfgPageChangeDrive()
    : CCommonPropSheetPage(NULL, HLanguage, IDD_CFGPAGE_CHANGEDRIVE, IDD_CFGPAGE_CHANGEDRIVE, PSP_USETITLE, NULL)
{
    CharSize.cx = 0;
    CharSize.cy = 0;
}

void CCfgPageChangeDrive::SetDrivesToListbox(int resID, DWORD drives)
{
    HWND hList = GetDlgItem(HWindow, resID);
    int i;
    for (i = 0; i < DRIVES_COUNT; i++)
    {
        BOOL select = (drives & (1 << i)) != 0;
        SendMessage(hList, LB_SETSEL, select, i);
    }
    // focus at the end; move it back to the beginning
    SendMessage(hList, LB_SETCARETINDEX, 0, FALSE);
}

DWORD
CCfgPageChangeDrive::GetDrivesFromListbox(int resID)
{
    HWND hList = GetDlgItem(HWindow, resID);
    DWORD drives = 0;
    int i;
    for (i = 0; i < DRIVES_COUNT; i++)
    {
        BOOL selected = (BOOL)SendMessage(hList, LB_GETSEL, i, 0);
        if (selected)
            drives |= (1 << i);
    }
    return drives;
}

void CCfgPageChangeDrive::Transfer(CTransferInfo& ti)
{
    CALL_STACK_MESSAGE1("CCfgPageChangeDrive::Transfer()");

    ti.CheckBox(IDC_CHD_SHOWMYDOC, Configuration.ChangeDriveShowMyDoc);
    ti.CheckBox(IDC_CHD_SHOWANOTHER, Configuration.ChangeDriveShowAnother);
    ti.CheckBox(IDC_CHD_SHOWNET, Configuration.ChangeDriveShowNet);
    ti.CheckBox(IDC_CHD_SHOWCLOUDSTORAGE, Configuration.ChangeDriveCloudStorage);
    ti.CheckBox(IDC_CHD_SHOWWSL, Configuration.ChangeDriveShowWSL); // feature 374
    ti.CheckBox(IDC_CHD_SHOWDESKTOP, Configuration.ChangeDriveShowDesktop); // feature 425

    if (ti.Type == ttDataToWindow)
    {
        SetDrivesToListbox(IDL_CHD_DRIVES, Configuration.VisibleDrives);
        SetDrivesToListbox(IDL_CHD_SEPARATORS, Configuration.SeparatedDrives);
        if (Plugins.GetFirstNethoodPluginFSName())
            EnableWindow(GetDlgItem(HWindow, IDC_CHD_SHOWNET), FALSE);
    }
    else
    {
        Configuration.VisibleDrives = GetDrivesFromListbox(IDL_CHD_DRIVES);
        Configuration.SeparatedDrives = GetDrivesFromListbox(IDL_CHD_SEPARATORS);
    }
}

void CCfgPageChangeDrive::InitList(int resID)
{
    HWND hList = GetDlgItem(HWindow, resID);

    RECT r;
    GetWindowRect(hList, &r);

    SendMessage(hList, LB_SETCOLUMNWIDTH, CharSize.cx + 2, 0);
    // set the height according to the controls; LBS_NOINTEGRALHEIGHT is used because with some fonts the height would otherwise be zero
    SendMessage(hList, LB_SETITEMHEIGHT, 0, MAKELPARAM(/*CharSize.cy + 3*/ r.bottom - r.top - 4, 0));
    SendMessage(hList, LB_SETCOUNT, DRIVES_COUNT, 0);
}

INT_PTR
CCfgPageChangeDrive::DialogProc(UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    switch (uMsg)
    {
    case WM_INITDIALOG:
    {
        int staticsArr[] = {IDC_STATIC_6, IDS_CHD_HOTPATHS, IDC_STATIC_7, IDS_CHD_PLUGINS, IDC_STATIC_8, 0};
        CondenseStaticTexts(HWindow, staticsArr);

        // store dimensions of the largest character in CharSize
        HFONT hFont = (HFONT)SendDlgItemMessage(HWindow, IDL_CHD_DRIVES, WM_GETFONT, 0, 0);
        HDC hDC = HANDLES(GetDC(HWindow));
        HFONT hOldFont = (HFONT)SelectObject(hDC, hFont);
        char buff[] = " :";
        int i;
        for (i = 0; i < DRIVES_COUNT; i++)
        {
            buff[0] = FIRST_DRIVE + i;
            SIZE sz;
            GetTextExtentPoint32(hDC, buff, 2, &sz);
            if (sz.cx > CharSize.cx || sz.cy > CharSize.cy)
                CharSize = sz;
        }
        SelectObject(hDC, hOldFont);
        HANDLES(ReleaseDC(HWindow, hDC));

        // improved list boxes -- double-click works, clicks outside an item are ignored
        new CDriveListBox(HWindow, IDL_CHD_DRIVES);
        new CDriveListBox(HWindow, IDL_CHD_SEPARATORS);

        // setup listboxes
        InitList(IDL_CHD_DRIVES);
        InitList(IDL_CHD_SEPARATORS);

        // HINTS for Drives, Hot Paths, Plugins
        CHyperLink* hl;
        hl = new CHyperLink(HWindow, IDS_CHD_HOTPATHS, STF_DOTUNDERLINE);
        if (hl != NULL)
            hl->SetActionShowHint(LoadStrU8(IDS_CHDHOTPATHS_HINT));
        hl = new CHyperLink(HWindow, IDS_CHD_PLUGINS, STF_DOTUNDERLINE);
        if (hl != NULL)
            hl->SetActionShowHint(LoadStrU8(IDS_CHDPLUGINS_HINT));

        break;
    }

    case WM_DRAWITEM:
    {
        LPDRAWITEMSTRUCT lpdis = (LPDRAWITEMSTRUCT)lParam;
        if ((int)lpdis->itemID >= 0 && (int)lpdis->itemID < DRIVES_COUNT)
        {
            RECT r = lpdis->rcItem;
            HDC hDC = lpdis->hDC;

            BOOL selected = (lpdis->itemState & ODS_SELECTED) != 0;
            BOOL focused = (GetFocus() == lpdis->hwndItem);

            FillRect(hDC, &r, ThemeSysColorBrush(COLOR_WINDOW));
            if (selected)
            {
                RECT rr = r;
                InflateRect(&rr, -1, -1);
                // feature 512 (F-08): the theme's brush - the system brush (HBRUSH)(COLOR_3DFACE + 1)
                // is the light one, so Dark drew a light chip under the light letter (1.00:1)
                FillRect(hDC, &rr, ThemeSysColorBrush(focused ? COLOR_HIGHLIGHT : COLOR_3DFACE));
            }

            int textColor;
            if (selected)
                textColor = focused ? COLOR_HIGHLIGHTTEXT : COLOR_WINDOWTEXT;
            else
                textColor = focused ? COLOR_GRAYTEXT : COLOR_GRAYTEXT;

            SetTextColor(hDC, ThemeSysColor(textColor));
            SetBkMode(hDC, TRANSPARENT);
            RECT dr = r;
            char text[] = " :";
            text[0] = FIRST_DRIVE + lpdis->itemID;
            DrawText(hDC, text, 2, &dr, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

            if (lpdis->itemState & ODS_FOCUS)
            {
                SetTextColor(hDC, ThemeSysColor(COLOR_WINDOWTEXT));
                DrawFocusRect(hDC, &r);
            }
        }
        return TRUE;
    }

    case WM_CHARTOITEM:
    {
        int index = LowerCase[LOBYTE(LOWORD(wParam))] - 'a';
        HWND hList = (HWND)lParam;
        SendMessage(hList, LB_SETCARETINDEX, index, FALSE);
        BOOL selected = (BOOL)SendMessage(hList, LB_GETSEL, index, 0);
        SendMessage(hList, LB_SETSEL, !selected, index);
        return -1;
    }

    case WM_COMMAND:
    {
        if (LOWORD(wParam) == IDL_CHD_DRIVES || LOWORD(wParam) == IDL_CHD_SEPARATORS)
        {
            if (HIWORD(wParam) == LBN_SETFOCUS || HIWORD(wParam) == LBN_KILLFOCUS)
            {
                InvalidateRect((HWND)lParam, NULL, TRUE);
                return 0;
            }
        }
        break;
    }
    }
    return CCommonPropSheetPage::DialogProc(uMsg, wParam, lParam);
}

//
// ****************************************************************************
// CCfgPagePanels
//

CCfgPagePanels::CCfgPagePanels()
    : CCommonPropSheetPage(NULL, HLanguage, IDD_CFGPAGE_PANELS, IDD_CFGPAGE_PANELS, PSP_USETITLE, NULL)
{
}

void CCfgPagePanels::Transfer(CTransferInfo& ti)
{
    CALL_STACK_MESSAGE1("CCfgPagePanels::Transfer()");

    // keep values in Configuration.FileNameFormat for backward compatibility
    const int MANGLE_ITEMS = 6;
    int mangles[MANGLE_ITEMS] = {4 /*ONTHEDISK*/, 5 /*EXPLORER*/, 6 /*VC*/, 7 /*PARTMIXEDCASE*/, 2 /*LOWERCASE*/, 3 /*UPPERCASE*/};

    const int SIZE_ITEMS = 3;
    int sizes[SIZE_ITEMS] = {SIZE_FORMAT_BYTES, SIZE_FORMAT_KB, SIZE_FORMAT_MIXED};

    if (ti.Type == ttDataToWindow)
    {
        int resIDs[MANGLE_ITEMS] = {IDS_NAMEMANGLE_ONTHEDISK, IDS_NAMEMANGLE_EXPLORER, IDS_NAMEMANGLE_VC, IDS_NAMEMANGLE_PARTMIXEDCASE, IDS_NAMEMANGLE_LOWERCASE, IDS_NAMEMANGLE_UPPERCASE}; // must correspond with TITLE_BAR_MODE_xxx
        BOOL selected = FALSE;
        int i;
        for (i = 0; i < MANGLE_ITEMS; i++)
        {
            SalComboAddStringU8(GetDlgItem(HWindow, IDC_NAMEMANGLE), LoadStr(resIDs[i])); // localized text is UTF-8 (feature 010)
            if (!selected && Configuration.FileNameFormat == mangles[i])
            {
                SendDlgItemMessage(HWindow, IDC_NAMEMANGLE, CB_SETCURSEL, i, 0);
                selected = TRUE;
            }
        }
        if (!selected)
            SendDlgItemMessage(HWindow, IDC_NAMEMANGLE, CB_SETCURSEL, 0, 0); // ONTHEDISK

        int resID2s[SIZE_ITEMS] = {IDS_SIZEMODE_BYTES, IDS_SIZEMODE_KB, IDS_SIZEMODE_MIXED}; // must correspond with TITLE_BAR_MODE_xxx
        selected = FALSE;
        for (i = 0; i < SIZE_ITEMS; i++)
        {
            SalComboAddStringU8(GetDlgItem(HWindow, IDC_SIZEFORMAT), LoadStr(resID2s[i]));
            if (!selected && Configuration.SizeFormat == sizes[i])
            {
                SendDlgItemMessage(HWindow, IDC_SIZEFORMAT, CB_SETCURSEL, i, 0);
                selected = TRUE;
            }
        }
        if (!selected)
            SendDlgItemMessage(HWindow, IDC_SIZEFORMAT, CB_SETCURSEL, 0, 0); // SIZE_FORMAT_BYTES
    }
    else
    {
        int index = (int)SendDlgItemMessage(HWindow, IDC_NAMEMANGLE, CB_GETCURSEL, 0, 0);
        if (index < 0 || index >= MANGLE_ITEMS)
            index = 0; // ONTHEDISK
        Configuration.FileNameFormat = mangles[index];

        index = (int)SendDlgItemMessage(HWindow, IDC_SIZEFORMAT, CB_GETCURSEL, 0, 0);
        if (index < 0 || index >= SIZE_ITEMS)
            index = 0; // SIZE_FORMAT_BYTES
        Configuration.SizeFormat = sizes[index];
    }

    ti.CheckBox(IDC_NOTHIDDENSYSTEM, Configuration.NotHiddenSystemFiles);
    ti.CheckBox(IDC_INCLUDEDIRS, Configuration.IncludeDirs);
    ti.CheckBox(IDC_DISABLEDANDD, Configuration.UseDragDropMinTime);
    ti.EditLine(IDE_DRAGDROPDELAY, Configuration.DragDropMinTime);
    ti.CheckBox(IDC_QUICKSEARCH_ALT, Configuration.QuickSearchEnterAlt);
    ti.CheckBox(IDC_QUICKSEARCH_FILTER, Configuration.QuickSearchFilter);
    ti.CheckBox(IDE_PRIMARYCTXMENU, Configuration.PrimaryContextMenu);
    ti.CheckBox(IDC_SHIFTFORHOTPATHS, Configuration.ShiftForHotPaths);
    ti.CheckBox(IDC_CLICKTORENAME, Configuration.ClickQuickRename);
    ti.CheckBox(IDC_SORTUSESLOCALE, Configuration.SortUsesLocale);
    ti.CheckBox(IDC_SORTDETECTNUMBERS, Configuration.SortDetectNumbers);
    ti.CheckBox(IDC_SORTNEWERONTOP, Configuration.SortNewerOnTop);
    ti.CheckBox(IDC_SORTDIRSBYEXT, Configuration.SortDirsByExt);
    ti.CheckBox(IDC_SORTDIRSBYNAME, Configuration.SortDirsByName);

    if (ti.Type == ttDataToWindow)
        EnableControls();
}

void CCfgPagePanels::EnableControls()
{
    BOOL useDDMin = IsDlgButtonChecked(HWindow, IDC_DISABLEDANDD);
    EnableWindow(GetDlgItem(HWindow, IDE_DRAGDROPDELAY), useDDMin);
}

INT_PTR
CCfgPagePanels::DialogProc(UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    switch (uMsg)
    {
    case WM_COMMAND:
    {
        if (HIWORD(wParam) == BN_CLICKED)
            EnableControls();
        break;
    }
    }
    return CCommonPropSheetPage::DialogProc(uMsg, wParam, lParam);
}

//
// ****************************************************************************
// CTaskListDialog
//

CTaskListDialog::CTaskListDialog(HWND parent) : CCommonDialog(HLanguage, IDD_TASKLIST, IDD_TASKLIST, parent)
{
    DisplayedVersion = 0;
}

void CTaskListDialog::Refresh()
{
    CALL_STACK_MESSAGE1("CTaskListDialog::Refresh()");

    HWND list = GetDlgItem(HWindow, IDC_SALAMLIST);
    if (list == NULL)
    {
        TRACE_E("Unexpected situation in CTaskListDialog::Refresh()");
        return;
    }

    // save the text of the previously selected item
    char oldSelected[250];
    int oldIndex = (int)SendMessage(list, LB_GETCURSEL, 0, 0);
    oldSelected[0] = 0; // feature 010: wide read so the UTF-8 compare below keeps matching
    if (oldIndex != LB_ERR)
    {
        WCHAR oldSelectedW[250];
        if (SendMessageW(list, LB_GETTEXT, oldIndex, (LPARAM)oldSelectedW) != LB_ERR &&
            SalWToU8(oldSelectedW, -1, oldSelected, 250) == 0)
            oldSelected[0] = 0;
    }

    SendMessage(list, LB_RESETCONTENT, 0, 0);

    CProcessListItem items[MAX_TL_ITEMS];
    int c = TaskList.GetItems(items, &DisplayedVersion);
    DWORD PID = GetCurrentProcessId();
    int i;
    for (i = 0; i < c; i++)
    {
        char date[50], time[50];
        if (SalGetTimeFormatU8(LOCALE_USER_DEFAULT, 0, &items[i].StartTime, NULL, time, 50) == 0)
        {
            sprintf(time, "%u:%02u:%02u", items[i].StartTime.wHour, items[i].StartTime.wMinute,
                    items[i].StartTime.wSecond);
        }
        if (SalGetDateFormatU8(LOCALE_USER_DEFAULT, DATE_SHORTDATE, &items[i].StartTime, NULL, date, 50) == 0)
        {
            sprintf(date, "%u.%u.%u", items[i].StartTime.wDay, items[i].StartTime.wMonth,
                    items[i].StartTime.wYear);
        }

        char buf[100];
        sprintf(buf, LoadStr(IDS_TASKLISTLINE), items[i].PID, date, time,
                (items[i].PID == PID ? LoadStr(IDS_TASKLISTCURLINE) : ""));
        SalListBoxAddStringU8(list, buf); // composed with localized UTF-8 text (feature 010)

        if (strcmp(buf, oldSelected) == 0)
            SendMessage(list, LB_SETCURSEL, i, 0);
    }
    if (SendMessage(list, LB_GETCURSEL, 0, 0) == LB_ERR)
        SendMessage(list, LB_SETCURSEL, 0, 0); // fallback
}

DWORD
CTaskListDialog::GetCurPID()
{
    HWND list = GetDlgItem(HWindow, IDC_SALAMLIST);
    if (list != NULL)
    {
        int i = (int)SendMessage(list, LB_GETCARETINDEX, 0, 0);
        // feature 465: LB_GETTEXT has no size - the line is measured first and read wide
        char buf[100];
        WCHAR bufW[100];
        LRESULT textLen = SendMessageW(list, LB_GETTEXTLEN, i, 0);
        if (textLen != LB_ERR && textLen < _countof(bufW) &&
            SendMessageW(list, LB_GETTEXT, i, (LPARAM)bufW) != LB_ERR &&
            SalWToCpBuf(CP_ACP, bufW, -1, buf, _countof(buf), NULL) >= 4)
        {
            char* s = buf + 4;
            char* end = s;
            while (*end != ' ' && *end != 0)
                end++;
            *end = 0;
            return atoi(s);
        }
    }
    return -1;
}

INT_PTR
CTaskListDialog::DialogProc(UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    CALL_STACK_MESSAGE4("CTaskListDialog::DialogProc(0x%X, 0x%IX, 0x%IX)", uMsg, wParam, lParam);
    switch (uMsg)
    {
    case WM_INITDIALOG:
    {
        Refresh();
        SetTimer(HWindow, IDT_UPDATETASKLIST, 200, NULL);
        break;
    }

    case WM_DESTROY:
    {
        KillTimer(HWindow, IDT_UPDATETASKLIST);
        break;
    }

    case WM_TIMER:
    {
        if (wParam == IDT_UPDATETASKLIST)
        {
            DWORD version;
            TaskList.GetItems(NULL, &version);
            if (version > DisplayedVersion)
                Refresh();
            return 0;
        }
        break;
    }

    case WM_COMMAND:
    {
        switch (LOWORD(wParam))
        {
        case IDB_BREAKTASK:
        {
            DWORD pid = GetCurPID();
            if (pid == GetCurrentProcessId())
            {
                SalMessageBox(HWindow, LoadStr(IDS_CURRENTPROCESSBREAK), LoadStr(IDS_ERRORTITLE),
                              MB_OK | MB_ICONEXCLAMATION);
                return 0;
            }
            if (pid != -1)
            {
                if (SalMessageBox(HWindow, LoadStr(IDS_CONFIRM_BREAK), LoadStr(IDS_QUESTION),
                                  MB_YESNO | MSGBOXEX_ESCAPEENABLED | MB_ICONQUESTION) == IDYES)
                {
                    if (!TaskList.FireEvent(TASKLIST_TODO_BREAK, pid))
                    {
                        TRACE_I("Unable to deliver break-message.");
                    }
                }
            }
            return 0;
        }

        case IDB_KILLTASK:
        {
            DWORD pid = GetCurPID();
            if (pid == GetCurrentProcessId())
            {
                if (SalMessageBox(HWindow, LoadStr(IDS_CURRENTPROCESSTERMINATE), LoadStr(IDS_QUESTION),
                                  MB_YESNO | MSGBOXEX_ESCAPEENABLED | MB_DEFBUTTON2 | MB_ICONQUESTION) == IDYES)
                {
                    TRACE_I("CTaskListDialog::DialogProc(IDB_KILLTASK): calling ExitProcess(668).");
                    // ExitProcess(668);
                    TerminateProcess(GetCurrentProcess(), 668); // harder exit (this call still performs some operations)
                }
                return 0;
            }
            if (pid != -1)
            {
                if (SalMessageBox(HWindow, LoadStr(IDS_CONFIRM_TERMINATE), LoadStr(IDS_QUESTION),
                                  MB_YESNO | MSGBOXEX_ESCAPEENABLED | MB_ICONQUESTION) == IDYES)
                {
                    if (!TaskList.FireEvent(TASKLIST_TODO_TERMINATE, pid))
                    {
                        TRACE_I("Unable to deliver terminate-message.");
                    }
                }
            }
            return 0;
        }

        case IDB_SHOWTASK:
        {
            DWORD pid = GetCurPID();
            if (pid != -1)
            {
                TaskList.FireEvent(TASKLIST_TODO_HIGHLIGHT, pid);
            }
            return 0;
        }

        case IDB_REFRESHLIST:
        {
            Refresh();
            return 0;
        }
        }
        break;
    }
    }
    return CCommonDialog::DialogProc(uMsg, wParam, lParam);
}

//
// ****************************************************************************
// CCfgPageKeyboard
//

CCfgPageKeyboard::CCfgPageKeyboard()
    : CCommonPropSheetPage(NULL, HLanguage, IDD_CFGPAGE_KEYBOARD, IDD_CFGPAGE_KEYBOARD, PSP_USETITLE, NULL)
{
}

INT_PTR
CCfgPageKeyboard::DialogProc(UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    CALL_STACK_MESSAGE4("CTaskListDialog::DialogProc(0x%X, 0x%IX, 0x%IX)", uMsg, wParam, lParam);
    switch (uMsg)
    {
    case WM_INITDIALOG:
    {
        int staticsArr[] = {IDC_STATIC_2, IDC_KEYBOARD_SHORTCUTS, 0};
        CondenseStaticTexts(HWindow, staticsArr);

        CHyperLink* hl = new CHyperLink(HWindow, IDC_KEYBOARD_SHORTCUTS);
        if (hl != NULL)
            hl->SetActionPostCommand(CM_HELP_KEYBOARD);
        //        hl->SetActionOpen("https://www.altap.cz/salam_en/features/keyboard.html"); // beware, one more occurrence
        break;
    }

    case WM_COMMAND:
    {
        if (LOWORD(wParam) == CM_HELP_KEYBOARD)
        {
            OpenHtmlHelp(NULL, HWindow, HHCDisplayContext, CM_HELP_KEYBOARD, FALSE);
            return 0;
        }
        break;
    }
    }
    return CCommonPropSheetPage::DialogProc(uMsg, wParam, lParam);
}

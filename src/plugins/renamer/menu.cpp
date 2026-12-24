// SPDX-FileCopyrightText: 2023 Open Salamander Authors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "precomp.h"

// ****************************************************************************
//
// CPluginInterfaceForMenuExt
//

DWORD
CPluginInterfaceForMenuExt::GetMenuItemState(int id, DWORD eventMask)
{
    CALL_STACK_MESSAGE3("CPluginInterfaceForMenuExt::GetMenuItemState(%d, 0x%X)",
                        id, eventMask);
    return 0;
}

BOOL CPluginInterfaceForMenuExt::ExecuteMenuItem(CSalamanderForOperationsAbstract* salamander, HWND parent,
                                                 int id, DWORD eventMask)
{
    CALL_STACK_MESSAGE3("CPluginInterfaceForMenuExt::ExecuteMenuItem(, , %d, 0x%X)",
                        id, eventMask);
    PARENT(parent);
    BOOL ret = FALSE;
    switch (id)
    {
    case MID_RENAME:
    {
        SG->GetConfigParameter(SALCFG_ALWAYSONTOP, &AlwaysOnTop, sizeof(AlwaysOnTop), NULL);
        // feature 207: the Renamer works below the panel's folder held in Root; a folder whose path
        // does not fit left Root empty and every item became "\name" - a file of that name in the root
        // of the current drive. Feature 529: Root holds REN_MAX_NAME bytes (it was MAX_PATH - a folder of
        // 260+ bytes, 90 CJK letters, was refused); refused now only beyond the longest path Windows takes
        char* root = (char*)malloc(REN_MAX_NAME);
        if (root == NULL)
        {
            Error(IDS_LOWMEM);
            break;
        }
        BOOL rootOk = SG->GetPanelPath(PANEL_SOURCE, root, REN_MAX_NAME, NULL, NULL) &&
                      SalPathFitsU8(root, SAL_PATHFIT_EXTENDED);
        free(root);
        if (!rootOk)
        {
            SetLastError(NO_ERROR); // the box adds a system reason when one is set - here there is none
            Error(IDS_TOOLONGPATH);
            break;
        }
        if (SG->GetPanelSelection(PANEL_SOURCE, NULL, NULL))
        {
            CRenamerDialogThread* t = new CRenamerDialogThread();
            if (t)
            {
                if (!t->Create(ThreadQueue))
                    delete t;
            }
            else
                Error(IDS_LOWMEM);
        }
        break;
    }

    case MID_UNDO:
    {
        SG->ShowMessageBox("Undo", LoadStrU8(IDS_PLUGINNAME), MSGBOX_INFO);
        break;
    }
    }
    return ret;
};

BOOL CPluginInterfaceForMenuExt::HelpForMenuItem(HWND parent, int id)
{
    if (id == MID_RENAME)
        SG->OpenHtmlHelp(parent, HHCDisplayContext, IDH_BATCHRENAME, FALSE);
    return id == MID_RENAME;
}

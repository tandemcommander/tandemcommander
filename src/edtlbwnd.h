// SPDX-FileCopyrightText: 2023 Open Salamander Authors
// SPDX-License-Identifier: GPL-2.0-or-later
// CommentsTranslationProject: TRANSLATED

#pragma once

#define EDTLBN_FIRST (0U - 3050U)
// the EDTLB_DISPINFO structure is sent
#define EDTLBN_GETDISPINFO (EDTLBN_FIRST - 1U)
//#define EDTLBN_MOVEITEM       (EDTLBN_FIRST - 2U)
#define EDTLBN_DELETEITEM (EDTLBN_FIRST - 3U)
#define EDTLBN_CONTEXTMENU (EDTLBN_FIRST - 4U)
#define EDTLBN_ENABLECOMMANDS (EDTLBN_FIRST - 6U)
#define EDTLBN_MOVEITEM2 (EDTLBN_FIRST - 7U)
#define EDTLBN_ICONCLICKED (EDTLBN_FIRST - 8U)

// itemID values are considered indexes and are handled as such during insert, move and delete
#define ELB_ITEMINDEXES 0x00000001
#define ELB_RIGHTARROW 0x00000002
#define ELB_ENABLECOMMANDS 0x00000004   // the control will send EDTLBN_ENABLECOMMANDS
#define ELB_SHOWICON 0x00000008         // each item has an icon
#define ELB_SPACEASICONCLICK 0x00000010 // the Space key generates EDTLBN_ICONCLICKED
#define ELB_PATHITEMS 0x00000020        // feature 468: the items are paths - a name too long is refused with the path message

// feature 524: the in-place edit takes MAX_PATH - 1 UTF-16 units (a path as Windows counts it); the
// buffer handed to the owner holds them whole in UTF-8 (one unit is at most 3 bytes; it was MAX_PATH
// bytes - 259 CJK letters, 777 bytes, could not pass). EDTLB_DISPINFO::BufferLen = EDTLB_BUFFER_SIZE - 1
#define EDTLB_BUFFER_SIZE (3 * MAX_PATH)
#define EDTLB_MAX_UNITS (MAX_PATH - 1)

// feature 468: posted to the list box when the open in-place edit holds a text that does not fit the
// owner's buffer (EDTLB_DISPINFO::Buffer, EDTLB_BUFFER_SIZE bytes) - shows the message, the edit stays open
#define WM_USER_EDTLB_TOOLONG (WM_APP + 429) // [0, 0]

enum CEdtLBEnum
{
    edtlbGetData,
    edtlbSetData,
};

typedef struct
{
    NMHDR Hdr;
    CEdtLBEnum ToDo;
    char* Buffer;
    HICON HIcon;
    int Index;
    int BufferLen;
    INT_PTR ItemID;
    BOOL Bold;    // should the text be printed bold?
                  //  BOOL          Up;            // for EDTLBN_MOVEITEM
    HWND HEdit;   // for EDTLBN_CONTEXTMENU
    POINT Point;  // for EDTLBN_CONTEXTMENU
    BYTE Enable;  // for EDTLBN_ENABLECOMMANDS, contains TLBHDRMASK_xxx
    int NewIndex; // for EDTLBN_MOVEITEM2
    BOOL Cut;     // feature 469: edtlbGetData - the owner's text is longer than Buffer and was shown cut
                  // (salelbtext.h); the in-place edit opens empty instead of with the cut text
} EDTLB_DISPINFO;

//******************************************************************************
//
// CEditListBox
//

class CEditListBox;

class CEditLBEdit : public CWindow
{
protected:
    CEditListBox* EditLB;

public:
    CEditLBEdit(CEditListBox* editLB);

protected:
    virtual LRESULT WindowProc(UINT uMsg, WPARAM wParam, LPARAM lParam);

    friend class CEditListBox;
};

class CToolbarHeader;

class CEditListBox : public CWindow
{
protected:
    CToolbarHeader* Header;
    CEditLBEdit* EditLine;
    HWND HDlg;
    EDTLB_DISPINFO DispInfo;
    char Buffer[EDTLB_BUFFER_SIZE]; // feature 524: was MAX_PATH
    int ItemsCount;
    BOOL SaveDisabled;
    // feature 468: the open edit's text does not fit the owner's buffer - nothing was handed to the
    // owner and the edit stays open (Enter, Tab, a click in the list, the focus leaving it); Esc
    // discards it as before
    BOOL EditRefused;
    BOOL RefusalPosted;  // a WM_USER_EDTLB_TOOLONG is on its way
    BOOL ShowingRefusal; // the refusal message is shown: the edit's loss of focus saves nothing
    // feature 468 (review 1): the index of the item the open edit belongs to - the edit is saved into
    // it, never into the item selected at the time of the save; while a refused edit is open the list
    // box takes no key and gives the focus to the edit
    int EditIndex;
    DWORD Flags;
    int DragAnchorIndex;
    HFONT HNormalFont;
    HFONT HBoldFont;

    RECT ButtonRect;
    BOOL ButtonPressed;
    BOOL ButtonDrag;

    //    DWORD          DragNotify;

    BOOL WaitForDrag; // after WM_LBUTTONDOWN DragAnchor is set
    POINT DragAnchor; // where WM_LBUTTONDOWN occurred (client coordinates)
    BOOL Dragging;    // break-away happened after WaitForDrag
    BOOL SelChanged;  // WM_LBUTTONDOWN changed the item
                      //    BOOL           MovedDuringDrag;

    HWND HMarkWindow; // if not NULL, drag&drop is enabled

public:
    // if the itemIndexes variable is set to TRUE, itemID values are treated as
    // indexes and are handled as such when inserting, moving and deleting
    CEditListBox(HWND hDlg, int ctrlID, DWORD flags = 0, CObjectOrigin origin = ooAllocated);
    ~CEditListBox();

    // adds an item and returns its index
    int AddItem(INT_PTR itemID = 0);
    // inserts an item and returns its index
    int InsertItem(INT_PTR itemID, int index);
    BOOL SetItemData(INT_PTR itemID = 0);
    // deletes the item at the specified index
    BOOL DeleteItem(int index);
    // deletes all items
    void DeleteAllItems();

    BOOL SetCurSel(int index);

    // returns index of the selected item - for a new item it is one more than
    // the number of items
    BOOL GetCurSel(int& index);
    // returns -1 for an empty item
    BOOL GetCurSelItemID(INT_PTR& itemID);
    BOOL GetItemID(int index, INT_PTR& itemID);

    // changes the ID of the specified item
    BOOL SetItemID(int index, INT_PTR itemID);

    int GetCount() { return ItemsCount; }

    // modifies the static control so it covers the entire window and adds a toolbar to it
    BOOL MakeHeader(int ctrlID);

    //    BOOL OnWMNotify(LPARAM lParam, LRESULT &result);
    void OnSelChanged();
    void OnDrawItem(LPARAM lParam);

    void OnNew();
    void OnDelete();
    void OnMoveUp();
    void OnMoveDown();
    void MoveItem(int newIndex);

    // returns which commands are enabled (can query the parent)
    BYTE GetEnabler();

    void RedrawFocusedItem();

    // start editing the current item
    void OnBeginEdit(int start = 0, int end = -1);
    void OnEndEdit();
    // returns TRUE if the user allows it; feature 468: a text whose UTF-8 form does not fit the
    // owner's buffer is not handed over - EditRefused is set and the caller keeps the edit open.
    // 'focusChange' = called because the edit loses the focus to 'focusTo': the dialog's Cancel
    // button -> the edit is given up (nothing stored, nothing asked); NULL (another program) -> kept
    // open without a message (asked again when the user leaves the edit next time)
    BOOL OnSaveEdit(BOOL focusChange = FALSE, HWND focusTo = NULL);
    void OnEditTooLong(); // WM_USER_EDTLB_TOOLONG
    // feature 468 (review 2): called by AddItem / InsertItem / SetItemData / DeleteItem / DeleteAllItems
    // before the list changes - keeps EditIndex on the edit's item or gives the edit up
    void OnItemsChanging(int index, int delta);
    void CreateFonts(); // feature 536: from the font of the control

    // draws the button after the edit line
    void PaintButton();
    void OnPressButton();

    // enables drag&drop of items; 'hMarkWindow' is the window where the drop marker will be drawn
    // if 'hMarkWindow' is set to NULL, drag&drop is disabled
    void EnableDrag(HWND hMarkWindow);

protected:
    virtual LRESULT WindowProc(UINT uMsg, WPARAM wParam, LPARAM lParam);

    int NotifyParent(void* nmhdr, UINT code, BOOL send = TRUE);
    void CommandParent(UINT code);

    friend class CEditLBEdit;
};

// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

//*****************************************************************************
//
// salshdelete.h
//
// Feature 518: the program's delete through the shell - to the Recycle Bin, or permanently -
// for the panel (CFilesWindow::DeleteThroughRecycleBin), the Find window (CFindDialog::OnDelete)
// and the masks mode of the worker (SalRecycleSingleItem).
//
// To the Recycle Bin (SHDEL_RECYCLE) nothing is ever deleted permanently: a progress sink given
// with each item stops the shell's operation before any item (or item of a folder's subtree) the
// shell would not recycle (PreDeleteItem without TSF_DELETE_RECYCLE_IF_POSSIBLE - a path too deep
// for the Recycle Bin); that item is set aside and the run goes on with the next item in a new
// operation. A Recycle Bin operation runs out of the program's process, in the system's own
// surrogate (dllhost.exe), which recycles as deep as Explorer (review 8 of 518); in the program's
// own process only when the system cannot start it. Lengths are those of Windows (salpathfits.h): a
// path the shell cannot parse is "too long" and never handed to it. The pure rules are in
// src/common/salshdelete.h (saltests).
//
//*****************************************************************************

#include "common/salshdelete.h"

#include <string>
#include <vector>

#define SHDEL_RECYCLE 0x01         // to the Recycle Bin; an item the shell would not recycle is set aside
#define SHDEL_PERMANENT 0x02       // permanently (after the user's Yes, or Shift+Delete)
#define SHDEL_SILENT 0x10          // no progress window (the worker has its own)
#define SHDEL_NOERRORUI 0x40       // the shell shows no error box of its own (the caller knows what to do; feature 542)
#define SHDEL_SYSTEMQUESTIONS 0x20 // permanent only: the shell asks its own "permanently delete?"

#define SHDEL_OP_ALL -1     // RunOperation: every pending item
#define SHDEL_OP_CLASSIC -2 // RunOperation: the pending items of a classic length (salpathfits.h)
#define SHDEL_OP_LIST -3    // RunOperation: the pending items of the given list

#define SHDEL_SIZE_NOTREAD 0xFFFFFFFFFFFFFFFFULL // CShellDelete::Sizes: not read yet
#define SHDEL_SIZE_NOFILE 0xFFFFFFFFFFFFFFFEULL  // CShellDelete::Sizes: no plain file (a folder, a link, unreadable)

class CShellDelete
{
public:
    CShellDelete();
    ~CShellDelete();

    // adds one item (a full UTF-8 / WTF-8 path, copied whole); FALSE = low memory
    BOOL Add(const char* pathU8);

    // deletes the items in state SALSHDEL_PENDING; 'mode' = SHDEL_RECYCLE or SHDEL_PERMANENT, with
    // SHDEL_SILENT / SHDEL_SYSTEMQUESTIONS; 'parent' owns the shell's windows, 'sewCaption' names
    // the helper window (CShellExecuteWnd) for diagnostics
    void Run(HWND parent, int mode, const char* sewCaption);

    int GetCount() const { return (int)Items.size(); }
    const char* GetPath(int i) const { return Items[i].PathU8; }
    int GetState(int i) const { return Items[i].State; }
    HRESULT GetError(int i) const { return Items[i].Error; }
    void SetState(int i, int state, HRESULT error = S_OK)
    {
        Items[i].State = state;
        Items[i].Error = error;
    }
    int Count(int state) const;      // items in 'state'
    BOOL UserCancelled() const { return Cancelled; }

    // feature 542: TRUE when the shell cannot be given every pending item: a path it would read as another
    // item's or cannot parse, or a folder holding a name it cannot handle (the walk has its limits: a
    // folder over them is left to the shell). Such a permanent delete is the program's own (saldelscript.h).
    BOOL ShellCannotHandleAny();

    // one trace line with the counts of the states ('site' names the caller)
    void Trace(const char* site) const;

protected:
    struct CItem
    {
        char* PathU8;
        WCHAR* PathW; // NULL = the path does not convert (WTF-8 strict)
        int State;
        HRESULT Error;
        BOOL SetAsideInBatch; // set aside in an operation of several items where nothing was done
                              // (the shell may have refused it because of another item)
        BOOL RefusedSelf;     // in its last operation the shell refused the item itself, not something it holds
    };
    std::vector<CItem> Items;
    BOOL Cancelled;
    BOOL Stopped;      // an operation was aborted without a cancel code or the veto: no more operations
    HRESULT StopError; // its result when it failed
    std::vector<std::string> VolumeKeys;      // Recycle: the volume of each item ("" = unknown)
    std::vector<std::string> RefusingVolumes; // Recycle: volumes known to take nothing into the bin
    std::vector<std::pair<std::string, unsigned __int64>> SizeLimits; // Recycle: volume -> the smallest
                                                                      // file refused there itself
    std::vector<unsigned __int64> Sizes; // Recycle: file sizes read on demand (SHDEL_SIZE_*)
    std::vector<std::pair<std::string, int>> DepthLimits; // Recycle: volume -> the shortest deepest path
                                                          // of a folder refused because of it
    std::vector<char> DepthTried;                         // Recycle: the item was walked for that
    // Recycle: the operations run in the system's surrogate (dllhost.exe); depths are the UTF-16 units
    // of the short (8.3) form of a path then, else of the path (common/salshdelete.h)
    BOOL OutOfProcess;
    std::vector<int> Depths; // Recycle: the depth of each item, read once (0 = not yet)

    // Recycle: the depth of item 'i' in the measure of the process the operations run in
    int ItemDepth(int i);
    // Recycle: item 'i' is within the depth the Recycle Bin is known to take
    BOOL WithinKnownDepth(int i) { return ItemDepth(i) <= SalShDelDepthKnownMax(); }
    // Recycle: the operations go on in the program's own process (the surrogate did not start)
    void LeaveSurrogate();

    // one shell operation over the pending items 'only' selects (SHDEL_OP_*, or the index of one
    // item); TRUE = items are pending again (after a set-aside one)
    BOOL RunOperation(HWND owner, int mode, int only, const std::vector<int>* list = NULL);
    // Recycle, feature 542: the folders holding a name the shell cannot handle ('dot.'), each in an
    // operation of its own without the shell's error box; one it gives up on is set aside
    void RunFoldersWithAlteredNames(HWND owner, int mode);
    // Recycle: the items within the known depth, then the deeper ones, then the retries
    void RunRecycle(HWND owner, int mode);
    // Recycle: one item alone; refused alone in a way only its volume explains -> the volume is
    // remembered and its other pending items are set aside (SalShDelVolumeRefuses)
    void RunAlone(HWND owner, int mode, int i, BOOL probeSmallest = TRUE);
    // Recycle: the size of item 'i' when it is a plain file (read once)
    BOOL ItemFileSize(int i, unsigned __int64* size);
    // Recycle: the pending items on a volume known to take nothing are set aside
    void SetAsideOnRefusingVolumes();
    // Recycle: after a batch operation - a folder refused because of a path inside it gives its volume
    // a depth limit; the batch's pending folders holding a path that long are set aside
    void LearnDepth(const std::vector<int>& batch);
    // Recycle: TRUE when item 'i' is on a volume known to take nothing into the Recycle Bin
    BOOL OnRefusingVolume(int i); // ... or a file at least as large as one its volume refused
};

// TRUE when Windows' own setting "Display delete confirmation dialog" is on - then the program asks
// before a Recycle Bin delete, as the shell asked before (the shell's own questions are off, 518)
BOOL SalWindowsConfirmsRecycle();

// asks once about the items set aside (the Recycle Bin cannot take them): "delete permanently?";
// Yes = they become pending (the caller runs SHDEL_PERMANENT) and TRUE; No = they are declined, FALSE
BOOL SalAskDeleteSetAside(HWND parent, CShellDelete& del);

// names the items that are still there and the user neither declined nor cancelled (up to 20, then
// "... and N more"), with the system's reason when it gave one; nothing when there are none
void SalReportShellDelete(HWND parent, CShellDelete& del);

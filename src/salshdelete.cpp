// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

// Feature 518: the program's delete through the shell (see salshdelete.h). Measurements behind
// every rule here: specs/518-path-length-recycle-bin/fix-log.md.

#include "precomp.h"

#include <shobjidl.h>
#include <algorithm>
#include <climits>
#include <string>

#include "salshdelete.h"
#include "common/salpathfits.h"

//
// ****************************************************************************
// the progress sink of one item (the shell calls it for the item and its whole subtree)
//

class CShellDeleteItemSink : public IFileOperationProgressSink
{
public:
    LONG Ref;
    int Index;            // the item's index in CShellDelete
    int* LastPre;         // shared by the sinks of one operation: the item of the last PreDeleteItem
    BOOL VetoNonRecycled; // SHDEL_RECYCLE: stop the operation before an item the shell would destroy
    BOOL SawPre;
    BOOL Vetoed;
    BOOL CancelSeen;
    HRESULT FirstError;

    CShellDeleteItemSink(int index, int* lastPre, BOOL vetoNonRecycled)
    {
        Ref = 1;
        Index = index;
        LastPre = lastPre;
        VetoNonRecycled = vetoNonRecycled;
        SawPre = FALSE;
        Vetoed = FALSE;
        CancelSeen = FALSE;
        FirstError = S_OK;
    }

    STDMETHODIMP QueryInterface(REFIID riid, void** ppv)
    {
        if (ppv == NULL)
            return E_POINTER;
        if (riid == IID_IUnknown || riid == IID_IFileOperationProgressSink)
        {
            *ppv = (IFileOperationProgressSink*)this;
            AddRef();
            return S_OK;
        }
        *ppv = NULL;
        return E_NOINTERFACE;
    }
    STDMETHODIMP_(ULONG) AddRef() { return InterlockedIncrement(&Ref); }
    STDMETHODIMP_(ULONG) Release()
    {
        LONG r = InterlockedDecrement(&Ref);
        if (r == 0)
            delete this;
        return r;
    }

    STDMETHODIMP StartOperations() { return S_OK; }
    STDMETHODIMP FinishOperations(HRESULT) { return S_OK; }
    STDMETHODIMP PreRenameItem(DWORD, IShellItem*, LPCWSTR) { return S_OK; }
    STDMETHODIMP PostRenameItem(DWORD, IShellItem*, LPCWSTR, HRESULT, IShellItem*) { return S_OK; }
    STDMETHODIMP PreMoveItem(DWORD, IShellItem*, IShellItem*, LPCWSTR) { return S_OK; }
    STDMETHODIMP PostMoveItem(DWORD, IShellItem*, IShellItem*, LPCWSTR, HRESULT, IShellItem*) { return S_OK; }
    STDMETHODIMP PreCopyItem(DWORD, IShellItem*, IShellItem*, LPCWSTR) { return S_OK; }
    STDMETHODIMP PostCopyItem(DWORD, IShellItem*, IShellItem*, LPCWSTR, HRESULT, IShellItem*) { return S_OK; }

    STDMETHODIMP PreDeleteItem(DWORD flags, IShellItem*)
    {
        SawPre = TRUE;
        *LastPre = Index;
        // a long-path-aware program's Recycle Bin takes paths up to about 259 units; for a longer
        // one (or a folder holding one, a drive without a Recycle Bin, a file over the bin's size)
        // the shell deletes permanently and says so only by this flag missing - and once it
        // destroyed one item it destroys every later item of the operation. An error here stops
        // the operation before the item (measured: nothing of it is touched, no shell UI; for a
        // folder the shell first offers the folder with the flag, then its first child without it,
        // and the veto stops it there); success codes do not stop the delete.
        if (VetoNonRecycled && (flags & TSF_DELETE_RECYCLE_IF_POSSIBLE) == 0)
        {
            Vetoed = TRUE;
            return SALSHDEL_VETO_HR;
        }
        return S_OK;
    }
    STDMETHODIMP PostDeleteItem(DWORD, IShellItem*, HRESULT hr, IShellItem*)
    {
        if (SalShDelIsCancelCode(hr))
            CancelSeen = TRUE;
        else if (FAILED(hr) && !(Vetoed && hr == SALSHDEL_VETO_HR) && !FAILED(FirstError))
            FirstError = hr; // also a genuine "name too long" of the shell when this sink did not veto
        return S_OK;
    }

    STDMETHODIMP PreNewItem(DWORD, IShellItem*, LPCWSTR) { return S_OK; }
    STDMETHODIMP PostNewItem(DWORD, IShellItem*, LPCWSTR, LPCWSTR, DWORD, HRESULT, IShellItem*) { return S_OK; }
    STDMETHODIMP UpdateProgress(UINT, UINT) { return S_OK; }
    STDMETHODIMP ResetTimer() { return S_OK; }
    STDMETHODIMP PauseTimer() { return S_OK; }
    STDMETHODIMP ResumeTimer() { return S_OK; }
};

// the shell (and the shell extensions it loads) may crash; the former SHFileOperation call was
// guarded the same way
static HRESULT ShellDeletePerformAux(IFileOperation* op)
{
    __try
    {
        return op->PerformOperations();
    }
    __except (CCallStack::HandleException(GetExceptionInformation(), 5))
    {
        FGIExceptionHasOccured++;
    }
    return E_UNEXPECTED;
}

// TRUE unless the item is known to be gone (fails closed: an item that cannot be checked is "there")
static BOOL ShellDeleteItemExists(const char* pathU8)
{
    if (SalGetFileAttributes(pathU8) != INVALID_FILE_ATTRIBUTES)
        return TRUE;
    DWORD err = GetLastError();
    return err != ERROR_FILE_NOT_FOUND && err != ERROR_PATH_NOT_FOUND;
}

// TRUE when the path names exactly one item for the shell: no component ends with a space or a dot
// (the shell trims them and would delete ANOTHER item - the panel and the worker refused such names
// before 518; the Find window handed them over)
static BOOL ShellDeletePathIsExact(const char* pathU8)
{
    std::string copy;
    try
    {
        copy = pathU8;
    }
    catch (...)
    {
        return FALSE;
    }
    if (copy.empty())
        return FALSE;
    return PathContainsValidComponents((char*)copy.c_str(), FALSE);
}

//
// ****************************************************************************
// CShellDelete
//

CShellDelete::CShellDelete()
{
    Cancelled = FALSE;
    Stopped = FALSE;
    StopError = S_OK;
}

CShellDelete::~CShellDelete()
{
    for (size_t i = 0; i < Items.size(); i++)
    {
        free(Items[i].PathU8);
        free(Items[i].PathW);
    }
}

BOOL CShellDelete::Add(const char* pathU8)
{
    CItem item;
    item.PathU8 = _strdup(pathU8);
    if (item.PathU8 == NULL)
        return FALSE;
    // feature 066: strict WTF-8 conversion; a path that does not convert is never guessed at
    item.PathW = SalU8ToWAlloc(pathU8);
    item.State = SALSHDEL_PENDING;
    item.Error = S_OK;
    item.SetAsideInBatch = FALSE;
    try
    {
        Items.push_back(item);
    }
    catch (...)
    {
        free(item.PathU8);
        free(item.PathW);
        return FALSE;
    }
    return TRUE;
}

int CShellDelete::Count(int state) const
{
    int n = 0;
    for (size_t i = 0; i < Items.size(); i++)
        if (Items[i].State == state)
            n++;
    return n;
}

void CShellDelete::Trace(const char* site) const
{
    TRACE_I("ShellDelete(" << site << "): items=" << GetCount() << " done=" << Count(SALSHDEL_DONE)
                           << " setAside=" << Count(SALSHDEL_SETASIDE) << " tooLong=" << Count(SALSHDEL_TOOLONG)
                           << " failed=" << Count(SALSHDEL_FAILED) << " cancelled=" << Count(SALSHDEL_CANCELLED)
                           << " declined=" << Count(SALSHDEL_DECLINED) << " pending=" << Count(SALSHDEL_PENDING)
                           << " stopped=" << Stopped);
}

BOOL CShellDelete::RunOperation(HWND owner, int mode, int only)
{
    BOOL recycle = (mode & SHDEL_RECYCLE) != 0;
    int count = GetCount();
    std::vector<int> sel; // the items of this operation
    std::vector<CSalShDelSeen> seen;
    std::vector<CShellDeleteItemSink*> sinks;
    std::vector<int> states;
    std::vector<HRESULT> errors;
    try
    {
        for (int i = 0; i < count; i++)
        {
            if (Items[i].State != SALSHDEL_PENDING)
                continue;
            if (only >= 0 ? i != only : (only == SHDEL_OP_CLASSIC && !SalPathFitsU8(Items[i].PathU8, SAL_PATHFIT_CLASSIC)))
                continue;
            sel.push_back(i);
        }
        seen.resize(sel.size());
        sinks.resize(sel.size(), NULL);
        states.resize(sel.size());
        errors.resize(sel.size());
    }
    catch (...)
    {
        return FALSE; // low memory: the pending items stay pending -> Run marks them failed
    }
    int n = (int)sel.size();
    if (n == 0)
        return FALSE;
    for (int k = 0; k < n; k++)
    {
        memset(&seen[k], 0, sizeof(seen[k]));
        seen[k].FirstError = S_OK;
        seen[k].StillExists = TRUE;
        states[k] = Items[sel[k]].State;
        errors[k] = Items[sel[k]].Error;
    }

    IFileOperation* op = NULL;
    HRESULT hr = CoCreateInstance(CLSID_FileOperation, NULL, CLSCTX_ALL, IID_PPV_ARGS(&op));
    if (SUCCEEDED(hr) && op != NULL)
    {
        DWORD flags;
        if (recycle)
            flags = FOF_ALLOWUNDO | FOFX_RECYCLEONDELETE | FOF_NOCONFIRMATION; // the program asks (518)
        else
            flags = (mode & SHDEL_SYSTEMQUESTIONS) ? 0 : FOF_NOCONFIRMATION;
        if (mode & SHDEL_SILENT)
            flags |= FOF_SILENT;
        // never FOF_NOERRORUI: the shell's own Retry / Skip / Cancel (a file in use) stays
        hr = op->SetOperationFlags(flags); // without its flags (Recycle!) the operation never runs
        if (SUCCEEDED(hr) && owner != NULL)
            op->SetOwnerWindow(owner);
    }
    else if (SUCCEEDED(hr))
        hr = E_FAIL;
    if (FAILED(hr))
    {
        TRACE_E("CShellDelete: the shell operation could not be prepared: 0x" << std::hex << hr << std::dec);
        if (op != NULL)
            op->Release();
        for (int k = 0; k < n; k++)
        {
            Items[sel[k]].State = SALSHDEL_FAILED;
            Items[sel[k]].Error = hr;
        }
        return FALSE;
    }

    int lastPre = -1;
    int inOperation = 0;
    for (int k = 0; k < n; k++)
    {
        int i = sel[k];
        IShellItem* item = NULL;
        HRESULT hrItem = SHCreateItemFromParsingName(Items[i].PathW, NULL, IID_PPV_ARGS(&item));
        if (FAILED(hrItem) || item == NULL)
        {
            // the shell cannot name it: never handed over (gone already - e.g. a selected item
            // inside a selected folder recycled before - is done)
            if (!ShellDeleteItemExists(Items[i].PathU8))
                Items[i].State = SALSHDEL_DONE;
            else
            {
                Items[i].State = SALSHDEL_FAILED;
                Items[i].Error = FAILED(hrItem) ? hrItem : E_FAIL;
            }
            continue;
        }
        CShellDeleteItemSink* sink = NULL;
        try
        {
            sink = new CShellDeleteItemSink(i, &lastPre, recycle);
        }
        catch (...)
        {
            sink = NULL; // low memory: this item is not handed over (failed)
        }
        hrItem = sink != NULL ? op->DeleteItem(item, sink) : E_OUTOFMEMORY;
        item->Release();
        if (FAILED(hrItem))
        {
            if (sink != NULL)
                sink->Release();
            Items[i].State = SALSHDEL_FAILED;
            Items[i].Error = hrItem;
            continue;
        }
        sinks[k] = sink;
        seen[k].InOperation = TRUE;
        inOperation++;
    }

    BOOL again = FALSE;
    if (inOperation > 0)
    {
        hr = ShellDeletePerformAux(op);
        BOOL aborted = FALSE;
        op->GetAnyOperationsAborted(&aborted);

        BOOL anyVeto = FALSE;
        for (int k = 0; k < n; k++)
        {
            if (!seen[k].InOperation)
                continue;
            seen[k].SawPre = sinks[k]->SawPre;
            seen[k].Vetoed = sinks[k]->Vetoed;
            seen[k].CancelPoint = sinks[k]->CancelSeen || lastPre == sel[k];
            seen[k].FirstError = sinks[k]->FirstError;
            seen[k].StillExists = ShellDeleteItemExists(Items[sel[k]].PathU8);
            if (seen[k].Vetoed)
                anyVeto = TRUE;
        }
        BOOL cancelled = SalShDelOperationCancelled(hr);
        if (cancelled)
            Cancelled = TRUE;
        else if (SalShDelOperationStopped(hr, aborted, anyVeto))
        {
            Stopped = TRUE;
            StopError = FAILED(hr) ? hr : S_OK;
        }
        again = SalShDelAfterOperation(states.data(), errors.data(), seen.data(), n, cancelled);
        BOOL anyDone = FALSE;
        for (int k = 0; k < n; k++)
            if (seen[k].InOperation && states[k] == SALSHDEL_DONE)
                anyDone = TRUE;
        for (int k = 0; k < n; k++)
        {
            if (!seen[k].InOperation)
                continue;
            CItem& it = Items[sel[k]];
            it.State = states[k];
            it.Error = errors[k];
            // a failure the operation's result explains better than "still there"
            if (it.State == SALSHDEL_FAILED && !FAILED(it.Error) && FAILED(hr) && hr != SALSHDEL_VETO_HR &&
                !SalShDelIsCancelCode(hr))
                it.Error = hr;
            // set aside where nothing was done, among other items: maybe because of another item
            if (it.State == SALSHDEL_SETASIDE && inOperation > 1 && !anyDone)
                it.SetAsideInBatch = TRUE;
        }
        if (hr != S_OK || aborted)
            TRACE_I("CShellDelete: PerformOperations: 0x" << std::hex << hr << std::dec << " aborted=" << aborted
                                                          << " veto=" << anyVeto << " items=" << inOperation);
    }

    // the operation holds the sinks until it is released
    op->Release();
    for (int k = 0; k < n; k++)
        if (sinks[k] != NULL)
            sinks[k]->Release();
    return again && !Stopped;
}

void CShellDelete::RunRecycle(HWND owner, int mode)
{
    int m = SHDEL_RECYCLE | (mode & SHDEL_SILENT);

    // 1) The items of a classic length together. After an item set aside the next operation takes
    //    the items the shell did not reach.
    while (!Cancelled && !Stopped && RunOperation(owner, m, SHDEL_OP_CLASSIC))
        ;

    // 2) The longer items, each in an operation of its own (a FILE the system cannot recycle makes it
    //    delete every item of its operation permanently - measured), shortest first. Once a FILE of
    //    L units is set aside, the longer files are set aside without asking the shell again: the
    //    system's limit is a length (259 units in a fresh process, up to ~290 after a first
    //    recycle), and one operation per file took about 2 s (review 1 of 518: 1,000 such files
    //    would have taken half an hour before the question). Folders go one by one (their limit is
    //    the depth of what they hold).
    std::vector<int> longItems;
    try
    {
        for (int i = 0; i < GetCount(); i++)
            if (Items[i].State == SALSHDEL_PENDING)
                longItems.push_back(i);
        std::vector<int> units(GetCount(), 0);
        for (int i : longItems)
            units[i] = SalUtf16UnitsU8(Items[i].PathU8);
        std::stable_sort(longItems.begin(), longItems.end(), [&units](int a, int b) { return units[a] < units[b]; });
        int fileLimit = INT_MAX;
        for (int i : longItems)
        {
            if (Cancelled || Stopped)
                break;
            if (Items[i].State != SALSHDEL_PENDING)
                continue;
            DWORD attr = SalGetFileAttributes(Items[i].PathU8);
            BOOL isFile = attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_DIRECTORY) == 0;
            if (isFile && units[i] >= fileLimit)
            {
                Items[i].State = SALSHDEL_SETASIDE;
                continue;
            }
            RunOperation(owner, m, i);
            if (isFile && Items[i].State == SALSHDEL_SETASIDE && units[i] < fileLimit)
                fileLimit = units[i];
        }
    }
    catch (...)
    {
        TRACE_E("CShellDelete::RunRecycle: low memory"); // what is left pending is reported by Run
    }

    // 3) Once more, alone, each item set aside in an operation where nothing was done among other
    //    items: the shell may have refused it because of another item of that operation.
    for (int i = 0; i < GetCount() && !Cancelled && !Stopped; i++)
    {
        if (Items[i].State == SALSHDEL_SETASIDE && Items[i].SetAsideInBatch)
        {
            Items[i].State = SALSHDEL_PENDING;
            Items[i].SetAsideInBatch = FALSE;
            RunOperation(owner, m, i);
        }
    }
}

void CShellDelete::Run(HWND parent, int mode, const char* sewCaption)
{
    CALL_STACK_MESSAGE3("CShellDelete::Run(, %d, %s)", mode, sewCaption);

    for (int i = 0; i < GetCount(); i++)
    {
        if (Items[i].State != SALSHDEL_PENDING)
            continue;
        if (Items[i].PathW == NULL || !ShellDeletePathIsExact(Items[i].PathU8))
        {
            // does not convert, or the shell would trim it to another item's name: never handed over
            Items[i].State = SALSHDEL_FAILED;
            Items[i].Error = HRESULT_FROM_WIN32(ERROR_INVALID_NAME);
        }
        else if (!SalPathFitsU8(Items[i].PathU8, SAL_PATHFIT_SHELLITEM))
        {
            Items[i].State = SALSHDEL_TOOLONG; // longer than the shell parses
            Items[i].Error = HRESULT_FROM_WIN32(ERROR_FILENAME_EXCED_RANGE);
        }
        else if (mode & SHDEL_RECYCLE)
        {
            // a drive without a Recycle Bin (the panel's rule, feature 062): the shell would delete
            // every item of the operation permanently - set aside without asking it (review 1 of 518:
            // a hundred network items in the Find window took a hundred operations)
            UINT type = MyGetDriveType(Items[i].PathU8);
            if (type == DRIVE_REMOVABLE || type == DRIVE_REMOTE || type == DRIVE_CDROM || type == DRIVE_RAMDISK)
                Items[i].State = SALSHDEL_SETASIDE;
        }
    }
    if (Count(SALSHDEL_PENDING) == 0)
        return;

    // the worker thread has no COM; the main thread has an apartment already (S_FALSE). IFileOperation
    // needs a single-threaded apartment: in another one nothing is deleted (reported)
    HRESULT co = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    if (FAILED(co))
    {
        TRACE_E("CShellDelete: CoInitializeEx failed: 0x" << std::hex << co << std::dec);
        for (int i = 0; i < GetCount(); i++)
        {
            if (Items[i].State == SALSHDEL_PENDING)
            {
                Items[i].State = SALSHDEL_FAILED;
                Items[i].Error = co;
            }
        }
        return;
    }

    {
        CShellExecuteWnd shellExecuteWnd;
        HWND owner = shellExecuteWnd.Create(parent, "%s", sewCaption != NULL ? sewCaption : "SEW: CShellDelete::Run");

        if (mode & SHDEL_RECYCLE)
            RunRecycle(owner, mode);
        else
            RunOperation(owner, SHDEL_PERMANENT | (mode & (SHDEL_SILENT | SHDEL_SYSTEMQUESTIONS)), SHDEL_OP_ALL);

        // anything still pending was not reached (a cancel; an operation that stopped; low memory)
        for (int i = 0; i < GetCount(); i++)
        {
            if (Items[i].State == SALSHDEL_PENDING)
            {
                Items[i].State = Cancelled ? SALSHDEL_CANCELLED : SALSHDEL_FAILED;
                Items[i].Error = Cancelled ? S_OK : StopError;
            }
        }
    }

    CoUninitialize();
}

//
// ****************************************************************************
// questions and the report
//

BOOL SalWindowsConfirmsRecycle()
{
    SHELLFLAGSTATE sfs;
    memset(&sfs, 0, sizeof(sfs));
    SHGetSettings(&sfs, SSF_NOCONFIRMRECYCLE);
    return !sfs.fNoConfirmRecycle;
}

// a path as a question or a report shows it: whole, or - when it is very long - its beginning and
// its end, cut at whole characters (SalShDelDisplayCut)
static void ShellDeleteAppendPath(std::string& text, const char* path)
{
    int headBytes, tailStart;
    if (SalShDelDisplayCut(path, 400, 120, 200, &headBytes, &tailStart))
    {
        text.append(path, headBytes);
        text += "...";
        text += path + tailStart;
    }
    else
        text += path;
}

// the names of the items in the states 'isListed' accepts: up to SALSHDEL_MAX_LISTED lines (a line =
// the path, with the system's reason when 'withReason' and one is known), then "... and N more"
static std::string ShellDeleteListText(CShellDelete& del, BOOL (*isListed)(int state), BOOL withReason, int* total)
{
    std::string text;
    int n = 0;
    for (int i = 0; i < del.GetCount(); i++)
        if (isListed(del.GetState(i)))
            n++;
    *total = n;
    int listed = SalShDelListedCount(n);
    int done = 0;
    for (int i = 0; i < del.GetCount() && done < listed; i++)
    {
        if (!isListed(del.GetState(i)))
            continue;
        ShellDeleteAppendPath(text, del.GetPath(i));
        HRESULT err = del.GetError(i);
        if (withReason && FAILED(err))
        {
            // a Win32 error by its own number (its text), any other HRESULT as it is
            DWORD code = HRESULT_FACILITY(err) == FACILITY_WIN32 ? (DWORD)HRESULT_CODE(err) : (DWORD)err;
            text += "\n    ";
            text += GetErrorText(code);
        }
        text += "\n";
        done++;
    }
    if (n > listed)
    {
        char more[200];
        _snprintf_s(more, _TRUNCATE, LoadStrU8(IDS_SHDEL_ANDMORE), n - listed);
        text += more;
        text += "\n";
    }
    while (!text.empty() && text.back() == '\n')
        text.pop_back();
    return text;
}

static BOOL ShellDeleteIsSetAside(int state) { return state == SALSHDEL_SETASIDE; }
static BOOL ShellDeleteIsReported(int state) { return SalShDelIsReported(state); }

// 'format' with one %s (and a %d before it when 'withCount') filled with the list; heap, whole
static std::string ShellDeleteFormat(const char* format, BOOL withCount, int count, const std::string& list)
{
    std::string out;
    for (const char* s = format; *s != 0; s++)
    {
        if (s[0] == '%' && s[1] == 's')
        {
            out += list;
            s++;
        }
        else if (s[0] == '%' && s[1] == 'd' && withCount)
        {
            out += std::to_string(count);
            s++;
        }
        else if (s[0] == '%' && s[1] == '%')
        {
            out += '%';
            s++;
        }
        else
            out += *s;
    }
    return out;
}

BOOL SalAskDeleteSetAside(HWND parent, CShellDelete& del)
{
    int total = 0;
    std::string list;
    std::string text;
    try
    {
        list = ShellDeleteListText(del, ShellDeleteIsSetAside, FALSE, &total);
        if (total == 0)
            return FALSE;
        text = ShellDeleteFormat(LoadStrU8(IDS_SHDEL_SETASIDE), FALSE, 0, list);
    }
    catch (...)
    {
        total = -1; // low memory: no question can be shown - the items are declined (nothing deleted)
    }
    int res = IDNO;
    if (total > 0)
        res = SalMessageBox(parent, text.c_str(), LoadStrU8(IDS_QUESTION),
                            MSGBOXEX_YESNO | MSGBOXEX_ICONEXCLAMATION | MSGBOXEX_DEFBUTTON2 | MSGBOXEX_ESCAPEENABLED);
    for (int i = 0; i < del.GetCount(); i++)
        if (del.GetState(i) == SALSHDEL_SETASIDE)
            del.SetState(i, res == IDYES ? SALSHDEL_PENDING : SALSHDEL_DECLINED);
    return res == IDYES;
}

void SalReportShellDelete(HWND parent, CShellDelete& del)
{
    try
    {
        int total = 0;
        std::string list = ShellDeleteListText(del, ShellDeleteIsReported, TRUE, &total);
        if (total == 0)
            return;
        std::string text = ShellDeleteFormat(LoadStrU8(IDS_SHDEL_NOTDELETED), TRUE, total, list);
        SalMessageBox(parent, text.c_str(), LoadStrU8(IDS_ERRORTITLE), MB_OK | MB_ICONEXCLAMATION);
    }
    catch (...)
    {
        TRACE_E("SalReportShellDelete: low memory");
    }
}

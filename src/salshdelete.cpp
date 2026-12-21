// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

// Feature 518: the program's delete through the shell (see salshdelete.h). Measurements behind
// every rule here: specs/518-path-length-recycle-bin/fix-log.md.

#include "precomp.h"

#include <shobjidl.h>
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
    BOOL VetoNonRecycled; // SHDEL_RECYCLE: stop the operation before an item the shell would destroy
    BOOL Vetoed;
    HRESULT FirstError;

    CShellDeleteItemSink(BOOL vetoNonRecycled)
    {
        Ref = 1;
        VetoNonRecycled = vetoNonRecycled;
        Vetoed = FALSE;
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
        // a long-path-aware program's Recycle Bin takes paths up to about 259 units; for a longer
        // one (or a folder holding one) the shell deletes permanently and says so only by this flag
        // missing - and once it destroyed one item it destroys every later item of the operation.
        // An error here stops the operation before the item (measured: nothing of it is touched,
        // no shell UI); success codes do not stop the delete.
        if (VetoNonRecycled && (flags & TSF_DELETE_RECYCLE_IF_POSSIBLE) == 0)
        {
            Vetoed = TRUE;
            return SALSHDEL_VETO_HR;
        }
        return S_OK;
    }
    STDMETHODIMP PostDeleteItem(DWORD, IShellItem*, HRESULT hr, IShellItem*)
    {
        if (FAILED(hr) && hr != SALSHDEL_VETO_HR && !SalShDelIsCancelCode(hr) && !FAILED(FirstError))
            FirstError = hr;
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
// guarded the same way (DeleteThroughRecycleBinAuxW)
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

//
// ****************************************************************************
// CShellDelete
//

CShellDelete::CShellDelete()
{
    Cancelled = FALSE;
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
                           << " declined=" << Count(SALSHDEL_DECLINED) << " pending=" << Count(SALSHDEL_PENDING));
}

BOOL CShellDelete::RunOperation(HWND owner, int mode, int only)
{
    BOOL recycle = (mode & SHDEL_RECYCLE) != 0;
    int count = GetCount();
    std::vector<CSalShDelSeen> seen;
    std::vector<CShellDeleteItemSink*> sinks;
    std::vector<int> states;
    std::vector<HRESULT> errors;
    try
    {
        seen.resize(count);
        sinks.resize(count, NULL);
        states.resize(count);
        errors.resize(count);
    }
    catch (...)
    {
        return FALSE; // low memory: the pending items stay pending -> the caller marks them failed
    }
    for (int i = 0; i < count; i++)
    {
        seen[i].InOperation = FALSE;
        seen[i].Vetoed = FALSE;
        seen[i].FirstError = S_OK;
        seen[i].StillExists = TRUE;
        states[i] = Items[i].State;
        errors[i] = Items[i].Error;
    }

    IFileOperation* op = NULL;
    HRESULT hr = CoCreateInstance(CLSID_FileOperation, NULL, CLSCTX_ALL, IID_PPV_ARGS(&op));
    if (FAILED(hr) || op == NULL)
    {
        TRACE_E("CShellDelete: CoCreateInstance(CLSID_FileOperation) failed: 0x" << std::hex << hr << std::dec);
        for (int i = 0; i < count; i++)
        {
            if (Items[i].State == SALSHDEL_PENDING)
            {
                Items[i].State = SALSHDEL_FAILED;
                Items[i].Error = FAILED(hr) ? hr : E_FAIL;
            }
        }
        return FALSE;
    }

    DWORD flags;
    if (recycle)
        flags = FOF_ALLOWUNDO | FOFX_RECYCLEONDELETE | FOF_NOCONFIRMATION; // the program asks (518)
    else
        flags = (mode & SHDEL_SYSTEMQUESTIONS) ? 0 : FOF_NOCONFIRMATION;
    if (mode & SHDEL_SILENT)
        flags |= FOF_SILENT;
    // never FOF_NOERRORUI: the shell's own Retry / Skip / Cancel (a file in use) stays
    op->SetOperationFlags(flags);
    if (owner != NULL)
        op->SetOwnerWindow(owner);

    int inOperation = 0;
    for (int i = 0; i < count; i++)
    {
        if (Items[i].State != SALSHDEL_PENDING)
            continue;
        if (only >= 0 ? i != only : (only == SHDEL_OP_CLASSIC && !SalPathFitsU8(Items[i].PathU8, SAL_PATHFIT_CLASSIC)))
            continue;
        IShellItem* item = NULL;
        HRESULT hrItem = SHCreateItemFromParsingName(Items[i].PathW, NULL, IID_PPV_ARGS(&item));
        if (FAILED(hrItem) || item == NULL)
        {
            Items[i].State = states[i] = SALSHDEL_FAILED; // the shell cannot name it: never handed over
            Items[i].Error = errors[i] = FAILED(hrItem) ? hrItem : E_FAIL;
            continue;
        }
        CShellDeleteItemSink* sink = new CShellDeleteItemSink(recycle);
        hrItem = op->DeleteItem(item, sink);
        item->Release();
        if (FAILED(hrItem))
        {
            sink->Release();
            Items[i].State = states[i] = SALSHDEL_FAILED;
            Items[i].Error = errors[i] = hrItem;
            continue;
        }
        sinks[i] = sink;
        seen[i].InOperation = TRUE;
        inOperation++;
    }

    BOOL again = FALSE;
    if (inOperation > 0)
    {
        hr = ShellDeletePerformAux(op);
        BOOL aborted = FALSE;
        op->GetAnyOperationsAborted(&aborted);

        int vetoIndex = -1;
        for (int i = 0; i < count; i++)
        {
            if (!seen[i].InOperation)
                continue;
            seen[i].Vetoed = sinks[i]->Vetoed;
            seen[i].FirstError = sinks[i]->FirstError;
            seen[i].StillExists = ShellDeleteItemExists(Items[i].PathU8);
            if (seen[i].Vetoed && vetoIndex < 0)
                vetoIndex = i;
        }
        BOOL cancelled = SalShDelOperationCancelled(hr);
        if (cancelled)
            Cancelled = TRUE;
        again = SalShDelAfterOperation(states.data(), errors.data(), seen.data(), count, vetoIndex, cancelled);
        for (int i = 0; i < count; i++)
        {
            if (!seen[i].InOperation)
                continue;
            Items[i].State = states[i];
            Items[i].Error = errors[i];
        }
        if (hr != S_OK)
            TRACE_I("CShellDelete: PerformOperations: 0x" << std::hex << hr << std::dec << " aborted=" << aborted
                                                          << " veto at " << vetoIndex);
    }

    // the operation holds the sinks until it is released
    op->Release();
    for (int i = 0; i < count; i++)
        if (sinks[i] != NULL)
            sinks[i]->Release();
    return again;
}

void CShellDelete::Run(HWND parent, int mode, const char* sewCaption)
{
    CALL_STACK_MESSAGE3("CShellDelete::Run(, %d, %s)", mode, sewCaption);

    // a path that does not convert, or that the shell cannot parse, is never handed to it
    for (int i = 0; i < GetCount(); i++)
    {
        if (Items[i].State != SALSHDEL_PENDING)
            continue;
        if (Items[i].PathW == NULL)
        {
            Items[i].State = SALSHDEL_FAILED;
            Items[i].Error = HRESULT_FROM_WIN32(ERROR_INVALID_NAME);
        }
        else if (!SalPathFitsU8(Items[i].PathU8, SAL_PATHFIT_SHELLITEM))
        {
            Items[i].State = SALSHDEL_TOOLONG;
            Items[i].Error = HRESULT_FROM_WIN32(ERROR_FILENAME_EXCED_RANGE);
        }
    }
    if (Count(SALSHDEL_PENDING) == 0)
        return;

    // the worker thread has no COM; the main thread has an apartment already (S_FALSE)
    HRESULT co = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    BOOL coUninit = SUCCEEDED(co);
    if (FAILED(co) && co != RPC_E_CHANGED_MODE)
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
        {
            int m = SHDEL_RECYCLE | (mode & SHDEL_SILENT);
            // The items of a classic length together; each longer one in an operation of its own: a
            // FILE the system cannot recycle makes it delete every item of its operation permanently
            // (measured in the Find window: the short file before it came without the recycle flag),
            // a folder holding a deep item does not.
            while (!Cancelled && RunOperation(owner, m, SHDEL_OP_CLASSIC))
                ;
            for (int i = 0; i < GetCount() && !Cancelled; i++)
                if (Items[i].State == SALSHDEL_PENDING)
                    RunOperation(owner, m, i);
            // Once more, each set-aside item alone: an item may have been set aside because of
            // another one of its operation, and the system's limit is not fixed (a fresh process
            // recycles up to 259 units, after a first recycle more - measured up to ~290). What is
            // set aside again stays set aside (the caller asks about it).
            for (int i = 0; i < GetCount() && !Cancelled; i++)
            {
                if (Items[i].State == SALSHDEL_SETASIDE)
                {
                    Items[i].State = SALSHDEL_PENDING;
                    RunOperation(owner, m, i);
                }
            }
        }
        else
            RunOperation(owner, SHDEL_PERMANENT | (mode & (SHDEL_SILENT | SHDEL_SYSTEMQUESTIONS)), SHDEL_OP_ALL);

        // anything still pending was not reached (a cancel, low memory)
        for (int i = 0; i < GetCount(); i++)
        {
            if (Items[i].State == SALSHDEL_PENDING)
                Items[i].State = Cancelled ? SALSHDEL_CANCELLED : SALSHDEL_FAILED;
        }
    }

    if (coUninit)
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
        text += del.GetPath(i); // the whole path, never cut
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

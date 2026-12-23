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
#include "common/salexactpath.h" // feature 542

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
    BOOL RefusedSelf; // vetoed at the item itself (its first PreDeleteItem), not at something inside it
    BOOL CancelSeen;
    BOOL SawPost;     // the shell reported the end of the item itself (its first PostDeleteItem)
    HRESULT PostError; // ... with this result
    HRESULT FirstError;

    CShellDeleteItemSink(int index, int* lastPre, BOOL vetoNonRecycled)
    {
        Ref = 1;
        Index = index;
        LastPre = lastPre;
        VetoNonRecycled = vetoNonRecycled;
        SawPre = FALSE;
        Vetoed = FALSE;
        RefusedSelf = FALSE;
        CancelSeen = FALSE;
        SawPost = FALSE;
        PostError = S_OK;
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
        BOOL first = !SawPre; // the shell offers the item itself first, then what it holds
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
            RefusedSelf = first;
            return SALSHDEL_VETO_HR;
        }
        return S_OK;
    }
    STDMETHODIMP PostDeleteItem(DWORD, IShellItem*, HRESULT hr, IShellItem*)
    {
        if (!SawPost)
        {
            SawPost = TRUE;
            PostError = hr;
        }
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

// the length in bytes of the path's root as written: "X:" (2) or "\\server\share" (without the last
// backslash); 0 = none (a "\\?\" / "\\.\" form or a relative path)
static size_t ShellDeleteRootLen(const char* pathU8)
{
    if (strncmp(pathU8, "\\\\?\\", 4) == 0 || strncmp(pathU8, "\\\\.\\", 4) == 0)
        return 0;
    if (pathU8[0] == '\\' && pathU8[1] == '\\')
    {
        const char* end = pathU8 + 2;
        while (*end != 0 && *end != '\\')
            end++;
        if (*end != 0)
            end++;
        while (*end != 0 && *end != '\\')
            end++;
        return end - pathU8;
    }
    if (pathU8[0] != 0 && pathU8[1] == ':')
        return 2;
    return 0;
}

// the drive type of the path's ROOT (GetDriveTypeW of "X:\" or "\\server\share\"), never of the
// item: a link on C: to a network folder is recycled by Windows as the link (review 4 of 518; the
// panel's MyGetDriveType follows reparse points); DRIVE_UNKNOWN when not known
static UINT ShellDeleteRootType(const char* pathU8)
{
    size_t len = ShellDeleteRootLen(pathU8);
    if (len == 0)
        return DRIVE_UNKNOWN;
    std::string root(pathU8, len);
    root += "\\";
    WCHAR* rootW = SalU8ToWAlloc(root.c_str());
    if (rootW == NULL)
        return DRIVE_UNKNOWN;
    UINT type = GetDriveTypeW(rootW);
    free(rootW);
    return type;
}

// TRUE when the drive letter 'letter' is a SUBST drive (its DOS device names a path, "\??\...")
static BOOL ShellDeleteIsSubstDrive(char letter)
{
    WCHAR dev[3] = {(WCHAR)letter, L':', 0};
    WCHAR target[1024];
    if (QueryDosDeviceW(dev, target, _countof(target)) == 0)
        return FALSE;
    return wcsncmp(target, L"\\??\\", 4) == 0;
}

// TRUE when every folder between the root and the item (the item's own folder included, the item
// itself not) is an ordinary folder or a volume mount point - none is a link (a symbolic link or a
// junction) that leads elsewhere: there the volume Windows names by the path is not where the item
// is (review 5 of 518: a file reached through a link on C: to a network folder was refused, and the
// rule set every C: item aside). 'rootLen' = ShellDeleteRootLen. Fails closed (FALSE) when a folder
// cannot be checked.
static BOOL ShellDeleteParentsPlain(const char* pathU8, size_t rootLen)
{
    const char* last = strrchr(pathU8, '\\');
    if (last == NULL || (size_t)(last - pathU8) < rootLen)
        return FALSE;
    std::string prefix;
    const char* s = pathU8 + rootLen;
    while (s < last)
    {
        const char* next = s + 1;
        while (next < last && *next != '\\')
            next++;
        prefix.assign(pathU8, next - pathU8); // up to the next folder (s points at its backslash)
        DWORD attr = SalGetFileAttributes(prefix.c_str());
        if (attr == INVALID_FILE_ATTRIBUTES || (attr & FILE_ATTRIBUTE_DIRECTORY) == 0)
            return FALSE;
        if (attr & FILE_ATTRIBUTE_REPARSE_POINT)
        {
            // a volume mounted in a folder is fine (GetVolumePathNameW names it); any other link is not
            std::string mount = prefix + "\\";
            WCHAR* mountW = SalU8ToWAlloc(mount.c_str());
            if (mountW == NULL)
                return FALSE;
            WCHAR volName[64];
            BOOL isMount = GetVolumeNameForVolumeMountPointW(mountW, volName, _countof(volName));
            free(mountW);
            if (!isMount)
                return FALSE;
        }
        s = next;
    }
    return TRUE;
}

// the key of the item's volume: its root as written (a drive "X:\" or "\\server\share\") and the
// mount point Windows names for it; for a SUBST drive Windows names none (measured) - the drive letter
// alone is its key. Two items are on the same volume only when both parts are equal (a volume mounted
// in a folder is another volume). "" = unknown (never matches): a "\\?\" form, a failed lookup
// that is not a SUBST drive, low memory (std::bad_alloc goes to the caller).
static std::string ShellDeleteVolumeKey(const char* pathU8, const WCHAR* pathW)
{
    std::string key;
    size_t rootLen = ShellDeleteRootLen(pathU8);
    if (rootLen == 0)
        return key; // unknown: never matches
    if (!ShellDeleteParentsPlain(pathU8, rootLen))
        return key; // through a link: where the item is is not known here (never learnt from)
    key.assign(pathU8, rootLen);
    key += "\\|";
    // the volume path may be longer than the item's (a junction to a folder mount point)
    std::vector<WCHAR> vol(wcslen(pathW) + 32768, 0);
    if (GetVolumePathNameW(pathW, vol.data(), (DWORD)vol.size()))
    {
        char* volU8 = SalWToU8Alloc(vol.data());
        if (volU8 == NULL)
            return std::string(); // unknown
        std::string volume;
        try
        {
            volume = volU8;
        }
        catch (...)
        {
            free(volU8);
            throw;
        }
        free(volU8);
        key += volume;
    }
    else if (!(pathU8[1] == ':' && ShellDeleteIsSubstDrive(pathU8[0])) && ShellDeleteRootType(pathU8) != DRIVE_REMOTE)
        return std::string(); // unknown (a SUBST drive or a network root is keyed by its root alone)
    return key;
}

// TRUE when the path has a component "$Recycle.Bin" (ASCII, any case): the shell may refuse an item of
// a Recycle Bin for that alone - never a proof about its volume
static BOOL ShellDeleteInRecycleBinFolder(const char* pathU8)
{
    static const char name[] = "\\$recycle.bin";
    size_t n = sizeof(name) - 1;
    for (const char* s = pathU8; *s != 0; s++)
    {
        if (*s != '\\')
            continue;
        size_t k = 0;
        while (k < n && s[k] != 0 && (s[k] >= 'A' && s[k] <= 'Z' ? s[k] + 32 : s[k]) == name[k])
            k++;
        if (k == n && (s[n] == 0 || s[n] == '\\'))
            return TRUE;
    }
    return FALSE;
}

// TRUE when the item (a file, or a folder with all it holds) is known to be smaller than 'limit' bytes;
// a folder is walked only until it reaches the limit or 4,096 entries (then FALSE: not known to be)
static BOOL ShellDeleteSmallerThan(const char* pathU8, ULONGLONG limit)
{
    WIN32_FIND_DATAW fd;
    HANDLE h = SalFindFirstFile(pathU8, &fd);
    if (h == INVALID_HANDLE_VALUE)
        return FALSE;
    FindClose(h);
    if (fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT)
        return FALSE; // a link: what it stands for is not known here
    if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) == 0)
        return (((ULONGLONG)fd.nFileSizeHigh << 32) | fd.nFileSizeLow) < limit;
    ULONGLONG total = 0;
    int entries = 0;
    std::vector<std::string> dirs;
    dirs.push_back(pathU8);
    while (!dirs.empty())
    {
        std::string dir = dirs.back();
        dirs.pop_back();
        std::string pattern = dir + "\\*";
        h = SalFindFirstFile(pattern.c_str(), &fd);
        if (h == INVALID_HANDLE_VALUE)
        {
            DWORD err = GetLastError();
            if (err == ERROR_FILE_NOT_FOUND || err == ERROR_NO_MORE_FILES)
                continue; // empty
            return FALSE;
        }
        struct CFindCloser
        {
            HANDLE H;
            ~CFindCloser() { FindClose(H); }
        } closer = {h}; // closes also when low memory throws below
        do
        {
            if (wcscmp(fd.cFileName, L".") == 0 || wcscmp(fd.cFileName, L"..") == 0)
                continue;
            if (++entries > 4096)
                return FALSE;
            if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
            {
                if (fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT)
                    continue; // the shell deletes the link, not what it points to
                char* nameU8 = SalWToU8Alloc(fd.cFileName);
                if (nameU8 == NULL)
                    return FALSE;
                std::string sub;
                try
                {
                    sub = dir + "\\" + nameU8;
                }
                catch (...)
                {
                    free(nameU8);
                    throw;
                }
                free(nameU8);
                dirs.push_back(sub);
            }
            else
            {
                total += ((ULONGLONG)fd.nFileSizeHigh << 32) | fd.nFileSizeLow;
                if (total >= limit)
                    return FALSE;
            }
        } while (SalFindNextFile(h, &fd));
        if (GetLastError() != ERROR_NO_MORE_FILES)
            return FALSE;
    }
    return TRUE;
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
    OutOfProcess = FALSE;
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
    item.RefusedSelf = FALSE;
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

BOOL CShellDelete::RunOperation(HWND owner, int mode, int only, const std::vector<int>* list)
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
        int candidates = list != NULL ? (int)list->size() : count;
        for (int c = 0; c < candidates; c++)
        {
            int i = list != NULL ? (*list)[c] : c;
            if (i < 0 || i >= count || Items[i].State != SALSHDEL_PENDING)
                continue;
            if (only >= 0 ? i != only : (only == SHDEL_OP_CLASSIC && !SalPathFitsU8(Items[i].PathU8, SAL_PATHFIT_CLASSIC)))
                continue;
            if (recycle && OnRefusingVolume(i))
            {
                Items[i].State = SALSHDEL_SETASIDE; // its volume takes nothing into the Recycle Bin
                continue;
            }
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
    HRESULT hr = E_FAIL;
    if (recycle && OutOfProcess)
    {
        // in the system's surrogate (dllhost.exe, not long-path aware - like Explorer): it recycles a path
        // whose short (8.3) form fits 259 units at any length of its own, the program's own process only
        // up to 259 units of the path (reviews 8, 9 of 518); the sink's veto works across the processes
        hr = CoCreateInstance(CLSID_FileOperation, NULL, CLSCTX_LOCAL_SERVER, IID_PPV_ARGS(&op));
        if (FAILED(hr) || op == NULL)
        {
            TRACE_E("CShellDelete: the shell operation did not start out of process: 0x" << std::hex << hr << std::dec);
            if (op != NULL)
                op->Release();
            op = NULL;
            LeaveSurrogate(); // the rest in the program's own process - and in its measure (review 9 of 518)
        }
    }
    if (op == NULL)
        hr = CoCreateInstance(CLSID_FileOperation, NULL, CLSCTX_ALL, IID_PPV_ARGS(&op));
    if (SUCCEEDED(hr) && op != NULL)
    {
        DWORD flags;
        if (recycle)
            flags = FOF_ALLOWUNDO | FOFX_RECYCLEONDELETE | FOF_NOCONFIRMATION; // the program asks (518)
        else
            flags = (mode & SHDEL_SYSTEMQUESTIONS) ? 0 : FOF_NOCONFIRMATION;
        // the panel and the Find window keep the shell's own Retry / Skip / Cancel (a file in use); the
        // worker (SHDEL_SILENT, one item) has its own error box - the shell's would ask a second time
        // about the same file (review 8 of 518)
        if (mode & SHDEL_SILENT)
            flags |= FOF_SILENT | FOF_NOERRORUI;
        if (mode & SHDEL_NOERRORUI)
            flags |= FOF_NOERRORUI;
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
        if (FAILED(op->GetAnyOperationsAborted(&aborted)))
            aborted = TRUE; // not known: no further operation unless a veto or a skip explains it

        BOOL anyVeto = FALSE;
        BOOL anySkipped = FALSE;
        BOOL anyItemCancelled = FALSE;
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
            if (sinks[k]->CancelSeen)
                anyItemCancelled = TRUE;
            // taken, ended without a cancel code and still there: the user skipped it (a file in use;
            // the shell reports the item's own error, a Cancel reports a cancel code - probe rows
            // LOCKED-SKIP, LOCKED-SKIPLONG, LOCKED-CANCEL)
            if (seen[k].SawPre && !seen[k].Vetoed && seen[k].StillExists && sinks[k]->SawPost &&
                !sinks[k]->CancelSeen && !SalShDelIsCancelCode(sinks[k]->PostError))
                anySkipped = TRUE;
            Items[sel[k]].RefusedSelf = sinks[k]->RefusedSelf;
        }
        BOOL cancelled = SalShDelOperationCancelled(hr, anyItemCancelled);
        if (cancelled)
            Cancelled = TRUE;
        else if (SalShDelOperationStopped(hr, aborted, anyVeto, anySkipped))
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
            // set aside where nothing was done, among other items: maybe because of another item - only
            // when the shell refused the item itself (a folder refused because of a path inside it is
            // refused for that path: never tried a second time, review 7 of 518)
            if (it.State == SALSHDEL_SETASIDE && inOperation > 1 && !anyDone && it.RefusedSelf)
                it.SetAsideInBatch = TRUE;
        }
        if (hr != S_OK || aborted)
            TRACE_I("CShellDelete: PerformOperations: 0x" << std::hex << hr << std::dec << " aborted=" << aborted
                                                          << " veto=" << anyVeto << " skipped=" << anySkipped
                                                          << " items=" << inOperation);
    }

    // the operation holds the sinks until it is released
    op->Release();
    for (int k = 0; k < n; k++)
        if (sinks[k] != NULL)
            sinks[k]->Release();
    return again && !Stopped;
}

// walks the tree of folder 'pathU8' of depth 'top' (links are not followed - the shell deletes a link,
// not what it points to) for the depth of its paths (common/salshdelete.h: out of process the units of
// the short form - each name's short name when it has one - else of the path). 'stopAt' > 0: returns
// 1 as soon as a path at least 'stopAt' deep is found. Returns 0 when the whole tree was walked
// ('deepest' = its deepest path, the folder's own included), -1 when not (more than 'maxEntries'
// entries, an error).
static int ShellDeleteTreeScan(const char* pathU8, int top, BOOL outOfProcess, int stopAt, int maxEntries, int* deepest)
{
    struct CDir
    {
        std::string Path;
        int Units;
    };
    *deepest = top;
    if (stopAt > 0 && top >= stopAt)
        return 1;
    std::vector<CDir> dirs;
    dirs.push_back(CDir{pathU8, top});
    int entries = 0;
    WIN32_FIND_DATAW fd;
    while (!dirs.empty())
    {
        CDir dir = dirs.back();
        dirs.pop_back();
        std::string pattern = dir.Path + "\\*";
        HANDLE h = SalFindFirstFile(pattern.c_str(), &fd);
        if (h == INVALID_HANDLE_VALUE)
        {
            DWORD err = GetLastError();
            if (err == ERROR_FILE_NOT_FOUND || err == ERROR_NO_MORE_FILES)
                continue;
            return -1;
        }
        struct CFindCloser
        {
            HANDLE H;
            ~CFindCloser() { FindClose(H); }
        } closer = {h};
        do
        {
            if (wcscmp(fd.cFileName, L".") == 0 || wcscmp(fd.cFileName, L"..") == 0)
                continue;
            if (++entries > maxEntries)
                return -1;
            int units = SalShDelChildDepth(dir.Units, (int)wcslen(fd.cFileName), (int)wcslen(fd.cAlternateFileName),
                                           outOfProcess);
            if (units > *deepest)
                *deepest = units;
            if (stopAt > 0 && units >= stopAt)
                return 1;
            if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && !(fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT))
            {
                char* nameU8 = SalWToU8Alloc(fd.cFileName);
                if (nameU8 == NULL)
                    return -1;
                std::string sub;
                try
                {
                    sub = dir.Path + "\\" + nameU8;
                }
                catch (...)
                {
                    free(nameU8);
                    throw;
                }
                free(nameU8);
                dirs.push_back(CDir{sub, units});
            }
        } while (SalFindNextFile(h, &fd));
        if (GetLastError() != ERROR_NO_MORE_FILES)
            return -1;
    }
    return 0;
}

#define SHDEL_SCAN_MAX_ENTRIES 20000 // a folder walked for its depth: at most this many entries

// the size of a plain file (not a folder, not a link); FALSE when it is none or cannot be read
static BOOL ShellDeleteFileSize(const char* pathU8, unsigned __int64* size)
{
    WIN32_FIND_DATAW fd;
    HANDLE h = SalFindFirstFile(pathU8, &fd);
    if (h == INVALID_HANDLE_VALUE)
        return FALSE;
    FindClose(h);
    if (fd.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT))
        return FALSE;
    *size = ((unsigned __int64)fd.nFileSizeHigh << 32) | fd.nFileSizeLow;
    return TRUE;
}

BOOL CShellDelete::ItemFileSize(int i, unsigned __int64* size)
{
    if (i < 0 || i >= (int)Sizes.size())
        return FALSE;
    if (Sizes[i] == SHDEL_SIZE_NOTREAD)
    {
        unsigned __int64 sz;
        Sizes[i] = ShellDeleteFileSize(Items[i].PathU8, &sz) && sz < SHDEL_SIZE_NOFILE ? sz : SHDEL_SIZE_NOFILE;
    }
    if (Sizes[i] == SHDEL_SIZE_NOFILE)
        return FALSE;
    *size = Sizes[i];
    return TRUE;
}

BOOL CShellDelete::OnRefusingVolume(int i)
{
    if (i < 0 || i >= (int)VolumeKeys.size() || VolumeKeys[i].empty())
        return FALSE;
    for (size_t v = 0; v < RefusingVolumes.size(); v++)
        if (SalPathEqualOrdinalCI(VolumeKeys[i].c_str(), RefusingVolumes[v].c_str()))
            return TRUE;
    for (size_t v = 0; v < SizeLimits.size(); v++)
    {
        if (SalPathEqualOrdinalCI(VolumeKeys[i].c_str(), SizeLimits[v].first.c_str()))
        {
            unsigned __int64 size;
            BOOL isFile = ItemFileSize(i, &size);
            return SalShDelSizeRefused(isFile, isFile ? size : 0, SizeLimits[v].second);
        }
    }
    return FALSE;
}

void CShellDelete::SetAsideOnRefusingVolumes()
{
    if (RefusingVolumes.empty())
        return;
    for (int i = 0; i < GetCount(); i++)
        if (Items[i].State == SALSHDEL_PENDING && OnRefusingVolume(i))
            Items[i].State = SALSHDEL_SETASIDE;
}

void CShellDelete::RunAlone(HWND owner, int mode, int i, BOOL probeSmallest)
{
    Items[i].SetAsideInBatch = FALSE;
    RunOperation(owner, mode, i);
    CItem& it = Items[i];
    if (it.State == SALSHDEL_PENDING && !Cancelled && !Stopped)
    {
        // the operation could not even start (low memory): never tried again in a loop
        it.State = SALSHDEL_FAILED;
        it.Error = E_OUTOFMEMORY;
    }
    // nothing to learn unless refused itself, alone, on a known volume, at a classic length of the path
    // itself - the depth is then no cause in either process, also if a depth measure were wrong (review
    // 9 of 518: "within 30 separators" set a whole drive without short names aside)
    if (it.State != SALSHDEL_SETASIDE || VolumeKeys[i].empty() || ShellDeleteInRecycleBinFolder(it.PathU8) ||
        !it.RefusedSelf || !SalPathFitsU8(it.PathU8, SAL_PATHFIT_CLASSIC))
        return;
    // on a network root and a SUBST drive the size is no condition: a share takes nothing unless it is
    // a redirected folder of the user, a SUBST drive never (measured) - one large file must not cost an
    // operation per item there (a bin of a redirected folder smaller than that file makes the rule ask
    // about the other items - nothing lost)
    if (SalShDelVolumeRefuses(TRUE, TRUE, TRUE,
                              ShellDeleteRootType(it.PathU8) == DRIVE_REMOTE ||
                                  (it.PathU8[1] == ':' && ShellDeleteIsSubstDrive(it.PathU8[0])) ||
                                  ShellDeleteSmallerThan(it.PathU8, SALSHDEL_SMALL_BYTES)))
    {
        TRACE_I("CShellDelete: the volume of " << it.PathU8 << " takes nothing into the Recycle Bin");
        RefusingVolumes.push_back(VolumeKeys[i]);
        SetAsideOnRefusingVolumes();
        return;
    }
    // a large file refused: every file of that volume at least as large is refused too
    // (SalShDelSizeRefused); then the smallest file left there is tried alone at once - refused too,
    // the rest of the volume's files follow it without an operation each (review 6 of 518)
    unsigned __int64 size;
    if (!ItemFileSize(i, &size))
        return;
    size_t v = 0;
    while (v < SizeLimits.size() && !SalPathEqualOrdinalCI(SizeLimits[v].first.c_str(), VolumeKeys[i].c_str()))
        v++;
    if (v == SizeLimits.size())
        SizeLimits.push_back(std::make_pair(VolumeKeys[i], size));
    else if (size < SizeLimits[v].second)
        SizeLimits[v].second = size;
    SetAsideOnRefusingVolumes();
    if (!probeSmallest || Cancelled || Stopped)
        return;
    int smallest = -1;
    unsigned __int64 smallestSize = 0;
    for (int j = 0; j < GetCount(); j++)
    {
        unsigned __int64 sz;
        if (j == i || Items[j].State != SALSHDEL_PENDING || !SalPathFitsU8(Items[j].PathU8, SAL_PATHFIT_CLASSIC) ||
            VolumeKeys[j].empty() || !SalPathEqualOrdinalCI(VolumeKeys[j].c_str(), VolumeKeys[i].c_str()) ||
            !ItemFileSize(j, &sz))
            continue;
        if (smallest < 0 || sz < smallestSize)
        {
            smallest = j;
            smallestSize = sz;
        }
    }
    if (smallest >= 0)
        RunAlone(owner, mode, smallest, FALSE);
}

// the UTF-16 units of the short (8.3) form of 'pathW' (the path itself where a name has no short name,
// GetShortPathNameW); 0 when it cannot be read
static int ShellDeleteShortUnits(const WCHAR* pathW)
{
    std::wstring ext = pathW;
    size_t prefix = 0; // units the long-path prefix adds to the result
    if (ext.size() >= MAX_PATH && ext.compare(0, 4, L"\\\\?\\") != 0)
    {
        if (ext.compare(0, 2, L"\\\\") == 0)
        {
            ext = L"\\\\?\\UNC\\" + ext.substr(2);
            prefix = 6;
        }
        else
        {
            ext = L"\\\\?\\" + ext;
            prefix = 4;
        }
    }
    DWORD need = GetShortPathNameW(ext.c_str(), NULL, 0);
    if (need == 0)
        return 0;
    std::vector<WCHAR> buf(need + 1);
    DWORD got = GetShortPathNameW(ext.c_str(), buf.data(), need + 1);
    if (got == 0 || got > need || got <= prefix)
        return 0;
    return (int)(got - prefix);
}

int CShellDelete::ItemDepth(int i)
{
    if (i < 0 || i >= (int)Depths.size())
        return (int)SalUtf16UnitsU8(Items[i].PathU8);
    if (Depths[i] == 0)
    {
        int units = (int)SalUtf16UnitsU8(Items[i].PathU8);
        if (OutOfProcess && Items[i].PathW != NULL)
        {
            int shortUnits = ShellDeleteShortUnits(Items[i].PathW);
            if (shortUnits > 0 && shortUnits < units)
                units = shortUnits; // never deeper than the path: a short form that cannot be read counts whole
        }
        Depths[i] = units > 0 ? units : 1;
    }
    return Depths[i];
}

void CShellDelete::LeaveSurrogate()
{
    if (!OutOfProcess)
        return;
    OutOfProcess = FALSE;
    // the depths in the measure of the program's own process from now on; every limit learnt so far is
    // over 259 units of a short form, so over 259 units of the path too: it holds in process as well
    std::fill(Depths.begin(), Depths.end(), 0);
}

void CShellDelete::LearnDepth(const std::vector<int>& batch)
{
    // a folder of the batch refused because of a path inside it: its volume learns a depth limit
    BOOL learnt = FALSE;
    for (int i : batch)
    {
        if (Items[i].State != SALSHDEL_SETASIDE || Items[i].RefusedSelf || DepthTried[i] || VolumeKeys[i].empty())
            continue;
        DepthTried[i] = 1;
        DWORD attr = SalGetFileAttributes(Items[i].PathU8);
        if (attr == INVALID_FILE_ATTRIBUTES || (attr & FILE_ATTRIBUTE_DIRECTORY) == 0 || (attr & FILE_ATTRIBUTE_REPARSE_POINT))
            continue;
        int deepest;
        if (ShellDeleteTreeScan(Items[i].PathU8, ItemDepth(i), OutOfProcess, 0, SHDEL_SCAN_MAX_ENTRIES, &deepest) != 0)
            continue; // not walked whole: its deepest path is not known
        int limit = SalShDelDepthLimit(deepest, SalShDelDepthKnownMax());
        if (limit == 0)
            continue;
        size_t v = 0;
        while (v < DepthLimits.size() && !SalPathEqualOrdinalCI(DepthLimits[v].first.c_str(), VolumeKeys[i].c_str()))
            v++;
        if (v == DepthLimits.size())
            DepthLimits.push_back(std::make_pair(VolumeKeys[i], limit));
        else if (limit < DepthLimits[v].second)
            DepthLimits[v].second = limit;
        else
            continue;
        learnt = TRUE;
    }
    if (!learnt)
        return;
    // the other folders of the batch holding a path at least that long are set aside without an operation
    for (int j : batch)
    {
        if (Items[j].State != SALSHDEL_PENDING || VolumeKeys[j].empty())
            continue;
        int limit = 0;
        for (size_t v = 0; v < DepthLimits.size(); v++)
            if (SalPathEqualOrdinalCI(DepthLimits[v].first.c_str(), VolumeKeys[j].c_str()))
                limit = DepthLimits[v].second;
        if (limit == 0)
            continue;
        DWORD attr = SalGetFileAttributes(Items[j].PathU8);
        if (attr == INVALID_FILE_ATTRIBUTES || (attr & FILE_ATTRIBUTE_DIRECTORY) == 0 || (attr & FILE_ATTRIBUTE_REPARSE_POINT))
            continue;
        int deepest;
        if (ShellDeleteTreeScan(Items[j].PathU8, ItemDepth(j), OutOfProcess, limit, SHDEL_SCAN_MAX_ENTRIES, &deepest) == 1 &&
            SalShDelDepthRefused(deepest, limit))
            Items[j].State = SALSHDEL_SETASIDE;
    }
}

// feature 542: the walk for names the shell cannot handle ends at so many entries or so much time in one
// run; what is not reached is left to the shell, as every folder was before
#define SHDEL_NAMES_MAX_ENTRIES 200000
#define SHDEL_NAMES_MAX_TIME 5000 // ms

struct CShellDeleteNamesLimit
{
    int Entries;
    DWORD Start;

    CShellDeleteNamesLimit()
    {
        Entries = 0;
        Start = GetTickCount();
    }
    BOOL Reached() const { return Entries >= SHDEL_NAMES_MAX_ENTRIES || GetTickCount() - Start >= SHDEL_NAMES_MAX_TIME; }
};

// TRUE when 'pathU8' is a folder (not a link: the shell deletes the link, not what it leads to) and a name
// in its tree is one Win32 reads as another name or as a device (salexactpath.h). A folder that cannot be
// read is no answer: FALSE.
static BOOL ShellDeleteTreeHasAlteredName(const char* pathU8, CShellDeleteNamesLimit* limit)
{
    DWORD attr = SalGetFileAttributes(pathU8);
    if (attr == INVALID_FILE_ATTRIBUTES || (attr & FILE_ATTRIBUTE_DIRECTORY) == 0 || (attr & FILE_ATTRIBUTE_REPARSE_POINT))
        return FALSE;
    std::vector<std::string> dirs;
    dirs.push_back(pathU8);
    WIN32_FIND_DATAW fd;
    while (!dirs.empty())
    {
        std::string dir = dirs.back();
        dirs.pop_back();
        std::string pattern = dir + "\\*";
        HANDLE h = SalFindFirstFile(pattern.c_str(), &fd);
        if (h == INVALID_HANDLE_VALUE)
            continue;
        struct CFindCloser
        {
            HANDLE H;
            ~CFindCloser() { FindClose(H); }
        } closer = {h};
        do
        {
            if (wcscmp(fd.cFileName, L".") == 0 || wcscmp(fd.cFileName, L"..") == 0)
                continue;
            limit->Entries++;
            if (limit->Reached())
                return FALSE;
            char* nameU8 = SalWToU8Alloc(fd.cFileName);
            if (nameU8 == NULL)
                throw std::bad_alloc();
            BOOL altered = SalComponentWin32Alters(nameU8, nameU8 + strlen(nameU8));
            try
            {
                if (!altered && (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) &&
                    !(fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT))
                    dirs.push_back(dir + "\\" + nameU8);
            }
            catch (...)
            {
                free(nameU8);
                throw;
            }
            free(nameU8);
            if (altered)
                return TRUE;
        } while (SalFindNextFile(h, &fd));
    }
    return FALSE;
}

BOOL CShellDelete::ShellCannotHandleAny()
{
    try
    {
        CShellDeleteNamesLimit limit;
        for (int i = 0; i < GetCount(); i++)
        {
            if (Items[i].State != SALSHDEL_PENDING)
                continue;
            if (Items[i].PathW == NULL || !ShellDeletePathIsExact(Items[i].PathU8) || SalPathWin32Alters(Items[i].PathU8) ||
                !SalPathFitsU8(Items[i].PathU8, SAL_PATHFIT_SHELLITEM))
                return TRUE;
            if (!limit.Reached() && ShellDeleteTreeHasAlteredName(Items[i].PathU8, &limit))
                return TRUE;
        }
    }
    catch (...)
    {
        TRACE_E("CShellDelete::ShellCannotHandleAny: low memory"); // the shell's delete, as before
    }
    return FALSE;
}

void CShellDelete::RunFoldersWithAlteredNames(HWND owner, int mode)
{
    CShellDeleteNamesLimit limit;
    for (int i = 0; i < GetCount() && !Cancelled && !Stopped && !limit.Reached(); i++)
    {
        if (Items[i].State != SALSHDEL_PENDING || !ShellDeleteTreeHasAlteredName(Items[i].PathU8, &limit))
            continue;
        DWORD start = GetTickCount();
        RunOperation(owner, mode | SHDEL_NOERRORUI, i); // sets it aside itself when its volume takes nothing
        limit.Start += GetTickCount() - start;          // the time of the shell's operation is not the walk's
        if (Cancelled || Items[i].State != SALSHDEL_FAILED)
            continue;
        if (!FAILED(Items[i].Error))
            return; // the shell gave no reason: it may be the user's Cancel, the run ends (Stopped)
        // the shell ended the operation at this folder: no other item was in it, the run goes on
        Stopped = FALSE;
        StopError = S_OK;
        if (SalShDelCannotHandleNames(Items[i].Error, ShellDeleteItemExists(Items[i].PathU8)))
            SetState(i, SALSHDEL_SETASIDE);
        else
            SetState(i, SALSHDEL_PENDING); // another cause (a file in use): the ordinary way, with the shell's Retry
    }
}

void CShellDelete::RunRecycle(HWND owner, int mode)
{
    int m = SHDEL_RECYCLE | (mode & SHDEL_SILENT);

    // out of process when the system starts its surrogate; one operation object is held for the whole
    // run, so that the surrogate is started once, not for each operation
    struct CHeld
    {
        IFileOperation* Op;
        ~CHeld()
        {
            if (Op != NULL)
                Op->Release();
        }
    } held = {NULL};
    HRESULT hrOop = CoCreateInstance(CLSID_FileOperation, NULL, CLSCTX_LOCAL_SERVER, IID_PPV_ARGS(&held.Op));
    OutOfProcess = SUCCEEDED(hrOop) && held.Op != NULL;
    if (!OutOfProcess)
        TRACE_E("CShellDelete: the Recycle Bin operations run in the program's process: 0x" << std::hex << hrOop << std::dec);

    try
    {
        VolumeKeys.assign(GetCount(), std::string());
        Depths.assign(GetCount(), 0);
        Sizes.assign(GetCount(), SHDEL_SIZE_NOTREAD);
        DepthTried.assign(GetCount(), 0);
        std::string lastFolder, lastKey; // the items of one folder share the key (one check of its parents)
        BOOL haveLast = FALSE;
        for (int i = 0; i < GetCount(); i++)
        {
            if (Items[i].State != SALSHDEL_PENDING || Items[i].PathW == NULL)
                continue;
            const char* sep = strrchr(Items[i].PathU8, '\\');
            std::string folder = sep != NULL ? std::string(Items[i].PathU8, sep - Items[i].PathU8) : std::string();
            if (haveLast && !folder.empty() && folder == lastFolder)
                VolumeKeys[i] = lastKey;
            else
            {
                VolumeKeys[i] = ShellDeleteVolumeKey(Items[i].PathU8, Items[i].PathW);
                lastFolder = folder;
                lastKey = VolumeKeys[i];
                haveLast = TRUE;
            }
        }

        // 0) feature 542: folders holding a name the shell cannot handle
        RunFoldersWithAlteredNames(owner, m);

        // 1) The items within the known depth together, one batch per volume: one item the system will
        //    not recycle (a SUBST drive, a file over the bin's size) makes the shell offer the other
        //    items of its operation without the recycle flag too (review 3 of 518: [C: files, one
        //    SUBST file] took one operation per item). After an item set aside the next operation
        //    takes the items the shell did not reach. An item the shell refused itself among others is
        //    tried alone at once:
        //    - refused alone too, small and of a classic length: its volume takes nothing (a SUBST
        //      drive, a drive set to delete at once) - the other items there are set aside without an
        //      operation each (review 2 of 518: 200 files of a SUBST drive took 71 s);
        //    - recycled alone: another item of the batch was the cause - the rest of the batch is
        //      halved, so that the cause is found in a few operations, not one per item.
        std::vector<std::vector<int>> work;
        {
            std::vector<std::string> keys;
            for (int i = 0; i < GetCount(); i++)
            {
                if (Items[i].State != SALSHDEL_PENDING || !WithinKnownDepth(i))
                    continue;
                size_t g = 0;
                while (g < keys.size() && !(keys[g].empty() ? VolumeKeys[i].empty()
                                                            : SalPathEqualOrdinalCI(keys[g].c_str(), VolumeKeys[i].c_str())))
                    g++;
                if (g == keys.size())
                {
                    keys.push_back(VolumeKeys[i]);
                    work.push_back(std::vector<int>());
                }
                work[g].push_back(i);
            }
            std::reverse(work.begin(), work.end()); // taken from the back: the first volume first
        }
        while (!work.empty() && !Cancelled && !Stopped)
        {
            std::vector<int> batch;
            batch.swap(work.back());
            work.pop_back();
            for (;;)
            {
                if (Cancelled || Stopped)
                    break;
                BOOL again = RunOperation(owner, m, SHDEL_OP_LIST, &batch);
                if (again && !Cancelled && !Stopped)
                    LearnDepth(batch);
                BOOL split = FALSE;
                for (size_t b = 0; b < batch.size() && !Cancelled && !Stopped; b++)
                {
                    int i = batch[b];
                    if (Items[i].State == SALSHDEL_SETASIDE && Items[i].SetAsideInBatch && Items[i].RefusedSelf)
                    {
                        Items[i].State = SALSHDEL_PENDING;
                        RunAlone(owner, m, i);
                        if (Items[i].State == SALSHDEL_DONE)
                            split = TRUE; // refused only among the others
                    }
                }
                if (split && again && !Cancelled && !Stopped)
                {
                    std::vector<int> rest;
                    for (int i : batch)
                        if (Items[i].State == SALSHDEL_PENDING)
                            rest.push_back(i);
                    if (rest.size() > 1)
                    {
                        size_t half = rest.size() / 2;
                        work.push_back(std::vector<int>(rest.begin() + half, rest.end()));
                        work.push_back(std::vector<int>(rest.begin(), rest.begin() + half));
                        break;
                    }
                    batch.swap(rest);
                }
                if (!again)
                    break;
            }
        }

        // 2) The deeper items, each in an operation of its own (a FILE the system cannot recycle makes
        //    it delete every item of its operation permanently - measured), shallowest first. Once a
        //    FILE of depth D is set aside, the deeper files are set aside without asking the shell
        //    again: the system's limit is a depth (common/salshdelete.h), and one operation per file took
        //    about 2 s (review 1 of 518: 1,000 such files would have taken half an hour before the
        //    question). The limit is learnt per volume and only from a file smaller than any Recycle
        //    Bin (a larger one may be refused for its size; second opinion on review 2 of 518). Folders
        //    go one by one (their limit is the depth of what they hold).
        std::vector<int> longItems;
        for (int i = 0; i < GetCount(); i++)
            if (Items[i].State == SALSHDEL_PENDING)
                longItems.push_back(i);
        std::vector<int> units(GetCount(), 0);
        for (int i : longItems)
            units[i] = ItemDepth(i);
        std::stable_sort(longItems.begin(), longItems.end(), [&units](int a, int b) { return units[a] < units[b]; });
        std::vector<std::pair<std::string, int>> fileLimits; // volume -> the shallowest file refused there
        for (int i : longItems)
        {
            if (Cancelled || Stopped)
                break;
            if (Items[i].State != SALSHDEL_PENDING)
                continue;
            if (OnRefusingVolume(i))
            {
                Items[i].State = SALSHDEL_SETASIDE;
                continue;
            }
            DWORD attr = SalGetFileAttributes(Items[i].PathU8);
            BOOL isFile = attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_DIRECTORY) == 0;
            int limit = INT_MAX;
            size_t at = fileLimits.size();
            if (!VolumeKeys[i].empty())
            {
                for (size_t v = 0; v < fileLimits.size(); v++)
                {
                    if (SalPathEqualOrdinalCI(fileLimits[v].first.c_str(), VolumeKeys[i].c_str()))
                    {
                        limit = fileLimits[v].second;
                        at = v;
                        break;
                    }
                }
            }
            if (isFile && units[i] >= limit)
            {
                Items[i].State = SALSHDEL_SETASIDE;
                continue;
            }
            RunOperation(owner, m, i);
            if (isFile && Items[i].State == SALSHDEL_SETASIDE && units[i] < limit && !VolumeKeys[i].empty() &&
                ShellDeleteSmallerThan(Items[i].PathU8, SALSHDEL_SMALL_BYTES))
            {
                if (at < fileLimits.size())
                    fileLimits[at].second = units[i];
                else
                    fileLimits.push_back(std::make_pair(VolumeKeys[i], units[i]));
            }
        }

        // 3) Once more, alone, each item set aside in an operation where nothing was done among other
        //    items: the shell may have refused it because of another item of that operation.
        for (int i = 0; i < GetCount() && !Cancelled && !Stopped; i++)
        {
            if (Items[i].State == SALSHDEL_SETASIDE && Items[i].SetAsideInBatch)
            {
                if (OnRefusingVolume(i))
                    Items[i].SetAsideInBatch = FALSE; // its volume takes nothing: stays set aside
                else
                {
                    Items[i].State = SALSHDEL_PENDING;
                    RunAlone(owner, m, i);
                }
            }
        }
    }
    catch (...)
    {
        TRACE_E("CShellDelete::RunRecycle: low memory"); // what is left pending is reported by Run
    }
}

void CShellDelete::Run(HWND parent, int mode, const char* sewCaption)
{
    CALL_STACK_MESSAGE3("CShellDelete::Run(, %d, %s)", mode, sewCaption);

    std::string lastRoot;
    UINT lastRootType = DRIVE_UNKNOWN;
    BOOL haveRootType = FALSE;

    for (int i = 0; i < GetCount(); i++)
    {
        if (Items[i].State != SALSHDEL_PENDING)
            continue;
        if (Items[i].PathW == NULL || !ShellDeletePathIsExact(Items[i].PathU8) || SalPathWin32Alters(Items[i].PathU8))
        {
            // does not convert, or the shell would take another item (it trims the name, or reads a
            // device in it: 'CON'): never handed over.
            // Feature 542: a name the Recycle Bin cannot handle is set aside like the others (the Find
            // window lists such items also beside the folder that holds them)
            Items[i].State = (mode & SHDEL_RECYCLE) && Items[i].PathW != NULL ? SALSHDEL_SETASIDE : SALSHDEL_FAILED;
            Items[i].Error = HRESULT_FROM_WIN32(ERROR_INVALID_NAME);
        }
        else if (!SalPathFitsU8(Items[i].PathU8, SAL_PATHFIT_SHELLITEM))
        {
            Items[i].State = SALSHDEL_TOOLONG; // longer than the shell parses
            Items[i].Error = HRESULT_FROM_WIN32(ERROR_FILENAME_EXCED_RANGE);
        }
        else if (mode & SHDEL_RECYCLE)
        {
            // a drive without a Recycle Bin: set aside without asking the shell (review 1 of 518: a
            // hundred such items took a hundred operations). Judged by the ROOT of the path, never by
            // what a link in it points to (review 4: a link on C: to a network folder is recycled by
            // Windows as the link). A network root is left to the shell - Windows recycles a
            // redirected folder of the user there (review 4) - and to the volume rule (RunAlone),
            // which sets the rest of a refusing share aside after one refusal.
            size_t rootLen = ShellDeleteRootLen(Items[i].PathU8);
            std::string root(Items[i].PathU8, rootLen);
            if (!haveRootType || rootLen == 0 || !SalPathEqualOrdinalCI(root.c_str(), lastRoot.c_str()))
            {
                lastRootType = ShellDeleteRootType(Items[i].PathU8); // one call per root (review 6: a network
                lastRoot = root;                                     // root took ~1 ms per item)
                haveRootType = rootLen != 0;
            }
            UINT type = lastRootType;
            if (type == DRIVE_REMOVABLE || type == DRIVE_CDROM || type == DRIVE_RAMDISK)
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

        // anything still pending was not reached (a cancel; an operation that stopped; low memory); an
        // item set aside only among others and never tried alone because the run stopped is not known
        // to be refused by the Recycle Bin: not deleted, never offered for a permanent delete
        for (int i = 0; i < GetCount(); i++)
        {
            if (Items[i].State == SALSHDEL_PENDING)
            {
                Items[i].State = Cancelled ? SALSHDEL_CANCELLED : SALSHDEL_FAILED;
                Items[i].Error = Cancelled ? S_OK : StopError;
            }
            else if (SalShDelFinalState(Items[i].State, Items[i].SetAsideInBatch, Stopped) != Items[i].State)
            {
                Items[i].State = SalShDelFinalState(Items[i].State, Items[i].SetAsideInBatch, Stopped);
                Items[i].Error = StopError;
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
            // a Win32 error by its own number (its text), a copy-engine code by its Win32 error
            text += "\n    ";
            text += GetErrorText(SalShDelErrorCode(err));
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

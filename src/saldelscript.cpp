// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

// Feature 542: the script of a permanent delete for full paths (see saldelscript.h).

#include "precomp.h"

#include <algorithm>
#include <new>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "cfgdlg.h"
#include "worker.h"
#include "salshdelete.h"
#include "saldelscript.h"
#include "salexactpath.h"

namespace
{

enum CDelWalkResult
{
    dwrAdded,     // its operations are in the script
    dwrKept,      // the user kept it (No to a hidden or system folder), wholly or in part
    dwrRefused,   // the drive returns another name for a folder of it: nothing of it is deleted
    dwrReplaced,  // a folder of it was replaced by a link meanwhile: nothing of it is deleted
    dwrCancelled  // the user cancelled the whole delete
};

class CDeleteScriptBuilder
{
public:
    CDeleteScriptBuilder(HWND parent, BOOL (*isCancelled)())
    {
        Parent = parent;
        IsCancelled = isCancelled;
        LastCheck = GetTickCount();
        MayBeReplaced = FALSE;
        Asked = FALSE;
    }
    ~CDeleteScriptBuilder() { Rollback(0); }

    size_t Count() const { return Ops.size(); }

    // removes the operations from 'count' on
    void Rollback(size_t count)
    {
        while (Ops.size() > count)
        {
            free(Ops.back().SourceName);
            Ops.pop_back();
        }
    }

    // one item with all it holds; std::bad_alloc goes to the caller
    CDelWalkResult AddItem(const char* path, DWORD attr)
    {
        if (attr & FILE_ATTRIBUTE_DIRECTORY)
            return AddFolder(path, attr);
        AddOp(ocDeleteFile, DELETE_FILE_SIZE, path, attr);
        return dwrAdded;
    }

    // A folder walked to its end may be replaced by a link during a question about a later one. To be
    // called for the operations 'first' to 'end' (not included) of the item 'root' when the walk of all
    // items is over: TRUE = a folder they lead through, from 'root' down, is a link now
    BOOL LeadsThroughLinkNow(size_t first, size_t end, const char* root) const
    {
        if (!Asked)
            return FALSE;
        size_t rootLen = strlen(root);
        std::unordered_set<std::string> checked;
        for (size_t i = first; i < end; i++)
        {
            std::string up = Ops[i].SourceName;
            size_t sep;
            while ((sep = up.rfind('\\')) != std::string::npos && sep >= rootLen)
            {
                up.resize(sep);
                if (!checked.insert(up).second)
                    break; // and so are the folders above it
                if (IsLinkNow(up.c_str()))
                    return TRUE;
            }
        }
        return FALSE;
    }

    // removes the operations 'first' to 'end' (not included)
    void Remove(size_t first, size_t end)
    {
        for (size_t i = first; i < end; i++)
            free(Ops[i].SourceName);
        Ops.erase(Ops.begin() + first, Ops.begin() + end);
    }

    // hands the operations over; NULL = low memory
    COperations* CreateScript()
    {
        COperations* script = new COperations(1000, 500, NULL, NULL, NULL);
        script->CanUseRecycleBin = FALSE; // the user agreed to a permanent delete
        script->InvertRecycleBin = FALSE;
        script->TotalSize = CQuadWord(0, 0);
        for (size_t i = 0; i < Ops.size(); i++)
        {
            script->Add(Ops[i]);
            if (!script->IsGood())
            {
                script->ResetState();
                FreeScript(script);                  // frees the names added so far
                Ops.erase(Ops.begin(), Ops.begin() + i); // the rest is freed by the destructor
                return NULL;
            }
            script->TotalSize += Ops[i].Size;
        }
        Ops.clear();
        return script;
    }

private:
    struct CFolder
    {
        size_t PathLen; // of Path
        DWORD Attr;
        BOOL Keep;                                      // something in it was kept: the folder stays
        std::vector<std::pair<std::string, DWORD>> Dirs; // names of its subfolders and links to folders
        size_t Next;                                    // the next one of them
    };

    HWND Parent;
    BOOL (*IsCancelled)();
    DWORD LastCheck;
    std::vector<COperation> Ops;
    std::string Path; // the folder being walked
    BOOL MayBeReplaced; // a question may have stood on the screen since the open folders were last looked at
    BOOL Asked;         // a question may have stood on the screen since the walk began

    void AddOp(COperationCode code, const CQuadWord& size, const std::string& path, DWORD attr)
    {
        COperation op;
        memset(&op, 0, sizeof(op));
        op.Opcode = code;
        op.OpFlags = 0;
        op.Size = size;
        op.Attr = attr;
        op.TargetName = NULL;
        op.SourceName = (char*)malloc(path.size() + 1);
        if (op.SourceName == NULL)
            throw std::bad_alloc();
        memcpy(op.SourceName, path.c_str(), path.size() + 1);
        try
        {
            Ops.push_back(op);
        }
        catch (...)
        {
            free(op.SourceName);
            throw;
        }
    }

    BOOL Cancelled()
    {
        if (IsCancelled == NULL || GetTickCount() - LastCheck < 200)
            return FALSE;
        DWORD start = GetTickCount();
        BOOL res = IsCancelled(); // may ask
        LastCheck = GetTickCount();
        if (LastCheck != start) // no question is answered within one tick
            Asked = TRUE;
        MayBeReplaced = TRUE;
        return res;
    }

    // IDYES = delete the folder Path, IDNO = keep it, IDCANCEL = stop everything
    int AskHiddenFolder(DWORD attr)
    {
        if (!Configuration.CnfrmSHDirDel || (attr & (FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_SYSTEM)) == 0)
            return IDYES;
        CSalHeapString text;
        if (!text.Printf(LoadStrU8(IDS_DELETESHDIR), Path.c_str()))
            throw std::bad_alloc(); // nothing is deleted without the question
        MayBeReplaced = TRUE;
        Asked = TRUE;
        int res = SalMessageBox(Parent, text.Get(), LoadStrU8(IDS_QUESTION), MB_YESNOCANCEL | MB_ICONQUESTION);
        if (IsWindow(Parent))
            UpdateWindow(Parent);
        return res == IDYES || res == IDNO ? res : IDCANCEL;
    }

    // TRUE = 'folder' is a link now (one listed as an ordinary folder may have been replaced meanwhile)
    static BOOL IsLinkNow(const char* folder)
    {
        DWORD now = SalGetFileAttributes(folder);
        return now != INVALID_FILE_ATTRIBUTES && (now & FILE_ATTRIBUTE_REPARSE_POINT) != 0 && DeleteAsDirLink(folder);
    }

    // TRUE = one of the open folders is a link now: what its path leads to is no longer the chosen folder
    BOOL OpenFolderReplaced(const std::vector<CFolder>& stack)
    {
        if (!MayBeReplaced)
            return FALSE;
        MayBeReplaced = FALSE;
        for (const CFolder& folder : stack)
            if (IsLinkNow(Path.substr(0, folder.PathLen).c_str()))
                return TRUE;
        return FALSE;
    }

    // Path is an ordinary folder: its files go to the script, its subfolders to the stack
    CDelWalkResult OpenFolder(std::vector<CFolder>& stack, DWORD attr)
    {
        // what a drive that strips the ending would list under 'd.' is the content of 'd'
        if (!FileIsUnderItsOwnName(Path.c_str()))
            return dwrRefused;
        int res = AskHiddenFolder(attr);
        if (res == IDCANCEL)
            return dwrCancelled;
        if (OpenFolderReplaced(stack)) // whatever the answer: the walk goes on in the folders above
            return dwrReplaced;
        if (res != IDYES)
            return dwrKept;
        // 'attr' comes from a listing that may be old: a question may have stood on the screen for long.
        // A folder replaced by a link meanwhile is never entered
        if (IsLinkNow(Path.c_str()))
            return dwrReplaced;

        stack.push_back(CFolder());
        CFolder& folder = stack.back();
        folder.PathLen = Path.size();
        folder.Attr = attr;
        folder.Keep = FALSE;
        folder.Next = 0;

        BOOL slash = !Path.empty() && Path.back() == '\\';
        std::string pattern = Path + (slash ? "*" : "\\*");
        WIN32_FIND_DATAW fd;
        HANDLE h = SalFindFirstFile(pattern.c_str(), &fd);
        if (h == INVALID_HANDLE_VALUE)
            return dwrAdded; // empty, or cannot be read: then its delete fails in the worker, which says so
        struct CFindCloser
        {
            HANDLE H;
            ~CFindCloser() { FindClose(H); }
        } closer = {h};
        do
        {
            if (wcscmp(fd.cFileName, L".") == 0 || wcscmp(fd.cFileName, L"..") == 0)
                continue;
            if (Cancelled())
                return dwrCancelled;
            char* nameU8 = SalWToU8Alloc(fd.cFileName);
            if (nameU8 == NULL)
                throw std::bad_alloc();
            try
            {
                if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
                    folder.Dirs.push_back(std::make_pair(std::string(nameU8), fd.dwFileAttributes));
                else
                    AddOp(ocDeleteFile, DELETE_FILE_SIZE, Path + (slash ? "" : "\\") + nameU8, fd.dwFileAttributes);
            }
            catch (...)
            {
                free(nameU8);
                throw;
            }
            free(nameU8);
        } while (SalFindNextFile(h, &fd));
        return dwrAdded;
    }

    // TRUE = Path is a link to a folder: '*res' says what became of it (a hidden one is not asked about,
    // as in the panel's own delete)
    BOOL AddedAsLink(DWORD attr, CDelWalkResult* res)
    {
        if ((attr & FILE_ATTRIBUTE_REPARSE_POINT) == 0 || !DeleteAsDirLink(Path.c_str()))
            return FALSE;
        *res = FileIsUnderItsOwnName(Path.c_str()) ? dwrAdded : dwrRefused;
        if (*res == dwrAdded)
            AddOp(ocDeleteDirLink, DELETE_DIRLINK_SIZE, Path, attr);
        return TRUE;
    }

    // a loop, never a recursion: 4,000 nested folders overflowed the stack (528)
    CDelWalkResult AddFolder(const char* path, DWORD attr)
    {
        Path = path;
        CDelWalkResult res;
        if (AddedAsLink(attr, &res))
            return res;
        std::vector<CFolder> stack;
        BOOL anyKept = FALSE;
        res = OpenFolder(stack, attr);
        if (res != dwrAdded)
            return res;
        while (!stack.empty())
        {
            if (Cancelled())
                return dwrCancelled;
            CFolder& top = stack.back();
            Path.resize(top.PathLen);
            if (OpenFolderReplaced(stack))
                return dwrReplaced;
            if (top.Next < top.Dirs.size())
            {
                DWORD subAttr = top.Dirs[top.Next].second;
                if (Path.empty() || Path.back() != '\\')
                    Path += '\\';
                Path += top.Dirs[top.Next].first;
                top.Next++;
                if (AddedAsLink(subAttr, &res))
                {
                    if (res != dwrAdded)
                        return res;
                    continue;
                }
                size_t parent = stack.size() - 1;
                res = OpenFolder(stack, subAttr); // may move the stack: 'top' is not used any more
                if (res == dwrKept)
                    stack[parent].Keep = TRUE;
                else if (res != dwrAdded)
                    return res;
                continue;
            }
            BOOL keep = top.Keep;
            if (keep)
                anyKept = TRUE;
            else
                AddOp(ocDeleteDir, DELETE_DIR_SIZE, Path, top.Attr);
            stack.pop_back();
            if (keep && !stack.empty())
                stack.back().Keep = TRUE;
        }
        return anyKept ? dwrKept : dwrAdded;
    }
};

struct CDelItem
{
    int Index; // in CShellDelete
    DWORD Attr;
    size_t Len;
};

// the attributes of an item; FALSE = it is gone already. One that cannot be read is taken as a file:
// its delete fails in the worker, which says why.
BOOL GetItemAttr(const char* path, DWORD* attr)
{
    *attr = SalGetFileAttributes(path);
    if (*attr != INVALID_FILE_ATTRIBUTES)
        return TRUE;
    DWORD err = GetLastError();
    if (err == ERROR_FILE_NOT_FOUND || err == ERROR_PATH_NOT_FOUND)
        return FALSE;
    WIN32_FIND_DATAW fd;
    HANDLE h = SalFindFirstFile(path, &fd);
    if (h != INVALID_HANDLE_VALUE)
    {
        FindClose(h);
        *attr = fd.dwFileAttributes;
    }
    else
        *attr = 0;
    return TRUE;
}

// TRUE when 'path' leads through a link: the selected folder that is its first 'folderLen' bytes
// (attributes 'folderAttr'), or a folder between it and the item. One that cannot be checked counts.
BOOL IsLinkBetween(const char* path, size_t folderLen, DWORD folderAttr)
{
    std::string folder(path, folderLen);
    DWORD attr = folderAttr;
    const char* s = path + folderLen;
    while (TRUE)
    {
        if (attr == INVALID_FILE_ATTRIBUTES ||
            (attr & FILE_ATTRIBUTE_REPARSE_POINT) != 0 && DeleteAsDirLink(folder.c_str()))
            return TRUE;
        s = strchr(s + 1, '\\');
        if (s == NULL)
            return FALSE;
        folder.assign(path, s - path);
        attr = SalGetFileAttributes(folder.c_str());
    }
}

} // namespace

COperations* SalBuildDeleteScript(HWND parent, CShellDelete& del, BOOL (*isCancelled)())
{
    CALL_STACK_MESSAGE1("SalBuildDeleteScript()");

    COperations* script = NULL;
    BOOL cancelled = FALSE;
    try
    {
        std::vector<CDelItem> items;
        std::unordered_map<std::string, DWORD> folders; // the selected folders and links to folders
        std::unordered_set<std::string> seen;
        std::vector<int> covered; // items deleted with a selected folder, or listed twice
        for (int i = 0; i < del.GetCount(); i++)
        {
            if (del.GetState(i) != SALSHDEL_PENDING)
                continue;
            if (!seen.insert(del.GetPath(i)).second)
            {
                covered.push_back(i); // the Find window lists an item once for each search folder it is in
                continue;
            }
            CDelItem item;
            item.Index = i;
            item.Len = strlen(del.GetPath(i));
            if (!GetItemAttr(del.GetPath(i), &item.Attr))
            {
                del.SetState(i, SALSHDEL_DONE);
                continue;
            }
            items.push_back(item);
            if (item.Attr & FILE_ATTRIBUTE_DIRECTORY)
                folders[del.GetPath(i)] = item.Attr;
        }

        // An item inside a selected folder (the Find window lists both) is deleted with it - unless a
        // link lies between them (or is that folder): the link is deleted, not what it leads to, so
        // the item is deleted by itself, and before the link.
        BOOL nested = FALSE;
        std::vector<CDelItem> own;
        for (const CDelItem& item : items)
        {
            BOOL isCovered = FALSE;
            if (!folders.empty())
            {
                std::string up = del.GetPath(item.Index);
                size_t sep;
                while (!isCovered && (sep = up.rfind('\\')) != std::string::npos && sep > 2)
                {
                    up.resize(sep);
                    std::unordered_map<std::string, DWORD>::const_iterator f = folders.find(up);
                    if (f == folders.end())
                        continue;
                    nested = TRUE;
                    isCovered = !IsLinkBetween(del.GetPath(item.Index), up.size(), f->second);
                }
            }
            if (isCovered)
                covered.push_back(item.Index);
            else
                own.push_back(item);
        }
        if (nested) // the inner items first
            std::stable_sort(own.begin(), own.end(), [](const CDelItem& a, const CDelItem& b) { return a.Len > b.Len; });

        CDeleteScriptBuilder builder(parent, isCancelled);
        struct CNewState
        {
            int Index, State;
            HRESULT Error;
            size_t First, End; // its operations in the builder
        };
        std::vector<CNewState> states; // applied when the script exists
        for (const CDelItem& item : own)
        {
            size_t before = builder.Count();
            CDelWalkResult res = builder.AddItem(del.GetPath(item.Index), item.Attr);
            if (res == dwrCancelled)
            {
                cancelled = TRUE;
                break;
            }
            if (res == dwrRefused || res == dwrReplaced)
                builder.Rollback(before);
            CNewState state = {item.Index, res == dwrAdded ? SALSHDEL_DONE : (res == dwrKept ? SALSHDEL_DECLINED : SALSHDEL_FAILED), S_OK, before, builder.Count()};
            if (state.State == SALSHDEL_FAILED)
                state.Error = HRESULT_FROM_WIN32(res == dwrReplaced ? ERROR_FILE_INVALID : ERROR_INVALID_NAME);
            states.push_back(state);
        }
        if (!cancelled)
        {
            // from the last one: removing operations moves only those behind them
            for (size_t i = states.size(); i-- > 0;)
            {
                CNewState& s = states[i];
                if (!builder.LeadsThroughLinkNow(s.First, s.End, del.GetPath(s.Index)))
                    continue;
                builder.Remove(s.First, s.End);
                s.State = SALSHDEL_FAILED;
                s.Error = HRESULT_FROM_WIN32(ERROR_FILE_INVALID);
            }
        }
        if (!cancelled)
        {
            if (builder.Count() > 0)
            {
                script = builder.CreateScript();
                if (script == NULL)
                    throw std::bad_alloc();
            }
            for (const CNewState& s : states)
                del.SetState(s.Index, s.State, s.Error);
            for (int i : covered)
                del.SetState(i, SALSHDEL_DONE);
        }
    }
    catch (const std::bad_alloc&)
    {
        TRACE_E(LOW_MEMORY);
        if (script != NULL)
            FreeScript(script);
        script = NULL;
    }

    // nothing is left pending: cancelled, or low memory (nothing deleted, reported)
    for (int i = 0; i < del.GetCount(); i++)
        if (del.GetState(i) == SALSHDEL_PENDING)
            del.SetState(i, cancelled ? SALSHDEL_CANCELLED : SALSHDEL_FAILED, cancelled ? S_OK : E_OUTOFMEMORY);
    return script;
}

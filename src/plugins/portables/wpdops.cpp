// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

/*
	Windows Portable Devices Plugin

	wpdops.cpp
	Feature 433: the file operations (see wpdops.h). Data safety (CLAUDE.md
	"Never lose the user's data"):
	- a disk file is replaced through a temporary file beside it that takes its
	  place only when complete (salsafereplace.h, rule 105);
	- a device file is replaced by renaming it aside, writing the new one under
	  the name, and only then deleting the old one by its object id; a failed
	  write gives the old one its name back;
	- the source of a move goes only after its copy is confirmed complete (the
	  size), a folder only when everything in it is gone;
	- a device folder is deleted only when everything in it was deleted; one that
	  cannot be listed whole is not deleted;
	- a device name Windows cannot hold is refused, never changed; nothing is cut.
*/

#include "precomp.h"
#include "fxfs.h"
#include "wpdfs.h"
#include "wpdfscontentlevel.h"
#include "wpdops.h"
#include "lang/lang.rh"
#include "../../common/salwpdrules.h"
#include "../../common/salsafereplace.h"
#include "../../common/salrandom.h"
#include "../../common/salsamefile.h" // review 5: the files written, by the file system's identity
#include "../../common/salreparse.h"  // SalListedDirIsLink: a cloud placeholder is a folder, a junction a link
#include <splunicode.h>
#include <splloadstru8.h>

using namespace ATL;

extern CWpdDeviceList g_oDeviceList;

#define WPD_MAX_DEPTH 128

// ---------------------------------------------------------------------------- texts

const char* WpdText(int id)
{
    return SplLoadStrU8(SalamanderGeneral, FxGetLangInstance(), id);
}

std::string WpdFormat(int id, const std::string& arg)
{
    const char* fmt = WpdText(id);
    size_t n = strlen(fmt) + arg.size() + 16;
    std::string out(n, '\0');
    _snprintf_s(&out[0], n, _TRUNCATE, fmt, arg.c_str()); // the buffer holds the whole text: nothing is cut
    out.resize(strlen(out.c_str()));
    return out;
}

void WpdMessage(HWND parent, const std::string& text)
{
    SalamanderGeneral->SalMessageBox(parent, text.c_str(), WpdText(IDS_ERRTITLE), MB_OK | MB_ICONEXCLAMATION);
}

static std::string U8(const std::wstring& w)
{
    std::string s;
    char* p = SplWToU8Alloc(w.c_str());
    if (p != nullptr)
    {
        s = p;
        free(p);
    }
    return s;
}

static bool W(const char* u8, std::wstring& w)
{
    WCHAR* p = SplU8ToWAlloc(u8);
    if (p == nullptr)
        return false;
    w = p;
    free(p);
    return true;
}

static std::string SysText(DWORD err)
{
    return WpdErrorTextU8(HRESULT_FROM_WIN32(err));
}

// a local path for the wide file API: always the \\?\ form (no MAX_PATH limit, no normalization -
// the paths come normalized from the core and from the disk itself)
static std::wstring LongW(const std::wstring& p)
{
    if (p.compare(0, 4, L"\\\\?\\") == 0)
        return p;
    if (p.size() >= 2 && p[0] == L'\\' && p[1] == L'\\')
        return L"\\\\?\\UNC\\" + p.substr(2);
    return L"\\\\?\\" + p;
}

static std::wstring StripLongW(const std::wstring& p)
{
    if (p.compare(0, 8, L"\\\\?\\UNC\\") == 0)
        return L"\\\\" + p.substr(8);
    if (p.compare(0, 4, L"\\\\?\\") == 0)
        return p.substr(4);
    return p;
}

static std::string JoinU8(const std::string& dir, const std::string& name)
{
    if (!dir.empty() && dir.back() == '\\')
        return dir + name;
    return dir + "\\" + name;
}

static std::wstring JoinW(const std::wstring& dir, const std::wstring& name)
{
    if (!dir.empty() && dir.back() == L'\\')
        return dir + name;
    return dir + L"\\" + name;
}

bool WpdIsPlainValidName(const char* nameU8)
{
    if (nameU8 == nullptr || nameU8[0] == 0 || strchr(nameU8, '\\') != nullptr || strchr(nameU8, '/') != nullptr)
        return false;
    return SalamanderGeneral->SalIsValidFileNameComponent(nameU8) != FALSE;
}

// "12 345, 30.11.2026, 10:00:00" for the overwrite question
static std::string FileDataText(bool hasSize, ULONGLONG size, bool hasTime, const FILETIME& utc)
{
    std::string s;
    if (hasSize)
    {
        char num[64];
        CQuadWord q;
        q.Set((DWORD)(size & 0xFFFFFFFF), (DWORD)(size >> 32));
        s = SalamanderGeneral->NumberToStr(num, q);
    }
    FILETIME local;
    SYSTEMTIME st;
    if (hasTime && FileTimeToLocalFileTime(&utc, &local) && FileTimeToSystemTime(&local, &st))
    {
        WCHAR d[80], t[80];
        if (GetDateFormatW(LOCALE_USER_DEFAULT, DATE_SHORTDATE, &st, nullptr, d, _countof(d)) > 0 &&
            GetTimeFormatW(LOCALE_USER_DEFAULT, 0, &st, nullptr, t, _countof(t)) > 0)
        {
            if (!s.empty())
                s += ", ";
            s += U8(d) + ", " + U8(t);
        }
    }
    return s;
}

// ---------------------------------------------------------------------------- the operation

enum CXfer
{
    xOk = 0,      // done
    xSkipped = 1, // the user skipped it - the source stays, not an error
    xFailed = 2,  // an error (reported), or the operation was cancelled
};

static CXfer Agg(CXfer a, CXfer b)
{
    return a > b ? a : b;
}

class CWpdOp
{
public:
    HWND Parent;
    bool Cancelled = false;
    bool Failed = false;
    bool OverAll = false, OverSkipAll = false, ErrSkipAll = false;
    bool NonEmptyAll = false, NonEmptySkipAll = false;
    BOOL ConfirmOverwrite = TRUE, ConfirmNonEmpty = TRUE;
    std::unique_ptr<CWpdWait> WaitWnd;

    explicit CWpdOp(HWND parent) : Parent(parent)
    {
        BOOL b;
        if (SalamanderGeneral->GetConfigParameter(SALCFG_CNFRMFILEOVER, &b, sizeof(b), nullptr))
            ConfirmOverwrite = b;
        if (SalamanderGeneral->GetConfigParameter(SALCFG_CNFRMNEDIRDEL, &b, sizeof(b), nullptr))
            ConfirmNonEmpty = b;
    }
    void WaitText(const std::string& text)
    {
        if (WaitWnd == nullptr)
            WaitWnd.reset(new CWpdWait(text));
        else
            WaitWnd->SetText(text);
    }
    void Wait(int fmtId, const std::string& name) { WaitText(WpdFormat(fmtId, name)); }
    bool CheckCancel()
    {
        if (!Cancelled && WaitWnd != nullptr && WaitWnd->Pressed())
            Cancelled = true;
        return Cancelled;
    }
    // an item failed: Skip / Skip all / Cancel
    void Error(const std::string& name, const std::string& text)
    {
        Failed = true;
        if (!ErrSkipAll && !CheckCancel())
            ShowError(name, text);
    }
    // a request to the device failed; one that was left unanswered may have changed the device all the same, and it
    // is left only after Cancel - that must not be the reason to say nothing
    void DeviceError(const std::string& name, int fmtId, HRESULT hr)
    {
        std::string text = WpdFormat(fmtId, WpdErrorTextU8(hr));
        if (hr == WPD_E_MAYBEDONE)
            ErrorAlways(name, text);
        else
            Error(name, text);
    }
    // the user must learn this one also after Cancel: something is on the device that is not right
    void ErrorAlsoCancelled(const std::string& name, const std::string& text)
    {
        Failed = true;
        if (!ErrSkipAll)
            ShowError(name, text);
    }
    // ... and this one even after "Skip all" (where a file of theirs now is)
    void ErrorAlways(const std::string& name, const std::string& text)
    {
        Failed = true;
        ShowError(name, text);
    }
    void ShowError(const std::string& name, const std::string& text)
    {
        int r = SalamanderGeneral->DialogError(Parent, BUTTONS_SKIPCANCEL, name.c_str(), text.c_str(), WpdText(IDS_ERRTITLE));
        if (r == DIALOG_SKIPALL)
            ErrSkipAll = true;
        else if (r != DIALOG_SKIP)
            Cancelled = true;
    }
    // TRUE = replace the existing 'target'
    bool AskOverwrite(const std::string& target, const std::string& targetData, const std::string& source,
                      const std::string& sourceData)
    {
        if (OverAll || !ConfirmOverwrite)
            return true;
        if (OverSkipAll)
            return false;
        int r = SalamanderGeneral->DialogOverwrite(Parent, BUTTONS_YESALLSKIPCANCEL, target.c_str(), targetData.c_str(),
                                                   source.c_str(), sourceData.c_str());
        switch (r)
        {
        case DIALOG_ALL:
            OverAll = true;
            return true;
        case DIALOG_YES:
            return true;
        case DIALOG_SKIPALL:
            OverSkipAll = true;
            return false;
        case DIALOG_SKIP:
            return false;
        default:
            Cancelled = true;
            return false;
        }
    }
    bool Ok() const { return !Failed && !Cancelled; }
    // review 4/5: the local files this operation has written - by the file system's identity (an 8.3
    // short name or another case of the name reaches the same file), and by path where the volume gives
    // no usable id; hashed, so a large tree costs no quadratic scan
    std::set<std::string> WrittenIds;
    std::set<std::wstring> WrittenPaths;
    // the device objects this operation has created (an upload never replaces one of them)
    std::set<std::wstring> CreatedIds;

    static std::wstring PathKey(const std::wstring& path)
    {
        std::wstring k = path;
        if (!k.empty())
            CharUpperBuffW(&k[0], (DWORD)k.size());
        return k;
    }
    static void IdKeys(const CSalFileIdentity& id, std::vector<std::string>& keys)
    {
        keys.clear();
        char buf[96];
        if (id.Valid && id.Has128 && SalIdIsUsable(id.Id128, 16))
        {
            std::string k = "128:";
            sprintf_s(buf, "%016llx:", id.Vsn64);
            k += buf;
            for (int i = 0; i < 16; i++)
            {
                sprintf_s(buf, "%02x", id.Id128[i]);
                k += buf;
            }
            keys.push_back(k);
        }
        if (id.Valid && id.Has64 && SalIdIsUsable((const BYTE*)&id.Index64, 8))
        {
            sprintf_s(buf, "64:%08lx:%016llx", (unsigned long)id.Vsn32, id.Index64);
            keys.push_back(buf);
        }
    }
    void NoteWritten(const std::wstring& path)
    {
        WrittenPaths.insert(PathKey(path));
        CSalFileIdentity id;
        // plain path: the callers give LongW, the exact form
        if (SalGetFileIdentityW(path.c_str(), FALSE, &id))
        {
            std::vector<std::string> keys;
            IdKeys(id, keys);
            for (const std::string& k : keys)
                WrittenIds.insert(k);
        }
    }
    // is the existing file 'path' one this operation wrote? TRUE also when that cannot be told
    // (not everything checked = not replaced)
    bool WasWritten(const std::wstring& path) const
    {
        if (WrittenPaths.empty())
            return false;
        if (WrittenPaths.count(PathKey(path)) != 0)
            return true;
        CSalFileIdentity id;
        // plain path: the callers give LongW, the exact form
        if (!SalGetFileIdentityW(path.c_str(), FALSE, &id))
            return true;
        std::vector<std::string> keys;
        IdKeys(id, keys);
        for (const std::string& k : keys)
            if (WrittenIds.count(k) != 0)
                return true;
        return false;
    }
};

// ---------------------------------------------------------------------------- the panel

bool WpdCollectPanelItems(HWND parent, int panel, int selectedFiles, int selectedDirs, std::vector<CWpdSelItem>& items)
{
    items.clear();
    std::vector<const CFileData*> files;
    BOOL isDir = FALSE;
    if (selectedFiles == 0 && selectedDirs == 0)
    {
        const CFileData* f = SalamanderGeneral->GetPanelFocusedItem(panel, &isDir);
        if (f != nullptr)
            files.push_back(f);
    }
    else
    {
        int index = 0;
        const CFileData* f;
        while ((f = SalamanderGeneral->GetPanelSelectedItem(panel, &index, &isDir)) != nullptr)
            files.push_back(f);
    }
    for (const CFileData* f : files)
    {
        auto* item = reinterpret_cast<CFxItem*>(f->PluginData);
        if (item == nullptr || !static_cast<CWpdItem*>(item)->IsContent())
        {
            items.clear();
            WpdMessage(parent, WpdText(IDS_ERRNOTCONTENT));
            return false;
        }
        auto* c = static_cast<CWpdBaseContentItem*>(static_cast<CWpdItem*>(item));
        CWpdSelItem s;
        s.Device = c->GetDeviceNoAddRef();
        s.Info = c->GetInfo();
        s.Epoch = c->GetEpoch();
        s.NameU8 = f->Name;
        if (!items.empty() && s.Device != items[0].Device) // (one panel shows one device)
        {
            items.clear();
            WpdMessage(parent, WpdText(IDS_ERRNOTCONTENT));
            return false;
        }
        items.push_back(s);
    }
    return !items.empty();
}

static bool NameMatchesU8(const std::wstring& w, const std::string& u8)
{
    std::wstring w2;
    return W(u8.c_str(), w2) && SalWpdNameEqual(w.c_str(), w2.c_str());
}

HRESULT WpdGetPanelItem(CWpdObjects& obj, const CWpdSelItem& item, bool changes, CWpdObjectInfo& now)
{
    HRESULT hr = obj.GetInfo(item.Info.Id, now);
    if (FAILED(hr))
        return hr;
    const CWpdObjectInfo& was = item.Info;
    bool same = !was.IsFolder && !now.IsFolder && was.Name == now.Name && was.HasSize && now.HasSize && was.Size == now.Size &&
                was.HasTime && now.HasTime && CompareFileTime(&was.LastWrite, &now.LastWrite) == 0;
    return SalWpdIdMayBeUsed(obj.Epoch() == item.Epoch, changes, same) ? S_OK : WPD_E_RECONNECTED;
}

HRESULT WpdResolveFolder(const std::vector<std::string>& comps, CWpdDevice** device, std::wstring& folderId, ULONG& epoch)
{
    *device = nullptr;
    folderId.clear();
    epoch = 0;
    if (comps.size() < 2)
        return S_FALSE; // the root or a device: no folder for files
    CWpdWait wait(WpdText(IDS_WAITDEVICE));
    HRESULT hr = g_oDeviceList.Update();
    if (FAILED(hr))
        return hr;
    CWpdDevice* found = nullptr;
    for (unsigned i = 0; i < g_oDeviceList.GetCount() && found == nullptr; i++)
    {
        CWpdDevice* d = g_oDeviceList.GetDeviceNoAddRef(i);
        if (d->IsHidden())
            continue;
        CFxString name; // the name the panel shows (CWpdDeviceItem::GetName)
        d->GetFriendlyName(name);
        std::wstring wname;
        if (!name.IsEmpty())
            W(name.GetString(), wname);
        else
            wname = d->GetPnpId();
        if (NameMatchesU8(wname, comps[0]))
            found = d;
    }
    if (found == nullptr)
        return S_FALSE;
    CWpdObjects obj(found);
    if (FAILED(obj.OpenResult()))
        return obj.OpenResult();
    std::wstring parent = WPD_DEVICE_OBJECT_ID;
    for (size_t level = 1; level < comps.size(); level++)
    {
        std::wstring name;
        if (!W(comps[level].c_str(), name))
            return S_FALSE;
        auto isIt = [name, level](const CWpdObjectInfo& k)
        { return (level == 1 ? k.IsStorage : k.IsFolder) && SalWpdNameEqual(k.Name.c_str(), name.c_str()); };
        std::vector<CWpdObjectInfo> kids;
        hr = obj.List(parent, kids, isIt); // ends with the folder
        if (FAILED(hr))
            return hr;
        if (kids.empty() || !isIt(kids.back()))
            return S_FALSE;
        parent = kids.back().Id;
    }
    found->AddRef();
    *device = found;
    folderId = parent;
    epoch = obj.Epoch();
    return S_OK;
}

// ---------------------------------------------------------------------------- device -> disk

static CXfer DownloadFile(CWpdOp& op, CWpdObjects& obj, const CWpdObjectInfo& info, const std::wstring& localPath,
                          const std::string& srcDisp, const std::string& dstDisp, bool move)
{
    op.Wait(IDS_WAITCOPYFROM, srcDisp);
    if (op.CheckCancel())
        return xFailed;
    std::wstring lp = LongW(localPath);
    WIN32_FILE_ATTRIBUTE_DATA fad;
    bool existed = false;
    if (GetFileAttributesExW(lp.c_str(), GetFileExInfoStandard, &fad))
    {
        if (fad.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
        {
            op.Error(dstDisp, WpdText(IDS_ERRISFOLDER));
            return xFailed;
        }
        // review 4: a file this operation has just written is never replaced by it (two device names that
        // differ only in case land on one disk file - after "All" the second would replace the first and a
        // move would remove both sources)
        if (op.WasWritten(lp))
        {
            op.Error(dstDisp, WpdText(IDS_ERREXISTS));
            return xFailed;
        }
        // review 2: a USB stick is also a WPD device - the disk file may be this very device file seen
        // through its drive letter; replacing it and then deleting the source by its id could delete the
        // only copy. A move from such a device never replaces an existing disk file.
        if (move && obj.IsMassStorage())
        {
            op.Error(dstDisp, WpdText(IDS_ERRMOVEMSC));
            return xFailed;
        }
        ULONGLONG localSize = ((ULONGLONG)fad.nFileSizeHigh << 32) | fad.nFileSizeLow;
        if (!op.AskOverwrite(dstDisp, FileDataText(true, localSize, true, fad.ftLastWriteTime), srcDisp,
                             FileDataText(info.HasSize, info.Size, info.HasTime, info.LastWrite)))
            return op.Cancelled ? xFailed : xSkipped;
        existed = true;
    }

    HRESULT hr = obj.OpenRead(info.Id);
    if (FAILED(hr))
    {
        op.Error(srcDisp, WpdFormat(IDS_ERRREAD, WpdErrorTextU8(hr)));
        return xFailed;
    }

    // an existing file keeps its content until the new one is complete (rule 105)
    WCHAR* temp = nullptr;
    HANDLE h = INVALID_HANDLE_VALUE;
    if (existed)
    {
        DWORD e = ERROR_SUCCESS;
        if (!SalCreateTempNextToW(lp.c_str(), L"tcwpd", &temp, &h, &e))
        {
            op.Error(dstDisp, WpdFormat(IDS_ERRLOCALCREATE, SysText(e)));
            return xFailed;
        }
    }
    else
    {
        h = CreateFileW(lp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (h == INVALID_HANDLE_VALUE)
        {
            op.Error(dstDisp, WpdFormat(IDS_ERRLOCALCREATE, SysText(GetLastError())));
            return xFailed;
        }
    }

    bool ok = true;
    bool reported = false;
    ULONGLONG copied = 0;
    for (;;)
    {
        if (op.CheckCancel())
        {
            ok = false;
            break;
        }
        ULONG got = 0;
        hr = obj.Read(got);
        if (FAILED(hr))
        {
            ok = false;
            reported = true;
            op.Error(srcDisp, WpdFormat(IDS_ERRREAD, WpdErrorTextU8(hr)));
            break;
        }
        if (got == 0) // (a short read with S_FALSE is not the end - only no data is)
            break;
        DWORD written = 0;
        if (!WriteFile(h, obj.Data(), got, &written, nullptr) || written != got)
        {
            DWORD e = GetLastError();
            ok = false;
            reported = true;
            op.Error(dstDisp, WpdFormat(IDS_ERRLOCALWRITE, SysText(e)));
            break;
        }
        copied += got;
    }
    obj.CloseStream();
    if (ok && info.HasSize && copied != info.Size) // the device stopped early without an error
    {
        ok = false;
        reported = true;
        op.Error(srcDisp, WpdText(IDS_ERRINCOMPLETE));
    }
    if (ok && info.HasTime)
        SetFileTime(h, nullptr, nullptr, &info.LastWrite);
    DWORD closeErr = ERROR_SUCCESS;
    if (ok && (move || temp != nullptr) && !FlushFileBuffers(h))
        closeErr = GetLastError();
    if (!CloseHandle(h) && closeErr == ERROR_SUCCESS)
        closeErr = GetLastError();
    if (ok && closeErr != ERROR_SUCCESS)
    {
        ok = false;
        reported = true;
        op.Error(dstDisp, WpdFormat(IDS_ERRLOCALWRITE, SysText(closeErr)));
    }
    if (!ok)
    {
        // only what this operation created goes: the temporary file, or the new partial file
        DeleteFileW(temp != nullptr ? temp : lp.c_str());
        free(temp);
        if (!reported)
            op.Failed = true; // cancelled
        return xFailed;
    }
    if (temp != nullptr)
    {
        DWORD e = ERROR_SUCCESS;
        CSalReplaceResult rr = SalReplaceWithTempW(lp.c_str(), temp, TRUE, FALSE, &e);
        if (rr == srrLeftAtTemp) // the old file is gone, the new content is only in the temporary file: kept
        {
            op.ErrorAlways(dstDisp, WpdFormat(IDS_ERRLEFTATTEMP, U8(StripLongW(temp))));
            free(temp);
            return xFailed;
        }
        if (rr != srrDone)
        {
            if (rr == srrFailedKept)
                DeleteFileW(temp);
            op.Error(dstDisp, WpdFormat(IDS_ERRLOCALWRITE, SysText(e)));
            free(temp);
            return xFailed;
        }
        free(temp);
    }
    op.NoteWritten(lp);
    if (move)
    {
        // the source goes only when the device confirms the size that arrived (asked again now)
        CWpdObjects::CFinish finish(obj);
        CWpdObjectInfo now;
        if (FAILED(obj.GetInfo(info.Id, now)) || !SalWpdMoveMayRemoveSource(now.HasSize, now.Size, copied))
        {
            op.Error(srcDisp, WpdText(IDS_ERRMOVEKEPT));
            return xFailed;
        }
        hr = obj.DeleteOne(info.Id);
        if (FAILED(hr))
        {
            op.DeviceError(srcDisp, IDS_ERRDELETE, hr);
            return xFailed;
        }
    }
    return xOk;
}

// review 4: the whole source tree is listed before anything is written - a folder copied or moved into
// one of its own subfolders (a USB stick seen as a device and through its drive letter) would otherwise
// list what the operation has just written and nest to the depth limit
struct CDevNode
{
    CWpdObjectInfo Info;
    HRESULT ListHr = S_OK; // a folder that could not be listed: nothing of it is copied
    bool TooDeep = false;
    std::vector<CDevNode> Kids;
};

static void SnapDevTree(CWpdOp& op, CWpdObjects& obj, CDevNode& n, int depth)
{
    if (!n.Info.IsFolder)
        return;
    if (depth >= WPD_MAX_DEPTH)
    {
        n.TooDeep = true;
        return;
    }
    if (op.CheckCancel())
    {
        n.ListHr = E_ABORT;
        return;
    }
    std::vector<CWpdObjectInfo> kids;
    n.ListHr = obj.List(n.Info.Id, kids);
    if (FAILED(n.ListHr))
        return;
    n.Kids.resize(kids.size());
    for (size_t i = 0; i < kids.size(); i++)
    {
        n.Kids[i].Info = kids[i];
        SnapDevTree(op, obj, n.Kids[i], depth + 1);
    }
}

// a device folder is removed only when it is empty now (review 4: the driver's own refusal of a folder
// that is not empty is not relied on - a camera may write into it meanwhile, a moved item may have
// landed inside it)
static HRESULT DeleteEmptyDeviceFolder(CWpdObjects& obj, const std::wstring& id)
{
    std::vector<CWpdObjectInfo> now;
    HRESULT hr = obj.List(id, now, [](const CWpdObjectInfo&)
                          { return true; }); // one is enough to know
    if (FAILED(hr))
        return hr;
    if (!now.empty())
        return HRESULT_FROM_WIN32(ERROR_DIR_NOT_EMPTY);
    return obj.DeleteOne(id);
}

static CXfer DownloadItem(CWpdOp& op, CWpdObjects& obj, const CDevNode& node, const std::wstring& localDir,
                          const std::string& srcDispDir, const std::string& dstDispDir, bool move)
{
    if (op.CheckCancel())
        return xFailed;
    const CWpdObjectInfo& info = node.Info;
    std::string nameU8 = U8(info.Name);
    std::string srcDisp = JoinU8(srcDispDir, nameU8);
    std::string dstDisp = JoinU8(dstDispDir, nameU8);
    // a name Windows cannot hold is refused, never changed (another name would be another file)
    if (info.Name.empty() || !SalamanderGeneral->SalIsValidFileNameComponent(nameU8.c_str()))
    {
        op.Error(srcDisp, WpdText(IDS_ERRBADNAME));
        return xFailed;
    }
    std::wstring localPath = JoinW(localDir, info.Name);
    if (!info.IsFolder)
        return DownloadFile(op, obj, info, localPath, srcDisp, dstDisp, move);

    if (node.TooDeep)
    {
        op.Error(srcDisp, WpdText(IDS_ERRTOODEEP));
        return xFailed;
    }
    if (FAILED(node.ListHr))
    {
        if (node.ListHr != E_ABORT)
            op.Error(srcDisp, WpdFormat(IDS_ERRLIST, WpdErrorTextU8(node.ListHr)));
        else
            op.Failed = true;
        return xFailed;
    }
    op.Wait(IDS_WAITCOPYFROM, srcDisp);
    std::wstring lp = LongW(localPath);
    DWORD attr = GetFileAttributesW(lp.c_str());
    bool targetExisted = attr != INVALID_FILE_ATTRIBUTES;
    if (!targetExisted)
    {
        if (!CreateDirectoryW(lp.c_str(), nullptr))
        {
            op.Error(dstDisp, WpdFormat(IDS_ERRLOCALMKDIR, SysText(GetLastError())));
            return xFailed;
        }
    }
    else if (!(attr & FILE_ATTRIBUTE_DIRECTORY))
    {
        op.Error(dstDisp, WpdText(IDS_ERRISFILE));
        return xFailed;
    }
    CXfer r = xOk;
    for (const CDevNode& k : node.Kids)
    {
        if (op.CheckCancel())
            return xFailed;
        r = Agg(r, DownloadItem(op, obj, k, localPath, srcDisp, dstDisp, move));
    }
    if (op.Cancelled)
        return xFailed;
    if (move && r == xOk && targetExisted && obj.IsMassStorage())
    {
        // review 3: the disk folder may be this very folder (a USB stick through its drive letter) -
        // the source folder is not removed
        op.Error(srcDisp, WpdText(IDS_ERRMOVEMSC));
        return xFailed;
    }
    if (move && r == xOk) // everything in it moved: the folder goes, when it is empty now
    {
        HRESULT hr = DeleteEmptyDeviceFolder(obj, info.Id);
        if (FAILED(hr))
        {
            op.DeviceError(srcDisp, IDS_ERRDELETE, hr);
            return xFailed;
        }
    }
    return r;
}

bool WpdDownload(HWND parent, const std::vector<CWpdSelItem>& items, const std::string& srcDisplayDir,
                 const char* targetDirU8, bool move)
{
    if (items.empty())
        return false;
    CWpdOp op(parent);
    std::wstring targetW;
    if (!W(targetDirU8, targetW) || targetW.empty())
    {
        WpdMessage(parent, WpdText(IDS_ERRTOOLONG));
        return false;
    }
    std::string dstDispDir = targetDirU8;
    op.Wait(IDS_WAITCOPYFROM, JoinU8(srcDisplayDir, items[0].NameU8));
    CWpdObjects obj(items[0].Device, move ? items[0].Epoch : 0);
    if (FAILED(obj.OpenResult()))
    {
        if (!op.CheckCancel())
            WpdMessage(parent, WpdFormat(IDS_ERRDEVICEOPEN, WpdErrorTextU8(obj.OpenResult())));
        return false;
    }
    // every selected tree is listed first (review 4), then copied
    std::vector<CDevNode> trees;
    for (const CWpdSelItem& it : items)
    {
        if (op.CheckCancel())
            break;
        CDevNode n;
        HRESULT hr = WpdGetPanelItem(obj, it, move, n.Info);
        if (FAILED(hr))
        {
            op.Error(JoinU8(srcDisplayDir, it.NameU8), WpdFormat(IDS_ERRREAD, WpdErrorTextU8(hr)));
            continue;
        }
        op.Wait(IDS_WAITCOPYFROM, JoinU8(srcDisplayDir, it.NameU8));
        SnapDevTree(op, obj, n, 0);
        trees.push_back(std::move(n));
    }
    for (const CDevNode& n : trees)
    {
        if (op.CheckCancel())
            break;
        DownloadItem(op, obj, n, targetW, srcDisplayDir, dstDispDir, move);
    }
    return op.Ok();
}

// ---------------------------------------------------------------------------- disk -> device

static const CWpdObjectInfo* FindKid(const std::vector<CWpdObjectInfo>& kids, const std::wstring& name)
{
    for (const CWpdObjectInfo& k : kids)
        if (SalWpdNameEqual(k.Name.c_str(), name.c_str()))
            return &k;
    return nullptr;
}

static CXfer UploadFile(CWpdOp& op, CWpdObjects& obj, const std::wstring& localPath, const std::wstring& name,
                        const std::wstring& parentId, std::vector<CWpdObjectInfo>& kids, const std::string& srcDisp,
                        const std::string& dstDisp, bool move)
{
    op.Wait(IDS_WAITCOPYTO, srcDisp);
    if (op.CheckCancel())
        return xFailed;
    std::wstring lp = LongW(localPath);
    WIN32_FILE_ATTRIBUTE_DATA fad;
    if (!GetFileAttributesExW(lp.c_str(), GetFileExInfoStandard, &fad))
    {
        op.Error(srcDisp, WpdFormat(IDS_ERRLOCALREAD, SysText(GetLastError())));
        return xFailed;
    }
    ULONGLONG size = ((ULONGLONG)fad.nFileSizeHigh << 32) | fad.nFileSizeLow;

    bool replacing = false;
    CWpdObjectInfo old;
    if (const CWpdObjectInfo* ex = FindKid(kids, name))
    {
        if (ex->IsFolder)
        {
            op.Error(dstDisp, WpdText(IDS_ERRISFOLDER));
            return xFailed;
        }
        // review 5: a file this operation has just put on the device is never replaced by it (two local
        // names that differ only in case, in a case-sensitive folder, land on one device name)
        if (op.CreatedIds.count(ex->Id) != 0)
        {
            op.Error(dstDisp, WpdText(IDS_ERREXISTS));
            return xFailed;
        }
        // review 3: on a mass-storage device (a USB stick) the device file may be the very disk file of the
        // source, and how its driver names objects across a rename is not known - nothing is replaced there
        if (obj.IsMassStorage())
        {
            op.Error(dstDisp, WpdText(IDS_ERRMOVEMSC));
            return xFailed;
        }
        if (!op.AskOverwrite(dstDisp, FileDataText(ex->HasSize, ex->Size, ex->HasTime, ex->LastWrite), srcDisp,
                             FileDataText(true, size, true, fad.ftLastWriteTime)))
            return op.Cancelled ? xFailed : xSkipped;
        replacing = true;
        old = *ex;
    }

    HANDLE lf = CreateFileW(lp.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, nullptr);
    if (lf == INVALID_HANDLE_VALUE)
    {
        op.Error(srcDisp, WpdFormat(IDS_ERRLOCALREAD, SysText(GetLastError())));
        return xFailed;
    }

    // the old file is renamed aside first; it is deleted only when the new one is in place
    std::wstring aside;
    if (replacing)
    {
        for (int i = 0; i < 16; i++)
        {
            DWORD rnd = 0;
            SalGenRandom(&rnd, sizeof(rnd));
            aside = SalWpdAsideName(rnd, old.Name.c_str());
            if (FindKid(kids, aside) == nullptr)
                break;
        }
        HRESULT hr = obj.Rename(old.Id, aside);
        if (FAILED(hr))
        {
            CloseHandle(lf);
            if (hr == WPD_E_MAYBEDONE)
                op.ErrorAlways(dstDisp, WpdFormat(IDS_ERRMAYBEASIDE, U8(aside)));
            else
                op.DeviceError(dstDisp, IDS_ERRWRITE, hr);
            return xFailed;
        }
    }

    // While the old file is aside, a request is not left after two seconds: with it the connection would be
    // gone, and the old file could not get its name back. Cancel takes effect between two blocks.
    std::unique_ptr<CWpdObjects::CFinish> whileAside;
    if (replacing)
        whileAside.reset(new CWpdObjects::CFinish(obj));
    HRESULT hr = obj.CreateObjectFile(parentId, name, size);
    HRESULT failHr = hr;
    bool ok = SUCCEEDED(hr);
    DWORD localErr = ERROR_SUCCESS;
    ULONGLONG sent = 0;
    if (ok)
    {
        for (;;)
        {
            if (op.CheckCancel())
            {
                ok = false;
                failHr = S_OK;
                break;
            }
            DWORD got = 0;
            if (!ReadFile(lf, obj.Data(), obj.ChunkSize(), &got, nullptr))
            {
                localErr = GetLastError();
                ok = false;
                break;
            }
            if (got == 0)
                break;
            hr = obj.Write(got);
            if (FAILED(hr))
            {
                failHr = hr;
                ok = false;
                break;
            }
            sent += got;
        }
        if (ok && sent != size) // the local file changed while it was read
        {
            ok = false;
            localErr = ERROR_INVALID_DATA;
        }
    }
    // from here on the file is brought into its final state: Cancel stops the next one
    CWpdObjects::CFinish finish(obj);
    std::wstring newId;
    if (ok)
    {
        hr = obj.Commit(newId);
        if (FAILED(hr))
        {
            ok = false;
            failHr = hr;
        }
        else
            op.CreatedIds.insert(newId); // review 5: never replaced by this operation
    }
    obj.CloseStream(); // without a commit the device discards the data
    CloseHandle(lf);

    if (!ok)
    {
        if (localErr != ERROR_SUCCESS)
            op.Error(srcDisp, WpdFormat(IDS_ERRLOCALREAD, SysText(localErr)));
        if (replacing && failHr == WPD_E_MAYBEDONE)
        {
            // the new file may be there under the name: the old one does not get it back, it stays aside
            op.ErrorAlways(dstDisp, WpdFormat(IDS_ERRMAYBENEW, U8(aside)));
            for (CWpdObjectInfo& k : kids)
                if (k.Id == old.Id)
                    k.Name = aside;
            return xFailed;
        }
        if (!replacing && obj.Left() && op.CheckCancel()) // nobody could make the device discard what it has
            op.ErrorAlways(dstDisp, WpdFormat(IDS_ERRWRITE, WpdErrorTextU8(WPD_E_MAYBEDONE)));
        else if (localErr != ERROR_SUCCESS)
            ; // told above
        else if (failHr != S_OK)
            op.DeviceError(dstDisp, IDS_ERRWRITE, failHr);
        else
            op.Failed = true; // cancelled
        if (replacing)
        {
            HRESULT back = obj.Rename(old.Id, old.Name);
            if (FAILED(back)) // the old file stays under the aside name - nothing is lost, the user is told
            {
                op.ErrorAlways(dstDisp, WpdFormat(back == WPD_E_MAYBEDONE ? IDS_ERRMAYBEASIDE : IDS_ERRASIDE, U8(aside)));
                for (CWpdObjectInfo& k : kids)
                    if (k.Id == old.Id)
                        k.Name = aside;
            }
        }
        return xFailed;
    }

    CWpdObjectInfo ni;
    bool haveNew = SUCCEEDED(obj.GetInfo(newId, ni));
    bool verified = haveNew && SalWpdMoveMayRemoveSource(ni.HasSize, ni.Size, size);
    if (!haveNew)
    {
        ni.Id = newId;
        ni.Name = name;
    }
    if (replacing)
    {
        for (CWpdObjectInfo& k : kids)
            if (k.Id == old.Id)
                k = ni;
    }
    else
        kids.push_back(ni);

    CXfer r = xOk;
    if (haveNew && ni.HasSize && ni.Size != size)
    {
        op.ErrorAlsoCancelled(dstDisp, WpdText(IDS_ERRINCOMPLETE)); // it is on the device
        r = xFailed;
    }
    // what the user reads when the old file keeps the aside name; one that cannot be asked about was committed
    int oldKept = haveNew && !verified ? IDS_ERRASIDE : IDS_ERRDELETEOLD;
    // review 3: the old file is deleted (or a wrong replacement taken back) only when the device keeps
    // the two apart - the new object has an id of its own and the old one is still the aside name.
    // A driver whose ids follow names would otherwise make "delete the old one" delete the new one.
    bool apart = false;
    if (replacing)
    {
        CWpdObjectInfo oi;
        apart = newId != old.Id && SUCCEEDED(obj.GetInfo(old.Id, oi)) && oi.Name == aside;
        if (!apart)
        {
            old.Name = aside;
            kids.push_back(old);
            op.ErrorAlways(dstDisp, WpdFormat(oldKept, U8(aside)));
            return xFailed;
        }
    }
    if (replacing && haveNew && !verified)
    {
        // review 2: a replacement of the wrong size is taken back - the new object goes (its source is
        // still on the disk) and the old file gets its name back
        if (SUCCEEDED(obj.DeleteOne(newId)))
        {
            HRESULT backHr = obj.Rename(old.Id, old.Name);
            bool back = SUCCEEDED(backHr);
            if (!back)
                old.Name = aside;
            for (CWpdObjectInfo& k : kids)
                if (k.Id == newId)
                    k = old;
            if (r == xOk)
                op.ErrorAlsoCancelled(dstDisp, WpdText(IDS_ERRINCOMPLETE));
            if (!back) // the old file stays under the aside name - nothing is lost, the user is told
                op.ErrorAlways(dstDisp, WpdFormat(backHr == WPD_E_MAYBEDONE ? IDS_ERRMAYBEASIDE : IDS_ERRASIDE, U8(aside)));
            return xFailed;
        }
        // (the new object could not be deleted: both stay, the user is told below)
    }
    if (replacing)
    {
        // the old one goes only when the new one is confirmed whole
        hr = verified ? obj.DeleteOne(old.Id) : E_FAIL;
        if (FAILED(hr))
        {
            old.Name = aside;
            kids.push_back(old);
            if (hr == WPD_E_MAYBEDONE) // the new file is whole; whether the old one is gone is not known
                op.ErrorAlways(dstDisp.substr(0, dstDisp.rfind('\\') + 1) + U8(aside), WpdFormat(IDS_ERRDELETE, WpdErrorTextU8(hr)));
            else
                op.ErrorAlways(dstDisp, WpdFormat(oldKept, U8(aside)));
            return xFailed;
        }
    }
    if (r == xOk && move)
    {
        if (!verified)
        {
            op.Error(srcDisp, WpdText(IDS_ERRMOVEKEPT));
            return xFailed;
        }
        if (!DeleteFileW(lp.c_str()))
        {
            op.Error(srcDisp, WpdFormat(IDS_ERRMOVESOURCE, SysText(GetLastError())));
            return xFailed;
        }
    }
    return r;
}

// review 4: the local source tree is listed whole before anything is written (see CDevNode)
struct CLocNode
{
    std::wstring Name;
    DWORD Attr = 0;
    bool IsLink = false; // a linked folder (junction, symbolic link, mount point): not followed
    DWORD ListErr = 0;   // a folder that could not be listed whole: nothing of it is copied
    bool TooDeep = false;
    std::vector<CLocNode> Kids;
};

static void SnapLocalTree(CWpdOp& op, const std::wstring& path, CLocNode& n, int depth)
{
    if (!(n.Attr & FILE_ATTRIBUTE_DIRECTORY) || n.IsLink)
        return;
    if (depth >= WPD_MAX_DEPTH)
    {
        n.TooDeep = true;
        return;
    }
    if (op.CheckCancel())
    {
        n.ListErr = ERROR_CANCELLED;
        return;
    }
    WIN32_FIND_DATAW fd;
    HANDLE fh = FindFirstFileW(LongW(JoinW(path, L"*")).c_str(), &fd);
    if (fh == INVALID_HANDLE_VALUE)
    {
        DWORD e = GetLastError();
        if (e != ERROR_FILE_NOT_FOUND)
            n.ListErr = e;
        return;
    }
    do
    {
        if (wcscmp(fd.cFileName, L".") == 0 || wcscmp(fd.cFileName, L"..") == 0)
            continue;
        CLocNode k;
        k.Name = fd.cFileName;
        k.Attr = fd.dwFileAttributes;
        // a cloud placeholder (OneDrive) is a plain folder, a junction a link (salreparse.h, 197 / 388)
        k.IsLink = (k.Attr & FILE_ATTRIBUTE_DIRECTORY) && SalListedDirIsLink(k.Attr, TRUE, fd.dwReserved0);
        n.Kids.push_back(std::move(k));
    } while (FindNextFileW(fh, &fd));
    DWORD e = GetLastError();
    FindClose(fh);
    if (e != ERROR_NO_MORE_FILES) // a listing that ended early is not the whole folder
    {
        n.ListErr = e;
        n.Kids.clear();
        return;
    }
    for (CLocNode& k : n.Kids)
        SnapLocalTree(op, JoinW(path, k.Name), k, depth + 1);
}

static CXfer UploadItem(CWpdOp& op, CWpdObjects& obj, const CLocNode& node, const std::wstring& localPath,
                        const std::wstring& parentId, std::vector<CWpdObjectInfo>& kids, const std::string& srcDisp,
                        const std::string& dstDisp, bool move);

static CXfer UploadDir(CWpdOp& op, CWpdObjects& obj, const CLocNode& node, const std::wstring& localPath,
                       const std::wstring& parentId, std::vector<CWpdObjectInfo>& kids, const std::string& srcDisp,
                       const std::string& dstDisp, bool move)
{
    const std::wstring& name = node.Name;
    if (node.TooDeep)
    {
        op.Error(srcDisp, WpdText(IDS_ERRTOODEEP));
        return xFailed;
    }
    if (node.ListErr != 0)
    {
        if (node.ListErr != ERROR_CANCELLED)
            op.Error(srcDisp, WpdFormat(IDS_ERRLOCALREAD, SysText(node.ListErr)));
        else
            op.Failed = true;
        return xFailed;
    }
    op.Wait(IDS_WAITCOPYTO, srcDisp);
    std::wstring folderId;
    std::vector<CWpdObjectInfo> sub;
    bool targetExisted = false;
    if (const CWpdObjectInfo* ex = FindKid(kids, name))
    {
        if (!ex->IsFolder)
        {
            op.Error(dstDisp, WpdText(IDS_ERRISFILE));
            return xFailed;
        }
        folderId = ex->Id; // merged into the existing folder
        targetExisted = true;
        HRESULT hr = obj.List(folderId, sub);
        if (FAILED(hr))
        {
            op.Error(dstDisp, WpdFormat(IDS_ERRLIST, WpdErrorTextU8(hr)));
            return xFailed;
        }
    }
    else
    {
        HRESULT hr = obj.CreateFolder(parentId, name, folderId);
        if (FAILED(hr))
        {
            op.DeviceError(dstDisp, IDS_ERRMKDIR, hr);
            return xFailed;
        }
        CWpdObjectInfo ni;
        ni.Id = folderId;
        ni.Name = name;
        ni.IsFolder = true;
        ni.Attributes = FILE_ATTRIBUTE_DIRECTORY;
        kids.push_back(ni);
    }

    CXfer r = xOk;
    for (const CLocNode& k : node.Kids)
    {
        if (op.CheckCancel())
            return xFailed;
        std::string n8 = U8(k.Name);
        r = Agg(r, UploadItem(op, obj, k, JoinW(localPath, k.Name), folderId, sub, JoinU8(srcDisp, n8),
                              JoinU8(dstDisp, n8), move));
    }
    if (op.Cancelled)
        return xFailed;
    if (move && r == xOk && targetExisted && obj.IsMassStorage())
    {
        // review 3: the device folder may be this very folder seen through the drive letter - the source
        // folder is not removed
        op.Error(srcDisp, WpdText(IDS_ERRMOVEMSC));
        return xFailed;
    }
    if (move && r == xOk && !RemoveDirectoryW(LongW(localPath).c_str())) // (Windows refuses a folder not empty)
    {
        op.Error(srcDisp, WpdFormat(IDS_ERRMOVESOURCE, SysText(GetLastError())));
        return xFailed;
    }
    return r;
}

static CXfer UploadItem(CWpdOp& op, CWpdObjects& obj, const CLocNode& node, const std::wstring& localPath,
                        const std::wstring& parentId, std::vector<CWpdObjectInfo>& kids, const std::string& srcDisp,
                        const std::string& dstDisp, bool move)
{
    if (node.Attr & FILE_ATTRIBUTE_DIRECTORY)
    {
        // a linked folder is not followed: its content belongs elsewhere, and a move would remove it there
        if (node.IsLink)
        {
            op.Error(srcDisp, WpdText(IDS_ERRLINKSKIPPED));
            return xFailed;
        }
        return UploadDir(op, obj, node, localPath, parentId, kids, srcDisp, dstDisp, move);
    }
    return UploadFile(op, obj, localPath, node.Name, parentId, kids, srcDisp, dstDisp, move);
}

bool WpdUpload(HWND parent, CWpdDevice* device, const std::wstring& folderId, ULONG epoch, const std::string& targetDisplayDir,
               const char* sourcePathU8, SalEnumSelection2 next, void* nextParam, bool move)
{
    CWpdOp op(parent);
    std::wstring srcBase;
    if (!W(sourcePathU8, srcBase) || srcBase.empty())
    {
        WpdMessage(parent, WpdText(IDS_ERRTOOLONG));
        return false;
    }
    op.Wait(IDS_WAITCOPYTO, targetDisplayDir);
    CWpdObjects obj(device, epoch);
    if (FAILED(obj.OpenResult()))
    {
        if (!op.CheckCancel())
            WpdMessage(parent, WpdFormat(IDS_ERRDEVICEOPEN, WpdErrorTextU8(obj.OpenResult())));
        return false;
    }
    std::vector<CWpdObjectInfo> kids;
    HRESULT hr = obj.List(folderId, kids);
    if (FAILED(hr))
    {
        if (!op.CheckCancel())
            WpdMessage(parent, WpdFormat(IDS_ERRLIST, WpdErrorTextU8(hr)));
        return false;
    }
    // every selected tree is listed first (review 4), then copied
    struct CTop
    {
        CLocNode Node;
        std::wstring Path;
        std::string SrcDisp, DstDisp;
    };
    std::vector<CTop> tops;
    next(nullptr, -1, nullptr, nullptr, nullptr, nullptr, nullptr, nextParam, nullptr); // reset
    BOOL isDir = FALSE;
    int err = SALENUM_SUCCESS;
    const char* name;
    while ((name = next(parent, 0, nullptr, &isDir, nullptr, nullptr, nullptr, nextParam, &err)) != nullptr)
    {
        if (op.CheckCancel())
            break;
        std::wstring nameW;
        if (!W(name, nameW) || nameW.empty())
        {
            op.Error(JoinU8(sourcePathU8, name), WpdText(IDS_ERRTOOLONG));
            continue;
        }
        size_t slash = nameW.rfind(L'\\');
        CTop t;
        t.Node.Name = slash == std::wstring::npos ? nameW : nameW.substr(slash + 1);
        t.Path = JoinW(srcBase, nameW);
        t.SrcDisp = JoinU8(sourcePathU8, name);
        t.DstDisp = JoinU8(targetDisplayDir, U8(t.Node.Name));
        // the entry as a listing shows it: the attributes and, for a reparse point, its tag (dwReserved0)
        WIN32_FIND_DATAW fd;
        HANDLE fh = FindFirstFileW(LongW(t.Path).c_str(), &fd);
        if (fh == INVALID_HANDLE_VALUE)
        {
            op.Error(t.SrcDisp, WpdFormat(IDS_ERRLOCALREAD, SysText(GetLastError())));
            continue;
        }
        FindClose(fh);
        t.Node.Attr = fd.dwFileAttributes;
        t.Node.IsLink = (t.Node.Attr & FILE_ATTRIBUTE_DIRECTORY) && SalListedDirIsLink(t.Node.Attr, TRUE, fd.dwReserved0);
        op.Wait(IDS_WAITCOPYTO, t.SrcDisp);
        SnapLocalTree(op, t.Path, t.Node, 0);
        tops.push_back(std::move(t));
    }
    if (err != SALENUM_SUCCESS) // the enumeration left items out
        op.Failed = true;
    for (const CTop& t : tops)
    {
        if (op.CheckCancel())
            break;
        UploadItem(op, obj, t.Node, t.Path, folderId, kids, t.SrcDisp, t.DstDisp, move);
    }
    return op.Ok();
}

// ---------------------------------------------------------------------------- delete

static CXfer DeleteItem(CWpdOp& op, CWpdObjects& obj, const CWpdObjectInfo& info, const std::string& disp, int depth,
                        bool top)
{
    if (op.CheckCancel())
        return xFailed;
    if (info.IsFolder)
    {
        if (depth >= WPD_MAX_DEPTH)
        {
            op.Error(disp, WpdText(IDS_ERRTOODEEP));
            return xFailed;
        }
        std::vector<CWpdObjectInfo> kids;
        HRESULT hr = obj.List(info.Id, kids);
        if (FAILED(hr)) // what it holds is not known: it is not deleted
        {
            op.Error(disp, WpdFormat(IDS_ERRLIST, WpdErrorTextU8(hr)));
            return xFailed;
        }
        if (!kids.empty() && top && op.ConfirmNonEmpty && !op.NonEmptyAll)
        {
            if (op.NonEmptySkipAll)
                return xSkipped;
            int r = SalamanderGeneral->DialogQuestion(op.Parent, BUTTONS_YESALLSKIPCANCEL, disp.c_str(),
                                                      WpdText(IDS_QNONEMPTY), WpdText(IDS_ERRTITLE));
            switch (r)
            {
            case DIALOG_YES:
                break;
            case DIALOG_ALL:
                op.NonEmptyAll = true;
                break;
            case DIALOG_SKIPALL:
                op.NonEmptySkipAll = true;
                return xSkipped;
            case DIALOG_SKIP:
                return xSkipped;
            default:
                op.Cancelled = true;
                return xFailed;
            }
        }
        CXfer r = xOk;
        for (const CWpdObjectInfo& k : kids)
        {
            if (op.CheckCancel())
                return xFailed;
            r = Agg(r, DeleteItem(op, obj, k, JoinU8(disp, U8(k.Name)), depth + 1, false));
        }
        if (r != xOk || op.Cancelled) // something in it stays: so does the folder
            return op.Cancelled ? xFailed : r;
    }
    op.Wait(IDS_WAITDELETE, disp);
    HRESULT hr = info.IsFolder ? DeleteEmptyDeviceFolder(obj, info.Id) : obj.DeleteOne(info.Id);
    if (FAILED(hr))
    {
        op.DeviceError(disp, IDS_ERRDELETE, hr);
        return xFailed;
    }
    return xOk;
}

bool WpdDelete(HWND parent, const std::vector<CWpdSelItem>& items, const std::string& displayDir)
{
    if (items.empty())
        return false;
    CWpdOp op(parent);
    op.WaitText(WpdText(IDS_WAITDEVICE));
    CWpdObjects obj(items[0].Device, items[0].Epoch);
    if (FAILED(obj.OpenResult()))
    {
        if (!op.CheckCancel())
            WpdMessage(parent, WpdFormat(IDS_ERRDEVICEOPEN, WpdErrorTextU8(obj.OpenResult())));
        return false;
    }
    for (const CWpdSelItem& it : items)
    {
        if (op.CheckCancel())
            break;
        std::string disp = JoinU8(displayDir, it.NameU8);
        CWpdObjectInfo info;
        HRESULT hr = WpdGetPanelItem(obj, it, true, info);
        if (FAILED(hr))
        {
            op.DeviceError(disp, IDS_ERRDELETE, hr);
            continue;
        }
        DeleteItem(op, obj, info, disp, 0, true);
    }
    return op.Ok();
}

// ---------------------------------------------------------------------------- create folder, rename

static void SingleError(HWND parent, const std::string& name, const std::string& text, HRESULT hr = E_FAIL)
{
    if (hr != FX_E_CANCELLED) // the user knows
        SalamanderGeneral->DialogError(parent, BUTTONS_OK, name.c_str(), text.c_str(), WpdText(IDS_ERRTITLE));
}

bool WpdCreateFolder(HWND parent, CWpdDevice* device, const std::wstring& parentId, ULONG epoch, const char* nameU8,
                     const std::string& displayDir, bool& unknown)
{
    unknown = false;
    std::string disp = JoinU8(displayDir, nameU8 != nullptr ? nameU8 : "");
    std::wstring nameW;
    if (!WpdIsPlainValidName(nameU8) || !W(nameU8, nameW))
    {
        SingleError(parent, disp, WpdText(IDS_ERRBADNEWNAME));
        return false;
    }
    CWpdWait wait(WpdText(IDS_WAITDEVICE));
    CWpdObjects obj(device, epoch);
    if (FAILED(obj.OpenResult()))
    {
        SingleError(parent, disp, WpdFormat(IDS_ERRDEVICEOPEN, WpdErrorTextU8(obj.OpenResult())), obj.OpenResult());
        return false;
    }
    CWpdObjectInfo ex;
    HRESULT hr = obj.Find(parentId, nameW, ex);
    if (hr == S_OK)
    {
        SingleError(parent, disp, WpdText(IDS_ERREXISTS));
        return false;
    }
    if (FAILED(hr))
    {
        SingleError(parent, disp, WpdFormat(IDS_ERRLIST, WpdErrorTextU8(hr)), hr);
        return false;
    }
    std::wstring newId;
    hr = obj.CreateFolder(parentId, nameW, newId);
    if (FAILED(hr))
    {
        unknown = hr == WPD_E_MAYBEDONE;
        SingleError(parent, disp, WpdFormat(IDS_ERRMKDIR, WpdErrorTextU8(hr)), hr);
        return false;
    }
    return true;
}

bool WpdRename(HWND parent, const std::wstring& parentId, ULONG epoch, const CWpdSelItem& item, const char* newNameU8,
               const std::string& displayDir, bool& unknown)
{
    unknown = false;
    std::string disp = JoinU8(displayDir, newNameU8 != nullptr ? newNameU8 : "");
    std::wstring nameW;
    if (!WpdIsPlainValidName(newNameU8) || !W(newNameU8, nameW))
    {
        SingleError(parent, disp, WpdText(IDS_ERRBADNEWNAME));
        return false;
    }
    CWpdWait wait(WpdText(IDS_WAITDEVICE));
    CWpdObjects obj(item.Device, epoch);
    if (FAILED(obj.OpenResult()))
    {
        SingleError(parent, disp, WpdFormat(IDS_ERRDEVICEOPEN, WpdErrorTextU8(obj.OpenResult())), obj.OpenResult());
        return false;
    }
    CWpdObjectInfo self;
    HRESULT hr = WpdGetPanelItem(obj, item, true, self);
    if (FAILED(hr))
    {
        SingleError(parent, disp, WpdFormat(IDS_ERRRENAME, WpdErrorTextU8(hr)), hr);
        return false;
    }
    if (self.Name == nameW)
        return true; // nothing to do
    CWpdObjectInfo ex;
    hr = obj.Find(parentId, nameW, ex);
    if (hr == S_OK && ex.Id != self.Id) // another item has the name: a rename never overwrites
    {
        SingleError(parent, disp, WpdText(IDS_ERREXISTS));
        return false;
    }
    if (FAILED(hr))
    {
        SingleError(parent, disp, WpdFormat(IDS_ERRLIST, WpdErrorTextU8(hr)), hr);
        return false;
    }
    hr = obj.Rename(self.Id, nameW);
    if (FAILED(hr))
    {
        unknown = hr == WPD_E_MAYBEDONE;
        SingleError(parent, disp, WpdFormat(IDS_ERRRENAME, WpdErrorTextU8(hr)), hr);
        return false;
    }
    return true;
}

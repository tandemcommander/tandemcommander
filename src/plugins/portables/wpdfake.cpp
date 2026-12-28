// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

/*
	Windows Portable Devices Plugin

	wpdfake.cpp
	Feature 433: the simulated portable device of the Debug build (see
	wpdfake.h and specs/433-portables-file-ops/contracts/fake-device.md).
	Object ids are handles ("o1", "o2", ...) kept across a rename, as a real
	MTP device keeps its object handles.
*/

#include "precomp.h"

#ifdef _DEBUG

#include "wpdfake.h"

using namespace ATL;

namespace
{
    const WCHAR FAKE_PNP_ID[] = L"tcfake:device";
    const WCHAR STORAGE_ID[] = L"s1";
    const DWORD FAKE_CHUNK = 64 * 1024; // small, so a failure "after the first chunk" happens inside a file

    bool StartsWithCI(const std::wstring& s, const WCHAR* prefix)
    {
        size_t n = wcslen(prefix);
        return s.size() >= n && CompareStringOrdinal(s.c_str(), (int)n, prefix, (int)n, TRUE) == CSTR_EQUAL;
    }

    std::wstring LastName(const std::wstring& rel)
    {
        size_t p = rel.rfind(L'\\');
        return p == std::wstring::npos ? rel : rel.substr(p + 1);
    }

    std::wstring ParentRel(const std::wstring& rel)
    {
        size_t p = rel.rfind(L'\\');
        return p == std::wstring::npos ? std::wstring() : rel.substr(0, p);
    }

    std::wstring Key(const std::wstring& rel)
    {
        std::wstring k = rel;
        if (!k.empty())
            CharUpperBuffW(&k[0], (DWORD)k.size());
        return k;
    }

    // the store: the folder and the id <-> relative path maps (process-wide)
    class CFakeStore
    {
    public:
        CComAutoCriticalSection Lock;
        std::wstring Root;
        std::map<std::wstring, std::wstring> IdToRel; // "o5" -> "DCIM\\a.jpg"
        std::map<std::wstring, std::wstring> KeyToId; // upper-case rel -> "o5"
        ULONG Next = 1;
        ULONG TempNo = 1;

        bool Init()
        {
            WCHAR buf[4096];
            DWORD n = GetEnvironmentVariableW(L"TC_WPD_FAKE_DEVICE", buf, _countof(buf));
            if (n == 0 || n >= _countof(buf))
                return false;
            // plain path: the root folder of the tests' device
            DWORD attr = GetFileAttributesW(buf);
            if (attr == INVALID_FILE_ATTRIBUTES || !(attr & FILE_ATTRIBUTE_DIRECTORY))
                return false;
            Root = buf;
            while (!Root.empty() && Root.back() == L'\\')
                Root.pop_back();
            return true;
        }

        // \\?\: a device holds names Windows paths cannot ("bad." with its trailing dot)
        std::wstring Full(const std::wstring& rel) const { return L"\\\\?\\" + (rel.empty() ? Root : Root + L"\\" + rel); }

        std::wstring IdOf(const std::wstring& rel)
        {
            std::wstring k = Key(rel);
            auto it = KeyToId.find(k);
            if (it != KeyToId.end())
            {
                IdToRel[it->second] = rel; // the letter case as the disk has it now
                return it->second;
            }
            WCHAR id[32];
            wsprintfW(id, L"o%u", (unsigned)Next++);
            IdToRel[id] = rel;
            KeyToId[k] = id;
            return id;
        }

        // 0 = unknown, 1 = device, 2 = storage, 3 = content (rel set)
        int Kind(const std::wstring& id, std::wstring& rel)
        {
            rel.clear();
            if (id == WPD_DEVICE_OBJECT_ID)
                return 1;
            if (id == STORAGE_ID)
                return 2;
            auto it = IdToRel.find(id);
            if (it == IdToRel.end())
                return 0;
            rel = it->second;
            if (GetFileAttributesW(Full(rel).c_str()) == INVALID_FILE_ATTRIBUTES)
                return 0;
            return 3;
        }

        // the folder (relative path) an id stands for: the storage = the root
        bool FolderRel(const std::wstring& id, std::wstring& rel)
        {
            int k = Kind(id, rel);
            if (k == 2)
            {
                rel.clear();
                return true;
            }
            return k == 3 && (GetFileAttributesW(Full(rel).c_str()) & FILE_ATTRIBUTE_DIRECTORY) != 0;
        }

        void Forget(const std::wstring& id)
        {
            auto it = IdToRel.find(id);
            if (it == IdToRel.end())
                return;
            KeyToId.erase(Key(it->second));
            IdToRel.erase(it);
        }

        // a renamed object (and everything below a renamed folder) keeps its id
        void Renamed(const std::wstring& oldRel, const std::wstring& newRel)
        {
            std::map<std::wstring, std::wstring> moved;
            std::wstring oldKey = Key(oldRel);
            for (auto it = KeyToId.begin(); it != KeyToId.end();)
            {
                const std::wstring& k = it->first;
                if (k == oldKey || (k.size() > oldKey.size() && k.compare(0, oldKey.size(), oldKey) == 0 && k[oldKey.size()] == L'\\'))
                {
                    std::wstring rel = IdToRel[it->second];
                    std::wstring nrel = newRel + rel.substr(oldRel.size());
                    moved[it->second] = nrel;
                    it = KeyToId.erase(it);
                }
                else
                    ++it;
            }
            for (auto& m : moved)
            {
                IdToRel[m.first] = m.second;
                KeyToId[Key(m.second)] = m.first;
            }
        }
    };

    CFakeStore& Store()
    {
        static CFakeStore store;
        return store;
    }

    bool StoreReady()
    {
        static int ready = -1;
        if (ready < 0)
            ready = Store().Init() ? 1 : 0;
        return ready == 1;
    }

    HRESULT LastErrorHr()
    {
        DWORD e = GetLastError();
        return e == 0 ? E_FAIL : HRESULT_FROM_WIN32(e);
    }

    // ---------------------------------------------------------------------------- feature 562: control and log

    // TC_WPD_FAKE_CONTROL: a text file read again whenever it changes - how slow the device is, which requests
    // never return, whether it is gone (specs/562-phone-view-thumbnails/contracts/fake-device.md);
    // TC_WPD_FAKE_LOG: one line per request
    class CFakeControl
    {
        CComAutoCriticalSection m_lock;
        std::wstring m_file, m_logFile;
        FILETIME m_time = {};
        DWORD m_size = 0;
        std::map<std::string, std::string> m_values;
        std::set<std::string> m_hang;
        ULONGLONG m_start = GetTickCount64();

        static std::wstring Env(const WCHAR* name)
        {
            WCHAR buf[4096];
            DWORD n = GetEnvironmentVariableW(name, buf, _countof(buf));
            return n > 0 && n < _countof(buf) ? std::wstring(buf) : std::wstring();
        }

        void ReadLocked()
        {
            WIN32_FILE_ATTRIBUTE_DATA fad;
            // plain path: a file of the tests
            if (m_file.empty() || !GetFileAttributesExW(m_file.c_str(), GetFileExInfoStandard, &fad))
                return;
            if (fad.nFileSizeLow == m_size && CompareFileTime(&fad.ftLastWriteTime, &m_time) == 0)
                return;
            // plain path: a file of the tests
            HANDLE f = CreateFileW(m_file.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr);
            if (f == INVALID_HANDLE_VALUE)
                return; // being written: the next request reads it
            char buf[4096];
            DWORD got = 0;
            BOOL ok = ReadFile(f, buf, sizeof(buf) - 1, &got, nullptr);
            CloseHandle(f);
            if (!ok)
                return;
            m_time = fad.ftLastWriteTime;
            m_size = fad.nFileSizeLow;
            m_values.clear();
            m_hang.clear();
            std::string text(buf, got);
            for (size_t pos = 0; pos < text.size();)
            {
                size_t end = text.find_first_of("\r\n", pos);
                if (end == std::string::npos)
                    end = text.size();
                std::string line = text.substr(pos, end - pos);
                pos = end + 1;
                size_t eq = line.find('=');
                if (eq != std::string::npos)
                    m_values[line.substr(0, eq)] = line.substr(eq + 1);
            }
            std::string hang = m_values["hang"];
            for (size_t pos = 0; pos < hang.size();)
            {
                size_t end = hang.find(',', pos);
                if (end == std::string::npos)
                    end = hang.size();
                m_hang.insert(hang.substr(pos, end - pos));
                pos = end + 1;
            }
        }

        int IntLocked(const std::string& key, int def)
        {
            auto it = m_values.find(key);
            return it == m_values.end() ? def : atoi(it->second.c_str());
        }

    public:
        CFakeControl() : m_file(Env(L"TC_WPD_FAKE_CONTROL")), m_logFile(Env(L"TC_WPD_FAKE_LOG")) {}

        int Int(const char* key, int def)
        {
            CComCritSecLock<CComAutoCriticalSection> lock(m_lock);
            ReadLocked();
            return IntLocked(key, def);
        }

        bool Hangs(const char* request)
        {
            CComCritSecLock<CComAutoCriticalSection> lock(m_lock);
            ReadLocked();
            return m_hang.count(request) != 0;
        }

        void Log(const char* request, const std::wstring& detail)
        {
            CComCritSecLock<CComAutoCriticalSection> lock(m_lock);
            if (m_logFile.empty())
                return;
            // plain path: a file of the tests
            HANDLE f = CreateFileW(m_logFile.c_str(), FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_ALWAYS, 0, nullptr);
            if (f == INVALID_HANDLE_VALUE)
                return;
            char name[1200];
            // encoding-check: allow lossy-lenient-at-intake - a line of the tests' log
            int n = WideCharToMultiByte(CP_UTF8, 0, detail.c_str(), (int)detail.size(), name, sizeof(name), nullptr, nullptr);
            std::string line = std::to_string(GetTickCount64() - m_start) + " " + std::to_string(GetCurrentThreadId()) + " " + request + " " +
                               std::string(name, n > 0 ? n : 0) + "\r\n";
            DWORD w;
            WriteFile(f, line.c_str(), (DWORD)line.size(), &w, nullptr);
            CloseHandle(f);
        }
    };

    CFakeControl& Control()
    {
        static CFakeControl control;
        return control;
    }

    // one opened connection; everything got from it ends its requests by IPortableDevice::Cancel (with "cancel=1")
    struct CFakeLink
    {
        volatile LONG Cancels = 0;

        // one request to the device: logged, slow or endless as the control file says; called without the store's lock
        // 'kind' = which change of the device it is ("change" = all of them)
        HRESULT Request(const char* request, const std::wstring& detail, const char* kind = "")
        {
            LONG before = Cancels;
            Control().Log(request, detail);
            if (Control().Int("gone", 0) != 0)
                return HRESULT_FROM_WIN32(ERROR_DEVICE_NOT_CONNECTED);
            ULONGLONG end = GetTickCount64() + Control().Int((std::string("delay.") + request).c_str(), 0);
            for (;;)
            {
                if (Cancels != before)
                    return HRESULT_FROM_WIN32(ERROR_CANCELLED);
                bool hang = Control().Hangs(request) || kind[0] != 0 && Control().Hangs(kind);
                ULONGLONG now = GetTickCount64();
                if (!hang && now >= end)
                    break;
                Sleep(hang ? 20 : (DWORD)min(end - now, 20ULL));
            }
            return Control().Int("gone", 0) != 0 ? HRESULT_FROM_WIN32(ERROR_DEVICE_NOT_CONNECTED) : S_OK;
        }

        HRESULT Cancel()
        {
            Control().Log("cancel", std::wstring());
            Sleep(Control().Int("delay.cancel", 0));
            if (Control().Int("cancel", 0) != 0)
                InterlockedIncrement(&Cancels);
            return S_OK;
        }
    };
    typedef std::shared_ptr<CFakeLink> CFakeLinkPtr;

    std::wstring NameOfId(LPCWSTR id)
    {
        CComCritSecLock<CComAutoCriticalSection> lock(Store().Lock);
        std::wstring rel;
        return Store().Kind(id, rel) == 3 ? LastName(rel) : std::wstring(id);
    }

    // ---------------------------------------------------------------------------- COM helpers

    template <class TBase>
    class CFakeUnknown : public TBase
    {
        volatile LONG m_ref = 1;

    public:
        virtual ~CFakeUnknown() {}
        STDMETHODIMP_(ULONG)
        AddRef() override { return InterlockedIncrement(&m_ref); }
        STDMETHODIMP_(ULONG)
        Release() override
        {
            LONG r = InterlockedDecrement(&m_ref);
            if (r == 0)
                delete this;
            return r;
        }
    };

#define FAKE_QI(itf) \
    STDMETHODIMP QueryInterface(REFIID riid, void** ppv) override \
    { \
        if (ppv == nullptr) \
            return E_POINTER; \
        if (riid == IID_IUnknown || riid == __uuidof(itf)) \
        { \
            *ppv = static_cast<itf*>(this); \
            AddRef(); \
            return S_OK; \
        } \
        *ppv = nullptr; \
        return E_NOINTERFACE; \
    }

    // ---------------------------------------------------------------------------- enumerator

    class CFakeEnum : public CFakeUnknown<IEnumPortableDeviceObjectIDs>
    {
        CFakeLinkPtr m_link;
        std::vector<std::wstring> m_ids;
        size_t m_pos = 0;

    public:
        CFakeEnum(const CFakeLinkPtr& link, std::vector<std::wstring>&& ids) : m_link(link), m_ids(ids) {}
        FAKE_QI(IEnumPortableDeviceObjectIDs)

        STDMETHODIMP Next(ULONG cObjects, LPWSTR* pObjIDs, ULONG* pcFetched) override
        {
            ULONG got = 0;
            if (pcFetched != nullptr)
                *pcFetched = 0;
            HRESULT rq = m_link->Request("enum", std::to_wstring(cObjects));
            if (FAILED(rq))
                return rq;
            while (got < cObjects && m_pos < m_ids.size())
            {
                const std::wstring& id = m_ids[m_pos++];
                size_t bytes = (id.size() + 1) * sizeof(WCHAR);
                pObjIDs[got] = (LPWSTR)CoTaskMemAlloc(bytes);
                if (pObjIDs[got] == nullptr)
                    return E_OUTOFMEMORY;
                memcpy(pObjIDs[got], id.c_str(), bytes);
                got++;
            }
            if (pcFetched != nullptr)
                *pcFetched = got;
            return got == cObjects ? S_OK : S_FALSE;
        }
        STDMETHODIMP Skip(ULONG cObjects) override
        {
            m_pos = min(m_ids.size(), m_pos + cObjects);
            return S_OK;
        }
        STDMETHODIMP Reset() override
        {
            m_pos = 0;
            return S_OK;
        }
        STDMETHODIMP Clone(IEnumPortableDeviceObjectIDs**) override { return E_NOTIMPL; }
        STDMETHODIMP Cancel() override { return m_link->Cancel(); }
    };

    // ---------------------------------------------------------------------------- streams

    // read: the file's stream; "~failread*" fails after the first chunk, "~shortread*" ends after it
    // (S_OK with no data: a device that stops early without an error)
    class CFakeReadStream : public CFakeUnknown<IStream>
    {
        CFakeLinkPtr m_link;
        CComPtr<IStream> m_inner;
        bool m_fail;
        bool m_short;
        ULONG m_reads = 0;

    public:
        CFakeReadStream(const CFakeLinkPtr& link, IStream* inner, bool fail, bool shortRead) : m_link(link), m_inner(inner), m_fail(fail), m_short(shortRead) {}
        FAKE_QI(IStream)

        STDMETHODIMP Read(void* pv, ULONG cb, ULONG* pcbRead) override
        {
            HRESULT rq = m_link->Request("read", std::to_wstring(cb));
            if (FAILED(rq))
            {
                if (pcbRead != nullptr)
                    *pcbRead = 0;
                return rq;
            }
            if ((m_fail || m_short) && m_reads++ >= 1)
            {
                if (pcbRead != nullptr)
                    *pcbRead = 0;
                return m_fail ? E_FAIL : S_OK;
            }
            return m_inner->Read(pv, min(cb, FAKE_CHUNK), pcbRead);
        }
        STDMETHODIMP Write(const void*, ULONG, ULONG*) override { return STG_E_ACCESSDENIED; }
        STDMETHODIMP Seek(LARGE_INTEGER d, DWORD o, ULARGE_INTEGER* n) override { return m_inner->Seek(d, o, n); }
        STDMETHODIMP SetSize(ULARGE_INTEGER) override { return E_NOTIMPL; }
        STDMETHODIMP CopyTo(IStream*, ULARGE_INTEGER, ULARGE_INTEGER*, ULARGE_INTEGER*) override { return E_NOTIMPL; }
        STDMETHODIMP Commit(DWORD) override { return S_OK; }
        STDMETHODIMP Revert() override { return E_NOTIMPL; }
        STDMETHODIMP LockRegion(ULARGE_INTEGER, ULARGE_INTEGER, DWORD) override { return E_NOTIMPL; }
        STDMETHODIMP UnlockRegion(ULARGE_INTEGER, ULARGE_INTEGER, DWORD) override { return E_NOTIMPL; }
        STDMETHODIMP Stat(STATSTG* s, DWORD f) override { return m_inner->Stat(s, f); }
        STDMETHODIMP Clone(IStream**) override { return E_NOTIMPL; }
    };

    // write: a temporary file in the parent folder; Commit puts it in place (exact size, a new name)
    class CFakeWriteStream : public CFakeUnknown<IPortableDeviceDataStream>
    {
        CFakeLinkPtr m_link;
        std::wstring m_parentRel, m_name, m_temp, m_newId;
        ULONGLONG m_size, m_written = 0;
        HANDLE m_file;
        bool m_committed = false;

    public:
        CFakeWriteStream(const CFakeLinkPtr& link, const std::wstring& parentRel, const std::wstring& name, ULONGLONG size, const std::wstring& temp, HANDLE file)
            : m_link(link), m_parentRel(parentRel), m_name(name), m_temp(temp), m_size(size), m_file(file)
        {
        }
        ~CFakeWriteStream()
        {
            if (m_file != INVALID_HANDLE_VALUE)
                CloseHandle(m_file);
            if (!m_committed)
                // plain path: the constructor got the exact form (Full)
                DeleteFileW(m_temp.c_str()); // a stream released without Commit leaves nothing
        }
        STDMETHODIMP QueryInterface(REFIID riid, void** ppv) override
        {
            if (ppv == nullptr)
                return E_POINTER;
            if (riid == IID_IUnknown || riid == IID_IStream || riid == IID_ISequentialStream || riid == __uuidof(IPortableDeviceDataStream))
            {
                *ppv = static_cast<IPortableDeviceDataStream*>(this);
                AddRef();
                return S_OK;
            }
            *ppv = nullptr;
            return E_NOINTERFACE;
        }
        STDMETHODIMP Read(void*, ULONG, ULONG*) override { return E_NOTIMPL; }
        STDMETHODIMP Write(const void* pv, ULONG cb, ULONG* pcbWritten) override
        {
            DWORD w = 0;
            HRESULT rq = m_link->Request("write", std::to_wstring(cb));
            if (FAILED(rq))
                return rq;
            if (m_committed || m_file == INVALID_HANDLE_VALUE || !WriteFile(m_file, pv, cb, &w, nullptr))
                return E_FAIL;
            m_written += w;
            if (pcbWritten != nullptr)
                *pcbWritten = w;
            return S_OK;
        }
        STDMETHODIMP Seek(LARGE_INTEGER, DWORD, ULARGE_INTEGER*) override { return E_NOTIMPL; }
        STDMETHODIMP SetSize(ULARGE_INTEGER) override { return E_NOTIMPL; }
        STDMETHODIMP CopyTo(IStream*, ULARGE_INTEGER, ULARGE_INTEGER*, ULARGE_INTEGER*) override { return E_NOTIMPL; }
        STDMETHODIMP Commit(DWORD) override
        {
            HRESULT rq = m_link->Request("change", L"commit " + m_name, "commit");
            if (FAILED(rq))
                return rq;
            CComCritSecLock<CComAutoCriticalSection> lock(Store().Lock);
            if (m_committed)
                return E_UNEXPECTED;
            CloseHandle(m_file);
            m_file = INVALID_HANDLE_VALUE;
            if (StartsWithCI(m_name, L"~failwrite"))
                return E_FAIL;
            if (m_written != m_size)
                return HRESULT_FROM_WIN32(ERROR_INVALID_DATA); // an MTP device refuses an object of another size
            std::wstring rel = m_parentRel.empty() ? m_name : m_parentRel + L"\\" + m_name;
            // plain path: the constructor got the exact form (Full)
            if (!MoveFileExW(m_temp.c_str(), Store().Full(rel).c_str(), 0)) // never over an existing name
                return LastErrorHr();
            m_committed = true;
            m_newId = Store().IdOf(rel);
            return S_OK;
        }
        STDMETHODIMP Revert() override { return E_NOTIMPL; }
        STDMETHODIMP LockRegion(ULARGE_INTEGER, ULARGE_INTEGER, DWORD) override { return E_NOTIMPL; }
        STDMETHODIMP UnlockRegion(ULARGE_INTEGER, ULARGE_INTEGER, DWORD) override { return E_NOTIMPL; }
        STDMETHODIMP Stat(STATSTG*, DWORD) override { return E_NOTIMPL; }
        STDMETHODIMP Clone(IStream**) override { return E_NOTIMPL; }
        STDMETHODIMP GetObjectID(LPWSTR* ppszObjectID) override
        {
            if (!m_committed)
                return E_UNEXPECTED;
            size_t bytes = (m_newId.size() + 1) * sizeof(WCHAR);
            *ppszObjectID = (LPWSTR)CoTaskMemAlloc(bytes);
            if (*ppszObjectID == nullptr)
                return E_OUTOFMEMORY;
            memcpy(*ppszObjectID, m_newId.c_str(), bytes);
            return S_OK;
        }
        STDMETHODIMP Cancel() override { return m_link->Cancel(); }
    };

    // ---------------------------------------------------------------------------- properties

    HRESULT SetDate(IPortableDeviceValues* v, const FILETIME& utc)
    {
        FILETIME local;
        SYSTEMTIME st;
        if (!FileTimeToLocalFileTime(&utc, &local) || !FileTimeToSystemTime(&local, &st))
            return E_FAIL;
        PROPVARIANT pv;
        PropVariantInit(&pv);
        pv.vt = VT_DATE;
        if (!SystemTimeToVariantTime(&st, &pv.date))
            return E_FAIL;
        return v->SetValue(WPD_OBJECT_DATE_MODIFIED, &pv);
    }

    // the properties of one object (feature 562: for one request and for the bulk one)
    HRESULT BuildValues(LPCWSTR id, IPortableDeviceValues** ppValues)
    {
        CComCritSecLock<CComAutoCriticalSection> lock(Store().Lock);
        *ppValues = nullptr;
        CComPtr<IPortableDeviceValues> v;
        HRESULT hr = v.CoCreateInstance(CLSID_PortableDeviceValues);
        if (FAILED(hr))
            return hr;
        std::wstring rel;
        switch (Store().Kind(id, rel))
        {
        case 1:
            v->SetStringValue(WPD_OBJECT_NAME, L"TC Fake Device");
            v->SetStringValue(WPD_DEVICE_FRIENDLY_NAME, L"TC Fake Device");
            v->SetStringValue(WPD_DEVICE_MANUFACTURER, L"Tandem Commander");
            v->SetStringValue(WPD_DEVICE_MODEL, L"Simulated device");
            v->SetUnsignedIntegerValue(WPD_DEVICE_TYPE, WPD_DEVICE_TYPE_PHONE);
            {
                // the protocol (MTP by default; TC_WPD_FAKE_PROTOCOL=MSC: a USB stick)
                WCHAR proto[64];
                DWORD n = GetEnvironmentVariableW(L"TC_WPD_FAKE_PROTOCOL", proto, _countof(proto));
                v->SetStringValue(WPD_DEVICE_PROTOCOL, (n > 0 && n < _countof(proto)) ? proto : L"MTP: 1.00");
            }
            v->SetBoolValue(WPD_OBJECT_ISHIDDEN, FALSE);
            break;
        case 2:
            v->SetStringValue(WPD_OBJECT_NAME, L"Internal storage");
            v->SetGuidValue(WPD_OBJECT_CONTENT_TYPE, WPD_CONTENT_TYPE_FUNCTIONAL_OBJECT);
            v->SetGuidValue(WPD_FUNCTIONAL_OBJECT_CATEGORY, WPD_FUNCTIONAL_CATEGORY_STORAGE);
            v->SetStringValue(WPD_OBJECT_PARENT_ID, WPD_DEVICE_OBJECT_ID);
            break;
        case 3:
        {
            WIN32_FILE_ATTRIBUTE_DATA fad;
            if (!GetFileAttributesExW(Store().Full(rel).c_str(), GetFileExInfoStandard, &fad))
                return LastErrorHr();
            std::wstring name = LastName(rel);
            if (StartsWithCI(name, L"~failprops")) // a device that cannot describe one object
                return E_FAIL;
            v->SetStringValue(WPD_OBJECT_ORIGINAL_FILE_NAME, name.c_str());
            v->SetStringValue(WPD_OBJECT_NAME, name.c_str());
            bool dir = (fad.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
            v->SetGuidValue(WPD_OBJECT_CONTENT_TYPE, dir ? WPD_CONTENT_TYPE_FOLDER : WPD_CONTENT_TYPE_GENERIC_FILE);
            if (!dir)
                v->SetUnsignedLargeIntegerValue(WPD_OBJECT_SIZE, (((ULONGLONG)fad.nFileSizeHigh << 32) | fad.nFileSizeLow) +
                                                                     (StartsWithCI(name, L"~badsize") ? 1 : 0)); // "~badsize*": a size one byte too big
            SetDate(v, fad.ftLastWriteTime);
            v->SetBoolValue(WPD_OBJECT_ISHIDDEN, (fad.dwFileAttributes & FILE_ATTRIBUTE_HIDDEN) ? TRUE : FALSE);
            v->SetBoolValue(WPD_OBJECT_ISSYSTEM, (fad.dwFileAttributes & FILE_ATTRIBUTE_SYSTEM) ? TRUE : FALSE);
            std::wstring parent = ParentRel(rel);
            v->SetStringValue(WPD_OBJECT_PARENT_ID, parent.empty() ? STORAGE_ID : Store().IdOf(parent).c_str());
            break;
        }
        default:
            return HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
        }
        v->SetStringValue(WPD_OBJECT_ID, id);
        *ppValues = v.Detach();
        return S_OK;
    }
    // the bulk interface: answers from a thread of its own, 25 objects at a time; "~failprops*" and "~bulkgap*" are
    // missing in the answer (a driver may leave out what it cannot describe)
    class CFakeBulk : public CFakeUnknown<IPortableDevicePropertiesBulk>
    {
        CFakeLinkPtr m_link;
        GUID m_context = GUID_NULL;
        std::vector<std::wstring> m_ids;
        CComPtr<IPortableDevicePropertiesBulkCallback> m_callback;

        static unsigned __stdcall Thread(void* param)
        {
            CFakeBulk* self = (CFakeBulk*)param;
            CoInitializeEx(nullptr, COINIT_MULTITHREADED);
            self->Run();
            self->Release();
            CoUninitialize();
            return 0;
        }

        void Run()
        {
            CComPtr<IPortableDevicePropertiesBulkCallback> callback;
            callback.Attach(m_callback.Detach());
            callback->OnStart(m_context);
            HRESULT hr = m_link->Request("bulk", std::to_wstring(m_ids.size()));
            for (size_t i = 0; SUCCEEDED(hr) && i < m_ids.size(); i += 25)
            {
                CComPtr<IPortableDeviceValuesCollection> part;
                hr = part.CoCreateInstance(CLSID_PortableDeviceValuesCollection);
                for (size_t k = i; SUCCEEDED(hr) && k < min(i + 25, m_ids.size()); k++)
                {
                    CComPtr<IPortableDeviceValues> values;
                    if (!StartsWithCI(NameOfId(m_ids[k].c_str()), L"~bulkgap") && SUCCEEDED(BuildValues(m_ids[k].c_str(), &values)))
                        part->Add(values);
                }
                if (SUCCEEDED(hr))
                    hr = callback->OnProgress(m_context, part);
            }
            callback->OnEnd(m_context, hr);
        }

    public:
        explicit CFakeBulk(const CFakeLinkPtr& link) : m_link(link) {}
        FAKE_QI(IPortableDevicePropertiesBulk)

        STDMETHODIMP QueueGetValuesByObjectList(IPortableDevicePropVariantCollection* ids, IPortableDeviceKeyCollection*,
                                                IPortableDevicePropertiesBulkCallback* callback, GUID* context) override
        {
            if (ids == nullptr || callback == nullptr || context == nullptr)
                return E_POINTER;
            m_ids.clear();
            DWORD count = 0;
            ids->GetCount(&count);
            for (DWORD i = 0; i < count; i++)
            {
                PROPVARIANT pv;
                PropVariantInit(&pv);
                if (SUCCEEDED(ids->GetAt(i, &pv)) && pv.vt == VT_LPWSTR)
                    m_ids.push_back(pv.pwszVal);
                PropVariantClear(&pv);
            }
            m_callback = callback;
            CoCreateGuid(&m_context);
            *context = m_context;
            return S_OK;
        }
        STDMETHODIMP QueueGetValuesByObjectFormat(REFGUID, LPCWSTR, const DWORD, IPortableDeviceKeyCollection*,
                                                  IPortableDevicePropertiesBulkCallback*, GUID*) override { return E_NOTIMPL; }
        STDMETHODIMP QueueSetValuesByObjectList(IPortableDeviceValuesCollection*, IPortableDevicePropertiesBulkCallback*, GUID*) override { return E_NOTIMPL; }
        STDMETHODIMP Start(REFGUID context) override
        {
            if (m_callback == nullptr || !IsEqualGUID(context, m_context))
                return E_INVALIDARG;
            AddRef();
            HANDLE thread = (HANDLE)_beginthreadex(nullptr, 0, Thread, this, 0, nullptr);
            if (thread == nullptr)
            {
                Release();
                return E_OUTOFMEMORY;
            }
            CloseHandle(thread);
            return S_OK;
        }
        STDMETHODIMP Cancel(REFGUID) override { return m_link->Cancel(); }
    };

    class CFakeProperties : public CFakeUnknown<IPortableDeviceProperties>
    {
        CFakeLinkPtr m_link;

    public:
        explicit CFakeProperties(const CFakeLinkPtr& link) : m_link(link) {}
        STDMETHODIMP QueryInterface(REFIID riid, void** ppv) override
        {
            if (ppv == nullptr)
                return E_POINTER;
            *ppv = nullptr;
            if (riid == IID_IUnknown || riid == __uuidof(IPortableDeviceProperties))
            {
                *ppv = static_cast<IPortableDeviceProperties*>(this);
                AddRef();
                return S_OK;
            }
            if (riid == __uuidof(IPortableDevicePropertiesBulk) && Control().Int("bulk", 1) != 0)
            {
                *ppv = static_cast<IPortableDevicePropertiesBulk*>(new CFakeBulk(m_link));
                return S_OK;
            }
            return E_NOINTERFACE;
        }

        STDMETHODIMP GetSupportedProperties(LPCWSTR, IPortableDeviceKeyCollection**) override { return E_NOTIMPL; }
        STDMETHODIMP GetPropertyAttributes(LPCWSTR, REFPROPERTYKEY, IPortableDeviceValues**) override { return E_NOTIMPL; }
        STDMETHODIMP GetValues(LPCWSTR id, IPortableDeviceKeyCollection*, IPortableDeviceValues** ppValues) override
        {
            *ppValues = nullptr;
            HRESULT rq = m_link->Request("props", NameOfId(id));
            return FAILED(rq) ? rq : BuildValues(id, ppValues);
        }
        STDMETHODIMP SetValues(LPCWSTR id, IPortableDeviceValues* pValues, IPortableDeviceValues** ppResults) override
        {
            HRESULT rq = m_link->Request("change", L"rename " + NameOfId(id), StartsWithCI(NameOfId(id), L"~tcold-") ? "back" : "rename");
            if (FAILED(rq))
                return rq;
            CComCritSecLock<CComAutoCriticalSection> lock(Store().Lock);
            if (ppResults != nullptr)
                *ppResults = nullptr;
            CComPtr<IPortableDeviceValues> results;
            HRESULT hr = results.CoCreateInstance(CLSID_PortableDeviceValues);
            if (FAILED(hr))
                return hr;
            PWSTR newName = nullptr;
            if (FAILED(pValues->GetStringValue(WPD_OBJECT_ORIGINAL_FILE_NAME, &newName)))
                return E_INVALIDARG;
            std::wstring nn = newName;
            CoTaskMemFree(newName);
            std::wstring rel;
            HRESULT keyHr = S_OK;
            if (Store().Kind(id, rel) != 3)
                keyHr = HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
            else if (StartsWithCI(LastName(rel), L"~norename"))
                keyHr = E_ACCESSDENIED;
            else
            {
                std::wstring parent = ParentRel(rel);
                std::wstring nrel = parent.empty() ? nn : parent + L"\\" + nn;
                if (!MoveFileExW(Store().Full(rel).c_str(), Store().Full(nrel).c_str(), 0))
                    keyHr = LastErrorHr();
                else
                    Store().Renamed(rel, nrel);
            }
            results->SetErrorValue(WPD_OBJECT_ORIGINAL_FILE_NAME, keyHr);
            if (ppResults != nullptr)
                *ppResults = results.Detach();
            return SUCCEEDED(keyHr) ? S_OK : S_FALSE;
        }
        STDMETHODIMP Delete(LPCWSTR, IPortableDeviceKeyCollection*) override { return E_NOTIMPL; }
        STDMETHODIMP Cancel() override { return m_link->Cancel(); }
    };

    class CFakeResources : public CFakeUnknown<IPortableDeviceResources>
    {
        CFakeLinkPtr m_link;

    public:
        explicit CFakeResources(const CFakeLinkPtr& link) : m_link(link) {}
        FAKE_QI(IPortableDeviceResources)

        STDMETHODIMP GetSupportedResources(LPCWSTR, IPortableDeviceKeyCollection**) override { return E_NOTIMPL; }
        STDMETHODIMP GetResourceAttributes(LPCWSTR, REFPROPERTYKEY, IPortableDeviceValues**) override { return E_NOTIMPL; }
        STDMETHODIMP GetStream(LPCWSTR id, REFPROPERTYKEY key, const DWORD mode, DWORD* optimal, IStream** ppStream) override
        {
            *ppStream = nullptr;
            bool thumb = IsEqualPropertyKey(key, WPD_RESOURCE_THUMBNAIL) != 0;
            HRESULT rq = m_link->Request(thumb ? "thumb" : (IsEqualPropertyKey(key, WPD_RESOURCE_DEFAULT) ? "stream" : "resource"), NameOfId(id));
            if (FAILED(rq))
                return rq;
            CComCritSecLock<CComAutoCriticalSection> lock(Store().Lock);
            if ((!thumb && !IsEqualPropertyKey(key, WPD_RESOURCE_DEFAULT)) || (mode & (STGM_WRITE | STGM_READWRITE)) != 0)
                return E_NOTIMPL; // (the device icon, writing)
            std::wstring rel;
            if (Store().Kind(id, rel) != 3)
                return HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
            std::wstring full = Store().Full(rel);
            if (GetFileAttributesW(full.c_str()) & FILE_ATTRIBUTE_DIRECTORY)
                return E_INVALIDARG;
            if (thumb) // a preview the device has ready: the file of the same name in ".~fakethumb" beside it
            {
                std::wstring parent = ParentRel(rel);
                full = Store().Full((parent.empty() ? parent : parent + L"\\") + L".~fakethumb\\" + LastName(rel));
                if (GetFileAttributesW(full.c_str()) == INVALID_FILE_ATTRIBUTES)
                    return HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
            }
            CComPtr<IStream> inner;
            HRESULT hr = SHCreateStreamOnFileEx(full.c_str(), STGM_READ | STGM_SHARE_DENY_WRITE, 0, FALSE, nullptr, &inner);
            if (FAILED(hr))
                return hr;
            if (optimal != nullptr)
                *optimal = FAKE_CHUNK;
            if (thumb)
                *ppStream = new CFakeReadStream(m_link, inner, false, false);
            else
                *ppStream = new CFakeReadStream(m_link, inner, StartsWithCI(LastName(rel), L"~failread"), StartsWithCI(LastName(rel), L"~shortread"));
            return S_OK;
        }
        STDMETHODIMP Delete(LPCWSTR, IPortableDeviceKeyCollection*) override { return E_NOTIMPL; }
        STDMETHODIMP Cancel() override { return m_link->Cancel(); }
        STDMETHODIMP CreateResource(IPortableDeviceValues*, IStream**, DWORD*, LPWSTR*) override { return E_NOTIMPL; }
    };

    // ---------------------------------------------------------------------------- content

    HRESULT NameFromValues(IPortableDeviceValues* v, std::wstring& name)
    {
        PWSTR s = nullptr;
        HRESULT hr = v->GetStringValue(WPD_OBJECT_ORIGINAL_FILE_NAME, &s);
        if (FAILED(hr))
            hr = v->GetStringValue(WPD_OBJECT_NAME, &s);
        if (FAILED(hr))
            return E_INVALIDARG;
        name = s;
        CoTaskMemFree(s);
        if (name.empty() || name.find_first_of(L"\\/:*?\"<>|") != std::wstring::npos)
            return E_INVALIDARG;
        return S_OK;
    }

    HRESULT ParentFromValues(IPortableDeviceValues* v, std::wstring& parentRel)
    {
        PWSTR s = nullptr;
        if (FAILED(v->GetStringValue(WPD_OBJECT_PARENT_ID, &s)))
            return E_INVALIDARG;
        std::wstring id = s;
        CoTaskMemFree(s);
        return Store().FolderRel(id, parentRel) ? S_OK : HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
    }

    HRESULT AllocId(const std::wstring& id, LPWSTR* out)
    {
        size_t bytes = (id.size() + 1) * sizeof(WCHAR);
        *out = (LPWSTR)CoTaskMemAlloc(bytes);
        if (*out == nullptr)
            return E_OUTOFMEMORY;
        memcpy(*out, id.c_str(), bytes);
        return S_OK;
    }

    class CFakeContent : public CFakeUnknown<IPortableDeviceContent>
    {
        CFakeLinkPtr m_link;

    public:
        explicit CFakeContent(const CFakeLinkPtr& link) : m_link(link) {}
        FAKE_QI(IPortableDeviceContent)

        STDMETHODIMP EnumObjects(const DWORD, LPCWSTR parentId, IPortableDeviceValues*, IEnumPortableDeviceObjectIDs** ppEnum) override
        {
            CComCritSecLock<CComAutoCriticalSection> lock(Store().Lock);
            *ppEnum = nullptr;
            std::vector<std::wstring> ids;
            std::wstring rel;
            if (wcscmp(parentId, WPD_DEVICE_OBJECT_ID) == 0)
                ids.push_back(STORAGE_ID);
            else if (Store().FolderRel(parentId, rel))
            {
                WIN32_FIND_DATAW fd;
                HANDLE h = FindFirstFileW((Store().Full(rel) + L"\\*").c_str(), &fd);
                if (h != INVALID_HANDLE_VALUE)
                {
                    do
                    {
                        if (wcscmp(fd.cFileName, L".") == 0 || wcscmp(fd.cFileName, L"..") == 0 || _wcsnicmp(fd.cFileName, L".~fake", 6) == 0)
                            continue;
                        ids.push_back(Store().IdOf(rel.empty() ? fd.cFileName : rel + L"\\" + fd.cFileName));
                    } while (FindNextFileW(h, &fd));
                    FindClose(h);
                }
            }
            else
                return HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
            *ppEnum = new CFakeEnum(m_link, std::move(ids));
            return S_OK;
        }
        STDMETHODIMP Properties(IPortableDeviceProperties** pp) override
        {
            *pp = new CFakeProperties(m_link);
            return S_OK;
        }
        STDMETHODIMP Transfer(IPortableDeviceResources** pp) override
        {
            *pp = new CFakeResources(m_link);
            return S_OK;
        }
        STDMETHODIMP CreateObjectWithPropertiesOnly(IPortableDeviceValues* v, LPWSTR* ppszObjectID) override
        {
            HRESULT rq = m_link->Request("change", L"create folder");
            if (FAILED(rq))
                return rq;
            CComCritSecLock<CComAutoCriticalSection> lock(Store().Lock);
            std::wstring parent, name;
            HRESULT hr = ParentFromValues(v, parent);
            if (SUCCEEDED(hr))
                hr = NameFromValues(v, name);
            GUID type;
            if (SUCCEEDED(hr) && (FAILED(v->GetGuidValue(WPD_OBJECT_CONTENT_TYPE, &type)) || !IsEqualGUID(type, WPD_CONTENT_TYPE_FOLDER)))
                hr = E_INVALIDARG;
            if (FAILED(hr))
                return hr;
            std::wstring rel = parent.empty() ? name : parent + L"\\" + name;
            if (!CreateDirectoryW(Store().Full(rel).c_str(), nullptr))
                return LastErrorHr();
            return ppszObjectID != nullptr ? AllocId(Store().IdOf(rel), ppszObjectID) : S_OK;
        }
        STDMETHODIMP CreateObjectWithPropertiesAndData(IPortableDeviceValues* v, IStream** ppData, DWORD* optimal, LPWSTR*) override
        {
            HRESULT rq = m_link->Request("change", L"create file");
            if (FAILED(rq))
                return rq;
            CComCritSecLock<CComAutoCriticalSection> lock(Store().Lock);
            *ppData = nullptr;
            std::wstring parent, name;
            HRESULT hr = ParentFromValues(v, parent);
            if (SUCCEEDED(hr))
                hr = NameFromValues(v, name);
            ULONGLONG size = 0;
            if (SUCCEEDED(hr) && FAILED(v->GetUnsignedLargeIntegerValue(WPD_OBJECT_SIZE, &size)))
                hr = E_INVALIDARG; // an MTP device needs the size before the data
            if (FAILED(hr))
                return hr;
            WCHAR tn[40];
            wsprintfW(tn, L".~fakewrite-%u.tmp", (unsigned)Store().TempNo++);
            std::wstring temp = Store().Full(parent.empty() ? std::wstring(tn) : parent + L"\\" + tn);
            HANDLE f = CreateFileW(temp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
            if (f == INVALID_HANDLE_VALUE)
                return LastErrorHr();
            if (optimal != nullptr)
                *optimal = FAKE_CHUNK;
            *ppData = static_cast<IPortableDeviceDataStream*>(new CFakeWriteStream(m_link, parent, name, size, temp, f));
            return S_OK;
        }
        STDMETHODIMP Delete(const DWORD options, IPortableDevicePropVariantCollection* objects, IPortableDevicePropVariantCollection** ppResults) override
        {
            HRESULT rq = m_link->Request("change", L"delete", "delete");
            if (FAILED(rq))
                return rq;
            CComCritSecLock<CComAutoCriticalSection> lock(Store().Lock);
            CComPtr<IPortableDevicePropVariantCollection> results;
            HRESULT hr = results.CoCreateInstance(CLSID_PortableDevicePropVariantCollection);
            if (FAILED(hr))
                return hr;
            DWORD count = 0;
            objects->GetCount(&count);
            bool allOk = true;
            for (DWORD i = 0; i < count; i++)
            {
                PROPVARIANT pv;
                PropVariantInit(&pv);
                objects->GetAt(i, &pv);
                HRESULT one = E_INVALIDARG;
                std::wstring rel;
                if (pv.vt == VT_LPWSTR && Store().Kind(pv.pwszVal, rel) == 3)
                {
                    std::wstring full = Store().Full(rel);
                    if (StartsWithCI(LastName(rel), L"~nodelete"))
                        one = E_ACCESSDENIED;
                    else if (GetFileAttributesW(full.c_str()) & FILE_ATTRIBUTE_DIRECTORY)
                    {
                        if (options != PORTABLE_DEVICE_DELETE_NO_RECURSION)
                            one = E_NOTIMPL; // the simulated device, like some drivers, does not recurse
                        else
                            one = RemoveDirectoryW(full.c_str()) ? S_OK : LastErrorHr(); // ERROR_DIR_NOT_EMPTY when not empty
                    }
                    else
                        one = DeleteFileW(full.c_str()) ? S_OK : LastErrorHr();
                    if (SUCCEEDED(one))
                        Store().Forget(pv.pwszVal);
                }
                else if (pv.vt == VT_LPWSTR)
                    one = HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
                PropVariantClear(&pv);
                PROPVARIANT r;
                PropVariantInit(&r);
                r.vt = VT_ERROR;
                r.scode = one;
                results->Add(&r);
                if (FAILED(one))
                    allOk = false;
            }
            if (ppResults != nullptr)
                *ppResults = results.Detach();
            return allOk ? S_OK : S_FALSE;
        }
        STDMETHODIMP GetObjectIDsFromPersistentUniqueIDs(IPortableDevicePropVariantCollection*, IPortableDevicePropVariantCollection**) override { return E_NOTIMPL; }
        STDMETHODIMP Cancel() override { return m_link->Cancel(); }
        STDMETHODIMP Move(IPortableDevicePropVariantCollection*, LPCWSTR, IPortableDevicePropVariantCollection**) override { return E_NOTIMPL; }
        STDMETHODIMP Copy(IPortableDevicePropVariantCollection*, LPCWSTR, IPortableDevicePropVariantCollection**) override { return E_NOTIMPL; }
    };

    class CFakeDevice : public CFakeUnknown<IPortableDevice>
    {
        CFakeLinkPtr m_link = std::make_shared<CFakeLink>();

    public:
        FAKE_QI(IPortableDevice)

        STDMETHODIMP Open(LPCWSTR, IPortableDeviceValues*) override { return m_link->Request("open", std::wstring()); }
        STDMETHODIMP SendCommand(const DWORD, IPortableDeviceValues*, IPortableDeviceValues**) override { return E_NOTIMPL; }
        STDMETHODIMP Content(IPortableDeviceContent** pp) override
        {
            *pp = new CFakeContent(m_link);
            return S_OK;
        }
        STDMETHODIMP Capabilities(IPortableDeviceCapabilities**) override { return E_NOTIMPL; }
        STDMETHODIMP Cancel() override { return m_link->Cancel(); }
        STDMETHODIMP Close() override { return S_OK; }
        STDMETHODIMP Advise(const DWORD, IPortableDeviceEventCallback*, IPortableDeviceValues*, LPWSTR*) override { return E_NOTIMPL; }
        STDMETHODIMP Unadvise(LPCWSTR) override { return E_NOTIMPL; }
        STDMETHODIMP GetPnPDeviceID(LPWSTR* pp) override { return AllocId(FAKE_PNP_ID, pp); }
    };

} // namespace

bool WpdFakeWanted()
{
    return GetEnvironmentVariableW(L"TC_WPD_FAKE_DEVICE", nullptr, 0) > 1;
}

PWSTR WpdFakeAllocPnpId()
{
    if (!StoreReady())
        return nullptr;
    LPWSTR id = nullptr;
    return SUCCEEDED(AllocId(FAKE_PNP_ID, &id)) ? id : nullptr;
}

bool WpdFakeIsFakeId(PCWSTR pnpId)
{
    return pnpId != nullptr && wcscmp(pnpId, FAKE_PNP_ID) == 0;
}

HRESULT WpdFakeOpenDevice(IPortableDevice** device)
{
    *device = nullptr;
    if (!StoreReady())
        return HRESULT_FROM_WIN32(ERROR_DEVICE_NOT_CONNECTED);
    CComPtr<IPortableDevice> fake;
    fake.Attach(new CFakeDevice());
    HRESULT hr = fake->Open(FAKE_PNP_ID, nullptr);
    if (SUCCEEDED(hr))
        *device = fake.Detach();
    return hr;
}

#endif // _DEBUG

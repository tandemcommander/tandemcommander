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
        std::vector<std::wstring> m_ids;
        size_t m_pos = 0;

    public:
        explicit CFakeEnum(std::vector<std::wstring>&& ids) : m_ids(ids) {}
        FAKE_QI(IEnumPortableDeviceObjectIDs)

        STDMETHODIMP Next(ULONG cObjects, LPWSTR* pObjIDs, ULONG* pcFetched) override
        {
            ULONG got = 0;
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
        STDMETHODIMP Cancel() override { return S_OK; }
    };

    // ---------------------------------------------------------------------------- streams

    // read: the file's stream; "~failread*" fails after the first chunk, "~shortread*" ends after it
    // (S_OK with no data: a device that stops early without an error)
    class CFakeReadStream : public CFakeUnknown<IStream>
    {
        CComPtr<IStream> m_inner;
        bool m_fail;
        bool m_short;
        ULONG m_reads = 0;

    public:
        CFakeReadStream(IStream* inner, bool fail, bool shortRead) : m_inner(inner), m_fail(fail), m_short(shortRead) {}
        FAKE_QI(IStream)

        STDMETHODIMP Read(void* pv, ULONG cb, ULONG* pcbRead) override
        {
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
        std::wstring m_parentRel, m_name, m_temp, m_newId;
        ULONGLONG m_size, m_written = 0;
        HANDLE m_file;
        bool m_committed = false;

    public:
        CFakeWriteStream(const std::wstring& parentRel, const std::wstring& name, ULONGLONG size, const std::wstring& temp, HANDLE file)
            : m_parentRel(parentRel), m_name(name), m_temp(temp), m_size(size), m_file(file)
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
        STDMETHODIMP Cancel() override { return S_OK; }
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

    class CFakeProperties : public CFakeUnknown<IPortableDeviceProperties>
    {
    public:
        FAKE_QI(IPortableDeviceProperties)

        STDMETHODIMP GetSupportedProperties(LPCWSTR, IPortableDeviceKeyCollection**) override { return E_NOTIMPL; }
        STDMETHODIMP GetPropertyAttributes(LPCWSTR, REFPROPERTYKEY, IPortableDeviceValues**) override { return E_NOTIMPL; }
        STDMETHODIMP GetValues(LPCWSTR id, IPortableDeviceKeyCollection*, IPortableDeviceValues** ppValues) override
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
            *ppValues = v.Detach();
            return S_OK;
        }
        STDMETHODIMP SetValues(LPCWSTR id, IPortableDeviceValues* pValues, IPortableDeviceValues** ppResults) override
        {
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
        STDMETHODIMP Cancel() override { return S_OK; }
    };

    class CFakeResources : public CFakeUnknown<IPortableDeviceResources>
    {
    public:
        FAKE_QI(IPortableDeviceResources)

        STDMETHODIMP GetSupportedResources(LPCWSTR, IPortableDeviceKeyCollection**) override { return E_NOTIMPL; }
        STDMETHODIMP GetResourceAttributes(LPCWSTR, REFPROPERTYKEY, IPortableDeviceValues**) override { return E_NOTIMPL; }
        STDMETHODIMP GetStream(LPCWSTR id, REFPROPERTYKEY key, const DWORD mode, DWORD* optimal, IStream** ppStream) override
        {
            CComCritSecLock<CComAutoCriticalSection> lock(Store().Lock);
            *ppStream = nullptr;
            if (!IsEqualPropertyKey(key, WPD_RESOURCE_DEFAULT) || (mode & (STGM_WRITE | STGM_READWRITE)) != 0)
                return E_NOTIMPL; // (the device icon, writing)
            std::wstring rel;
            if (Store().Kind(id, rel) != 3)
                return HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
            std::wstring full = Store().Full(rel);
            if (GetFileAttributesW(full.c_str()) & FILE_ATTRIBUTE_DIRECTORY)
                return E_INVALIDARG;
            CComPtr<IStream> inner;
            HRESULT hr = SHCreateStreamOnFileEx(full.c_str(), STGM_READ | STGM_SHARE_DENY_WRITE, 0, FALSE, nullptr, &inner);
            if (FAILED(hr))
                return hr;
            if (optimal != nullptr)
                *optimal = FAKE_CHUNK;
            *ppStream = new CFakeReadStream(inner, StartsWithCI(LastName(rel), L"~failread"), StartsWithCI(LastName(rel), L"~shortread"));
            return S_OK;
        }
        STDMETHODIMP Delete(LPCWSTR, IPortableDeviceKeyCollection*) override { return E_NOTIMPL; }
        STDMETHODIMP Cancel() override { return S_OK; }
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
    public:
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
            *ppEnum = new CFakeEnum(std::move(ids));
            return S_OK;
        }
        STDMETHODIMP Properties(IPortableDeviceProperties** pp) override
        {
            *pp = new CFakeProperties();
            return S_OK;
        }
        STDMETHODIMP Transfer(IPortableDeviceResources** pp) override
        {
            *pp = new CFakeResources();
            return S_OK;
        }
        STDMETHODIMP CreateObjectWithPropertiesOnly(IPortableDeviceValues* v, LPWSTR* ppszObjectID) override
        {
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
            *ppData = static_cast<IPortableDeviceDataStream*>(new CFakeWriteStream(parent, name, size, temp, f));
            return S_OK;
        }
        STDMETHODIMP Delete(const DWORD options, IPortableDevicePropVariantCollection* objects, IPortableDevicePropVariantCollection** ppResults) override
        {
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
        STDMETHODIMP Cancel() override { return S_OK; }
        STDMETHODIMP Move(IPortableDevicePropVariantCollection*, LPCWSTR, IPortableDevicePropVariantCollection**) override { return E_NOTIMPL; }
        STDMETHODIMP Copy(IPortableDevicePropVariantCollection*, LPCWSTR, IPortableDevicePropVariantCollection**) override { return E_NOTIMPL; }
    };

    class CFakeDevice : public CFakeUnknown<IPortableDevice>
    {
    public:
        FAKE_QI(IPortableDevice)

        STDMETHODIMP Open(LPCWSTR, IPortableDeviceValues*) override { return S_OK; }
        STDMETHODIMP SendCommand(const DWORD, IPortableDeviceValues*, IPortableDeviceValues**) override { return E_NOTIMPL; }
        STDMETHODIMP Content(IPortableDeviceContent** pp) override
        {
            *pp = new CFakeContent();
            return S_OK;
        }
        STDMETHODIMP Capabilities(IPortableDeviceCapabilities**) override { return E_NOTIMPL; }
        STDMETHODIMP Cancel() override { return S_OK; }
        STDMETHODIMP Close() override { return S_OK; }
        STDMETHODIMP Advise(const DWORD, IPortableDeviceEventCallback*, IPortableDeviceValues*, LPWSTR*) override { return E_NOTIMPL; }
        STDMETHODIMP Unadvise(LPCWSTR) override { return E_NOTIMPL; }
        STDMETHODIMP GetPnPDeviceID(LPWSTR* pp) override { return AllocId(FAKE_PNP_ID, pp); }
    };

} // namespace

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
    *device = new CFakeDevice();
    return S_OK;
}

#endif // _DEBUG

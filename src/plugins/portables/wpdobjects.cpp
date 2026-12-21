// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

/*
	Windows Portable Devices Plugin

	wpdobjects.cpp
	Feature 433: WPD primitives (see wpdobjects.h). The calls follow Microsoft's
	WpdApiSample (ContentTransfer.cpp, ContentEnumeration.cpp).
*/

#include "precomp.h"
#include "wpdobjects.h"
#include "wpdhelpers.h"
#include "../../common/salwpdrules.h"
#include <splunicode.h>

using namespace ATL;

static HRESULT WpdGetWideString(IPortableDeviceValues* values, REFPROPERTYKEY key, std::wstring& s)
{
    PWSTR pwz = nullptr;
    HRESULT hr = values->GetStringValue(key, &pwz);
    if (SUCCEEDED(hr))
    {
        s = pwz != nullptr ? pwz : L"";
        ::CoTaskMemFree(pwz);
    }
    return hr;
}

CWpdObjects::CWpdObjects(CWpdDevice* device)
    : m_device(device)
{
    m_device->AddRef();
    m_openHr = m_device->Open();
    if (SUCCEEDED(m_openHr))
    {
        HRESULT hr = m_keys.CoCreateInstance(CLSID_PortableDeviceKeyCollection);
        if (SUCCEEDED(hr))
        {
            m_keys->Add(WPD_OBJECT_ORIGINAL_FILE_NAME);
            m_keys->Add(WPD_OBJECT_NAME);
            m_keys->Add(WPD_OBJECT_CONTENT_TYPE);
            m_keys->Add(WPD_OBJECT_SIZE);
            m_keys->Add(WPD_OBJECT_ISHIDDEN);
            m_keys->Add(WPD_OBJECT_ISSYSTEM);
            m_keys->Add(WPD_OBJECT_DATE_MODIFIED);
            m_keys->Add(WPD_FUNCTIONAL_OBJECT_CATEGORY);
        }
        else
        {
            m_device->Close();
            m_openHr = hr;
        }
    }
}

bool CWpdObjects::IsMassStorage()
{
    if (m_massStorage < 0)
    {
        m_massStorage = 1;
        CComPtr<IPortableDeviceKeyCollection> keys;
        CComPtr<IPortableDeviceValues> values;
        std::wstring protocol;
        if (SUCCEEDED(m_openHr) && SUCCEEDED(keys.CoCreateInstance(CLSID_PortableDeviceKeyCollection)) &&
            SUCCEEDED(keys->Add(WPD_DEVICE_PROTOCOL)) &&
            SUCCEEDED(m_device->GetPropertiesNoAddRef()->GetValues(WPD_DEVICE_OBJECT_ID, keys, &values)) &&
            SUCCEEDED(WpdGetWideString(values, WPD_DEVICE_PROTOCOL, protocol)))
        {
            m_massStorage = _wcsnicmp(protocol.c_str(), L"MSC", 3) == 0 ? 1 : 0;
        }
    }
    return m_massStorage == 1;
}

CWpdObjects::~CWpdObjects()
{
    m_resources.Release();
    m_keys.Release();
    if (SUCCEEDED(m_openHr))
        m_device->Close();
    m_device->Release();
}

HRESULT CWpdObjects::InfoFromValues(const WCHAR* id, IPortableDeviceValues* values, CWpdObjectInfo& info)
{
    info = CWpdObjectInfo();
    info.Id = id;
    if (FAILED(WpdGetWideString(values, WPD_OBJECT_ORIGINAL_FILE_NAME, info.Name)) || info.Name.empty())
    {
        info.Name.clear();
        WpdGetWideString(values, WPD_OBJECT_NAME, info.Name);
    }
    GUID type;
    if (SUCCEEDED(values->GetGuidValue(WPD_OBJECT_CONTENT_TYPE, &type)) &&
        (IsEqualGUID(type, WPD_CONTENT_TYPE_FOLDER) || IsEqualGUID(type, WPD_CONTENT_TYPE_FUNCTIONAL_OBJECT)))
    {
        info.IsFolder = true;
        info.Attributes |= FILE_ATTRIBUTE_DIRECTORY;
    }
    if (info.IsFolder && SUCCEEDED(values->GetGuidValue(WPD_FUNCTIONAL_OBJECT_CATEGORY, &type)) &&
        IsEqualGUID(type, WPD_FUNCTIONAL_CATEGORY_STORAGE))
    {
        info.IsStorage = true;
    }
    ULONGLONG size;
    if (SUCCEEDED(values->GetUnsignedLargeIntegerValue(WPD_OBJECT_SIZE, &size)))
    {
        info.HasSize = true;
        info.Size = size;
    }
    FILETIME ft;
    if (SUCCEEDED(WpdGetDateTimeValue(values, WPD_OBJECT_DATE_MODIFIED, ft)))
    {
        info.HasTime = true;
        info.LastWrite = ft;
    }
    BOOL b;
    if (SUCCEEDED(values->GetBoolValue(WPD_OBJECT_ISHIDDEN, &b)) && b)
        info.Attributes |= FILE_ATTRIBUTE_HIDDEN;
    if (SUCCEEDED(values->GetBoolValue(WPD_OBJECT_ISSYSTEM, &b)) && b)
        info.Attributes |= FILE_ATTRIBUTE_SYSTEM;
    return S_OK;
}

HRESULT CWpdObjects::GetInfo(const std::wstring& id, CWpdObjectInfo& info)
{
    if (FAILED(m_openHr))
        return m_openHr;
    CComPtr<IPortableDeviceValues> values;
    HRESULT hr = m_device->GetPropertiesNoAddRef()->GetValues(id.c_str(), m_keys, &values);
    if (FAILED(hr))
        return hr;
    return InfoFromValues(id.c_str(), values, info);
}

HRESULT CWpdObjects::List(const std::wstring& parentId, std::vector<CWpdObjectInfo>& out)
{
    out.clear();
    if (FAILED(m_openHr))
        return m_openHr;
    CComPtr<IEnumPortableDeviceObjectIDs> en;
    HRESULT hr = m_device->GetContentNoAddRef()->EnumObjects(0, parentId.c_str(), nullptr, &en);
    if (FAILED(hr))
        return hr;
    for (;;)
    {
        PWSTR ids[32];
        ULONG fetched = 0;
        hr = en->Next(_countof(ids), ids, &fetched);
        if (FAILED(hr))
            break;
        HRESULT itemHr = S_OK;
        for (ULONG i = 0; i < fetched; i++)
        {
            if (SUCCEEDED(itemHr))
            {
                CWpdObjectInfo info;
                itemHr = GetInfo(ids[i], info);
                if (SUCCEEDED(itemHr))
                    out.push_back(info);
            }
            ::CoTaskMemFree(ids[i]);
        }
        if (FAILED(itemHr))
        {
            hr = itemHr; // a child that cannot be read: the listing is not whole
            break;
        }
        if (hr == S_FALSE || fetched == 0)
        {
            hr = S_OK;
            break;
        }
    }
    if (FAILED(hr))
        out.clear();
    return hr;
}

HRESULT CWpdObjects::Find(const std::wstring& parentId, const std::wstring& name, CWpdObjectInfo& found)
{
    std::vector<CWpdObjectInfo> children;
    HRESULT hr = List(parentId, children);
    if (FAILED(hr))
        return hr;
    for (const CWpdObjectInfo& c : children)
    {
        if (SalWpdNameEqual(c.Name.c_str(), name.c_str()))
        {
            found = c;
            return S_OK;
        }
    }
    return S_FALSE;
}

HRESULT CWpdObjects::CreateFolder(const std::wstring& parentId, const std::wstring& name, std::wstring& newId)
{
    newId.clear();
    if (FAILED(m_openHr))
        return m_openHr;
    CComPtr<IPortableDeviceValues> values;
    HRESULT hr = values.CoCreateInstance(CLSID_PortableDeviceValues);
    if (SUCCEEDED(hr))
        hr = values->SetStringValue(WPD_OBJECT_PARENT_ID, parentId.c_str());
    if (SUCCEEDED(hr))
        hr = values->SetStringValue(WPD_OBJECT_NAME, name.c_str());
    if (SUCCEEDED(hr))
        hr = values->SetStringValue(WPD_OBJECT_ORIGINAL_FILE_NAME, name.c_str());
    if (SUCCEEDED(hr))
        hr = values->SetGuidValue(WPD_OBJECT_CONTENT_TYPE, WPD_CONTENT_TYPE_FOLDER);
    if (SUCCEEDED(hr))
        hr = values->SetGuidValue(WPD_OBJECT_FORMAT, WPD_OBJECT_FORMAT_PROPERTIES_ONLY);
    if (FAILED(hr))
        return hr;
    PWSTR id = nullptr;
    hr = m_device->GetContentNoAddRef()->CreateObjectWithPropertiesOnly(values, &id);
    if (SUCCEEDED(hr))
    {
        if (id != nullptr)
            newId = id;
        else
            hr = E_UNEXPECTED;
    }
    ::CoTaskMemFree(id);
    return hr;
}

HRESULT CWpdObjects::OpenRead(const std::wstring& id, IStream** stream, DWORD* optimalChunk)
{
    *stream = nullptr;
    if (FAILED(m_openHr))
        return m_openHr;
    HRESULT hr = S_OK;
    if (m_resources == nullptr)
        hr = m_device->GetContentNoAddRef()->Transfer(&m_resources);
    if (FAILED(hr))
        return hr;
    DWORD optimal = 0;
    hr = m_resources->GetStream(id.c_str(), WPD_RESOURCE_DEFAULT, STGM_READ, &optimal, stream);
    if (optimalChunk != nullptr)
        *optimalChunk = optimal;
    return hr;
}

HRESULT CWpdObjects::CreateObjectFile(const std::wstring& parentId, const std::wstring& name, ULONGLONG size,
                                      IStream** stream, DWORD* optimalChunk)
{
    *stream = nullptr;
    if (FAILED(m_openHr))
        return m_openHr;
    // name and exact size only (research R2): the device decides how to catalogue the file; a
    // wrong media type is refused by some devices
    CComPtr<IPortableDeviceValues> values;
    HRESULT hr = values.CoCreateInstance(CLSID_PortableDeviceValues);
    if (SUCCEEDED(hr))
        hr = values->SetStringValue(WPD_OBJECT_PARENT_ID, parentId.c_str());
    if (SUCCEEDED(hr))
        hr = values->SetUnsignedLargeIntegerValue(WPD_OBJECT_SIZE, size);
    if (SUCCEEDED(hr))
        hr = values->SetStringValue(WPD_OBJECT_ORIGINAL_FILE_NAME, name.c_str());
    if (SUCCEEDED(hr))
        hr = values->SetStringValue(WPD_OBJECT_NAME, name.c_str());
    if (FAILED(hr))
        return hr;
    DWORD optimal = 0;
    hr = m_device->GetContentNoAddRef()->CreateObjectWithPropertiesAndData(values, stream, &optimal, nullptr);
    if (optimalChunk != nullptr)
        *optimalChunk = optimal;
    return hr;
}

HRESULT CWpdObjects::Commit(IStream* stream, std::wstring& newId)
{
    newId.clear();
    CComPtr<IPortableDeviceDataStream> data;
    HRESULT hr = stream->QueryInterface(IID_PPV_ARGS(&data));
    if (FAILED(hr))
        return hr;
    hr = data->Commit(STGC_DEFAULT);
    if (FAILED(hr))
        return hr;
    PWSTR id = nullptr;
    hr = data->GetObjectID(&id);
    if (SUCCEEDED(hr))
    {
        if (id != nullptr && id[0] != 0)
            newId = id;
        else
            hr = E_UNEXPECTED; // committed, but which object it is cannot be told
    }
    ::CoTaskMemFree(id);
    return hr;
}

HRESULT CWpdObjects::DeleteOne(const std::wstring& id)
{
    if (FAILED(m_openHr))
        return m_openHr;
    CComPtr<IPortableDevicePropVariantCollection> objects;
    HRESULT hr = objects.CoCreateInstance(CLSID_PortableDevicePropVariantCollection);
    if (FAILED(hr))
        return hr;
    PROPVARIANT pv;
    PropVariantInit(&pv);
    pv.vt = VT_LPWSTR;
    size_t bytes = (id.size() + 1) * sizeof(WCHAR);
    pv.pwszVal = (LPWSTR)::CoTaskMemAlloc(bytes);
    if (pv.pwszVal == nullptr)
        return E_OUTOFMEMORY;
    memcpy(pv.pwszVal, id.c_str(), bytes);
    hr = objects->Add(&pv);
    PropVariantClear(&pv);
    if (FAILED(hr))
        return hr;
    CComPtr<IPortableDevicePropVariantCollection> results;
    hr = m_device->GetContentNoAddRef()->Delete(PORTABLE_DEVICE_DELETE_NO_RECURSION, objects, &results);
    if (hr == S_FALSE) // the object's own result says why
    {
        hr = E_FAIL;
        DWORD count = 0;
        if (results != nullptr && SUCCEEDED(results->GetCount(&count)) && count > 0)
        {
            PROPVARIANT r;
            PropVariantInit(&r);
            if (SUCCEEDED(results->GetAt(0, &r)) && r.vt == VT_ERROR)
                hr = FAILED(r.scode) ? r.scode : S_OK;
            PropVariantClear(&r);
        }
    }
    return hr;
}

HRESULT CWpdObjects::Rename(const std::wstring& id, const std::wstring& newName)
{
    if (FAILED(m_openHr))
        return m_openHr;
    CComPtr<IPortableDeviceValues> values;
    HRESULT hr = values.CoCreateInstance(CLSID_PortableDeviceValues);
    if (SUCCEEDED(hr))
        hr = values->SetStringValue(WPD_OBJECT_ORIGINAL_FILE_NAME, newName.c_str());
    if (FAILED(hr))
        return hr;
    CComPtr<IPortableDeviceValues> results;
    hr = m_device->GetPropertiesNoAddRef()->SetValues(id.c_str(), values, &results);
    if (SUCCEEDED(hr) && results != nullptr)
    {
        HRESULT keyHr = S_OK;
        if (SUCCEEDED(results->GetErrorValue(WPD_OBJECT_ORIGINAL_FILE_NAME, &keyHr)) && FAILED(keyHr))
            hr = keyHr;
    }
    if (hr == S_FALSE)
        hr = E_FAIL; // some value was not set, and its own error could not be read
    return hr;
}

std::string WpdErrorTextU8(HRESULT hr)
{
    std::string text;
    WCHAR* msg = nullptr;
    DWORD n = FormatMessageW(FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS,
                             nullptr, (DWORD)hr, 0, (LPWSTR)&msg, 0, nullptr);
    if (n > 0 && msg != nullptr)
    {
        while (n > 0 && (msg[n - 1] == L'\r' || msg[n - 1] == L'\n' || msg[n - 1] == L' ' || msg[n - 1] == L'.'))
            msg[--n] = 0;
        char* u8 = SplWToU8Alloc(msg);
        if (u8 != nullptr)
        {
            text = u8;
            free(u8);
        }
    }
    if (msg != nullptr)
        LocalFree(msg);
    char num[32];
    sprintf_s(num, "0x%08X", (unsigned)hr);
    if (text.empty())
        text = num; // no system text: the number alone (no untranslated word)
    else
        text += std::string(" (") + num + ")";
    return text;
}

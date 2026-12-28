// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

/*
	Windows Portable Devices Plugin

	wpdobjects.cpp
	Feature 433: WPD primitives (see wpdobjects.h); since feature 562 they run in
	the lane of the device (wpdsession.cpp).
*/

#include "precomp.h"
#include "wpdobjects.h"
#include "wpdops.h" // WpdText
#include "lang/lang.rh"
#include "../../common/salwpdrules.h"
#include <splunicode.h>

CWpdObjects::CWpdObjects(CWpdDevice* device, ULONG epoch)
    : m_device(device), m_lane(WpdGetLane(device->GetPnpId(), wlMain)), m_openHr(S_OK), m_epoch(0)
{
    m_device->AddRef();
    m_hold.reset(new CWpdHold(m_lane));
    auto opened = std::make_shared<ULONG>(0);
    m_openHr = WpdRunJob(m_lane, std::make_shared<CWpdJob>([opened](CWpdLink& link)
                                                           {
                                                               HRESULT hr = link.Open();
                                                               *opened = link.Epoch();
                                                               return hr;
                                                           }),
                         false);
    if (SUCCEEDED(m_openHr))
    {
        m_epoch = *opened;
        if (epoch != 0 && epoch != m_epoch)
            m_openHr = WPD_E_RECONNECTED;
    }
}

CWpdObjects::~CWpdObjects()
{
    CloseStream();
    m_hold.reset();
    m_device->Release();
}

// Everything 'work' touches is its own or shared with the job: it may go on after this returned.
HRESULT CWpdObjects::Call(std::function<HRESULT(CWpdLink&)> work, bool changes)
{
    if (FAILED(m_openHr))
        return m_openHr;
    if (!m_left && !WpdLaneUsable(m_lane))
        m_left = true;
    if (m_left) // (nothing is sent)
        return WPD_E_NOANSWER;
    ULONG epoch = m_epoch;
    HRESULT hr = WpdRunJob(m_lane, std::make_shared<CWpdJob>([epoch, work](CWpdLink& link)
                                                             { return link.Epoch() == epoch ? work(link) : WPD_E_RECONNECTED; }),
                           changes || m_finishing);
    if (!WpdLaneUsable(m_lane))
        m_left = true;
    return changes && hr == WPD_E_NOANSWER ? WPD_E_MAYBEDONE : hr;
}

bool CWpdObjects::IsMassStorage()
{
    if (m_massStorage < 0)
    {
        auto protocol = std::make_shared<std::wstring>();
        HRESULT hr = Call([protocol](CWpdLink& link)
                          { return link.DeviceProtocol(*protocol); },
                          false);
        m_massStorage = FAILED(hr) || _wcsnicmp(protocol->c_str(), L"MSC", 3) == 0 ? 1 : 0;
    }
    return m_massStorage == 1;
}

HRESULT CWpdObjects::GetInfo(const std::wstring& id, CWpdObjectInfo& info)
{
    auto result = std::make_shared<CWpdObjectInfo>();
    HRESULT hr = Call([id, result](CWpdLink& link)
                      { return link.GetInfo(id, *result); },
                      false);
    if (SUCCEEDED(hr))
        info = *result;
    return hr;
}

HRESULT CWpdObjects::List(const std::wstring& parentId, std::vector<CWpdObjectInfo>& out,
                          const std::function<bool(const CWpdObjectInfo&)>& enough)
{
    out.clear();
    auto result = std::make_shared<std::vector<CWpdObjectInfo>>();
    HRESULT hr = Call([parentId, result, enough](CWpdLink& link)
                      { return link.List(parentId, *result, enough); },
                      false);
    if (SUCCEEDED(hr))
        out.swap(*result);
    return hr;
}

HRESULT CWpdObjects::Find(const std::wstring& parentId, const std::wstring& name, CWpdObjectInfo& found)
{
    auto isIt = [name](const CWpdObjectInfo& c)
    { return SalWpdNameEqual(c.Name.c_str(), name.c_str()) != FALSE; };
    std::vector<CWpdObjectInfo> children;
    HRESULT hr = List(parentId, children, isIt);
    if (FAILED(hr))
        return hr;
    if (children.empty() || !isIt(children.back())) // the listing ended with the child, or it is whole
        return S_FALSE;
    found = children.back();
    return S_OK;
}

HRESULT CWpdObjects::CreateFolder(const std::wstring& parentId, const std::wstring& name, std::wstring& newId)
{
    newId.clear();
    auto id = std::make_shared<std::wstring>();
    HRESULT hr = Call([parentId, name, id](CWpdLink& link)
                      { return link.CreateFolder(parentId, name, *id); },
                      true);
    if (SUCCEEDED(hr))
        newId = *id;
    return hr;
}

HRESULT CWpdObjects::DeleteOne(const std::wstring& id)
{
    return Call([id](CWpdLink& link)
                { return link.DeleteOne(id); },
                true);
}

HRESULT CWpdObjects::Rename(const std::wstring& id, const std::wstring& newName)
{
    return Call([id, newName](CWpdLink& link)
                { return link.Rename(id, newName); },
                true);
}

// ---- data

struct CWpdStreamInfo
{
    ULONG Stream = 0;
    DWORD Optimal = 0;
};

static std::shared_ptr<std::vector<BYTE>> NewBuffer(DWORD optimal)
{
    DWORD size = optimal;
    if (size < 64 * 1024)
        size = 64 * 1024;
    if (size > 1024 * 1024)
        size = 1024 * 1024;
    return std::make_shared<std::vector<BYTE>>(size);
}

HRESULT CWpdObjects::TakeStream(HRESULT hr, const std::shared_ptr<CWpdStreamInfo>& info)
{
    if (SUCCEEDED(hr))
    {
        m_stream = info->Stream;
        m_buf = NewBuffer(info->Optimal);
    }
    else if (!m_left && info->Stream != 0)
    {
        // Cancel came while the request ran, and it succeeded all the same: an open stream would stay in the
        // connection, for a new file as an unfinished one on the device. (A left lane closes all of its own.)
        m_stream = info->Stream;
        CloseStream();
    }
    return hr;
}

HRESULT CWpdObjects::OpenRead(const std::wstring& id)
{
    CloseStream();
    auto info = std::make_shared<CWpdStreamInfo>();
    HRESULT hr = Call([id, info](CWpdLink& link)
                      { return link.OpenRead(id, info->Stream, info->Optimal); },
                      false);
    return TakeStream(hr, info);
}

HRESULT CWpdObjects::Read(ULONG& got)
{
    got = 0;
    auto buf = m_buf;
    auto n = std::make_shared<ULONG>(0);
    ULONG stream = m_stream;
    HRESULT hr = Call([stream, buf, n](CWpdLink& link)
                      { return link.Read(stream, buf->data(), (ULONG)buf->size(), *n); },
                      false);
    if (FAILED(hr))
        return hr;
    if (*n > buf->size())
        return E_UNEXPECTED;
    got = *n;
    return S_OK;
}

HRESULT CWpdObjects::CreateObjectFile(const std::wstring& parentId, const std::wstring& name, ULONGLONG size)
{
    CloseStream();
    auto info = std::make_shared<CWpdStreamInfo>();
    // (nothing is on the device before Commit: it may be cancelled)
    HRESULT hr = Call([parentId, name, size, info](CWpdLink& link)
                      { return link.CreateObjectFile(parentId, name, size, info->Stream, info->Optimal); },
                      false);
    return TakeStream(hr, info);
}

HRESULT CWpdObjects::Write(ULONG size)
{
    auto buf = m_buf;
    auto n = std::make_shared<ULONG>(0);
    ULONG stream = m_stream;
    HRESULT hr = Call([stream, buf, size, n](CWpdLink& link)
                      { return link.Write(stream, buf->data(), size, *n); },
                      false);
    return SUCCEEDED(hr) && *n != size ? E_FAIL : hr;
}

HRESULT CWpdObjects::Commit(std::wstring& newId)
{
    newId.clear();
    auto id = std::make_shared<std::wstring>();
    ULONG stream = m_stream;
    HRESULT hr = Call([stream, id](CWpdLink& link)
                      { return link.Commit(stream, *id); },
                      true);
    if (SUCCEEDED(hr))
        newId = *id;
    return hr;
}

void CWpdObjects::CloseStream()
{
    if (m_stream == 0)
        return;
    ULONG stream = m_stream;
    m_stream = 0;
    // (as a changing request: after Cancel the device still has to discard what was written before the next step)
    HRESULT hr = Call([stream](CWpdLink& link)
                      {
                          link.CloseStream(stream);
                          return S_OK;
                      },
                      true);
    if (FAILED(hr) && hr != WPD_E_RECONNECTED && !m_left) // it could not even be asked for: the stream goes with the connection
    {
        WpdLeaveLane(m_lane);
        m_left = true;
    }
}

std::string WpdErrorTextU8(HRESULT hr)
{
    if (hr == WPD_E_NOANSWER) // feature 562
        return WpdText(IDS_ERRNOANSWER);
    if (hr == WPD_E_MAYBEDONE)
        return WpdText(IDS_ERRMAYBEDONE);
    if (hr == WPD_E_RECONNECTED)
        return WpdText(IDS_ERRRECONNECTED);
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

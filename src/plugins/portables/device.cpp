// SPDX-FileCopyrightText: 2023 Open Salamander Authors
// SPDX-License-Identifier: GPL-2.0-or-later

/*
	Windows Portable Devices Plugin for Open Salamander
	
	Copyright (c) 2015 Milan Kase <manison@manison.cz>
	Copyright (c) 2015 Open Salamander Authors
	
	device.cpp
	Represents WPD device.
*/

#include "precomp.h"
#include "device.h"
#include "wpdhelpers.h"

using namespace ATL;

////////////////////////////////////////////////////////////////////////////////
// CWpdDevice

CCriticalSection CWpdDevice::s_iconReaderLock;

CWpdDevice::CWpdDevice(const CWpdDeviceInfo& info)
    : m_pnpId(info.PnpId),
      m_strName(WpdTextU8(info.Name)),
      // the device's own friendly name only when the device manager has none
      m_strFriendlyName(WpdTextU8(info.FriendlyName.empty() ? info.OwnFriendlyName : info.FriendlyName)),
      m_strManufacturer(WpdTextU8(info.Manufacturer)),
      m_strModel(WpdTextU8(info.Model)),
      m_uDeviceType(info.Type),
      m_bHasIconResource(-1),
      m_bIsHidden(info.Hidden)
{
}

CWpdDevice::~CWpdDevice()
{
}

HRESULT WINAPI CWpdDevice::LoadIconResource()
{
    HRESULT hr;

    s_iconReaderLock.Enter();

    hr = LoadIconResourceLocked();
    ::InterlockedExchange(&m_bHasIconResource, SUCCEEDED(hr) ? 1L : 0L);

    s_iconReaderLock.Leave();

    return hr;
}

HRESULT WINAPI CWpdDevice::LoadIconResourceLocked()
{
    if (m_icons[0] != nullptr)
    {
        return S_OK;
    }

    HRESULT hr;
    auto data = std::make_shared<std::vector<BYTE>>();
    // (the panel waits for this thread when it is left: a device that does not answer soon has no icon)
    hr = WpdRunJobPolled(WpdGetLane(m_pnpId, wlPreview),
                         std::make_shared<CWpdJob>([data](CWpdLink& link)
                                                   {
                                                       HRESULT hr2 = link.Open(GENERIC_READ);
                                                       return SUCCEEDED(hr2) ? link.DeviceIcon(*data) : hr2;
                                                   }),
                         []()
                         { return false; },
                         2000);
    if (FAILED(hr))
    {
        return hr;
    }

    CComPtr<IStream> stream;
    stream.Attach(SHCreateMemStream(data->data(), static_cast<UINT>(data->size())));
    if (stream == nullptr)
    {
        return E_OUTOFMEMORY;
    }

    for (int i = 0; i < _countof(m_icons); i++)
    {
        CComPtr<IPicture> picture;
        static const int sizes[3] = {16, 32, 48};

        hr = OleLoadPictureEx(stream, 0L, FALSE, __uuidof(IPicture),
                              sizes[i], sizes[i], LP_COLOR, reinterpret_cast<void**>(&picture));
        if (FAILED(hr))
        {
            return hr;
        }

        m_icons[i] = picture;

        LARGE_INTEGER moveTo = {
            0,
        };
        ULARGE_INTEGER newPos;
        hr = stream->Seek(moveTo, STREAM_SEEK_SET, &newPos);
        _ASSERTE(SUCCEEDED(hr));
        if (FAILED(hr))
        {
            break;
        }
    }

    return hr;
}

HICON WINAPI CWpdDevice::GetIcon(int size)
{
    HRESULT hr;
    int index;

    switch (size)
    {
    case 16:
        index = 0;
        break;
    case 32:
        index = 1;
        break;
    case 48:
        index = 2;
        break;
    default:
        _ASSERTE(0);
        return nullptr;
    }

    OLE_HANDLE hico;
    hr = m_icons[index]->get_Handle(&hico);
    _ASSERTE(SUCCEEDED(hr));
    if (FAILED(hr))
    {
        return nullptr;
    }

    return reinterpret_cast<HICON>(static_cast<UINT_PTR>(hico));
}

////////////////////////////////////////////////////////////////////////////////
// CWpdDeviceList

CWpdDeviceList::CWpdDeviceList()
    : m_bForceUpdate(true)
{
}

CWpdDeviceList::~CWpdDeviceList()
{
    DeleteList();
}

HRESULT WINAPI CWpdDeviceList::Update()
{
    if (!m_bForceUpdate)
    {
        return S_FALSE;
    }

    std::vector<CWpdDeviceInfo> infos;
    HRESULT hr = WpdReadDevices(infos);
    if (FAILED(hr))
    {
        return hr;
    }

    DeleteList(); // (a listing that shows one of them keeps it)
    for (const CWpdDeviceInfo& info : infos)
    {
        m_devices.push_back(new CWpdDevice(info));
    }
    m_bForceUpdate = false;
    return S_OK;
}

void WINAPI CWpdDeviceList::DeleteList()
{
    for (CWpdDevice* device : m_devices)
    {
        device->Release();
    }
    m_devices.clear();
}

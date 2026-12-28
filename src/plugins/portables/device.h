// SPDX-FileCopyrightText: 2023 Open Salamander Authors
// SPDX-License-Identifier: GPL-2.0-or-later

/*
	Windows Portable Devices Plugin for Open Salamander
	
	Copyright (c) 2015 Milan Kase <manison@manison.cz>
	Copyright (c) 2015 Open Salamander Authors
	
	device.h
	Represents WPD device.
	Feature 562: what the program knows about a device (plain data); the device
	itself is asked only in its lane (wpdsession.h).
*/

#pragma once

#include "fx.h"
#include "wpdsession.h"

class CWpdDevice : public CFxRefCounted
{
private:
    static ATL::CCriticalSection s_iconReaderLock;

    std::wstring m_pnpId;

    CFxString m_strName;
    CFxString m_strFriendlyName;
    CFxString m_strManufacturer;
    CFxString m_strModel;

    /// WPD_DEVICE_TYPE_xxx.
    ULONG m_uDeviceType;

    ATL::CComPtr<IPicture> m_icons[3];

    volatile LONG m_bHasIconResource;

    bool m_bIsHidden;

private:
    HRESULT WINAPI LoadIconResourceLocked();

public:
    explicit CWpdDevice(const CWpdDeviceInfo& info);

    virtual ~CWpdDevice();

    PCWSTR WINAPI GetPnpId() const
    {
        return m_pnpId.c_str();
    }

    void WINAPI GetName(CFxString& name) const
    {
        name = m_strName;
    }

    void WINAPI GetFriendlyName(CFxString& name) const
    {
        name = m_strFriendlyName;
    }

    void WINAPI GetManufacturer(CFxString& manufacturer) const
    {
        manufacturer = m_strManufacturer;
    }

    void WINAPI GetModel(CFxString& model) const
    {
        model = m_strModel;
    }

    ULONG WINAPI GetDeviceType() const
    {
        return m_uDeviceType;
    }

    HRESULT WINAPI HasIconResource() const
    {
        LONG hasIconResource = m_bHasIconResource;
        if (hasIconResource == -1)
        {
            return E_PENDING;
        }

        return (m_icons[0] != nullptr) ? S_OK : S_FALSE;
    }

    /// Called in the thread that reads icons.
    HRESULT WINAPI LoadIconResource();

    HICON WINAPI GetIcon(int size);

    bool WINAPI IsHidden() const
    {
        return m_bIsHidden;
    }
};

/// Used in the main thread only.
class CWpdDeviceList
{
private:
    bool m_bForceUpdate;

    std::vector<CWpdDevice*> m_devices;

    void WINAPI DeleteList();

public:
    CWpdDeviceList();

    ~CWpdDeviceList();

    /// Reads the devices when asked to (SetForceUpdate); waits for them with the wait window.
    HRESULT WINAPI Update();

    void WINAPI SetForceUpdate()
    {
        m_bForceUpdate = true;
    }

    unsigned WINAPI GetCount() const
    {
        return static_cast<unsigned>(m_devices.size());
    }

    CWpdDevice* WINAPI GetDeviceNoAddRef(unsigned index)
    {
        _ASSERTE(index < m_devices.size());
        return m_devices[index];
    }

    CWpdDevice* WINAPI GetDevice(unsigned index)
    {
        auto device = GetDeviceNoAddRef(index);
        device->AddRef();
        return device;
    }
};

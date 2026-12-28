// SPDX-FileCopyrightText: 2023 Open Salamander Authors
// SPDX-License-Identifier: GPL-2.0-or-later

/*
	Windows Portable Devices Plugin for Open Salamander
	
	Copyright (c) 2015 Milan Kase <manison@manison.cz>
	Copyright (c) 2015 Open Salamander Authors
	
	wpdfscontentlevel.cpp
	Content level enumerator.
*/

#include "precomp.h"
#include "fxfs.h"
#include "wpdfs.h"
#include "wpdfscontentlevel.h"
#include "wpdhelpers.h"
#include "wpdobjects.h"
#include "wpdthumb.h"
#include "../../common/salwpdrules.h"
#include "wpddeviceicons.h"

extern CWpdDeviceIcons g_oDeviceIcons;

using namespace ATL;

////////////////////////////////////////////////////////////////////////////////
// CWpdBaseContentItem

CWpdBaseContentItem::CWpdBaseContentItem(
    WPDFS_LEVEL level,
    CWpdDevice* device,
    const CWpdObjectInfo& info,
    ULONG epoch) : CWpdItem(level), // feature 433: a storage was "content" (the level was ignored)
                   m_device(device),
                   m_info(info),
                   m_epoch(epoch),
                   // an object without any name gets its id: an item must have a name, and nothing is left out silently
                   m_strName(WpdTextU8(info.Name.empty() ? info.Id : info.Name))
{
    m_device->AddRef();
}

CWpdBaseContentItem::~CWpdBaseContentItem()
{
    m_device->Release();
}

void WINAPI CWpdBaseContentItem::GetName(CFxString& name)
{
    name = m_strName;
}

DWORD WINAPI CWpdBaseContentItem::GetAttributes()
{
    // (a storage's own hidden / system state has never been shown)
    return IsStorage() ? m_info.Attributes & FILE_ATTRIBUTE_DIRECTORY : m_info.Attributes;
}

////////////////////////////////////////////////////////////////////////////////
// CWpdStorageItem

CWpdStorageItem::CWpdStorageItem(CWpdDevice* device, const CWpdObjectInfo& info, ULONG epoch)
    : CWpdBaseContentItem(WPDFS_LEVEL_STORAGE, device, info, epoch)
{
}

int WINAPI CWpdStorageItem::GetSimpleIconIndex()
{
    return CWpdDeviceIcons::Storage;
}

////////////////////////////////////////////////////////////////////////////////
// CWpdContentItem

CWpdContentItem::CWpdContentItem(
    CWpdDevice* device,
    const CWpdObjectInfo& info,
    ULONG epoch,
    FILETIME now) : CWpdBaseContentItem(WPDFS_LEVEL_CONTENT, device, info, epoch),
                    // If we could not obtain object's date, use the current time instead.
                    m_lastWrite(info.HasTime ? info.LastWrite : info.HasCreated ? info.Created
                                                                               : now)
{
}

HRESULT WINAPI CWpdContentItem::GetSize(ULONGLONG& size)
{
    // Only consider HasSize if CWpdContentEnumerator::GetValidData includes
    // VALID_DATA_PL_SIZE. Otherwise this method is not supposed to fail.
    size = GetInfo().Size;
    return S_OK;
}

HRESULT WINAPI CWpdContentItem::GetLastWriteTime(FILETIME& time)
{
    // Only consider HasTime if CWpdContentEnumerator::GetValidData includes
    // VALID_DATA_PL_DATE/TIME. Otherwise this method is not supposed to fail.
    time = m_lastWrite;
    return S_OK;
}

////////////////////////////////////////////////////////////////////////////////
// CWpdBaseContentEnumerator

CWpdBaseContentEnumerator::CWpdBaseContentEnumerator(WPDFS_LEVEL level)
    : CWpdEnumerator(level),
      m_device(nullptr),
      m_epoch(0),
      m_next(0),
      m_current(nullptr)
{
}

void CWpdBaseContentEnumerator::FinalRelease()
{
    ReleaseCurrent();

    if (m_device != nullptr)
    {
        m_device->Release();
        m_device = nullptr;
    }
}

HRESULT WINAPI CWpdBaseContentEnumerator::Initialize(CWpdDevice* device, CWpdBaseContentItem* parent, PCTSTR wantedChild)
{
    _ASSERTE(m_device == nullptr);
    _ASSERTE(device != nullptr);

    m_device = device;
    device->AddRef();

    // the ids of the levels above were read a moment ago; read from another connection they mean nothing
    CWpdObjects objects(device, parent != nullptr ? parent->GetEpoch() : 0);
    if (FAILED(objects.OpenResult()))
    {
        return objects.OpenResult();
    }

    std::function<bool(const CWpdObjectInfo&)> enough;
    if (wantedChild != nullptr)
    {
        WCHAR* wide = SplU8ToWAlloc(wantedChild);
        if (wide == nullptr)
        {
            return E_OUTOFMEMORY;
        }
        std::wstring name = wide;
        free(wide);
        bool storages = CWpdType::IsStorage();
        enough = [name, storages](const CWpdObjectInfo& info)
        {
            return (!storages || info.IsStorage) &&
                   SalWpdNameEqual((info.Name.empty() ? info.Id : info.Name).c_str(), name.c_str());
        };
    }

    HRESULT hr = objects.List(parent != nullptr ? parent->GetInfo().Id : std::wstring(WPD_DEVICE_OBJECT_ID), m_objects, enough);
    if (SUCCEEDED(hr))
    {
        m_epoch = objects.Epoch();
        m_hold.reset(new CWpdHold(objects.Lane()));
    }
    return hr;
}

HRESULT WINAPI CWpdBaseContentEnumerator::MoveNext()
{
    ReleaseCurrent();

    while (m_next < m_objects.size())
    {
        const CWpdObjectInfo& info = m_objects[m_next++];
        if (!ShouldSkip(info))
        {
            m_current = CreateItem(m_device, info, m_epoch);
            return S_OK;
        }
    }

    return S_FALSE;
}

CFxItem* WINAPI CWpdBaseContentEnumerator::GetCurrent() const
{
    _ASSERTE(m_current != nullptr);
    m_current->AddRef();
    return m_current;
}

void WINAPI CWpdBaseContentEnumerator::Reset()
{
    ReleaseCurrent();
    m_next = 0;
}

////////////////////////////////////////////////////////////////////////////////
// CWpdStorageEnumerator

CWpdStorageEnumerator::CWpdStorageEnumerator()
    : CWpdBaseContentEnumerator(WPDFS_LEVEL_STORAGE)
{
}

CWpdPluginDataInterface* WINAPI CWpdStorageEnumerator::CreatePluginData(CFxPluginFSInterface& owner)
{
    return new CWpdStoragePluginDataInterface(owner);
}

bool WINAPI CWpdStorageEnumerator::ShouldSkip(const CWpdObjectInfo& info) const
{
    return !info.IsStorage;
}

CWpdBaseContentItem* WINAPI CWpdStorageEnumerator::CreateItem(CWpdDevice* device, const CWpdObjectInfo& info, ULONG epoch)
{
    return new CWpdStorageItem(device, info, epoch);
}

DWORD WINAPI CWpdStorageEnumerator::GetValidData() const
{
    // We do not have any extra data but the name for the storage items.
    return VALID_DATA_NONE;
}

////////////////////////////////////////////////////////////////////////////////
// CWpdContentEnumerator

CWpdContentEnumerator::CWpdContentEnumerator()
    : CWpdBaseContentEnumerator(WPDFS_LEVEL_CONTENT)
{
    ::GetSystemTimeAsFileTime(&m_now);
}

CWpdPluginDataInterface* WINAPI CWpdContentEnumerator::CreatePluginData(CFxPluginFSInterface& owner)
{
    return new CWpdContentPluginDataInterface(owner);
}

bool WINAPI CWpdContentEnumerator::ShouldSkip(const CWpdObjectInfo& info) const
{
    return false;
}

CWpdBaseContentItem* WINAPI CWpdContentEnumerator::CreateItem(CWpdDevice* device, const CWpdObjectInfo& info, ULONG epoch)
{
    return new CWpdContentItem(device, info, epoch, m_now);
}

DWORD WINAPI CWpdContentEnumerator::GetValidData() const
{
    DWORD mask = __super::GetValidData();
    ////mask |= VALID_DATA_PL_SIZE;
    mask |= VALID_DATA_SIZE | VALID_DATA_DATE | VALID_DATA_TIME;
    return mask;
}

////////////////////////////////////////////////////////////////////////////////
// CWpdBaseContentPluginDataInterface

CWpdBaseContentPluginDataInterface::CWpdBaseContentPluginDataInterface(
    CFxPluginFSInterface& owner,
    WPDFS_LEVEL level) : CWpdPluginDataInterface(owner, level)
{
}

////////////////////////////////////////////////////////////////////////////////
// CWpdStoragePluginDataInterface

CWpdStoragePluginDataInterface::CWpdStoragePluginDataInterface(CFxPluginFSInterface& owner)
    : CWpdBaseContentPluginDataInterface(owner, WPDFS_LEVEL_STORAGE)
{
}

HIMAGELIST WINAPI CWpdStoragePluginDataInterface::GetSimplePluginIcons(int iconSize)
{
    return g_oDeviceIcons.GetSimpleDeviceIcons(iconSize);
}

////////////////////////////////////////////////////////////////////////////////
// CWpdContentPluginDataInterface

CWpdContentPluginDataInterface::CWpdContentPluginDataInterface(CFxPluginFSInterface& owner)
    : CWpdBaseContentPluginDataInterface(owner, WPDFS_LEVEL_CONTENT),
      m_previews(new CWpdPreviews)
{
}

CWpdContentPluginDataInterface::~CWpdContentPluginDataInterface()
{
}

BOOL WINAPI CWpdContentPluginDataInterface::CanHaveThumbnail(const CFileData* file)
{
    return file->PluginData != 0 && SalWpdMayHavePreview(file->Name);
}

BOOL WINAPI CWpdContentPluginDataInterface::LoadThumbnail(const CFileData* file, int thumbWidth, int thumbHeight,
                                                          CSalamanderThumbnailMakerAbstract* thumbMaker)
{
    auto* item = static_cast<CWpdBaseContentItem*>(reinterpret_cast<CFxItem*>(file->PluginData));
    return m_previews->Load(item, thumbMaker);
}

int WINAPI CWpdContentPluginDataInterface::GetIconsType() const
{
    return pitFromRegistry;
}

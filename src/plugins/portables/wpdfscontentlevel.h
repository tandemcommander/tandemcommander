// SPDX-FileCopyrightText: 2023 Open Salamander Authors
// SPDX-License-Identifier: GPL-2.0-or-later

/*
	Windows Portable Devices Plugin for Open Salamander
	
	Copyright (c) 2015 Milan Kase <manison@manison.cz>
	Copyright (c) 2015 Open Salamander Authors
	
	wpdfscontentlevel.h
	Content level enumerator.
*/

#pragma once

#include "device.h"

/// An object of a device as the panel shows it (feature 562: plain data, read by the device's lane).
class CWpdBaseContentItem : public CWpdItem
{
private:
    CWpdDevice* m_device;

    CWpdObjectInfo m_info;

    ULONG m_epoch;

    CFxString m_strName;

protected:
    CWpdBaseContentItem(WPDFS_LEVEL level, CWpdDevice* device, const CWpdObjectInfo& info, ULONG epoch);

public:
    virtual ~CWpdBaseContentItem();

    CWpdDevice* WINAPI GetDeviceNoAddRef()
    {
        return m_device;
    }

    const CWpdObjectInfo& GetInfo() const
    {
        return m_info;
    }

    /// The connection the object id is valid in.
    ULONG GetEpoch() const
    {
        return m_epoch;
    }

    /* CFxItem Overrides */

    virtual void WINAPI GetName(CFxString& name) override;

    virtual DWORD WINAPI GetAttributes() override;
};

class CWpdStorageItem final : public CWpdBaseContentItem
{
public:
    CWpdStorageItem(CWpdDevice* device, const CWpdObjectInfo& info, ULONG epoch);

    /* CFxItem Overrides */

    virtual int WINAPI GetSimpleIconIndex() override;
};

class CWpdContentItem final : public CWpdBaseContentItem
{
private:
    FILETIME m_lastWrite;

public:
    CWpdContentItem(CWpdDevice* device, const CWpdObjectInfo& info, ULONG epoch, FILETIME now);

    /* CFxItem Overrides */

    virtual HRESULT WINAPI GetSize(ULONGLONG& size) override;

    virtual HRESULT WINAPI GetLastWriteTime(FILETIME& time) override;
};

/// Holds the whole listing of one folder: Initialize reads it (and waits for the device), nothing
/// afterwards asks the device.
class CWpdBaseContentEnumerator : public CWpdEnumerator
{
private:
    CWpdDevice* m_device;

    /// While the panel shows the objects, their connection stays open.
    std::unique_ptr<CWpdHold> m_hold;

    ULONG m_epoch;

    std::vector<CWpdObjectInfo> m_objects;

    /// 0 = before the first one.
    size_t m_next;

    CWpdBaseContentItem* m_current;

    void WINAPI ReleaseCurrent(void)
    {
        if (m_current != nullptr)
        {
            m_current->Release();
            m_current = nullptr;
        }
    }

protected:
    CWpdBaseContentEnumerator(WPDFS_LEVEL level);

    virtual bool WINAPI ShouldSkip(const CWpdObjectInfo& info) const = 0;

    virtual CWpdBaseContentItem* WINAPI CreateItem(CWpdDevice* device, const CWpdObjectInfo& info, ULONG epoch) = 0;

    virtual void WINAPI FinalRelease() override;

public:
    /// \param parent NULL = the device itself; else the item of the folder.
    /// \param wantedChild Name of the only child asked for: the listing may end with it and then must
    ///        not be shown. NULL = the whole folder.
    HRESULT WINAPI Initialize(CWpdDevice* device, CWpdBaseContentItem* parent, PCTSTR wantedChild);

    /* CFxEnumerator Overrides */

    virtual HRESULT WINAPI MoveNext() override;

    virtual void WINAPI Reset() override;

    virtual CFxItem* WINAPI GetCurrent() const override;
};

class CWpdStorageEnumerator final : public CWpdBaseContentEnumerator
{
protected:
    virtual bool WINAPI ShouldSkip(const CWpdObjectInfo& info) const override;

    virtual CWpdBaseContentItem* WINAPI CreateItem(CWpdDevice* device, const CWpdObjectInfo& info, ULONG epoch) override;

public:
    CWpdStorageEnumerator();

    /* CFxEnumerator Overrides */

    virtual DWORD WINAPI GetValidData() const override;

    /* CWpdEnumerator Overrides */

    virtual CWpdPluginDataInterface* WINAPI CreatePluginData(CFxPluginFSInterface& owner) override;
};

class CWpdContentEnumerator final : public CWpdBaseContentEnumerator
{
private:
    FILETIME m_now;

protected:
    virtual bool WINAPI ShouldSkip(const CWpdObjectInfo& info) const override;

    virtual CWpdBaseContentItem* WINAPI CreateItem(CWpdDevice* device, const CWpdObjectInfo& info, ULONG epoch) override;

public:
    CWpdContentEnumerator();

    /* CFxEnumerator Overrides */

    virtual DWORD WINAPI GetValidData() const override;

    /* CWpdEnumerator Overrides */

    virtual CWpdPluginDataInterface* WINAPI CreatePluginData(CFxPluginFSInterface& owner) override;
};

class CWpdBaseContentPluginDataInterface : public CWpdPluginDataInterface
{
protected:
    CWpdBaseContentPluginDataInterface(CFxPluginFSInterface& owner, WPDFS_LEVEL level);
};

class CWpdStoragePluginDataInterface final : public CWpdBaseContentPluginDataInterface
{
public:
    CWpdStoragePluginDataInterface(CFxPluginFSInterface& owner);

    /* CPluginDataInterfaceAbstract Overrides */

    virtual HIMAGELIST WINAPI GetSimplePluginIcons(int iconSize) override;
};

class CWpdPreviews;

class CWpdContentPluginDataInterface final : public CWpdBaseContentPluginDataInterface
{
private:
    std::unique_ptr<CWpdPreviews> m_previews;

public:
    CWpdContentPluginDataInterface(CFxPluginFSInterface& owner);

    virtual ~CWpdContentPluginDataInterface();

    /* CFxPluginDataInterface Overrides */

    virtual int WINAPI GetIconsType() const override;

    /* CPluginDataInterfaceAbstract Overrides */

    // feature 562 (interface 114)
    virtual BOOL WINAPI CanHaveThumbnail(const CFileData* file) override;

    virtual BOOL WINAPI LoadThumbnail(const CFileData* file, int thumbWidth, int thumbHeight,
                                      CSalamanderThumbnailMakerAbstract* thumbMaker) override;
};

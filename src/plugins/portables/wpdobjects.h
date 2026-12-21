// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

/*
	Windows Portable Devices Plugin

	wpdobjects.h
	Feature 433: the WPD primitives the file operations are built on - list a
	folder, read a file, write a file, create a folder, delete one object,
	rename one object. Objects are addressed by the driver's object id (a
	rename keeps it); names are wide (UTF-16) here and UTF-8 only at the
	plug-in interface.
*/

#pragma once

#include "device.h"

struct CWpdObjectInfo
{
    std::wstring Id;
    std::wstring Name;
    bool IsFolder = false;
    bool IsStorage = false; // a functional object of the storage category (the level below a device)
    bool HasSize = false;
    ULONGLONG Size = 0;
    bool HasTime = false;
    FILETIME LastWrite = {0, 0}; // UTC
    DWORD Attributes = 0;        // FILE_ATTRIBUTE_HIDDEN / SYSTEM / DIRECTORY as the panel shows them
};

// An opened device for the length of one operation (AddRef + Open, Close + Release).
class CWpdObjects
{
private:
    CWpdDevice* m_device;
    HRESULT m_openHr;
    ATL::CComPtr<IPortableDeviceResources> m_resources;
    ATL::CComPtr<IPortableDeviceKeyCollection> m_keys;
    int m_massStorage = -1; // IsMassStorage: -1 not asked yet

    HRESULT InfoFromValues(const WCHAR* id, IPortableDeviceValues* values, CWpdObjectInfo& info);

public:
    explicit CWpdObjects(CWpdDevice* device);
    ~CWpdObjects();

    CWpdObjects(const CWpdObjects&) = delete;
    CWpdObjects& operator=(const CWpdObjects&) = delete;

    HRESULT OpenResult() const { return m_openHr; }
    CWpdDevice* Device() const { return m_device; }

    // a mass-storage device (WPD_DEVICE_PROTOCOL "MSC..."): Windows also shows its files on a drive
    // letter, so a disk file may be the device file itself (review 2 of feature 433); true also when
    // the protocol cannot be read (not everything known = treated as the risky kind)
    bool IsMassStorage();

    // the children of 'parentId' (all of them, or a failure - never a part presented as the whole)
    HRESULT List(const std::wstring& parentId, std::vector<CWpdObjectInfo>& out);

    HRESULT GetInfo(const std::wstring& id, CWpdObjectInfo& info);

    // a child of 'parentId' named 'name' (SalWpdNameEqual); S_OK found, S_FALSE none, else the error
    HRESULT Find(const std::wstring& parentId, const std::wstring& name, CWpdObjectInfo& found);

    HRESULT CreateFolder(const std::wstring& parentId, const std::wstring& name, std::wstring& newId);

    // the content of a file object
    HRESULT OpenRead(const std::wstring& id, IStream** stream, DWORD* optimalChunk);

    // a new file object; the data go into 'stream' (exactly 'size' bytes), then Commit
    HRESULT CreateObjectFile(const std::wstring& parentId, const std::wstring& name, ULONGLONG size,
                             IStream** stream, DWORD* optimalChunk);
    HRESULT Commit(IStream* stream, std::wstring& newId);

    // one object, never recursive (a folder must be empty)
    HRESULT DeleteOne(const std::wstring& id);

    HRESULT Rename(const std::wstring& id, const std::wstring& newName);
};

// The text of an HRESULT for a message (UTF-8; the system's text when it has one, else the number).
std::string WpdErrorTextU8(HRESULT hr);

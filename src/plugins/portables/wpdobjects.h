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
	Feature 562: every primitive runs in the lane of the device (wpdsession.h);
	the main thread, the only one that uses this class, waits for it.
*/

#pragma once

#include "device.h"
#include "wpdsession.h"

// An opened device for the length of one operation.
class CWpdObjects
{
private:
    CWpdDevice* m_device;
    CWpdLanePtr m_lane;
    std::unique_ptr<CWpdHold> m_hold; // the connection stays while the user answers a question
    HRESULT m_openHr;
    ULONG m_epoch;
    bool m_left = false;      // a request was left behind: this operation asks for nothing more
    bool m_finishing = false; // see CFinish
    int m_massStorage = -1;   // IsMassStorage: -1 not asked yet
    std::shared_ptr<std::vector<BYTE>> m_buf;
    ULONG m_stream = 0;

    HRESULT Call(std::function<HRESULT(CWpdLink&)> work, bool changes);
    HRESULT TakeStream(HRESULT hr, const std::shared_ptr<struct CWpdStreamInfo>& info);

public:
    // 'epoch' = the connection the caller's object ids come from (0 = it has none); another one now:
    // OpenResult is WPD_E_RECONNECTED
    explicit CWpdObjects(CWpdDevice* device, ULONG epoch = 0);
    ~CWpdObjects();

    CWpdObjects(const CWpdObjects&) = delete;
    CWpdObjects& operator=(const CWpdObjects&) = delete;

    HRESULT OpenResult() const { return m_openHr; }
    bool Left() const { return m_left; } // a request never returned, nothing more is sent
    CWpdDevice* Device() const { return m_device; }
    ULONG Epoch() const { return m_epoch; }
    const CWpdLanePtr& Lane() const { return m_lane; }

    // While it lives, Cancel does not end the requests that only read: the steps that bring a replaced or
    // moved file into its final state are done to the end (a device that does not answer is still left).
    class CFinish
    {
        CWpdObjects& m_obj;
        bool m_was;

    public:
        explicit CFinish(CWpdObjects& obj) : m_obj(obj), m_was(obj.m_finishing) { obj.m_finishing = true; }
        ~CFinish() { m_obj.m_finishing = m_was; }
        CFinish(const CFinish&) = delete;
        CFinish& operator=(const CFinish&) = delete;
    };

    // a mass-storage device (WPD_DEVICE_PROTOCOL "MSC..."): Windows also shows its files on a drive
    // letter, so a disk file may be the device file itself (review 2 of feature 433); true also when
    // the protocol cannot be read (not everything known = treated as the risky kind)
    bool IsMassStorage();

    // the children of 'parentId' (all of them, or a failure - never a part presented as the whole);
    // 'enough': see CWpdLink::List - it runs in the lane, so it holds copies only
    HRESULT List(const std::wstring& parentId, std::vector<CWpdObjectInfo>& out,
                 const std::function<bool(const CWpdObjectInfo&)>& enough = nullptr);

    HRESULT GetInfo(const std::wstring& id, CWpdObjectInfo& info);

    // a child of 'parentId' named 'name' (SalWpdNameEqual); S_OK found, S_FALSE none, else the error
    HRESULT Find(const std::wstring& parentId, const std::wstring& name, CWpdObjectInfo& found);

    HRESULT CreateFolder(const std::wstring& parentId, const std::wstring& name, std::wstring& newId);

    // The content of a file object; one stream at a time. Read: the data are in Data(), 'got' 0 = the end.
    HRESULT OpenRead(const std::wstring& id);
    HRESULT Read(ULONG& got);

    // a new file object: fill Data() with up to ChunkSize() bytes, Write them ('size' bytes together), then
    // Commit; CloseStream without it discards the data
    HRESULT CreateObjectFile(const std::wstring& parentId, const std::wstring& name, ULONGLONG size);
    HRESULT Write(ULONG size);
    HRESULT Commit(std::wstring& newId);

    BYTE* Data() const { return m_buf->data(); }
    ULONG ChunkSize() const { return (ULONG)m_buf->size(); }
    void CloseStream();

    // one object, never recursive (a folder must be empty)
    HRESULT DeleteOne(const std::wstring& id);

    HRESULT Rename(const std::wstring& id, const std::wstring& newName);
};

// The text of an HRESULT for a message (UTF-8; the system's text when it has one, else the number).
std::string WpdErrorTextU8(HRESULT hr);

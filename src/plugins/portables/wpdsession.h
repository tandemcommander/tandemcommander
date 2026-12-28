// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

/*
	Windows Portable Devices Plugin

	wpdsession.h
	Feature 562: no request to a device in a thread that must answer the user.

	A device may be slow (one request per object, thousands of objects) and its
	driver may not return at all (a locked phone, an unplugged cable). So every
	request runs in a "lane": a worker thread with a connection of its own. The
	device's COM objects are created, used and released only there; what goes
	between the threads is plain data owned by a CWpdJob.

	- wlMain: listing and the file operations; wlPreview: previews and the icon
	  of a device, so a slow preview never holds up the panel; wlManager: the
	  list of devices.
	- The main thread waits with WpdRunJob: its windows are painted, after half
	  a second there is a wait window with Cancel. A cancelled request that does
	  not end is left behind with its thread: nobody ends the thread, it ends
	  when the driver returns, and only then touches its own data. The next
	  request gets a new lane.
	- The thread that reads icons waits with WpdRunJobPolled.
	- A lane without work ends by itself after 10 seconds (the device can be
	  removed safely); a panel that shows the device keeps it (CWpdHold), as the
	  plug-in always did, because the object ids belong to the connection.

	Code that runs in a lane calls nothing of the program (SalamanderGeneral,
	call-stack messages) and no window.
*/

#pragma once

#include "fx_errcodes.h"

// the device (its driver) did not answer and the request was left
#define WPD_E_NOANSWER MAKE_HRESULT(SEVERITY_ERROR, FACILITY_ITF, 0x0A01)
// the connection the object ids were read from is gone; the same id can now be another file
#define WPD_E_RECONNECTED MAKE_HRESULT(SEVERITY_ERROR, FACILITY_ITF, 0x0A02)
// as WPD_E_NOANSWER, for a request that changes the device: it was sent, so it may have been done
#define WPD_E_MAYBEDONE MAKE_HRESULT(SEVERITY_ERROR, FACILITY_ITF, 0x0A03)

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
    bool HasCreated = false;     // shown when the device gives no time of the last change
    FILETIME Created = {0, 0};
    DWORD Attributes = 0; // FILE_ATTRIBUTE_HIDDEN / SYSTEM / DIRECTORY as the panel shows them
};

// what WPD says about a device itself
struct CWpdDeviceInfo
{
    std::wstring PnpId;
    std::wstring FriendlyName; // of the device manager; empty = it has none
    std::wstring Name, Manufacturer, Model, OwnFriendlyName;
    ULONG Type = static_cast<ULONG>(-1);
    bool Hidden = false;
};

class CWpdLane;
class CWpdLink;

// one request (or a few that belong together); shared by the thread that asks and the lane
class CWpdJob
{
public:
    std::function<HRESULT(CWpdLink&)> Work;
    HANDLE Done;             // set when Hr is valid
    HRESULT Hr = E_PENDING;  // valid after Done
    volatile LONG64 Started = 0; // GetTickCount64 when the lane began with it
    volatile LONG Stop = 0;  // the one who asked does not wait any more: end between two requests
    volatile LONG Count = 0; // objects read so far

    explicit CWpdJob(std::function<HRESULT(CWpdLink&)> work);
    ~CWpdJob();
    CWpdJob(const CWpdJob&) = delete;
    CWpdJob& operator=(const CWpdJob&) = delete;
};
typedef std::shared_ptr<CWpdJob> CWpdJobPtr;

// The connection; lives in the thread of its lane only.
class CWpdLink
{
private:
    CWpdLane& m_lane;
    std::map<ULONG, ATL::CComPtr<IStream>> m_streams;
    ULONG m_nextStream = 1;
    ATL::CComPtr<IPortableDevice> m_device;
    ATL::CComPtr<IPortableDeviceContent> m_content;
    ATL::CComPtr<IPortableDeviceProperties> m_properties;
    ATL::CComPtr<IPortableDeviceResources> m_resources;
    ATL::CComPtr<IPortableDeviceKeyCollection> m_keys;
    ATL::CComPtr<IPortableDevicePropertiesBulk> m_bulk;
    bool m_noBulk = false;
    ULONG m_epoch = 0;
    ULONGLONG m_lastOk = 0;

    HRESULT Resources(IPortableDeviceResources** resources);
    HRESULT DescribeInBulk(const std::vector<std::wstring>& ids, std::map<std::wstring, CWpdObjectInfo>& found);
    HRESULT ReadResource(const std::wstring& id, REFPROPERTYKEY key, size_t maxBytes, std::vector<BYTE>& data);

public:
    CWpdJob* Job = nullptr; // the running one

    explicit CWpdLink(CWpdLane& lane) : m_lane(lane) {}
    ~CWpdLink() { Close(); }
    CWpdLink(const CWpdLink&) = delete;
    CWpdLink& operator=(const CWpdLink&) = delete;

    bool Stopped() const { return Job != nullptr && Job->Stop != 0; }

    // Opens the device, or checks that the connection still works and opens a new one when it does not.
    HRESULT Open(DWORD access = GENERIC_READ | GENERIC_WRITE);
    void Close();
    bool IsOpen() const { return m_device != nullptr; }
    ULONG Epoch() const { return m_epoch; } // every opened connection has its own number; 0 = none

    HRESULT DeviceInfo(CWpdDeviceInfo& info); // all but PnpId and FriendlyName
    HRESULT DeviceProtocol(std::wstring& protocol);
    HRESULT DeviceIcon(std::vector<BYTE>& data);

    HRESULT GetInfo(const std::wstring& id, CWpdObjectInfo& info);
    // All children, or a failure - never a part presented as the whole. 'enough' (or empty): the listing may
    // end with a child it says yes to (a folder on the way to another one, never shown).
    HRESULT List(const std::wstring& parentId, std::vector<CWpdObjectInfo>& out,
                 const std::function<bool(const CWpdObjectInfo&)>& enough);
    HRESULT CreateFolder(const std::wstring& parentId, const std::wstring& name, std::wstring& newId);
    HRESULT DeleteOne(const std::wstring& id);
    HRESULT Rename(const std::wstring& id, const std::wstring& newName);
    HRESULT Preview(const std::wstring& id, std::vector<BYTE>& data); // the ready thumbnail only, never the content

    HRESULT OpenRead(const std::wstring& id, ULONG& stream, DWORD& optimal);
    HRESULT CreateObjectFile(const std::wstring& parentId, const std::wstring& name, ULONGLONG size, ULONG& stream, DWORD& optimal);
    HRESULT Read(ULONG stream, BYTE* buf, ULONG size, ULONG& got);
    HRESULT Write(ULONG stream, const BYTE* buf, ULONG size, ULONG& written);
    HRESULT Commit(ULONG stream, std::wstring& newId);
    void CloseStream(ULONG stream);
};

enum CWpdLaneKind
{
    wlMain,
    wlPreview,
    wlManager,
};

typedef std::shared_ptr<CWpdLane> CWpdLanePtr;

// The lane of a device ('pnpId' is empty for wlManager); NULL when it cannot be made: no thread, or too many
// requests the drivers never returned from.
CWpdLanePtr WpdGetLane(const std::wstring& pnpId, CWpdLaneKind kind);

// false: the lane was left or has ended
bool WpdLaneUsable(const CWpdLanePtr& lane);

// nothing more is asked in this connection; it is closed as soon as its driver returns
void WpdLeaveLane(const CWpdLanePtr& lane);

// Keeps the lane's connection while a panel shows what was read from it.
class CWpdHold
{
private:
    CWpdLanePtr m_lane;

public:
    explicit CWpdHold(const CWpdLanePtr& lane);
    ~CWpdHold();
    CWpdHold(const CWpdHold&) = delete;
    CWpdHold& operator=(const CWpdHold&) = delete;
};

// The main thread waits for the device: the wait window with Cancel (after half a second), Esc. One object
// covers one thing the user asked for; an object made inside another one only changes the text.
class CWpdWait
{
private:
    static CWpdWait* s_top;
    CWpdWait* m_outer;
    std::string m_text; // UTF-8
    bool m_pressed = false;
    bool m_closed = false; // the window is gone already
    bool m_escHeld;
    bool m_active;

    void Poll();
    void Close();
    void Reopen();
    void ShowText(const std::string& text);

    friend HRESULT WpdWaitForJobs(std::vector<std::pair<CWpdLanePtr, CWpdJobPtr>>& jobs, bool changes, DWORD limit);

public:
    explicit CWpdWait(const std::string& text);
    ~CWpdWait();
    CWpdWait(const CWpdWait&) = delete;
    CWpdWait& operator=(const CWpdWait&) = delete;

    void SetText(const std::string& text);
    bool Pressed(); // Cancel or Esc; stays true
};

// Runs the job and waits for it in the main thread. 'changes' = the job changes something on the device
// (salwpdrules.h, SalWpdWaitStep). FX_E_CANCELLED: the user cancelled a job that only reads.
// WPD_E_NOANSWER: the job was left, or no lane could be had.
HRESULT WpdRunJob(const CWpdLanePtr& lane, const CWpdJobPtr& job, bool changes);

// The same for jobs in several lanes at once, all only reading; jobs not done within 'limit' ms (0 = no limit)
// are left. S_OK or FX_E_CANCELLED; each job has its own Hr, a left one (it is not ours any more) or one
// without a lane becomes an empty pointer.
HRESULT WpdRunJobs(std::vector<std::pair<CWpdLanePtr, CWpdJobPtr>>& jobs, DWORD limit);

// For the thread that reads icons: no window. 'stop' is asked about 50 times a second; when it says yes the
// job is left in its lane (E_ABORT). A lane whose request takes longer than 'limit' ms is left: WPD_E_NOANSWER;
// so ends a job that waited as long for the job of the other panel.
HRESULT WpdRunJobPolled(const CWpdLanePtr& lane, const CWpdJobPtr& job, const std::function<bool()>& stop, DWORD limit);

// The plug-in is being unloaded: idle lanes end. A thread that waits for a driver keeps the module loaded.
// false = a thread still waits for its driver: this module stays loaded until the process ends.
bool WpdStopLanes();

// The devices the manager knows, 'info' filled as far as each of them answered; main thread, wait window.
HRESULT WpdReadDevices(std::vector<CWpdDeviceInfo>& devices);

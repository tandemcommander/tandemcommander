// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

/*
	Windows Portable Devices Plugin

	wpdfake.h
	Feature 433: a simulated portable device for the Debug build only
	(specs/433-portables-file-ops/contracts/fake-device.md). The build machine
	has no phone; the hidden-desktop probe drives the file operations through
	this device. Switched on by the environment variable TC_WPD_FAKE_DEVICE
	(a folder that stands for the device's storage). The Release build has
	none of it.
*/

#pragma once

#ifdef _DEBUG

// TRUE when TC_WPD_FAKE_DEVICE is set at all: then no real device is listed or opened (feature 562)
bool WpdFakeWanted();

// the PnP id of the simulated device when TC_WPD_FAKE_DEVICE names an existing folder, else NULL
// (allocated with CoTaskMemAlloc - the device list frees it)
PWSTR WpdFakeAllocPnpId();

bool WpdFakeIsFakeId(PCWSTR pnpId);

HRESULT WpdFakeOpenDevice(IPortableDevice** device);

#endif // _DEBUG

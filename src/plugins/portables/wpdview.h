// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

/*
	Windows Portable Devices Plugin

	wpdview.h
	Feature 562: F3 and Enter on a file of a device. The whole file is copied to
	the program's disk cache (wait window with Cancel), the copy is opened. The
	copy is for reading only: nothing written into it ever goes back to the
	device (the maintainer's decision).
*/

#pragma once

#include "wpdops.h"

// F3: the viewer the user has for the file's type
void WpdViewFile(HWND parent, CSalamanderForViewFileOnFSAbstract* salamander, const CWpdSelItem& item, const std::string& displayDir);

// Enter, double-click: the program Windows has for the file's type
void WpdOpenFile(HWND parent, const CWpdSelItem& item, const std::string& displayDir);

// the plug-in is being unloaded: the copies may be deleted
void WpdReleaseCopies(const char* fsName);

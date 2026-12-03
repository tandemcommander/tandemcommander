// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

// feature 449 (plug-in interface 111): the queue of plug-in requests run by the main loop's idle
// part (plugreq111.cpp)

#pragma once

// copies and queues a request (CSalPlugReq111Kind, salplugreq111.h); any thread; FALSE = refused
BOOL PluginReq111Add(int kind, const WCHAR* first, const WCHAR* second);
BOOL PluginReq111Pending(); // any thread
void PluginReq111RunOne();  // main thread, idle part of the main loop only

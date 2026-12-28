// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

/*
	Windows Portable Devices Plugin

	wpdthumb.h
	Feature 562: thumbnails of the files of a device in the view Thumbnails. Only
	the preview the device has ready is read, never the file itself (decision of
	the maintainer): a file without one shows the icon of its type.
*/

#pragma once

#include "wpdfscontentlevel.h"

// The previews of one listing; used only by the thread that reads icons. The requests run in a lane of
// their own, so a slow or hanging preview never holds up the panel.
class CWpdPreviews
{
private:
    CWpdLanePtr m_lane;
    bool m_off = false;       // no more requests for this listing: the device is gone or does not answer
    ULONG m_checkedEpoch = 0; // the connection in which the ids of the listing were found to mean the same files

public:
    // TRUE = the picture was handed to 'thumbMaker'
    BOOL Load(CWpdBaseContentItem* item, CSalamanderThumbnailMakerAbstract* thumbMaker);
};

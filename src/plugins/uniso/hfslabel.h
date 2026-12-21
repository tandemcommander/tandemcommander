// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

//*****************************************************************************
//
// hfslabel.h (feature 522)
//
// When the HFS+ part of a hybrid image gets the volume name as its label
// ("\HFS (<name>)", udfiso.cpp). The label is a folder of the listing: every
// entry of the part lies under it, and the listing's limit of a folder part
// (SAL_LISTING_PATH_MAX_BYTES, feature 222) is shared by the label and the
// entries' own folders. Before 522 the name was converted into a 128-byte buffer:
// a name of more than 127 bytes failed the conversion and the part was "\HFS".
// The label keeps that budget - a longer name is refused whole (the part is
// "\HFS", as when there is no name), never cut, and never takes room the
// entries had before (review of 522: a 200-byte label would leave 50 bytes for
// all folders of the part, and entries listed before would be left out).
// Header-only, so saltests checks it.
//
//*****************************************************************************

#include <stddef.h>

#include "../../common/sallistingname.h"

// the longest volume name (WTF-8 bytes) used as the label - the budget the 128-byte buffer gave
#define HFS_LABEL_MAX_U8 127

// 'pathLen': the folder part before the label; 'nameLen': the volume name in bytes; 'partLen': the
// label folder ("\HFS (<name>)" after MakeSafeName) in bytes
inline bool HfsLabelAccepted(size_t pathLen, size_t nameLen, size_t partLen)
{
    return nameLen <= HFS_LABEL_MAX_U8 && pathLen + partLen <= SAL_LISTING_PATH_MAX_BYTES;
}

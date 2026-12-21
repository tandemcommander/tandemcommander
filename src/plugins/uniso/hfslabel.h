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
// entries' own folders.
//
// Before 522 the name was converted into a 128-byte buffer: a name of more than
// 127 bytes failed, the root record stayed an entry (bSkipRootParent FALSE) and
// the part was listed as "\HFS\<name>\..." - the volume name as a folder, the
// same room as the label takes ("\HFS (<name>)" is two bytes longer). Now the
// whole name is read; it is the label when the folder part it makes fits the
// listing's limit, and otherwise the part goes back to "\HFS" with the root
// listed as a folder, as before (the listing's own rule then decides about it)
// - the name is never cut and never dropped (review of 522, round 2).
// Header-only, so saltests checks it.
//
//*****************************************************************************

#include <stddef.h>

#include "../../common/sallistingname.h"

// 'pathLen': the folder part before the label; 'partLen': the label folder ("\HFS (<name>)" after
// MakeSafeName) in bytes
inline bool HfsLabelAccepted(size_t pathLen, size_t partLen)
{
    return pathLen + partLen <= SAL_LISTING_PATH_MAX_BYTES;
}

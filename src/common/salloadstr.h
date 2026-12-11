// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

//*****************************************************************************
//
// salloadstr.h (feature 464)
//
// The string loaders (LoadStr in the core, the copies in plug-ins) keep a ring
// buffer and call LoadStringA into its rest. When the string may not have fit,
// they load it again at the start of the buffer.
//
// The old test was "the string filled the rest exactly" (remaining == size + 1).
// That holds for a single-byte code page only: under UTF-8 (65001) or a DBCS
// code page LoadStringA stops before a multi-byte character that does not fit
// (measured), so up to 3 bytes of the rest stay unused and the cut string was
// returned. A string is now loaded again whenever fewer than 4 bytes (the
// longest UTF-8 sequence) of the rest stay unused - at worst an extra load of a
// whole string.
//
// Header-only and pure (core and plug-ins): saltests.
//
//*****************************************************************************

// 'remaining' = bytes offered to LoadStringA (terminator included), 'size' = its
// return value (bytes without the terminator), 'notAtStart' = the call did not
// start at the beginning of the ring buffer (only then can a reload help)
inline bool SalLoadStrMayBeCut(int remaining, int size, bool notAtStart)
{
    return notAtStart && size > 0 && remaining - (size + 1) < 4;
}

// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

//****************************************************************************
//
// saldirstreams.h (feature 539)
//
// A folder is copied or moved into an existing folder: what happens with one alternate data stream of
// the source folder. The streams were left out without a word and a move then deleted the source with
// them. A stream the target has too is treated as a file that exists: the same settings and the same
// answers "All" / "Skip All" decide. Pure rule, no window: checked by saltests.

#pragma once

enum CSalDirStreamStep
{
    sdssAdd,      // the target has no stream of that name: copy it
    sdssLeave,    // the target has it with the same data: nothing to do
    sdssReplace,  // write the source's data over the target's
    sdssKeepBoth, // the target keeps its data; the source folder must not be deleted, it holds the other
    sdssAsk,      // the user decides
};

// 'confirm' - the setting "confirm on file overwrite"; 'overwriteOlder' - the option of Copy / Move: a
// stream has no time of its own, so it asks, as for a file whose time cannot be read; 'overwriteAll' /
// 'skipAll' - an earlier answer. The order is that of an existing file in the worker.
inline CSalDirStreamStep SalDirStreamDecide(bool targetHasIt, bool sameData, bool overwriteAll, bool confirm,
                                            bool overwriteOlder, bool skipAll)
{
    if (!targetHasIt)
        return sdssAdd;
    if (sameData)
        return sdssLeave;
    if (overwriteAll || !confirm && !overwriteOlder)
        return sdssReplace;
    return skipAll ? sdssKeepBoth : sdssAsk;
}

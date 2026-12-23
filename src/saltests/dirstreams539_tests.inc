// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

// feature 539: the streams of a folder that is merged into an existing one.

#include "../common/saldirstreams.h"

static void RunTests539()
{
    for (int i = 0; i < 64; i++)
    {
        bool has = (i & 1) != 0, same = (i & 2) != 0, all = (i & 4) != 0, confirm = (i & 8) != 0, older = (i & 16) != 0,
             skip = (i & 32) != 0;
        CSalDirStreamStep step = SalDirStreamDecide(has, same, all, confirm, older, skip);
        // what the target lacks always gets there, whatever the settings and earlier answers
        CHECK((step == sdssAdd) == !has);
        // the same data is never a question
        CHECK((step == sdssLeave) == (has && same));
        // other data of the target is replaced only with the user's "All" or with the questions turned off
        CHECK((step == sdssReplace) == (has && !same && (all || !confirm && !older)));
        // the rest: a question, unless "Skip All" was answered before
        CHECK((step == sdssKeepBoth) == (has && !same && !all && (confirm || older) && skip));
        CHECK((step == sdssAsk) == (has && !same && !all && (confirm || older) && !skip));
    }
    CHECK(SalDirStreamDecide(true, false, false, true, false, false) == sdssAsk);
    CHECK(SalDirStreamDecide(true, false, false, true, false, true) == sdssKeepBoth);
    CHECK(SalDirStreamDecide(true, false, false, false, true, false) == sdssAsk);
    CHECK(SalDirStreamDecide(true, false, true, true, false, true) == sdssReplace); // "All" is asked first, as for files
}

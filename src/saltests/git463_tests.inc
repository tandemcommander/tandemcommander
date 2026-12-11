// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later
//
// git463_tests.inc - feature 463 (the Git Client's live tab drag): saltests of the drag rules in
// src/common/salgitpage.h (contract specs/463-git-tab-drag-live/contracts/tab-drag.md).
// Included by saltests.cpp after git452_tests.inc (which includes salgitpage.h).

static unsigned GitDrag463Rand(unsigned& seed)
{
    seed = seed * 1103515245u + 12345u;
    return seed >> 16;
}

static void TestGitDragSlot463()
{
    // equal widths: exactly the panel strip's rule (SalTabDragSlot) for every left and every
    // dragged item, the slots reachable being all of them
    {
        bool same = true;
        for (int n = 1; n <= 8 && same; n++)
            for (int w = 60; w <= 240 && same; w += 37)
            {
                int ws[8];
                for (int i = 0; i < n; i++)
                    ws[i] = w;
                for (int from = 0; from < n && same; from++)
                    for (int left = -2 * w; left <= (n + 1) * w && same; left++)
                        if (SalGitDragSlotAt(ws, n, from, n - 1, left) != SalTabDragSlot(n, w, left, from))
                            same = false;
            }
        CHECK(same);
    }
    // a negative control of the comparison: 462's "past the neighbour's middle" differs (the
    // first neighbour gives way at its own width, not at one and a half)
    int w4[4] = {100, 100, 100, 100};
    CHECK(SalGitDragSlotAt(w4, 4, 0, 3, 100) == 1 && SalGitDragSlotAt(w4, 4, 0, 3, 99) == 0);
    CHECK(SalGitDragSlotAt(w4, 4, 3, 3, 200) == 2 && SalGitDragSlotAt(w4, 4, 3, 3, 201) == 3);
    // maxSlot (the page excluded): never past it
    CHECK(SalGitDragSlotAt(w4, 4, 0, 2, 5000) == 2 && SalGitDragLeftMax(w4, 4, 0, 2) == 200);
    CHECK(SalGitDragSlotAt(nullptr, 0, 0, 0, 10) == 0 && SalGitDragSlotAt(w4, 1, 0, 0, 999) == 0);
    CHECK(SalGitDragLeftMax(w4, 1, 0, 0) == 0 && SalGitDragLeftMax(nullptr, 3, 0, 2) == 0);
    // unequal widths (the probe's fixture: 113, 228, 119, 182): alpha (0) dragged right gives way
    // to bravo once its left reaches 228 (its right at bravo's right, 341), to charlie at 347
    int u[4] = {113, 228, 119, 182};
    CHECK(SalGitDragSlotAt(u, 4, 0, 3, 227) == 0 && SalGitDragSlotAt(u, 4, 0, 3, 228) == 1);
    CHECK(SalGitDragSlotAt(u, 4, 0, 3, 346) == 1 && SalGitDragSlotAt(u, 4, 0, 3, 347) == 2);
    CHECK(SalGitDragLeftMax(u, 4, 0, 3) == 228 + 119 + 182);
    // delta (3) dragged left gives way to charlie once its left reaches charlie's left (341)
    CHECK(SalGitDragSlotAt(u, 4, 3, 3, 342) == 3 && SalGitDragSlotAt(u, 4, 3, 3, 341) == 2);
    CHECK(SalGitDragSlotAt(u, 4, 3, 3, 0) == 0 && SalGitDragSlotAt(u, 4, 3, 3, 113) == 1);
    // the dragged item at its own place is in its own slot
    for (int from = 0; from < 4; from++)
        CHECK(SalGitDragSlotAt(u, 4, from, 3, SalGitDragSlotLeft(u, 4, from, from)) == from);
    // property: random widths and page exclusion - over the clamped range of lefts the slot is
    // monotonic, starts at 0, ends at maxSlot, is 'from' at its own left; every slot is reached
    unsigned seed = 463;
    bool ok = true;
    for (int round = 0; round < 400 && ok; round++)
    {
        int n = 1 + (int)(GitDrag463Rand(seed) % 9);
        int ws[9];
        for (int i = 0; i < n; i++)
            ws[i] = 90 + (int)(GitDrag463Rand(seed) % 151);
        int maxSlot = n - 1 - (n > 1 ? (int)(GitDrag463Rand(seed) % 2) : 0);
        int from = (int)(GitDrag463Rand(seed) % (unsigned)(maxSlot + 1));
        int hi = SalGitDragLeftMax(ws, n, from, maxSlot);
        int prev = -1;
        bool seen[9] = {false};
        for (int left = 0; left <= hi && ok; left++)
        {
            int s = SalGitDragSlotAt(ws, n, from, maxSlot, left);
            if (s < 0 || s > maxSlot || s < prev)
                ok = false;
            seen[s >= 0 && s < 9 ? s : 0] = true;
            prev = s;
        }
        if (SalGitDragSlotAt(ws, n, from, maxSlot, 0) != 0 || SalGitDragSlotAt(ws, n, from, maxSlot, hi) != maxSlot)
            ok = false;
        if (SalGitDragSlotAt(ws, n, from, maxSlot, SalGitDragSlotLeft(ws, n, from, from)) != from)
            ok = false;
        for (int s = 0; s <= maxSlot; s++)
            if (!seen[s])
                ok = false;
    }
    CHECK(ok);
}

static void TestGitDragEase463()
{
    // the same curve as the panel strip's
    bool same = true;
    for (int d = 0; d <= 300 && same; d += 50)
        for (int e = -10; e <= 320 && same; e++)
            if (SalGitEaseOut(e, d) != SalTabEaseOut(e, d))
                same = false;
    CHECK(same);
    CHECK(SalGitEaseOut(75, 150) == 875);
    // the glide offset: the start at 0 ms, 0 at and after the end, never past 0, monotonic
    CHECK(SalGitGlideOffset(120, 0, 150) == 120 && SalGitGlideOffset(120, 150, 150) == 0 && SalGitGlideOffset(120, 900, 150) == 0);
    CHECK(SalGitGlideOffset(-120, 0, 150) == -120 && SalGitGlideOffset(-120, 150, 150) == 0);
    CHECK(SalGitGlideOffset(120, 10, 0) == 0); // animation effects off: at the place at once
    bool mono = true;
    for (int e = 1; e <= 160; e++)
    {
        int a = SalGitGlideOffset(200, e - 1, 150), b = SalGitGlideOffset(200, e, 150);
        int c = SalGitGlideOffset(-200, e - 1, 150), d = SalGitGlideOffset(-200, e, 150);
        if (b > a || b < 0 || d < c || d > 0)
            mono = false;
    }
    CHECK(mono);
    CHECK(SalGitGlideOffset(200, 30, 150) > 0 && SalGitGlideOffset(200, 30, 150) < 200); // between
}

static void TestGitTabDrag463()
{
    TestGitDragSlot463();
    TestGitDragEase463();
}

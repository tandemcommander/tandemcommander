// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

// feature 540: a window closed while its menu is open.

#include "../common/salmenuloop.h"

static CSalMenuLoopState* MenuLoop540State;
static int MenuLoop540Order[8];
static int MenuLoop540Count;

struct CMenuLoop540Object
{
    int Id;
    CSalMenuDeferred Deferred;
    CMenuLoop540Object* AlsoDelete; // its deletion asks for this one, as a menu's owner may
};

static void MenuLoop540Delete(void* object)
{
    CMenuLoop540Object* o = (CMenuLoop540Object*)object;
    if (MenuLoop540Count < 8)
        MenuLoop540Order[MenuLoop540Count++] = o->Id;
    CMenuLoop540Object* also = o->AlsoDelete;
    memset(o, 0xDD, sizeof(*o)); // the list must not read a deleted object
    if (also != NULL)
    {
        // a nested loop inside a deletion
        SalMenuLoopEnter(MenuLoop540State);
        CHECK(SalMenuLoopDefer(MenuLoop540State, &also->Deferred, also, MenuLoop540Delete));
        SalMenuLoopLeave(MenuLoop540State);
    }
}

static void RunTests540()
{
    // the messages
    CHECK(SalMenuLoopEndsFor(WM_CLOSE, 0));
    CHECK(SalMenuLoopEndsFor(WM_QUIT, 5));
    CHECK(SalMenuLoopEndsFor(WM_SYSCOMMAND, SC_CLOSE));
    CHECK(SalMenuLoopEndsFor(WM_SYSCOMMAND, SC_CLOSE | 3)); // the low four bits belong to the system
    CHECK(!SalMenuLoopEndsFor(WM_SYSCOMMAND, SC_MINIMIZE));
    CHECK(!SalMenuLoopEndsFor(WM_SYSCOMMAND, SC_KEYMENU));
    CHECK(!SalMenuLoopEndsFor(WM_COMMAND, SC_CLOSE));
    CHECK(!SalMenuLoopEndsFor(WM_DESTROY, 0));
    CHECK(!SalMenuLoopEndsFor(WM_KEYDOWN, VK_ESCAPE));
    CHECK(!SalMenuLoopEndsFor(WM_NULL, 0));

    CSalMenuLoopState s;
    MenuLoop540State = &s;
    MenuLoop540Count = 0;
    CMenuLoop540Object a = {1}, b = {2}, c = {3}, d = {4};

    // no loop: the caller deletes, nothing can be asked to end
    CHECK(!SalMenuLoopDefer(&s, &a.Deferred, &a, MenuLoop540Delete));
    CHECK(a.Deferred.DeleteFn == NULL && s.First == NULL);
    CHECK(!SalMenuLoopKeepForAfter(&s, (HWND)1, WM_CLOSE, 0, 0) && !s.EndRequested && s.PendingCount == 0);
    MSG kept;
    CHECK(!SalMenuLoopTakeKept(&s, &kept));

    // nested loops: only the last one out deletes, in order, each object once
    b.AlsoDelete = &d;
    SalMenuLoopEnter(&s);
    SalMenuLoopEnter(&s);
    CHECK(SalMenuLoopDefer(&s, &a.Deferred, &a, MenuLoop540Delete));
    CHECK(SalMenuLoopDefer(&s, &b.Deferred, &b, MenuLoop540Delete));
    CHECK(SalMenuLoopDefer(&s, &a.Deferred, &a, MenuLoop540Delete));
    CHECK(SalMenuLoopDefer(&s, &c.Deferred, &c, MenuLoop540Delete));
    // messages kept for after the loops: in order, a repeated one once, the rest ignored when full
    CHECK(SalMenuLoopKeepForAfter(&s, (HWND)1, WM_CLOSE, 0, 7) && s.EndRequested);
    CHECK(SalMenuLoopKeepForAfter(&s, (HWND)1, WM_CLOSE, 0, 7) && s.PendingCount == 1);
    CHECK(SalMenuLoopKeepForAfter(&s, (HWND)2, WM_CLOSE, 0, 0) && s.PendingCount == 2);
    CHECK(SalMenuLoopKeepForAfter(&s, (HWND)1, WM_COMMAND, 2, 0) && s.PendingCount == 3);
    CHECK(SalMenuLoopKeepForAfter(&s, (HWND)1, WM_COMMAND, 3, 0) && s.PendingCount == 4);
    CHECK(SalMenuLoopKeepForAfter(&s, (HWND)1, WM_COMMAND, 4, 0) && s.PendingCount == 4);
    CHECK(!SalMenuLoopTakeKept(&s, &kept)); // still inside
    SalMenuLoopLeave(&s);
    CHECK(MenuLoop540Count == 0 && s.EndRequested && s.Depth == 1);
    SalMenuLoopLeave(&s);
    CHECK(MenuLoop540Count == 4 && s.First == NULL && s.Depth == 0 && !s.EndRequested);
    CHECK(MenuLoop540Order[0] == 1 && MenuLoop540Order[1] == 2);
    // 4 was asked for while 2 was being deleted: after 3, which waited before it
    CHECK(MenuLoop540Order[2] == 3 && MenuLoop540Order[3] == 4);

    CHECK(SalMenuLoopTakeKept(&s, &kept) && kept.hwnd == (HWND)1 && kept.message == WM_CLOSE && kept.lParam == 7);
    CHECK(SalMenuLoopTakeKept(&s, &kept) && kept.hwnd == (HWND)2);
    CHECK(SalMenuLoopTakeKept(&s, &kept) && kept.message == WM_COMMAND && kept.wParam == 2);
    CHECK(SalMenuLoopTakeKept(&s, &kept) && kept.wParam == 3);
    CHECK(!SalMenuLoopTakeKept(&s, &kept));

    // one leave too many changes nothing
    SalMenuLoopLeave(&s);
    CHECK(s.Depth == 0);
    SalMenuLoopEnter(&s);
    CHECK(s.Depth == 1);
    SalMenuLoopLeave(&s);
    CHECK(MenuLoop540Count == 4);
}

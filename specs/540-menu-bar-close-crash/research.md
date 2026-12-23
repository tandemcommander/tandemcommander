# Research - 540

## R1 What is freed, and by whom
**Decision**: the object is the `CMenuBar` (and the `CMenuPopup` tree) of the window, freed by the window's own thread.
**Evidence**: `CMenuPopup::TrackInternal` / `CMenuBar::EnterMenuInternal` dispatch the posted `WM_CLOSE`;
`DefWindowProc` destroys the window; its `WM_DESTROY` calls `DestroyMenuBar` / `DestroyMenuPopup`, which delete the
objects the loops run in. `HotIndex` then reads `0xDDDDDDDD` = the item's index `-572662307`. The main thread in the
item's reports only waited for the viewer to close (`CWindowQueue::CloseAllWindows`). With the bar's loop alone,
`PeekMessage` takes the `WM_QUIT` of `PostQuitMessage` and the loop waits forever.

## R2 Where to fix
**Decision**: in the core's menu, not in Database Viewer.
**Rationale**: PictView, Batch Rename and Find crash the same way; plug-ins built elsewhere use the same service.
**Alternatives**: a loop counter in each plug-in window (143, `salloopclose.h`) - five copies, third-party windows stay
broken; only deferring the delete - safe, but the window would still be destroyed inside the menu, which the rule of
143 forbids, and the code that opened a context menu or a toolbar drop-down would run on in its freed window.

## R3 The close request
**Decision**: a posted `WM_CLOSE`, `WM_SYSCOMMAND` / `SC_CLOSE` and `WM_QUIT` end the menu without a command and are put
back into the queue when the menu's loops are off the stack (the way a click outside the menu is already replayed).
`WM_QUIT` goes back with `PostQuitMessage`.
**Rationale**: the window is then closed by the thread's main loop, as without a menu.

## R4 A close that cannot wait
**Decision**: a sent message destroys the window inside `PeekMessage`. The loops see it by their own window: `HWindow`
is `NULL` once the menu's window was destroyed (WinLib detaches it; a popup is owned by the window). They leave at
once, before waiting, and the message `PeekMessage` returned meanwhile is replayed. Deletes are queued in the thread
and run when the depth returns to 0. Find's `WM_USER_CLOSEFIND` is sent by the program's exit: inside a menu it asks
the loops to end and posts itself, since Find's own code may be below a context menu.

## R5 Menus of other threads
**Decision**: `CMenuWindowQueue::DispatchCloseMenu` called the window procedure of every open menu directly, also of
menus of other threads - a real race with their loops and their deletion. A menu of another thread now gets the
message posted; the loops already understand it.

## R6 Not covered
Dialogs and message boxes of a viewer that are open while it is closed (143 / 515 solved it for Disk Map and the
internal viewer); a sent `WM_CLOSE` while a plug-in's context menu is open is safe for the menu, the plug-in's own code
after `Track` is the plug-in's.

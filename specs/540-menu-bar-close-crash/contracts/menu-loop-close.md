# Contract - a menu loop and the window it serves
- C1 A posted close request (`WM_CLOSE`, `SC_CLOSE`, `WM_QUIT`) is never carried out inside a menu loop: the menu ends without a command, then the request is replayed unchanged.
- C2 After its window is destroyed a loop draws nothing, waits for nothing and leaves.
- C3 `DestroyMenuBar` / `DestroyMenuPopup` destroy the window at once; the object lives until no menu code of the thread is on the stack. The caller must not use it after the call, as before.
- C4 Deletes run in the order they were asked for, each once.
- C5 No change for a caller: signatures, return values and `LAST_VERSION_OF_SALAMANDER` stay.
- C6 A window that gets its close by a sent message and has code of its own around a menu keeps the message with `SalMenuLoopPostAfter` and returns; the menu ends and the message is posted when no menu code of the thread is on the stack.

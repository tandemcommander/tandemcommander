# Contract - the internal viewer closes outside its own loops (515)

Extends `specs/143-diskmap-release-guard/contracts/close-in-loop.md` to the core's internal viewer.
Internal contract (no plug-in interface).

1. A close request for the internal viewer window - `WM_CLOSE` from anywhere (the program's exit
   posts it to every viewer, another program, the window's system menu) or the viewer's Exit
   command - is decided by `SalNestedCloseRequest`:
   - made at nesting depth <= 1 (no viewer code below the request's own window-procedure call):
     the window closes at once, exactly as before;
   - deeper: the close is pending; nothing is destroyed.
2. Pending: the viewer's thread ends its open menu (`EndMenu`) and posts to each of its dialogs
   owned by the viewer window (directly or through another dialog) the command
   `SalLoopCancelCommand` picks from the dialog's buttons: IDCANCEL, else IDNO, else IDABORT, else
   IDOK only when the close comes from the program's exit, else nothing (a box with only OK
   informs - it waits for the person, review 2). The exit's broadcast marks its `WM_CLOSE` with
   lParam `VIEWER_WMCLOSE_PROGRAMEXIT` (`viewer.h`); the mark is kept with the pending close
   (`SalNestedClosePendingForExit`) until it is taken or forgotten. Review 3: the exit waits only
   a short time for viewers, then kills their threads - a box left open there left the viewer's
   disk-cache copy in TEMP and kept a Debug build from exiting. A dialog that opens while the close is pending gets the same from the window's
   100 ms timer (`IDT_VIEWERCLOSEPENDING`), which the loops dispatch. A drag is not interrupted.
3. The thread's main loop, back at depth 0 with a pending close, takes it (`SalNestedTakePending`,
   once) and sends `WM_CLOSE` to the window: it closes as in point 1.
4. The depth counts every `CViewerWindow::WindowProc` call and the thread body's direct
   `OpenFile`; it lives in thread-local storage, never in the window object.

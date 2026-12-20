# Research - 515

## R1 The cause (measured)

- Decision: the item's crash is a use-after-free of `CViewerWindow`: `WM_CLOSE` dispatched by the
  modal loop of the viewer's own long-line question destroys the window; WinLib deletes the object
  at `WM_DESTROY` (`winlib.cpp`, `CWindowProcInt`, `IsAllocated` -> `delete wnd`); `FindPreviousEOL`
  continues writing into it.
- Evidence: Windows Sandbox, 0.6.1, full page heap: 5 bug reports, all `access violation: write`
  at `tandemcommander.exe+0x2A6425`, stack `OpenFile <- FileChanged <- HeightChanged <-
  FindSeekBefore <- FindPreviousEOL`, main thread in `WM_USER_CLOSE_MAINWND`; without page heap
  the exact event of the item (0xc0000374, ntdll+0x112f75). Local Debug build: access violation
  read 0xFFFF... in the same stack, 4 of 4 rows, also with a 1,000-character path.
- Alternatives considered: path buffers (`SetViewerCaption`, `ViewFileInt`, file history, call-stack
  messages) - read, bounded; clipboard 709 - bounded; Code Viewer - not used in a fresh
  configuration, 18 rows clean.

## R2 How to know that the viewer's own code is on the stack

- Decision: a thread-local depth counter: +1 for every `CViewerWindow::WindowProc` call, +1 around
  the thread body's direct `OpenFile`. A close request seen at depth > 1 is nested.
- Rationale: covers every loop without listing them (40+ boxes, dialogs, common file dialogs,
  menu bar, context menu, OLE drag, a cross-thread `SendMessage` waiting) - a box added later is
  covered too. TLS, not the object: `CM_EXIT` -> `DestroyWindow` inside a handler deletes the object
  and the scope's decrement must not touch it.
- Alternatives: (a) 143's explicit scopes at every loop - 40+ sites, a new box without a scope
  reopens the hole; (b) "window disabled = inside a modal dialog" - misses menus, drags and
  cross-thread sends, and a window disabled by others would wait.

## R3 What ends a loop when a close is pending

- Decision: `EndMenu()`; for every `#32770` window of the thread owned by the viewer window
  (directly or through another such dialog), enabled or not, post `WM_COMMAND` with the first of
  its buttons IDCANCEL, IDNO, IDABORT - a box with only OK is left for the person (review 2: the
  viewer's "the copy was kept in <temp file>" box tells where the only copy of the data is),
  except when the close comes from the program's exit (lParam `VIEWER_WMCLOSE_PROGRAMEXIT`):
  then OK too (review 3 - the exit kills a viewer thread still open after its short wait, and
  the killed viewer left its disk-cache copy in TEMP; the person could not read the box anyway,
  the window is going away); repeat for a dialog that shows up later (a 100 ms
  timer of the window, dispatched by the loops; `WM_ENTERIDLE` was dropped after review 1 - a box
  ignoring the command would have kept the thread busy). A drag is not interrupted.
- Rationale: `CMessageBox` blocks IDCANCEL on a Yes/No box without Esc (`msgbox.cpp`
  `EscapeEnabled`), so Cancel alone does not end the long-line question; No there means "stay in
  text mode", the answer that changes least. Cancel / No / Abort never confirm an action (Copy to
  File overwrite question -> No).
- Alternatives: leave the boxes open until a person answers - the program's exit waits only a few
  hundred ms for viewer windows and would run on with the viewer still holding its question.

## R4 Where the pending close is carried out

- Decision: the viewer thread's main loop (`ThreadViewerMessageLoopBody`), after `OpenFile` and
  after every dispatched message: at depth 0 with a pending close it sends `WM_CLOSE` to the
  window (depth 1 then - closes as today).
- Rationale: the main loop is the only place where no viewer code is on the stack; `SendMessage`
  keeps the one close path (`WM_CLOSE` -> `DefWindowProc` -> `DestroyWindow`, settings saved at
  `WM_DESTROY`). A window disabled by someone else never makes the close wait forever.

## R5 Dropped file (withdrawn after review 1: the open item `drop-onto-user-menu-bar-command-line-or-viewer-long-names` owns this site)

- Decision: `DragQueryFileW(h, 0, NULL, 0)` gives the length; the name is read into a heap buffer
  and converted with `SalWToU8` into a `SAL_MAX_PATH_UTF8` buffer; a name that does not fit is
  refused (nothing opened) - never cut. The code-page fallback is dropped (best fit, rule 104).

# Research - 563

## 1. Why the press is lost (measured)

`rows563.ps1`, `CLOSE-ONCE-*` on f095282a2: the press alone cancels; with `WM_NCACTIVATE` / `WM_ACTIVATE` (off, on) sent without waiting, as Windows does for
a click on a window of another thread, 4 of 5 presses are lost. The click activates the wait window, the wait window gives the activation back; the main
thread handles all of it inside one `PeekMessageW`: the caption is drawn (milliseconds, the wait thread sets the flag meanwhile), then `WM_ACTIVATE` calls
`ShowSafeWaitWindow`, which clears the flag and shows the window again after 100 ms. Only a caller that lets messages in while it waits is hit (562).

**Decision**: (a) the wait window answers `WM_MOUSEACTIVATE` with `MA_NOACTIVATE`: a click changes no activation at all; (b) the press is stored before anything is
activated; (c) `ShowSafeWaitWindow` clears only a press that was read and does not show a window whose press nobody has read yet.
**Rejected**: never clearing on activation. These callers ask by a message box and go on, and rely on the clearing by the activation after it:
`drivelst.cpp`, `fileswn6.cpp`, `mapi.cpp`, `salamdr5.cpp`, `viewer3.cpp`, `viewer4.cpp`; FTP hides, asks and shows. They read the press first, so (c) keeps them.

## 2. Next picture without a new service of the interface

The viewer thread asks the panel (`WM_USER_ENUMFILENAMES`, at most 1 s, answered under a lock). A copy from a phone takes seconds.

**Decision**: the panel only says which file it is. The viewer's thread then puts a request into a queue; the main loop runs it where the program is idle
(rule 421; as 449) by calling the file system's own `ViewFile` with an object that keeps the copy instead of opening a viewer. The interface stays as it is, and
the copy is made exactly as for F3. The viewer's thread waits and draws; a request nobody has taken in 1.5 s is withdrawn = "busy", as on a disk.

**Questions of the buttons**: PictView asks up to 7 times after each picture only to enable its commands (`UpdateEnablers`), Database Viewer 6 times. With a phone each would copy a
neighbour. The interface has no "only ask" and is the maintainer's. **Decision**: these two know that they show a temporary copy (they were asked for a lock,
`returnLock`) and then ask only `IsFileNameForViewerSelected` for their own file: it says whether the panel still has it and copies nothing. The built-in viewer has an "only ask"
parameter of the core. Only viewers known to behave get the number of the panel (`SalViewNextPlugin`): others keep -1 = no next, as today.

## 3. How long a copy lives

The first copy is held by the viewer's lock (as today). Later copies: the viewer gives its lock away and "only the cache handles it" - with a file over
100 MB the cache would delete it at once. **Decision**: the core holds the lock of the last copy for the thread of the viewer (`thread_local`), signalled when the next
copy is taken or the thread ends.

## 4. The panel's number after a change of folder inside one file system

`EnumFileNamesChangeSourceUID` is called when a path is closed; a change of folder inside one plug-in file system closes nothing. **Decision**: called there too, else
`IMG_0001.jpg` of another folder could be shown.

## 5. Other file systems

FTP and SFTP work with the active panel in `ViewFile`; the panel of a viewer need not be active. Only `portables` is switched on.

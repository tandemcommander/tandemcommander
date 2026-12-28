# Research - 563

## 1. Why the press is lost (measured)

A click activates the wait window and the wait window gives the activation back to the main window; `WM_ACTIVATE` of the main window calls
`ShowSafeWaitWindow`, which cleared the flag of the press and showed the window again after 100 ms. That is what the user saw: the window comes back, the reading goes on. Only a
caller that lets messages in while it waits is hit (562).

Measured with a build of ada70f5b4 that writes the time of each step: the press is stored and read 0.3-0.5 ms later; the activation clears it only when it is handled
between the two. So a click is lost by chance, how often on a real computer is not known. One simulated activation per press hit the gap 4 times of 5 in one run and never in
the next 60 presses; that row proved nothing. The row now sends the activations for 40 ms around the press: the old build loses 5 of 5, the present one none.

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
100 MB the cache would delete it at once. **Decision**: the core holds the locks of the last 8 copies for the thread of the viewer (`thread_local`), the oldest
signalled when a ninth comes, all when the thread ends: a viewer can ask for several files before it shows one.

## 4. The panel's number after a change of folder inside one file system

`EnumFileNamesChangeSourceUID` is called when a path is closed; a change of folder inside one plug-in file system closes nothing. **Decision**: called there too, else
`IMG_0001.jpg` of another folder could be shown.

## 5. Other file systems

FTP and SFTP work with the active panel in `ViewFile`; the panel of a viewer need not be active. Only `portables` is switched on.

## 6. While the file system works for a viewer

Its messages belong to the viewer and disable only that. **Decision**: the main window is disabled meanwhile: with it the panel could leave the file system and the plug-in be
unloaded while its code waits for the answer (review 1, a crash). PictView draws while it waits, drawing can load the shown picture, and loading takes messages from the queue: the
commands typed ahead and the close of the window ran inside the wait. **Decision**: while it asks for a file, loading takes no messages. A viewer whose window is about to be closed asks for nothing more.

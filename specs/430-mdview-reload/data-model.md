# Data model - 430

## Stored setting

| Value (plug-in key) | Type | Default | Meaning |
|---|---|---|---|
| `AutoRefresh` | `REG_DWORD` | 0 (missing, other type or unreadable -> 0) | *Automatic refresh* for every Markdown Viewer window |

Global `g_autoRefresh` (mdview.cpp), saved with the other values in `SaveConfiguration`.
Changed by *View > Automatic Refresh* (any window) and the *Configuration* checkbox; every change
is broadcast to all viewer windows (`WM_USER_AUTOREFRESHCHNG`), which start or stop their watch
and update their check mark.

## Per window (CViewerWindow)

- `ScrollKeep` (`CSalScrollKeep`, `src/common/salviewrefresh.h`): states
  `Idle -> Reading -> Loading -> Idle`, the kept target offset, whether a page was shown.

  | Event | Idle (page shown) | Idle (no page yet) | Reading | Loading |
  |---|---|---|---|---|
  | Rebuild, no fragment | READ_THEN_NAVIGATE -> Reading | NAVIGATE -> Loading | NONE (the read navigates the newest page) | NAVIGATE, target kept |
  | Rebuild, fragment | NAVIGATE, no target -> Loading | NAVIGATE -> Loading | NONE, target dropped at the read | NAVIGATE, target dropped |
  | ReadDone(ok, y) | NONE | NONE | NAVIGATE -> Loading, target = y if ok and no fragment | NONE |
  | NavigationCompleted(latest, success) | NONE | NONE | NONE | latest: -> Idle; RESTORE y when success and a target |

  A completion that is not the latest is ignored in every state; a latest successful completion
  marks a page as shown.

- `ReloadWait` (`CSalReloadWait`): the automatic-reload wait.

  | Event | Result |
  |---|---|
  | Changed | box open: remembered, NONE; else tries = 0, START_TIMER (300 ms, restarts a running one) |
  | TimerFired | waiting: READ; else NONE |
  | ReadResult(ok) | ok: tries = 0, NONE; fail: tries + 1, <= 3: START_TIMER; 4th failure: REPORT (box open) |
  | BoxClosed | a change was remembered: as Changed; else NONE |
  | Stop | everything reset |

- `Watch`: the folder handle, the overlapped read with its buffer and event, the thread-pool wait,
  the file's long and short name. Active only while `g_autoRefresh` and the window shows a file.
- `ErrorBoxOpen`: the window shows its read-error box (F5 or automatic); no second one.

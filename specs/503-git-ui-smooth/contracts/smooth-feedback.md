# Contract - 503 smooth operation feedback (probe seams and timing)

Window properties of the Git window (`TandemGitClientFrame`), read by probes:

| Property | Value |
|---|---|
| `TcGit.Seam503` | 1 - this build has the 503 seams |
| `TcGit.TbLocked` | 1 while the toolbar shows the repository locked (follows the veil) |
| `TcGit.Stale` | 1 while the active tab is stale (changed, not refreshed) |
| `TcGit.Veil` | 1 while the veil is (logically) shown - 0 from the start of its fade-out |

Properties of the progress window (`TcGit.Progress` set):

| Property | Value |
|---|---|
| `TcGit.PwPaint` | WM_PAINT handled by the window and its children since it was created |
| `TcGit.PwScreen` | of them, paints straight to the screen (not through an off-screen buffer) |

Timing (pure rules, `salgitprogress.h`): an element shown stays ≥ 1000 ms; window, veil and strip
appear at 300 ms; texts ≤ 4 changes / s; phase names ≥ 800 ms; the bar never decreases within a
step. The lock and the refusal of commands are unchanged (461).

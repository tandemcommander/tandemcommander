# Contract: the progress window, the lock and the veil (461)

Replaces the parts of `specs/451-git-operation-progress/contracts/progress-window.md` named below;
the rest of that contract (steps, phases, cancel rules, output, accessibility) stays binding.

## C1 — Appearance

- A run's window and the veil appear when the run has lasted `SALGIT_WINDOW_DELAY_MS` = **300 ms**
  and its tab is active (the clone: no tab, no veil). Never with activation; never above another
  application (451 S10).
- A window not yet on screen is not created or shown while a box, dialog or menu of the Git
  window's thread is open; it appears when that closes (FR-011).
- The progress strip at the bottom: as 451 while running (after 0.4 s); a failure panel until
  acknowledged; **no success band, no "Show Message" button** any more.

## C2 — Buttons and keys

| State | Buttons | Default | Esc / close box |
|---|---|---|---|
| running | Show Output, Go to Window (when Git waits), Cancel | Cancel when it can cancel, else none | nothing |
| ended | Show / Hide Output, Copy Output, Sign In (a sign-in failure), Close | Close | closes (acknowledges) |

*Run in Background* is removed. F6 leaves the window for the tab strip while the repository is
locked.

## C3 — The end (pure: `SalGitSuccessKept`, `SalGitWindowWanted`)

| Outcome | Window |
|---|---|
| success, no question, no message, option on | closed at once; status bar "✓ <op> finished." 4 s |
| success, option off, run ≥ 0.3 s | kept, note `IDS_PW_KEPT_OPTION` "This window stays open because closing it after a successful operation is turned off in the Git Client options." |
| success, option off, run < 0.3 s | nothing shown (closed at once, note) |
| success with a message | kept, output expanded at the first message, note as 451 (`IDS_PW_MESSAGE` / `_HOOK`) |
| success after a question | kept, note `IDS_PW_KEPT_ASKED` "This window stays open because the operation asked you a question." |
| cancelled | kept with "… was cancelled." and the outcome |
| failed | error view kept (or acknowledged by the operation's own question / message) |

Inputs never used: pointer position, activation, focus, scrolling, output expanded, window moved,
time the window was visible.

## C4 — The lock (pure: `SalGitRunLocks`, `SalGitVeilWanted`)

- Locked from `BeginOp` until the run is acknowledged (a clean success: at its end).
- Input dropped for the locked targets (research R4). Commands acting on the repository are
  disabled (`CmdEnabled`) and refused by `OnCommand` (beep). Allowed: the tab strip and tab
  switching, the "New Tab" page, Open / Clone / Init, Options, the window's sidebar and toolbar
  label switches, the Command Log, help links, About, the strip's buttons, View > Operation
  Progress, closing the window; closing the tab once the operation has ended.
- The veil: research R5. Diff windows of the locked repository: own veil, input dropped except
  non-client and Esc.

## C5 — Background fetch

An operation started while the tab's background fetch runs cancels it and waits; its window
(from 0.3 s) says "Waiting for the background download to finish..." (`IDS_PW_WAITBG`); then it
starts by itself. No "busy" message.

## C6 — Inactive tab

A kept result or a cancel of a tab that is not active marks the tab (Info icon, tooltip
`IDS_PW_TABWAITS`) and shows with the veil when the tab is activated; a failure as 451 (Error
icon); a clean success unlocks quietly.

## C7 — Probe seams (window properties of the Git window, read-only)

| Property | Value |
|---|---|
| `TcGit.Locked` | 1 while the active tab's repository is locked |
| `TcGit.Veil` | 1 while the Git window's veil is visible |
| `TcGit.DoneNote` | 1 while the status bar shows the success note |
| `TcGit.ProgressHwnd` | (451) the visible run window of the active tab |
| `TcGit.StripKind` | (451) |

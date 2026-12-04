# Contract — the progress window, the strip and the taskbar (451)

This contract binds the implementation and the UI reviews. The base is
`research/ux-design-proposal.md` §2–§6 and §8. This file states only what differs from it, and
the binding details.

## 1. Differences from the proposal (decided in clarify / plan)

| Proposal | Binding here | Why |
|---|---|---|
| Windows of several operations visible at once, cascaded | The window belongs to its tab. It is hidden while another tab is active and returns when its tab is active again. Only the clone's window shows on every tab. | clarify 2026-12-04 |
| The error view is activated when the Git window is in the foreground | It is shown **without** activation: no focus change, the error sound, a live-region announcement. F6 or a click reaches it. | clarify 2026-12-04 |
| *Waiting for you to sign in in another window.* / *Show Sign-in Window* | *Git is waiting for you in another window.* / *Show &Window*. The detected window may also be a hook's dialog. | D8 |
| `GCM_MODAL_PARENTHWND` is passed | Not passed: the value format cannot be verified here, so it is owed to a person. | D8 |
| Taskbar progress optional | Required. | clarify 2026-12-04, FR-032 |
| The expanded output is remembered in the configuration | It is remembered for the session only, so nothing new is stored. | spec: the only new stored value is the option |
| A time estimate | None. | Q1 |

## 2. Window

- **Class and ownership.** A modeless dialog, owned by the Git window, never topmost, shown with
  `SW_SHOWNOACTIVATE`. It has no taskbar button and is not in Alt+Tab. It is themed by
  `ThemeApplyToDialog`.
- **Title.** `IDS_PW_TITLE` = `%s - %s` (operation, repository).
- **Size.** Width 520 DIP at 100 %. The height follows the content. With the output expanded the
  window is vertically resizable, and the output takes the extra height.
- **Placement.** Centred over the Git window on its monitor (`MultiMonCenterWindow`). A position
  the user dragged is kept relative to the owner for the session.
- **Layout.** In DIP at 100 %, as in proposal §3:
  1. the heading row: a 20 DIP icon, then the heading in **Bold**;
  2. the sub-line in `Text2`;
  3. the step list, only for runs of 2 or more steps: 22 DIP rows, a 16 DIP glyph, the title;
  4. the phase line, with the percent at the right;
  5. the bar, 6 DIP;
  6. the detail line (counts · amount · speed) with the elapsed time at the right;
  7. the note line (info icon + reason);
  8. the output, when expanded: monospaced, read-only, 10 lines;
  9. the buttons.
- **Heading texts.**
  - Running: `IDS_ST_RUNNING` (`%s...`).
  - Stopping: `IDS_PW_CANCELLING` (`Cancelling...`).
  - Success: `IDS_PW_DONE` (`%s finished.`).
  - Cancelled: `IDS_P_CANCELLED` (`%s was cancelled.`).
  - Failure: `IDS_P_FAILED` (`%s failed.`), plus the failure headline on the sub-line.
- **Heading icons.** Running: the operation's icon. Success: `Success`. Failure: `Error`.
  Cancelled: `Info`.
- **Step glyphs.**
  - done: `Success`, 16 DIP;
  - running: an `Accent` dot in a ring;
  - pending: a `Line` ring;
  - failed: `Error`;
  - skipped (not started) and stopped (ran, ended by Cancel): a dash in `Text2`.

  The row text also carries the state for screen readers ("…, done").
- **Buttons, running.** `Show &Output` / `Hide &Output` at the left. `Show &Window` (D8) appears at
  the left only while detected. `Run in &Background` is the default; `C&ancel` is enabled only when
  the current step is cancellable.
- **Buttons, ended.** `Show/Hide &Output` and `Co&py Output` at the left; `&Close` is the default.
- **Esc and the close box.** *Run in Background* while running, *Close* after the end; never
  Cancel.
- **Note line.**
  - A non-cancellable step: `IDS_PW_NOCANCEL` *This step cannot be stopped safely. It finishes on
    its own.*, or for a one-step pull `IDS_PW_NOCANCEL_PULL` *This pull cannot be stopped safely
    with this repository's settings.*
  - After 15 s without output: `IDS_PW_SILENT` *No output from Git for %s.*, which counts on.
  - After a cancel or failure that kept the changes in a stash: `IDS_E_STASHKEPT`, with the
    `Warning` icon.
- **Output.** The last 500 lines. Each step starts with `> git …`, redacted. A `\r` progress piece
  replaces the last line. The output follows the newest line unless the user scrolled up.
  Expanding it or scrolling counts as interaction: no auto-close.

## 3. Strip (bottom band of the Git window)

- **Appearance.** It appears 0.4 s after the start.
- **Content while running.** The operation icon, then
  `Pull... · Step 2 of 4 · Downloading objects 45 %`, a 120×4 DIP bar, and the elapsed time. Then
  `Details` and `Cancel`; *Cancel* only while cancellable.
- **Success.** When the window is not visible: the success band (`gbkSuccess`, `Success` icon,
  `%s finished.`) for 4 s, with `Show Message` when a message was seen, and a close box.
- **Cancel.** The info band `%s was cancelled.` for 4 s.
- **Failure.** The error panel of 449 (headline, *Details* opens the error view, *Copy*, close).
  Closing either the panel or the error view acknowledges both.
- **Tabs.** The strip always shows the active tab's run, or the clone's when the active tab has
  none.

## 4. Taskbar (Git window's button)

| Run state (active tab, else clone) | Taskbar |
|---|---|
| none | `TBPF_NOPROGRESS` |
| running, percent known | `TBPF_NORMAL`, value = percent |
| running, no percent | `TBPF_INDETERMINATE` |
| failed, not acknowledged | `TBPF_ERROR`, value 100 |
| succeeded / cancelled | `TBPF_NOPROGRESS` |

The frame keeps the state it set in the window property `TcGit.TaskbarState` (`0` none, `1`
normal, `2` indeterminate, `3` error) for the probe; this is a test seam with no behaviour.

## 5. Keyboard and accessibility

- Tab cycles through the window's controls. Mnemonics work.
- F6 in the Git window cycles into the visible window (the last pane) and out again.
- The progress bar is the standard control. The heading is a polite live region, raised on a step
  change, a phase change and the end; never for a percentage change.

## 6. Test seams (probe only, no behaviour)

- Window property `TcGit.Busy` (exists). New properties:
  - `TcGit.ProgressHwnd`: the HWND of the visible progress window of the active tab, or 0;
  - `TcGit.TaskbarState`: see §4.
- The progress window's controls have fixed ids (`gcprogress.h`):
  - 4510 heading;
  - 4511 sub-line;
  - 4512 phase;
  - 4513 bar;
  - 4514 detail;
  - 4515 elapsed;
  - 4516 note;
  - 4517 output;
  - 4520–4539 step rows;
  - buttons 4540 Output, 4541 Copy, 4542 Show Window, 4543 Background, 4544 Cancel, 4545 Close.

## 7. Amendments from the plan review (binding; they override §1–§6 where they differ)

Source: `research/ux-review-plan.md` (2026-12-04). Every MUST and SHOULD finding is adopted; the
wording table there is the string table of the implementation (ASCII `...`, em dash where shown).

| Finding | Binding rule |
|---|---|
| M1 | The live region is the **phase line** (4512), not the heading. Its announced text is composed: `Step 2 of 4: <step title>. <phase>.` (one-step runs: `<phase>.`). Raised on a step change, at the end (heading + sub-line + `IDS_PW_F6HINT` when the view is not focused), and on a phase change only after the phase lasted 2 s, at most once per 3 s. Never for percent, elapsed, silence or detail changes. |
| M2 | The silence note (`IDS_PW_SILENT`) goes into the **detail line** (left part, where the counts are). The note line holds the no-cancel reason while running; the stash-kept warning or the outcome note after the end. |
| M3 | While running, the note line keeps its height (empty without icon); the sub-line is one line; *Cancel* is sized for the longer of `C&ancel` / `Cancelling...`; the window height changes only on Show / Hide Output and at the end (the ended sub-line may wrap to 3 lines). |
| M4 | The auto-close countdown starts when the window is **really visible** (`VisibleSince`: the window shown, the owner not minimised, its tab active). A success that ends while the tab is inactive is dropped quietly unless a message was seen (then the tab shows the success band with *Show Message* on return). |
| M5 | A failure on an inactive tab marks the tab: the `Error` icon replaces the tab's icon (tinted `BannerIcon[gbkError]`, HC: text colour), tooltip and accessible name `IDS_PW_TABFAILED` (`%s — %s failed`). The mark goes on acknowledgement. The error view shown on return is **not activated**; the sound and the announcement come once per failure, when the view first appears. |
| M6 | View > `&Operation Progress` (`IDS_M_OPPROGRESS`) after *Command Log*: enabled while the active tab or a clone has a run; opens that window, activated. `IDS_PW_NOTSTOPPED` after 5 s of Stopping. The cancel outcome is **measured**: the worker compares the refs before and after the job (`IDS_PW_OUT_NOCHANGE`, `_RESTORED`, `_PARTIAL`); a cancelled push always says `IDS_PW_OUT_PUSHMAYBE`; a cancelled clone whose folder was removed says `IDS_PW_OUT_CLONEGONE`. |
| M7 | A kept stash is named: `IDS_PW_STASHKEPT` with the exact stash message, on the note line with the `Warning` icon; *Copy Output* includes it. The error panel's text keeps `IDS_E_STASHKEPT` as in 449. |
| M8 | Every step row except pending ones shows a right-aligned state word in `Text2` (`done`, `running`, `failed`, `skipped`, `stopped`); the accessible name is `IDS_PW_STEPACC`. |
| S1, S2 | Title `IDS_PW_TITLE` = `%s — %s` (repository, operation). The detected-window button is `&Go to That Window`. |
| S3, S4 | The pending ring is drawn in `Text2`. The heading icon is 16 DIP. In High Contrast the window's icons are tinted with the dialog's text colour. |
| S5 | Stopping: heading `Cancelling...` with the operation's icon; *Cancel* disabled showing `Cancelling...`; marquee bar; phase `IDS_PW_STOPPING`, during a restore step `IDS_PW_RESTORING`; after 5 s `IDS_PW_NOTSTOPPED`; taskbar `TBPF_INDETERMINATE`. |
| S6 | The strip's success band appears only when the user hid the window, or the option is off and the run lasted at least 1.5 s, or a message was seen. Otherwise the strip just goes. |
| S7 | With a message seen, the success band stays until closed or the next operation; *Show Message* opens the ended window, activated, with the output expanded and scrolled to the first message (`IDS_PW_MESSAGE`). |
| S8 | The clone's window is offset 24 DIP right and down when a tab's window is visible. Every *Cancel* cancels exactly the run it shows (`CM_B_CANCEL` cancels the run the strip shows). F6 visits the tab's window, then the clone's. |
| S9 | Taskbar priority: an unacknowledged failure on any tab (`TBPF_ERROR`); else the active tab's run; else the clone's. `FlashWindowEx` (`FLASHW_TRAY | FLASHW_TIMERNOFG`) on a failure, and on a success of a run of at least 10 s, when the Git window is not in the foreground. |
| S10 | "Git window in the foreground" = the foreground window belongs to the Git window's thread. While another application is in front, a window due to appear is placed just above its owner without activation (`SWP_NOACTIVATE`, `HWND_TOP` relative to the owner via `SetWindowPos(hwnd, owner...)`) — it never rises above the other application. |
| S11 | While the error view is visible, Esc in the Git window does not acknowledge it; only the view's *Close* / Esc and the panel's close box do. |
| S12 | `WM_ENTERSIZEMOVE` counts as interaction; the pointer over the window pauses the auto-close countdown. |
| S13 | Starting an operation acknowledges the tab's previous result (view, panel, taskbar red, tab mark). An operation refused as busy opens the running window, activated, instead of the message box. |
| S14 | Options > General, after *Reopen the repository tabs*: `Show a progress &window for long operations` with the hint `IDS_G_O_PROGRESSWND_HINT` in `Text2`. |
| S15 | A one-step run that cannot be cancelled says `IDS_PW_NOCANCEL1`; a one-step pull names the setting: `IDS_PW_NOCANCEL_PULL` (`%s` = the configuration key that made it one step). |
| S16 | Step titles use the Git Client's words (`Stash local changes`, `Apply the stashed changes again`, ...: the wording table). |
| S17 | A silent write step shows its own phase (`Committing...`, `Checking out %s...`, `Merging...`, `Rebasing...`, `Stashing local changes...`, `Applying the stashed changes again...`). When the repository is trusted and the step's hook exists (`pre-commit` / `commit-msg` for a commit, `pre-push` for a push, `post-checkout` for a checkout, `post-merge` for a merge), after 1 s of silence: `Running the repository's hooks...`. `Working...` is the fallback. |
| S18 | Headings use the command's menu name without its mnemonic where `IDS_OP_*` is generic (Git LFS commands, Undo: `Undo %s`). |
| S19 | The strip has a fixed right-hand group `[bar][elapsed][Cancel][Details]`, *Details* last; the label takes the rest, cut at a whole character, with a tooltip. |
| S20 | The window is hidden before `After(r)` runs, on success too; it comes back for the success state only when it was visible. |
| S21 | The end announcement ends with `IDS_PW_F6HINT`. F6 into the window focuses the output when expanded, else the default button. |
| S22 | The proposal's §8 checklist is read with this section: per-tab windows (no cascade except the clone's 24 DIP offset), the non-activated error view, and the rows above. |
| N2, N4, N5, N6, N9, N11, N13 | `IDS_PW_PERCENT` = `%d%%`; the icon map of N4; at most 8 step rows (leading done rows folded into `Steps 1-%d done`); `Re&cent repositories remembered`; a clone contacts the host; tab order output → left buttons → right buttons; Ctrl+Tab / Ctrl+Shift+Tab in the window go to the frame. |

## 8. Amendments from probe 451 (2026-12-04)

- The end of a failure, or of a success with a message of the remote or a hook, opens the output
  by itself at the first message (FR-021, US2 scenario 3): the window had said "It is shown below"
  with the output closed.
- The height follows the content at every layout: `WM_GETMINMAXINFO` answers with the height
  `Layout` computed (`WantH`); it had pinned the first height, so the ended window kept an empty
  band below its buttons.
- The sub-line is always one line (superseded by §9: it no longer carries the failure reason).
- A fetch's subject is the remote it contacts (`origin`, `all remotes`), never
  `origin/main → main`; `Contacting %s...` takes no host from a remote helper's address
  (`ext::...`), the remote's name instead.
- The heading and step icons paint their designed colours: the plug-in read nanosvg's premultiplied
  B,G,R,A as straight R,G,B,A (red and blue swapped in every Git Client icon) -
  `salsvgpixels.h`; the probe checks the painted pixels (FETCH-CANCEL-ICON, PUSH-FAIL-ICON).

## 9. Amendments from the review round 1 (UX / UI, engine, pull exactness; 2026-12-04)

- **Sub-line and note.** The sub-line is the repository and the subject only, always one line
  (`SS_ENDELLIPSIS`; a clone: `address → folder` with `SS_PATHELLIPSIS`). A failure's reason is the
  note under the bar, with the Error icon, in the body colour; a kept stash adds its line there.
  The note is measured whole: its height is the tallest of the texts it can show in this state
  (while running: the notes of the run's write steps, so the window does not jump when one
  starts) - a two-line note is never cut.
- **Heading icon.** A cancelled run keeps the operation's icon, painted in the secondary text
  colour; the Info icon is the note's only (no two Info icons). Failed: the Error icon.
- **Message note.** "A hook sent a message" when the run has no network step (a commit), else
  "The remote or a hook sent a message".
- **Contacting.** "Contacting the remote..." when the run has no remote name (a clone).
- **Bar.** Painted by the plug-in in both themes: the track in the line colour, the fill in the
  accent; the marquee moves on its own timer; High Contrast uses the system colours.
- **Step glyphs.** Running: a solid accent dot (8 DIP); waiting: a small dot (6 DIP) in the
  secondary text colour - no radio-button look.
- **Output.** A 1 px frame in the line colour; its height is whole monospace lines.
- **Run in Background** has a tooltip naming where the progress goes and how to bring the window
  back (View > Operation Progress).
- **Strip label.** The operation's name alone when a phase follows it (no double ellipsis).
- **Timer.** 100 ms while a run moves (running, the 6 s after the end, a hover); 1000 ms while
  only an ended result waits for the user; off when nothing needs it.
- **Cancel boundary.** Between two steps the next step decides whether Cancel is offered: Cancel
  is off while a write step is being prepared; a cancel that arrives while a step is prepared is
  honoured before the step starts (`Skipped`), never ignored.
- **Flash.** A run's end flashes the taskbar button also when the Git window is minimised or no
  progress window was ever shown.
- **Width** follows `Layout` at every DPI (`WantW`, as `WantH`).

## 10. Amendments from the review round 2 (2026-12-04)

1. **The note of a write step** appears once the step has run 1 s (a fast-forward never shows it);
   the window lays itself out again once when the note appears or changes - no band is reserved
   for it (overrides §9's "height kept for the run" for the note only).
2. **A failure's reason** has no icon of its own: the heading's Error icon stands for it; a stash
   the run kept is its own line with the Warning icon.
3. **Status icons** (heading, note) are the Fluent shapes tinted with the banner colours
   (`GcPal().BannerIcon`), as the strip's; High Contrast draws them in the button text colour.
4. **The sub-line** of a clone is the folder it creates (path ellipsis); the address is the
   output's first line. The subject is `main → origin` when the upstream branch has the local
   name, else the whole upstream. A commit's sub-line names the branch. The sub-line has a
   tooltip with its whole text.
5. **The strip** names a clone "Clone <folder>".
6. ***Pull LFS Content*** is two steps: download (network, cancellable) and *Put the Git LFS files
   into the working tree* (write).
7. **The end view** keeps the window's timer while it is visible or minimised, so the countdown of
   §2 always ends.
8. The window's own move, size and system-menu loops count as modal loops (rule 143).
9. **(round 3)** The subject and the remote in "Contacting %s..." come from the run's steps, not
   from HEAD's upstream: the first step that names a remote (a pull's `origin/feature → main`, a
   push's `v1 → fork`); the note of a write step follows the step Cancel decides by and counts 1 s
   from the start of a series of write steps; at the end the focus inside the window moves to
   Close; after a cancel, "Your local changes are back" stays as a second line under another
   outcome.
10. **(rounds 4-7)** A push that names nothing is shown where Git pushes it: the remote of
    `%(push:remotename)` (pushRemote, pushDefault, the branch's remote) and the branch of `%(push)`
    or the local name (`SalGitPushDest`); a rejection's question and *Force Push* come only when Git's
    own `! [rejected] src -> dst` line names exactly that branch and its remote-tracking ref exists
    (else Git's message alone - round 8). Step titles use short names; a push of
    `:dst` is "Delete dst on remote". The end's focus on Close is given once, at the next activation
    that is not a click on a control.

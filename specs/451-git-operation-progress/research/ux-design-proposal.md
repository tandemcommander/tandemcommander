# 451 - Operation progress window: UX / UI design proposal

Independent UX/UI review, 2026-12-04. Read-only on the source. Sources: `gcframe.cpp` (Progress /
EndProgress / ShowError / BeginOp / EndOp / RunOpSeq / ActivateTab), `gcops.cpp` (`GcRunJob`),
`gcprocess.*` (`GcRun`, classes, job object, stall watchdog), `gccommands.cpp` (pull, push,
commit+push, cancel / Esc / Details handlers), `salgitparse.h` (`SalGitParseProgress`), `gcform.*`,
`gcui.*`, `gcwidgets.cpp` (tab busy line), `lang/lang.rc2`, `gitclient.rh2`, the core's
`themes.cpp` (progress bar theming), 449 spec Q024 / FR-039, research 01 F14 / F15, research 05
WF-Q45, FEATURE-HISTORY `- 449-`, probe shots `shots/`, `shots_i3/`.

**Stance in one line:** keep the strip as the always-present, in-window indicator, and add a
*modeless, owned, non-activating* progress window that appears only when an operation is still
running after 1.5 s, shows the steps, the phase, a real bar, counts and speed, elapsed time and a
live output, offers *Cancel* only while the current step is safe to kill, and turns into the
result view (failure always stays, success closes itself unless the server or a hook said
something).

---

## 1. Critique of today's feedback

What the user sees during a pull today: a 32 DIP band at the bottom, above the status bar, with
the text `Pull...  Receiving objects  45 %` and a *Cancel* button (`IDS_ST_RUNNING` is `"%s..."`;
the strip does not say "Running"). Why that reads as "nothing happens":

1. **Silent phases look like a hang.** The text changes only when git prints a progress line.
   Connecting, TLS, authentication, the server's own work before `remote: Counting objects`, a
   `git merge` / `rebase` after the fetch, hooks, LFS smudge filters: all print nothing parseable,
   so the strip shows `Pull...` for many seconds with no motion. No elapsed time, no "still alive"
   cue. (The 30 s stall watchdog `GcStalledReads` exists only for `gccRead`.)
2. **No bar.** `ProgressPercent` is stored (`gcframe.cpp:1802`) but never drawn; the percent is
   plain text at the end of a label.
3. **Detail is thrown away.** `CSalGitProgress::Detail` (`(450/1000), 1.20 MiB | 2.00 MiB/s`) is
   parsed but never shown: no counts, size or speed - the only cues that tell "slow" from "stuck".
4. **No step.** A job has several steps (`[stash push] pull [stash pop]`); the strip never says
   which runs, so a user does not know their local changes are currently in a stash.
5. **Write operations get nothing.** `GcRunJob` attaches `OnProgress` only for `gccNetwork`
   (`gcops.cpp:475`); the commands lack `--progress` (checkout, merge) and LFS needs
   `GIT_LFS_FORCE_PROGRESS=1` to report through a pipe. A 40 s checkout with LFS shows `Checkout...`.
6. **Easy to miss.** Bottom edge, same colours as the chrome, no icon; the busy cue on the tab is a
   2 DIP line (`gcwidgets.cpp:1757`). The strip also appears and disappears for every quick
   stage/unstage, shifting the lists by 32 DIP twice (layout jitter).
7. **FR-039 is not met:** its *Show output* does not exist; output of a successful operation is
   reachable only in the Command Log.

### Defects found on the way (verified in code; they shape the design - triage per stop-rule 11)

| # | Defect | Where | Suggested sev. |
|---|---|---|---|
| D1 | Tab switch does not re-render the strip: tab A's `Pull...` stays on tab B; when A ends, `EndOp` hides it only if A is active, so B keeps a dead "running" strip whose *Cancel* does nothing. `OpProgress` / `OpPercent` of the tab exist but are unused. Progress of an inactive tab is dropped (`r == f->Repo()` filter). | `ActivateTab`, `EndOp`, `gcops.cpp:487` | 5 |
| D2 | An inactive tab's failure is painted into the active tab's strip, without naming the repository. | `GcRunJob` completion -> `ShowError` | 5 |
| D3 | Cancel kills **write steps** of network jobs: the class is per job (`run.Cancel = j.Class == gccWrite ? nullptr : cancel`), so `stash push`, `stash pop` and the merge/rebase half of `git pull` are killable - against WF-Q45 / Q011. | `gcops.cpp:470-471`, `GcRunPull` | 7 |
| D4 | Cancelling a pull that stashed: the loop breaks before the pop step; `IDS_E_STASHKEPT` is appended to `r.Err`, but the cancel path shows only `"Pull was cancelled."` - the changes silently stay in the stash. | `gcops.cpp:492-548` | 6 |
| D5 | *Cancel* is shown for write operations (`BeginOp` always creates `OpCancel`) and does nothing. | `Progress`, `BeginOp` | 4 |
| D6 | `SalGitParseProgress` accepts any `x: y` line: `hint`, `warning`, `error`, `CONFLICT (content)` become the phase label (all classes in `RunOpSeq`). | `salgitparse.h:967` | 3 |
| D7 | Every `\r` progress line is posted to the UI and rebuilds the band (no throttling). | `OnProgress` lambdas | 3 |
| D8 | A cancel ends with a modal message box (`ShowInfo` -> `Box`), also for another tab's operation. | `gcops.cpp:548`, `gcframe.cpp:2049` | 3 |
| D9 | Esc anywhere in the Git window cancels the running network operation (`CM_ESCAPE && busy`) - an Esc meant for a filter field or a menu stops a push. | `gccommands.cpp:1227` | 4 |

---

## 2. Interaction model

**Modeless, owned, non-activating window - not a modal dialog.** Q024 rejected SourceTree's
modal *Process* dialog because it blocks the window; that stays right. The new window is owned by
the Git frame (stays above it, minimizes and restores with it, no taskbar button, not in Alt+Tab),
**never topmost**, the frame stays enabled: the user may browse history, diffs and other tabs.
Commands that would conflict are already refused per repository (`BusyOp`, `IDS_E_BUSY`).

| Question | Decision |
|---|---|
| Which operations | Every user-started operation that sets `BusyOp` (write and network, `GcRunJob`, `RunOpSeq`, `RunOp`) plus Clone (`CloneCancel`). Never: refresh, history loading, reads, background fetch (quiet by design). |
| When it appears | **1.5 s after start** if still running (one timer per operation). Quick operations never flash. Shown with `SW_SHOWNOACTIVATE`: keystrokes meant for the commit box or the history are never stolen. |
| The strip | Stays, gains a bar, the step and *Details*; appears after **400 ms** (not at 0 ms) so a 100 ms stage does not shift the layout twice. |
| Send to background | *Run in Background* (default button), Esc, the caption's X: hide the window, the operation continues, the strip remains. *Details* on the strip, *View > Operation Progress*, or F6 reopens it (activated, since the user asked). Hidden stays hidden for the rest of that operation, except for its failure (below). |
| Success | The window shows *Pull finished.* with a check icon for **1.5 s**, then closes - unless the user interacted with it (focus, scroll, expanded output) or git printed a **message** (non-progress `remote:` lines, hook output, `hint:` / `warning:` lines): then it stays with *Close*, output expanded to the message. If the window was hidden or never shown: the strip turns into a success band *Pull finished.* (check icon, `BannerBg[gbkSuccess]`) for 4 s, with *Show Message* when there was one. |
| Failure | **The window becomes the error view** (shown and activated if the Git window is the foreground window, also when it was hidden or never shown): headline from `SalGitFailureHeadline` (as the strip does today), the failed step marked, the stash note when the changes are kept in a stash, output expanded. The red strip stays only while the error view is not open; *Close* in the error view also dismisses the strip (one acknowledgement). An `After` handler that asks its own question (push rejected, pull diverged) runs **after the window is closed**, so no two windows compete. |
| Cancel | Enabled only while the **current step** is safe to kill (network / read class, per step - fixes D3). Click: the button turns into *Cancelling...* (disabled), the heading says so. Restore steps (stash pop) still run after a cancel (fixes D4). End: *Pull was cancelled.* for 1.5 s, then close; no message box (D8); the strip shows an info band for 4 s. No confirmation: cancelling a transfer loses nothing; the refresh that follows shows the true state (a push killed late may have landed - the heading says *Cancelled*, the refreshed graph tells the truth). |
| Non-cancellable step | *Cancel* stays visible but disabled (buttons do not jump between steps) and an info line explains: *This step cannot be stopped safely. It finishes on its own.* |
| Several operations | One window per running operation (at most one per repository, plus Clone). Title names the repository; a second window cascades 24 DIP right/down from the first if they would overlap. Progress of an inactive tab keeps updating its own window and is stored on the tab, so the strip shows the right operation after a tab switch (fixes D1/D2). |
| Window minimized | Owned window hides with the frame. At the end: `FlashWindowEx(FLASHW_TRAY \| FLASHW_TIMERNOFG)` on failure always, on success when it ran >= 10 s and the frame was not foreground. The 1.5 s success auto-close starts only once the window is actually visible, so a returning user sees the result. Optional: `ITaskbarList3` mirrors the bar on the frame's taskbar button (indeterminate / normal / error). |
| Credential windows | (1) The window is never topmost and never re-activates itself on updates, so a GCM / askpass window that took the foreground stays above it. (2) Pass the frame's HWND to GCM (`GCM_MODAL_PARENTHWND`, verify the value format against the installed GCM) so its prompt is owned by the frame, not by our window - an owned prompt would vanish when the user hides ours. (3) While a step is silent, enumerate the visible top-level windows of processes in the operation's job object (`JobObjectBasicProcessIdList` + `EnumWindows`): if one exists, the window shows *Waiting for you to sign in in another window.* and a *Show Sign-in Window* button that brings it to the front. Background fetch stays `GCM_INTERACTIVE=never`. |
| Closing the plug-in | The window is not a `TcGit.Form` modal: it is destroyed with its owner; it never blocks `WM_GC_CLOSEALL` / unattended close (rules 080/143). |

**Keyboard.** Esc = *Run in Background* while running, *Close* after the end (never Cancel).
Enter = the default button (never Cancel). Alt+mnemonics on every button. Tab order: output (when
shown) -> left buttons -> right buttons. F6 in the frame includes the window while it is visible.
Esc in the frame no longer cancels (D9) - see decision 5.

**Screen readers.** Window name = title (`Pull - small`). The state line (heading + phase) is a
static marked as a UIA *polite live region* (`IAccPropServices::SetHwndProp`, `LiveSetting_Property_GUID`,
then `NotifyWinEvent(EVENT_OBJECT_LIVEREGIONCHANGED)`), raised only on step change, phase change and
the end - never per percent. The bar is a real `msctls_progress32` (MSAA role progress bar, value).
Step rows are owner-drawn statics whose window text is the accessible name: *Step 2 of 4, running:
Get changes from origin*. State is never colour-only: icon + word.

---

## 3. Content and layout (100 % DPI, sizes in DIP)

Metrics follow `CGcForm::Layout`: margin 12, row gap 10, section gap 16, 20 above the buttons,
buttons 26 high, min 88 wide (text + 24), 8 apart, default first. Width **520**; minimum 440;
height from content (collapsed is not vertically resizable; expanded output is).

Glyph legend for the step list: `(v)` done (check icon), `(>)` running (8 DIP accent dot in a 16
circle), `( )` pending (1 DIP `Line` circle), `(x)` failed (Error icon), `(-)` skipped. The step list
appears only for jobs with 2+ steps; a single-step operation goes straight to the phase block.

**A - running, network step, cancellable (pull with local changes)**
```
+-- Pull - small -------------------------------------------- [X] --+  caption themed by the core
|  12                                                               |
|  [PullIcon20]  Pull...                                            |  row 24: icon 20, fonts.Bold, Text
|                small  -  main  -  origin                          |  row 16: Normal, Text2 (x = 12+20+8)
|  16                                                               |
|  (v)  Put local changes aside                                     |  rows 22: glyph 16 + 8 + Normal
|  (>)  Get changes from origin                                     |  running row: Bold, Text
|  ( )  Merge them into main                                        |  pending: Text2
|  ( )  Bring back local changes                                    |
|  10                                                               |
|  Downloading objects                                       45 %   |  row 16: Normal Text; % right-aligned
|  6 [=====================..................................]      |  bar 6 high, full content width
|  6 450 of 1,000  -  1.20 MiB  -  2.00 MiB/s        0:12 elapsed   |  row 16: Normal, Text2
|  20                                                               |
|  [Show Output]                       [Run in Background] [Cancel] |  26 high
|  12                                                               |
+-------------------------------------------------------------------+   ~ 520 x 278 client
```
Before the first progress line of a network step the phase line reads *Contacting origin...*
with an indeterminate (marquee) bar and the detail line shows only the elapsed time.

**B - running, write step (commit with a pre-commit hook, single step)**
```
|  [CommitIcon20]  Commit...                                        |
|                  small  -  main                                   |
|  Committing                                                       |
|  [....=======.............................................]      |  marquee (no percent from git)
|  No output from Git for 0:15.                       0:42 elapsed  |  appears after 15 s of silence
|  (i) This step cannot be stopped safely. It finishes on its own.  |  Info icon 16, Text2
|  [Show Output]                       [Run in Background] [Cancel] |  Cancel disabled
```

**C - waiting for a credential helper's window**
```
|  (>)  Get changes from origin                                     |
|  Waiting for you to sign in in another window.                    |  Text; marquee bar
|  [....=======.............................................]      |
|                                                     0:09 elapsed  |
|  [Show Output]  [Show Sign-in Window]   [Run in Background] [Cancel] |
```

**D - failed (output expanded; also the view *Details* opens)**
```
+-- Push - small -------------------------------------------- [X] --+
|  [Error20]  Push failed.                                          |  icon tinted BannerIcon[gbkError]
|             The server refused the push: protected branch.        |  headline, Normal Text, wraps
|  (x)  Send main to origin                                         |
|  10                                                               |
|  +-------------------------------------------------------------+  |  Mono (Consolas), read-only,
|  | > git push --progress --end-of-options origin main          |  |  core-themed edit like the
|  | Enumerating objects: 5, done.                               |  |  Command Log; 10 lines = 160;
|  | remote: error: GH006: Protected branch update failed ...    |  |  wraps; auto-scrolls unless
|  | ! [remote rejected] main -> main (protected branch hook)    |  |  the user scrolled up
|  +-------------------------------------------------------------+  |
|  [Hide Output] [Copy Output]                             [Close]  |  Close default
+-------------------------------------------------------------------+
```
With a kept stash, a warning line (Warning icon, `Warning` colour) sits under the headline:
*Your local changes are kept in the stash ...* (reuse `IDS_E_STASHKEPT`).

**E - finished with a server message** (stays open): heading *Push finished.* with the check icon
tinted `BannerIcon[gbkSuccess]`, sub-line *The server sent a message.*, output expanded and
scrolled to the first `remote:` message line, buttons `[Hide Output] [Copy Output] ... [Close]`.

**F - the strip (32 DIP, as today)**
```
| [PullIcon16] Pull... - Step 2 of 4 - Downloading objects 45 %  [====....] 120x4  0:12   [Details] [Cancel] |
| [Check16]  Pull finished.                                                    [Show Message]  [x]         |  4 s, success colours
| [Error16]  Push failed. The server refused the push: protected branch.   [Details] [Copy]  [x]        |  as today
```
*Cancel* is omitted from the strip during a non-cancellable step (a band has no disabled state).

**Content rules.** Output keeps the last 500 lines; a `\r`-terminated line replaces the previous
line (terminal behaviour), so a transfer is one moving line plus its `, done.` line. Each step's
command is printed as `> git ...` (redacted, as in the Command Log). Every line passes through
`SalGitRedact`. UI updates are coalesced to <= 10 per second (D7); the elapsed clock ticks at 1 Hz
(`m:ss`, `h:mm:ss` past an hour).

**Estimate: do not show one.** Git reports per-phase object counts, not total bytes; phases and
their durations are not known in advance (server-side counting, delta resolution and checkout do
not correlate with transfer), and *Receiving objects* percent counts objects, so one large blob at
the end makes any time estimate lie. Show the honest trio instead: phase percent, transferred size
with speed, elapsed time. No overall percentage across steps either (the bar restarts per phase,
and the phase name next to it says why).

---

## 4. Visual spec

- **Window.** Built like `CGcForm` (a dialog from the same layout code, made modeless with
  `CreateDialogIndirectParam`), `SalamanderGeneral->ThemeApplyToDialog`, `MultiMonCenterWindow`
  over the owner, `SplSetWindowTitleW`. Body, buttons, edit and caption colours come from the core's
  dialog theme, exactly as the Pull / Clone / Command Log dialogs (shots `dlg_pull.png`,
  `dlg_clone_dark.png`, `cmdlog_dark.png`). Not the plug-in's `BgChrome` - it must look like the
  window's other dialogs, not like a pane.
- **Fonts.** `GcFonts(dpi)`: heading `Bold`, everything else `Normal`, output `Mono`. No `Big`, no
  `Small` (that one is for sidebar section headers).
- **Colours (plug-in palette, `GcPal()`).** Secondary text `Text2`; running-step dot `Accent`;
  pending circle `Line`; state icons tinted `BannerIcon[gbkSuccess | gbkError | gbkWarning | gbkInfo]`;
  kept-stash line `Warning`. Contrast: Dark `Text2 #969696` on the dialog grey ~5:1, Light `#6D6D6D`
  on `#F0F0F0` ~4.9:1 - both pass 4.5:1.
- **Bar.** A real `msctls_progress32` (accessibility for free) handled by the core's rule
  (`themes.cpp:1267`): Light = the native themed bar, Dark = classic with `COLOR_HIGHLIGHT` on
  `COLOR_BTNSHADOW`, the same as the core's own copy dialogs. 6 DIP high in the window, 4 DIP in the
  strip (a new band item kind, owner-painted `Accent` on `Line`, no MSAA need - the window has it).
  Indeterminate = `PBS_MARQUEE` (verify it animates under the classic Dark style; fallback: paint).
- **Icons.** Operation icons exist (`Pull`, `Push`, `Fetch`, `Commit`, `Merge`, `Checkout`, `Stash`,
  `Tag`, `Branch`, `Discard`, `Refresh`; fallback `Repo`), state icons exist (`Error`, `Warning`,
  `Info`, `Close`, `Copy`). **One new icon:** Fluent 2 *Checkmark Circle* 20 regular as `Success.svg`
  + `dark/Success.svg`, `IDR_GCI_SUCCESS` (next free id 3047), used for the success heading, the
  strip's success band and done steps (16 DIP). Drawn with `GcDrawIconTinted`.
- **High Contrast.** The palette's HC branch already maps to system colours; icons tinted `Text`
  (not the banner tints), the bar `COLOR_HIGHLIGHT`, no fills behind the step glyphs; every state
  readable from its word.
- **DPI.** Per-monitor v2: `WM_DPICHANGED` relays out with `GcFonts(newDpi)` and the suggested
  rect (as `CGcForm` does); icons re-rasterized per size. Check at 100 / 150 / 200 % and with the
  window dragged to a monitor of another scale. Mixed DPI: the window is created at the owner
  monitor's DPI.
- **Placement and size.** Centered on the owner's window rect, clamped to the owner monitor's work
  area. A position the user dragged is kept (relative to the owner) for the session. Max size = the
  work area. Expanded output adds 10 + 160 DIP and makes the window vertically resizable (output
  grows); the expanded/collapsed choice is remembered in the configuration.

---

## 5. Wording (English; buttons Title Case with mnemonics like `IDS_BTN_*`, messages sentence case)

Reuse: `IDS_ST_RUNNING "%s..."` (heading while running), `IDS_P_FAILED "%s failed."`,
`IDS_P_CANCELLED "%s was cancelled."`, `IDS_P_DETAILS`, `IDS_P_COPY`, `IDS_P_CLOSE`,
`IDS_P_CANCEL` (strip), `IDS_E_STASHKEPT`, `IDS_OP_*` names. Free slots in already used bundles:
1709-1719 and 1726-1739 (25); the phase names may take a new bundle (adding is fine, rule 084).

| Proposed id | English | Use |
|---|---|---|
| IDS_PW_TITLE | `%s - %s` (op, repository) | window title (the frame uses `name - Git Client` with an em dash; keep the same dash) |
| IDS_PW_DONE | `%s finished.` | success heading, strip band |
| IDS_PW_CANCELLING | `Cancelling...` | heading + disabled button text |
| IDS_PW_STEPOF | `Step %d of %d` | strip; accessible step names |
| IDS_PW_ELAPSED | `%s elapsed` | detail line |
| IDS_PW_COUNT | `%s of %s` | detail: `450 of 1,000` (locale grouping) |
| IDS_PW_CONTACT | `Contacting %s...` | network step before the first progress line (remote name) |
| IDS_PW_SILENT | `No output from Git for %s.` | after 15 s of silence |
| IDS_PW_SIGNIN | `Waiting for you to sign in in another window.` | helper window detected |
| IDS_PW_NOCANCEL | `This step cannot be stopped safely. It finishes on its own.` | write step note |
| IDS_PW_MESSAGE | `The server sent a message.` | success with `remote:` / hook lines |
| IDS_PW_BTN_BG | `Run in &Background` | default while running |
| IDS_PW_BTN_SHOWOUT / HIDEOUT | `Show &Output` / `Hide &Output` | toggle |
| IDS_PW_BTN_COPYOUT | `Co&py Output` | copy the whole (redacted) output |
| IDS_PW_BTN_CANCEL | `C&ancel` | the window's Cancel: `IDS_BTN_CANCEL` has no mnemonic because Esc is Cancel elsewhere; here Esc hides, so Cancel needs its own key |
| IDS_PW_BTN_SIGNIN | `Show &Sign-in Window` | brings the helper window forward |
| IDS_PW_BTN_SHOWMSG | `Show Message` | strip, success with message (band: no mnemonic) |
| IDS_M_OPPROGRESS | `Operation &Progress` | View menu (enabled while an operation runs or a result is pending) |
| IDS_PW_ST_PUTASIDE | `Put local changes aside` | step: stash push |
| IDS_PW_ST_RESTORE | `Bring back local changes` | step: stash pop (also after a cancel) |
| IDS_PW_ST_GET | `Get changes from %s` | step: fetch / the fetch of a pull |
| IDS_PW_ST_INTEGRATE | `Merge them into %s` / `Rebase %s onto them` | step: merge / rebase (decision 4) |
| IDS_PW_ST_SEND | `Send %s to %s` | step: push (branch, remote) |
| IDS_PW_ST_SWITCH | `Switch to %s` | step: checkout |
| IDS_PW_ST_SKIPPED | `skipped` | accessible name suffix |
| IDS_PW_OPT_SHOW | `Show a progress &window for operations that take longer` | Options check box (decision 3) |

Pin in `translations/ui-overrides.json` every string holding a Git term (stash, rebase, merge, the
phases), as 449 did for command names (DeepL translates them).

---

## 6. Phase names

**Map the known ones to translated strings, fall back to Git's text verbatim**, prefix server-side
phases. A pure table in `salgitparse.h` (`SalGitPhaseKind(phase) -> enum`, saltests) - unknown text
is shown as is, so a newer Git never shows a blank. The output keeps Git's original English line,
so a search engine still finds it. Only lines that carry a percent, a count or a known phase name
update the phase (fixes D6); everything else is output.

| Git prints | Shown (English) |
|---|---|
| Enumerating objects | Finding objects |
| Counting objects | Counting objects |
| Compressing objects | Compressing objects |
| Writing objects (push) | Uploading objects |
| Receiving objects | Downloading objects |
| Resolving deltas | Resolving deltas |
| Unpacking objects | Unpacking objects |
| Checking connectivity | Checking the received objects |
| Updating files | Updating files |
| Filtering content | Filtering content |
| Uploading LFS objects / Downloading LFS objects | Uploading Git LFS files / Downloading Git LFS files |
| Refreshing index | Refreshing the index |
| `remote: <phase>` | `Server: <mapped phase>` (`IDS_PW_SERVER "Server: %s"`) |

Write steps get the progress too: add `--progress` where the command has it (checkout / switch,
merge, pull already), `GIT_LFS_FORCE_PROGRESS=1` for `git lfs` and for steps whose filters run LFS;
attach the output collector to every class, not only `gccNetwork`.

---

## 7. Open decisions for the maintainer (with my answer)

1. **Failure of an operation whose window never appeared (under 1.5 s): window or strip?**
   *Recommend: the window's error view, activated when the Git window is foreground* - a failure
   must be read, the strip is exactly the "easy to miss" place; questions owned by `After`
   handlers (push rejected, pull diverged) keep their own dialogs instead.
2. **Stay open on success when Git printed a message?** *Recommend: yes*, but only for real
   messages (non-progress `remote:` lines, hook output, `hint:` / `warning:`); GitHub's "Create a
   pull request ... visiting: <url>" counts - it is the link people want. Other successes close
   after 1.5 s.
3. **Threshold and opt-out.** *Recommend: 1.5 s, one Options check box "Show a progress window for
   operations that take longer" (on by default)*; off = strip only, failures still open the error
   view (decision 1). No per-operation settings.
4. **Make the cancel boundary of a pull real.** One `git pull` process both fetches (safe to kill)
   and merges / rebases (not safe). *Recommend: run pull as two steps - `fetch` (network,
   cancellable) then `merge` / `rebase` against the upstream (write, not cancellable)* - which also
   gives the step list its truth. Needs a short engine check that `pull.rebase`, `--ff-only`,
   fork-point and explicit remote/branch behave the same. Fallback: keep one process and make the
   whole pull non-cancellable once its stdout shows the merge (`Updating`, `Merge made by`,
   `Successfully rebased`) - fragile, not preferred.
5. **Esc in the Git window cancelling the running operation (D9).** *Recommend: remove it*; Esc in
   the progress window hides it; cancelling needs the explicit button (strip or window).

---

## 8. Checklist for the UI review rounds (screenshots + probe rows)

Probe seams: a slow transport through `GIT_SSH_COMMAND` / a `file://` remote with `--no-local` and
a large fixture for real phases; a trusted fixture with a `pre-commit` hook that sleeps 20 s for a
long write step; a fake credential helper that opens a window for the sign-in state.

Behaviour
- [ ] Stage of one file (< 400 ms): neither the strip nor the window appears; the lists do not move.
- [ ] Pull taking > 1.5 s: the window appears at 1.5 s +/- 0.2 s, centered on the Git window, and the
      Git window keeps keyboard focus (typing continues in the commit box).
- [ ] Window not in Alt+Tab, no taskbar button, not topmost (another app's window covers it).
- [ ] Before the first progress line: `Contacting origin...`, marquee moving, clock ticking.
- [ ] Multi-step pull: 4 rows; done/running/pending glyphs correct at each step; a skipped pop
      shows `(-)`.
- [ ] Phase line shows mapped names; `Server: ` prefix for `remote:` phases; a `hint:` line never
      becomes the phase.
- [ ] Detail line shows `n of m - size - speed` exactly as Git's numbers; no time estimate anywhere.
- [ ] Hook write step: Cancel disabled, the note visible, after 15 s `No output from Git for 0:15.`
- [ ] Cancel during the fetch step: `Cancelling...`, then the pop step runs, the result says
      cancelled, no message box; the local changes are back in the work tree.
- [ ] Cancel is never enabled during stash push, stash pop, merge, rebase, commit, checkout.
- [ ] Run in Background / Esc / X hide the window; the strip continues; *Details* reopens it
      activated, with the full output so far.
- [ ] Success without message: check state visible >= 1.5 s, then closes; strip disappears.
- [ ] Success with `remote:` message: window stays, output expanded at the message.
- [ ] Failure: error view, failed step `(x)`, output expanded, *Close* default; Close also clears
      the red strip; push-rejected question appears only after the window closed.
- [ ] Two tabs running: two windows, titles name the repositories, second cascaded 24 DIP; after a
      tab switch the strip shows that tab's operation; a finished inactive tab leaves no strip on
      the active one.
- [ ] Minimized Git window: the window hides; failure flashes the taskbar button; restoring shows
      the result.
- [ ] Sign-in seam: `Waiting for you to sign in in another window.` and *Show Sign-in Window*
      brings it forward; hiding our window never hides the helper's.
- [ ] Closing Tandem Commander during an operation follows the existing `IDS_GC_BUSYWNDS` flow;
      unattended close is not blocked by the window.
- [ ] Narrator: window name read on focus; step change and end announced once; percent not chatty.

Pixels (each in Light, Dark, High Contrast; 100 / 150 / 200 %)
- [ ] Margins 12, gaps 10/16/20, buttons 26 high and >= 88 wide, 8 apart, default first; left
      buttons aligned to the left margin.
- [ ] Width 520 at 100 % (780 at 150 %, 1040 at 200 %); no clipped text in any of the 8 languages
      (German / Czech button widths grow, they never cut).
- [ ] Body, caption and buttons identical in colour to `dlg_pull.png` / `dlg_clone_dark.png`.
- [ ] Bar: Light native; Dark flat `COLOR_HIGHLIGHT` on `COLOR_BTNSHADOW`, 6 DIP; marquee animates in
      both; HC bar in the highlight colour.
- [ ] Icons crisp at 20 / 16 DIP in each scale; success icon has its dark variant (no dark-on-dark);
      HC icons in the text colour.
- [ ] Secondary text is `Text2` (`#969696` Dark, `#6D6D6D` Light); running dot `Accent`.
- [ ] Output in Consolas, read-only, wraps, no password visible (fixture URL with `user:pass@`).
- [ ] Moved to a monitor with another scale: relaid out, fonts sharp, no overlap.

# 451 - UX/UI review of the plan (independent, refute-first)

Reviewed 2026-12-04, read-only. Inputs: `spec.md` (with Clarifications), `research/ux-design-proposal.md`, `research.md`
D1-D19, `data-model.md`, `contracts/progress-window.md`; code `gcframe.cpp` (`Progress`, `ShowError`, `UpdateStatusBar`),
`gccommands.cpp` (`CM_B_*`, `CM_ESCAPE`), `gcchrome.cpp` (View menu), `gcdialogs.cpp` (Options), `gcui.*`, `gcicons.h`,
`gen_fluent_git.py`, `lang/lang.rc2`; 449 shots `shots/status_dark`, `dlg_clone_dark`, `dlg_options_light`, `cmdlog_dark`,
`shots_i3/dlg_pull`, `history_protected`, `dlg_push_rejected`, `shots_i4/dlg_05`.

**Verdict.** The concept fits the Git Client: modeless, owned, non-activating; the house dialog style (default first,
bottom right, 520 DIP like Options); the palette and Fluent icons. It is not ready to implement as written. There are
8 MUST findings: the screen-reader announcement does not work, the layout moves under the pointer, the auto-close
timing is wrong after a restore, and spec requirements have no contract text. Severity: **MUST** = contradicts the
spec or breaks the interaction; **SHOULD** = a real UX defect with a cheap fix; **NOTE** = polish.

## MUST

**M1 - The live region announces text that has not changed.** Contract §5 makes the *heading* the polite live region
and raises it on step and phase changes. But the heading reads `Pull...` for the whole run, so Narrator repeats
"Pull..." and never says what changed. A fetch also passes about 6 phases in seconds. *Fix:* a separate status
static (it may be the phase line) is the live region, with the composed text `Step 2 of 4: Download changes from
origin. Downloading objects.` Raise it on a step change, on the end, and on a phase change only after the phase has
lasted 2 s, at most once per 3 s. Never raise it for the percent, the elapsed time, the silence counter or the
detail line. The end text is the heading plus the sub-line.

**M2 - Two notes compete for one note line.** §2 puts the no-cancel reason *and* the 15 s silence note on the note
line. US3-1 and FR-018 need both at once (a commit with a silent hook). *Fix:* the silence note goes into the
**detail line**, on the left where the counts would be (proposal wireframe B). The note line keeps the reason while
running, and the stash-kept warning or the outcome note (M6) after the end.

**M3 - The layout moves under the pointer.** "Height follows the content", while the note line, *Show Window* and
the texts change at step boundaries. A pull goes stash (note) -> download (none) -> merge (note), so the window
grows and shrinks and *Cancel* moves while the user aims at it. `C&ancel` -> `Cancelling...` also widens the
right-hand group. *Fix:*
- while running, the note line keeps its height (empty, no icon);
- the sub-line is one line while running; only the ended state lets the headline wrap (up to 3 lines);
- Cancel is sized from the start for the longer of its two texts in the current language;
- the height changes only on Show / Hide Output and at the end.

**M4 - Auto-close starts too early after a restore or a tab return.** `now - max(ShownTick, EndTick) >= 1500` uses
the *first* show. A run that ends while the Git window is minimised or its tab inactive closes the moment it is
shown again; the spec's edge case requires the countdown to start once the window is actually visible. *Fix:* add
`VisibleSinceTick`, reset on every transition to really visible (window visible, owner not minimised, tab active),
and use `now - max(VisibleSinceTick, EndTick) >= 1500`. A success on an inactive tab is dropped quietly, unless
`HasMessage`; then the tab shows the success band with *Show Message* when it becomes active (S7).

**M5 - The tab's error mark is required but not specified.** FR-022 and the clarify answer need it; the contract
has no visual, accessible name or HC rule. *Fix:* the `Error` icon (16 DIP) replaces the tab's repository icon,
tinted `BannerIcon[gbkError]`, in HC the text colour. Tooltip and accessible name `small — Push failed`
(`IDS_PW_TABFAILED`). The mark is cleared on acknowledgement. State that the view shown on return is **also not
activated**. The error sound and the announcement come once per failure, when the view first appears (for an
inactive tab, on return), never twice.

**M6 - The spec requires items and texts that the contract does not have.**
- *View > Operation Progress* (FR-005) has no string, place, enabled state or target. The proposal's
  `Operation &Progress` clashes with `First &Parent Only` (`gcchrome.cpp:648`). *Fix:* `&Operation Progress` (O is
  free), after *Command Log*. It is enabled while the active tab or a clone has a run and opens that window,
  activated.
- The "Git has not stopped yet" text (FR-019, the 5 s edge case) is missing: add `IDS_PW_NOTSTOPPED`.
- The cancel outcome notes of FR-019 are missing: nothing changed / changes back / clone folder removed. They must
  be **measured, not assumed**: compare the job's refs before and after, which the refresh reads anyway. A push
  killed late may have landed, and so may refs a fetch had already updated. See `IDS_PW_OUT_*` in the wording table.

**M7 - The stash is not named.** FR-019 and US2-2 require the window to name it. `IDS_E_STASHKEPT` literally says
`"Tandem Commander: before ..."`; the real message is `Tandem Commander: before <what> #<token>` (`gcops.cpp:327`).
Its "when the operation is sorted out" does not fit a cancelled run either. *Fix:* a new `IDS_PW_STASHKEPT` with
`%s` = the exact message, on the note line with the `Warning` icon; *Copy Output* includes it.

**M8 - FR-007 asks for "an icon and a word"; the contract gives the word only to screen readers.** On screen, the
step state is a glyph plus a colour, so "skipped" vs "pending" must be decoded from glyphs. *Fix:* a right-aligned
state word in `Text2` on every row except pending rows (`done`, `running`, `failed`, `skipped`), and the same words in
the accessible name. Otherwise amend FR-007; do not leave the two disagreeing.

## SHOULD

**S1 - Title.** `"%s - %s"` uses a hyphen. The Git Client uses an em dash (`IDS_DF_TITLE`, `IDS_L_LOGTITLE`) and puts
the repository first (`IDS_G_REPOSET_TITLE "%s — Repository Settings"`). *Fix:* `"%s — %s"` = repository,
operation (`small — Pull`).

**S2 - `Show &Window` is ambiguous** next to `Show &Output`: it reads as "show this window". *Fix:*
`&Go to That Window` (G is free in both button sets).

**S3 - The pending ring is nearly invisible.** `Line` is #D1D1D1 on #F0F0F0 (1.3:1); in Dark, #464646 is about 1.5:1.
Non-text marks need 3:1. *Fix:* draw the ring in `Text2`.

**S4 - A 20 DIP heading icon will be blurry.** The generator writes icons at their size of use: 16 px, toolbar
24 px. 20 DIP scales a 16 px design off the grid. *Fix:* 16 DIP, as the strip and the banners use, or 20 px sources.
In HC, tint the window's icons with `COLOR_BTNTEXT`: `BannerIcon` there is `COLOR_INFOTEXT`, meant for
`COLOR_INFOBK`, not for the dialog face.

**S5 - Stopping is underspecified, and spec and contract disagree.** US2-1 changes the *button*; the contract the
*heading*. *Fix:*
- heading `Cancelling...`, keeping the operation's icon;
- the button disabled as `Cancelling...`, pre-sized (M3);
- a marquee bar;
- the phase `Waiting for Git to stop...`, and during a restore step `Applying the stashed changes again...` with
  `IDS_PW_RESTORING`;
- after 5 s, `IDS_PW_NOTSTOPPED`;
- the §4 taskbar table gets a Stopping row: `TBPF_INDETERMINATE`.

**S6 - Quick runs get a 4 s green band.** A run that ends between 0.4 and 1.5 s showed the strip but not the window,
so it gets the success band (D9). Every ordinary commit then flashes green and moves the lists twice. *Fix:* the
band only when the user hid the window, when the option is off and the run lasted at least 1.5 s, or when a message
was seen. Otherwise the strip just goes.

**S7 - A message after a hidden success is lost in 4 s** (GitHub's "Create a pull request" link). *Fix:*
- with `HasMessage`, the band stays until it is closed or the next operation starts;
- *Show Message* opens the ended window, activated, with the output expanded at the first message;
- `The server sent a message.` is wrong for hook output: use `The remote or a hook sent a message. It is shown
  below.`

**S8 - A clone next to a tab's run.**
- Both windows are centred and overlap exactly; the cascade went away with the per-tab rule.
- A clone whose window the user hid has no indicator: the strip shows the tab's run.
- `CM_B_CANCEL` cancels **both** `CloneCancel` and the tab's `OpCancel` (`gccommands.cpp:1220`).

*Fix:* offset the clone's window 24 DIP right and down when a tab's window is visible. While both run, the strip
shows a compact clone item (`Clone 0:42`, *Details*). Every *Cancel* cancels exactly the run it shows. F6 visits the
tab's window, then the clone's.

**S9 - The taskbar loses other tabs' failures and has no success flash.** A failure on tab A while the user is
minimised on tab B shows no red. "A long operation ending while not foreground flashes" (spec edge case) is in
neither the contract nor D10. *Fix:*
- an unacknowledged failure on any tab has priority (`TBPF_ERROR`); otherwise the active tab's run, else the clone's;
- `FlashWindowEx` also on a success after at least 10 s when the Git window is not in the foreground.

**S10 - Define "FrameForeground" and "never over other applications".** Taken literally, the error view never
appears while the user reads the Command Log or a dialog of the Git Client. And a window shown at 1.5 s while
another application is in front must not rise above it. *Fix:*
- foreground = the frame or a window owned by its thread;
- with the frame in the background, insert the window just above its owner (`SWP_NOACTIVATE`), or defer the show
  until the frame is active;
- a probe row with another application in front.

**S11 - Esc in the Git window would acknowledge an unread error view.** `CM_ESCAPE` closes the error panel
(`gccommands.cpp:1227`), and closing either one acknowledges both: an Esc typed in a filter field discards the
non-focused view, the very accident FR-022 guards against. *Fix:* while the view is visible, Esc in the frame does
not acknowledge. Only the view's *Close* / Esc and the panel's close box do.

**S12 - Auto-close during a drag or a hover** ends a drag abruptly (modal move loop). *Fix:* `WM_ENTERSIZEMOVE` sets
`Interacted`; the pointer over the window pauses the countdown, as toasts do.

**S13 - A new operation while the last result is unacknowledged.** The view does not take the focus, so
Ctrl+Shift+P still starts a push, and the model allows one run per tab. *Fix:* starting an operation acknowledges
the tab's previous result (view, panel, taskbar red). NOTE-level: an operation refused with `IDS_E_BUSY` opens the
running window, activated, instead of a message box.

**S14 - The option's label is vague and hides a rule.** "...that take longer": than what? And failures still show.
*Fix:* on General, after *Reopen the repository tabs*, the check box `Show a progress &window for long operations`
(W is free there), with the hint in `Text2`: `Failures are always shown. The bar at the bottom of the Git window
shows the progress either way.`

**S15 - No-cancel notes.** A one-step run shows no steps, yet `IDS_PW_NOCANCEL` says "This step": add
`IDS_PW_NOCANCEL1`. FR-017 requires the window to say *why* a pull is one step: name the setting in
`IDS_PW_NOCANCEL_PULL` (`%s`, for example `submodule.recurse`).

**S16 - Step titles should use the Git Client's own words.** The Pull dialog says "&Stash local changes first and
apply them again afterwards" (`IDS_G_PULL_STASH`), and the kept note says "stash". "Put local changes aside" /
"Bring back local changes" break the link to "your changes are in the stash". *Fix:* the titles in the wording
table.

**S17 - `Working...` does not meet FR-008**, which asks for a text for "a hook running". *Fix:* a silent write step
shows its own progressive phase (`Committing...`, `Checking out %s...`). When the repository is trusted, the step
has a hook configured (`pre-commit` / `commit-msg`, `pre-push`, `post-checkout`, `post-merge`) and Git has printed
nothing for 1 s: `Running the repository's hooks...`. `Working...` stays only as the fallback.

**S18 - Operation names as headings.** `IDS_OP_LFS "Git LFS"` gives `Git LFS...` / `Git LFS finished.`: which
operation? *Fix:* the menu names without the mnemonic (`GcNoMnemonic(IDS_M_LFS_FETCH)` = `Fetch LFS Content`), and
for Undo the undone operation: `Undo %s`, as `IDS_M_UNDO_NAMED` does.

**S19 - The strip jitters.** The label changes width on every update, so the 120 DIP bar and the elapsed time move;
when *Cancel* disappears for a write step, *Details* shifts. *Fix:* a fixed right-hand group
`[bar][elapsed][Cancel][Details]` with *Details* last and anchored. The label takes the rest and is shortened at a
whole character, with a tooltip.

**S20 - Success questions under a live window.** D10 runs `After(r)` before the success state, with the window
visible. A modal question disables the owner but not this owned window, so *Run in Background* stays clickable:
reentrancy, and it contradicts FR-023. *Fix:* hide the window before `After` on success too, or disable it inside
`CGcModalScope`.

**S21 - F6 is undiscoverable.** *Fix:* the end announcement ends with `Press F6 to read the details.`
(`IDS_PW_F6HINT`). F6 into the error view focuses the output (read-only; Enter is still *Close*).

**S22 - The binding checklist (proposal §8, FR-031) is outdated:** it still checks "second window cascaded 24 DIP"
and activated error views. *Fix:* update it to the per-tab rule and the non-activated view, and add rows for M1-M8
and S5-S13.

## NOTE

- **N1** Use ASCII `...` in strings; `lang.rc2` has no `…`. The spec's `…` is prose only.
- **N2** `"45 %"` is hard-coded (`gcframe.cpp:1782`); English writes `45%`. Use `IDS_PW_PERCENT "%d%%"` so each
  language decides.
- **N3** The output's `> git ...` differs from the Command Log's `git ...`. Fine, but say so in the contract.
- **N4** The icon of each operation is unspecified. Proposed map: Fetch / Pull / Push / Commit / Checkout / Stash /
  Tag / Branch as named; Merge for merge, rebase, cherry-pick and revert; Clone -> `Repo`; LFS -> Pull / Push by
  direction; fallback `Repo`. Avoid `Discard` (a red arrow) for Undo: it reads as an error. `Commit` (green add
  circle) and `Success` (green check circle) look alike at 16 DIP; acceptable, the text differs.
- **N5** Long step lists (Undo, commit + push + LFS): show at most 8 rows and fold the leading done rows into
  `Steps 1-4 done`. The ids 4520-4539 already cap the list at 20.
- **N6** An existing clash on Options > General: `&Refresh automatically` and `&Recent repositories remembered` both
  use R. The page is touched anyway: `Re&cent` (severity <= 5, fix it here).
- **N7** In HC, `Text2` is chosen against `COLOR_WINDOW`, but the window's face is `COLOR_BTNFACE`. Check against
  the face, or use `COLOR_BTNTEXT`.
- **N8** The §1 table of differences misses that the red strip **stays** while the error view is open (the proposal
  hid it) and the move of the live region. Keeping the strip is right (an anchor if the view is dragged away);
  record it.
- **N9** `Contacting %s...` for a clone: the host (`github.com`), not the whole URL.
- **N10** The status bar, the strip and the heading all say `Pull...`; acceptable, each is the others' fallback.
- **N11** Tab order: output -> left buttons -> right buttons. *Details* focuses the default button, F6 the output;
  the bar is never a tab stop.
- **N12** The taskbar bar restarts at each phase (100 % -> 0 %); acceptable, the step list explains it.
- **N13** With `IsDialogMessage` first (D1), the frame's accelerators are dead while the window has the focus.
  Handle F6 in the dialog; pass Ctrl+Tab to the frame, which hides the window by the tab rule.

## Wording (English; buttons Title Case with mnemonics, messages sentence case, ASCII `...`)

Pin = holds a Git term; pin it in `translations/ui-overrides.json`.

| Id | English | Pin |
|---|---|---|
| IDS_PW_TITLE | `%s — %s` (repository, operation) | |
| IDS_PW_DONE / IDS_PW_CANCELLING | `%s finished.` / `Cancelling...` | |
| IDS_PW_MESSAGE | `The remote or a hook sent a message. It is shown below.` | yes |
| IDS_PW_STEPOF / IDS_PW_STEPACC | `Step %d of %d` / `Step %d of %d, %s: %s` (state word, title) | |
| IDS_PW_SW_DONE / _RUNNING / _PENDING / _FAILED / _SKIPPED | `done` / `running` / `waiting` / `failed` / `skipped` | |
| IDS_PW_ST_STASH / IDS_PW_ST_UNSTASH | `Stash local changes` / `Apply the stashed changes again` | yes |
| IDS_PW_ST_DOWNLOAD / IDS_PW_ST_FETCH | `Download changes from %s` (pull step 1) / `Fetch from %s` (several remotes) | / yes |
| IDS_PW_ST_MERGE / _REBASE / _FF | `Merge %s into %s` / `Rebase %s onto %s` / `Fast-forward %s to %s` | yes |
| IDS_PW_ST_PULL1 / IDS_PW_ST_PUSH | `Pull %s into %s` (one-step fallback) / `Push %s to %s` | yes |
| IDS_PW_ST_COMMIT / _CHECKOUT | `Commit to %s` / `Check out %s` | yes |
| IDS_PW_ST_CLONE / _SUBMOD | `Clone into %s` / `Clone the submodules` | yes |
| IDS_PW_ST_LFSDOWN / _LFSUP / _LFSCHECKOUT / _LFSPRUNE | `Download Git LFS files` / `Upload Git LFS files` / `Check out Git LFS files` / `Prune old Git LFS content` | yes |
| IDS_PW_ST_UNDO; one-step runs | `Undo %s`; a one-step run shows the operation's name and no row | |
| IDS_PW_PH_* (D7) | as in D7, **plus `Rebasing commits`** (in D6's enum, missing in D7) | yes |
| IDS_PW_SERVER / IDS_PW_CONTACT | `Server: %s` / `Contacting %s...` | |
| IDS_PW_WAITWND | `Git is waiting for you in another window.` | |
| IDS_PW_PH_COMMITTING / _CHECKINGOUT / _MERGING / _REBASING / _STASHING / _UNSTASHING | `Committing...` / `Checking out %s...` / `Merging...` / `Rebasing...` / `Stashing local changes...` / `Applying the stashed changes again...` | yes |
| IDS_PW_PH_HOOKS / IDS_PW_PH_WORKING | `Running the repository's hooks...` / `Working...` | yes / |
| IDS_PW_STOPPING / IDS_PW_NOTSTOPPED | `Waiting for Git to stop...` / `Git has not stopped yet. Still waiting for it to end...` | |
| IDS_PW_RESTORING | `Your local changes are brought back before it stops.` | |
| IDS_PW_COUNT / IDS_PW_ELAPSED / IDS_PW_PERCENT / IDS_PW_SILENT | `%s of %s` / `%s elapsed` / `%d%%` / `No output from Git for %s.` | |
| IDS_PW_NOCANCEL / IDS_PW_NOCANCEL1 | `This step cannot be stopped safely. It finishes on its own.` / `This operation cannot be stopped safely. It finishes on its own.` | |
| IDS_PW_NOCANCEL_PULL | `This pull cannot be stopped safely because of the repository's setting %s. It finishes on its own.` | yes |
| IDS_PW_STASHKEPT | `Your local changes are kept in the stash "%s". Apply it from Stashes in the sidebar to get them back.` | yes |
| IDS_PW_OUT_NOCHANGE / _RESTORED | `Nothing was changed in this repository.` / `Your local changes are back in the working tree.` | / yes |
| IDS_PW_OUT_PARTIAL / _PUSHMAYBE | `Some remote branches were updated before it stopped.` / `The push may have reached the remote before it stopped. The history shows what the remote has now.` | yes |
| IDS_PW_OUT_CLONEGONE | `The folder %s was removed.` | |
| IDS_PW_BTN_BG / _CANCEL / _GOTO | `Run in &Background` / `C&ancel` / `&Go to That Window` (running: O, G, B, A) | |
| IDS_PW_BTN_SHOWOUT / _HIDEOUT / _COPYOUT / _CLOSE | `Show &Output` / `Hide &Output` / `Co&py Output` / `&Close` (ended: O, P, C) | |
| IDS_PW_SHOWMSG | `Show Message` (strip; bands carry no mnemonic) | |
| IDS_M_OPPROGRESS | `&Operation Progress` (View, after Command Log) | |
| IDS_G_O_PROGRESSWND / _HINT | `Show a progress &window for long operations` / `Failures are always shown. The bar at the bottom of the Git window shows the progress either way.` | |
| IDS_PW_TABFAILED / IDS_PW_F6HINT | `%s — %s failed` (tab tooltip and name) / `Press F6 to read the details.` | |

Reused unchanged: `IDS_ST_RUNNING`, `IDS_P_FAILED`, `IDS_P_CANCELLED`, `IDS_P_DETAILS`, `IDS_P_COPY`, `IDS_P_CANCEL`,
`IDS_OP_*`. The subject line joins source and target with `→` (`main → origin/main`; a clone
`github.com/team/x → D:\src\x`), and ` · ` separates the repository from the subject, as in the strip.

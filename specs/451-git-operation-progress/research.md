# 451 — Research and design decisions

Sources: `research/current-state.md` (the code today), `research/ux-design-proposal.md` (the
independent UX/UI proposal, cited [UX §n]), `research/pull-two-step.md` (experiments with Git on
the two-step pull, cited [PULL §n]), the 449 record (`specs/449-git-client-plugin/`), and
`specs/FEATURE-HISTORY.md` entry 449.

Each decision has the form: **Decision** — Rationale — Alternatives considered.

## D1 The window: a modeless dialog of the Git window's thread

**Decision.** A new class `CGcProgressWnd` (`gcprogress.cpp/.h`). It is a modeless dialog made
from a minimal in-memory template (`CreateDialogIndirectParamW`), the same way `CGcForm::Show`
builds its modal ones:
- it gets the dialog manager's frame, font handling, `IsDialogMessage` keyboard and the core's
  `ThemeApplyToDialog` theming;
- it is owned by the Git window: no taskbar button, not in Alt+Tab, minimised with the owner;
- it is never topmost;
- it is shown with `SW_SHOWNOACTIVATE`.

The frame thread's message loop (`CGcFrameThread::Body`) calls `IsDialogMessageW` for a visible
progress window before the accelerators.

Rationale: constitution VI (standard themed controls, the house dialog style); `CGcForm`'s layout
metrics (12 DIP margin, 10 DIP gap, 26 DIP buttons, 8 DIP apart) reused [UX §3]. A dialog keeps
Tab / Enter / Esc / mnemonics working.

Alternatives considered:
- `CGcForm` as is: it is modal and built for fields, so rejected.
- An owner-drawn custom window: no free keyboard handling or accessibility, so rejected.

## D2 One run object per operation, one window per run, the window belongs to its tab

**Decision.** `CGcOpRun` (shared, `gcprogress.h`) holds everything about one running operation:
- the operation, the repository, the subject line, and the steps with their classes and states;
- a mutex-guarded progress snapshot and the output buffer that the worker writes;
- the cancel request, the timing and the outcome.

Where runs live:
- each `CGcTabRepo` holds at most one (`Run`);
- the frame holds the clone's (`CloneRun`).

The window (`CGcProgressWnd`) is created when the run first needs to be shown and destroyed with
the run's acknowledgement.

On a tab switch, the window of the old tab is hidden (its *user state*, visible or background, is
kept) and the window of the new tab is shown again if the user left it visible (clarify answer,
FR-004). The clone's window ignores tab switches.

Rationale: fixes D1 / D2 (the strip and the window always read the active tab's run); the
clarify answer.

Alternative considered: one window that swaps its content on a tab switch. It is clarify option
C, which was rejected.

## D3 Progress flow: the worker writes a snapshot, a UI timer reads it

**Decision.** The worker's `OnProgress` / stderr reader updates `CGcOpRun` under its mutex: the
parsed progress and the output lines (`\r` replaces the last line). It sets a dirty counter and
posts nothing.

One frame timer (`GC_TIMER_PROGRESS`, 100 ms) runs while any run exists. It:
- updates the visible window, the strip and the taskbar button when the dirty counter changed;
- updates the elapsed clock once a second;
- drives the appearance delays (strip 0.4 s, window 1.5 s), the minimum visible time, the success
  auto-close (1.5 s) and the silence note (15 s);
- refreshes the "waiting in another window" detection once a second during a silent network step.

Rationale: at most 10 updates a second by construction, which fixes D7. No `GcPostAsync` per
progress line, so no queue growth on a fast stream. Inactive tabs keep their state.

Alternatives considered:
- Coalescing posted messages: needs bookkeeping per message.
- A timer per window: windows do not exist before 1.5 s.

## D4 Steps carry their own class — cancelling is decided per step

**Decision.** `CGcJobStep` gets three fields:
- `Class` (`gccRead` / `gccNetwork` / `gccWrite`; by default the job's class);
- `Title` (an `IDS_PW_ST_*` text with its parameter);
- `Restores` (true for a stash pop that brings back what the job put aside).

`GcStashPushStep` and `GcStashPopStep` are always `gccWrite`, and the pop step has
`Restores = true`. Each step's `run.Cancel` is `nullptr` for a `gccWrite` step, so a write step is
never killed. That fixes D3: today a network job passes its cancel to its stash and merge steps.

The run's *Cancel available* = the current step's class is not `gccWrite` and the run is not
already stopping. The strip shows *Cancel* only then, and the window keeps the button disabled
with the reason (FR-016, D5).

After a **cancel**, or a **failure of a network step**, the job skips the remaining steps except
those with `Restores`. The user's changes come back into the working tree, and nothing local has
moved since they were put aside, so the pop cannot conflict. After a failure of a write step
nothing more runs, as today. `IDS_E_STASHKEPT` tells where the changes are, and the diverged-pull
flow of 449 keeps its stash token. That fixes D4.

`RunOpSeq` / `RunOp` (simple runs) become one-step or n-step runs of the same model. `RunOp` with
input now passes the cancel for non-write classes. That fixes the second *Cancel* defect of
`research/current-state.md`.

Rationale: FR-016, FR-019, decisions Q2 / Q3, 449 Q011 / WF-Q45.

Alternative considered: keeping the class per job and disabling *Cancel* for whole jobs with any
write step. Then a pull with local changes could never be cancelled, so rejected.

## D5 The two-step pull (Q2) and its fallback (clarify)

**Decision.** `GcRunPull` builds `fetch` (network, cancellable) + `merge` / `rebase` (write) steps
when the pure rule `SalGitPullPlan` (in `src/common/salgitprogress.h`, saltests) says the
repository's configuration is reproduced exactly. Otherwise it builds one `git pull` step of
class `gccWrite`: not cancellable, with the reason `IDS_PW_NOCANCEL_PULL`.

The rule's inputs are read on the worker before the steps run (`git config --get` / `--get-all`
of the keys the rule names). The rule, its keys and the exact argument lists are in
`contracts/git-steps.md`, with the evidence in [PULL]. The diverged-branches question of 449
(FR-077) keeps working: the integrate step's refusal is recognised by the existing
`SalGitPullDiverged`, extended where [PULL] shows a different message.

Rationale: the maintainer's Q2 answer, and clarify answer 1 (one pull when equality is not
proven).

Alternative considered: making the single pull non-cancellable once its stdout shows the merge.
It is fragile and was rejected with Q2.

## D6 Progress lines and phases: one pure header

**Decision.** A new header `src/common/salgitprogress.h` (saltests), header-only as the shared
rule set of the plug-in:

- `SalGitProgressClassify(line)`: decides whether a stderr piece is progress, which phase (enum
  for the known names: Enumerating, Counting, Compressing, Writing, Receiving, Resolving,
  Unpacking, Checking connectivity, Updating files, Filtering content, LFS upload / download,
  Refreshing index, Rebasing), whether it comes from the server (`remote: `), percent, done /
  total counts, amount, rate and `done`.
  - Only a known phase name, or a `Name: NN% (a/b)` / `Name: a, done.` shape, is progress.
  - `hint:`, `warning:`, `error:`, `fatal:`, `CONFLICT (...)`, `Auto-merging` and the like are
    output, never the phase. That fixes D6.
- `CSalGitOutputBuffer`: keeps the last N lines; a `\r`-terminated piece replaces the last line;
  credentials are redacted (`SalGitRedact`); it records whether a *message* was seen. A message is
  a `remote:` line that is not progress, hook output, `hint:` or `warning:`.
- `SalGitFormatElapsed(ms)` → `m:ss` / `h:mm:ss`.
- `CSalGitProgressTiming`: the pure timing decisions (show the strip, show the window, close after
  success, silence note) from tick values. It is testable without a clock.
- `SalGitPullPlan(...)`: D5.

The old `SalGitParseProgress` stays, because the background fetch and its saltests use it. The new
code does not call it.

Rationale: CLAUDE.md *Put pure decisions in a header under src/common/ with saltests checks*.

## D7 The phase names shown

**Decision.** Known phases map to translated strings (`IDS_PW_PH_*`), as in [UX §6]: *Finding
objects*, *Counting objects*, *Compressing objects*, *Uploading objects*, *Downloading objects*,
*Resolving deltas*, *Unpacking objects*, *Checking the received objects*, *Updating files*,
*Filtering content*, *Uploading Git LFS files*, *Downloading Git LFS files*, *Refreshing the
index*. A server phase is shown as `Server: <phase>` (`IDS_PW_SERVER`). An unknown phase name is
shown as Git printed it.

Phases in which Git prints nothing have their own texts:
- `Contacting <remote>...`: a network step before its first progress line;
- `Working...`: a write step;
- `Git is waiting for you in another window.`: D8.

The output keeps Git's English line verbatim.

## D8 "Waiting in another window" — generic, by the job's processes

**Decision.** `GcRun` publishes its job object handle through `CGcRun::Watch`, a shared
`CGcRunWatch` with a duplicated handle and a lock. While a network or read step has printed
nothing for 1 s, the UI timer (once a second) lists the job's processes
(`QueryInformationJobObject(JobObjectBasicProcessIdList)`) and looks for a visible, enabled,
unowned top-level window of one of them (`EnumWindows`).

If it finds one:
- the phase line says *Git is waiting for you in another window.*;
- a *Show Window* button brings that window to the front (`SetForegroundWindow` is allowed: the
  click is the user's input).

The text is generic because the window may be a sign-in prompt, a passphrase prompt or a hook's
dialog. The plug-in does not set `GCM_MODAL_PARENTHWND`: its value format could not be verified
without Git Credential Manager on the probe machine (recorded as owed to a person).

Rationale: FR-008, US1 scenario 5; never claims a sign-in it cannot know.

## D9 The strip

**Decision.** `CGcFrame::Progress` / `EndProgress` are replaced by `UpdateProgressStrip()`, which
renders the active tab's run (or the clone's):
- icon, `Pull... · Step 2 of 4 · Downloading objects 45 %`, the elapsed time;
- *Details* (opens the window, activated);
- *Cancel* only when the current step is cancellable.

The strip appears 0.4 s after the start (FR-002). On success, when the window is not visible: a
success band (`gbkSuccess`, check icon, `… finished.`) for 4 s, with *Show Message* when a message
was seen. On cancel: an info band `… was cancelled.` for 4 s. The error panel of 449 stays: closing
the error view dismisses it and vice versa (FR-022).

## D10 The end of a run

**Decision.** In the job's completion (UI thread):

1. **Result not OK.** If the progress window exists, it is hidden first. Then `After(r)` runs (449's
   follow-up questions: diverged pull, rejected push). If `After` handled the result, the run ends
   quietly (FR-023). If not:
   - a cancel shows the cancelled state: the window for 1.5 s if it was visible, else the info band;
   - a failure turns the run into the error view, shown without activation when the Git window is
     in the foreground and the tab is active (clarify Q3 of 2026-12-04, FR-022). Otherwise the tab
     gets its error mark and the taskbar button flashes (`FlashWindowEx`, `FLASHW_TRAY |
     FLASHW_TIMERNOFG`).
2. **Result OK.** `After(r)` runs first (as today). Then the success state: the window, if visible,
   shows `… finished.` and closes after 1.5 s visible, unless a message was seen or the user
   interacted with the window. If the window is not visible, the success band is shown.

`ShowInfo(IDS_P_CANCELLED)` (a message box) is gone (D8 of the proposal). The command log and the
refresh are as before.

## D11 Esc, F6 and the keyboard

**Decision.**
- `CM_ESCAPE` no longer cancels an operation; it only closes the error panel, as before (D9 of the
  proposal, FR-020).
- In the progress window:
  - Esc and the close box run *Run in Background* while running and *Close* after the end;
  - Enter is the default button;
  - *Cancel* has its own id and mnemonic (`C&ancel`).
- F6 in the frame (`FocusNextPane`) includes a visible progress window as the last pane, and F6 in
  the window returns to the frame's last focus (FR-026).

## D12 Taskbar progress (clarify answer 4)

**Decision.** `ITaskbarList3` on the Git window, created lazily on the frame thread (OLE is
initialised there). It mirrors the active tab's run, or the clone's:
- `TBPF_NORMAL` with the phase percent;
- `TBPF_INDETERMINATE` while Git reports no numbers;
- `TBPF_ERROR` (with the value 100) after a failure until the error view is closed;
- `TBPF_NOPROGRESS` otherwise.

It updates on the 100 ms timer only when the state changed. A failure of a call is ignored (no
taskbar, Explorer restarting).

## D13 Accessibility

**Decision.**
- The bar is the standard `msctls_progress32` (MSAA role and value). It uses `PBS_MARQUEE` while
  indeterminate; the core's dark theming strips the visual style, so the probe checks that the
  marquee still moves in Dark (classic renderer).
- The heading (operation + state) and the phase line are statics. On a change of step or phase,
  and at the end, the window raises `EVENT_OBJECT_LIVEREGIONCHANGED` on the heading, which is
  marked as a polite live region through `IAccPropServices::SetHwndProp(LiveSetting_Property_GUID)`.
  Percentage changes are never announced.
- Step rows are statics whose text is the accessible name (`Step 2 of 4, running: Get changes from
  origin`); the glyph is drawn beside it. State is given by icon + word, never by colour only.

## D14 Progress options for local steps

**Decision.** Add Git's own progress switches where [PULL §4] shows the command accepts them and
prints to a pipe:
- `checkout` / `switch` `--progress`;
- `merge --progress`;
- `GIT_LFS_FORCE_PROGRESS=1` for `git lfs` steps.

Commands without such a switch run unchanged; their phase is *Working…* with the activity bar and
the silence note. Nothing else in the argument lists changes (FR-030).

## D15 The success icon

**Decision.** A new Git window icon `Success` (Fluent `checkmark_circle`, role `greenduo`, 16 px),
generated by `tools/brand/fluent-icons/gen_fluent_git.py` from the pinned Fluent package
(README's procedure: download, check the SRI hash, unpack). It comes in Light and Dark, and gets
the id `IDR_GCI_SUCCESS` appended to the generated list. The existing icons must regenerate
byte-identical.

Icons used:
- the operation icons that already exist (`Pull`, `Push`, `Fetch`, `Commit`, `Merge`, `Checkout`,
  `Stash`, `Refresh`, ...);
- `Error`, `Info`, `Warning`, and the new `Success`.

## D16 The option

**Decision.** `CGcOptions::ShowProgressWindow` (default TRUE), stored with the other options
(`gcconfig.cpp`). It sits on the Options page *General*, labelled "Show a progress &window for
operations that take longer". When off, the window is not shown for running, succeeded or
cancelled runs; the strip, the taskbar and the error view still work (FR-002). `PRIVACY.md` says
"keeps its options" without listing them, so nothing changes there.

## D17 Strings

**Decision.** New strings go into free ids of the plug-in's existing bundles where possible
(1709–1719, 1726–1739), and the step / phase texts into one new bundle (rule 084: adding a bundle
is fine). Every text holding a Git term is pinned against DeepL in
`translations/ui-overrides.json`, as 449 did. The two-stage `.slt` refresh of module `gitclient` is
done in the run (stop-rules §2.13).

## D18 Probes

**Decision.** `specs/451-git-operation-progress/probe/probe451.ps1`, built on 449's
`gc_probe_lib.ps1` (hidden desktop, registry backup / restore, `PrintWindow` screenshots, window
and control inspection by Win32).

Fixtures under `%TEMP%\tc451` (`fixture@example.invalid`):
- **(a) Slowed transfers.** A bare remote served through a slow `ext::` transport: a small Python
  relay that runs `git-upload-pack` / `git-receive-pack` and sleeps between chunks. `protocol.ext.
  allow=always` is set in the trusted fixture's own configuration only. This gives real
  *Counting / Compressing / Receiving / Writing* phases over tens of seconds.
- **(b) A slow hook.** A trusted fixture whose `pre-commit` hook prints lines and sleeps 20 s.
- **(c) A window in the job.** A `pre-push` hook that opens a visible window, for D8.
- **(d) Pull with local changes**, in two-step and in one-pull configurations.
- **(e) A rejected push and an authentication-like failure**, for the error view.
- **(f) Two tabs.**

Rows check the timing (window at 1.5 s, strip at 0.4 s), the step states, the *Cancel* availability
per step, cancel within 5 s with no process left in the job, the changes back after a cancelled
pull, no window for a quick stage, the error view without focus change, the tab switch, the
taskbar state (`ITaskbarList3` has no getter: checked through the frame's recorded state property,
a test seam), the theme screenshots for the UX review (Light / Dark / High Contrast where the
hidden desktop allows; 100 % / 150 % via the per-monitor DPI seam of 449's probes). Rows that need
a real keyboard or a real credential manager are NOT DRIVEN and become release-checklist lines.

## D19 Independent UX/UI review in every phase (FR-031)

**Decision.** Four reviews, each by a fresh agent that did not write the code:

| Phase | What the agent reviews |
|---|---|
| plan | the plan and `contracts/progress-window.md` against the proposal |
| implementation (1) | first screenshots |
| implementation (2) | after the fixes |
| closing | final screenshots plus the §8 checklist |

The refute-first code reviews of the implement skill (step 7) are separate.

# Closing report - 459-git-window-always-tab
Backlog item: git-client-window-always-has-a-tab - Git Client: the window always has a tab; closing a lone New Tab page closes the window; "+" gives feedback
Outcome: closed

## What changed

- The Git Client window has no state without a tab any more. With no repository open it shows the
  New Tab page: at the start before (or instead of) the first repository, after the last
  repository tab closes, and for a folder outside a repository.
- Closing the New Tab page when it is the only tab (Esc, Ctrl+W, its close button on the strip)
  closes the Git Client window through the window's ordinary close (a running operation still
  asks). Esc keeps the window while a run's result (a failed clone) is shown and not acknowledged
  (451 S11).
- While the page is active, "+" is drawn off (no hover, a click does nothing, tooltip "A New Tab is
  already open"), and File > New Tab / Ctrl+T are off. With a repository tab active, "+" shows the
  page, always without the folder line.
- A page that is the only tab is replaced by the first repository of any route; a restored tab
  replaces it only when the page shows no folder.
- The empty window's heading and hint strings (`IDS_L_WELCOME`, `IDS_L_WELCOMEHINT`) are removed;
  `IDS_L_TAB_NEW_OPEN` is new, translated in 8 languages (de pinned to "Registerkarte").

All five maintainer decisions of 2026-12-09 are followed (spec *Maintainer decisions*, all binding).

## Measurements (before / after, commands)

`specs/459-git-window-always-tab/probe/probe459.ps1` on the hidden desktop
(`tools/run_on_hidden_desktop.ps1`), registry restored identical after every run:

- before (build of a479276a): 11 FAIL, 6 PASS, 2 NOT DRIVEN (`probe/result_before.txt`);
- after: 17 PASS, 0 FAIL, 2 NOT DRIVEN (`probe/result_after.txt`), confirmed by the reviewer's own
  run.

## Checks (encoding guard, build, saltests, probes - with numbers)

- `python tools/check_encoding.py --strict`: TOTAL 0.
- `build.cmd` and `build.cmd full`: BUILD SUCCEEDED (also after the review fix: `build.cmd`).
- `saltests`: 657,542 checks, 0 failed (new `TestGitLonePage459`).
- probe452 (updated for 459): 35 PASS, 0 FAIL; `inventory.py`: 0 failures.
- 457 `signin.ps1`: Q4 / Q6 FAIL on the builds before and after 459 (not caused by 459; Inbox).
- `translate.slt --verify`: 306 files byte-exact.

## Reviews (findings and what was done)

Round 1 (independent refute-first agent): no MUST. SHOULD-1 (Esc on the lone page closed the window
with a failed clone's result shown) fixed with a new probe452 row ESC-RESULT; NOTE 1 (first paint
without the page) fixed; NOTEs 2-6 accepted with reasons in `fix-log.md` *Review*. Negative control
of F1 by the reviewer: only START-RESTORE-CLOSE fails without the fix.

## Owed to a person (the lines added to the release checklist)

Two lines in `manual-checks-owed-before-the-next-release`:

- Git Client window always has a tab: open without a folder (Plugins > Git Client > Clone...,
  cancelled), the "+" button drawn off with its tooltip, the lone page closing the window.
- Feature 459 probes on the final build: probe459 and probe452 (row ESC-RESULT) - not run after the
  review fix because the installed program was running again.

CHANGELOG: the tree has no `## [Unreleased]` section (0.5.0 is prepared, not released). The entry
to add under `## [Unreleased]`:

```text
- **Git Client: no more empty window without a tab** (feature 459). With no repository open the
  window shows the New Tab page; closing the page when it is the only tab closes the window; "+",
  File > New Tab and Ctrl+T are off while the page is active ("A New Tab is already open"), and
  "+" shows the page without the folder line. Tabs still being restored when the window closes
  right after its start stay saved.
```

## Findings fixed on the way (severity 5 or less, stop-rules rule 11)

- F1 (severity 4): a close during the start's asynchronous restore saved a partial `OpenTabs`
  list - `PendingRestores`, probe row START-RESTORE-CLOSE.
- F2 (severity 2): debug "Detected memory leaks!" (2 x 16 bytes) at the exit after a new
  `plugins.ver` - the 457 sign-in queue was a `static thread_local std::deque` in the plug-in DLL;
  now a lazily created `thread_local` pointer. Probe rows LEAKS / EXIT.

## New Inbox items (slug - title)

- git-client-no-failure-view-after-a-cancelled-or-refused-sign - Git Client: no failure view after
  a cancelled or refused sign-in (probe 457 Q4, Q6 fail)

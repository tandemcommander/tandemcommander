# Feature Specification: a WebView2 helper-process exit no longer closes the web viewers or drops the keeper

**Feature Branch**: `497-webview-helper-exit`
**Created**: 2026-12-15
**Status**: Draft
**Input**: Backlog item `a-webview2-helper-process-exit-closes-the-web-viewers-and` - "A WebView2 helper-process exit closes the web viewers and drops the keeper" (implement exactly what it describes). From backlog item a-webview2-helper-process-exit-closes-the-web-viewers-and.

## Background (measured at 9b9d5d0f)

The Code Viewer and the Markdown Viewer show their page in the shared WebView2 host
(`src/common/webhost/`); a hidden *keeper* holds the engine warm between views (*Keep the rendering
engine ready*, on by default). The engine runs as a tree of processes: one browser process and its
helpers - a GPU process, utility processes (network, storage, ...), renderers that draw the pages.

Today every "a process of the engine failed" event is handled as if the whole engine were gone,
whatever process failed:

- the host's handler ignores which process failed and calls the viewer's failure callback;
- the Code Viewer then shows the box "WebView2 runtime is not available ..." and closes;
- the Markdown Viewer shows the same box and closes (the item said it falls back to its text view;
  on this path it does not - it reports and closes);
- the keeper disarms on every such event, so the next F3 is a cold start.

Measured with a new hidden-desktop probe (`probe/wvfail_probe.ps1`: one instance with its own engine
data folder, F3 by a posted message, one process type of that instance's engine tree killed, keeper
state read from its hidden window) on the Debug build of 9b9d5d0f:

| Killed under an open viewer | Box | Viewer | Keeper |
|---|---|---|---|
| GPU process, Code Viewer | engine unavailable | closed | disarmed |
| GPU process, Markdown Viewer | engine unavailable | closed | disarmed |
| utility processes (2), Code Viewer | engine unavailable | closed | disarmed |
| renderers, Code Viewer / Markdown Viewer | engine unavailable | closed, no renderer comes back | disarmed |
| browser process, Code Viewer (control) | engine unavailable | closed | disarmed; next F3 works, re-arms |

Microsoft's guidance (process-related events): exits of the GPU process, utility processes, sandbox
helpers, plug-in processes and unknown processes are not fatal and need no recovery (the runtime
restarts what it needs); after a main-frame renderer exit the page shows an error page and the app
reloads it (or recreates the control); an unresponsive renderer is reported repeatedly (about every
15 s) while it stays unresponsive and the app chooses its threshold; a sub-frame renderer exit leaves
the main frame intact; a browser-process exit closes every control - they must be recreated.

## Clarifications

### Maintainer decisions

None - the item has no `## Decisions` section.

### Session 2026-12-15

- Q: Who reloads the page after a renderer failure - the shared host or each viewer? → A: the shared host (one place for both viewers, architecture 11: host code lives in `src/common/webhost/` and is never copied); the viewers only reset their per-page state through a new optional host callback; the item's *Approach* (pass the kind to the viewers) is not a decision (autonomous run: rule)
- Q: How is an unresponsive renderer handled, given that it is reported again about every 15 s while it hangs? → A: as a renderer failure - reload, counted against the reload limit, so a page that keeps hanging ends in "engine unavailable" instead of looping (autonomous run: recommended - Microsoft names Reload as the remedy and leaves the threshold to the app)
- Q: How many reloads within what time before the viewer gives up? → A: at most 2 reloads in a row per viewer, where a renderer failure less than 60 seconds after the previous one continues the row and 60 seconds without one starts a new row; the third failure of a row reports "engine unavailable" (autonomous run: conservative - a crash loop ends, one or two unrelated failures never close a viewer; amended after review 1: a window counted from its first reload let a page dying 31 s after each load reload forever)
- Q: Is the user told that the page was reloaded? → A: no - no new UI string or notice (FR-009); a trace line records the kind and the action (autonomous run: conservative)
- Q: Does the Markdown Viewer keep its scroll offset over a renderer reload? → A: no - the dead renderer's offset cannot be read; the reloaded page opens as a newly opened one; later rebuilds keep the offset again as feature 430 does (autonomous run: conservative)

## User Scenarios & Testing *(mandatory)*

### User Story 1 - An open viewer survives a helper-process exit (Priority: P1)

A user has a source file open in the Code Viewer (or a document in the Markdown Viewer). The
machine resumes from sleep, a dock is attached, an RDP session connects or the display driver
resets, and the engine's GPU process (or a utility process) exits and is restarted by the runtime.
The viewer stays open, shows its page and keeps working; no box appears.

**Why this priority**: it is the item's main point - today the user loses the open viewer for no
reason.

**Independent Test**: the probe kills the GPU process (and, in another row, the utility processes)
of the instance's engine tree under an open Code Viewer and an open Markdown Viewer and reads,
some seconds later: no box, the viewer window still open.

**Acceptance Scenarios**:

1. **Given** an open Code Viewer, **When** the engine's GPU process exits, **Then** no box appears
   and the viewer stays open.
2. **Given** an open Markdown Viewer, **When** the engine's GPU process exits, **Then** no box
   appears and the viewer stays open.
3. **Given** an open Code Viewer, **When** the engine's utility processes exit, **Then** no box
   appears and the viewer stays open.

---

### User Story 2 - The engine stays warm after a helper-process exit (Priority: P1)

With *Keep the rendering engine ready* on (default), a helper-process exit does not disarm the
keeper: the next F3 still attaches to the warm engine.

**Why this priority**: losing the keeper makes every later view a cold start - one of the candidate
causes of slow views (GitHub #38).

**Independent Test**: the same probe rows read the keeper's state after the kill: still armed.

**Acceptance Scenarios**:

1. **Given** an armed keeper and an open viewer, **When** the GPU process or a utility process
   exits, **Then** the keeper is still armed afterwards.
2. **Given** an armed keeper, **When** the browser process exits, **Then** the keeper disarms (as
   today) and the next view arms it again.

---

### User Story 3 - A renderer exit reloads the page instead of closing the viewer (Priority: P2)

The renderer that draws the viewer's page exits (crash, killed, out of memory). The viewer stays
open and loads its page again; no box appears. If the page cannot be kept alive - its renderer
fails again and again within a short time - the viewer reports "engine unavailable" as today.

**Why this priority**: part of *Expected*; rarer than a GPU exit, but today it also closes the
viewer.

**Independent Test**: the probe kills the renderers under an open viewer: no box, the viewer stays,
a renderer runs again (the page was loaded again). Killing them three times, each less than a minute after the previous kill, ends in
the box.

**Acceptance Scenarios**:

1. **Given** an open Code Viewer, **When** its renderer exits, **Then** no box appears, the viewer
   stays open and its page is loaded again.
2. **Given** an open Markdown Viewer, **When** its renderer exits, **Then** the same.
3. **Given** an open viewer whose renderer was already reloaded twice in a row, each failure less than
   a minute after the previous one, **When** the renderer fails again less than a minute later, **Then** the viewer reports "engine unavailable" and
   closes (as today).

---

### Edge Cases

- The browser process exits: everything ends as today - the viewer reports and closes, the keeper
  disarms, the next F3 starts a fresh engine and re-arms the keeper.
- An unresponsive renderer (reported repeatedly while it hangs): treated as a renderer failure - the
  page is reloaded, and the reload limit ends a page that keeps hanging, so the viewer never loops.
- A renderer fails while the Markdown Viewer is reading the scroll offset for a rebuild (feature
  430): the viewer's per-page state starts over with the reloaded page, so later rebuilds still
  navigate (no stuck state).
- A sub-frame renderer exits: the viewers' pages have no sub-frames; the page is reloaded (it
  recovers whatever frame was affected) and counts against the limit.
- The keeper's own renderer exits: the keeper disarms (as the item says); its renderer exit is not
  the viewer's and does not close a viewer.
- The keeper's renderer reported unresponsive, or a sub-frame exit reported to the keeper: the
  keeper never shows a page and never takes input; it stays armed.
- A failure kind the engine adds in a later runtime (not known to this build), or the kind cannot be
  read: handled as today (the viewer reports and closes, the keeper disarms) - conservative.
- The reload itself is refused by the engine: the viewer reports "engine unavailable" as today.

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: The shared host MUST read which process failed for every process-failure event of a
  viewer's page and decide by it: ignore, reload the page, or report the engine unavailable.
- **FR-002**: Exits of the GPU process, utility processes, sandbox-helper processes, the PPAPI
  plug-in and broker processes and unknown processes MUST leave an open viewer untouched:
  no box, no close, no reload.
- **FR-003**: A main-frame renderer exit, an unresponsive renderer and a sub-frame renderer exit
  MUST reload the viewer's page instead of closing the viewer, while the reload limit allows it.
- **FR-004**: The reload limit MUST allow at most 2 reloads of one viewer's page in a row, where a
  renderer failure less than 60 seconds after the previous one continues the row (60 seconds without
  one starts a new row);
  a renderer failure beyond that MUST report "engine unavailable" as today. A refused reload MUST do
  the same.
- **FR-005**: A browser-process exit, a failure kind unknown to this build, and an event whose kind
  cannot be read MUST behave as today (the viewer reports "engine unavailable").
- **FR-006**: The keeper MUST disarm only on a browser-process exit (the process-failure event of
  that kind or the environment's browser-exited event), on its own renderer's exit, or on a kind
  unknown to this build / an unreadable kind; every other process-failure event MUST leave it armed.
- **FR-007**: After a reload, each viewer's per-page state MUST start over consistently: the Code
  Viewer treats the page as not ready until the reloaded page reports ready; the Markdown Viewer's
  scroll-keep sequence starts over so later rebuilds still navigate.
- **FR-008**: The decision (process-failure kind, reload count and time -> action, for the viewers
  and for the keeper) MUST be a pure rule in a header under `src/common/` with `saltests` checks.
- **FR-009**: The change MUST stay inside the shared host and the two viewers' host glue: no plug-in
  interface change, no new UI string, no new setting, nothing stored, no network change.

### Key Entities

- **Process-failure kind**: which process of the engine failed (browser, main-frame renderer exited,
  renderer unresponsive, sub-frame renderer exited, utility, sandbox helper, GPU, PPAPI plug-in,
  PPAPI broker, unknown).
- **Action**: ignore, reload the page, engine unavailable (viewer); stay armed, disarm (keeper).
- **Reload budget**: per viewer page host - the time of the row's last renderer failure and the
  reloads within it.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: In the probe, killing the GPU process under an open Code Viewer and under an open
  Markdown Viewer shows no box and leaves the viewer open in 2 of 2 rows (0 of 2 before).
- **SC-002**: In the same rows and in the utility row, the keeper is still armed after the kill in
  3 of 3 rows (0 of 3 before).
- **SC-003**: Killing the renderers under an open Code Viewer and an open Markdown Viewer shows no
  box, leaves the viewer open, and a renderer runs again within 6 seconds in 2 of 2 rows (0 of 2
  before).
- **SC-004**: Killing the renderers three times, each less than a minute after the previous kill, ends with the "engine unavailable"
  box on the third (the viewer never loops).
- **SC-005**: Killing the browser process still reports, closes the viewer, disarms the keeper, and
  the next F3 opens a viewer and re-arms (unchanged from before).
- **SC-006**: The pure rule has `saltests` checks for every known kind, an unknown kind, the reload
  window and the limit; a negative control (the rule answering "engine unavailable" for every kind)
  fails them.

## Assumptions

- Assumption (autonomous run): a renderer exit of the keeper disarms it, as the item says, although
  warmth lives in the browser process - following the item literally.
- The reload decisions (who reloads, unresponsive renderer, the limit, no notice, no kept offset)
  are recorded under *Clarifications*.
- An unresponsive renderer cannot be driven on the hidden desktop (no real input reaches the page);
  it is covered by the pure rule's checks and owed as nothing more.
- Whether GPU or utility exits happen often on ordinary machines is not measured (item *Notes*).

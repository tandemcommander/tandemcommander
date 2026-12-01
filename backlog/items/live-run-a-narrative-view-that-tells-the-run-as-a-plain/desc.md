---
title: Live run: a Narrative view that tells the run as a plain-language story in bubbles
type: feature
status: in-progress
severity: 3
area: tooling
source: manual
who: agent
created: 2026-11-30
updated: 2026-12-01
verified: 2026-12-01 d5d42ef4
effort: M
feature: 438
related: []
depends-on: []
reason: -
---

# Live run: a Narrative view that tells the run as a plain-language story in bubbles

## Problem

The maintainer follows an autonomous run of an item in the backlog app's live run dashboard. Its Story view is still too terse and technical for that: it lists every step with its label pill, outcome mark, tool calls and collapsed groups, so the reader has to know the trace's vocabulary to see where the run is and why. There is no view that tells the run the way a person would explain it to a manager: a sequence of short plain-language messages ("The fix is written; next the program must prove the new behaviour works, so it is now preparing new tests...", "Running 5 checks to verify the change...") without implementation details. The maintainer wants such a view, each message in a visually separate bubble with a fitting infographic (icon, phase or progress graphic), so the point of each message is clear at a glance.

## Evidence

By reading, at 9c8620c9 (branch `433-portables-file-ops`):
- `tools/backlog-app/packages/web/src/features/live/run-dashboard.tsx:163-177` — the dashboard's views: Overview, Story, Critical, Decisions, Gallery, Architecture, Files, Documents, Raw trace (and Chat); none is a plain-language narrative.
- `tools/backlog-app/packages/web/src/features/live/story-view.tsx:46-210` (`StoryRow`) — the Story view renders each `StoryEntry` as a row with time, `StoryIcon`, `StoryLabelPill`, the step title, `OutcomeMark`, a "N calls / N steps" badge and opened details (child tool calls, Markdown detail); only the agent's own messages get a bordered block (lines 82-118).
- `tools/backlog-app/packages/web/src/features/live/story-view.tsx:252-461` (`StoryView`) — search, "Only what matters" / "Show routine steps" filters, a virtualised list that follows the live end (feature 419); a new view would need the same following behaviour.
- `tools/backlog-app/packages/shared/src/runs/run-story.ts:5-8` — the story is the normalised trace events "told in human sentences", grouped by phase, with label, outcome and importance (feature 415, `specs/415-live-run-dashboard/contracts/story-rules.md`); this is the input a narrative could be built from.
- `tools/backlog-app/packages/web/src/features/live/use-run-insight.ts:5-7` — the story and figures are folded incrementally in the browser from the trace stream.

## Expected

The live run dashboard has a new view (e.g. "Narrative") next to Story. While a run works it shows the run as a sequence of short plain-language messages, oldest first and following the live end like the Story view: each message says what the run is doing now and why, in the terms of the feature's progress (understanding the item, specifying, implementing, building, testing, reviewing, closing), not tool names, file paths or commands. Each message is a separate bubble with an infographic that carries its point at a glance (the phase, an icon for the kind of work, a small progress or count graphic such as "5 checks, 4 passed"); a failure or a stop is visibly different. The view also works for a finished run (the Runs page). The existing Story view is unchanged; the backlog app's tests (`run-views.test.ts`, the `run-story` tests, the e2e live-dashboard spec) cover the new view.

The view has a language control. A switch changes only the messages produced after it; earlier bubbles keep their language. The choice is stored with the app's settings (`settings.json`, `SettingsSchema` in `packages/shared/src/schemas/app-state.ts`) and is still in effect for another run and after the app restarts; tests cover the switch (old bubbles unchanged, new ones in the new language) and the persistence.

## Decisions

- The Narrative view's messages are written in a language the maintainer chooses in the app and may switch at any time - the maintainer wants to read the run's story in their own language (2026-11-30)
- A language switch applies from the next message on; messages already shown keep their language where the view can tell (same tab, reload). Re-telling a bubble in the new language when another tab or a narrow race is involved is accepted - the maintainer does not want the feature held back by this detail; this replaces the stricter wording of 2026-11-30 ("never re-translated") (2026-12-01)
- The chosen language is remembered in the app's settings and applies to every run, live or finished, and after a restart of the app - it is chosen once, not per run (2026-11-30)

## Log

- 2026-11-30 — created (source manual)
- 2026-11-30 — planning conversation: The maintainer's decisions on the narrative's language.
- 2026-11-30 — planning conversation: Makes the language decisions testable.
- 2026-11-30 — moved to Next position 1
- 2026-12-01 — blocked: review 3 found a MUST: a tab that loaded the language stamps earlier re-told bubbles another tab showed (decision 2); fixes for it are on the branch but not reviewed - the next run reviews and closes (feature 436, branch 436-live-run-narrative)
- 2026-12-01 — maintainer decision 2026-12-01: decision 2 relaxed - re-telling a bubble across tabs or in a narrow race is accepted; finish the feature
- 2026-12-01 — unblocked: maintainer 2026-12-01: decision 2 relaxed (cross-tab re-telling accepted); the next run reviews the fixes on branch 436-live-run-narrative and closes the feature
- 2026-12-01 — moved to Next position 1
- 2026-12-01 — verified at d5d42ef4: still missing at d5d42ef4: RUN_VIEWS has no narrative view, SettingsSchema no language; work of 436 on its branch
- 2026-12-01 — run started, feature 438

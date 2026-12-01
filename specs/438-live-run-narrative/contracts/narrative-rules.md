# Contract - narrative rules (feature 438, carried over from 436)

`packages/shared/src/runs/run-narrative.ts`. Pure; input the story entries, oldest first.

## narrate(entries) -> NarrativeBeat[]

1. A `phase` entry always starts a new beat of kind `phase` (tone `fail` for `stopped`, else `ok`).
   The run's first phase has no phase entry in the story (it starts in it): when the first entry is
   not a phase, a phase beat for its phase is told first (key `<entry id>:phase`).
2. Every other entry has a beat kind (table below) or is routine.
3. A work entry joins the current beat when the current beat has the same kind and the same phase;
   otherwise it starts a new beat.
4. A routine entry joins the current beat without counting; a READ / SEARCH group that comes right
   after a phase beat starts (or a further one joins) a `study` beat, which counts the reads.
5. Marks: a message entry that is critical -> `fail`, `fixed` once resolved (a review's MUST);
   `running` -> running; a `warn` of a BUILD / TEST / CHECK / PROBE whose title carries the story's
   planned-failure note ("failed while measuring the problem", "failed, as intended") -> `expected`,
   any other `warn` -> warn; `fail` -> `fail` when critical and not resolved, `fixed` when resolved,
   else `warn` (a helper's error is no success - review 2); `ok` / `info` -> ok, or `attention` when
   the entry is critical and not resolved (a new Inbox item, a person step). Edit beats have one mark
   per edit (`running` only while the group itself runs - a call cut off by a restart is done),
   study beats count their reads. Every kind has a sentence for a warning or failure that differs
   from its success sentence.
6. Tone: `fail` for `stop` / `problem` beats and for any open `fail` mark; `pause` for `limit`;
   `warn` for `restart` and for beats with `fixed` / `warn` / `attention` marks; `progress` while running; `ok`
   otherwise. `running`: a mark is running, or (edit / study) the newest beat has a call in flight.

| Story entry | Beat kind |
|---|---|
| group EDIT | edit; `docs` in the document phases (specify .. analyze, close, merge, done) |
| action BUILD | build |
| action TEST, CHECK | check |
| action PROBE, SCREENSHOT | probe |
| agent REVIEW, message REVIEW | review |
| agent AGENT | agent |
| action SPEC KIT | docs in the document phases, else routine (it only starts a phase) |
| action COMMIT | commit |
| action BACKLOG | backlog |
| action TRANSLATE | translate |
| action WEB | lookup |
| message DECISION | decision |
| limit | limit |
| attempt (RESTART) | restart |
| action STOP | stop |
| any other entry that failed and is an ERROR or critical and unresolved | problem |
| everything else (READ / SEARCH groups, GIT, SHELL, INFO, PLAN, MESSAGE, session, unreadable) | routine |

## tellBeat(beat, language) -> { text, caption }

`text`: one or two plain sentences; never a tool name, path, command or label word. `caption`:
the count line of the graphic ("5 checks · 4 passed · 1 failed"), empty for beats without counts.
`phaseName(phase, language)`: the phase in words. Languages `en`, `cs`; Czech plurals 1 / 2-4 / 5+.

## LanguageStamps

`languageOf(key, current)`: the stamped language of `key`; the first call stamps `current`;
`adopt(key, language)` takes a stamp made elsewhere unless the key has one. The web
(`narrative-model.ts`, `RunStamps`) keeps one per run in the page (never dropped), loads the run's
stored stamps from the server afresh every time the view is shown (`GET
/api/runs/<id>/narrative-stamps`); until that read settles it tells only beats it already knows; a
failed read shows an alert with *Try again* and tells no new beat (436 review 3, S1). It tells a
beat only once the settings are loaded, and posts its stamps when new ones were made (`POST`, the
server keeps the first of each key; a failed post is held - never sent on each render - until a
time 5 s later (a monotonic clock), kept in the run's stamps so that a re-render, a hidden and
shown view or a send cut off by a re-render never loses it; a failed send wakes the view of the run
shown at that moment (not the one that sent), and every wake renders again (a counter): the view
sends again once that time has come while it is shown, or with the next new bubble; a post the
server refused - a 4xx answer - only with the next new bubble).

Edits: while the code is worked on (outside the document phases) only an EDIT group that changed a
source file of the repository (`StoryEntry.sourceEdit`: `isSourcePath` and not `isDocumentPath` -
Markdown, text, `architecture/`, `help/`, `doc/`, `docs/`) is an `edit` beat; a group that wrote only
notes, documentation, the feature's records or temporary files is routine (438 review: a scratch
note while measuring read "It changed the code").

Edits: an edit beat has one `ok` (or `running`) mark per edit; a refused edit call the agent repeats
is routine, not a warning.

# Data model - 436

## NarrativeBeat (shared, language-neutral, recomputed from the story)

| Field | Type | Meaning |
|---|---|---|
| key | string | id of the beat's first story entry (stable as the story grows) |
| kind | BeatKind | phase, study, edit, build, check, probe, review, agent, docs, commit, backlog, translate, lookup, decision, limit, restart, problem, stop |
| phase | Phase | the phase it belongs to (for a phase beat: the phase it starts) |
| tone | progress / ok / warn / fail / pause | how it is drawn; fail = an open failure, a stop or a problem |
| running | boolean | a step of it is still in flight |
| marks | Mark[] (ok, fail, fixed, expected, warn, running) | one per counted step, in order |
| count | number | counted steps (edits: number of edits) |
| at / endedAt | ISO or null | first entry's start / last entry's end |

Derived counts: passed = marks ok, failed = marks fail, fixed = failures a later step passed,
expected = planned failures (measurement, negative control).

## LanguageStamps / RunStamps (web, per run id)

`Map<beat key, NarrativeLanguage>`: set once at first telling, never changed. Kept in the page
(never dropped) and in the browser's storage: `backlog-app.narrative.<run id>` = `{ "<beat key>":
"en" | "cs" }`, `backlog-app.narrative-index` = `{ "<run id>": <last use, ms> }` - at most 500 runs
(the ones used longest ago are dropped). A stamp another tab stored first wins.

## Settings (`settings.json`)

`narrativeLanguage`: `"en" | "cs"`, default `"en"`; an unknown value reads as `"en"`.

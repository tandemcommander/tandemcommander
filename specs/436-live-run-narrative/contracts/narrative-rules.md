# Contract - narrative rules (feature 436)

`packages/shared/src/runs/run-narrative.ts`. Pure; input the story entries, oldest first.

## narrate(entries) -> NarrativeBeat[]

1. A `phase` entry always starts a new beat of kind `phase` (tone `fail` for `stopped`, `ok` for
   `done`, else `progress` while it is the last phase, `ok` once a later beat exists).
2. Every other entry has a kind (table below) or is routine.
3. A work entry joins the current beat when the current beat has the same kind and the same phase;
   otherwise it starts a new beat.
4. A routine entry joins the current beat (no new beat) - unless the current beat is a phase beat,
   then it starts (or joins) a `study` beat; a routine entry that is critical and not resolved is a
   `problem` entry instead.
5. Marks: `running` -> running; `ok` / `info` -> ok; `warn` -> warn; `fail` -> `fail` when the
   entry is critical and not resolved, `fixed` when resolved, else `expected` (planned failure).
   Edit groups count their edits (`childCount`), study beats their reads.
6. Tone: `fail` for `stop` / `problem` beats and for any open `fail` mark; `pause` for `limit`;
   `warn` for `restart` and for beats with `fixed` / `warn` marks; `progress` while running; `ok`
   otherwise.

| Story entry | Beat kind |
|---|---|
| group EDIT | edit |
| action BUILD | build |
| action TEST, CHECK | check |
| action PROBE, SCREENSHOT | probe |
| agent REVIEW, message REVIEW | review |
| agent AGENT | agent |
| action SPEC KIT | docs |
| action COMMIT | commit |
| action BACKLOG | backlog |
| action TRANSLATE | translate |
| action WEB | lookup |
| message DECISION | decision |
| limit | limit |
| attempt (RESTART) | restart |
| action STOP | stop |
| turn / action with label ERROR, failed (critical) | problem |
| everything else (READ / SEARCH groups, GIT, SHELL, INFO, PLAN, MESSAGE, session, unreadable) | routine |

## tellBeat(beat, language) -> { text, caption }

`text`: one or two plain sentences; never a tool name, path, command or label word. `caption`:
the count line of the graphic ("5 checks · 4 passed · 1 failed"), empty for beats without counts.
`phaseName(phase, language)`: the phase in words. Languages `en`, `cs`; Czech plurals 1 / 2-4 / 5+.

## LanguageStamps

`languageOf(key, current)`: the stamped language of `key`; the first call stamps `current`.

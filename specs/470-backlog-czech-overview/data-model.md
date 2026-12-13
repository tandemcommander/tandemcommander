# Data model: feature 470

No stored data is added to items. Two entities matter.

## Overview request (skill input, not stored)

| Field | Values | Rule |
|---|---|---|
| selection | one item (slug or part of a title), several items, a section, a `list` filter (`--section`, `--area`, `--type`, `--status`, `--who`, `--min-severity`, `--needs`, `--related-to`) | resolved like `show` / `list` (SKILL.md §1 *Naming an item*); ambiguous → one question (maintainer) / report (agent) |
| language | Czech (default) / the language explicitly asked for | a bare command is Czech |
| output | the chat (default) / a file | file: the named path, else a new file in the session's temporary folder; never under `backlog/`; never overwrite unless asked |

## Overview answer (not stored in the backlog)

- **One item**: a summary of 2-6 sentences + a short block of facts:
  how serious (severity and its band in words), how big (effort), where it stands (section,
  position, status; blocked / parked / rejected with the recorded reason), what it waits for
  (`depends-on`, by title), what waits for it (`dependents` of `show --json`, by title), who does it
  (agent / a person / both). For `decision`: what must be decided, what the options mean, what
  waits. For `person-step`: what a person does and why a machine cannot.
- **Several items**: a table in backlog order `| # | Section | Type | Sev./Imp. | Item | In plain words |`
  (*Item* = title; *In plain words* = 1-2 sentences), then `<n> items`.
- Never contains: file paths, `file:line`, code identifiers, commit hashes, unexplained
  abbreviations, facts the item does not state.

## Navigation line (derived, in `backlog/BACKLOG.md`)

| Property | Value |
|---|---|
| prefix | `Go to: ` |
| place | the last non-blank line before the first `## ` heading, followed by one blank line |
| entries | the 7 sections in file order, each `[<name>](#<anchor>) (<item rows>)`, then `[Legend](#legend)`; separated by ` · ` |
| anchor | GitHub heading id: lowercase; keep letters, digits, spaces, hyphens; spaces → `-` |
| count | rows of the section that link an item (`items/<slug>/desc.md`) |
| writer | the backlog tool, on every write of `BACKLOG.md` |
| check | rule `navigation`: missing, more than one, misplaced, or text ≠ expected → "run 'bin/backlog.sh sync'" |

State: none of its own - recomputed from the section rows each time.

# Research: 429 - planning conversation, attachments, binding decisions

Measured at `f2f9fd65` (branch `429-item-planning-chat`, on top of `main` `a8f3c7fc`).

## R1 - How a read-only conversation produces structured proposals

- **Decision**: Claude writes each proposal as a fenced block with the info string `tc-proposal`
  holding one JSON object. At the end of a turn the server extracts the blocks from the reply
  text, validates each with a zod schema and stores it as a proposal of the turn; the page renders
  the turn's text with each block replaced by a proposal card. A block that does not validate is
  kept as a proposal in state `invalid` with the reason, shown at its place and reported to Claude
  with the next message.
- **Rationale**: the conversation keeps exactly its tools of 371 (Read, Grep, Glob): no new
  permission surface, no extra process, no configuration file. The fake claude of the tests emits a
  block as easily as text. The server never trusts the block: it records the item's current text
  and values itself (R3) and the backlog tool validates the change when it is applied.
- **Alternatives**: (a) an MCP tool `propose_change` served by a small stdio server through
  `--mcp-config` - the model gets a schema, but it adds a process per conversation, a config file
  with a path, a JSON-RPC implementation and a new allowed tool; the app would still read the tool
  use from the stream. Rejected for its surface. (b) `--json-schema` structured output - only for
  one-shot `-p` jobs, not for a streaming conversation. (c) A second one-shot job "summarise the
  conversation into proposals" - costs a second call per proposal and loses the conversational
  "propose now" moment.

## R2 - Where proposals live and what "changed underneath" means for them

- **Decision**: proposals are stored in the conversation file (`chats/<slug>.json`,
  `ConversationSchema.proposals`, default `[]` so files of 371 still load). Each records, taken by
  the server when the turn ends: for a section the section's current text (or null), for fields
  each field's current value. Applying compares those with the item at that moment: a different
  section text or field value refuses the apply as `stale` (the proposal stays open; the page shows
  the current text next to the proposal and *Edit then apply* starts from the proposed text). An
  `append` section proposal (R4) is never stale. The write queue's own base check (the page's
  revisions) applies as for every change.
- **Rationale**: comparing the item's whole file would refuse the second of two proposals of one
  reply after the first was applied; comparing what the proposal changes refuses exactly the case
  where the maintainer would overwrite something Claude did not see.
- **Alternatives**: the item's blob hash as the base (too coarse, see above); no check (silent
  overwrite of a hand edit - rejected by FR-011).

## R3 - The proposal kinds and how they apply

| Kind | Payload | Applied as (one queue run, tray entries) |
|---|---|---|
| `section` | `section` in Problem, Evidence, Expected, Decisions, Approach, Notes; `text` (replace) **or** `append` (added at the end of the section, the section created when missing) | `backlog.py body <slug> --section S` with `{"markdown", "log"}` |
| `fields` | `set`: title, severity, effort, area, who, depends-on, related (at least one) | `backlog.py set <slug> k=v ...` with `{"title"?, "log"}` |
| `new-item` | title, type (bug / feature / improvement / tech-debt), severity, area, who, effort?, problem, evidence, expected | `backlog.py new ... --source manual --related <slug>` (Inbox) |

The log line of a section or fields apply is `planning conversation: <reason>` (FR-011). A new item's
*Evidence* gets the line "Split off in the planning conversation of `<slug>` (<date>)." appended by
the server.

## R4 - The *Decisions* section

- **Decision**: a new optional body heading `## Decisions`, placed after *Expected* and before
  *Approach* (`KNOWN_HEADINGS`), for every item type. Its content is a Markdown list; the
  recommended entry form is `- <statement> - <why> (YYYY-MM-DD)`. The backlog tool treats it like
  *Approach* (create in its place, replace, remove, ordering findings). `body` gets an `append`
  input key (append text to a section, creating it) so the app's append proposals and the skill
  can add an entry without rewriting the list.
- **Rationale**: after *Expected* it is read before the approach it constrains; a body section is
  what the run already reads verbatim (step 4.2), so binding needs only the skill rules (R7).
- **Alternatives**: a separate `decisions.md` in the item folder (one more file kind for the check,
  the read model and the skill; the section is visible on the item page with the rest); header
  fields (one line each, unreadable for reasons).

## R5 - Attachments: storage, names, limits, transport

- **Decision**: files live in `backlog/items/<slug>/attachments/` (flat, no subfolders). The
  backlog tool gets `attach <slug> --name N [--on-collision refuse|replace|number]` with the bytes
  as base64 in `--input-json` (`{"base64": "..."}`) and `detach <slug> --name N`. Rules in the tool
  (every route held to them): the name is a Windows-safe file name - no control characters, none
  of `<>:"/\|?*`, no leading `.`, no trailing `.` or space, not a reserved device name (`CON`,
  `PRN`, `AUX`, `NUL`, `COM1`-`COM9`, `LPT1`-`LPT9`, also with an extension), at most 120
  characters, NFC; unique in the item by `casefold()`; at most 10,485,760 bytes per file and
  26,214,400 bytes for all attachments of the item; at most 100 attachments per item. `number`
  picks `name (2).ext`, `name (3).ext`, ... The check accepts `attachments/` with files only and
  reports a name that breaks the rules, a nested folder and the size limits (rule `attachment`).
  `show --json` lists `files.attachments: [{name, size}]`.
- The HTTP route `POST /api/items/{slug}/attachments` takes JSON `{name, base64, onCollision,
  base}`; the gate allows a larger body (15 MiB) for exactly this route pattern (rule 4 keeps JSON
  only, so a cross-site form post stays impossible). `GET /api/items/{slug}/attachments/{name}`
  returns the bytes with a content type from an allow-list (png, jpeg, gif, webp, bmp as images;
  everything else `application/octet-stream`), `Content-Disposition: attachment` for non-images,
  `nosniff`; SVG is served as octet-stream (it can carry script). The page fetches with the bearer
  token and shows a blob URL (CSP `img-src blob:` already allows it). During a run the bytes come
  from `main`'s objects (`git cat-file blob`), as text files do today.
- **Change tray**: `snapshot()` reads every file under `backlog/` before each change. With
  attachments that would read every item's files for every change. The snapshot skips
  `items/*/attachments/**` except of the items the operation names (attach, detach, close/remove of
  that item), so undo keeps byte-exact restores where they matter and other changes stay fast.
- **Rationale**: one item folder holds everything a run reads; the tool is the one writer; limits
  in the tool cannot be bypassed by another route.
- **Alternatives**: multipart upload (needs a parser and an exception to rule 4's JSON-only rule);
  Git LFS (a new dependency of the repository); attachments in the state folder (a run would not
  see them - against the spec).

## R6 - The conversation prompt and context

- The preamble `prompts/chat.md` changes from "you only read" to "you plan this item": find open
  points and ask about them one at a time; ground answers in files; propose only what was agreed,
  in `tc-proposal` blocks (schema in the preamble); decisions as short binding statements; the
  item's writing rules (English item texts even when the conversation is in Czech); never ask the
  maintainer to run commands; attachments are at `backlog/items/<slug>/attachments/<name>` - read
  images and text files with Read.
- The first message's data gains `attachments: [{name, size, kind, path}]` and `decisions`
  (already in `body`). Every later message is prefixed with an "outcomes" block when proposals
  changed state since the last message: `applied` (with the applied payload when it was edited),
  `dismissed`, `refused: <reason>`, `invalid: <reason>`.
- A message may carry the names of attachments added with it (paste / drop in the composer): the
  server prefixes "The maintainer attached: <paths>" so Claude reads them.

## R7 - Making decisions binding for runs (skill changes)

`.claude/skills/tandem-backlog-implement/SKILL.md` and `stop-rules.md`:

1. Step 3 (measure first) reads `## Decisions` and every file in `attachments/` (images and text
   with Read; other files by name), and checks the decisions against the project's rules
   (`CLAUDE.md` *Standing rules*, the constitution) and against each other. A contradiction → a new
   row of the step-3 table: stop (step 10, no branch) with a `decision` item naming the decision
   and the rule; reason `a maintainer decision contradicts <rule>: <decision>`.
2. Step 4.2's specify input gains two lines: `Maintainer decisions (binding): <the section verbatim
   or none>` and `Attachments: <backlog/items/<SLUG>/attachments/<name> (size), ... or none>`.
3. stop-rules §1 gets a step 0 before every other: a question an item decision answers is answered
   by it, recorded as `→ A: <answer> (the maintainer's decision, item Decisions)`.
4. The plan and the implementation follow every decision; the refute-first review of the finished
   fix gets the decisions and checks each; a decision not followed is a MUST finding.
5. A run never changes `## Decisions` (also not at closing).

`.claude/skills/tandem-backlog/SKILL.md` + `reference.md`: the section in the work-item template,
its writing rule, `attach` / `detach`, the layout rule.

A dry-run probe checks R7 without a full run: an agent given the skill and a fixture item executes
steps 3-4.2 only (reads, writes the specify input, stops) - fixtures: decisions that answer a
question, a decision contradicting a rule, no decisions.

## R8 - Planning hold

`block` / `unblock` exist; `block` needs status `open`. The conversation page shows *Hold for
planning* for an open item (`POST /items/{slug}/block` with reason `being planned`) and, when the
item is blocked with exactly that reason, *Planned - release* (`unblock` with note `planned`).
`next` already skips a blocked item (`eligibility`: status != open). No loop change.

## R9 - Planning state on board and item

`board --json` gets per item `decisions` (the number of top-level list entries of `## Decisions`)
and `attachments` (count); the item page shows both and, from the conversation, the number of open
proposals (`GET /api/items/{slug}/chat` already returns the conversation).

## R10 - GitHub import from the app (user story 5, added during planning)

Measured at `f2f9fd65`: `POST /api/import-github` (`backlog-write.ts`) and `ImportRequestSchema`
exist since 344, no page of `packages/web/src` calls them (grep: no `import-github` in the web
client); `assess-issue` has its runner and apply operations (`ai/apply.ts` `assessOperations`) but
no control; nothing lists the open issues.

- **Decision**: a read command `backlog.py github-issues --json` lists the open issues of
  `GITHUB_REPO` (every page) with, per issue, `{number, title, labels, author, created, url,
  imported: slug|null, skip: reason|null, type, area}` - `type`/`area` are what `import-github
  --label` would choose, `skip` uses the same rules (pull request, imported, skip labels). One
  rule set serves both: the import's decision is factored into `import_decision(bl, issue)`.
  `GET /api/github/issues` runs it (60 s cache, `?refresh=1` bypasses). The page *Import from
  GitHub* (`/import`) shows the table with selection, per-row area / type / severity, a typed
  number field, a label preview (the existing dry run, whose notices are returned) and the import.
  Several selected issues are imported one tool call each, in one queue run (one tray entry per
  issue, so undo works per issue).
- `assess-issue`: a menu action on items with source `github#N`, using the existing AI job panel
  (`features/ai/ai-job.tsx`) as the triage page does for `triage-check`.
- **Test seam**: `BACKLOG_GITHUB_FIXTURE=<folder>` makes `fetch_json` read
  `<folder>/<api path with "/" and "?" replaced by "_">.json` instead of the network (and skip
  `gh`); unset in normal use. The app's API tests and Playwright use it.
- **Alternatives**: the server calling GitHub itself (a second implementation of the skip rules
  and of the `gh` fallback - rejected; the tool stays the one writer and the one reader of GitHub).

# Contract: backlog tool additions (feature 429)

All additions are backward compatible: existing commands, inputs and outputs keep their meaning.

## `## Decisions`

- `KNOWN_HEADINGS`: `Problem, Evidence, Expected, Decisions, Approach, Notes, Question, Options,
  Recommendation, Steps, Log`. Optional for every type.
- `body <slug> --section Decisions` with `{"markdown": ...}` / `{"remove": true}` as for *Approach*.

## `body ... {"append": text}`

New input key of `body`: exactly one of `markdown`, `append`, `remove`. `append` adds the text at
the end of the section (one blank line between the old content and the new; a list entry is added
right after the last entry without a blank line when both are list lines); a missing section is
created in its fixed place. Refused: empty text, the *Log*, a heading line in the text (as for
`markdown`).

## `attach <slug> --name N [--on-collision refuse|replace|number]`

Input: `--input-json -` with `{"base64": "<bytes>"}` (required; standard base64, padding allowed).
Writes `backlog/items/<slug>/attachments/<name>`, appends the log line `attached <name> (<size>)`
(or `replaced`), `updated` = today.

Refusals (nothing written; `ok: false`, `refused` text):

- name rules (data-model *Attachment*), naming the broken rule;
- invalid base64; empty file;
- size: `attachment <name> is <n> bytes - the limit is 10485760 bytes (10 MB) per file` and
  `the item's attachments would be <n> bytes - the limit is 26214400 bytes (25 MB) per item`;
- more than 100 attachments;
- collision under `refuse` (default): `an attachment named <existing> exists (same name ignoring
  case) - replace it or keep both`.

`number`: the first free `stem (k)ext`, k = 2, 3, ...; the result's `notices` names the chosen
name; `written` lists the file and `desc.md`.

## `detach <slug> --name N`

Removes the attachment (exact name or same name ignoring case); removes `attachments/` when it
becomes empty; log line `removed attachment <name>`. Refused when there is no such attachment.

Both commands are in `CHANGING` and `SLUG_COMMANDS`; `INPUT_KEYS["attach"] = ("base64",)`.

## `check`

Rule `attachment`: a file in `attachments/` whose name breaks the rules, a folder inside it, an
attachment above 10 MB, an item above 25 MB or 100 files. The layout rule allows `attachments/`.

## `show --json` / `board --json`

- `files.attachments: [{"name", "size"}]` sorted by name (casefold).
- board item rows: `attachments` (count) and `decisions` (count of top-level list lines of
  `## Decisions`, 0 when missing).

## `github-issues --json` (read, feature 429 user story 5)

Lists the open issues of the repository (all pages, pull requests included and marked):
`{"issues": [{"number", "title", "labels": [..], "author", "created", "url", "pullRequest": bool,
"imported": slug|null, "skip": reason|null, "type", "area"}]}` sorted by number. `skip` and the
proposed `type` / `area` are exactly the decisions of `import-github --label`. When GitHub cannot
be read: exit 1 with the line `refused: cannot list the open issues: <reason>` (a read command
refuses as text, like `show` of an unknown slug).

Names (review 429): also refused are unpaired surrogates, invisible formatting characters
(Unicode category Cf: bidi overrides, zero-width, BOM), `~` followed by a digit (a Windows 8.3
short name of another file), the device names with `0` and the superscript digits; the length
counts UTF-16 units. A name that the file system resolves to another file already in
`attachments/` is refused. `base64` may hold line breaks and may lack its padding. A refused
`attach` changes nothing (a replaced spelling is removed only after every check).

`import-github ... --dry-run` keeps its meaning; its `notices` carry the per-issue lines.

Test seam: `BACKLOG_GITHUB_FIXTURE=<folder>` - `fetch_json(url)` reads
`<folder>/<path after api.github.com/, "/" "?" "&" "=" replaced by "_">.json`; a missing file is a
`URLError` ("offline").

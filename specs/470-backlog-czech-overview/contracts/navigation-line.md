# Contract: the navigation line of `backlog/BACKLOG.md`

Amends `specs/242-backlog-system/contracts/overview-format.md`.

## Form

One line, the last non-blank line before `## In progress`, followed by one blank line:

```markdown
Last triaged: 2026-12-12

Go to: [In progress](#in-progress) (0) · [Next](#next) (129) · [Decisions for the maintainer](#decisions-for-the-maintainer) (22) · [Person steps](#person-steps) (101) · [Inbox](#inbox) (70) · [Parked](#parked) (51) · [Rejected](#rejected) (16) · [Legend](#legend)

## In progress
```

- Entries in the order of the sections, separated by ` · ` (space, U+00B7, space).
- `(<n>)`: the number of rows of the section that link an item; *Legend* has no count.
- Anchors: GitHub heading ids (lowercase; letters, digits, spaces and hyphens kept, everything
  else removed; spaces → `-`).

## Writer

The backlog tool writes the line on every write of `BACKLOG.md` (every changing command, and
`sync`): every line above the first section that has the line's full form
(`^\s*Go to: [In progress](#in-progress)`) is removed, blank lines just above the first section are
collapsed, and the current line is written before it (without a leading blank line when nothing
precedes it). Other text starting with `Go to:` is the maintainer's and is kept. Nobody edits the
line by hand.

## Check

Rule `navigation` (one finding at most), reported by `check` when the part above the first
section has no `Go to:` line, more than one, a line that is not the last non-blank line before
the first section, or a line that differs from the expected text. Message:
`navigation line <missing | duplicated | not directly above the first section | stale>; run 'bin/backlog.sh sync'`
(stale: `expected: '<line>'`).

The finding is not part of the overview's structural errors: `sync` still runs and repairs it;
commands that refuse on structural errors are not affected.

**It never gates a run** (`NON_BLOCKING_RULES`): a git merge of two branches that changed the same
count by the same amount merges cleanly and leaves the count stale (review 1). The loop's tree gate
(`tools/backlog/loop.py`) ignores `navigation` findings, and `/tandem-backlog-implement`'s start
check does not count them; the run's first write of `BACKLOG.md` (`start`) repairs the line.
A maintainer fixes it with `BL sync` (reference.md §6).

## Readers

Unchanged: the parser keys on `## ` headings, the `Last triaged:` line and `|` tables; `board`,
`list`, `show` and the backlog app do not expose the line.

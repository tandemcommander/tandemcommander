# Quickstart: validating feature 470

Prerequisites: repository root, Git Bash, Python 3.12+; for the app suite `tools/backlog-app`
with its `node_modules`.

## A. Navigation line (tool)

1. `python -m unittest tools/backlog/test_backlog.py` → all tests pass, including the new
   navigation tests and the seeded defect `navigation`.
2. `bin/backlog.sh check` on the real backlog → `TOTAL: 0`.
3. `head -16 backlog/BACKLOG.md` → the `Go to:` line above `## In progress`; its counts equal
   `bin/backlog.sh list --section <s> --json | python -c "import json,sys; print(len(json.load(sys.stdin)))"`
   for each section.
4. In a scratch copy of the fixture: change one count in the line by hand → `check` reports
   `navigation … stale`; `sync` → `TOTAL: 0`; delete the line → `missing`; `sync` restores it.
5. In a scratch copy: `new` an Inbox item, `move` it to Next, `remove` it → after each, the
   counts in the line follow (`check` → `TOTAL: 0`).
6. Backlog app: `cd tools/backlog-app && npm test` → green (its tests share the fixture).
7. Open `backlog/BACKLOG.md` on GitHub (after the maintainer pushes) or in VS Code's Markdown
   preview and click every link → each reaches its section (person step; recorded as owed).

## B. Overview operation (skill)

Run in a Claude Code session at the repository root:

| # | Request | Expected |
|---|---|---|
| B1 | `/tandem-backlog overview vendored-bzip2-heap-overflow-cve-2019-12900` | Czech summary 2-6 sentences + facts block; no paths/identifiers; `git status` unchanged |
| B2 | `/tandem-backlog přehled bzip2` | resolves by title part; same as B1 |
| B3 | `/tandem-backlog overview enterprise-decide-msi-toolchain` | a decision: what must be decided, what the options mean, what waits on it |
| B4 | `/tandem-backlog overview` + a person-step slug | what a person does and why a person |
| B5 | `/tandem-backlog overview --area enterprise --type decision` | table of exactly the items `BL list --area enterprise --type decision` returns, same order, then the count |
| B6 | `/tandem-backlog overview inbox do souboru` | a Markdown file outside `backlog/`; the answer gives its full path and the count; `git status` unchanged |
| B7 | `/tandem-backlog overview bzip2 in English` | English answer |
| B8 | `/tandem-backlog overview no-such-thing` | says no item matches; nothing guessed |

Faithfulness review (SC-002): for at least 20 overviews of all types, compare with the item;
no contradiction, no added fact, no path or identifier.

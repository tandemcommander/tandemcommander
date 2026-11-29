# Fix log - 429 planning conversation, attachments, binding decisions, GitHub import

## Baseline (branch start, `a8f3c7fc` + spec commits)

- `python tools/backlog/test_backlog.py`: 126 / 126; `test_loop.py`, `test_traces.py`: OK;
  `backlog.py check`: TOTAL 0.
- Measured: the web client has no control for `POST /api/import-github` and none for the AI job
  `assess-issue` (grep of `packages/web/src`); nothing lists open GitHub issues.
- Measured: `GitSource` (the `--ref main` reader used for every board read during a run) reads
  every blob under `backlog/` up front; the change tray's `snapshot()` reads every file under
  `backlog/` before every change. Both would read every attachment of every item.
- Measured: `body` accepted a section text holding `## Approach`, which silently created another
  section (found by a new test; a planning proposal could slip a section into an item).

## Backlog tool (Phase 2)

- `## Decisions` after *Expected* (`KNOWN_HEADINGS`), `new` takes `decisions`.
- `body` `append` (list-aware), and `body` refuses `#` / `##` heading lines in a section's text
  (sub-headings stay allowed) - fixes the injection above for every caller.
- `attach` / `detach`, Windows-safe names, 10 MB / 25 MB / 100 files, collision modes, check rule
  `attachment`, layout allows `attachments/`, `show` / `board` list them; the result object
  carries `attachment` (the stored name).
- `GitSource`: `ls-tree -l` sizes; attachment blobs read on demand only.
- `github-issues --json` with `import_decision()` shared with `import-github --label` (one rule
  set; a test compares the list with the label dry run), `removed_imports()` one history pass
  (the per-issue `removed_import` would run `git log -G` once per issue).
- Trap: `git log -G` takes a basic regex - `[0-9]+` matched nothing; `[0-9][0-9]*`.
- Trap: a fixture checked out with CRLF commits CRLF blobs; `-G '...$'` then never matches -
  the test normalises to LF like `RefTests`.
- `BACKLOG_GITHUB_FIXTURE` test seam in `fetch_json`.
- Tests: 160 / 160 (34 new: DecisionsTests, AttachTests, AttachRefTests, GithubIssuesTests).

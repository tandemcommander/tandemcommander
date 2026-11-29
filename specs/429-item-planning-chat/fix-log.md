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

## App, skills, tests (Phases 3-8)

- Server: `chat/proposals.ts` (extraction, `seen`, stale check, tool commands, outcomes),
  `chat/service.ts` (item at send, attachments in messages, apply / dismiss), routes; uploads
  (15 MiB for the one route), bytes with an image allow-list, the tray snapshot scoped to the
  changed items' attachments, GitHub list / batch / preview without a tray entry.
- Web: proposal cards, composer attachments (paste, drop, chooser), planning hold, item page
  attachments and decisions, board counts, *Import from GitHub*, *Assess the issue (AI)* (its
  control was missing since 344).
- Skills: step 3 / 3.0, 4.2, 4.3, review prompt, 8.0 of the implement skill; stop-rules §1 step 0,
  §3 row 10; tandem-backlog and reference; the 242 item format.
- Found by the e2e paste test: an upload waited for the item to load and dropped the files
  silently - uploading needs only the slug now.

## Review round 1 (four independent testers, 2026-11-29)

Backlog tool (3 MUST, 6 SHOULD), server / security (1 MUST, 5 SHOULD), run integration (2 MUST,
9 SHOULD), web UI (0 MUST, 8 SHOULD). All MUST and SHOULD fixed with a test that failed before:

- MUST (three testers independently): text attachments were line-end converted by git
  (`* text=auto` + `core.autocrlf=true`); a 10 MB LF text grew to 11 MB on checkout and broke every
  run's `check` precondition -> `.gitattributes` `backlog/items/*/attachments/** -text`.
- MUST: a refused `replace` deleted the old spelling first -> removed only after every check.
- MUST: a Windows short name (`LONGFI~1.TXT`, C: generates 8.3 names) overwrote another
  attachment -> `~digit` refused, and a name the file system resolves to another file is refused.
- MUST: two applies of one proposal at once wrote twice / turned an applied proposal refused ->
  one apply per proposal at a time; the page sends the item revision.
- MUST: decisions did not reliably reach the spec -> specify carries them word for word under
  *Clarifications*; the reviewer reads them from `main`.
- SHOULD (tool): tracebacks for read-only / attachments-as-a-file; lone surrogates; git colour
  config broke `removed_imports`; `new` let a text create sections; setext / indented headings, a
  lone CR, an unclosed fence (would hide later sections); invisible format characters; COM0 /
  superscript device names; UTF-16 length; record() lost a spelling.
- SHOULD (server): a reset during an apply was undone; outcomes of a failed turn were lost; a batch
  stopped by the gate hid its results; during a run Claude read the branch's attachment.
- Found while fixing: the tray's undo restored the old spelling and then deleted the new one - on
  Windows the same file; deletions now run first.
- SHOULD (run rules): conflict after the branch exists; row 10 of the stop table; §0.4 steps a
  decision asks for are left to the maintainer; procedure decisions do not bind; general vs naming
  decisions; precedence over Approach; unfollowable / Expected-breaking / public-claim decisions
  stop; `decide` writes the decision into the item's `## Decisions`; the reason through
  `--input-json`; attachments copied into the feature's evidence at closing.
- SHOULD (web): a cut UTF-8 log shown as not text; clearing a field removed its input; a decided
  card diffed against the item now (showed the entry twice); Attach ignored the gate; the item page
  summary; accessible counts and link; clipped import selects; colliding paste names.
- Notes accepted: SVG previews as source text (served as a download, never inline); the import's
  severity default 5 (the tool's own default); an emptied number field reads 0; the stale card's
  extra buttons; `seen` is taken at send time (safer than the contract's turn end - contract
  amended); GitHub reads during a run see the run's branch (the import refuses duplicates).
- Results after round 1: test_backlog 189 / 189, vitest 584 / 586 (2 skipped as before),
  Playwright us9 3 / 3 and us4 1 / 1.

## Review round 2 (two independent testers on the fixes, 2026-11-29)

Tool / server (2 MUST, 3 SHOULD), web / run rules (1 MUST, 9 SHOULD). Fixed, each with a test:

- MUST: the attachments rule of `.gitattributes` was overridden by the later `*.cmd` / `*.bat
  text eol=crlf` lines (a later line wins) - the rule is the file's last, `-text -eol`; verified
  by a commit and a second worktree under `core.autocrlf=true` (LF `.cmd`, mixed `.BAT`, `.txt`
  byte-equal). The copies in `specs/*/evidence/attachments/` got the same rule.
- MUST: a case-only `replace` still unlinked the old spelling before the write, and the tray could
  not commit both spellings (one file on Windows, two to git) - `replace` now keeps the existing
  spelling and writes the new bytes atomically under it (notice `kept the name ...`).
- MUST (run rules): a decision the run correctly does not follow (procedure, a push) would still be
  a MUST finding of the review / CRITICAL of analyze and block the run - the spec marks each
  decision `binding` or `not followed (...)`, only binding ones bind analyze and the review.
- SHOULD: a refusal quoting a lone surrogate raised on a real console (tests ran into a StringIO) -
  stdout `backslashreplace`, tested in a subprocess; during a run Claude was pointed at a stale
  side-worktree copy - a fresh copy of main's blob in the state folder per message; stopped turns
  re-tell outcomes; the same decision appended from two replies is refused; a replacement already
  in place is not stale; the coarse item revision of round 1 refused the maintainer's own second
  apply - removed (the semantic checks and the in-flight guard remain); stop row 7 vs step 3.0;
  settling a cannot-follow stop (tandem-backlog); bidi controls in section texts; a list
  continuation before `---`; the import normalises a lone CR; web: accessible decision count,
  focus after the editor, one batch import per click, Windows-1250 logs preview as text.
- Notes accepted: `~digit` also refuses names like `report~2026.txt` (rename it); one renderer-only
  fence form (```` ```x``` text ````) is not refused (the tool's structure stays intact); a
  proposal id reused by a new conversation during an in-flight apply may answer busy for a moment.
- Intermittent: the 371 test *commits at once while a loop lives* failed 2 of 13 full vitest runs
  on the branch (0 of 2 on `main`; it starts a real loop and races its poll under the suite's
  parallel load); alone 3 / 3, then 7 full runs in a row green; the code it covers is not touched
  by this feature. The e2e tests Q1-Q5 and Q16 of 344 / 371 failed once under the testers' load
  and once idle (a race reading an item folder a run was removing - fixed in the tool), then 6 / 6.

## Review round 3 (one final tester, 2026-11-29)

1 MUST, 5 SHOULD, 3 NOTE - fixed:
- MUST: `npm run check` failed on Prettier formatting of the app's README (the test step after it
  never ran inside `check`) - formatted; `npm run check` is green end to end (589 tests).
- SHOULD: the same decision from two cards applied at the same moment was written twice - applies
  of one item run one after another (the duplicate check then sees the first); a shorter decision
  was refused as a substring duplicate - whole lines in a row are compared.
- SHOULD (run rules): a decision only partly a §0.4 step had no marker - `- binding except: <part>
  left to the maintainer (§0.4)`; a scope-narrowing decision would stop the run as "Expected
  unreachable" - a scope decision wins over *Expected*, the stop is for nothing reachable or a
  contradiction; "not there at HEAD" means what it names as existing; the contract
  `implement-skill.md` rewritten to the rules.
- NOTE: the tray summary of a kept spelling names the stored file and says replaced (the tool
  reports `replaced <name>`); Claude's copies are removed at reset and given as absolute paths when
  the state folder is outside the project (a linked worktree).
- Results: test_backlog 193 / 193, test_loop OK, `npm run check` green (vitest 589 passed, 2
  skipped), Playwright us9 3 / 3 + us4 1 / 1 after the last change; the whole suite 43 / 43 before
  round 3's server change.

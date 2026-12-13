# Fix log: feature 470

## Baseline (2026-12-13, branch 470-backlog-czech-overview at 0c428810)

- `bin/backlog.sh check` → `TOTAL: 0`
- `bin/backlog.sh lock status` → `free`; `bin/backlog-loop.sh status` → `loop: not running`, `lock: free`
- `python -m unittest tools/backlog/test_backlog.py` → `Ran 193 tests … OK`

## Work

### US4 - navigation line (T008-T011, T014)

- `tools/backlog/backlog.py`: `NAV_MARK` / `NAV_PREFIX` / `NAV_SEP`, `heading_anchor`, `first_section_line`,
  `navigation_line`, `place_navigation` (called by `render_overview`, i.e. by every write of BACKLOG.md),
  `navigation_finding` + rule `navigation` in `check()` (outside `Overview.errors`, so `sync` repairs it).
- First test run: 1 failure - moving the line out of the middle of the head left two blank lines, so a
  repaired file differed from the original (`navigation-misplaced`). Fixed: a blank line directly after a
  removed `Go to:` line is dropped when the previous kept line is blank. Then 197/197 OK.
- Fixture `tools/backlog/fixtures/valid/backlog/BACKLOG.md` gained the line (via `sync` on a copy); check `TOTAL: 0`.
- Tests: seeded rule `navigation` (missing), sub-rules stale / duplicated / misplaced, sync repairs each,
  counts follow new / move / remove, anchors.
- Real backlog: the line is written; counts 0/129/22/101/70/51/16 equal `BL list --section <s> --json`;
  `BL check` → `TOTAL: 0`; `git diff backlog/BACKLOG.md` = 2 added lines.

### Finding on the way (severity 3, fixed here): enterprise items' dependencies stored as `related`

- While checking the overview's data (`show --json` `dependents` was empty for
  `enterprise-decide-policy-root-and-semantics`), measured: 17 of the 44 enterprise items created on
  2026-12-13 (commit 0c428810) had their intended `depends-on` in `related` and `depends-on: []`.
- Cause: the creation loop read a TSV manifest with `IFS=$'\t' read`; tab is IFS whitespace, so an empty
  `related` column collapsed and `depends` shifted into it.
- Fix: `BL set <slug> 'related=[]' depends-on=<intended>` with a log line, for the 17 items (intended
  `related` was empty for all 17). A first attempt was refused for all 17 (CR from a Windows-written
  list; nothing written). Now `BL list --needs policy-layer-foundation` → 6 items; `BL check` → `TOTAL: 0`.
- T012: `python -m unittest tools/backlog/test_backlog.py` → 197 OK; backlog app `npm test` (vitest, shared fixture)
  → 36 files passed, 1 skipped; 692 tests passed, 2 skipped; exit 0.

### T015 - validation of the operation (independent agent)

- B1-B8 all pass (B5: 8 rows = `list --area enterprise --type decision`, same order; B6: 70 Inbox rows in
  `list --section inbox` order, a file in the scratchpad; B8: no guess); SC-002: 20 items of all six types and
  four sections - clean (two drafts had an inference, removed before judging); `git status backlog/` showed only
  this feature's earlier changes.
- 14 instruction gaps reported, all fixed in SKILL.md §2.17 and reference.md §7 (severity ≤ 3 each):
  position only in ordered sections (`show` gives null elsewhere); a *Related* line in the facts block; severity
  band words only for bugs, "importance N of 10" for other types; null / "-" → "not given"; titles translated
  with the slug; Czech plural forms; request parsing (strip language / file phrases; section word vs title part;
  area word vs title); file-name label defined; person-step "why a person" only when the item says; related
  titles and reasons in plain words; on-screen names (a registry key in Registry Editor) allowed, code-only names
  not; several items read with one `board --json --with-body`; decision options as a short list after the
  sentences; a type column in the table.

### T016 - refute-first review 1 (independent agent)

Tests at review time: tool 197 OK, loop + traces 138 OK, app vitest 692 passed / 2 skipped. Findings:

1. **Severity 3 - fixed.** A clean git merge of two branches that change the same count by the same amount
   leaves the line stale (reproduced in a temp repo: Inbox 3 rows, line says 2, `check` TOTAL 1) and the loop's
   gate then waits for a person; before 470 such a merge gave TOTAL 0. Fix: `NON_BLOCKING_RULES = {"navigation"}`
   in `backlog.py`; `loop.py` `tree_state` ignores those findings; the implement skill's start check does not count
   them (its `start` rewrites the line). Test `test_stale_navigation_line_alone_does_not_stop_the_loop`; negative
   control (`NON_BLOCKING_RULES` emptied) → the test fails (1 failure).
2. **Severity 2 - fixed.** Maintainer text above the sections starting with "Go to:" was deleted by every write.
   Now only the full form `^\s*Go to: [In progress](#in-progress)` is the tool's (`NAV_LINE_RE`); test
   `test_maintainer_text_starting_with_go_to_is_kept`.
3. **Severity 2 - already fixed** before the review returned (the reviewer read the first version): contract vs
   reference §7 format (Related line, type column, band words for bugs only).
4. **Severity 1 - already fixed**: Czech plural forms (reference §7 *Counts*).
5. **Severity 1 - fixed.** No leading blank line when nothing precedes the line (`test_place_navigation_without_a_title`);
   an indented copy is now recognised and replaced (`test_indented_copy_of_the_line_is_replaced`). A copy inside a
   section stays out of scope (a hand edit inside a table area; the tool only owns the head).

After the fixes: tool + loop + traces 339 tests OK.
- App suite re-run after the review fixes: 691 passed, 1 failed - `write-channels.test.ts` "commits at once while a
  loop lives" with `EPERM` removing its temp repo folder (a Windows file handle at cleanup, not an assertion); the
  file alone re-run: 13/13 passed. Encoding guard `tools/check_encoding.py --strict` → TOTAL: 0.

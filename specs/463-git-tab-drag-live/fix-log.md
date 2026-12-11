# Fix log - 463-git-tab-drag-live

Backlog item `git-client-tab-drag-live-animation` (the maintainer's report of 2026-12-11: "while
dragging nothing happens, it is visually static and the tab then just jumps"; asked to make it
"exactly the same as the drag and drop of tabs in the main file panel").

## Measurement before (main at a56a09e6)

- `build.cmd` (Debug x64) -> BUILD SUCCEEDED.
- New probe `probe/probe463.ps1` on the hidden desktop (fixture C:\tc463_probe, four repositories
  with titles of different widths, the window opened without a folder by the 462 Debug seam,
  the drag driven by mouse messages sent to the strip; the painted strip captured with
  PrintWindow and compared as horizontal "ink" masks; the item rects through
  `GC_TABS_ITEMRECT`). Result `probe/result_before.txt`: **11 FAIL**:
  - FOLLOW-PIXELS: alpha pressed and moved 40 px right is painted at shift **0** (overlap 988
    per mille with the picture before); ON-TOP: bravo's icon still painted where alpha should
    be;
  - SLIDE: bravo at its new left at the first sample (`0 0 0 ...` - a jump); DROP-GLIDE,
    CANCEL-GLIDE, PRESS-STOPS-GLIDE: the items at their final places at once;
  - ACTIVE-DRAG: bravo moved right by alpha's width did not move (462's rule needs the pointer
    past the neighbour's middle: about a neighbour and a half);
  - DROP-ORDER, CANCEL-ORDER PASS (the order logic of 462 is right); ANIM-OFF-SLIDE PASS
    trivially (nothing animates before).
- Reachable: every drag of a repository tab with two or more repository tabs (default
  configuration); `CGcTabs::Relayout` lays the dragged item out at its slot, `DragUpdate`
  changes only the slot, there is no timer.

## Decisions (implementation)

- The model is `src/tabwnd.cpp` (404 / 413): 150 ms, `1 - (1 - t)^3`, 16 ms timer, Esc read by
  the timer, the dragged tab on top, separators hidden while moving, a press ends a glide, no
  glide with *Animation effects* off.
- Offsets keyed by the item's `Id` (the frame rebuilds the items on every change), started by
  `Relayout` from the drawn positions taken before it ("first, last, invert, play") - only while
  a drag or a glide is on, or armed by a drop / cancel (research R2).
- Slot rule `SalGitDragSlotAt` = the panel's `SalTabDragSlot` generalised to unequal widths
  (research R3); 462's `SalGitDragSlot` and its test replaced.

## Implementation

- `src/common/salgitpage.h`: `SalGitDragSlotLeft`, `SalGitDragSlotAt`, `SalGitDragLeftMax`,
  `SalGitEaseOut`, `SalGitGlideOffset`; 462's `SalGitDragSlot` removed (its only caller replaced).
- `src/plugins/gitclient/gcwidgets.h/.cpp` (`CGcTabs`): `CGcTabItem::Id`; `GrabDx`, `DragLeft`,
  `DragId`; `Glides` (Id, From, Cur, Start), `Placed` (Id, layout left of the last layout),
  `GlideArmed`; `Relayout` captures the drawn lefts and starts glides (only while a drag / glide is
  on or a drop / cancel armed it, only among the same item ids, only with animation effects on);
  `DragUpdate` clamps the drawn left and takes the slot from it; `DragEnd` arms the glide;
  `WM_TIMER` (16 ms) reads Esc, advances the glides, stops when idle; `PaintItem` draws an item at
  its drawn rect (the dragged one last, opaque); `GC_TABS_DRAWNRECT`; tooltips deactivated during
  the drag; a press ends the glides.
- `src/plugins/gitclient/gcframe.cpp` (`UpdateTabs`): the item ids.
- `src/saltests/git463_tests.inc` (new), `git452_tests.inc` (462's slot test removed),
  `saltests.cpp` (include + call).

## Findings fixed on the way (severity <= 5)

- F1 (severity 2): a middle click (close) or a right click (select + context menu) during a left
  drag acted on the strip under the captured mouse - the close changed the items and cancelled the
  drag, the menu opened over a drag. The panel strip cancels a drag on a right press
  (`tabwnd.cpp` `WM_RBUTTONDOWN`) and ignores the middle button under a gesture. Now the same: a
  right press during a press or drag cancels it (`CancelDrag`; the right release that follows then
  selects the tab and opens its menu, as in the panel strip), a middle or right *release* while a
  tab is still pressed or dragged does nothing. Covered by reading (not driven by a probe row: two
  buttons at once; the panel's own rows do not drive it either).

## Checks

- `build.cmd` -> BUILD SUCCEEDED; `python tools/check_encoding.py --strict` -> TOTAL: 0 finding(s);
  clang-format: 0 violations in the changed files.
- `saltests`: 657,662 (462) -> **657,676 checks, 0 failed** (462's slot test removed, 463's added).
  Negative control: the slot rule's `<=` made `<` and the ease made square instead of cubic ->
  **10 failed** (git463_tests.inc lines 31, 36, 45, 46, 53 x3, 85, 96, 97); restored -> 0 failed.
- `probe463.ps1` after (`probe/result_after.txt`, after the review fixes): **25 PASS, 0 FAIL, 1 NOT DRIVEN**
  (MOUSE-REAL; 21 PASS before the review rows CANCEL-ON-TOP, SAME-TITLE, KEYMOVE-IN-GLIDE and
  KEYMOVE-IDLE were added);
  the registry restored identical. The first run after (`probe/result_after_run1.txt`) had one
  FAIL, ANIM-OFF-DROP - a defect of the probe's expectation (it subtracted the grab offset twice:
  wanted 253, the right value is the pointer minus the grab offset = 255, which the program drew);
  the expectation fixed, the code unchanged. Numbers: FOLLOW shift 40 px (before 0), bravo
  `113 81 37 13 6 6 1 0` (before `0 0 0`), delta back `335 397 ... 460`, a press ends the glide
  (371 -> 341).
- `probe462.ps1` regression (`probe/result_462_after.txt`, after the review fixes): **25 PASS (24 rows +
  BUGREPORTS), 0 FAIL, 1 NOT DRIVEN** - the same rows as
  after 462.
- Shots: `probe/shots/follow_0.png`, `follow_40.png` (alpha lifted, 40 px right, over bravo).

## Owed to a person (release checklist)

- A real mouse drag in the Git Client: smooth to the eye, the neighbours slide, the tab glides on
  release and on Esc; Light, Dark, High Contrast, 150 % DPI; Windows *Animation effects* off -> no
  glide (MOUSE-REAL NOT DRIVEN: no input desktop on the hidden desktop).

## Review

### Review 1 (independent agent, refute-first)

No MUST. Re-ran build, saltests (657,676 / 0), encoding, probe463 (21 PASS), probe462 (0 FAIL),
registry identical; its own negative control (animation off in run 1) failed exactly the four glide
rows - the probe tells a glide from a jump. Callers enumerated (drop handler, `MoveTab`, Esc
`CancelDrag`, Ctrl+Shift+PgUp/PgDn, capture loss, `WM_CANCELMODE`, `WM_DESTROY`, `WM_SIZE`): no
regression.

- **SHOULD-1 (severity 2, fixed)**: after a cancel the lifted tab was painted in index order without
  its opaque back, so gliding back it passed *under* its neighbour and the texts crossed for a
  frame or two (the panel strip cannot show it: its pressed tab is the active one, painted last).
  Fix: `Paint` keeps the tab of `DragId` last and opaque while its glide runs (after a drop or a
  cancel). New probe row **CANCEL-ON-TOP** (bravo dragged 110 px over alpha, `WM_CANCELMODE`,
  capture during the glide: alpha's icon ink under bravo): before the fix **FAIL** (overlap 557 per
  mille, `probe/result_review1_before.txt`), after **PASS**.
- **SHOULD-2 (severity 2, pre-existing from 462, fixed)**: the drag knew the pressed tab by index and
  title; with two repositories of the same folder name, a key move (Ctrl+Shift+PgDn) of the other
  one into the pressed index during the drag went unnoticed and the drop moved the wrong tab.
  Fix: `DragId` is taken at the press (`WM_LBUTTONDOWN`) and `Relayout` ends the press / drag when
  `Tabs[PressItem].Id` differs. New probe run 3 row **SAME-TITLE** (`one\repo`, `two\repo`,
  `charlie`): before **FAIL** (`repo,charlie,repo`), after **PASS** (`repo,repo,charlie`).
- **NOTE (F1 parity, adjusted)**: the panel strip cancels a drag on a right *press*; the Git strip only
  ignored the right / middle release. Now `WM_RBUTTONDOWN` during a press or drag calls
  `CancelDrag` (the panel's behaviour); the right / middle release stays ignored.
- NOTE: T013's release-checklist line is written at closing (step 8) - done there.
- NOTE: `GC_TABS_DRAWNRECT` answers in Release too, as 462's `GC_TABS_ITEMRECT` does; only the
  animation-off switch is Debug-only (FR-011). Accepted.

Checks after the fixes: `build.cmd` BUILD SUCCEEDED, saltests 657,676 / 0 failed, clang-format 0,
probe463 23 PASS / 0 FAIL, probe462 0 FAIL, registry identical in every run.

### Review 2 (independent agent, refute-first, of 908aa671)

No MUST. Re-ran build, saltests (657,676 / 0), encoding, probe463 (23 PASS), probe462 (0 FAIL),
registry identical. Review 1's fixes hold; a stale `DragId` cannot lift or glide an unrelated tab
(used only with `DragOn` / `GlideArmed` / its own non-zero glide; tab ids are never reused,
`NextTabId++`).

- **SHOULD-1 (severity 2, fixed)**: a key move (Ctrl+Shift+PgUp/PgDn) during the 150 ms glide after a
  drop or cancel was animated - `Relayout` continued glides for any same-item layout while glides
  ran, against spec.md (only the drag animates; a change during a glide ends it). Fix: a layout
  that is neither a drag, nor an armed drop / cancel, nor the drop's own `WM_GC_TABMOVE` (new
  `InDrop` flag around the `SendMessage`) and that moves an item ends the glides at once. New probe
  rows **KEYMOVE-IN-GLIDE** (+ control KEYMOVE-IDLE): on the build without the fix **FAIL** (charlie
  `125 226 170 136 ... 113`, `probe/result_review2_before.txt`; the control PASS), after **PASS**
  (`125 113 113 ...`; the first sample is taken before the posted key command is handled).
  A first version of the fix without `InDrop` broke DROP-GLIDE (`228 228 ...`: the drop's move
  comes in a second layout from the frame) - caught by the probe, fixed by the flag.
- NOTE (fix-log wording, corrected above): the right release after a right press that cancelled the
  drag selects and opens the menu - parity with the panel strip.
- NOTE (not changed): Esc is read by the strip's timer (`GetAsyncKeyState`) and by the window's
  Esc command; if the timer cancels first, the Esc key message that follows finds no drag and,
  with the New Tab page active, closes it. Needs Esc pressed inside the timer handler's
  microseconds; the panel strip has the same race; not reproduced. Severity 1, recorded.
- NOTE (not changed): a resize during a drag clamps the dragged tab only at the next mouse move;
  resizing while holding the mouse on the strip is practically impossible. Severity 1, recorded.

Checks after the fix: `build.cmd` BUILD SUCCEEDED, saltests 657,676 / 0 failed, clang-format 0,
probe463 25 PASS / 0 FAIL / 1 NOT DRIVEN, probe462 0 FAIL, registry identical. No MUST in either
review, so no third review is due (SKILL step 7); the fix is covered by its new probe row and its
negative control.

ALARM from the maintainer to feature 512 and every agent you run: the goal is a stable, fully working program. A fix that hides or breaks content is a failure, however good the colours look. These rules are binding for the rest of this run; pass them word for word to every agent you launch (implementers, verification agents, reviewers).

1. FUNCTION FIRST. A Dark-look change is acceptable only if every window, page, dialog and menu still shows ALL of its content: every label, button, check box, field, list row, tree item, tab and menu item. It must be readable and usable, in Dark AND Default, before and after a live theme switch. Missing, hidden, blank or partly painted content is a severity-9 regression.

2. CONTENT INVENTORY. For every capture pair, the probe and the checkers compare content, not only colours:
   - the list of child windows (EnumChildWindows: class, id, text, IsWindowVisible, rect) of BEFORE vs AFTER must match;
   - every control visible before is visible after;
   - text pixels are present where the control's text is.
   A page whose child count, visible count or text coverage drops is a FAIL, never "a capture artefact", unless a second capture method (window DC and PrintWindow) AND the child-window inventory both prove the content is there.

3. NO EXPLAINING AWAY. "Timing", "capture artefact" or "PrintWindow limitation" may be written only with a measured proof: the same page captured by two methods, the child inventory, and a run on HEAD0 under the same conditions. Otherwise it is a defect and is fixed.

4. BLANK-PAGE GATE. Before any verification round, run an automated blank check over ALL after captures against before: uniform area, edge density ratio, child inventory. Any page under 70% of BEFORE's content is a hard stop: find the cause, fix it, re-capture. Report the full list, not a sample.

5. ROOT CAUSE NOW. The current case is Configuration pages in Dark, e.g. Change Drive Menu and Drive Bar, History, General edit, Autoconfig: the right page is empty, OK / Cancel / Help are missing, the tree is cut at Editors. It is blank in Dark after 4 retries and fine in Default. Find which change of implementation round 1 causes it (likely I2's control theming: subclass / WM_PAINT / WM_ERASEBKGND / WM_CTLCOLOR* / a remap that paints over the children, or children not created or hidden). Bisect I1 / I2 / I3 if needed. Fix it, add a saltests or probe check that would have caught it, and record it in fix-log.md as a regression of round 1.

6. REGRESSION SWEEP. After the fix, re-run the complete before / after material for the core AND all plug-ins. Every capture must pass the content inventory in both themes. Also check that normal functions still work in Dark: the Configuration dialog opens every page, OK / Cancel close it, menus open and execute, the viewers show their content.

7. VERIFICATION AGENTS get, explicitly:
   - the before captures, the after captures and the inventories;
   - this rule set;
   - the duty to list every missing or changed piece of content by name.
   Colours are judged only after content is proven complete. A checker who passes a page without checking content has failed.

8. NO CLOSE WITH ANY OPEN CONTENT LOSS. The item is closed only when the blank-page gate and the content inventory are clean for every capture, and a refute-first reviewer confirms no functional regression in the diff (painting, subclassing, hiding, sizing, message handling).

Be careful. Check what exists before you change anything. Do not lose committed work. Keep the registry backup and restore discipline. The maintainer is watching this closely.

---

Maintainer, binding for feature 512: if the cause of the blank Dark pages is slow repainting, that is ALSO a fatal defect.

A page that repaints so slowly that a capture lands mid-paint is a defect the user sees: flicker, half-drawn pages, lag. The speed of the whole program is crucial. So:

1. PERFORMANCE GATE. Measure the repaint time of every changed surface in Dark vs HEAD0: Configuration pages, dialogs, lists, menus, viewers. Use WM_PAINT duration / RedrawWindow with RDW_UPDATENOW timing, repeated and with the median given, plus CPU while idle.
   - The Dark paint must be no slower than HEAD0's Dark paint within noise (target: within +10%, never visibly slower).
   - The Default paint must be unchanged.
   - Record the numbers in fix-log.md and in the closing report.
2. NO PER-PIXEL WORK IN HOT PAINT PATHS. Per-pixel remaps (GetPixel / SetPixel, read-back of a whole DC, brightness remap of a full control on every WM_PAINT) are not acceptable on frequently painted controls. Draw in the right colours directly: theme colours, brushes, WM_CTLCOLOR*, owner/custom draw. If a remap is truly unavoidable, limit it to the smallest region, cache the result, and prove with measurements that the cost is invisible.
3. Re-check the parts of feature 511 that use a read-back / remap (the hot key field remap, ThemeDisabledEtchRemap) for paint cost too, and report the numbers.
4. Add an automated check to the probe that fails when a page's repaint time exceeds HEAD0's by more than the threshold. This joins the blank-page gate before any verification round.
5. Verification agents and reviewers get this rule as well: function first, then speed, then colours.

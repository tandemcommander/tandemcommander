---
title: Tooltips of open windows do not follow a change of the text size
type: bug
status: new
severity: 3
area: panels-ui
source: review:570
who: agent
created: 2026-12-29
updated: 2026-12-29
verified: -
effort: S
feature: -
related: []
depends-on: []
reason: -
---

# Tooltips of open windows do not follow a change of the text size

## Problem

Left over from review round 4 of feature 570 (all of severity 1-3, by the rule they are not fixed in the run):

1. **Tooltips (severity 3).** A tooltip gets its font once, when it is made. When the text size of Windows changes while a viewer
   or a Git Client window is open, its tooltips keep the old size next to a text of the new size. By reading the code the same
   happens when the window comes to a monitor of another scaling. Besides, theming the tooltip after the font was set can throw
   the font away (Windows build 26300): above 150 % of text size the tooltips would then be larger than the 150 % everything else keeps.
2. **Rounding (severity 2, since 536).** A dialog that passes through several scalings (100 -> 150 -> 200 -> 225 -> 100 %) comes back
   with controls up to 4 px beside their place. No text was cut.
3. **Self-extractors (severity 1).** Nothing measures whether the translated texts of the dialogs of the self-extracting archives fit
   in the new font (`tools/translate/fit.py` does not read them). No self-extractor is shipped at present.

## Evidence

At `641eb92eb`:

- `src/viewer3.cpp` (`HToolTip`, font set before `ThemeApplyToTooltip`), `src/mainwnd3.cpp` (`ToolTipWindow`, the split bar),
  `src/plugins/gitclient/gcwidgets.cpp` (`GcCreateTooltip`), `src/plugins/mdview/viewer.cpp` (`ShowCopyNotice`): `WM_SETFONT` with
  `SalUiStatusFont` once; no handler of `WM_SETTINGCHANGE` or `WM_DPICHANGED` sets it again.
- Measured by the reviewer on bare tooltip controls: one that got `WM_SETFONT` keeps its font at `WM_SETTINGCHANGE`, an untouched one
  takes the new one; `SetWindowTheme` put a font of -18 back to -12 on build 26300, on build 26100 it stayed -18. Not driven in the
  running program.
- Rounding: `SalDpiScaleDialog` (`src/saldpi.cpp`) scales the rectangles of the last scaling, not those of the first.

## Expected

- A tooltip has the font of its window's text after a change of the text size and of the scaling, and never more than 150 %, in both
  themes: the font is set after the theming and again when the window learns of the change (one helper for all places).
- A dialog that comes back to its first scaling has every control in its first place.
- The texts of the self-extractor dialogs are measured in all languages, or a sentence says why not.

## Log

- 2026-12-29 — created (source review:570)

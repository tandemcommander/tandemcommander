---
title: Dark theme: PictView has a light menu line and background; disabled menu items unreadable
type: bug
status: in-progress
severity: 4
area: pictview
source: manual
who: agent
created: 2026-12-17
updated: 2026-12-17
verified: 2026-12-17 c144d697
effort: L
feature: 511
related: [dark-checkbox-labels-other-windows-builds]
depends-on: []
reason: -
---

# Dark theme: PictView has a light menu line and background; disabled menu items unreadable

## Problem

In the Dark theme the PictView image viewer does not look dark everywhere, and disabled menu items
cannot be read. The maintainer reported on 2026-12-16 (screenshots in `attachments/`):

1. **A bright line under PictView's menu bar** (*File / Edit / View / Tools / Help*), between the
   menu bar and the toolbar - it must be dark and blend with the dark chrome.
2. **The area around the picture is light grey** (about `#ABABAB` in the screenshot) - in Dark it
   must be markedly darker, towards black.
3. **Disabled menu items are unreadable**: in *View > Pages* the disabled items (*Previous*,
   *Next*, *First*, *Last*, *Go to page...*) are dark grey on the dark menu. This is most likely
   **not PictView's alone**: every menu and submenu of the whole program in Dark (the core's menus,
   the panels' context menus, every plug-in's menus) may draw disabled items the same way - one
   global place or several.

## Evidence

Reported by the maintainer, 2026-12-16, Tandem Commander 0.6.1 tree (`55cb1f11`), Windows 11,
Dark theme:

- `attachments/pictview_dark_1.png` - PictView main window: the light line under the menu bar;
  the light grey background left of the picture.
- `attachments/pictview_dark_2.png` - *View > Pages* submenu opened: the five disabled items
  barely visible (dark grey text on the dark menu background), the enabled items light.
- Not measured in code yet (by the screenshots only). Earlier dark work on PictView: feature 427
  (toolbar, status bar - the release checklist line "PictView viewer's toolbar ... no light-grey
  part"), feature 044 / 049 (dark headers), the dark menus of the core (`ThemeRebarCustomDraw`,
  418) - read their `specs/FEATURE-HISTORY.md` entries first.

## Expected

In Dark: no light line between PictView's menu bar and toolbar; the background around the picture
near black (the exact colour chosen by the run and checked by the UI review); disabled items of
every menu and submenu of the program readable - clearly lighter than now, still clearly disabled
against enabled items - in the core and in every plug-in that draws menus. The Default (light)
theme and the Classic icon set unchanged. Before / after screenshots of the application, taken by
probes on the hidden desktop, show each point; independent verification agents confirm them.

## Decisions

- Several independent UI-specialist agents each analyse PictView's Dark UI on their own, from screenshots of PictView in its various functions (main window, menus and submenus, toolbar, status bar, full screen, dialogs and settings, other views); the run consolidates their findings and recommendations and then implements the fixes - the maintainer wants several independent expert views before the change (2026-12-16)
- The unreadable disabled menu items are not PictView's alone: they most likely affect every menu and submenu of the whole program in Dark (the core's menus, the panels' context menus, every plug-in's menus). The run finds out where the disabled colour comes from - one global place or several - measures it with screenshots across the program and fixes it everywhere it occurs, not only in PictView - the defect is program-wide (2026-12-16)
- In Dark the background around the picture is markedly darker, towards black, and the line under PictView's menu bar is dark and blends with the dark chrome - the maintainer's look for the dark concept (2026-12-16)
- Everything is tested in detail: before / after screenshots of the application, independent verification agents, several verification iterations until clean - the maintainer wants the result verified visually, not only by code (2026-12-16)

## Approach

- Measure first: screenshots of PictView in Dark in its functions (main window, every menu and
  submenu, toolbar, status bar, full screen, dialogs, settings pages, capture), and of the core's
  and other plug-ins' menus with disabled items (e.g. the core's *Edit* menu with nothing
  selected, the Git Client's menus, File Comparator, Renamer), pixel-sampled.
- Find where the disabled menu text colour comes from: the core's owner-drawn / dark popup menu
  code, a uxtheme dark-mode menu (`SetPreferredAppMode` / `AllowDarkModeForWindow`), or each
  plug-in's own; fix it in the shared place if it is one, and in each other place it occurs.
- The menu-bar line: the non-client / menu bar bottom border Windows draws (often fixed by
  painting the 1-px line in `WM_NCPAINT` / `WM_NCACTIVATE` or a custom `UAH` menu-bar draw), or a
  PictView separator / rebar border.
- PictView's background: its window class brush or its paint of the area outside the picture;
  check whether the user can choose a background colour in PictView's settings (then Dark changes
  only the default, never a colour the user set - record the choice).

## Notes

Severity 4: a readability defect (disabled items) and wrong dark chrome; no function lost. Area
`pictview` (first table row), but point 3 is program-wide. Related: GitHub #25
(`dark-checkbox-labels-other-windows-builds`, PictView settings' checkbox labels black on some
Windows builds) - another Dark defect in PictView, not this one. The maintainer asked on
2026-12-16 to put this item at position 1 of *Next* after the four items 507-510 and to run it at
once; it should ship in 0.6.1.

## Log

- 2026-12-17 — created (source manual)
- 2026-12-17 — added to Decisions
- 2026-12-17 — attached pictview_dark_1.png (71.2 KB)
- 2026-12-17 — attached pictview_dark_2.png (78.4 KB)
- 2026-12-17 — moved to Next position 1
- 2026-12-17 — verified at c144d697: still present at c144d697: probe pvdark511 Dark - core CMenuPopup disabled items 1.46:1 in 6 of 8 main menus and PictView menus; PictView chrome 2655 light px; background ABABAB
- 2026-12-17 — run started, feature 511

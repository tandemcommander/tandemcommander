# Research - 512-dark-program-wide

Measured / read at `a3e853aa`. The colours the fixes use are settled later by the coordinating
agent (maintainer decision 1c) in `fix-log.md` *Palette*; this file decides the techniques.

## R1 The light line under the viewers' menu bars

- Decision: Code View and MD View paint the 1 px row between the menu bar and the client area with
  the Dark menu-bar colour after every `WM_NCPAINT` / `WM_NCACTIVATE` - the technique Git Client
  already uses (`CGcFrame::PaintMenuBarLine`, `src/plugins/gitclient/gcframe.cpp`, 449).
- Rationale: a menu bar with owner-drawn items keeps the system's light separator row in the
  non-client area; nothing else removes it without UAH (undocumented) messages.
- Alternatives: the undocumented `WM_UAHDRAWMENU*` messages (rejected: undocumented, nothing in the
  tree uses them); removing the menu bar for a custom bar (rejected: far larger change).

## R2 Submenu arrows of the plug-ins' own dark menus

- Decision: the item paint (`DarkMenuDrawItem`, Code View and MD View; `GcDarkMenuDrawItem`, Git
  Client) draws the arrow itself for an item with a submenu, in the item's text colour (normal,
  selected, disabled), sized from the window's DPI, and then excludes the item rectangle from the
  DC's clip region so that the arrow the system draws after `WM_DRAWITEM` is clipped away. Whether
  an item has a submenu is recorded in its paint data when the dark rendering is applied (and read
  live as a fallback).
- Rationale: the system draws its arrow into the same DC after `WM_DRAWITEM`; excluding the item
  rectangle is the documented-behaviour-compatible way used by owner-drawn menus to suppress it.
- Alternatives: drawing a Marlett glyph (rejected: font-dependent size); leaving the system arrow
  and recolouring (impossible - its colour is fixed).

## R3 Checkboxes

- Decision: in Dark a checkbox is drawn like the program's dark radio button (049,
  `ThemeRadioGlyphSubclassProc`): classic drawing for the label (its colour from the dark
  `WM_CTLCOLORSTATIC`), then the glyph square overlaid with a box drawn by the program - frame,
  inside and mark in palette colours, states checked / unchecked / indeterminate / disabled; the
  focus rectangle and the label stay native. Push-like and owner-drawn buttons are left alone.
  The colour choice per state is a pure rule in `src/common/themes_controls.h` with saltests.
- Rationale: one rule for the two glyph kinds (the maintainer: the accent blue does not fit); the
  overlay technique is proven in the tree (radio 049, disabled labels 511).
- Alternatives: keep the system dark style and recolour only the accent pixels (rejected: accent
  colour varies per user, anti-aliased edges); custom-draw `NM_CUSTOMDRAW` of buttons (rejected:
  the classic overlay is already the program's pattern).

## R4 Edit and combo box borders (focus)

- Decision: in Dark the border of a text box (an edit with a client edge or border) and of a combo
  box is repainted by the program after the native paint - edit: after `WM_NCPAINT`, combo: after
  its `WM_PAINT` - in the palette's rest or focus colour; focus changes (`WM_SETFOCUS` /
  `WM_KILLFOCUS`, a combo's edit child's `EN_SETFOCUS` / `EN_KILLFOCUS`) repaint the frame. Pure
  rule (rest / focus / disabled -> colour) in `themes_controls.h`.
- Rationale: the system's dark edit / combo class draws a near-white focus border; it offers no
  colour setting.
- Alternatives: classic (unthemed) edits (rejected: the classic sunken edge is the light 3D pair,
  and it would change the scrollbars).

## R5 Group box frames

- Decision: the Dark group box frame (`ThemeGroupBoxSubclassProc`) is drawn as the palette's frame
  line (one rule with the separators), replacing the etched pair whose dark line is `#101010` on
  `#2D2D2D` (1.3:1).
- Rationale: 511's verification and the related Inbox item.

## R6 The sheet tab strip's insets (related 511 item)

- Decision: `ThemePaintSheetTabs` scales its icon inset and the selected tab's growth by the tab
  control's DPI (`MulDiv(n, dpi, 96)`).

## R7 Everything else

- Decision: the reviewers' consolidated findings decide; a finding is fixed in this feature when it
  falls under a palette rule (severity <= 5, rule 11); otherwise an Inbox item. System-drawn
  windows (common dialogs, native menus) are limits.

## R8 The agents' system (maintainer decision 1)

- Decision: see `plan.md` *The system*; artefacts per `contracts/`.
- Material probes run strictly one at a time (they share the product's registry key and the
  hidden desktop): every probe of the run takes the named mutex `Local\Tandem512Probe` for its
  whole run and refuses to start while a foreign `tandemcommander.exe` runs or appears during the
  run (memory of 2026-12-16).
- Implementation agents work in their own git worktrees with their own build folders; the run
  merges their commits into the feature branch and builds and probes the merged tree.

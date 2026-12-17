# Closing report - 511-dark-pictview-menus

Backlog item: dark-pictview-chrome-and-unreadable-disabled-menu-items - Dark theme: PictView has a light menu line and background; disabled menu items unreadable
Outcome: closed

## What changed

- **Disabled menu items, program-wide.**
  - The core's shared popup menu (`CMenuPopup`, `src/menu3.cpp`) serves the core's menus, the
    panels' context menus and every plug-in menu built with SalamanderGUI.
  - In Dark it now draws a disabled item flat in `COLOR_GRAYTEXT` (`#969696`), and a selected
    disabled row in `#AAAAAA`. Icons, menu bitmaps and submenu arrows are flat grey silhouettes.
  - Before, everything was etched: `#464646` on `#2D2D2D`, 1.46:1.
  - Default runs the old code unchanged.
  - The rules are in `src/common/themes_menu.h`, with saltests `TestDarkMenuDisabledLook511`.
- **PictView in Dark:**
  - the rebar takes the Dark colours (no light line under the menu bar);
  - the image window and the Histogram graph get a dark client edge;
  - the default background around the picture is `#202020` (was `#ABABAB`); a colour the user
    chose is kept;
  - the Histogram window is themed and follows a live theme switch.
- **Found on the way and fixed:**
  - **Plug-in property sheets had a light frame** (PictView, File Comparator, FTP, DemoPlug,
    DemoView). Their centring code dropped the core's sheet subclass; it is now
    `src/plugins/shared/spl_sheetcenter.h`, a comctl subclass that removes itself.
  - **The comctl tab strip of a sheet was light.** The core paints it in Dark
    (`ThemePaintSheetTabs`).
  - **Etched separators kept a white line.**
  - **Disabled radio-button labels were etched** (`ThemeDisabledEtchRemap`, saltests
    `TestDarkDisabledRadioLabel511`).
  - **The hot key field (`msctls_hotkey32`) was blank in Dark.** It now paints itself natively;
    the field is read back from the window DC and remapped by brightness, ClearType fringes
    included.

## Measurements (before / after, commands)

Probe `specs/511-dark-pictview-menus/probe/pvdark511_probe.ps1` on the hidden desktop
(`tools\run_on_hidden_desktop.ps1`). The registry is backed up, restored and checked identical
after every run.

| Check (Dark) | before (HEAD0 `c144d697`) | after (after7 / after8) |
|---|---|---|
| disabled menu rows, core / panels / PictView / View > Pages | 1.46:1 | 4.66:1 (selected row 3.66:1) |
| `PV-LINE`, light pixels under PictView's menu bar | 2655 | 0 |
| `PV-EDGE`, light pixels in the image window's edge | 4236 | 0 |
| `PV-BACK`, the background around the picture | `#ABABAB` | `#202020` |
| sheet frames (PictView, FTP, File Comparator), light pixels | 16211-22132 | 0 |
| sheet tab strips | `#F0F0F0` / `#F3F3F3` | `#2D2D2D` / `#262626` |
| hot key field | blank | 7 states PASS, 0 coloured or darker pixels |
| Histogram caption | `#F3F3F3` | `#202020` |

- **Default and the Classic icon set:** unchanged. Every row painted in both captures is
  pixel-identical against the old build with the same icon data (`before3`, `before3classic`);
  the differences are capture timing, the clipboard and cached plug-in names.
- **Results:** `probe/result_before*.txt` and `result_after*.txt`; captures in
  `probe/captures_*`.

## Checks (encoding guard, build, saltests, probes - with numbers)

- `build.cmd`: BUILD SUCCEEDED.
- saltests: 660,455 checks, 0 failed (660,433 at HEAD0).
- `python tools/check_encoding.py --strict`: TOTAL 0.
- `BL check`: TOTAL 0.
- Probe after7 (full): every Dark row PASS except File Comparator pages 1-2. Those are NOT DRIVEN:
  the *Colors* page blocks a synchronous repaint in Dark, also before 511, so this is
  pre-existing.
- Probe after8 (dialogs): `ROWS: 0 FAIL`.
- Probe after7classic: `ROWS: 0 FAIL`.

## Reviews (findings and what was done)

- **UI review (decision 1):** three independent UI agents; consolidated table in `fix-log.md`.
- **Verification rounds (decision 4):**
  - round 1: blank tab strip, etched radio labels - fixed;
  - round 2: clean;
  - round 3: hot key ClearType fringes - fixed;
  - round 4: clean, with two cosmetic findings in the Inbox.
- **Refute-first reviews:**
  - round 1: no screenshots across the program, plug-in sheets not measured - probe sections
    `Run-Across` and `Run-PluginSheets` added;
  - round 2: the hot key showed a white box and its probe row passed on it - fixed with a stricter
    row; Classic icon set measured; File Comparator block put in the Inbox;
  - round 3: ClearType fringes; `PrintWindow` unreliable under load - the field is now read from
    the window surface in seven states;
  - round 4: no MUST; severity 1-3 findings to the Inbox; spec FR-003 wording fixed.

## Owed to a person (the lines added to the release checklist)

- **The CHANGELOG entry.** `CHANGELOG.md` has no unreleased section, so the maintainer adds it
  under the next release:

  > - **Dark theme: disabled menu items were almost unreadable, and PictView had light bars and a
  >   light grey background** (feature 511):
  >   - disabled items in the menus of the program, the panels' context menus and the plug-ins'
  >     menus are drawn in a clearly readable grey;
  >   - PictView's window in Dark has no light line under the menu bar and no light edge around
  >   the image, the area around a picture is near black and the Histogram window is dark;
  >   - the plug-ins' settings windows (PictView, FTP Client, File Comparator) are dark with a
  >   dark tab strip, and the hot key field in PictView's Screen Capture dialog shows its keys.
  >
  >   Menus drawn by Windows itself stay light; the Default theme is unchanged.

- **Four lines in `manual-checks-owed-before-the-next-release`**, all on a real screen in Dark:
  1. the disabled menu items across the program, also with the Classic icon set, and the submenu
     arrows;
  2. PictView's window and the Histogram, with a live theme switch;
  3. the settings sheets with the keyboard (FTP in German or Czech; File Comparator's *Colors*
     page);
  4. the hot key field, typing keys, with no white flash.

## Findings fixed on the way (severity 5 or less, stop-rules rule 11)

- **Plug-in sheet frames light** (the centring code's attach / detach) - `spl_sheetcenter.h`.
- **Comctl tab strip light** - `ThemePaintSheetTabs`.
- **Etched separators with a white line; etched disabled radio labels.**
- **The hot key field blank, then a white box, then ClearType fringes** - window-surface
  readback, with the remap by brightness.
- **PictView's Histogram caption light** - `ThemeApplyToTopLevel`.

## New Inbox items (slug - title)

- `dark-theme-group-box-frames-are-nearly-invisible` - Dark theme: group box frames are nearly invisible
- `dark-theme-pictview-zoom-dialog-combo-box-shows-a-white` - Dark theme: PictView Zoom dialog combo box shows a white focus frame
- `plug-in-property-sheets-show-cancel-and-help-in-the-system` - Plug-in property sheets show Cancel and Help in the system language
- `pictview-image-properties-shows-compression-no-error` - PictView Image Properties shows Compression: No error.
- `dark-sheet-tab-strip-icon-inset-and-selected-tab-growth-do` - Dark sheet tab strip: icon inset and selected-tab growth do not scale with DPI
- `file-comparator-settings-the-colors-page-blocks-a-repaint-in` - File Comparator settings: the Colors page blocks a repaint in Dark
- `dark-theme-a-disabled-hot-key-field-keeps-the-enabled-field` - Dark theme: a disabled hot key field keeps the enabled field colour
- `dark-remap-of-date-picker-and-hot-key-pixels-has-no-saltests` - Dark remap of date picker and hot key pixels has no saltests rule

One item added during the run, `pictview-multipage-images-in-the-view-menu-shows-no-submenu`, was
removed again as not reproduced: the probe had captured the popup before its submenu arrows were
painted.

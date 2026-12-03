# Data model - 448 tabs-startup-no-jump

No stored data changes: the registry values of feature 078 (`{Left,Right} Panel\Tabs\<n>\Path` and the
other per-tab values, `Active Tab`, the legacy `Path` of the active tab, `Configuration\Panel Tabs`) are
read and written exactly as before.

## In-memory state touched

- **Panel tab (`CPanelTab`, record `CSalTabRecord`)** - `Location` (external form, at most
  `SAL_TAB_LOCATION_MAX` bytes including the terminator; empty = no location yet).
  New rule (`SalTabTakeStartLocation`, after review 1): at start-up, before the strip is first shown, the
  `Location` of the active tab is replaced by the panel's saved start-up path (the disk path the panel
  opens) **only if** the whole path fits; a path that does not fit leaves the location as it was (never
  cut). The capture at the end of the start-up overwrites it with the real location anyway, so what is
  saved does not change. The icon kind of a replaced location is *unknown* (resolved when painted).
- **Tab strip window (`CTabWindow`)** - exists or not; created at most once per panel at start-up.

## Start-up sequence (tabs on, configuration present)

| Step | Before 448 | After 448 |
|---|---|---|
| load panels' configuration (tabs, paths) | yes | yes |
| active tab takes the start-up path (title of the first frame) | - | yes (when it fits) |
| create and lay out the strips (window hidden) | - | **yes** |
| show the window (`SetWindowPlacement`), paint | yes | yes |
| change panels to start-up / command-line paths, paint | yes | yes |
| turn strips on: capture active tab | yes | yes |
| ... and create the strips (layout change, visible jump) | **yes** | no - repaint only |

Tabs off and the start without configuration: unchanged.

# Contract: the interface font

- `src/common/saluitext.h` - the rule without Windows calls (C and C++): limit of a font height, points of a dialog, points that fit, reading and
  rewriting the font of a `DLGTEMPLATEEX`, base-unit arithmetic. Tested in `saltests`.
- `src/common/saluifont.h` - the same for a running program (header-only: core, plug-ins, self-extractors in C++):
  - `SalUiGetNonClientMetricsW(ncm, dpi)`, `SalUiLimitMetrics(ncm, dpi)`: the fonts of Windows with the limit;
  - `SalUiFallbackFont(dpi)`, `SalUiMenuFont(dpi, bold)`, `SalUiStatusFont(dpi)`: shared fonts, never deleted; the first for a window that has no font (was `DEFAULT_GUI_FONT`);
  - `CSalUiTemplate t(module, resID, parent)`: the template to create the dialog from; `t.Get()` is the resource itself when nothing changes, NULL only
    when the resource does not exist;
  - `SalUiDialogPoints(dpi)`, `SalUiFitPoints(parent, cx, cy, style, exStyle)`.
- Every dialog of the core and of the shipped plug-ins is made by `CDialog` (winlib, winliblt), `SalDialogBoxParamU8`, `SalCreateDialogParamU8`, or from a
  `CSalUiTemplate`. A template is written `FONT 9, "Segoe UI", 400, 0, 0x1`.
- An interface font comes from `SalDpiGetNonClientMetrics` / `SalDpiGetIconTitleFont` (core) or `SalUiGetNonClientMetricsW` (plug-ins), or from
  `WM_GETFONT` of the dialog - never from a stock object or an old face.
- `tools/check_ui_fonts.py` refuses the rest; a place that must stay is marked `// ui font: <reason>`.
- Debug builds only: the environment variable `TC_PROBE_TEXT_SIZE` (percent) stands for the text size of Windows.
- The plug-in interface does not change.

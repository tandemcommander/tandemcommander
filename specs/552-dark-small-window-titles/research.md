# Research: Dark title bar on every window of the program

Measurements: [fix-log.md](fix-log.md). The audit of all sites: [audit.md](audit.md).

- **R1 - why the bar is light.** Windows draws the bar; it is dark only with `DWMWA_USE_IMMERSIVE_DARK_MODE`, which `ThemeApplyToTopLevel` sets. `CWaitWindow` is a
  plain window (`CreateEx`), so no dialog class did it for it. Measured: `#F3F3F3` without, `#202020` with the attribute, for the wait window's own style.
  *Decision*: the call belongs into `CWaitWindow::Create`, right after `CreateEx`: both ways to show the window (`Create` itself, the wait thread) come later.
  *Rejected*: a central hook in `CWindow::CreateEx` or a CBT hook - it would reach windows of older plug-ins that paint light content.
- **R2 - PictView's scan progress.** A raw dialog on a thread of its own, no theming at all. *Decision*: the helper pattern of ZIP (`ZIPThemeDlgMsg`):
  `ThemeApplyToDialog` in `WM_INITDIALOG`, `ThemeHandleCtlColor` for the rest.
- **R3 - the import at the start.** The theme is read before the splash screen, the import comes later; graphics, colours and the title bar are made from the old value.
  *Decision*: read theme and icon set again from the configuration that will be loaded, before the graphics are made - then nothing has to be corrected afterwards.
  *Rejected*: correcting the title bar alone after `LoadConfig` (the window is shown inside it, and the panel colours would stay wrong).
- **R4 - a theme switch.** `SetThemeMode` corrects the main window only; other windows do it if they thought of it. *Decision*: `ThemeApplyToTopLevel` marks the window
  (a property) in both themes; after a switch the core sets the attribute on every marked window of the process. The property that says "darkened" is not touched there:
  the window's own later call needs it to restore its children. Dialogs are marked separately and get a registered message, because their controls can be re-themed only by
  their own thread; `CCommonDialog` and winliblt's `CDialog` answer it with `ThemeApplyToDialog`.
  *Rejected*: a subclass on every dialog (feature 511: attach / detach of plug-in classes drops it), `WM_SYSCOLORCHANGE` to all (older plug-ins would rebuild).
- **R5 - windows without a title bar.** The attribute does nothing for them. The splash screen's border is one grey pixel (`#646464`) in both themes - fine. The window of a
  running archiver has a dialog frame, three light pixels (`E3E3E3 FFFFFF F0F0F0`) around dark content. *Decision*: it draws the frame itself in Dark.
- **R6 - boxes of Windows** (file, folder, colour, font, print, message box): light content that cannot be themed by documented means; a dark bar would be the defect reversed.
  *Decision*: left, named in the audit. The program's own message box (`CMessageBox`) is dark.
- **R7 - the check.** By source: a creation of a window whose style is not a child needs a theme call in the same function, a raw dialog procedure needs one in its body or in
  a function it calls; a place that stays carries `// light title: <reason>`. Same shape as `check_help_ways.py`, scope as `check_plain_paths.py` (core and shipped plug-ins).

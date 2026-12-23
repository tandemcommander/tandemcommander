# Research (experiment `probe/dpiexp.cpp`, result `probe/dpiexp_result.txt`)

| Question | Measured | Decision |
|---|---|---|
| Mode of a new thread | the process default, not the creator's | each of the program's window threads enters the mode itself |
| Child window created in another mode | takes the parent's mode | nothing to do for controls and plug-in children |
| Owned popup in another mode | allowed, keeps its own | plug-in windows owned by the main window keep working |
| Mode inside a window procedure | the window's own | messages sent across threads need no scope |
| Dialog and `WM_DPICHANGED` | the dialog manager resizes the dialog (WM_SIZE with old metrics) before the dialog procedure sees the message; a synthetic message sets the controls to 0 x 0 | dialogs with their own layout switch the manager's scaling off (`SetDialogDpiChangeBehavior`) and are scaled by `SalDpiScaleDialog`; the others are left to Windows |

**Manifest**: Decision: unchanged process default (system). Alternative PerMonitorV2 in the manifest: every
plug-in thread that knows nothing about DPI would lose Windows' scaling and show a wrong size - rejected
(constitution II). **Per-DPI sets**: alternative "the globals follow the main window": Find and viewer windows on
another monitor would mix sizes - rejected. **Fonts**: `SystemParametersInfoForDpi`; a user-chosen font is stored
in pixels of the system DPI at the program's start (what `ChooseFont` returns) and scaled from it.

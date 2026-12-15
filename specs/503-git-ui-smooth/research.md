# Research - 503 smooth Git Client feedback

## R1 Buffered painting of the progress window
- **Decision**: subclass each static (text and owner-drawn) and the bar: `WM_ERASEBKGND` returns 1; `WM_PAINT` paints into a `CGcBuffer` - the parent's `WM_CTLCOLORSTATIC` brush, then the control's own drawing through `WM_PRINTCLIENT` (owner-drawn statics send `WM_DRAWITEM` with the buffer DC). The dialog handles its own `WM_ERASEBKGND` / `WM_PAINT` through a buffer (background, heading icon, output frame).
- **Rationale**: the rest of the plug-in paints through `CGcBuffer`; the statics keep their ellipsis styles and accessible text; theming does not subclass statics (`ThemeApplyChildEnumProc` only group boxes, radio buttons, edits).
- **Alternatives**: `WS_EX_COMPOSITED` on the dialog - repaints every control at each marquee frame, known trouble with edit carets; a fully custom-painted window - loses the controls' accessibility.

## R2 Pacing and the overall bar
- **Decision**: pure templates in `salgitprogress.h`: `CSalGitPaced<T>` (min time between changes, urgent bypass), `CSalGitBarPace` (per step, monotonic, phase bands), `CSalGitShowHold` (1 s minimum), `SalGitFadeAlpha`. Bands: enumerating 0-2, counting 2-5, compressing 5-10, writing 10-90, server resolving 90-100, receiving / unpacking 10-80, resolving 80-90, checking 90-92, updating 92-100; other phases 0-100. A run keeps its pace state; window, strip and taskbar read the same shown values.
- **Alternatives**: hysteresis only (still jumps back), time estimates (461 Q1: none).

## R3 Minimum visible time without a longer lock
- **Decision**: a clean success's `AckRun` lets a window shown less than 1 s linger (disabled, "finished", bar full, no relayout) on a frame list; `TickRuns` destroys it at its time, on a tab switch, a new window, a minimised frame (or after a modal loop, rule 143). The lock ends at once (461 FR-021). The veil and the strip have their own holds; the veil lets mouse input through (`HTTRANSPARENT`) when the lock is off.

## R4 Strip without a jump
- **Decision**: the strip appears at 0.3 s (`SALGIT_STRIP_DELAY_MS` = window delay); while it shows the active tab's run (or its hold), `Layout` places it over the views' bottom and the veil ends above it; the window's own error and a clone keep today's reserved place.

## R5 Stale banner
- **Decision**: `UpdateBanner` skips `IDS_B_STALE` while AutoRefresh is on; a stale active tab is refreshed on the frame's and the progress window's activation (`RefreshStaleOnActivate`). An operation's end calls `Refresh` (gcops.cpp) - a stale state during an operation is refreshed there.

## R6 Measuring
- **Decision**: probe503 (hidden desktop) - timeline sampling every 5-10 ms of window properties and child visibility, the veil's layered alpha, pixel markers for repaints, the window's own counters (`TcGit.PwPaint` / `PwScreen`, added first as a seam so the "before" is measured on HEAD + seam).

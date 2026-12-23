---
title: Probe captures committed by earlier features may show the maintainer's screen
type: bug
status: in-progress
severity: 6
area: privacy-security
source: measure:512
who: both
created: 2026-12-17
updated: 2026-12-23
verified: 2026-12-23 86b166f4f
effort: M
feature: 543
related: []
depends-on: []
reason: -
---

# Probe captures committed by earlier features may show the maintainer's screen

## Problem

GUI probes run on a hidden desktop, but a capture that reads the screen or a window DC there (GetWindowDC, GetDC(0), CopyFromScreen) can return whatever is on the maintainer's real screen where the probe's window does not paint itself: the title bar and frame drawn by DWM, or the whole area of a screen grab. Such captures are committed under specs/NNN-*/probe/ and would be published with the repository.

## Evidence

Feature 512, privacy finding N-B (specs/512-dark-program-wide/fix-log.md, section 'Privacy finding N-B'): in 512's own window-DC captures the frame showed a browser window with readable tab titles; fixed by masking at capture (MaskFrame) and a rebuild of the unpushed branch (probe/privacy512.py, rewrite512.py, verify_privacy512.py). Feature 511 (in main, b97edcc8): the eight `specs/511-dark-pictview-menus/probe/captures_after8/hotkey_*.png` (HkSurf511.Surface, a GetWindowDC BitBlt) show the maintainer's wallpaper in the top 31 rows and the frame. Not yet checked: the probes of 071 (verification/Gui071.ps1), 081 (probe/render_diff.ps1), 404, 405, 413, 423 (tabs*_probe.ps1) and 458 (probe458.ps1), which use one of these calls, and their committed captures, some of them possibly already pushed.

## Expected

Every committed probe capture is checked for real-screen content; leaking captures are masked or removed, the probes that produced them mask the frame (or capture with PrintWindow only), and the maintainer decides whether published history must be rewritten. A shared capture helper under tools/ masks the DWM frame so new probes cannot repeat it.

## Decisions

- This item is one feature and is never split; its size or the length of a run is never a reason to stop or split (stop-rules row 5, condition c) - the maintainer wants the item finished whole (2026-12-23)
- Stop rules 2 and 3 count ten here, not three: ten honest fix attempts, each different and recorded in `fix-log.md`, and ten review rounds with MUST findings (a stop for no progress only when three reviews in a row repeat the same MUST finding unchanged) - more rounds of testing are allowed so that the item closes successfully (2026-12-23)

## Log

- 2026-12-17 — created (source measure:512)
- 2026-12-23 — moved to Next position 5
- 2026-12-23 — maintainer decisions of the batch of 2026-12-23
- 2026-12-23 — verified at 86b166f4f: measured at 86b166f4f: 511 probe still unmasked, unpainted client areas leak too (window DC and PrintWindow), 60+ captures show real folders
- 2026-12-23 — run started, feature 543

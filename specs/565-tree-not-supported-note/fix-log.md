# Fix log - 565-tree-not-supported-note

Backlog item `alt-1-says-nothing-where-the-tree-view-is-not-supported`. All four maintainer decisions are followed.

## Before (main at 9d00d893e, portable Debug build, hidden desktop)

`probe/notree565_probe.ps1`: 25 PASS, 17 FAIL - no box in a ZIP archive and in the Registry for Alt+1 (panel, command line) and the menu commands; no note after a tree goes there.
The rows that pass are the ones about silence and about the view itself.

Wrong turn: the first two runs lost lines of the seam's dump, because the probe read the file without sharing it for writing. Corrected in the probe.
